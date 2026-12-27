# -*- coding: utf-8 -*-
"""
Windows Standard TCP/IP Port 9100 printer installer helper.
Registers a Windows network printer pointing to <ESP32_IP>:9100 so users can
print from Word, Excel, Chrome, etc. using Ctrl+P.

Why the previous version made the Brother driver "not see the device":
  * Add-PrinterPort creates the port with SNMP status polling ENABLED. The ESP32 does not
    speak SNMP, so Windows marks the printer Offline / "device not detected".
  * It silently fell back to a Generic/Text-Only driver when no Brother driver was installed.
  * Add-PrinterPort / Add-Printer need Administrator rights; without them the call failed.
This version disables SNMP + bidirectional support, refuses to use a generic driver, and
re-launches itself elevated (UAC prompt) when the app is not running as Administrator.
"""

from __future__ import annotations

import ctypes
import os
import subprocess
import tempfile
from typing import Tuple

_PS_TEMPLATE = r"""
$ErrorActionPreference = 'Stop'
$resultFile = '__RESULT__'
function Write-Result($text) { Set-Content -Path $resultFile -Value $text -Encoding UTF8 }

try {
    $ip          = '__IP__'
    $portNum     = __PORT__
    $portName    = 'IP_' + $ip + '_' + $portNum
    $printerName = '__NAME__'

    # 1) Brother driver is mandatory (a generic driver cannot render for a host-based printer)
    $names = @(Get-PrinterDriver | Select-Object -ExpandProperty Name)
    $driver = $names | Where-Object { $_ -like '*7340*' } | Select-Object -First 1
    if (-not $driver) { $driver = $names | Where-Object { $_ -like '*7060D*' } | Select-Object -First 1 }
    if (-not $driver) { $driver = $names | Where-Object { $_ -like '*Brother MFC-7*' } | Select-Object -First 1 }
    if (-not $driver) { $driver = $names | Where-Object { $_ -like '*Brother DCP-7*' } | Select-Object -First 1 }
    if (-not $driver) { $driver = $names | Where-Object { $_ -like '*Brother*' } | Select-Object -First 1 }
    if (-not $driver) {
        throw 'NO_BROTHER_DRIVER'
    }

    # 2) Standard TCP/IP port, RAW 9100
    if (-not (Get-PrinterPort -Name $portName -ErrorAction SilentlyContinue)) {
        Add-PrinterPort -Name $portName -PrinterHostAddress $ip -PortNumber $portNum
    }

    # 3) Turn OFF SNMP status polling (the ESP32 does not answer SNMP -> printer shows Offline)
    $snmpOff = $false
    try {
        $p = Get-CimInstance -ClassName Win32_TCPIPPrinterPort -Filter "Name='$portName'"
        if ($p) {
            Set-CimInstance -InputObject $p -Property @{ SNMPEnabled = $false } -ErrorAction Stop
            $snmpOff = $true
        }
    } catch { }
    if (-not $snmpOff) {
        $key = "HKLM:\SYSTEM\CurrentControlSet\Control\Print\Monitors\Standard TCP/IP Port\Ports\$portName"
        if (Test-Path $key) {
            Set-ItemProperty -Path $key -Name 'SNMP Enabled' -Value 0 -Type DWord
            $snmpOff = $true
            Restart-Service -Name Spooler -Force
        }
    }

    # 4) Create the printer
    if (Get-Printer -Name $printerName -ErrorAction SilentlyContinue) {
        Remove-Printer -Name $printerName
    }
    Add-Printer -Name $printerName -DriverName $driver -PortName $portName

    # 5) Disable bidirectional support (driver would otherwise wait for status replies)
    try {
        $pr = Get-CimInstance -ClassName Win32_Printer -Filter "Name='$printerName'"
        if ($pr) { Set-CimInstance -InputObject $pr -Property @{ EnableBIDI = $false } -ErrorAction Stop }
    } catch { }

    Write-Result ("OK|$printerName|$driver|$portName|SNMP_OFF=$snmpOff")
}
catch {
    Write-Result ("ERR|" + $_.Exception.Message)
}
"""


def _is_admin() -> bool:
    try:
        return bool(ctypes.windll.shell32.IsUserAnAdmin())
    except Exception:
        return False


def _ps_quote(value: str) -> str:
    return value.replace("'", "''")


def install_windows_tcpip_printer(
    ip_address: str,
    printer_name: str = "",
    port_num: int = 9100,
    model_hint: str = "",
) -> Tuple[bool, str]:
    if not printer_name:
        if "7340" in (model_hint or ""):
            printer_name = "Brother MFC-7340 (Wi-Fi)"
        elif "7060" in (model_hint or ""):
            printer_name = "Brother DCP-7060D (Wi-Fi)"
        else:
            printer_name = "Brother Printer (Wi-Fi)"
    ip_address = (ip_address or "").strip()
    if not ip_address or ip_address.endswith(".local"):
        return False, (
            "Cần địa chỉ IP của ESP32 (ví dụ 192.168.1.50), không dùng tên .local.\n"
            "Please use the ESP32's IP address, not a .local name."
        )

    tmp = tempfile.mkdtemp(prefix="brother7060d_")
    script_path = os.path.join(tmp, "install_printer.ps1")
    result_path = os.path.join(tmp, "result.txt")

    script = (
        _PS_TEMPLATE.replace("__RESULT__", _ps_quote(result_path))
        .replace("__IP__", _ps_quote(ip_address))
        .replace("__PORT__", str(int(port_num)))
        .replace("__NAME__", _ps_quote(printer_name))
    )
    # UTF-8 with BOM so Windows PowerShell 5.1 reads non-ASCII text correctly
    with open(script_path, "w", encoding="utf-8-sig") as f:
        f.write(script)

    base = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass"]
    try:
        if _is_admin():
            subprocess.run(base + ["-File", script_path], capture_output=True, text=True, timeout=120)
        else:
            elevate = (
                "Start-Process powershell -Verb RunAs -Wait -WindowStyle Hidden "
                "-ArgumentList '-NoProfile','-ExecutionPolicy','Bypass','-File','\"" + script_path + "\"'"
            )
            subprocess.run(base + ["-Command", elevate], capture_output=True, text=True, timeout=180)
    except Exception as exc:  # UAC refused, timeout, powershell missing...
        return False, f"Không chạy được PowerShell / Could not run PowerShell: {exc}"

    try:
        with open(result_path, "r", encoding="utf-8-sig") as f:
            out = f.read().strip()
    except FileNotFoundError:
        return False, (
            "Không có kết quả - có thể bạn đã từ chối hộp thoại quyền Administrator (UAC).\n"
            "No result - the Administrator (UAC) prompt may have been declined."
        )

    if out.startswith("OK|"):
        return True, out
    msg = out[4:] if out.startswith("ERR|") else out
    if "NO_BROTHER_DRIVER" in msg:
        msg = (
            "Chưa cài driver Brother (MFC-7340 / DCP-7060D) trên máy này.\n"
            "Cách làm: tải driver 'Printer Driver' của Brother MFC-7340 (hoặc DCP-7060D) từ trang hỗ trợ Brother, "
            "cài bằng cách cắm tạm máy in vào USB của PC (hoặc Add Printer > Have Disk > file .inf), "
            "sau đó bấm cài lại.\n\n"
            "Brother (MFC-7340 / DCP-7060D) driver not installed on this PC. Install the Brother printer driver "
            "first (temporarily connect the printer by USB, or Add Printer > Have Disk > .inf), then retry."
        )
    return False, msg

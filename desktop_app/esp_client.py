# -*- coding: utf-8 -*-
"""
Client for ESP32-S3 Brother DCP-7060D Server:
  - UDP Broadcast Auto-Discovery (port 9101)
  - HTTP REST API (status, print upload, scan stream, Wi-Fi config)
  - Raw TCP Port 9100 streaming
  - COM11 Serial Bridge (pyserial) for Wi-Fi provisioning & diagnostics
"""

from __future__ import annotations

import json
import socket
from typing import Any, Dict, List, Optional, Tuple
import requests
import serial
import serial.tools.list_ports


class EspClient:
    def __init__(
        self,
        host: str = "chcprinter.local",
        port: int = 80,
        raw_port: int = 9100,
        client_name: Optional[str] = None,
        client_kind: str = "desktop_app",
    ):
        self.host = host.strip()
        self.port = port
        self.raw_port = raw_port
        self.client_name = (client_name or socket.gethostname() or "Windows-PC").strip()
        self.client_kind = client_kind
        self.hub_url: Optional[str] = None

    def _headers(self, extra: Optional[Dict[str, str]] = None) -> Dict[str, str]:
        hdrs = {
            "X-Client-Name": self.client_name,
            "X-Client-Kind": self.client_kind,
        }
        if self.hub_url:
            hdrs["X-Hub-Url"] = self.hub_url
        if extra:
            hdrs.update(extra)
        return hdrs

    @property
    def base_url(self) -> str:
        return f"http://{self.host}:{self.port}"

    @staticmethod
    def discover_udp(timeout: float = 1.6) -> List[Dict[str, Any]]:
        """Broadcast UDP discovery packet on LAN port 9101 and collect ESP32-S3 responses."""
        found: List[Dict[str, Any]] = []
        seen_ips = set()
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            sock.settimeout(0.4)
            for target in ("255.255.255.255", "192.168.4.255"):
                try:
                    sock.sendto(b"DISCOVER_BROTHER_SERVER", (target, 9101))
                except OSError:
                    pass
            import time
            deadline = time.time() + timeout
            while time.time() < deadline:
                try:
                    data, addr = sock.recvfrom(2048)
                    info = json.loads(data.decode("utf-8", errors="replace"))
                    ip = info.get("ip") or addr[0]
                    if ip not in seen_ips:
                        seen_ips.add(ip)
                        info["ip"] = ip
                        found.append(info)
                except socket.timeout:
                    continue
                except Exception:
                    continue
        finally:
            sock.close()
        return found

    def get_status(self, timeout: float = 3.0) -> Dict[str, Any]:
        r = requests.get(f"{self.base_url}/api/status", headers=self._headers(), timeout=timeout)
        r.raise_for_status()
        return r.json()

    def refresh_status(self, timeout: float = 4.0) -> Dict[str, Any]:
        r = requests.post(f"{self.base_url}/api/status/refresh", headers=self._headers(), timeout=timeout)
        r.raise_for_status()
        return r.json()

    def get_jobs(self, timeout: float = 3.0) -> List[Dict[str, Any]]:
        r = requests.get(f"{self.base_url}/api/jobs", headers=self._headers(), timeout=timeout)
        r.raise_for_status()
        return r.json()

    def get_clients(self, timeout: float = 3.0) -> List[Dict[str, Any]]:
        r = requests.get(f"{self.base_url}/api/clients", headers=self._headers(), timeout=timeout)
        r.raise_for_status()
        return r.json()

    def print_test_page(self, duplex: bool = False, timeout: float = 15.0) -> Dict[str, Any]:
        url = f"{self.base_url}/api/print/test" + ("?duplex=1" if duplex else "")
        r = requests.post(url, headers=self._headers(), timeout=timeout)
        return r.json()

    def abort_job(self, timeout: float = 5.0) -> Dict[str, Any]:
        r = requests.post(f"{self.base_url}/api/job/abort", headers=self._headers(), timeout=timeout)
        return r.json()

    def wake_printer(self, timeout: float = 5.0) -> Dict[str, Any]:
        r = requests.post(f"{self.base_url}/api/printer/wake", headers=self._headers(), timeout=timeout)
        return r.json()

    def reset_printer(self, timeout: float = 5.0) -> Dict[str, Any]:
        r = requests.post(f"{self.base_url}/api/printer/reset", headers=self._headers(), timeout=timeout)
        return r.json()

    def send_print_raw_tcp(self, payload: bytes, timeout: float = 30.0) -> int:
        """Send raw PJL/HBP print job directly to ESP32-S3 TCP port 9100."""
        with socket.create_connection((self.host, self.raw_port), timeout=timeout) as s:
            s.settimeout(timeout)
            total = 0
            chunk = 16384
            for i in range(0, len(payload), chunk):
                part = payload[i:i + chunk]
                s.sendall(part)
                total += len(part)
            return total

    def send_print_http(self, payload: bytes, filename: str = "job.prn", timeout: float = 60.0) -> Dict[str, Any]:
        files = {"file": (filename, payload, "application/octet-stream")}
        r = requests.post(f"{self.base_url}/api/print/upload", files=files, headers=self._headers(), timeout=timeout)
        r.raise_for_status()
        return r.json()

    def scan_page_raw(
        self,
        dpi: int = 150,
        mode: str = "gray",
        paper: str = "A4",
        brightness: int = 0,
        contrast: int = 0,
        source: str = "fb",
        timeout: float = 90.0,
        progress_cb: Optional[Any] = None,
    ) -> Tuple[bytes, str]:
        params = {
            "dpi": dpi,
            "mode": mode,
            "paper": paper,
            "source": source,
            "brightness": brightness,
            "contrast": contrast,
        }
        eff_timeout = max(float(timeout), 240.0 if int(dpi) >= 300 else 120.0)
        r = requests.get(f"{self.base_url}/api/scan", params=params, headers=self._headers(), timeout=eff_timeout, stream=True)
        if r.status_code == 204:
            return b"", "ADF_EMPTY"
        if r.status_code != 200:
            raise RuntimeError(f"Scan HTTP {r.status_code}: {r.text}")
        info_hdr = r.headers.get("X-Brother-Scan-Info", "")
        chunks = []
        total = 0
        for c in r.iter_content(chunk_size=8192):
            if c:
                chunks.append(c)
                total += len(c)
                if progress_cb:
                    try:
                        progress_cb(total)
                    except Exception:
                        pass
        return b"".join(chunks), info_hdr

    def cancel_scan(self) -> None:
        try:
            requests.post(f"{self.base_url}/api/scan/cancel", headers=self._headers(), timeout=2.0)
        except Exception:
            pass

    def scan_wifi_http(self, timeout: float = 12.0) -> List[Dict[str, Any]]:
        r = requests.get(f"{self.base_url}/api/wifi/scan", timeout=timeout)
        r.raise_for_status()
        return r.json()

    def connect_wifi_http(self, ssid: str, password: str, hostname: str = "chcprinter") -> Dict[str, Any]:
        r = requests.post(
            f"{self.base_url}/api/wifi/connect",
            json={"ssid": ssid, "password": password, "hostname": hostname},
            timeout=22.0,
        )
        return r.json()

    def reset_wifi_http(self) -> Dict[str, Any]:
        r = requests.post(f"{self.base_url}/api/wifi/reset", timeout=5.0)
        return r.json()


class SerialBridge:
    """Communicates with ESP32-S3 over USB-UART (e.g. COM11 at 115200 baud)."""

    @staticmethod
    def list_ports() -> List[Tuple[str, str]]:
        ports = []
        for p in serial.tools.list_ports.comports():
            ports.append((p.device, p.description or p.device))
        # Sort COM11 / CH343 to the top for convenience
        ports.sort(key=lambda x: (0 if "CH343" in x[1].upper() or x[0] == "COM11" else 1, x[0]))
        return ports

    @staticmethod
    def send_command(port: str, cmd: str, wait_json: bool = True, timeout: float = 4.0) -> Tuple[str, Optional[Dict[str, Any]]]:
        """Send a single CLI command to ESP32-S3 and return (raw_log, parsed_json_if_found)."""
        import time

        ser = serial.Serial()
        ser.port = port
        ser.baudrate = 115200
        ser.timeout = 0.25
        ser.dtr = False
        ser.rts = False
        ser.open()
        try:
            # If opening the port pulsed RTS/DTR on CH343 and triggered reset, wait briefly for [MAIN] Ready
            ser.dtr = False
            ser.rts = False
            time.sleep(0.25)
            lines: List[str] = []
            booting = False
            t0 = time.time()
            while ser.in_waiting > 0 or (booting and time.time() - t0 < 3.0):
                raw_line = ser.readline()
                if raw_line:
                    txt = raw_line.decode("utf-8", errors="replace").strip()
                    if txt:
                        lines.append(txt)
                        if "ESP-ROM:" in txt or "boot:" in txt:
                            booting = True
                        if "[MAIN] Ready" in txt:
                            break
                elif not booting:
                    break

            ser.reset_input_buffer()
            ser.write((cmd.strip() + "\n").encode("utf-8"))
            ser.flush()

            deadline = time.time() + timeout
            parsed: Optional[Dict[str, Any]] = None
            while time.time() < deadline:
                raw_line = ser.readline()
                if raw_line:
                    txt = raw_line.decode("utf-8", errors="replace").strip()
                    if txt:
                        lines.append(txt)
                        if wait_json and txt.startswith("{") and txt.endswith("}"):
                            try:
                                parsed = json.loads(txt)
                                break
                            except json.JSONDecodeError:
                                pass
            return "\n".join(lines), parsed
        finally:
            ser.dtr = False
            ser.rts = False
            ser.close()


class WindowsWifiHelper:
    """Connect Windows Wi-Fi directly to the ESP32-S3 Printer AP (e.g., Brother7060D-AP-XXXX)."""

    @staticmethod
    def find_brother_aps() -> List[str]:
        import re
        import subprocess
        res = subprocess.run(
            ["netsh", "wlan", "show", "networks"],
            capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=10
        )
        aps: List[str] = []
        for line in res.stdout.splitlines():
            m = re.match(r"^\s*SSID\s+\d+\s*:\s*(.+)$", line)
            if m:
                ssid = m.group(1).strip()
                if ssid and ("CHCPrinter" in ssid or "Brother7060D" in ssid or "Brother" in ssid):
                    if ssid not in aps:
                        aps.append(ssid)
        return aps

    @staticmethod
    def connect_to_ap(ssid: str, password: str = "") -> Tuple[bool, str]:
        import os
        import subprocess
        import tempfile
        import time
        from xml.sax.saxutils import escape

        ssid_esc = escape(ssid)
        if password:
            auth_block = f"""
        <security>
            <authEncryption>
                <authentication>WPA2PSK</authentication>
                <encryption>AES</encryption>
                <useOneX>false</useOneX>
            </authEncryption>
            <sharedKey>
                <keyType>passPhrase</keyType>
                <protected>false</protected>
                <keyMaterial>{escape(password)}</keyMaterial>
            </sharedKey>
        </security>"""
        else:
            auth_block = """
        <security>
            <authEncryption>
                <authentication>open</authentication>
                <encryption>none</encryption>
                <useOneX>false</useOneX>
            </authEncryption>
        </security>"""

        profile_xml = f"""<?xml version="1.0"?>
<WLANProfile xmlns="http://www.microsoft.com/networking/WLAN/profile/v1">
    <name>{ssid_esc}</name>
    <SSIDConfig><SSID><name>{ssid_esc}</name></SSID></SSIDConfig>
    <connectionType>ESS</connectionType>
    <connectionMode>manual</connectionMode>
    <MSM>{auth_block}
    </MSM>
</WLANProfile>"""

        tmp_path = ""
        try:
            with tempfile.NamedTemporaryFile("w", suffix=".xml", delete=False, encoding="utf-8") as tf:
                tf.write(profile_xml)
                tmp_path = tf.name

            r_add = subprocess.run(
                ["netsh", "wlan", "add", "profile", f"filename={tmp_path}"],
                capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=10
            )
            r_conn = subprocess.run(
                ["netsh", "wlan", "connect", f"name={ssid}", f"ssid={ssid}"],
                capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=10
            )
            if r_conn.returncode != 0:
                return False, (r_conn.stderr or r_conn.stdout or r_add.stderr).strip()

            # Wait up to 8s for Wi-Fi interface to associate
            for _ in range(16):
                time.sleep(0.5)
                chk = subprocess.run(
                    ["netsh", "wlan", "show", "interfaces"],
                    capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=5
                )
                if ssid in chk.stdout and "connected" in chk.stdout.lower():
                    return True, f"Connected to {ssid} (192.168.4.1)"
            return True, f"Connect request sent for {ssid}"
        except Exception as exc:
            return False, str(exc)
        finally:
            if tmp_path and os.path.exists(tmp_path):
                try:
                    os.remove(tmp_path)
                except OSError:
                    pass

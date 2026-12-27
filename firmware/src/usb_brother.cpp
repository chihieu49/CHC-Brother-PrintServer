#include "usb_brother.h"
#include "config.h"
#include "driver/gpio.h"
#include "soc/usb_wrap_reg.h"
#include "soc/usb_serial_jtag_reg.h"
#include "soc/rtc_cntl_reg.h"
#include "soc/system_reg.h"

static char s_idfUsbLog[512] = {0};
static size_t s_idfUsbLogLen = 0;
static int s_lastBulkInStatus = -1;

static bool detectDuplexSupport(uint16_t pid, const String& model) {
    if (pid == 0x01E7 || pid == 0x01EA || pid == 0x01EB || pid == 0x0248 || pid == 0x024C || pid == 0x02D0) {
        return false; // MFC-7340 (0x01E7/0x01EA), MFC-7345N, DCP-7055, MFC-7360N, DCP-1510 (simplex only)
    }
    String m = model;
    m.toUpperCase();
    if (m.indexOf("7340") >= 0 || m.indexOf("7345") >= 0 || m.indexOf("7320") >= 0 ||
        m.indexOf("7360N") >= 0 || m.indexOf("7055") >= 0 || m.indexOf("1510") >= 0) {
        return false;
    }
    return true;
}

static bool detectAdfSupport(uint16_t pid, const String& model) {
    if (pid == 0x01E7 || pid == 0x01EA || pid == 0x01EB || pid == 0x024C) {
        return true; // Brother MFC-7340, MFC-7345N, MFC-7360N
    }
    String m = model;
    m.toUpperCase();
    return (m.indexOf("MFC-") >= 0 || m.indexOf("7340") >= 0 || m.indexOf("7360") >= 0);
}

static bool enumFilterCb(const usb_device_desc_t* dev_desc, uint8_t* bConfigurationValue) {
    if (bConfigurationValue) *bConfigurationValue = 1;
    if (dev_desc) {
        char msg[64];
        snprintf(msg, sizeof(msg), "ENUM_CB VID=0x%04X PID=0x%04X", dev_desc->idVendor, dev_desc->idProduct);
        size_t len = strlen(msg);
        if (s_idfUsbLogLen + len + 2 < sizeof(s_idfUsbLog)) {
            memcpy(s_idfUsbLog + s_idfUsbLogLen, msg, len);
            s_idfUsbLogLen += len;
            s_idfUsbLog[s_idfUsbLogLen++] = '\n';
            s_idfUsbLog[s_idfUsbLogLen] = '\0';
        }
    }
    return true;
}

struct TransferSyncCtx {
    SemaphoreHandle_t sem;
};

UsbBrother::UsbBrother() {}

void UsbBrother::_logUsb(const String& msg) {
    Serial.printf("[USB] %s\n", msg.c_str());
    if (_statusMutex && xSemaphoreTake(_statusMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        _usbLogs[_usbLogHead] = String(millis() / 1000) + "s: " + msg;
        _usbLogHead = (_usbLogHead + 1) % 24;
        xSemaphoreGive(_statusMutex);
    }
}

String UsbBrother::getRecentUsbLog() {
    String out;
    if (_statusMutex && xSemaphoreTake(_statusMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (int i = 0; i < 24; i++) {
            int idx = (_usbLogHead + i) % 24;
            if (_usbLogs[idx].length() > 0) {
                out += _usbLogs[idx] + "\n";
            }
        }
        xSemaphoreGive(_statusMutex);
    }
    return out;
}

String UsbBrother::getUsbDiagJson() {
    usb_host_lib_info_t info{};
    esp_err_t infoErr = usb_host_lib_info(&info);

    uint32_t otgConf = REG_READ(USB_WRAP_OTG_CONF_REG);
    uint32_t testConf = REG_READ(USB_WRAP_TEST_CONF_REG);
    uint32_t usjConf0 = REG_READ(USB_SERIAL_JTAG_CONF0_REG);
    uint32_t rtcUsb = REG_READ(RTC_CNTL_USB_CONF_REG);
    uint32_t dwcHprt = *reinterpret_cast<volatile uint32_t*>(0x60080440);
    uint32_t dwcGotg = *reinterpret_cast<volatile uint32_t*>(0x60080000);
    uint32_t dwcGahb = *reinterpret_cast<volatile uint32_t*>(0x60080008);
    uint32_t dwcGint = *reinterpret_cast<volatile uint32_t*>(0x60080014);
    uint32_t dwcGmsk = *reinterpret_cast<volatile uint32_t*>(0x60080018);
    uint32_t dwcHfnum = *reinterpret_cast<volatile uint32_t*>(0x60080408);
    int prtConn = (dwcHprt & 0x01) ? 1 : 0;
    int prtEna  = (dwcHprt & 0x04) ? 1 : 0;
    int prtPwr  = (dwcHprt & 0x1000) ? 1 : 0;
    int prtLn   = (dwcHprt >> 10) & 0x03; // 1=D+ high (FS), 2=D- high (LS), 0=SE0
    int g19 = gpio_get_level(GPIO_NUM_19);
    int g20 = gpio_get_level(GPIO_NUM_20);

    char buf[1600];
    String idfEsc = String(s_idfUsbLog);
    idfEsc.replace("\\", "\\\\");
    idfEsc.replace("\"", "\\\"");
    idfEsc.replace("\n", "\\n");
    idfEsc.replace("\r", "");
    snprintf(
        buf, sizeof(buf),
        "{\"lib_info_err\":\"%s\",\"num_devices\":%d,\"num_clients\":%d,\"root_suspended\":%s,"
        "\"gpio19_dm\":%d,\"gpio20_dp\":%d,\"hprt\":\"0x%08lX\",\"prt_conn\":%d,\"prt_ena\":%d,\"prt_pwr\":%d,\"prt_ln\":%d,"
        "\"gotgctl\":\"0x%08lX\",\"gahbcfg\":\"0x%08lX\",\"gintsts\":\"0x%08lX\",\"gintmsk\":\"0x%08lX\",\"hfnum\":\"0x%08lX\","
        "\"otg_conf\":\"0x%08lX\",\"pad_en\":%d,\"dp_pd\":%d,\"dm_pd\":%d,"
        "\"test_conf\":\"0x%08lX\",\"usj_conf0\":\"0x%08lX\",\"usj_pad_en\":%d,"
        "\"rtc_usb_conf\":\"0x%08lX\",\"idf_log\":\"%s\"}",
        esp_err_to_name(infoErr),
        info.num_devices,
        info.num_clients,
        info.root_port_suspended ? "true" : "false",
        g19, g20,
        (unsigned long)dwcHprt, prtConn, prtEna, prtPwr, prtLn,
        (unsigned long)dwcGotg, (unsigned long)dwcGahb, (unsigned long)dwcGint, (unsigned long)dwcGmsk, (unsigned long)dwcHfnum,
        (unsigned long)otgConf,
        (otgConf & USB_WRAP_USB_PAD_ENABLE) ? 1 : 0,
        (otgConf & USB_WRAP_DP_PULLDOWN) ? 1 : 0,
        (otgConf & USB_WRAP_DM_PULLDOWN) ? 1 : 0,
        (unsigned long)testConf,
        (unsigned long)usjConf0,
        (usjConf0 & USB_SERIAL_JTAG_USB_PAD_ENABLE) ? 1 : 0,
        (unsigned long)rtcUsb,
        idfEsc.c_str()
    );
    return String(buf);
}

bool UsbBrother::reinitRootPort() {
    esp_err_t e = usb_host_lib_set_root_port_power(true);
    _logUsb(String("Root port power ON: ") + esp_err_to_name(e));
    return e == ESP_OK || e == ESP_ERR_INVALID_STATE;
}

void UsbBrother::prepareForReboot() {
    if (_usbMutex && xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(2000)) == pdTRUE) {
        if (_devHandle) {
            _closeDevice();
        }
        xSemaphoreGiveRecursive(_usbMutex);
    }
    usb_host_lib_set_root_port_power(false);
    delay(150);
}

String UsbBrother::probeRawPjl(const String& customCmd) {
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(5000)) != pdTRUE) return "ERR:USB_BUSY";
    if (!_hasPrinterIface || _printEpOut == 0 || _printEpIn == 0) {
        xSemaphoreGiveRecursive(_usbMutex);
        return "ERR:NO_PRINTER";
    }
    bool useScanIf = customCmd.startsWith("IF1:");
    bool useScanOpen = customCmd.startsWith("IF1OPEN:");
    String cmd = useScanOpen ? customCmd.substring(8) : (useScanIf ? customCmd.substring(4) : customCmd);
    if (cmd.length() == 0) {
        cmd = "\x1b%-12345X@PJL SET NOTIFYBRMAINTENANCE=ON\r\n";
    }
    uint8_t epOut = _printEpOut, epIn = _printEpIn;
    uint16_t mpsOut = _printEpOutMPS, mpsIn = _printEpInMPS;
    String extra;
    if ((useScanIf || useScanOpen) && _hasScannerIface) {
        if (!_scanClaimed) {
            if (usb_host_interface_claim(_clientHandle, _devHandle, _scanIface, 0) == ESP_OK) {
                _scanClaimed = true;
            }
        }
        epOut = _scanEpOut; epIn = _scanEpIn;
        mpsOut = _scanEpOutMPS; mpsIn = _scanEpInMPS;
        if (useScanOpen) {
            uint8_t openResp[5] = {0};
            int act = 0;
            bool okOpen = _controlTransfer(0xC0, 0x01, 0x0002, 0, openResp, 5, true, 2000, &act);
            char ob[48];
            snprintf(ob, sizeof(ob), "OPEN=%d(%d):%02X,%02X,%02X,%02X,%02X ", okOpen?1:0, act, openResp[0], openResp[1], openResp[2], openResp[3], openResp[4]);
            extra = ob;
        }
    }
    bool txOk = (cmd.length() == 0) ? true : _bulkOut(epOut, mpsOut, reinterpret_cast<const uint8_t*>(cmd.c_str()), cmd.length(), 1500);
    String out = String((useScanIf || useScanOpen) ? "IF1 " : "IF0 ") + extra + "TX=" + (txOk ? "OK" : "FAIL") + " ";
    uint8_t rx[512];
    String rxStr;
    int packets = 0;
    int firstN = _bulkIn(epIn, mpsIn, rx, 512, 8000);
    int firstSt = s_lastBulkInStatus;
    if (firstN > 0) {
        packets++;
        for (int i = 0; i < firstN; i++) {
            if (rx[i] >= 0x20 || rx[i] == '\r' || rx[i] == '\n' || rx[i] == '\t') rxStr += (char)rx[i];
            else { char h[8]; snprintf(h, sizeof(h), "<%02X>", rx[i]); rxStr += h; }
        }
    }
    // Continue draining if we received data OR if first read was ZLP (ST==0)
    if (firstN > 0 || (firstN == 0 && firstSt == 0)) {
        unsigned long t0 = millis();
        while (millis() - t0 < 2000 && rxStr.length() < 2048) {
            int n = _bulkIn(epIn, mpsIn, rx, 512, 400);
            if (n > 0) {
                packets++;
                for (int i = 0; i < n; i++) {
                    if (rx[i] >= 0x20 || rx[i] == '\r' || rx[i] == '\n' || rx[i] == '\t') rxStr += (char)rx[i];
                    else { char h[8]; snprintf(h, sizeof(h), "<%02X>", rx[i]); rxStr += h; }
                }
            } else if (n < 0 || s_lastBulkInStatus != 0) {
                break;
            }
            if (packets >= 8) break;
        }
    }
    out += String("N1=") + firstN + " ST1=" + firstSt + " PKT=" + packets + " RX=";
    if ((useScanIf || useScanOpen) && _hasScannerIface) {
        if (useScanOpen) {
            uint8_t closeResp[5] = {0};
            int act = 0;
            _controlTransfer(0xC0, 0x02, 0x0002, 0, closeResp, 5, true, 1500, &act);
        }
    }
    xSemaphoreGiveRecursive(_usbMutex);
    return out + rxStr;
}

bool UsbBrother::begin() {
    _usbMutex = xSemaphoreCreateRecursiveMutex();
    _statusMutex = xSemaphoreCreateMutex();
    if (!_usbMutex || !_statusMutex) {
        Serial.println("[USB] Failed to create mutexes");
        return false;
    }

    // Force hardware reset of USB OTG controller so already-attached devices re-enumerate after soft ESP.restart()
    REG_SET_BIT(SYSTEM_PERIP_CLK_EN0_REG, SYSTEM_USB_CLK_EN);
    REG_SET_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_USB_RST);
    delay(10);
    REG_CLR_BIT(SYSTEM_PERIP_RST_EN0_REG, SYSTEM_USB_RST);
    delay(20);
    REG_CLR_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE | USB_SERIAL_JTAG_DP_PULLUP);

    usb_host_config_t hostConfig = {
        .skip_phy_setup = false,
        .root_port_unpowered = true,
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
        .enum_filter_cb = enumFilterCb,
    };
    esp_err_t err = usb_host_install(&hostConfig);
    if (err != ESP_OK) {
        _logUsb(String("usb_host_install failed: ") + esp_err_to_name(err));
        return false;
    }

    usb_host_client_config_t clientConfig = {
        .is_synchronous = false,
        .max_num_event_msg = 8,
        .async = {
            .client_event_callback = _clientEventCb,
            .callback_arg = this,
        }
    };
    err = usb_host_client_register(&clientConfig, &_clientHandle);
    if (err != ESP_OK) {
        _logUsb(String("usb_host_client_register failed: ") + esp_err_to_name(err));
        return false;
    }

    xTaskCreatePinnedToCore(_daemonTask, "usb_daemon", 4096, this, 5, nullptr, 1);
    xTaskCreatePinnedToCore(_clientTask, "usb_client", 6144, this, 5, nullptr, 1);
    delay(80);
    esp_err_t pwrErr = usb_host_lib_set_root_port_power(true);
    uint32_t lastHprt = 0xFFFFFFFF;
    String hprtSeq;
    for (int i = 0; i < 35; i++) {
        uint32_t h = *reinterpret_cast<volatile uint32_t*>(0x60080440);
        if (h != lastHprt) {
            char hx[16];
            snprintf(hx, sizeof(hx), "%d:%08lX ", i * 20, (unsigned long)h);
            hprtSeq += hx;
            lastHprt = h;
        }
        delay(20);
    }
    _logUsb(String("USB Host init (pwr=") + esp_err_to_name(pwrErr) + ") hprt=[" + hprtSeq + "]");
    return true;
}

void UsbBrother::_daemonTask(void* arg) {
    (void)arg;
    while (true) {
        uint32_t eventFlags = 0;
        usb_host_lib_handle_events(portMAX_DELAY, &eventFlags);
        if (eventFlags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS) {
            usb_host_device_free_all();
        }
    }
}

void UsbBrother::_clientTask(void* arg) {
    UsbBrother* self = static_cast<UsbBrother*>(arg);
    while (true) {
        if (self->_clientHandle) {
            usb_host_client_handle_events(self->_clientHandle, portMAX_DELAY);
        } else {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
}

void UsbBrother::_clientEventCb(const usb_host_client_event_msg_t* msg, void* arg) {
    static_cast<UsbBrother*>(arg)->_handleClientEvent(msg);
}

void UsbBrother::_transferCb(usb_transfer_t* transfer) {
    if (transfer && transfer->context) {
        TransferSyncCtx* ctx = static_cast<TransferSyncCtx*>(transfer->context);
        if (ctx->sem) {
            xSemaphoreGive(ctx->sem);
        }
    }
}

// NOTE: this runs inside usb_host_client_handle_events() on the usb_client task. Transfer
// callbacks are delivered by that same task, so we must NEVER block on a USB transfer (or on
// _usbMutex, which a print job holds) here - it would deadlock. Just record the event; the
// Arduino loop task performs the real open/close in _processPending().
void UsbBrother::_handleClientEvent(const usb_host_client_event_msg_t* msg) {
    switch (msg->event) {
        case USB_HOST_CLIENT_EVENT_NEW_DEV:
            _logUsb(String("New USB device detected, addr=") + msg->new_dev.address);
            _pendingOpenAddr = msg->new_dev.address;
            break;
        case USB_HOST_CLIENT_EVENT_DEV_GONE:
            _pendingGone = true;
            break;
        default:
            break;
    }
}

void UsbBrother::_processPending() {
    if (_pendingGone) {
        _pendingGone = false;
        _logUsb("USB device disconnected");
        _closeDevice();
    }
    if (_pendingOpenAddr >= 0 && !_devHandle) {
        uint8_t addr = static_cast<uint8_t>(_pendingOpenAddr);
        _pendingOpenAddr = -1;
        _openDevice(addr);
    }
}

void UsbBrother::_openDevice(uint8_t devAddr) {
    xSemaphoreTakeRecursive(_usbMutex, portMAX_DELAY);

    esp_err_t err = usb_host_device_open(_clientHandle, devAddr, &_devHandle);
    if (err != ESP_OK) {
        _logUsb(String("usb_host_device_open failed: ") + esp_err_to_name(err));
        xSemaphoreGiveRecursive(_usbMutex);
        return;
    }

    const usb_device_desc_t* devDesc = nullptr;
    uint16_t vid = 0, pid = 0;
    if (usb_host_get_device_descriptor(_devHandle, &devDesc) == ESP_OK && devDesc) {
        vid = devDesc->idVendor;
        pid = devDesc->idProduct;
    }

    _parseInterfaces();

    if (!_hasPrinterIface) {
        _logUsb("No USB Printer Class (0x07) interface found on device");
        usb_host_device_close(_clientHandle, _devHandle);
        _devHandle = nullptr;
        xSemaphoreGiveRecursive(_usbMutex);
        return;
    }

    err = usb_host_interface_claim(_clientHandle, _devHandle, _printIface, 0);
    if (err != ESP_OK) {
        _logUsb(String("Claim printer iface failed: ") + esp_err_to_name(err));
        usb_host_device_close(_clientHandle, _devHandle);
        _devHandle = nullptr;
        xSemaphoreGiveRecursive(_usbMutex);
        return;
    }

    // Standard SET_INTERFACE(alt=0) + CLEAR_FEATURE(HALT) so Brother printers (e.g. MFC-7340) arm Bulk OUT
    _controlTransfer(0x01, 0x0B, 0, _printIface, nullptr, 0, false, 1000);
    if (_printEpOut != 0) _controlTransfer(0x02, 0x01, 0, _printEpOut, nullptr, 0, false, 1000);
    if (_printEpIn != 0)  _controlTransfer(0x02, 0x01, 0, _printEpIn,  nullptr, 0, false, 1000);

    // Keep scanner interface claimed for the lifetime of the USB connection so
    // ESP-IDF does not destroy & recreate Bulk pipes (resetting DATA0/DATA1 toggles).
    _scanClaimed = false;
    _scanSessionOpen = false;
    if (_hasScannerIface) {
        if (usb_host_interface_claim(_clientHandle, _devHandle, _scanIface, 0) == ESP_OK) {
            _scanClaimed = true;
        } else {
            _logUsb("Warn: claim scanner iface failed");
        }
    }
    _keyClaimed = false;
    _closingKeyXfer = false;
    _keyEventPending = false;
    if (_hasKeyIface) {
        if (usb_host_interface_claim(_clientHandle, _devHandle, _keyIface, 0) == ESP_OK) {
            _keyClaimed = true;
            _controlTransfer(0x01, 0x0B, 0, _keyIface, nullptr, 0, false, 1000);
            if (_keyEpIn != 0)  _controlTransfer(0x02, 0x01, 0, _keyEpIn,  nullptr, 0, false, 1000);
            if (_keyEpOut != 0) _controlTransfer(0x02, 0x01, 0, _keyEpOut, nullptr, 0, false, 1000);
            _logUsb(String("IF2 Key claimed (OUT=0x") + String(_keyEpOut, HEX) + ", IN=0x" + String(_keyEpIn, HEX) + ")");
        } else {
            _logUsb("Warn: claim IF2 key iface failed");
        }
    }

    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status = PrinterStatus();
        _status.usbConnected = true;
        _status.printerFound = _hasPrinterIface;
        _status.scannerFound = _hasScannerIface;
        _status.vid = vid;
        _status.pid = pid;
        if (vid == 0x04F9) {
            _status.manufacturer = "Brother";
            if (pid == 0x0249) _status.model = "Brother DCP-7060D";
            else if (pid == 0x01E7 || pid == 0x01EA) _status.model = "Brother MFC-7340";
            else if (pid == 0x01EB) _status.model = "Brother MFC-7345N";
            else if (pid == 0x0248) _status.model = "Brother DCP-7055";
            else if (pid == 0x024C) _status.model = "Brother MFC-7360N";
            else if (pid == 0x02D0) _status.model = "Brother DCP-1510";
            else _status.model = "Brother MFP (PID 0x" + String(pid, HEX) + ")";
        } else {
            _status.manufacturer = "VID:0x" + String(vid, HEX);
            _status.model = "USB Printer (PID:0x" + String(pid, HEX) + ")";
        }
        _status.duplexSupported = detectDuplexSupport(pid, _status.model);
        _status.adfSupported = detectAdfSupport(pid, _status.model);
        _status.stateCode = PR_READY;
        _status.stateKey = "ready";
        xSemaphoreGive(_statusMutex);
    }

    _pjlSupported = true;
    _pjlFailStreak = 0;

    _logUsb(String("Connected VID=0x") + String(vid, HEX) + " PID=0x" + String(pid, HEX) +
            " PrinterIf=" + _printIface + " (OUT=0x" + String(_printEpOut, HEX) + ", IN=0x" + String(_printEpIn, HEX) + ")" +
            (_hasScannerIface ? (" ScannerIf=" + String(_scanIface) + " (OUT=0x" + String(_scanEpOut, HEX) + ", IN=0x" + String(_scanEpIn, HEX) + ")") : " NoScanner"));

    _fetchDeviceId();
    _fetchPortStatus();
    _queryPjlInternal();
    _updateNormalizedState();
    _startKeyListener();

    xSemaphoreGiveRecursive(_usbMutex);
}

void UsbBrother::_closeDevice() {
    xSemaphoreTakeRecursive(_usbMutex, portMAX_DELAY);

    _scanSessionOpen = false;
    _closingKeyXfer = true;
    if (_devHandle) {
        if (_keyXferPending && _keyEpIn != 0) {
            usb_host_endpoint_halt(_devHandle, _keyEpIn);
            usb_host_endpoint_flush(_devHandle, _keyEpIn);
            unsigned long t0 = millis();
            while (_keyXferPending && millis() - t0 < 400) {
                vTaskDelay(pdMS_TO_TICKS(10));
            }
        }
        if (_keyXfer && !_keyXferPending) {
            usb_host_transfer_free(_keyXfer);
            _keyXfer = nullptr;
        }
        if (_keyClaimed) {
            usb_host_interface_release(_clientHandle, _devHandle, _keyIface);
            _keyClaimed = false;
        }
        if (_scanClaimed) {
            usb_host_interface_release(_clientHandle, _devHandle, _scanIface);
            _scanClaimed = false;
        }
        if (_hasPrinterIface) {
            usb_host_interface_release(_clientHandle, _devHandle, _printIface);
        }
        usb_host_device_close(_clientHandle, _devHandle);
        _devHandle = nullptr;
    }

    _hasPrinterIface = false;
    _hasScannerIface = false;
    _hasKeyIface = false;
    _printEpOut = _printEpIn = 0;
    _scanEpOut = _scanEpIn = 0;
    _keyEpOut = _keyEpIn = 0;

    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status = PrinterStatus();
        _status.stateCode = PR_DISCONNECTED;
        _status.stateKey = "disconnected";
        xSemaphoreGive(_statusMutex);
    }

    xSemaphoreGiveRecursive(_usbMutex);
}

void UsbBrother::_parseInterfaces() {
    _hasPrinterIface = false;
    _hasScannerIface = false;
    _hasKeyIface = false;
    _printEpOut = _printEpIn = 0;
    _scanEpOut = _scanEpIn = 0;
    _keyEpOut = _keyEpIn = 0;

    const usb_config_desc_t* cfg = nullptr;
    if (usb_host_get_active_config_descriptor(_devHandle, &cfg) != ESP_OK || !cfg) return;

    const uint8_t* p = reinterpret_cast<const uint8_t*>(cfg);
    uint16_t total = cfg->wTotalLength;
    int offset = 0;

    bool inPrinter = false;
    bool inScanner = false;
    bool inKey = false;
    uint8_t curIfaceNum = 0;

    while (offset < total) {
        const usb_standard_desc_t* desc = reinterpret_cast<const usb_standard_desc_t*>(p + offset);
        if (desc->bLength == 0) break;

        if (desc->bDescriptorType == USB_B_DESCRIPTOR_TYPE_INTERFACE) {
            const usb_intf_desc_t* intf = reinterpret_cast<const usb_intf_desc_t*>(desc);
            inPrinter = false;
            inScanner = false;
            inKey = false;
            curIfaceNum = intf->bInterfaceNumber;
            char ibuf[80];
            snprintf(ibuf, sizeof(ibuf), "USB IF%u.%u cls=0x%02X sub=0x%02X proto=0x%02X eps=%u",
                     intf->bInterfaceNumber, intf->bAlternateSetting,
                     intf->bInterfaceClass, intf->bInterfaceSubClass, intf->bInterfaceProtocol, intf->bNumEndpoints);
            _logUsb(ibuf);

            if (intf->bInterfaceClass == USB_CLASS_PRINTER && intf->bAlternateSetting == 0 && !_hasPrinterIface) {
                inPrinter = true;
                _printIface = curIfaceNum;
            } else if ((intf->bInterfaceClass == 0xFF || intf->bInterfaceClass == 0x06) &&
                       intf->bAlternateSetting == 0 && !_hasScannerIface) {
                inScanner = true;
                _scanIface = curIfaceNum;
            } else if (intf->bInterfaceClass == 0xFF && intf->bAlternateSetting == 0 && !_hasKeyIface) {
                inKey = true;
                _keyIface = curIfaceNum;
            }
        } else if (desc->bDescriptorType == USB_B_DESCRIPTOR_TYPE_ENDPOINT) {
            const usb_ep_desc_t* ep = reinterpret_cast<const usb_ep_desc_t*>(desc);
            char ebuf[64];
            snprintf(ebuf, sizeof(ebuf), "  EP 0x%02X attr=0x%02X mps=%u", ep->bEndpointAddress, ep->bmAttributes, ep->wMaxPacketSize & 0x07FF);
            _logUsb(ebuf);
            if ((ep->bmAttributes & 0x03) == USB_BM_ATTRIBUTES_XFER_BULK) {
                uint16_t mps = ep->wMaxPacketSize & 0x07FF;
                if (mps == 0) mps = 64;
                if (inPrinter) {
                    if (ep->bEndpointAddress & 0x80) {
                        _printEpIn = ep->bEndpointAddress;
                        _printEpInMPS = mps;
                    } else {
                        _printEpOut = ep->bEndpointAddress;
                        _printEpOutMPS = mps;
                        _hasPrinterIface = true;
                    }
                } else if (inScanner) {
                    if (ep->bEndpointAddress & 0x80) {
                        _scanEpIn = ep->bEndpointAddress;
                        _scanEpInMPS = mps;
                    } else {
                        _scanEpOut = ep->bEndpointAddress;
                        _scanEpOutMPS = mps;
                    }
                    if (_scanEpIn != 0 && _scanEpOut != 0) {
                        _hasScannerIface = true;
                    }
                } else if (inKey) {
                    if (ep->bEndpointAddress & 0x80) {
                        _keyEpIn = ep->bEndpointAddress;
                        _keyEpInMPS = mps;
                    } else {
                        _keyEpOut = ep->bEndpointAddress;
                        _keyEpOutMPS = mps;
                    }
                    if (_keyEpIn != 0) {
                        _hasKeyIface = true;
                    }
                }
            }
        }
        offset += desc->bLength;
    }
}

// The ESP-IDF USB host stack does NOT honour usb_transfer_t.timeout_ms. A transfer that the
// device keeps NAKing (e.g. a bulk IN with no data) stays in flight forever, and freeing it
// (or the stack-allocated context) while in flight corrupts memory and wedges the endpoint.
// This helper waits for the callback; on timeout it cancels the transfer (halt + flush + clear)
// and waits for the CANCELED callback. Returns true when the callback fired.
static bool waitTransfer(usb_device_handle_t dev, SemaphoreHandle_t sem, uint8_t ep, uint32_t timeoutMs, bool* wasCanceledOut = nullptr) {
    if (wasCanceledOut) *wasCanceledOut = false;
    if (xSemaphoreTake(sem, pdMS_TO_TICKS(timeoutMs)) == pdTRUE) return true;

    if (wasCanceledOut) *wasCanceledOut = true;
    if (ep != 0) usb_host_endpoint_halt(dev, ep);
    usb_host_endpoint_flush(dev, ep);
    bool fired = (xSemaphoreTake(sem, pdMS_TO_TICKS(1500)) == pdTRUE);
    return fired;
}

// Context lives on the heap: if a transfer can never be cancelled we leak it on purpose
// instead of letting the USB task write into a dead stack frame.
static TransferSyncCtx* newCtx() {
    TransferSyncCtx* c = new TransferSyncCtx{ xSemaphoreCreateBinary() };
    if (!c->sem) { delete c; return nullptr; }
    return c;
}
static void freeCtx(TransferSyncCtx* c) {
    vSemaphoreDelete(c->sem);
    delete c;
}

bool UsbBrother::_controlTransfer(uint8_t bmRequestType, uint8_t bRequest,
                                  uint16_t wValue, uint16_t wIndex,
                                  uint8_t* dataBuf, uint16_t wLength,
                                  bool isIn, uint32_t timeoutMs, int* actualOut) {
    if (!_devHandle) return false;

    usb_transfer_t* t = nullptr;
    size_t allocLen = sizeof(usb_setup_packet_t) + wLength;
    if (allocLen < 64) allocLen = 64;
    if (usb_host_transfer_alloc(allocLen, 0, &t) != ESP_OK || !t) return false;

    TransferSyncCtx* ctx = newCtx();
    if (!ctx) {
        usb_host_transfer_free(t);
        return false;
    }

    usb_setup_packet_t* setup = reinterpret_cast<usb_setup_packet_t*>(t->data_buffer);
    setup->bmRequestType = bmRequestType;
    setup->bRequest = bRequest;
    setup->wValue = wValue;
    setup->wIndex = wIndex;
    setup->wLength = wLength;

    if (!isIn && dataBuf && wLength > 0) {
        memcpy(t->data_buffer + sizeof(usb_setup_packet_t), dataBuf, wLength);
    }

    t->device_handle = _devHandle;
    t->bEndpointAddress = 0;
    t->num_bytes = sizeof(usb_setup_packet_t) + wLength;
    t->timeout_ms = timeoutMs;
    t->callback = _transferCb;
    t->context = ctx;

    bool ok = false;
    if (usb_host_transfer_submit_control(_clientHandle, t) != ESP_OK) {
        freeCtx(ctx);
        usb_host_transfer_free(t);
        return false;
    }

    if (!waitTransfer(_devHandle, ctx->sem, 0, timeoutMs + 500)) {
        _logUsb("Control transfer stuck - leaking transfer to stay memory-safe");
        return false;   // ctx + t intentionally leaked
    }

    if (t->status == USB_TRANSFER_STATUS_COMPLETED) {
        int payloadBytes = (int)t->actual_num_bytes - (int)sizeof(usb_setup_packet_t);
        if (payloadBytes < 0) payloadBytes = 0;
        if (isIn && dataBuf && payloadBytes > 0) {
            int copyLen = min((int)wLength, payloadBytes);
            memcpy(dataBuf, t->data_buffer + sizeof(usb_setup_packet_t), copyLen);
        }
        if (actualOut) *actualOut = payloadBytes;
        ok = true;
    }

    freeCtx(ctx);
    usb_host_transfer_free(t);
    return ok;
}

bool UsbBrother::_bulkOut(uint8_t ep, uint16_t mps, const uint8_t* data, size_t len, uint32_t timeoutMs) {
    (void)mps;
    if (!_devHandle || ep == 0 || !data || len == 0) return false;

    size_t offset = 0;
    const size_t maxChunk = USB_PRINT_BUF_SIZE;
    usb_transfer_t* t = nullptr;
    if (usb_host_transfer_alloc(maxChunk, 0, &t) != ESP_OK || !t) return false;

    TransferSyncCtx* ctx = newCtx();
    if (!ctx) {
        usb_host_transfer_free(t);
        return false;
    }

    bool allOk = true;
    while (offset < len) {
        size_t chunk = min(maxChunk, len - offset);
        memcpy(t->data_buffer, data + offset, chunk);
        t->device_handle = _devHandle;
        t->bEndpointAddress = ep;
        t->num_bytes = chunk;
        t->timeout_ms = timeoutMs;
        t->callback = _transferCb;
        t->context = ctx;

        esp_err_t subErr = usb_host_transfer_submit(t);
        if (subErr == ESP_ERR_INVALID_STATE && ep != 0) {
            usb_host_endpoint_clear(_devHandle, ep);
            subErr = usb_host_transfer_submit(t);
        }
        if (subErr != ESP_OK) {
            _logUsb(String("Bulk OUT submit fail ep=0x") + String(ep, HEX) + " err=" + esp_err_to_name(subErr));
            allOk = false;
            break;
        }
        bool wasCanceled = false;
        if (!waitTransfer(_devHandle, ctx->sem, ep, timeoutMs, &wasCanceled)) {
            _logUsb(String("Bulk OUT stuck ep=0x") + String(ep, HEX) + " - leaking transfer");
            return false;   // ctx + t intentionally leaked
        }
        if (wasCanceled && ep != 0) {
            usb_host_endpoint_clear(_devHandle, ep);
            _logUsb(String("Bulk OUT timeout ep=0x") + String(ep, HEX) + " len=" + String(chunk));
        }
        if (t->status != USB_TRANSFER_STATUS_COMPLETED || t->actual_num_bytes == 0) {
            _logUsb(String("Bulk OUT st=") + String((int)t->status) + " ep=0x" + String(ep, HEX) + " act=" + String(t->actual_num_bytes));
            if (t->status == USB_TRANSFER_STATUS_STALL && ep != 0) {
                _controlTransfer(0x02, 0x01, 0, ep, nullptr, 0, false, 1000);
                usb_host_endpoint_clear(_devHandle, ep);
            }
            allOk = false;
            break;
        }
        offset += t->actual_num_bytes;
    }

    freeCtx(ctx);
    usb_host_transfer_free(t);
    return allOk;
}

// Returns bytes read (>0), 0 when nothing arrived before the timeout, -1 on error.
int UsbBrother::_bulkIn(uint8_t ep, uint16_t mps, uint8_t* buf, size_t lenAligned, uint32_t timeoutMs) {
    if (!_devHandle || ep == 0 || !buf || lenAligned == 0) return -1;
    if (mps == 0) mps = 64;
    size_t reqLen = (lenAligned / mps) * mps;
    if (reqLen == 0) reqLen = mps;
    size_t maxUsbXfer = (size_t)120 * mps;
    if (reqLen > maxUsbXfer) reqLen = maxUsbXfer;

    usb_transfer_t* t = nullptr;
    if (usb_host_transfer_alloc(reqLen, 0, &t) != ESP_OK || !t) return -1;

    TransferSyncCtx* ctx = newCtx();
    if (!ctx) {
        usb_host_transfer_free(t);
        return -1;
    }

    t->device_handle = _devHandle;
    t->bEndpointAddress = ep;
    t->num_bytes = reqLen;
    t->timeout_ms = timeoutMs;
    t->callback = _transferCb;
    t->context = ctx;

    if (usb_host_transfer_submit(t) != ESP_OK) {
        freeCtx(ctx);
        usb_host_transfer_free(t);
        return -1;
    }

    bool wasCanceled = false;
    if (!waitTransfer(_devHandle, ctx->sem, ep, timeoutMs, &wasCanceled)) {
        _logUsb("Bulk IN stuck - leaking transfer to stay memory-safe");
        return -1;   // ctx + t intentionally leaked
    }
    if (wasCanceled && ep != 0) {
        usb_host_endpoint_clear(_devHandle, ep);
    }

    s_lastBulkInStatus = (int)t->status;
    if (t->status == USB_TRANSFER_STATUS_STALL && ep != 0) {
        if (ep & 0x80) {
            _controlTransfer(
                USB_BM_REQUEST_TYPE_DIR_OUT | USB_BM_REQUEST_TYPE_TYPE_STANDARD | USB_BM_REQUEST_TYPE_RECIP_ENDPOINT,
                0x01, // CLEAR_FEATURE(ENDPOINT_HALT)
                0x0000,
                ep,
                nullptr,
                0,
                false,
                500
            );
            usb_host_endpoint_reset_data_toggle(_devHandle, ep);
        }
        usb_host_endpoint_clear(_devHandle, ep);
    }
    int result;
    if (t->actual_num_bytes > 0 &&
        (t->status == USB_TRANSFER_STATUS_COMPLETED || t->status == USB_TRANSFER_STATUS_CANCELED ||
         t->status == USB_TRANSFER_STATUS_TIMED_OUT)) {
        result = (int)t->actual_num_bytes;
        memcpy(buf, t->data_buffer, result);
    } else if (t->status == USB_TRANSFER_STATUS_COMPLETED || t->status == USB_TRANSFER_STATUS_CANCELED ||
               t->status == USB_TRANSFER_STATUS_TIMED_OUT) {
        result = 0;     // timeout / no data
    } else {
        result = -1;    // STALL, NO_DEVICE, ERROR ...
    }

    freeCtx(ctx);
    usb_host_transfer_free(t);
    return result;
}

bool UsbBrother::_fetchDeviceId() {
    uint8_t buf[256] = {0};
    int actual = 0;
    bool ok = _controlTransfer(
        USB_BM_REQUEST_TYPE_DIR_IN | USB_BM_REQUEST_TYPE_TYPE_CLASS | USB_BM_REQUEST_TYPE_RECIP_INTERFACE,
        0x00, // GET_DEVICE_ID
        0,
        _printIface,
        buf,
        sizeof(buf),
        true,
        1500,
        &actual
    );
    if (!ok || actual < 3) return false;

    int len = (buf[0] << 8) | buf[1];
    if (len > 2 && len <= actual) {
        String id = String(reinterpret_cast<char*>(buf + 2)).substring(0, len - 2);
        if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
            _status.deviceId = id;
            int mdlIdx = id.indexOf("MDL:");
            if (mdlIdx >= 0) {
                int endIdx = id.indexOf(';', mdlIdx);
                String parsedModel = (endIdx > mdlIdx) ? id.substring(mdlIdx + 4, endIdx) : id.substring(mdlIdx + 4);
                parsedModel.trim();
                if (parsedModel.length() > 0) {
                    if (!parsedModel.startsWith("Brother")) _status.model = "Brother " + parsedModel;
                    else _status.model = parsedModel;
                    _status.duplexSupported = detectDuplexSupport(_status.pid, _status.model);
                    _status.adfSupported = detectAdfSupport(_status.pid, _status.model);
                }
            }
            xSemaphoreGive(_statusMutex);
        }
        _logUsb("IEEE1284 ID: " + id);
        return true;
    }
    return false;
}

bool UsbBrother::_fetchPortStatus() {
    uint8_t st = 0;
    int actual = 0;
    bool ok = _controlTransfer(
        USB_BM_REQUEST_TYPE_DIR_IN | USB_BM_REQUEST_TYPE_TYPE_CLASS | USB_BM_REQUEST_TYPE_RECIP_INTERFACE,
        0x01, // GET_PORT_STATUS
        0,
        _printIface,
        &st,
        1,
        true,
        1000,
        &actual
    );
    if (!ok || actual < 1) return false;

    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status.rawPortStatus = st;
        _status.paperEmpty = (st & 0x20) != 0;
        _status.selected   = (st & 0x10) != 0;
        _status.noError    = (st & 0x08) != 0;
        xSemaphoreGive(_statusMutex);
    }
    return true;
}

bool UsbBrother::_queryPjlInternal() {
    if (!_hasPrinterIface || _printEpOut == 0 || _printEpIn == 0 || !_pjlSupported) return false;

    static const char* pjlCmd =
        "\x1b%-12345X@PJL\r\n"
        "@PJL INFO STATUS\r\n"
        "\x1b%-12345X\r\n";

    if (!_bulkOut(_printEpOut, _printEpOutMPS, reinterpret_cast<const uint8_t*>(pjlCmd), strlen(pjlCmd), 800)) {
        _pjlFailStreak++;
        return false;
    }

    uint8_t rxBuf[512];
    String totalResp;
    // Fast non-blocking PJL read (max ~850ms total) so WebServer in loop() stays responsive
    unsigned long start = millis();
    bool gotFirst = false;
    while ((millis() - start) < (gotFirst ? 1100UL : 850UL) && totalResp.length() < 1024) {
        uint32_t tmo = gotFirst ? 140 : 650;
        int n = _bulkIn(_printEpIn, _printEpInMPS, rxBuf, 512, tmo);
        if (n > 0) {
            gotFirst = true;
            for (int i = 0; i < n; i++) {
                if (rxBuf[i] != 0) totalResp += static_cast<char>(rxBuf[i]);
            }
        } else if (n == 0 && s_lastBulkInStatus == 0) {
            vTaskDelay(pdMS_TO_TICKS(5));
            if (gotFirst && (millis() - start) > 350) break;
        } else {
            break;
        }
    }

    if (totalResp.length() > 0) {
        _pjlFailStreak = 0;
        _parsePjlResponse(totalResp);
        return true;
    }

    _pjlFailStreak++;
    return false;
}

static String extractQuotedOrToken(const String& text, const char* key) {
    int idx = text.indexOf(key);
    if (idx < 0) return "";
    idx += strlen(key);
    int eol = text.indexOf('\n', idx);
    String val = (eol >= 0) ? text.substring(idx, eol) : text.substring(idx);
    val.trim();
    if (val.startsWith("\"") && val.endsWith("\"") && val.length() >= 2) {
        val = val.substring(1, val.length() - 1);
    }
    return val;
}

static void parseBrMaintenanceRecords(const String& resp, PrinterStatus& st) {
    int pos = 0;
    while (pos < (int)resp.length()) {
        int dIdx = resp.indexOf("DATA=\"", pos);
        if (dIdx < 0) break;
        int qStart = dIdx + 6;
        int qEnd = resp.indexOf('"', qStart);
        if (qEnd < 0) break;
        String hexCsv = resp.substring(qStart, qEnd);
        pos = qEnd + 1;

        uint8_t bytes[10] = {0};
        int nb = 0;
        int cPos = 0;
        while (cPos < (int)hexCsv.length() && nb < 10) {
            int comma = hexCsv.indexOf(',', cPos);
            String tok = (comma >= 0) ? hexCsv.substring(cPos, comma) : hexCsv.substring(cPos);
            tok.trim();
            if (tok.length() > 0) {
                bytes[nb++] = static_cast<uint8_t>(strtoul(tok.c_str(), nullptr, 16));
            }
            if (comma < 0) break;
            cPos = comma + 1;
        }
        if (nb >= 7) {
            uint16_t val = (static_cast<uint16_t>(bytes[5]) << 8) | bytes[6];
            uint8_t idx = bytes[0];
            if (idx == 0x6F) {
                st.tonerRemain = val / 100.0f;
            } else if (idx == 0x41 || idx == 0x80) {
                st.drumRemain = val / 100.0f;
            } else if (idx == 0x63) {
                st.drumState = val; // 1=ok, 2=end soon, 3=replace
            } else if (idx == 0x11 || idx == 0x7E) {
                st.drumCount = val;
            } else if (idx == 0x00 || idx == 0x69 || idx == 0x6A) {
                if (val > 0) st.pageCount = val;
            }
        }
    }
}

void UsbBrother::_parsePjlResponse(const String& resp) {
    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) != pdTRUE) return;

    _status.lastPjlOkMs = millis();

    String codeStr = extractQuotedOrToken(resp, "CODE=");
    if (codeStr.length() > 0) _status.pjlCode = codeStr.toInt();

    String disp = extractQuotedOrToken(resp, "DISPLAY=");
    if (disp.length() > 0) _status.pjlDisplay = disp;

    String onl = extractQuotedOrToken(resp, "ONLINE=");
    if (onl.length() > 0) _status.pjlOnline = (onl.equalsIgnoreCase("TRUE"));

    String toner = extractQuotedOrToken(resp, "LAS_TONER_REMAIN=");
    if (toner.length() > 0) _status.tonerRemain = toner.toFloat();

    String drum = extractQuotedOrToken(resp, "LAS_DRUM_REMAIN=");
    if (drum.length() > 0) _status.drumRemain = drum.toFloat();

    String mdl = extractQuotedOrToken(resp, "LAS_MODEL_NAME=");
    if (mdl.length() > 0) {
        _status.model = mdl;
        _status.duplexSupported = detectDuplexSupport(_status.pid, _status.model);
        _status.adfSupported = detectAdfSupport(_status.pid, _status.model);
    }

    if (resp.indexOf("DATA=\"") >= 0) {
        parseBrMaintenanceRecords(resp, _status);
    }

    // Parse @PJL INFO PAGECOUNT (next non-empty numeric line after PAGECOUNT)
    int pgIdx = resp.indexOf("@PJL INFO PAGECOUNT");
    if (pgIdx >= 0) {
        int nl = resp.indexOf('\n', pgIdx);
        if (nl >= 0) {
            int nl2 = resp.indexOf('\n', nl + 1);
            String line = (nl2 >= 0) ? resp.substring(nl + 1, nl2) : resp.substring(nl + 1);
            line.trim();
            if (line.length() > 0 && isDigit(line[0])) {
                _status.pageCount = line.toInt();
            }
        }
    }

    xSemaphoreGive(_statusMutex);
}

void UsbBrother::_updateNormalizedState() {
    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) != pdTRUE) return;

    if (!_status.usbConnected || !_status.printerFound) {
        _status.tonerAlert = "";
        _status.drumAlert = "";
        _status.stateCode = PR_DISCONNECTED;
        _status.stateKey = "disconnected";
        xSemaphoreGive(_statusMutex);
        return;
    }

    String disp = _status.pjlDisplay;
    disp.toLowerCase();

    // Derive persistent consumable alert badges independently of busyPrinting/busyScanning
    if (disp.indexOf("no toner") >= 0 || disp.indexOf("cartridge error") >= 0 ||
        disp.indexOf("no cartridge") >= 0) {
        _status.tonerAlert = "missing";
    } else if (disp.indexOf("replace toner") >= 0 || disp.indexOf("thay hop muc") >= 0 ||
               _status.pjlCode == 35078 || _status.pjlCode == 40039 || _status.pjlCode == 40042 ||
               (_status.pjlCode >= 40600 && _status.pjlCode <= 40699)) {
        _status.tonerAlert = "replace";
    } else if (disp.indexOf("toner ended") >= 0 || disp.indexOf("toner empty") >= 0 ||
               disp.indexOf("out of toner") >= 0 || _status.pjlCode == 10042 ||
               (_status.tonerRemain >= 0.0f && _status.tonerRemain <= 0.5f)) {
        _status.tonerAlert = "empty";
    } else if (disp.indexOf("toner low") >= 0 || disp.indexOf("low toner") >= 0 ||
               disp.indexOf("prepare new toner") >= 0 || _status.pjlCode == 35077 || _status.pjlCode == 40038 ||
               (_status.pjlCode >= 10035 && _status.pjlCode <= 10040) ||
               (_status.tonerRemain > 0.5f && _status.tonerRemain <= 15.0f)) {
        _status.tonerAlert = "low";
    } else if (_status.tonerRemain > 15.0f || disp.indexOf("ready") >= 0 || disp.indexOf("sleep") >= 0) {
        if (_status.tonerRemain < 0.0f && disp.indexOf("toner") < 0 &&
            _status.pjlCode != 35077 && _status.pjlCode != 35078 && _status.pjlCode != 40038 && _status.pjlCode != 40039) {
            _status.tonerAlert = "";
        } else if (_status.tonerRemain > 15.0f) {
            _status.tonerAlert = "";
        }
    }

    if (disp.indexOf("replace drum") >= 0 || disp.indexOf("drum stop") >= 0 ||
        disp.indexOf("drum life end") >= 0 || _status.drumState == 3 ||
        _status.pjlCode == 35079 || _status.pjlCode == 40041 ||
        (_status.pjlCode >= 40700 && _status.pjlCode <= 40799) ||
        (_status.drumRemain >= 0.0f && _status.drumRemain <= 0.5f)) {
        _status.drumAlert = "replace";
    } else if (disp.indexOf("drum error") >= 0 || disp.indexOf("corona") >= 0 || disp.indexOf("clean drum") >= 0) {
        _status.drumAlert = "error";
    } else if (disp.indexOf("drum end soon") >= 0 || disp.indexOf("drum soon") >= 0 ||
               disp.indexOf("drum low") >= 0 || disp.indexOf("drum") >= 0 ||
               _status.drumState == 2 || _status.pjlCode == 40040 || _status.pjlCode == 10041 || _status.pjlCode == 10043 ||
               (_status.drumRemain > 0.5f && _status.drumRemain <= 10.0f)) {
        _status.drumAlert = "low";
    } else if (_status.drumRemain > 10.0f || _status.drumState == 1 || disp.indexOf("ready") >= 0 || disp.indexOf("sleep") >= 0) {
        if (_status.drumRemain < 0.0f && disp.indexOf("drum") < 0 && _status.drumState == 0 &&
            _status.pjlCode != 35079 && _status.pjlCode != 40040 && _status.pjlCode != 40041) {
            _status.drumAlert = "";
        } else if (_status.drumRemain > 10.0f || _status.drumState == 1) {
            _status.drumAlert = "";
        }
    }

    if (_status.busyPrinting) {
        _status.stateCode = PR_PRINTING;
        _status.stateKey = "printing";
        xSemaphoreGive(_statusMutex);
        return;
    }

    if (_status.busyScanning) {
        _status.stateCode = PR_SCANNING;
        _status.stateKey = "scanning";
        xSemaphoreGive(_statusMutex);
        return;
    }

    if (disp.indexOf("jam") >= 0 || disp.indexOf("ket giay") >= 0 ||
        (_status.pjlCode >= 42000 && _status.pjlCode < 45000) ||
        (_status.pjlCode >= 40022 && _status.pjlCode <= 40029)) {
        _status.stateCode = PR_PAPER_JAM;
        _status.stateKey = "paper_jam";
    } else if (disp.indexOf("cover") >= 0 || disp.indexOf("door") >= 0 || _status.pjlCode == 40021 ||
               (_status.pjlCode >= 41200 && _status.pjlCode <= 41213)) {
        _status.stateCode = PR_COVER_OPEN;
        _status.stateKey = "cover_open";
    } else if (_status.paperEmpty || disp.indexOf("no paper") >= 0 ||
               disp.indexOf("load paper") >= 0 || disp.indexOf("manual feed") >= 0 ||
               (disp.indexOf("paper") >= 0 && disp.indexOf("out") >= 0) ||
               (_status.pjlCode >= 41000 && _status.pjlCode <= 41199)) {
        _status.stateCode = PR_PAPER_EMPTY;
        _status.stateKey = "paper_empty";
    } else if (_status.tonerAlert == "replace" || _status.tonerAlert == "missing") {
        _status.stateCode = PR_REPLACE_TONER;
        _status.stateKey = "replace_toner";
    } else if (_status.tonerAlert == "empty") {
        _status.stateCode = PR_TONER_EMPTY;
        _status.stateKey = "toner_empty";
    } else if (_status.drumAlert == "replace" || _status.drumAlert == "error") {
        _status.stateCode = PR_REPLACE_DRUM;
        _status.stateKey = "replace_drum";
    } else if (_status.tonerAlert == "low") {
        _status.stateCode = PR_TONER_LOW;
        _status.stateKey = "toner_low";
    } else if (_status.drumAlert == "low") {
        _status.stateCode = PR_DRUM_LOW;
        _status.stateKey = "drum_low";
    } else if (disp.indexOf("unable") >= 0 || disp.indexOf("fuser") >= 0 || disp.indexOf("laser") >= 0 ||
               disp.indexOf("memory full") >= 0 || disp.indexOf("error") >= 0 ||
               (!_status.noError && (_status.pjlCode == 0 || _status.pjlCode == 10001 || _status.pjlCode >= 30000)) ||
               (_status.pjlCode >= 30000 && _status.pjlCode < 60000 &&
                disp.indexOf("sleep") < 0 && disp.indexOf("toner") < 0 && disp.indexOf("drum") < 0)) {
        _status.stateCode = PR_ERROR;
        _status.stateKey = "error";
    } else if (disp.indexOf("cooling") >= 0) {
        _status.stateCode = PR_COOLING;
        _status.stateKey = "cooling";
    } else if (disp.indexOf("warm") >= 0 || disp.indexOf("self") >= 0 || disp.indexOf("please wait") >= 0) {
        _status.stateCode = PR_WARMING;
        _status.stateKey = "warming";
    } else if (disp.indexOf("sleep") >= 0 || disp.indexOf("deep sleep") >= 0 || _status.pjlCode == 10003) {
        _status.stateCode = PR_SLEEP;
        _status.stateKey = "sleep";
    } else if (!_status.selected && _status.rawPortStatus != 0) {
        _status.stateCode = PR_ERROR;
        _status.stateKey = "error";
    } else {
        _status.stateCode = PR_READY;
        _status.stateKey = "ready";
    }

    xSemaphoreGive(_statusMutex);
}

void UsbBrother::_keyTransferCb(usb_transfer_t* t) {
    UsbBrother* self = static_cast<UsbBrother*>(t->context);
    if (!self) return;
    if (t->status == USB_TRANSFER_STATUS_COMPLETED && t->actual_num_bytes > 0) {
        String s;
        for (int i = 0; i < t->actual_num_bytes; i++) {
            uint8_t b = t->data_buffer[i];
            if (b >= 0x20 && b <= 0x7E) s += (char)b;
            else {
                char hx[5];
                snprintf(hx, sizeof(hx), "[%02X]", b);
                s += hx;
            }
        }
        self->_keyEventMsg = s;
        self->_keyEventPending = true;
    }
    if (!self->_closingKeyXfer && self->_devHandle &&
        t->status != USB_TRANSFER_STATUS_CANCELED &&
        t->status != USB_TRANSFER_STATUS_NO_DEVICE &&
        t->status != USB_TRANSFER_STATUS_STALL) {
        if (usb_host_transfer_submit(t) == ESP_OK) {
            return;
        }
    }
    self->_keyXferPending = false;
}

void UsbBrother::_startKeyListener() {
    if (!_devHandle || !_keyClaimed || _keyEpIn == 0 || _keyXferPending || _closingKeyXfer) return;
    uint16_t sz = _keyEpInMPS > 0 ? _keyEpInMPS : 16;
    if (!_keyXfer) {
        if (usb_host_transfer_alloc(sz, 0, &_keyXfer) != ESP_OK || !_keyXfer) return;
    }
    _keyXfer->device_handle = _devHandle;
    _keyXfer->bEndpointAddress = _keyEpIn;
    _keyXfer->num_bytes = sz;
    _keyXfer->timeout_ms = 0;
    _keyXfer->callback = _keyTransferCb;
    _keyXfer->context = this;
    _keyXferPending = true;
    esp_err_t err = usb_host_transfer_submit(_keyXfer);
    if (err == ESP_ERR_INVALID_STATE) {
        usb_host_endpoint_clear(_devHandle, _keyEpIn);
        err = usb_host_transfer_submit(_keyXfer);
    }
    if (err != ESP_OK) {
        _keyXferPending = false;
        _logUsb(String("IF2 listener submit err=") + esp_err_to_name(err));
    }
}

void UsbBrother::pollBackground() {
    _processPending();
    if (!_devHandle || !_hasPrinterIface) return;

    unsigned long now = millis();
    if (now - _lastPortStatusMs < PORT_STATUS_MS) return;

    if (xSemaphoreTakeRecursive(_usbMutex, 0) == pdTRUE) {
        bool busy = false;
        if (xSemaphoreTake(_statusMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            busy = _status.busyPrinting || _status.busyScanning;
            xSemaphoreGive(_statusMutex);
        }

        if (!busy) {
            if (_scanSessionOpen && _lastScanEndMs > 0 && (now - _lastScanEndMs >= 15000UL)) {
                uint8_t closeResp[5] = {0};
                _controlTransfer(0xC0, 0x02, 0x0002, 0, closeResp, 5, true, 1500);
                _scanSessionOpen = false;
                _lastScanEndMs = now;
                _logUsb("ADF scan session idle-closed");
            }
            _lastPortStatusMs = now;
            _fetchPortStatus();

            // Handle async IF2 Scan-Key listener events
            if (_keyEventPending) {
                _keyEventPending = false;
                String msg = _keyEventMsg;
                _logUsb(String("IF2 Scan-Key RX: ") + msg);
                if (now - _lastHwScanMs > 2500UL) {
                    _lastHwScanMs = now;
                    if (xSemaphoreTake(_statusMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                        _status.hwScanSeq++;
                        _status.hwScanButton = msg.length() > 0 ? msg : String("SCAN_BTN");
                        xSemaphoreGive(_statusMutex);
                    }
                }
            }
            if (_keyClaimed && _keyEpIn != 0 && !_keyXferPending && !_closingKeyXfer) {
                _startKeyListener();
            }

            unsigned long pollInterval = (_pjlFailStreak >= 2) ? 45000UL : 15000UL;
            if (_pjlSupported && now - _lastPjlPollMs >= pollInterval) {
                _lastPjlPollMs = now;
                _queryPjlInternal();
            }
            _updateNormalizedState();
        }
        xSemaphoreGiveRecursive(_usbMutex);
    }
}

PrinterStatus UsbBrother::getStatus() {
    PrinterStatus copy;
    if (_statusMutex && xSemaphoreTake(_statusMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        copy = _status;
        xSemaphoreGive(_statusMutex);
    }
    return copy;
}

String UsbBrother::getDeviceId() {
    return getStatus().deviceId;
}

bool UsbBrother::isReadyForPrint() {
    PrinterStatus st = getStatus();
    return st.usbConnected && st.printerFound && !st.busyScanning;
}

bool UsbBrother::isReadyForScan() {
    PrinterStatus st = getStatus();
    return st.usbConnected && st.scannerFound && !st.busyPrinting && !st.busyScanning;
}

bool UsbBrother::beginPrintSession() {
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(15000)) != pdTRUE) return false;
    if (!_devHandle || !_hasPrinterIface || _printEpOut == 0) {
        xSemaphoreGiveRecursive(_usbMutex);
        return false;
    }
    _abortPrintRequested = false;
    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status.busyPrinting = true;
        xSemaphoreGive(_statusMutex);
    }
    _updateNormalizedState();
    return true;
}

int UsbBrother::writePrintData(const uint8_t* data, size_t len) {
    if (!_devHandle || _printEpOut == 0 || _abortPrintRequested) return -1;
    if (len == 0) return 0;
    return _bulkOut(_printEpOut, _printEpOutMPS, data, len, 30000) ? (int)len : -1;
}

int UsbBrother::readPrintData(uint8_t* buf, size_t maxLen, uint32_t timeoutMs) {
    if (!_devHandle || _printEpIn == 0) return -1;
    return _bulkIn(_printEpIn, _printEpInMPS, buf, maxLen, timeoutMs);
}

void UsbBrother::endPrintSession(bool success, size_t bytesSent) {
    bool wasAborted = _abortPrintRequested;
    _abortPrintRequested = false;
    _logUsb(String("Print session ") + (wasAborted ? "ABORTED" : (success ? "OK" : "ERR")) + ", bytes=" + bytesSent);
    if (wasAborted && _devHandle && _hasPrinterIface && _printEpOut != 0) {
        static const char* abortSeq = "\x1b%-12345X\x1b" "E\x1b%-12345X\r\n";
        _bulkOut(_printEpOut, _printEpOutMPS, reinterpret_cast<const uint8_t*>(abortSeq), strlen(abortSeq), 1000);
        softResetPrinter();
    }
    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status.busyPrinting = false;
        xSemaphoreGive(_statusMutex);
    }
    _pjlFailStreak = 0;
    _lastPjlPollMs = 0; // force fresh PJL status soon
    _fetchPortStatus();
    _updateNormalizedState();
    xSemaphoreGiveRecursive(_usbMutex);
}

void UsbBrother::feedBackchannelResponse(const uint8_t* data, size_t len) {
    if (!data || len == 0) return;
    String s;
    s.reserve(len + 1);
    for (size_t i = 0; i < len; i++) {
        if (data[i] != 0) s += static_cast<char>(data[i]);
    }
    if (s.indexOf("CODE=") >= 0 || s.indexOf("DISPLAY=") >= 0 ||
        s.indexOf("LAS_") >= 0 || s.indexOf("DATA=\"") >= 0 ||
        s.indexOf("@PJL") >= 0) {
        _pjlFailStreak = 0;
        _parsePjlResponse(s);
        _updateNormalizedState();
    }
}

bool UsbBrother::requestAbortCurrentJob() {
    _abortPrintRequested = true;
    _scanCancelRequested = true;
    _logUsb("Abort requested for active print/scan job");
    return true;
}

bool UsbBrother::softResetPrinter() {
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(5000)) != pdTRUE) return false;
    if (!_devHandle || !_hasPrinterIface) {
        xSemaphoreGiveRecursive(_usbMutex);
        return false;
    }
    bool ok = _controlTransfer(
        USB_BM_REQUEST_TYPE_DIR_OUT | USB_BM_REQUEST_TYPE_TYPE_CLASS | USB_BM_REQUEST_TYPE_RECIP_INTERFACE,
        0x02, // SOFT_RESET
        0,
        _printIface,
        nullptr,
        0,
        false,
        1500
    );
    _logUsb(String("Printer SOFT_RESET: ") + (ok ? "OK" : "FAIL"));
    xSemaphoreGiveRecursive(_usbMutex);
    return ok;
}

bool UsbBrother::refreshPjlStatus() {
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(5000)) != pdTRUE) return false;
    _pjlSupported = true;
    _fetchPortStatus();
    bool ok = _queryPjlInternal();
    _updateNormalizedState();
    xSemaphoreGiveRecursive(_usbMutex);
    return ok;
}

bool UsbBrother::sendWakeSequence() {
    if (!beginPrintSession()) return false;
    const char* wake = "\x1b%-12345X@PJL\r\n@PJL INFO STATUS\r\n\x1b%-12345X";
    bool ok = writePrintData(reinterpret_cast<const uint8_t*>(wake), strlen(wake)) > 0;
    endPrintSession(ok, ok ? strlen(wake) : 0);
    return ok;
}

bool UsbBrother::startScanSession(const ScanParams& params, String& outScanInfoCsv, String& outErr) {
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(10000)) != pdTRUE) {
        outErr = "USB busy";
        return false;
    }

    if (!_devHandle || !_hasScannerIface) {
        outErr = "Scanner interface not available";
        xSemaphoreGiveRecursive(_usbMutex);
        return false;
    }

    // Respect Brother scanner 2s session teardown cooldown ONLY if previous session was closed
    if (!_scanSessionOpen) {
        unsigned long elapsed = millis() - _lastScanEndMs;
        if (_lastScanEndMs > 0 && elapsed < 2000) {
            vTaskDelay(pdMS_TO_TICKS(2000 - elapsed));
        }
    }

    if (!_scanClaimed) {
        esp_err_t err = usb_host_interface_claim(_clientHandle, _devHandle, _scanIface, 0);
        if (err != ESP_OK) {
            outErr = String("Claim scanner iface failed: ") + esp_err_to_name(err);
            xSemaphoreGiveRecursive(_usbMutex);
            return false;
        }
        _scanClaimed = true;
    }
    bool prevCancelled = _scanCancelRequested;
    _scanCancelRequested = false;

    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status.busyScanning = true;
        xSemaphoreGive(_statusMutex);
    }
    _updateNormalizedState();

    // 1. BREQ_GET_OPEN (0xC0, 0x01, wValue=0x0002, wIndex=0, len=5) — skip if continuing ADF batch
    if (!_scanSessionOpen) {
        uint8_t openResp[5] = {0};
        int actual = 0;
        bool openOk = false;
        for (int retry = 0; retry < 4; retry++) {
            if (_controlTransfer(0xC0, 0x01, 0x0002, 0, openResp, 5, true, 2000, &actual) && actual == 5) {
                if (openResp[0] == 5 && openResp[1] == 0x10 && openResp[2] == 0x01 && !(openResp[4] & 0x80)) {
                    openOk = true;
                    break;
                }
            }
            vTaskDelay(pdMS_TO_TICKS(150));
        }

        if (!openOk) {
            outErr = "Brother scanner OpenDevice failed (resp=" + String(openResp[0], HEX) + " " + String(openResp[3], HEX) + " " + String(openResp[4], HEX) + ")";
            _scanSessionOpen = false;
            endScanSession(false);
            return false;
        }
        _scanSessionOpen = true;
    } else {
        _logUsb("Continuing open ADF scan session for next page");
    }

    // 2. Drain any stale trailing 1-4 byte end-marker from a prior scan (fixes consecutive mode switches)
    if (prevCancelled) {
        const char* qCmd = "\x1BQ\n\x80";
        _bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(qCmd), 4, 1000);
    }
    {
        uint8_t drainBuf[512];
        for (int i = 0; i < 4; i++) {
            if (_bulkIn(_scanEpIn, _scanEpInMPS, drainBuf, 512, 40) <= 0) break;
        }
    }

    // 3. Map mode & resolution
    int dpi = params.dpi;
    if (dpi < 100) dpi = 100;
    if (dpi > 600) dpi = 600;

    String modeCmd = "CGRAY";
    String compCmd = (_status.pid == 0x01E7 || _status.pid == 0x01EA || !_status.duplexSupported) ? "RLENGTH" : "JPEG";
    if (params.mode == "gray") {
        modeCmd = "GRAY64";
        compCmd = "RLENGTH";
    } else if (params.mode == "bw") {
        modeCmd = "TEXT";
        compCmd = "RLENGTH";
    } else if (params.mode == "errdif") {
        modeCmd = "ERRDIF";
        compCmd = "RLENGTH";
    }
    if (params.compression == "none") compCmd = "NONE";
    else if (params.compression == "rlength") compCmd = "RLENGTH";
    else if (params.compression == "jpeg") compCmd = "JPEG";

    // 4. Send I-Command (Query scan info) with automatic Q-command reset retry if needed
    String iCmd = "\x1BI\nR=" + String(dpi) + "," + String(dpi) + "\nM=" + modeCmd + "\n\x80";
    uint8_t iBuf[512] = {0};
    int iRead = 0;
    int zlpCount = 0;
    int lastSt = 0;
    unsigned long zStart = millis();

    for (int attempt = 0; attempt < 2; attempt++) {
        if (!_bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(iCmd.c_str()), iCmd.length(), 2000)) {
            outErr = "Failed sending I-command";
            endScanSession();
            return false;
        }
        iRead = 0;
        zlpCount = 0;
        lastSt = 0;
        zStart = millis();
        uint32_t waitLimit = (attempt == 0) ? 4500UL : 6000UL;
        while ((millis() - zStart) < waitLimit) {
            uint32_t rem = waitLimit - (uint32_t)(millis() - zStart);
            iRead = _bulkIn(_scanEpIn, _scanEpInMPS, iBuf, sizeof(iBuf), rem);
            lastSt = s_lastBulkInStatus;
            if (iRead > 2 || iRead < 0) break;
            if (iRead == 0 && lastSt != 0) break;
            zlpCount++;
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        if (iRead > 2) break;
        if (attempt == 0) {
            _logUsb("I-command no resp, sending Q reset & retrying...");
            const char* qCmd = "\x1BQ\n\x80";
            _bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(qCmd), 4, 1000);
            uint8_t drainBuf[512];
            for (int d = 0; d < 6; d++) {
                if (_bulkIn(_scanEpIn, _scanEpInMPS, drainBuf, 512, 150) <= 0) break;
            }
            vTaskDelay(pdMS_TO_TICKS(200));
        }
    }
    if (iRead <= 2) {
        outErr = "No response to I-command (rc=" + String(iRead) + ", st=" + String(lastSt) + ", zlps=" + String(zlpCount) + ", ms=" + String(millis() - zStart) + ")";
        _logUsb(outErr);
        endScanSession();
        return false;
    }

    int startOff = 0;
    while (startOff < iRead && (iBuf[startOff] < '0' || iBuf[startOff] > '9')) startOff++;
    if (startOff >= iRead) startOff = 2;
    String csv;
    for (int k = startOff; k < iRead; k++) {
        if (iBuf[k] == 0) break;
        if (iBuf[k] >= 0x20 && iBuf[k] <= 0x7E) csv += static_cast<char>(iBuf[k]);
    }
    csv.trim();
    outScanInfoCsv = csv;
    _logUsb("Scan I-resp: " + csv);

    // Parse CSV: resoX,resoY,src,maxW_01mm,maxPixels,maxH_01mm,maxRaster
    int vals[7] = {dpi, dpi, 1, 2159, (int)(2159 * dpi / 254), 2970, (int)(2970 * dpi / 254)};
    int vIdx = 0;
    int pos = 0;
    while (vIdx < 7 && pos < (int)csv.length()) {
        int comma = csv.indexOf(',', pos);
        String tok = (comma >= 0) ? csv.substring(pos, comma) : csv.substring(pos);
        tok.trim();
        if (tok.length() > 0) vals[vIdx] = tok.toInt();
        vIdx++;
        if (comma < 0) break;
        pos = comma + 1;
    }

    // When ADF mode is selected, Brother MFC-7340 reports src=2 (flatbed) if ADF tray is empty
    if (params.source == "adf" && _status.adfSupported && vIdx >= 7 && vals[2] == 2) {
        _logUsb("ADF tray empty (I-resp src=2 flatbed); stopping without scanning glass");
        outErr = "ADF_EMPTY";
        endScanSession(false);
        return false;
    }

    int devResX = vals[0] > 0 ? vals[0] : dpi;
    int devResY = vals[1] > 0 ? vals[1] : dpi;
    if (devResX > 600) devResX = 600;
    if (devResY > 600) devResY = 600;

    int maxPx = vals[4] > 0 ? vals[4] : (int)(2159L * devResX / 254L);
    int maxLines = vals[6] > 0 ? vals[6] : (int)(2970L * devResY / 254L);

    // Paper area in pixels at device resolution
    int areaW = maxPx;
    int areaH = maxLines;
    if (params.paper == "A4") {
        areaW = min(maxPx, (int)(2100L * devResX / 254L));
        areaH = min(maxLines, (int)(2970L * devResY / 254L));
    } else if (params.paper == "LETTER") {
        areaW = min(maxPx, (int)(2159L * devResX / 254L));
        areaH = min(maxLines, (int)(2794L * devResY / 254L));
    }

    int brightPct = constrain(params.brightness + 50, 0, 100);
    int contrPct  = constrain(params.contrast + 50, 0, 100);

    // 5. Send X-Command (Start Scanning)
    String xCmd = "\x1BX\n"
                  "R=" + String(devResX) + "," + String(devResY) + "\n"
                  "M=" + modeCmd + "\n"
                  "C=" + compCmd + "\n"
                  "B=" + String(brightPct) + "\n"
                  "N=" + String(contrPct) + "\n"
                  "U=OFF\n"
                  "P=OFF\n";
    if (params.source == "adf" && _status.adfSupported) {
        xCmd += "D=SIN\n";
    }
    xCmd += "A=0,0," + String(areaW) + "," + String(areaH) + "\n\x80";

    if (!_bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(xCmd.c_str()), xCmd.length(), 3000)) {
        outErr = "Failed sending X-command";
        endScanSession();
        return false;
    }

    _logUsb("Scan started: " + String(devResX) + "x" + String(devResY) + " mode=" + modeCmd + " area=" + String(areaW) + "x" + String(areaH));
    outScanInfoCsv += ";area=" + String(areaW) + "x" + String(areaH) + ";mode=" + modeCmd + ";comp=" + compCmd;
    return true;
}

int UsbBrother::readScanChunk(uint8_t* buf, size_t bufSize, uint32_t timeoutMs) {
    if (!_devHandle || !_scanClaimed || !_scanSessionOpen || _scanCancelRequested) return -1;
    unsigned long startMs = millis();
    while (!_scanCancelRequested) {
        unsigned long elapsed = millis() - startMs;
        if (elapsed >= timeoutMs) return 0;
        uint32_t rem = timeoutMs - (uint32_t)elapsed;
        int n = _bulkIn(_scanEpIn, _scanEpInMPS, buf, bufSize, rem);
        if (n > 0) return n;
        if (n < 0) return -1;
        // n == 0 with s_lastBulkInStatus == 0 is a USB Zero-Length Packet (ZLP)
        // sent while Brother DCP-7060D is warming up or stepping between bands.
        if (s_lastBulkInStatus != 0) return 0;
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return -1;
}

void UsbBrother::cancelScanSession() {
    _scanCancelRequested = true;
    if (_devHandle && _scanClaimed && _scanSessionOpen && _scanEpOut != 0) {
        const char* cancelCmd = "\x1BR";
        _bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(cancelCmd), 2, 1000);
        _logUsb("Scan cancel command sent");
    }
}

void UsbBrother::endScanSession(bool keepOpenForAdf) {
    if (!keepOpenForAdf && _devHandle && _scanSessionOpen) {
        uint8_t closeResp[5] = {0};
        for (int retry = 0; retry < 3; retry++) {
            if (_controlTransfer(0xC0, 0x02, 0x0002, 0, closeResp, 5, true, 1500)) break;
        }
        _scanSessionOpen = false;
        _lastScanEndMs = millis();
        _logUsb("Scan session closed");
    } else if (keepOpenForAdf) {
        _lastScanEndMs = millis();
        _logUsb("ADF page done (session kept open)");
    }

    if (xSemaphoreTake(_statusMutex, portMAX_DELAY) == pdTRUE) {
        _status.busyScanning = false;
        xSemaphoreGive(_statusMutex);
    }
    _updateNormalizedState();
    xSemaphoreGiveRecursive(_usbMutex);
}

String UsbBrother::probeScanKeyUsb() {
    if (!_devHandle) return "NO_DEV";
    if (xSemaphoreTakeRecursive(_usbMutex, pdMS_TO_TICKS(3000)) != pdTRUE) return "BUSY";
    String out;
    out += String("keyClaimed=") + (_keyClaimed ? "1" : "0") + " keyXferPending=" + (_keyXferPending ? "1" : "0") +
           " keyEpIn=0x" + String(_keyEpIn, HEX) + " keyEpOut=0x" + String(_keyEpOut, HEX) +
           " scanEpIn=0x" + String(_scanEpIn, HEX) + " scanEpOut=0x" + String(_scanEpOut, HEX) + "\n";

    auto hexStr = [](const uint8_t* b, int n) -> String {
        String s;
        for (int i = 0; i < n; i++) {
            char hx[4]; snprintf(hx, sizeof(hx), "%02X", b[i]);
            s += hx;
            if (i + 1 < n) s += ' ';
        }
        s += " |";
        for (int i = 0; i < n; i++) s += (b[i] >= 0x20 && b[i] <= 0x7E) ? (char)b[i] : '.';
        s += "|";
        return s;
    };

    uint8_t buf[256] = {0};
    if (_scanClaimed && _scanEpIn != 0 && _scanEpOut != 0) {
        uint8_t openResp[8] = {0};
        int act = 0;
        if (_controlTransfer(0xC0, 0x01, 0x0002, 0, openResp, 5, true, 500, &act)) {
            out += "IF1 open: " + hexStr(openResp, act) + "\n";
            // Drain any stale bytes
            for (int d = 0; d < 2; d++) {
                if (_bulkIn(_scanEpIn, _scanEpInMPS, buf, sizeof(buf), 40) <= 0) break;
            }
            const char* kCmd = "\x1BK\n";
            _bulkOut(_scanEpOut, _scanEpOutMPS, reinterpret_cast<const uint8_t*>(kCmd), 3, 400);
            int kn = 0;
            unsigned long t0 = millis();
            while (millis() - t0 < 1500UL) {
                kn = _bulkIn(_scanEpIn, _scanEpInMPS, buf, sizeof(buf), 300);
                if (kn > 0 || kn < 0) break;
                if (s_lastBulkInStatus != 0) break;
                vTaskDelay(pdMS_TO_TICKS(10));
            }
            out += String("IF1 K(3B): n=") + kn + (kn > 0 ? " " + hexStr(buf, min(kn, 64)) : "") + "\n";
            _controlTransfer(0xC0, 0x02, 0x0002, 0, openResp, 5, true, 500, &act);
        }
    }
    if (_keyClaimed && _keyEpOut != 0) {
        const char* kcmds[] = {"\x1BK\n", "\x1BQ\n", "STATUS\r\n"};
        for (const char* c : kcmds) {
            bool ok = _bulkOut(_keyEpOut, _keyEpOutMPS, reinterpret_cast<const uint8_t*>(c), strlen(c), 300);
            out += String("IF2 OUT(") + (int)c[0] + "): " + (ok ? "OK" : "FAIL") + "\n";
        }
    }
    out += String("keyEventPending=") + (_keyEventPending ? "1:" + _keyEventMsg : "0") + "\n";
    xSemaphoreGiveRecursive(_usbMutex);
    return out;
}

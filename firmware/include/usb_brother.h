#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "usb/usb_host.h"

enum PrinterStateCode {
    PR_DISCONNECTED = 0,
    PR_READY,
    PR_PRINTING,
    PR_SCANNING,
    PR_SLEEP,
    PR_WARMING,
    PR_COOLING,
    PR_TONER_LOW,
    PR_TONER_EMPTY,
    PR_REPLACE_TONER,
    PR_DRUM_LOW,
    PR_REPLACE_DRUM,
    PR_PAPER_EMPTY,
    PR_COVER_OPEN,
    PR_PAPER_JAM,
    PR_ERROR
};

struct PrinterStatus {
    bool usbConnected = false;
    bool printerFound = false;
    bool scannerFound = false;
    bool duplexSupported = true;
    bool adfSupported = false;
    bool busyPrinting = false;
    bool busyScanning = false;

    uint16_t vid = 0;
    uint16_t pid = 0;
    String manufacturer;
    String model;
    String deviceId;

    // IEEE 1284 port status bits
    bool paperEmpty = false;
    bool selected = false;
    bool noError = true;
    uint8_t rawPortStatus = 0;

    // PJL telemetry
    int pjlCode = 0;
    String pjlDisplay;
    bool pjlOnline = true;
    float tonerRemain = -1.0f;  // -1 = unknown
    float drumRemain = -1.0f;   // -1 = unknown
    int drumState = 0;          // 0=unknown, 1=ok, 2=end soon, 3=replace
    long pageCount = -1;
    long drumCount = -1;
    unsigned long lastPjlOkMs = 0;

    // Supply alerts ("", "low", "empty", "replace", "missing", "error")
    String tonerAlert;
    String drumAlert;

    // Normalized state string
    PrinterStateCode stateCode = PR_DISCONNECTED;
    String stateKey = "disconnected";

    // Hardware Scan button event (from printer front panel)
    uint32_t hwScanSeq = 0;
    String hwScanButton;
};

struct ScanParams {
    int dpi = 150;              // 100, 150, 200, 300, 600
    String mode = "gray";       // "color", "gray", "bw", "errdif"
    String paper = "A4";        // "A4", "LETTER", "MAX"
    String source = "fb";       // "fb" (flatbed), "adf" (auto document feeder)
    int brightness = 0;         // -50 .. +50
    int contrast = 0;           // -50 .. +50
    String compression = "auto";
};

typedef bool (*ScanChunkCallback)(const uint8_t* data, size_t len, void* userCtx);

class UsbBrother {
public:
    UsbBrother();

    bool begin();
    void pollBackground();

    PrinterStatus getStatus();
    String getDeviceId();
    bool isReadyForPrint();
    bool isReadyForScan();

    // Printing (Interface 0)
    bool beginPrintSession();
    int writePrintData(const uint8_t* data, size_t len);
    int readPrintData(uint8_t* buf, size_t maxLen, uint32_t timeoutMs = 200);
    void endPrintSession(bool success, size_t bytesSent);

    // Control commands & hung-job abort
    bool softResetPrinter();
    bool refreshPjlStatus();
    bool sendWakeSequence();
    void feedBackchannelResponse(const uint8_t* data, size_t len);
    bool requestAbortCurrentJob();
    bool isPrintAbortRequested() const { return _abortPrintRequested; }
    bool isScanCancelled() const { return _scanCancelRequested; }

    // Scanning (Interface 1 - Brother brscan4/brscan protocol)
    bool startScanSession(const ScanParams& params, String& outScanInfoCsv, String& outErr);
    int readScanChunk(uint8_t* buf, size_t bufSize, uint32_t timeoutMs = 15000);
    void cancelScanSession();
    void endScanSession(bool keepOpenForAdf = false);

    uint16_t getScanEpInMPS() const { return _scanEpInMPS; }

    // Diagnostic ring log & hardware PHY diag
    String getRecentUsbLog();
    String getUsbDiagJson();
    String probeRawPjl(const String& customCmd = "");
    String probeScanKeyUsb();
    bool reinitRootPort();
    void prepareForReboot();

private:
    static void _daemonTask(void* arg);
    static void _clientTask(void* arg);
    static void _clientEventCb(const usb_host_client_event_msg_t* msg, void* arg);
    static void _transferCb(usb_transfer_t* transfer);

    void _handleClientEvent(const usb_host_client_event_msg_t* msg);
    void _processPending();
    void _openDevice(uint8_t devAddr);
    void _closeDevice();
    void _parseInterfaces();

    bool _controlTransfer(uint8_t bmRequestType, uint8_t bRequest,
                          uint16_t wValue, uint16_t wIndex,
                          uint8_t* dataBuf, uint16_t wLength,
                          bool isIn, uint32_t timeoutMs = 2000, int* actualOut = nullptr);
    bool _bulkOut(uint8_t ep, uint16_t mps, const uint8_t* data, size_t len, uint32_t timeoutMs = 5000);
    int _bulkIn(uint8_t ep, uint16_t mps, uint8_t* buf, size_t lenAligned, uint32_t timeoutMs = 2000);

    bool _fetchDeviceId();
    bool _fetchPortStatus();
    bool _queryPjlInternal();
    void _parsePjlResponse(const String& resp);
    void _updateNormalizedState();
    void _logUsb(const String& msg);

    // Set by the USB client task, consumed by the Arduino loop task (see _handleClientEvent)
    volatile int16_t _pendingOpenAddr = -1;
    volatile bool _pendingGone = false;

    usb_host_client_handle_t _clientHandle = nullptr;
    usb_device_handle_t _devHandle = nullptr;
    SemaphoreHandle_t _usbMutex = nullptr;
    SemaphoreHandle_t _statusMutex = nullptr;

    // Printer interface (Class 0x07)
    bool _hasPrinterIface = false;
    uint8_t _printIface = 0;
    uint8_t _printEpOut = 0;
    uint8_t _printEpIn = 0;
    uint16_t _printEpOutMPS = 64;
    uint16_t _printEpInMPS = 64;

    // Scanner interface (Class 0xFF or 0x06)
    bool _hasScannerIface = false;
    uint8_t _scanIface = 1;
    uint8_t _scanEpOut = 0;
    uint8_t _scanEpIn = 0;
    uint16_t _scanEpOutMPS = 64;
    uint16_t _scanEpInMPS = 64;
    bool _scanClaimed = false;
    bool _scanSessionOpen = false;
    volatile bool _scanCancelRequested = false;
    volatile bool _abortPrintRequested = false;
    unsigned long _lastScanEndMs = 0;

    // Secondary vendor interface (IF2: Scan-Key / control notifications)
    bool _hasKeyIface = false;
    bool _keyClaimed = false;
    uint8_t _keyIface = 2;
    uint8_t _keyEpOut = 0;
    uint8_t _keyEpIn = 0;
    uint16_t _keyEpOutMPS = 64;
    uint16_t _keyEpInMPS = 64;
    unsigned long _lastHwScanMs = 0;
    usb_transfer_t* _keyXfer = nullptr;
    volatile bool _keyXferPending = false;
    volatile bool _closingKeyXfer = false;
    volatile bool _keyEventPending = false;
    String _keyEventMsg;
    static void _keyTransferCb(usb_transfer_t* transfer);
    void _startKeyListener();

    PrinterStatus _status;
    unsigned long _lastPortStatusMs = 0;
    unsigned long _lastPjlPollMs = 0;
    bool _pjlSupported = true;
    int _pjlFailStreak = 0;

    // Ring log
    String _usbLogs[24];
    int _usbLogHead = 0;
};

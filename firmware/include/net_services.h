#pragma once

#include <Arduino.h>
#include <WebServer.h>
#include <WiFiServer.h>
#include <WiFiUdp.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "usb_brother.h"
#include "wifi_mgr.h"
#include "config.h"

#define MAX_TRACKED_CLIENTS 16

struct JobRecord {
    String type;    // "PRINT_9100", "PRINT_WEB", "PRINT_TEST", "SCAN"
    String src;
    size_t bytes;
    bool ok;
    unsigned long tsSec;
};

struct ClientInfo {
    String ip;
    String name;
    String kind;        // "desktop_app", "mobile_hub", "web_ui", "raw_9100", "api"
    String activity;    // "idle", "printing", "scanning"
    unsigned long lastSeenMs = 0;
    uint32_t jobs = 0;
    size_t bytes = 0;
};

struct ActiveJobInfo {
    bool active = false;
    String type;
    String clientIp;
    String clientName;
    size_t bytes = 0;
    unsigned long startedMs = 0;
    bool aborting = false;
};

class StatusLed;

class NetServices {
public:
    NetServices(UsbBrother& usb, WifiManager& wifi);

    void setStatusLed(StatusLed* led) { _led = led; }
    void begin();
    void loop();

    String buildStatusJson();
    String buildClientsJson();
    bool printBuiltInTestPage(bool duplex = false, const String& clientIp = "Server", const String& clientName = "Server");

private:
    static void _rawPrintTask(void* arg);
    void _handleRawPrintLoop();
    void _handleDiscoveryUdp();
    void _setupHttpRoutes();
    void _addJob(const String& type, const String& src, size_t bytes, bool ok);
    void _touchClient(const String& ip, const String& name, const String& kind,
                      const String& activity, size_t addBytes = 0, bool addJob = false);
    void _extractHttpClientMeta(String& outIp, String& outName, String& outKind);
    void _beginActiveJob(const String& type, const String& ip, const String& name);
    void _updateActiveJobBytes(size_t bytes);
    void _endActiveJob();
    void _bumpStateRev();

    UsbBrother& _usb;
    WifiManager& _wifi;
    StatusLed* _led = nullptr;
    WebServer _http{HTTP_SERVER_PORT};
    WiFiServer _rawServer{RAW_PRINT_PORT};
    WiFiUDP _udp;

    SemaphoreHandle_t _jobMutex = nullptr;
    JobRecord _jobs[MAX_JOB_HISTORY];
    int _jobHead = 0;
    int _jobsOk = 0;
    int _jobsErr = 0;

    SemaphoreHandle_t _clientMutex = nullptr;
    ClientInfo _clients[MAX_TRACKED_CLIENTS];
    ActiveJobInfo _activeJob;
    uint32_t _stateRev = 1;
    String _lastUsbSig;
    unsigned long _lastUsbSigCheckMs = 0;
    String _pcHubUrl;

    // Upload state for multipart print
    bool _uploadPrintActive = false;
    bool _uploadPrintOk = false;
    size_t _uploadPrintBytes = 0;
    String _uploadPrintIp;
    String _uploadPrintName;
    String _uploadPrintKind;
};

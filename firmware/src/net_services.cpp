#include "net_services.h"
#include "status_led.h"
#include "test_page.h"
#include "web_ui.h"
#include <Update.h>

static String jsonEscape(const String& s) {
    String out;
    out.reserve(s.length() + 8);
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '\\') out += "\\\\";
        else if (c == '\"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if ((uint8_t)c >= 0x20) out += c;
    }
    return out;
}

static String extractJsonStr(const String& body, const char* key) {
    String pat = String("\"") + key + "\"";
    int idx = body.indexOf(pat);
    if (idx < 0) return "";
    int colon = body.indexOf(':', idx + pat.length());
    if (colon < 0) return "";
    int q1 = body.indexOf('"', colon + 1);
    if (q1 < 0) return "";
    int q2 = q1 + 1;
    while (q2 < (int)body.length()) {
        if (body[q2] == '"' && body[q2 - 1] != '\\') break;
        q2++;
    }
    if (q2 >= (int)body.length()) return "";
    String val = body.substring(q1 + 1, q2);
    val.replace("\\\"", "\"");
    val.replace("\\\\", "\\");
    return val;
}

NetServices::NetServices(UsbBrother& usb, WifiManager& wifi)
    : _usb(usb), _wifi(wifi) {}

void NetServices::begin() {
    _jobMutex = xSemaphoreCreateMutex();
    _clientMutex = xSemaphoreCreateMutex();
    _rawServer.begin();
    _rawServer.setNoDelay(true);
    _udp.begin(DISCOVERY_UDP_PORT);
    _setupHttpRoutes();
    _http.begin();

    xTaskCreatePinnedToCore(_rawPrintTask, "raw_9100", 8192, this, 4, nullptr, 0);
    Serial.printf("[NET] HTTP port %d, RAW print port %d, Discovery UDP port %d\n",
                  HTTP_SERVER_PORT, RAW_PRINT_PORT, DISCOVERY_UDP_PORT);
}

void NetServices::_bumpStateRev() {
    _stateRev++;
}

void NetServices::_touchClient(const String& ip, const String& name, const String& kind,
                               const String& activity, size_t addBytes, bool addJob) {
    if (!_clientMutex || ip.length() == 0) return;
    if (xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;

    unsigned long now = millis();
    int matchIdx = -1;
    int freeIdx = -1;
    int oldestIdx = 0;
    unsigned long oldestMs = ULONG_MAX;

    for (int i = 0; i < MAX_TRACKED_CLIENTS; i++) {
        if (_clients[i].ip == ip && _clients[i].kind == kind) {
            matchIdx = i;
            break;
        }
        if (_clients[i].ip.length() == 0 && freeIdx < 0) {
            freeIdx = i;
        }
        if (_clients[i].lastSeenMs < oldestMs) {
            oldestMs = _clients[i].lastSeenMs;
            oldestIdx = i;
        }
    }

    int idx = (matchIdx >= 0) ? matchIdx : (freeIdx >= 0 ? freeIdx : oldestIdx);
    bool changed = (matchIdx < 0) ||
                   (activity.length() > 0 && _clients[idx].activity != activity) ||
                   (name.length() > 0 && _clients[idx].name != name);

    _clients[idx].ip = ip;
    if (name.length() > 0) _clients[idx].name = name;
    else if (_clients[idx].name.length() == 0) _clients[idx].name = ip;
    if (kind.length() > 0) _clients[idx].kind = kind;
    if (activity.length() > 0) _clients[idx].activity = activity;
    else if (_clients[idx].activity.length() == 0) _clients[idx].activity = "idle";
    _clients[idx].lastSeenMs = now;
    _clients[idx].bytes += addBytes;
    if (addJob) _clients[idx].jobs++;

    if (changed) _stateRev++;
    xSemaphoreGive(_clientMutex);
}

void NetServices::_extractHttpClientMeta(String& outIp, String& outName, String& outKind) {
    outIp = _http.client().remoteIP().toString();
    String hdrName = _http.hasHeader("X-Client-Name") ? _http.header("X-Client-Name") : "";
    String hdrKind = _http.hasHeader("X-Client-Kind") ? _http.header("X-Client-Kind") : "";
    String ua = _http.hasHeader("User-Agent") ? _http.header("User-Agent") : "";
    hdrName.trim();
    hdrKind.trim();

    if (hdrKind.length() > 0) {
        outKind = hdrKind;
    } else if (hdrName.indexOf("Mobile") >= 0) {
        outKind = "mobile_hub";
    } else if (hdrName.length() > 0) {
        outKind = "desktop_app";
    } else if (ua.indexOf("Mozilla") >= 0 || ua.indexOf("AppleWebKit") >= 0 || ua.indexOf("Chrome") >= 0 || ua.indexOf("Safari") >= 0) {
        outKind = "web_ui";
    } else {
        outKind = "api";
    }

    if (hdrName.length() > 0) {
        outName = hdrName;
    } else if (ua.indexOf("Android") >= 0) {
        outName = "Android (" + outIp + ")";
    } else if (ua.indexOf("iPhone") >= 0 || ua.indexOf("iPad") >= 0) {
        outName = "iOS (" + outIp + ")";
    } else if (ua.indexOf("Windows") >= 0) {
        outName = "PC Web (" + outIp + ")";
    } else if (ua.indexOf("Macintosh") >= 0) {
        outName = "Mac Web (" + outIp + ")";
    } else {
        outName = outIp;
    }
}

void NetServices::_beginActiveJob(const String& type, const String& ip, const String& name) {
    if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _activeJob.active = true;
        _activeJob.type = type;
        _activeJob.clientIp = ip;
        _activeJob.clientName = name.length() > 0 ? name : ip;
        _activeJob.bytes = 0;
        _activeJob.startedMs = millis();
        _activeJob.aborting = false;
        _stateRev++;
        xSemaphoreGive(_clientMutex);
    }
}

void NetServices::_updateActiveJobBytes(size_t bytes) {
    if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        if (_activeJob.active) _activeJob.bytes = bytes;
        xSemaphoreGive(_clientMutex);
    }
}

void NetServices::_endActiveJob() {
    if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _activeJob = ActiveJobInfo();
        _stateRev++;
        xSemaphoreGive(_clientMutex);
    }
}

String NetServices::buildClientsJson() {
    String out = "[";
    if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        unsigned long now = millis();
        bool first = true;
        for (int i = 0; i < MAX_TRACKED_CLIENTS; i++) {
            if (_clients[i].ip.length() == 0) continue;
            unsigned long ageSec = (now >= _clients[i].lastSeenMs) ? ((now - _clients[i].lastSeenMs) / 1000) : 0;
            if (ageSec > 180 && _clients[i].activity == "idle") continue;
            if (!first) out += ",";
            first = false;
            out += "{\"ip\":\"" + jsonEscape(_clients[i].ip) + "\",";
            out += "\"name\":\"" + jsonEscape(_clients[i].name) + "\",";
            out += "\"kind\":\"" + jsonEscape(_clients[i].kind) + "\",";
            out += "\"activity\":\"" + jsonEscape(_clients[i].activity) + "\",";
            out += "\"last_seen_s\":" + String(ageSec) + ",";
            out += "\"jobs\":" + String(_clients[i].jobs) + ",";
            out += "\"bytes\":" + String(_clients[i].bytes) + "}";
        }
        xSemaphoreGive(_clientMutex);
    }
    out += "]";
    return out;
}

void NetServices::_addJob(const String& type, const String& src, size_t bytes, bool ok) {
    if (_jobMutex && xSemaphoreTake(_jobMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _jobs[_jobHead] = { type, src, bytes, ok, millis() / 1000 };
        _jobHead = (_jobHead + 1) % MAX_JOB_HISTORY;
        if (ok) _jobsOk++; else _jobsErr++;
        _stateRev++;
        xSemaphoreGive(_jobMutex);
    }
}

void NetServices::_rawPrintTask(void* arg) {
    static_cast<NetServices*>(arg)->_handleRawPrintLoop();
}

void NetServices::_handleRawPrintLoop() {
    const size_t BUF_SZ = 32768;
    uint8_t* buf = static_cast<uint8_t*>(ps_malloc(BUF_SZ));
    if (!buf) buf = static_cast<uint8_t*>(malloc(8192));
    size_t cap = buf ? (psramFound() ? BUF_SZ : 8192) : 0;

#if RAW_BACKCHANNEL
    uint8_t backBuf[512];
#endif

    while (true) {
        WiFiClient client = _rawServer.accept();
        if (!client) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        String remoteIp = client.remoteIP().toString();
        String clientLabel = remoteIp + " (Port 9100)";
        Serial.printf("[9100] Print client connected: %s\n", remoteIp.c_str());

        if (!buf || !_usb.beginPrintSession()) {
            Serial.println("[9100] Printer busy or unavailable");
            client.stop();
            _addJob("PRINT_9100", clientLabel, 0, false);
            continue;
        }

        _touchClient(remoteIp, clientLabel, "raw_9100", "printing");
        _beginActiveJob("PRINT_9100", remoteIp, clientLabel);

        size_t totalBytes = 0;
        bool ok = true;
        unsigned long lastDataMs = millis();

        while (client.connected() || client.available() > 0) {
            if (_usb.isPrintAbortRequested()) {
                ok = false;
                break;
            }
            int avail = client.available();
            if (avail > 0) {
                int toRead = min((int)cap, avail);
                int got = client.read(buf, toRead);
                if (got > 0) {
                    lastDataMs = millis();
                    if (_usb.writePrintData(buf, got) < 0) {
                        ok = false;
                        break;
                    }
                    totalBytes += got;
                    _updateActiveJobBytes(totalBytes);
                }
            } else {
#if RAW_BACKCHANNEL
                int backLen = _usb.readPrintData(backBuf, sizeof(backBuf), 20);
                if (backLen > 0) {
                    _usb.feedBackchannelResponse(backBuf, backLen);
                    if (client.connected()) {
                        client.write(backBuf, backLen);
                    }
                }
#endif
                if (!client.connected()) break;
                // Never hold the printer hostage: idle timeout with or without data.
                unsigned long idleMs = millis() - lastDataMs;
                if ((totalBytes > 0 && idleMs > 12000) || (totalBytes == 0 && idleMs > 20000)) {
                    ok = (totalBytes > 0);
                    break;
                }
                vTaskDelay(pdMS_TO_TICKS(5));
            }
        }

        client.stop();
        _usb.endPrintSession(ok, totalBytes);
        _endActiveJob();
        _touchClient(remoteIp, clientLabel, "raw_9100", "idle", totalBytes, true);
        _addJob("PRINT_9100", clientLabel, totalBytes, ok);
        Serial.printf("[9100] Done: %u bytes, ok=%d\n", (unsigned)totalBytes, ok ? 1 : 0);
    }
}

void NetServices::_handleDiscoveryUdp() {
    int pktLen = _udp.parsePacket();
    if (pktLen <= 0) return;

    char req[64] = {0};
    int r = _udp.read(req, sizeof(req) - 1);
    if (r <= 0) return;

    if (String(req).indexOf("DISCOVER_BROTHER_SERVER") >= 0) {
        PrinterStatus st = _usb.getStatus();
        String ip = _wifi.isStaConnected() ? _wifi.getStaIp() : _wifi.getApIp();
        String reply = "{";
        reply += "\"name\":\"" + String(FW_NAME) + "\",";
        reply += "\"version\":\"" + String(FW_VERSION) + "\",";
        reply += "\"hostname\":\"" + jsonEscape(_wifi.getHostname()) + ".local\",";
        reply += "\"ip\":\"" + ip + "\",";
        reply += "\"port\":" + String(HTTP_SERVER_PORT) + ",";
        reply += "\"raw_port\":" + String(RAW_PRINT_PORT) + ",";
        reply += "\"model\":\"" + jsonEscape(st.model) + "\",";
        reply += "\"state\":\"" + st.stateKey + "\",";
        reply += "\"usb_connected\":" + String(st.usbConnected ? "true" : "false");
        reply += "}";
        _udp.beginPacket(_udp.remoteIP(), _udp.remotePort());
        _udp.write(reinterpret_cast<const uint8_t*>(reply.c_str()), reply.length());
        _udp.endPacket();
    }
}

String NetServices::buildStatusJson() {
    PrinterStatus st = _usb.getStatus();
    char vidHex[8], pidHex[8];
    snprintf(vidHex, sizeof(vidHex), "0x%04X", st.vid);
    snprintf(pidHex, sizeof(pidHex), "0x%04X", st.pid);

    ActiveJobInfo jobSnap;
    if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        jobSnap = _activeJob;
        xSemaphoreGive(_clientMutex);
    }
    unsigned long elapsedS = (jobSnap.active && millis() >= jobSnap.startedMs) ? ((millis() - jobSnap.startedMs) / 1000) : 0;

    String j = "{";
    j += "\"fw_name\":\"" + String(FW_NAME) + "\",";
    j += "\"fw_version\":\"" + String(FW_VERSION) + "\",";
    j += "\"state_rev\":" + String(_stateRev) + ",";
    j += "\"usb_connected\":" + String(st.usbConnected ? "true" : "false") + ",";
    j += "\"printer_found\":" + String(st.printerFound ? "true" : "false") + ",";
    j += "\"scanner_found\":" + String(st.scannerFound ? "true" : "false") + ",";
    j += "\"vid\":\"" + String(vidHex) + "\",";
    j += "\"pid\":\"" + String(pidHex) + "\",";
    j += "\"model\":\"" + jsonEscape(st.model) + "\",";
    j += "\"device_id\":\"" + jsonEscape(st.deviceId) + "\",";
    j += "\"state_key\":\"" + st.stateKey + "\",";
    j += "\"pjl_code\":" + String(st.pjlCode) + ",";
    j += "\"pjl_online\":" + String(st.pjlOnline ? "true" : "false") + ",";
    j += "\"display\":\"" + jsonEscape(st.pjlDisplay) + "\",";
    j += "\"paper_empty\":" + String(st.paperEmpty ? "true" : "false") + ",";
    j += "\"selected\":" + String(st.selected ? "true" : "false") + ",";
    j += "\"no_error\":" + String(st.noError ? "true" : "false") + ",";
    j += "\"port_status\":" + String(st.rawPortStatus) + ",";
    j += "\"toner_remain\":" + String(st.tonerRemain, 1) + ",";
    j += "\"drum_remain\":" + String(st.drumRemain, 1) + ",";
    j += "\"drum_state\":" + String(st.drumState) + ",";
    j += "\"toner_alert\":\"" + jsonEscape(st.tonerAlert) + "\",";
    j += "\"drum_alert\":\"" + jsonEscape(st.drumAlert) + "\",";
    j += "\"page_count\":" + String(st.pageCount) + ",";
    j += "\"drum_count\":" + String(st.drumCount) + ",";
    j += "\"duplex_supported\":" + String(st.duplexSupported ? "true" : "false") + ",";
    j += "\"adf_supported\":" + String(st.adfSupported ? "true" : "false") + ",";
    j += "\"hw_scan_seq\":" + String(st.hwScanSeq) + ",";
    j += "\"hw_scan_button\":\"" + jsonEscape(st.hwScanButton) + "\",";
    j += "\"led_mode\":\"" + String(_led ? StatusLed::modeName(_led->getCurrentMode()) : "orange") + "\",";
    j += "\"led_pin\":" + String(RGB_LED_PIN) + ",";
    j += "\"active_job\":{\"active\":" + String(jobSnap.active ? "true" : "false") +
         ",\"type\":\"" + jsonEscape(jobSnap.type) + "\"" +
         ",\"client_ip\":\"" + jsonEscape(jobSnap.clientIp) + "\"" +
         ",\"client_name\":\"" + jsonEscape(jobSnap.clientName) + "\"" +
         ",\"bytes\":" + String(jobSnap.bytes) +
         ",\"elapsed_s\":" + String(elapsedS) +
         ",\"aborting\":" + String(jobSnap.aborting ? "true" : "false") + "},";
    j += "\"clients\":" + buildClientsJson() + ",";
    j += "\"pc_hub_url\":\"" + jsonEscape(_pcHubUrl) + "\",";
    j += "\"wifi_connected\":" + String(_wifi.isStaConnected() ? "true" : "false") + ",";
    j += "\"ap_active\":" + String(_wifi.isApActive() ? "true" : "false") + ",";
    j += "\"ssid\":\"" + jsonEscape(_wifi.getSsid()) + "\",";
    j += "\"ap_ssid\":\"" + jsonEscape(_wifi.getApSsid()) + "\",";
    j += "\"ip\":\"" + _wifi.getStaIp() + "\",";
    j += "\"ap_ip\":\"" + _wifi.getApIp() + "\",";
    j += "\"rssi\":" + String(_wifi.getRssi()) + ",";
    j += "\"hostname\":\"" + jsonEscape(_wifi.getHostname()) + "\",";
    j += "\"free_heap\":" + String(ESP.getFreeHeap()) + ",";
    j += "\"free_psram\":" + String(ESP.getFreePsram()) + ",";
    j += "\"uptime_s\":" + String(millis() / 1000) + ",";
    j += "\"jobs_ok\":" + String(_jobsOk) + ",";
    j += "\"jobs_err\":" + String(_jobsErr) + ",";
    j += "\"usb_diag\":" + _usb.getUsbDiagJson() + ",";
    j += "\"usb_log\":\"" + jsonEscape(_usb.getRecentUsbLog()) + "\"";
    j += "}";
    return j;
}

bool NetServices::printBuiltInTestPage(bool duplex, const String& clientIp, const String& clientName) {
    if (!_usb.beginPrintSession()) return false;

    String jobType = duplex ? "PRINT_TEST_2S" : "PRINT_TEST";
    _beginActiveJob(jobType, clientIp, clientName);

    size_t sent = 0;
    bool ok = printSampleStyleTestPage(_usb, _wifi, duplex, (uint32_t)_jobsOk, sent);
    _updateActiveJobBytes(sent);

    _usb.endPrintSession(ok, sent);
    _endActiveJob();
    _addJob(jobType, clientName, sent, ok);
    return ok;
}

void NetServices::_setupHttpRoutes() {
    static const char* hdrKeys[] = {"X-Client-Name", "X-Client-Kind", "User-Agent", "X-Hub-Url"};
    _http.collectHeaders(hdrKeys, 4);

    auto sendCors = [this]() {
        _http.sendHeader("Access-Control-Allow-Origin", "*");
        _http.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        _http.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-Client-Name, X-Client-Kind");
    };

    _http.on("/", HTTP_GET, [this]() {
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        _touchClient(ip, name, kind, "");
        _http.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
    });

    // Captive portal redirects
    auto captiveRedirect = [this]() {
        if (_wifi.isApActive()) {
            _http.sendHeader("Location", String("http://") + _wifi.getApIp() + "/", true);
            _http.send(302, "text/plain", "");
        } else {
            _http.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
        }
    };
    _http.on("/generate_204", HTTP_GET, captiveRedirect);
    _http.on("/hotspot-detect.html", HTTP_GET, captiveRedirect);
    _http.on("/fwlink", HTTP_GET, captiveRedirect);

    _http.on("/api/status", HTTP_GET, [this, sendCors]() {
        sendCors();
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        if (_http.hasHeader("X-Hub-Url")) {
            String h = _http.header("X-Hub-Url");
            if (h.startsWith("http://") || h.startsWith("https://")) _pcHubUrl = h;
        }
        _touchClient(ip, name, kind, "");
        _http.send(200, "application/json", buildStatusJson());
    });

    _http.on("/api/clients", HTTP_GET, [this, sendCors]() {
        sendCors();
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        _touchClient(ip, name, kind, "");
        _http.send(200, "application/json", buildClientsJson());
    });

    _http.on("/api/job/abort", HTTP_POST, [this, sendCors]() {
        sendCors();
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        _touchClient(ip, name, kind, "");
        if (_clientMutex && xSemaphoreTake(_clientMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (_activeJob.active) _activeJob.aborting = true;
            _stateRev++;
            xSemaphoreGive(_clientMutex);
        }
        bool hadUpload = _uploadPrintActive;
        if (_uploadPrintActive) {
            _uploadPrintOk = false;
        }
        bool ok = _usb.requestAbortCurrentJob();
        _http.send(200, "application/json",
                   String("{\"ok\":") + (ok ? "true" : "false") + ",\"upload_aborted\":" + (hadUpload ? "true" : "false") + "}");
    });

    _http.on("/api/usb/diag", HTTP_GET, [this, sendCors]() {
        sendCors();
        _http.send(200, "application/json", _usb.getUsbDiagJson());
    });

    _http.on("/api/usb/pjl_probe", HTTP_GET, [this, sendCors]() {
        sendCors();
        String cmd = _http.hasArg("cmd") ? _http.arg("cmd") : "";
        _http.send(200, "text/plain", _usb.probeRawPjl(cmd));
    });

    _http.on("/api/usb/probe_key", HTTP_GET, [this, sendCors]() {
        sendCors();
        _http.send(200, "text/plain", _usb.probeScanKeyUsb());
    });

    _http.on("/api/usb/reinit", HTTP_POST, [this, sendCors]() {
        sendCors();
        bool ok = _usb.reinitRootPort();
        _http.send(200, "application/json", String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });

    _http.on("/api/status/refresh", HTTP_POST, [this, sendCors]() {
        sendCors();
        bool ok = _usb.refreshPjlStatus();
        _http.send(200, "application/json", String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });

    _http.on("/api/jobs", HTTP_GET, [this, sendCors]() {
        sendCors();
        String out = "[";
        if (_jobMutex && xSemaphoreTake(_jobMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            bool first = true;
            for (int i = MAX_JOB_HISTORY - 1; i >= 0; i--) {
                int idx = (_jobHead + i) % MAX_JOB_HISTORY;
                if (_jobs[idx].type.length() == 0) continue;
                if (!first) out += ",";
                first = false;
                out += "{\"type\":\"" + _jobs[idx].type + "\",";
                out += "\"src\":\"" + jsonEscape(_jobs[idx].src) + "\",";
                out += "\"bytes\":" + String(_jobs[idx].bytes) + ",";
                out += "\"ok\":" + String(_jobs[idx].ok ? "true" : "false") + ",";
                out += "\"ts\":" + String(_jobs[idx].tsSec) + "}";
            }
            xSemaphoreGive(_jobMutex);
        }
        out += "]";
        _http.send(200, "application/json", out);
    });

    _http.on("/api/wifi/scan", HTTP_GET, [this, sendCors]() {
        sendCors();
        _http.send(200, "application/json", _wifi.scanNetworksJson());
    });

    _http.on("/api/wifi/connect", HTTP_POST, [this, sendCors]() {
        sendCors();
        String body = _http.arg("plain");
        String ssid = extractJsonStr(body, "ssid");
        String pass = extractJsonStr(body, "password");
        String host = extractJsonStr(body, "hostname");
        if (ssid.length() == 0) {
            _http.send(400, "application/json", "{\"ok\":false,\"error\":\"Missing SSID\"}");
            return;
        }
        if (host.length() > 0) _wifi.setHostname(host);
        bool ok = _wifi.connectSta(ssid, pass, 15000);
        String resp = String("{\"ok\":") + (ok ? "true" : "false") + ",\"ip\":\"" + _wifi.getStaIp() + "\"}";
        _http.send(200, "application/json", resp);
    });

    _http.on("/api/wifi/reset", HTTP_POST, [this, sendCors]() {
        sendCors();
        _wifi.resetCredentials();
        _http.send(200, "application/json", "{\"ok\":true}");
    });

    _http.on("/api/printer/reset", HTTP_POST, [this, sendCors]() {
        sendCors();
        bool ok = _usb.softResetPrinter();
        _http.send(200, "application/json", String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });

    _http.on("/api/printer/wake", HTTP_POST, [this, sendCors]() {
        sendCors();
        bool ok = _usb.sendWakeSequence();
        _http.send(200, "application/json", String("{\"ok\":") + (ok ? "true" : "false") + "}");
    });

    _http.on("/api/print/test", HTTP_POST, [this, sendCors]() {
        sendCors();
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        bool duplex = (_http.hasArg("duplex") && (_http.arg("duplex") == "1" || _http.arg("duplex") == "true")) ||
                      (_http.arg("plain").indexOf("\"duplex\":true") >= 0);
        _touchClient(ip, name, kind, "printing");
        bool ok = printBuiltInTestPage(duplex, ip, name);
        _touchClient(ip, name, kind, "idle", 0, ok);
        _http.send(ok ? 200 : 503, "application/json",
                   ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Printer busy or disconnected\"}");
    });

    _http.on("/api/print/raw", HTTP_POST, [this, sendCors]() {
        sendCors();
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        String payload = _http.arg("plain");
        if (payload.length() == 0) {
            _http.send(400, "application/json", "{\"ok\":false,\"error\":\"Empty body\"}");
            return;
        }
        if (!_usb.beginPrintSession()) {
            _http.send(503, "application/json", "{\"ok\":false,\"error\":\"Printer busy or disconnected\"}");
            return;
        }
        _touchClient(ip, name, kind, "printing");
        _beginActiveJob("PRINT_RAW", ip, name);
        int sent = _usb.writePrintData(reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length());
        bool ok = (sent == (int)payload.length()) && !_usb.isPrintAbortRequested();
        _usb.endPrintSession(ok, sent > 0 ? sent : 0);
        _endActiveJob();
        _touchClient(ip, name, kind, "idle", sent > 0 ? sent : 0, true);
        _addJob("PRINT_RAW", name, sent > 0 ? sent : 0, ok);
        _http.send(ok ? 200 : 500, "application/json",
                   String("{\"ok\":") + (ok ? "true" : "false") + ",\"bytes\":" + String(sent) + "}");
    });

    // Streaming multipart print upload (supports multi-MB PJL/HBP print jobs!)
    _http.on("/api/print/upload", HTTP_POST,
        [this, sendCors]() {
            sendCors();
            bool ok = _uploadPrintActive && _uploadPrintOk && !_usb.isPrintAbortRequested();
            size_t bytes = _uploadPrintBytes;
            if (_uploadPrintActive) {
                _usb.endPrintSession(ok, bytes);
                _endActiveJob();
                _touchClient(_uploadPrintIp, _uploadPrintName, _uploadPrintKind, "idle", bytes, true);
                _addJob("PRINT_WEB", _uploadPrintName, bytes, ok);
                _uploadPrintActive = false;
            }
            _http.send(ok ? 200 : 503, "application/json",
                       String("{\"ok\":") + (ok ? "true" : "false") + ",\"bytes\":" + String(bytes) + "}");
        },
        [this]() {
            HTTPUpload& up = _http.upload();
            if (up.status == UPLOAD_FILE_START) {
                _uploadPrintBytes = 0;
                _extractHttpClientMeta(_uploadPrintIp, _uploadPrintName, _uploadPrintKind);
                _uploadPrintActive = _usb.beginPrintSession();
                _uploadPrintOk = _uploadPrintActive;
                if (_uploadPrintActive) {
                    _touchClient(_uploadPrintIp, _uploadPrintName, _uploadPrintKind, "printing");
                    _beginActiveJob("PRINT_WEB", _uploadPrintIp, _uploadPrintName);
                }
            } else if (up.status == UPLOAD_FILE_WRITE) {
                if (_uploadPrintActive && _uploadPrintOk && up.currentSize > 0) {
                    if (_usb.isPrintAbortRequested() || _usb.writePrintData(up.buf, up.currentSize) < 0) {
                        _uploadPrintOk = false;
                    } else {
                        _uploadPrintBytes += up.currentSize;
                        _updateActiveJobBytes(_uploadPrintBytes);
                    }
                }
            } else if (up.status == UPLOAD_FILE_ABORTED) {
                if (_uploadPrintActive) {
                    _usb.endPrintSession(false, _uploadPrintBytes);
                    _endActiveJob();
                    _touchClient(_uploadPrintIp, _uploadPrintName, _uploadPrintKind, "idle", _uploadPrintBytes, true);
                    _addJob("PRINT_WEB", _uploadPrintName, _uploadPrintBytes, false);
                    _uploadPrintActive = false;
                }
            }
        }
    );

    // Streaming Brother Scanner endpoint (supports Flatbed and ADF)
    _http.on("/api/scan", HTTP_GET, [this, sendCors]() {
        String ip, name, kind;
        _extractHttpClientMeta(ip, name, kind);
        ScanParams p;
        if (_http.hasArg("dpi")) p.dpi = _http.arg("dpi").toInt();
        if (_http.hasArg("mode")) p.mode = _http.arg("mode");
        if (_http.hasArg("paper")) p.paper = _http.arg("paper");
        if (_http.hasArg("source")) p.source = _http.arg("source");
        if (_http.hasArg("brightness")) p.brightness = _http.arg("brightness").toInt();
        if (_http.hasArg("contrast")) p.contrast = _http.arg("contrast").toInt();
        if (_http.hasArg("comp")) p.compression = _http.arg("comp");

        String scanInfo, errMsg;
        if (!_usb.startScanSession(p, scanInfo, errMsg)) {
            sendCors();
            if (errMsg == "ADF_EMPTY") {
                _http.sendHeader("X-Brother-Scan-Status", "ADF_EMPTY");
                _http.send(204, "text/plain", "");
                return;
            }
            _http.send(503, "text/plain", errMsg);
            _addJob("SCAN", name, 0, false);
            return;
        }

        _touchClient(ip, name, kind, "scanning");
        _beginActiveJob("SCAN", ip, name);

        const size_t CHUNK_SZ = 7680; // 120 x 64B MPS (within ESP32-S3 8128B USB Host limit)
        const size_t SEND_BUF_SZ = 24576;
        uint8_t* buf = static_cast<uint8_t*>(ps_malloc(SEND_BUF_SZ));
        if (!buf) buf = static_cast<uint8_t*>(malloc(CHUNK_SZ));
        size_t bufCap = buf ? (psramFound() ? SEND_BUF_SZ : CHUNK_SZ) : 0;

        int firstN = buf ? _usb.readScanChunk(buf, CHUNK_SZ, 18000) : -1;
        bool isEmptyAdf = (p.source == "adf") && (firstN <= 0 || (firstN <= 4 && buf[0] >= 0x80));
        if (isEmptyAdf) {
            uint8_t b0 = (firstN > 0 && buf) ? buf[0] : 0;
            uint8_t b1 = (firstN > 1 && buf) ? buf[1] : 0;
            Serial.printf("[ADF] Empty/End firstN=%d b0=0x%02X b1=0x%02X\n", firstN, b0, b1);
            if (buf) free(buf);
            _usb.endScanSession(false);
            _endActiveJob();
            _touchClient(ip, name, kind, "idle", 0, false);
            sendCors();
            _http.sendHeader("X-Brother-Scan-Status", "ADF_EMPTY");
            _http.send(204, "text/plain", "");
            return;
        }

        _http.sendHeader("Access-Control-Allow-Origin", "*");
        _http.sendHeader("Access-Control-Expose-Headers", "X-Brother-Scan-Info, X-Brother-Scan-Status");
        _http.sendHeader("X-Brother-Scan-Info", scanInfo);
        _http.sendHeader("Cache-Control", "no-store");
        _http.client().setNoDelay(true);
        _http.client().setTimeout(15000);
        _http.setContentLength(CONTENT_LENGTH_UNKNOWN);
        _http.send(200, "application/octet-stream", "");

        size_t totalBytes = 0;
        bool aborted = false;

        if (buf && firstN > 0) {
            size_t fill = (size_t)firstN;
            totalBytes += fill;
            bool eofSeen = (firstN < 64 && buf[firstN - 1] == 0x80);

            while (!eofSeen && _http.client().connected() && !_usb.isScanCancelled()) {
                if (fill + CHUNK_SZ > bufCap) {
                    _http.sendContent(reinterpret_cast<const char*>(buf), fill);
                    _updateActiveJobBytes(totalBytes);
                    fill = 0;
                }
                int n = _usb.readScanChunk(buf + fill, CHUNK_SZ, 7000);
                if (n > 0) {
                    fill += (size_t)n;
                    totalBytes += (size_t)n;
                    if (n < 64 && buf[fill - 1] == 0x80) {
                        eofSeen = true;
                        break;
                    }
                    if (fill >= 16384) {
                        _http.sendContent(reinterpret_cast<const char*>(buf), fill);
                        _updateActiveJobBytes(totalBytes);
                        fill = 0;
                    }
                } else {
                    break;
                }
            }
            if (fill > 0 && _http.client().connected() && !_usb.isScanCancelled()) {
                _http.sendContent(reinterpret_cast<const char*>(buf), fill);
                _updateActiveJobBytes(totalBytes);
            }
            if (!_http.client().connected() || _usb.isScanCancelled()) aborted = true;
            free(buf);
        } else {
            if (buf) free(buf);
        }

        _http.sendContent("", 0);
        if (aborted) _usb.cancelScanSession();
        bool keepAdf = (p.source == "adf") && !aborted && totalBytes > 0;
        _usb.endScanSession(keepAdf);
        _endActiveJob();
        _touchClient(ip, name, kind, "idle", totalBytes, true);
        _addJob("SCAN", name, totalBytes, totalBytes > 0 && !aborted);
    });

    _http.on("/api/scan/cancel", HTTP_POST, [this, sendCors]() {
        sendCors();
        _usb.cancelScanSession();
        _http.send(200, "application/json", "{\"ok\":true}");
    });

    // Firmware OTA update
    _http.on("/api/ota", HTTP_POST,
        [this, sendCors]() {
            sendCors();
            bool ok = !Update.hasError() && Update.isFinished();
            String errStr = Update.errorString();
            _http.send(ok ? 200 : 500, "application/json",
                       ok ? "{\"ok\":true}" : ("{\"ok\":false,\"error\":\"" + jsonEscape(errStr) + "\"}"));
            if (ok) {
                delay(300);
                _usb.prepareForReboot();
                ESP.restart();
            }
        },
        [this]() {
            HTTPUpload& up = _http.upload();
            if (up.status == UPLOAD_FILE_START) {
                if (Update.isRunning()) Update.abort();
                Update.clearError();
                Update.begin(UPDATE_SIZE_UNKNOWN);
            } else if (up.status == UPLOAD_FILE_WRITE) {
                if (Update.isRunning()) Update.write(up.buf, up.currentSize);
            } else if (up.status == UPLOAD_FILE_END) {
                if (Update.isRunning()) Update.end(true);
            } else if (up.status == UPLOAD_FILE_ABORTED) {
                Update.abort();
            }
        }
    );

    _http.on("/api/reboot", HTTP_POST, [this, sendCors]() {
        sendCors();
        _http.send(200, "application/json", "{\"ok\":true}");
        delay(200);
        _usb.prepareForReboot();
        ESP.restart();
    });

    _http.onNotFound([this, captiveRedirect]() {
        if (_wifi.isApActive()) captiveRedirect();
        else _http.send(404, "text/plain", "Not found");
    });
}

void NetServices::loop() {
    _http.handleClient();
    _handleDiscoveryUdp();
    unsigned long now = millis();
    if (now - _lastUsbSigCheckMs >= 1000) {
        _lastUsbSigCheckMs = now;
        PrinterStatus st = _usb.getStatus();
        String sig = st.stateKey + "|" + String(st.pjlCode) + "|" + st.pjlDisplay + "|" +
                     String(st.paperEmpty ? 1 : 0) + String(st.noError ? 1 : 0) + String(st.selected ? 1 : 0) + "|" +
                     String((int)st.tonerRemain) + "|" + String((int)st.drumRemain);
        if (sig != _lastUsbSig) {
            if (_lastUsbSig.length() > 0) _stateRev++;
            _lastUsbSig = sig;
        }
    }
}

#include "wifi_mgr.h"
#include "config.h"
#include <ESPmDNS.h>

void WifiManager::begin() {
    _prefs.begin("br_wifi", false);
    _ssid = _prefs.getString("ssid", "");
    _password = _prefs.getString("pass", "");
    _hostname = _prefs.getString("host", DEFAULT_HOSTNAME);
    if (_hostname.length() == 0 || _hostname == "brother-7060d") {
        _hostname = DEFAULT_HOSTNAME;
        _prefs.putString("host", _hostname);
    }

    uint64_t chipid = ESP.getEfuseMac();
    char suffix[8];
    snprintf(suffix, sizeof(suffix), "%04X", (uint16_t)(chipid >> 32));
    _apSsid = String(AP_SSID_PREFIX) + "-" + suffix;

    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);
    WiFi.setHostname(_hostname.c_str());

    if (_ssid.length() > 0) {
        Serial.printf("[WiFi] Connecting to saved SSID: %s\n", _ssid.c_str());
        if (connectSta(_ssid, _password, 12000)) {
            Serial.printf("[WiFi] Connected! STA IP: %s | AP IP: %s\n",
                          WiFi.localIP().toString().c_str(),
                          WiFi.softAPIP().toString().c_str());
            return;
        }
        Serial.println("[WiFi] Saved SSID connection failed, keeping AP active...");
    } else {
        Serial.println("[WiFi] Starting Printer AP mode...");
    }

    startApPortal();
}

bool WifiManager::connectSta(const String& ssid, const String& password, uint32_t timeoutMs) {
    _ssid = ssid;
    _password = password;
    _prefs.putString("ssid", _ssid);
    _prefs.putString("pass", _password);

    // Keep AP active alongside STA (AP+STA mode) so phones/PCs can always connect to Printer AP
    startApPortal();
    WiFi.setHostname(_hostname.c_str());
    WiFi.begin(_ssid.c_str(), _password.c_str());

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start < timeoutMs)) {
        delay(250);
    }

    if (WiFi.status() == WL_CONNECTED) {
        MDNS.end();
        if (MDNS.begin(_hostname.c_str())) {
            MDNS.addService("pdl-datastream", "tcp", RAW_PRINT_PORT);
            MDNS.addService("http", "tcp", HTTP_SERVER_PORT);
            Serial.printf("[mDNS] http://%s.local\n", _hostname.c_str());
        }
        return true;
    }

    return false;
}

void WifiManager::startApPortal() {
    if (_apActive) return;
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);
    if (strlen(AP_PASSWORD) > 0) {
        WiFi.softAP(_apSsid.c_str(), AP_PASSWORD);
    } else {
        WiFi.softAP(_apSsid.c_str());
    }
    _dnsServer.start(53, "*", WiFi.softAPIP());
    _apActive = true;
    Serial.printf("[WiFi] AP active: %s -> http://%s\n", _apSsid.c_str(), WiFi.softAPIP().toString().c_str());
}

void WifiManager::resetCredentials() {
    _ssid = "";
    _password = "";
    _prefs.remove("ssid");
    _prefs.remove("pass");
    WiFi.disconnect(true, true);
    startApPortal();
}

void WifiManager::setHostname(const String& hostname) {
    String clean = hostname;
    clean.trim();
    clean.toLowerCase();
    if (clean.length() < 2) return;
    _hostname = clean;
    _prefs.putString("host", _hostname);
    WiFi.setHostname(_hostname.c_str());
    if (WiFi.status() == WL_CONNECTED) {
        MDNS.end();
        if (MDNS.begin(_hostname.c_str())) {
            MDNS.addService("pdl-datastream", "tcp", RAW_PRINT_PORT);
            MDNS.addService("http", "tcp", HTTP_SERVER_PORT);
        }
    }
}

void WifiManager::loop() {
    if (_apActive) {
        _dnsServer.processNextRequest();
    }

    // Periodic STA reconnect if credentials exist and WiFi dropped
    if (_ssid.length() > 0 && WiFi.status() != WL_CONNECTED) {
        unsigned long now = millis();
        if (now - _lastReconnectMs > 20000) {
            _lastReconnectMs = now;
            Serial.printf("[WiFi] Attempting reconnect to %s...\n", _ssid.c_str());
            WiFi.begin(_ssid.c_str(), _password.c_str());
        }
    }
}

String WifiManager::scanNetworksJson() {
    int n = WiFi.scanNetworks(false, false);
    String json = "[";
    for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        String s = WiFi.SSID(i);
        s.replace("\\", "\\\\");
        s.replace("\"", "\\\"");
        json += "{\"ssid\":\"" + s + "\",";
        json += "\"rssi\":" + String(WiFi.RSSI(i)) + ",";
        json += "\"enc\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
    }
    json += "]";
    WiFi.scanDelete();
    return json;
}

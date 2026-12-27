#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <Preferences.h>

class WifiManager {
public:
    void begin();
    void loop();

    bool connectSta(const String& ssid, const String& password, uint32_t timeoutMs = 15000);
    void startApPortal();
    void resetCredentials();

    void setHostname(const String& hostname);
    String getHostname() const { return _hostname; }

    String scanNetworksJson();
    bool isStaConnected() const { return WiFi.status() == WL_CONNECTED; }
    bool isApActive() const { return _apActive; }
    String getSsid() const { return _ssid; }
    String getStaIp() const { return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : ""; }
    String getApIp() const { return _apActive ? WiFi.softAPIP().toString() : ""; }
    String getApSsid() const { return _apSsid; }
    int getRssi() const { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }

private:
    Preferences _prefs;
    DNSServer _dnsServer;
    String _ssid;
    String _password;
    String _hostname;
    String _apSsid;
    bool _apActive = false;
    unsigned long _lastReconnectMs = 0;
};

#include <Arduino.h>
#include "config.h"
#include "usb_brother.h"
#include "wifi_mgr.h"
#include "net_services.h"
#include "status_led.h"

UsbBrother usbBrother;
WifiManager wifiMgr;
StatusLed statusLed(usbBrother);
NetServices netServices(usbBrother, wifiMgr);

static String serialLineBuf;
static unsigned long bootHoldStart = 0;

static void handleSerialCommand(String cmd) {
    cmd.trim();
    if (cmd.length() == 0) return;

    if (cmd.equalsIgnoreCase("PING")) {
        Serial.println("{\"pong\":true}");
    } else if (cmd.equalsIgnoreCase("STATUS")) {
        Serial.println(netServices.buildStatusJson());
    } else if (cmd.equalsIgnoreCase("SCAN_WIFI")) {
        Serial.println("{\"wifi_list\":" + wifiMgr.scanNetworksJson() + "}");
    } else if (cmd.equalsIgnoreCase("RESET_WIFI")) {
        wifiMgr.resetCredentials();
        Serial.println("{\"ok\":true,\"ap_ssid\":\"" + wifiMgr.getApSsid() + "\",\"ap_ip\":\"" + wifiMgr.getApIp() + "\"}");
    } else if (cmd.equalsIgnoreCase("TEST_PAGE")) {
        bool ok = netServices.printBuiltInTestPage();
        Serial.println(String("{\"ok\":") + (ok ? "true" : "false") + "}");
    } else if (cmd.equalsIgnoreCase("REFRESH_STATUS")) {
        bool ok = usbBrother.refreshPjlStatus();
        Serial.println(String("{\"ok\":") + (ok ? "true" : "false") + "}");
    } else if (cmd.equalsIgnoreCase("REBOOT")) {
        Serial.println("{\"rebooting\":true}");
        delay(200);
        ESP.restart();
    } else if (cmd.startsWith("WIFI:")) {
        // Format: WIFI:ssid|password|hostname(optional)
        String rest = cmd.substring(5);
        int sep1 = rest.indexOf('|');
        if (sep1 > 0) {
            String ssid = rest.substring(0, sep1);
            String rem = rest.substring(sep1 + 1);
            int sep2 = rem.indexOf('|');
            String pass = (sep2 >= 0) ? rem.substring(0, sep2) : rem;
            String host = (sep2 >= 0) ? rem.substring(sep2 + 1) : "";
            if (host.length() > 0) wifiMgr.setHostname(host);
            bool ok = wifiMgr.connectSta(ssid, pass, 15000);
            Serial.println(String("{\"ok\":") + (ok ? "true" : "false") +
                           ",\"ip\":\"" + wifiMgr.getStaIp() + "\"" +
                           ",\"ap_ip\":\"" + wifiMgr.getApIp() + "\"}");
        } else {
            Serial.println("{\"ok\":false,\"error\":\"Invalid WIFI: command format\"}");
        }
    } else {
        Serial.println("{\"error\":\"Unknown command\",\"commands\":[\"PING\",\"STATUS\",\"SCAN_WIFI\",\"WIFI:ssid|pass|host\",\"RESET_WIFI\",\"TEST_PAGE\",\"REFRESH_STATUS\",\"REBOOT\"]}");
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);

    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    pinMode(EXTRA_BTN_PIN, INPUT_PULLUP);

    Serial.println();
    Serial.println("================================================");
    Serial.printf("  %s v%s\n", FW_NAME, FW_VERSION);
    Serial.printf("  Flash: %u MB | PSRAM: %u KB\n",
                  ESP.getFlashChipSize() / (1024 * 1024),
                  ESP.getPsramSize() / 1024);
    Serial.println("================================================");

    statusLed.begin();
    netServices.setStatusLed(&statusLed);
    usbBrother.begin();
    wifiMgr.begin();
    netServices.begin();

    Serial.println("[MAIN] Ready. Serial CLI commands: PING, STATUS, SCAN_WIFI, WIFI:ssid|pass|host, TEST_PAGE");
}

void loop() {
    wifiMgr.loop();
    netServices.loop();
    usbBrother.pollBackground();

    // Handle Serial CLI commands over COM11
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (serialLineBuf.length() > 0) {
                handleSerialCommand(serialLineBuf);
                serialLineBuf = "";
            }
        } else if (serialLineBuf.length() < 512) {
            serialLineBuf += c;
        }
    }

    // Long-press BOOT button (>= 4s) to reset Wi-Fi into AP setup mode
    if (digitalRead(BOOT_BTN_PIN) == LOW) {
        if (bootHoldStart == 0) bootHoldStart = millis();
        else if (millis() - bootHoldStart >= 4000) {
            Serial.println("[BTN] BOOT held 4s -> Resetting Wi-Fi to AP mode");
            wifiMgr.resetCredentials();
            bootHoldStart = 0;
            delay(500);
        }
    } else {
        bootHoldStart = 0;
    }

    delay(2);
}

#pragma once

#include <Arduino.h>

// Firmware identity
#define FW_NAME             "CHC-Brother-PrintServer"
#define FW_VERSION          "1.2.0"
#define APP_POWER_BY        "Power by CHC LÊ HIẾU - 0916.804.167"

// Hardware pins (ESP32-S3-DevKitC-1 / N16R8)
#define BOOT_BTN_PIN        0       // Hold >= 4s to reset WiFi into AP setup mode
#define EXTRA_BTN_PIN       4       // Optional GPIO4 button
#ifdef PIN_RGB_LED
#define RGB_LED_PIN         PIN_RGB_LED // GPIO 48 onboard WS2812 RGB LED
#else
#define RGB_LED_PIN         48
#endif

// Network configuration
#define RAW_PRINT_PORT      9100    // AppSocket / JetDirect TCP port
#define HTTP_SERVER_PORT    80      // Web UI + REST API
#define DISCOVERY_UDP_PORT  9101    // LAN auto-discovery UDP port

// 1 = forward printer->PC bytes on port 9100 (only for drivers that need a bidirectional raw port)
#define RAW_BACKCHANNEL     0

#define DEFAULT_HOSTNAME    "chcprinter"
#define AP_SSID_PREFIX      "CHCprinter-AP"
#define AP_PASSWORD         "0123456789"

// PJL & Port Status intervals
#define PORT_STATUS_MS      2000
#define PJL_POLL_MS         10000
#define USB_PRINT_BUF_SIZE  4096
#define USB_SCAN_BUF_SIZE   4096

// Job history ring buffer
#define MAX_JOB_HISTORY     20

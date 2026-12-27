#pragma once

#include <Arduino.h>
#include "usb_brother.h"
#include "wifi_mgr.h"
#include "config.h"

// Renders a 300 DPI A4 sample-style Printer Test Page in PSRAM and streams it via HBP/PJL.
bool printSampleStyleTestPage(
    UsbBrother& usb,
    WifiManager& wifi,
    bool duplex,
    uint32_t jobsOk,
    size_t& outBytes
);

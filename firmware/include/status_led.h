#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "usb_brother.h"

enum LedMode {
    LED_ORANGE = 0,     // Not connected to printer
    LED_GREEN,          // Connected & printable (ready / sleep / warming / toner_low)
    LED_BLINK_GREEN,    // Print job active
    LED_BLINK_BLUE,     // Scan job active
    LED_RED             // Blocking printer error (cannot print)
};

class StatusLed {
public:
    explicit StatusLed(UsbBrother& usb);

    void begin();
    LedMode evaluateMode(const PrinterStatus& st);
    LedMode getCurrentMode() const { return _currentMode; }
    static const char* modeName(LedMode m);
    static bool isBlockingErrorState(const PrinterStatus& st);

private:
    static void _taskEntry(void* arg);
    void _taskLoop();
    void _writeColor(uint8_t r, uint8_t g, uint8_t b);

    UsbBrother& _usb;
    volatile LedMode _currentMode = LED_ORANGE;
    unsigned long _printHoldUntilMs = 0;
    uint8_t _lastR = 255;
    uint8_t _lastG = 255;
    uint8_t _lastB = 255;
};

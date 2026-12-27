#include "status_led.h"
#include "config.h"

StatusLed::StatusLed(UsbBrother& usb) : _usb(usb) {}

const char* StatusLed::modeName(LedMode m) {
    switch (m) {
        case LED_ORANGE:      return "orange";
        case LED_GREEN:       return "green";
        case LED_BLINK_GREEN: return "blink_green";
        case LED_BLINK_BLUE:  return "blink_blue";
        case LED_RED:         return "red";
        default:              return "orange";
    }
}

bool StatusLed::isBlockingErrorState(const PrinterStatus& st) {
    switch (st.stateCode) {
        case PR_PAPER_JAM:
        case PR_COVER_OPEN:
        case PR_PAPER_EMPTY:
        case PR_TONER_EMPTY:
        case PR_REPLACE_TONER:
        case PR_REPLACE_DRUM:
        case PR_ERROR:
            return true;
        default:
            return false;
    }
}

LedMode StatusLed::evaluateMode(const PrinterStatus& st) {
    unsigned long now = millis();

    // 1. No printer connected over USB -> Solid Orange
    if (!st.usbConnected || !st.printerFound) {
        _printHoldUntilMs = 0;
        return LED_ORANGE;
    }

    // 2. Active scan job -> Blink Blue
    if (st.busyScanning || st.stateCode == PR_SCANNING) {
        return LED_BLINK_BLUE;
    }

    // 3. Blocking error where printer cannot print -> Solid Red
    if (isBlockingErrorState(st)) {
        _printHoldUntilMs = 0;
        return LED_RED;
    }

    // 4. Active print job (USB transfer or PJL reporting printing) -> Blink Green
    String disp = st.pjlDisplay;
    disp.toLowerCase();
    bool pjlPrinting = (disp.indexOf("printing") >= 0 || disp.indexOf("receiving") >= 0 ||
                        disp.indexOf("processing") >= 0 || st.pjlCode == 10023);
    if (st.busyPrinting || st.stateCode == PR_PRINTING) {
        _printHoldUntilMs = now + 1200UL;
        return LED_BLINK_GREEN;
    }
    if (pjlPrinting || now < _printHoldUntilMs) {
        return LED_BLINK_GREEN;
    }

    // 5. Connected and ready to print (includes Sleep / Warming / Toner Low warnings) -> Solid Green
    return LED_GREEN;
}

void StatusLed::_writeColor(uint8_t r, uint8_t g, uint8_t b) {
    if (r == _lastR && g == _lastG && b == _lastB) return;
    _lastR = r;
    _lastG = g;
    _lastB = b;
    rgbLedWrite(RGB_LED_PIN, r, g, b);
}

void StatusLed::begin() {
    // Show Orange immediately during boot before USB enumeration finishes
    _writeColor(110, 26, 0);
    xTaskCreatePinnedToCore(_taskEntry, "status_led", 3072, this, 2, nullptr, 1);
    Serial.printf("[LED] RGB Status LED started on GPIO %d (initial=orange)\n", RGB_LED_PIN);
}

void StatusLed::_taskEntry(void* arg) {
    static_cast<StatusLed*>(arg)->_taskLoop();
}

void StatusLed::_taskLoop() {
    unsigned long lastBlinkToggleMs = 0;
    bool blinkOn = true;
    LedMode prevMode = LED_ORANGE;

    while (true) {
        PrinterStatus st = _usb.getStatus();
        LedMode mode = evaluateMode(st);
        _currentMode = mode;

        unsigned long now = millis();
        if (mode != prevMode) {
            blinkOn = true;
            lastBlinkToggleMs = now;
            prevMode = mode;
        }

        switch (mode) {
            case LED_ORANGE:
                _writeColor(110, 26, 0);
                break;
            case LED_GREEN:
                _writeColor(0, 90, 0);
                break;
            case LED_RED:
                _writeColor(120, 0, 0);
                break;
            case LED_BLINK_GREEN:
                if (now - lastBlinkToggleMs >= 180UL) {
                    blinkOn = !blinkOn;
                    lastBlinkToggleMs = now;
                }
                if (blinkOn) _writeColor(0, 105, 0);
                else         _writeColor(0, 0, 0);
                break;
            case LED_BLINK_BLUE:
                if (now - lastBlinkToggleMs >= 180UL) {
                    blinkOn = !blinkOn;
                    lastBlinkToggleMs = now;
                }
                if (blinkOn) _writeColor(0, 0, 115);
                else         _writeColor(0, 0, 0);
                break;
        }

        vTaskDelay(pdMS_TO_TICKS(45));
    }
}

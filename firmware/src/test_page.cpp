#include "test_page.h"
#include <math.h>
#include <string.h>

namespace {

// Compact 5x7 ASCII font (columns LSB-top, bit 0..6 for y=0..6), 95 glyphs: ASCII 0x20..0x7E
static const uint8_t FONT5X7[95][5] PROGMEM = {
    {0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x00,0x00,0x5F,0x00,0x00}, // '!'
    {0x00,0x07,0x00,0x07,0x00}, // '"'
    {0x14,0x7F,0x14,0x7F,0x14}, // '#'
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$'
    {0x23,0x13,0x08,0x64,0x62}, // '%'
    {0x36,0x49,0x55,0x22,0x50}, // '&'
    {0x00,0x05,0x03,0x00,0x00}, // '''
    {0x00,0x1C,0x22,0x41,0x00}, // '('
    {0x00,0x41,0x22,0x1C,0x00}, // ')'
    {0x14,0x08,0x3E,0x08,0x14}, // '*'
    {0x08,0x08,0x3E,0x08,0x08}, // '+'
    {0x00,0x50,0x30,0x00,0x00}, // ','
    {0x08,0x08,0x08,0x08,0x08}, // '-'
    {0x00,0x60,0x60,0x00,0x00}, // '.'
    {0x20,0x10,0x08,0x04,0x02}, // '/'
    {0x3E,0x51,0x49,0x45,0x3E}, // '0'
    {0x00,0x42,0x7F,0x40,0x00}, // '1'
    {0x42,0x61,0x51,0x49,0x46}, // '2'
    {0x21,0x41,0x45,0x4B,0x31}, // '3'
    {0x18,0x14,0x12,0x7F,0x10}, // '4'
    {0x27,0x45,0x45,0x45,0x39}, // '5'
    {0x3C,0x4A,0x49,0x49,0x30}, // '6'
    {0x01,0x71,0x09,0x05,0x03}, // '7'
    {0x36,0x49,0x49,0x49,0x36}, // '8'
    {0x06,0x49,0x49,0x29,0x1E}, // '9'
    {0x00,0x36,0x36,0x00,0x00}, // ':'
    {0x00,0x56,0x36,0x00,0x00}, // ';'
    {0x08,0x14,0x22,0x41,0x00}, // '<'
    {0x14,0x14,0x14,0x14,0x14}, // '='
    {0x00,0x41,0x22,0x14,0x08}, // '>'
    {0x02,0x01,0x51,0x09,0x06}, // '?'
    {0x32,0x49,0x79,0x41,0x3E}, // '@'
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A'
    {0x7F,0x49,0x49,0x49,0x36}, // 'B'
    {0x3E,0x41,0x41,0x41,0x22}, // 'C'
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D'
    {0x7F,0x49,0x49,0x49,0x41}, // 'E'
    {0x7F,0x09,0x09,0x09,0x01}, // 'F'
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G'
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H'
    {0x00,0x41,0x7F,0x41,0x00}, // 'I'
    {0x20,0x40,0x41,0x3F,0x01}, // 'J'
    {0x7F,0x08,0x14,0x22,0x41}, // 'K'
    {0x7F,0x40,0x40,0x40,0x40}, // 'L'
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M'
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N'
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O'
    {0x7F,0x09,0x09,0x09,0x06}, // 'P'
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q'
    {0x7F,0x09,0x19,0x29,0x46}, // 'R'
    {0x46,0x49,0x49,0x49,0x31}, // 'S'
    {0x01,0x01,0x7F,0x01,0x01}, // 'T'
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U'
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V'
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W'
    {0x63,0x14,0x08,0x14,0x63}, // 'X'
    {0x07,0x08,0x70,0x08,0x07}, // 'Y'
    {0x61,0x51,0x49,0x45,0x43}, // 'Z'
    {0x00,0x7F,0x41,0x41,0x00}, // '['
    {0x02,0x04,0x08,0x10,0x20}, // '\'
    {0x00,0x41,0x41,0x7F,0x00}, // ']'
    {0x04,0x02,0x01,0x02,0x04}, // '^'
    {0x40,0x40,0x40,0x40,0x40}, // '_'
    {0x00,0x01,0x02,0x04,0x00}, // '`'
    {0x20,0x54,0x54,0x54,0x78}, // 'a'
    {0x7F,0x48,0x44,0x44,0x38}, // 'b'
    {0x38,0x44,0x44,0x44,0x20}, // 'c'
    {0x38,0x44,0x44,0x48,0x7F}, // 'd'
    {0x38,0x54,0x54,0x54,0x18}, // 'e'
    {0x08,0x7E,0x09,0x01,0x02}, // 'f'
    {0x0C,0x52,0x52,0x52,0x3E}, // 'g'
    {0x7F,0x08,0x04,0x04,0x78}, // 'h'
    {0x00,0x44,0x7D,0x40,0x00}, // 'i'
    {0x20,0x40,0x44,0x3D,0x00}, // 'j'
    {0x7F,0x10,0x28,0x44,0x00}, // 'k'
    {0x00,0x41,0x7F,0x40,0x00}, // 'l'
    {0x7C,0x04,0x18,0x04,0x78}, // 'm'
    {0x7C,0x08,0x04,0x04,0x78}, // 'n'
    {0x38,0x44,0x44,0x44,0x38}, // 'o'
    {0x7C,0x14,0x14,0x14,0x08}, // 'p'
    {0x08,0x14,0x14,0x18,0x7C}, // 'q'
    {0x7C,0x08,0x04,0x04,0x08}, // 'r'
    {0x48,0x54,0x54,0x54,0x20}, // 's'
    {0x04,0x3F,0x44,0x40,0x20}, // 't'
    {0x3C,0x40,0x40,0x20,0x7C}, // 'u'
    {0x1C,0x20,0x40,0x20,0x1C}, // 'v'
    {0x3C,0x40,0x30,0x40,0x3C}, // 'w'
    {0x44,0x28,0x10,0x28,0x44}, // 'x'
    {0x0C,0x50,0x50,0x50,0x3C}, // 'y'
    {0x44,0x64,0x54,0x4C,0x44}, // 'z'
    {0x00,0x08,0x36,0x41,0x00}, // '{'
    {0x00,0x00,0x7F,0x00,0x00}, // '|'
    {0x00,0x41,0x36,0x08,0x00}, // '}'
    {0x08,0x04,0x08,0x10,0x08}, // '~'
};

// 8x8 Bayer threshold matrix (0..63) for clean screening / density / gradients
static const uint8_t BAYER8[8][8] = {
    { 0, 32,  8, 40,  2, 34, 10, 42},
    {48, 16, 56, 24, 50, 18, 58, 26},
    {12, 44,  4, 36, 14, 46,  6, 38},
    {60, 28, 52, 20, 62, 30, 54, 22},
    { 3, 35, 11, 43,  1, 33,  9, 41},
    {51, 19, 59, 27, 49, 17, 57, 25},
    {15, 47,  7, 39, 13, 45,  5, 37},
    {63, 31, 55, 23, 61, 29, 53, 21}
};

struct PageCanvas {
    static constexpr int W = 2400; // 300 DPI A4 printable width
    static constexpr int H = 3300; // 300 DPI A4 printable height
    static constexpr int ROW_BYTES = W / 8; // 300 bytes/row
    uint8_t* buf = nullptr;

    bool alloc() {
        size_t sz = (size_t)ROW_BYTES * H;
        buf = static_cast<uint8_t*>(ps_malloc(sz));
        if (!buf) buf = static_cast<uint8_t*>(malloc(sz));
        if (!buf) return false;
        memset(buf, 0, sz);
        return true;
    }

    void release() {
        if (buf) {
            free(buf);
            buf = nullptr;
        }
    }

    inline void setPx(int x, int y) {
        if ((unsigned)x >= (unsigned)W || (unsigned)y >= (unsigned)H) return;
        buf[(size_t)y * ROW_BYTES + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7));
    }

    void fillRect(int x, int y, int w, int h) {
        for (int yy = y; yy < y + h; yy++) {
            for (int xx = x; xx < x + w; xx++) setPx(xx, yy);
        }
    }

    void strokeRect(int x, int y, int w, int h, int thickness = 2) {
        fillRect(x, y, w, thickness);
        fillRect(x, y + h - thickness, w, thickness);
        fillRect(x, y, thickness, h);
        fillRect(x + w - thickness, y, thickness, h);
    }

    void drawDashedLine(int x1, int x2, int y, int dashLen = 14, int gapLen = 10, int thickness = 2) {
        for (int x = x1; x < x2; x += dashLen + gapLen) {
            int w = min(dashLen, x2 - x);
            fillRect(x, y, w, thickness);
        }
    }

    void drawChar(int x, int y, char c, int scale, bool bold = false) {
        uint8_t uc = static_cast<uint8_t>(c);
        if (uc < 0x20 || uc > 0x7E) uc = '?';
        const uint8_t* colData = FONT5X7[uc - 0x20];
        for (int col = 0; col < 5; col++) {
            uint8_t bits = pgm_read_byte(&colData[col]);
            for (int row = 0; row < 7; row++) {
                if (bits & (1 << row)) {
                    fillRect(x + col * scale, y + row * scale, scale + (bold ? 1 : 0), scale);
                }
            }
        }
    }

    int textWidth(const String& s, int scale) const {
        if (s.length() == 0) return 0;
        return (int)s.length() * (6 * scale) - scale;
    }

    void drawText(int x, int y, const String& s, int scale, bool bold = false) {
        int curX = x;
        for (size_t i = 0; i < s.length(); i++) {
            drawChar(curX, y, s[i], scale, bold);
            curX += 6 * scale;
        }
    }

    void drawCentered(int y, const String& s, int scale, bool bold = false) {
        int tw = textWidth(s, scale);
        int x = (W - tw) / 2;
        if (x < 40) x = 40;
        drawText(x, y, s, scale, bold);
    }

    void drawHalftoneClusterBox(int x, int y, int size, int pct) {
        // 12x12 clustered dot screening at 300 DPI matches visible screening squares in the sample
        const int cell = 12;
        const float cx = (cell - 1) * 0.5f;
        const float cy = (cell - 1) * 0.5f;
        const float maxR = 6.2f;
        const float radius = maxR * sqrtf((float)pct / 100.0f);
        for (int yy = 0; yy < size; yy++) {
            int gy = yy % cell;
            for (int xx = 0; xx < size; xx++) {
                int gx = xx % cell;
                float dx = gx - cx;
                float dy = gy - cy;
                if ((dx * dx + dy * dy) <= (radius * radius)) {
                    setPx(x + xx, y + yy);
                }
            }
        }
        strokeRect(x, y, size, size, 2);
    }

    void drawDensityBox(int x, int y, int w, int h, int pct) {
        int thr = (pct * 64) / 100;
        for (int yy = 0; yy < h; yy++) {
            for (int xx = 0; xx < w; xx++) {
                if ((int)BAYER8[(yy >> 1) & 7][(xx >> 1) & 7] < thr) {
                    setPx(x + xx, y + yy);
                }
            }
        }
        strokeRect(x, y, w, h, 2);
    }

    void drawGradientBar(int x, int y, int w, int h) {
        for (int xx = 0; xx < w; xx++) {
            int thr = (xx * 65) / max(1, w - 1);
            for (int yy = 0; yy < h; yy++) {
                if ((int)BAYER8[(yy >> 1) & 7][(xx >> 1) & 7] < thr) {
                    setPx(x + xx, y + yy);
                }
            }
        }
        strokeRect(x, y, w, h, 2);
    }
};

static bool streamCanvasAsHbp(UsbBrother& usb, const PageCanvas& pg, bool duplex, size_t& outBytes) {
    // 1. PJL + HBP page header (matches brother_hbp.py @ 300 DPI A4)
    String hdr;
    for (int i = 0; i < 128; i++) hdr += '\0';
    hdr += "\x1b%-12345X@PJL\n@PJL JOB NAME=\"CHC-TestPage\"\n";
    hdr += "\x1b%-12345X@PJL\n@PJL SET RAS1200MODE = FALSE\n@PJL SET RESOLUTION = 300\n";
    hdr += "@PJL SET ECONOMODE = OFF\n@PJL SET SOURCETRAY = AUTO\n@PJL SET MEDIATYPE = REGULAR\n";
    hdr += "@PJL SET PAPER = A4\n@PJL SET PAGEPROTECT = AUTO\n@PJL SET ORIENTATION = PORTRAIT\n";
    if (duplex) {
        hdr += "@PJL SET DUPLEX = ON\n@PJL SET BINDING = LONGEDGE\n";
    } else {
        hdr += "@PJL SET DUPLEX = OFF\n";
    }
    hdr += "@PJL ENTER LANGUAGE = PCL\n\x1b" "E\x1b&l1X";
    if (duplex) hdr += "\x1b&l1S";
    hdr += "\x1b*b1030m";

    if (usb.writePrintData(reinterpret_cast<const uint8_t*>(hdr.c_str()), hdr.length()) < 0) return false;
    outBytes = hdr.length();

    auto isRowBlank = [&](int y) -> bool {
        const uint8_t* row = pg.buf + (size_t)y * PageCanvas::ROW_BYTES;
        for (int i = 0; i < PageCanvas::ROW_BYTES; i++) {
            if (row[i] != 0) return false;
        }
        return true;
    };

    const int ENC_LINE_LEN = 4 + PageCanvas::ROW_BYTES; // 304 bytes per encoded row
    uint8_t* bandBuf = static_cast<uint8_t*>(ps_malloc(16 * ENC_LINE_LEN + 32));
    if (!bandBuf) bandBuf = static_cast<uint8_t*>(malloc(16 * ENC_LINE_LEN + 32));
    if (!bandBuf) return false;

    int y = 0;
    bool ok = true;
    while (y < PageCanvas::H && ok) {
        if (usb.isPrintAbortRequested()) { ok = false; break; }

        if (isRowBlank(y)) {
            int n = 1;
            while (y + n < PageCanvas::H && n < 64 && isRowBlank(y + n)) n++;
            int hlen = snprintf(reinterpret_cast<char*>(bandBuf), 16, "%dw", n + 2);
            bandBuf[hlen++] = 0;
            bandBuf[hlen++] = (uint8_t)n;
            memset(bandBuf + hlen, 0xFF, n);
            int total = hlen + n;
            if (usb.writePrintData(bandBuf, total) < 0) ok = false;
            else outBytes += total;
            y += n;
        } else {
            int n = 1;
            while (y + n < PageCanvas::H && n < 12 && !isRowBlank(y + n)) n++;
            int payloadLen = n * ENC_LINE_LEN + 2;
            int pos = snprintf(reinterpret_cast<char*>(bandBuf), 16, "%dw", payloadLen);
            bandBuf[pos++] = 0;
            bandBuf[pos++] = (uint8_t)n;
            for (int k = 0; k < n; k++) {
                bandBuf[pos++] = 1;
                bandBuf[pos++] = 7;
                bandBuf[pos++] = 255;
                bandBuf[pos++] = 37;
                memcpy(bandBuf + pos, pg.buf + (size_t)(y + k) * PageCanvas::ROW_BYTES, PageCanvas::ROW_BYTES);
                pos += PageCanvas::ROW_BYTES;
            }
            if (usb.writePrintData(bandBuf, pos) < 0) ok = false;
            else outBytes += pos;
            y += n;
        }
    }

    free(bandBuf);
    if (!ok) return false;

    const char* footer = "1030M\f\x1b%-12345X@PJL\n@PJL EOJ NAME=\"CHC-TestPage\"\n\x1b%-12345X\n";
    if (usb.writePrintData(reinterpret_cast<const uint8_t*>(footer), strlen(footer)) < 0) return false;
    outBytes += strlen(footer);
    return true;
}

} // namespace

bool printSampleStyleTestPage(UsbBrother& usb, WifiManager& wifi, bool duplex, uint32_t jobsOk, size_t& outBytes) {
    outBytes = 0;
    PrinterStatus st = usb.getStatus();
    if (!st.duplexSupported) duplex = false;

    PageCanvas pg;
    if (!pg.alloc()) return false;

    const int LM = 90; // Left margin
    const int RM = PageCanvas::W - 90;

    // 1. Top Title & Personalized Subtitle (large, crisp 300 DPI typography)
    pg.drawCentered(55, "PRINTER TEST PAGE", 8, true);
    String modelLabel = st.model.length() > 0 ? st.model : "Brother MFC-7340";
    pg.drawCentered(142, "You have successfully printed this test page", 4, false);
    pg.drawCentered(186, "from your " + modelLabel + " wireless laser printer.", 4, false);
    pg.drawCentered(234, "Owner: CHC LE HIEU - 0916.804.167", 4, true);

    pg.drawDashedLine(LM, RM, 280);

    // 2. Aligned Key-Value Technical Info Block (scale=4 -> 28px tall)
    char vidPid[32];
    snprintf(vidPid, sizeof(vidPid), "0x%04X / 0x%04X", st.vid, st.pid);
    String staIp = wifi.isStaConnected() ? wifi.getStaIp() : "Not connected";
    String apSsid = wifi.getApSsid().length() > 0 ? wifi.getApSsid() : String("CHCprinter-AP-E091");
    String hostLocal = (wifi.getHostname().length() > 0 ? wifi.getHostname() : String(DEFAULT_HOSTNAME)) + ".local";
    String duplexStr = st.duplexSupported ? "Auto 2-Sided (Duplex)" : "1-Sided (Simplex) + Scan";
    String tonerStr = (st.tonerRemain >= 0.0f) ? (String((int)st.tonerRemain) + "%") : (st.tonerAlert.length() > 0 ? st.tonerAlert : "OK");
    String drumStr = (st.drumRemain >= 0.0f) ? (String((int)st.drumRemain) + "%") : (st.drumAlert.length() > 0 ? st.drumAlert : "OK");
    String engStr = String(st.pjlCode) + " - " + (st.pjlDisplay.length() > 0 ? st.pjlDisplay : st.stateKey);
    String pgCntStr = (st.pageCount >= 0) ? String(st.pageCount) : String(jobsOk + 1);

    auto drawKv = [&](int y, const String& k, const String& v) {
        String keyPad = k;
        while ((int)keyPad.length() < 17) keyPad += ' ';
        pg.drawText(LM, y, keyPad + ": " + v, 4, false);
    };

    int y = 308;
    const int KV_STEP = 46;
    drawKv(y, "Model",            modelLabel);                          y += KV_STEP;
    drawKv(y, "Firmware version", String(FW_VERSION) + " (" + __DATE__ + ")"); y += KV_STEP;
    drawKv(y, "USB Device ID",    String(vidPid) + " - " + duplexStr);  y += KV_STEP;
    drawKv(y, "Wireless",         "802.11 b/g/n - " + hostLocal);       y += KV_STEP;
    drawKv(y, "Network",          staIp + " | AP: " + apSsid);          y += KV_STEP;
    drawKv(y, "AP Password",      String(AP_PASSWORD) + "  |  RAW Port: " + staIp + ":9100"); y += KV_STEP;
    drawKv(y, "Engine status",    engStr);                              y += KV_STEP;
    drawKv(y, "Toner / Drum",     "Toner: " + tonerStr + " | Drum: " + drumStr); y += KV_STEP;
    drawKv(y, "Total pages",      pgCntStr);                            y += KV_STEP;
    drawKv(y, "Support / Owner",  "Power by CHC LE HIEU - 0916.804.167");

    y += 42;
    pg.drawDashedLine(LM, RM, y);
    y += 30;

    // 3. FIRST-TIME WI-FI SETUP Section (scale=5 heading, scale=4 readable steps)
    pg.drawCentered(y, "FIRST-TIME WI-FI SETUP", 5, true);
    y += 58;
    const int SETUP_STEP = 44;
    pg.drawText(LM, y, "1. Join Wi-Fi \"" + apSsid + "\" (pass: " + String(AP_PASSWORD) + ").", 4); y += SETUP_STEP;
    pg.drawText(LM, y, "2. Open http://192.168.4.1 or http://" + hostLocal + " in browser.", 4); y += SETUP_STEP;
    pg.drawText(LM, y, "3. Choose your Wi-Fi network, enter password and tap Connect.", 4); y += SETUP_STEP;
    pg.drawText(LM, y, "4. LED: Orange=NoUSB, Green=Ready, BlinkGreen=Print, BlinkBlue=Scan, Red=Err.", 4); y += SETUP_STEP;
    pg.drawText(LM, y, "5. Add Windows RAW 9100 driver (MFC-7340 / DCP-7060D) or Mobile Hub.", 4); y += SETUP_STEP;
    pg.drawText(LM, y, "Reset Wi-Fi: Hold BOOT button on ESP32-S3 for 4 s to return to AP mode.", 4); y += 44;

    pg.drawDashedLine(LM, RM, y);
    y += 32;

    // 4. HALFTONE PATTERN TEST (Screening): 4 boxes (20%, 40%, 60%, 80%)
    pg.drawCentered(y, "HALFTONE PATTERN TEST (Screening)", 5, true);
    y += 58;
    const int pcts[4] = {20, 40, 60, 80};
    const int boxW = 390;
    const int boxH = 390;
    const int totalBoxesW = PageCanvas::W - 2 * LM;
    const int gap = (totalBoxesW - 4 * boxW) / 3;
    for (int i = 0; i < 4; i++) {
        int bx = LM + i * (boxW + gap);
        pg.drawHalftoneClusterBox(bx, y, boxW, pcts[i]);
        String lbl = String(pcts[i]) + "% Halftone";
        int lx = bx + (boxW - pg.textWidth(lbl, 3)) / 2;
        pg.drawText(lx, y + boxH + 18, lbl, 3, true);
    }
    y += boxH + 85;

    // 5. CONTINUOUS GRADIENT (0% - 100%)
    pg.drawCentered(y, "CONTINUOUS GRADIENT (0% - 100%)", 5, true);
    y += 56;
    pg.drawGradientBar(LM, y, RM - LM, 175);
    y += 230;

    // 6. DENSITY 10% - 100%
    pg.drawCentered(y, "DENSITY 10% - 100%", 5, true);
    y += 56;
    const int dCols = 10;
    const int dGap = 18;
    const int dW = ((RM - LM) - (dCols - 1) * dGap) / dCols;
    const int dH = 180;
    for (int i = 0; i < dCols; i++) {
        int pct = (i + 1) * 10;
        int dx = LM + i * (dW + dGap);
        pg.drawDensityBox(dx, y, dW, dH, pct);
        String pLbl = String(pct) + "%";
        pg.drawText(dx + (dW - pg.textWidth(pLbl, 3)) / 2, y + dH + 16, pLbl, 3, true);
    }
    y += dH + 85;

    // 7. THIN LINES (1 px)
    pg.drawCentered(y, "THIN LINES (1 px)", 5, true);
    y += 58;
    pg.fillRect(LM, y,       RM - LM, 1);
    pg.fillRect(LM, y + 34,  RM - LM, 2);
    pg.fillRect(LM, y + 72,  RM - LM, 3);
    pg.fillRect(LM, y + 114, RM - LM, 1);
    pg.fillRect(LM, y + 132, RM - LM, 1);
    for (int x = LM; x < RM; x += 6) {
        pg.fillRect(x, y + 162, 1, 46);
    }
    pg.fillRect(LM, y + 236, RM - LM, 2);

    // 8. Bottom personalized footer (scale=4 bold)
    pg.drawCentered(PageCanvas::H - 95, "Power by CHC LE HIEU - 0916.804.167 | http://" + hostLocal, 4, true);

    bool ok = streamCanvasAsHbp(usb, pg, duplex, outBytes);
    pg.release();
    return ok;
}

package com.chc.printer;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.ColorMatrix;
import android.graphics.ColorMatrixColorFilter;
import android.graphics.Paint;
import android.graphics.pdf.PdfDocument;

import java.io.ByteArrayOutputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class BrotherScanDecoder {

    private static class Pkt {
        final int hdr;
        final byte[] data;
        Pkt(int h, byte[] d) { hdr = h; data = d; }
    }

    private static byte[] unpackBits(byte[] src, int expectedLen, int padByte) {
        byte[] out = new byte[expectedLen];
        Arrays.fill(out, (byte) padByte);
        int i = 0, o = 0, n = src.length;
        while (i < n && o < expectedLen) {
            int ctrl = (byte) src[i++];
            if (ctrl >= 0) {
                int c = ctrl + 1;
                for (int k = 0; k < c && i < n && o < expectedLen; k++) out[o++] = src[i++];
            } else if (ctrl != -128) {
                int c = 1 - ctrl;
                if (i >= n) break;
                byte v = src[i++];
                for (int k = 0; k < c && o < expectedLen; k++) out[o++] = v;
            }
        }
        return out;
    }

    private static List<Pkt> extractStd(byte[] raw) {
        List<Pkt> pkts = new ArrayList<>();
        int i = 0, n = raw.length;
        while (i < n) {
            int h = raw[i] & 0xFF;
            if (h >= 0x80) {
                if (h == 0x84 || h == 0x85) { i += 2; continue; }
                if (h == 0x80 || h == 0x81 || h == 0x83 || h == 0xE3) break;
                i++; continue;
            }
            if (h == 0) { pkts.add(new Pkt(0, new byte[0])); i++; continue; }
            if (i + 3 > n) break;
            int ln = (raw[i + 1] & 0xFF) | ((raw[i + 2] & 0xFF) << 8);
            if (i + 3 + ln > n) break;
            pkts.add(new Pkt(h, Arrays.copyOfRange(raw, i + 3, i + 3 + ln)));
            i += 3 + ln;
        }
        return pkts;
    }

    private static List<Pkt> extractB4(byte[] raw) {
        List<Pkt> pkts = new ArrayList<>();
        int i = 0, n = raw.length;
        while (i < n) {
            int h = raw[i] & 0xFF;
            if (h == 0x80 || h > 0xC1) break;
            if (h == 0) { pkts.add(new Pkt(0, new byte[0])); i++; continue; }
            if (i + 3 > n) break;
            int wlen = (raw[i + 1] & 0xFF) | ((raw[i + 2] & 0xFF) << 8);
            int dpos = i + 3 + wlen;
            if (dpos + 2 > n) break;
            int dlen = (raw[dpos] & 0xFF) | ((raw[dpos + 1] & 0xFF) << 8);
            int total = dpos + 2 + dlen;
            if (total > n) break;
            pkts.add(new Pkt(h, Arrays.copyOfRange(raw, dpos + 2, total)));
            i = total;
        }
        return pkts;
    }

    public static Bitmap decode(byte[] raw, String infoHdr, String modeHint) {
        int width = 1232;
        Matcher m = Pattern.compile("area=(\\d+)x(\\d+)").matcher(infoHdr == null ? "" : infoHdr);
        if (m.find()) width = Math.max(16, Integer.parseInt(m.group(1)));

        List<Pkt> b4 = extractB4(raw);
        List<Pkt> std = extractStd(raw);

        if ("color".equalsIgnoreCase(modeHint)) {
            for (List<Pkt> list : new List[]{b4, std}) {
                ByteArrayOutputStream jb = new ByteArrayOutputStream();
                for (Pkt p : list) if (p.hdr > 0) jb.write(p.data, 0, p.data.length);
                byte[] jpg = jb.toByteArray();
                if (jpg.length > 4 && (jpg[0] & 0xFF) == 0xFF && (jpg[1] & 0xFF) == 0xD8) {
                    Bitmap b = BitmapFactory.decodeByteArray(jpg, 0, jpg.length);
                    if (b != null) return b;
                }
            }
            // brscan4 YCrCb
            if (b4.size() >= 3) {
                List<byte[]> crL = new ArrayList<>(), yL = new ArrayList<>(), cbL = new ArrayList<>();
                int idx = 0;
                while (idx + 2 < b4.size()) {
                    Pkt p0 = b4.get(idx), p1 = b4.get(idx + 1), p2 = b4.get(idx + 2);
                    if ((p0.hdr & 0x1C) == 0x04 && (p1.hdr & 0x1C) == 0x08 && (p2.hdr & 0x1C) == 0x0C) {
                        crL.add(p0.data); yL.add(p1.data); cbL.add(p2.data); idx += 3;
                    } else idx++;
                }
                if (!yL.isEmpty()) {
                    int h = yL.size(), rw = Math.min(width, yL.get(0).length);
                    int[] px = new int[rw * h];
                    for (int y = 0; y < h; y++) {
                        byte[] yr = yL.get(y), crr = crL.get(y), cbr = cbL.get(y);
                        for (int x = 0; x < rw; x++) {
                            int Y = yr[x] & 0xFF, Cr = (crr[x] & 0xFF) - 128, Cb = (cbr[x] & 0xFF) - 128;
                            int r = clamp((int) (Y + 1.402f * Cr));
                            int g = clamp((int) (Y - 0.34414f * Cb - 0.71414f * Cr));
                            int b = clamp((int) (Y + 1.772f * Cb));
                            px[y * rw + x] = Color.rgb(r, g, b);
                        }
                    }
                    return Bitmap.createBitmap(px, rw, h, Bitmap.Config.ARGB_8888);
                }
            }
            // brscan3 planar RGB
            List<int[]> rgbRows = new ArrayList<>();
            int idx = 0;
            while (idx < std.size()) {
                Pkt p0 = std.get(idx);
                if (p0.hdr == 0) {
                    int[] wRow = new int[width];
                    Arrays.fill(wRow, Color.WHITE);
                    rgbRows.add(wRow);
                    idx++; continue;
                }
                if (idx + 2 < std.size()) {
                    Pkt p1 = std.get(idx + 1), p2 = std.get(idx + 2);
                    if ((p0.hdr & 0x1C) == 0x04 && (p1.hdr & 0x1C) == 0x08 && (p2.hdr & 0x1C) == 0x0C) {
                        byte[] r = ((p0.hdr & 0x02) != 0 || p0.data.length != width) ? unpackBits(p0.data, width, 255) : p0.data;
                        byte[] g = ((p1.hdr & 0x02) != 0 || p1.data.length != width) ? unpackBits(p1.data, width, 255) : p1.data;
                        byte[] b = ((p2.hdr & 0x02) != 0 || p2.data.length != width) ? unpackBits(p2.data, width, 255) : p2.data;
                        int[] row = new int[width];
                        for (int x = 0; x < width; x++) row[x] = Color.rgb(r[x] & 0xFF, g[x] & 0xFF, b[x] & 0xFF);
                        rgbRows.add(row);
                        idx += 3; continue;
                    }
                }
                idx++;
            }
            if (!rgbRows.isEmpty()) {
                int h = rgbRows.size();
                int[] px = new int[width * h];
                for (int y = 0; y < h; y++) System.arraycopy(rgbRows.get(y), 0, px, y * width, width);
                return Bitmap.createBitmap(px, width, h, Bitmap.Config.ARGB_8888);
            }
            throw new IllegalStateException("Cannot decode color scan stream");
        }

        // Grayscale or B&W
        boolean useB4 = b4.size() > std.size();
        List<Pkt> pkts = useB4 ? b4 : std;
        boolean isBw = "bw".equalsIgnoreCase(modeHint);
        int rowBytes = isBw ? (width / 8) : width;
        List<byte[]> rows = new ArrayList<>();
        for (Pkt p : pkts) {
            if (p.hdr == 0) {
                byte[] blank = new byte[rowBytes];
                Arrays.fill(blank, (byte) (isBw ? 0x00 : 0xFF));
                rows.add(blank);
            } else {
                boolean isRle = (useB4 && (p.hdr & 0x02) != 0) || (p.data.length != rowBytes);
                rows.add(isRle ? unpackBits(p.data, rowBytes, isBw ? 0 : 255) : Arrays.copyOf(p.data, rowBytes));
            }
        }
        int h = Math.max(1, rows.size());
        int rw = isBw ? Math.min(width, rowBytes * 8) : width;
        int[] px = new int[rw * h];
        for (int y = 0; y < rows.size(); y++) {
            byte[] r = rows.get(y);
            for (int x = 0; x < rw; x++) {
                int v = isBw ? ((((r[x >> 3] & 0xFF) >> (7 - (x & 7))) & 1) != 0 ? 0 : 255) : (r[x] & 0xFF);
                px[y * rw + x] = Color.rgb(v, v, v);
            }
        }
        return Bitmap.createBitmap(px, rw, h, Bitmap.Config.ARGB_8888);
    }

    public static Bitmap applyAdjust(Bitmap src, int brightness, int contrast) {
        if (brightness == 0 && contrast == 0) return src;
        Bitmap out = Bitmap.createBitmap(src.getWidth(), src.getHeight(), Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(out);
        float cScale = Math.max(0.2f, 1.0f + contrast / 60f);
        float bShift = brightness * 2.55f + 128f * (1f - cScale);
        ColorMatrix cm = new ColorMatrix(new float[]{
            cScale, 0, 0, 0, bShift,
            0, cScale, 0, 0, bShift,
            0, 0, cScale, 0, bShift,
            0, 0, 0, 1, 0
        });
        Paint p = new Paint();
        p.setColorFilter(new ColorMatrixColorFilter(cm));
        c.drawBitmap(src, 0, 0, p);
        return out;
    }

    public static void writePdf(List<Bitmap> pages, List<int[]> adjustments, OutputStream os) throws Exception {
        PdfDocument doc = new PdfDocument();
        for (int i = 0; i < pages.size(); i++) {
            int[] adj = (adjustments != null && i < adjustments.size()) ? adjustments.get(i) : new int[]{0, 0};
            Bitmap bmp = applyAdjust(pages.get(i), adj[0], adj[1]);
            PdfDocument.PageInfo info = new PdfDocument.PageInfo.Builder(595, 842, i + 1).create();
            PdfDocument.Page page = doc.startPage(info);
            Canvas c = page.getCanvas();
            float s = Math.min(575f / bmp.getWidth(), 822f / bmp.getHeight());
            float dw = bmp.getWidth() * s, dh = bmp.getHeight() * s;
            android.graphics.RectF dst = new android.graphics.RectF((595f - dw) / 2f, (842f - dh) / 2f, (595f + dw) / 2f, (842f + dh) / 2f);
            c.drawBitmap(bmp, null, dst, new Paint(Paint.FILTER_BITMAP_FLAG));
            doc.finishPage(page);
            if (bmp != pages.get(i)) bmp.recycle();
        }
        doc.writeTo(os);
        doc.close();
    }

    private static int clamp(int v) { return v < 0 ? 0 : Math.min(255, v); }
}

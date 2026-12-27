package com.chc.printer;

import android.content.ContentResolver;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.pdf.PdfRenderer;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;

import org.xmlpull.v1.XmlPullParser;
import org.xmlpull.v1.XmlPullParserFactory;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

public class BrotherHbpEncoder {

    private static final int[][] BAYER4 = {
        { 15, 135,  45, 165},
        {195,  75, 225, 105},
        { 60, 180,  30, 150},
        {240, 120, 210,  90}
    };

    public static List<Bitmap> renderPdf(ContentResolver cr, Uri uri, int dpi, String paper) throws Exception {
        int[] dims = pageDims(dpi, paper);
        int pw = dims[0], ph = dims[1];
        List<Bitmap> out = new ArrayList<>();
        try (ParcelFileDescriptor pfd = cr.openFileDescriptor(uri, "r");
             PdfRenderer renderer = new PdfRenderer(pfd)) {
            int count = renderer.getPageCount();
            for (int i = 0; i < count; i++) {
                try (PdfRenderer.Page page = renderer.openPage(i)) {
                    Bitmap bmp = Bitmap.createBitmap(pw, ph, Bitmap.Config.ARGB_8888);
                    bmp.eraseColor(Color.WHITE);
                    // Scale page to fit printable A4/Letter canvas preserving aspect ratio
                    float sx = (float) pw / Math.max(1, page.getWidth());
                    float sy = (float) ph / Math.max(1, page.getHeight());
                    float s = Math.min(sx, sy);
                    int dw = Math.round(page.getWidth() * s);
                    int dh = Math.round(page.getHeight() * s);
                    int dx = (pw - dw) / 2;
                    int dy = (ph - dh) / 2;
                    android.graphics.Matrix m = new android.graphics.Matrix();
                    m.postScale(s, s);
                    m.postTranslate(dx, dy);
                    page.render(bmp, null, m, PdfRenderer.Page.RENDER_MODE_FOR_PRINT);
                    out.add(bmp);
                }
            }
        }
        return out;
    }

    public static String extractDocxText(InputStream is) throws Exception {
        StringBuilder sb = new StringBuilder();
        try (ZipInputStream zis = new ZipInputStream(is)) {
            ZipEntry entry;
            while ((entry = zis.getNextEntry()) != null) {
                if ("word/document.xml".equals(entry.getName())) {
                    XmlPullParserFactory factory = XmlPullParserFactory.newInstance();
                    factory.setNamespaceAware(true);
                    XmlPullParser parser = factory.newPullParser();
                    parser.setInput(zis, "UTF-8");
                    int event = parser.getEventType();
                    StringBuilder para = new StringBuilder();
                    boolean inCell = false;
                    while (event != XmlPullParser.END_DOCUMENT) {
                        String name = parser.getName();
                        if (event == XmlPullParser.START_TAG) {
                            if ("tc".equals(name)) inCell = true;
                            else if ("tab".equals(name)) para.append("    ");
                            else if ("br".equals(name)) para.append("\n");
                        } else if (event == XmlPullParser.TEXT) {
                            para.append(parser.getText());
                        } else if (event == XmlPullParser.END_TAG) {
                            if ("p".equals(name)) {
                                if (inCell) {
                                    para.append(" | ");
                                } else {
                                    sb.append(para.toString().trim()).append("\n");
                                    para.setLength(0);
                                }
                            } else if ("tc".equals(name)) {
                                inCell = false;
                            } else if ("tr".equals(name)) {
                                sb.append(para.toString().trim()).append("\n");
                                para.setLength(0);
                            }
                        }
                        event = parser.next();
                    }
                    break;
                }
            }
        }
        return sb.toString();
    }

    public static List<Bitmap> renderTextPages(String text, int dpi, String paper) {
        int[] dims = pageDims(dpi, paper);
        int pw = dims[0], ph = dims[1];
        int margin = Math.round(0.45f * dpi);
        int contentW = Math.max(200, pw - 2 * margin);
        int contentH = Math.max(200, ph - 2 * margin);

        TextPaint tp = new TextPaint(Paint.ANTI_ALIAS_FLAG);
        tp.setColor(Color.BLACK);
        tp.setTextSize(dpi * 11.5f / 72f);

        String safeText = (text == null || text.isEmpty()) ? " " : text;
        StaticLayout layout = StaticLayout.Builder.obtain(safeText, 0, safeText.length(), tp, contentW)
                .setAlignment(Layout.Alignment.ALIGN_NORMAL)
                .setLineSpacing(4f, 1.15f)
                .build();

        List<Bitmap> pages = new ArrayList<>();
        int totalLines = layout.getLineCount();
        int lineIdx = 0;
        while (lineIdx < totalLines || pages.isEmpty()) {
            Bitmap bmp = Bitmap.createBitmap(pw, ph, Bitmap.Config.ARGB_8888);
            bmp.eraseColor(Color.WHITE);
            Canvas c = new Canvas(bmp);
            int pageTop = (lineIdx < totalLines) ? layout.getLineTop(lineIdx) : 0;
            int lastFitLine = lineIdx;
            while (lastFitLine < totalLines) {
                if (layout.getLineBottom(lastFitLine) - pageTop > contentH && lastFitLine > lineIdx) {
                    break;
                }
                lastFitLine++;
            }
            c.save();
            c.clipRect(margin, margin, pw - margin, ph - margin);
            c.translate(margin, margin - pageTop);
            layout.draw(c);
            c.restore();
            pages.add(bmp);
            if (lastFitLine <= lineIdx) break;
            lineIdx = lastFitLine;
        }
        return pages;
    }

    public static List<Bitmap> renderImage(ContentResolver cr, Uri uri, int dpi, String paper) throws Exception {
        int[] dims = pageDims(dpi, paper);
        int pw = dims[0], ph = dims[1];
        Bitmap raw;
        try (InputStream is = cr.openInputStream(uri)) {
            raw = BitmapFactory.decodeStream(is);
        }
        if (raw == null) throw new IllegalArgumentException("Unsupported image file");
        Bitmap page = Bitmap.createBitmap(pw, ph, Bitmap.Config.ARGB_8888);
        page.eraseColor(Color.WHITE);
        float s = Math.min((float) (pw - 40) / raw.getWidth(), (float) (ph - 40) / raw.getHeight());
        int dw = Math.max(1, Math.round(raw.getWidth() * s));
        int dh = Math.max(1, Math.round(raw.getHeight() * s));
        Bitmap scaled = Bitmap.createScaledBitmap(raw, dw, dh, true);
        Canvas c = new Canvas(page);
        c.drawBitmap(scaled, (pw - dw) / 2f, (ph - dh) / 2f, null);
        if (scaled != raw) scaled.recycle();
        raw.recycle();
        List<Bitmap> out = new ArrayList<>();
        out.add(page);
        return out;
    }

    public static byte[] encodePagesToHbp(
            List<Bitmap> pages, String jobName, int dpi, String paper,
            int copies, boolean eco, boolean duplex, String binding, boolean dither) throws Exception {
        ByteArrayOutputStream out = new ByteArrayOutputStream(64 * 1024);
        byte[] leadZeros = new byte[128];
        out.write(leadZeros);

        StringBuilder pjl = new StringBuilder();
        pjl.append("\u001B%-12345X@PJL\n");
        pjl.append("@PJL JOB NAME=\"").append(jobName.replace("\"", "")).append("\"\n");
        pjl.append("@PJL SET RAS1200MODE = ").append(dpi >= 600 ? "TRUE" : "FALSE").append("\n");
        pjl.append("@PJL SET RESOLUTION = ").append(dpi).append("\n");
        pjl.append("@PJL SET ECONOMODE = ").append(eco ? "ON" : "OFF").append("\n");
        pjl.append("@PJL SET SOURCETRAY = AUTO\n");
        pjl.append("@PJL SET MEDIATYPE = REGULAR\n");
        pjl.append("@PJL SET PAPER = ").append(paper.toUpperCase()).append("\n");
        pjl.append("@PJL SET PAGEPROTECT = AUTO\n");
        pjl.append("@PJL SET ORIENTATION = PORTRAIT\n");
        if (duplex) {
            pjl.append("@PJL SET DUPLEX = ON\n@PJL SET BINDING = ")
               .append("short".equalsIgnoreCase(binding) ? "SHORTEDGE" : "LONGEDGE").append("\n");
        } else {
            pjl.append("@PJL SET DUPLEX = OFF\n");
        }
        pjl.append("@PJL ENTER LANGUAGE = PCL\n\u001BE\u001B&l").append(Math.max(1, copies)).append("X");
        if (duplex) pjl.append("\u001B&l").append("short".equalsIgnoreCase(binding) ? "2" : "1").append("S");
        out.write(pjl.toString().getBytes(StandardCharsets.US_ASCII));

        int[] dims = pageDims(dpi, paper);
        int pw = dims[0], ph = dims[1];
        int rowBytes = pw / 8;
        int[] pxRow = new int[pw];
        byte[] packed = new byte[rowBytes];

        for (int pIdx = 0; pIdx < pages.size(); pIdx++) {
            out.write("\u001B*b1030m".getBytes(StandardCharsets.US_ASCII));
            Bitmap src = pages.get(pIdx);
            Bitmap page = (src.getWidth() == pw && src.getHeight() == ph)
                    ? src : Bitmap.createScaledBitmap(src, pw, ph, true);

            int y = 0;
            while (y < ph) {
                int bandLines = Math.min(32, ph - y);
                ByteArrayOutputStream bandData = new ByteArrayOutputStream(bandLines * (rowBytes + 8));
                bandData.write(0);
                bandData.write(bandLines);

                for (int k = 0; k < bandLines; k++) {
                    int yy = y + k;
                    page.getPixels(pxRow, 0, pw, 0, yy, pw, 1);
                    Arrays.fill(packed, (byte) 0);
                    boolean anyBlack = false;
                    for (int x = 0; x < pw; x++) {
                        int c = pxRow[x];
                        int lum = (77 * ((c >> 16) & 0xFF) + 150 * ((c >> 8) & 0xFF) + 29 * (c & 0xFF)) >> 8;
                        int thr = dither ? BAYER4[yy & 3][x & 3] : 160;
                        if (lum < thr) {
                            packed[x >> 3] |= (byte) (0x80 >> (x & 7));
                            anyBlack = true;
                        }
                    }
                    if (!anyBlack) {
                        bandData.write(0xFF);
                    } else {
                        bandData.write(1);
                        writeSubstitute0(packed, bandData);
                    }
                }

                byte[] bBytes = bandData.toByteArray();
                out.write((bBytes.length + "w").getBytes(StandardCharsets.US_ASCII));
                out.write(bBytes);
                y += bandLines;
            }
            if (page != src) page.recycle();
            out.write("1030M\f".getBytes(StandardCharsets.US_ASCII));
        }

        String eoj = "\u001B%-12345X@PJL\n@PJL EOJ NAME=\"" + jobName.replace("\"", "") + "\"\n\u001B%-12345X\n";
        out.write(eoj.getBytes(StandardCharsets.US_ASCII));
        return out.toByteArray();
    }

    private static void writeSubstitute0(byte[] row, ByteArrayOutputStream out) {
        int count = row.length - 1;
        int countLow = Math.min(count, 7);
        out.write(countLow);
        int rem = count - 7;
        if (rem >= 0) {
            while (rem >= 255) {
                out.write(255);
                rem -= 255;
            }
            out.write(rem);
        }
        out.write(row, 0, row.length);
    }

    public static int[] pageDims(int dpi, String paper) {
        double wIn = "LETTER".equalsIgnoreCase(paper) ? 8.50 : 8.27;
        double hIn = "LETTER".equalsIgnoreCase(paper) ? 11.00 : 11.69;
        int w = (int) ((wIn - 16.0 / 72.0) * dpi);
        int h = (int) ((hIn - 24.0 / 72.0) * dpi);
        w = (w / 8) * 8;
        return new int[]{w, h};
    }
}

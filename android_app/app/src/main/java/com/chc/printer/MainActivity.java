package com.chc.printer;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.OpenableColumns;
import android.view.View;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.HttpURLConnection;
import java.net.InetAddress;
import java.net.Socket;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {

    private static final int REQ_PICK_FILE = 101;
    private static final int REQ_SAVE_PDF = 102;

    private final ExecutorService bg = Executors.newCachedThreadPool();
    private final Handler ui = new Handler(Looper.getMainLooper());

    private EditText etHost, etPrintText, etCopies, etHubUrl, etLanCopies;
    private TextView tvTitle, tvStatus, tvPickedFile, tvPrintMsg, tvScanMsg, tvPhotoMsg, tvPgLabel, tvBrLbl, tvCtLbl, tvZoomLbl;
    private Button btnLang, btnTabPrint, btnTabScan, btnTabPhoto, btnAbort, btnPrintNow, btnScanNow, btnScanDrive, btnScanCancel, btnSavePdf, btnCropApply, btnCropClear, btnPhotoOneClick, btnPhotoSendPages;
    private Spinner spPaper, spDpi, spDuplex, spScanSource, spScanMode, spScanDpi, spLanPrinter, spLanDuplex;
    private CheckBox cbEco;
    private ScrollView panelPrint, panelScan, panelPhoto;
    private LinearLayout scanNavBar, scanZoomBar;
    private SeekBar sbBright, sbContr;
    private CropZoomImageView ivScanPreview;
    private final List<String> lanPrinterNames = new ArrayList<>();

    private boolean isVi = true;
    private boolean duplexSupported = true;
    private boolean adfSupported = false;
    private volatile boolean scanCancelReq = false;

    private Uri pickedUri = null;
    private String pickedName = "";

    private final List<Bitmap> scanPages = new ArrayList<>();
    private final List<int[]> scanAdj = new ArrayList<>();
    private int activeIdx = -1;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);
        bindViews();
        setupSpinners();
        setupActions();
        handleIncomingIntent(getIntent());
        startStatusPolling();
        checkGithubUpdate(false);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        handleIncomingIntent(intent);
    }

    private void bindViews() {
        tvTitle = findViewById(R.id.tvTitle);
        tvStatus = findViewById(R.id.tvStatus);
        etHost = findViewById(R.id.etHost);
        btnLang = findViewById(R.id.btnLang);
        btnAbort = findViewById(R.id.btnAbort);
        btnTabPrint = findViewById(R.id.btnTabPrint);
        btnTabScan = findViewById(R.id.btnTabScan);
        btnTabPhoto = findViewById(R.id.btnTabPhoto);
        panelPrint = findViewById(R.id.panelPrint);
        panelScan = findViewById(R.id.panelScan);
        panelPhoto = findViewById(R.id.panelPhoto);

        etHubUrl = findViewById(R.id.etHubUrl);
        etLanCopies = findViewById(R.id.etLanCopies);
        spLanPrinter = findViewById(R.id.spLanPrinter);
        spLanDuplex = findViewById(R.id.spLanDuplex);
        btnPhotoOneClick = findViewById(R.id.btnPhotoOneClick);
        btnPhotoSendPages = findViewById(R.id.btnPhotoSendPages);
        tvPhotoMsg = findViewById(R.id.tvPhotoMsg);

        tvPickedFile = findViewById(R.id.tvPickedFile);
        etPrintText = findViewById(R.id.etPrintText);
        spPaper = findViewById(R.id.spPaper);
        spDpi = findViewById(R.id.spDpi);
        etCopies = findViewById(R.id.etCopies);
        spDuplex = findViewById(R.id.spDuplex);
        cbEco = findViewById(R.id.cbEco);
        btnPrintNow = findViewById(R.id.btnPrintNow);
        tvPrintMsg = findViewById(R.id.tvPrintMsg);

        spScanSource = findViewById(R.id.spScanSource);
        spScanMode = findViewById(R.id.spScanMode);
        spScanDpi = findViewById(R.id.spScanDpi);
        btnScanNow = findViewById(R.id.btnScanNow);
        btnScanDrive = findViewById(R.id.btnScanDrive);
        btnScanCancel = findViewById(R.id.btnScanCancel);
        tvScanMsg = findViewById(R.id.tvScanMsg);
        scanNavBar = findViewById(R.id.scanNavBar);
        scanZoomBar = findViewById(R.id.scanZoomBar);
        tvPgLabel = findViewById(R.id.tvPgLabel);
        tvZoomLbl = findViewById(R.id.tvZoomLbl);
        btnCropApply = findViewById(R.id.btnCropApply);
        btnCropClear = findViewById(R.id.btnCropClear);
        tvBrLbl = findViewById(R.id.tvBrLbl);
        tvCtLbl = findViewById(R.id.tvCtLbl);
        sbBright = findViewById(R.id.sbBright);
        sbContr = findViewById(R.id.sbContr);
        ivScanPreview = findViewById(R.id.ivScanPreview);
        btnSavePdf = findViewById(R.id.btnSavePdf);
    }

    private void setupSpinners() {
        setAdapter(spPaper, new String[]{"A4", "LETTER"});
        setAdapter(spDpi, new String[]{"300 DPI", "600 DPI"});
        spDpi.setSelection(1);
        setAdapter(spDuplex, new String[]{"1 mặt (Off)", "2 mặt cạnh dài", "2 mặt cạnh ngắn"});
        setAdapter(spScanSource, new String[]{"Flatbed (Mặt kính)", "ADF (Tự động cuốn)"});
        setAdapter(spScanMode, new String[]{"Xám (Gray)", "Đen trắng (B&W)", "Màu (Color)"});
        setAdapter(spScanDpi, new String[]{"100 DPI", "150 DPI", "200 DPI", "300 DPI"});
        spScanDpi.setSelection(1);
        setAdapter(spLanPrinter, new String[]{"LBP251"});
        lanPrinterNames.add("LBP251");
        setAdapter(spLanDuplex, new String[]{"2 mặt cạnh dài", "2 mặt cạnh ngắn", "1 mặt"});
    }

    private void setAdapter(Spinner sp, String[] items) {
        ArrayAdapter<String> ad = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, items);
        ad.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        sp.setAdapter(ad);
    }

    private void setupActions() {
        btnLang.setOnClickListener(v -> {
            isVi = !isVi;
            btnLang.setText(isVi ? "EN" : "VI");
            btnTabPrint.setText(isVi ? "IN (PDF / Word / Ảnh)" : "PRINT (PDF / Word / Img)");
            btnTabScan.setText(isVi ? "SCAN (ADF / PDF)" : "SCAN (ADF / PDF)");
            ((Button) findViewById(R.id.btnPickFile)).setText(
                isVi ? "Chọn file đính kèm (Word, PDF, Ảnh...)" : "Attach File (Word, PDF, Image...)");
            btnPrintNow.setText(isVi ? "BẮT ĐẦU IN NGAY" : "PRINT NOW");
            btnScanNow.setText(isVi ? "QUÉT & THÊM TRANG" : "SCAN & APPEND");
            btnScanDrive.setText(isVi ? "Scan ADF → Lưu PDF / Google Drive" : "Scan ADF → Save PDF / Google Drive");
            btnCropApply.setText(isVi ? "Cắt vùng" : "Crop");
            btnCropClear.setText(isVi ? "Bỏ chọn" : "Clear");
            updateScanGallery();
        });

        btnTabPrint.setOnClickListener(v -> {
            panelPrint.setVisibility(View.VISIBLE);
            panelScan.setVisibility(View.GONE);
            panelPhoto.setVisibility(View.GONE);
            btnTabPrint.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF2563EB));
            btnTabScan.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
            btnTabPhoto.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
        });

        btnTabScan.setOnClickListener(v -> {
            panelPrint.setVisibility(View.GONE);
            panelScan.setVisibility(View.VISIBLE);
            panelPhoto.setVisibility(View.GONE);
            btnTabScan.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF2563EB));
            btnTabPrint.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
            btnTabPhoto.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
        });

        btnTabPhoto.setOnClickListener(v -> {
            panelPrint.setVisibility(View.GONE);
            panelScan.setVisibility(View.GONE);
            panelPhoto.setVisibility(View.VISIBLE);
            btnTabPhoto.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF2563EB));
            btnTabPrint.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
            btnTabScan.setBackgroundTintList(android.content.res.ColorStateList.valueOf(0xFF334155));
            loadLanPrinters();
        });

        findViewById(R.id.btnLoadLanPrinters).setOnClickListener(v -> loadLanPrinters());
        btnPhotoOneClick.setOnClickListener(v -> scanAndPhotoLan());
        btnPhotoSendPages.setOnClickListener(v -> sendScanPagesToLan());

        findViewById(R.id.btnDiscover).setOnClickListener(v -> discoverUdp());
        findViewById(R.id.btnCheckOta).setOnClickListener(v -> checkGithubUpdate(true));
        findViewById(R.id.btnTestPage).setOnClickListener(v -> sendTestPage());
        btnAbort.setOnClickListener(v -> abortJob());

        findViewById(R.id.btnPickFile).setOnClickListener(v -> {
            Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            i.addCategory(Intent.CATEGORY_OPENABLE);
            i.setType("*/*");
            i.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{
                "application/pdf",
                "application/msword",
                "application/vnd.openxmlformats-officedocument.wordprocessingml.document",
                "image/*",
                "text/plain"
            });
            startActivityForResult(i, REQ_PICK_FILE);
        });

        btnPrintNow.setOnClickListener(v -> startPrint());
        btnScanNow.setOnClickListener(v -> startScan(false));
        btnScanDrive.setOnClickListener(v -> startScan(true));
        btnScanCancel.setOnClickListener(v -> cancelScan());

        findViewById(R.id.btnPrevPg).setOnClickListener(v -> {
            if (scanPages.size() > 1) {
                activeIdx = (activeIdx - 1 + scanPages.size()) % scanPages.size();
                updateScanGallery();
            }
        });
        findViewById(R.id.btnNextPg).setOnClickListener(v -> {
            if (scanPages.size() > 1) {
                activeIdx = (activeIdx + 1) % scanPages.size();
                updateScanGallery();
            }
        });
        findViewById(R.id.btnMovePrevPg).setOnClickListener(v -> moveScanPage(-1));
        findViewById(R.id.btnMoveNextPg).setOnClickListener(v -> moveScanPage(1));
        ivScanPreview.setOnSelectionListener(hasSel -> {
            btnCropApply.setEnabled(hasSel);
            btnCropClear.setEnabled(hasSel);
        });
        findViewById(R.id.btnZoomIn).setOnClickListener(v -> {
            ivScanPreview.zoomIn();
            tvZoomLbl.setText(ivScanPreview.getZoomLabel());
        });
        findViewById(R.id.btnZoomOut).setOnClickListener(v -> {
            ivScanPreview.zoomOut();
            tvZoomLbl.setText(ivScanPreview.getZoomLabel());
        });
        findViewById(R.id.btnZoomFit).setOnClickListener(v -> {
            ivScanPreview.zoomFit();
            tvZoomLbl.setText(ivScanPreview.getZoomLabel());
        });
        btnCropClear.setOnClickListener(v -> ivScanPreview.clearSelection());
        btnCropApply.setOnClickListener(v -> applyCropSelection());
        findViewById(R.id.btnDelPg).setOnClickListener(v -> {
            if (activeIdx >= 0 && activeIdx < scanPages.size()) {
                scanPages.remove(activeIdx).recycle();
                scanAdj.remove(activeIdx);
                if (activeIdx >= scanPages.size()) activeIdx = scanPages.size() - 1;
                updateScanGallery();
            }
        });
        findViewById(R.id.btnClearPg).setOnClickListener(v -> {
            for (Bitmap b : scanPages) b.recycle();
            scanPages.clear();
            scanAdj.clear();
            activeIdx = -1;
            updateScanGallery();
        });

        SeekBar.OnSeekBarChangeListener sbLst = new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar seekBar, int p, boolean fromUser) {
                int br = sbBright.getProgress() - 50;
                int ct = sbContr.getProgress() - 50;
                tvBrLbl.setText((isVi ? "Độ sáng: " : "Brightness: ") + br);
                tvCtLbl.setText((isVi ? "Tương phản: " : "Contrast: ") + ct);
                if (fromUser && activeIdx >= 0 && activeIdx < scanAdj.size()) {
                    scanAdj.set(activeIdx, new int[]{br, ct});
                    renderPreview();
                }
            }
            @Override public void onStartTrackingTouch(SeekBar s) {}
            @Override public void onStopTrackingTouch(SeekBar s) {}
        };
        sbBright.setOnSeekBarChangeListener(sbLst);
        sbContr.setOnSeekBarChangeListener(sbLst);

        btnSavePdf.setOnClickListener(v -> openSavePdfPicker());
    }

    private void openSavePdfPicker() {
        if (scanPages.isEmpty()) return;
        Intent i = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        i.addCategory(Intent.CATEGORY_OPENABLE);
        i.setType("application/pdf");
        i.putExtra(Intent.EXTRA_TITLE, "CHC_Scan_" + scanPages.size() + "p.pdf");
        startActivityForResult(i, REQ_SAVE_PDF);
    }

    private void handleIncomingIntent(Intent intent) {
        if (intent == null) return;
        String action = intent.getAction();
        Uri u = null;
        if (Intent.ACTION_SEND.equals(action)) {
            u = intent.getParcelableExtra(Intent.EXTRA_STREAM);
        } else if (Intent.ACTION_VIEW.equals(action)) {
            u = intent.getData();
        }
        if (u != null) {
            pickedUri = u;
            pickedName = resolveFileName(u);
            tvPickedFile.setText((isVi ? "Đã đính kèm: " : "Attached: ") + pickedName);
        }
    }

    @Override
    protected void onActivityResult(int reqCode, int resCode, Intent data) {
        super.onActivityResult(reqCode, resCode, data);
        if (resCode != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        if (reqCode == REQ_PICK_FILE) {
            pickedUri = uri;
            pickedName = resolveFileName(uri);
            tvPickedFile.setText((isVi ? "Đã đính kèm: " : "Attached: ") + pickedName);
        } else if (reqCode == REQ_SAVE_PDF) {
            bg.execute(() -> {
                try (OutputStream os = getContentResolver().openOutputStream(uri)) {
                    BrotherScanDecoder.writePdf(scanPages, scanAdj, os);
                    ui.post(() -> tvScanMsg.setText(isVi
                        ? "Đã xuất 1 file PDF gồm " + scanPages.size() + " trang!"
                        : "Saved " + scanPages.size() + "-page PDF!"));
                } catch (Exception e) {
                    ui.post(() -> tvScanMsg.setText("Error: " + e.getMessage()));
                }
            });
        }
    }

    private String resolveFileName(Uri uri) {
        String name = "document";
        try (Cursor c = getContentResolver().query(uri, null, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (idx >= 0) name = c.getString(idx);
            }
        } catch (Exception ignored) {}
        return name;
    }

    private String hostBase() {
        String h = etHost.getText().toString().trim();
        if (h.isEmpty()) h = "chcprinter.local";
        return h;
    }

    private void startStatusPolling() {
        Runnable r = new Runnable() {
            @Override public void run() {
                bg.execute(() -> {
                    try {
                        JSONObject d = httpGetJson("http://" + hostBase() + "/api/status");
                        String model = d.optString("model", "Brother Printer");
                        String sk = d.optString("state_key", "disconnected");
                        String disp = d.optString("display", "");
                        int pjlCode = d.optInt("pjl_code", 0);
                        String ta = d.optString("toner_alert", "");
                        String da = d.optString("drum_alert", "");
                        duplexSupported = d.optBoolean("duplex_supported", true);
                        adfSupported = d.optBoolean("adf_supported", false);
                        JSONObject aj = d.optJSONObject("active_job");
                        boolean active = aj != null && aj.optBoolean("active", false);
                        String hub = d.optString("pc_hub_url", "");
                        String statusText = formatPrinterAlert(model, sk, disp, pjlCode, ta, da);
                        boolean isErr = "paper_jam".equals(sk) || "cover_open".equals(sk) || "paper_empty".equals(sk) ||
                            "replace_toner".equals(sk) || "toner_empty".equals(sk) || "replace_drum".equals(sk) || "error".equals(sk);
                        boolean isWarn = "toner_low".equals(sk) || "drum_low".equals(sk) || !ta.isEmpty() || !da.isEmpty();
                        ui.post(() -> {
                            tvTitle.setText(model + " — CHC Printer");
                            tvStatus.setText(statusText);
                            tvStatus.setTextColor(isErr ? 0xFFF87171 : (isWarn ? 0xFFFBBF24 : 0xFF94A3B8));
                            spDuplex.setEnabled(duplexSupported);
                            if (!duplexSupported) spDuplex.setSelection(0);
                            btnAbort.setVisibility(active ? View.VISIBLE : View.GONE);
                            if (!hub.isEmpty() && etHubUrl.getText().toString().trim().isEmpty()) {
                                etHubUrl.setText(hub);
                                loadLanPrinters();
                            }
                        });
                    } catch (Exception e) {
                        ui.post(() -> tvStatus.setText(isVi ? "Chưa kết nối (" + hostBase() + ")" : "Offline (" + hostBase() + ")"));
                    }
                });
                ui.postDelayed(this, 3000);
            }
        };
        ui.post(r);
    }

    private void discoverUdp() {
        bg.execute(() -> {
            try (DatagramSocket sock = new DatagramSocket()) {
                sock.setBroadcast(true);
                sock.setSoTimeout(1500);
                byte[] req = "DISCOVER_BROTHER_SERVER".getBytes(StandardCharsets.UTF_8);
                sock.send(new DatagramPacket(req, req.length, InetAddress.getByName("255.255.255.255"), 9101));
                byte[] buf = new byte[1024];
                DatagramPacket resp = new DatagramPacket(buf, buf.length);
                sock.receive(resp);
                JSONObject j = new JSONObject(new String(resp.getData(), 0, resp.getLength(), StandardCharsets.UTF_8));
                String ip = j.optString("ip", "");
                if (!ip.isEmpty()) {
                    ui.post(() -> {
                        etHost.setText(ip);
                        Toast.makeText(this, "Found: " + ip, Toast.LENGTH_SHORT).show();
                    });
                }
            } catch (Exception e) {
                ui.post(() -> Toast.makeText(this, isVi ? "Không tìm thấy qua UDP" : "UDP not found", Toast.LENGTH_SHORT).show());
            }
        });
    }

    private void sendTestPage() {
        bg.execute(() -> {
            try {
                httpPost("http://" + hostBase() + "/api/print/test");
                ui.post(() -> Toast.makeText(this, isVi ? "Đã gửi trang in test!" : "Test page sent!", Toast.LENGTH_SHORT).show());
            } catch (Exception e) {
                ui.post(() -> Toast.makeText(this, "Err: " + e.getMessage(), Toast.LENGTH_SHORT).show());
            }
        });
    }

    private void abortJob() {
        bg.execute(() -> {
            try {
                httpPost("http://" + hostBase() + "/api/job/abort");
            } catch (Exception ignored) {}
        });
    }

    private void startPrint() {
        final String txt = etPrintText.getText().toString();
        if (pickedUri == null && txt.trim().isEmpty()) {
            tvPrintMsg.setText(isVi ? "Hãy chọn file (PDF/Word/Ảnh) hoặc nhập văn bản!" : "Select a file or enter text!");
            return;
        }
        final String paper = spPaper.getSelectedItem().toString();
        final int dpi = spDpi.getSelectedItemPosition() == 0 ? 300 : 600;
        int copies = 1;
        try { copies = Math.max(1, Integer.parseInt(etCopies.getText().toString().trim())); } catch (Exception ignored) {}
        final int fCopies = copies;
        final int dupSel = spDuplex.getSelectedItemPosition();
        final boolean duplex = duplexSupported && dupSel > 0;
        final String binding = (dupSel == 2) ? "short" : "long";
        final boolean eco = cbEco.isChecked();
        final String host = hostBase();

        btnPrintNow.setEnabled(false);
        tvPrintMsg.setText(isVi ? "Đang xử lý tài liệu & gửi máy in..." : "Rendering & sending to printer...");

        bg.execute(() -> {
            try {
                byte[] hbp;
                if (pickedUri == null) {
                    List<Bitmap> pgs = BrotherHbpEncoder.renderTextPages(txt, Math.min(dpi, 300), paper);
                    hbp = BrotherHbpEncoder.encodePagesToHbp(pgs, "MobileText", Math.min(dpi, 300), paper, fCopies, eco, duplex, binding, false);
                } else {
                    String lower = pickedName.toLowerCase();
                    if (lower.endsWith(".prn") || lower.endsWith(".pjl") || lower.endsWith(".bin")) {
                        hbp = readAll(getContentResolver().openInputStream(pickedUri));
                    } else if (lower.endsWith(".pdf")) {
                        int effDpi = Math.min(dpi, 300);
                        List<Bitmap> pgs = BrotherHbpEncoder.renderPdf(getContentResolver(), pickedUri, effDpi, paper);
                        hbp = BrotherHbpEncoder.encodePagesToHbp(pgs, pickedName, effDpi, paper, fCopies, eco, duplex, binding, true);
                    } else if (lower.endsWith(".docx")) {
                        String docTxt = BrotherHbpEncoder.extractDocxText(getContentResolver().openInputStream(pickedUri));
                        int effDpi = Math.min(dpi, 300);
                        List<Bitmap> pgs = BrotherHbpEncoder.renderTextPages(docTxt, effDpi, paper);
                        hbp = BrotherHbpEncoder.encodePagesToHbp(pgs, pickedName, effDpi, paper, fCopies, eco, duplex, binding, false);
                    } else if (lower.endsWith(".txt")) {
                        String tStr = new String(readAll(getContentResolver().openInputStream(pickedUri)), StandardCharsets.UTF_8);
                        int effDpi = Math.min(dpi, 300);
                        List<Bitmap> pgs = BrotherHbpEncoder.renderTextPages(tStr, effDpi, paper);
                        hbp = BrotherHbpEncoder.encodePagesToHbp(pgs, pickedName, effDpi, paper, fCopies, eco, duplex, binding, false);
                    } else {
                        List<Bitmap> pgs = BrotherHbpEncoder.renderImage(getContentResolver(), pickedUri, Math.min(dpi, 300), paper);
                        hbp = BrotherHbpEncoder.encodePagesToHbp(pgs, pickedName, Math.min(dpi, 300), paper, fCopies, eco, duplex, binding, true);
                    }
                }
                sendRaw9100(host, hbp);
                final int kb = hbp.length / 1024;
                ui.post(() -> {
                    btnPrintNow.setEnabled(true);
                    tvPrintMsg.setText((isVi ? "Đã gửi lệnh in thành công! (" : "Print sent! (") + kb + " KB)");
                });
            } catch (Exception e) {
                ui.post(() -> {
                    btnPrintNow.setEnabled(true);
                    tvPrintMsg.setText("Error: " + e.getMessage());
                });
            }
        });
    }

    private void startScan(final boolean autoSavePdf) {
        scanCancelReq = false;
        btnScanNow.setEnabled(false);
        btnScanDrive.setEnabled(false);
        btnScanCancel.setEnabled(true);

        final String initialSrc = autoSavePdf ? "adf" : ((spScanSource.getSelectedItemPosition() == 1) ? "adf" : "fb");
        final int mPos = spScanMode.getSelectedItemPosition();
        final String mode = (mPos == 1) ? "bw" : ((mPos == 2) ? "color" : "gray");
        final int[] dpis = {100, 150, 200, 300};
        final int dpi = dpis[spScanDpi.getSelectedItemPosition()];
        final String host = hostBase();

        bg.execute(() -> {
            int adfCount = 0;
            String curSrc = initialSrc;
            try {
                while (!scanCancelReq) {
                    final int pgNum = adfCount + 1;
                    final String reqSrc = curSrc;
                    ui.post(() -> tvScanMsg.setText("adf".equals(reqSrc)
                        ? (isVi ? "Đang cuốn & quét trang ADF #" + pgNum + "..." : "Feeding ADF page #" + pgNum + "...")
                        : (isVi ? "Đang quét từ máy in..." : "Scanning...")));

                    URL u = new URL("http://" + host + "/api/scan?mode=" + mode + "&dpi=" + dpi + "&paper=A4&source=" + reqSrc);
                    HttpURLConnection conn = (HttpURLConnection) u.openConnection();
                    conn.setConnectTimeout(8000);
                    conn.setReadTimeout(90000);
                    conn.setRequestProperty("X-Client-Name", "CHC-Android");
                    conn.setRequestProperty("X-Client-Kind", "mobile_hub");

                    int code = conn.getResponseCode();
                    if (code == 204) {
                        if (autoSavePdf && "adf".equals(reqSrc) && adfCount == 0) {
                            curSrc = "fb";
                            continue;
                        }
                        final int doneCnt = adfCount;
                        ui.post(() -> tvScanMsg.setText(doneCnt == 0
                            ? (isVi ? "Khay ADF đang trống! Không quét mặt kính." : "ADF tray is empty!")
                            : (isVi ? "Đã hoàn thành quét " + doneCnt + " trang từ khay ADF!" : "ADF finished " + doneCnt + " pages!")));
                        break;
                    }
                    if (code != 200) throw new RuntimeException("HTTP " + code);
                    String infoHdr = conn.getHeaderField("X-Brother-Scan-Info");
                    byte[] raw = readAll(conn.getInputStream());
                    conn.disconnect();

                    Bitmap bmp = BrotherScanDecoder.decode(raw, infoHdr, mode);
                    adfCount++;
                    final int capturedCount = adfCount;
                    ui.post(() -> {
                        if (autoSavePdf && capturedCount == 1) {
                            scanPages.clear();
                            scanAdj.clear();
                        }
                        scanPages.add(bmp);
                        scanAdj.add(new int[]{0, 0});
                        activeIdx = scanPages.size() - 1;
                        updateScanGallery();
                        tvScanMsg.setText((isVi ? "Quét xong trang " : "Scanned page ") + scanPages.size() + " (" + bmp.getWidth() + "x" + bmp.getHeight() + ")");
                    });

                    if (!"adf".equals(reqSrc)) break;
                }
            } catch (Exception e) {
                ui.post(() -> tvScanMsg.setText("Error: " + e.getMessage()));
            }
            final int totalScanned = adfCount;
            ui.post(() -> {
                btnScanNow.setEnabled(true);
                btnScanDrive.setEnabled(true);
                btnScanCancel.setEnabled(false);
                if (autoSavePdf && totalScanned > 0) {
                    openSavePdfPicker();
                }
            });
        });
    }

    private void cancelScan() {
        scanCancelReq = true;
        bg.execute(() -> {
            try { httpPost("http://" + hostBase() + "/api/scan/cancel"); } catch (Exception ignored) {}
        });
    }

    private void updateScanGallery() {
        int n = scanPages.size();
        btnSavePdf.setEnabled(n > 0);
        btnSavePdf.setText(n > 0
            ? (isVi ? "LƯU 1 FILE PDF (" + n + " TRANG)" : "SAVE 1 PDF (" + n + " PAGES)")
            : (isVi ? "LƯU 1 FILE PDF (TẤT CẢ TRANG)" : "SAVE 1 PDF (ALL PAGES)"));
        if (n == 0) {
            scanNavBar.setVisibility(View.GONE);
            scanZoomBar.setVisibility(View.GONE);
            ivScanPreview.setImageBitmap(null);
            return;
        }
        activeIdx = Math.max(0, Math.min(activeIdx, n - 1));
        scanNavBar.setVisibility(View.VISIBLE);
        scanZoomBar.setVisibility(View.VISIBLE);
        tvPgLabel.setText((activeIdx + 1) + " / " + n);
        tvZoomLbl.setText(ivScanPreview.getZoomLabel());
        int[] adj = scanAdj.get(activeIdx);
        sbBright.setProgress(adj[0] + 50);
        sbContr.setProgress(adj[1] + 50);
        renderPreview();
    }

    private void moveScanPage(int delta) {
        int i = activeIdx, j = activeIdx + delta;
        if (i < 0 || i >= scanPages.size() || j < 0 || j >= scanPages.size()) return;
        Bitmap tmpB = scanPages.get(i);
        scanPages.set(i, scanPages.get(j));
        scanPages.set(j, tmpB);
        int[] tmpA = scanAdj.get(i);
        scanAdj.set(i, scanAdj.get(j));
        scanAdj.set(j, tmpA);
        activeIdx = j;
        updateScanGallery();
    }

    private void applyCropSelection() {
        if (activeIdx < 0 || activeIdx >= scanPages.size()) return;
        android.graphics.Rect r = ivScanPreview.getCropRectInBitmap();
        if (r == null) return;
        Bitmap orig = scanPages.get(activeIdx);
        Bitmap cropped = Bitmap.createBitmap(orig, r.left, r.top, r.width(), r.height());
        orig.recycle();
        scanPages.set(activeIdx, cropped);
        ivScanPreview.zoomFit();
        updateScanGallery();
    }

    private void renderPreview() {
        if (activeIdx < 0 || activeIdx >= scanPages.size()) return;
        int[] adj = scanAdj.get(activeIdx);
        Bitmap orig = scanPages.get(activeIdx);
        if (adj[0] == 0 && adj[1] == 0) {
            ivScanPreview.setImageBitmap(orig);
        } else {
            ivScanPreview.setImageBitmap(BrotherScanDecoder.applyAdjust(orig, adj[0], adj[1]));
        }
    }

    private static final String GITHUB_RELEASES_API = "https://api.github.com/repos/chihieu49/CHC-Brother-PrintServer/releases/latest";
    private static final String APP_VERSION = "1.2.0";

    private void checkGithubUpdate(final boolean userInitiated) {
        if (userInitiated) {
            Toast.makeText(this, isVi ? "Đang kiểm tra bản cập nhật GitHub..." : "Checking GitHub updates...", Toast.LENGTH_SHORT).show();
        }
        bg.execute(() -> {
            try {
                HttpURLConnection c = (HttpURLConnection) new URL(GITHUB_RELEASES_API).openConnection();
                c.setRequestProperty("Accept", "application/vnd.github+json");
                c.setRequestProperty("User-Agent", "CHCPrinter-Android");
                c.setConnectTimeout(4500);
                c.setReadTimeout(4500);
                if (c.getResponseCode() != 200) {
                    c.disconnect();
                    if (userInitiated) {
                        ui.post(() -> Toast.makeText(this, isVi ? "Chưa có bản phát hành trên GitHub" : "No release found on GitHub", Toast.LENGTH_SHORT).show());
                    }
                    return;
                }
                byte[] b = readAll(c.getInputStream());
                c.disconnect();
                JSONObject rel = new JSONObject(new String(b, StandardCharsets.UTF_8));
                String tag = rel.optString("tag_name", "").replaceFirst("^[vV]", "").trim();
                String notes = rel.optString("body", "");
                String htmlUrl = rel.optString("html_url", "https://github.com/chihieu49/CHC-Brother-PrintServer/releases");
                String apkUrl = "";
                org.json.JSONArray assets = rel.optJSONArray("assets");
                if (assets != null) {
                    for (int i = 0; i < assets.length(); i++) {
                        JSONObject a = assets.getJSONObject(i);
                        String name = a.optString("name", "").toLowerCase();
                        if (name.endsWith(".apk")) {
                            apkUrl = a.optString("browser_download_url", "");
                            break;
                        }
                    }
                }
                final String fTag = tag;
                final String fNotes = notes;
                final String fApkUrl = apkUrl;
                final String fHtmlUrl = htmlUrl;
                if (!tag.isEmpty() && compareVersions(tag, APP_VERSION) > 0) {
                    ui.post(() -> showUpdateDialog(fTag, fNotes, fApkUrl, fHtmlUrl));
                } else if (userInitiated) {
                    ui.post(() -> Toast.makeText(this,
                        (isVi ? "Bạn đang dùng bản mới nhất (v" : "Already up to date (v") + APP_VERSION + ")",
                        Toast.LENGTH_SHORT).show());
                }
            } catch (Exception e) {
                if (userInitiated) {
                    ui.post(() -> Toast.makeText(this, "OTA Check: " + e.getMessage(), Toast.LENGTH_SHORT).show());
                }
            }
        });
    }

    private static int compareVersions(String a, String b) {
        String[] pa = a.split("\\.");
        String[] pb = b.split("\\.");
        int n = Math.max(pa.length, pb.length);
        for (int i = 0; i < n; i++) {
            int va = 0, vb = 0;
            try { if (i < pa.length) va = Integer.parseInt(pa[i].replaceAll("[^0-9]", "")); } catch (Exception ignored) {}
            try { if (i < pb.length) vb = Integer.parseInt(pb[i].replaceAll("[^0-9]", "")); } catch (Exception ignored) {}
            if (va != vb) return Integer.compare(va, vb);
        }
        return 0;
    }

    private void showUpdateDialog(String newVer, String notes, String apkUrl, String htmlUrl) {
        String msg = (isVi ? "Đã có phiên bản mới v" : "New version available: v") + newVer +
            (isVi ? "\nPhiên bản hiện tại: v" : "\nCurrent version: v") + APP_VERSION +
            (notes.isEmpty() ? "" : "\n\n" + notes);
        android.app.AlertDialog.Builder b = new android.app.AlertDialog.Builder(this)
            .setTitle(isVi ? "Cập nhật OTA CHCPrinter" : "CHCPrinter OTA Update")
            .setMessage(msg)
            .setNegativeButton(isVi ? "Để sau" : "Later", null);
        if (!apkUrl.isEmpty()) {
            b.setPositiveButton(isVi ? "Tải & Cài đặt APK" : "Download & Install", (d, w) -> downloadAndInstallApk(apkUrl));
        } else {
            b.setPositiveButton("GitHub", (d, w) -> startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(htmlUrl))));
        }
        b.show();
    }

    private void downloadAndInstallApk(final String apkUrl) {
        Toast.makeText(this, isVi ? "Đang tải bản cập nhật APK..." : "Downloading APK update...", Toast.LENGTH_LONG).show();
        bg.execute(() -> {
            try {
                HttpURLConnection c = (HttpURLConnection) new URL(apkUrl).openConnection();
                c.setInstanceFollowRedirects(true);
                c.setConnectTimeout(10000);
                c.setReadTimeout(60000);
                byte[] data = readAll(c.getInputStream());
                c.disconnect();
                java.io.File out = new java.io.File(getCacheDir(), "update.apk");
                try (java.io.FileOutputStream fos = new java.io.FileOutputStream(out)) {
                    fos.write(data);
                }
                ui.post(() -> {
                    Uri uri = Uri.parse("content://" + ApkFileProvider.AUTHORITY + "/update.apk");
                    Intent intent = new Intent(Intent.ACTION_VIEW);
                    intent.setDataAndType(uri, "application/vnd.android.package-archive");
                    intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_ACTIVITY_NEW_TASK);
                    startActivity(intent);
                });
            } catch (Exception e) {
                ui.post(() -> Toast.makeText(this, "Download failed: " + e.getMessage(), Toast.LENGTH_LONG).show());
            }
        });
    }

    private String formatPrinterAlert(String model, String sk, String disp, int code, String ta, String da) {
        String stLabel = sk;
        if ("ready".equals(sk)) stLabel = isVi ? "✅ Sẵn sàng" : "✅ Ready";
        else if ("sleep".equals(sk)) stLabel = isVi ? "🌙 Đang ngủ (Sleep)" : "🌙 Sleep";
        else if ("printing".equals(sk)) stLabel = isVi ? "🖨️ Đang in..." : "🖨️ Printing...";
        else if ("scanning".equals(sk)) stLabel = isVi ? "📄 Đang quét..." : "📄 Scanning...";
        else if ("paper_jam".equals(sk)) stLabel = isVi ? "📄⚠️ KẸT GIẤY — Mở nắp kéo giấy kẹt ra" : "📄⚠️ PAPER JAM — Open cover & remove jam";
        else if ("cover_open".equals(sk)) stLabel = isVi ? "📂⚠️ NẮP MÁY ĐANG MỞ — Đóng kín nắp máy" : "📂⚠️ COVER OPEN — Close cover firmly";
        else if ("paper_empty".equals(sk)) stLabel = isVi ? "📑⚠️ HẾT GIẤY — Nạp thêm giấy vào khay" : "📑⚠️ OUT OF PAPER — Load paper";
        else if ("replace_toner".equals(sk)) stLabel = isVi ? "⚫❌ THAY HỘP MỰC — Hộp mực hết hoặc lỗi" : "⚫❌ REPLACE TONER";
        else if ("toner_empty".equals(sk)) stLabel = isVi ? "⚫❌ HẾT MỰC — Thay hộp mực mới" : "⚫❌ TONER EMPTY";
        else if ("toner_low".equals(sk)) stLabel = isVi ? "⚫⚠️ Sắp hết mực — Chuẩn bị mực mới" : "⚫⚠️ Toner Low";
        else if ("replace_drum".equals(sk)) stLabel = isVi ? "🛢️❌ THAY TRỐNG (DRUM) — Hết tuổi thọ" : "🛢️❌ REPLACE DRUM";
        else if ("drum_low".equals(sk)) stLabel = isVi ? "🛢️⚠️ Sắp hết hạn Drum — Chuẩn bị thay trống" : "🛢️⚠️ Drum Near End";
        else if ("error".equals(sk)) stLabel = isVi ? "⚠️ LỖI MÁY IN — Kiểm tra máy in" : "⚠️ PRINTER ERROR";
        else if ("disconnected".equals(sk)) stLabel = isVi ? "🔌 Chưa cắm cáp USB" : "🔌 USB Disconnected";

        StringBuilder sb = new StringBuilder(model).append(" • ").append(stLabel);
        if (!ta.isEmpty() && !sk.contains("toner")) {
            sb.append(" • ").append("low".equals(ta) ? (isVi ? "⚫⚠️ Sắp hết mực" : "Toner Low") : (isVi ? "⚫❌ Hết/Thay mực" : "Replace Toner"));
        }
        if (!da.isEmpty() && !sk.contains("drum")) {
            sb.append(" • ").append("low".equals(da) ? (isVi ? "🛢️⚠️ Sắp hết hạn Drum" : "Drum Near End") : (isVi ? "🛢️❌ Thay Drum" : "Replace Drum"));
        }
        if (!disp.isEmpty() && !"Ready".equalsIgnoreCase(disp)) sb.append(" (").append(disp).append(")");
        return sb.toString();
    }

    private String hubBase() {
        String h = etHubUrl.getText().toString().trim().replaceAll("/+$", "");
        return h;
    }

    private void loadLanPrinters() {
        final String hub = hubBase();
        if (hub.isEmpty()) {
            ui.post(() -> tvPhotoMsg.setText(isVi ? "Mở Desktop App trên PC để tự nhận PC Hub (:8088) hoặc nhập URL." : "Open Desktop App on PC to auto-detect PC Hub (:8088)."));
            return;
        }
        bg.execute(() -> {
            try {
                HttpURLConnection c = (HttpURLConnection) new URL(hub + "/api/lan_printers").openConnection();
                c.setConnectTimeout(2500); c.setReadTimeout(4000);
                byte[] b = readAll(c.getInputStream()); c.disconnect();
                org.json.JSONArray arr = new org.json.JSONArray(new String(b, StandardCharsets.UTF_8));
                final List<String> labels = new ArrayList<>();
                final List<String> names = new ArrayList<>();
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject o = arr.getJSONObject(i);
                    String nm = o.optString("name", "");
                    String pt = o.optString("port", "");
                    if (!nm.isEmpty()) {
                        names.add(nm);
                        labels.add(pt.isEmpty() ? nm : (nm + " (" + pt + ")"));
                    }
                }
                ui.post(() -> {
                    if (!labels.isEmpty()) {
                        lanPrinterNames.clear();
                        lanPrinterNames.addAll(names);
                        setAdapter(spLanPrinter, labels.toArray(new String[0]));
                        tvPhotoMsg.setText((isVi ? "Đã tải máy in LAN: " : "Loaded LAN printers: ") + labels.size());
                    }
                });
            } catch (Exception e) {
                ui.post(() -> tvPhotoMsg.setText("PC Hub Error: " + e.getMessage()));
            }
        });
    }

    private String selectedLanPrinter() {
        int idx = spLanPrinter.getSelectedItemPosition();
        if (idx >= 0 && idx < lanPrinterNames.size()) return lanPrinterNames.get(idx);
        return "LBP251";
    }

    private String selectedLanDuplex() {
        int pos = spLanDuplex.getSelectedItemPosition();
        return (pos == 1) ? "short" : ((pos == 2) ? "off" : "long");
    }

    private int selectedLanCopies() {
        try { return Math.max(1, Integer.parseInt(etLanCopies.getText().toString().trim())); }
        catch (Exception e) { return 1; }
    }

    private void scanAndPhotoLan() {
        final String hub = hubBase();
        if (hub.isEmpty()) {
            tvPhotoMsg.setText(isVi ? "Chưa có URL PC Hub (:8088)!" : "Missing PC Hub URL!");
            return;
        }
        final String pr = selectedLanPrinter();
        final String dup = selectedLanDuplex();
        final int cop = selectedLanCopies();
        btnPhotoOneClick.setEnabled(false);
        tvPhotoMsg.setText(isVi ? "Đang Scan ADF & Photo 2 mặt sang " + pr + "..." : "Scanning ADF & printing duplex to " + pr + "...");
        bg.execute(() -> {
            try {
                String u = hub + "/api/photo_lan_scan?printer=" + java.net.URLEncoder.encode(pr, "UTF-8") +
                    "&duplex=" + dup + "&copies=" + cop + "&mode=gray&dpi=150";
                HttpURLConnection c = (HttpURLConnection) new URL(u).openConnection();
                c.setRequestMethod("POST");
                c.setConnectTimeout(5000);
                c.setReadTimeout(120000);
                byte[] b = readAll(c.getInputStream());
                c.disconnect();
                JSONObject res = new JSONObject(new String(b, StandardCharsets.UTF_8));
                ui.post(() -> {
                    btnPhotoOneClick.setEnabled(true);
                    if (res.optBoolean("ok", false)) {
                        tvPhotoMsg.setText("Photo OK (" + res.optInt("pages") + "p x" + res.optInt("copies") + ", " + res.optString("duplex") + ") -> " + res.optString("printer"));
                    } else {
                        tvPhotoMsg.setText("Error: " + res.optString("error", "failed"));
                    }
                });
            } catch (Exception e) {
                ui.post(() -> {
                    btnPhotoOneClick.setEnabled(true);
                    tvPhotoMsg.setText("Error: " + e.getMessage());
                });
            }
        });
    }

    private void sendScanPagesToLan() {
        final String hub = hubBase();
        if (hub.isEmpty()) {
            tvPhotoMsg.setText(isVi ? "Chưa có URL PC Hub (:8088)!" : "Missing PC Hub URL!");
            return;
        }
        if (scanPages.isEmpty()) {
            tvPhotoMsg.setText(isVi ? "Chưa có trang scan nào. Hãy Scan ở tab SCAN hoặc bấm nút 1 chạm!" : "No scanned pages yet!");
            return;
        }
        final String pr = selectedLanPrinter();
        final String dup = selectedLanDuplex();
        final int cop = selectedLanCopies();
        btnPhotoSendPages.setEnabled(false);
        tvPhotoMsg.setText(isVi ? "Đang gửi " + scanPages.size() + " trang sang " + pr + "..." : "Sending " + scanPages.size() + "p to " + pr + "...");
        bg.execute(() -> {
            try {
                ByteArrayOutputStream pdfOut = new ByteArrayOutputStream();
                BrotherScanDecoder.writePdf(scanPages, scanAdj, pdfOut);
                byte[] pdfBytes = pdfOut.toByteArray();

                String boundary = "----CHCPhoto" + System.currentTimeMillis();
                String u = hub + "/api/photo_lan_upload?printer=" + java.net.URLEncoder.encode(pr, "UTF-8") +
                    "&duplex=" + dup + "&copies=" + cop;
                HttpURLConnection c = (HttpURLConnection) new URL(u).openConnection();
                c.setRequestMethod("POST");
                c.setDoOutput(true);
                c.setConnectTimeout(5000);
                c.setReadTimeout(60000);
                c.setRequestProperty("Content-Type", "multipart/form-data; boundary=" + boundary);
                OutputStream os = c.getOutputStream();
                os.write(("--" + boundary + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"scan.pdf\"\r\nContent-Type: application/pdf\r\n\r\n").getBytes(StandardCharsets.UTF_8));
                os.write(pdfBytes);
                os.write(("\r\n--" + boundary + "--\r\n").getBytes(StandardCharsets.UTF_8));
                os.flush();
                os.close();
                byte[] b = readAll(c.getInputStream());
                c.disconnect();
                JSONObject res = new JSONObject(new String(b, StandardCharsets.UTF_8));
                ui.post(() -> {
                    btnPhotoSendPages.setEnabled(true);
                    if (res.optBoolean("ok", false)) {
                        tvPhotoMsg.setText("Photo OK (" + res.optInt("pages") + "p x" + res.optInt("copies") + ", " + res.optString("duplex") + ") -> " + res.optString("printer"));
                    } else {
                        tvPhotoMsg.setText("Error: " + res.optString("error", "failed"));
                    }
                });
            } catch (Exception e) {
                ui.post(() -> {
                    btnPhotoSendPages.setEnabled(true);
                    tvPhotoMsg.setText("Error: " + e.getMessage());
                });
            }
        });
    }

    private static byte[] readAll(InputStream is) throws Exception {
        ByteArrayOutputStream baos = new ByteArrayOutputStream();
        byte[] buf = new byte[16384];
        int r;
        while ((r = is.read(buf)) != -1) baos.write(buf, 0, r);
        is.close();
        return baos.toByteArray();
    }

    private static void sendRaw9100(String host, byte[] data) throws Exception {
        try (Socket s = new Socket(host, 9100)) {
            s.setSoTimeout(30000);
            OutputStream os = s.getOutputStream();
            os.write(data);
            os.flush();
        }
    }

    private static JSONObject httpGetJson(String urlStr) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(urlStr).openConnection();
        c.setConnectTimeout(2500);
        c.setReadTimeout(3000);
        byte[] b = readAll(c.getInputStream());
        c.disconnect();
        return new JSONObject(new String(b, StandardCharsets.UTF_8));
    }

    private static void httpPost(String urlStr) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(urlStr).openConnection();
        c.setRequestMethod("POST");
        c.setConnectTimeout(3000);
        c.setReadTimeout(5000);
        c.getResponseCode();
        c.disconnect();
    }
}

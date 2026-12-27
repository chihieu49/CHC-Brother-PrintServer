#pragma once
#include <pgmspace.h>

const char WEB_UI_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>CHC Printer Server (Brother MFC-7340 / DCP-7060D) — Power by CHC LÊ HIẾU</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--card2:#263348;--txt:#f1f5f9;--mut:#94a3b8;--pri:#3b82f6;--pri2:#2563eb;--ok:#10b981;--warn:#f59e0b;--err:#ef4444;--bd:#334155}
*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{background:var(--bg);color:var(--txt);min-height:100vh;padding:12px 12px 78px}
.wrap{max-width:1040px;margin:0 auto}
.top{display:flex;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;margin-bottom:14px;padding:14px 16px;background:var(--card);border:1px solid var(--bd);border-radius:14px}
.brand{display:flex;align-items:center;gap:12px}
.logo{width:42px;height:42px;border-radius:11px;background:linear-gradient(135deg,#3b82f6,#06b6d4);display:grid;place-items:center;font-weight:800;font-size:19px;color:#fff;flex-shrink:0}
.brand h1{font-size:1.05rem;font-weight:700}
.brand p{font-size:.78rem;color:#38bdf8;font-weight:600;margin-top:2px}
.top-r{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.btn{border:none;border-radius:10px;padding:10px 15px;font-size:.88rem;font-weight:600;cursor:pointer;background:var(--pri);color:#fff;transition:.15s;touch-action:manipulation}
.btn:hover{background:var(--pri2)}
.btn:disabled{opacity:.5;cursor:not-allowed}
.btn-lg{width:100%;padding:13px 16px;font-size:.96rem}
.btn-sec{background:var(--card2);color:var(--txt);border:1px solid var(--bd)}
.btn-sec:hover{background:#334155}
.btn-ok{background:var(--ok)}
.btn-warn{background:var(--warn);color:#111}
.btn-err{background:var(--err)}
.tabs{display:flex;gap:8px;flex-wrap:wrap;margin-bottom:14px}
.tab{padding:10px 16px;border-radius:10px;background:var(--card);border:1px solid var(--bd);color:var(--mut);cursor:pointer;font-weight:600;font-size:.88rem;touch-action:manipulation}
.tab.active{background:var(--pri);border-color:var(--pri);color:#fff}
.panel{display:none}.panel.active{display:block}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:14px;margin-bottom:14px}
.card{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:15px}
.card h2{font-size:.96rem;margin-bottom:12px;color:#e2e8f0;display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}
.badge{display:inline-flex;align-items:center;gap:6px;padding:5px 11px;border-radius:999px;font-size:.8rem;font-weight:700}
.b-ok{background:rgba(16,185,129,.18);color:#34d399;border:1px solid rgba(16,185,129,.35)}
.b-warn{background:rgba(245,158,11,.18);color:#fbbf24;border:1px solid rgba(245,158,11,.35)}
.b-err{background:rgba(239,68,68,.18);color:#f87171;border:1px solid rgba(239,68,68,.35)}
.b-info{background:rgba(59,130,246,.18);color:#60a5fa;border:1px solid rgba(59,130,246,.35)}
.lcd{font-family:ui-monospace,Consolas,monospace;background:#0b1220;border:1px solid #334155;border-radius:8px;padding:10px 12px;color:#38bdf8;font-size:.9rem;margin:10px 0}
.meter{margin:10px 0}
.meter-top{display:flex;justify-content:space-between;font-size:.82rem;margin-bottom:4px;color:var(--mut)}
.bar{height:10px;background:#0b1220;border-radius:999px;overflow:hidden;border:1px solid var(--bd)}
.bar > div{height:100%;background:linear-gradient(90deg,#3b82f6,#10b981);transition:width .3s}
.bar.low > div{background:linear-gradient(90deg,#f59e0b,#ef4444)}
.kv{display:grid;grid-template-columns:125px 1fr;gap:6px 10px;font-size:.84rem}
.kv span:nth-child(odd){color:var(--mut)}
.row{display:flex;flex-wrap:wrap;gap:10px;align-items:center;margin-top:10px}
.alertbar{display:none;flex-wrap:wrap;gap:10px;align-items:center;justify-content:space-between;padding:12px 15px;border-radius:12px;background:rgba(245,158,11,.14);border:1px solid rgba(245,158,11,.45);margin-bottom:14px}
.alertbar.show{display:flex}
.pills{display:flex;gap:6px;flex-wrap:wrap;margin:6px 0}
label.field{display:flex;flex-direction:column;gap:5px;font-size:.82rem;color:var(--mut);flex:1;min-width:135px}
input,select,textarea{background:#0b1220;color:var(--txt);border:1px solid var(--bd);border-radius:9px;padding:10px;font-size:.9rem;width:100%}
textarea{min-height:110px;resize:vertical}
pre{background:#0b1220;border:1px solid var(--bd);border-radius:10px;padding:10px;font-size:.76rem;color:#cbd5e1;max-height:220px;overflow:auto;white-space:pre-wrap}
.preview{background:#0b1220;border:1px dashed var(--bd);border-radius:12px;min-height:200px;display:grid;place-items:center;padding:10px;margin-top:12px;overflow:auto}
.preview canvas{max-width:100%;height:auto;border-radius:6px;background:#fff}
.wifi-item{display:flex;justify-content:space-between;align-items:center;padding:9px 10px;border-radius:8px;background:#0b1220;border:1px solid var(--bd);margin-bottom:6px;cursor:pointer}
.wifi-item:hover{border-color:var(--pri)}
table{width:100%;border-collapse:collapse;font-size:.82rem}
th,td{padding:8px;border-bottom:1px solid var(--bd);text-align:left}
th{color:var(--mut)}
.msg{margin-top:10px;font-size:.86rem;color:#93c5fd}
.footer{text-align:center;margin-top:18px;font-size:.8rem;color:var(--mut)}
.footer b{color:#38bdf8}
.subtabs{display:flex;gap:8px;margin-bottom:10px}
.subtab{flex:1;text-align:center;padding:8px;border-radius:8px;background:#0b1220;border:1px solid var(--bd);color:var(--mut);cursor:pointer;font-size:.84rem;font-weight:600}
.subtab.active{background:var(--pri);border-color:var(--pri);color:#fff}
@media(max-width:640px){
  .tabs{position:fixed;bottom:0;left:0;right:0;z-index:50;background:rgba(15,23,42,.96);backdrop-filter:blur(8px);padding:8px 10px;margin:0;border-top:1px solid var(--bd);justify-content:space-around}
  .tab{flex:1;text-align:center;padding:9px 6px;font-size:.78rem}
  .top{padding:12px}
  .brand h1{font-size:.96rem}
}
</style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <div class="brand">
      <div class="logo">B</div>
      <div>
        <h1>CHC Printer Wi-Fi Server (Brother MFC-7340 / DCP-7060D)</h1>
        <p>Power by CHC LÊ HIẾU - 0916.804.167</p>
      </div>
    </div>
    <div class="top-r">
      <span id="netBadge" class="badge b-info">...</span>
      <button class="btn btn-sec" onclick="toggleLang()" id="langBtn">EN / VI</button>
    </div>
  </div>

  <div class="tabs">
    <div class="tab active" onclick="showTab(0)" data-i18n="tab_dash">Tổng quan</div>
    <div class="tab" onclick="showTab(1)" data-i18n="tab_print">In ấn</div>
    <div class="tab" onclick="showTab(2)" data-i18n="tab_scan">Quét (Scan)</div>
    <div class="tab" onclick="showTab(3)" data-i18n="tab_photo">Photo (2 mặt LAN)</div>
    <div class="tab" onclick="showTab(4)" data-i18n="tab_wifi">Wi-Fi &amp; AP</div>
  </div>

  <!-- ACTIVE JOB BANNER (SYNCED ACROSS ALL DEVICES) -->
  <div class="alertbar" id="activeJobBar">
    <div>
      <strong id="activeJobTitle">--</strong>
      <div style="font-size:.82rem;color:#fde68a;margin-top:2px" id="activeJobSub">--</div>
    </div>
    <button class="btn btn-err" onclick="abortActiveJob()" id="btnAbortBanner" data-i18n="btn_abort">Hủy lệnh treo</button>
  </div>
  <!-- PRINTER ERROR / CONSUMABLE ALERT BANNER -->
  <div class="alertbar" id="errAlertBar" style="background:#7f1d1d;border-color:#ef4444;color:#fecaca">
    <div>
      <strong id="errAlertTitle">--</strong>
      <div style="font-size:.82rem;color:#fee2e2;margin-top:2px" id="errAlertSub">--</div>
    </div>
  </div>

  <!-- DASHBOARD -->
  <div class="panel active" id="p0">
    <div class="grid">
      <div class="card">
        <h2><span data-i18n="st_title">Trạng thái máy in</span> <span id="stBadge" class="badge b-info">...</span></h2>
        <div class="lcd" id="lcdBox">LCD: --</div>
        <div class="pills" id="supplyPills"></div>
        <div class="meter">
          <div class="meter-top"><span data-i18n="toner">Mực in (Toner)</span><span id="tonerTxt">--</span></div>
          <div class="bar" id="tonerBar"><div style="width:0%"></div></div>
        </div>
        <div class="meter">
          <div class="meter-top"><span data-i18n="drum">Cụm trống (Drum)</span><span id="drumTxt">--</span></div>
          <div class="bar" id="drumBar"><div style="width:0%"></div></div>
        </div>
        <div class="row">
          <button class="btn" onclick="refreshStatus()" data-i18n="btn_refresh">Làm mới</button>
          <button class="btn btn-ok" onclick="printTestPage(false)" data-i18n="btn_test">In trang thử</button>
          <button class="btn btn-ok" onclick="printTestPage(true)" data-i18n="btn_test_2s">In thử 2 mặt</button>
          <button class="btn btn-sec" onclick="wakePrinter()" data-i18n="btn_wake">Đánh thức</button>
          <button class="btn btn-warn" onclick="resetPrinter()" data-i18n="btn_reset">Reset USB</button>
          <button class="btn btn-err" onclick="abortActiveJob()" data-i18n="btn_abort">Hủy lệnh treo</button>
        </div>
      </div>

      <div class="card">
        <h2 data-i18n="hw_info">Thông tin thiết bị</h2>
        <div class="kv">
          <span data-i18n="k_model">Model</span><span id="vModel">--</span>
          <span data-i18n="k_usb">USB ID</span><span id="vUsb">--</span>
          <span data-i18n="k_scan">Máy quét</span><span id="vScan">--</span>
          <span data-i18n="k_duplex">In 2 mặt</span><span id="vDuplex">--</span>
          <span data-i18n="k_pages">Tổng số trang</span><span id="vPages">--</span>
          <span data-i18n="k_ap">Wi-Fi AP máy in</span><span id="vAp">--</span>
          <span data-i18n="k_ip">IP Wi-Fi LAN</span><span id="vIp">--</span>
          <span data-i18n="k_raw">Cổng in RAW</span><span id="vRaw">--</span>
          <span data-i18n="k_mem">PSRAM / Heap</span><span id="vMem">--</span>
        </div>
      </div>
    </div>

    <div class="card" style="margin-bottom:14px">
      <h2><span data-i18n="clients_title">Máy tính &amp; Thiết bị đang kết nối</span> <span id="clientsCount" class="badge b-info">0</span></h2>
      <table>
        <thead><tr><th data-i18n="c_name">Thiết bị / PC</th><th data-i18n="c_kind">Kết nối</th><th data-i18n="c_act">Hoạt động</th><th data-i18n="c_jobs">Lệnh</th><th data-i18n="c_seen">Cập nhật</th></tr></thead>
        <tbody id="clientsBody"></tbody>
      </table>
    </div>

    <div class="card">
      <h2 data-i18n="jobs_title">Lịch sử in / quét gần đây</h2>
      <table>
        <thead><tr><th data-i18n="j_type">Loại</th><th data-i18n="j_src">Nguồn / PC</th><th data-i18n="j_size">Kích thước</th><th data-i18n="j_st">Kết quả</th></tr></thead>
        <tbody id="jobsBody"></tbody>
      </table>
    </div>
  </div>

  <!-- PRINT (MOBILE + PC) -->
  <div class="panel" id="p1">
    <div class="card">
      <h2 data-i18n="pr_title">In từ Điện thoại &amp; Trình duyệt</h2>
      <div class="subtabs">
        <div class="subtab active" onclick="setPrintMode('file')" id="pmFile" data-i18n="pm_file">Ảnh / File (.jpg,.png,.prn)</div>
        <div class="subtab" onclick="setPrintMode('text')" id="pmText" data-i18n="pm_text">Soạn văn bản nhanh</div>
      </div>

      <div id="boxFile">
        <div class="row">
          <label class="field"><span data-i18n="pr_file">Chọn tệp cần in (Ảnh PNG/JPG, PDF, Word .doc/.docx, .prn)</span>
            <input type="file" id="printFile" accept=".pdf,.doc,.docx,.txt,.prn,.pjl,.bin,application/pdf,application/msword,application/vnd.openxmlformats-officedocument.wordprocessingml.document,text/plain,image/*" multiple>
          </label>
        </div>
      </div>

      <div id="boxText" style="display:none">
        <label class="field"><span data-i18n="pr_text_lbl">Nhập nội dung cần in (hỗ trợ Tiếng Việt)</span>
          <textarea id="prText" placeholder="Ví dụ: Phiếu giao hàng / Ghi chú..."></textarea>
        </label>
      </div>

      <div class="row">
        <label class="field"><span data-i18n="pr_paper">Khổ giấy</span>
          <select id="prPaper"><option value="A4">A4</option><option value="LETTER">Letter</option></select>
        </label>
        <label class="field"><span data-i18n="pr_dpi">Độ phân giải</span>
          <select id="prDpi"><option value="300">300 DPI</option><option value="600" selected>600 DPI</option></select>
        </label>
        <label class="field"><span data-i18n="pr_copies">Số bản</span>
          <input type="number" id="prCopies" value="1" min="1" max="50">
        </label>
      </div>
      <div class="row">
        <label class="field"><span data-i18n="pr_dup">Tự động in 2 mặt (Duplex)</span>
          <select id="prDuplex">
            <option value="off" data-i18n="dup_off">Tắt (In 1 mặt)</option>
            <option value="long" data-i18n="dup_long">2 mặt tự động - Lật cạnh dài (Sách)</option>
            <option value="short" data-i18n="dup_short">2 mặt tự động - Lật cạnh ngắn (Lịch)</option>
          </select>
        </label>
        <label style="display:flex;gap:8px;align-items:center;font-size:.88rem;padding-top:16px"><input type="checkbox" id="prEco" style="width:auto"> <span data-i18n="pr_eco">Tiết kiệm mực (Eco)</span></label>
      </div>
      <div class="row">
        <button class="btn btn-ok btn-lg" onclick="doBrowserPrint()" id="btnPrint" data-i18n="btn_print">Bắt đầu in ngay</button>
      </div>
      <div class="msg" id="prMsg"></div>
      <div class="preview" id="prPrevWrap" style="display:none"><canvas id="prCanvas"></canvas></div>
    </div>
    <div class="card" style="margin-top:14px">
      <h2 data-i18n="pr_win_title">In PDF / Word từ Điện thoại &amp; Windows</h2>
      <p style="font-size:.85rem;color:var(--mut);line-height:1.5" id="prGuide"></p>
    </div>
  </div>

  <!-- SCAN -->
  <div class="panel" id="p2">
    <div class="card">
      <h2 data-i18n="sc_title">Quét tài liệu (Scan)</h2>
      <div class="row">
        <label class="field"><span data-i18n="sc_preset">Cấu hình nhanh</span>
          <select id="scPreset" onchange="applyScanPreset()">
            <option value="gray_150" data-i18n="sc_p_gray150" selected>Tài liệu nhanh (Xám 150 DPI ~185KB)</option>
            <option value="bw_150" data-i18n="sc_p_bw150">Văn bản siêu nhẹ (Đen trắng 150 DPI ~65KB)</option>
            <option value="color_100" data-i18n="sc_p_col100">Ảnh màu nhanh (Màu 100 DPI ~2.8MB)</option>
            <option value="color_150" data-i18n="sc_p_col150">Ảnh màu nét (Màu 150 DPI ~6.3MB)</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_source">Khay quét (Nguồn)</span>
          <select id="scSource">
            <option value="fb" data-i18n="sc_src_fb">Mặt kính (Flatbed - 1 tờ)</option>
            <option value="adf" data-i18n="sc_src_adf">Khay ADF (Tự động cuốn nhiều tờ)</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_mode">Chế độ màu</span>
          <select id="scMode">
            <option value="color" data-i18n="sc_color">Màu 24-bit</option>
            <option value="gray" data-i18n="sc_gray" selected>Xám (Grayscale)</option>
            <option value="bw" data-i18n="sc_bw">Đen trắng (Text)</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_dpi">Độ phân giải</span>
          <select id="scDpi">
            <option value="100">100 DPI</option>
            <option value="150" selected>150 DPI</option>
            <option value="200">200 DPI</option>
            <option value="300">300 DPI</option>
            <option value="600">600 DPI</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_paper">Khổ quét</span>
          <select id="scPaper">
            <option value="A4">A4</option>
            <option value="LETTER">Letter</option>
            <option value="MAX">Full Flatbed</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_batch">Quét nhiều trang (Batch)</span>
          <select id="scBatchMode">
            <option value="0" data-i18n="sc_b_manual">Thủ công (thêm từng trang)</option>
            <option value="5" data-i18n="sc_b_5">Tự động đếm ngược 5 giây</option>
            <option value="8" data-i18n="sc_b_8">Tự động đếm ngược 8 giây</option>
            <option value="12" data-i18n="sc_b_12">Tự động đếm ngược 12 giây</option>
          </select>
        </label>
        <label class="field"><span data-i18n="sc_target">Số trang mục tiêu (0 = Tùy ý)</span>
          <input type="number" id="scTarget" value="0" min="0" max="99">
        </label>
        <label class="field"><span><span data-i18n="sc_bright">Độ sáng</span>: <b id="scBrightVal">0</b></span>
          <input type="range" id="scBright" value="0" min="-50" max="50" step="1" oninput="onScanAdjustInput()">
        </label>
        <label class="field"><span><span data-i18n="sc_contr">Tương phản</span>: <b id="scContrVal">0</b></span>
          <input type="range" id="scContr" value="0" min="-50" max="50" step="1" oninput="onScanAdjustInput()">
        </label>
        <div style="display:flex;align-items:flex-end">
          <button class="btn btn-sec" onclick="resetScanAdj()" data-i18n="btn_adj_reset">Đặt lại 0</button>
        </div>
      </div>
      <div class="row">
        <button class="btn" onclick="startScan()" id="btnScan" data-i18n="btn_scan">Quét &amp; Thêm trang</button>
        <button class="btn btn-err" onclick="cancelScan()" id="btnScanCancel" disabled data-i18n="btn_cancel">Hủy</button>
        <button class="btn btn-ok" onclick="saveScan('png')" id="btnSavePng" disabled data-i18n="btn_save_png">Tải PNG</button>
        <button class="btn btn-sec" onclick="saveScan('jpeg')" id="btnSaveJpg" disabled data-i18n="btn_save_jpg">Tải JPG</button>
        <button class="btn" onclick="saveScanPdf()" id="btnSavePdf" disabled data-i18n="btn_save_pdf">Tải PDF (tất cả trang)</button>
      </div>
      <div class="msg" id="scMsg"></div>
      <div id="scPageBar" style="display:none;flex-wrap:wrap;gap:8px;align-items:center;justify-content:space-between;background:#0f172a;border:1px solid #334155;padding:8px 12px;border-radius:10px;margin-top:8px">
        <div style="display:flex;align-items:center;gap:6px;flex-wrap:wrap">
          <button class="btn btn-sec" style="padding:6px 10px" onclick="stepWebPage(-1)">&lt;</button>
          <span id="scPgLbl" style="font-weight:700;min-width:60px;text-align:center">1 / 1</span>
          <button class="btn btn-sec" style="padding:6px 10px" onclick="stepWebPage(1)">&gt;</button>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="moveWebPage(-1)" data-i18n="btn_move_prev">◀ Đổi</button>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="moveWebPage(1)" data-i18n="btn_move_next">Đổi ▶</button>
        </div>
        <div style="display:flex;align-items:center;gap:6px;flex-wrap:wrap">
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="setWebZoom(-1)">-</button>
          <span id="scZoomLbl" style="font-size:12px;font-weight:700;min-width:42px;text-align:center">Fit</span>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="setWebZoom(1)">+</button>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="setWebZoom(0)">Fit</button>
          <button class="btn" style="padding:6px 10px;font-size:12px;background:#0284c7" id="btnWebCrop" onclick="applyWebCrop()" disabled data-i18n="btn_crop">Cắt vùng chọn</button>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" id="btnWebCropClr" onclick="clearWebCrop()" disabled data-i18n="btn_crop_clear">Bỏ chọn</button>
          <button class="btn btn-err" style="padding:6px 10px;font-size:12px" onclick="delWebPage()" data-i18n="btn_del_pg">Xóa trang</button>
          <button class="btn btn-sec" style="padding:6px 10px;font-size:12px" onclick="clearWebPages()" data-i18n="btn_clear_pgs">Xóa tất cả</button>
        </div>
      </div>
      <div id="scBatchBar" style="display:none;flex-wrap:wrap;gap:8px;align-items:center;justify-content:space-between;background:#1e3a8a;border:1px solid #3b82f6;padding:8px 12px;border-radius:10px;margin-top:8px;color:#fef08a">
        <span id="scBatchTxt" style="font-weight:700"></span>
        <div style="display:flex;gap:8px">
          <button class="btn btn-ok" style="padding:6px 12px;font-size:12px" onclick="batchScanNext()" data-i18n="btn_batch_next">Quét tiếp ngay</button>
          <button class="btn btn-sec" style="padding:6px 12px;font-size:12px" onclick="finishWebBatch()" data-i18n="btn_batch_done">Hoàn tất</button>
        </div>
      </div>
      <div class="preview" id="scViewWrap" style="overflow:auto;max-height:70vh;position:relative;touch-action:none"><div style="position:relative;display:inline-block"><canvas id="scCanvas" style="display:block;cursor:crosshair"></canvas><div id="scCropRect" style="display:none;position:absolute;border:2px dashed #38bdf8;background:rgba(56,189,248,0.16);pointer-events:none"></div></div></div>
    </div>
  </div>

  <!-- PHOTO (2-SIDED LAN) -->
  <div class="panel" id="p3">
    <div class="card">
      <h2 data-i18n="ph_title">Photo tài liệu (Scan Brother → In 2 mặt máy in LAN)</h2>
      <div class="row">
        <label class="field"><span>PC Hub URL (:8088)</span>
          <input id="phHubUrl" placeholder="http://192.168.50.111:8088">
        </label>
        <div style="display:flex;align-items:flex-end">
          <button class="btn btn-sec" onclick="loadWebLanPrinters()" data-i18n="ph_find_pr">Tìm máy in LAN</button>
        </div>
      </div>
      <div class="row" style="margin-top:8px">
        <label class="field"><span data-i18n="ph_printer">Máy in mạng LAN</span>
          <select id="phLanPr"></select>
        </label>
        <label class="field"><span data-i18n="pr_dup">In 2 mặt (Duplex)</span>
          <select id="phLanDup">
            <option value="long" data-i18n="dup_long">2 mặt - Lật cạnh dài (Sách)</option>
            <option value="short" data-i18n="dup_short">2 mặt - Lật cạnh ngắn (Lịch)</option>
            <option value="off" data-i18n="dup_off">1 mặt</option>
          </select>
        </label>
        <label class="field"><span data-i18n="pr_copies">Số bản</span>
          <input type="number" id="phLanCop" value="1" min="1" max="99">
        </label>
      </div>
      <div class="row" style="margin-top:10px">
        <button class="btn btn-ok" onclick="scanAndPhotoWebLan()" id="btnPhScanPrint" data-i18n="ph_one_click">Scan ADF → Photo 2 mặt LAN (1 chạm)</button>
        <button class="btn" onclick="sendWebPagesToLan()" id="btnPhSendPages" data-i18n="ph_send_pages">In 2 mặt các trang đã scan</button>
      </div>
      <div class="msg" id="phMsg"></div>
    </div>
  </div>

  <!-- WIFI & SYSTEM -->
  <div class="panel" id="p4">
    <div class="grid">
      <div class="card">
        <h2><span data-i18n="wf_title">Cài đặt Wi-Fi</span> <button class="btn btn-sec" onclick="scanWifi()" data-i18n="btn_wf_scan">Quét Wi-Fi</button></h2>
        <div id="wifiList" style="max-height:180px;overflow:auto;margin-bottom:10px"></div>
        <div class="row">
          <label class="field"><span>SSID</span><input id="wfSsid" placeholder="Wi-Fi name"></label>
          <label class="field"><span data-i18n="wf_pass">Mật khẩu</span><input id="wfPass" type="password" placeholder="Password"></label>
          <label class="field"><span>Hostname (.local)</span><input id="wfHost" value="chcprinter"></label>
        </div>
        <div class="row">
          <button class="btn btn-ok" onclick="connectWifi()" data-i18n="btn_wf_conn">Kết nối Wi-Fi</button>
          <button class="btn btn-err" onclick="resetWifi()" data-i18n="btn_wf_rst">Xóa Wi-Fi (AP)</button>
        </div>
        <div class="msg" id="wfMsg"></div>
      </div>

      <div class="card">
        <h2 data-i18n="ota_title">Cập nhật Firmware (OTA) &amp; Nhật ký USB</h2>
        <div class="row">
          <input type="file" id="otaFile" accept=".bin">
          <button class="btn btn-warn" onclick="uploadOta()" data-i18n="btn_ota">Nạp Firmware</button>
        </div>
        <div class="msg" id="otaMsg"></div>
        <h2 style="margin-top:14px">USB Log</h2>
        <pre id="usbLog">--</pre>
      </div>
    </div>
  </div>

  <div class="footer"><b>Power by CHC LÊ HIẾU - 0916.804.167</b> • chcprinter.local • Brother MFC-7340 / DCP-7060D Print &amp; Scan Server</div>
</div>

<script>
let lang = localStorage.getItem('br_lang') || 'vi';
let printInputMode = 'file';
let lastStateRev = -1;
let statusFetching = false;
const CLIENT_NAME = localStorage.getItem('br_cname') || ('Web-' + (/Android/i.test(navigator.userAgent)?'Android':(/iPhone|iPad/i.test(navigator.userAgent)?'iPhone':'PC')));
function apiHeaders(extra){ return Object.assign({'X-Client-Name': CLIENT_NAME, 'X-Client-Kind': 'web_ui'}, extra||{}); }

const I18N = {
  vi: {
    tab_dash:'Tổng quan', tab_print:'In ấn', tab_scan:'Quét', tab_photo:'Photo (2 mặt LAN)', tab_wifi:'Wi-Fi & AP',
    ph_title:'Photo tài liệu (Scan Brother → In 2 mặt máy in LAN)', ph_find_pr:'Tìm máy in LAN', ph_printer:'Máy in mạng LAN', ph_one_click:'Scan ADF → Photo 2 mặt LAN (1 chạm)', ph_send_pages:'In 2 mặt các trang đã scan',
    st_title:'Trạng thái máy in', toner:'Mực in (Toner)', drum:'Cụm trống (Drum)',
    btn_refresh:'Làm mới', btn_test:'In trang thử', btn_test_2s:'In thử 2 mặt', btn_wake:'Đánh thức', btn_reset:'Reset USB', btn_abort:'Hủy lệnh treo',
    hw_info:'Thông tin thiết bị', k_model:'Model', k_usb:'USB ID', k_scan:'Máy quét', k_duplex:'In 2 mặt', k_pages:'Tổng trang',
    k_ap:'Wi-Fi AP máy in', k_ip:'IP Wi-Fi LAN', k_raw:'Cổng in RAW', k_mem:'PSRAM / Heap',
    clients_title:'Máy tính & Thiết bị đang kết nối', c_name:'Thiết bị / PC', c_kind:'Kết nối', c_act:'Hoạt động', c_jobs:'Lệnh', c_seen:'Cập nhật',
    jobs_title:'Lịch sử in / quét gần đây', j_type:'Loại', j_src:'Nguồn / PC', j_size:'Dung lượng', j_st:'Kết quả',
    pr_title:'In từ Điện thoại & Trình duyệt', pm_file:'Ảnh / File (.jpg,.png,.prn)', pm_text:'Soạn văn bản nhanh',
    pr_file:'Chọn 1 hoặc nhiều ảnh từ điện thoại (PNG/JPG) hoặc file .prn/.pjl',
    pr_text_lbl:'Nhập nội dung cần in (hỗ trợ Tiếng Việt)',
    pr_paper:'Khổ giấy', pr_dpi:'Độ phân giải', pr_copies:'Số bản',
    pr_eco:'Tiết kiệm mực (Eco)', pr_dup:'Tự động in 2 mặt (Duplex)', dup_off:'Tắt (In 1 mặt)', dup_long:'2 mặt tự động - Lật cạnh dài (Sách)', dup_short:'2 mặt tự động - Lật cạnh ngắn (Lịch)', btn_print:'Bắt đầu in ngay',
    pr_win_title:'In PDF / Word từ Điện thoại & Windows',
    sc_title:'Quét tài liệu từ máy in Brother', sc_preset:'Cấu hình nhanh', sc_p_gray150:'Tài liệu nhanh (Xám 150 DPI ~185KB)', sc_p_bw150:'Văn bản nhẹ (Đen trắng 150 DPI ~65KB)', sc_p_col100:'Ảnh màu nhanh (Màu 100 DPI ~2.8MB)', sc_p_col150:'Ảnh màu nét (Màu 150 DPI ~6.3MB)', sc_source:'Khay quét (Nguồn)', sc_src_fb:'Mặt kính (Flatbed - 1 tờ)', sc_src_adf:'Khay ADF (Tự động cuốn nhiều tờ)', sc_mode:'Chế độ màu', sc_color:'Màu 24-bit', sc_gray:'Xám (Grayscale)', sc_bw:'Đen trắng (Text)',
    sc_dpi:'Độ phân giải', sc_paper:'Khổ quét', sc_batch:'Quét nhiều trang (Batch)', sc_b_manual:'Thủ công (thêm từng trang)', sc_b_5:'Tự động đếm ngược 5 giây', sc_b_8:'Tự động đếm ngược 8 giây', sc_b_12:'Tự động đếm ngược 12 giây', sc_target:'Số trang mục tiêu (0 = Tùy ý)', sc_bright:'Độ sáng', sc_contr:'Tương phản',
    btn_scan:'Quét & Thêm trang', btn_cancel:'Hủy', btn_save_png:'Tải PNG (trang này)', btn_save_jpg:'Tải JPG (trang này)', btn_save_pdf:'Tải PDF (tất cả trang)', btn_adj_reset:'Đặt lại 0', btn_del_pg:'Xóa trang', btn_clear_pgs:'Xóa tất cả', btn_move_prev:'◀ Đổi', btn_move_next:'Đổi ▶', btn_crop:'Cắt vùng chọn', btn_crop_clear:'Bỏ chọn', btn_batch_next:'Quét tiếp ngay', btn_batch_done:'Hoàn tất',
    wf_title:'Cài đặt Wi-Fi', btn_wf_scan:'Quét Wi-Fi', wf_pass:'Mật khẩu', btn_wf_conn:'Kết nối Wi-Fi', btn_wf_rst:'Xóa Wi-Fi (AP)',
    ota_title:'Cập nhật Firmware (OTA) & Nhật ký USB', btn_ota:'Nạp Firmware',
    st_disconnected:'Chưa cắm USB', st_ready:'Sẵn sàng', st_printing:'Đang in...', st_scanning:'Đang quét...',
    st_sleep:'Đang ngủ (Sleep)', st_warming:'Đang khởi động...', st_cooling:'Đang làm nguội...',
    st_toner_low:'Sắp hết mực!', st_toner_empty:'Hết mực!', st_replace_toner:'Thay hộp mực!',
    st_paper_empty:'Hết giấy!', st_cover_open:'Nắp máy đang mở!', st_paper_jam:'Kẹt giấy!',
    st_drum_low:'Trống sắp hết tuổi thọ!', st_replace_drum:'Thay trống (Drum)!', st_error:'Lỗi máy in!'
  },
  en: {
    tab_dash:'Dashboard', tab_print:'Print', tab_scan:'Scan', tab_photo:'Photocopy (LAN Duplex)', tab_wifi:'Wi-Fi & AP',
    ph_title:'Photocopy (Scan Brother → Print Duplex via LAN)', ph_find_pr:'Find LAN Printers', ph_printer:'LAN Printer', ph_one_click:'Scan ADF → Photocopy Duplex (1-Click)', ph_send_pages:'Print Scanned Pages Duplex',
    st_title:'Printer Status', toner:'Toner Level', drum:'Drum Unit Life',
    btn_refresh:'Refresh', btn_test:'Print Test Page', btn_test_2s:'Duplex Test (2-Sided)', btn_wake:'Wake Up', btn_reset:'Reset USB', btn_abort:'Abort Hung Job',
    hw_info:'Device Info', k_model:'Model', k_usb:'USB ID', k_scan:'Scanner', k_duplex:'Auto Duplex', k_pages:'Page Count',
    k_ap:'Printer Wi-Fi AP', k_ip:'LAN Wi-Fi IP', k_raw:'RAW Print Port', k_mem:'PSRAM / Heap',
    clients_title:'Connected PCs & Devices', c_name:'Device / PC', c_kind:'Connection', c_act:'Activity', c_jobs:'Jobs', c_seen:'Last Seen',
    jobs_title:'Recent Print / Scan Jobs', j_type:'Type', j_src:'Source / PC', j_size:'Size', j_st:'Status',
    pr_title:'Mobile Phone & Browser Print', pm_file:'Photos / Files (.jpg,.png,.prn)', pm_text:'Quick Text Note',
    pr_file:'Select 1 or more photos from phone (PNG/JPG) or .prn/.pjl file',
    pr_text_lbl:'Enter text to print (supports Unicode/Vietnamese)',
    pr_paper:'Paper Size', pr_dpi:'Resolution', pr_copies:'Copies',
    pr_eco:'Toner Save (Eco)', pr_dup:'Auto 2-Sided (Duplex)', dup_off:'Off (1-Sided)', dup_long:'Auto 2-Sided - Long Edge (Book)', dup_short:'Auto 2-Sided - Short Edge (Flip)', btn_print:'Print Now',
    pr_win_title:'Print PDF / Word from Phone & Windows',
    sc_title:'Scan Document from Brother Printer', sc_preset:'Quick Preset', sc_p_gray150:'Fast Document (Gray 150 DPI ~185KB)', sc_p_bw150:'Ultra-Light Text (B&W 150 DPI ~65KB)', sc_p_col100:'Fast Color (Color 100 DPI ~2.8MB)', sc_p_col150:'HQ Color (Color 150 DPI ~6.3MB)', sc_source:'Scan Source', sc_src_fb:'Flatbed Glass (1 sheet)', sc_src_adf:'ADF Feeder (Auto Multi-Page)', sc_mode:'Color Mode', sc_color:'24-bit Color', sc_gray:'Grayscale', sc_bw:'B&W Text',
    sc_dpi:'Resolution', sc_paper:'Scan Area', sc_batch:'Multi-Page Batch', sc_b_manual:'Manual (+Append Page)', sc_b_5:'Auto Countdown (5s)', sc_b_8:'Auto Countdown (8s)', sc_b_12:'Auto Countdown (12s)', sc_target:'Target Pages (0 = Unlimited)', sc_bright:'Brightness', sc_contr:'Contrast',
    btn_scan:'Scan & Append Page', btn_cancel:'Cancel', btn_save_png:'Save PNG (Page)', btn_save_jpg:'Save JPG (Page)', btn_save_pdf:'Save PDF (All Pages)', btn_adj_reset:'Reset 0', btn_del_pg:'Delete Page', btn_clear_pgs:'Clear All', btn_move_prev:'◀ Move', btn_move_next:'Move ▶', btn_crop:'Crop Selection', btn_crop_clear:'Clear Sel', btn_batch_next:'Scan Next Now', btn_batch_done:'Finish Batch',
    wf_title:'Wi-Fi Settings', btn_wf_scan:'Scan Wi-Fi', wf_pass:'Password', btn_wf_conn:'Connect Wi-Fi', btn_wf_rst:'Reset Wi-Fi (AP)',
    ota_title:'Firmware Update (OTA) & USB Log', btn_ota:'Flash Firmware',
    st_disconnected:'USB Disconnected', st_ready:'Ready', st_printing:'Printing...', st_scanning:'Scanning...',
    st_sleep:'Sleep Mode', st_warming:'Warming up...', st_cooling:'Cooling down...',
    st_toner_low:'Toner Low!', st_toner_empty:'Toner Empty!', st_replace_toner:'Replace Toner!',
    st_paper_empty:'Out of Paper!', st_cover_open:'Cover Open!', st_paper_jam:'Paper Jam!',
    st_drum_low:'Drum Near End!', st_replace_drum:'Replace Drum!', st_error:'Printer Error!'
  }
};

function t(k){ return (I18N[lang] && I18N[lang][k]) || k; }
function applyLang(){
  document.documentElement.lang = lang;
  document.querySelectorAll('[data-i18n]').forEach(el => { el.textContent = t(el.dataset.i18n); });
  document.getElementById('langBtn').textContent = lang === 'vi' ? 'English' : 'Tiếng Việt';
}
function toggleLang(){
  lang = (lang === 'vi') ? 'en' : 'vi';
  localStorage.setItem('br_lang', lang);
  applyLang();
  fetchStatus();
}
function showTab(idx){
  document.querySelectorAll('.tab').forEach((e,i)=>e.classList.toggle('active',i===idx));
  document.querySelectorAll('.panel').forEach((e,i)=>e.classList.toggle('active',i===idx));
}
function setPrintMode(m){
  printInputMode = m;
  document.getElementById('pmFile').classList.toggle('active', m==='file');
  document.getElementById('pmText').classList.toggle('active', m==='text');
  document.getElementById('boxFile').style.display = m==='file' ? 'block' : 'none';
  document.getElementById('boxText').style.display = m==='text' ? 'block' : 'none';
}

async function fetchStatus(){
  if(statusFetching) return;
  statusFetching = true;
  try{
    const r = await fetch('/api/status', {headers: apiHeaders()});
    const d = await r.json();
    const nb = document.getElementById('netBadge');
    if(d.wifi_connected){ nb.className='badge b-ok'; nb.textContent=`Wi-Fi: ${d.ssid} (${d.ip})`; }
    else { nb.className='badge b-warn'; nb.textContent=`AP: ${d.ap_ssid} (${d.ap_ip})`; }

    const sb = document.getElementById('stBadge');
    const sk = d.state_key || 'disconnected';
    sb.textContent = t('st_' + sk);
    sb.className = 'badge ' + (sk==='ready'||sk==='sleep'?'b-ok':(sk==='printing'||sk==='scanning'||sk==='warming'||sk==='cooling'?'b-info':(sk==='toner_low'||sk==='drum_low'?'b-warn':'b-err')));

    const sigBits = d.usb_connected
      ? ((lang==='vi'
          ? `${d.paper_empty?'📑 HẾT GIẤY':'✅ Giấy: Đủ'} • ${d.selected?'🟢 Máy in Online':'🔴 Máy in Offline'} • ${d.no_error?'✅ Không có lỗi':'⚠️ Đang có lỗi'}`
          : `${d.paper_empty?'📑 OUT OF PAPER':'✅ Paper: OK'} • ${d.selected?'🟢 Online':'🔴 Offline'} • ${d.no_error?'✅ No Error':'⚠️ Error'}`))
      : '';
    const dispTxt = d.display ? `${d.display} (${sigBits})` : (sigBits || '--');
    document.getElementById('lcdBox').textContent = 'LCD: ' + dispTxt;

    const pills = [];
    if(d.toner_alert==='replace'||d.toner_alert==='missing') pills.push(`<span class="badge b-err">${t('st_replace_toner')}</span>`);
    else if(d.toner_alert==='empty') pills.push(`<span class="badge b-err">${t('st_toner_empty')}</span>`);
    else if(d.toner_alert==='low') pills.push(`<span class="badge b-warn">${t('st_toner_low')}</span>`);
    if(d.drum_alert==='replace'||d.drum_alert==='error') pills.push(`<span class="badge b-err">${t('st_replace_drum')}</span>`);
    else if(d.drum_alert==='low') pills.push(`<span class="badge b-warn">${t('st_drum_low')}</span>`);
    if(d.paper_empty) pills.push(`<span class="badge b-err">${t('st_paper_empty')}</span>`);
    document.getElementById('supplyPills').innerHTML = pills.join('');

    const tr = d.toner_remain >= 0 ? d.toner_remain : null;
    document.getElementById('tonerTxt').textContent = tr !== null ? tr.toFixed(0)+'%' : '--';
    document.querySelector('#tonerBar>div').style.width = (tr !== null ? tr : 0) + '%';
    document.getElementById('tonerBar').classList.toggle('low', tr !== null && tr <= 15);

    const dr = d.drum_remain >= 0 ? d.drum_remain : null;
    document.getElementById('drumTxt').textContent = dr !== null ? dr.toFixed(0)+'%' : '--';
    document.querySelector('#drumBar>div').style.width = (dr !== null ? dr : 0) + '%';
    document.getElementById('drumBar').classList.toggle('low', dr !== null && dr <= 10);

    document.getElementById('vModel').textContent = d.model || '--';
    document.getElementById('vUsb').textContent = d.usb_connected ? `${d.vid}:${d.pid}` : '--';
    document.getElementById('vScan').textContent = d.scanner_found ? (lang==='vi'?'Có (Sẵn sàng)':'Yes (Ready)') : '--';
    document.getElementById('vDuplex').textContent = d.duplex_supported ? (lang==='vi'?'Có (Tự động 2 mặt)':'Yes (Auto Duplex)') : (lang==='vi'?'Chỉ in 1 mặt':'1-Sided Only');
    const prDupSel = document.getElementById('prDuplex');
    if(prDupSel){
      const hasDup = (d.duplex_supported !== false);
      prDupSel.disabled = !hasDup;
      if(!hasDup) prDupSel.value = 'off';
    }
    const scSrcEl = document.getElementById('scSource');
    if(scSrcEl && scSrcEl.options.length >= 2){
      scSrcEl.options[1].disabled = !d.adf_supported;
      if(!d.adf_supported && scSrcEl.value === 'adf') scSrcEl.value = 'fb';
    }
    document.getElementById('vPages').textContent = d.page_count >= 0 ? d.page_count : '--';
    document.getElementById('vAp').textContent = d.ap_ssid ? `${d.ap_ssid} (${d.ap_ip})` : '--';
    const ipShow = d.ip || d.ap_ip || '--';
    document.getElementById('vIp').textContent = `${d.ip || '--'} (${d.hostname}.local)`;
    document.getElementById('vRaw').textContent = `${ipShow}:9100`;
    document.getElementById('vMem').textContent = `${Math.round(d.free_psram/1024)} KB / ${Math.round(d.free_heap/1024)} KB`;
    if(d.pc_hub_url){
      const hubEl = document.getElementById('phHubUrl');
      if(hubEl && !hubEl.value){
        hubEl.value = d.pc_hub_url;
        localStorage.setItem('chc_hub_url', d.pc_hub_url);
        loadWebLanPrinters();
      }
    }

    // Sync active job banner + prevent conflicting print/scan across devices
    const aj = d.active_job || {};
    const bar = document.getElementById('activeJobBar');
    if(aj.active){
      bar.classList.add('show');
      const actWord = aj.type==='SCAN' ? (lang==='vi'?'Đang quét':'Scanning') : (lang==='vi'?'Đang in':'Printing');
      document.getElementById('activeJobTitle').textContent = `${actWord} (${aj.type}) ← ${aj.client_name || aj.client_ip}`;
      document.getElementById('activeJobSub').textContent = `${Math.round((aj.bytes||0)/1024)} KB • ${aj.elapsed_s||0}s` + (aj.aborting?(lang==='vi'?' (Đang hủy...)':' (Aborting...)'):'');
    } else {
      bar.classList.remove('show');
    }
    const errBar = document.getElementById('errAlertBar');
    if(errBar){
      const alerts = [];
      const errStates = ['paper_jam','cover_open','paper_empty','replace_toner','toner_empty','replace_drum','toner_low','drum_low','error'];
      if(errStates.includes(sk)) alerts.push(t('st_' + sk));
      if(d.toner_alert && !sk.includes('toner')){
        alerts.push(d.toner_alert==='low' ? t('st_toner_low') : (d.toner_alert==='empty' ? t('st_toner_empty') : t('st_replace_toner')));
      }
      if(d.drum_alert && !sk.includes('drum')){
        alerts.push(d.drum_alert==='low' ? t('st_drum_low') : t('st_replace_drum'));
      }
      const hintMap = {
        paper_jam: lang==='vi' ? '📄⚠️ Kẹt giấy: Mở nắp máy và nhẹ nhàng kéo giấy bị kẹt ra.' : '📄⚠️ Paper Jam: Open cover and gently remove jammed paper.',
        cover_open: lang==='vi' ? '📂⚠️ Nắp máy đang mở: Vui lòng đóng kín nắp trước/sau của máy in.' : '📂⚠️ Cover Open: Please close the printer cover firmly.',
        paper_empty: lang==='vi' ? '📑⚠️ Hết giấy: Vui lòng nạp thêm giấy vào khay.' : '📑⚠️ Out of Paper: Please load paper into the tray.',
        replace_toner: lang==='vi' ? '⚫❌ Cần thay hộp mực: Hộp mực đã hết hoặc chưa lắp đúng.' : '⚫❌ Replace Toner: Toner cartridge is empty or missing.',
        toner_empty: lang==='vi' ? '⚫❌ Hết mực: Vui lòng thay hộp mực mới để tiếp tục in.' : '⚫❌ Toner Empty: Please replace toner cartridge.',
        toner_low: lang==='vi' ? '⚫⚠️ Sắp hết mực: Hãy chuẩn bị sẵn hộp mực mới.' : '⚫⚠️ Toner Low: Prepare a new toner cartridge soon.',
        replace_drum: lang==='vi' ? '🛢️❌ Cần thay trống (Drum): Cụm trống đã hết tuổi thọ hoặc bị lỗi.' : '🛢️❌ Replace Drum: Drum unit needs replacement.',
        drum_low: lang==='vi' ? '🛢️⚠️ Sắp hết hạn Drum: Cụm trống sắp đến hạn cần thay thế.' : '🛢️⚠️ Drum Near End: Drum unit will need replacement soon.',
        error: lang==='vi' ? '⚠️ Lỗi máy in: Vui lòng kiểm tra màn hình máy in hoặc khởi động lại.' : '⚠️ Printer Error: Please check printer display or restart.'
      };
      if(alerts.length){
        errBar.classList.add('show');
        const isWarn = (sk==='toner_low'||sk==='drum_low'||(!errStates.includes(sk)));
        errBar.style.background = isWarn ? '#78350f' : '#7f1d1d';
        errBar.style.borderColor = isWarn ? '#f59e0b' : '#ef4444';
        const mainMsg = hintMap[sk] || ('⚠️ ' + alerts.join(' • '));
        document.getElementById('errAlertTitle').textContent = mainMsg;
        document.getElementById('errAlertSub').textContent = d.display ? ((lang==='vi'?'Màn hình máy in: ':'Printer LCD: ') + `"${d.display}"`) : '';
      } else {
        errBar.classList.remove('show');
      }
    }
    const busyOther = !!aj.active;
    const bp = document.getElementById('btnPrint');
    const bs = document.getElementById('btnScan');
    if(bp && !bp.dataset.localBusy) bp.disabled = busyOther;
    if(bs && !bs.dataset.localBusy) bs.disabled = busyOther;

    // Render connected clients list
    const cl = Array.isArray(d.clients) ? d.clients : [];
    document.getElementById('clientsCount').textContent = String(cl.length);
    const kindLbl = k => k==='desktop_app'?'Windows App':(k==='mobile_hub'?'Mobile Hub':(k==='raw_9100'?'TCP 9100':(k==='web_ui'?'Web Browser':k)));
    const actLbl = a => a==='printing'?(lang==='vi'?'Đang in':'Printing'):(a==='scanning'?(lang==='vi'?'Đang quét':'Scanning'):(lang==='vi'?'Đang kết nối':'Connected'));
    document.getElementById('clientsBody').innerHTML = cl.map(c =>
      `<tr><td><b>${c.name||c.ip}</b><br><span style="color:var(--mut);font-size:.75rem">${c.ip}</span></td><td>${kindLbl(c.kind)}</td><td><span class="badge ${c.activity==='idle'?'b-ok':'b-info'}">${actLbl(c.activity)}</span></td><td>${c.jobs||0}</td><td>${c.last_seen_s||0}s</td></tr>`
    ).join('') || `<tr><td colspan="5" style="color:var(--mut)">--</td></tr>`;

    if(d.state_rev !== undefined && d.state_rev !== lastStateRev){
      lastStateRev = d.state_rev;
      fetchJobs();
    }
    let logTxt = d.usb_log || '--';
    if(!d.usb_connected && d.usb_diag){
      const ud = d.usb_diag;
      const lineActive = (ud.prt_conn === 1) || (ud.prt_ln && ud.prt_ln !== 0);
      const hint = !lineActive
        ? (lang==='vi'
           ? `⚠ Chưa có tín hiệu USB (HPRT=${ud.hprt}, ln=${ud.prt_ln}, pwr=${ud.prt_pwr}). Kiểm tra: 1) Cắm đúng cổng USB-OTG (không phải UART), 2) Hàn jumper VBUS 5V/USB-OTG hoặc dùng Hub USB có nguồn phụ, 3) Cáp OTG có dây dữ liệu & bật nguồn máy in.`
           : `⚠ No USB signal (HPRT=${ud.hprt}, ln=${ud.prt_ln}, pwr=${ud.prt_pwr}). Check: 1) Use USB-OTG port (not UART), 2) Bridge 5V/USB-OTG jumper or use powered USB hub, 3) Data OTG cable & printer ON.`)
        : (lang==='vi'
           ? `ℹ Đã có tín hiệu USB vật lý (ln=${ud.prt_ln}, conn=${ud.prt_conn}, devs=${ud.num_devices}).`
           : `ℹ USB line signal active (ln=${ud.prt_ln}, conn=${ud.prt_conn}, devs=${ud.num_devices}).`);
      document.getElementById('lcdBox').textContent = hint;
      logTxt += `\n[DIAG] HPRT=${ud.hprt} conn=${ud.prt_conn} ln=${ud.prt_ln} pwr=${ud.prt_pwr} devs=${ud.num_devices}`;
    }
    document.getElementById('usbLog').textContent = logTxt;
    if(document.activeElement !== document.getElementById('wfHost')) document.getElementById('wfHost').value = d.hostname || 'chcprinter';

    document.getElementById('prGuide').innerHTML = lang==='vi'
      ? `<b>Trên điện thoại:</b> Kết nối Wi-Fi <code>${d.ap_ssid || 'CHCprinter-AP-E091'}</code> (Mật khẩu: <code>0123456789</code>, mở <code>http://192.168.4.1</code> hoặc <code>http://chcprinter.local</code>) để in ảnh &amp; văn bản trực tiếp ở trên. Để in file <b>PDF / Word (.docx)</b> từ điện thoại, hãy bật tab <b>In từ Điện thoại (QR)</b> trên ứng dụng Windows.<br><b>Trên Windows:</b> Thêm máy in TCP/IP RAW tới <code>${ipShow}:9100</code> với driver Brother MFC-7340 hoặc DCP-7060D.`
      : `<b>On Phone:</b> Connect to Wi-Fi <code>${d.ap_ssid || 'CHCprinter-AP-E091'}</code> (Password: <code>0123456789</code>, open <code>http://192.168.4.1</code> or <code>http://chcprinter.local</code>) to print photos &amp; notes above. To print <b>PDF / Word (.docx)</b> from your phone, open the <b>Mobile Print (QR)</b> tab in the Windows app.<br><b>On Windows:</b> Add a RAW TCP/IP printer to <code>${ipShow}:9100</code> with Brother MFC-7340 or DCP-7060D driver.`;
  }catch(e){}
  statusFetching = false;
}

async function fetchJobs(){
  try{
    const r = await fetch('/api/jobs', {headers: apiHeaders()});
    const arr = await r.json();
    const tb = document.getElementById('jobsBody');
    tb.innerHTML = arr.slice(0, 3).map(j=>`<tr><td>${j.type}</td><td>${j.src}</td><td>${Math.round(j.bytes/1024)} KB</td><td>${j.ok?'OK':'ERR'}</td></tr>`).join('');
  }catch(e){}
}

async function refreshStatus(){ await fetch('/api/status/refresh',{method:'POST',headers:apiHeaders()}); fetchStatus(); }
async function printTestPage(duplex){
  const url = duplex ? '/api/print/test?duplex=1' : '/api/print/test';
  const r = await fetch(url,{method:'POST',headers:apiHeaders()});
  const d = await r.json();
  alert(d.ok ? (lang==='vi'?'Đã gửi trang in thử!':'Test page sent!') : (d.error||'Error'));
  fetchStatus(); fetchJobs();
}
async function wakePrinter(){ await fetch('/api/printer/wake',{method:'POST',headers:apiHeaders()}); fetchStatus(); }
async function resetPrinter(){ await fetch('/api/printer/reset',{method:'POST',headers:apiHeaders()}); fetchStatus(); }
async function abortActiveJob(){
  const r = await fetch('/api/job/abort',{method:'POST',headers:apiHeaders()});
  const d = await r.json();
  alert(d.ok ? (lang==='vi'?'Đã gửi lệnh hủy & reset hàng đợi in!':'Abort command sent & queue reset!') : 'Error');
  fetchStatus(); fetchJobs();
}

function encodeBrLine(line){
  let allZero = true;
  for(let i=0;i<line.length;i++) if(line[i]!==0){allZero=false;break;}
  if(allZero) return new Uint8Array([0xFF]);
  const out = [1, Math.min(line.length-1,7)];
  if(line.length-1 >= 7){
    let rem = line.length - 1 - 7;
    while(rem >= 255){ out.push(255); rem -= 255; }
    out.push(rem);
  }
  for(let i=0;i<line.length;i++) out.push(line[i]);
  return new Uint8Array(out);
}
function encodeCanvasPageBody(canvas, chunks){
  const w = canvas.width, h = canvas.height;
  const ctx = canvas.getContext('2d');
  const img = ctx.getImageData(0,0,w,h).data;
  const gray = new Float32Array(w*h);
  for(let i=0;i<w*h;i++){
    const a = img[i*4+3]/255;
    const r = img[i*4]*a + 255*(1-a), g = img[i*4+1]*a + 255*(1-a), b = img[i*4+2]*a + 255*(1-a);
    gray[i] = 0.299*r + 0.587*g + 0.114*b;
  }
  const lineBytes = Math.ceil(w/8);
  const te = new TextEncoder();
  chunks.push(te.encode(`\x1b*b1030m`));
  let bandLines = [], bandLen = 0;
  const flushBand = () => {
    if(!bandLines.length) return;
    chunks.push(te.encode(`${bandLen+2}w`));
    chunks.push(new Uint8Array([0, bandLines.length]));
    bandLines.forEach(b=>chunks.push(b));
    bandLines=[]; bandLen=0;
  };
  for(let y=0;y<h;y++){
    const row = new Uint8Array(lineBytes);
    for(let x=0;x<w;x++){
      const idx = y*w+x;
      const oldP = gray[idx];
      const newP = oldP < 128 ? 0 : 255;
      if(newP === 0) row[x>>3] |= (0x80 >> (x&7));
      const err = oldP - newP;
      if(x+1<w) gray[idx+1] += err*7/16;
      if(y+1<h){
        if(x>0) gray[idx+w-1] += err*3/16;
        gray[idx+w] += err*5/16;
        if(x+1<w) gray[idx+w+1] += err/16;
      }
    }
    const enc = encodeBrLine(row);
    if(bandLen + enc.length >= 16000 || bandLines.length >= 64) flushBand();
    bandLines.push(enc); bandLen += enc.length;
  }
  flushBand();
  chunks.push(te.encode(`1030M\f`));
}
function buildHbpFromCanvases(canvases, dpi, paper, copies, eco, duplexMode){
  const chunks = [];
  const te = new TextEncoder();
  chunks.push(new Uint8Array(128));
  const isDup = duplexMode === 'long' || duplexMode === 'short';
  const bind = duplexMode === 'short' ? 'SHORTEDGE' : 'LONGEDGE';
  const pclDup = duplexMode === 'short' ? '\x1b&l2S' : (duplexMode === 'long' ? '\x1b&l1S' : '');
  let hdr = `\x1b%-12345X@PJL\n@PJL JOB NAME="MobilePrint"\n` +
    `\x1b%-12345X@PJL\n@PJL SET RAS1200MODE = FALSE\n@PJL SET RESOLUTION = ${dpi}\n` +
    `@PJL SET ECONOMODE = ${eco?'ON':'OFF'}\n@PJL SET SOURCETRAY = AUTO\n@PJL SET MEDIATYPE = REGULAR\n` +
    `@PJL SET PAPER = ${paper}\n@PJL SET PAGEPROTECT = AUTO\n@PJL SET ORIENTATION = PORTRAIT\n` +
    (isDup ? `@PJL SET DUPLEX = ON\n@PJL SET BINDING = ${bind}\n` : `@PJL SET DUPLEX = OFF\n`) +
    `@PJL ENTER LANGUAGE = PCL\n\x1bE\x1b&l${copies}X` + pclDup;
  chunks.push(te.encode(hdr));
  canvases.forEach(cv => encodeCanvasPageBody(cv, chunks));
  chunks.push(te.encode(`\x1b%-12345X@PJL\n@PJL EOJ NAME="MobilePrint"\n\x1b%-12345X\n`));
  return new Blob(chunks, {type:'application/octet-stream'});
}
function renderTextToCanvases(text, dpi, paper){
  const pw = paper==='LETTER' ? Math.round(8.2*dpi) : Math.round(8.0*dpi);
  const ph = paper==='LETTER' ? Math.round(10.7*dpi) : Math.round(11.35*dpi);
  const margin = Math.round(0.45*dpi);
  const fontSize = Math.max(18, Math.round(dpi*0.14));
  const lineH = Math.round(fontSize*1.4);
  const canvases = [];
  const mkPage = () => {
    const c = document.createElement('canvas'); c.width=pw; c.height=ph;
    const x = c.getContext('2d');
    x.fillStyle='#fff'; x.fillRect(0,0,pw,ph);
    x.fillStyle='#000'; x.font = `${fontSize}px system-ui, sans-serif`;
    return [c, x];
  };
  let [cv, ctx] = mkPage();
  let y = margin + fontSize;
  const maxW = pw - margin*2;
  for(const rawLine of (text||'').split(/\r?\n/)){
    const words = rawLine.split(' ');
    let cur = '';
    for(const w of words){
      const test = cur ? cur + ' ' + w : w;
      if(ctx.measureText(test).width > maxW && cur){
        if(y > ph - margin){ canvases.push(cv); [cv, ctx] = mkPage(); y = margin + fontSize; }
        ctx.fillText(cur, margin, y); y += lineH; cur = w;
      } else cur = test;
    }
    if(y > ph - margin){ canvases.push(cv); [cv, ctx] = mkPage(); y = margin + fontSize; }
    ctx.fillText(cur, margin, y); y += lineH;
  }
  canvases.push(cv);
  return canvases;
}

async function doBrowserPrint(){
  const msg = document.getElementById('prMsg');
  const btn = document.getElementById('btnPrint');
  const dpi = parseInt(document.getElementById('prDpi').value);
  const paper = document.getElementById('prPaper').value;
  const copies = parseInt(document.getElementById('prCopies').value)||1;
  const eco = document.getElementById('prEco').checked;
  const dup = document.getElementById('prDuplex').value;
  btn.disabled = true; btn.dataset.localBusy = '1';
  msg.textContent = lang==='vi' ? 'Đang xử lý & gửi dữ liệu in...' : 'Rendering & sending print job...';

  try{
    let blobToSend = null;
    let fileName = 'mobile_job.prn';
    if(printInputMode === 'text'){
      const txt = document.getElementById('prText').value;
      if(!txt.trim()){ btn.disabled=false; return; }
      const cvs = renderTextToCanvases(txt, Math.min(dpi,300), paper);
      const prev = document.getElementById('prCanvas');
      prev.width = cvs[0].width; prev.height = cvs[0].height;
      prev.getContext('2d').drawImage(cvs[0], 0, 0);
      document.getElementById('prPrevWrap').style.display='grid';
      blobToSend = buildHbpFromCanvases(cvs, Math.min(dpi,300), paper, copies, eco, dup);
    } else {
      const files = Array.from(document.getElementById('printFile').files);
      if(!files.length){ btn.disabled=false; return; }
      fileName = files[0].name;
      if(files.length===1 && /\.(prn|pjl|bin)$/i.test(files[0].name)){
        blobToSend = files[0];
      } else if(files.some(f => /\.(pdf|docx?)$/i.test(f.name))){
        msg.textContent = lang==='vi'
          ? 'Web ESP32 chỉ hỗ trợ Ảnh / TXT / PRN. Để in file PDF hoặc Word (.doc/.docx), hãy dùng app CHCPrinter APK trên điện thoại hoặc mở PC Hub (:8088)!'
          : 'ESP32 Web UI supports Images / TXT / PRN. To print PDF or Word (.doc/.docx), use the CHCPrinter APK app or PC Hub (:8088)!';
        delete btn.dataset.localBusy; btn.disabled = false; return;
      } else if(files.length===1 && /\.txt$/i.test(files[0].name)){
        const txt = await files[0].text();
        const cvs = renderTextToCanvases(txt, Math.min(dpi,300), paper);
        const prev = document.getElementById('prCanvas');
        prev.width = cvs[0].width; prev.height = cvs[0].height;
        prev.getContext('2d').drawImage(cvs[0], 0, 0);
        document.getElementById('prPrevWrap').style.display='grid';
        blobToSend = buildHbpFromCanvases(cvs, Math.min(dpi,300), paper, copies, eco, dup);
      } else {
        const pw = paper==='LETTER' ? Math.round(8.2*dpi) : Math.round(8.0*dpi);
        const ph = paper==='LETTER' ? Math.round(10.7*dpi) : Math.round(11.35*dpi);
        const cvs = [];
        for(const f of files){
          const img = await createImageBitmap(f);
          const c = document.createElement('canvas'); c.width=pw; c.height=ph;
          const ctx = c.getContext('2d');
          ctx.fillStyle='#fff'; ctx.fillRect(0,0,pw,ph);
          const scale = Math.min((pw-40)/img.width, (ph-40)/img.height);
          const dw = img.width*scale, dh = img.height*scale;
          ctx.drawImage(img, (pw-dw)/2, (ph-dh)/2, dw, dh);
          cvs.push(c);
        }
        const prev = document.getElementById('prCanvas');
        prev.width = cvs[0].width; prev.height = cvs[0].height;
        prev.getContext('2d').drawImage(cvs[0], 0, 0);
        document.getElementById('prPrevWrap').style.display='grid';
        blobToSend = buildHbpFromCanvases(cvs, dpi, paper, copies, eco, dup);
      }
    }
    const fd = new FormData();
    fd.append('file', blobToSend, fileName);
    const r = await fetch('/api/print/upload', {method:'POST', headers: apiHeaders(), body:fd});
    const res = await r.json();
    msg.textContent = res.ok ? (lang==='vi'?'Đã gửi lệnh in thành công!':'Print job sent!') : (res.error||'Error');
    fetchJobs(); fetchStatus();
  }catch(e){ msg.textContent = 'Error: '+e; }
  delete btn.dataset.localBusy;
  btn.disabled = false;
}

let lastScanBlob = null;
let rawScanImageData = null;
let scanPages = [];
let activeScanIdx = -1;
let webBatchTimer = null;
let webBatchRem = 0;
let webBatchDone = 0;

function renderAdjustedToCanvas(rawImg, br, ct, cv){
  if(!rawImg) return;
  cv.width = rawImg.width; cv.height = rawImg.height;
  const ctx = cv.getContext('2d');
  if(br === 0 && ct === 0){ ctx.putImageData(rawImg, 0, 0); return; }
  const src = rawImg.data;
  const dstImg = ctx.createImageData(rawImg.width, rawImg.height);
  const dst = dstImg.data;
  const bOff = br * 2.55;
  const c255 = ct * 2.55;
  const cf = (259 * (c255 + 255)) / (255 * (259 - c255));
  for(let i=0;i<src.length;i+=4){
    let r = cf * (src[i] - 128) + 128 + bOff;
    let g = cf * (src[i+1] - 128) + 128 + bOff;
    let b = cf * (src[i+2] - 128) + 128 + bOff;
    dst[i] = r<0?0:(r>255?255:r);
    dst[i+1] = g<0?0:(g>255?255:g);
    dst[i+2] = b<0?0:(b>255?255:b);
    dst[i+3] = 255;
  }
  ctx.putImageData(dstImg, 0, 0);
}
function updateWebScanGallery(){
  const bar = document.getElementById('scPageBar');
  const n = scanPages.length;
  const has = n > 0;
  document.getElementById('btnSavePng').disabled = !has;
  document.getElementById('btnSaveJpg').disabled = !has;
  document.getElementById('btnSavePdf').disabled = !has;
  const pdfBtn = document.getElementById('btnSavePdf');
  pdfBtn.textContent = has ? (lang==='vi'?`Tải PDF (${n} trang)`:`Save PDF (${n}p)`) : t('btn_save_pdf');
  if(!has){
    bar.style.display = 'none';
    rawScanImageData = null;
    const cv = document.getElementById('scCanvas');
    cv.width = 0; cv.height = 0;
    return;
  }
  activeScanIdx = Math.max(0, Math.min(activeScanIdx, n - 1));
  bar.style.display = 'flex';
  document.getElementById('scPgLbl').textContent = `${activeScanIdx + 1} / ${n}`;
  const pg = scanPages[activeScanIdx];
  rawScanImageData = pg.raw;
  document.getElementById('scBright').value = pg.br;
  document.getElementById('scContr').value = pg.ct;
  document.getElementById('scBrightVal').textContent = pg.br;
  document.getElementById('scContrVal').textContent = pg.ct;
  applyLiveScanAdjust();
}
function stepWebPage(d){ if(scanPages.length > 1){ activeScanIdx = (activeScanIdx + d + scanPages.length) % scanPages.length; clearWebCrop(); updateWebScanGallery(); } }
function moveWebPage(d){
  if(scanPages.length < 2) return;
  const i = activeScanIdx, j = i + d;
  if(j < 0 || j >= scanPages.length) return;
  const tmp = scanPages[i]; scanPages[i] = scanPages[j]; scanPages[j] = tmp;
  activeScanIdx = j;
  clearWebCrop();
  updateWebScanGallery();
}
let webZoom = 0; // 0 = Fit
let webCropBox = null;
let webDragStart = null;
function setWebZoom(dir){
  if(dir === 0) webZoom = 0;
  else {
    const base = webZoom || 1.0;
    webZoom = dir > 0 ? Math.min(3.5, +(base * 1.25).toFixed(2)) : Math.max(0.25, +(base / 1.25).toFixed(2));
  }
  applyWebZoom();
}
function applyWebZoom(){
  const cv = document.getElementById('scCanvas');
  const lbl = document.getElementById('scZoomLbl');
  if(!cv || !cv.width){ lbl.textContent = 'Fit'; return; }
  if(webZoom === 0){
    cv.style.width = '';
    cv.style.maxWidth = '100%';
    cv.style.height = 'auto';
    lbl.textContent = 'Fit';
  } else {
    cv.style.maxWidth = 'none';
    cv.style.width = Math.round(cv.width * webZoom) + 'px';
    cv.style.height = Math.round(cv.height * webZoom) + 'px';
    lbl.textContent = Math.round(webZoom * 100) + '%';
  }
  clearWebCrop();
}
function clearWebCrop(){
  webCropBox = null; webDragStart = null;
  const r = document.getElementById('scCropRect');
  if(r) r.style.display = 'none';
  const b1 = document.getElementById('btnWebCrop'), b2 = document.getElementById('btnWebCropClr');
  if(b1) b1.disabled = true;
  if(b2) b2.disabled = true;
}
function applyWebCrop(){
  if(!webCropBox || activeScanIdx < 0 || activeScanIdx >= scanPages.length) return;
  const {x0, y0, x1, y1} = webCropBox;
  const src = scanPages[activeScanIdx].raw;
  const cw = x1 - x0, ch = y1 - y0;
  if(cw < 12 || ch < 12) return;
  const tcv = document.createElement('canvas'); tcv.width = src.width; tcv.height = src.height;
  tcv.getContext('2d').putImageData(src, 0, 0);
  const cropped = tcv.getContext('2d').getImageData(x0, y0, cw, ch);
  scanPages[activeScanIdx].raw = cropped;
  clearWebCrop();
  webZoom = 0;
  updateWebScanGallery();
  applyWebZoom();
}
(function initWebCrop(){
  const cv = document.getElementById('scCanvas');
  const box = document.getElementById('scCropRect');
  if(!cv || !box) return;
  const getPt = (e) => {
    const rc = cv.getBoundingClientRect();
    const x = Math.max(0, Math.min(rc.width, e.clientX - rc.left));
    const y = Math.max(0, Math.min(rc.height, e.clientY - rc.top));
    return {x, y, rc};
  };
  cv.addEventListener('pointerdown', (e) => {
    if(!cv.width) return;
    cv.setPointerCapture(e.pointerId);
    webDragStart = getPt(e);
    box.style.display = 'block';
    box.style.left = webDragStart.x + 'px'; box.style.top = webDragStart.y + 'px';
    box.style.width = '0px'; box.style.height = '0px';
  });
  cv.addEventListener('pointermove', (e) => {
    if(!webDragStart) return;
    const p = getPt(e);
    const l = Math.min(webDragStart.x, p.x), t0 = Math.min(webDragStart.y, p.y);
    const w = Math.abs(p.x - webDragStart.x), h = Math.abs(p.y - webDragStart.y);
    box.style.left = l + 'px'; box.style.top = t0 + 'px';
    box.style.width = w + 'px'; box.style.height = h + 'px';
  });
  cv.addEventListener('pointerup', (e) => {
    if(!webDragStart) return;
    const p = getPt(e);
    const l = Math.min(webDragStart.x, p.x), t0 = Math.min(webDragStart.y, p.y);
    const w = Math.abs(p.x - webDragStart.x), h = Math.abs(p.y - webDragStart.y);
    webDragStart = null;
    if(w < 10 || h < 10 || !p.rc.width || !p.rc.height){ clearWebCrop(); return; }
    const sx = cv.width / p.rc.width, sy = cv.height / p.rc.height;
    webCropBox = {
      x0: Math.round(l * sx), y0: Math.round(t0 * sy),
      x1: Math.round((l + w) * sx), y1: Math.round((t0 + h) * sy)
    };
    document.getElementById('btnWebCrop').disabled = false;
    document.getElementById('btnWebCropClr').disabled = false;
  });
})();
function delWebPage(){
  if(activeScanIdx < 0 || activeScanIdx >= scanPages.length) return;
  scanPages.splice(activeScanIdx, 1);
  if(activeScanIdx >= scanPages.length) activeScanIdx = scanPages.length - 1;
  updateWebScanGallery();
}
function clearWebPages(){
  stopWebBatch();
  scanPages = []; activeScanIdx = -1;
  updateWebScanGallery();
  document.getElementById('scMsg').textContent = '';
}
function stopWebBatch(){
  if(webBatchTimer){ clearInterval(webBatchTimer); webBatchTimer = null; }
  document.getElementById('scBatchBar').style.display = 'none';
}
function startWebBatchCountdown(sec){
  stopWebBatch();
  webBatchRem = sec;
  const bar = document.getElementById('scBatchBar');
  const txt = document.getElementById('scBatchTxt');
  bar.style.display = 'flex';
  const upd = () => {
    const tgt = parseInt(document.getElementById('scTarget').value)||0;
    const pgTxt = tgt > 0 ? `(${webBatchDone}/${tgt})` : `(#${scanPages.length})`;
    txt.textContent = (lang==='vi'?`Lật mặt giấy! Tự quét trang tiếp sau ${webBatchRem}s `:`Flip paper! Next page in ${webBatchRem}s `) + pgTxt;
  };
  upd();
  webBatchTimer = setInterval(() => {
    webBatchRem--;
    if(webBatchRem <= 0){ stopWebBatch(); startScan(true); }
    else upd();
  }, 1000);
}
function batchScanNext(){ stopWebBatch(); startScan(true); }
function finishWebBatch(){
  stopWebBatch();
  document.getElementById('scMsg').textContent = (lang==='vi'?`Đã hoàn tất! Tổng ${scanPages.length} trang sẵn sàng tải PDF.`:`Batch finished! ${scanPages.length} pages ready for PDF.`);
}
function onScanAdjustInput(){
  const br = parseInt(document.getElementById('scBright').value)||0;
  const ct = parseInt(document.getElementById('scContr').value)||0;
  document.getElementById('scBrightVal').textContent = br;
  document.getElementById('scContrVal').textContent = ct;
  if(activeScanIdx >= 0 && activeScanIdx < scanPages.length){
    scanPages[activeScanIdx].br = br;
    scanPages[activeScanIdx].ct = ct;
  }
  applyLiveScanAdjust();
}
function resetScanAdj(){
  document.getElementById('scBright').value = 0;
  document.getElementById('scContr').value = 0;
  onScanAdjustInput();
}
function applyLiveScanAdjust(){
  if(!rawScanImageData) return;
  const cv = document.getElementById('scCanvas');
  const br = parseInt(document.getElementById('scBright').value)||0;
  const ct = parseInt(document.getElementById('scContr').value)||0;
  renderAdjustedToCanvas(rawScanImageData, br, ct, cv);
}
function unpackBits(src, outLen){
  const dst = new Uint8Array(outLen); dst.fill(255);
  let i=0, o=0;
  while(i<src.length && o<outLen){
    let n = src[i++]; if(n>127) n -= 256;
    if(n >= 0){
      const c = n+1;
      for(let k=0;k<c && i<src.length && o<outLen;k++) dst[o++] = src[i++];
    } else if(n !== -128){
      const c = 1-n;
      const v = src[i++];
      for(let k=0;k<c && o<outLen;k++) dst[o++] = v;
    }
  }
  return dst;
}
function parseBrscan4Packets(buf){
  const payloads = [];
  let i = 0, n = buf.length;
  while(i < n){
    const h = buf[i];
    if(h === 0x80 || h > 0xC1) break;
    if(h === 0){ payloads.push({hdr:0, data:new Uint8Array(0)}); i++; continue; }
    if(i+3 > n) break;
    const wlen = buf[i+1] | (buf[i+2]<<8);
    const dpos = i + 3 + wlen;
    if(dpos + 2 > n) break;
    const dlen = buf[dpos] | (buf[dpos+1]<<8);
    const total = dpos + 2 + dlen;
    if(total > n) break;
    payloads.push({hdr:h, data:buf.slice(dpos+2, total)});
    i = total;
  }
  return payloads;
}
function parseStdScanPackets(buf){
  const payloads = [];
  let i = 0, n = buf.length;
  while(i < n){
    const h = buf[i];
    if(h >= 0x80){
      if(h===0x84 || h===0x85){ i += 2; continue; }
      if(h===0x80 || h===0x81 || h===0x83 || h===0xE3) break;
      i++; continue;
    }
    if(h === 0){ payloads.push({hdr:0, data:new Uint8Array(0)}); i++; continue; }
    if(i+3 > n) break;
    const ln = buf[i+1] | (buf[i+2]<<8);
    if(i+3+ln > n) break;
    payloads.push({hdr:h, data:buf.slice(i+3, i+3+ln)});
    i += 3 + ln;
  }
  return payloads;
}

let adfStopReq = false;
function applyScanPreset(){
  const v = document.getElementById('scPreset').value;
  const parts = v.split('_');
  if(parts.length === 2){
    document.getElementById('scMode').value = parts[0];
    document.getElementById('scDpi').value = parts[1];
  }
}
async function startScan(fromBatch=false){
  stopWebBatch();
  if(!fromBatch){ webBatchDone = 0; adfStopReq = false; }
  const msg = document.getElementById('scMsg');
  const btn = document.getElementById('btnScan');
  const cbtn = document.getElementById('btnScanCancel');
  btn.disabled = true; btn.dataset.localBusy = '1'; cbtn.disabled = false;

  const mode = document.getElementById('scMode').value;
  const dpi = document.getElementById('scDpi').value;
  const paper = document.getElementById('scPaper').value;
  const source = document.getElementById('scSource') ? document.getElementById('scSource').value : 'fb';
  const br = document.getElementById('scBright').value;
  const ct = document.getElementById('scContr').value;
  const tgt = parseInt(document.getElementById('scTarget').value)||0;
  let adfCount = 0;

  try{
    while(!adfStopReq){
      msg.textContent = (source==='adf')
        ? (lang==='vi'?`Đang cuốn & quét trang ADF #${adfCount+1}...`:`Feeding & scanning ADF page #${adfCount+1}...`)
        : (lang==='vi'?'Đang làm nóng đèn quét & đọc dữ liệu...':'Warming up scanner & streaming...');
      const resp = await fetch(`/api/scan?mode=${mode}&dpi=${dpi}&paper=${paper}&source=${source}&brightness=${br}&contrast=${ct}`, {headers: apiHeaders()});
      if(resp.status === 204){
        if(adfCount === 0){
          msg.textContent = lang==='vi'?'Khay ADF đang trống! Hãy đặt giấy vào khay ADF rồi bấm Quét lại.':'ADF tray is empty! Load paper into ADF and scan again.';
        } else {
          msg.textContent = lang==='vi'?`Đã quét xong ${adfCount} trang từ khay ADF! Bấm Tải PDF để lưu thành 1 file.`:`ADF finished ${adfCount} pages! Click Save PDF to download 1 file.`;
        }
        break;
      }
      if(!resp.ok){
        const errTxt = await resp.text();
        msg.textContent = 'Scan error: ' + errTxt;
        break;
      }
      const infoHdr = resp.headers.get('X-Brother-Scan-Info') || '';
      const ab = await resp.arrayBuffer();
      const raw = new Uint8Array(ab);
      msg.textContent = (lang==='vi'?'Đã nhận ':'Received ') + Math.round(raw.length/1024) + ' KB. ' + (lang==='vi'?'Đang giải mã...':'Decoding...');

      const mArea = infoHdr.match(/area=(\d+)x(\d+)/);
      const width = mArea ? parseInt(mArea[1]) : 826;
      const cv = document.getElementById('scCanvas');
      const ctx = cv.getContext('2d');
      const b4 = parseBrscan4Packets(raw);
      const std = parseStdScanPackets(raw);

    if(mode === 'color'){
      let decoded = false;
      const concatPayloads = arr => {
        let tot = 0; arr.forEach(p=>{if(p.hdr>0) tot+=p.data.length;});
        const m = new Uint8Array(tot);
        let o = 0; arr.forEach(p=>{if(p.hdr>0){m.set(p.data, o); o+=p.data.length;}});
        return m;
      };
      // 1. Check brscan4 JPEG chunks (0x64) or standard 3-byte JPEG chunks
      const b4Jpg = b4.length ? concatPayloads(b4) : new Uint8Array(0);
      const stdJpg = std.length ? concatPayloads(std) : new Uint8Array(0);
      const candJpg = (b4Jpg.length > 4 && b4Jpg[0]===0xFF && b4Jpg[1]===0xD8) ? b4Jpg
                    : ((stdJpg.length > 4 && stdJpg[0]===0xFF && stdJpg[1]===0xD8) ? stdJpg : null);
      if(candJpg){
        const jb = new Blob([candJpg], {type:'image/jpeg'});
        const bmp = await createImageBitmap(jb);
        cv.width = bmp.width; cv.height = bmp.height;
        ctx.drawImage(bmp, 0, 0);
        rawScanImageData = ctx.getImageData(0, 0, cv.width, cv.height);
        lastScanBlob = jb;
        decoded = true;
      }
      // 2. Fallback: Brother DCP-7060D brscan4 planar YCrCb (0x04=Cr, 0x08=Y, 0x0C=Cb)
      if(!decoded && b4.length >= 3){
        const crRows = [], yRows = [], cbRows = [];
        let idx = 0;
        while(idx + 2 < b4.length){
          const p0=b4[idx], p1=b4[idx+1], p2=b4[idx+2];
          if((p0.hdr&0x1C)===0x04 && (p1.hdr&0x1C)===0x08 && (p2.hdr&0x1C)===0x0C){
            crRows.push(p0.data); yRows.push(p1.data); cbRows.push(p2.data);
            idx += 3;
          } else idx++;
        }
        const h = yRows.length;
        if(h > 0){
          const rowW = Math.min(yRows[0].length, crRows[0].length, cbRows[0].length, width);
          cv.width = rowW; cv.height = h;
          const img = ctx.createImageData(rowW, h);
          const out = img.data;
          for(let y=0;y<h;y++){
            const yr=yRows[y], crr=crRows[y], cbr=cbRows[y];
            const lw = Math.min(rowW, yr.length, crr.length, cbr.length);
            for(let x=0;x<lw;x++){
              const Y = yr[x], Cr = crr[x]-128, Cb = cbr[x]-128;
              let r = Y + 1.402*Cr, g = Y - 0.34414*Cb - 0.71414*Cr, b = Y + 1.772*Cb;
              const o = (y*rowW + x)*4;
              out[o] = r<0?0:(r>255?255:r);
              out[o+1] = g<0?0:(g>255?255:g);
              out[o+2] = b<0?0:(b>255?255:b);
              out[o+3] = 255;
            }
          }
          rawScanImageData = img;
          ctx.putImageData(img, 0, 0);
          decoded = true;
        }
      }
      // 3. Fallback: Brother MFC-7340 (brscan3) standard 3-byte planar RGB (0x44=R, 0x48=G, 0x4C=B, 0x00=blank)
      if(!decoded && std.length >= 1){
        const rgbRows = [];
        let idx = 0;
        const decCh = (h, data) => {
          const isRle = ((h & 0x02) !== 0) || (data.length !== width);
          return isRle ? unpackBits(data, width) : data.slice(0, width);
        };
        while(idx < std.length){
          const p0 = std[idx];
          if(p0.hdr === 0){ rgbRows.push(null); idx++; continue; }
          if(idx + 2 < std.length){
            const p1 = std[idx+1], p2 = std[idx+2];
            if((p0.hdr&0x1C)===0x04 && (p1.hdr&0x1C)===0x08 && (p2.hdr&0x1C)===0x0C){
              rgbRows.push([decCh(p0.hdr, p0.data), decCh(p1.hdr, p1.data), decCh(p2.hdr, p2.data)]);
              idx += 3;
              continue;
            }
          }
          idx++;
        }
        const h = rgbRows.length;
        if(h > 0){
          cv.width = width; cv.height = h;
          const img = ctx.createImageData(width, h);
          const out = img.data;
          for(let y=0;y<h;y++){
            const row = rgbRows[y];
            const base = y * width * 4;
            if(!row){
              for(let x=0;x<width;x++){ const o=base+x*4; out[o]=255; out[o+1]=255; out[o+2]=255; out[o+3]=255; }
            } else {
              const rr=row[0], gg=row[1], bb=row[2];
              for(let x=0;x<width;x++){
                const o=base+x*4;
                out[o]=rr[x]??255; out[o+1]=gg[x]??255; out[o+2]=bb[x]??255; out[o+3]=255;
              }
            }
          }
          rawScanImageData = img;
          ctx.putImageData(img, 0, 0);
          decoded = true;
        }
      }
      if(!decoded){
        msg.textContent = lang==='vi'?'Không giải mã được luồng ảnh màu!':'Failed to decode color scan stream.';
        break;
      }
    } else {
      const useB4 = b4.length > std.length;
      const pkts = useB4 ? b4 : std;
      const isBw = (mode === 'bw');
      let rowBytes = isBw ? Math.floor(width/8) : width;
      const rows = [];
      for(const p of pkts){
        if(p.hdr === 0){ const r = new Uint8Array(rowBytes); r.fill(isBw?0:255); rows.push(r); continue; }
        const isRle = (useB4 && (p.hdr & 0x02)!==0) || (p.data.length !== rowBytes);
        rows.push(isRle ? unpackBits(p.data, rowBytes) : p.data.slice(0, rowBytes));
      }
      const h = rows.length || 1;
      const renderW = isBw ? Math.min(width, rowBytes*8) : width;
      cv.width = renderW; cv.height = h;
      const img = ctx.createImageData(renderW, h);
      for(let y=0;y<h;y++){
        const r = rows[y];
        for(let x=0;x<renderW;x++){
          let v = 255;
          if(isBw){
            const bit = (r[x>>3] >> (7-(x&7))) & 1;
            v = bit ? 0 : 255;
          } else { v = r[x] ?? 255; }
          const o = (y*renderW+x)*4;
          img.data[o]=v; img.data[o+1]=v; img.data[o+2]=v; img.data[o+3]=255;
        }
      }
      rawScanImageData = img;
      ctx.putImageData(img,0,0);
    }
      scanPages.push({ raw: rawScanImageData, br: 0, ct: 0, w: rawScanImageData.width, h: rawScanImageData.height, kb: Math.round(raw.length/1024) });
      activeScanIdx = scanPages.length - 1;
      updateWebScanGallery();
      webBatchDone++;
      adfCount++;
      msg.textContent = (lang==='vi'?`Quét xong trang ${scanPages.length}! `:`Scanned page ${scanPages.length}! `) + `${rawScanImageData.width}x${rawScanImageData.height} px (${Math.round(raw.length/1024)} KB)`;
      if(source === 'adf'){
        if(tgt > 0 && adfCount >= tgt){
          msg.textContent += (lang==='vi'?` — Đã đủ ${adfCount} trang ADF!`:` — ADF target reached (${adfCount} pages)!`);
          break;
        }
        continue;
      }
      const delay = parseInt(document.getElementById('scBatchMode').value)||0;
      if(delay > 0 && (tgt === 0 || webBatchDone < tgt)){
        startWebBatchCountdown(delay);
      } else if(tgt > 0 && webBatchDone >= tgt){
        msg.textContent += (lang==='vi'?` — Đã đủ ${scanPages.length} trang!`:` — Batch complete (${scanPages.length} pages)!`);
      }
      break;
    }
    fetchJobs(); fetchStatus();
  }catch(e){ stopWebBatch(); updateWebScanGallery(); msg.textContent = 'Error: '+e; }
  delete btn.dataset.localBusy;
  btn.disabled = false; cbtn.disabled = true;
}
async function cancelScan(){ adfStopReq = true; stopWebBatch(); await fetch('/api/scan/cancel',{method:'POST',headers:apiHeaders()}); }
function saveScan(fmt){
  if(activeScanIdx < 0) return;
  const cv = document.getElementById('scCanvas');
  cv.toBlob(b => {
    const a = document.createElement('a');
    a.href = URL.createObjectURL(b);
    a.download = `scan_p${activeScanIdx+1}_${Date.now()}.${fmt==='jpeg'?'jpg':'png'}`;
    a.click();
  }, 'image/'+fmt, 0.92);
}
async function saveScanPdf(){
  if(!scanPages.length) return;
  const msg = document.getElementById('scMsg');
  const offCv = document.createElement('canvas');
  const pw = 595, ph = 842; // A4 pt
  const te = new TextEncoder();
  const parts = [];
  const offs = [];
  let pos = 0;
  const addStr = s => { const u = te.encode(s); parts.push(u); pos += u.length; };
  addStr('%PDF-1.4\n');
  const obj = (id, body) => { offs[id] = pos; addStr(`${id} 0 obj\n${body}\nendobj\n`); };
  const n = scanPages.length;
  const kids = [];
  for(let i=0;i<n;i++) kids.push(`${3 + i*3} 0 R`);
  obj(1, '<< /Type /Catalog /Pages 2 0 R >>');
  obj(2, `<< /Type /Pages /Kids [${kids.join(' ')}] /Count ${n} >>`);
  for(let i=0;i<n;i++){
    const pg = scanPages[i];
    renderAdjustedToCanvas(pg.raw, pg.br, pg.ct, offCv);
    const blob = await new Promise(res => offCv.toBlob(res, 'image/jpeg', 0.90));
    const jpg = new Uint8Array(await blob.arrayBuffer());
    const scale = Math.min((pw-28)/offCv.width, (ph-28)/offCv.height);
    const dw = (offCv.width*scale).toFixed(2), dh = (offCv.height*scale).toFixed(2);
    const dx = ((pw-offCv.width*scale)/2).toFixed(2), dy = ((ph-offCv.height*scale)/2).toFixed(2);
    const base = 3 + i*3;
    const content = `q\n${dw} 0 0 ${dh} ${dx} ${dy} cm\n/Im${i} Do\nQ\n`;
    obj(base, `<< /Type /Page /Parent 2 0 R /MediaBox [0 0 ${pw} ${ph}] /Resources << /XObject << /Im${i} ${base+1} 0 R >> >> /Contents ${base+2} 0 R >>`);
    offs[base+1] = pos;
    addStr(`${base+1} 0 obj\n<< /Type /XObject /Subtype /Image /Width ${offCv.width} /Height ${offCv.height} /ColorSpace /DeviceRGB /BitsPerComponent 8 /Filter /DCTDecode /Length ${jpg.length} >>\nstream\n`);
    parts.push(jpg); pos += jpg.length;
    addStr('\nendstream\nendobj\n');
    obj(base+2, `<< /Length ${content.length} >>\nstream\n${content}endstream`);
  }
  const totalObjs = 3 + n*3;
  const xrefPos = pos;
  let xr = `xref\n0 ${totalObjs}\n0000000000 65535 f \n`;
  for(let i=1;i<totalObjs;i++) xr += String(offs[i]).padStart(10,'0') + ' 00000 n \n';
  xr += `trailer\n<< /Size ${totalObjs} /Root 1 0 R >>\nstartxref\n${xrefPos}\n%%EOF\n`;
  addStr(xr);
  const pdfBlob = new Blob(parts, {type:'application/pdf'});
  const a = document.createElement('a');
  a.href = URL.createObjectURL(pdfBlob);
  a.download = `scan_${n}p_${Date.now()}.pdf`;
  a.click();
  msg.textContent = lang==='vi'?`Đã xuất 1 file PDF gồm ${n} trang!`:`Exported 1 PDF file (${n} pages)!`;
}

async function scanWifi(){
  const box = document.getElementById('wifiList');
  box.innerHTML = '...';
  const r = await fetch('/api/wifi/scan');
  const arr = await r.json();
  box.innerHTML = arr.map(w=>`<div class="wifi-item" onclick="document.getElementById('wfSsid').value='${w.ssid.replace(/'/g,"\\'")}'"><span>${w.ssid}</span><span>${w.rssi} dBm ${w.enc?'🔒':''}</span></div>`).join('');
}
async function connectWifi(){
  const ssid = document.getElementById('wfSsid').value.trim();
  const password = document.getElementById('wfPass').value;
  const hostname = document.getElementById('wfHost').value.trim();
  if(!ssid) return;
  document.getElementById('wfMsg').textContent = lang==='vi'?'Đang kết nối Wi-Fi...':'Connecting...';
  const r = await fetch('/api/wifi/connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid,password,hostname})});
  const d = await r.json();
  document.getElementById('wfMsg').textContent = d.ok ? `OK! IP: ${d.ip}` : (d.error||'Failed');
  fetchStatus();
}
async function resetWifi(){
  if(!confirm(lang==='vi'?'Xóa Wi-Fi và chuyển về chế độ AP?':'Reset Wi-Fi to AP mode?')) return;
  await fetch('/api/wifi/reset',{method:'POST'});
  fetchStatus();
}
async function uploadOta(){
  const f = document.getElementById('otaFile').files[0];
  if(!f) return;
  const fd = new FormData(); fd.append('firmware', f);
  document.getElementById('otaMsg').textContent = 'Uploading...';
  const r = await fetch('/api/ota',{method:'POST',body:fd});
  const d = await r.json();
  document.getElementById('otaMsg').textContent = d.ok ? 'OK! Rebooting...' : (d.error||'Error');
}

applyLang();
fetchStatus();
function getHubBase(){
  const el = document.getElementById('phHubUrl');
  let u = (el && el.value ? el.value : (localStorage.getItem('chc_hub_url')||'')).trim().replace(/\/+$/,'');
  if(u) localStorage.setItem('chc_hub_url', u);
  return u;
}
async function loadWebLanPrinters(){
  const hub = getHubBase();
  const msg = document.getElementById('phMsg');
  if(!hub){ msg.textContent = lang==='vi'?'Mở Desktop App trên PC để tự động nhận PC Hub (:8088) hoặc nhập URL PC Hub.':'Open Desktop App on PC to auto-detect PC Hub (:8088).'; return; }
  try{
    const r = await fetch(hub + '/api/lan_printers');
    const arr = await r.json();
    const sel = document.getElementById('phLanPr');
    sel.innerHTML = arr.map(p=>`<option value="${p.name}">${p.name} (${p.port})</option>`).join('');
    msg.textContent = (lang==='vi'?'Đã tải máy in LAN: ':'Loaded LAN printers: ') + arr.length;
  }catch(e){ msg.textContent = 'PC Hub Error: ' + e; }
}
async function sendWebPagesToLan(){
  const hub = getHubBase();
  const msg = document.getElementById('phMsg');
  if(!hub){ msg.textContent = lang==='vi'?'Chưa có URL PC Hub (:8088)!':'Missing PC Hub URL!'; return; }
  if(!scanPages.length){ msg.textContent = lang==='vi'?'Chưa có trang scan nào. Hãy bấm Scan trước hoặc dùng nút 1 chạm!':'No scanned pages yet!'; return; }
  const pr = document.getElementById('phLanPr').value || 'LBP251';
  const dup = document.getElementById('phLanDup').value;
  const cop = parseInt(document.getElementById('phLanCop').value)||1;
  msg.textContent = lang==='vi'?`Đang gửi ${scanPages.length} trang sang ${pr}...`:`Sending ${scanPages.length}p to ${pr}...`;
  try{
    const fd = new FormData();
    const cv = document.createElement('canvas');
    for(let i=0;i<scanPages.length;i++){
      const pg = scanPages[i];
      renderAdjustedToCanvas(pg.raw, pg.br||0, pg.ct||0, cv);
      const blob = await new Promise(res => cv.toBlob(res, 'image/jpeg', 0.92));
      fd.append('files', blob, `page_${i+1}.jpg`);
    }
    const r = await fetch(`${hub}/api/photo_lan_upload?printer=${encodeURIComponent(pr)}&duplex=${dup}&copies=${cop}`, {method:'POST', body:fd});
    const d = await r.json();
    msg.textContent = d.ok ? `Photo OK (${d.pages}p x${d.copies}, ${d.duplex}) -> ${d.printer}` : ('Error: '+(d.error||'failed'));
  }catch(e){ msg.textContent = 'Error: '+e; }
}
async function scanAndPhotoWebLan(){
  const hub = getHubBase();
  const msg = document.getElementById('phMsg');
  if(!hub){ msg.textContent = lang==='vi'?'Chưa có URL PC Hub (:8088)!':'Missing PC Hub URL!'; return; }
  const pr = document.getElementById('phLanPr').value || 'LBP251';
  const dup = document.getElementById('phLanDup').value;
  const cop = parseInt(document.getElementById('phLanCop').value)||1;
  const m = document.getElementById('scMode').value;
  const dpi = document.getElementById('scDpi').value;
  msg.textContent = lang==='vi'?`Đang Scan ADF & Photo 2 mặt sang ${pr}...`:`Scanning ADF & printing duplex to ${pr}...`;
  try{
    const r = await fetch(`${hub}/api/photo_lan_scan?printer=${encodeURIComponent(pr)}&duplex=${dup}&copies=${cop}&mode=${m}&dpi=${dpi}`, {method:'POST'});
    const d = await r.json();
    msg.textContent = d.ok ? `Photo OK (${d.pages}p x${d.copies}, ${d.duplex}) -> ${d.printer}` : ('Error: '+(d.error||'failed'));
  }catch(e){ msg.textContent = 'Error: '+e; }
}
(function(){ const s=localStorage.getItem('chc_hub_url'); if(s){ const e=document.getElementById('phHubUrl'); if(e) e.value=s; } })();
fetchJobs();
setInterval(fetchStatus, 1500);
</script>
</body>
</html>
)rawliteral";

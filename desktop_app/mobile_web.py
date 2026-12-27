# -*- coding: utf-8 -*-
"""
Mobile Phone Print & Scan Web Hub (runs on PC LAN port 8088).
Lets iPhone / Android phones upload PDF, Word (.docx), Photos (PNG/JPG/BMP/WebP),
or Quick Text, converts on PC via brother_hbp, and forwards straight to ESP32-S3.
Power by CHC LÊ HIẾU - 0916.804.167
"""

from __future__ import annotations

import io
import os
import socket
import tempfile
import threading
from typing import Callable, Optional

import qrcode
from flask import Flask, Response, jsonify, render_template_string, request
from PIL import Image
from werkzeug.serving import make_server

from brother_hbp import encode_pages_to_hbp, load_printable_file, render_text_to_images
from brother_scan_decoder import adjust_brightness_contrast, decode_brother_scan_stream
from cloud_sync import load_cloud_config, sync_pages_to_clouds
from lan_printer import list_windows_printers, print_images_to_windows_printer
from esp_client import EspClient


MOBILE_HTML = r"""<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>CHC Printer Mobile — CHC LÊ HIẾU</title>
<style>
:root{--bg:#0f172a;--card:#1e293b;--txt:#f1f5f9;--mut:#94a3b8;--pri:#3b82f6;--ok:#10b981;--bd:#334155}
*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
body{background:var(--bg);color:var(--txt);padding:14px;min-height:100vh}
.wrap{max-width:560px;margin:0 auto}
.hdr{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:14px 16px;margin-bottom:14px;display:flex;justify-content:space-between;align-items:center;gap:10px}
.hdr h1{font-size:1.02rem}
.hdr p{font-size:.78rem;color:#38bdf8;font-weight:700;margin-top:2px}
.card{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:15px;margin-bottom:14px}
.card h2{font-size:.95rem;margin-bottom:10px;color:#e2e8f0}
label{display:block;font-size:.82rem;color:var(--mut);margin:10px 0 4px}
input,select,textarea{width:100%;background:#0b1220;color:var(--txt);border:1px solid var(--bd);border-radius:10px;padding:11px;font-size:.92rem}
textarea{min-height:110px}
.row{display:flex;gap:10px}
.row > div{flex:1}
.chk{display:flex;gap:14px;margin:12px 0;font-size:.9rem}
.chk label{display:flex;align-items:center;gap:7px;margin:0;color:var(--txt)}
.chk input{width:auto}
.btn{width:100%;border:none;border-radius:11px;padding:13px;font-size:.96rem;font-weight:700;cursor:pointer;background:var(--ok);color:#fff;margin-top:8px}
.btn-pri{background:var(--pri)}
.btn-sec{background:#334155}
.btn:disabled{opacity:.5}
.tabs{display:flex;gap:8px;margin-bottom:10px}
.tab{flex:1;padding:9px;text-align:center;border-radius:9px;background:#0b1220;border:1px solid var(--bd);color:var(--mut);font-weight:600;font-size:.85rem;cursor:pointer}
.tab.active{background:var(--pri);border-color:var(--pri);color:#fff}
.badge{padding:5px 10px;border-radius:999px;font-size:.76rem;font-weight:700;background:rgba(59,130,246,.2);color:#60a5fa}
.msg{margin-top:10px;font-size:.88rem;color:#93c5fd;word-break:break-word}
.scan-img{width:100%;border-radius:10px;margin-top:10px;border:1px solid var(--bd);display:none}
.foot{text-align:center;color:var(--mut);font-size:.78rem;margin-top:12px}
.foot b{color:#38bdf8}
</style>
</head>
<body>
<div class="wrap">
  <div class="hdr">
    <div>
      <h1>CHC Printer Mobile</h1>
      <p>Power by CHC LÊ HIẾU - 0916.804.167</p>
    </div>
    <button class="btn-sec" style="border:none;border-radius:8px;padding:7px 11px;color:#fff;font-weight:600" onclick="toggleLang()" id="langBtn">EN</button>
  </div>

  <div class="card">
    <h2><span id="stLbl">Trạng thái máy in</span> <span class="badge" id="stBadge">...</span></h2>
    <div id="stDetail" style="font-size:.83rem;color:var(--mut)">--</div>
    <div id="jobBanner" style="display:none;margin-top:10px;padding:10px;border-radius:10px;background:rgba(245,158,11,.15);border:1px solid rgba(245,158,11,.45)">
      <div id="jobText" style="font-size:.84rem;color:#fde68a;font-weight:700"></div>
      <button class="btn" style="background:#ef4444;padding:8px;font-size:.84rem;margin-top:6px" onclick="abortJob()" id="btnAbort">Hủy lệnh treo</button>
    </div>
  </div>

  <div class="card">
    <h2 id="prTitle">In tài liệu từ Điện thoại</h2>
    <div class="tabs">
      <div class="tab active" onclick="setMode('file')" id="tFile">PDF / Word / Ảnh</div>
      <div class="tab" onclick="setMode('text')" id="tText">Soạn văn bản</div>
    </div>

    <div id="pFile">
      <label id="fLbl">Chọn tệp (PDF, Word .doc/.docx, Ảnh, TXT, PRN)</label>
      <input type="file" id="fileInput" accept=".pdf,.doc,.docx,.txt,.prn,.pjl,application/pdf,application/msword,application/vnd.openxmlformats-officedocument.wordprocessingml.document,text/plain,image/*">
    </div>
    <div id="pText" style="display:none">
      <label id="txtLbl">Nhập văn bản cần in</label>
      <textarea id="textInput" placeholder="Nhập nội dung..."></textarea>
    </div>

    <div class="row">
      <div>
        <label id="pLbl">Khổ giấy</label>
        <select id="paper"><option value="A4">A4</option><option value="LETTER">Letter</option></select>
      </div>
      <div>
        <label id="dLbl">DPI</label>
        <select id="dpi"><option value="300">300 DPI</option><option value="600" selected>600 DPI</option></select>
      </div>
      <div>
        <label id="cLbl">Số bản</label>
        <input type="number" id="copies" value="1" min="1" max="50">
      </div>
    </div>

    <div style="margin-top:8px">
      <label id="dupLbl">Tự động in 2 mặt (Duplex)</label>
      <select id="duplexMode">
        <option value="off" id="dupOff">Tắt (1 mặt)</option>
        <option value="long" id="dupLong">2 mặt tự động - Lật cạnh dài (Sách)</option>
        <option value="short" id="dupShort">2 mặt tự động - Lật cạnh ngắn (Lịch)</option>
      </select>
    </div>
    <div class="chk">
      <label><input type="checkbox" id="eco"> <span id="ecoLbl">Tiết kiệm mực</span></label>
    </div>

    <button class="btn" onclick="sendPrint()" id="btnPrint">In ngay</button>
    <div class="msg" id="prMsg"></div>
  </div>

  <div class="card">
    <h2 id="scTitle">Quét (Scan) về Điện thoại</h2>
    <div class="row">
      <div>
        <label>Mode</label>
        <select id="scMode"><option value="gray" selected>Grayscale</option><option value="color">Color</option><option value="bw">B&amp;W</option></select>
      </div>
      <div>
        <label>DPI</label>
        <select id="scDpi"><option value="100">100</option><option value="150" selected>150</option><option value="200">200</option><option value="300">300</option></select>
      </div>
      <div>
        <label id="scSrcLbl">Khay quét</label>
        <select id="scSource"><option value="fb">Flatbed</option><option value="adf">ADF (Tự cuốn)</option></select>
      </div>
    </div>
    <div class="row">
      <div>
        <label><span id="scBrLbl">Độ sáng</span>: <b id="scBrVal">0</b></label>
        <input type="range" id="scBr" min="-50" max="50" value="0" oninput="applyMobAdjust()">
      </div>
      <div>
        <label><span id="scCtLbl">Tương phản</span>: <b id="scCtVal">0</b></label>
        <input type="range" id="scCt" min="-50" max="50" value="0" oninput="applyMobAdjust()">
      </div>
    </div>
    <div class="row" style="margin-top:8px">
      <div><button class="btn btn-pri" onclick="doScan(false)" id="btnScan">Quét mới</button></div>
      <div><button class="btn" style="background:#059669" onclick="doScan(true)" id="btnScanAdd">+ Thêm trang</button></div>
    </div>
    <button class="btn" style="background:#0ea5e9;margin-top:6px" onclick="doScanToDrive()" id="btnScanDrive">Scan ADF -&gt; Google Drive (1 chạm)</button>
    <div class="msg" id="scMsg"></div>
    <div id="scPageBar" style="display:none;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:6px;margin-top:8px;background:#0f172a;padding:6px 10px;border-radius:8px">
      <div style="display:flex;align-items:center;gap:5px;flex-wrap:wrap">
        <button class="btn btn-sec" style="width:auto;padding:6px 10px;margin:0" onclick="stepMobPage(-1)">&lt;</button>
        <span id="scPgLbl" style="font-size:13px;font-weight:700">1 / 1</span>
        <button class="btn btn-sec" style="width:auto;padding:6px 10px;margin:0" onclick="stepMobPage(1)">&gt;</button>
        <button class="btn btn-sec" style="width:auto;padding:6px 8px;margin:0;font-size:12px" onclick="moveMobPage(-1)">◀ Đổi</button>
        <button class="btn btn-sec" style="width:auto;padding:6px 8px;margin:0;font-size:12px" onclick="moveMobPage(1)">Đổi ▶</button>
      </div>
      <div style="display:flex;gap:5px;flex-wrap:wrap;align-items:center">
        <button class="btn btn-sec" style="width:auto;padding:6px 9px;margin:0;font-size:12px" onclick="setMobZoom(-1)">-</button>
        <span id="mobZoomLbl" style="font-size:12px;font-weight:700;min-width:34px;text-align:center">Fit</span>
        <button class="btn btn-sec" style="width:auto;padding:6px 9px;margin:0;font-size:12px" onclick="setMobZoom(1)">+</button>
        <button class="btn btn-sec" style="width:auto;padding:6px 9px;margin:0;font-size:12px" onclick="setMobZoom(0)">Fit</button>
        <button class="btn" style="width:auto;padding:6px 9px;margin:0;font-size:12px;background:#0284c7" id="btnMobCrop" onclick="applyMobCrop()" disabled>Cắt vùng chọn</button>
        <button class="btn btn-sec" style="width:auto;padding:6px 9px;margin:0;font-size:12px" id="btnMobCropClr" onclick="clearMobCrop()" disabled>Bỏ chọn</button>
        <button class="btn btn-err" style="width:auto;padding:6px 9px;margin:0;font-size:12px" onclick="delMobPage()" id="btnDelSc">Xóa</button>
        <button class="btn btn-sec" style="width:auto;padding:6px 9px;margin:0;font-size:12px" onclick="clearMobPages()" id="btnClearSc">Xóa hết</button>
      </div>
    </div>
    <div id="mobViewWrap" style="display:none;overflow:auto;max-height:65vh;position:relative;margin-top:8px;text-align:center;touch-action:none">
      <div style="position:relative;display:inline-block">
        <img id="scanImg" class="scan-img" style="display:block;margin-top:0;cursor:crosshair" draggable="false">
        <div id="mobCropRect" style="display:none;position:absolute;border:2px dashed #38bdf8;background:rgba(56,189,248,0.18);pointer-events:none"></div>
      </div>
    </div>
    <div class="row" id="scanActions" style="display:none;margin-top:8px">
      <div><a id="scanDl" class="btn btn-sec" style="display:block;text-align:center;text-decoration:none" href="/api/scan/last.jpg" download="scan.jpg">Tải JPG (trang này)</a></div>
      <div><a id="scanPdfDl" class="btn" style="display:block;text-align:center;text-decoration:none;background:#2563eb" href="/api/scan/last.pdf" download="scan.pdf">Tải PDF (tất cả trang)</a></div>
    </div>
    <button class="btn" id="btnSyncCloud" style="display:none;background:#0ea5e9" onclick="syncScanCloud()">Đồng bộ PDF -&gt; Google Drive / OneDrive</button>
  </div>

  <div class="card" id="photoLanBox">
    <h2 id="phLanTitle">Photo 2 mặt sang máy in LAN (Canon LBP251...)</h2>
    <label id="phLanPrLbl">Máy in LAN (Windows)</label>
    <select id="lanPrinterSel"></select>
    <div class="row" style="margin-top:6px">
      <div><label id="phLanDupLbl">In 2 mặt</label><select id="lanDupSel"><option value="long">2 mặt cạnh dài</option><option value="short">2 mặt cạnh ngắn</option><option value="off">1 mặt</option></select></div>
      <div><label id="phLanCopLbl">Số bản</label><input type="number" id="lanCopies" value="1" min="1" max="99"></div>
    </div>
    <button class="btn" style="background:#059669;margin-top:8px" onclick="doScanAndPhotoLan()" id="btnScanPhotoLan">Scan ADF -&gt; Photo 2 mặt LAN (1 chạm)</button>
    <button class="btn" style="background:#7c3aed;margin-top:6px" onclick="printScanToLan()" id="btnPhotoLan">In các trang đã scan sang máy in LAN</button>
    <div class="msg" id="phLanMsg"></div>
  </div>

  <div class="foot"><b>Power by CHC LÊ HIẾU - 0916.804.167</b></div>
</div>

<script>
let lang = 'vi', mode = 'file';
function toggleLang(){
  lang = lang==='vi'?'en':'vi';
  document.getElementById('langBtn').textContent = lang==='vi'?'EN':'VI';
  document.getElementById('stLbl').textContent = lang==='vi'?'Trạng thái máy in':'Printer Status';
  document.getElementById('prTitle').textContent = lang==='vi'?'In tài liệu từ Điện thoại':'Print from Phone';
  document.getElementById('tFile').textContent = lang==='vi'?'PDF / Word / Ảnh':'PDF / Word / Photo';
  document.getElementById('tText').textContent = lang==='vi'?'Soạn văn bản':'Quick Text';
  document.getElementById('fLbl').textContent = lang==='vi'?'Chọn tệp (PDF, Word .doc/.docx, Ảnh, TXT, PRN)':'Select File (PDF, Word .doc/.docx, Photo, TXT, PRN)';
  document.getElementById('txtLbl').textContent = lang==='vi'?'Nhập văn bản cần in':'Enter text to print';
  document.getElementById('pLbl').textContent = lang==='vi'?'Khổ giấy':'Paper';
  document.getElementById('cLbl').textContent = lang==='vi'?'Số bản':'Copies';
  document.getElementById('dupLbl').textContent = lang==='vi'?'Tự động in 2 mặt (Duplex)':'Auto 2-Sided (Duplex)';
  document.getElementById('dupOff').textContent = lang==='vi'?'Tắt (1 mặt)':'Off (1-sided)';
  document.getElementById('dupLong').textContent = lang==='vi'?'2 mặt tự động - Lật cạnh dài (Sách)':'2-sided Long Edge (Book)';
  document.getElementById('dupShort').textContent = lang==='vi'?'2 mặt tự động - Lật cạnh ngắn (Lịch)':'2-sided Short Edge (Flip)';
  document.getElementById('ecoLbl').textContent = lang==='vi'?'Tiết kiệm mực':'Eco Mode';
  document.getElementById('btnPrint').textContent = lang==='vi'?'In ngay':'Print Now';
  document.getElementById('btnAbort').textContent = lang==='vi'?'Hủy lệnh treo':'Abort Hung Job';
  document.getElementById('scTitle').textContent = lang==='vi'?'Quét (Scan) về Điện thoại':'Scan to Phone';
  document.getElementById('scBrLbl').textContent = lang==='vi'?'Độ sáng':'Brightness';
  document.getElementById('scCtLbl').textContent = lang==='vi'?'Tương phản':'Contrast';
  document.getElementById('btnScan').textContent = lang==='vi'?'Quét mới':'New Scan';
  document.getElementById('btnScanAdd').textContent = lang==='vi'?'+ Thêm trang':'+ Add Page';
  document.getElementById('btnScanDrive').textContent = lang==='vi'?'Scan ADF -> Google Drive (1 chạm)':'Scan ADF -> Google Drive (1-Tap)';
  document.getElementById('btnDelSc').textContent = lang==='vi'?'Xóa trang':'Del Page';
  document.getElementById('btnClearSc').textContent = lang==='vi'?'Xóa hết':'Clear All';
  document.getElementById('btnSyncCloud').textContent = lang==='vi'?'Đồng bộ PDF -> Google Drive / OneDrive':'Sync PDF -> Google Drive / OneDrive';
  updateMobScanUi();
}
function setMode(m){
  mode = m;
  document.getElementById('tFile').classList.toggle('active', m==='file');
  document.getElementById('tText').classList.toggle('active', m==='text');
  document.getElementById('pFile').style.display = m==='file'?'block':'none';
  document.getElementById('pText').style.display = m==='text'?'block':'none';
}
const ST_MAP = {
  vi: {ready:'Sẵn sàng',printing:'Đang in...',scanning:'Đang quét...',sleep:'Đang ngủ',warming:'Đang khởi động...',cooling:'Đang làm nguội...',toner_low:'Sắp hết mực!',toner_empty:'Hết mực!',replace_toner:'Thay hộp mực!',drum_low:'Trống sắp hết!',replace_drum:'Thay trống (Drum)!',paper_empty:'Hết giấy!',cover_open:'Nắp máy mở!',paper_jam:'Kẹt giấy!',error:'Lỗi máy in!',disconnected:'Chưa cắm USB'},
  en: {ready:'Ready',printing:'Printing...',scanning:'Scanning...',sleep:'Sleep Mode',warming:'Warming up...',cooling:'Cooling...',toner_low:'Toner Low!',toner_empty:'Toner Empty!',replace_toner:'Replace Toner!',drum_low:'Drum Near End!',replace_drum:'Replace Drum!',paper_empty:'Paper Empty!',cover_open:'Cover Open!',paper_jam:'Paper Jam!',error:'Printer Error!',disconnected:'USB Disconnected'}
};
async function pollStatus(){
  try{
    const r = await fetch('/api/status');
    const d = await r.json();
    const sk = d.state_key || 'disconnected';
    const badgeEl = document.getElementById('stBadge');
    let badgeTxt = (ST_MAP[lang] && ST_MAP[lang][sk]) || sk;
    const extraWarn = [];
    if(d.toner_alert && !sk.includes('toner')) extraWarn.push(d.toner_alert==='low'?(lang==='vi'?'Sắp hết mực':'Toner Low'):(lang==='vi'?'Hết/Thay mực':'Replace Toner'));
    if(d.drum_alert && !sk.includes('drum')) extraWarn.push(d.drum_alert==='low'?(lang==='vi'?'Sắp hết hạn Drum':'Drum Near End'):(lang==='vi'?'Thay Drum':'Replace Drum'));
    if(extraWarn.length) badgeTxt += ' • ' + extraWarn.join(', ');
    badgeEl.textContent = badgeTxt;
    const isErr = ['paper_jam','cover_open','paper_empty','replace_toner','toner_empty','replace_drum','error','disconnected'].includes(sk);
    const isWarn = ['toner_low','drum_low'].includes(sk) || extraWarn.length > 0;
    badgeEl.style.background = isErr ? '#7f1d1d' : (isWarn ? '#78350f' : '#065f46');
    badgeEl.style.color = isErr ? '#fecaca' : (isWarn ? '#fde68a' : '#34d399');
    const tr = d.toner_remain >= 0 ? d.toner_remain.toFixed(0)+'%' : '--';
    const dr = d.drum_remain >= 0 ? d.drum_remain.toFixed(0)+'%' : '--';
    const clCnt = Array.isArray(d.clients) ? d.clients.length : 0;
    const sig = d.usb_connected ? `${d.paper_empty?'📑 Hết giấy':'✅ Giấy OK'} | ${d.selected?'🟢 Sẵn sàng':'🔴 Offline'}` : '🔌 Chưa cắm USB';
    document.getElementById('stDetail').textContent = `${d.model || 'Brother Printer'} | Mực: ${tr} | Drum: ${dr} | ${sig}` + (d.display ? ` | LCD: ${d.display}` : '');
    const dm = document.getElementById('duplexMode');
    if(dm){
      const hasDup = (d.duplex_supported !== false);
      dm.disabled = !hasDup;
      if(!hasDup) dm.value = 'off';
    }
    const aj = d.active_job || {};
    const jb = document.getElementById('jobBanner');
    if(aj.active){
      jb.style.display = 'block';
      document.getElementById('jobText').textContent = `${aj.type} ← ${aj.client_name||aj.client_ip} (${Math.round((aj.bytes||0)/1024)} KB, ${aj.elapsed_s||0}s)`;
    } else {
      jb.style.display = 'none';
    }
    document.getElementById('btnPrint').disabled = !!aj.active;
    document.getElementById('btnScan').disabled = !!aj.active;
    document.getElementById('btnScanDrive').disabled = !!aj.active;
  }catch(e){}
}
async function abortJob(){
  await fetch('/api/job/abort', {method:'POST'});
  pollStatus();
}
async function sendPrint(){
  const btn = document.getElementById('btnPrint');
  const msg = document.getElementById('prMsg');
  btn.disabled = true;
  msg.textContent = lang==='vi'?'Đang xử lý & gửi lệnh in...':'Processing & sending...';
  try{
    const fd = new FormData();
    fd.append('paper', document.getElementById('paper').value);
    fd.append('dpi', document.getElementById('dpi').value);
    fd.append('copies', document.getElementById('copies').value);
    fd.append('duplex_mode', document.getElementById('duplexMode').value);
    fd.append('eco', document.getElementById('eco').checked ? '1' : '0');
    if(mode==='text'){
      fd.append('text', document.getElementById('textInput').value);
    } else {
      const f = document.getElementById('fileInput').files[0];
      if(!f){ btn.disabled=false; return; }
      fd.append('file', f);
    }
    const r = await fetch('/api/print', {method:'POST', body:fd});
    const res = await r.json();
    msg.textContent = res.ok ? (lang==='vi'?'Đã gửi lệnh in thành công! ('+Math.round(res.bytes/1024)+' KB)':'Sent! ('+Math.round(res.bytes/1024)+' KB)') : ('Error: '+(res.error||'Failed'));
  }catch(e){ msg.textContent = 'Error: '+e; }
  btn.disabled = false;
}
let mobScanTotal = 0, mobScanIdx = 0, mobZoom = 0, mobCropBox = null, mobDragStart = null;
function updateMobScanUi(){
  const bar = document.getElementById('scPageBar');
  const acts = document.getElementById('scanActions');
  const syncBtn = document.getElementById('btnSyncCloud');
  const wrap = document.getElementById('mobViewWrap');
  if(mobScanTotal <= 0){
    bar.style.display = 'none';
    acts.style.display = 'none';
    syncBtn.style.display = 'none';
    wrap.style.display = 'none';
    return;
  }
  mobScanIdx = Math.max(0, Math.min(mobScanIdx, mobScanTotal - 1));
  bar.style.display = 'flex';
  acts.style.display = 'flex';
  syncBtn.style.display = 'block';
  wrap.style.display = 'block';
  document.getElementById('scPgLbl').textContent = `${mobScanIdx + 1} / ${mobScanTotal}`;
  document.getElementById('scanDl').textContent = lang==='vi'?`Tải JPG (${mobScanIdx+1})`:`Save JPG (${mobScanIdx+1})`;
  document.getElementById('scanPdfDl').textContent = lang==='vi'?`Tải PDF (${mobScanTotal} trang)`:`Save PDF (${mobScanTotal}p)`;
  applyMobAdjust(false);
}
function showMobPage(idx){
  mobScanIdx = Math.max(0, Math.min(idx, mobScanTotal - 1));
  const img = document.getElementById('scanImg');
  img.src = `/api/scan/page/${mobScanIdx}.jpg?ts=${Date.now()}`;
  clearMobCrop();
  updateMobScanUi();
}
function stepMobPage(delta){ if(mobScanTotal > 1) showMobPage((mobScanIdx + delta + mobScanTotal) % mobScanTotal); }
async function moveMobPage(delta){
  if(mobScanTotal < 2) return;
  const r = await fetch(`/api/scan/move/${mobScanIdx}/${delta}`, {method:'POST'});
  const d = await r.json();
  if(d.ok) showMobPage(d.idx);
}
function setMobZoom(dir){
  if(dir === 0) mobZoom = 0;
  else {
    const base = mobZoom || 1.0;
    mobZoom = dir > 0 ? Math.min(3.5, +(base*1.25).toFixed(2)) : Math.max(0.25, +(base/1.25).toFixed(2));
  }
  const img = document.getElementById('scanImg');
  const lbl = document.getElementById('mobZoomLbl');
  if(!mobZoom){
    img.style.width = ''; img.style.maxWidth = '100%';
    lbl.textContent = 'Fit';
  } else if(img.naturalWidth){
    img.style.maxWidth = 'none';
    img.style.width = Math.round(img.naturalWidth * mobZoom) + 'px';
    lbl.textContent = Math.round(mobZoom * 100) + '%';
  }
  clearMobCrop();
}
function clearMobCrop(){
  mobCropBox = null; mobDragStart = null;
  const r = document.getElementById('mobCropRect');
  if(r) r.style.display = 'none';
  const b1 = document.getElementById('btnMobCrop'), b2 = document.getElementById('btnMobCropClr');
  if(b1) b1.disabled = true;
  if(b2) b2.disabled = true;
}
async function applyMobCrop(){
  if(!mobCropBox || mobScanTotal <= 0) return;
  const q = `x0=${mobCropBox.x0}&y0=${mobCropBox.y0}&x1=${mobCropBox.x1}&y1=${mobCropBox.y1}`;
  const r = await fetch(`/api/scan/crop/${mobScanIdx}?${q}`, {method:'POST'});
  const d = await r.json();
  if(d.ok){ mobZoom = 0; setMobZoom(0); showMobPage(mobScanIdx); }
}
(function initMobCrop(){
  const img = document.getElementById('scanImg');
  const box = document.getElementById('mobCropRect');
  if(!img || !box) return;
  const getPt = (e) => {
    const rc = img.getBoundingClientRect();
    return {x: Math.max(0, Math.min(rc.width, e.clientX - rc.left)), y: Math.max(0, Math.min(rc.height, e.clientY - rc.top)), rc};
  };
  img.addEventListener('pointerdown', (e) => {
    if(!img.naturalWidth) return;
    img.setPointerCapture(e.pointerId);
    mobDragStart = getPt(e);
    box.style.display = 'block';
    box.style.left = mobDragStart.x+'px'; box.style.top = mobDragStart.y+'px';
    box.style.width = '0px'; box.style.height = '0px';
  });
  img.addEventListener('pointermove', (e) => {
    if(!mobDragStart) return;
    const p = getPt(e);
    const l = Math.min(mobDragStart.x, p.x), t0 = Math.min(mobDragStart.y, p.y);
    box.style.left = l+'px'; box.style.top = t0+'px';
    box.style.width = Math.abs(p.x - mobDragStart.x)+'px';
    box.style.height = Math.abs(p.y - mobDragStart.y)+'px';
  });
  img.addEventListener('pointerup', (e) => {
    if(!mobDragStart) return;
    const p = getPt(e);
    const l = Math.min(mobDragStart.x, p.x), t0 = Math.min(mobDragStart.y, p.y);
    const w = Math.abs(p.x - mobDragStart.x), h = Math.abs(p.y - mobDragStart.y);
    mobDragStart = null;
    if(w < 10 || h < 10 || !p.rc.width || !p.rc.height){ clearMobCrop(); return; }
    mobCropBox = {
      x0: +(l / p.rc.width).toFixed(4), y0: +(t0 / p.rc.height).toFixed(4),
      x1: +((l + w) / p.rc.width).toFixed(4), y1: +((t0 + h) / p.rc.height).toFixed(4)
    };
    document.getElementById('btnMobCrop').disabled = false;
    document.getElementById('btnMobCropClr').disabled = false;
  });
})();
async function loadLanPrinters(){
  try{
    const r = await fetch('/api/lan_printers');
    const arr = await r.json();
    const sel = document.getElementById('lanPrinterSel');
    sel.innerHTML = arr.map(p=>`<option value="${p.name}">${p.name} (${p.port})</option>`).join('');
  }catch(e){}
}
async function printScanToLan(){
  const msg = document.getElementById('phLanMsg');
  const pr = document.getElementById('lanPrinterSel').value;
  const dup = document.getElementById('lanDupSel').value;
  const copies = parseInt(document.getElementById('lanCopies').value)||1;
  msg.textContent = lang==='vi'?`Đang gửi in 2 mặt sang ${pr}...`:`Printing duplex to ${pr}...`;
  const r = await fetch(`/api/photo_lan?printer=${encodeURIComponent(pr)}&duplex=${dup}&copies=${copies}`, {method:'POST'});
  const d = await r.json();
  msg.textContent = d.ok ? `Photo OK (${d.pages}p x${d.copies}, ${d.duplex}) -> ${d.printer}` : ('Error: '+(d.error||'failed'));
}
async function doScanAndPhotoLan(){
  const btn = document.getElementById('btnScanPhotoLan');
  const msg = document.getElementById('phLanMsg');
  btn.disabled = true;
  const pr = document.getElementById('lanPrinterSel').value;
  const dup = document.getElementById('lanDupSel').value;
  const copies = parseInt(document.getElementById('lanCopies').value)||1;
  const m = document.getElementById('scMode').value;
  const d = document.getElementById('scDpi').value;
  msg.textContent = lang==='vi'?`Đang scan ADF & in 2 mặt sang ${pr}...`:`Scanning ADF & printing duplex to ${pr}...`;
  try{
    const r = await fetch(`/api/photo_lan_scan?printer=${encodeURIComponent(pr)}&duplex=${dup}&copies=${copies}&mode=${m}&dpi=${d}`, {method:'POST'});
    const res = await r.json();
    if(res.ok){
      mobScanTotal = res.pages||0; mobScanIdx = Math.max(0, mobScanTotal-1);
      if(mobScanTotal>0) showMobPage(mobScanIdx);
      msg.textContent = `Photo OK (${res.pages}p x${res.copies}, ${res.duplex}) -> ${res.printer}`;
    } else {
      msg.textContent = 'Error: ' + (res.error||'failed');
    }
  }catch(e){ msg.textContent = 'Error: '+e; }
  btn.disabled = false;
}
loadLanPrinters();
async function delMobPage(){
  if(mobScanTotal <= 0) return;
  const r = await fetch(`/api/scan/delete/${mobScanIdx}`, {method:'POST'});
  const d = await r.json();
  mobScanTotal = d.count || 0;
  if(mobScanTotal > 0){ showMobPage(Math.min(mobScanIdx, mobScanTotal - 1)); }
  else { updateMobScanUi(); document.getElementById('scMsg').textContent = ''; }
}
async function clearMobPages(){
  await fetch('/api/scan/clear', {method:'POST'});
  mobScanTotal = 0; mobScanIdx = 0;
  updateMobScanUi();
  document.getElementById('scMsg').textContent = '';
}
async function doScan(append){
  const btn = document.getElementById('btnScan');
  const btnAdd = document.getElementById('btnScanAdd');
  const msg = document.getElementById('scMsg');
  btn.disabled = true; btnAdd.disabled = true;
  const m = document.getElementById('scMode').value;
  const d = document.getElementById('scDpi').value;
  const src = document.getElementById('scSource') ? document.getElementById('scSource').value : 'fb';
  let adfIdx = 0;
  try{
    while(true){
      msg.textContent = src==='adf'
        ? (lang==='vi'?`Đang cuốn & quét trang ADF #${adfIdx+1}...`:`Feeding ADF page #${adfIdx+1}...`)
        : (lang==='vi'?'Đang quét từ máy in...':'Scanning...');
      const r = await fetch(`/api/scan?mode=${m}&dpi=${d}&source=${src}&append=${(append || adfIdx>0)?1:0}`);
      if(r.status === 204){
        msg.textContent = adfIdx === 0
          ? (lang==='vi'?'Khay ADF đang trống!':'ADF tray is empty!')
          : (lang==='vi'?`Đã quét xong ${adfIdx} trang từ khay ADF!`:`ADF finished ${adfIdx} pages!`);
        break;
      }
      if(!r.ok) throw new Error(await r.text());
      const blob = await r.blob();
      const total = parseInt(r.headers.get('X-Scan-Pages') || '1') || 1;
      mobScanTotal = total;
      mobScanIdx = total - 1;
      const url = URL.createObjectURL(blob);
      const img = document.getElementById('scanImg');
      img.src = url;
      updateMobScanUi();
      adfIdx++;
      msg.textContent = (lang==='vi'?`Đã quét trang ${total}! Bấm "+ Thêm trang" để quét tiếp hoặc tải 1 file PDF.`:`Scanned page ${total}! Tap "+ Add Page" or download 1 combined PDF.`);
      if(src !== 'adf') break;
    }
  }catch(e){ msg.textContent = 'Error: '+e; }
  btn.disabled = false; btnAdd.disabled = false;
}
function applyMobAdjust(refreshLinks=true){
  const br = parseInt(document.getElementById('scBr').value)||0;
  const ct = parseInt(document.getElementById('scCt').value)||0;
  document.getElementById('scBrVal').textContent = br;
  document.getElementById('scCtVal').textContent = ct;
  const bPct = Math.max(20, 100 + br * 1.5);
  const cPct = Math.max(20, 100 + ct * 1.7);
  document.getElementById('scanImg').style.filter = `brightness(${bPct}%) contrast(${cPct}%)`;
  if(refreshLinks || true){
    const q = `?page=${mobScanIdx}&bright=${br}&contr=${ct}&ts=${Date.now()}`;
    document.getElementById('scanDl').href = '/api/scan/last.jpg' + q;
    document.getElementById('scanPdfDl').href = `/api/scan/last.pdf?bright=${br}&contr=${ct}&ts=${Date.now()}`;
  }
}
async function doScanToDrive(){
  const btn = document.getElementById('btnScanDrive');
  const msg = document.getElementById('scMsg');
  btn.disabled = true;
  msg.textContent = lang==='vi'?'Đang scan ADF & gửi Google Drive...':'Scanning ADF & saving to Google Drive...';
  try{
    const dpi = document.getElementById('scDpi').value;
    const mode = document.getElementById('scMode').value;
    const br = parseInt(document.getElementById('scBr').value)||0;
    const ct = parseInt(document.getElementById('scCt').value)||0;
    const r = await fetch(`/api/scan_to_gdrive?dpi=${dpi}&mode=${mode}&bright=${br}&contr=${ct}`, {method:'POST'});
    const d = await r.json();
    if(d.ok){
      mobScanTotal = d.pages||0;
      mobScanIdx = Math.max(0, mobScanTotal-1);
      refreshMobScanView();
      const gd = (d.saved||[]).map(s=>s.provider+': '+s.path).join(' | ');
      msg.textContent = (lang==='vi'?`Đã scan ${mobScanTotal} trang -> Google Drive: `:`Scanned ${mobScanTotal}p -> Google Drive: `) + gd;
    } else {
      msg.textContent = 'Error: ' + JSON.stringify(d.error || d.errors || d);
    }
  }catch(e){ msg.textContent = 'Error: '+e; }
  btn.disabled = false;
}
async function syncScanCloud(){
  const msg = document.getElementById('scMsg');
  const br = parseInt(document.getElementById('scBr').value)||0;
  const ct = parseInt(document.getElementById('scCt').value)||0;
  const r = await fetch(`/api/scan_sync?bright=${br}&contr=${ct}`, {method:'POST'});
  const d = await r.json();
  if(d.saved && d.saved.length){
    msg.textContent = (lang==='vi'?'Đã đồng bộ PDF: ':'Synced PDF: ') + d.saved.map(s=>s.provider+': '+s.path).join(' | ');
  } else {
    msg.textContent = 'Error: ' + JSON.stringify(d.errors || 'No cloud folder');
  }
}
pollStatus();
setInterval(pollStatus, 1500);
</script>
</body>
</html>
"""


def get_lan_ip() -> str:
    """Return the primary LAN IPv4 address of this PC."""
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        return "127.0.0.1"


def make_qr_image(payload: str, box_size: int = 6) -> Image.Image:
    qr = qrcode.QRCode(border=2, box_size=box_size)
    qr.add_data(payload)
    qr.make(fit=True)
    return qr.make_image(fill_color="black", back_color="white").convert("RGB")


def create_mobile_flask_app(get_client_fn: Callable[[], EspClient]) -> Flask:
    flask_app = Flask("brother_mobile_hub")
    last_scanned_pages = []

    def _hub_client() -> EspClient:
        base = get_client_fn()
        remote = request.remote_addr or "phone"
        return EspClient(
            host=base.host,
            port=base.port,
            raw_port=base.raw_port,
            client_name=f"MobileHub ({remote})",
            client_kind="mobile_hub",
        )

    @flask_app.after_request
    def _add_cors(resp):
        resp.headers["Access-Control-Allow-Origin"] = "*"
        resp.headers["Access-Control-Allow-Methods"] = "GET, POST, DELETE, OPTIONS"
        resp.headers["Access-Control-Allow-Headers"] = "Content-Type, X-Client-Name, X-Client-Kind"
        return resp

    @flask_app.get("/")
    def index():
        return render_template_string(MOBILE_HTML)

    @flask_app.get("/api/status")
    def api_status():
        try:
            st = _hub_client().get_status(timeout=2.5)
            return jsonify(st)
        except Exception as exc:
            return jsonify({"state_key": "disconnected", "error": str(exc)}), 200

    @flask_app.post("/api/job/abort")
    def api_abort():
        try:
            return jsonify(_hub_client().abort_job(timeout=5.0))
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500

    @flask_app.post("/api/print")
    def api_print():
        paper = request.form.get("paper", "A4")
        dpi = int(request.form.get("dpi", "600"))
        copies = max(1, int(request.form.get("copies", "1")))
        duplex_mode = request.form.get("duplex_mode", "")
        if duplex_mode in ("long", "short"):
            duplex = True
            duplex_binding = duplex_mode
        else:
            duplex = request.form.get("duplex") == "1"
            duplex_binding = "long"
        eco = request.form.get("eco") == "1"
        text = request.form.get("text", "")

        try:
            if text.strip():
                imgs = render_text_to_images(text, dpi=min(dpi, 300), paper=paper)
                raw_job = encode_pages_to_hbp(
                    imgs, job_name="PhoneText", dpi=min(dpi, 300),
                    paper=paper, copies=copies, economode=eco,
                    duplex=duplex, duplex_binding=duplex_binding, dither=False
                )
            elif "file" in request.files:
                up = request.files["file"]
                ext = os.path.splitext(up.filename or "upload.bin")[1] or ".bin"
                tmp_fd, tmp_path = tempfile.mkstemp(suffix=ext)
                os.close(tmp_fd)
                try:
                    up.save(tmp_path)
                    raw_job = load_printable_file(
                        tmp_path, dpi=dpi, paper=paper, copies=copies,
                        economode=eco, duplex=duplex, duplex_binding=duplex_binding, dither=True
                    )
                finally:
                    if os.path.exists(tmp_path):
                        os.remove(tmp_path)
            else:
                return jsonify({"ok": False, "error": "No file or text provided"}), 400

            client = _hub_client()
            try:
                client.send_print_http(raw_job, "mobile_job.prn")
            except Exception:
                client.send_print_raw_tcp(raw_job)
            return jsonify({"ok": True, "bytes": len(raw_job)})
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500

    @flask_app.get("/api/scan")
    def api_scan():
        mode = request.args.get("mode", "gray")
        dpi = int(request.args.get("dpi", "150"))
        source = request.args.get("source", "fb")
        try:
            append = request.args.get("append", "0") in ("1", "true", "yes")
            raw, hdr = _hub_client().scan_page_raw(dpi=dpi, mode=mode, paper="A4", source=source)
            if hdr == "ADF_EMPTY":
                return Response("", status=204, mimetype="text/plain")
            img = decode_brother_scan_stream(raw, hdr, mode_hint=mode)
            if not append:
                last_scanned_pages.clear()
            last_scanned_pages.append(img.convert("RGB"))
            buf = io.BytesIO()
            img.convert("RGB").save(buf, format="JPEG", quality=92)
            return Response(
                buf.getvalue(),
                mimetype="image/jpeg",
                headers={"X-Scan-Pages": str(len(last_scanned_pages))},
            )
        except Exception as exc:
            return Response(str(exc), status=500, mimetype="text/plain")

    def _adjusted_last_pages():
        br = int(request.args.get("bright", "0"))
        ct = int(request.args.get("contr", "0"))
        if br == 0 and ct == 0:
            return [p.convert("RGB") for p in last_scanned_pages]
        return [adjust_brightness_contrast(p, br, ct) for p in last_scanned_pages]

    @flask_app.get("/api/scan/pages")
    def api_scan_pages():
        return jsonify({
            "count": len(last_scanned_pages),
            "sizes": [[p.width, p.height] for p in last_scanned_pages],
        })

    @flask_app.post("/api/scan/clear")
    def api_scan_clear():
        last_scanned_pages.clear()
        return jsonify({"ok": True, "count": 0})

    @flask_app.route("/api/scan/delete/<int:idx>", methods=["POST", "DELETE"])
    @flask_app.delete("/api/scan/page/<int:idx>")
    def api_scan_delete_page(idx: int):
        if 0 <= idx < len(last_scanned_pages):
            last_scanned_pages.pop(idx)
            return jsonify({"ok": True, "count": len(last_scanned_pages)})
        return jsonify({"ok": False, "count": len(last_scanned_pages), "error": "Invalid page index"}), 404

    @flask_app.post("/api/scan/move/<int:idx>/<delta>")
    def api_scan_move_page(idx: int, delta: str):
        try:
            d = int(delta)
        except ValueError:
            d = 0
        j = idx + d
        if 0 <= idx < len(last_scanned_pages) and 0 <= j < len(last_scanned_pages):
            last_scanned_pages[idx], last_scanned_pages[j] = last_scanned_pages[j], last_scanned_pages[idx]
            return jsonify({"ok": True, "count": len(last_scanned_pages), "idx": j})
        return jsonify({"ok": False, "count": len(last_scanned_pages), "idx": idx}), 400

    @flask_app.post("/api/scan/crop/<int:idx>")
    def api_scan_crop_page(idx: int):
        if not (0 <= idx < len(last_scanned_pages)):
            return jsonify({"ok": False, "error": "Invalid page index"}), 404
        im = last_scanned_pages[idx]
        w, h = im.size
        x0 = max(0, min(w - 1, int(round(float(request.args.get("x0", "0")) * w))))
        y0 = max(0, min(h - 1, int(round(float(request.args.get("y0", "0")) * h))))
        x1 = max(x0 + 1, min(w, int(round(float(request.args.get("x1", "1")) * w))))
        y1 = max(y0 + 1, min(h, int(round(float(request.args.get("y1", "1")) * h))))
        last_scanned_pages[idx] = im.crop((x0, y0, x1, y1))
        return jsonify({"ok": True, "width": x1 - x0, "height": y1 - y0})

    @flask_app.get("/api/lan_printers")
    def api_lan_printers():
        return jsonify(list_windows_printers())

    @flask_app.post("/api/photo_lan")
    def api_photo_lan():
        if not last_scanned_pages:
            return jsonify({"ok": False, "error": "No scanned pages"}), 400
        pr = request.args.get("printer", "LBP251")
        dup = request.args.get("duplex", "long")
        copies = max(1, int(request.args.get("copies", "1")))
        try:
            res = print_images_to_windows_printer(pr, _adjusted_last_pages(), duplex=dup, copies=copies, paper="A4")
            return jsonify(res)
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500

    @flask_app.post("/api/photo_lan_scan")
    def api_photo_lan_scan():
        cli = _hub_client()
        pr = request.args.get("printer", "LBP251")
        dup = request.args.get("duplex", "long")
        copies = max(1, int(request.args.get("copies", "1")))
        dpi = int(request.args.get("dpi", "150"))
        mode = request.args.get("mode", "gray")
        try:
            st = cli.get_status()
            captured = []
            if bool(st.get("adf_supported")):
                while True:
                    raw, hdr = cli.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="adf")
                    if hdr == "ADF_EMPTY":
                        break
                    captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))
            if not captured:
                raw, hdr = cli.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="fb")
                captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))
            last_scanned_pages.clear()
            last_scanned_pages.extend(captured)
            res = print_images_to_windows_printer(pr, _adjusted_last_pages(), duplex=dup, copies=copies, paper="A4")
            return jsonify(res)
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500

    @flask_app.post("/api/photo_lan_upload")
    def api_photo_lan_upload():
        pr = request.form.get("printer") or request.args.get("printer", "LBP251")
        dup = request.form.get("duplex") or request.args.get("duplex", "long")
        copies = max(1, int(request.form.get("copies") or request.args.get("copies", "1")))
        files = request.files.getlist("file") or request.files.getlist("files")
        if not files:
            return jsonify({"ok": False, "error": "No file uploaded"}), 400
        tmp_paths = []
        pages = []
        try:
            for up in files:
                if not up.filename:
                    continue
                suffix = os.path.splitext(up.filename)[1] or ".bin"
                fd, tmp_path = tempfile.mkstemp(suffix=suffix)
                os.close(fd)
                up.save(tmp_path)
                tmp_paths.append(tmp_path)
                pages.extend(load_printable_file(tmp_path, dpi=200))
            if not pages:
                return jsonify({"ok": False, "error": "Empty document"}), 400
            res = print_images_to_windows_printer(pr, pages, duplex=dup, copies=copies, paper="A4")
            return jsonify(res)
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500
        finally:
            for tp in tmp_paths:
                try:
                    os.remove(tp)
                except OSError:
                    pass

    @flask_app.get("/api/scan/page/<int:idx>.jpg")
    def api_scan_page_idx(idx: int):
        if not (0 <= idx < len(last_scanned_pages)):
            return Response("Page not found", status=404, mimetype="text/plain")
        pages = _adjusted_last_pages()
        buf = io.BytesIO()
        pages[idx].save(buf, format="JPEG", quality=92)
        return Response(buf.getvalue(), mimetype="image/jpeg")

    @flask_app.get("/api/scan/last.jpg")
    def api_scan_last_jpg():
        if not last_scanned_pages:
            return Response("No scanned page yet", status=404, mimetype="text/plain")
        pages = _adjusted_last_pages()
        idx = int(request.args.get("page", str(len(pages) - 1)))
        idx = max(0, min(idx, len(pages) - 1))
        buf = io.BytesIO()
        pages[idx].save(buf, format="JPEG", quality=92)
        return Response(
            buf.getvalue(),
            mimetype="image/jpeg",
            headers={"Content-Disposition": f"attachment; filename=brother_scan_p{idx + 1}.jpg"},
        )

    @flask_app.get("/api/scan/last.pdf")
    def api_scan_last_pdf():
        if not last_scanned_pages:
            return Response("No scanned page yet", status=404, mimetype="text/plain")
        buf = io.BytesIO()
        pages = _adjusted_last_pages()
        pages[0].save(buf, format="PDF", resolution=150.0, save_all=True, append_images=pages[1:])
        return Response(
            buf.getvalue(),
            mimetype="application/pdf",
            headers={"Content-Disposition": f"attachment; filename=brother_scan_{len(pages)}p.pdf"},
        )

    @flask_app.post("/api/scan_sync")
    def api_scan_sync():
        if not last_scanned_pages:
            return jsonify({"ok": False, "errors": [{"provider": "scan", "error": "No scanned page yet"}]}), 400
        cfg = load_cloud_config()
        res = sync_pages_to_clouds(_adjusted_last_pages(), cfg=cfg, fmt="pdf")
        return jsonify(res), (200 if res.get("saved") else 400)

    @flask_app.post("/api/scan_to_gdrive")
    def api_scan_to_gdrive():
        cli = get_client_fn()
        dpi = int(request.args.get("dpi", "150"))
        mode = request.args.get("mode", "gray")
        try:
            st = cli.get_status()
            has_adf = bool(st.get("adf_supported"))
            captured = []
            if has_adf:
                while True:
                    raw, hdr = cli.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="adf")
                    if hdr == "ADF_EMPTY":
                        break
                    captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))
            if not captured:
                raw, hdr = cli.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="fb")
                captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))
            last_scanned_pages.clear()
            last_scanned_pages.extend(captured)
            cfg = load_cloud_config()
            if cfg.get("gdrive_root"):
                cfg["sync_gdrive"] = True
            res = sync_pages_to_clouds(_adjusted_last_pages(), cfg=cfg, fmt="pdf")
            ok = bool(res.get("saved"))
            return jsonify({"ok": ok, "pages": len(captured), **res}), (200 if ok else 400)
        except Exception as exc:
            return jsonify({"ok": False, "error": str(exc)}), 500

    return flask_app


class MobileHubServer:
    def __init__(self, get_client_fn: Callable[[], EspClient], port: int = 8088):
        self.port = port
        self.flask_app = create_mobile_flask_app(get_client_fn)
        self._server = None
        self._thread: Optional[threading.Thread] = None

    @property
    def is_running(self) -> bool:
        return self._server is not None

    def start(self) -> None:
        if self._server is not None:
            return
        self._server = make_server("0.0.0.0", self.port, self.flask_app, threaded=True)
        self._thread = threading.Thread(target=self._server.serve_forever, daemon=True)
        self._thread.start()

    def stop(self) -> None:
        if self._server is not None:
            self._server.shutdown()
            self._server = None
            self._thread = None

# -*- coding: utf-8 -*-
"""
Brother DCP-7060D Wi-Fi Print & Scan Suite (ESP32-S3 Companion App).
Friendly bilingual (Vietnamese / English) desktop GUI built with CustomTkinter.
"""

from __future__ import annotations

import json
import os
import sys
import threading
import webbrowser
from tkinter import filedialog, messagebox
from typing import Any, Dict, List, Optional

import customtkinter as ctk
from PIL import Image, ImageOps

from brother_hbp import encode_pages_to_hbp, load_printable_file
from brother_scan_decoder import adjust_brightness_contrast, auto_crop_white, decode_brother_scan_stream
from cloud_sync import load_cloud_config, save_cloud_config, save_pages_to_file, sync_pages_to_clouds
from esp_client import EspClient, SerialBridge, WindowsWifiHelper
from i18n import tr
from image_viewer import ZoomCropViewer
from lan_printer import list_windows_printers, print_images_to_windows_printer
from mobile_web import MobileHubServer, get_lan_ip, make_qr_image
from win_printer_setup import install_windows_tcpip_printer

ctk.set_appearance_mode("dark")
ctk.set_default_color_theme("blue")


STATE_COLORS = {
    "ready": ("#065f46", "#34d399"),
    "sleep": ("#1e3a5f", "#60a5fa"),
    "warming": ("#1e3a5f", "#93c5fd"),
    "cooling": ("#1e3a5f", "#93c5fd"),
    "printing": ("#1d4ed8", "#93c5fd"),
    "scanning": ("#0e7490", "#67e8f9"),
    "toner_low": ("#78350f", "#fbbf24"),
    "drum_low": ("#78350f", "#fbbf24"),
    "toner_empty": ("#7f1d1d", "#f87171"),
    "replace_toner": ("#7f1d1d", "#f87171"),
    "replace_drum": ("#7f1d1d", "#f87171"),
    "paper_empty": ("#7f1d1d", "#f87171"),
    "cover_open": ("#7f1d1d", "#f87171"),
    "paper_jam": ("#7f1d1d", "#f87171"),
    "error": ("#7f1d1d", "#f87171"),
    "disconnected": ("#334155", "#94a3b8"),
}


class BrotherSuiteApp(ctk.CTk):
    def __init__(self) -> None:
        super().__init__()
        self.lang = "vi"
        self.client = EspClient("chcprinter.local")
        self.last_status: Dict[str, Any] = {}
        self.selected_print_file: str = ""
        self.scanned_raw_pages: List[Image.Image] = []
        self.scanned_pages: List[Image.Image] = []
        self.scan_adjustments: List[tuple[int, int]] = []
        self.active_scan_idx: int = -1
        self._polling_active = True
        self._poll_in_flight = False
        self._last_state_rev = -1
        self._last_hw_scan_seq = -1
        self._local_busy = False
        self._duplex_choice_key = "duplex_off"
        self._batch_choice_key = "batch_manual"
        self._source_choice_key = "src_fb"
        self.photo_pages: List[Image.Image] = []
        self.photo_active_idx: int = -1
        self._photo_source_key = "src_adf"
        self._photo_duplex_key = "duplex_long"
        self._photo_printers: List[Dict[str, str]] = []
        self._adf_cancel = False
        self._batch_active = False
        self._batch_after_id: Optional[str] = None
        self._batch_rem = 0
        self._batch_pages_done = 0
        self.cloud_cfg = load_cloud_config()
        self.mobile_hub = MobileHubServer(lambda: self.client, port=8088)
        try:
            self.mobile_hub.start()
            self.client.hub_url = f"http://{get_lan_ip()}:8088"
        except Exception:
            pass

        self.geometry("1160x780")
        self.minsize(980, 700)
        self._build_ui()
        self._apply_i18n()
        self._refresh_com_ports()
        self._refresh_qr_cards()
        self.after(400, self._auto_discover_startup)
        self.after(3500, self._schedule_poll)
        self.after(4500, self._check_github_ota_startup)

    def _check_github_ota_startup(self) -> None:
        def worker() -> None:
            try:
                import requests
                r = requests.get(
                    "https://api.github.com/repos/chihieu49/CHC-Brother-PrintServer/releases/latest",
                    headers={"Accept": "application/vnd.github+json"},
                    timeout=5.0,
                )
                if r.status_code != 200:
                    return
                rel = r.json()
                tag = str(rel.get("tag_name") or "").lstrip("vV").strip()
                cur_t = tuple(int(x) for x in "1.2.0".split(".") if x.isdigit())
                rem_t = tuple(int(x) for x in tag.split(".") if x.isdigit())
                if not rem_t or rem_t <= cur_t:
                    return
                html_url = rel.get("html_url") or "https://github.com/chihieu49/CHC-Brother-PrintServer/releases"
                notes = (rel.get("body") or "").strip()[:300]

                def prompt() -> None:
                    msg = f"Đã có phiên bản mới v{tag} trên GitHub!\n\n{notes}\n\nMở trang tải bản cập nhật ngay?"
                    if messagebox.askyesno("CHCPrinter OTA Update", msg):
                        webbrowser.open(html_url)

                self.after(0, prompt)
            except Exception:
                pass

        threading.Thread(target=worker, daemon=True).start()

    # ------------------------------------------------------------------ UI Build
    def _build_ui(self) -> None:
        # Header Bar
        self.hdr = ctk.CTkFrame(self, corner_radius=12)
        self.hdr.pack(fill="x", padx=12, pady=(10, 6))

        hdr_left = ctk.CTkFrame(self.hdr, fg_color="transparent")
        hdr_left.pack(side="left", padx=14, pady=10)
        self.lbl_title = ctk.CTkLabel(hdr_left, text="", font=ctk.CTkFont(size=18, weight="bold"))
        self.lbl_title.pack(anchor="w")
        self.lbl_sub = ctk.CTkLabel(hdr_left, text="", font=ctk.CTkFont(size=12), text_color="#94a3b8")
        self.lbl_sub.pack(anchor="w")

        hdr_right = ctk.CTkFrame(self.hdr, fg_color="transparent")
        hdr_right.pack(side="right", padx=14, pady=10)

        self.entry_host = ctk.CTkEntry(hdr_right, width=165, placeholder_text="192.168.1.x")
        self.entry_host.insert(0, "chcprinter.local")
        self.entry_host.pack(side="left", padx=4)

        self.btn_discover = ctk.CTkButton(hdr_right, width=105, command=self._on_discover)
        self.btn_discover.pack(side="left", padx=4)

        self.btn_connect_ap = ctk.CTkButton(hdr_right, width=130, fg_color="#0284c7", hover_color="#0369a1", command=self._on_connect_printer_ap)
        self.btn_connect_ap.pack(side="left", padx=4)

        self.btn_connect = ctk.CTkButton(hdr_right, width=85, command=self._on_connect_host)
        self.btn_connect.pack(side="left", padx=4)

        self.lbl_net_pill = ctk.CTkLabel(hdr_right, text="...", corner_radius=12, padx=10, pady=4, fg_color="#334155")
        self.lbl_net_pill.pack(side="left", padx=6)

        self.btn_lang = ctk.CTkButton(hdr_right, width=90, fg_color="#334155", hover_color="#475569", command=self._toggle_lang)
        self.btn_lang.pack(side="left", padx=4)

        # Tabs
        self.tabs = ctk.CTkTabview(self, corner_radius=12)
        self.tabs.pack(fill="both", expand=True, padx=12, pady=(4, 4))

        self.tab_keys = ["tab_dashboard", "tab_print", "tab_scan", "tab_photo", "tab_mobile", "tab_wifi"]
        self.tab_frames: Dict[str, ctk.CTkFrame] = {}
        for k in self.tab_keys:
            name = tr(self.lang, k)
            self.tabs.add(name)
            self.tab_frames[k] = self.tabs.tab(name)

        self._build_dashboard_tab(self.tab_frames["tab_dashboard"])
        self._build_print_tab(self.tab_frames["tab_print"])
        self._build_scan_tab(self.tab_frames["tab_scan"])
        self._build_photo_tab(self.tab_frames["tab_photo"])
        self._build_mobile_tab(self.tab_frames["tab_mobile"])
        self._build_wifi_tab(self.tab_frames["tab_wifi"])

        # Footer Branding Bar
        self.lbl_footer = ctk.CTkLabel(
            self, text="Power by CHC LÊ HIẾU - 0916.804.167",
            font=ctk.CTkFont(size=12, weight="bold"), text_color="#38bdf8"
        )
        self.lbl_footer.pack(pady=(0, 8))

    def _build_dashboard_tab(self, parent: ctk.CTkFrame) -> None:
        # Active job sync banner (shown whenever any PC/phone is printing/scanning)
        self.frm_active_job = ctk.CTkFrame(parent, corner_radius=10, fg_color="#451a03", border_width=1, border_color="#d97706")
        self.lbl_active_job = ctk.CTkLabel(
            self.frm_active_job, text="--", font=ctk.CTkFont(size=13, weight="bold"), text_color="#fde68a"
        )
        self.lbl_active_job.pack(side="left", padx=14, pady=8)
        self.btn_abort_banner = ctk.CTkButton(
            self.frm_active_job, width=130, fg_color="#dc2626", hover_color="#b91c1c", command=self._on_abort_job
        )
        self.btn_abort_banner.pack(side="right", padx=12, pady=6)

        top_grid = ctk.CTkFrame(parent, fg_color="transparent")
        top_grid.pack(fill="x", padx=6, pady=6)
        top_grid.grid_columnconfigure((0, 1), weight=1)

        # Status Card
        st_card = ctk.CTkFrame(top_grid, corner_radius=12)
        st_card.grid(row=0, column=0, sticky="nsew", padx=(0, 6), pady=4)
        self.lbl_st_hdr = ctk.CTkLabel(st_card, text="", font=ctk.CTkFont(size=15, weight="bold"))
        self.lbl_st_hdr.pack(anchor="w", padx=14, pady=(12, 6))

        self.lbl_state_badge = ctk.CTkLabel(
            st_card, text="--", font=ctk.CTkFont(size=15, weight="bold"),
            corner_radius=10, padx=14, pady=8, fg_color="#334155"
        )
        self.lbl_state_badge.pack(fill="x", padx=14, pady=4)

        self.lbl_supply_alerts = ctk.CTkLabel(
            st_card, text="", font=ctk.CTkFont(size=12, weight="bold"),
            text_color="#fbbf24", anchor="w"
        )
        self.lbl_supply_alerts.pack(fill="x", padx=14, pady=(0, 2))

        self.lbl_lcd = ctk.CTkLabel(
            st_card, text="LCD: --", font=ctk.CTkFont(family="Consolas", size=13),
            fg_color="#0f172a", corner_radius=8, padx=10, pady=6, anchor="w"
        )
        self.lbl_lcd.pack(fill="x", padx=14, pady=6)

        # Toner meter
        t_row = ctk.CTkFrame(st_card, fg_color="transparent")
        t_row.pack(fill="x", padx=14, pady=(4, 0))
        self.lbl_toner_title = ctk.CTkLabel(t_row, text="")
        self.lbl_toner_title.pack(side="left")
        self.lbl_toner_val = ctk.CTkLabel(t_row, text="--", font=ctk.CTkFont(weight="bold"))
        self.lbl_toner_val.pack(side="right")
        self.bar_toner = ctk.CTkProgressBar(st_card, height=12)
        self.bar_toner.set(0)
        self.bar_toner.pack(fill="x", padx=14, pady=(2, 8))

        # Drum meter
        d_row = ctk.CTkFrame(st_card, fg_color="transparent")
        d_row.pack(fill="x", padx=14, pady=(2, 0))
        self.lbl_drum_title = ctk.CTkLabel(d_row, text="")
        self.lbl_drum_title.pack(side="left")
        self.lbl_drum_val = ctk.CTkLabel(d_row, text="--", font=ctk.CTkFont(weight="bold"))
        self.lbl_drum_val.pack(side="right")
        self.bar_drum = ctk.CTkProgressBar(st_card, height=12)
        self.bar_drum.set(0)
        self.bar_drum.pack(fill="x", padx=14, pady=(2, 10))

        btn_row1 = ctk.CTkFrame(st_card, fg_color="transparent")
        btn_row1.pack(fill="x", padx=14, pady=(4, 4))
        self.btn_refresh = ctk.CTkButton(btn_row1, width=125, command=self._on_refresh_status)
        self.btn_refresh.pack(side="left", padx=(0, 6))
        self.btn_test_page = ctk.CTkButton(btn_row1, width=115, fg_color="#059669", hover_color="#047857", command=lambda: self._on_test_page(False))
        self.btn_test_page.pack(side="left", padx=4)
        self.btn_test_duplex = ctk.CTkButton(btn_row1, width=125, fg_color="#0d9488", hover_color="#0f766e", command=lambda: self._on_test_page(True))
        self.btn_test_duplex.pack(side="left", padx=4)

        btn_row2 = ctk.CTkFrame(st_card, fg_color="transparent")
        btn_row2.pack(fill="x", padx=14, pady=(2, 12))
        self.btn_wake = ctk.CTkButton(btn_row2, width=120, fg_color="#334155", hover_color="#475569", command=self._on_wake)
        self.btn_wake.pack(side="left", padx=(0, 6))
        self.btn_reset_usb = ctk.CTkButton(btn_row2, width=110, fg_color="#d97706", hover_color="#b45309", command=self._on_reset_usb)
        self.btn_reset_usb.pack(side="left", padx=4)
        self.btn_abort_job = ctk.CTkButton(btn_row2, width=125, fg_color="#dc2626", hover_color="#b91c1c", command=self._on_abort_job)
        self.btn_abort_job.pack(side="left", padx=4)

        # Info Card
        info_card = ctk.CTkFrame(top_grid, corner_radius=12)
        info_card.grid(row=0, column=1, sticky="nsew", padx=(6, 0), pady=4)
        self.lbl_info_hdr = ctk.CTkLabel(info_card, text="Brother MFC-7340 / DCP-7060D", font=ctk.CTkFont(size=15, weight="bold"))
        self.lbl_info_hdr.pack(anchor="w", padx=14, pady=(12, 6))

        self.info_labels: Dict[str, tuple] = {}
        info_grid = ctk.CTkFrame(info_card, fg_color="transparent")
        info_grid.pack(fill="both", expand=True, padx=14, pady=4)
        info_grid.grid_columnconfigure(1, weight=1)
        for r, key in enumerate(["model_label", "usb_label", "scanner_label", "duplex_label", "pages_label", "wifi_label", "raw_port_label"]):
            kl = ctk.CTkLabel(info_grid, text="", text_color="#94a3b8", anchor="w")
            kl.grid(row=r, column=0, sticky="w", pady=4, padx=(0, 12))
            vl = ctk.CTkLabel(info_grid, text="--", anchor="w")
            vl.grid(row=r, column=1, sticky="w", pady=4)
            self.info_labels[key] = (kl, vl)

        self.btn_open_web = ctk.CTkButton(info_card, command=lambda: webbrowser.open(self.client.base_url))
        self.btn_open_web.pack(anchor="e", padx=14, pady=(6, 12))

        # Bottom grid: Connected PCs/Devices + Recent Jobs
        btm_grid = ctk.CTkFrame(parent, fg_color="transparent")
        btm_grid.pack(fill="both", expand=True, padx=6, pady=6)
        btm_grid.grid_columnconfigure((0, 1), weight=1)
        btm_grid.grid_rowconfigure(0, weight=1)

        clients_card = ctk.CTkFrame(btm_grid, corner_radius=12)
        clients_card.grid(row=0, column=0, sticky="nsew", padx=(0, 6))
        self.lbl_clients_hdr = ctk.CTkLabel(clients_card, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_clients_hdr.pack(anchor="w", padx=14, pady=(10, 4))
        self.txt_clients = ctk.CTkTextbox(clients_card, font=ctk.CTkFont(family="Consolas", size=12))
        self.txt_clients.pack(fill="both", expand=True, padx=14, pady=(0, 12))

        jobs_card = ctk.CTkFrame(btm_grid, corner_radius=12)
        jobs_card.grid(row=0, column=1, sticky="nsew", padx=(6, 0))
        self.lbl_jobs_hdr = ctk.CTkLabel(jobs_card, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_jobs_hdr.pack(anchor="w", padx=14, pady=(10, 4))
        self.txt_jobs = ctk.CTkTextbox(jobs_card, font=ctk.CTkFont(family="Consolas", size=12))
        self.txt_jobs.pack(fill="both", expand=True, padx=14, pady=(0, 12))

    def _build_print_tab(self, parent: ctk.CTkFrame) -> None:
        parent.grid_columnconfigure(0, weight=3)
        parent.grid_columnconfigure(1, weight=2)
        parent.grid_rowconfigure(0, weight=1)

        left = ctk.CTkFrame(parent, corner_radius=12)
        left.grid(row=0, column=0, sticky="nsew", padx=(6, 6), pady=6)

        self.lbl_pr_pick = ctk.CTkLabel(left, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_pr_pick.pack(anchor="w", padx=14, pady=(12, 6))

        file_row = ctk.CTkFrame(left, fg_color="transparent")
        file_row.pack(fill="x", padx=14, pady=4)
        self.btn_choose_file = ctk.CTkButton(file_row, width=130, command=self._on_pick_print_file)
        self.btn_choose_file.pack(side="left")
        self.lbl_chosen_file = ctk.CTkLabel(file_row, text="", text_color="#94a3b8")
        self.lbl_chosen_file.pack(side="left", padx=10)

        self.lbl_pr_preview = ctk.CTkLabel(left, text="", fg_color="#0f172a", corner_radius=10)
        self.lbl_pr_preview.pack(fill="both", expand=True, padx=14, pady=10)

        self.lbl_pr_status = ctk.CTkLabel(left, text="", text_color="#93c5fd")
        self.lbl_pr_status.pack(anchor="w", padx=14, pady=(0, 10))

        right = ctk.CTkFrame(parent, corner_radius=12)
        right.grid(row=0, column=1, sticky="nsew", padx=(0, 6), pady=6)

        self.lbl_pr_opts = ctk.CTkLabel(right, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_pr_opts.pack(anchor="w", padx=14, pady=(12, 8))

        self.lbl_paper = ctk.CTkLabel(right, text="")
        self.lbl_paper.pack(anchor="w", padx=14)
        self.opt_paper = ctk.CTkOptionMenu(right, values=["A4", "LETTER", "LEGAL", "A5"])
        self.opt_paper.set("A4")
        self.opt_paper.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_dpi = ctk.CTkLabel(right, text="")
        self.lbl_dpi.pack(anchor="w", padx=14)
        self.opt_pr_dpi = ctk.CTkOptionMenu(right, values=["300", "600", "1200"])
        self.opt_pr_dpi.set("600")
        self.opt_pr_dpi.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_copies = ctk.CTkLabel(right, text="")
        self.lbl_copies.pack(anchor="w", padx=14)
        self.entry_copies = ctk.CTkEntry(right)
        self.entry_copies.insert(0, "1")
        self.entry_copies.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_pages_rng = ctk.CTkLabel(right, text="")
        self.lbl_pages_rng.pack(anchor="w", padx=14)
        self.entry_page_range = ctk.CTkEntry(right)
        self.entry_page_range.insert(0, "all")
        self.entry_page_range.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_dither = ctk.CTkLabel(right, text="")
        self.lbl_dither.pack(anchor="w", padx=14)
        self.opt_dither = ctk.CTkOptionMenu(right, values=["Photo (Floyd-Steinberg)", "Text (Threshold)"])
        self.opt_dither.pack(fill="x", padx=14, pady=(2, 10))

        self.lbl_duplex = ctk.CTkLabel(right, text="")
        self.lbl_duplex.pack(anchor="w", padx=14)
        self.opt_duplex = ctk.CTkOptionMenu(
            right,
            values=["off", "long", "short"],
            command=self._on_duplex_selected,
        )
        self.opt_duplex.pack(fill="x", padx=14, pady=(2, 8))
        self.chk_eco = ctk.CTkCheckBox(right, text="")
        self.chk_eco.pack(anchor="w", padx=14, pady=4)

        self.btn_print_now = ctk.CTkButton(right, height=42, fg_color="#059669", hover_color="#047857", command=self._on_print_now)
        self.btn_print_now.pack(fill="x", padx=14, pady=(14, 8))

        self.btn_win_printer = ctk.CTkButton(right, fg_color="#334155", hover_color="#475569", command=self._on_install_win_printer)
        self.btn_win_printer.pack(fill="x", padx=14, pady=(6, 4))
        self.lbl_win_hint = ctk.CTkLabel(right, text="", wraplength=280, font=ctk.CTkFont(size=11), text_color="#94a3b8", justify="left")
        self.lbl_win_hint.pack(anchor="w", padx=14, pady=(0, 10))

    def _build_scan_tab(self, parent: ctk.CTkFrame) -> None:
        parent.grid_columnconfigure(0, weight=2)
        parent.grid_columnconfigure(1, weight=3)
        parent.grid_rowconfigure(0, weight=1)

        left = ctk.CTkScrollableFrame(parent, corner_radius=12, width=320)
        left.grid(row=0, column=0, sticky="nsew", padx=(6, 6), pady=6)

        self.lbl_sc_opts = ctk.CTkLabel(left, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_sc_opts.pack(anchor="w", padx=14, pady=(10, 6))

        self.lbl_sc_mode = ctk.CTkLabel(left, text="")
        self.lbl_sc_mode.pack(anchor="w", padx=14)
        self.opt_sc_mode = ctk.CTkOptionMenu(left, values=["gray", "color", "bw"])
        self.opt_sc_mode.set("gray")
        self.opt_sc_mode.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_sc_dpi = ctk.CTkLabel(left, text="")
        self.lbl_sc_dpi.pack(anchor="w", padx=14)
        self.opt_sc_dpi = ctk.CTkOptionMenu(left, values=["100", "150", "200", "300", "600"])
        self.opt_sc_dpi.set("150")
        self.opt_sc_dpi.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_sc_area = ctk.CTkLabel(left, text="")
        self.lbl_sc_area.pack(anchor="w", padx=14)
        self.opt_sc_area = ctk.CTkOptionMenu(left, values=["A4", "LETTER", "MAX"])
        self.opt_sc_area.set("A4")
        self.opt_sc_area.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_sc_source = ctk.CTkLabel(left, text="")
        self.lbl_sc_source.pack(anchor="w", padx=14)
        self.opt_sc_source = ctk.CTkOptionMenu(left, values=["Flatbed", "ADF"], command=self._on_source_changed)
        self.opt_sc_source.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_batch_mode = ctk.CTkLabel(left, text="")
        self.lbl_batch_mode.pack(anchor="w", padx=14)
        self.opt_batch_mode = ctk.CTkOptionMenu(left, values=["Manual"], command=self._on_batch_mode_changed)
        self.opt_batch_mode.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_target_pages = ctk.CTkLabel(left, text="")
        self.lbl_target_pages.pack(anchor="w", padx=14)
        self.entry_target_pages = ctk.CTkEntry(left)
        self.entry_target_pages.insert(0, "0")
        self.entry_target_pages.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_bright = ctk.CTkLabel(left, text="")
        self.lbl_bright.pack(anchor="w", padx=14)
        self.sld_bright = ctk.CTkSlider(left, from_=-50, to=50, number_of_steps=100, command=self._on_adjust_slider)
        self.sld_bright.set(0)
        self.sld_bright.pack(fill="x", padx=14, pady=(2, 6))

        self.lbl_contr = ctk.CTkLabel(left, text="")
        self.lbl_contr.pack(anchor="w", padx=14)
        self.sld_contr = ctk.CTkSlider(left, from_=-50, to=50, number_of_steps=100, command=self._on_adjust_slider)
        self.sld_contr.set(0)
        self.sld_contr.pack(fill="x", padx=14, pady=(2, 6))

        self.btn_reset_adj = ctk.CTkButton(left, height=26, fg_color="#334155", command=self._on_reset_adjust)
        self.btn_reset_adj.pack(fill="x", padx=14, pady=(0, 8))

        scan_btns = ctk.CTkFrame(left, fg_color="transparent")
        scan_btns.pack(fill="x", padx=14, pady=4)
        self.btn_scan_now = ctk.CTkButton(scan_btns, height=38, command=self._on_scan_now)
        self.btn_scan_now.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_scan_cancel = ctk.CTkButton(scan_btns, width=85, height=38, fg_color="#dc2626", hover_color="#b91c1c", command=self._on_scan_cancel, state="disabled")
        self.btn_scan_cancel.pack(side="left")

        self.btn_scan_gdrive = ctk.CTkButton(
            left,
            height=34,
            fg_color="#0ea5e9",
            hover_color="#0284c7",
            command=lambda: self._on_hw_scan_to_gdrive(self.last_status or {}),
        )
        self.btn_scan_gdrive.pack(fill="x", padx=14, pady=(0, 4))

        edit_btns = ctk.CTkFrame(left, fg_color="transparent")
        edit_btns.pack(fill="x", padx=14, pady=(6, 4))
        self.btn_rotate = ctk.CTkButton(edit_btns, width=100, fg_color="#334155", command=self._on_rotate_scan)
        self.btn_rotate.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_autocrop = ctk.CTkButton(edit_btns, width=110, fg_color="#334155", command=self._on_autocrop_scan)
        self.btn_autocrop.pack(side="left", fill="x", expand=True)

        save_btns = ctk.CTkFrame(left, fg_color="transparent")
        save_btns.pack(fill="x", padx=14, pady=4)
        self.btn_save_png = ctk.CTkButton(save_btns, fg_color="#059669", command=lambda: self._on_save_scan("png"))
        self.btn_save_png.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_save_jpg = ctk.CTkButton(save_btns, fg_color="#059669", command=lambda: self._on_save_scan("jpg"))
        self.btn_save_jpg.pack(side="left", fill="x", expand=True)

        self.btn_save_pdf = ctk.CTkButton(left, fg_color="#2563eb", command=lambda: self._on_save_scan("pdf"))
        self.btn_save_pdf.pack(fill="x", padx=14, pady=4)

        self.btn_save_merged = ctk.CTkButton(left, fg_color="#0f766e", hover_color="#0d9488", command=self._on_save_merged_dialog)
        self.btn_save_merged.pack(fill="x", padx=14, pady=4)

        self.btn_copy_print = ctk.CTkButton(left, fg_color="#7c3aed", hover_color="#6d28d9", command=self._on_photocopy_scan)
        self.btn_copy_print.pack(fill="x", padx=14, pady=4)

        self.btn_clear_pages = ctk.CTkButton(left, fg_color="#475569", command=self._on_clear_scans)
        self.btn_clear_pages.pack(fill="x", padx=14, pady=(4, 8))

        # Cloud Sync (Google Drive & OneDrive PDF)
        cloud_box = ctk.CTkFrame(left, fg_color="#0f172a", corner_radius=10)
        cloud_box.pack(fill="x", padx=12, pady=(2, 8))
        self.lbl_cloud_hdr = ctk.CTkLabel(cloud_box, text="", font=ctk.CTkFont(size=12, weight="bold"), text_color="#38bdf8")
        self.lbl_cloud_hdr.pack(anchor="w", padx=10, pady=(8, 4))

        gd_row = ctk.CTkFrame(cloud_box, fg_color="transparent")
        gd_row.pack(fill="x", padx=10, pady=2)
        self.chk_gdrive = ctk.CTkCheckBox(gd_row, text="Google Drive", width=115, command=self._on_toggle_cloud)
        if self.cloud_cfg.get("sync_gdrive"):
            self.chk_gdrive.select()
        self.chk_gdrive.pack(side="left")
        self.btn_browse_gd = ctk.CTkButton(gd_row, width=54, height=24, fg_color="#334155", command=lambda: self._on_browse_cloud("gdrive"))
        self.btn_browse_gd.pack(side="right", padx=(4, 0))
        self.btn_open_gd = ctk.CTkButton(gd_row, width=46, height=24, fg_color="#1e293b", command=lambda: self._on_open_cloud("gdrive"))
        self.btn_open_gd.pack(side="right")
        self.lbl_gd_path = ctk.CTkLabel(cloud_box, text="", font=ctk.CTkFont(size=10), text_color="#94a3b8", wraplength=275, justify="left")
        self.lbl_gd_path.pack(anchor="w", padx=12, pady=(0, 4))

        od_row = ctk.CTkFrame(cloud_box, fg_color="transparent")
        od_row.pack(fill="x", padx=10, pady=2)
        self.chk_onedrive = ctk.CTkCheckBox(od_row, text="OneDrive", width=115, command=self._on_toggle_cloud)
        if self.cloud_cfg.get("sync_onedrive"):
            self.chk_onedrive.select()
        self.chk_onedrive.pack(side="left")
        self.btn_browse_od = ctk.CTkButton(od_row, width=54, height=24, fg_color="#334155", command=lambda: self._on_browse_cloud("onedrive"))
        self.btn_browse_od.pack(side="right", padx=(4, 0))
        self.btn_open_od = ctk.CTkButton(od_row, width=46, height=24, fg_color="#1e293b", command=lambda: self._on_open_cloud("onedrive"))
        self.btn_open_od.pack(side="right")
        self.lbl_od_path = ctk.CTkLabel(cloud_box, text="", font=ctk.CTkFont(size=10), text_color="#94a3b8", wraplength=275, justify="left")
        self.lbl_od_path.pack(anchor="w", padx=12, pady=(0, 4))

        self.chk_auto_cloud = ctk.CTkCheckBox(cloud_box, text="", command=self._on_toggle_cloud)
        if self.cloud_cfg.get("auto_sync_pdf"):
            self.chk_auto_cloud.select()
        self.chk_auto_cloud.pack(anchor="w", padx=10, pady=(2, 6))

        self.btn_sync_cloud = ctk.CTkButton(cloud_box, fg_color="#0284c7", hover_color="#0369a1", command=self._on_sync_cloud)
        self.btn_sync_cloud.pack(fill="x", padx=10, pady=(0, 8))

        self.lbl_scan_status = ctk.CTkLabel(left, text="", text_color="#93c5fd", wraplength=280, justify="left")
        self.lbl_scan_status.pack(anchor="w", padx=14, pady=(0, 10))

        right = ctk.CTkFrame(parent, corner_radius=12)
        right.grid(row=0, column=1, sticky="nsew", padx=(0, 6), pady=6)

        pg_bar = ctk.CTkFrame(right, fg_color="transparent")
        pg_bar.pack(fill="x", padx=14, pady=(10, 4))
        self.lbl_pages_scanned = ctk.CTkLabel(pg_bar, text="", font=ctk.CTkFont(weight="bold"))
        self.lbl_pages_scanned.pack(side="left")

        pg_ctrl = ctk.CTkFrame(pg_bar, fg_color="transparent")
        pg_ctrl.pack(side="right")
        self.btn_move_up = ctk.CTkButton(pg_ctrl, width=48, height=28, fg_color="#334155", command=lambda: self._on_move_scan_page(-1))
        self.btn_move_up.pack(side="left", padx=2)
        self.btn_move_down = ctk.CTkButton(pg_ctrl, width=56, height=28, fg_color="#334155", command=lambda: self._on_move_scan_page(1))
        self.btn_move_down.pack(side="left", padx=2)
        self.btn_del_page = ctk.CTkButton(pg_ctrl, width=76, height=28, fg_color="#991b1b", hover_color="#dc2626", command=self._on_delete_scan_page)
        self.btn_del_page.pack(side="left", padx=(2, 6))
        self.opt_scan_page = ctk.CTkOptionMenu(pg_ctrl, values=["0 / 0"], width=105, command=self._on_select_scan_page)
        self.opt_scan_page.pack(side="left")

        self.batch_banner = ctk.CTkFrame(right, fg_color="#1e3a8a", corner_radius=8)
        self.lbl_batch_wait = ctk.CTkLabel(self.batch_banner, text="", font=ctk.CTkFont(weight="bold"), text_color="#fef08a")
        self.lbl_batch_wait.pack(side="left", padx=10, pady=6)
        self.btn_finish_batch = ctk.CTkButton(self.batch_banner, width=105, height=28, fg_color="#475569", command=self._on_finish_batch)
        self.btn_finish_batch.pack(side="right", padx=(4, 8), pady=6)
        self.btn_scan_next = ctk.CTkButton(self.batch_banner, width=115, height=28, fg_color="#16a34a", hover_color="#15803d", command=self._on_batch_scan_next)
        self.btn_scan_next.pack(side="right", padx=4, pady=6)

        self.sc_viewer = ZoomCropViewer(right, on_crop=self._on_crop_scan_region)
        self.sc_viewer.pack(fill="both", expand=True, padx=14, pady=(4, 12))

        # Include .docx in print file picker
        pass

    def _build_photo_tab(self, parent: ctk.CTkFrame) -> None:
        parent.grid_columnconfigure(0, weight=0, minsize=360)
        parent.grid_columnconfigure(1, weight=1)
        parent.grid_rowconfigure(0, weight=1)

        left = ctk.CTkScrollableFrame(parent, corner_radius=12, width=360)
        left.grid(row=0, column=0, sticky="nsew", padx=(6, 6), pady=6)

        self.lbl_ph_hdr = ctk.CTkLabel(left, text="", font=ctk.CTkFont(size=15, weight="bold"), wraplength=330, justify="left")
        self.lbl_ph_hdr.pack(anchor="w", padx=14, pady=(12, 8))

        def _ph_row(label_attr: str, widget_fn):
            f = ctk.CTkFrame(left, fg_color="transparent")
            f.pack(fill="x", padx=14, pady=3)
            lbl = ctk.CTkLabel(f, text="", width=140, anchor="w")
            lbl.pack(side="left")
            setattr(self, label_attr, lbl)
            w = widget_fn(f)
            w.pack(side="right", fill="x", expand=True)
            return w

        self.opt_ph_source = _ph_row(
            "lbl_ph_src",
            lambda p: ctk.CTkOptionMenu(p, values=["ADF", "FB"], command=self._on_photo_src_change),
        )
        self.opt_ph_mode = _ph_row("lbl_ph_mode", lambda p: ctk.CTkOptionMenu(p, values=["gray", "bw", "color"]))
        self.opt_ph_mode.set("gray")
        self.opt_ph_dpi = _ph_row("lbl_ph_dpi", lambda p: ctk.CTkOptionMenu(p, values=["150", "200", "300"]))
        self.opt_ph_dpi.set("150")

        self.btn_ph_scan_all = ctk.CTkButton(left, height=36, command=lambda: self._on_photo_scan(append_fb=False, print_after=False))
        self.btn_ph_scan_all.pack(fill="x", padx=14, pady=(10, 4))

        ph_sub = ctk.CTkFrame(left, fg_color="transparent")
        ph_sub.pack(fill="x", padx=14, pady=2)
        self.btn_ph_add_fb = ctk.CTkButton(ph_sub, height=32, fg_color="#334155", command=lambda: self._on_photo_scan(append_fb=True, print_after=False))
        self.btn_ph_add_fb.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_ph_clear = ctk.CTkButton(ph_sub, width=90, height=32, fg_color="#7f1d1d", hover_color="#991b1b", command=self._on_photo_clear)
        self.btn_ph_clear.pack(side="left")

        # LAN Printer selection box
        pr_box = ctk.CTkFrame(left, corner_radius=10, fg_color="#0f172a")
        pr_box.pack(fill="x", padx=14, pady=(12, 6))
        pr_top = ctk.CTkFrame(pr_box, fg_color="transparent")
        pr_top.pack(fill="x", padx=10, pady=(8, 4))
        self.lbl_ph_printer = ctk.CTkLabel(pr_top, text="", font=ctk.CTkFont(weight="bold"))
        self.lbl_ph_printer.pack(side="left")
        self.btn_ph_refresh_pr = ctk.CTkButton(pr_top, width=78, height=26, fg_color="#334155", command=self._refresh_lan_printers)
        self.btn_ph_refresh_pr.pack(side="right")

        self.opt_ph_printer = ctk.CTkOptionMenu(pr_box, values=["LBP251"])
        self.opt_ph_printer.pack(fill="x", padx=10, pady=(0, 8))

        self.opt_ph_duplex = _ph_row(
            "lbl_ph_duplex",
            lambda p: ctk.CTkOptionMenu(p, values=["Long", "Short", "Off"], command=self._on_photo_duplex_change),
        )
        self.ent_ph_copies = _ph_row("lbl_ph_copies", lambda p: ctk.CTkEntry(p))
        self.ent_ph_copies.insert(0, "1")

        self.btn_ph_print_lan = ctk.CTkButton(left, height=36, fg_color="#2563eb", hover_color="#1d4ed8", command=self._on_photo_print_lan)
        self.btn_ph_print_lan.pack(fill="x", padx=14, pady=(10, 4))

        self.btn_ph_one_click = ctk.CTkButton(left, height=42, fg_color="#059669", hover_color="#047857", font=ctk.CTkFont(weight="bold"), command=lambda: self._on_photo_scan(append_fb=False, print_after=True))
        self.btn_ph_one_click.pack(fill="x", padx=14, pady=(4, 8))

        self.lbl_ph_status = ctk.CTkLabel(left, text="", text_color="#93c5fd", wraplength=320, justify="left")
        self.lbl_ph_status.pack(anchor="w", padx=14, pady=(4, 10))

        # Right preview panel
        right = ctk.CTkFrame(parent, corner_radius=12)
        right.grid(row=0, column=1, sticky="nsew", padx=(0, 6), pady=6)
        nav = ctk.CTkFrame(right, fg_color="transparent")
        nav.pack(fill="x", padx=14, pady=(10, 4))
        self.lbl_ph_pages = ctk.CTkLabel(nav, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_ph_pages.pack(side="left")
        self.btn_ph_del = ctk.CTkButton(nav, width=76, height=28, fg_color="#991b1b", command=self._on_photo_del_page)
        self.btn_ph_del.pack(side="right", padx=(6, 0))
        self.btn_ph_move_down = ctk.CTkButton(nav, width=34, height=28, text="▼", fg_color="#334155", command=lambda: self._on_move_photo_page(1))
        self.btn_ph_move_down.pack(side="right", padx=2)
        self.btn_ph_move_up = ctk.CTkButton(nav, width=34, height=28, text="▲", fg_color="#334155", command=lambda: self._on_move_photo_page(-1))
        self.btn_ph_move_up.pack(side="right", padx=2)
        self.btn_ph_next = ctk.CTkButton(nav, width=34, height=28, text=">", command=lambda: self._step_photo_page(1))
        self.btn_ph_next.pack(side="right", padx=2)
        self.lbl_ph_pg_idx = ctk.CTkLabel(nav, text="0 / 0", width=55)
        self.lbl_ph_pg_idx.pack(side="right", padx=4)
        self.btn_ph_prev = ctk.CTkButton(nav, width=34, height=28, text="<", command=lambda: self._step_photo_page(-1))
        self.btn_ph_prev.pack(side="right", padx=2)

        self.ph_viewer = ZoomCropViewer(right, on_crop=self._on_crop_photo_region)
        self.ph_viewer.pack(fill="both", expand=True, padx=14, pady=(4, 12))

        self._refresh_lan_printers()

    def _on_photo_src_change(self, val: str) -> None:
        self._photo_source_key = "src_adf" if val == tr(self.lang, "src_adf") else "src_fb"

    def _on_photo_duplex_change(self, val: str) -> None:
        if val == tr(self.lang, "duplex_short"):
            self._photo_duplex_key = "duplex_short"
        elif val == tr(self.lang, "duplex_off"):
            self._photo_duplex_key = "duplex_off"
        else:
            self._photo_duplex_key = "duplex_long"

    def _refresh_lan_printers(self) -> None:
        self._photo_printers = list_windows_printers()
        labels = [f"{p['name']} ({p['port']})" if p.get("port") else p["name"] for p in self._photo_printers]
        if not labels:
            labels = ["(No Windows printers found)"]
        self.opt_ph_printer.configure(values=labels)
        best = next((lbl for lbl, p in zip(labels, self._photo_printers) if "251" in p["name"].lower()), labels[0])
        self.opt_ph_printer.set(best)

    def _selected_lan_printer_name(self) -> str:
        sel = self.opt_ph_printer.get()
        for p in self._photo_printers:
            lbl = f"{p['name']} ({p['port']})" if p.get("port") else p["name"]
            if sel == lbl or sel == p["name"]:
                return p["name"]
        return sel

    def _update_photo_preview(self) -> None:
        n = len(self.photo_pages)
        self.lbl_ph_pages.configure(text=f"{tr(self.lang, 'photo_pages_ready')}: {n}")
        if n == 0:
            self.photo_active_idx = -1
            self.lbl_ph_pg_idx.configure(text="0 / 0")
            self.lbl_ph_preview.configure(image=None, text="")
            return
        self.photo_active_idx = max(0, min(self.photo_active_idx, n - 1))
        self.lbl_ph_pg_idx.configure(text=f"{self.photo_active_idx + 1} / {n}")
        self.ph_viewer.set_image(self.photo_pages[self.photo_active_idx])

    def _on_move_photo_page(self, delta: int) -> None:
        i = self.photo_active_idx
        j = i + delta
        if not (0 <= i < len(self.photo_pages) and 0 <= j < len(self.photo_pages)):
            return
        self.photo_pages[i], self.photo_pages[j] = self.photo_pages[j], self.photo_pages[i]
        self.photo_active_idx = j
        self._update_photo_preview()

    def _on_crop_photo_region(self, box: tuple[int, int, int, int]) -> None:
        if 0 <= self.photo_active_idx < len(self.photo_pages):
            self.photo_pages[self.photo_active_idx] = self.photo_pages[self.photo_active_idx].crop(box)
            self.ph_viewer.set_image(self.photo_pages[self.photo_active_idx], reset_zoom=True)

    def _step_photo_page(self, delta: int) -> None:
        if not self.photo_pages:
            return
        self.photo_active_idx = (self.photo_active_idx + delta) % len(self.photo_pages)
        self._update_photo_preview()

    def _on_photo_del_page(self) -> None:
        if 0 <= self.photo_active_idx < len(self.photo_pages):
            self.photo_pages.pop(self.photo_active_idx)
            self._update_photo_preview()

    def _on_photo_clear(self) -> None:
        self.photo_pages.clear()
        self._update_photo_preview()
        self.lbl_ph_status.configure(text="")

    def _on_photo_scan(self, append_fb: bool = False, print_after: bool = False) -> None:
        if self._local_busy:
            return
        self._local_busy = True
        self.btn_ph_scan_all.configure(state="disabled")
        self.btn_ph_add_fb.configure(state="disabled")
        self.btn_ph_print_lan.configure(state="disabled")
        self.btn_ph_one_click.configure(state="disabled")
        self.lbl_ph_status.configure(text=tr(self.lang, "msg_scanning"))

        src = "fb" if append_fb else ("adf" if self._photo_source_key == "src_adf" else "fb")
        mode = self.opt_ph_mode.get()
        dpi = int(self.opt_ph_dpi.get())
        printer_name = self._selected_lan_printer_name()
        dup_map = {"duplex_long": "long", "duplex_short": "short", "duplex_off": "off"}
        dup_mode = dup_map.get(self._photo_duplex_key, "long")
        try:
            copies = max(1, int(self.ent_ph_copies.get().strip() or "1"))
        except ValueError:
            copies = 1

        def worker() -> None:
            try:
                captured: List[Image.Image] = []
                if src == "adf":
                    while True:
                        raw, hdr = self.client.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="adf")
                        if hdr == "ADF_EMPTY":
                            break
                        captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))
                else:
                    raw, hdr = self.client.scan_page_raw(dpi=dpi, mode=mode, paper="A4", source="fb")
                    captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode).convert("RGB"))

                if not captured:
                    def empty_msg() -> None:
                        self._local_busy = False
                        self.btn_ph_scan_all.configure(state="normal")
                        self.btn_ph_add_fb.configure(state="normal")
                        self.btn_ph_print_lan.configure(state="normal")
                        self.btn_ph_one_click.configure(state="normal")
                        self.lbl_ph_status.configure(text=tr(self.lang, "msg_adf_empty"))
                    self.after(0, empty_msg)
                    return

                if print_after:
                    pages_to_print = list(captured) if append_fb is False else (list(self.photo_pages) + captured)
                    print_res = print_images_to_windows_printer(
                        printer_name=printer_name,
                        images=pages_to_print,
                        duplex=dup_mode,
                        copies=copies,
                        paper="A4",
                    )
                else:
                    print_res = None

                def ok() -> None:
                    self._local_busy = False
                    if not append_fb:
                        self.photo_pages.clear()
                    self.photo_pages.extend(captured)
                    self.photo_active_idx = len(self.photo_pages) - 1
                    self._update_photo_preview()
                    self.btn_ph_scan_all.configure(state="normal")
                    self.btn_ph_add_fb.configure(state="normal")
                    self.btn_ph_print_lan.configure(state="normal")
                    self.btn_ph_one_click.configure(state="normal")
                    if print_res:
                        self.lbl_ph_status.configure(
                            text=f"Photo OK: {print_res['pages']}p x{print_res['copies']} ({print_res['duplex']}) -> {print_res['printer']}"
                        )
                    else:
                        self.lbl_ph_status.configure(text=f"{tr(self.lang, 'msg_scan_ok')} ({len(captured)}p)")
                self.after(0, ok)
            except Exception as exc:
                err_msg = str(exc)
                def fail(m: str = err_msg) -> None:
                    self._local_busy = False
                    self.btn_ph_scan_all.configure(state="normal")
                    self.btn_ph_add_fb.configure(state="normal")
                    self.btn_ph_print_lan.configure(state="normal")
                    self.btn_ph_one_click.configure(state="normal")
                    self.lbl_ph_status.configure(text=f"Error: {m}")
                self.after(0, fail)

        threading.Thread(target=worker, daemon=True).start()

    def _on_photo_print_lan(self) -> None:
        if self._local_busy or not self.photo_pages:
            return
        self._local_busy = True
        self.btn_ph_print_lan.configure(state="disabled")
        self.btn_ph_one_click.configure(state="disabled")
        printer_name = self._selected_lan_printer_name()
        dup_map = {"duplex_long": "long", "duplex_short": "short", "duplex_off": "off"}
        dup_mode = dup_map.get(self._photo_duplex_key, "long")
        try:
            copies = max(1, int(self.ent_ph_copies.get().strip() or "1"))
        except ValueError:
            copies = 1
        pages = list(self.photo_pages)
        self.lbl_ph_status.configure(text=f"Printing {len(pages)}p -> {printer_name}...")

        def worker() -> None:
            try:
                res = print_images_to_windows_printer(
                    printer_name=printer_name,
                    images=pages,
                    duplex=dup_mode,
                    copies=copies,
                    paper="A4",
                )
                def ok() -> None:
                    self._local_busy = False
                    self.btn_ph_print_lan.configure(state="normal")
                    self.btn_ph_one_click.configure(state="normal")
                    self.lbl_ph_status.configure(
                        text=f"Photo OK: {res['pages']}p x{res['copies']} ({res['duplex']}) -> {res['printer']}"
                    )
                self.after(0, ok)
            except Exception as exc:
                err_msg = str(exc)
                def fail(m: str = err_msg) -> None:
                    self._local_busy = False
                    self.btn_ph_print_lan.configure(state="normal")
                    self.btn_ph_one_click.configure(state="normal")
                    self.lbl_ph_status.configure(text=f"Error: {m}")
                self.after(0, fail)

        threading.Thread(target=worker, daemon=True).start()

    def _build_mobile_tab(self, parent: ctk.CTkFrame) -> None:
        parent.grid_columnconfigure((0, 1, 2), weight=1)
        parent.grid_rowconfigure(1, weight=1)

        top = ctk.CTkFrame(parent, corner_radius=12)
        top.grid(row=0, column=0, columnspan=3, sticky="ew", padx=6, pady=6)
        self.lbl_mob_title = ctk.CTkLabel(top, text="", font=ctk.CTkFont(size=15, weight="bold"))
        self.lbl_mob_title.pack(side="left", padx=14, pady=10)
        self.btn_hub_toggle = ctk.CTkButton(top, command=self._on_toggle_mobile_hub)
        self.btn_hub_toggle.pack(side="right", padx=14, pady=10)
        self.lbl_hub_status = ctk.CTkLabel(top, text="", text_color="#34d399", font=ctk.CTkFont(weight="bold"))
        self.lbl_hub_status.pack(side="right", padx=10)

        # Card 1: PC Mobile Hub QR
        c1 = ctk.CTkFrame(parent, corner_radius=12)
        c1.grid(row=1, column=0, sticky="nsew", padx=(6, 4), pady=6)
        self.lbl_mob_c1_t = ctk.CTkLabel(c1, text="", font=ctk.CTkFont(size=13, weight="bold"), wraplength=300)
        self.lbl_mob_c1_t.pack(padx=12, pady=(12, 4))
        self.lbl_mob_c1_d = ctk.CTkLabel(c1, text="", text_color="#94a3b8", wraplength=300, font=ctk.CTkFont(size=12))
        self.lbl_mob_c1_d.pack(padx=12, pady=(0, 8))
        self.lbl_qr_hub = ctk.CTkLabel(c1, text="")
        self.lbl_qr_hub.pack(pady=8)
        self.lbl_url_hub = ctk.CTkLabel(c1, text="", text_color="#38bdf8", font=ctk.CTkFont(family="Consolas", size=12))
        self.lbl_url_hub.pack(pady=4)
        self.btn_open_hub = ctk.CTkButton(c1, fg_color="#334155", command=lambda: webbrowser.open(f"http://{get_lan_ip()}:8088"))
        self.btn_open_hub.pack(pady=(4, 12))

        # Card 2: ESP32 Direct Web UI QR
        c2 = ctk.CTkFrame(parent, corner_radius=12)
        c2.grid(row=1, column=1, sticky="nsew", padx=4, pady=6)
        self.lbl_mob_c2_t = ctk.CTkLabel(c2, text="", font=ctk.CTkFont(size=13, weight="bold"), wraplength=300)
        self.lbl_mob_c2_t.pack(padx=12, pady=(12, 4))
        self.lbl_mob_c2_d = ctk.CTkLabel(c2, text="", text_color="#94a3b8", wraplength=300, font=ctk.CTkFont(size=12))
        self.lbl_mob_c2_d.pack(padx=12, pady=(0, 8))
        self.lbl_qr_esp = ctk.CTkLabel(c2, text="")
        self.lbl_qr_esp.pack(pady=8)
        self.lbl_url_esp = ctk.CTkLabel(c2, text="", text_color="#38bdf8", font=ctk.CTkFont(family="Consolas", size=12))
        self.lbl_url_esp.pack(pady=4)

        # Card 3: Wi-Fi AP Join QR
        c3 = ctk.CTkFrame(parent, corner_radius=12)
        c3.grid(row=1, column=2, sticky="nsew", padx=(4, 6), pady=6)
        self.lbl_mob_c3_t = ctk.CTkLabel(c3, text="", font=ctk.CTkFont(size=13, weight="bold"), wraplength=300)
        self.lbl_mob_c3_t.pack(padx=12, pady=(12, 4))
        self.lbl_mob_c3_d = ctk.CTkLabel(c3, text="", text_color="#94a3b8", wraplength=300, font=ctk.CTkFont(size=12))
        self.lbl_mob_c3_d.pack(padx=12, pady=(0, 8))
        self.lbl_qr_ap = ctk.CTkLabel(c3, text="")
        self.lbl_qr_ap.pack(pady=8)
        self.lbl_url_ap = ctk.CTkLabel(c3, text="", text_color="#38bdf8", font=ctk.CTkFont(family="Consolas", size=12))
        self.lbl_url_ap.pack(pady=4)

    def _build_wifi_tab(self, parent: ctk.CTkFrame) -> None:
        parent.grid_columnconfigure((0, 1), weight=1)
        parent.grid_rowconfigure(0, weight=1)

        left = ctk.CTkFrame(parent, corner_radius=12)
        left.grid(row=0, column=0, sticky="nsew", padx=(6, 6), pady=6)

        self.lbl_wf_hdr = ctk.CTkLabel(left, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_wf_hdr.pack(anchor="w", padx=14, pady=(12, 8))

        com_row = ctk.CTkFrame(left, fg_color="transparent")
        com_row.pack(fill="x", padx=14, pady=4)
        self.lbl_com = ctk.CTkLabel(com_row, text="")
        self.lbl_com.pack(side="left", padx=(0, 8))
        self.opt_com = ctk.CTkOptionMenu(com_row, values=["COM11"], width=220)
        self.opt_com.pack(side="left", fill="x", expand=True, padx=(0, 6))
        self.btn_scan_ports = ctk.CTkButton(com_row, width=90, command=self._refresh_com_ports)
        self.btn_scan_ports.pack(side="left")

        com_btns = ctk.CTkFrame(left, fg_color="transparent")
        com_btns.pack(fill="x", padx=14, pady=4)
        self.btn_com_ping = ctk.CTkButton(com_btns, fg_color="#334155", command=lambda: self._on_com_cmd("PING"))
        self.btn_com_ping.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_com_status = ctk.CTkButton(com_btns, fg_color="#334155", command=lambda: self._on_com_cmd("STATUS"))
        self.btn_com_status.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_scan_wifi = ctk.CTkButton(com_btns, command=self._on_scan_wifi)
        self.btn_scan_wifi.pack(side="left", fill="x", expand=True)

        self.opt_wifi_list = ctk.CTkOptionMenu(left, values=["--"], command=self._on_pick_ssid)
        self.opt_wifi_list.pack(fill="x", padx=14, pady=(6, 8))

        self.lbl_ssid = ctk.CTkLabel(left, text="")
        self.lbl_ssid.pack(anchor="w", padx=14)
        self.entry_ssid = ctk.CTkEntry(left)
        self.entry_ssid.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_pass = ctk.CTkLabel(left, text="")
        self.lbl_pass.pack(anchor="w", padx=14)
        self.entry_pass = ctk.CTkEntry(left, show="*")
        self.entry_pass.pack(fill="x", padx=14, pady=(2, 8))

        self.lbl_hostname = ctk.CTkLabel(left, text="")
        self.lbl_hostname.pack(anchor="w", padx=14)
        self.entry_hostname = ctk.CTkEntry(left)
        self.entry_hostname.insert(0, "chcprinter")
        self.entry_hostname.pack(fill="x", padx=14, pady=(2, 10))

        wf_actions = ctk.CTkFrame(left, fg_color="transparent")
        wf_actions.pack(fill="x", padx=14, pady=4)
        self.btn_wifi_com = ctk.CTkButton(wf_actions, fg_color="#059669", command=self._on_save_wifi_com)
        self.btn_wifi_com.pack(side="left", fill="x", expand=True, padx=(0, 4))
        self.btn_wifi_http = ctk.CTkButton(wf_actions, command=self._on_save_wifi_http)
        self.btn_wifi_http.pack(side="left", fill="x", expand=True)

        self.btn_reset_wifi = ctk.CTkButton(left, fg_color="#dc2626", hover_color="#b91c1c", command=self._on_reset_wifi)
        self.btn_reset_wifi.pack(fill="x", padx=14, pady=(8, 12))

        right = ctk.CTkFrame(parent, corner_radius=12)
        right.grid(row=0, column=1, sticky="nsew", padx=(0, 6), pady=6)
        self.lbl_serial_log = ctk.CTkLabel(right, text="", font=ctk.CTkFont(size=14, weight="bold"))
        self.lbl_serial_log.pack(anchor="w", padx=14, pady=(12, 6))
        self.txt_serial = ctk.CTkTextbox(right, font=ctk.CTkFont(family="Consolas", size=12))
        self.txt_serial.pack(fill="both", expand=True, padx=14, pady=(0, 12))

    # ------------------------------------------------------------------ I18N
    def _toggle_lang(self) -> None:
        self.lang = "en" if self.lang == "vi" else "vi"
        self._apply_i18n()
        self._render_status(self.last_status)

    def _apply_i18n(self) -> None:
        L = self.lang
        self.title(tr(L, "app_title"))
        self.lbl_title.configure(text=tr(L, "app_title"))
        self.lbl_sub.configure(text=tr(L, "subtitle"))
        self.btn_discover.configure(text=tr(L, "btn_discover"))
        self.btn_connect_ap.configure(text=tr(L, "btn_connect_ap"))
        self.btn_connect.configure(text=tr(L, "btn_connect_ip"))
        self.btn_lang.configure(text=tr(L, "lang_toggle"))

        # Rename tabs cleanly
        try:
            old_names = list(self.tabs._tab_dict.keys())
            new_names = [tr(L, k) for k in self.tab_keys]
            cur_idx = old_names.index(self.tabs.get()) if self.tabs.get() in old_names else 0
            for old_n, new_n, k in zip(old_names, new_names, self.tab_keys):
                if old_n != new_n:
                    self.tabs._segmented_button._buttons_dict[old_n].configure(text=new_n)
                    self.tabs._tab_dict[new_n] = self.tabs._tab_dict.pop(old_n)
                    self.tabs._name_list = new_names
                    self.tabs._segmented_button._buttons_dict[new_n] = self.tabs._segmented_button._buttons_dict.pop(old_n)
            self.tabs.set(new_names[cur_idx])
        except Exception:
            pass

        self.lbl_st_hdr.configure(text=tr(L, "printer_status"))
        self.lbl_toner_title.configure(text=tr(L, "toner_level"))
        self.lbl_drum_title.configure(text=tr(L, "drum_level"))
        self.btn_refresh.configure(text=tr(L, "btn_refresh"))
        self.btn_test_page.configure(text=tr(L, "btn_test_page"))
        self.btn_test_duplex.configure(text=tr(L, "btn_test_duplex"))
        self.btn_wake.configure(text=tr(L, "btn_wake"))
        self.btn_reset_usb.configure(text=tr(L, "btn_reset_usb"))
        self.btn_abort_job.configure(text=tr(L, "btn_abort_job"))
        self.btn_abort_banner.configure(text=tr(L, "btn_abort_job"))
        self.btn_open_web.configure(text=tr(L, "btn_open_web"))
        self.lbl_clients_hdr.configure(text=tr(L, "connected_clients"))
        self.lbl_jobs_hdr.configure(text=tr(L, "jobs_recent"))
        for k, (kl, _) in self.info_labels.items():
            kl.configure(text=tr(L, k))

        self.lbl_pr_pick.configure(text=tr(L, "print_pick_file"))
        self.btn_choose_file.configure(text=tr(L, "btn_choose_file"))
        if not self.selected_print_file:
            self.lbl_chosen_file.configure(text=tr(L, "no_file"))
        self.lbl_pr_opts.configure(text=tr(L, "print_options"))
        self.lbl_paper.configure(text=tr(L, "paper_size"))
        self.lbl_dpi.configure(text=tr(L, "dpi"))
        self.lbl_copies.configure(text=tr(L, "copies"))
        self.lbl_pages_rng.configure(text=tr(L, "page_range"))
        self.lbl_dither.configure(text=tr(L, "dither_mode"))
        self.lbl_duplex.configure(text=tr(L, "duplex"))
        dup_vals = [tr(L, "duplex_off"), tr(L, "duplex_long"), tr(L, "duplex_short")]
        self.opt_duplex.configure(values=dup_vals)
        self.opt_duplex.set(tr(L, self._duplex_choice_key))
        self.chk_eco.configure(text=tr(L, "economode"))
        self.btn_print_now.configure(text=tr(L, "btn_print_now"))
        self.btn_win_printer.configure(text=tr(L, "btn_setup_win_printer"))
        self.lbl_win_hint.configure(text=tr(L, "win_printer_hint"))

        self.lbl_sc_opts.configure(text=tr(L, "scan_options"))
        self.lbl_sc_mode.configure(text=tr(L, "scan_mode"))
        self.lbl_sc_dpi.configure(text=tr(L, "dpi"))
        self.lbl_sc_area.configure(text=tr(L, "scan_area"))
        self.lbl_sc_source.configure(text=tr(L, "scan_source"))
        src_vals = [tr(L, "src_fb"), tr(L, "src_adf")]
        self.opt_sc_source.configure(values=src_vals)
        self.opt_sc_source.set(tr(L, self._source_choice_key))
        self.lbl_batch_mode.configure(text=tr(L, "scan_batch_mode"))
        batch_vals = [tr(L, "batch_manual"), tr(L, "batch_auto_5"), tr(L, "batch_auto_8"), tr(L, "batch_auto_12")]
        self.opt_batch_mode.configure(values=batch_vals)
        self.opt_batch_mode.set(tr(L, self._batch_choice_key))
        self.lbl_target_pages.configure(text=tr(L, "scan_target_pages"))
        self.lbl_bright.configure(text=f"{tr(L, 'brightness')}: {int(self.sld_bright.get()):+d}" if int(self.sld_bright.get()) else f"{tr(L, 'brightness')}: 0")
        self.lbl_contr.configure(text=f"{tr(L, 'contrast')}: {int(self.sld_contr.get()):+d}" if int(self.sld_contr.get()) else f"{tr(L, 'contrast')}: 0")
        self.btn_reset_adj.configure(text=tr(L, "btn_reset_adj"))
        self.btn_scan_now.configure(text=tr(L, "btn_scan_now"))
        self.btn_scan_gdrive.configure(text=tr(L, "btn_scan_gdrive"))
        self.btn_scan_cancel.configure(text=tr(L, "btn_scan_cancel"))
        self.btn_rotate.configure(text=tr(L, "btn_rotate"))
        self.btn_autocrop.configure(text=tr(L, "btn_autocrop"))
        self.btn_save_png.configure(text=tr(L, "btn_save_png"))
        self.btn_save_jpg.configure(text=tr(L, "btn_save_jpg"))
        self.btn_save_pdf.configure(text=tr(L, "btn_save_pdf"))
        self.btn_save_merged.configure(text=tr(L, "btn_save_merged"))
        self.btn_copy_print.configure(text=tr(L, "btn_copy_print"))
        self.btn_clear_pages.configure(text=tr(L, "btn_clear_pages"))
        self.btn_move_up.configure(text=tr(L, "btn_move_up"))
        self.btn_move_down.configure(text=tr(L, "btn_move_down"))
        self.btn_del_page.configure(text=tr(L, "btn_del_page"))
        self.btn_scan_next.configure(text=tr(L, "btn_scan_next"))
        self.btn_finish_batch.configure(text=tr(L, "btn_finish_batch"))
        self.lbl_pages_scanned.configure(text=f"{tr(L, 'pages_scanned')}: {len(self.scanned_pages)}")
        self.lbl_cloud_hdr.configure(text=tr(L, "cloud_sync_hdr"))
        self.btn_browse_gd.configure(text=tr(L, "btn_browse"))
        self.btn_open_gd.configure(text=tr(L, "btn_open"))
        self.btn_browse_od.configure(text=tr(L, "btn_browse"))
        self.btn_open_od.configure(text=tr(L, "btn_open"))
        self.chk_auto_cloud.configure(text=tr(L, "chk_auto_cloud"))
        self.btn_sync_cloud.configure(text=tr(L, "btn_sync_cloud"))
        self._refresh_cloud_labels()

        self.lbl_ph_hdr.configure(text=tr(L, "photo_hdr"))
        self.lbl_ph_src.configure(text=tr(L, "photo_src"))
        self.opt_ph_source.configure(values=[tr(L, "src_adf"), tr(L, "src_fb")])
        self.opt_ph_source.set(tr(L, self._photo_source_key))
        self.lbl_ph_mode.configure(text=tr(L, "photo_mode"))
        self.lbl_ph_dpi.configure(text=tr(L, "photo_dpi"))
        self.btn_ph_scan_all.configure(text=tr(L, "btn_photo_scan_all"))
        self.btn_ph_add_fb.configure(text=tr(L, "btn_photo_add_fb"))
        self.btn_ph_clear.configure(text=tr(L, "btn_photo_clear"))
        self.lbl_ph_printer.configure(text=tr(L, "photo_printer"))
        self.btn_ph_refresh_pr.configure(text=tr(L, "photo_refresh_pr"))
        self.lbl_ph_duplex.configure(text=tr(L, "photo_duplex"))
        self.opt_ph_duplex.configure(values=[tr(L, "duplex_long"), tr(L, "duplex_short"), tr(L, "duplex_off")])
        self.opt_ph_duplex.set(tr(L, self._photo_duplex_key))
        self.lbl_ph_copies.configure(text=tr(L, "photo_copies"))
        self.btn_ph_print_lan.configure(text=tr(L, "btn_photo_print_lan"))
        self.btn_ph_one_click.configure(text=tr(L, "btn_photo_one_click"))
        self.btn_ph_del.configure(text=tr(L, "btn_del_page"))
        self.lbl_ph_pages.configure(text=f"{tr(L, 'photo_pages_ready')}: {len(self.photo_pages)}")
        self.sc_viewer.set_i18n_texts(tr(L, "btn_crop_sel"), tr(L, "btn_clear_sel"), tr(L, "crop_hint"))
        self.ph_viewer.set_i18n_texts(tr(L, "btn_crop_sel"), tr(L, "btn_clear_sel"), tr(L, "crop_hint"))

        self.lbl_wf_hdr.configure(text=tr(L, "wifi_via_com"))
        self.lbl_com.configure(text=tr(L, "com_port"))
        self.btn_scan_ports.configure(text=tr(L, "btn_scan_ports"))
        self.btn_com_ping.configure(text=tr(L, "btn_com_ping"))
        self.btn_com_status.configure(text=tr(L, "btn_com_status"))
        self.btn_scan_wifi.configure(text=tr(L, "btn_scan_wifi"))
        self.lbl_ssid.configure(text=tr(L, "wifi_ssid"))
        self.lbl_pass.configure(text=tr(L, "wifi_pass"))
        self.lbl_hostname.configure(text=tr(L, "hostname"))
        self.btn_wifi_com.configure(text=tr(L, "btn_save_wifi_com"))
        self.btn_wifi_http.configure(text=tr(L, "btn_save_wifi_http"))
        self.btn_reset_wifi.configure(text=tr(L, "btn_reset_wifi"))
        self.lbl_serial_log.configure(text=tr(L, "serial_log"))

        self.lbl_mob_title.configure(text=tr(L, "mob_title"))
        self.btn_hub_toggle.configure(text=tr(L, "btn_hub_toggle"))
        self.lbl_hub_status.configure(text=tr(L, "mob_hub_on" if self.mobile_hub.is_running else "mob_hub_off"))
        self.lbl_mob_c1_t.configure(text=tr(L, "mob_hub_title"))
        self.lbl_mob_c1_d.configure(text=tr(L, "mob_hub_desc"))
        self.btn_open_hub.configure(text=tr(L, "btn_open_hub"))
        self.lbl_mob_c2_t.configure(text=tr(L, "mob_esp_title"))
        self.lbl_mob_c2_d.configure(text=tr(L, "mob_esp_desc"))
        self.lbl_mob_c3_t.configure(text=tr(L, "mob_ap_title"))
        self.lbl_mob_c3_d.configure(text=tr(L, "mob_ap_desc"))

    # ------------------------------------------------------------------ Polling / Discovery
    def _auto_discover_startup(self) -> None:
        self._on_discover(silent=True)

    def _on_connect_host(self) -> None:
        host = self.entry_host.get().strip()
        if host:
            self.client = EspClient(host)
            self._on_refresh_status()

    def _on_connect_printer_ap(self) -> None:
        self.btn_connect_ap.configure(state="disabled")
        self.lbl_net_pill.configure(text=tr(self.lang, "ap_connecting"), fg_color="#0369a1")

        def worker() -> None:
            aps = WindowsWifiHelper.find_brother_aps()
            if not aps:
                def none_found() -> None:
                    self.btn_connect_ap.configure(state="normal")
                    self._render_offline()
                    messagebox.showwarning("Printer AP", tr(self.lang, "ap_not_found"))
                self.after(0, none_found)
                return

            ssid = aps[0]
            ok, msg = WindowsWifiHelper.connect_to_ap(ssid, password="0123456789")

            def done() -> None:
                self.btn_connect_ap.configure(state="normal")
                if ok:
                    self.entry_host.delete(0, "end")
                    self.entry_host.insert(0, "192.168.4.1")
                    self.client = EspClient("192.168.4.1")
                    self._poll_once()
                    self._refresh_qr_cards()
                    messagebox.showinfo("Printer AP", msg)
                else:
                    messagebox.showerror("Printer AP", msg)

            self.after(0, done)

        threading.Thread(target=worker, daemon=True).start()

    def _on_toggle_mobile_hub(self) -> None:
        if self.mobile_hub.is_running:
            self.mobile_hub.stop()
        else:
            self.mobile_hub.start()
        self.lbl_hub_status.configure(
            text=tr(self.lang, "mob_hub_on" if self.mobile_hub.is_running else "mob_hub_off"),
            text_color="#34d399" if self.mobile_hub.is_running else "#f87171",
        )
        self._refresh_qr_cards()

    def _refresh_qr_cards(self) -> None:
        lan_ip = get_lan_ip()
        hub_url = f"http://{lan_ip}:{self.mobile_hub.port}"
        esp_ip = (self.last_status.get("ip") or self.last_status.get("ap_ip") or self.entry_host.get().strip() or "192.168.4.1")
        esp_url = f"http://{esp_ip}"
        ap_ssid = self.last_status.get("ap_ssid") or "CHCprinter-AP-E091"
        wifi_qr = f"WIFI:T:WPA;S:{ap_ssid};P:0123456789;;"

        for lbl_img, lbl_txt, payload in (
            (self.lbl_qr_hub, self.lbl_url_hub, hub_url),
            (self.lbl_qr_esp, self.lbl_url_esp, esp_url),
            (self.lbl_qr_ap, self.lbl_url_ap, wifi_qr),
        ):
            qim = make_qr_image(payload, box_size=5)
            qim.thumbnail((210, 210), Image.Resampling.NEAREST)
            ctk_q = ctk.CTkImage(light_image=qim, dark_image=qim, size=qim.size)
            lbl_img.configure(image=ctk_q, text="")
            lbl_img._qr_ref = ctk_q
            lbl_txt.configure(text=payload if not payload.startswith("WIFI:") else f"Wi-Fi: {ap_ssid} | Pass: 0123456789")

    def _on_discover(self, silent: bool = False) -> None:
        def worker() -> None:
            found = EspClient.discover_udp(timeout=1.4)
            ip = found[0]["ip"] if found else ""
            if not ip:
                # Fallback: ask COM11 for current IP!
                port = self._selected_com_port()
                if port:
                    try:
                        _, parsed = SerialBridge.send_command(port, "STATUS", wait_json=True, timeout=2.0)
                        if parsed:
                            ip = parsed.get("ip") or parsed.get("ap_ip") or ""
                            self.after(0, lambda d=parsed: self._render_status(d))
                    except Exception:
                        pass

            def done() -> None:
                if ip:
                    self.entry_host.delete(0, "end")
                    self.entry_host.insert(0, ip)
                    self.client = EspClient(ip)
                    self._poll_once()
                elif not silent:
                    messagebox.showinfo("ESP32-S3", "Could not find ESP32-S3 via LAN UDP or COM port.")

            self.after(0, done)

        threading.Thread(target=worker, daemon=True).start()

    def _schedule_poll(self) -> None:
        if not self._polling_active:
            return
        self._poll_once()
        self.after(1500, self._schedule_poll)

    def _poll_once(self) -> None:
        if self._poll_in_flight:
            return
        self._poll_in_flight = True

        def worker() -> None:
            try:
                st = self.client.get_status(timeout=2.5)
                rev = st.get("state_rev", -1)
                jobs = None
                if rev != self._last_state_rev or self._last_state_rev == -1:
                    self._last_state_rev = rev
                    jobs = self.client.get_jobs(timeout=2.5)
                self.after(0, lambda s=st, j=jobs: self._render_status(s, j))
            except Exception:
                self.after(0, self._render_offline)
            finally:
                self._poll_in_flight = False

        threading.Thread(target=worker, daemon=True).start()

    def _render_offline(self) -> None:
        if self._local_busy:
            return
        self.lbl_net_pill.configure(text=tr(self.lang, "net_offline"), fg_color="#7f1d1d")

    def _render_status(self, st: Dict[str, Any], jobs: Optional[List[Dict[str, Any]]] = None) -> None:
        if not st:
            return
        self.last_status = st
        ip = st.get("ip") or st.get("ap_ip") or self.client.host
        if st.get("wifi_connected"):
            self.lbl_net_pill.configure(text=f"Wi-Fi: {st.get('ssid', '')} ({ip})", fg_color="#065f46")
        else:
            self.lbl_net_pill.configure(text=f"AP: {st.get('ap_ssid', '')} ({ip})", fg_color="#92400e")

        sk = st.get("state_key", "disconnected")
        bg, fg = STATE_COLORS.get(sk, ("#334155", "#f1f5f9"))
        self.lbl_state_badge.configure(text=tr(self.lang, f"st_{sk}"), fg_color=bg, text_color=fg)

        alerts: List[str] = []
        ta = st.get("toner_alert", "")
        da = st.get("drum_alert", "")
        if ta in ("replace", "missing"):
            alerts.append(tr(self.lang, "st_replace_toner"))
        elif ta == "empty":
            alerts.append(tr(self.lang, "st_toner_empty"))
        elif ta == "low":
            alerts.append(tr(self.lang, "st_toner_low"))
        if da in ("replace", "error"):
            alerts.append(tr(self.lang, "st_replace_drum"))
        elif da == "low":
            alerts.append(tr(self.lang, "st_drum_low"))
        if st.get("paper_empty"):
            alerts.append(tr(self.lang, "st_paper_empty"))
        self.lbl_supply_alerts.configure(text=" | ".join(alerts))

        lcd_txt = st.get("display") or ""
        if not st.get("usb_connected") and isinstance(st.get("usb_diag"), dict):
            ud = st["usb_diag"]
            if ud.get("prt_conn", 0) == 0 and ud.get("prt_ln", 0) == 0:
                lcd_txt = (
                    f"Chưa có tín hiệu USB (ln={ud.get('prt_ln')}) -> Kiểm tra cổng OTG / VBUS 5V / cáp OTG"
                    if self.lang == "vi"
                    else f"No USB signal (ln={ud.get('prt_ln')}) -> Check OTG port / 5V VBUS / data cable"
                )
            else:
                lcd_txt = f"USB ln={ud.get('prt_ln')} conn={ud.get('prt_conn')} (devs={ud.get('num_devices')})"
        elif st.get("usb_connected"):
            p_txt = ("📑 HẾT GIẤY" if st.get("paper_empty") else "✅ Giấy: Đủ") if self.lang == "vi" else ("📑 Paper: EMPTY" if st.get("paper_empty") else "✅ Paper: OK")
            s_txt = "🟢 Online" if st.get("selected", True) else "🔴 Offline"
            e_txt = ("⚠️ Đang có lỗi" if st.get("no_error") is False else "✅ Hoạt động tốt") if self.lang == "vi" else ("⚠️ Error" if st.get("no_error") is False else "✅ Healthy")
            sig = f"{p_txt} • {s_txt} • {e_txt}"
            lcd_txt = f"{lcd_txt} ({sig})" if lcd_txt else sig
        else:
            lcd_txt = lcd_txt or "--"
        self.lbl_lcd.configure(text=f"LCD: {lcd_txt}")

        toner = st.get("toner_remain", -1)
        if toner is not None and toner >= 0:
            self.bar_toner.set(max(0.0, min(1.0, toner / 100.0)))
            self.lbl_toner_val.configure(text=f"{toner:.0f}%")
        else:
            self.bar_toner.set(0)
            self.lbl_toner_val.configure(text="--")

        drum = st.get("drum_remain", -1)
        if drum is not None and drum >= 0:
            self.bar_drum.set(max(0.0, min(1.0, drum / 100.0)))
            self.lbl_drum_val.configure(text=f"{drum:.0f}%")
        else:
            self.bar_drum.set(0)
            self.lbl_drum_val.configure(text="--")

        self.info_labels["model_label"][1].configure(text=st.get("model") or "--")
        self.info_labels["usb_label"][1].configure(
            text=f"{st.get('vid', '')}:{st.get('pid', '')}" if st.get("usb_connected") else "--"
        )
        self.info_labels["scanner_label"][1].configure(
            text=("OK" if st.get("scanner_found") else "--")
        )
        dup_ok = bool(st.get("duplex_supported", True))
        self.info_labels["duplex_label"][1].configure(
            text=("OK (Auto 2-Sided)" if dup_ok else ("Chỉ in 1 mặt" if self.lang == "vi" else "1-Sided Only"))
        )
        pg = st.get("page_count", -1)
        self.info_labels["pages_label"][1].configure(text=str(pg) if pg >= 0 else "--")
        self.info_labels["wifi_label"][1].configure(text=f"{ip} ({st.get('hostname', 'chcprinter')}.local)")
        if not dup_ok:
            self._duplex_choice_key = "duplex_off"
            self.opt_duplex.set(tr(self.lang, "duplex_off"))
            self.btn_test_duplex.configure(state="disabled")
        elif not self._local_busy:
            self.btn_test_duplex.configure(state="normal")
        self.info_labels["raw_port_label"][1].configure(text=f"{ip}:9100")

        # Sync active job banner + cross-device lock
        aj = st.get("active_job") or {}
        if aj.get("active"):
            kb = round((aj.get("bytes", 0)) / 1024.0, 1)
            el = aj.get("elapsed_s", 0)
            src_lbl = aj.get("client_name") or aj.get("client_ip") or "?"
            ab_txt = " (Đang hủy...)" if aj.get("aborting") else ""
            self.lbl_active_job.configure(
                text=f"{tr(self.lang, 'active_job_label')}: [{aj.get('type')}] <- {src_lbl}  ({kb} KB, {el}s){ab_txt}"
            )
            if not self.frm_active_job.winfo_ismapped():
                self.frm_active_job.pack(fill="x", padx=6, pady=(6, 0), before=self.lbl_st_hdr.master.master)
        else:
            if self.frm_active_job.winfo_ismapped():
                self.frm_active_job.pack_forget()

        if not self._local_busy:
            other_state = "disabled" if aj.get("active") else "normal"
            self.btn_print_now.configure(state=other_state)
            self.btn_scan_now.configure(state=other_state)
            self.btn_scan_gdrive.configure(state=other_state)
            hw_seq = int(st.get("hw_scan_seq", 0) or 0)
            if self._last_hw_scan_seq < 0:
                self._last_hw_scan_seq = hw_seq
            elif hw_seq > self._last_hw_scan_seq and not aj.get("active"):
                self._last_hw_scan_seq = hw_seq
                self._on_hw_scan_to_gdrive(st)

        # Render connected PCs & devices
        clients = st.get("clients")
        if isinstance(clients, list):
            self.txt_clients.delete("1.0", "end")
            if not clients:
                self.txt_clients.insert("end", "--\n")
            for c in clients:
                cname = c.get("name") or c.get("ip")
                cip = c.get("ip", "")
                ckind = c.get("kind", "")
                cact = c.get("activity", "idle")
                cjobs = c.get("jobs", 0)
                cseen = c.get("last_seen_s", 0)
                self.txt_clients.insert("end", f"{cname} ({cip}) [{ckind}] | {cact} | jobs={cjobs} | {cseen}s\n")

        if jobs is not None:
            self.txt_jobs.delete("1.0", "end")
            for j in jobs[:3]:
                kb = round(j.get("bytes", 0) / 1024.0, 1)
                ok_str = "OK" if j.get("ok") else "ERR"
                self.txt_jobs.insert("end", f"[{j.get('type')}]  {j.get('src')}  |  {kb} KB  |  {ok_str}\n")
        self._refresh_qr_cards()

    def _on_refresh_status(self) -> None:
        def worker() -> None:
            try:
                self.client.refresh_status()
            except Exception:
                pass
            self.after(0, self._poll_once)

        threading.Thread(target=worker, daemon=True).start()

    def _on_test_page(self, duplex: bool = False) -> None:
        threading.Thread(target=lambda: (self.client.print_test_page(duplex=duplex), self.after(0, self._poll_once)), daemon=True).start()

    def _on_abort_job(self) -> None:
        def worker() -> None:
            try:
                self.client.abort_job()
                self.after(0, lambda: messagebox.showinfo("Brother DCP-7060D", tr(self.lang, "msg_abort_sent")))
            except Exception as exc:
                err_msg = str(exc)
                self.after(0, lambda m=err_msg: messagebox.showerror("Abort Error", m))
            self.after(0, self._poll_once)

        threading.Thread(target=worker, daemon=True).start()

    def _on_wake(self) -> None:
        threading.Thread(target=lambda: (self.client.wake_printer(), self.after(0, self._poll_once)), daemon=True).start()

    def _on_reset_usb(self) -> None:
        threading.Thread(target=lambda: (self.client.reset_printer(), self.after(0, self._poll_once)), daemon=True).start()

    def _on_duplex_selected(self, selected_label: str) -> None:
        for k in ("duplex_off", "duplex_long", "duplex_short"):
            if selected_label == tr(self.lang, k):
                self._duplex_choice_key = k
                return

    # ------------------------------------------------------------------ Print
    def _on_pick_print_file(self) -> None:
        path = filedialog.askopenfilename(
            filetypes=[
                ("Printable files", "*.pdf *.docx *.png *.jpg *.jpeg *.bmp *.tiff *.tif *.txt *.prn *.pjl"),
                ("All files", "*.*"),
            ]
        )
        if not path:
            return
        self.selected_print_file = path
        self.lbl_chosen_file.configure(text=os.path.basename(path))
        ext = os.path.splitext(path)[1].lower()
        try:
            if ext in (".png", ".jpg", ".jpeg", ".bmp", ".tiff", ".tif"):
                im = Image.open(path).convert("RGB")
                self._show_preview_image(self.lbl_pr_preview, im)
            elif ext == ".pdf":
                import pypdfium2 as pdfium  # type: ignore
                pdf = pdfium.PdfDocument(path)
                im = pdf[0].render(scale=1.5).to_pil()
                self._show_preview_image(self.lbl_pr_preview, im)
            else:
                self.lbl_pr_preview.configure(image=None, text=os.path.basename(path))
        except Exception as exc:
            self.lbl_pr_preview.configure(image=None, text=f"{os.path.basename(path)}\n({exc})")

    def _on_print_now(self) -> None:
        if not self.selected_print_file:
            messagebox.showwarning("Brother DCP-7060D", tr(self.lang, "no_file"))
            return

        self._local_busy = True
        self.btn_print_now.configure(state="disabled")
        self.lbl_pr_status.configure(text=tr(self.lang, "msg_printing"))
        path = self.selected_print_file
        paper = self.opt_paper.get()
        dpi = int(self.opt_pr_dpi.get())
        try:
            copies = max(1, int(self.entry_copies.get()))
        except ValueError:
            copies = 1
        page_range = self.entry_page_range.get().strip() or "all"
        duplex = self._duplex_choice_key in ("duplex_long", "duplex_short")
        duplex_binding = "short" if self._duplex_choice_key == "duplex_short" else "long"
        eco = bool(self.chk_eco.get())
        dither = "Floyd" in self.opt_dither.get()

        def worker() -> None:
            try:
                raw_job = load_printable_file(
                    path,
                    dpi=dpi,
                    paper=paper,
                    copies=copies,
                    economode=eco,
                    duplex=duplex,
                    duplex_binding=duplex_binding,
                    dither=dither,
                    page_range=page_range,
                )
                try:
                    self.client.send_print_http(raw_job, os.path.basename(path) + ".prn")
                except Exception:
                    self.client.send_print_raw_tcp(raw_job)

                def ok() -> None:
                    self._local_busy = False
                    self.lbl_pr_status.configure(text=f"{tr(self.lang, 'msg_print_ok')} ({len(raw_job) // 1024} KB)")
                    self.btn_print_now.configure(state="normal")
                    self._poll_once()

                self.after(0, ok)
            except Exception as exc:
                err_msg = str(exc)

                def fail(m: str = err_msg) -> None:
                    self._local_busy = False
                    self.lbl_pr_status.configure(text=f"Error: {m}")
                    self.btn_print_now.configure(state="normal")
                    messagebox.showerror("Print Error", m)

                self.after(0, fail)

        threading.Thread(target=worker, daemon=True).start()

    def _on_install_win_printer(self) -> None:
        ip = self.last_status.get("ip") or self.entry_host.get().strip()
        model_hint = self.last_status.get("model") or ""

        def worker() -> None:
            # Runs PowerShell (+ UAC prompt) - keep it off the UI thread
            ok, msg = install_windows_tcpip_printer(ip, model_hint=model_hint)

            def done() -> None:
                if ok:
                    messagebox.showinfo("Windows Printer", f"Installed successfully!\n{msg}")
                else:
                    messagebox.showwarning("Windows Printer", msg)

            self.after(0, done)

        threading.Thread(target=worker, daemon=True).start()

    # ------------------------------------------------------------------ Scan
    def _on_source_changed(self, chosen: str) -> None:
        for k in ("src_fb", "src_adf"):
            if chosen in (tr("vi", k), tr("en", k)):
                self._source_choice_key = k
                break

    def _on_batch_mode_changed(self, chosen: str) -> None:
        for k in ("batch_manual", "batch_auto_5", "batch_auto_8", "batch_auto_12"):
            if chosen in (tr("vi", k), tr("en", k)):
                self._batch_choice_key = k
                break

    def _get_batch_delay(self) -> int:
        return {"batch_auto_5": 5, "batch_auto_8": 8, "batch_auto_12": 12}.get(self._batch_choice_key, 0)

    def _get_target_pages(self) -> int:
        try:
            v = int((self.entry_target_pages.get() or "0").strip())
            return max(0, v)
        except Exception:
            return 0

    def _stop_batch_timer(self) -> None:
        self._batch_active = False
        if self._batch_after_id is not None:
            try:
                self.after_cancel(self._batch_after_id)
            except Exception:
                pass
            self._batch_after_id = None
        try:
            self.batch_banner.pack_forget()
        except Exception:
            pass

    def _start_batch_countdown(self, delay_sec: int) -> None:
        self._stop_batch_timer()
        self._batch_active = True
        self._batch_rem = delay_sec
        self.batch_banner.pack(fill="x", padx=14, pady=(2, 4), before=self.sc_viewer)
        self._batch_tick()

    def _batch_tick(self) -> None:
        if not self._batch_active:
            return
        target = self._get_target_pages()
        prog = f"({self._batch_pages_done}/{target})" if target > 0 else f"(#{len(self.scanned_pages)})"
        self.lbl_batch_wait.configure(
            text=f"{tr(self.lang, 'msg_batch_wait')} {self._batch_rem}s {prog}"
        )
        if self._batch_rem <= 0:
            self._stop_batch_timer()
            self._on_scan_now(from_batch=True)
            return
        self._batch_rem -= 1
        self._batch_after_id = self.after(1000, self._batch_tick)

    def _on_batch_scan_next(self) -> None:
        self._stop_batch_timer()
        self._on_scan_now(from_batch=True)

    def _on_finish_batch(self) -> None:
        self._stop_batch_timer()
        total = len(self.scanned_pages)
        status_line = f"{tr(self.lang, 'msg_batch_done')} {total}"
        if total > 0 and self.cloud_cfg.get("auto_sync_pdf"):
            dpi = int(self.opt_sc_dpi.get())
            res = sync_pages_to_clouds(self.scanned_pages, cfg=self.cloud_cfg, fmt="pdf", dpi=float(dpi))
            if res.get("saved"):
                provs = ", ".join(s["provider"] for s in res["saved"])
                status_line += f"\n{tr(self.lang, 'msg_cloud_synced')} {provs}"
        self.lbl_scan_status.configure(text=status_line)

    def _on_scan_now(self, from_batch: bool = False) -> None:
        self._stop_batch_timer()
        if not from_batch:
            self._batch_pages_done = 0
        self._adf_cancel = False
        self._local_busy = True
        self.btn_scan_now.configure(state="disabled")
        self.btn_scan_gdrive.configure(state="disabled")
        self.btn_scan_cancel.configure(state="normal")
        self.lbl_scan_status.configure(text=tr(self.lang, "msg_scanning"))

        mode = self.opt_sc_mode.get()
        dpi = int(self.opt_sc_dpi.get())
        paper = self.opt_sc_area.get()
        source = "adf" if self._source_choice_key == "src_adf" else "fb"
        bright = int(self.sld_bright.get())
        contr = int(self.sld_contr.get())
        target = self._get_target_pages()

        def worker() -> None:
            try:
                adf_pages = 0
                while not self._adf_cancel:
                    def on_prog(nbytes: int) -> None:
                        self.after(0, lambda kb=nbytes // 1024: self.lbl_scan_status.configure(
                            text=f"{tr(self.lang, 'msg_scanning')} ({kb} KB)"
                        ))

                    raw, info_hdr = self.client.scan_page_raw(
                        dpi=dpi, mode=mode, paper=paper, brightness=bright, contrast=contr,
                        source=source, progress_cb=on_prog,
                    )
                    if info_hdr == "ADF_EMPTY":
                        def adf_done(cnt: int = adf_pages) -> None:
                            self._local_busy = False
                            if cnt == 0:
                                status_line = tr(self.lang, "msg_adf_empty")
                            else:
                                status_line = f"{tr(self.lang, 'msg_adf_done')} {cnt}"
                                if self.cloud_cfg.get("auto_sync_pdf") and self.scanned_pages:
                                    res = sync_pages_to_clouds(self.scanned_pages, cfg=self.cloud_cfg, fmt="pdf", dpi=float(dpi))
                                    if res.get("saved"):
                                        provs = ", ".join(s["provider"] for s in res["saved"])
                                        status_line += f"\n{tr(self.lang, 'msg_cloud_synced')} {provs}"
                            self.lbl_scan_status.configure(text=status_line)
                            self.btn_scan_now.configure(state="normal")
                            self.btn_scan_cancel.configure(state="disabled")
                            self._poll_once()

                        self.after(0, adf_done)
                        return

                    img = decode_brother_scan_stream(raw, info_hdr, mode_hint=mode)
                    adf_pages += 1

                    if source == "adf":
                        def add_adf_page(pimg: Image.Image = img, sz: int = len(raw)) -> None:
                            self.scanned_raw_pages.append(pimg.copy())
                            self.scan_adjustments.append((0, 0))
                            self.scanned_pages.append(pimg)
                            self.active_scan_idx = len(self.scanned_pages) - 1
                            self.sld_bright.set(0)
                            self.sld_contr.set(0)
                            self._update_adjust_labels(0, 0)
                            self._update_scan_gallery()
                            self.lbl_scan_status.configure(
                                text=f"{tr(self.lang, 'msg_scan_ok')} ({pimg.width}x{pimg.height} px, {sz // 1024} KB)"
                            )

                        self.after(0, add_adf_page)
                        if target > 0 and adf_pages >= target:
                            def adf_target_done(cnt: int = adf_pages) -> None:
                                self._local_busy = False
                                status_line = f"{tr(self.lang, 'msg_adf_done')} {cnt}"
                                if self.cloud_cfg.get("auto_sync_pdf") and self.scanned_pages:
                                    res = sync_pages_to_clouds(self.scanned_pages, cfg=self.cloud_cfg, fmt="pdf", dpi=float(dpi))
                                    if res.get("saved"):
                                        provs = ", ".join(s["provider"] for s in res["saved"])
                                        status_line += f"\n{tr(self.lang, 'msg_cloud_synced')} {provs}"
                                self.lbl_scan_status.configure(text=status_line)
                                self.btn_scan_now.configure(state="normal")
                                self.btn_scan_cancel.configure(state="disabled")
                                self._poll_once()

                            self.after(0, adf_target_done)
                            return
                        continue

                    def ok() -> None:
                        self._local_busy = False
                        self.scanned_raw_pages.append(img.copy())
                        self.scan_adjustments.append((0, 0))
                        self.scanned_pages.append(img)
                        self.active_scan_idx = len(self.scanned_pages) - 1
                        self.sld_bright.set(0)
                        self.sld_contr.set(0)
                        self._update_adjust_labels(0, 0)
                        self._update_scan_gallery()

                        self._batch_pages_done += 1
                        delay = self._get_batch_delay()
                        more_needed = (delay > 0) and (target == 0 or self._batch_pages_done < target)

                        status_line = f"{tr(self.lang, 'msg_scan_ok')} ({img.width}x{img.height} px, {len(raw) // 1024} KB)"
                        if more_needed:
                            self.lbl_scan_status.configure(text=status_line)
                            self.btn_scan_now.configure(state="normal")
                            self.btn_scan_cancel.configure(state="disabled")
                            self._poll_once()
                            self._start_batch_countdown(delay)
                            return

                        if target > 0 and self._batch_pages_done >= target:
                            status_line += f"\n{tr(self.lang, 'msg_batch_done')} {len(self.scanned_pages)}"
                        if self.cloud_cfg.get("auto_sync_pdf"):
                            res = sync_pages_to_clouds(self.scanned_pages, cfg=self.cloud_cfg, fmt="pdf", dpi=float(dpi))
                            if res.get("saved"):
                                provs = ", ".join(s["provider"] for s in res["saved"])
                                status_line += f"\n{tr(self.lang, 'msg_cloud_synced')} {provs}"
                        self.lbl_scan_status.configure(text=status_line)
                        self.btn_scan_now.configure(state="normal")
                        self.btn_scan_cancel.configure(state="disabled")
                        self._poll_once()

                    self.after(0, ok)
                    return
            except Exception as exc:
                err_msg = str(exc)

                def fail(m: str = err_msg) -> None:
                    self._local_busy = False
                    self._stop_batch_timer()
                    self.lbl_scan_status.configure(text=f"Error: {m}")
                    self.btn_scan_now.configure(state="normal")
                    self.btn_scan_gdrive.configure(state="normal")
                    self.btn_scan_cancel.configure(state="disabled")
                    messagebox.showerror("Scan Error", m)

                self.after(0, fail)

        threading.Thread(target=worker, daemon=True).start()

    def _on_scan_cancel(self) -> None:
        self._adf_cancel = True
        self._stop_batch_timer()
        threading.Thread(target=self.client.cancel_scan, daemon=True).start()

    def _on_hw_scan_to_gdrive(self, st: Dict[str, Any]) -> None:
        """Auto-triggered when user presses Scan directly on the printer panel -> saves PDF to Google Drive."""
        if self._local_busy:
            return
        self._local_busy = True
        self.btn_scan_now.configure(state="disabled")
        self.btn_scan_gdrive.configure(state="disabled")
        self.btn_scan_cancel.configure(state="normal")
        self.lbl_scan_status.configure(text=tr(self.lang, "msg_scanning"))

        mode = self.opt_sc_mode.get()
        dpi = int(self.opt_sc_dpi.get())
        paper = self.opt_sc_area.get()
        has_adf = bool(st.get("adf_supported"))

        def worker() -> None:
            try:
                pages_captured: List[Image.Image] = []
                if has_adf:
                    while True:
                        raw, hdr = self.client.scan_page_raw(dpi=dpi, mode=mode, paper=paper, source="adf")
                        if hdr == "ADF_EMPTY":
                            break
                        pages_captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode))
                if not pages_captured:
                    raw, hdr = self.client.scan_page_raw(dpi=dpi, mode=mode, paper=paper, source="fb")
                    pages_captured.append(decode_brother_scan_stream(raw, hdr, mode_hint=mode))

                cfg = dict(self.cloud_cfg)
                if cfg.get("gdrive_root"):
                    cfg["sync_gdrive"] = True
                res = sync_pages_to_clouds(pages_captured, cfg=cfg, fmt="pdf", dpi=float(dpi))

                def ok() -> None:
                    self._local_busy = False
                    self.scanned_raw_pages.clear()
                    self.scan_adjustments.clear()
                    self.scanned_pages.clear()
                    for im in pages_captured:
                        self.scanned_raw_pages.append(im.copy())
                        self.scan_adjustments.append((0, 0))
                        self.scanned_pages.append(im)
                    self.active_scan_idx = len(self.scanned_pages) - 1
                    self._update_scan_gallery()
                    provs = ", ".join(f"{s['provider']}: {s['path']}" for s in res.get("saved", []))
                    msg = f"{tr(self.lang, 'msg_scan_ok')} ({len(pages_captured)}p)"
                    if provs:
                        msg += f"\n{tr(self.lang, 'msg_cloud_synced')} {provs}"
                    self.lbl_scan_status.configure(text=msg)
                    self.btn_scan_now.configure(state="normal")
                    self.btn_scan_gdrive.configure(state="normal")
                    self.btn_scan_cancel.configure(state="disabled")

                self.after(0, ok)
            except Exception as exc:
                err_msg = str(exc)

                def fail(m: str = err_msg) -> None:
                    self._local_busy = False
                    self.lbl_scan_status.configure(text=f"Error: {m}")
                    self.btn_scan_now.configure(state="normal")
                    self.btn_scan_gdrive.configure(state="normal")
                    self.btn_scan_cancel.configure(state="disabled")

                self.after(0, fail)

        threading.Thread(target=worker, daemon=True).start()

    def _update_scan_gallery(self) -> None:
        total = len(self.scanned_pages)
        self.lbl_pages_scanned.configure(text=f"{tr(self.lang, 'pages_scanned')}: {total}")
        if total == 0:
            self.opt_scan_page.configure(values=["0 / 0"])
            self.opt_scan_page.set("0 / 0")
            self.sc_viewer.set_image(None, reset_zoom=True)
            return
        vals = [f"{i + 1} / {total}" for i in range(total)]
        self.opt_scan_page.configure(values=vals)
        self.active_scan_idx = max(0, min(self.active_scan_idx, total - 1))
        self.opt_scan_page.set(vals[self.active_scan_idx])
        self.sc_viewer.set_image(self.scanned_pages[self.active_scan_idx])

    def _on_crop_scan_region(self, box: tuple[int, int, int, int]) -> None:
        if 0 <= self.active_scan_idx < len(self.scanned_raw_pages):
            self.scanned_raw_pages[self.active_scan_idx] = self.scanned_raw_pages[self.active_scan_idx].crop(box)
            br, ct = self.scan_adjustments[self.active_scan_idx]
            self.scanned_pages[self.active_scan_idx] = adjust_brightness_contrast(self.scanned_raw_pages[self.active_scan_idx], br, ct)
            self.sc_viewer.set_image(self.scanned_pages[self.active_scan_idx], reset_zoom=True)

    def _update_adjust_labels(self, br: int, ct: int) -> None:
        self.lbl_bright.configure(text=f"{tr(self.lang, 'brightness')}: {br:+d}" if br else f"{tr(self.lang, 'brightness')}: 0")
        self.lbl_contr.configure(text=f"{tr(self.lang, 'contrast')}: {ct:+d}" if ct else f"{tr(self.lang, 'contrast')}: 0")

    def _on_adjust_slider(self, _val: float = 0.0) -> None:
        br = int(round(self.sld_bright.get()))
        ct = int(round(self.sld_contr.get()))
        self._update_adjust_labels(br, ct)
        if 0 <= self.active_scan_idx < len(self.scanned_raw_pages):
            self.scan_adjustments[self.active_scan_idx] = (br, ct)
            adj = adjust_brightness_contrast(self.scanned_raw_pages[self.active_scan_idx], br, ct)
            self.scanned_pages[self.active_scan_idx] = adj
            self.sc_viewer.set_image(adj)

    def _on_reset_adjust(self) -> None:
        self.sld_bright.set(0)
        self.sld_contr.set(0)
        self._on_adjust_slider(0.0)

    def _on_select_scan_page(self, val: str) -> None:
        try:
            idx = int(val.split("/")[0].strip()) - 1
            if 0 <= idx < len(self.scanned_pages):
                self.active_scan_idx = idx
                br, ct = self.scan_adjustments[idx] if idx < len(self.scan_adjustments) else (0, 0)
                self.sld_bright.set(br)
                self.sld_contr.set(ct)
                self._update_adjust_labels(br, ct)
                self.sc_viewer.set_image(self.scanned_pages[idx])
        except Exception:
            pass

    def _on_rotate_scan(self) -> None:
        if 0 <= self.active_scan_idx < len(self.scanned_raw_pages):
            self.scanned_raw_pages[self.active_scan_idx] = self.scanned_raw_pages[self.active_scan_idx].rotate(-90, expand=True)
            br, ct = self.scan_adjustments[self.active_scan_idx]
            self.scanned_pages[self.active_scan_idx] = adjust_brightness_contrast(self.scanned_raw_pages[self.active_scan_idx], br, ct)
            self._update_scan_gallery()

    def _on_autocrop_scan(self) -> None:
        if 0 <= self.active_scan_idx < len(self.scanned_raw_pages):
            self.scanned_raw_pages[self.active_scan_idx] = auto_crop_white(self.scanned_raw_pages[self.active_scan_idx])
            br, ct = self.scan_adjustments[self.active_scan_idx]
            self.scanned_pages[self.active_scan_idx] = adjust_brightness_contrast(self.scanned_raw_pages[self.active_scan_idx], br, ct)
            self._update_scan_gallery()

    def _on_delete_scan_page(self) -> None:
        idx = self.active_scan_idx
        if 0 <= idx < len(self.scanned_pages):
            self.scanned_raw_pages.pop(idx)
            if idx < len(self.scan_adjustments):
                self.scan_adjustments.pop(idx)
            self.scanned_pages.pop(idx)
            if not self.scanned_pages:
                self.active_scan_idx = -1
                self.sld_bright.set(0)
                self.sld_contr.set(0)
                self._update_adjust_labels(0, 0)
            else:
                self.active_scan_idx = min(idx, len(self.scanned_pages) - 1)
                br, ct = self.scan_adjustments[self.active_scan_idx]
                self.sld_bright.set(br)
                self.sld_contr.set(ct)
                self._update_adjust_labels(br, ct)
            self._update_scan_gallery()

    def _on_move_scan_page(self, delta: int) -> None:
        idx = self.active_scan_idx
        new_idx = idx + delta
        if 0 <= idx < len(self.scanned_pages) and 0 <= new_idx < len(self.scanned_pages):
            for lst in (self.scanned_raw_pages, self.scan_adjustments, self.scanned_pages):
                lst[idx], lst[new_idx] = lst[new_idx], lst[idx]
            self.active_scan_idx = new_idx
            self._update_scan_gallery()

    def _on_save_scan(self, fmt: str) -> None:
        if not self.scanned_pages:
            return
        ext_map = {"png": [("PNG Image", "*.png")], "jpg": [("JPEG Image", "*.jpg")], "pdf": [("PDF Document", "*.pdf")]}
        path = filedialog.asksaveasfilename(defaultextension=f".{fmt}", filetypes=ext_map[fmt])
        if not path:
            return
        pages = self.scanned_pages if fmt == "pdf" else [self.scanned_pages[self.active_scan_idx]]
        save_pages_to_file(pages, path, fmt=fmt, dpi=300.0)
        self.lbl_scan_status.configure(text=f"{tr(self.lang, 'msg_saved')} {path}")

    def _on_save_merged_dialog(self) -> None:
        if not self.scanned_pages:
            return
        path = filedialog.asksaveasfilename(
            defaultextension=".tif",
            filetypes=[
                ("Multi-Page TIFF", "*.tif"),
                ("Stitched JPEG (1 tall image)", "*.jpg"),
                ("Stitched PNG (1 tall image)", "*.png"),
            ],
        )
        if not path:
            return
        ext = os.path.splitext(path)[1].lower()
        fmt = "merged_jpg" if ext in (".jpg", ".jpeg") else ("merged_png" if ext == ".png" else "tif")
        save_pages_to_file(self.scanned_pages, path, fmt=fmt, dpi=300.0)
        self.lbl_scan_status.configure(text=f"{tr(self.lang, 'msg_saved')} {path}")

    def _refresh_cloud_labels(self) -> None:
        sub = self.cloud_cfg.get("subfolder") or "Brother_DCP7060D_Scans"
        gd = self.cloud_cfg.get("gdrive_root") or ""
        od = self.cloud_cfg.get("onedrive_root") or ""
        self.lbl_gd_path.configure(text=os.path.join(gd, sub) if gd else tr(self.lang, "cloud_not_found"))
        self.lbl_od_path.configure(text=os.path.join(od, sub) if od else tr(self.lang, "cloud_not_found"))

    def _on_toggle_cloud(self) -> None:
        self.cloud_cfg["sync_gdrive"] = bool(self.chk_gdrive.get())
        self.cloud_cfg["sync_onedrive"] = bool(self.chk_onedrive.get())
        self.cloud_cfg["auto_sync_pdf"] = bool(self.chk_auto_cloud.get())
        save_cloud_config(self.cloud_cfg)

    def _on_browse_cloud(self, provider: str) -> None:
        folder = filedialog.askdirectory()
        if not folder:
            return
        key = "gdrive_root" if provider == "gdrive" else "onedrive_root"
        chk_key = "sync_gdrive" if provider == "gdrive" else "sync_onedrive"
        self.cloud_cfg[key] = folder
        self.cloud_cfg[chk_key] = True
        if provider == "gdrive":
            self.chk_gdrive.select()
        else:
            self.chk_onedrive.select()
        save_cloud_config(self.cloud_cfg)
        self._refresh_cloud_labels()

    def _on_open_cloud(self, provider: str) -> None:
        root = self.cloud_cfg.get("gdrive_root" if provider == "gdrive" else "onedrive_root") or ""
        sub = self.cloud_cfg.get("subfolder") or "Brother_DCP7060D_Scans"
        target = os.path.join(root, sub) if root else ""
        if target:
            os.makedirs(target, exist_ok=True)
            os.startfile(target)

    def _on_sync_cloud(self) -> None:
        if not self.scanned_pages:
            return
        self._on_toggle_cloud()
        res = sync_pages_to_clouds(self.scanned_pages, cfg=self.cloud_cfg, fmt="pdf", dpi=300.0)
        if res.get("saved"):
            lines = [f"{s['provider']}: {s['path']}" for s in res["saved"]]
            self.lbl_scan_status.configure(text=tr(self.lang, "msg_cloud_synced") + "\n" + "\n".join(lines))
            messagebox.showinfo("Cloud Sync", "\n".join(lines))
        else:
            msg = tr(self.lang, "msg_cloud_none")
            if res.get("errors"):
                msg += "\n" + "; ".join(f"{e['provider']}: {e['error']}" for e in res["errors"])
            messagebox.showwarning("Cloud Sync", msg)

    def _on_photocopy_scan(self) -> None:
        if not (0 <= self.active_scan_idx < len(self.scanned_pages)):
            return
        img = self.scanned_pages[self.active_scan_idx]
        self.lbl_scan_status.configure(text=tr(self.lang, "msg_printing"))

        def worker() -> None:
            try:
                job = encode_pages_to_hbp([img], job_name="Photocopy", dpi=600, paper="A4")
                self.client.send_print_raw_tcp(job)
                self.after(0, lambda: self.lbl_scan_status.configure(text=tr(self.lang, "msg_print_ok")))
            except Exception as exc:
                err_msg = str(exc)
                self.after(0, lambda m=err_msg: self.lbl_scan_status.configure(text=f"Error: {m}"))

        threading.Thread(target=worker, daemon=True).start()

    def _on_clear_scans(self) -> None:
        self._stop_batch_timer()
        self.scanned_raw_pages.clear()
        self.scan_adjustments.clear()
        self.scanned_pages.clear()
        self.active_scan_idx = -1
        self._update_scan_gallery()

    # ------------------------------------------------------------------ Wi-Fi & COM11
    def _refresh_com_ports(self) -> None:
        ports = SerialBridge.list_ports()
        vals = [f"{dev} ({desc})" for dev, desc in ports] or ["COM11"]
        self.opt_com.configure(values=vals)
        self.opt_com.set(vals[0])

    def _selected_com_port(self) -> str:
        val = self.opt_com.get()
        return val.split(" ")[0].strip() if val else "COM11"

    def _append_serial_log(self, msg: str) -> None:
        self.txt_serial.insert("end", msg.rstrip() + "\n")
        self.txt_serial.see("end")

    def _on_com_cmd(self, cmd: str) -> None:
        port = self._selected_com_port()

        def worker() -> None:
            try:
                raw, parsed = SerialBridge.send_command(port, cmd, wait_json=True, timeout=3.5)
                self.after(0, lambda r=raw: self._append_serial_log(f"[{port}] > {cmd}\n{r}"))
                if parsed and cmd == "STATUS":
                    self.after(0, lambda d=parsed: self._render_status(d))
            except Exception as exc:
                err_msg = str(exc)
                self.after(0, lambda m=err_msg: self._append_serial_log(f"[{port}] Error: {m}"))

        threading.Thread(target=worker, daemon=True).start()

    def _on_scan_wifi(self) -> None:
        port = self._selected_com_port()

        def worker() -> None:
            nets: List[Dict[str, Any]] = []
            try:
                nets = self.client.scan_wifi_http()
            except Exception:
                try:
                    raw, parsed = SerialBridge.send_command(port, "SCAN_WIFI", wait_json=True, timeout=8.0)
                    self.after(0, lambda r=raw: self._append_serial_log(f"[{port}] > SCAN_WIFI\n{r}"))
                    if parsed:
                        nets = parsed.get("wifi_list", [])
                except Exception as exc:
                    err_msg = str(exc)
                    self.after(0, lambda m=err_msg: self._append_serial_log(f"Wi-Fi scan error: {m}"))
                    return

            vals = [f"{w['ssid']} ({w.get('rssi', '')} dBm)" for w in nets if w.get("ssid")] or ["--"]

            def done() -> None:
                self.opt_wifi_list.configure(values=vals)
                self.opt_wifi_list.set(vals[0])
                if vals[0] != "--":
                    self._on_pick_ssid(vals[0])

            self.after(0, done)

        threading.Thread(target=worker, daemon=True).start()

    def _on_pick_ssid(self, val: str) -> None:
        if val == "--":
            return
        ssid = val.rsplit(" (", 1)[0]
        self.entry_ssid.delete(0, "end")
        self.entry_ssid.insert(0, ssid)

    def _on_save_wifi_com(self) -> None:
        port = self._selected_com_port()
        ssid = self.entry_ssid.get().strip()
        pw = self.entry_pass.get()
        host = self.entry_hostname.get().strip() or "chcprinter"
        if not ssid:
            return
        cmd = f"WIFI:{ssid}|{pw}|{host}"

        def worker() -> None:
            try:
                raw, parsed = SerialBridge.send_command(port, cmd, wait_json=True, timeout=18.0)
                self.after(0, lambda r=raw: self._append_serial_log(f"[{port}] > WIFI:{ssid}|***|{host}\n{r}"))
                if parsed and parsed.get("ok") and parsed.get("ip"):
                    ip = parsed["ip"]

                    def connected(target_ip: str = ip) -> None:
                        self.entry_host.delete(0, "end")
                        self.entry_host.insert(0, target_ip)
                        self.client = EspClient(target_ip)
                        self._poll_once()
                        messagebox.showinfo("Wi-Fi", f"Connected! IP: {target_ip}")

                    self.after(0, connected)
            except Exception as exc:
                err_msg = str(exc)
                self.after(0, lambda m=err_msg: self._append_serial_log(f"[{port}] Error: {m}"))

        threading.Thread(target=worker, daemon=True).start()

    def _on_save_wifi_http(self) -> None:
        ssid = self.entry_ssid.get().strip()
        pw = self.entry_pass.get()
        host = self.entry_hostname.get().strip() or "chcprinter"
        if not ssid:
            return

        def worker() -> None:
            try:
                res = self.client.connect_wifi_http(ssid, pw, host)
                self.after(0, lambda r=res: self._append_serial_log(f"[HTTP] Wi-Fi -> {json.dumps(r)}"))
                if res.get("ok") and res.get("ip"):
                    ip = res["ip"]
                    self.after(0, lambda target_ip=ip: (self.entry_host.delete(0, "end"), self.entry_host.insert(0, target_ip)))
                    self.client = EspClient(ip)
                    self.after(0, self._poll_once)
            except Exception as exc:
                err_msg = str(exc)
                self.after(0, lambda m=err_msg: self._append_serial_log(f"[HTTP] Error: {m}"))

        threading.Thread(target=worker, daemon=True).start()

    def _on_reset_wifi(self) -> None:
        port = self._selected_com_port()

        def worker() -> None:
            try:
                self.client.reset_wifi_http()
            except Exception:
                try:
                    raw, _ = SerialBridge.send_command(port, "RESET_WIFI", wait_json=True, timeout=4.0)
                    self.after(0, lambda r=raw: self._append_serial_log(r))
                except Exception as exc:
                    err_msg = str(exc)
                    self.after(0, lambda m=err_msg: self._append_serial_log(m))

        threading.Thread(target=worker, daemon=True).start()

    @staticmethod
    def _show_preview_image(label: ctk.CTkLabel, img: Image.Image) -> None:
        copy = img.copy()
        copy.thumbnail((520, 560), Image.Resampling.LANCZOS)
        ctk_img = ctk.CTkImage(light_image=copy, dark_image=copy, size=copy.size)
        label.configure(image=ctk_img, text="")
        label._ctk_img_ref = ctk_img  # keep reference


if __name__ == "__main__":
    app = BrotherSuiteApp()
    app.mainloop()

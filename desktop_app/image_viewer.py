"""Reusable Zoom & Interactive Crop image viewer widget for CustomTkinter."""

from __future__ import annotations

import tkinter as tk
from typing import Callable, Optional, Tuple

import customtkinter as ctk
from PIL import Image, ImageTk


class ZoomCropViewer(ctk.CTkFrame):
    """Scrollable image canvas with Zoom (+/-/Fit/Wheel) and drag-to-crop selection."""

    def __init__(
        self,
        master,
        on_crop: Optional[Callable[[Tuple[int, int, int, int]], None]] = None,
        **kwargs,
    ) -> None:
        super().__init__(master, fg_color="#0f172a", corner_radius=10, **kwargs)
        self._on_crop = on_crop
        self._pil_img: Optional[Image.Image] = None
        self._tk_img: Optional[ImageTk.PhotoImage] = None
        self._zoom: Optional[float] = None  # None = Fit to viewport
        self._disp_scale: float = 1.0
        self._img_offset: Tuple[int, int] = (0, 0)
        self._disp_size: Tuple[int, int] = (0, 0)

        self._drag_start: Optional[Tuple[float, float]] = None
        self._crop_rect_id: Optional[int] = None
        self._crop_box_img: Optional[Tuple[int, int, int, int]] = None

        # Top mini toolbar
        bar = ctk.CTkFrame(self, fg_color="#1e293b", corner_radius=8)
        bar.pack(fill="x", padx=8, pady=(8, 4))

        self.btn_zoom_out = ctk.CTkButton(bar, text="-", width=32, height=26, fg_color="#334155", command=self.zoom_out)
        self.btn_zoom_out.pack(side="left", padx=(6, 2), pady=4)

        self.lbl_zoom = ctk.CTkLabel(bar, text="Fit", width=52, font=ctk.CTkFont(size=12, weight="bold"))
        self.lbl_zoom.pack(side="left", padx=2)

        self.btn_zoom_in = ctk.CTkButton(bar, text="+", width=32, height=26, fg_color="#334155", command=self.zoom_in)
        self.btn_zoom_in.pack(side="left", padx=2)

        self.btn_zoom_fit = ctk.CTkButton(bar, text="Fit", width=44, height=26, fg_color="#334155", command=self.zoom_fit)
        self.btn_zoom_fit.pack(side="left", padx=(2, 8))

        self.btn_clear_sel = ctk.CTkButton(bar, text="Bỏ chọn", width=68, height=26, fg_color="#475569", command=self.clear_selection, state="disabled")
        self.btn_clear_sel.pack(side="right", padx=(2, 6), pady=4)

        self.btn_apply_crop = ctk.CTkButton(bar, text="Cắt vùng chọn", width=110, height=26, fg_color="#0284c7", hover_color="#0369a1", command=self.apply_crop, state="disabled")
        self.btn_apply_crop.pack(side="right", padx=2, pady=4)

        self.lbl_hint = ctk.CTkLabel(bar, text="Kéo chuột để chọn vùng cắt", text_color="#94a3b8", font=ctk.CTkFont(size=11))
        self.lbl_hint.pack(side="right", padx=8)

        # Scrollable canvas area
        wrap = ctk.CTkFrame(self, fg_color="#0f172a")
        wrap.pack(fill="both", expand=True, padx=8, pady=(0, 8))
        wrap.grid_rowconfigure(0, weight=1)
        wrap.grid_columnconfigure(0, weight=1)

        self.canvas = tk.Canvas(wrap, bg="#0f172a", highlightthickness=0, cursor="crosshair")
        self.vbar = tk.Scrollbar(wrap, orient="vertical", command=self.canvas.yview)
        self.hbar = tk.Scrollbar(wrap, orient="horizontal", command=self.canvas.xview)
        self.canvas.configure(yscrollcommand=self.vbar.set, xscrollcommand=self.hbar.set)

        self.canvas.grid(row=0, column=0, sticky="nsew")
        self.vbar.grid(row=0, column=1, sticky="ns")
        self.hbar.grid(row=1, column=0, sticky="ew")

        self.canvas.bind("<Configure>", lambda _e: self._redraw() if self._zoom is None else None)
        self.canvas.bind("<ButtonPress-1>", self._on_mouse_down)
        self.canvas.bind("<B1-Motion>", self._on_mouse_drag)
        self.canvas.bind("<ButtonRelease-1>", self._on_mouse_up)
        self.canvas.bind("<ButtonPress-3>", lambda _e: self.clear_selection())
        self.canvas.bind("<MouseWheel>", self._on_mouse_wheel)

    def set_i18n_texts(self, crop_text: str, clear_text: str, hint_text: str) -> None:
        self.btn_apply_crop.configure(text=crop_text)
        self.btn_clear_sel.configure(text=clear_text)
        self.lbl_hint.configure(text=hint_text)

    def set_image(self, img: Optional[Image.Image], reset_zoom: bool = False) -> None:
        self._pil_img = img
        if reset_zoom:
            self._zoom = None
        self.clear_selection()
        self._redraw()

    def zoom_in(self) -> None:
        base = self._zoom if self._zoom is not None else self._disp_scale
        self._zoom = min(4.0, round(base * 1.25, 3))
        self._redraw()

    def zoom_out(self) -> None:
        base = self._zoom if self._zoom is not None else self._disp_scale
        self._zoom = max(0.1, round(base / 1.25, 3))
        self._redraw()

    def zoom_fit(self) -> None:
        self._zoom = None
        self._redraw()

    def _on_mouse_wheel(self, event) -> None:
        if not self._pil_img:
            return
        # Ctrl+Wheel zooms; plain Wheel scrolls vertically
        if event.state & 0x0004:
            if event.delta > 0:
                self.zoom_in()
            else:
                self.zoom_out()
        else:
            self.canvas.yview_scroll(int(-1 * (event.delta / 120)), "units")

    def _redraw(self) -> None:
        self.canvas.delete("all")
        self._crop_rect_id = None
        if self._pil_img is None:
            self._tk_img = None
            self.lbl_zoom.configure(text="Fit")
            self.canvas.configure(scrollregion=(0, 0, 1, 1))
            return

        cw = max(120, self.canvas.winfo_width())
        ch = max(120, self.canvas.winfo_height())
        iw, ih = self._pil_img.size
        if iw <= 0 or ih <= 0:
            return

        if self._zoom is None:
            scale = min((cw - 12) / float(iw), (ch - 12) / float(ih))
            scale = max(0.05, min(scale, 3.0))
            self.lbl_zoom.configure(text="Fit")
        else:
            scale = self._zoom
            self.lbl_zoom.configure(text=f"{int(round(scale * 100))}%")

        self._disp_scale = scale
        dw = max(1, int(round(iw * scale)))
        dh = max(1, int(round(ih * scale)))
        self._disp_size = (dw, dh)

        ox = max(0, (cw - dw) // 2)
        oy = max(0, (ch - dh) // 2)
        self._img_offset = (ox, oy)

        resized = self._pil_img.resize((dw, dh), Image.Resampling.BILINEAR)
        self._tk_img = ImageTk.PhotoImage(resized)
        self.canvas.create_image(ox, oy, anchor="nw", image=self._tk_img)
        self.canvas.configure(scrollregion=(0, 0, max(cw, ox + dw), max(ch, oy + dh)))

        if self._crop_box_img is not None:
            x0, y0, x1, y1 = self._crop_box_img
            self._crop_rect_id = self.canvas.create_rectangle(
                ox + x0 * scale, oy + y0 * scale,
                ox + x1 * scale, oy + y1 * scale,
                outline="#38bdf8", width=2, dash=(6, 4),
            )

    def _canvas_to_img(self, cx: float, cy: float) -> Tuple[int, int]:
        if self._pil_img is None:
            return (0, 0)
        ox, oy = self._img_offset
        iw, ih = self._pil_img.size
        ix = int(round((cx - ox) / max(1e-6, self._disp_scale)))
        iy = int(round((cy - oy) / max(1e-6, self._disp_scale)))
        return (max(0, min(iw, ix)), max(0, min(ih, iy)))

    def _on_mouse_down(self, event) -> None:
        if self._pil_img is None:
            return
        cx = self.canvas.canvasx(event.x)
        cy = self.canvas.canvasy(event.y)
        self._drag_start = (cx, cy)
        if self._crop_rect_id is not None:
            self.canvas.delete(self._crop_rect_id)
            self._crop_rect_id = None
        self._crop_box_img = None
        self.btn_apply_crop.configure(state="disabled")
        self.btn_clear_sel.configure(state="disabled")

    def _on_mouse_drag(self, event) -> None:
        if self._pil_img is None or self._drag_start is None:
            return
        cx = self.canvas.canvasx(event.x)
        cy = self.canvas.canvasy(event.y)
        sx, sy = self._drag_start
        if self._crop_rect_id is not None:
            self.canvas.delete(self._crop_rect_id)
        self._crop_rect_id = self.canvas.create_rectangle(
            sx, sy, cx, cy, outline="#38bdf8", width=2, dash=(6, 4)
        )

    def _on_mouse_up(self, event) -> None:
        if self._pil_img is None or self._drag_start is None:
            return
        cx = self.canvas.canvasx(event.x)
        cy = self.canvas.canvasy(event.y)
        sx, sy = self._drag_start
        self._drag_start = None
        x0, y0 = self._canvas_to_img(min(sx, cx), min(sy, cy))
        x1, y1 = self._canvas_to_img(max(sx, cx), max(sy, cy))
        if (x1 - x0) >= 16 and (y1 - y0) >= 16:
            self._crop_box_img = (x0, y0, x1, y1)
            self.btn_apply_crop.configure(state="normal")
            self.btn_clear_sel.configure(state="normal")
        else:
            self.clear_selection()

    def clear_selection(self) -> None:
        self._crop_box_img = None
        self._drag_start = None
        if self._crop_rect_id is not None:
            self.canvas.delete(self._crop_rect_id)
            self._crop_rect_id = None
        self.btn_apply_crop.configure(state="disabled")
        self.btn_clear_sel.configure(state="disabled")

    def apply_crop(self) -> None:
        if self._pil_img is None or self._crop_box_img is None:
            return
        box = self._crop_box_img
        self.clear_selection()
        if self._on_crop is not None:
            self._on_crop(box)

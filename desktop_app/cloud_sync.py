# -*- coding: utf-8 -*-
"""
Cloud Drive Sync Helper (Google Drive & Microsoft OneDrive) for Brother DCP-7060D Suite.
Detects Google Drive for Desktop and OneDrive local sync folders automatically on Windows,
supports custom folders, and exports scanned pages cleanly as multi-page PDF / PNG / JPG.
Power by CHC LÊ HIẾU - 0916.804.167
"""

from __future__ import annotations

import datetime
import json
import os
import string
from typing import Any, Dict, List, Optional

from PIL import Image


DEFAULT_SUBFOLDER = "Brother_DCP7060D_Scans"
CONFIG_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cloud_sync_config.json")


def detect_onedrive_root() -> Optional[str]:
    """Return the active OneDrive local sync root path if present."""
    candidates: List[str] = []
    for env in ("OneDrive", "OneDriveConsumer", "OneDriveCommercial"):
        val = os.environ.get(env)
        if val:
            candidates.append(val)
    candidates.append(os.path.join(os.path.expanduser("~"), "OneDrive"))
    for p in candidates:
        if p and os.path.isdir(p):
            return os.path.normpath(p)
    return None


def detect_gdrive_root() -> Optional[str]:
    """Return the active Google Drive for Desktop sync root path if present."""
    candidates: List[str] = [
        r"G:\My Drive",
        r"G:\Drive của tôi",
        os.path.join(os.path.expanduser("~"), "Google Drive"),
        os.path.join(os.path.expanduser("~"), "My Drive"),
    ]
    for drive in string.ascii_uppercase:
        if drive in ("A", "B", "C"):
            continue
        for sub in ("My Drive", "Drive của tôi"):
            candidates.append(f"{drive}:\\{sub}")

    seen = set()
    for p in candidates:
        np = os.path.normpath(p)
        if np in seen:
            continue
        seen.add(np)
        if os.path.isdir(np):
            return np
    return None


def default_cloud_config() -> Dict[str, Any]:
    gd = detect_gdrive_root() or ""
    od = detect_onedrive_root() or ""
    return {
        "gdrive_root": gd,
        "onedrive_root": od,
        "subfolder": DEFAULT_SUBFOLDER,
        "sync_gdrive": bool(gd),
        "sync_onedrive": bool(od),
        "auto_sync_pdf": False,
    }


def load_cloud_config(config_path: str = CONFIG_PATH) -> Dict[str, Any]:
    cfg = default_cloud_config()
    if os.path.isfile(config_path):
        try:
            with open(config_path, "r", encoding="utf-8") as f:
                saved = json.load(f)
            if isinstance(saved, dict):
                for k in cfg:
                    if k in saved and saved[k] is not None:
                        if k in ("gdrive_root", "onedrive_root") and not saved[k]:
                            continue
                        cfg[k] = saved[k]
        except Exception:
            pass
    return cfg


def save_cloud_config(cfg: Dict[str, Any], config_path: str = CONFIG_PATH) -> None:
    try:
        with open(config_path, "w", encoding="utf-8") as f:
            json.dump(cfg, f, indent=2, ensure_ascii=False)
    except Exception:
        pass


def stitch_pages_vertically(pages: List[Image.Image], gap: int = 16) -> Image.Image:
    """Combine multiple PIL images vertically into a single continuous image."""
    rgb_pages = [p.convert("RGB") for p in pages]
    if len(rgb_pages) == 1:
        return rgb_pages[0]
    max_w = max(p.width for p in rgb_pages)
    total_h = sum(p.height for p in rgb_pages) + gap * (len(rgb_pages) - 1)
    canvas = Image.new("RGB", (max_w, total_h), (255, 255, 255))
    y = 0
    for p in rgb_pages:
        x = (max_w - p.width) // 2
        canvas.paste(p, (x, y))
        y += p.height + gap
    return canvas


def save_pages_to_file(pages: List[Image.Image], path: str, fmt: str = "pdf", dpi: float = 300.0) -> str:
    """Save one or more PIL images as 1 file (multi-page PDF/TIFF, stitched JPG/PNG, or single-page JPG/PNG)."""
    if not pages:
        raise ValueError("No scanned pages to save")
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    f = fmt.lower().strip(".")
    if f == "pdf":
        rgb_pages = [p.convert("RGB") for p in pages]
        rgb_pages[0].save(
            path,
            "PDF",
            resolution=float(dpi),
            save_all=True,
            append_images=rgb_pages[1:],
        )
    elif f in ("tif", "tiff"):
        rgb_pages = [p.convert("RGB") for p in pages]
        rgb_pages[0].save(
            path,
            "TIFF",
            dpi=(float(dpi), float(dpi)),
            compression="tiff_deflate",
            save_all=True,
            append_images=rgb_pages[1:],
        )
    elif f in ("merged_jpg", "merged_jpeg"):
        stitch_pages_vertically(pages).save(path, "JPEG", quality=92)
    elif f == "merged_png":
        stitch_pages_vertically(pages).save(path, "PNG")
    elif f in ("jpg", "jpeg"):
        pages[0].convert("RGB").save(path, "JPEG", quality=92)
    elif f == "png":
        pages[0].save(path, "PNG")
    else:
        raise ValueError(f"Unsupported output format: {fmt}")
    return path


def sync_pages_to_clouds(
    pages: List[Image.Image],
    cfg: Optional[Dict[str, Any]] = None,
    fmt: str = "pdf",
    prefix: str = "Scan_Brother7060D",
    dpi: float = 300.0,
) -> Dict[str, Any]:
    """
    Save scanned pages to enabled Google Drive & OneDrive targets.
    Returns {"ok": bool, "saved": [{"provider": ..., "path": ...}], "errors": [{"provider": ..., "error": ...}]}.
    """
    if not pages:
        return {"ok": False, "saved": [], "errors": [{"provider": "local", "error": "No pages"}]}

    active_cfg = cfg if cfg is not None else load_cloud_config()
    sub = (active_cfg.get("subfolder") or DEFAULT_SUBFOLDER).strip().strip("\\/") or DEFAULT_SUBFOLDER
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    norm_fmt = fmt.lower().strip(".")
    ext_map = {
        "jpeg": "jpg",
        "merged_jpg": "jpg",
        "merged_jpeg": "jpg",
        "merged_png": "png",
        "tiff": "tif",
    }
    ext = ext_map.get(norm_fmt, norm_fmt)
    filename = f"{prefix}_{ts}.{ext}"

    targets = []
    if active_cfg.get("sync_gdrive") and active_cfg.get("gdrive_root"):
        targets.append(("Google Drive", active_cfg["gdrive_root"]))
    if active_cfg.get("sync_onedrive") and active_cfg.get("onedrive_root"):
        targets.append(("OneDrive", active_cfg["onedrive_root"]))

    saved = []
    errors = []
    for provider, root in targets:
        try:
            dest_dir = os.path.join(root, sub)
            dest_path = os.path.join(dest_dir, filename)
            save_pages_to_file(pages, dest_path, fmt=norm_fmt, dpi=dpi)
            saved.append({"provider": provider, "path": dest_path})
        except Exception as exc:
            errors.append({"provider": provider, "error": str(exc)})

    return {
        "ok": len(saved) > 0 and len(errors) == 0,
        "saved": saved,
        "errors": errors,
    }

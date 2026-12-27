"""Windows GDI / Spooler helper for duplex printing scanned pages to LAN printers (e.g. Canon LBP 251)."""

from __future__ import annotations

from typing import Any, Dict, List
from PIL import Image


def list_windows_printers() -> List[Dict[str, str]]:
    """Return installed Windows printers, prioritizing LAN / Canon LBP251 printers."""
    try:
        import win32print
    except Exception:
        return []

    flags = win32print.PRINTER_ENUM_LOCAL | win32print.PRINTER_ENUM_CONNECTIONS
    raw = win32print.EnumPrinters(flags, None, 2)
    items: List[Dict[str, str]] = []
    for info in raw:
        name = str(info.get("pPrinterName") or "")
        port = str(info.get("pPortName") or "")
        driver = str(info.get("pDriverName") or "")
        if not name:
            continue
        items.append({"name": name, "port": port, "driver": driver})

    def _sort_key(it: Dict[str, str]) -> tuple:
        nl = it["name"].lower()
        pl = it["port"].lower()
        is_251 = 0 if "251" in nl else 1
        is_lan = 0 if ("." in pl or "_" in pl or "ip_" in pl or "wsd" in pl) else 1
        is_virtual = 1 if any(v in nl for v in ("onenote", "pdf", "xps", "fax")) else 0
        return (is_251, is_virtual, is_lan, nl)

    items.sort(key=_sort_key)
    return items


def print_images_to_windows_printer(
    printer_name: str,
    images: List[Image.Image],
    duplex: str = "long",
    copies: int = 1,
    paper: str = "A4",
    doc_name: str = "CHC_Photocopy",
) -> Dict[str, Any]:
    """Print a list of PIL images to a Windows printer with hardware duplex support."""
    if not printer_name:
        raise ValueError("Printer name is required")
    if not images:
        raise ValueError("No pages to print")

    import win32print
    import win32gui
    import win32ui
    import win32con
    from PIL import ImageWin

    dup_map = {
        "off": win32con.DMDUP_SIMPLEX,
        "long": win32con.DMDUP_VERTICAL,
        "short": win32con.DMDUP_HORIZONTAL,
    }
    dup_val = dup_map.get(duplex, win32con.DMDUP_VERTICAL)
    paper_val = win32con.DMPAPER_LETTER if str(paper).upper() == "LETTER" else win32con.DMPAPER_A4
    copies_val = max(1, min(99, int(copies)))

    h_printer = win32print.OpenPrinter(printer_name)
    dc = None
    try:
        p_info = win32print.GetPrinter(h_printer, 2)
        dm = p_info.get("pDevMode")
        if dm is None:
            raise RuntimeError(f"Cannot read DEVMODE for {printer_name}")

        dm.Fields |= (
            win32con.DM_DUPLEX
            | win32con.DM_COPIES
            | win32con.DM_PAPERSIZE
            | win32con.DM_ORIENTATION
        )
        dm.Duplex = dup_val
        dm.Copies = copies_val
        dm.PaperSize = paper_val
        dm.Orientation = win32con.DMORIENT_PORTRAIT

        win32print.DocumentProperties(
            0, h_printer, printer_name, dm, dm,
            win32con.DM_IN_BUFFER | win32con.DM_OUT_BUFFER,
        )

        hdc = win32gui.CreateDC("WINSPOOL", printer_name, dm)
        if not hdc:
            raise RuntimeError(f"CreateDC failed for {printer_name}")
        dc = win32ui.CreateDCFromHandle(hdc)

        horz_res = dc.GetDeviceCaps(win32con.HORZRES)
        vert_res = dc.GetDeviceCaps(win32con.VERTRES)

        dc.StartDoc(doc_name)
        try:
            for im in images:
                rgb = im.convert("RGB")
                iw, ih = rgb.size
                if iw <= 0 or ih <= 0:
                    continue
                scale = min(horz_res / float(iw), vert_res / float(ih))
                dw = max(1, int(round(iw * scale)))
                dh = max(1, int(round(ih * scale)))
                x0 = (horz_res - dw) // 2
                y0 = (vert_res - dh) // 2

                dc.StartPage()
                dib = ImageWin.Dib(rgb)
                dib.draw(dc.GetHandleOutput(), (x0, y0, x0 + dw, y0 + dh))
                dc.EndPage()
            dc.EndDoc()
        except Exception:
            try:
                dc.AbortDoc()
            except Exception:
                pass
            raise
    finally:
        if dc is not None:
            try:
                dc.DeleteDC()
            except Exception:
                pass
        win32print.ClosePrinter(h_printer)

    return {
        "ok": True,
        "printer": printer_name,
        "pages": len(images),
        "copies": copies_val,
        "duplex": duplex,
    }

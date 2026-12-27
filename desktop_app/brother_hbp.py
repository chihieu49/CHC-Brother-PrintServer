# -*- coding: utf-8 -*-
"""
Brother HBP / PJL raster encoder for Brother DCP-7060D (ported from pdewacht/brlaser).
Supports converting PIL Images, text files, and PDFs (via pypdfium2 if available)
into native Brother DCP-7060D PJL + HBP binary print streams.
"""

from __future__ import annotations

import os
from typing import Iterable, List, Optional, Tuple
from PIL import Image, ImageDraw, ImageFont, ImageOps

PAPER_DIMENSIONS_INCHES = {
    "A4": (8.27, 11.69),
    "LETTER": (8.50, 11.00),
    "LEGAL": (8.50, 14.00),
    "A5": (5.83, 8.27),
}


def _write_overflow(value: int, out: bytearray) -> None:
    if value >= 0:
        while value >= 255:
            out.append(255)
            value -= 255
        out.append(value)


def _write_substitute(offset: int, chunk: bytes, out: bytearray) -> None:
    offset_max = 15
    count_max = 7
    count = len(chunk) - 1
    offset_low = min(offset, offset_max)
    count_low = min(count, count_max)
    out.append((offset_low << 3) | count_low)
    _write_overflow(offset - offset_max, out)
    _write_overflow(count - count_max, out)
    out.extend(chunk)


def _write_repeat(offset: int, count: int, value: int, out: bytearray) -> None:
    offset_max = 3
    count_max = 31
    count -= 2
    offset_low = min(offset, offset_max)
    count_low = min(count, count_max)
    out.append(128 | (offset_low << 5) | count_low)
    _write_overflow(offset - offset_max, out)
    _write_overflow(count - count_max, out)
    out.append(value)


def encode_line_first(line: bytes) -> bytes:
    if not any(line):
        return b"\xFF"
    out = bytearray([1])
    _write_substitute(0, line, out)
    return bytes(out)


def encode_line_delta(line: bytes, reference: bytes) -> bytes:
    if not any(line):
        return b"\xFF"

    n = len(line)
    # Trim matching suffix
    end = n
    while end > 0 and line[end - 1] == reference[end - 1]:
        end -= 1

    out = bytearray([0])
    num_edits = 0
    max_edits = 254
    pos = 0

    while pos < end:
        # Skip matching bytes
        skip = 0
        while pos < end and line[pos] == reference[pos]:
            pos += 1
            skip += 1
        if pos >= end:
            break

        num_edits += 1
        if num_edits == max_edits:
            _write_substitute(skip, line[pos:end], out)
            break

        # Determine substitute length vs repeat run
        sub_len = 0
        if pos < end:
            it = pos
            prev = pos
            nxt = pos + 1
            while nxt < end:
                if line[it] == reference[it] and line[nxt] == reference[nxt]:
                    sub_len = it - pos
                    break
                if line[it] == line[nxt] and line[it] == line[prev]:
                    sub_len = prev - pos
                    break
                prev = it
                it = nxt
                nxt += 1
            else:
                sub_len = end - pos

        if sub_len > 0:
            _write_substitute(skip, line[pos:pos + sub_len], out)
            pos += sub_len
        else:
            val = line[pos]
            rep = 1
            while pos + rep < end and line[pos + rep] == val:
                rep += 1
            _write_repeat(skip, rep, val, out)
            pos += rep

    out[0] = num_edits
    return bytes(out)


def image_to_1bit_rows(
    img: Image.Image,
    dpi: int = 600,
    paper: str = "A4",
    dither: bool = True,
) -> Tuple[int, int, List[bytes]]:
    """Resize/center an image onto printable page area and convert to MSB-first packed 1-bit rows (1=black)."""
    pw_in, ph_in = PAPER_DIMENSIONS_INCHES.get(paper.upper(), PAPER_DIMENSIONS_INCHES["A4"])
    # Printable area inside standard ~8pt/16pt Brother HWMargins
    printable_w = int((pw_in - 16.0 / 72.0) * dpi)
    printable_h = int((ph_in - 24.0 / 72.0) * dpi)
    # Byte-align width
    printable_w = (printable_w // 8) * 8

    rgb = img.convert("RGB")
    page = Image.new("RGB", (printable_w, printable_h), (255, 255, 255))

    pad = int(0.15 * dpi)
    max_w = max(64, printable_w - 2 * pad)
    max_h = max(64, printable_h - 2 * pad)
    scale = min(max_w / rgb.width, max_h / rgb.height)
    new_w = max(1, int(rgb.width * scale))
    new_h = max(1, int(rgb.height * scale))
    resized = rgb.resize((new_w, new_h), Image.Resampling.LANCZOS)
    page.paste(resized, ((printable_w - new_w) // 2, (printable_h - new_h) // 2))

    gray = page.convert("L")
    if dither:
        mono = gray.convert("1", dither=Image.Dither.FLOYDSTEINBERG)
    else:
        mono = gray.point(lambda p: 0 if p < 160 else 255, "1")

    # PIL mode "1" has bit 1 = white (255), bit 0 = black (0).
    # Brother HBP expects bit 1 = black toner dot, bit 0 = white paper!
    inverted = ImageOps.invert(mono.convert("L")).convert("1")
    raw = inverted.tobytes()
    stride = printable_w // 8
    rows = [raw[i * stride:(i + 1) * stride] for i in range(printable_h)]
    return stride, printable_h, rows


def encode_pages_to_hbp(
    images: Iterable[Image.Image],
    job_name: str = "BrotherPrint",
    dpi: int = 600,
    paper: str = "A4",
    copies: int = 1,
    economode: bool = False,
    duplex: bool = False,
    duplex_binding: str = "long",
    dither: bool = True,
) -> bytes:
    """Encode a list of PIL Images into a complete PJL + Brother HBP print job."""
    clean_name = "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else " " for c in job_name)[:64] or "BrotherPrint"
    out = bytearray(128)  # 128 NUL warmup bytes
    out.extend(f"\x1b%-12345X@PJL\n@PJL JOB NAME=\"{clean_name}\"\n".encode("ascii"))

    ras1200 = "TRUE" if dpi == 1200 else "FALSE"
    pjl_res = 600 if dpi == 1200 else dpi
    eco_str = "ON" if economode else "OFF"
    bind_norm = "SHORTEDGE" if str(duplex_binding).lower().startswith("short") else "LONGEDGE"
    pjl_duplex = (
        f"@PJL SET DUPLEX = ON\n@PJL SET BINDING = {bind_norm}\n"
        if duplex
        else "@PJL SET DUPLEX = OFF\n"
    )
    pcl_duplex = ("\x1b&l2S" if bind_norm == "SHORTEDGE" else "\x1b&l1S") if duplex else ""

    header = (
        f"\x1b%-12345X@PJL\n"
        f"@PJL SET RAS1200MODE = {ras1200}\n"
        f"@PJL SET RESOLUTION = {pjl_res}\n"
        f"@PJL SET ECONOMODE = {eco_str}\n"
        f"@PJL SET SOURCETRAY = AUTO\n"
        f"@PJL SET MEDIATYPE = REGULAR\n"
        f"@PJL SET PAPER = {paper.upper()}\n"
        f"@PJL SET PAGEPROTECT = AUTO\n"
        f"@PJL SET ORIENTATION = PORTRAIT\n"
        f"{pjl_duplex}"
        f"@PJL ENTER LANGUAGE = PCL\n"
        f"\x1bE\x1b&l{max(1, copies)}X{pcl_duplex}"
    )

    page_count = 0
    for img in images:
        if page_count == 0:
            out.extend(header.encode("ascii"))
        page_count += 1

        stride, height, rows = image_to_1bit_rows(img, dpi=dpi, paper=paper, dither=dither)
        if not rows:
            continue

        out.extend(b"\x1b*b1030m")

        band_lines: List[bytes] = []
        band_bytes = 0
        max_block = 16350
        lines_per_band = 64

        def flush_band() -> None:
            nonlocal band_lines, band_bytes
            if band_lines:
                out.extend(f"{band_bytes + 2}w".encode("ascii"))
                out.append(0)
                out.append(len(band_lines))
                for bl in band_lines:
                    out.extend(bl)
                band_lines = []
                band_bytes = 0

        first = encode_line_first(rows[0])
        band_lines.append(first)
        band_bytes += len(first)
        ref = rows[0]

        for idx in range(1, len(rows)):
            cur = rows[idx]
            if idx % lines_per_band == 0:
                flush_band()
                enc = encode_line_first(cur)
            else:
                enc = encode_line_delta(cur, ref)
                if band_bytes + len(enc) >= max_block:
                    flush_band()
                    enc = encode_line_first(cur)
            band_lines.append(enc)
            band_bytes += len(enc)
            ref = cur

        flush_band()
        out.extend(b"1030M\f")

    if page_count == 0:
        return b""

    out.extend(f"\x1b%-12345X@PJL\n@PJL EOJ NAME=\"{clean_name}\"\n\x1b%-12345X\n".encode("ascii"))
    return bytes(out)


def render_text_to_images(text: str, dpi: int = 300, paper: str = "A4") -> List[Image.Image]:
    pw_in, ph_in = PAPER_DIMENSIONS_INCHES.get(paper.upper(), PAPER_DIMENSIONS_INCHES["A4"])
    w = int((pw_in - 0.5) * dpi)
    h = int((ph_in - 0.6) * dpi)
    margin = int(0.4 * dpi)
    font_size = max(14, int(dpi * 0.14))
    font = None
    for candidate in ("arial.ttf", "segoeui.ttf", "DejaVuSans.ttf", "consola.ttf"):
        try:
            font = ImageFont.truetype(candidate, font_size)
            break
        except Exception:
            pass
    if font is None:
        font = ImageFont.load_default()

    pages: List[Image.Image] = []
    cur_img = Image.new("RGB", (w, h), "white")
    draw = ImageDraw.Draw(cur_img)
    y = margin
    line_h = int(font_size * 1.35)

    for raw_line in text.splitlines() or [""]:
        if y + line_h > h - margin:
            pages.append(cur_img)
            cur_img = Image.new("RGB", (w, h), "white")
            draw = ImageDraw.Draw(cur_img)
            y = margin
        draw.text((margin, y), raw_line, fill="black", font=font)
        y += line_h

    pages.append(cur_img)
    return pages


def parse_page_range(spec: str, total_pages: int) -> List[int]:
    spec = (spec or "all").strip().lower()
    if spec in ("", "all", "*"):
        return list(range(total_pages))
    selected = set()
    for part in spec.split(","):
        part = part.strip()
        if not part:
            continue
        if "-" in part:
            a, b = part.split("-", 1)
            try:
                start = max(1, int(a))
                end = min(total_pages, int(b))
                for p in range(start, end + 1):
                    selected.add(p - 1)
            except ValueError:
                pass
        else:
            try:
                p = int(part)
                if 1 <= p <= total_pages:
                    selected.add(p - 1)
            except ValueError:
                pass
    return sorted(selected) if selected else list(range(total_pages))


def load_printable_file(
    filepath: str,
    dpi: int = 600,
    paper: str = "A4",
    copies: int = 1,
    economode: bool = False,
    duplex: bool = False,
    duplex_binding: str = "long",
    dither: bool = True,
    page_range: str = "all",
) -> bytes:
    """Load .prn/.pjl/.txt/image/PDF and return Brother PJL+HBP bytes ready to send to Port 9100."""
    ext = os.path.splitext(filepath)[1].lower()
    if ext in (".prn", ".pjl", ".bin"):
        with open(filepath, "rb") as f:
            return f.read()

    if ext in (".txt", ".log", ".csv", ".md"):
        with open(filepath, "r", encoding="utf-8", errors="replace") as f:
            imgs = render_text_to_images(f.read(), dpi=min(dpi, 300), paper=paper)
        idxs = parse_page_range(page_range, len(imgs))
        return encode_pages_to_hbp(
            [imgs[i] for i in idxs],
            job_name=os.path.basename(filepath),
            dpi=min(dpi, 300),
            paper=paper,
            copies=copies,
            economode=economode,
            duplex=duplex,
            duplex_binding=duplex_binding,
            dither=False,
        )

    if ext == ".docx":
        import docx  # type: ignore
        doc = docx.Document(filepath)
        lines = [p.text for p in doc.paragraphs]
        for tbl in doc.tables:
            for row in tbl.rows:
                lines.append(" | ".join(c.text.strip().replace("\n", " ") for c in row.cells))
        imgs = render_text_to_images("\n".join(lines), dpi=min(dpi, 300), paper=paper)
        idxs = parse_page_range(page_range, len(imgs))
        return encode_pages_to_hbp(
            [imgs[i] for i in idxs],
            job_name=os.path.basename(filepath),
            dpi=min(dpi, 300),
            paper=paper,
            copies=copies,
            economode=economode,
            duplex=duplex,
            duplex_binding=duplex_binding,
            dither=False,
        )

    if ext == ".pdf":
        imgs = []
        try:
            import pypdfium2 as pdfium  # type: ignore
            pdf = pdfium.PdfDocument(filepath)
            idxs = parse_page_range(page_range, len(pdf))
            scale = dpi / 72.0
            for i in idxs:
                page = pdf[i]
                bitmap = page.render(scale=scale)
                imgs.append(bitmap.to_pil())
        except ImportError as exc:
            raise RuntimeError(
                "PDF rendering requires 'pypdfium2' (run: pip install pypdfium2)"
            ) from exc
        return encode_pages_to_hbp(
            imgs,
            job_name=os.path.basename(filepath),
            dpi=dpi,
            paper=paper,
            copies=copies,
            economode=economode,
            duplex=duplex,
            duplex_binding=duplex_binding,
            dither=dither,
        )

    # Image file (PNG, JPG, BMP, TIFF, WebP, GIF)
    img = Image.open(filepath)
    frames: List[Image.Image] = []
    try:
        n_frames = getattr(img, "n_frames", 1)
    except Exception:
        n_frames = 1
    for i in parse_page_range(page_range, n_frames):
        img.seek(i)
        frames.append(img.copy())
    return encode_pages_to_hbp(
        frames,
        job_name=os.path.basename(filepath),
        dpi=dpi,
        paper=paper,
        copies=copies,
        economode=economode,
        duplex=duplex,
        duplex_binding=duplex_binding,
        dither=dither,
    )

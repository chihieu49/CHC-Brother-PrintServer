# -*- coding: utf-8 -*-
"""
Brother brscan4 / brscan USB scan stream decoder for DCP-7060D.
Supports:
  - 24-bit Color JPEG framed stream ([hdr<0x80][len_lo][len_hi][payload])
  - 24-bit Color planar YCrCb brscan4 frames ((hdr & 0x1C) == 0x04 / 0x08 / 0x0C)
  - Grayscale (GRAY64) & B&W (TEXT/ERRDIF) with PackBits (RLENGTH) or uncompressed (NONE)
  - Standard 3-byte framing AND brscan4 wrapper framing
"""

from __future__ import annotations

import io
import re
from typing import List, Optional, Tuple
import numpy as np
from PIL import Image, ImageEnhance


def _unpack_packbits_raw(src: bytes) -> bytearray:
    """Decode Brother PackBits (TIFF RLE) without forced trailing padding."""
    out = bytearray()
    i = 0
    n = len(src)
    while i < n:
        ctrl = src[i]
        i += 1
        if ctrl < 128:
            count = ctrl + 1
            take = min(count, n - i)
            out.extend(src[i:i + take])
            i += count
        elif ctrl != 128:
            signed_ctrl = ctrl - 256
            count = 1 - signed_ctrl
            if i >= n:
                break
            out.extend([src[i]] * count)
            i += 1
    return out


def unpack_bits(src: bytes, expected_len: int, pad_byte: int = 255) -> bytes:
    """Decode Brother PackBits (TIFF RLE) into expected_len bytes."""
    out = _unpack_packbits_raw(src)
    if len(out) < expected_len:
        out.extend([pad_byte] * (expected_len - len(out)))
    return bytes(out[:expected_len])


def parse_scan_info_header(header_str: str) -> dict:
    info = {
        "reso_x": 300,
        "reso_y": 300,
        "width": 2480,
        "height": 3508,
        "mode": "color",
        "comp": "NONE",
    }
    if not header_str:
        return info

    csv_part = header_str.split(";")[0]
    nums = [x.strip() for x in csv_part.split(",") if x.strip().isdigit()]
    if len(nums) >= 2:
        info["reso_x"] = int(nums[0])
        info["reso_y"] = int(nums[1])

    m_area = re.search(r"area=(\d+)x(\d+)", header_str)
    if m_area:
        info["width"] = int(m_area.group(1))
        info["height"] = int(m_area.group(2))

    m_mode = re.search(r"mode=([A-Za-z0-9_]+)", header_str)
    if m_mode:
        m = m_mode.group(1).upper()
        if m == "CGRAY":
            info["mode"] = "color"
        elif m.startswith("GRAY"):
            info["mode"] = "gray"
        else:
            info["mode"] = "bw"

    m_comp = re.search(r"comp=([A-Za-z0-9_]+)", header_str)
    if m_comp:
        info["comp"] = m_comp.group(1).upper()

    return info


def _extract_packets_standard(raw: bytes) -> List[Tuple[int, bytes]]:
    pkts: List[Tuple[int, bytes]] = []
    i = 0
    n = len(raw)
    while i < n:
        h = raw[i]
        if h >= 0x80:
            if h in (0x84, 0x85):
                i += 2
                continue
            if h in (0x80, 0x81, 0x83, 0xE3):
                break
            i += 1
            continue
        if h == 0:
            pkts.append((0, b""))
            i += 1
            continue
        if i + 3 > n:
            break
        ln = raw[i + 1] | (raw[i + 2] << 8)
        if i + 3 + ln > n:
            break
        pkts.append((h, raw[i + 3:i + 3 + ln]))
        i += 3 + ln
    return pkts


def _extract_packets_brscan4(raw: bytes) -> List[Tuple[int, bytes]]:
    pkts: List[Tuple[int, bytes]] = []
    i = 0
    n = len(raw)
    while i < n:
        h = raw[i]
        if h == 0x80 or h > 0xC1:
            break
        if h == 0:
            pkts.append((0, b""))
            i += 1
            continue
        if i + 3 > n:
            break
        wlen = raw[i + 1] | (raw[i + 2] << 8)
        dpos = i + 3 + wlen
        if dpos + 2 > n:
            break
        dlen = raw[dpos] | (raw[dpos + 1] << 8)
        total = dpos + 2 + dlen
        if total > n:
            break
        pkts.append((h, raw[dpos + 2:total]))
        i = total
    return pkts


def decode_brother_scan_stream(raw: bytes, info_header: str = "", mode_hint: str = "") -> Image.Image:
    """Decode raw Brother USB scan stream into a PIL Image."""
    if not raw:
        raise ValueError("Empty scan stream received from scanner")

    info = parse_scan_info_header(info_header)
    mode = mode_hint or info["mode"]
    width = info["width"]

    std_pkts = _extract_packets_standard(raw)

    if mode == "color":
        # 1. Try JPEG payload assembled from brscan4 12-byte blocks (e.g. 0x64) OR standard 3-byte blocks
        b4_pkts = _extract_packets_brscan4(raw)
        for pkts in (b4_pkts, std_pkts):
            if not pkts:
                continue
            jpeg_bytes = b"".join(p for h, p in pkts if h > 0)
            if len(jpeg_bytes) > 4 and jpeg_bytes[:2] == b"\xFF\xD8":
                eoi = jpeg_bytes.rfind(b"\xFF\xD9")
                if eoi > 4:
                    jpeg_bytes = jpeg_bytes[:eoi + 2]
                try:
                    return Image.open(io.BytesIO(jpeg_bytes)).convert("RGB")
                except Exception:
                    pass

        # 2. Try brscan4 planar YCrCb (hdr & 0x1C == 0x04 Cr, 0x08 Y, 0x0C Cb)
        # Check this BEFORE raw SOI search so random 0xFF 0xD8 0xFF inside raw pixel data
        # does not masquerade as a JPEG header.
        rgb_rows = []
        idx = 0
        while idx + 2 < len(b4_pkts):
            h0, cr = b4_pkts[idx]
            h1, y = b4_pkts[idx + 1]
            h2, cb = b4_pkts[idx + 2]
            if (h0 & 0x1C) == 0x04 and (h1 & 0x1C) == 0x08 and (h2 & 0x1C) == 0x0C:
                row_w = min(len(y), len(cr), len(cb), width)
                if row_w > 0:
                    yf = np.frombuffer(y[:row_w], dtype=np.uint8).astype(np.float32)
                    cbf = np.frombuffer(cb[:row_w], dtype=np.uint8).astype(np.float32) - 128.0
                    crf = np.frombuffer(cr[:row_w], dtype=np.uint8).astype(np.float32) - 128.0
                    r = np.clip(yf + 1.402 * crf, 0, 255).astype(np.uint8)
                    g = np.clip(yf - 0.34414 * cbf - 0.71414 * crf, 0, 255).astype(np.uint8)
                    b = np.clip(yf + 1.772 * cbf, 0, 255).astype(np.uint8)
                    rgb_rows.append(np.stack([r, g, b], axis=-1))
                idx += 3
            else:
                idx += 1

        if rgb_rows:
            arr = np.stack(rgb_rows, axis=0)
            return Image.fromarray(arr, mode="RGB")

        # 2b. Try brscan3 / standard 3-byte planar RGB (0x44=R, 0x48=G, 0x4C=B, 0x00=blank white row)
        if std_pkts:
            rgb3_rows = []
            idx = 0
            while idx < len(std_pkts):
                h0, d0 = std_pkts[idx]
                if h0 == 0:
                    rgb3_rows.append(np.full((width, 3), 255, dtype=np.uint8))
                    idx += 1
                    continue
                if idx + 2 < len(std_pkts):
                    h1, d1 = std_pkts[idx + 1]
                    h2, d2 = std_pkts[idx + 2]
                    if (h0 & 0x1C) == 0x04 and (h1 & 0x1C) == 0x08 and (h2 & 0x1C) == 0x0C:
                        def _dec_ch(ch_h: int, ch_d: bytes) -> bytes:
                            if ((ch_h & 0x02) != 0) or (len(ch_d) != width and info["comp"] == "RLENGTH"):
                                return unpack_bits(ch_d, width, pad_byte=255)
                            if len(ch_d) < width:
                                return ch_d + b"\xFF" * (width - len(ch_d))
                            return ch_d[:width]

                        rb = np.frombuffer(_dec_ch(h0, d0), dtype=np.uint8)
                        gb = np.frombuffer(_dec_ch(h1, d1), dtype=np.uint8)
                        bb = np.frombuffer(_dec_ch(h2, d2), dtype=np.uint8)
                        rgb3_rows.append(np.stack([rb, gb, bb], axis=-1))
                        idx += 3
                        continue
                idx += 1

            if rgb3_rows:
                arr = np.stack(rgb3_rows, axis=0)
                return Image.fromarray(arr, mode="RGB")

        # 3. Fallback: raw direct JPEG in stream (skip uncompressed streams)
        if info["comp"] != "NONE":
            soi = raw.find(b"\xFF\xD8\xFF")
            if soi >= 0:
                eoi = raw.rfind(b"\xFF\xD9")
                end = eoi + 2 if eoi > soi else len(raw)
                try:
                    return Image.open(io.BytesIO(raw[soi:end])).convert("RGB")
                except Exception:
                    pass

        raise ValueError("Unable to decode color scan stream (no JPEG or YCrCb frames found)")

    # Grayscale or B&W (1-bit packed)
    is_bw = mode in ("bw", "errdif")
    b4_pkts = _extract_packets_brscan4(raw)
    use_b4 = len(b4_pkts) > len(std_pkts)
    pkts = b4_pkts if use_b4 else std_pkts

    # Brother DCP-7060D packs 1-bit B&W rows as (width // 8) bytes; support both floor and ceil
    row_bytes = (width // 8) if is_bw else width
    decoded_rows: List[bytes] = []
    for hdr, payload in pkts:
        if hdr == 0:
            decoded_rows.append(b"\x00" * row_bytes if is_bw else b"\xFF" * row_bytes)
            continue
        is_rle = (use_b4 and (hdr & 0x02) != 0) or (len(payload) != row_bytes and info["comp"] == "RLENGTH")
        if is_rle and len(payload) > 0:
            unpacked = _unpack_packbits_raw(payload)
            if is_bw and not decoded_rows and len(unpacked) > 0:
                row_bytes = len(unpacked)
            if len(unpacked) < row_bytes:
                unpacked.extend([0 if is_bw else 255] * (row_bytes - len(unpacked)))
            decoded_rows.append(bytes(unpacked[:row_bytes]))
        elif len(payload) > 0:
            if is_bw and not decoded_rows and len(payload) != row_bytes and len(payload) in (width // 8, (width + 7) // 8):
                row_bytes = len(payload)
            if len(payload) < row_bytes:
                decoded_rows.append(payload + (b"\x00" if is_bw else b"\xFF") * (row_bytes - len(payload)))
            else:
                decoded_rows.append(payload[:row_bytes])

    if not decoded_rows:
        raise ValueError("No image rows decoded from scan stream")

    if is_bw:
        # Unpack 1-bit MSB pixels -> in Brother TEXT/ERRDIF, 0=white, 1=black
        packed = np.frombuffer(b"".join(decoded_rows), dtype=np.uint8).reshape(len(decoded_rows), row_bytes)
        bits = np.unpackbits(packed, axis=1)[:, :min(width, row_bytes * 8)]
        if np.mean(bits) < 0.5:
            gray_arr = np.where(bits == 0, 255, 0).astype(np.uint8)
        else:
            gray_arr = np.where(bits == 1, 255, 0).astype(np.uint8)
        return Image.fromarray(gray_arr, mode="L").convert("RGB")
    else:
        arr = np.frombuffer(b"".join(decoded_rows), dtype=np.uint8).reshape(len(decoded_rows), row_bytes)
        return Image.fromarray(arr[:, :width], mode="L").convert("RGB")


def adjust_brightness_contrast(img: Image.Image, brightness: int = 0, contrast: int = 0) -> Image.Image:
    """Apply non-destructive brightness (-50..+50) and contrast (-50..+50) adjustment."""
    out = img.convert("RGB") if img.mode != "RGB" else img.copy()
    if contrast != 0:
        c_factor = max(0.15, 1.0 + (float(contrast) / 50.0) * 0.85)
        out = ImageEnhance.Contrast(out).enhance(c_factor)
    if brightness != 0:
        b_factor = max(0.2, 1.0 + (float(brightness) / 50.0) * 0.75)
        out = ImageEnhance.Brightness(out).enhance(b_factor)
    return out


def auto_crop_white(img: Image.Image, threshold: int = 242, margin: int = 12) -> Image.Image:
    """Trim uniform white scanner background around a scanned document."""
    gray = np.asarray(img.convert("L"))
    mask = gray < threshold
    if not np.any(mask):
        return img
    ys, xs = np.where(mask)
    y0 = max(0, int(ys.min()) - margin)
    y1 = min(img.height, int(ys.max()) + margin)
    x0 = max(0, int(xs.min()) - margin)
    x1 = min(img.width, int(xs.max()) + margin)
    if x1 - x0 < 20 or y1 - y0 < 20:
        return img
    return img.crop((x0, y0, x1, y1))

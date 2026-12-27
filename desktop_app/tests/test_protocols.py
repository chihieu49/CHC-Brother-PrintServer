# -*- coding: utf-8 -*-
import io
import os
import sys
import tempfile
import unittest
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))

from brother_hbp import encode_pages_to_hbp, load_printable_file, parse_page_range, render_text_to_images
from brother_scan_decoder import adjust_brightness_contrast, decode_brother_scan_stream, unpack_bits
from cloud_sync import save_pages_to_file, sync_pages_to_clouds
from esp_client import EspClient
from i18n import STRINGS, tr
from mobile_web import create_mobile_flask_app, make_qr_image


class TestBrotherProtocols(unittest.TestCase):
    def test_i18n_parity(self):
        vi_keys = set(STRINGS["vi"].keys())
        en_keys = set(STRINGS["en"].keys())
        self.assertEqual(vi_keys, en_keys)
        self.assertEqual(tr("vi", "st_ready"), "Sẵn sàng")
        self.assertEqual(tr("en", "st_ready"), "Ready")

    def test_hbp_encoder_pjl_and_duplex(self):
        img = Image.new("RGB", (400, 600), "white")
        # Draw black stripe
        for x in range(50, 350):
            for y in range(100, 120):
                img.putpixel((x, y), (0, 0, 0))
        data = encode_pages_to_hbp([img], job_name="TestJob", dpi=300, paper="A4", copies=2, economode=True, duplex=True)
        self.assertTrue(data.startswith(b"\x00" * 128))
        self.assertIn(b'@PJL JOB NAME="TestJob"', data)
        self.assertIn(b"@PJL SET RESOLUTION = 300", data)
        self.assertIn(b"@PJL SET ECONOMODE = ON", data)
        self.assertIn(b"@PJL SET DUPLEX = ON", data)
        self.assertIn(b"@PJL SET BINDING = LONGEDGE", data)
        self.assertIn(b"\x1b&l2X", data)
        self.assertIn(b"\x1b&l1S", data)
        self.assertIn(b"\x1b*b1030m", data)
        self.assertIn(b"1030M\f", data)
        self.assertIn(b'@PJL EOJ NAME="TestJob"', data)

        data_short = encode_pages_to_hbp([img], job_name="ShortJob", duplex=True, duplex_binding="short")
        self.assertIn(b"@PJL SET BINDING = SHORTEDGE", data_short)
        self.assertIn(b"\x1b&l2S", data_short)

        data_simplex = encode_pages_to_hbp([img], job_name="SimplexJob", duplex=False)
        self.assertIn(b"@PJL SET DUPLEX = OFF", data_simplex)

    def test_esp_client_headers(self):
        c = EspClient("192.168.50.8", client_name="Office-PC-01")
        hdrs = c._headers()
        self.assertEqual(hdrs["X-Client-Name"], "Office-PC-01")
        self.assertEqual(hdrs["X-Client-Kind"], "desktop_app")

    def test_text_render_and_page_range(self):
        imgs = render_text_to_images("Hello Brother DCP-7060D\nXin chao!", dpi=150, paper="A4")
        self.assertEqual(len(imgs), 1)
        self.assertEqual(parse_page_range("1,3-4", 5), [0, 2, 3])

    def test_packbits_and_gray_scan_decode(self):
        # PackBits: repeat 0xAA x 4 -> ctrl = -(4-1) = -3 -> 0xFD, 0xAA; literal 2 bytes -> 0x01, 0x10, 0x20
        encoded = bytes([0xFD, 0xAA, 0x01, 0x10, 0x20])
        dec = unpack_bits(encoded, 6)
        self.assertEqual(dec, bytes([0xAA, 0xAA, 0xAA, 0xAA, 0x10, 0x20]))

        # Standard 3-byte framed grayscale stream of 2 lines x 6 pixels
        line_payload = bytes([0xFD, 0x80, 0x01, 0x40, 0x20])
        frame = bytes([0x01, len(line_payload) & 0xFF, (len(line_payload) >> 8) & 0xFF]) + line_payload
        raw = frame + frame + bytes([0x80])
        img = decode_brother_scan_stream(raw, "300,300,1,2100,6,2970,2;area=6x2;mode=GRAY64;comp=RLENGTH", mode_hint="gray")
        self.assertEqual(img.size, (6, 2))

    def test_color_jpeg_scan_decode(self):
        buf = io.BytesIO()
        Image.new("RGB", (32, 24), (20, 120, 220)).save(buf, format="JPEG")
        jpg = buf.getvalue()
        # Split into 2 framed blocks
        p1, p2 = jpg[:len(jpg)//2], jpg[len(jpg)//2:]
        raw = (
            bytes([0x01, len(p1) & 0xFF, (len(p1) >> 8) & 0xFF]) + p1 +
            bytes([0x01, len(p2) & 0xFF, (len(p2) >> 8) & 0xFF]) + p2 +
            bytes([0x80])
        )
        img = decode_brother_scan_stream(raw, "300,300,1,2100,32,2970,24;area=32x24;mode=CGRAY;comp=NONE", mode_hint="color")
        self.assertEqual(img.size, (32, 24))

    def test_brscan4_multichunk_jpeg_and_brightness_contrast(self):
        buf = io.BytesIO()
        Image.new("RGB", (40, 30), (100, 110, 120)).save(buf, format="JPEG")
        jpg = buf.getvalue()
        wrap = bytes([0x01, 0x00, 0x84, 0xC0, 0x02, 0x00, 0x00])
        mid = len(jpg) // 2
        def pkt(d):
            return bytes([0x64, len(wrap), 0]) + wrap + bytes([len(d) & 0xFF, (len(d) >> 8) & 0xFF]) + d
        raw = pkt(jpg[:mid]) + pkt(jpg[mid:])
        img = decode_brother_scan_stream(raw, "200,200,2,209,40,291,30,;area=40x30;mode=CGRAY;comp=JPEG", mode_hint="color")
        self.assertEqual(img.size, (40, 30))
        bright_up = adjust_brightness_contrast(img, brightness=25, contrast=15)
        self.assertGreater(np.asarray(bright_up).mean(), np.asarray(img).mean())

    def test_mobile_hub_and_qr(self):
        qr = make_qr_image("http://192.168.50.111:8088")
        self.assertGreater(qr.width, 50)
        app = create_mobile_flask_app(lambda: EspClient("127.0.0.1"))
        client = app.test_client()
        resp = client.get("/")
        self.assertEqual(resp.status_code, 200)
        self.assertIn(b"Power by CHC L", resp.data)

    def test_brscan4_ycrcb_color_even_with_fake_jpeg_soi(self):
        # Craft 4x2 brscan4 planar YCrCb rows containing accidental 0xFF 0xD8 0xFF inside Y bytes
        wrap = bytes([0x01, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00])
        def pkt(hdr, data):
            return bytes([hdr, len(wrap) & 0xFF, 0]) + wrap + bytes([len(data) & 0xFF, (len(data) >> 8) & 0xFF]) + data

        cr = bytes([128, 128, 128, 128])
        y = bytes([0xFF, 0xD8, 0xFF, 240])
        cb = bytes([128, 128, 128, 128])
        row = pkt(0x44, cr) + pkt(0x48, y) + pkt(0x4C, cb)
        raw = row + row + bytes([0x82, 0x03, 0x00, 0x01, 0x00, 0x84, 0x80])
        img = decode_brother_scan_stream(raw, "100,100,2,209,4,291,2,;area=4x2;mode=CGRAY;comp=NONE", mode_hint="color")
        self.assertEqual(img.size, (4, 2))
        self.assertEqual(img.mode, "RGB")

    def test_pdf_export_and_print_roundtrip_and_cloud_sync(self):
        with tempfile.TemporaryDirectory() as tmp:
            gd = os.path.join(tmp, "GDrive")
            od = os.path.join(tmp, "OneDrive")
            os.makedirs(gd)
            os.makedirs(od)
            p1 = Image.new("RGB", (200, 280), "white")
            p2 = Image.new("RGB", (200, 280), (230, 230, 230))
            cfg = {
                "gdrive_root": gd,
                "onedrive_root": od,
                "subfolder": "Brother_DCP7060D_Scans",
                "sync_gdrive": True,
                "sync_onedrive": True,
                "auto_sync_pdf": True,
            }
            res = sync_pages_to_clouds([p1, p2], cfg=cfg, fmt="pdf", prefix="UnitScan", dpi=150.0)
            self.assertTrue(res["ok"])
            self.assertEqual(len(res["saved"]), 2)
            for item in res["saved"]:
                self.assertTrue(os.path.isfile(item["path"]))
                self.assertTrue(item["path"].endswith(".pdf"))
            # Verify generated PDF prints cleanly via load_printable_file (pypdfium2 -> HBP)
            hbp = load_printable_file(res["saved"][0]["path"], dpi=300, duplex=True)
            self.assertIn(b"@PJL SET DUPLEX = ON", hbp)
            self.assertIn(b"1030M\f", hbp)

    def test_multipage_tiff_and_merged_image_export(self):
        with tempfile.TemporaryDirectory() as tmp:
            p1 = Image.new("RGB", (120, 160), "white")
            p2 = Image.new("RGB", (140, 180), (200, 220, 240))

            tif_path = os.path.join(tmp, "bundle.tif")
            save_pages_to_file([p1, p2], tif_path, fmt="tif", dpi=200.0)
            with Image.open(tif_path) as tif:
                self.assertEqual(getattr(tif, "n_frames", 1), 2)

            jpg_path = os.path.join(tmp, "stitched.jpg")
            save_pages_to_file([p1, p2], jpg_path, fmt="merged_jpg")
            with Image.open(jpg_path) as im:
                self.assertEqual(im.width, 140)
                self.assertEqual(im.height, 160 + 180 + 16)

            png_path = os.path.join(tmp, "stitched.png")
            save_pages_to_file([p1, p2], png_path, fmt="merged_png")
            self.assertTrue(os.path.isfile(png_path))

    def test_mobile_hub_multipage_append_pdf_and_delete(self):
        import io
        from unittest.mock import patch
        import pypdfium2 as pdfium

        buf = io.BytesIO()
        Image.new("RGB", (40, 60), (255, 0, 0)).save(buf, format="JPEG", quality=90)
        jpg = buf.getvalue()
        pkt = bytes([0x01, len(jpg) & 0xFF, (len(jpg) >> 8) & 0xFF]) + jpg + bytes([0x80])

        app = create_mobile_flask_app(lambda: EspClient("127.0.0.1"))
        client = app.test_client()

        with patch.object(
            EspClient,
            "scan_page_raw",
            return_value=(pkt, "150,150,2,209,40,60,0,;area=40x60;mode=CGRAY;comp=JPEG"),
        ):
            r1 = client.get("/api/scan?mode=color&dpi=150&append=0")
            self.assertEqual(r1.status_code, 200)
            self.assertEqual(r1.headers.get("X-Scan-Pages"), "1")

            r2 = client.get("/api/scan?mode=color&dpi=150&append=1")
            self.assertEqual(r2.status_code, 200)
            self.assertEqual(r2.headers.get("X-Scan-Pages"), "2")

        rp = client.get("/api/scan/pages")
        self.assertEqual(rp.get_json()["count"], 2)

        rpdf = client.get("/api/scan/last.pdf?bright=10&contr=5")
        self.assertEqual(rpdf.status_code, 200)
        doc = pdfium.PdfDocument(rpdf.data)
        self.assertEqual(len(doc), 2)
        doc.close()

        rd = client.post("/api/scan/delete/0")
        self.assertEqual(rd.get_json()["count"], 1)

        rc = client.post("/api/scan/clear")
        self.assertEqual(rc.get_json()["count"], 0)

    def test_brscan3_mfc7340_planar_rgb_decode(self):
        # 4x2 MFC-7340 3-byte standard planar RGB: 1 blank line (0x00) + 1 RGB triplet (0x44=R, 0x48=G, 0x4C=B)
        r_ch = bytes([200, 10, 20, 30])
        g_ch = bytes([150, 40, 50, 60])
        b_ch = bytes([100, 70, 80, 90])
        triplet = (
            bytes([0x44, 4, 0]) + r_ch +
            bytes([0x48, 4, 0]) + g_ch +
            bytes([0x4C, 4, 0]) + b_ch
        )
        raw = bytes([0x00]) + triplet + bytes([0x80])
        img = decode_brother_scan_stream(raw, "150,150,1,209,4,0,0;area=4x2;mode=CGRAY;comp=RLENGTH", mode_hint="color")
        self.assertEqual(img.size, (4, 2))
        self.assertEqual(img.getpixel((0, 0)), (255, 255, 255))
        self.assertEqual(img.getpixel((0, 1)), (200, 150, 100))
        self.assertEqual(img.getpixel((1, 1)), (10, 40, 70))


if __name__ == "__main__":
    unittest.main()

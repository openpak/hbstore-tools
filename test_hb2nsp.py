#!/usr/bin/env python3
"""Unit tests for hb2nsp.py NRO filtering and packaging helpers (no keys or network needed)."""
import io
import os
import tempfile
import unittest
import unittest.mock
import urllib.error
import zipfile

import hb2nsp


class TestNROPackaging(unittest.TestCase):
    def test_is_valid_nro_binary(self):
        self.assertTrue(hb2nsp.is_valid_nro_binary("switch/JKSV/JKSV.nro"))
        self.assertTrue(hb2nsp.is_valid_nro_binary("switch/app.NRO"))
        for bad in [
            "joyvibe.nro",
            "/switch/app.nro",
            "switch/app/app.bin",
            "atmosphere/contents/app.nro",
            "switch/.openpak-store/nro/app.nro",
            "switch/../joyvibe.nro",
        ]:
            self.assertFalse(hb2nsp.is_valid_nro_binary(bad), f"expected {bad!r} to be rejected")

    def test_get_retries_transient_504(self):
        calls = {"n": 0}

        class FakeResp(io.BytesIO):
            def __enter__(self):
                return self

            def __exit__(self, *a):
                return False

        def fake_urlopen(req, timeout=None):
            calls["n"] += 1
            if calls["n"] < 2:
                raise urllib.error.HTTPError(req.full_url, 504, "Gateway Timeout", {}, None)
            return FakeResp(b"ok-bytes")

        with unittest.mock.patch("urllib.request.urlopen", side_effect=fake_urlopen), \
             unittest.mock.patch("time.sleep") as mock_sleep:
            data = hb2nsp.get("https://example.invalid/pkg.zip")
        self.assertEqual(data, b"ok-bytes")
        self.assertEqual(calls["n"], 2)
        self.assertEqual(mock_sleep.call_count, 1)

    def test_safe_sd_path_blocks_system_and_traversal(self):
        self.assertEqual(hb2nsp.safe_sd_path("switch/JKSV/JKSV.nro"), "switch/JKSV/JKSV.nro")
        self.assertEqual(hb2nsp.safe_sd_path("retroarch/cores/snes.nro"), "retroarch/cores/snes.nro")
        for bad in [
            "",
            "/switch/a.nro",
            "../switch/a.nro",
            "switch/../atmosphere/x",
            "switch\\app\\app.nro",
            "atmosphere/contents/0100/exefs.nsp",
            "Atmosphere/hosts/default.txt",
            "bootloader/hekate_ipl.ini",
            "sept/payload.bin",
            "emuMMC/RAW1/x",
            "Nintendo/Contents/x",
            "hbmenu.nro",
            "payload.bin",
            "info.json",
            "manifest.install",
            "switch/.openpak-store/nro/01fe.manifest",
        ]:
            self.assertIsNone(hb2nsp.safe_sd_path(bad), f"expected {bad!r} to be rejected")

    def test_build_nro_zip_filters_and_parses_manifest(self):
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "src.zip")
            dst = os.path.join(d, "dst.nro.zip")
            nro_bytes = b"\x00" * 0x10 + b"NRO0" + b"\x00" * 0x40
            with zipfile.ZipFile(src, "w") as z:
                z.writestr("switch/demo/demo.nro", nro_bytes)
                z.writestr("switch/demo/config.ini", b"k=v\n")
                z.writestr("atmosphere/contents/evil/exefs.nsp", b"bad")
                z.writestr("bootloader/ini/evil.ini", b"bad")
                z.writestr("hbmenu.nro", nro_bytes)
                z.writestr("info.json", b"{}")
                z.writestr("manifest.install", "U: switch/demo/demo.nro\nG: /switch/demo/config.ini\nG: atmosphere/evil\n")

            preserve, count = hb2nsp.build_nro_zip(src, dst, "switch/demo/demo.nro")
            self.assertEqual(count, 2)
            self.assertEqual(preserve, ["switch/demo/config.ini"])
            with zipfile.ZipFile(dst) as z:
                self.assertEqual(z.namelist(), ["switch/demo/config.ini", "switch/demo/demo.nro"])
                self.assertEqual(z.read("switch/demo/demo.nro"), nro_bytes)

    def test_stripped_system_runtime_paths_detects_sysmodules_and_patches(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            z.writestr("switch/sys-clk-manager.nro", b"nro")
            z.writestr("atmosphere/README.txt", b"docs only")
            z.writestr("atmosphere/contents/00FF0000636C6BFF/exefs.nsp", b"sysmod")
            z.writestr("Atmosphere/Contents/00FF0000636C6BFF/flags/boot2.flag", b"")
            z.writestr("atmosphere/kips/custom.kip", b"kip")
            z.writestr("atmosphere/exefs_patches/mod/abc.ips", b"ips")
        buf.seek(0)
        with zipfile.ZipFile(buf) as z:
            hits = hb2nsp.stripped_system_runtime_paths(z)
        self.assertEqual(hits, [
            "Atmosphere/Contents/00FF0000636C6BFF/flags/boot2.flag",
            "atmosphere/contents/00FF0000636C6BFF/exefs.nsp",
            "atmosphere/exefs_patches/mod/abc.ips",
            "atmosphere/kips/custom.kip",
        ])

    def test_stripped_system_runtime_paths_allows_readme_only(self):
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as z:
            z.writestr("switch/app/app.nro", b"nro")
            z.writestr("atmosphere/README.txt", b"docs only")
        buf.seek(0)
        with zipfile.ZipFile(buf) as z:
            self.assertEqual(hb2nsp.stripped_system_runtime_paths(z), [])

    def test_build_rejects_sysmodule_package(self):
        self.assertIn("sys-clk", hb2nsp.EXCLUDE)
        self.assertIn("uLaunch", hb2nsp.EXCLUDE)
        self.assertIn("ldn_mitm", hb2nsp.EXCLUDE)
        self.assertIn("syscon1x2024", hb2nsp.EXCLUDE)
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "sys-clk.zip")
            with zipfile.ZipFile(src, "w") as z:
                z.writestr("switch/sys-clk-manager.nro", b"\x00" * 0x10 + b"NRO0" + b"\x00" * 0x40)
                z.writestr("atmosphere/contents/00FF0000636C6BFF/exefs.nsp", b"sysmod")
                z.writestr("atmosphere/contents/00FF0000636C6BFF/flags/boot2.flag", b"")
            repo = [{"name": "sys-clk", "binary": "/switch/sys-clk-manager.nro", "title": "sys-clk"}]
            with unittest.mock.patch.object(hb2nsp, "WORK", d):
                with self.assertRaises(SystemExit) as ctx:
                    hb2nsp.build("sys-clk", repo, zsrc=src)
            self.assertIn("requires stripped system files", str(ctx.exception))


if __name__ == "__main__":
    unittest.main()

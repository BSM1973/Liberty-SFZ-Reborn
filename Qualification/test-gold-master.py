#!/usr/bin/env python3
import importlib.util
import pathlib
import struct
import tempfile
from argparse import Namespace
import json
import unittest
import xml.etree.ElementTree as ET

spec = importlib.util.spec_from_file_location("gate", pathlib.Path(__file__).with_name("gold-master.py"))
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)


class GateTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = pathlib.Path(self.temp.name) / "report.xml"
        self.root = ET.Element("testsuite", tests=str(len(gate.REQUIRED)), failures="0", skipped="0")
        for name in sorted(gate.REQUIRED):
            ET.SubElement(self.root, "testcase", name=name, status="run")

    def check(self, platform="Windows"):
        ET.ElementTree(self.root).write(self.path)
        return gate.check_report(self.path, platform)

    def test_windows(self):
        self.assertEqual(len(self.check()), 65)

    def test_mac_requires_au(self):
        with self.assertRaises(ValueError):
            self.check("macOS")
        ET.SubElement(self.root, "testcase", name="LibraryAU", status="run")
        self.root.set("tests", "66")
        self.assertEqual(len(self.check("macOS")), 66)

    def test_missing(self):
        self.root.remove(self.root[0])
        self.root.set("tests", "64")
        with self.assertRaises(ValueError):
            self.check()

    def test_failed(self):
        ET.SubElement(self.root[0], "failure")
        with self.assertRaises(ValueError):
            self.check()

    def test_error(self):
        ET.SubElement(self.root[0], "error")
        with self.assertRaises(ValueError):
            self.check()

    def test_skipped(self):
        ET.SubElement(self.root[0], "skipped")
        with self.assertRaises(ValueError):
            self.check()

    def test_notrun(self):
        self.root[0].set("status", "notrun")
        with self.assertRaises(ValueError):
            self.check()

    def test_duplicate(self):
        self.root[1].set("name", self.root[0].get("name"))
        with self.assertRaises(ValueError):
            self.check()

    def test_count(self):
        self.root.set("tests", "0")
        with self.assertRaises(ValueError):
            self.check()

    def test_failed_summary(self):
        self.root.set("failures", "1")
        with self.assertRaises(ValueError):
            self.check()

    def test_unknown_platform(self):
        with self.assertRaises(ValueError):
            self.check("Linux")

    def test_full_windows_evidence(self):
        self.check()
        base = pathlib.Path(self.temp.name)
        release = base / "release"
        module = release / "VST3" / "Liberty SFZ Reborn.vst3" / "Contents" / "x86_64-win" / "Liberty SFZ Reborn.vst3"
        app = release / "Standalone" / "Liberty SFZ Reborn.exe"
        header = bytearray(128)
        header[:2] = b"MZ"
        struct.pack_into("<I", header, 0x3c, 64)
        header[64:68] = b"PE\0\0"
        struct.pack_into("<H", header, 68, 0x8664)
        for p in (module, app):
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(header)
        installers = base / "installers"
        installers.mkdir()
        (installers / f"Liberty-SFZ-Reborn-{gate.VERSION}-Windows-x64-Setup.exe").write_bytes(b"fixture")
        args = Namespace(junit=self.path, platform="Windows", architecture="X64",
                         commit="a"*40, version=gate.VERSION, run_id="1", run_attempt="1",
                         release=release, installers=installers, output=base / "output")
        gate.qualification(args)
        result = json.loads((args.output / "qualification.json").read_text())
        self.assertEqual(result["physical_daw"], "not_qualified")
        self.assertEqual(result["distribution"], "test_only")
        self.assertEqual(result["tests"]["passed"], 65)
        self.assertEqual(len(result["binaries"]), 2)
        args.architecture = "ARM64"
        with self.assertRaises(ValueError):
            gate.qualification(args)
        args.architecture = "X64"
        struct.pack_into("<H", header, 68, 0x14c)
        app.write_bytes(header)
        with self.assertRaises(ValueError):
            gate.qualification(args)

    def test_pe(self):
        p = pathlib.Path(self.temp.name) / "fixture.exe"
        header = bytearray(128)
        header[:2] = b"MZ"
        struct.pack_into("<I", header, 0x3c, 64)
        header[64:68] = b"PE\0\0"
        struct.pack_into("<H", header, 68, 0x8664)
        p.write_bytes(header)
        self.assertEqual(gate.pe_machine(p), 0x8664)
        self.assertEqual(gate.digest(p)["bytes"], 128)
        p.write_bytes(b"")
        with self.assertRaises(ValueError):
            gate.digest(p)


if __name__ == "__main__":
    unittest.main()

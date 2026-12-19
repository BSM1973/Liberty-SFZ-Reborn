#!/usr/bin/env python3
"""Fail-closed software qualification. Never certifies physical DAW testing."""
import argparse
import hashlib
import json
import pathlib
import plistlib
import re
import shutil
import struct
import subprocess
import xml.etree.ElementTree as ET

VERSION = "0.11.1"
# Frozen stock-catalogue regression inventory (Windows: 65, macOS: 66).
REQUIRED = frozenset("""
Advanced Articulation ArticulationAutomation ArticulationManager
ArticulationRegression ArticulationUI AudioStatus AudioStatusUI Audition
AuditionUI CombinedRelink CombinedRelinkUI DawArticulationExport Engine
ExpressionMap FactoryCatalogue Fx GlassKeys Granular KeyboardMidi KeyboardSwitch
KeyboardUI Keyswitch KeyswitchEditor KeyswitchRecall Layers LibraryHostChanges
LibraryRecall LibrarySearchUI LibraryUI LoopOverviewUI LoopSeam MacroRecall
MacroUI Macros Master MasterUI Midi Modulation ModulationUI MultiArticulation
MultiArticulationRecall OutputMeter Performance PerformanceUI Play PlayUI
PlaybackLoop PortableExample PortablePreset PresetIdentity Recall RegionBrowserUI
RegionSource RegionSourceUI RelinkFolder RelinkFolderUI RelinkRecall RelinkUI
SampleLab SampleRelink SampleRelinkUI StreamedSampleRelink Streaming VST3Host
""".split())


def require(condition, message):
    if not condition:
        raise ValueError(message)


def expected(platform):
    require(platform in ("macOS", "Windows"), "Unsupported qualification platform")
    return REQUIRED | ({"LibraryAU"} if platform == "macOS" else set())


def check_report(path, platform):
    root = ET.parse(path).getroot()
    require(root.tag in ("testsuite", "testsuites"), "Not a JUnit report")
    suites = list(root.iter("testsuite"))
    rows = list(root.iter("testcase"))
    require(suites and rows, "Empty test report")
    for suite in suites + ([root] if root.tag == "testsuites" else []):
        for attr in ("failures", "errors", "disabled", "skipped"):
            require(int(suite.get(attr, "0")) == 0, f"JUnit {attr} is nonzero")
        if "tests" in suite.attrib:
            require(int(suite.get("tests")) == len(list(suite.iter("testcase"))),
                    "Inconsistent JUnit test count")
    names = set()
    for row in rows:
        name = row.get("name")
        require(name and name not in names, f"Missing or duplicate test: {name}")
        require(row.get("status", "run") == "run", f"Test not run: {name}")
        require(not any(row.find(tag) is not None for tag in
                        ("failure", "error", "skipped", "disabled")),
                f"Test not passed: {name}")
        names.add(name)
    missing = expected(platform) - names
    require(not missing, "Required tests missing: " + ", ".join(sorted(missing)))
    return sorted(names)


def digest(path):
    require(path.is_file() and path.stat().st_size > 0, f"Missing file: {path}")
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(chunk)
    return {"name": path.name, "bytes": path.stat().st_size, "sha256": sha.hexdigest()}


def pe_machine(path):
    with path.open("rb") as f:
        require(f.read(2) == b"MZ", f"Invalid PE executable: {path}")
        f.seek(0x3c)
        offset = struct.unpack("<I", f.read(4))[0]
        f.seek(offset)
        require(f.read(4) == b"PE\0\0", f"Invalid PE signature: {path}")
        return struct.unpack("<H", f.read(2))[0]


def verify_binaries(release, platform):
    result = []
    name = "Liberty SFZ Reborn"
    if platform == "macOS":
        for fmt, suffix in (("AU", "component"), ("VST3", "vst3"), ("Standalone", "app")):
            bundle = release / fmt / f"{name}.{suffix}" / "Contents"
            with (bundle / "Info.plist").open("rb") as f:
                info = plistlib.load(f)
            require(info.get("CFBundleShortVersionString") == VERSION, f"{fmt}: wrong version")
            executable = bundle / "MacOS" / info["CFBundleExecutable"]
            archs = subprocess.check_output(["/usr/bin/lipo", "-archs", str(executable)], text=True).split()
            require("arm64" in archs, f"{fmt}: missing arm64")
            result.append({"format": fmt, "architectures": archs, **digest(executable)})
    else:
        bundle = release / "VST3" / f"{name}.vst3"
        modules = [p for p in bundle.rglob("*.vst3") if p.is_file()]
        require(len(modules) == 1, "Expected exactly one VST3 module")
        for fmt, executable in (("VST3", modules[0]), ("Standalone", release / "Standalone" / f"{name}.exe")):
            require(pe_machine(executable) == 0x8664, f"{fmt}: not x64 PE")
            result.append({"format": fmt, "architectures": ["x64"], **digest(executable)})
    return result


def qualification(args):
    targets = {"macOS": "ARM64", "Windows": "X64"}
    require(targets.get(args.platform) == args.architecture, "Wrong runner architecture")
    require(re.fullmatch(r"[a-f0-9]{40}", args.commit) is not None, "Invalid source commit")
    require(args.version == VERSION, "Wrong master candidate version")
    names = check_report(args.junit, args.platform)
    suffix = "macOS.pkg" if args.platform == "macOS" else "Windows-x64-Setup.exe"
    installer = args.installers / f"Liberty-SFZ-Reborn-{VERSION}-{suffix}"
    result = {
        "version": VERSION, "source_commit": args.commit,
        "platform": args.platform, "runner_architecture": args.architecture,
        "run_id": args.run_id, "run_attempt": args.run_attempt,
        "automated_gate": "passed", "physical_daw": "not_qualified",
        "distribution": "test_only", "notarization": "not_requested",
        "tests": {"passed": len(names), "required": len(expected(args.platform)),
                  "names": names, "junit": digest(args.junit)},
        "binaries": verify_binaries(args.release, args.platform),
        "installer": digest(installer),
    }
    args.output.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(args.junit, args.output / "ctest.xml")
    (args.output / "qualification.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"PASS: {len(names)} automated tests, {args.platform} binaries and installer verified. Physical DAW pending.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--junit", type=pathlib.Path, required=True)
    parser.add_argument("--platform", required=True)
    parser.add_argument("--architecture", required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--run-attempt", required=True)
    parser.add_argument("--release", type=pathlib.Path, required=True)
    parser.add_argument("--installers", type=pathlib.Path, required=True)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args()
    qualification(args)


if __name__ == "__main__":
    main()

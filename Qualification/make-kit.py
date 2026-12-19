#!/usr/bin/env python3
"""Deterministic, dependency-free physical DAW test kit. No installation changes."""
import argparse
import hashlib
import pathlib
import struct
import zipfile

PPQN = 480
BPM = 120
BAR = 4 * PPQN
# The stock Articulations.sfz uses MIDI 36 (Soft), 38 (Bright).
# Slots are deliberately sparse; MIDI controller values are literal, not scaled.
CASES = [(1, 36, "Soft"), (16, 38, "Bright"),
         (1, 36, "Soft"), (16, 38, "Bright")]


def vlq(value):
    out = [value & 127]
    while value >> 7:
        value >>= 7
        out.append((value & 127) | 128)
    return bytes(reversed(out))


def midi_events(mode):
    rows = [(0, b"\xff\x51\x03\x07\xa1\x20"),
            (0, b"\xff\x58\x04\x04\x02\x18\x08")]
    for i, (slot, key, label) in enumerate(CASES):
        start = i * 2 * BAR
        marker = f"{i+1} {label}".encode("ascii")
        rows.append((start, b"\xff\x06" + vlq(len(marker)) + marker))
        if mode in ("keyswitch", "silence"):
            rows.extend([(start, bytes((0x90, key, 100))),
                         (start + PPQN // 4, bytes((0x80, key, 0)))])
        if mode in ("cc", "silence"):
            rows.append((start + PPQN // 2, bytes((0xb0, 22, slot))))
        if mode != "silence":
            for j, note in enumerate((60, 64, 67)):
                tick = start + (j + 1) * PPQN
                rows.extend([(tick, bytes((0x90, note, 100))),
                             (tick + PPQN // 2, bytes((0x80, note, 0)))])
    rows.append((len(CASES) * 2 * BAR, b"\xff\x2f\x00"))
    return sorted(rows, key=lambda row: row[0])


def make_midi(mode):
    body = bytearray()
    last = 0
    for tick, event in midi_events(mode):
        body += vlq(tick - last) + event
        last = tick
    return (b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQN)
            + b"MTrk" + struct.pack(">I", len(body)) + body)


def read_midi(data):
    """Independent structural reader for the generated SMF (no running status)."""
    assert data[:14] == b"MThd" + struct.pack(">IHHH", 6, 0, 1, PPQN)
    assert data[14:18] == b"MTrk"
    assert struct.unpack_from(">I", data, 18)[0] == len(data) - 22
    pos = 22
    tick = 0
    rows = []

    def read_vlq():
        nonlocal pos
        value = 0
        for _ in range(4):
            byte = data[pos]
            pos += 1
            value = (value << 7) | (byte & 127)
            if byte < 128:
                return value
        raise ValueError("Invalid VLQ")

    while pos < len(data):
        tick += read_vlq()
        start = pos
        status = data[pos]
        pos += 1
        if status == 0xff:
            kind = data[pos]
            pos += 1
            size = read_vlq()
            pos += size
            if kind == 0x2f:
                assert size == 0 and pos == len(data)
        else:
            assert status in (0x80, 0x90, 0xb0)
            assert all(v < 128 for v in data[pos:pos+2])
            pos += 2
        rows.append((tick, data[start:pos]))
    assert rows[-1] == (8 * BAR, b"\xff\x2f\x00")
    return rows


def validate(files):
    keys, cc, silence = (read_midi(files[name]) for name in
                          ("01-Keyswitch.mid", "02-CC22.mid", "03-Controle-Silence.mid"))
    musical = lambda rows: [(t, e) for t, e in rows if e[0] in (0x80, 0x90) and e[1] >= 60]
    assert musical(keys) == musical(cc) and len(musical(keys)) == 24
    assert not musical(silence)
    cc_events = [(t, e[1], e[2]) for t, e in cc if e[0] == 0xb0]
    assert cc_events == [(i*2*BAR+PPQN//2, 22, slot)
                         for i, (slot, _, _) in enumerate(CASES)]
    assert [(t, e[1]) for t, e in keys if e[0] == 0x90 and e[1] < 60] == [
        (i*2*BAR, key) for i, (_, key, _) in enumerate(CASES)]
    assert all(t < 8 * BAR for t, _ in musical(keys))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args()
    files = {"01-Keyswitch.mid": make_midi("keyswitch"),
             "02-CC22.mid": make_midi("cc"),
             "03-Controle-Silence.mid": make_midi("silence")}
    validate(files)
    here = pathlib.Path(__file__).parent
    files["LISEZ-MOI.md"] = (here / "LISEZ-MOI.md").read_bytes()
    # Report is intentionally empty: no physical result can be inferred from CI.
    report = "DAW;Version DAW;OS;Format;Fréquence;Buffer;Keyswitch;CC22;Silence;Automatisation;Rappel;Export DAW;Multi-groupes;Observations\n"
    report += "\n".join(f"{host};;{os};{fmt}" + ";"*10 for host, os, fmt in
                         [("Logic Pro","macOS","AU"),("Bitwig Studio","macOS","VST3"),
                          ("Cubase","Windows","VST3"),("REAPER","macOS","VST3")]) + "\n"
    files["RESULTATS.csv"] = b"\xef\xbb\xbf" + report.encode("utf-8")
    files["SHA256.txt"] = "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\n"
                                   for name, data in sorted(files.items())).encode("ascii")
    args.output.mkdir(parents=True, exist_ok=True)
    archive = args.output / "Liberty-SFZ-Reborn-v0.11.1-DAW-Qualification.zip"
    with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, data)
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        validate({name: z.read(name) for name in files if name.endswith(".mid")})
    print(f"PASS: three verified SMF files, empty physical report, {archive}")


if __name__ == "__main__":
    main()

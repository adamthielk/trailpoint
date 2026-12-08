#!/usr/bin/env python3
"""python3 tools_local/study/test_text_to_deck.py -- stdlib only."""

import pathlib
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent

with tempfile.TemporaryDirectory() as tmp:
    tsv = pathlib.Path(tmp) / "d.tsv"
    tsv.write_text("# comment\nClove hitch\tAdjustable hitch\tLoad the spine\n\nPrusik\tGrabs both ways\n", encoding="utf-8")
    out = pathlib.Path(tmp) / "deck"
    subprocess.run([sys.executable, str(HERE / "text_to_deck.py"), str(tsv), "--name", "T", "--out", str(out)], check=True, capture_output=True)
    deck = (out / "deck.dat").read_bytes()
    assert deck[:8] == b"XSTUDYD\0"
    version, fields, _flags, count = struct.unpack_from("<HBBI", deck, 8)
    assert (version, fields, count) == (3, 8, 2), (version, fields, count)
    assert (out / "cards.dat").stat().st_size == 2 * 32
    assert b"Clove hitch" in deck and b"Load the spine" in deck
    bad = pathlib.Path(tmp) / "bad.tsv"
    bad.write_text("only a headword\n", encoding="utf-8")
    r = subprocess.run([sys.executable, str(HERE / "text_to_deck.py"), str(bad), "--name", "T", "--out", str(out)], capture_output=True)
    assert r.returncode != 0
print("ok")

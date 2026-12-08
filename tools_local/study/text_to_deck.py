#!/usr/bin/env python3
"""Build an SD-card study deck from a plain TSV, no Anki needed.

    python3 tools_local/study/text_to_deck.py decks/knots.tsv --name "Knots" --out /Volumes/SD/study/knots

Each non-blank, non-# line is: headword <TAB> meaning [<TAB> extra]. The
headword is the short front (drawn large), meaning is the answer, extra goes
in the sentence slot under it. Every card starts new, so FSRS runs on Anki's
defaults. Writes the same files anki_to_deck.py does.
"""

import argparse
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import anki_to_deck as a  # noqa: E402


def read_tsv(path):
    rows = []
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 2 or not parts[0].strip() or not parts[1].strip():
            sys.exit(f"{path}:{n}: want headword<TAB>meaning[<TAB>extra]")
        rows.append([p.strip() for p in parts[:3]] + [""] * (3 - len(parts[:3])))
    return rows


def notes_from(rows):
    notes = []
    for i, (head, meaning, extra) in enumerate(rows):
        fields = [""] * len(a.DEVICE_FIELDS)
        fields[a.FIELD_ORDER.index("headword")] = head
        fields[a.FIELD_ORDER.index("meaning")] = meaning
        fields[a.FIELD_ORDER.index("sentence")] = extra
        # ids 1..N: no Anki id exists, and 0 would mean "trust position only".
        notes.append(a.make_note(i + 1, "Basic", fields, (0, 0), None, 0, 0, 0, 0, 0, 0, 0, 0))
    return notes


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("tsv", type=pathlib.Path)
    ap.add_argument("--name", required=True)
    ap.add_argument("--out", required=True, type=pathlib.Path)
    args = ap.parse_args()

    notes = notes_from(read_tsv(args.tsv))
    if not notes:
        sys.exit(f"{args.tsv}: no cards")
    args.out.mkdir(parents=True, exist_ok=True)
    crt = int(time.time()) // 86400 * 86400
    a.enforce_note_budget(notes)
    a.write_deck(notes, args.out / "deck.dat")
    a.write_cards(notes, args.out / "cards.dat", crt, 4, [1.0, 10.0], [10.0])
    a.write_meta(args.out / "meta.dat", args.name, {"learnSteps": [1.0, 10.0], "relearnSteps": [10.0]}, crt, 4)
    (args.out / "revlog.dat").touch()
    a.write_glyphs(notes, args.out)
    print(f"deck '{args.name}': {len(notes)} cards -> {args.out}")


if __name__ == "__main__":
    main()

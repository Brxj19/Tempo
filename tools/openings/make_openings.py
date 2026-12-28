#!/usr/bin/env python3
"""Turns the opening list of Lichess into src/pgn/opening_names.inc.

The list is https://github.com/lichess-org/chess-openings (CC0). Put a.tsv to e.tsv in one folder and run:
    pip install chess
    python3 tools/openings/make_openings.py FOLDER > src/pgn/opening_names.inc
"""

import csv
import io
import pathlib
import sys

import chess.pgn


def main() -> None:
    folder = pathlib.Path(sys.argv[1])
    print("// Made by tools/openings/make_openings.py from https://github.com/lichess-org/chess-openings (CC0).")
    lines = []
    for letter in "abcde":
        with open(folder / f"{letter}.tsv", encoding="utf-8", newline="") as file:
            for row in csv.DictReader(file, delimiter="\t", quoting=csv.QUOTE_NONE):
                game = chess.pgn.read_game(io.StringIO(row["pgn"]))
                assert not game.errors, row
                moves = "".join(move.uci() for move in game.mainline_moves())
                name = row["name"].replace("\\", "\\\\").replace('"', '\\"')
                lines.append((moves, row["eco"], name))
    # Lines that begin alike stand together, so that Tempo plays each shared move only once.
    for moves, eco, name in sorted(lines):
        print(f'{{"{eco}", "{name}", "{moves}"}},')


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Tests of the terminal app, run in a pseudo-terminal. Needs only Python 3.

    ctest -R TerminalApp                                  after building Tempo
    python3 tests/test_tui.py BUILD_DIR [TEST_NAME ...]   one test, or a few
    TEMPO_TUI_TEST_ENGINE=/path/to/engine ...             with a real UCI engine instead of the mock engine
"""

import base64
import fcntl
import json
import os
import pty
import re
import select
import signal
import struct
import sys
import tempfile
import termios
import time
import unittest
import zlib
from pathlib import Path

BUILD = Path(sys.argv.pop(1) if len(sys.argv) > 1 else "build").resolve()
TUI = str(BUILD / "tempo_tui")
MOCK_ENGINE = str(BUILD / "tempo_mock_engine")
REAL_ENGINE = os.environ.get("TEMPO_TUI_TEST_ENGINE")


def engine_entry(name, path, *arguments):
    """An engine as the desktop app writes it to engines.json."""
    return {
        "name": name, "executablePath": path, "protocol": "uci", "arguments": list(arguments),
        "workingDirectory": str(Path(path).parent),
    }  # fmt: skip


def player(name="Mock"):
    return engine_entry(name, REAL_ENGINE) if REAL_ENGINE else engine_entry(name, MOCK_ENGINE, "uci", "interactive")


class Window:
    """Runs the full screen app in a pseudo-terminal and keeps what it shows."""

    def __init__(self, *arguments, engines=None, width=100, height=32, **environment):
        # a home of its own, so that the tests never see or change the settings of the person who runs them
        self.home = tempfile.TemporaryDirectory()
        home = Path(self.home.name)
        self.engine_list = home / ("Library/Preferences" if sys.platform == "darwin" else ".config/OpenAI") / "engines.json"
        self.engine_list.parent.mkdir(parents=True)
        self.engine_list.write_text(engines if isinstance(engines, str) else json.dumps([player()] if engines is None else engines))
        self.grid = {}
        self.width, self.height = width, height
        self.x = self.y = 0
        self.style = {"fore": None, "back": None, "bold": False}
        self.unread = b""
        self.everything = b""
        self.images = []
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            environment = {
                **os.environ, "HOME": self.home.name, "XDG_CONFIG_HOME": str(home / ".config"), "TERM": "xterm-256color",
                "COLORTERM": "truecolor", "TEMPO_IMAGES": "off", **environment,
            }  # fmt: skip
            time.sleep(0.1)  # until the size below is set
            os.execve(TUI, [TUI, *arguments], environment)
        self.resize(width, height)

    def resize(self, width, height):
        self.width, self.height = width, height
        self.grid = {}
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))

    def read(self, seconds):
        """Take in what arrives. False when the app has ended."""
        end = time.monotonic() + seconds
        while True:
            if not select.select([self.fd], [], [], max(0, end - time.monotonic()))[0]:
                return True
            try:
                data = os.read(self.fd, 65536)
            except OSError:
                data = b""
            if not data:
                return False
            self.everything += data
            self.unread += data
            self.interpret()

    def interpret(self):
        token = re.compile(rb"\x1b\[([?0-9;]*)([a-zA-Z])|([\x00-\x1a\x1c-\x7f]|[\xc0-\xff][\x80-\xbf]+)")
        # images: what the app sends for them (kitty, iTerm2, sixel) ends with ESC \ or BEL
        parts = re.split(rb"(\x1b_G.*?\x1b\\|\x1b\]1337;.*?\x07|\x1bP.*?\x1b\\)", self.unread, flags=re.S)
        if len(parts) > 1:
            self.images += parts[1::2]
            self.unread = b"".join(parts[0::2])
        at = 0
        while match := token.match(self.unread, at):
            # the last character may still miss some bytes
            if match.group(3) and match.end() == len(self.unread) and match.group(3)[0] >= 0xC0:
                lead = match.group(3)[0]
                if len(match.group(3)) < (4 if lead >= 0xF0 else 3 if lead >= 0xE0 else 2):
                    break
            at = match.end()
            if match.group(3):
                character = match.group(3).decode()
                if character != "\ufe0e":
                    self.grid[self.x, self.y] = (character, dict(self.style))
                    self.x += 1
                continue
            values = match.group(1).decode()
            if match.group(2) == b"H":
                self.y, self.x = (int(value) - 1 for value in values.split(";"))
            elif match.group(2) == b"m":
                parts = values.split(";")
                if parts[0] in ("38", "48"):
                    self.style["fore" if parts[0] == "38" else "back"] = tuple(parts[1:])
                elif parts[0] in ("1", "22"):
                    self.style["bold"] = parts[0] == "1"
        self.unread = self.unread[at:]

    def text(self):
        return "\n".join("".join(self.grid.get((x, y), " ")[0] for x in range(self.width)).rstrip() for y in range(self.height))

    def wait(self, wanted, seconds=30):
        check = wanted if callable(wanted) else lambda: wanted in self.text()
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if check():
                return
            if not self.read(0.05):
                break
        if not check():
            raise AssertionError(f"never saw {wanted!r}:\n{self.text()}")

    def type(self, *keys):
        for key in keys:
            os.write(self.fd, key.encode())
            self.read(0.06)

    def click(self, x, y):
        self.type(f"\x1b[<0;{x + 1};{y + 1}M", f"\x1b[<0;{x + 1};{y + 1}m")

    def click_text(self, text):
        for y, line in enumerate(self.text().split("\n")):
            if text in line:
                return self.click(line.index(text), y)
        raise AssertionError(f"{text!r} is not shown:\n{self.text()}")

    def square(self, name, flipped=False):
        """Middle of a square, found from the labels around the board."""
        lines = self.text().split("\n")
        files = "h g f e d c b a" if flipped else "a b c d e f g h"
        y, line = next((y, line) for y, line in enumerate(lines) if " ".join(line[30:].split()).endswith(files))
        x = line.index(name[0], line.index(files[0] + " ", 30))
        start = line.index(files[0] + " ", 30)
        labels = [(re.search(r"[1-8]", lines[row][start - 8 : start]), row) for row in range(y)]
        ranks = {found.group(): row for found, row in labels if found}
        return x, ranks[name[1]]

    def click_square(self, name, flipped=False):
        self.click(*self.square(name, flipped))

    def piece(self, name):
        return self.grid[self.square(name)][0]

    def wait_for_end(self, seconds=10):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.read(0.02)
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            if pid:
                self.pid = 0
                return os.waitstatus_to_exitcode(status)
        raise AssertionError("the app did not end:\n" + self.text())

    def close(self):
        if self.pid:
            os.kill(self.pid, signal.SIGKILL)
            os.waitpid(self.pid, 0)
        os.close(self.fd)
        self.home.cleanup()


class FullScreen(unittest.TestCase):
    def open(self, *arguments, **options):
        window = Window(*arguments, **options)
        self.addCleanup(window.close)
        window.wait("ENGINE")
        return window

    def start_game(self, window, side=0, level=0):
        """side: 0 White, 1 Black, 2 random, 3 both. level: 0 to 6"""
        window.type("n", *["\x1b[C"] * side, "\x1b[B", *["\x1b[D"] * 7, *["\x1b[C"] * level, "\r")

    def test_play_with_the_mouse_undo_and_quit(self):
        window = self.open()
        self.start_game(window)
        window.wait("Your move")
        window.click_square("e2")
        self.assertEqual(window.grid[window.square("e4")][0], "●")
        window.click_square("e4")
        window.wait("2/2")
        window.wait("Your move")
        self.assertEqual(window.piece("e4"), "♟")
        self.assertEqual(window.piece("e2"), " ")
        window.type("u")
        window.wait("0/0")
        self.assertEqual(window.piece("e2"), "♟")
        window.type("q")
        self.assertEqual(window.wait_for_end(), 0)
        # the terminal is left as it was found
        self.assertTrue(window.everything.endswith(b"\x1b[?25h\x1b[?1049l"))

    def test_play_with_the_keyboard(self):
        window = self.open()
        self.start_game(window, side=3)
        # the cursor starts on e2: show it, pick the pawn, go up twice
        window.type("\x1b[A", "\r", "\x1b[A", "\x1b[A", "\r")
        window.wait("1/1")
        window.type("m", "c5", "\r")
        window.wait("2/2")
        window.type("m", "Ke3", "\r")
        window.wait("not a legal move")
        window.type("\x1b")
        window.wait(lambda: "not a legal move" not in window.text())
        window.type("q")
        window.wait("not saved")
        window.type("q")
        self.assertEqual(window.wait_for_end(), 0)

    def test_computer_opens_when_you_are_black(self):
        window = self.open()
        self.start_game(window, side=1)
        window.wait("1/1")
        window.wait("Your move")
        window.click_square("e7", flipped=True)
        window.click_square("e5", flipped=True)
        window.wait("3/3")

    def test_promotion_and_checkmate(self):
        window = self.open()
        window.type("p", "7k/P7/6K1/8/8/8/8/8 w - - 0 1", "\r")
        window.wait("White to move")
        window.click_square("a7")
        window.click_square("a8")
        window.wait("Turn the pawn into a")
        window.click_text("Rook")
        window.wait("White wins by checkmate")
        self.assertEqual(window.piece("a8"), "♜")
        window.type("u")
        window.wait("0/0")
        window.type("m", "a8=N", "\r")
        window.wait("a8=N")
        window.wait("no side can checkmate")

    def test_analysis_and_replaced_moves(self):
        window = self.open()
        window.type("2")
        for move in ["e4", "e5", "Nf3"]:
            window.type("m", move, "\r")
        window.wait("3/3")
        window.wait(lambda: re.search(r"analysing", window.text()) and re.search(r"depth \d", window.text()))
        window.wait("2... ")
        window.type("[", "[")
        window.wait("Move 1 of 3")
        window.type("m", "c5", "\r")
        window.wait("2/2")
        window.wait("later moves were replaced")
        window.type("u")
        window.wait("1/3")
        window.type("]")
        window.wait("2/3")

    def test_hint_and_level(self):
        window = self.open()
        window.type("h")
        window.wait("Hint: ")
        window.type("+")
        window.wait("Level 6")
        window.type("-", "-")
        window.wait("Level 4")

    def test_review_save_and_open(self):
        window = self.open()
        window.type("2")
        for move in ["e4", "e5", "Nf3", "Nc6", "Bb5", "a6", "Ba4", "Nf6", "O-O", "Be7", "Re1", "b5"]:
            window.type("m", move, "\r")
        window.wait("12/12")
        window.type("v")
        window.wait("reviewing")
        window.type("\x1b")
        window.wait("stopped")
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "short.pgn")
            Path(path).write_text("1. f3 e5 2. g4 Qh4# 0-1\n")
            window.type("o", path, "\r")
            window.wait("0/4")
            window.type("v")
            window.wait("The review is done")
            window.wait("g4??")
            window.click_text("g4??")
            window.wait("g4 was a blunder, better was")
            window.type("s", "\x15", path, "\r")
            window.wait("This file exists")
            self.assertNotIn("Tempo game", Path(path).read_text())
            window.type("\r")
            window.wait("Saved to")
            self.assertRegex(Path(path).read_text(), r"1\. f3 e5 2\. g4 Qh4# 0-1")
            window.type("o", "\x15", "/nowhere.pgn", "\r")
            window.wait("can't read /nowhere.pgn")

    def test_commands_and_help(self):
        window = self.open()
        window.type("\x10", "flip")
        window.wait("No command")
        window.type("\x15", "turn the")
        window.wait("Turn the board around")
        window.type("\r")
        window.wait(lambda: "Commands ─" not in window.text())
        window.square("e2", flipped=True)
        window.type("?")
        window.wait("The mouse works everywhere too")
        window.type("\x1b")
        before = window.grid[0, 5][1]["back"]
        window.type("t")
        window.wait("Catppuccin Mocha")
        self.assertNotEqual(window.grid[0, 5][1]["back"], before)

    def check_png(self, data, transparent):
        self.assertTrue(data.startswith(b"\x89PNG\r\n\x1a\n"))
        chunks, at = {}, 8
        while at < len(data):
            length = int.from_bytes(data[at : at + 4], "big")
            kind, content = data[at + 4 : at + 8], data[at + 8 : at + 8 + length]
            self.assertEqual(zlib.crc32(kind + content), int.from_bytes(data[at + 8 + length : at + 12 + length], "big"))
            chunks[kind] = content
            at += length + 12
        width, height = struct.unpack(">II", chunks[b"IHDR"][:8])
        self.assertEqual(len(zlib.decompress(chunks[b"IDAT"])), (width + 1) * height)
        self.assertEqual(b"tRNS" in chunks, transparent)

    def test_piece_images_for_kitty(self):
        window = self.open(TEMPO_IMAGES="kitty")
        window.wait(lambda: sum(b"a=p" in image for image in window.images) == 32)
        # each of the 12 pieces is sent once, in parts of at most 4096 characters
        starts = [i for i, image in enumerate(window.images) if b"a=t" in image]
        self.assertEqual(len(starts), 12)
        data = b""
        for image in window.images[starts[0] :]:
            control, part = image[3:-2].split(b";")
            self.assertLessEqual(len(part), 4096)
            data += part
            if b"m=0" in control:
                break
        self.check_png(base64.b64decode(data), transparent=True)
        self.assertEqual(window.piece("e2"), " ")

        # a move takes one image away and puts one down
        window.images.clear()
        window.type("2", "m", "e4", "\r")
        window.wait("1/1")
        self.assertTrue(any(b"a=d,d=i,i=80," in image for image in window.images))  # 80 is "P"
        self.assertFalse(any(b"a=t" in image for image in window.images))
        # "b" shows characters instead
        window.type("b")
        window.wait(lambda: window.piece("e4") == "♟")
        window.type("q", "q")
        self.assertEqual(window.wait_for_end(), 0)
        self.assertIn(b"a=d,d=A", window.images[-1])

    def test_piece_images_for_iterm(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="iTerm.app")
        window.wait(lambda: len(window.images) == 32)
        control, data = window.images[0][:-1].split(b":")
        self.assertIn(b"width=7;height=3;", control)
        data = base64.b64decode(data)
        self.assertIn(b"size=%d;" % len(data), control)
        self.check_png(data, transparent=False)
        # images replace characters, so the squares are written again without them
        window.type("b")
        window.wait(lambda: window.piece("e1") == "♚")

    def test_asks_the_terminal_for_images(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="ghostty", LC_TERMINAL="", TMUX_PANE="")
        if "TMUX" in os.environ:
            self.skipTest("tmux passes no images on")
        self.assertIn(b"a=q", window.images[0])
        self.assertEqual(window.piece("e1"), "♚")
        window.type("\x1b_Gi=31;OK\x1b\\")
        window.wait(lambda: sum(b"a=p" in image for image in window.images) == 32)

    def test_piece_images_in_vscode(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="vscode", LC_TERMINAL="")
        if "TMUX" in os.environ:
            self.skipTest("tmux passes no images on")
        self.assertEqual(window.images, [])  # not asked about kitty images, which it shows only once each
        window.type("\x1b[?62;4;9;22c")
        window.wait(lambda: sum(b"]1337;File=" in image for image in window.images) == 32)

    def test_vscode_with_images_turned_off(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="vscode", LC_TERMINAL="", width=130)
        if "TMUX" in os.environ:
            self.skipTest("tmux passes no images on")
        window.type("\x1b[?1;2c")
        window.wait("turn on terminal.integrated.enableImages")
        self.assertEqual(window.images, [])

    def test_piece_images_as_sixel(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="", LC_TERMINAL="")
        if "TMUX" in os.environ:
            self.skipTest("tmux passes no images on")
        window.type("\x1b[6;18;9t", "\x1b[?62;4c")
        sixels = lambda: [image for image in window.images if image.startswith(b"\x1bP")]
        window.wait(lambda: len(sixels()) == 32)
        for image in sixels():
            # 7 x 3 characters of 9 x 18 dots, in rows of 6 dots that never leave the square
            self.assertTrue(image.startswith(b'\x1bP0;1;0q"1;1;63;54#'))
            rows = image[:-2].split(b'"', 1)[1].split(b"-")
            self.assertEqual(len(rows), 9)
            for line in b"-".join(rows[1:]).replace(b"-", b"$").split(b"$"):
                drawn = re.sub(rb"!(\d+)(.)", lambda match: match.group(2) * int(match.group(1)), re.sub(rb"#\d+", b"", line))
                self.assertLessEqual(len(drawn), 63)
        # a dialog makes the board darker, which wipes the pieces away: they are drawn again, and once more after it
        window.images.clear()
        window.type("m")
        window.wait(lambda: len(sixels()) > 10)
        window.images.clear()
        window.type("\x1b")
        window.wait(lambda: len(sixels()) == 32)

    def test_pieces_keep_their_color(self):
        """Some terminals recolor text that is hard to read, so white pieces need a white tile."""
        for width, height in [(70, 24), (80, 24), (100, 32), (160, 48)]:
            with self.subTest(width=width):
                window = self.open(width=width, height=height)
                tiles = {name: window.grid[window.square(name)][1] for name in ("a1", "b1", "a8", "b8")}
                for name, style in tiles.items():
                    white = ("2", "255", "255", "255")
                    self.assertEqual(style["back" if name[1] == "1" else "fore"], white)
                self.assertEqual(tiles["a1"], {**tiles["b1"]})

    def test_no_images_in_apple_terminal(self):
        window = self.open(TEMPO_IMAGES="", TERM_PROGRAM="Apple_Terminal", LC_TERMINAL="")
        window.type("b")
        window.wait("This terminal can't show pictures")
        self.assertEqual(window.images, [])
        self.assertEqual(window.piece("e1"), "♚")

    def test_board_grows_with_the_window(self):
        # four rows have no middle for a character, so only pictures use them
        for images, width, height, rows in [
            ("off", 80, 24, 2), ("off", 100, 32, 3), ("off", 120, 40, 3), ("off", 160, 48, 5),
            ("kitty", 80, 24, 2), ("kitty", 120, 40, 4), ("kitty", 150, 40, 4), ("kitty", 160, 48, 5),
        ]:  # fmt: skip
            with self.subTest(images=images, width=width):
                window = self.open(width=width, height=height, TEMPO_IMAGES=images)
                self.assertEqual(window.square("e1")[1] - window.square("e2")[1], rows)

    def test_pasted_text_is_no_shortcut(self):
        window = self.open()
        window.type("\x1b[200~quit\x1b[201~")
        window.type("p", "\x1b[200~8/8/8/4k3/8/8/4P3/4K3 w - - 0 1\n\x1b[201~", "\r")
        window.wait("White to move")
        self.assertEqual(window.piece("e5"), "♚")

    def test_window_sizes(self):
        window = self.open(width=160, height=45)
        for width, height in [(120, 32), (80, 24), (60, 20), (50, 18), (100, 12), (20, 5), (1, 1), (200, 60)]:
            window.resize(width, height)
            window.wait("Please make" [:width] if width < 40 or height < 15 else "a", 10)
            window.type("?", "\x1b", "n", "\x1b", "\x10", "\x1b")
            window.read(0.1)
        window.wait("ENGINE")

    def test_engine_problems(self):
        for problem, mode in [("Engine process exited unexpectedly", "crash_after_go"), ("Invalid UCI bestmove", "garbage_search")]:
            with self.subTest(mode=mode):
                window = self.open(engines=[engine_entry("Broken", MOCK_ENGINE, "uci", mode)])
                window.type("m", "e4", "\r")
                window.wait(problem)
                window.wait("not running")
                window.type("q", "q")
                self.assertEqual(window.wait_for_end(), 0)

    def test_without_an_engine(self):
        window = self.open(engines=[], PATH="/nowhere")
        window.type("m", "e4", "\r")
        window.wait("No chess engine is chosen yet")
        # two people can still play
        self.start_game(window, side=3)
        window.type("m", "e4", "\r", "m", "e5", "\r")
        window.wait("2/2")

    def test_engine_from_the_command_line(self):
        window = self.open("--engine", MOCK_ENGINE, engines=[])
        window.wait("You - tempo_mock_engine")
        window.type("m", "Nf3", "\r")
        window.wait("Malformed UCI PV")  # without arguments it always wants to play e2e4 e7e5

    @unittest.skipIf(sys.platform == "darwin", "macOS keeps the last engine outside the test's own home")
    def test_choose_and_add_an_engine(self):
        window = self.open(engines=[player("First"), {**player("Old"), "protocol": "cecp"}, player("Second")])
        window.wait("You - First")
        window.type("e")
        window.wait("Add an engine...")
        self.assertNotIn("Old", window.text())
        window.type("\x1b[B", "\r")
        window.wait("You - Second")
        window.type("m", "e4", "\r")
        window.wait("2/2")
        window.type("e")
        window.click_text("Add an engine...")
        window.wait("Path of a UCI engine")
        window.type("/nowhere/engine", "\r")
        window.wait("There is no file /nowhere/engine")
        added = Path(window.home.name, "added")
        added.write_text(f'#!/bin/sh\nexec "{MOCK_ENGINE}" uci interactive\n')
        added.chmod(0o755)
        window.type("\x15", "~/added", "\r")
        window.wait("You - added")
        names = [engine["name"] for engine in json.loads(window.engine_list.read_text())]
        self.assertEqual(names, ["First", "Old", "Second", "added"])
        # remembered for the next time
        window.type("m", "d4", "\r")
        window.wait("4/4")

    def test_a_broken_engine_list_is_never_replaced(self):
        window = self.open(engines="{ not a list", width=140, PATH="/nowhere")
        window.wait("The engine list can't be read")
        window.type("e", "\r", MOCK_ENGINE, "\r")
        window.wait("The engine list can't be read: Invalid")
        window.read(0.2)
        self.assertEqual(window.engine_list.read_text(), "{ not a list")

    def test_leaves_cleanly_when_asked_to_stop(self):
        window = self.open()
        window.type("2")
        window.wait("analysing")
        os.kill(window.pid, signal.SIGTERM)
        self.assertEqual(window.wait_for_end(), 0)
        self.assertTrue(window.everything.endswith(b"\x1b[?1049l"))


if __name__ == "__main__":
    unittest.main(verbosity=2)

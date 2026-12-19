# SPDX-License-Identifier: AGPL-3.0-only
"""Independent PILOT frontend and real native artifact qualification."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent


class CompilerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.work = Path(cls.temp.name)
        cls.frontend = cls.work / "frontend"
        subprocess.run(shlex.split(os.environ.get("CXX", "c++")) +
                       ["-std=c++20", "-Wall", "-Wextra", "-Werror", "-pedantic",
                        str(ROOT / "main.cpp"), "-o", str(cls.frontend)], check=True, timeout=45)

    def emit(self, source):
        path = self.work / "source.pilot"
        path.write_bytes(source.encode("utf-8"))
        return subprocess.run([str(self.frontend), str(path)], capture_output=True,
                              text=True, timeout=5)

    def native(self, source, expected, status=0):
        result = self.emit(source)
        self.assertEqual(result.returncode, 0, result.stderr)
        c = self.work / "generated.c"
        exe = self.work / "generated"
        c.write_text(result.stdout)
        subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                       ["-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                        str(c), "-o", str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=5)
        self.assertEqual(run.returncode, status, run.stderr)
        self.assertEqual(run.stdout, expected)
        self.assertEqual(run.stderr, "")
        return run

    def test_t_empty(self):
        self.native('T:\nE:\n', "\n")

    def test_t_literal(self):
        self.native('T: Hello, World\nE:\n', "Hello, World\n")

    def test_t_spaces_preserved(self):
        self.native('T:   spaces   \nE:\n', "spaces\n")

    def test_r_ignored(self):
        self.native('R: this is a remark\nT: after remark\nE:\n', "after remark\n")

    def test_case_insensitive(self):
        self.native('t: lowercase\ne:\n', "lowercase\n")
        self.native('T: MixedCase\nE:\n', "MixedCase\n")

    def test_valid_programs(self):
        # Test 1: Simple T and E
        self.native('T: start\nE:\n', "start\n")
        # Test 2: Multiple T statements
        self.native('T: line one\nT: line two\nE:\n', "line one\nline two\n")
        # Test 3: R between T and E
        self.native('T: before\nR: comment\nT: after\nE:\n', "before\nafter\n")

    def test_invalid_commands(self):
        bad = ["10 PRINT 1", "J: LABEL", "A:$NAME", "M: MATCH", "C: COMPUTE",
               "U: SUBROUTINE", "GOTO 20", "IF 1 THEN 2", "T junk", "R junk",
               "E junk", "T: $NAME\nE:\n", "T: #NAME\nE:\n", "T: café\nE:\n", "T: x\x00y\nE:\n", "E: text\n", "T: text\nJ: skip\nE:\n", "T: text\nT: more\nJ: skip\nE:\n"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_trailing_after_end(self):
        # Statement after E: should fail
        bad = ["T: before\nE:\nT: after\n", "R: comment\nE:\nT: junk\n"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_missing_end(self):
        # Missing E: should fail
        bad = ["T: no end\n", "R: no end\n"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_escapes_crlf_and_punctuation(self):
        self.native('T: a "quote" \\ 123 ??!\r\n\r\nE:\r\n', 'a "quote" \\ 123 ??!\n')
        self.native('  t:  42 !  \nE:\n', '42 !\n')
        self.native('E:\n', '')

    def test_forward_jumps(self):
        self.native("T: start\nJ: SECOND\nT: skip\n*SECOND\nT: landed\nE:\n", "start\nlanded\n")
        self.native("J: EndLabel\nJ: EndLabel\nT: skip\n*EndLabel\nT: ok\nE:\n", "ok\n")
        self.native("J: ONE\n*ONE\nJ: TWO\nT: skip\n*TWO\nE:\n", "")

    def test_invalid_jumps(self):
        for source in ("J: MISSING\nE:\n", "J: a\n*A\nE:\n", "*A\n*A\nE:\n",
                       "*A\nJ: A\nE:\n", "J: A1\n*A\nE:\n",
                       "JY: A\n*A\nE:\n", "J: A\nT: $NAME\n*A\nE:\n",
                       "E:\n*A\n", "J: A\nJ: MISSING\n*A\nE:\n"):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_size_limit(self):
        result = self.emit('T: ' + "x" * (1024 * 1024) + "\nE:\n")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()

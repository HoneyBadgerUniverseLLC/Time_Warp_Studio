# SPDX-License-Identifier: AGPL-3.0-only
"""Independent REXX frontend and real native artifact qualification."""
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
        path = self.work / "source.rexx"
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

    def test_empty(self):
        self.native('', '')

    def test_say_literal(self):
        self.native('SAY "Hello, World!"\n', "Hello, World!\n")

    def test_say_single_quotes(self):
        self.native("SAY 'Time Warp'\n", "Time Warp\n")

    def test_say_mixed_case(self):
        self.native('say "lowercase"\n', "lowercase\n")
        self.native('Say "MixedCase"\n', "MixedCase\n")
        self.native('SAY "UPPERCASE"\n', "UPPERCASE\n")

    def test_say_spaces_preserved(self):
        self.native('SAY "  spaces   "\n', "  spaces   \n")
        self.native("SAY 'a \"quote\" b'\n", 'a "quote" b\n')

    def test_say_punctuation(self):
        self.native('SAY "123 ??!"\n', "123 ??!\n")
        self.native('SAY "!@#$%^&*()"\n', "!@#$%^&*()\n")

    def test_crlf_handling(self):
        self.native('SAY "test"\r\n', "test\n")
        self.native('SAY "test"\r\n\r\n', "test\n")

    def test_trim_spaces_outside_literal(self):
        self.native('  SAY "trimmed"  \n', "trimmed\n")
        result = self.emit('\tSAY "tabbed"\t\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_invalid_no_say(self):
        bad = ["PRINT 'hello'", "LET x = 1", "x = 5", "DO i = 1 TO 3", "IF 1 THEN 2"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_no_quotes(self):
        bad = ['SAY hello', 'SAY 123', 'SAY']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_doubled_quotes(self):
        bad = ['SAY "hello""', 'SAY ""hello""']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_trailing_token(self):
        bad = ['SAY "hello" extra', 'SAY "hello";', 'SAY "hello" 123']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_control_bytes(self):
        bad = ['SAY "x\x00y"', 'SAY "café"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_non_ascii(self):
        bad = ['SAY "日本語"', 'SAY "émoji"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_multiple_say(self):
        self.native('SAY "first"\nSAY "second"\n', "first\nsecond\n")

    def test_empty_lines_ignored(self):
        self.native('SAY "a"\n\nSAY "b"\n', "a\nb\n")

    def test_size_limit(self):
        result = self.emit('SAY "' + "x" * (1024 * 1024) + '"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()

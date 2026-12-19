# SPDX-License-Identifier: AGPL-3.0-only
"""Independent Scheme frontend and real native artifact qualification."""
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
        path = self.work / "source.scm"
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

    def reject(self, source):
        r = self.emit(source)
        self.assertNotEqual(r.returncode, 0)
        self.assertEqual(r.stdout, "")
        self.assertTrue(r.stderr)

    def test_empty(self):
        self.native("", "")
        self.native(" \r\n\n", "")

    def test_display_integer_positive(self):
        self.native("(display 42) (newline)", "42\n")

    def test_display_integer_negative(self):
        self.native("(display -3) (newline)", "-3\n")

    def test_display_string_literal(self):
        self.native('(display "Hello") (newline)', "Hello\n")

    def test_display_spaces_preserved(self):
        self.native('(display "  hi  ") (newline)', "  hi  \n")

    def test_display_empty_string(self):
        self.native('(display "") (newline)', "\n")

    def test_display_punctuation(self):
        self.native('(display "123 ?!@#$%^&*()") (newline)', "123 ?!@#$%^&*()\n")

    def test_crlf_handling(self):
        self.native('(display "test") (newline)\r\n', "test\n")

    def test_trim_spaces_outside_literal(self):
        self.native('  (display   "trimmed"  )   (newline)  \n', "trimmed\n")
        self.reject('\t(display "tabbed") (newline)')

    def test_invalid_no_display(self):
        for source in ('(print "hello") (newline)', "(newline)", "(DISPLAY 1) (newline)"):
            with self.subTest(source=source):
                self.reject(source)

    def test_invalid_argument(self):
        for source in ("(display hello) (newline)", "(display) (newline)", "(display 'a) (newline)"):
            with self.subTest(source=source):
                self.reject(source)

    def test_invalid_doubled_quotes(self):
        self.reject('(display "hello"") (newline)')
        self.reject('(display ""hello"") (newline)')

    def test_invalid_trailing_token(self):
        for source in ('(display "hello" extra) (newline)', '(display "hello") (newline) extra'):
            with self.subTest(source=source):
                self.reject(source)

    def test_invalid_control_bytes(self):
        self.reject('(display "x\x00y") (newline)')
        self.reject('(display "x\ty") (newline)')

    def test_invalid_non_ascii(self):
        self.reject('(display "日本語") (newline)')

    def test_multiple_display(self):
        self.native('(display "first") (newline)\n(display "second") (newline)', "first\nsecond\n")

    def test_empty_lines_ignored(self):
        self.native('(display "a") (newline)\n\n(display "b") (newline)', "a\nb\n")

    def test_integer_min_max(self):
        self.native("(display -32768) (newline)\n(display 32767) (newline)", "-32768\n32767\n")

    def test_integer_out_of_range(self):
        for operand in ("32768", "-32769", "9" * 1000):
            self.reject(f"(display {operand}) (newline)")

    def test_invalid_number_format(self):
        for operand in ("12a", "1.5", "-", "+1"):
            self.reject(f"(display {operand}) (newline)")

    def test_invalid_missing_closing_paren(self):
        self.reject('(display "hello" (newline)')
        self.reject('(display "hello") (newline')

    def test_invalid_extra_forms(self):
        self.reject('(display "hello") (newline) (display "world") (newline)')

    def test_size_limit(self):
        self.native(" " * (1024 * 1024), "")
        self.reject(" " * (1024 * 1024 + 1))

    def test_unsupported_escape(self):
        self.reject('(display "a\\b") (newline)')

    def test_missing_newline(self):
        self.reject('(display "hello")')
        self.reject('(display "hello")\n(newline)')

    def test_late_invalid_no_partial(self):
        self.reject('(display "valid") (newline)\n(display 32768) (newline)')

    def test_unsupported_expression(self):
        self.reject("(display (+ 2 3)) (newline)")


if __name__ == "__main__":
    unittest.main()

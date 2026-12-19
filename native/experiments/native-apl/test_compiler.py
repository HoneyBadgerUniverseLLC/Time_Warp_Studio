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

    def reject(self, source):
        result = self.emit(source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertTrue(result.stderr)

    def test_empty(self):
        self.native("", "")
        self.native(" \r\n\n", "")

    def test_scalar(self):
        self.native("42", "42\n")

    def test_zero(self):
        self.native("0", "0\n")

    def test_negative_ascii(self):
        self.native("-3", "¯3\n")

    def test_negative_overbar(self):
        self.native("¯3", "¯3\n")

    def test_literal_bounds(self):
        self.native("32767\n-32768\n¯32768", "32767\n¯32768\n¯32768\n")

    def test_addition(self):
        self.native("2+3", "5\n")

    def test_subtraction(self):
        self.native("2-3\n3-2", "¯1\n1\n")

    def test_monadic_minus(self):
        self.native("-2+3\n-2-3", "¯5\n1\n")

    def test_overbar_literal_precedence(self):
        self.native("¯2+3\n¯2-3", "1\n¯5\n")

    def test_rhs_negation(self):
        self.native("2--3\n2 + -3\n2-¯3", "5\n¯1\n5\n")

    def test_times(self):
        self.native("2 TIMES 3\n2 times 3", "6\n6\n")

    def test_times_unicode(self):
        self.native("2×3\n2 × ¯3", "6\n¯6\n")

    def test_wide_arithmetic(self):
        self.native("32767+32767\n32767 TIMES 32767\n32767 TIMES ¯32768",
                    "65534\n1073676289\n¯1073709056\n")

    def test_crlf(self):
        self.native("2+3\r\n4-2\r\n", "5\n2\n")

    def test_space_padding(self):
        self.native("  2 + 3  \n", "5\n")

    def test_leading_zero(self):
        self.native("001", "1\n")

    def test_vectors_and_scalar_extension(self):
        self.native("1 2 3\n1 2 3 + 10\n10 + 1 2 3", "1 2 3\n11 12 13\n11 12 13\n")
        self.native("1 2 3 + 4 5 6\n1 2 3 × 4 5 6", "5 7 9\n4 10 18\n")
        self.native("1 2 3 - 4 5 6\n4 5 6 - 1 2 3", "¯3 ¯3 ¯3\n3 3 3\n")
        self.native("10 - 1 2\n1 2 - 10\n1 2 3 TIMES 4", "9 8\n¯9 ¯8\n4 8 12\n")
        result = self.emit("1 2 3 + 4")
        self.assertIn("const long long a[3]", result.stdout)
        self.assertIn("for (size_t i", result.stdout)

    def test_vector_signs_and_mixed_lines(self):
        self.native("2+3\n1 ¯2 3\n-1 2 + 3 4\n1 2 + -3 4\n4-2",
                    "5\n1 ¯2 3\n¯4 ¯6\n¯2 ¯2\n2\n")
        self.native("1 -2 3\n-32768 1\n1 2 + ¯3 4", "¯1 ¯2\n¯32768 ¯1\n¯2 6\n")
        self.native("32767 32767 + 1 1\n¯32768 ¯32768 × ¯32768", "32768 32768\n1073741824 1073741824\n")

    def test_vector_errors_and_bounds(self):
        for source in ("1 2 3 + 4 5", "1 2 +", "1 2 + 3 4 + 5", "1 32768",
                       "1 2 ¯", "1 2 * 3", "1 2\n3 4 + 5 6 7", "1 2 3x",
                       " ".join(["1"] * 1025)):
            with self.subTest(source=source):
                self.reject(source)
        self.native(" ".join(["1"] * 1024), " ".join(["1"] * 1024)+"\n")

    def test_chained_rejected(self):
        for source in ("1+2+3", "1+2 TIMES 3", "4-3-2"):
            with self.subTest(source=source):
                self.reject(source)

    def test_other_operations_rejected(self):
        for source in ("2*3", "2/3", "IOTA 5", "2 RHO 1", "2 + +3"):
            with self.subTest(source=source):
                self.reject(source)

    def test_truncated_rejected(self):
        for source in ("-", "¯", "2+", "2 TIMES", "2 TIMES ", "2×"):
            with self.subTest(source=source):
                self.reject(source)

    def test_numeric_range(self):
        for source in ("32768", "-32769", "¯32769", "1+32768", "9" * 1000):
            with self.subTest(source=source):
                self.reject(source)

    def test_nonascii_and_control(self):
        for source in ("é", "1\x002", "1\t+2", "1~2", "日本語"):
            with self.subTest(source=source):
                self.reject(source)

    def test_late_error_no_partial(self):
        self.reject("2+3\n1 2 + 3 4 5")

    def test_source_limit(self):
        self.native(" " * (1024 * 1024), "")
        self.reject(" " * (1024 * 1024 + 1))


if __name__ == "__main__":
    unittest.main()

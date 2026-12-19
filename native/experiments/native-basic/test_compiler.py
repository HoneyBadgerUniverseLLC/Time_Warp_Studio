# SPDX-License-Identifier: AGPL-3.0-only
"""Independent frontend and real native artifact qualification."""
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
        path = self.work / "source.bas"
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
        if status:
            self.assertIn("integer overflow", run.stderr)
        else:
            self.assertEqual(run.stderr, "")
        return run

    def test_native_text(self):
        self.native('10 PRINT "Hello, TransWarp!"\n20 END\n', "Hello, TransWarp!\n")

    def test_variables_and_operations(self):
        self.native("10 LET A=8\n20 LET B=A-3\n30 LET A=B+2\n40 PRINT A\n50 PRINT B\n60 END\n",
                    "7\n5\n")

    def test_min_max(self):
        self.native("10 PRINT -9223372036854775808\n20 PRINT 9223372036854775807\n30 END\n",
                    "-9223372036854775808\n9223372036854775807\n")

    def test_text_escaping(self):
        self.native('10 PRINT "C:\\temp %d \\\\ } // #"\n20 PRINT ""\n30 END\n',
                    "C:\\temp %d \\\\ } // #\n\n")

    def test_case_and_crlf(self):
        self.native("10 rem comment\r\n20 let A=2\r\n30 print a\r\n40 end\r\n", "2\n")

    def test_empty_and_unused(self):
        self.native("10 LET A=1\n20 END\n", "")
        self.native("10 END\n", "")

    def test_overflow(self):
        for expression in ("9223372036854775807+1", "-9223372036854775808-1",
                           "-9223372036854775808+-1", "9223372036854775807--1"):
            with self.subTest(expression=expression):
                self.native(f"10 PRINT {expression}\n20 END\n", "", 1)

    def test_invalid_no_partial_C(self):
        bad = ["10 PRINT 1", "10 GOTO 20\n20 END", "10 PRINT Z\n20 END",
               "10 LET A=A\n20 END", "10 END extra", "10 PRINT 1\n10 END",
               "20 PRINT 1\n10 END", "10 PRINT 1\n20 END\n30 PRINT 2",
               "10 PRINT 1*2\n20 END", "10 PRINT 1+2+3\n20 END",
               "10 PRINT 9223372036854775808\n20 END",
               "10 PRINT -9223372036854775809\n20 END",
               '10 PRINT "unterminated\n20 END', "10 PRINT 1 junk\n20 END",
               "10 PRINT 1\n20 Unsupported\n30 END", "0 END", "2147483648 END",
               "10END", "10 LET END=1\n20 END", '10 PRINT "é"\n20 END',
               "10 PRINT 1\x00\n20 END", "10 LET A 1\n20 END", "10 LET A=\n20 END"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_size_limit(self):
        result = self.emit("10 REM " + "x" * (1024 * 1024) + "\n20 END\n")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()

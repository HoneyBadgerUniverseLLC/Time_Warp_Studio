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
               "E junk", "T: $NAME\nE:\n", "C: #NAME=\nE:\n", "T: café\nE:\n", "T: x\x00y\nE:\n", "E: text\n", "T: text\nJ: skip\nE:\n", "T: text\nT: more\nJ: skip\nE:\n"]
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

    def test_numeric_variables(self):
        # Test basic variable assignment
        self.native('C: #X=5\nT: #X\nE:\n', "5\n")

        # Test arithmetic expression
        self.native('C: #X=2+3\nT: #X\nE:\n', "5\n")

        # Test variable reference in expression
        self.native('C: #X=4\nC: #X=#X+2\nT: #X\nE:\n', "6\n")

        # Test variable interpolation with text
        self.native('C: #X=2\nT: x=#X end\nE:\n', "x=2 end\n")

        # Test undefined variable (should output literal #UNDEFINED)
        self.native('T: #UNDEFINED\nE:\n', "#UNDEFINED\n")

    def test_numeric_range(self):
        # Test valid range
        self.native('C: #X=32767\nT: #X\nE:\n', "32767\n")
        self.native('C: #X=-32768\nT: #X\nE:\n', "-32768\n")

        # Test invalid range (should fail)
        result = self.emit('C: #X=32768\nE:\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_mixed_compute_and_jumps(self):
        # Test that compute statements cannot be mixed with jumps/labels
        result = self.emit('C: #X=5\nJ: LABEL\n*LABEL\nE:\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_numeric_case_boundaries_and_literal_chunks(self):
        self.native('C: #a_1=3\nC: #B=#A_1+2\nT: #b #A_1\nE:\n', "5 3\n")
        self.native('C: #ABC=7\nT: #ABCD #ABC! #ABC_2\nE:\n', "#ABCD 7! #ABC_2\n")
        self.native('T: #X\nC: #X=5\nT: #X#X !#X\nE:\n', "#X\n55 !5\n")

    def test_numeric_invalid_no_partial_c(self):
        for bad in ('C: #X=32768', 'C: #X=-32769', 'C: #X=#UNDEFINED',
                    'C: #X=1+2+3', 'C: #X=1*2', 'C: #X=1/2', 'C: #X=1 junk',
                    'C: #X=99999999999999999999', 'C: #'+'a'*33+'=1',
                    'C: #X=3;system', 'C: X=2'):
            with self.subTest(bad=bad):
                result = self.emit('T: valid\n'+bad+'\nE:\n')
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_numeric_runtime_overflow(self):
        source = "C: #X=32767\n" + "C: #X=#X+#X\n"*18 + "T: #X\nE:\n"
        result = self.emit(source)
        self.assertEqual(result.returncode, 0, result.stderr)
        c = self.work / "overflow.c"
        exe = self.work / "overflow"
        c.write_text(result.stdout)
        subprocess.run(shlex.split(os.environ.get("CC", "cc")) +
                       ["-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                        str(c), "-o", str(exe)], check=True, timeout=30)
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=5)
        self.assertNotEqual(run.returncode, 0)
        self.assertEqual(run.stdout, "")
        self.assertIn("signed 32-bit range", run.stderr)

    def test_generated_native_operations(self):
        result = self.emit('C: #X=3\nC: #X=#X+2\nT: #X\nE:\n')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("long long v0", result.stdout)
        self.assertIn("checked(v0 + 2LL)", result.stdout)

    def test_compute_expressions(self):
        # Test various arithmetic operations
        self.native('C: #A=10\nC: #B=#A+5\nT: #B\nE:\n', "15\n")
        self.native('C: #A=10\nC: #B=#A-3\nT: #B\nE:\n', "7\n")
        self.native('C: #A=4\nC: #B=#A+-2\nT: #B\nE:\n', "2\n")


if __name__ == "__main__":
    unittest.main()

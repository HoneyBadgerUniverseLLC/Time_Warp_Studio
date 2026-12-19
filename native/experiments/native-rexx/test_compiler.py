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
        bad = ["PRINT 'hello'", "LET x = 1", "x = ", "DO i = 1 TO 3", "IF 1 THEN 2"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_no_quotes(self):
        bad = ['SAY hello', 'SAY 123junk', 'SAY']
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

    def test_integer_literals(self):
        self.native('SAY 42\n', "42\n")
        self.native('SAY -3\n', "-3\n")

    def test_variable_assignment(self):
        self.native('x=5\nSAY x\n', "5\n")
        self.native('X=5\nSAY x\n', "5\n")  # case insensitive

    def test_variable_arithmetic(self):
        self.native('x=2\ny=3\nSAY x + y\n', "5\n")
        self.native('x=4\nx=x+2\nSAY x\n', "6\n")

    def test_mixed_expressions(self):
        self.native('x=5\nSAY "Value:"\nSAY x\nSAY "x=y"\n', "Value:\n5\nx=y\n")
        self.native('x=2\ny=3\nSAY x + y\n', "5\n")
        self.native('x=10\ny=5\nSAY x - y\n', "5\n")

    def test_overflow_handling(self):
        self.native("x=32767\nx=x+1\nSAY x\n", "32768\n")
        for start, op in (("32767", "+"), ("-32768", "+")):
            with self.subTest(start=start):
                source = "x=" + start + "\n" + ("x=x" + op + "x\n") * 18 + "SAY x\n"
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

    def test_uninitialized_variable(self):
        result = self.emit('SAY x\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_case_insensitive_names(self):
        self.native('x=5\nSAY X\n', "5\n")
        self.native('AbC=123\nSAY abc\n', "123\n")

    def test_integer_boundaries_and_signed(self):
        self.native("SAY -32768\nSAY 32767\nSAY +3\nSAY 32767--32768\n",
                    "-32768\n32767\n3\n65535\n")

    def test_no_partial_c_and_invalid_grammar(self):
        for bad in ("x=x+1", "x=", "SAY +", "SAY 32768", "SAY -32769",
                    "SAY 1+2+3", "SAY 1*2", "SAY 1 extra",
                    "SAY 1;system", "SAY 'x' || 2", "SAY 99999999999999999999999",
                    "a"*33+"=1", "x y=1", "SAY 4+MISSING", "SAY=5",
                    "SAYMORE=1", "PULLX=2", "ELSEX=1", "FORWARD = 1", "RETURN = 1"):
            with self.subTest(bad=bad):
                result = self.emit("SAY 'valid first'\n" + bad + "\n")
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line 2", result.stderr)

    def test_generated_c_uses_variables_and_arithmetic(self):
        result = self.emit("x=1\ny=2\nSAY x+y\n")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("long long v0", result.stdout)
        self.assertIn("checked(v0 + v1)", result.stdout)

    def test_multiple_assignments(self):
        self.native('x=1\ny=2\nz=x+y\nSAY z\nSAY x\n', "3\n1\n")


if __name__ == "__main__":
    unittest.main()

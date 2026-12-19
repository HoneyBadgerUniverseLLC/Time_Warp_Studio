# SPDX-License-Identifier: AGPL-3.0-only
"""Independent COMAL frontend and real native artifact qualification."""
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
        path = self.work / "source.comal"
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

    def test_print_literal(self):
        self.native('10 PRINT "Hello"\n', "Hello\n")

    def test_print_number(self):
        self.native('10 PRINT 42\n', "42\n")

    def test_print_negative_number(self):
        self.native('10 PRINT -3\n', "-3\n")

    def test_print_addition(self):
        self.native('10 PRINT 2+3\n', "5\n")

    def test_print_subtraction(self):
        self.native('10 PRINT -2 + -3\n', "-5\n")

    def test_print_complex_arithmetic(self):
        self.native('10 PRINT 2 - -3\n', "5\n")

    def test_print_large_numbers(self):
        self.native('10 PRINT -32768 - 32767\n', "-65535\n")
        self.native('10 PRINT 32767+32767\n', "65534\n")

    def test_source_order(self):
        self.native('20 PRINT "TWO"\n10 PRINT "ONE"\n', "TWO\nONE\n")

    def test_preserve_spaces(self):
        self.native('10 PRINT "  hi  "\n', "  hi  \n")

    def test_empty_string(self):
        self.native('10 PRINT ""\n', "\n")

    def test_literal_escaping(self):
        self.native('10 PRINT "a\\b"\n', "a\\b\n")
        self.native('10 PRINT "it\'s fine"\n', "it's fine\n")

    def test_crlf_handling(self):
        self.native('10 PRINT "test"\r\n', "test\n")
        self.native('10 PRINT "test"\r\n\r\n', "test\n")

    def test_trim_spaces_outside_literal(self):
        self.native('  10 PRINT "trimmed"  \n', "trimmed\n")
        result = self.emit('\t10 PRINT "tabbed"\t\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_invalid_no_print(self):
        bad = ["SAY 'hello'", "LET x = 1", "x = 5", "DO i = 1 TO 3", "IF 1 THEN 2"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_no_quotes(self):
        bad = ['10 PRINT hello', '10 PRINT 123abc', '10 PRINT']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_doubled_quotes(self):
        bad = ['10 PRINT "hello""', '10 PRINT ""hello""']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_trailing_token(self):
        bad = ['10 PRINT "hello" extra', '10 PRINT "hello";', '10 PRINT "hello" 123']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_control_bytes(self):
        bad = ['10 PRINT "x\x00y"', '10 PRINT "café"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_non_ascii(self):
        bad = ['10 PRINT "日本語"', '10 PRINT "émoji"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_line_number_range(self):
        # Test line numbers out of range
        bad = ['0 PRINT "hello"', '100000 PRINT "hello"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_missing_separator(self):
        # Test missing space after line number
        bad = ['10PRINT "hello"', '100 PRINT"hello"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_arithmetic_operators(self):
        # Test unsupported operators
        bad = ['10 PRINT 2 * 3', '10 PRINT 2 / 3']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_negative_number_range(self):
        # Test numbers out of range
        bad = ['10 PRINT -32769', '10 PRINT 32768']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_assignments(self):
        self.native("10 X := 2\n20 Y := X+3\n30 PRINT Y\n40 x := Y-1\n50 PRINT X", "5\n4\n")
        self.native("20 COUNT:=3\n10 count := COUNT + 2\n30 PRINT COUNT", "5\n")
        self.native("10 FOO1 := 7\n20 FOO_BAR := FOO1+1\n30 PRINT FOO_BAR\n40 PRINT 1 + FOO1", "8\n8\n")

    def test_assignment_copy_and_operands(self):
        self.native("10 X:= -4\n20 Y:=X\n30 PRINT Y- -3\n40 PRINT 32767+Y", "-1\n32763\n")
        self.native("10 X:=2\n20 X:=X+X\n30 PRINT X\n40 Z:=1", "4\n")
        result = self.emit("10 X:=2\n20 X:=X+X\n30 PRINT X")
        self.assertIn("long long tw_v0", result.stdout)
        self.assertIn("tw_v0 + tw_v0", result.stdout)

    def test_assignment_errors_no_partial_output(self):
        for source in ("10 X = 5", "10 X : 5", "10 X := Y", "10 X:=X+1",
                       "10 X:=2*3", "10 X:=2+3+4", "10 X:=1; puts(1)",
                       "10 X:=32768", "10 X$ := 1", "10 1X:=3", "10 " + "x"*33 + ":=1",
                       "10 X:=2\n20 PRINT unknown", "10 X:=2\n20 PRINT X garbage"):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_runtime_checked_overflow(self):
        for value in (32767, -32768):
            source = f"10 X:={value}\n" + "".join(f"{n*10} X:=X+X\n" for n in range(2,20))
            result = self.emit(source)
            self.assertEqual(result.returncode, 0, result.stderr)
            c = self.work / "overflow.c"
            exe = self.work / "overflow"
            c.write_text(result.stdout)
            subprocess.run(shlex.split(os.environ.get("CC","cc")) +
                           ["-std=c11","-Wall","-Wextra","-Werror","-pedantic",str(c),"-o",str(exe)],
                           check=True, timeout=30)
            run = subprocess.run([str(exe)], capture_output=True,text=True,timeout=5)
            self.assertNotEqual(run.returncode,0)
            self.assertIn("overflow",run.stderr)
            self.assertEqual(run.stdout,"")

    def test_valid_line_numbers(self):
        # Test valid line numbers
        self.native('1 PRINT "one"\n99999 PRINT "max"\n', "one\nmax\n")

    def test_valid_separators(self):
        # Test that mandatory separators work correctly
        self.native('10 PRINT "hello"  \n', "hello\n")
        self.native('10 PRINT 42   \n', "42\n")

    def test_arithmetic_order(self):
        self.native("10 PRINT 2-7\n20 PRINT 7-2", "-5\n5\n")
        result = self.emit("10 PRINT 2+3*4")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_large_malicious_numeric_strings(self):
        # Test very large numeric strings that might overflow
        result = self.emit('10 PRINT ' + "9" * 1000 + '\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_exact_1_mib_limit(self):
        self.native(" " * (1024 * 1024), "")

    def test_over_1_mib_limit(self):
        result = self.emit(" " * (1024 * 1024 + 1))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("source exceeds", result.stderr)
        self.assertEqual(result.stdout, "")

    def test_multiple_prints(self):
        self.native('10 PRINT "first"\n20 PRINT "second"\n', "first\nsecond\n")

    def test_empty_lines_ignored(self):
        self.native('10 PRINT "a"\n\n20 PRINT "b"\n', "a\nb\n")

    def test_whitespace_handling(self):
        self.native('   10 PRINT "test"    \n', "test\n")
        result = self.emit('10\tPRINT 1')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_late_rejection(self):
        result = self.emit('10 PRINT "valid"\n20 PRINT "bad" extra')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_truncated_tokens(self):
        for source in ("10", "10 P", "10 PRINT", "10 PRINT -", "10 PRINT 1+"):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")

    def test_empty(self):
        self.native("", "")
        self.native(" \r\n\n", "")

    def test_literal_bounds(self):
        self.native("10 PRINT -32768\n20 PRINT 32767", "-32768\n32767\n")

    def test_invalid_second_operand(self):
        for source in ("10 PRINT 1+32768", "10 PRINT 1--32769", "10 PRINT 1+2+3"):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()

# SPDX-License-Identifier: AGPL-3.0-only
"""Independent Forth-to-C frontend and real native artifact qualification."""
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
        path = self.work / "source.fth"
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

    def reject(self, source, message):
        result = self.emit(source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn(message, result.stderr)

    def test_basic_print(self):
        self.native("42 . CR", "42 \n")

    def test_numbers_and_print(self):
        self.native("1 2 . .", "2 1 ")

    def test_negative_numbers(self):
        self.native("-5 . CR", "-5 \n")

    def test_arithmetic_add(self):
        self.native("5 3 + .", "8 ")

    def test_arithmetic_sub(self):
        self.native("10 3 - .", "7 ")
        self.native("3 10 - .", "-7 ")

    def test_stack_operations_dup(self):
        self.native("5 DUP . .", "5 5 ")

    def test_stack_operations_drop(self):
        self.native("5 3 DROP .", "5 ")

    def test_stack_operations_swap(self):
        self.native("5 3 SWAP . .", "5 3 ")

    def test_complex_expression(self):
        self.native("10 5 + 2 - . CR", "13 \n")

    def test_multiple_prints(self):
        self.native("1 . 2 . CR 3 . CR", "1 2 \n3 \n")

    def test_cr_and_print(self):
        self.native("CR 42 . CR", "\n42 \n")

    def test_min_max_values(self):
        self.native("-32768 . 32767 . CR", "-32768 32767 \n")
        self.native("32767 1 + . -32768 1 - .", "32768 -32769 ")

    def test_underflow_plus(self):
        self.reject("1 +", "stack underflow")

    def test_underflow_minus(self):
        self.reject("1 -", "stack underflow")

    def test_underflow_print(self):
        self.reject(".", "stack underflow")

    def test_underflow_dup(self):
        self.reject("DUP", "stack underflow")

    def test_underflow_drop(self):
        self.reject("DROP", "stack underflow")

    def test_underflow_swap(self):
        self.reject("1 SWAP", "stack underflow")

    def test_depth_limit(self):
        self.native("1 " * 256 + ".", "1 ")
        self.reject("1 " * 257, "stack depth")
        self.reject("1 " * 256 + "DUP", "stack depth")

    def test_token_limit(self):
        self.native("CR " * 1024, "\n" * 1024)
        self.reject("CR " * 1025, "token count")

    def test_source_size_limit(self):
        self.native(" " * (1024 * 1024), "")
        self.reject(" " * (1024 * 1024 + 1), "source exceeds")

    def test_unsupported_token(self):
        for source in (": WORD UNKNOWN ;", "JUNK", "END", "1 2+", "2.0", "1 . CR WRONG"):
            with self.subTest(source=source):
                self.reject(source, "unsupported token")

    def test_out_of_range_number(self):
        for source in ("32768", "-32769", "9999999999999999999999999"):
            with self.subTest(source=source):
                self.reject(source, "out of range")

    def test_eof_needs_no_end(self):
        self.native("42 .", "42 ")
        self.reject("42 . END", "unsupported token")

    def test_case_insensitive(self):
        self.native("5 DuP 3 sWap dRoP . . cR", "3 5 \n")

    def test_overflow(self):
        self.native("32767 " + "DUP + " * 49 + ".", "", 1)
        self.native("-32768 " + "DUP + " * 49 + ".", "", 1)
        self.native("0 -32768 " + "DUP + " * 48 + "- .", "", 1)

    def test_empty_source(self):
        self.native("", "")
        self.native(" \r\n\t", "")

    def test_only_cr(self):
        self.native("CR CR", "\n\n")

    def test_only_print(self):
        self.reject("1 . .", "stack underflow")

    def test_control_bytes(self):
        for source in ("1\x00 .", "1\x0b .", "é"):
            with self.subTest(source=source):
                self.reject(source, "control byte")

    def test_crlf_and_tab(self):
        self.native("1\t2\r\n+\t.\r\nCR", "3 \n")

    def test_noncommutative_order(self):
        self.native("4 7 SWAP - .", "3 ")

    def test_multiplication(self):
        self.native("2 3 * . CR", "6 \n")
        self.native("5 0 * . CR", "0 \n")
        self.native("-3 4 * . CR", "-12 \n")
        self.native("3 -4 * . CR", "-12 \n")
        self.native("-3 -4 * . CR", "12 \n")

    def test_colon_definitions(self):
        self.native(": SQUARE DUP * ; 4 SQUARE . CR", "16 \n")
        self.native(": TWICE DUP + ; 5 TWICE . CR", "10 \n")
        self.native(": TWICE DUP + ; : FOURX TWICE TWICE ; 3 FOURX . CR", "12 \n")
        self.native(": INC 1 + ; 9 INC . CR", "10 \n")

    def test_case_insensitive_definitions(self):
        self.native(": square dup * ; 4 SQUARE . CR", "16 \n")
        self.native(": Twice DUP + ; 5 TWICE . CR", "10 \n")

    def test_definition_underflow(self):
        self.reject(": WORD + ; 1 WORD", "stack underflow")

    def test_recursive_definitions(self):
        self.reject(": RECURSIVE RECURSIVE ;", "unsupported token")

    def test_duplicate_definitions(self):
        self.reject(": WORD 1 ; : WORD 2 ;", "duplicate definition")

    def test_builtin_redefinition(self):
        self.reject(": + 1 ;", "builtin")

    def test_forward_reference(self):
        self.reject(": USE-FORWARD FORWARD ; : FORWARD 1 ;", "unsupported token")

    def test_multiplication_limits(self):
        minimum = "-32768 " + "DUP + "*48
        self.native(minimum + "1 * . CR", "-9223372036854775808 \n")
        self.native(minimum + "0 * . CR", "0 \n")
        self.native(minimum + "-1 * .", "", 1)
        self.native("-1 " + minimum + "* .", "", 1)
        self.native(minimum + "2 * .", "", 1)
        self.native("2 " + minimum + "* .", "", 1)
        self.native("32767 DUP * DUP * DUP * .", "", 1)

    def test_definitions_bounds_and_repeated_calls(self):
        self.native(": WORD 1 ; WORD . WORD . CR", "1 1 \n")
        self.native(": EMPTY ; EMPTY CR", "\n")
        for source in (": FOO : BAR 1 ; ;", ": FOO 1", ";", ": 123 1 ;", ": "+"A"*33+" 1 ;"):
            result = self.emit("1 . " + source)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, "")
        defs = ": W0 CR ; "
        for i in range(1, 12):
            defs += f": W{i} W{i-1} W{i-1} ; "
        self.reject(defs, "expanded token count")
        self.reject(": WORD " + "CR "*512 + "; WORD WORD WORD", "expanded instruction count")

    def test_nested_definitions(self):
        self.native(": INNER DUP * ; : OUTER INNER 2 + ; 3 OUTER . CR", "11 \n")


if __name__ == "__main__":
    unittest.main()

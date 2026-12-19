# SPDX-License-Identifier: AGPL-3.0-only
"""Independent FOCAL frontend and real native artifact qualification."""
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
        path = self.work / "source.focal"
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

    def test_hello_world(self):
        self.native('01.10 T "Hello"\n', "Hello\n")

    def test_type_command(self):
        self.native('01.10 TYPE "ABC"\n', "ABC\n")

    def test_preserves_spaces(self):
        self.native('01.10 T "  hi  "\n', "  hi  \n")

    def test_empty_string(self):
        self.native('01.10 T ""\n', "\n")

    def test_multiple_lines(self):
        self.native('01.20 T "TWO"\n01.10 T "ONE"\n', "TWO\nONE\n")

    def test_punctuation_octal_escaping(self):
        self.native('01.10 T "123 ??!"\n', "123 ??!\n")
        self.native('01.10 T "!@#$%^&*()"\n', "!@#$%^&*()\n")

    def test_crlf_handling(self):
        self.native('01.10 T "test"\r\n', "test\n")
        self.native('01.10 T "test"\r\n\r\n', "test\n")

    def test_source_order_preserved(self):
        self.native('01.20 T "second"\n01.10 T "first"\n', "second\nfirst\n")

    def test_whitespace_trimmed(self):
        self.native('  01.10 T "trimmed"  \n', "trimmed\n")

    def test_malformed_line_address(self):
        result = self.emit('01.10.10 T "hello"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_missing_separator(self):
        result = self.emit('01.10T "hello"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_junk_before_quotation(self):
        result = self.emit('01.10 T X"hello"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_unclosed_quotes(self):
        result = self.emit('01.10 T "hello\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_extra_quotes(self):
        result = self.emit('01.10 T "hello""\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_incorrect_quoting(self):
        result = self.emit('01.10 T \'hello\'\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_trailing_tokens(self):
        result = self.emit('01.10 T "hello" extra\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_numeric_literal(self):
        self.native('01.10 T 42\n', "42.00\n")
        self.native('01.10 T -3\n', "-3.00\n")
        self.native('01.10 TYPE +3\n', "3.00\n")
        self.native('01.10 T 001\n', "1.00\n")

    def test_arithmetic_addition(self):
        # Test basic addition
        self.native('01.10 T 2+3\n', "5.00\n")

    def test_arithmetic_subtraction(self):
        # Test basic subtraction
        self.native('01.10 T 5-3\n', "2.00\n")

    def test_arithmetic_negative_result(self):
        # Test negative result
        self.native('01.10 T 3-5\n', "-2.00\n")

    def test_arithmetic_zero_result(self):
        # Test zero result
        self.native('01.10 T 5-5\n', "0.00\n")

    def test_arithmetic_negative_operand(self):
        # Test negative operand
        self.native('01.10 T -3+5\n', "2.00\n")

    def test_arithmetic_large_positive(self):
        # Test maximum positive value
        self.native('01.10 T 32767+0\n', "32767.00\n")

    def test_arithmetic_large_negative(self):
        # Test maximum negative value
        self.native('01.10 T -32768+0\n', "-32768.00\n")

    def test_arithmetic_max_sum(self):
        self.native('01.10 T 32767+32767\n', "65534.00\n")
        self.native('01.10 T -32768-32767\n', "-65535.00\n")

    def test_arithmetic_max_difference(self):
        self.native('01.10 T 32767--32768\n', "65535.00\n")
        self.native('01.10 T 2+-3\n', "-1.00\n")

    def test_arithmetic_multiple_statements(self):
        # Test multiple arithmetic statements
        self.native('01.10 T 1+2\n02.10 T 3-1\n', "3.00\n2.00\n")

    def test_arithmetic_mixed_literal_numeric(self):
        # Test mixed literal and numeric output
        self.native('01.10 T "literal"\n02.10 T 42+1\n', "literal\n43.00\n")

    def test_arithmetic_with_spaces(self):
        # Test arithmetic with spaces around operators
        self.native('01.10 T 2 + 3\n', "5.00\n")
        self.native('01.10 T 5 - 2\n', "3.00\n")

    def test_arithmetic_overflow_rejected(self):
        # Test overflow rejection
        result = self.emit('01.10 T 32768+0\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_underflow_rejected(self):
        # Test underflow rejection
        result = self.emit('01.10 T -32769+0\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_invalid_operator_rejected(self):
        # Test invalid operator rejection
        result = self.emit('01.10 T 2*3\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_multiple_operators_rejected(self):
        # Test multiple operators rejection
        result = self.emit('01.10 T 2+3-1\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_suffix_rejected(self):
        # Test suffix rejection
        result = self.emit('01.10 T 2.5+3\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_trailing_tokens_rejected(self):
        # Test trailing tokens rejection
        result = self.emit('01.10 T 2+3 extra\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_arithmetic_malformed_and_no_partial_c(self):
        for operand in ('42junk', '2+', '+', '- 3', '2-(-3)', '2,3',
                        '999999999999999999999999999999', '2+32768', '2--32769'):
            with self.subTest(operand=operand):
                result = self.emit('01.10 T "valid first"\n02.10 T ' + operand + '\n')
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line 2", result.stderr)

    def test_arithmetic_emits_operations(self):
        result = self.emit('01.10 T 2+3\n')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("(long)(2) + (long)(3)", result.stdout)

    def test_other_commands_not_supported(self):
        result = self.emit('01.10 PRINT "hello"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_non_ascii_control_bytes(self):
        result = self.emit('01.10 T "x\x00y"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_non_ascii_chars(self):
        result = self.emit('01.10 T "日本語"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_exact_size_limit(self):
        self.native(" " * (1024 * 1024), "")

    def test_over_limit_rejection(self):
        result = self.emit(" " * (1024 * 1024 + 1))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("source exceeds", result.stderr)
        self.assertEqual(result.stdout, "")

    def test_short_addresses_rejected(self):
        for source in ("0", "01.", "01.1", "01.10", '01.10 T'):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")

    def test_late_error_no_partial_output(self):
        result = self.emit('01.10 T "valid"\n01.20 T junk"invalid"')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_case_insensitive_command(self):
        self.native('01.10 t "lowercase"\n', "lowercase\n")
        self.native('01.10 T "UPPERCASE"\n', "UPPERCASE\n")
        self.native('01.10 Type "MixedCase"\n', "MixedCase\n")

    def test_empty_lines_ignored(self):
        self.native('01.10 T "a"\n\n01.10 T "b"\n', "a\nb\n")

    def test_repeated_address(self):
        self.native('01.10 T "first"\n01.10 T "second"\n', "first\nsecond\n")


if __name__ == "__main__":
    unittest.main()

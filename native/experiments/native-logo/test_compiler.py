# SPDX-License-Identifier: AGPL-3.0-only
"""Independent Logo frontend and real native artifact qualification."""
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
        path = self.work / "source.logo"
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

    def test_blank_lines_ignored(self):
        self.native('\n\n\n', '')

    def test_print_number(self):
        self.native('PRINT 42\n', "42\n")
        self.native('PRINT -3\n', "-3\n")

    def test_literal_limits(self):
        self.native("PRINT 32767\nPRINT -32768", "32767\n-32768\n")

    def test_late_rejection_no_partial_c(self):
        result = self.emit("PRINT 1\nPRINT 2 extra")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_print_sum(self):
        self.native('PRINT SuM 2 3\n', "5\n")
        self.native('PRINT SUM -2 3\n', "1\n")
        self.native('PRINT SUM 2 -3\n', "-1\n")
        self.native('PRINT SUM -2 -3\n', "-5\n")

    def test_print_difference(self):
        self.native('PRINT Difference 2 3\n', "-1\n")
        self.native('PRINT DIFFERENCE -2 3\n', "-5\n")
        self.native('PRINT Difference 2 -3\n', "5\n")
        self.native('PRINT DIFFERENCE -2 -3\n', "1\n")

    def test_print_sum_difference_limits(self):
        # Test with maximum values
        self.native('PRINT SUM 32767 1\n', "32768\n")
        self.native('PRINT DIFFERENCE -32768 1\n', "-32769\n")

    def test_make_and_variables(self):
        # Test basic MAKE and variable usage
        self.native('MAKE "x 5\nPRINT :x\n', "5\n")

        # Test multiple variables
        self.native('MAKE "x 2\nMAKE "y 3\nPRINT SUM :x :y\n', "5\n")

        # Test variable assignment from another variable
        self.native('MAKE "x 5\nMAKE "y :x\nPRINT :y\n', "5\n")

        # Test case insensitive variables
        self.native('MAKE "x -3\nPRINT :X\n', "-3\n")
        self.native('MAKE "X 2\nMAKE "x 4\nPRINT :X\n', "4\n")

    def test_product_operation(self):
        self.native('PRINT PRODUCT -3 4\n', "-12\n")
        self.native('MAKE "x 3\nMAKE "y 4\nPRINT PRODUCT :x :y\n', "12\n")

    def test_multiple_statements(self):
        self.native('PRINT 1\nPRINT 2\n', "1\n2\n")

    def test_spaces_and_crlf(self):
        self.native('  PRINT 42  \n', "42\n")
        self.native('PRINT "test\r\n', "test\n")
        self.native('PRINT "test\r\n\r\n', "test\n")

    def test_words_preserving_case_digits_hyphen_underscore(self):
        self.native('PRINT "MiXeD\n', "MiXeD\n")
        self.native('PRINT "word123\n', "word123\n")
        self.native('PRINT "word-with-hyphen\n', "word-with-hyphen\n")
        self.native('PRINT "word_with_underscore\n', "word_with_underscore\n")

    def test_rejection_absent_operands(self):
        result = self.emit('PRINT SUM\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_rejection_extra_operands(self):
        result = self.emit('PRINT SUM 1 2 3\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_rejection_unsupported_commands(self):
        bad = ["LET x = 1", "x = 5", "DO i = 1 TO 3", "IF 1 THEN 2"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_conventional_ending_quote(self):
        # This should fail because quotes are not supported in the way shown
        result = self.emit('PRINT "MiXeD"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_quoted_word_with_spaces(self):
        # This should fail because spaces in quoted words are not supported
        result = self.emit('PRINT "word with spaces"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_partial_integer(self):
        # This should fail because partial integers are not supported
        result = self.emit('PRINT 123abc\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_out_of_range(self):
        # Test with values that exceed the range
        result = self.emit('PRINT SUM 32768 1\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_control_bytes(self):
        bad = ['PRINT "x\x00y"', 'PRINT "café"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_non_ascii(self):
        bad = ['PRINT "日本語"', 'PRINT "émoji"']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_unsupported_nested_expressions(self):
        # This should fail because nested expressions are not supported
        result = self.emit('PRINT SUM (PRINT 1) 2\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_128_word_boundary(self):
        # Test with a word that's exactly 128 characters
        long_word = "x" * 128
        self.native(f'PRINT "{long_word}\n', f"{long_word}\n")
        result = self.emit('PRINT "' + "x" * 129)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_4096_statement_boundary(self):
        self.native("PRINT 0\n" * 4096, "0\n" * 4096)
        # Create 4097 statements to exceed the limit
        source = ""
        for i in range(4097):
            source += f"PRINT {i}\n"
        result = self.emit(source)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_1mb_source_limit(self):
        self.native(" " * (1024 * 1024), "")
        # Create a source that exceeds 1MB
        result = self.emit('PRINT "' + "x" * (1024 * 1024) + '"\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_variable_copy_and_reassignment(self):
        self.native('MAKE "X 2\nMAKE "y :x\nMAKE "x 4\nPRINT PRODUCT :X :y\nPRINT SUM :X :y\n',
                    "8\n6\n")
        self.native('MAKE "foo-bar 2\nPRINT :foo-bar\nMAKE "A_1 3\nPRINT :a_1\n', "2\n3\n")

    def test_product_boundaries(self):
        self.native('PRINT PRODUCT 32767 32767\nPRINT PRODUCT -32768 -32768\n'
                    'PRINT PRODUCT -32768 32767\nPRINT PRODUCT 0 -32768\n',
                    "1073676289\n1073741824\n-1073709056\n0\n")

    def test_make_malformed_no_partial_c(self):
        for bad in ('MAKE x 5', 'MAKE :x 5', 'MAKE "x 5 trailing', 'MAKE "x 32768',
                    'MAKE "x -32769', 'MAKE "x :undefined', 'MAKE "x SUM 1 2',
                    'MAKE "'+'a'*33+' 1', 'PRINT PRODUCT :undefined 2',
                    'PRINT PRODUCT 2 3 4', 'PRINT PRODUCT 2;system 3'):
            with self.subTest(bad=bad):
                result = self.emit('PRINT 1\n'+bad+'\n')
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line 2", result.stderr)

    def test_real_generated_variable_arithmetic(self):
        result = self.emit('MAKE "x 2\nMAKE "y 3\nPRINT PRODUCT :x :y\n')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("long v0", result.stdout)
        self.assertIn("v0 * v1", result.stdout)

    def test_undefined_variables(self):
        # Test that undefined variables cause errors
        result = self.emit('PRINT :unknown\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_invalid_variable_names(self):
        # Test invalid variable names
        result = self.emit('MAKE "123invalid 5\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)

    def test_make_with_computed_expressions(self):
        # Test that MAKE with computed expressions is rejected
        result = self.emit('MAKE "x SUM 1 2\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("line", result.stderr)


if __name__ == "__main__":
    unittest.main()

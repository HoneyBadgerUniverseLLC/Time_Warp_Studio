# SPDX-License-Identifier: AGPL-3.0-only
"""Independent Smalltalk frontend and real native artifact qualification."""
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
        path = self.work / "source.st"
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

    def test_transcript_show_literal(self):
        self.native('Transcript show: \'Hello\'; cr.\n', "Hello\n")

    def test_transcript_show_single_quotes(self):
        self.native("Transcript show: 'Time Warp'; cr.\n", "Time Warp\n")

    def test_transcript_show_mixed_case(self):
        self.native("Transcript show: 'MixedCase'; cr.\n", "MixedCase\n")
        for source in ("transcript show: 'lowercase'; cr.", "TRANSCRIPT SHOW: 'UPPERCASE'; cr."):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")

    def test_exact_source_size(self):
        self.native(" " * (1024 * 1024), "")
        result = self.emit(" " * (1024 * 1024 + 1))
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_late_failure_no_partial_c(self):
        result = self.emit("Transcript show: 'valid'; cr.\nTranscript show: 'invalid';")
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_spaces_preserved(self):
        self.native('Transcript show: \'  spaces   \'; cr.\n', "  spaces   \n")
        self.native("Transcript show: 'a \"quote\" b'; cr.\n", 'a "quote" b\n')

    def test_transcript_show_punctuation(self):
        self.native('Transcript show: \'123 ??!\'; cr.\n', "123 ??!\n")
        self.native('Transcript show: \'!@#$%^&*()\'; cr.\n', "!@#$%^&*()\n")

    def test_crlf_handling(self):
        self.native('Transcript show: \'test\'; cr.\r\n', "test\n")
        self.native('Transcript show: \'test\'; cr.\r\n\r\n', "test\n")

    def test_trim_spaces_outside_literal(self):
        self.native('  Transcript show: \'trimmed\'; cr.\n', "trimmed\n")
        result = self.emit('\tTranscript show: \'tabbed\'; cr.\t\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_invalid_no_transcript(self):
        bad = ["PRINT 'hello'", "LET x = 1", "x = 5", "DO i = 1 TO 3", "IF 1 THEN 2"]
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_no_quotes(self):
        bad = ['Transcript show: hello', 'Transcript show: 123', 'Transcript show:']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_doubled_quotes(self):
        bad = ['Transcript show: "hello""', 'Transcript show: ""hello""']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_trailing_token(self):
        bad = ['Transcript show: \'hello\' extra', 'Transcript show: \'hello\';', 'Transcript show: \'hello\' 123']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_control_bytes(self):
        bad = ['Transcript show: \'x\x00y\'; cr.', 'Transcript show: \'café\'; cr.']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_invalid_non_ascii(self):
        bad = ['Transcript show: \'日本語\'; cr.', 'Transcript show: \'émoji\'; cr.']
        for source in bad:
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertIn("line", result.stderr)

    def test_multiple_transcript_show(self):
        self.native('Transcript show: \'first\'; cr.\nTranscript show: \'second\'; cr.\n', "first\nsecond\n")

    def test_empty_lines_ignored(self):
        self.native('Transcript show: \'a\'; cr.\n\nTranscript show: \'b\'; cr.\n', "a\nb\n")

    def test_size_limit(self):
        result = self.emit('Transcript show: \'' + "x" * (1024 * 1024) + '\'; cr.\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_escaped_quotes(self):
        self.native("Transcript show: 'it''s fine'; cr.\n", "it's fine\n")

    def test_transcript_show_empty_string(self):
        self.native('Transcript show: \'\'; cr.\n', "\n")

    def test_transcript_show_backslash_literal(self):
        self.native('Transcript show: \'back\\slash\'; cr.\n', "back\\slash\n")

    def test_transcript_show_only_quote(self):
        self.native("Transcript show: ''''; cr.\n", "'\n")

    def test_transcript_show_source_order(self):
        self.native('Transcript show: \'first\'; cr.\nTranscript show: \'second\'; cr.\nTranscript show: \'third\'; cr.\n', "first\nsecond\nthird\n")

    def test_transcript_show_missing_cr(self):
        result = self.emit('Transcript show: \'test\';\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_missing_semicolon(self):
        result = self.emit('Transcript show: \'test\' cr.\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_missing_period(self):
        result = self.emit('Transcript show: \'test\'; cr\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_missing_closing_quote(self):
        result = self.emit('Transcript show: \'test\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_wrong_case(self):
        result = self.emit('TRANSCRIPT SHOW: \'test\'; cr.\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_double_quote_instead_of_single(self):
        result = self.emit('Transcript show: "test"; cr.\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_transcript_show_no_space_after_show(self):
        result = self.emit('Transcript show:\'test\'; cr.\n')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_numeric_messages(self):
        self.native("Transcript show: 2 + 3; cr.\nTranscript show: 10 - 2 * 3; cr.\n",
                    "5\n24\n")
        self.native("Transcript show: 2 - 7; cr.\nTranscript show: 42; cr.", "-5\n42\n")
        self.native("2 + 3 * 4", "20\n")
        self.native("1 + 2.\n2 + 3 * 4", "20\n")
        self.native("1 + 2.\nTranscript show: 'hi'; cr.\n2+3", "hi\n5\n")
        self.native("1 + 2.\nTranscript show: 'hi'; cr.", "hi\n")
        result = self.emit("2 + 3 * 4")
        self.assertIn("tw_value = tw_value + 3LL", result.stdout)
        self.assertIn("tw_value = tw_value * 4LL", result.stdout)

    def test_numeric_errors_no_partial_output(self):
        for source in ("-3", "2 - -3", "1 +", "2 / 3", "2147483648", "1 2",
                       "1+2\n3+4", "Transcript show: 2; cr",
                       "Transcript show: 1; cr.\n2+",
                       "1+"+"1+"*256+"1"):
            with self.subTest(source=source):
                result = self.emit(source)
                self.assertNotEqual(result.returncode,0)
                self.assertEqual(result.stdout,"")
                self.assertIn("line",result.stderr)

    def test_runtime_arithmetic_overflow(self):
        for source in ("2147483647 + 1", "2147483647 * 2", "0 - 2147483647 - 2"):
            result = self.emit(source)
            self.assertEqual(result.returncode,0,result.stderr)
            c = self.work/"overflow.c"
            exe = self.work/"overflow"
            c.write_text(result.stdout)
            subprocess.run(shlex.split(os.environ.get("CC","cc")) +
                           ["-std=c11","-Wall","-Wextra","-Werror","-pedantic",str(c),"-o",str(exe)],
                           check=True,timeout=30)
            run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=5)
            self.assertNotEqual(run.returncode,0)
            self.assertIn("overflow",run.stderr)
            self.assertEqual(run.stdout,"")


if __name__ == "__main__":
    unittest.main()

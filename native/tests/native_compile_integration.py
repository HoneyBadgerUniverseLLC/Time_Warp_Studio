# SPDX-License-Identifier: AGPL-3.0-only
"""Real native build-driver acceptance, independent of the language unit tests."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

FIXTURES = [
    ("basic", '10 PRINT 42\n20 END\n', b"42\n"),
    ("pilot", "T: Hello\nE:\n", b"Hello\n"),
    ("rexx", "SAY 'Hello'\n", b"Hello\n"),
    ("forth", "2 3 + . CR\n", b"5 \n"),
    ("logo", "PRINT SUM 2 3\n", b"5\n"),
    ("focal", '01.10 T "Hello"\n', b"Hello\n"),
    ("comal", "10 PRINT 2+3\n", b"5\n"),
    ("apl", "2-3\n", "¯1\n".encode("utf-8")),
    ("smalltalk", "Transcript show: 'Hello'; cr.\n", b"Hello\n"),
    ("scheme", "(display 42) (newline)\n", b"42\n"),
]


class IntegrationTests(unittest.TestCase):
    driver = None

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="native test ")
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name).resolve()
        self.source = self.work / "source with spaces.txt"
        self.output = self.work / ("native product.exe" if os.name == "nt" else "native product")
        self.source.write_text(FIXTURES[0][1], encoding="utf-8")

    def build(self, language="basic", extra=(), source=None, output=None, cwd=None):
        return subprocess.run(
            [str(self.driver), "--language", language,
             "--source", str(source if source is not None else self.source),
             "--output", str(output if output is not None else self.output), *extra],
            cwd=cwd or self.work, capture_output=True, timeout=100)

    def verify_success(self, language, source, expected):
        self.source.write_bytes(source.encode("utf-8"))
        self.assertFalse(self.output.exists())
        result = self.build(language)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.decode("utf-8").strip(), str(self.output))
        self.assertTrue(self.output.is_file())
        # Move the executable away from the compiler, source and build directory.
        isolated = self.work / "standalone run"
        isolated.mkdir()
        artifact = isolated / self.output.name
        shutil.move(self.output, artifact)
        self.source.unlink()
        run = subprocess.run([str(artifact)], cwd=isolated, capture_output=True, timeout=5)
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual(run.stdout, expected)
        self.assertEqual(run.stderr, b"")

    def reject(self, result):
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(result.stderr)
        self.assertFalse(self.output.exists())
        self.assertFalse(self.output.is_symlink())
        self.assertEqual(list(self.work.glob(".timewarp-native-*")), [])

    def test_unknown_language(self):
        self.reject(self.build("not-a-language"))

    def test_missing_input(self):
        self.source.unlink()
        self.reject(self.build())

    def test_oversize_source(self):
        self.source.write_bytes(b" " * (1024 * 1024 + 1))
        self.reject(self.build())

    def test_existing_output_unchanged(self):
        self.output.write_bytes(b"original")
        result = self.build()
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.output.read_bytes(), b"original")

    @unittest.skipUnless(os.name == "posix", "symlink creation may require privileges on Windows")
    def test_broken_output_symlink_unchanged(self):
        target = self.work / "missing"
        self.output.symlink_to(target)
        result = self.build()
        self.assertNotEqual(result.returncode, 0)
        self.assertTrue(self.output.is_symlink())
        self.assertFalse(target.exists())

    def test_invalid_explicit_compiler(self):
        self.reject(self.build(extra=("--cc", str(self.work / "missing-cc"))))

    def test_relative_compiler_rejected(self):
        self.reject(self.build(extra=("--cc", "cc")))

    @unittest.skipUnless(os.name == "posix", "false executable is a POSIX fixture")
    def test_failing_toolchain_no_artifact(self):
        false = shutil.which("false")
        self.assertIsNotNone(false)
        self.reject(self.build(extra=("--cc", str(Path(false).resolve()))))

    def test_invalid_source_all_languages(self):
        self.source.write_text("@@ unsupported", encoding="utf-8")
        for language, _, _ in FIXTURES:
            with self.subTest(language=language):
                self.reject(self.build(language))

    def test_paths_with_shell_metacharacters(self):
        special = self.work / "input ; dollar $ (literal).bas"
        self.source.rename(special)
        self.output = self.work / ("output ; $ (literal).exe" if os.name == "nt" else "output ; $ (literal)")
        result = self.build(source=special)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(self.output.is_file())
        run = subprocess.run([str(self.output)], capture_output=True, timeout=5)
        self.assertEqual((run.returncode, run.stdout), (0, b"42\n"))

    def test_relative_paths(self):
        result = self.build(source=self.source.name, output=self.output.name)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertTrue(self.output.is_file())


def language_test(language, source, expected):
    def run(self):
        self.verify_success(language, source, expected)
    return run


for key, program, expected in FIXTURES:
    setattr(IntegrationTests, f"test_build_run_{key}", language_test(key, program, expected))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--driver", type=Path, required=True)
    options = parser.parse_args()
    IntegrationTests.driver = options.driver.resolve(strict=True)
    unittest.main(argv=[sys.argv[0], "-v"])

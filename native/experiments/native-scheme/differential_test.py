# SPDX-License-Identifier: AGPL-3.0-only
"""Compare actual compiled and interpreted outputs against fixed expectations."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
FIXTURES = [
    ("hello", '(display "Hello") (newline)', b"Hello\n"),
    ("case", '(display "MiXeD") (newline)', b"MiXeD\n"),
    ("spaces", '(display "  two  spaces  ") (newline)', b"  two  spaces  \n"),
    ("multiple", '(display "one") (newline)\n(display "two") (newline)', b"one\ntwo\n"),
    ("crlf", '(display "CRLF") (newline)\r\n', b"CRLF\n"),
    ("empty-string", '(display "") (newline)', b"\n"),
    ("no-output", "\n", b""),
    ("punctuation", '(display "a,b?! 123") (newline)', b"a,b?! 123\n"),
    ("signed", "(display -42) (newline)", b"-42\n"),
    ("minimum", "(display -32768) (newline)", b"-32768\n"),
    ("maximum", "(display 32767) (newline)", b"32767\n"),
    ("zero", "(display 0) (newline)", b"0\n"),
    ("parentheses", '(display "(hello)") (newline)', b"(hello)\n"),
    ("nested-text", '(display "((nested))") (newline)', b"((nested))\n"),
    ("blank", "   \n", b""),
    ("empty", "", b""),
    ("padding", '  (display   "trimmed"  )   (newline)  \n', b"trimmed\n"),
]



def run(command, **kwargs):
    result = subprocess.run(command, capture_output=True, timeout=30, **kwargs)
    if result.returncode or result.stderr:
        raise RuntimeError(f"{command[0]} returned {result.returncode}: {result.stderr!r}")
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scheme-cli", type=Path, required=True)
    args = parser.parse_args()
    cli = args.scheme_cli.resolve(strict=True)
    cxx = shlex.split(os.environ.get("CXX", "c++"))
    cc = shlex.split(os.environ.get("CC", "cc"))
    if not cxx or not cc:
        raise RuntimeError("CC and CXX must specify a compiler")
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        frontend = work / "frontend"
        run(cxx + ["-std=c++20", "-Wall", "-Wextra", "-Werror", "-pedantic",
                   str(ROOT / "main.cpp"), "-o", str(frontend)])
        failures = 0
        for name, source, expected in FIXTURES:
            try:
                source_path = work / "program.scm"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = run([str(cli)], input=source.encode("ascii"))
                generated = run([str(frontend), str(source_path)])
                c_path = work / "program.c"
                c_path.write_bytes(generated)
                program = work / "program"
                run(cc + ["-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
                          str(c_path), "-o", str(program)])
                compiled = run([str(program)])
                if interpreted != expected or compiled != expected:
                    raise RuntimeError(f"expected {expected!r}; interpreter {interpreted!r}; native {compiled!r}")
                print(f"PASS {name}")
            except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
                print(f"FAIL {name}: {error}")
                failures += 1
    print(f"{len(FIXTURES)-failures}/{len(FIXTURES)} exact comparisons passed.")
    print("Only the documented literal display/newline subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

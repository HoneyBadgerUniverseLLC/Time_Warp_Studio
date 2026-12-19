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
    ("literal", "PRINT 42\n", b"42\n"),
    ("negative", "print -3\n", b"-3\n"),
    ("zero", "PRINT 0\n", b"0\n"),
    ("maximum", "PRINT 32767\n", b"32767\n"),
    ("minimum", "PRINT -32768\n", b"-32768\n"),
    ("sum", "PRINT SuM 2 3\n", b"5\n"),
    ("negative-sum", "PRINT SUM -2 -3\n", b"-5\n"),
    ("difference", "PRINT Difference 2 3\n", b"-1\n"),
    ("order", "PRINT DIFFERENCE 7 3\n", b"4\n"),
    ("difference-negative", "PRINT DIFFERENCE -2 -3\n", b"1\n"),
    ("sum-boundary", "PRINT SUM 32767 32767\n", b"65534\n"),
    ("difference-boundary", "PRINT DIFFERENCE -32768 32767\n", b"-65535\n"),
    ("word", 'PRINT "Hello\n', b"Hello\n"),
    ("mixed-case", 'PrInT "MiXeD\n', b"MiXeD\n"),
    ("hyphen", 'PRINT "word-with-hyphen\n', b"word-with-hyphen\n"),
    ("underscore", 'PRINT "word_with_underscore\n', b"word_with_underscore\n"),
    ("digits", 'PRINT "word123\n', b"word123\n"),
    ("spaces", "  PRINT   42   \n", b"42\n"),
    ("multiple-crlf", "PRINT 1\r\nPRINT 2\r\n", b"1\n2\n"),
    ("whitespace", "  \n\n", b""),
    ("empty", "", b""),
    ("make-and-print", 'MAKE "x 5\nPRINT :x\n', b"5\n"),
    ("make-multiple-variables", 'MAKE "x 2\nMAKE "y 3\nPRINT SUM :x :y\n', b"5\n"),
    ("make-variable-from-variable", 'MAKE "x 5\nMAKE "y :x\nPRINT :y\n', b"5\n"),
    ("case-insensitive-variables", 'MAKE "x -3\nPRINT :X\n', b"-3\n"),
    ("variable-overwrite", 'MAKE "X 2\nMAKE "x 4\nPRINT :X\n', b"4\n"),
    ("product-operation", 'PRINT PRODUCT -3 4\n', b"-12\n"),
    ("product-boundary", "PRINT PRODUCT -32768 -32768\n", b"1073741824\n"),
    ("variable-name-punctuation", 'MAKE "foo-bar 2\nPRINT :foo-bar\nMAKE "A_1 3\nPRINT :a_1\n', b"2\n3\n"),
    ("product-with-variables", 'MAKE "x 3\nMAKE "y 4\nPRINT PRODUCT :x :y\n', b"12\n"),
]



def run(command, **kwargs):
    result = subprocess.run(command, capture_output=True, timeout=30, **kwargs)
    if result.returncode or result.stderr:
        raise RuntimeError(f"{command[0]} returned {result.returncode}: {result.stderr!r}")
    return result.stdout


def interpreter_output(trace):
    records = trace.split(b"\n")
    output = []
    for line in records:
        if line.startswith(b"OUT\t"):
            output.append(line[4:] + b"\n")
        elif line.startswith(b"VAR\t") or line == b"":
            continue
        else:
            raise RuntimeError(f"Unexpected interpreter trace: {line!r}")
    return b"".join(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lang-cli", type=Path, required=True)
    args = parser.parse_args()
    cli = args.lang_cli.resolve(strict=True)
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
                source_path = work / "program.logo"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "logo"], input=source.encode("ascii")))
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
    print("Only the documented PRINT subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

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
    ("hello", '10 PRINT "Hello"\n', b"Hello\n"),
    ("multiple", '10 PRINT "a"\n20 PRINT "b"', b"a\nb\n"),
    ("spaces", '10 print "  hi  "', b"  hi  \n"),
    ("empty-string", '10 PRINT ""', b"\n"),
    ("source-order", '20 PRINT "TWO"\n10 PRINT "ONE"', b"TWO\nONE\n"),
    ("backslash", '10 PRINT "a\\b"', b"a\\b\n"),
    ("apostrophe", '10 PRINT "it\'s fine"', b"it's fine\n"),
    ("punctuation", '10 PRINT "a,b?!"', b"a,b?!\n"),
    ("crlf", '10 PRINT "one"\r\n20 PRINT "two"\r\n', b"one\ntwo\n"),
    ("integer", "10 PRINT 42", b"42\n"),
    ("negative", "10 PRINT -3", b"-3\n"),
    ("zero", "10 PRINT 0", b"0\n"),
    ("minimum", "10 PRINT -32768", b"-32768\n"),
    ("maximum", "10 PRINT 32767", b"32767\n"),
    ("sum", "10 PRINT 2+3", b"5\n"),
    ("negative-sum", "10 PRINT -2 + -3", b"-5\n"),
    ("subtraction", "10 PRINT 2 - -3", b"5\n"),
    ("order", "10 PRINT 2-7", b"-5\n"),
    ("wide-positive", "10 PRINT 32767+32767", b"65534\n"),
    ("wide-negative", "10 PRINT -32768 - 32767", b"-65535\n"),
    ("leading-zero", "10 PRINT 00042", b"42\n"),
    ("empty", "", b""),
    ('assignment', '10 X := 2\n20 PRINT X', b'2\n'),
    ('case-reassign', '10 X:=5\n20 x:=X+1\n30 PRINT x', b'6\n'),
    ('copy', '10 A:=5\n20 B:=A\n30 PRINT B', b'5\n'),
    ('arithmetic', '10 X:=2\n20 Y:=X+3\n30 PRINT Y\n40 x:=Y-1\n50 PRINT X', b'5\n4\n'),
    ('names', '10 FOO1 := 7\n20 FOO_BAR := FOO1+1\n30 PRINT FOO_BAR\n40 PRINT 1+FOO1', b'8\n8\n'),
    ('source-order', '20 COUNT:=3\n10 count:=COUNT+2\n30 PRINT COUNT', b'5\n'),
    ('negative', '10 X:= -4\n20 Y:=X\n30 PRINT Y- -3\n40 PRINT 32767+Y', b'-1\n32763\n'),
    ('double', '10 X:=2\n20 X:=X+X\n30 PRINT X', b'4\n'),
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
                source_path = work / "program.comal"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "comal"], input=source.encode("ascii")))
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
    print("Only the documented numbered assignment and PRINT subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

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
    ("text", '10 PRINT "Hello, TransWarp!"\n20 END\n', b"Hello, TransWarp!\n"),
    ("add", "10 LET A=7\n20 PRINT A+3\n30 END\n", b"10\n"),
    ("subtract", "10 LET A=8\n20 LET B=A-3\n30 PRINT B\n40 END\n", b"5\n"),
    ("reassign", "10 LET A=5\n20 LET A=A+2\n30 PRINT A\n40 END\n", b"7\n"),
    ("negative", "10 LET A=-7\n20 PRINT A+2\n30 END\n", b"-5\n"),
    ("case", "10 let a=2\n20 print A\n30 end\n", b"2\n"),
    ("comment", "10 REM ignored text\n20 PRINT 42\n30 END\n", b"42\n"),
    ("multiple", "10 PRINT 1\n20 PRINT 2\n30 END\n", b"1\n2\n"),
    ("no-output", "10 LET A=1\n20 END\n", b""),
    ("crlf", "10 LET A=2\r\n20 PRINT A\r\n30 END\r\n", b"2\n"),
    ("spaces", '10 PRINT "  two  spaces  "\n20 END\n', b"  two  spaces  \n"),
    ("goto-forward", "10 LET A=1\n20 GOTO 40\n30 PRINT 999\n40 PRINT A\n50 END\n", b"1\n"),
    ("goto-backward", "10 LET X=1\n20 PRINT X\n30 LET X=X+1\n40 IF X>=4 THEN 60\n50 GOTO 20\n60 END\n", b"1\n2\n3\n"),
    ("if-then-true", "10 LET X=1\n20 IF X=1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-then-false", "10 LET X=2\n20 IF X=1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"999\n1\n"),
    ("if-then-backward-loop", "10 LET X=1\n20 PRINT X\n30 LET X=X+1\n40 IF X<4 THEN 20\n50 END\n", b"1\n2\n3\n"),
    ("if-eq", "10 LET X=1\n20 IF X=1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-ne", "10 LET X=2\n20 IF X<>1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-lt", "10 LET X=0\n20 IF X<1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-gt", "10 LET X=2\n20 IF X>1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-le", "10 LET X=1\n20 IF X<=1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
    ("if-ge", "10 LET X=1\n20 IF X>=1 THEN 40\n30 PRINT 999\n40 PRINT 1\n50 END\n", b"1\n"),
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
                source_path = work / "program.bas"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "basic"], input=source.encode("ascii")))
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
    print("Not compared: unsupported syntax, non-integer/floating-point behavior, "
          "64-bit precision extremes and runtime overflow. No failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

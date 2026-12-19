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
    ("hello", "SAY 'Hello, World!'\n", b"Hello, World!\n"),
    ("double", 'SAY "MixedCase"\n', b"MixedCase\n"),
    ("case", "say 'lowercase'\n", b"lowercase\n"),
    ("spaces", "SAY '  two  spaces  '\n", b"  two  spaces  \n"),
    ("multiple", "SAY 'one'\nSAY 'two'\n", b"one\ntwo\n"),
    ("crlf", "SAY 'CRLF'\r\n", b"CRLF\n"),
    ("empty", "SAY ''\n", b"\n"),
    ("no-output", "\n", b""),
    ("punctuation", 'SAY \'a "quote" 123\'\n', b'a "quote" 123\n'),
    ("integer-literal", "SAY 42\n", b"42\n"),
    ("negative-integer", "SAY -3\n", b"-3\n"),
    ("variable-assignment", "x=5\nSAY x\n", b"5\n"),
    ("variable-arithmetic", "x=2\ny=3\nSAY x + y\n", b"5\n"),
    ("variable-subtraction", "x=10\ny=5\nSAY x - y\n", b"5\n"),
    ("case-insensitive", "X=5\nSAY x\n", b"5\n"),
    ("reassign", "x=4\nx=x+2\nSAY x\n", b"6\n"),
    ("mixed", "x=5\nSAY 'Value:'\nSAY x\nSAY 'x=y'\n", b"Value:\n5\nx=y\n"),
    ("integer-boundary", "SAY -32768\nSAY 32767\n", b"-32768\n32767\n"),
    ("multiple-assignments", "x=1\ny=2\nz=x+y\nSAY z\nSAY x\n", b"3\n1\n"),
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
                source_path = work / "program.rexx"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "rexx"], input=source.encode("ascii")))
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
    print("Only the documented literal and bounded integer variable SAY subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

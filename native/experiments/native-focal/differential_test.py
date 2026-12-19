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
    ("hello", '01.10 T "Hello"\n', b"Hello\n"),
    ("type", '01.10 TYPE "ABC"\n', b"ABC\n"),
    ("mixed-case", '01.10 tYpE "MiXeD"\n', b"MiXeD\n"),
    ("spaces", '01.10 T "  hi  "\n', b"  hi  \n"),
    ("empty-string", '01.10 T ""\n', b"\n"),
    ("source-order", '01.20 T "TWO"\n01.10 T "ONE"', b"TWO\nONE\n"),
    ("repeated-address", '01.10 T "first"\n01.10 T "second"', b"first\nsecond\n"),
    ("multiple", '01.10 T "one"\n02.10 T "two"\n03.10 T "three"', b"one\ntwo\nthree\n"),
    ("crlf", '01.10 T "CRLF"\r\n', b"CRLF\n"),
    ("blank-interior", '01.10 T "a"\n\n01.20 T "b"', b"a\nb\n"),
    ("punctuation", '01.10 T "a,b?!"\n', b"a,b?!\n"),
    ("apostrophe", '01.10 T "it\'s fine"\n', b"it's fine\n"),
    ("padding", '  01.10 T "trimmed"  \n', b"trimmed\n"),
    ("blank", "\n\n", b""),
    ("empty", "", b""),
    # Arithmetic tests
    ("arithmetic-42", '01.10 T 42\n', b"42.00\n"),
    ("arithmetic-negative", '01.10 T -3\n', b"-3.00\n"),
    ("arithmetic-addition", '01.10 T 2+3\n', b"5.00\n"),
    ("arithmetic-subtraction", '01.10 T 5-3\n', b"2.00\n"),
    ("arithmetic-negative-result", '01.10 T 3-5\n', b"-2.00\n"),
    ("arithmetic-zero-result", '01.10 T 5-5\n', b"0.00\n"),
    ("arithmetic-negative-operand", '01.10 T -3+5\n', b"2.00\n"),
    ("arithmetic-max-positive", '01.10 T 32767\n', b"32767.00\n"),
    ("arithmetic-max-negative", '01.10 T -32768\n', b"-32768.00\n"),
    ("arithmetic-max-sum", '01.10 T 32767+32767\n', b"65534.00\n"),
    ("arithmetic-max-difference", '01.10 T 32767--32768\n', b"65535.00\n"),
    ("arithmetic-spaces", "01.10 T 2 + 3\n", b"5.00\n"),
    ("arithmetic-plus-sign", "01.10 TYPE +3\n", b"3.00\n"),
    ("arithmetic-negative-sum", "01.10 T 2+-3\n", b"-1.00\n"),
    ("arithmetic-multiple-statements", '01.10 T 1+2\n02.10 T 3-1\n', b"3.00\n2.00\n"),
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
                source_path = work / "program.focal"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "focal"], input=source.encode("ascii")))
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
    print("Only the documented numbered literal and bounded arithmetic T/TYPE subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

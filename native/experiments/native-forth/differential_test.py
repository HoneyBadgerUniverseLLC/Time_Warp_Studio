# SPDX-License-Identifier: AGPL-3.0-only
"""Compare line-terminated native Forth output and actual interpreter line records against fixed expected bytes."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
FIXTURES = [
    ("positive", "42 . CR", b"42 \n"),
    ("negative", "-5 . CR", b"-5 \n"),
    ("minimum", "-32768 . CR", b"-32768 \n"),
    ("maximum", "32767 . CR", b"32767 \n"),
    ("addition", "3 4 + . CR", b"7 \n"),
    ("cross-literal-bound", "32767 1 + . CR", b"32768 \n"),
    ("subtraction", "10 5 - . CR", b"5 \n"),
    ("operand-order", "5 10 - . CR", b"-5 \n"),
    ("negative-arithmetic", "-5 -9 + . CR", b"-14 \n"),
    ("dup", "10 DUP . . CR", b"10 10 \n"),
    ("drop", "10 20 DROP . CR", b"10 \n"),
    ("swap", "10 20 SWAP . . CR", b"10 20 \n"),
    ("mixed-case", "5 dUp 3 sWaP DrOp . . cR", b"3 5 \n"),
    ("crlf", "1\r\n2\t+\t.\r\nCR\r\n", b"3 \n"),
    ("repeated-cr", "CR CR", b"\n\n"),
    ("blank", " \r\n\t", b""),
    ("empty", "", b""),
    ("multiple-lines", "1 . CR 2 . CR", b"1 \n2 \n"),
    ("leading-cr", "CR 42 . CR", b"\n42 \n"),
    ("combined", "5 3 + DUP 2 - SWAP . . CR", b"8 6 \n"),
    ("stack-order", "1 2 3 . . . CR", b"3 2 1 \n"),
    ("no-output", "1 2 + DROP", b""),
    ("multiplication", "2 3 * . CR", b"6 \n"),
    ("zero-multiplication", "5 0 * . CR", b"0 \n"),
    ("negative-multiplication", "-3 4 * . CR", b"-12 \n"),
    ("negative-both-multiplication", "-3 -4 * . CR", b"12 \n"),
    ("colon-definition", ": SQUARE DUP * ; 4 SQUARE . CR", b"16 \n"),
    ("twice-definition", ": TWICE DUP + ; 5 TWICE . CR", b"10 \n"),
    ("nested-definitions", ": TWICE DUP + ; : FOURX TWICE TWICE ; 3 FOURX . CR", b"12 \n"),
    ("lowercase-word", ": inc 1 + ; 9 INC . CR", b"10 \n"),
    ("multiple-calls", ": ONE 1 ; ONE . ONE . CR", b"1 1 \n"),
    ("inc-definition", ": INC 1 + ; 9 INC . CR", b"10 \n"),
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
            # Preserve trailing spaces and empty lines, only strip the prefix
            output.append(line[4:])
        elif line.startswith(b"VAR\t") or line == b"":
            continue
        else:
            raise RuntimeError(f"Unexpected interpreter trace: {line!r}")
    # Join with newlines to reconstruct line-terminated output
    return b"".join(line + b"\n" for line in output)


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
                source_path = work / "program.fth"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "forth"], input=source.encode("ascii")))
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
    print("Line-terminated output and no-output cases are compared; partial final lines are separately tested. No failures excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

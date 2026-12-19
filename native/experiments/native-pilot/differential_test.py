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
    ("forward-jump", "T: start\nJ: SECOND\nT: skip\n*SECOND\nT: landed\nE:\n", b"start\nlanded\n"),
    ("chained-jump", "J: ONE\n*ONE\nJ: TWO\nT: skip\n*TWO\nT: end\nE:\n", b"end\n"),
    ("label-case", "J: EndLabel\n*EndLabel\nT: ok\nE:\n", b"ok\n"),
    ("hello", "T: Hello, World\nE:\n", b"Hello, World\n"),
    ("case", "t: MixedCase\ne:\n", b"MixedCase\n"),
    ("remark", "R: ignored\nT: after remark\nE:\n", b"after remark\n"),
    ("spaces", "T:   two  spaces  \nE:\n", b"two  spaces\n"),
    ("multiple", "T: first\nT: second\nE:\n", b"first\nsecond\n"),
    ("crlf", "T: CRLF\r\nE:\r\n", b"CRLF\n"),
    ("empty", "T:\nE:\n", b"\n"),
    ("no-output", "R: only remark\nE:\n", b""),
    ("punctuation", 'T: a "quote" \\ 123 ??!\nE:\n', b'a "quote" \\ 123 ??!\n'),
    ("numeric-assign", "C: #X=5\nT: #X\nE:\n", b"5\n"),
    ("numeric-arithmetic", "C: #X=2+3\nT: #X\nE:\n", b"5\n"),
    ("numeric-reference", "C: #X=4\nC: #X=#X+2\nT: #X\nE:\n", b"6\n"),
    ("numeric-interpolation", "C: #X=2\nT: x=#X end\nE:\n", b"x=2 end\n"),
    ("case-numeric", "C: #x=4\nT: #X #x #X1 #x_\nE:\n", b"4 4 #X1 #x_\n"),
    ("numeric-chunks", "C: #ABC=7\nT: #ABCD #ABC! #ABC_2\nE:\n", b"#ABCD 7! #ABC_2\n"),
    ("numeric-negative", "C: #X=-32768\nT: #X\nE:\n", b"-32768\n"),
    ("undefined-variable", "T: #UNDEFINED\nE:\n", b"#UNDEFINED\n"),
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
                source_path = work / "program.pilot"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "pilot"], input=source.encode("ascii")))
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
    print("Only the documented literal-text, forward-jump and bounded numeric subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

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
    ("scalar", "42", "42\n"),
    ("zero", "0", "0\n"),
    ("ascii-negative", "-3", "¯3\n"),
    ("overbar-negative", "¯3", "¯3\n"),
    ("bounds", "32767\n-32768\n¯32768", "32767\n¯32768\n¯32768\n"),
    ("sum", "2+3", "5\n"),
    ("subtraction", "2-3", "¯1\n"),
    ("order", "3-2", "1\n"),
    ("monadic", "-2+3", "¯5\n"),
    ("monadic-subtract", "-2-3", "1\n"),
    ("negative-literal", "¯2+3", "1\n"),
    ("negative-literal-subtract", "¯2-3", "¯5\n"),
    ("rhs-minus", "2--3", "5\n"),
    ("rhs-overbar", "2-¯3", "5\n"),
    ("times", "2 TIMES 3", "6\n"),
    ("mixed-times", "2 times 3", "6\n"),
    ("unicode-times", "2×3", "6\n"),
    ("negative-times", "2 × ¯3", "¯6\n"),
    ("wide-add", "32767+32767", "65534\n"),
    ("wide-product", "32767 TIMES 32767", "1073676289\n"),
    ("wide-negative-product", "32767 TIMES ¯32768", "¯1073709056\n"),
    ("leading-zero", "001", "1\n"),
    ("crlf", "2+3\r\n4-2\r\n", "5\n2\n"),
    ("blank", "\n\n", ""),
    ("empty", "", ""),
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
            expected = expected.encode("utf-8")
            try:
                source_path = work / "program.apl"
                source_path.write_bytes(source.encode("utf-8"))
                interpreted = interpreter_output(run([str(cli), "apl"], input=source.encode("utf-8")))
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
    print("Only the documented scalar APL subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

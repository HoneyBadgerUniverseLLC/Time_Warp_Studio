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
    ("hello", "Transcript show: 'Hello'; cr.", b"Hello\n"),
    ("case", "Transcript show: 'MiXeD'; cr.", b"MiXeD\n"),
    ("spaces", "Transcript show: '  hi  '; cr.", b"  hi  \n"),
    ("empty-string", "Transcript show: ''; cr.", b"\n"),
    ("apostrophe", "Transcript show: 'it''s fine'; cr.", b"it's fine\n"),
    ("only-apostrophe", "Transcript show: ''''; cr.", b"'\n"),
    ("backslash", "Transcript show: 'a\\b'; cr.", b"a\\b\n"),
    ("double-quote", 'Transcript show: \'a "quote" b\'; cr.', b'a "quote" b\n'),
    ("punctuation", "Transcript show: 'Hello, World!?'; cr.", b"Hello, World!?\n"),
    ("multiple", "Transcript show: 'one'; cr.\nTranscript show: 'two'; cr.", b"one\ntwo\n"),
    ("crlf", "Transcript show: 'one'; cr.\r\nTranscript show: 'two'; cr.\r\n", b"one\ntwo\n"),
    ("blank", "\n\n", b""),
    ("empty", "", b""),
    ('numeric-show', 'Transcript show: 2+3; cr.', b'5\n'),
    ('precedence', 'Transcript show: 10 - 2 * 3; cr.', b'24\n'),
    ('negative-result', 'Transcript show: 2-7; cr.', b'-5\n'),
    ('echo', '2+3*4', b'20\n'),
    ('last-echo', '1+2.\n2+3*4', b'20\n'),
    ('mixed', "1+2.\nTranscript show: 'hi'; cr.\n2+3", b'hi\n5\n'),
    ('no-echo-after-transcript', "1+2.\nTranscript show: 'hi'; cr.", b'hi\n'),
    ('numeric-literal', 'Transcript show: 42; cr.', b'42\n'),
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
                source_path = work / "program.st"
                source_path.write_bytes(source.encode("ascii"))
                interpreted = interpreter_output(run([str(cli), "smalltalk"], input=source.encode("ascii")))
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
    print("Only the documented Transcript and numeric-message subset is compared; no failures are excluded.")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())

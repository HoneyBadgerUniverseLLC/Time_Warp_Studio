# COMAL native compiler experiment

This strict subset translates numbered `PRINT` statements into portable C11
without embedding an interpreter. Each nonblank line starts with a decimal
line number from 1 to 99999, spaces, case-insensitive `PRINT`, spaces, and
one double-quoted ASCII literal, one signed decimal integer, or a binary
addition/subtraction of two signed integers. Integer literals are limited to
-32768 through 32767; arithmetic results can exceed the literal range.
Statements execute in source order, matching the interpreter. Text, spaces,
backslashes and empty quoted literals are preserved.

Spaces and CRLF are supported; tabs, malformed input, trailing tokens and
unsupported commands are rejected without generating partial C. Source is
limited to 1 MiB. Variables, assignments, control flow, input, procedures,
arrays and other COMAL expressions are not yet compiled.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.comal > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 37 compiler tests and 22 exact interpreter/native
output comparisons passed for the documented subset.

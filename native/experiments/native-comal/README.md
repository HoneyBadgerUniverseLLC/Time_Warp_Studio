# COMAL native compiler experiment

This strict subset translates numbered `PRINT` and numeric `:=` assignment statements into portable C11
without embedding an interpreter. Each nonblank line starts with a decimal
line number from 1 to 99999 and spaces, followed by either a case-insensitive
`PRINT` statement or a variable name and `:=`. PRINT accepts a
double-quoted ASCII literal, a signed decimal integer or variable, or a binary
addition/subtraction of two signed integers or previously assigned numeric
variables. Assignments accept the same numeric expressions; variable names
are case-insensitive ASCII letters followed by letters, digits or underscores
(up to 32 characters, 1024 variables). Integer literals are limited to
-32768 through 32767; runtime values are checked signed 32-bit integers.
Statements execute in source order, matching the interpreter. Text, spaces,
backslashes and empty quoted literals are preserved.

Spaces and CRLF are supported; tabs, malformed input, trailing tokens and
unsupported commands are rejected without generating partial C. Source is
limited to 1 MiB. String variables, unassigned references, control flow, input, procedures,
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

Mac ARM64 qualification: 41 compiler tests and 30 exact interpreter/native
output comparisons passed for the documented subset.

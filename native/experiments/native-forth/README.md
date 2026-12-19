# Forth native compiler experiment

This strict subset emits portable C11 with fixed stack slots and checked
64-bit arithmetic. It does not embed an interpreter.

Supported whitespace-separated tokens: decimal integers from -32768 to 32767,
`+`, `-`, `DUP`, `DROP`, `SWAP`, `.` (pop, print integer and a space), and
`CR` (newline). Words are case-insensitive. Programs end at EOF. Limits:
1 MiB source, 1024 tokens, 256 stack cells. Invalid input and statically
detectable stack underflow produce diagnostics and no C. Runtime arithmetic
overflow produces an error and a nonzero exit status. Definitions, control flow,
comments, memory, input and other Forth words are not supported.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.fth > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 32 compiler tests and 22 interpreter comparisons
passed. The differential harness compares fixed expected bytes with compiled
output and interpreter line records for line-terminated/no-output programs.
The interpreter trace cannot distinguish a final partial line from a terminated
line; raw partial-line output is checked separately by native unit tests.

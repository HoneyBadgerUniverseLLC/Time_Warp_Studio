# Logo native compiler experiment

This strict text-output subset emits portable C11 without an embedded interpreter.
Each nonblank line contains one case-insensitive `MAKE` assignment or `PRINT` instruction. MAKE assigns a bounded integer literal or copies a previously assigned variable using a quoted name and a colon-prefixed reference. PRINT is followed
by a decimal integer (-32768 to 32767), a single Logo quoted word (opening
double quote only, ASCII letters/digits/hyphen/underscore, 1–128 characters),
a colon-prefixed integer variable, or `SUM` / `DIFFERENCE` / `PRODUCT` and exactly two integer literal or variable operands. The word's case is
preserved. Results of arithmetic may exceed the literal range. Spaces and
CRLF are supported; tabs, extra tokens and all unsupported commands are rejected
without generating partial C. Source is limited to 1 MiB and 4096 statements.

Turtle graphics, lists, procedures, computed MAKE values and other Logo expressions
are not implemented.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.logo > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 33 compiler tests and 30 exact output comparisons
against fixed expectations and the actual Logo interpreter passed.

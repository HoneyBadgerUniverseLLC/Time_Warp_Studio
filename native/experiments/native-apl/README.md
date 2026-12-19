# APL native compiler experiment

This strict scalar and one-dimensional integer vector subset emits portable C11 without an embedded interpreter.
Each nonblank line consists of a signed decimal integer, a space-separated
strand of up to 1024 integers, or a single dyadic addition, subtraction or
multiplication across equal-length vectors or with scalar extension. Results
are printed on one line with space-separated elements. Multiplication accepts the Unicode
APL multiplication sign or case-insensitive `TIMES` surrounded by spaces.
Literals are bounded to -32768 through 32767. The UTF-8 APL overbar marks a
negative literal; a leading ASCII minus is monadic negation of the complete
expression, matching the interpreter's right-to-left evaluation. A right-operand
ASCII minus negates that entire strand. Results can exceed the literal range and
negative output uses the UTF-8 overbar rather than an ASCII hyphen.

Spaces and CRLF are supported. Other symbols, mismatched vector lengths, chained
operations, tabs, invalid input and out-of-range literals are rejected
with diagnostics and no partial C. Source is limited to 1 MiB. Higher-rank arrays,
reductions, indexing, variables, functions and the remaining APL operations
are not yet compiled.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.apl > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 27 compiler tests and 42 exact interpreter/native
output comparisons passed for the documented scalar/vector subset.

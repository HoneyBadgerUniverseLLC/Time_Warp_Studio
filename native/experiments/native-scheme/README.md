# Scheme native compiler experiment

This strict subset emits standalone C11 code without embedding the interpreter.
Each nonblank line contains exactly `(display value) (newline)`, where value is
a printable ASCII string without escapes, or a bounded numeric expression.
A separate line may define a numeric binding using `(define name expression)`.

Numeric expressions are integer literals from -32768 to 32767, references to
previously defined bindings, or exactly two numeric operands in a parenthesized
`+`, `-` or `*` expression. Expressions may nest up to 32 levels. Arithmetic
is generated as C operations with signed 32-bit runtime range checks. Up to
1024 case-sensitive bindings are supported, with ASCII identifiers beginning
with a letter, followed by letters, digits or hyphens (maximum 32 characters).
Duplicate definitions and reserved form names are rejected. Spaces and CRLF
are accepted; unsupported forms, escapes and trailing tokens produce diagnostics
and no partial C. Source is limited to 1 MiB.

Lexical scopes, lambdas, lists, recursion, interactive I/O and other Scheme
forms are not yet supported by this subset.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.scm > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --scheme-cli /path/to/scheme_cli
```

Mac ARM64 qualification: 41 compiler tests and 24 exact comparisons using
the dedicated native Scheme interpreter passed within the documented subset.

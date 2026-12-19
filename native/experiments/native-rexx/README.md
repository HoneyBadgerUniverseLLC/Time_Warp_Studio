# REXX native compiler experiment

This strict subset emits standalone C11 without embedding an interpreter.

```rexx
x = 2
y = 3
SAY "Sum:"
SAY x + y
```

One statement per line: `SAY` followed by a single- or double-quoted printable
ASCII literal or a numeric expression; or a numeric variable assignment.
Keywords and variable names are case-insensitive. Numeric expressions are a
signed decimal integer (-32768 through 32767), a previously assigned numeric
variable, or two such operands with one binary + or - operation. Result values
are checked at runtime against the signed 32-bit range. Identifiers start
with an ASCII letter followed by up to 31 letters, digits or underscores.
Reserved or ambiguous statement names are rejected. Up to 1024 variables
are supported; assignment and output execute in source order.

Leading/trailing ASCII spaces and CRLF are accepted. Control bytes, non-ASCII
bytes, doubled quotes, undefined numeric variables, chained expressions and
unsupported statements fail with diagnostics and no generated C. Source is
limited to 1 MiB. String variables, procedures, control flow, lists and other
REXX features are not part of this compiler subset.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.rexx > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 28 compiler tests and 19 exact interpreter/native
output comparisons passed for the documented subset.

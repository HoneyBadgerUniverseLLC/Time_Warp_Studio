# FOCAL native compiler experiment

This strict text-output subset translates numbered FOCAL statements to C11
without embedding an interpreter. Each nonblank line consists of a two-digit
group, a dot, a two-digit step, spaces, case-insensitive `T` or `TYPE`, spaces
and either a single double-quoted ASCII literal, a signed decimal integer
(-32768 through 32767), or two of those integers separated by one + or -
operator. Numeric output has two decimal places, matching the interpreter.
Text, spaces and empty literals are
preserved, and statements execute in source order, matching the interpreter.
Spaces and CRLF are supported; tabs and unsupported statements fail with a
diagnostic and no generated C. Source is limited to 1 MiB.

Variables, chained or parenthesized expressions, formatting directives, branches, loops,
input and other FOCAL statements are not yet compiled.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.focal > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 48 compiler tests and 30 exact interpreter/native
output comparisons passed for the documented text and bounded arithmetic subset.

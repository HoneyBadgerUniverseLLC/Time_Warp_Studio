# Scheme native compiler experiment

This strict literal output subset emits standalone C11 code. Each nonblank
line contains exactly `(display value) (newline)`, where value is a
double-quoted printable ASCII string without escapes, or a signed integer
from -32768 to 32767. Spaces and CRLF are accepted; no other expressions,
forms, escape sequences or trailing tokens are compiled. Invalid input
produces no partial C, and source is limited to 1 MiB.

Lexical variables, lambdas, expressions, lists, recursion and the rest of the
Scheme dialect still need compiler support.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.scm > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --scheme-cli /path/to/scheme_cli
```

Mac ARM64 qualification: 27 compiler tests and 17 exact comparisons using
the dedicated native Scheme interpreter passed within the documented subset.

# Smalltalk native compiler experiment

This strict text-output subset emits C11 without an embedded interpreter.
Each nonblank line is a case-sensitive `Transcript show:` followed by a
space, a single-quoted printable ASCII string or bounded integer expression,
and `; cr.`. Standalone numeric expressions are also supported: only the
final expression is echoed. Statements must be separated by periods. A doubled
apostrophe in the string emits one apostrophe. Backslashes, spaces and
empty strings are preserved. Numeric expressions use nonnegative signed-32-bit
integer literals and up to 256 binary +, -, and * messages evaluated
left-to-right at runtime with checked signed-32-bit results. Transcript and
final-expression output each end in one newline.

Invalid input, trailing tokens and unsupported expressions are rejected with
no partial C. Source is limited to 1 MiB. Messages other than this form,
objects, blocks, variables, broader numeric semantics and control flow are not yet compiled.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.st > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Mac ARM64 qualification: 34 compiler tests and 21 interpreter/native
comparisons passed within the documented subset.

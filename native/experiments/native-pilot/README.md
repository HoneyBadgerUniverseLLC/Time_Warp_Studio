# Native PILOT-to-C Frontend

Experimental C++20 CLI that compiles a subset of PILOT to C11. No interpreter embedding.

## Scope

- `T:`: literal text; numeric `#name` substitution.
- `C: #name = expression`: bounded integer variable assignment.
- `R:`: ignored remark lines.
- `E:`: final end statement.
- Case-sensitive ASCII-letter labels (`*LABEL`) and unconditional forward
  jumps (`J: LABEL`) in programs without numeric computation or substitution.

Numeric expressions contain one signed decimal literal (-32768 through 32767)
or previously assigned `#variable`, optionally followed by + or - and a
second such operand. Variables are case-insensitive, with ASCII letter or
underscore first, then letters, digits or underscores, up to 32 characters.
Unassigned numeric references in computation are rejected; unassigned markers
in text remain literal. Arithmetic is emitted to C with signed 32-bit runtime
range checks. At most 1024 numeric variables and 1 MiB source are supported.

## Limitations

String substitution, input, matching, conditional/backward jumps, subroutines,
and combining numeric computation/substitution with jumps or labels are not
supported by this subset. Unsupported source is rejected with no partial C.

Mac ARM64 qualification: 21 compiler tests and 20 exact interpreter/native
output comparisons passed within the documented subset.

## Build and test

```sh
c++ -std=c++20 -Wall -Wextra -Werror -pedantic main.cpp -o frontend
./frontend program.pilot > program.c
cc -std=c11 -Wall -Wextra -Werror -pedantic program.c -o program
./program
python3 -B test_compiler.py -v
python3 -B differential_test.py --lang-cli /path/to/lang_cli
```

Text chunks are encoded as fixed three-digit octal strings in C source. No raw
source text is interpolated into C. A final empty E: is required. The frontend
is available through the desktop Run menu's native build actions.

## License

AGPL-3.0-only

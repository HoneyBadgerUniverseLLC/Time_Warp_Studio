# Native PILOT-to-C Frontend

Experimental C++20 CLI that compiles a subset of PILOT to C11. No interpreter embedding.

## Scope

This frontend supports only:

- `T:` - Type literal text (trimmed outer spaces, internal spaces preserved)
- `R:` - Ignored remark lines
- `E:` - Final end statement
- Blank lines (ignored)
- Labels (`*LABEL`, ASCII letters only, case-sensitive to match the interpreter)
- Unconditional forward jumps (`J: LABEL`)

## Limitations

The following are **NOT** supported and will cause compilation errors:

- Variable substitution (`$NAME` or `#NAME`)
- Backward jumps, duplicate/undefined labels, and conditional jumps (`JY:`, `JN:`)
- Conditionals (`IF...THEN`)
- Input (`A:`)
- Matching (`M:`)
- Computation (`C:`)
- Subroutines (`U:`)
- Any other PILOT commands

## Usage

```bash
native-pilot-compiler SOURCE.pilot > OUTPUT.c
cc -std=c11 -Wall -Wextra -Werror -pedantic OUTPUT.c -o program
./program
```

## Example

```pilot
T: Hello, World
E:
```

Compiles to C:

```c
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    if (puts("Hello, World") == EOF) return 1;
    return 0;
}
```

## Output Format

Text is encoded as fixed 3-digit octal strings in C source. No raw text interpolation into C code.

Source is limited to 1 MiB of printable ASCII with LF or CRLF line endings. A final empty E: is required. This is not full interpreter parity; no IDE integration yet.

Run qualification: `python3 native/experiments/native-pilot/test_compiler.py -v`.

## License

AGPL-3.0-only

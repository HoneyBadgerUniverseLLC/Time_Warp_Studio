# REXX Native Compiler experiment

A strict subset of REXX that compiles to C11 with `puts()` calls. No interpreter embedded, no run from compiler.

## What a program looks like

```rexx
SAY 'Hello, World!'
```

Generates:

```c
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    if (puts("Hello, World!") == EOF) return 1;
    return 0;
}
```

## Rules

- **One SAY per line**: Each nonblank line must be exactly `SAY` followed by a quoted literal.
- **Case-insensitive keyword**: `say`, `Say`, `SAY` are all valid.
- **Quotes preserved**: Single or double quotes, case-sensitive matching inside.
- **Spaces trimmed outside literal**: Leading/trailing ASCII spaces is removed before/after the quote.
- **Bytes preserved inside literal**: All bytes (including spaces) are kept exactly as written.
- **No EXIT needed**: Script ends at EOF.
- **ASCII only**: Control bytes (<32) and non-ASCII (>126) rejected.
- **Size limit**: Source must not exceed 1 MiB.

## Rejects

- Any line without `SAY` keyword
- Missing opening or closing quote
- Doubled quotes inside literal
- Trailing tokens after the closing quote
- Control characters or non-ASCII bytes
- Multiple statements per line

## Commands used here

| Word | What it does |
| --- | --- |
| `SAY '...'` | Prints a value and ends the line |

## Next

Run the actual compiler tests with `python3 native/experiments/native-rexx/test_compiler.py -v`.

This is a deliberately restricted experiment, not full REXX parity or IDE integration.

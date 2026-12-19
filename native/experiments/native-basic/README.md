# Native BASIC compiler experiment

This independent C++20 frontend emits C11 from a strict, line-numbered BASIC
subset; an external host C compiler then produces a real native executable.
It neither embeds the interpreter nor launches any source or generated code.

Supported: positive increasing line numbers, REM, LET with an integer literal
or previously defined variable, PRINT of that expression or quoted printable
ASCII text, one optional integer addition or subtraction, GOTO, IF with a single integer comparison and THEN a numbered target, and a final END. Branch targets must identify existing lines. Branching programs enforce a one-million-statement runtime limit; reading an uninitialized variable fails at runtime.
Variables are case-insensitive. Integers are signed 64-bit, checked at runtime
for arithmetic overflow. Source is limited to 1 MiB. Unsupported syntax and
malformed source fail with no C output. This intentionally differs from the
general BASIC interpreter's numeric and formatting behavior; full language
parity is not established.

Build and run the independent test:

    python3 native/experiments/native-basic/test_compiler.py -v

It compiles the frontend, generates C, compiles and runs native executables in
temporary directories, and checks rejection cases. The compiler is available through the desktop Run menu’s native build actions.
Full project and installer qualification remain separate.

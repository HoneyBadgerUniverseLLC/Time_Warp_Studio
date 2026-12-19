# Native compiler qualification

The desktop native build actions invoke independently compiled frontends for
all ten Studio languages. Each frontend emits C11 and builds a standalone
executable rather than copying the interpreter into the output. The current
frontends compile subsets; a successful sample or a green subset regression
suite is not complete language qualification.

The [language reference](../languages/reference.md), the actual interpreter
implementations, the language tutorial programs and the existing interpreter
regression corpus define the target dialects. External standard dialects are
not presumed to be implemented. The following table tracks tutorial-level
milestones; the reference and interpreter corpus contain additional cases
that must also be inventoried and tested.

| Language and tutorial | Native subset qualified | Remaining tutorial milestones |
| --- | --- | --- |
| [BASIC](../languages/tutorials/basic.md) | Numbered LET, PRINT, REM, END, bounded checked integer expressions, numbered GOTO and IF/THEN | PRINT separators and full numeric semantics, counted loops, arrays, subroutines, graphics |
| [PILOT](../languages/tutorials/pilot.md) | Literal T, R, E, forward J/labels; straight-line C numeric variables and T numeric substitution | String variables, numeric control-flow composition, full jumps, subroutines, accepting answers, matching |
| [REXX](../languages/tutorials/rexx.md) | Literal SAY, checked integer variables and arithmetic | Text joining and parsing, loops, decisions, text functions, subroutines, turtle |
| [Forth](../languages/tutorials/forth.md) | Bounded integer stack, arithmetic, output, nonrecursive colon words | Complete stack words, decisions, loops, memory and variables, turtle |
| [Logo](../languages/tutorials/logo.md) | Literal words, bounded integer variables, MAKE, PRINT, SUM/DIFFERENCE/PRODUCT | Lists, pen and movement, REPEAT, procedures, recursion |
| [FOCAL](../languages/tutorials/focal.md) | Numbered TYPE literals and bounded numeric arithmetic | Full numeric formats, variables, sign branching, FOR, DO/RETURN, turtle |
| [COMAL](../languages/tutorials/comal.md) | Numbered PRINT text, bounded integer assignments and arithmetic | String variables, formatting and separators, selection, loops, procedures/functions, turtle; arrays in the reference |
| [APL](../languages/tutorials/apl.md) | Bounded scalar and vector arithmetic, scalar extension, negative output notation | Full right-to-left evaluation, higher-rank arrays, additional pervasive functions, shape, reordering/selection, reduce/scan, turtle |
| [Smalltalk](../languages/tutorials/smalltalk.md) | Literal transcript output, bounded numeric binary messages and final expression echo | General messages and full precedence, variables/blocks, classes/methods, turtle |
| [Scheme](../languages/tutorials/scheme.md) | Literal display/newline, bounded numeric expressions and top-level bindings | Full numeric semantics, lexical scoping and lambdas, conditionals, lists, recursion/loops, turtle |

## Acceptance gates

For each language:

- Inventory every reference command and interpreter-supported semantic feature.
  Map each to real native executable tests, including the existing interpreter
  regression cases and tutorial programs. Track any intentionally unsupported
  feature explicitly; it prevents full qualification until resolved.
- Compare exact output and externally visible behavior against independent
  expected results and the actual interpreter, including error cases,
  numeric boundaries, control-flow behavior, escaping and invalid syntax.
  Do not make a comparison pass by excluding a failing supported case.
- Validate generated C with strict C11 warnings; exercise runtime errors,
  resource bounds and sanitizers where available. No user code executes
  during compilation. Native executables must not use an interpreter fallback.
- Exercise the real desktop Build and Build & Run actions, cancellation,
  diagnostics, new output path protection, unsaved source snapshots and
  successful artifacts. Qualify interactive input and graphics where supported
  by the language; current native jobs have closed stdin and bounded runtime
  and output, so those interactive features are not yet qualified.
- Run the complete CTest suite, all compiler and differential tests, driver
  acceptance tests, documentation and security checks, and hosted CI for the
  exact candidate commit. Test supported desktop build/install architectures.

Do not designate any compiler as fully qualified until all relevant gates pass
and the reference and actual interpreter coverage is accounted for.

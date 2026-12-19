# Time Warp Studio 20: lineage and native compiler program

Development audit, 2026-12-19. This is an evidence-led successor plan, not a
claim that all historical capabilities have been restored. Original repositories
and archive volumes remain unchanged.

## Sources and qualification

- JAMES IDE: recovery commit e419eb5, original 9fd9c6f (October 2025).
  BASIC, simple PILOT and Logo independently generated C and were compiled
  with the host C compiler to ARM64 Mach-O. Fresh binaries ran with only
  system libSystem linked. BASIC printed 1, 2, 3; PILOT printed its message;
  Logo closed a four-sided path and wrote a PPM. The advanced PILOT compiler
  failed in code generation with a type error. Negative tests demonstrated
  basic/simple PILOT silently discard unsupported statements. The old compiler
  manager also requests non-existent class names or interprets boolean
  results as dicts. Do not transplant these defects.
- JAMES III: mixed-language lexer/parser/AST interpreter, Python bridging
  and shared variables, not native compilation. Preserve separate modes
  and treat cross-language execution as explicit, trusted and testable.
- TempleCode IDE: recovery commit 2ce09a6, ancestor Time Warp II 3d34fae.
  MIT license. Full test suite from isolated git archive: 712 passed,
  coverage gate passed (63.99%). BASIC control flow, PILOT dialogue and Logo
  graphics in one language, plus lists/maps, modules, JSON, regex, structs,
  enums, type facilities, procedural/functional constructs and debugging.
  These are language/reference candidates, not a promise of complete native
  parity. No native TempleCode executable compiler found in this checkout.
- Original Python 1.0/1.1: deterministic assistance, learning, multi-tab UI,
  plugins and graphics. Rust 0.1 and II 2.0: TW BASIC/Pascal/Prolog ideas,
  structured parser, unified output/graphics and interactive prompts.
  Super-PILOT 2.1/3.x snapshots: TempleCode and multiple platform
  implementations (Python, Rust, Apple, Windows, DOS, Web). Source/README
  review only; these platform implementations still require qualification.
- Studio history: 176 reference records spanning 117 distinct Git trees
  (tags, local HEADs and untagged VERSION-change commits), 2,855 candidate
  file occurrences. Selected source review indexed 92 distinct feature
  blobs (38,955 lines), zero read failures. A filename or declaration is
  not proof of functional behavior. Original release notes, feature parity
  ledger, historical inventory, source and tests are the decision evidence;
  untagged non-VERSION commits, disconnected archives and untracked working
  trees still need targeted inspection.
- Native 35.1: preserve all ten engines, projects, reverse debugging where
  supported, graphics/sound, REPL, notebooks, SQL, classroom, local analysis,
  optional AI, API, and Classic. Existing twc/standalone export actually
  appends source to a player; it is not native language code generation.
  Keep player export as a separate supported artifact type.

Mac Studio audit evidence is held beside the TransWarp worktree in
`lineage-inventory/` (tagged and expanded tree indexes, version history,
feature-source-evidence.json). Compiler and TempleCode test evidence lives
in isolated JAMES-compiler-review and TempleCode-review directories.

## Product decisions and proposed implementation order

| Area | Best evidence | Studio 20 direction |
| --- | --- | --- |
| Native compilation | JAMES C emitters, early Time Warp compiler.py | Real compiler frontends, shared typed intermediate representation, explicit native target and runtime ABI; no source-appending disguised as compilation |
| Mixed-language development | JAMES III, TempleCode, Rust TW BASIC | Add TempleCode compatibility as its own dialect; explore typed interop and multi-language projects without changing classic semantics |
| Development workflows | v6 refactoring/metrics and project templates; 35.1 | Project graph, semantic rename/preview, navigable diagnostics, build/run configurations, templates, test runner |
| Debugging and profiling | JAMES visual debugger, historic performance profiler, current native debugger | Source-mapped build/debug, variable trees, measurable hotspots, bounded timelines; preserve existing reverse debugger |
| Comparative development | v6 MultiLanguageComparator | Side-by-side equivalent programs and validated results, not forced translation |
| Extensibility | JAMES manifests, v13 plugin loader; native JSON-RPC | Versioned opt-in extension API with isolated processes and explicit capabilities; don't auto-import historical plugins |
| Hardware and retro targets | JAMES peripherals, v9 simulator, DOS and embedded editions | Simulation-first optional targets and explicit hardware permissions; don't reintroduce entire emulator suite by default |
| Education and UX | 1.x tutorials, learning analytics, native learning and workspace presets | Keep uncluttered Mac-first design with optional learning mode; accessible light defaults and advanced tools progressively disclosed |

## Compiler acceptance contract

1. Start with a small, explicitly documented strict BASIC subset, then PILOT
   and Logo using shared source locations/IR and audited runtime primitives.
   Expand against actual interpreter behavior, not the historical emitters'
   guesses. Unsupported syntax must produce a located diagnostic and no
   executable. Add TempleCode after a dialect corpus is established.
2. Compile user source to native code (initially portable C or C++ followed
   by an installed, explicitly discovered compiler). Use argument vectors,
   bounded subprocesses, intermediate build directories, and atomic output
   publishing; never execute generated programs merely to compile them.
3. Test output, input, errors, integer/string semantics, loops, branching,
   graphics, runtime limits, and interpreter/native differential results.
   Test corrupt/untrusted input, output collisions and toolchain failure.
   Report exact supported constructs, never claim full language coverage
   before the corpus passes.
4. Distinguish interpreted Run, native Build, Run Executable, and player
   export in the IDE and CLI. Provide source-mapped diagnostics, debug/release
   profiles, artifact dependencies, target architecture and compiler version.
5. Initial host macOS ARM64, then macOS x86_64/Linux and Windows as toolchains
   and tests qualify; cross-target adapters later. Preserve license notices,
   audit runtime licensing and generated-artifact distribution obligations
   before release. JAMES README asserts MIT but lacks a tracked root license;
   do not copy its code until provenance/grant is confirmed. Do not impose
   licensing claims on the user's source or outputs.
6. External language toolchain adapters can expand the IDE (C/C++, Rust,
   Python, Pascal, COBOL, Fortran, etc.) but are distinct from Studio 20-owned
   compiler frontends; toolchains must be detected and their availability
   shown honestly.

No release, tags, external publication, app-store changes, or automatic
migration. Working development branch remains independent of the published Time Warp 35.x release series.

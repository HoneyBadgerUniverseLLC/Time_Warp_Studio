# Studio 35 — A1 audit

The A1 milestone: reproduce the baseline, inventory the product, and record
reproducible defects with priorities. Nothing here changes behaviour; the
defects below are recorded in the [acceptance ledger](ACCEPTANCE.md) and are
fixed in A2 or later.

## Baseline

| What | Reading |
| --- | --- |
| HEAD | `8e7aa7b37948683dc1456547f03866c305228e5b` on `development/studio-35` |
| Baseline of record | Studio 34 candidate `a37f43a4f03e5127bd2dcbbbe42bd11d88776189` |
| VERSION | `34.0.0` (unchanged; the 35 candidate is a planning label, not a tag) |
| Host | macOS 27.3, Apple Silicon (M5 Max); AppleClang 21.0.0, CMake 4.1.0, Qt 6.9.0, Ninja 1.13.1 |

The Mac is a development host, not a production target. Its linker cannot see
the `AGL` framework that Qt 6.9 requests and that the CommandLineTools SDK no
longer ships, so the configure below passes a `CMAKE_PROJECT_INCLUDE` that
defines `WrapOpenGL::WrapOpenGL` against `OpenGL::GL` before Qt is found. That
workaround is a build host fix held in `/tmp`, not a tree change, as recorded in
the [feature parity ledger](../feature-parity-ledger.md).

## What was run

Configure and build, then every gate `make test-all` names, run separately so
each result is recorded on its own.

```bash
cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release -G Ninja \
  -DCMAKE_PROJECT_INCLUDE=/tmp/tws-wrapopengl-host-fix.cmake
cmake --build native/build -j
```

| Gate | Result |
| --- | --- |
| `cmake --build native/build -j` | 118 of 118 targets linked, `-Wall -Wextra -Wpedantic -Wshadow -Wcast-qual -Wuseless-cast -Wlogical-op -Wnull-dereference -Werror` |
| `ctest --test-dir native/build --output-on-failure` | 26 of 26 suites passed, 11.44 s |
| `make smoke` | all 67 example programs ran |
| `make command-matrix` | all 535 command rows behaved |
| `make repl-matrix` | all 535 rows behaved through the REPL |
| `make golden-check` | 432 language programs agreed, 0 differed, 12 documented divergences; Scheme 168 agreed, 0 differed, 24 documented divergences; 636 programs total |
| `make teach-check` | 20 lessons, 60 checkpoints |
| `make doc-links` | 181 checked, all resolve |
| `make doc-claims` | 69 files, no false claims |
| `make lint-md` | 69 files, no issues |
| `make tree-check` | no Python outside `editions/` (726 files checked) |
| `make registry-check` | one table, 329 source files checked |
| `make structure-check` | none over budget (386 source files checked) |
| `./native/tools/docs/build/time_warp_docs version` | both hand-written copies match 34.0.0 |
| `time_warp_teach plans --write docs/lessons/plans` then `git diff --exit-code` | clean; generated plans match the committed ones |

The JSON-RPC smoke and the executable-generation smoke were also run:

```bash
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"studio.info"}' | ./api
TIME_WARP_SKIP_BUILD=1 ./twc Examples/basic/hello.bas -o /tmp/hello_tws
/tmp/hello_tws --screenshot /tmp/hello_out.png --size 640x480   # offscreen; exit 0
```

The API answers with version 1.0 and the ten languages, and `twc` produces a
runnable player artifact. The `--screenshot` invocation is the one that works;
the guide's `--no-svg` recipe does not, and is recorded as defect A1-01.

## Measurements

Recorded with the same commands the later freeze milestone will reuse, so a
regression is a difference against these numbers rather than an invented score.

| Measurement | Command | Value |
| --- | --- | --- |
| IDE cold start to a rendered frame (offscreen) | `/usr/bin/time -l` around `time_warp_ide --screenshot --size 900x600` with an isolated `TIME_WARP_DATA_DIR` | about 0.2 s real; about 81 MB resident |
| `time_warp_check` per program | `/usr/bin/time -l` around `time_warp_check Examples/basic/hello.bas` | about 10 ms real; about 12 MB resident |

The earlier [feature parity ledger](../feature-parity-ledger.md) recorded "about
2 s to a live event loop" for the IDE; that reading measured a different point in
start-up and is not compared with the frame-render reading above. Both figures
are host-relative and will be replaced by Linux desktop readings during B2.

## Inventory

- **Languages.** Ten executors, one registry table. `smoke` runs 67 of the 68
  shipped examples (`basic/star_patrol.bas` is exercised by `lang_tests`); the
  golden corpora pin 444 language and 192 Scheme programs.
- **User journeys.** The documented journeys are in [the IDE](../../user/the-ide.md):
  run a program, a program with a screen, projects, the REPL bar, debugging,
  the Code Assistant, Learning mode, SQL, the embedded terminal, and the
  workspace presets. The suites that pin these journeys pass offscreen; a real
  desktop walkthrough is a Linux task.
- **Accessibility.** 35 themes as data, high-contrast variants, font-scale
  presets, focus mode, CRT settings, and the shortcut table. `ui_layout_tests`
  passes, including its workspace-preset and reset coverage. Contrast, focus and
  keyboard-only use still need a real desktop check.
- **Security.** The surface is as [SECURITY.md](../../../SECURITY.md) states:
  offline, no sockets, the file fence in one directory, the serial-port
  allow-list, SQL only through the chosen file, and the run budget. The
  supported-versions table in that file is stale and is defect A1-02.
- **Save and recovery.** Autosave, version history, save/open and document
  lifecycle are covered by `editor_services_tests` and `ui_document_tests`,
  which pass. Crash recovery needs the dedicated exercise planned for B2.
- **Dependencies.** Qt 6 (Widgets, Core, Gui, Svg, PrintSupport, DBus), SQLite
  and zlib. No interpreter and no Python outside `editions/`; `tree-check`
  passes.
- **Upgrade behaviour.** Preset and settings isolation are pinned by
  `ui_layout_tests`. An upgrade from a live 33.0.0 profile is not verifiable on
  this host and is scheduled for the disposable-profile exercise in B2.
- **Packaging.** The artifact set is [release.md](../release.md); producing it
  needs Linux CI (the candidate workflow) and cannot be verified on this host.

## Findings

No P0 or P1 defect reproduced at the baseline: every suite and every gate passes.
Two P2 documentation defects were reproduced.

| ID | Priority | Summary | Source | Fix milestone |
| --- | --- | --- | --- | --- |
| A1-01 | P2 | `--no-svg` smoke recipe is stale; the generated player rejects it | [testing.md](../testing.md) | A2 |
| A1-02 | P2 | Security supported-versions table omits 33.x | [SECURITY.md](../../../SECURITY.md) | A2 |

Full details, including reproduction and the proposed minimum change, are in the
[defect register](ACCEPTANCE.md#defect-register).

## What cannot be verified on this host

- Real Linux desktop and ARM64 behaviour, including keyboard-only use, contrast
  and narrow-window checks.
- Package installation, launch, checksums and provenance.
- Upgrade from a live 33.0.0 profile.
- Performance on modest hardware against the v34 reading.

These are distinct Linux tasks, recorded as pending in the
[acceptance ledger](ACCEPTANCE.md), and are not claimed here.

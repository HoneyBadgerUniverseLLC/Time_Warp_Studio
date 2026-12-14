# Studio 35 — Ultimate acceptance ledger

The final Studio 35 candidate: the offline Code Assistant that shipped in Studio 34, with
the genuine AI coding assistant restored beside it as an optional layer. This page records
what was changed, how it was tested, what remains unverified, and the exact revision an
owner can approve.

Status: **candidate for owner sign-off**, not released. Version 35.0.0. Draft [PR #41](https://github.com/HoneyBadgerUniverseLLC/Time_Warp_Studio/pull/41) tracks qualification. No release tag has been created.

## Candidate revision

| What | Value |
| --- | --- |
| Worktree | `development/studio-35-ultimate` |
| Starting commit | `e665a1b` (the existing Studio 35 candidate) |
| Candidate commit | the commit that contains this file; `git log -1` names it |
| Product version | `35.0.0` (`VERSION`, unchanged) |
| Development host | macOS 27.3, Apple Silicon; AppleClang, CMake 4.1.0, Qt 6.9.0, Ninja 1.13.1 |
| Supported native targets | Linux x86-64 and ARM64. macOS is the development host, not a new distribution promise |

## Provenance and licence

The restored subsystem is adapted from the recovered Studio 24.0.0 checkout:

| What | Value |
| --- | --- |
| Reference tree | `../Reference-Studio-24-AI` (read-only, not a shipping component) |
| Reference revision | Studio 24.0.0, commit `1da96f1`, 2026-10-29 |
| Reference licence | MIT, Copyright (c) 2025 Honey Badger Universe |
| This repository | AGPL-3.0-only |
| Compatibility | MIT is compatible with AGPL-3.0-only. The adapted files keep their MIT SPDX line and a provenance note; the repository's own files stay AGPL-3.0-only |

No user settings, credentials, home data, builds or binaries were copied. The reference's
CHIP-8 and HB-1 interfaces were not imported: those machines live in their own projects,
and the assistant advertises only the ten languages in `native/include/timewarp/lang/registry.hpp`.

## Delta audit

The starting candidate at `e665a1b` had a deterministic offline assistant only:
`native/src/ui/assistant.cpp`, its panel, its suite and four Tools entries. It had no
configuration, transport, provider UI, key handling, conversation, streaming, command-line
tool or tests for any of those.

| Gap | Resolution |
| --- | --- |
| No configuration model | `timewarp::ai::Config`, with clamping, environment overrides, consent and a file/keyring seam |
| No transport | `timewarp::ai::Client`: OpenAI-compatible and Anthropic, streaming, cancellation, timeouts, redaction |
| No prompts | `timewarp::ai::system_prompt` and `build_prompt`, built from the ten-language registry |
| No conversation | `ConversationStore`, opt-in, twelve turns, owner-only |
| No key storage | `keyring` over `libsecret` where available, else the settings file restricted to its owner |
| No Ask UI | The Assistant page gains an **Ask** tab; a settings dialog names the endpoint, consent and limits |
| No editor completion | Ghost-line support in the editor, with debounce, stale-answer rejection, Tab/Esc |
| No command-line tool | `time_warp_ai` |
| No tests or documentation | `ai_tests`, `ai_client_tests`, extended `assistant_tests`, the AI guide and this ledger |

## Staged implementation

The work was done in test-backed increments, in this order:

| Stage | Change | Left green |
| --- | --- | --- |
| 1 | Reproduce the baseline at `e665a1b`: Release build and 26 suites | 26/26 |
| 2 | Restore `timewarp::ai`: configuration, prompts, conversation store, key seam, client; `ai_tests` | New suite; existing suites unchanged |
| 3 | Ask page, settings dialog, consent, discovery, preview; `assistant_tests` extended | UI suites |
| 4 | Editor ghost line and the window's second client | Editor suites |
| 5 | `time_warp_ai`; exercised against a loopback mock | CLI answers and lists |
| 6 | Menus, palette visibility, screenshots, the AI guide and this ledger | Every documentation gate |
| 7 | Final `make test-all`, Debug tree, sanitizer tree | Recorded below |

## What was restored

- **Offline analysis is unchanged.** Analyze, Explain, Explain Error and Suggest
  Improvement keep their rules, keys and undoable edits. The page's default half is
  Analysis, so a build with no service still opens on something useful.
- **Ask is optional.** Tools > Ask the Assistant to Explain / Fix, Ask About the Last
  Error, and Assistant Settings. No AI action has a keyboard shortcut, because a key
  pressed by accident would spend a request.
- **Three states, named on the page:** Offline only, Local AI, Online AI. The state is
  derived from the endpoint's host, not from a remembered preset.
- **A preview before sending.** The page says whether the program, the selection or only
  the words would go, the file name, the provider and the host.
- **Local first.** Ollama and LM Studio are presets. A local endpoint needs no key and no
  consent. A remote endpoint needs both an `https` address and the consent box.
- **Discovery and a test.** `GET {base}/models` fills the model chooser. No model name is
  baked into a preset. Test connection sends one short question.
- **Conversation, streaming, Stop, Insert, Copy, token counts.** Insert takes the longest
  fenced block and is one undo step. Nothing executes.
- **The suggested next line** is off by default, waits 700 ms, offers one line, accepts
  with Tab, dismisses with Esc, and drops an answer whose text-before-caret changed.
- **`time_warp_ai`** reads the same configuration: `check`, `config`, `models`, `ask`,
  `explain`, `fix`, `comment`, `translate`, `write`.
- **The ten languages only.** The prompt is built from the registry; a test fails if a
  language is added and the prompt does not name it. CHIP-8 and HB-1 are not advertised.

## Security and privacy controls

| Control | Where | Test |
| --- | --- | --- |
| Off by default; no endpoint, account or startup network activity | `Config`, `MainWindow::buildAssistant` | `test_readiness`, `test_the_ai_page_is_quiet_until_configured` |
| Remote consent, re-asked when the endpoint changes | `Config::ready`, `AiSettingsDialog` | `test_a_remote_endpoint_needs_consent`, `test_a_remote_service_needs_consent` |
| `https` required for a public endpoint; plain `http` allowed only for loopback and private networks with consent | `Config::reachable` | `test_plain_http_is_refused_remotely`, `test_a_private_network_endpoint_is_allowed_with_consent` |
| No certificate bypass; a redirect is refused so the key is never forwarded | `request_for`, `models_request` | `test_request_headers`, `test_parse_errors` |
| Key from the environment wins; a stored key is removable | `config.cpp` | `test_environment_wins`, `test_saved_configuration_round_trip` |
| Key redacted from every error path | `redact` in `Client` | `test_client_reports_and_redacts`, `test_redaction` |
| Bounded program, output, history and reply | `prompt.cpp`, `Config`, `history.hpp` | `test_prompt_truncates_a_huge_program`, `test_saved_configuration_round_trip`, `test_the_conversation_store` |
| Timeout and cancellation; a late reply is dropped | `Client::cancel`, `finishStream` | `test_a_real_timeout_is_a_sentence`, `test_client_cancel_drops_the_answer` |
| One request at a time; a second send supersedes the first | `Client::post` | `test_client_sends_one_at_a_time` |
| Output is text: escaped, never executed, inserted explicitly | `AiPanel`, `insertAssistantCode` | `test_the_editor_shows_and_accepts_a_suggestion`, `test_the_panel_renders_and_applies` |
| Conversations opt-in, owner-only, deleted when unticked | `ConversationStore`, `AiPanel::setConfig` | `test_the_conversation_store` |
| No network when switched off | `Client::send` | `test_disabled_sends_no_request`, `test_client_refuses_an_unusable_configuration` |

## Evidence

All commands were run from the worktree root on the development host. A warning is an
error; the build uses the tree's own warning policy.

| Check | Command | Result |
| --- | --- | --- |
| Configure | `cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release -G Ninja -DCMAKE_PROJECT_INCLUDE=/tmp/tws-wrapopengl-host-fix.cmake` | Passed. The include is a host-only fix for the missing AGL framework, not a tree change |
| Build | `cmake --build native/build -j` | Passed |
| Suites | `ctest --test-dir native/build --output-on-failure` | 28 of 28 passed. `ai_tests` 189 checks, `ai_client_tests` 133 checks, `assistant_tests` 82 checks |
| Debug tree | `make -C native test-debug CMAKE_FLAGS=...` | 28 of 28 suites passed in the unoptimised tree, 44.55 s |
| AddressSanitizer | configured with `-fsanitize=address -fno-omit-frame-pointer -g`, then `ctest` | 28 of 28 suites passed, 68.30 s. Leak detection is not supported on this host, so the Linux ASan job remains the leak gate |
| UndefinedBehaviorSanitizer | configured with `-fsanitize=undefined -fno-sanitize-recover=all`, then `ctest` | 28 of 28 suites passed, 53.68 s |
| Full gate | `make test-all` | Passed: 28 suites; 67 example programs; 535 command rows and 535 REPL rows; 636 corpus programs with 36 documented divergences; 20 lessons and 60 checkpoints; 237 links, 73 files of claims and Markdown, tree, registry and structure all clean |
| Structure | `make structure-check` | 0 allowlisted files, none over budget; 403 source files checked |
| Registry | `make registry-check` | One table; 344 source files checked |
| Tree | `make tree-check` | No Python outside `editions/`; 759 files checked |
| UI scale | `QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1.25 ./native/build/assistant_tests` (also 1.5 and 2) | 82 checks pass at every scale; `ui_layout_tests` passes 1873 checks at each |
| CLI | `time_warp_ai check`, `models`, `explain` against a loopback mock on `127.0.0.1:18081` | `check` exits 1 with "assistant off"; `models` lists two; `explain` prints the streamed answer and exits 0 |

Every row in the table above is **PASS** on the development host. Every item in
[What remains unverified](#what-remains-unverified) is **NOT TESTED**; no row is **FAIL**.

The AI transport is exercised without the internet. `ai_tests` gives the client a
transport of the test's own and covers both request bodies, both reply envelopes, both
streams, a split event, refusals, redaction, cancellation, supersession and consent.
`ai_client_tests` points the real Qt HTTP stack at a server the suite runs on `127.0.0.1`
and covers the OpenAI and Anthropic shapes, a silent server for the timeout, and a
switched-off configuration that must open no connection.

## Screenshots

Captured offscreen with an isolated `TIME_WARP_DATA_DIR`, at 1400x900 and the 900x600
minimum. These are real renders from `time_warp_ide --screenshot`, not mockups.

| State | Picture |
| --- | --- |
| Offline analysis | [assistant-analysis.png](../screenshots/studio-35/assistant-analysis.png) |
| Ask, no service configured | [assistant-ask-empty.png](../screenshots/studio-35/assistant-ask-empty.png) |
| Ask, Local AI with a document open | [assistant-ask-local.png](../screenshots/studio-35/assistant-ask-local.png) |
| Ask, Local AI at the 900-pixel minimum | [assistant-ask-narrow.png](../screenshots/studio-35/assistant-ask-narrow.png) |

The narrow render shows the page's scroll area, which is what keeps the question box and
the buttons reachable when the right dock is dragged small. No control is clipped at
1400x900; at 900x600 the page scrolls rather than squashing its rows.

## Release preparation on December 13

- At `6eb10ac`, the Mac passed 28 suites. The CLI sent only a synthetic BASIC
  example to local Ollama using `hb-coder-7b:32k` and correctly explained the
  output of `10 PRINT 6 * 7`. No hosted service was used.
- The first Linux build rejected a redundant Qt network error cast. The fix
  keeps strict warnings enabled. The installer now includes the assistant CLI.
  The staged Linux and Flatpak builds check that the installed command starts.
- The Flatpak keeps its offline default. The AI guide describes one-session
  network access. Linux package checks remain pending until the new run passes.

## What remains unverified

These are recorded as NOT TESTED, not as passed:

- A live request to a hosted provider. No real key or paid service was used.
- A live request to LM Studio. Ollama was exercised separately above.
- Anthropic's `/v1/models` behaviour on a real account. The dialog's fallback is to type
  the model name.
- Real Linux desktop keyboard-only use, contrast, focus order and the 100/125/150/200%
  text ladder.
- ARM64 desktop and RPM execution.
- Package installation from the candidate artifacts, checksums and provenance.
- Performance and memory against the same-host Studio 34 reading.
- A fresh Trivy or equivalent source/dependency scan in this pass. `security.yml` remains
  the scheduled gate.
- Multi-file project migration, crash recovery after an interrupted write, and the prior
  RPM and replacement-package rechecks. The existing suites and the December 13 record
  cover the parts this change did not touch; they were not re-exercised here.
- An interactive browser smoke. The browser build omits the assistant deliberately.

## Deliberate scope

- The automation API does not gain an `ai.ask` method in this candidate. The historical
  CLI is restored and tested; a blocking AI call inside the line-oriented JSON-RPC server
  is a separate contract change and is not required for the IDE feature.
- The `libsecret` store was not exercised on this host: the macOS build has no
  `libsecret`, so the suite pins `TIME_WARP_AI_KEYRING=file`. The seam and its fallback
  are tested; the Linux system store is a release-host check.
- No new toolbar control was added. The assistant is reached from Tools, the right-column
  page and the command palette, which keeps Essentials quiet.

## Sign-off report for James

Studio 35.0.0 is ready for owner review, not publication.

- The offline assistant is intact on every language and every existing key.
- The genuine AI assistant is back as an optional Ask tab: local or hosted, no service by
  default, explicit consent and endpoint preview, bounded context, redaction, timeout and
  cancellation, no execution of generated code.
- The command-line tool is restored and reads the IDE's configuration; no key is written
  by it.
- 28 suites pass on the development host, including a loopback HTTP test for both
  protocols and a test that a switched-off configuration opens no connection.
- The remaining items are host and account checks (live provider, Linux desktop, ARM64,
  packaging, sanitizers), listed above as NOT TESTED.

Approval requested for: the candidate revision, the privacy wording in
[the AI guide](../../user/ai-assistant.md), and the deliberate omission of `ai.ask` from
this candidate.

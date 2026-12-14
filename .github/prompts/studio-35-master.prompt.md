---
description: Complete Time Warp Studio 35, the definitive edition
agent: agent
---

# Time Warp Studio 35 — definitive edition

Owner mandate: make Studio 35 the final major version, the culmination of
Time Warp. Refine Studio 34, finish useful incomplete workflows, and leave a
maintainable, reliable product. Do not chase novelty. After 35.0.0, maintenance
releases only unless the owner explicitly changes direction.

## Scope and authority

Work exclusively in this worktree on development/studio-35. The baseline is
Studio 34 candidate a37f43a4f03e5127bd2dcbbbe42bd11d88776189; 34 remains under
release qualification. Do not modify its worktree, main, release tags, user
profiles, other projects, or historical archives. Before final integration,
reconcile against the actual released v34 tag, including any late fixes.
Keep VERSION at 34.0.0 until that integration and explicit owner approval
for the 35 candidate; development milestones are planning labels, not tags.
Local commits are allowed after verification. No remote push, merge, release,
deployment, package publication, or destructive cleanup without approval.

Read AGENTS.md, HBSS.md, CONTRIBUTING.md, .github/copilot-instructions.md,
RELEASE_READINESS.md, docs/maintainer/studio-34-ui-refinement.md,
feature-parity-ledger.md and historical-source-inventory.md in the maintainer
directory, docs/user/the-ide.md, docs/maintainer/testing.md, release.md,
docs/project/history.md, and the Studio 35 plan and acceptance ledger.
Inspect source before deciding anything is missing. Treat existing docs as
claims to verify, not proof. Follow the repository's licensing and security
standards.

## Rules

- Preserve the native C++20/Qt6 architecture, ten languages, browser WASM,
  executable generation, graphics, API, debugger, templates, lessons,
  three workspace presets and separately installable MIT Classic edition.
- Linux x86-64 and ARM64 plus browser are production targets; macOS is a
  development host. No new platform promise, separate interpreter, GUI
  framework, or architecture rewrite.
- Offline-first; Code Assistant remains deterministic and local. No external
  AI, telemetry, accounts, network services or new dependencies by default.
- Preserve v34 projects, language behavior, user settings and file formats.
  Use isolated TIME_WARP_DATA_DIR profiles and disposable copies.
- No weakened tests, invented test results, skipped gates, rewritten golden
  answers to mask regressions, or inaccessible/inert controls.
- Keep the UI understated, readable, coherent and keyboard-accessible.
  Every addition must close a documented gap and have a measurable benefit.
- Security-sensitive behavior must remain least privilege and fail closed.
  Never expose real learner data or secrets in fixtures, screenshots or logs.
- Historical sources are read-only. Verify provenance, licenses and attribution
  before including anything. No need to import old code to preserve its ideas.
- Small, reviewable commits; tests for each behavioral correction. Record
  exact commands, commit, environment, results and outstanding limitations.

## Execution order

1. A1 — Audit. Build baseline and run existing tests. Inventory user journeys,
   language parity, accessibility, security, save/recovery, dependencies,
   upgrade behavior and packaging. Record reproducible defects and evidence in
   the ledger; prioritize P0 data loss/security, P1 broken workflows and P2
   polish. Mark speculative enhancements deferred.
2. A2 — Functional completion. Correct documented gaps in editor, debugger,
   assistant, template, learning and ten language workflows. Reuse existing
   abstractions; do not promise dialect conformance beyond documented scope.
3. A3 — UI refinement. Preserve Essentials/Developer/Learning; review every
   menu, dialog, toolbar, empty/error state, shortcut and narrow window.
   Validate contrast, focus, font scaling, keyboard-only use, per-preset
   memory and session recovery. Capture before/after evidence.
4. B1 — Documentation and heritage. Verify the ten tutorials/references and
   one end-to-end showcase per language. Curate an optional documentation
   heritage gallery and timeline from verified sources; preserve Classic.
   No new permanent UI surface unless it fixes a documented usability gap.
5. B2 — Engineering freeze. Recheck clean builds, release/debug, ASan/UBSan,
   parity, golden corpus, smoke and command/REPL matrices, lessons, docs,
   security, performance and memory on modest hardware. Check upgrade and
   crash recovery with disposable profiles. Compare against v34 measurements
   with the same host/configuration; record regressions, not arbitrary scores.
6. RC1 — Integrate released v34 fixes. Require owner acceptance of scope and
   version bump; stage exact-source x86-64/ARM64 packages, AppImage, Flatpak,
   container and WASM using nonpublishing candidate workflow. Independently
   install and launch deliverables; verify checksums and provenance. Real Linux
   desktop and ARM64 testing are distinct from offscreen CI.
7. Final — Request owner approval to merge/tag/publish only after the
   acceptance ledger is complete. Confirm public assets and checksums,
   synchronize branches, record known limitations and document maintenance-only
   policy. No subsequent major release roadmap.

Start with A1 only. Read the actual Makefile and existing test infrastructure.
Create a concise audit report and prioritized ledger with source references,
reproduction and acceptance tests. Do not implement speculative features while
auditing. Report what is complete, what failed, and what cannot be verified.
Proceed to the next milestone only when its entry requirements are met.

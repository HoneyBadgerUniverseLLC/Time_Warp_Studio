# Time Warp Studio 20 — next-generation development

Purpose: evolve the proven Time Warp Studio environment toward a potentially
superior replacement without destabilizing the existing release series.
Baseline: Studio 35.1 qualification commit 79ee218 and its unmodified source
tree (39110ba27331d163f1f83ce080fb2cc6bd874801). The three local 35.1 commits
were imported with their authorship; the baseline passed 28/28 suites.
The TransWarp 0.1.0 experiment becomes Time Warp Studio 20.0.0 on the
original repository's dedicated development/studio-20 branch. This deliberate
number reset preserves all historical release records and the separate
development profile. Historical Studio 20.0.0 and 35.x records are not rewritten.

## Engineering direction

See [lineage and native compiler program](LINEAGE-AND-COMPILERS.md) for the
historical evidence and the executable-producing compiler acceptance contract.

Native compilation is a core requirement, distinct from player export.

- Keep C++20/Qt6 and the ten existing languages working; avoid a rewrite that
  abandons verified interpreters. Preserve project format compatibility.
- Make whole-project workflows a priority: deterministic project inspection,
  workspace-wide search and analysis, named run/debug configurations,
  reproducible tasks, and clear diagnostics across languages.
- Improve responsiveness, accessible desktop interaction and observable
  debugging. Measure against the inherited UI, interpreter and corpus suites.
- Keep local-first, offline-by-default; AI is an optional deliberate action.
  Never copy stored credentials or automatically migrate legacy preferences.
- Separate app name, settings and default data directory. A future importer
  must be opt-in and documented. Existing documents remain user-controlled.
- Treat packaging, external integrations, browser storage and platform
  identifiers as separate release gates. Inherited packaging workflows are
  not approved for Studio 20 publication or migration over earlier installs.
- No public release or claim of replacement until compatibility, performance,
  usability and independent packaging gates pass.

Initial scope: standalone development profile plus read-only project readiness
inspection. Next milestones: uniform project-level diagnostics, richer
debug/run workflow, then cross-platform release qualification.

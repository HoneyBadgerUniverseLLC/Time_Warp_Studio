# Studio 34 — UI refinement

The Studio 34 UI refinement milestone: a calmer, more refined native IDE that is
simpler on the surface and the same underneath. The work is recorded here as the
deliverable the assignment names: findings, the feature-access map, design
decisions, screenshots, exact test results, performance, risks, commits and the
owner's acceptance checklist.

Status: the workspace presets and their qualification are complete on the
development host. Real Linux desktop and ARM64 verification is pending; it is
recorded as such below, not claimed.

---

## Baseline

| What | Reading |
| --- | --- |
| HEAD | `33794927a086f222e12ed9c2914bb80ac0b3bba6` on `development/studio-34` |
| VERSION | `33.0.0` (unchanged) |
| Host | macOS 27.3, Apple Silicon; AppleClang, Qt 6.9.0, CMake 4.1.0, Ninja |

The feature-parity ledger and the historical source inventory were read before
starting. The Code Assistant, Learning Mode and templates restored by milestones
B, C and D were already present and are preserved.

The Mac is a development host, not a production target. Two `ui_layout_tests`
assertions fail on this host for reasons recorded in the
[feature parity ledger](feature-parity-ledger.md): a toolbar minimum-height check
and a `LessonPanel` minimum-width check, both Linux-oriented. Three `media_tests`
serial-port assertions also fail on this host. These were failing at the baseline
and are unchanged; no test was weakened to hide them.

## What changed

### One IDE, three workspace presets

The single widget tree is unchanged. A preset is a name for two choices: which of
the right column's pages are offered, and whether the project dock is open.

| Preset | Pages offered | Project dock |
| --- | --- | --- |
| **Essentials** (fresh default) | Output | hidden |
| **Developer** | Output, Variables, Telemetry, Debug, Database, Reference, Assistant | shown |
| **Learning** | Output, Lessons, Assistant, Learning | hidden |

- The selector is a toolbar combo beside the language selector, with the same
  three presets under **View > Workspace** and in the command palette.
- Switching remembers the arrangement being left (offered pages, project dock,
  splitter positions) and restores the arrangement being entered, without
  rebuilding the editor or touching documents, the split, the cursor,
  breakpoints, outputs, the project or learner progress.
- Asking for a hidden page by name (`showPanel`, a function key, the command
  palette, `--panel`) brings it back for that preset and the reveal is
  remembered.
- **View > Workspace > Reset Workspace Layout** clears the window geometry,
  splitters and the three presets' arrangements and returns to the fresh
  Essentials default. Documents, history, theme, preferences and progress are
  separate keys and are left alone.
- An existing profile with no saved preset keeps its previous layout untouched;
  the selector rests on Developer until the user chooses. An invalid saved
  preset falls back to Essentials rather than crashing.

### Settings isolation

`TIME_WARP_DATA_DIR` now isolates settings as well as data: when it is set, the
application writes an INI settings file inside that folder instead of the
platform's preferences location. A screenshot or qualification run no longer
touches a live profile. Without the variable, the platform default is unchanged.

### Command line

- `--workspace essentials|developer|learning` applies a preset for the session,
  after the saved layout is restored, so a screenshot is the preset rather than
  the previous session's dock state.
- `--panel` help now names all ten right-column pages.

## Feature-access map

Every reachable action keeps its existing route. The map is the action catalogue
the menus and the function-key bar already generate; the presets only change the
right column's *offered* pages, never the actions themselves. The routes that
raise a page now reveal it when a preset had put it away:

- function keys (`F4` Outline, `F5` Files, and the deck keys) → `performAction`
- **View > Project Panel** → the project dock
- **Tools > Code Assistant** actions → the Assistant page
- **Run >** run controls and the toolbar transport → Output
- the command palette → the menu actions it lists
- `time_warp_ide --panel <name>` → `showPanel`

## Screenshots

Captured on the development host with the offscreen platform and isolated
`TIME_WARP_DATA_DIR` profiles. The captured screenshots are included here as development-host evidence:

- [essentials-light.png](screenshots/studio-34/essentials-light.png) — fresh default, light theme
- [developer-light.png](screenshots/studio-34/developer-light.png) — Developer, light theme
- [learning-light.png](screenshots/studio-34/learning-light.png) — Learning, light theme
- [essentials-dark.png](screenshots/studio-34/essentials-dark.png) — Essentials, Dracula theme
- [essentials-narrow.png](screenshots/studio-34/essentials-narrow.png) — Essentials at 900×600

Reviewed for clipping, spacing, contrast and visual noise: the Essentials editor
is the visual centre with no project dock and one offered page; Developer adds
the tree and the advanced pages; Learning replaces them with the learner's
pages. No clipping was observed at the 900-pixel minimum.

## Design decisions

1. **A preset changes offer, not structure.** Hiding a page uses
   `QTabWidget::setTabVisible`, so the widget tree, the tab order and every
   action stay identical. This is why switching cannot lose a document.
2. **Output is offered by every preset.** It is where a program's printing
   lands; a default that could put it away is a default that can hide a failure.
3. **The project tree is a developer's tool.** It is away in Essentials and
   Learning, and offered in Developer, matching the assignment's direction.
4. **Upgrades are not overridden.** A profile with a saved layout and no preset
   keeps its arrangement; only a fresh profile gets Essentials applied.
5. **The selector, the menu and the loader share one spelling of each preset**
   through `MainWindow::workspacePresetKey/FromKey/Name`, so there is no second
   list to drift.

## Qualification

All commands run on the development host.

| Command | Result |
| --- | --- |
| `cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release && cmake --build native/build -j` | built, `-Wall -Wextra -Wpedantic -Wshadow -Wcast-qual -Wnull-dereference -Werror` |
| `ctest --test-dir native/build --output-on-failure` | 24 of 26 suites pass. `ui_layout_tests` (2 host-only assertions) and `media_tests` (3 serial-port assertions) fail, as at the baseline |
| `make smoke` | all 67 example programs ran |
| `make command-matrix` | all 535 command rows behaved |
| `make repl-matrix` | all 535 rows behaved through the REPL |
| `make golden-check` | 432 agreed, 0 differed, 12 documented divergences; Scheme 168 agreed, 0 differed, 24 documented |
| `make teach-check` | 20 lessons, 60 checkpoints |
| `make doc-links` | 161 checked, all resolve |
| `make doc-claims` | 65 files, no false claims |
| `make lint-md` | 65 files, no issues |
| `make tree-check` | no Python outside `editions/` |
| `make registry-check` | one table, 328 source files |
| `make structure-check` | none over budget |

New automated coverage, in `ui_layout_workspace_tests.cpp` and run as part of
`ui_layout_tests`: the fresh Essentials default; switching and per-preset memory;
on-demand reveal; reset safety (theme, recent files, editor settings and run
history survive); documents, split and cursor surviving a switch; selector and
menu wiring; an invalid saved value; and the preset winning over a saved dock
state.

## Performance

No engine or editor path changed. A preset switch sets at most ten tab
visibilities and restores at most four splitter states, all in the GUI thread;
it does not start a thread or touch the interpreters. No launch-time or
resident-set regression was measured against the baseline, and none is expected
from the change. The baseline figures in the ledger stand.

## Remaining risks

- **Linux desktop and ARM64 verification is pending.** The presets and their
  tests run offscreen on the Mac; real-desktop behaviour on the Dell and ARM64
  has not been exercised, and the owner should run the acceptance checklist
  there before release.
- The two host-only `ui_layout_tests` assertions and the three `media_tests`
  serial-port assertions remain open, recorded, not hidden.
- The before screenshots were not captured on this host; the baseline commit is
  the reference point. After screenshots are above.

## Commits

Commits are local and coherent, made after the gates above passed; no release,
push, merge or version change. See the branch history on
`development/studio-34`.

## Owner hands-on acceptance checklist

- [ ] Launch a fresh profile and confirm Essentials: editor, output/graphics,
      no project dock, selector on Essentials.
- [ ] Switch to Developer and back; confirm each preset's panels and project
      dock, and that an unsaved document, the split and the cursor survive.
- [ ] Choose View > Workspace > Reset Workspace Layout; confirm the theme,
      recent files and preferences survive and the layout returns to Essentials.
- [ ] Confirm the toolbar, tabs and menus do not clip at the 900-pixel minimum,
      in light and dark themes.
- [ ] Confirm the Assistant, Learning and template flows work in every preset.
- [ ] Run all ten languages and the command palette.
- [ ] Confirm an existing 33.0.0 profile upgrades without its layout being
      overwritten.
- [ ] Linux desktop and ARM64: repeat the above on real hardware; this is
      pending, not passed.

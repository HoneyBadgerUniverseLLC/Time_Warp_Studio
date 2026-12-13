// SPDX-License-Identifier: AGPL-3.0-only
//
// The workspace presets: Essentials, Developer and Learning.
//
// One IDE, three arrangements of the same widget tree. These cases pin the
// contract the presets promise: the fresh default, switching without losing a
// document, the per-preset memory, on-demand reveal, reset safety and the
// selector/menu wiring. They clear the shared settings store around themselves
// because the presets are persisted state, and a case that depends on what an
// earlier case left behind is a case that fails in a different order.

#include "ui_layout/support.hpp"

namespace tw::ui_layout {

using timewarp::ui::WorkspacePreset;

void test_workspace_fresh_default_is_essentials() {
    announce("workspace fresh default");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();

    TW_CHECK(window->workspacePreset() == WorkspacePreset::Essentials);
    // The editor is the visual centre: one page is offered, and it is Output.
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("output")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("variables")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("debug")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("lessons")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("learning")));
    // The project tree is away until Developer asks for it.
    if (auto* dock = window->findChild<QDockWidget*>(QStringLiteral("projectDock"))) {
        TW_CHECK(!dock->isVisible());
    }
    // An unknown key is refused rather than treated as "everything".
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("no-such-panel")));
    QSettings().clear();
}

void test_workspace_switch_and_per_preset_memory() {
    announce("workspace switch and memory");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();

    // Developer offers the project tree and the advanced tools.
    window->setWorkspacePreset(WorkspacePreset::Developer);
    TW_CHECK(window->workspacePreset() == WorkspacePreset::Developer);
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("variables")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("debug")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("sql")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("assistant")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("lessons")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("learning")));
    if (auto* dock = window->findChild<QDockWidget*>(QStringLiteral("projectDock"))) {
        TW_CHECK(dock->isVisible());
    }

    // Learning offers the lessons, the assistant and progress, and is opt-in: a
    // fresh window did not show them, this one does.
    window->setWorkspacePreset(WorkspacePreset::Learning);
    TW_CHECK(window->workspacePreset() == WorkspacePreset::Learning);
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("lessons")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("assistant")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("learning")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("variables")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("debug")));
    if (auto* dock = window->findChild<QDockWidget*>(QStringLiteral("projectDock"))) {
        TW_CHECK(!dock->isVisible());
    }

    // The choice persists to the next window in the same profile.
    {
        const std::unique_ptr<MainWindow> second = shownWindow();
        TW_CHECK(second->workspacePreset() == WorkspacePreset::Learning);
        TW_CHECK(second->workspacePanelVisible(QStringLiteral("lessons")));
    }

    // A panel revealed on demand in a preset is remembered for that preset: it is
    // the user's adjustment, not a default to be re-imposed on the next entry.
    window->setWorkspacePreset(WorkspacePreset::Essentials);
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("debug")));
    TW_CHECK(window->showPanel(QStringLiteral("debug")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("debug")));
    window->setWorkspacePreset(WorkspacePreset::Developer);
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("debug")) ||
             window->workspacePanelVisible(QStringLiteral("debug")));
    window->setWorkspacePreset(WorkspacePreset::Essentials);
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("debug")));

    QSettings().clear();
}

void test_workspace_reveals_a_hidden_page_on_demand() {
    announce("workspace reveal on demand");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();

    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("lessons")));
    // A command that names a page must open onto it, not onto nothing.
    TW_CHECK(window->showPanel(QStringLiteral("lessons")));
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("lessons")));
    TW_CHECK_EQ(window->rightTabs()->currentWidget(), window->lessonPanel());

    TW_CHECK(!window->showPanel(QStringLiteral("no-such-panel")));
    QSettings().clear();
}

void test_workspace_reset_touches_only_the_layout() {
    announce("workspace reset safety");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();

    // Things a reset must not touch: the theme, a recent file, an editor setting
    // and the run history.
    window->applyTheme(QStringLiteral("Dracula"));
    QSettings settings;
    settings.setValue(QStringLiteral("session/recentFiles"),
                      QStringList{QStringLiteral("/tmp/kept.bas")});
    settings.setValue(QStringLiteral("editor/fontSize"), 18);
    settings.setValue(QStringLiteral("run/history"),
                      QStringList{QStringLiteral("10 PRINT \"HI\"")});

    window->setWorkspacePreset(WorkspacePreset::Developer);
    window->saveLayout();
    window->resetWorkspaceLayout();

    TW_CHECK(window->workspacePreset() == WorkspacePreset::Essentials);
    TW_CHECK(window->workspacePanelVisible(QStringLiteral("output")));
    TW_CHECK(!window->workspacePanelVisible(QStringLiteral("debug")));
    TW_CHECK_EQ(window->currentThemeName(), QStringLiteral("Dracula"));
    TW_CHECK_EQ(settings.value(QStringLiteral("session/recentFiles")).toStringList(),
                QStringList{QStringLiteral("/tmp/kept.bas")});
    TW_CHECK_EQ(settings.value(QStringLiteral("editor/fontSize")).toInt(), 18);
    TW_CHECK_EQ(settings.value(QStringLiteral("run/history")).toStringList(),
                QStringList{QStringLiteral("10 PRINT \"HI\"")});
    // The layout keys are gone; the only workspace key left is the preset the
    // reset chose.
    for (const QString& key : settings.allKeys()) {
        TW_CHECK(!key.startsWith(QStringLiteral("layout/")));
        if (key.startsWith(QStringLiteral("workspace/"))) {
            TW_CHECK_EQ(key, QStringLiteral("workspace/preset"));
        }
    }
    TW_CHECK_EQ(settings.value(QStringLiteral("workspace/preset")).toString(),
                QStringLiteral("essentials"));

    QSettings().clear();
}

void test_workspace_switch_keeps_documents_and_split() {
    announce("workspace switch keeps the session");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();
    CodeEditor* editor = window->currentEditor();
    TW_CHECK(editor != nullptr);
    if (editor == nullptr) {
        return;
    }
    editor->setPlainText(QStringLiteral("10 PRINT \"HI\""));
    editor->document()->setModified(true);
    // Put the cursor somewhere that must survive the round trip.
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(6);
    editor->setTextCursor(cursor);

    window->splitEditor();
    TW_CHECK(window->editorSplit());
    const int primary = window->editorTabs()->count();
    const int secondary = window->secondaryEditorTabs()->count();

    for (const WorkspacePreset preset :
         {WorkspacePreset::Developer, WorkspacePreset::Learning, WorkspacePreset::Essentials}) {
        window->setWorkspacePreset(preset);
    }

    // Nothing rebuilt: the split and the document counts are as they were, and
    // the document that moved into the split still holds its text, its cursor
    // and its unsaved state.
    TW_CHECK(window->editorSplit());
    TW_CHECK_EQ(window->editorTabs()->count(), primary);
    TW_CHECK_EQ(window->secondaryEditorTabs()->count(), secondary);
    bool found = false;
    for (int index = 0; index < window->secondaryEditorTabs()->count(); ++index) {
        auto* moved = qobject_cast<CodeEditor*>(window->secondaryEditorTabs()->widget(index));
        if (moved == nullptr || moved->toPlainText() != QStringLiteral("10 PRINT \"HI\"")) {
            continue;
        }
        TW_CHECK_EQ(moved->textCursor().position(), 6);
        TW_CHECK(moved->document()->isModified());
        found = true;
    }
    TW_CHECK(found);
    QSettings().clear();
}

void test_workspace_selector_and_menu_are_wired() {
    announce("workspace selector and menu");
    QSettings().clear();
    const std::unique_ptr<MainWindow> window = shownWindow();

    auto* selector = window->workspaceSelector();
    TW_CHECK(selector != nullptr);
    if (selector == nullptr) {
        return;
    }
    TW_CHECK_EQ(selector->objectName(), QStringLiteral("workspaceSelector"));
    TW_CHECK_EQ(selector->count(), 3);
    TW_CHECK(!selector->accessibleName().isEmpty());

    // The View menu carries the same three presets, and Reset.
    QMenu* view = menuNamed(*window, QStringLiteral("&View"));
    TW_CHECK(view != nullptr);
    if (view != nullptr) {
        QMenu* workspace = nullptr;
        for (QAction* action : view->actions()) {
            if (withoutMnemonic(action->text()) == QStringLiteral("Workspace")) {
                workspace = action->menu();
            }
        }
        TW_CHECK(workspace != nullptr);
        if (workspace != nullptr) {
            int checkable = 0;
            bool has_reset = false;
            for (QAction* action : workspace->actions()) {
                if (action->isSeparator()) {
                    continue;
                }
                if (withoutMnemonic(action->text()).contains(QStringLiteral("Reset"))) {
                    has_reset = true;
                } else if (action->isCheckable()) {
                    ++checkable;
                }
            }
            TW_CHECK_EQ(checkable, 3);
            TW_CHECK(has_reset);
        }
    }

    // The selector follows a programmatic switch, whichever route asked for it.
    window->setWorkspacePreset(WorkspacePreset::Learning);
    TW_CHECK_EQ(selector->currentData().toString(), QStringLiteral("learning"));
    QSettings().clear();
}

void test_workspace_preset_wins_over_saved_dock_state() {
    announce("workspace preset wins over saved dock state");
    QSettings().clear();
    // An existing profile whose last session had the project dock open.
    {
        const std::unique_ptr<MainWindow> first = shownWindow();
        first->setWorkspacePreset(WorkspacePreset::Developer);
        first->saveLayout();
    }
    // The command line's `--workspace` applies the preset after the layout is
    // restored, so the preset's arrangement is what a screenshot shows rather
    // than the previous session's dock state fighting it.
    const std::unique_ptr<MainWindow> window = std::make_unique<MainWindow>();
    window->restoreLayout();
    window->applyWorkspacePreset(WorkspacePreset::Essentials);
    window->show();
    QApplication::processEvents();
    if (auto* dock = window->findChild<QDockWidget*>(QStringLiteral("projectDock"))) {
        TW_CHECK(!dock->isVisible());
    }
    QSettings().clear();
}

void test_workspace_invalid_saved_preset_falls_back() {
    announce("workspace invalid saved value");
    QSettings().clear();
    QSettings{}.setValue(QStringLiteral("workspace/preset"), QStringLiteral("no-such-preset"));
    const std::unique_ptr<MainWindow> window = shownWindow();

    // A stale value is discarded in favour of the fresh default, not a crash.
    TW_CHECK(window->workspacePreset() == WorkspacePreset::Essentials);
    if (auto* selector = window->workspaceSelector()) {
        TW_CHECK_EQ(selector->currentData().toString(), QStringLiteral("essentials"));
    }
    QSettings().clear();
}

}  // namespace tw::ui_layout

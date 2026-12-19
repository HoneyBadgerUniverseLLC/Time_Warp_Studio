// SPDX-License-Identifier: AGPL-3.0-only
//
// The workspace presets: Essentials, Developer and Learning.
//
// One IDE, three presets of the *same* widget tree. A preset is not a copy of
// the window and not a second set of panels; it is a name for two choices -- which
// of the right column's pages are offered, and whether the project dock is open.
// Everything that makes a session a session (the open documents, the split, the
// cursor, breakpoints, outputs, the open project and learner progress) is shared
// and untouched by a switch, because the widgets themselves are never rebuilt.
//
// The arrangement the user leaves is remembered for the preset they were in, so
// switching away and back restores what they had arranged rather than a default.

#include "main_window_internal.hpp"

#include "timewarp/ui/main_window.hpp"
#include "timewarp/ui/resizable_tab_widget.hpp"

#include <QActionGroup>
#include <QComboBox>
#include <QDockWidget>
#include <QSettings>
#include <QMenu>
#include <QToolButton>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QStyle>
#include <QIcon>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>

#include <QSet>
#include <iterator>
#include <QStringList>

namespace timewarp::ui {

using namespace detail;

namespace {

/// The right-column pages a preset offers, as the keys of `kPanelTable`.
///
/// Output is offered by every preset: it is where a program's printing lands,
/// and a workspace that could put it away by default is a workspace that can
/// hide a failure.
[[nodiscard]] QStringList defaultPanels(WorkspacePreset preset) {
    switch (preset) {
        case WorkspacePreset::Essentials:
            return {QStringLiteral("output")};
        case WorkspacePreset::Developer:
            return {QStringLiteral("output"), QStringLiteral("variables"),
                    QStringLiteral("telemetry"), QStringLiteral("debug"),
                    QStringLiteral("sql"), QStringLiteral("reference"),
                    QStringLiteral("assistant")};
        case WorkspacePreset::Learning:
            return {QStringLiteral("output"), QStringLiteral("lessons"),
                    QStringLiteral("assistant"), QStringLiteral("learning")};
    }
    return {QStringLiteral("output")};
}

/// The project tree is a developer's tool; it is away in the other two.
[[nodiscard]] bool defaultProjectDockVisible(WorkspacePreset preset) {
    return preset == WorkspacePreset::Developer;
}

[[nodiscard]] QString panelsKey(WorkspacePreset preset) {
    return QStringLiteral("%1/%2").arg(QString::fromLatin1(kSettingWorkspacePanels),
                                       MainWindow::workspacePresetKey(preset));
}

constexpr auto kCompactTools = "workspace/compactDeveloperTools";
constexpr auto kPinnedPanels = "workspace/developerPinnedPanels";
constexpr int kMaxPinnedPanels = 5;

[[nodiscard]] QStringList defaultPins() {
    return {QStringLiteral("assistant"), QStringLiteral("debug"),
            QStringLiteral("reference"), QStringLiteral("telemetry")};
}

[[nodiscard]] QStringList validPins(const QStringList& keys) {
    QStringList result;
    for (const QString& key : keys) {
        const QString normalized = key.trimmed().toLower();
        if (normalized == QLatin1String("output") || result.contains(normalized)) {
            continue;
        }
        for (const PanelEntry& entry : kPanelTable) {
            if (normalized == QLatin1String(entry.key)) {
                result << normalized;
                break;
            }
        }
        if (result.size() == kMaxPinnedPanels) {
            break;
        }
    }
    return result;
}

[[nodiscard]] QString dockKey(WorkspacePreset preset) {
    return QStringLiteral("%1/%2").arg(QString::fromLatin1(kSettingWorkspaceProjectDock),
                                       MainWindow::workspacePresetKey(preset));
}

[[nodiscard]] QString splittersKey(WorkspacePreset preset) {
    return QStringLiteral("%1/%2").arg(QString::fromLatin1(kSettingWorkspaceSplitters),
                                       MainWindow::workspacePresetKey(preset));
}

}  // namespace

QString MainWindow::workspacePresetKey(WorkspacePreset preset) {
    switch (preset) {
        case WorkspacePreset::Essentials:
            return QStringLiteral("essentials");
        case WorkspacePreset::Developer:
            return QStringLiteral("developer");
        case WorkspacePreset::Learning:
            return QStringLiteral("learning");
    }
    return QStringLiteral("essentials");
}

WorkspacePreset MainWindow::workspacePresetFromKey(const QString& key) {
    const QString k = key.trimmed().toLower();
    if (k == QLatin1String("developer")) {
        return WorkspacePreset::Developer;
    }
    if (k == QLatin1String("learning")) {
        return WorkspacePreset::Learning;
    }
    return WorkspacePreset::Essentials;
}

QString MainWindow::workspacePresetName(WorkspacePreset preset) {
    switch (preset) {
        case WorkspacePreset::Essentials:
            return tr("Essentials");
        case WorkspacePreset::Developer:
            return tr("Developer");
        case WorkspacePreset::Learning:
            return tr("Learning");
    }
    return tr("Essentials");
}

void MainWindow::loadWorkspacePreset() {
    const QSettings settings;
    const QString stored = settings.value(QString::fromLatin1(kSettingWorkspacePreset)).toString();
    // An existing profile from before presets existed has a saved window state
    // but no preset. It must not have Essentials applied over its arrangement:
    // "upgrade without overriding custom layouts" means leaving exactly what the
    // previous session had. Developer is offered as the selector's resting value
    // -- it is the most complete workspace -- until the user chooses.
    const bool has_saved_layout = settings.contains(QString::fromLatin1(kSettingWindowState)) ||
                                  settings.contains(QString::fromLatin1(kSettingGeometry));
    if (stored.isEmpty() && has_saved_layout) {
        workspace_preset_ = WorkspacePreset::Developer;
        if (!settings.contains(QLatin1String(kCompactTools))) {
            QSettings{}.setValue(QLatin1String(kCompactTools), false);
        }
        updateWorkspaceSelector();
        return;
    }

    workspace_preset_ = stored.isEmpty() ? WorkspacePreset::Essentials : workspacePresetFromKey(stored);
    if (stored.isEmpty()) {
        QSettings{}.setValue(QString::fromLatin1(kSettingWorkspacePreset), workspacePresetKey(workspace_preset_));
    }
    applyWorkspaceTabVisibility(workspace_preset_);
    applyWorkspaceDockVisibility(workspace_preset_);
    updateWorkspaceSelector();
}

bool MainWindow::compactDeveloperTools() const {
    const QSettings settings;
    // Existing saved Developer arrangements remain Classic unless the user
    // explicitly chooses Compact; a fresh Developer workspace is Compact.
    return settings.value(QLatin1String(kCompactTools),
                          !settings.contains(panelsKey(WorkspacePreset::Developer))).toBool();
}

QStringList MainWindow::developerPinnedPanels() const {
    return validPins(QSettings{}.value(QLatin1String(kPinnedPanels), defaultPins()).toStringList());
}

void MainWindow::setCompactDeveloperTools(bool compact) {
    if (workspace_preset_ == WorkspacePreset::Developer && !compactDeveloperTools()) {
        saveWorkspaceSnapshot();
    }
    QSettings{}.setValue(QLatin1String(kCompactTools), compact);
    if (workspace_preset_ == WorkspacePreset::Developer) {
        applyWorkspaceTabVisibility(workspace_preset_);
    }
}

void MainWindow::setDeveloperPinnedPanels(const QStringList& keys) {
    QSettings{}.setValue(QLatin1String(kPinnedPanels), validPins(keys));
    if (workspace_preset_ == WorkspacePreset::Developer && compactDeveloperTools()) {
        refreshCompactToolTabs();
    }
}

void MainWindow::refreshCompactToolTabs() {
    if (updating_tool_tabs_ || right_tabs_ == nullptr ||
        workspace_preset_ != WorkspacePreset::Developer || !compactDeveloperTools() ||
        right_tabs_->count() != static_cast<int>(std::size(kPanelTable))) {
        return;
    }
    const QScopedValueRollback<bool> guard{updating_tool_tabs_, true};
    const QStringList pins = developerPinnedPanels();
    const int active = right_tabs_->currentIndex();
    // The current unpinned page is transient. Never hide it mid-interaction;
    // it disappears from the strip when the user selects another page.
    for (const PanelEntry& entry : kPanelTable) {
        if (entry.index >= 0 && entry.index < right_tabs_->count()) {
            right_tabs_->setTabVisible(entry.index, entry.index == 0 ||
                entry.index == active || pins.contains(QLatin1String(entry.key)));
        }
    }
}

void MainWindow::buildToolPicker() {
    for (int index = 0; index < right_tabs_->count(); ++index) {
        right_tabs_->widget(index)->setProperty("classicToolIcon", right_tabs_->tabIcon(index));
    }
    tool_picker_ = new QToolButton{right_tabs_};
    tool_picker_->setObjectName(QStringLiteral("toolPicker"));
    tool_picker_->setText(tr("More"));
    tool_picker_->setAccessibleName(tr("More tools"));
    tool_picker_->setToolTip(tr("Open any tool or customize the Developer workspace"));
    tool_picker_->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu{tool_picker_};
    menu->setObjectName(QStringLiteral("toolPickerMenu"));
    tool_picker_->setMenu(menu);
    right_tabs_->setCornerWidget(tool_picker_, Qt::TopRightCorner);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        for (const PanelEntry& entry : kPanelTable) {
            if (entry.index >= right_tabs_->count()) {
                continue;
            }
            const QString key = QString::fromLatin1(entry.key);
            QAction* action = menu->addAction(right_tabs_->widget(entry.index)->property("classicToolIcon").value<QIcon>(),
                                               right_tabs_->tabText(entry.index));
            action->setObjectName(QStringLiteral("moreTool_%1").arg(key));
            connect(action, &QAction::triggered, this, [this, key] { (void)showPanel(key); });
        }
        if (workspace_preset_ != WorkspacePreset::Developer) {
            return;
        }
        menu->addSeparator();
        QAction* compact = menu->addAction(tr("Compact Developer tools"));
        compact->setObjectName(QStringLiteral("compactDeveloperToolsAction"));
        compact->setCheckable(true);
        compact->setChecked(compactDeveloperTools());
        connect(compact, &QAction::toggled, this, &MainWindow::setCompactDeveloperTools);
        auto* pins_menu = menu->addMenu(tr("Pinned tools (up to five)"));
        pins_menu->setObjectName(QStringLiteral("pinnedToolsMenu"));
        const QStringList pins = developerPinnedPanels();
        for (const PanelEntry& entry : kPanelTable) {
            if (entry.index == 0 || entry.index >= right_tabs_->count()) {
                continue;
            }
            const QString key = QString::fromLatin1(entry.key);
            QAction* action = pins_menu->addAction(right_tabs_->tabText(entry.index));
            action->setObjectName(QStringLiteral("pinTool_%1").arg(key));
            action->setCheckable(true);
            action->setChecked(pins.contains(key));
            action->setEnabled(action->isChecked() || pins.size() < kMaxPinnedPanels);
            connect(action, &QAction::toggled, this, [this, key](bool checked) {
                QStringList chosen = developerPinnedPanels();
                if (checked) {
                    chosen << key;
                } else {
                    chosen.removeAll(key);
                }
                setDeveloperPinnedPanels(chosen);
            });
        }
        pins_menu->addSeparator();
        QAction* reset = pins_menu->addAction(tr("Restore default pins"));
        reset->setObjectName(QStringLiteral("restoreDefaultPinsAction"));
        connect(reset, &QAction::triggered, this, [this] {
            setDeveloperPinnedPanels(defaultPins());
        });
    });
    connect(right_tabs_, &QTabWidget::currentChanged, this,
            [this](int) { refreshCompactToolTabs(); });
}

void MainWindow::applyWorkspaceTabVisibility(WorkspacePreset preset) {
    if (right_tabs_ == nullptr) {
        return;
    }
    const QScopedValueRollback<bool> guard{updating_tool_tabs_, true};
    const bool compact = preset == WorkspacePreset::Developer && compactDeveloperTools();
    auto* bar = right_tabs_->tabBar();
    const QString bar_name = compact ? QStringLiteral("compactToolTabs") : QString{};
    if (bar->objectName() != bar_name) {
        bar->setObjectName(bar_name);
        bar->style()->unpolish(bar);
        bar->style()->polish(bar);
        bar->updateGeometry();
        for (int index = 0; index < right_tabs_->count(); ++index) {
            right_tabs_->setTabIcon(index, compact ? QIcon{} :
                right_tabs_->widget(index)->property("classicToolIcon").value<QIcon>());
        }
    }
    QStringList visible;
    if (compact) {
        visible = developerPinnedPanels();
        visible.prepend(QStringLiteral("output"));
    } else {
        visible = QSettings{}.value(panelsKey(preset)).toStringList();
    }
    if (visible.isEmpty()) {
        visible = defaultPanels(preset);
    }
    QSet<QString> offered;
    for (const QString& key : visible) {
        offered.insert(key.trimmed().toLower());
    }

    int shown = 0;
    for (const PanelEntry& entry : kPanelTable) {
        if (entry.index < 0 || entry.index >= right_tabs_->count()) {
            continue;
        }
        const bool show = offered.contains(QLatin1String(entry.key));
        right_tabs_->setTabVisible(entry.index, show);
        if (show) {
            ++shown;
        }
    }
    // A saved list that offers nothing would leave the right column an empty box
    // with no way back. Output is the one page that must always exist.
    if (shown == 0) {
        right_tabs_->setTabVisible(0, true);
    }
}

void MainWindow::applyWorkspaceDockVisibility(WorkspacePreset preset) {
    if (project_dock_ == nullptr) {
        return;
    }
    const QVariant stored = QSettings{}.value(dockKey(preset));
    const bool visible = stored.isValid() ? stored.toBool() : defaultProjectDockVisible(preset);
    project_dock_->setVisible(visible);
}

void MainWindow::saveWorkspaceSnapshot() const {
    QStringList visible;
    if (right_tabs_ != nullptr) {
        for (const PanelEntry& entry : kPanelTable) {
            if (entry.index >= 0 && entry.index < right_tabs_->count() &&
                right_tabs_->isTabVisible(entry.index)) {
                visible << QString::fromLatin1(entry.key);
            }
        }
    }
    QSettings settings;
    if (workspace_preset_ != WorkspacePreset::Developer || !compactDeveloperTools()) {
        settings.setValue(panelsKey(workspace_preset_), visible);
    }
    if (project_dock_ != nullptr) {
        settings.setValue(dockKey(workspace_preset_), project_dock_->isVisible());
    }
    // Splitter positions, so each preset can keep its own divider arrangement.
    const QSplitter* const splitters[] = {main_splitter_, editor_column_splitter_,
                                          editor_pane_splitter_, output_canvas_splitter_};
    settings.beginWriteArray(splittersKey(workspace_preset_), 4);
    for (int index = 0; index < 4; ++index) {
        settings.setArrayIndex(index);
        settings.setValue(QStringLiteral("state"), splitters[index]->saveState());
    }
    settings.endArray();
}

void MainWindow::applyWorkspaceSplitters(WorkspacePreset preset) {
    // The preset's own splitter positions, when it has any; otherwise the
    // dividers stay where the user had them, which is the least surprising.
    // QSettings arrays store their size and elements below a prefix, not a
    // value at the prefix itself. Keep the array context on one live object.
    QSettings settings;
    QSplitter* const splitters[] = {main_splitter_, editor_column_splitter_,
                                    editor_pane_splitter_, output_canvas_splitter_};
    const int count = settings.beginReadArray(splittersKey(preset));
    for (int index = 0; index < count && index < 4; ++index) {
        settings.setArrayIndex(index);
        const QByteArray state = settings.value(QStringLiteral("state")).toByteArray();
        if (!state.isEmpty() && splitters[index] != nullptr) {
            splitters[index]->restoreState(state);
        }
    }
    settings.endArray();
}

void MainWindow::applyWorkspacePreset(WorkspacePreset preset) {
    workspace_preset_ = preset;
    applyWorkspaceTabVisibility(preset);
    applyWorkspaceDockVisibility(preset);
    applyWorkspaceSplitters(preset);
    updateWorkspaceSelector();
}

void MainWindow::setWorkspacePreset(WorkspacePreset preset) {
    if (workspace_preset_ != preset) {
        // Remember the arrangement being left before it is overwritten.
        saveWorkspaceSnapshot();
    }
    QSettings{}.setValue(QString::fromLatin1(kSettingWorkspacePreset),
                         workspacePresetKey(preset));
    applyWorkspacePreset(preset);
    setExecutionState(tr("ready"), tr("Workspace: %1").arg(workspacePresetName(preset)));
}

void MainWindow::updateWorkspaceSelector() {
    if (workspace_combo_ != nullptr) {
        const int index = workspace_combo_->findData(workspacePresetKey(workspace_preset_));
        if (index >= 0) {
            QSignalBlocker blocker{workspace_combo_};
            workspace_combo_->setCurrentIndex(index);
        }
    }
    if (workspace_action_group_ != nullptr) {
        for (QAction* action : workspace_action_group_->actions()) {
            if (action->data().toString() == workspacePresetKey(workspace_preset_)) {
                action->setChecked(true);
            }
        }
    }
}

bool MainWindow::workspacePanelVisible(const QString& key) const {
    const QString wanted = key.trimmed().toLower();
    for (const PanelEntry& entry : kPanelTable) {
        if (wanted == QLatin1String(entry.key)) {
            return right_tabs_ != nullptr && entry.index >= 0 &&
                   entry.index < right_tabs_->count() &&
                   right_tabs_->isTabVisible(entry.index);
        }
    }
    return false;
}

void MainWindow::resetWorkspaceLayout() {
    // Only the layout: geometry, docks, splitters and each preset's arrangement.
    // The session's documents, recent files, theme, editor preferences and the
    // learner's progress are separate keys and are left alone. Removing by
    // prefix rather than by name, because a splitter array is several keys and a
    // prefix that is not a leaf would leave them behind.
    QSettings settings;
    const QStringList keys = settings.allKeys();
    for (const QString& key : keys) {
        if (key.startsWith(QLatin1String("layout/")) ||
            key.startsWith(QLatin1String("workspace/"))) {
            settings.remove(key);
        }
    }
    // The live dividers go back to the constructor's defaults, so the reset is
    // visible now rather than only after the next launch.
    if (main_splitter_ != nullptr) {
        main_splitter_->setSizes({kMainSplitterEditorWidth, kMainSplitterRightWidth});
    }
    if (editor_column_splitter_ != nullptr) {
        editor_column_splitter_->setSizes({kEditorColumnHeight, kImmediateModeHeight});
    }
    if (output_canvas_splitter_ != nullptr) {
        output_canvas_splitter_->setSizes({kOutputHeight, kCanvasHeight});
    }
    if (editor_pane_splitter_ != nullptr) {
        editor_pane_splitter_->setSizes({1, 1});
    }

    workspace_preset_ = WorkspacePreset::Essentials;
    settings.setValue(QString::fromLatin1(kSettingWorkspacePreset), workspacePresetKey(workspace_preset_));
    applyWorkspaceTabVisibility(workspace_preset_);
    applyWorkspaceDockVisibility(workspace_preset_);
    updateWorkspaceSelector();
    setExecutionState(tr("ready"), tr("Workspace reset to Essentials"));
}

}  // namespace timewarp::ui

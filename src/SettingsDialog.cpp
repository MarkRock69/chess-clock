#include "SettingsDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

SettingsDialog::SettingsDialog(const AppSettings& current, QWidget* parent)
    : QDialog(parent), m_base(current) {
    setWindowTitle(tr("Settings"));

    // ---- presets row
    auto* presetBox = new QGroupBox(tr("Presets"), this);
    m_presetCombo = new QComboBox(presetBox);
    m_presetCombo->setMinimumWidth(280);
    m_presetCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    auto* loadBtn = new QPushButton(tr("Load"), presetBox);
    auto* saveBtn = new QPushButton(tr("Save current as preset…"), presetBox);
    auto* folderBtn = new QPushButton(tr("Open presets folder"), presetBox);
    auto* refreshBtn = new QPushButton(tr("Refresh"), presetBox);
    auto* restoreBtn = new QPushButton(tr("Restore built-ins"), presetBox);
    for (auto* b : {loadBtn, saveBtn, folderBtn, refreshBtn, restoreBtn}) b->setAutoDefault(false);
    restoreBtn->setToolTip(tr("Copies back any built-in preset files that are missing from the folder. "
                              "Existing files are never overwritten."));
    folderBtn->setToolTip(tr("Add your own presets by dropping .json files into this folder."));

    m_presetProblems = new QLabel(presetBox);
    m_presetProblems->setWordWrap(true);
    m_presetProblems->setStyleSheet(QStringLiteral("color: #c62828;"));
    m_presetProblems->hide();

    auto* presetRow = new QHBoxLayout;
    presetRow->addWidget(m_presetCombo, 1);
    presetRow->addWidget(loadBtn);
    presetRow->addWidget(saveBtn);
    presetRow->addWidget(folderBtn);
    presetRow->addWidget(refreshBtn);
    presetRow->addWidget(restoreBtn);
    auto* presetLay = new QVBoxLayout(presetBox);
    presetLay->addLayout(presetRow);
    presetLay->addWidget(m_presetProblems);

    // ---- time control
    auto* tcBox = new QGroupBox(tr("Time control"), this);
    m_stagesCheck = new QCheckBox(tr("Use game stages (same for both players)"), tcBox);
    m_stagesCheck->setToolTip(tr("With stages off, each player can have a different time and increment."));

    m_stack = new QStackedWidget(tcBox);

    // page 0: per-player
    auto* playersPage = new QWidget;
    m_unify = new QCheckBox(tr("Unify time settings"), playersPage);
    m_unify->setToolTip(tr("Use one set of time settings for both players."));
    m_player[0] = new PlayerEditor(tr("White"), tr("Black"), playersPage);
    m_player[1] = new PlayerEditor(tr("Black"), tr("White"), playersPage);
    m_both = new PlayerEditor(tr("White and Black"), QString(), playersPage);   // no copy button
    auto* editorsLay = new QHBoxLayout;
    editorsLay->addWidget(m_player[0]);
    editorsLay->addWidget(m_player[1]);
    editorsLay->addWidget(m_both);
    auto* playersLay = new QVBoxLayout(playersPage);
    playersLay->setContentsMargins(0, 0, 0, 0);
    playersLay->addWidget(m_unify);
    playersLay->addLayout(editorsLay);

    // page 1: stages
    auto* stagesPage = new QWidget;
    m_stageMode = new QComboBox(stagesPage);
    m_stageMode->addItem(tr("Add the stage's time to the time remaining (FIDE)"));
    m_stageMode->addItem(tr("Replace the time remaining with the stage's time"));
    m_stages = new StagesEditor(stagesPage);
    auto* stagesHelp = new QLabel(
        tr("Stage 1's time is the starting time. When a player completes the last move of a stage, "
           "the next stage begins for that player. A move always earns the increment of the stage "
           "it was played in."),
        stagesPage);
    stagesHelp->setWordWrap(true);
    auto* modeRow = new QFormLayout;
    modeRow->addRow(tr("When a new stage starts"), m_stageMode);
    auto* stagesLay = new QVBoxLayout(stagesPage);
    stagesLay->setContentsMargins(0, 0, 0, 0);
    stagesLay->addLayout(modeRow);
    stagesLay->addWidget(m_stages);
    stagesLay->addWidget(stagesHelp);

    m_stack->addWidget(playersPage);
    m_stack->addWidget(stagesPage);

    auto* tcLay = new QVBoxLayout(tcBox);
    tcLay->addWidget(m_stagesCheck);
    tcLay->addWidget(m_stack);

    // ---- display
    auto* dispBox = new QGroupBox(tr("Display and behaviour"), this);
    m_layout = new QComboBox(dispBox);
    m_layout->addItem(tr("Vertical divider (left | right)"));
    m_layout->addItem(tr("Horizontal divider (top / bottom)"));
    m_layout->addItem(tr("Diagonal divider (top right to bottom left)"));
    m_layout->addItem(tr("Diagonal divider (top left to bottom right)"));
    m_whiteSide = new QComboBox(dispBox);
    // Size to the longest item, not to whichever items happened to be present first.
    m_layout->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_whiteSide->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_whiteSide->setMinimumContentsLength(14);
    m_tenths = new QComboBox(dispBox);
    m_tenths->addItem(tr("Always show"));
    m_tenths->addItem(tr("Only show when time is below…"));
    m_tenths->addItem(tr("Never show"));
    m_tenthsBelow = new DurationEdit(false, dispBox);
    m_penalty = new DurationEdit(false, dispBox);
    m_sound = new QCheckBox(tr("Beep when a flag falls"), dispBox);
    m_confirmReset = new QCheckBox(tr("Ask for confirmation when resetting a game in progress"), dispBox);

    auto* tenthsRow = new QHBoxLayout;
    tenthsRow->addWidget(m_tenths);
    tenthsRow->addWidget(m_tenthsBelow);
    tenthsRow->addStretch(1);

    auto* dispLay = new QFormLayout(dispBox);
    dispLay->addRow(tr("Screen layout"), m_layout);
    dispLay->addRow(tr("White plays on"), m_whiteSide);
    dispLay->addRow(tr("Tenths of a second"), tenthsRow);
    m_penalty->setToolTip(tr("Set to 0 to hide the penalty buttons and disable their keyboard shortcuts."));
    dispLay->addRow(tr("Penalty amount (0 = off)"), m_penalty);
    dispLay->addRow(QString(), m_sound);
    dispLay->addRow(QString(), m_confirmReset);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);

    // The content scrolls, so the dialog can never demand more room than the screen has.
    auto* content = new QWidget;
    auto* contentLay = new QVBoxLayout(content);
    contentLay->addWidget(presetBox);
    contentLay->addWidget(tcBox);
    contentLay->addWidget(dispBox);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);

    auto* root = new QVBoxLayout(this);
    root->addWidget(scroll, 1);
    root->addWidget(buttons);

    // ---- initial values
    m_confirmReset->setChecked(m_base.confirmReset);
    {
        const QSignalBlocker bu(m_unify);
        m_unify->setChecked(m_base.unifyTime);
    }
    {
        const QSignalBlocker b1(m_layout), b2(m_tenths), b3(m_stagesCheck);
        m_layout->setCurrentIndex(static_cast<int>(m_base.layout));
        updateWhiteSideItems();
        m_whiteSide->setCurrentIndex(m_base.whiteFirst ? 0 : 1);
        m_tenths->setCurrentIndex(static_cast<int>(m_base.tenths));
    }
    m_tenthsBelow->setMs(m_base.tenthsBelowMs);
    m_penalty->setMs(m_base.penaltyMs);
    m_sound->setChecked(m_base.sound);
    updateTenthsEnabled();
    loadTimeControl(m_base.timeControl);
    refreshPresets();

    // ---- wiring
    connect(m_layout, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { updateWhiteSideItems(); });
    connect(m_tenths, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { updateTenthsEnabled(); });
    connect(m_stagesCheck, &QCheckBox::toggled, this, [this](bool on) {
        setStackPage(on ? 1 : 0);
        onAnyEdit();
    });
    connect(m_unify, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            m_both->setValue(m_player[0]->value());   // start from White's settings
        } else {
            m_player[0]->setValue(m_both->value());   // both players keep what was in effect
            m_player[1]->setValue(m_both->value());
        }
        updateUnifyVisibility();
        onAnyEdit();
    });
    connect(m_both, &PlayerEditor::edited, this, [this] { onAnyEdit(); });
    connect(m_stageMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { onAnyEdit(); });
    connect(m_stages, &StagesEditor::edited, this, [this] { onAnyEdit(); });
    for (int i = 0; i < 2; ++i) {
        connect(m_player[i], &PlayerEditor::edited, this, [this] { onAnyEdit(); });
        connect(m_player[i], &PlayerEditor::copyClicked, this, [this, i] { onCopy(i); });
        connect(m_player[i], &PlayerEditor::undoClicked, this, [this] { onUndo(); });
    }
    connect(loadBtn, &QPushButton::clicked, this, [this] { onLoadPreset(); });
    connect(saveBtn, &QPushButton::clicked, this, [this] { onSavePreset(); });
    connect(folderBtn, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(PresetStore::dirPath()));
    });
    connect(refreshBtn, &QPushButton::clicked, this, [this] {
        refreshPresets(m_presetCombo->currentData().toString());
    });
    connect(restoreBtn, &QPushButton::clicked, this, [this] { onRestoreBuiltins(); });
    connect(m_presetCombo, qOverload<int>(&QComboBox::activated), this, [this] { onLoadPreset(); });

    // Open at the content's natural size, but never larger than 90% of the usable screen area
    // (the area that excludes the dock and panels).
    const QScreen* scr = parent ? parent->screen() : QGuiApplication::primaryScreen();
    const QSize avail = scr ? scr->availableGeometry().size() : QSize(1280, 720);
    const QSize want = content->sizeHint() +
                       QSize(scroll->verticalScrollBar()->sizeHint().width() + 24,
                             buttons->sizeHint().height() + 32);
    resize(want.boundedTo(avail * 9 / 10));
}

void SettingsDialog::setStackPage(int index) {
    m_stack->setCurrentIndex(index);
    // A hidden page must not contribute to the stack's size, or the dialog is always as tall as
    // the tallest page (the stages table) even when stages are off.
    for (int i = 0; i < m_stack->count(); ++i) {
        const QSizePolicy::Policy pol = (i == index) ? QSizePolicy::Preferred : QSizePolicy::Ignored;
        m_stack->widget(i)->setSizePolicy(pol, pol);
    }
}

// ---------------------------------------------------------------- time control <-> widgets

void SettingsDialog::loadTimeControl(const cc::TimeControl& tc) {
    m_tcName = QString::fromStdString(tc.name);
    {
        const QSignalBlocker b(m_stagesCheck);
        m_stagesCheck->setChecked(tc.stagesEnabled);
    }
    setStackPage(tc.stagesEnabled ? 1 : 0);
    m_player[0]->setValue(tc.player[0]);
    m_player[1]->setValue(tc.player[1]);
    m_both->setValue(tc.player[0]);
    {
        // A preset with different White/Black settings cannot be shown in the unified section.
        const cc::Stage& a = tc.player[0];
        const cc::Stage& b = tc.player[1];
        const bool same = a.timeMs == b.timeMs && a.increment == b.increment && a.incrementMs == b.incrementMs;
        if (!same) {
            const QSignalBlocker bu(m_unify);
            m_unify->setChecked(false);
        }
    }
    updateUnifyVisibility();
    {
        const QSignalBlocker b(m_stageMode);
        m_stageMode->setCurrentIndex(tc.stageTimeMode == cc::StageTimeMode::Add ? 0 : 1);
    }
    std::vector<cc::Stage> stages = tc.stages;
    if (stages.empty()) {
        // Offer the FIDE-style layout as a starting point the first time stages are used.
        cc::Stage a;
        a.moves = 40;
        a.timeMs = 90 * 60 * 1000;
        a.incrementMs = 30 * 1000;
        cc::Stage b;
        b.moves = 0;
        b.timeMs = 30 * 60 * 1000;
        b.incrementMs = 30 * 1000;
        stages = {a, b};
    }
    m_stages->setValue(stages);
    clearUndo();
}

cc::TimeControl SettingsDialog::buildTimeControl() const {
    cc::TimeControl tc;
    tc.name = m_tcName.toStdString();
    tc.stagesEnabled = m_stagesCheck->isChecked();
    tc.stageTimeMode = m_stageMode->currentIndex() == 0 ? cc::StageTimeMode::Add : cc::StageTimeMode::Replace;
    tc.stages = m_stages->value();
    if (m_unify->isChecked()) {
        tc.player[0] = tc.player[1] = m_both->value();
    } else {
        tc.player[0] = m_player[0]->value();
        tc.player[1] = m_player[1]->value();
    }
    return tc;
}

AppSettings SettingsDialog::settings() const {
    AppSettings s = m_base;
    s.timeControl = buildTimeControl();
    s.layout = static_cast<LayoutMode>(m_layout->currentIndex());
    s.whiteFirst = m_whiteSide->currentIndex() == 0;
    s.tenths = static_cast<TenthsMode>(m_tenths->currentIndex());
    s.tenthsBelowMs = m_tenthsBelow->ms();
    s.penaltyMs = std::max<qint64>(0, m_penalty->ms());   // 0 turns penalties off
    s.sound = m_sound->isChecked();
    s.confirmReset = m_confirmReset->isChecked();
    s.unifyTime = m_unify->isChecked();
    return s;
}

void SettingsDialog::accept() {
    const std::string problem = buildTimeControl().validate();
    if (!problem.empty()) {
        QMessageBox::warning(this, tr("Invalid time control"), QString::fromStdString(problem));
        return;
    }
    QDialog::accept();
}

void SettingsDialog::updateWhiteSideItems() {
    const int keep = std::max(0, m_whiteSide->currentIndex());
    QStringList items;
    switch (m_layout->currentIndex()) {
    case 0: items = {tr("Left"), tr("Right")}; break;
    case 1: items = {tr("Top"), tr("Bottom")}; break;
    case 2: items = {tr("Upper left"), tr("Lower right")}; break;
    default: items = {tr("Upper right"), tr("Lower left")}; break;
    }
    const QSignalBlocker b(m_whiteSide);
    m_whiteSide->clear();
    m_whiteSide->addItems(items);
    m_whiteSide->setCurrentIndex(keep);
}

void SettingsDialog::updateUnifyVisibility() {
    const bool unified = m_unify->isChecked();
    m_player[0]->setVisible(!unified);
    m_player[1]->setVisible(!unified);
    m_both->setVisible(unified);
}

void SettingsDialog::updateTenthsEnabled() {
    m_tenthsBelow->setEnabled(m_tenths->currentIndex() == static_cast<int>(TenthsMode::Below));
}

// ---------------------------------------------------------------- copy / undo

void SettingsDialog::onAnyEdit() {
    m_tcName.clear();   // no longer exactly the loaded preset
    clearUndo();
}

void SettingsDialog::clearUndo() {
    m_player[0]->setUndoVisible(false);
    m_player[1]->setUndoVisible(false);
    m_undoTarget = -1;
}

void SettingsDialog::onCopy(int from) {
    const int to = 1 - from;
    clearUndo();
    m_undoPrev = m_player[to]->value();
    m_undoTarget = to;
    m_player[to]->setValue(m_player[from]->value());
    m_tcName.clear();
    m_player[from]->setUndoVisible(true);   // appears right under the Copy button that was used
}

void SettingsDialog::onUndo() {
    if (m_undoTarget < 0) return;
    m_player[m_undoTarget]->setValue(m_undoPrev);
    clearUndo();
}

// ---------------------------------------------------------------- presets

void SettingsDialog::refreshPresets(const QString& selectPath) {
    QStringList problems;
    m_presets = PresetStore::list(&problems);
    const QSignalBlocker b(m_presetCombo);
    m_presetCombo->clear();
    int select = -1;
    for (int i = 0; i < m_presets.size(); ++i) {
        m_presetCombo->addItem(QString::fromStdString(m_presets[i].tc.name), m_presets[i].path);
        if (m_presets[i].path == selectPath) select = i;
    }
    if (select < 0) {
        // Pre-select the preset that matches the current settings, if there is one.
        const cc::TimeControl now = buildTimeControl();
        for (int i = 0; i < m_presets.size(); ++i)
            if (sameTimeControl(m_presets[i].tc, now)) { select = i; break; }
    }
    m_presetCombo->setCurrentIndex(select);
    if (select < 0) m_presetCombo->setPlaceholderText(tr("Custom"));

    if (problems.isEmpty()) {
        m_presetProblems->hide();
    } else {
        m_presetProblems->setText(tr("Some files in the presets folder were skipped:\n%1").arg(problems.join(QLatin1Char('\n'))));
        m_presetProblems->show();
    }
}

void SettingsDialog::onLoadPreset() {
    const int i = m_presetCombo->currentIndex();
    if (i < 0 || i >= m_presets.size()) return;
    loadTimeControl(m_presets[i].tc);
}

void SettingsDialog::onSavePreset() {
    const cc::TimeControl tc0 = buildTimeControl();
    const std::string problem = tc0.validate();
    if (!problem.empty()) {
        QMessageBox::warning(this, tr("Invalid time control"), QString::fromStdString(problem));
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save preset"), tr("Preset name:"),
                                               QLineEdit::Normal, m_tcName, &ok).trimmed();
    if (!ok || name.isEmpty()) return;

    cc::TimeControl tc = tc0;
    tc.name = name.toStdString();
    const QString path = PresetStore::pathForName(name);
    if (QFileInfo::exists(path)) {
        const auto answer = QMessageBox::question(
            this, tr("Overwrite preset?"),
            tr("A preset file for \"%1\" already exists. Overwrite it?").arg(name));
        if (answer != QMessageBox::Yes) return;
    }
    QString err;
    if (!PresetStore::save(tc, &err)) {
        QMessageBox::warning(this, tr("Could not save preset"), err);
        return;
    }
    m_tcName = name;
    refreshPresets(path);
}

void SettingsDialog::onRestoreBuiltins() {
    const int n = PresetStore::restoreBuiltins();
    QMessageBox::information(this, tr("Built-in presets"),
                             n > 0 ? tr("Restored %n missing built-in preset(s).", nullptr, n)
                                   : tr("All built-in presets are already in the folder."));
    refreshPresets(m_presetCombo->currentData().toString());
}

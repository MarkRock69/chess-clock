#include "MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "ClockWidget.h"
#include "SettingsDialog.h"

MainWindow::MainWindow() {
    setWindowTitle(tr("Chess Clock"));
    m_settings = loadSettings();
    m_elapsed.start();

    m_clockWidget = new ClockWidget(this);
    m_clockWidget->setEngine(&m_engine);
    connect(m_clockWidget, &ClockWidget::penaltyRequested, this, &MainWindow::onPenalty);
    connect(m_clockWidget, &ClockWidget::panelClicked, this, &MainWindow::onPanelClicked);

    // Actions carry the shortcuts. Space and Enter are handled in keyPressEvent so that no
    // button can ever steal them: every button below has Qt::NoFocus.
    m_pauseAct = new QAction(tr("Pause / resume"), this);
    m_pauseAct->setShortcut(QKeySequence(Qt::Key_P));
    m_resetAct = new QAction(tr("Reset"), this);
    m_resetAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    m_settingsAct = new QAction(tr("Settings"), this);
    m_settingsAct->setShortcut(QKeySequence(Qt::ALT | Qt::Key_S));
    m_fullAct = new QAction(tr("Fullscreen"), this);
    m_fullAct->setShortcut(QKeySequence(Qt::Key_F11));
    for (QAction* a : {m_pauseAct, m_resetAct, m_settingsAct, m_fullAct}) addAction(a);
    connect(m_pauseAct, &QAction::triggered, this, &MainWindow::togglePause);
    connect(m_resetAct, &QAction::triggered, this, &MainWindow::resetGame);
    connect(m_settingsAct, &QAction::triggered, this, &MainWindow::openSettings);
    connect(m_fullAct, &QAction::triggered, this, &MainWindow::toggleFullscreen);

    // Penalty shortcuts: Shift+W / Shift+B add time, Alt+W / Alt+B remove time.
    // Auto-repeat is off so that holding a key down applies the penalty only once.
    struct PenaltyKey {
        Qt::KeyboardModifier mod;
        Qt::Key key;
        int side;
        int sign;
    };
    const PenaltyKey penaltyKeys[] = {
        {Qt::ShiftModifier, Qt::Key_W, cc::ClockEngine::White, +1},
        {Qt::AltModifier, Qt::Key_W, cc::ClockEngine::White, -1},
        {Qt::ShiftModifier, Qt::Key_B, cc::ClockEngine::Black, +1},
        {Qt::AltModifier, Qt::Key_B, cc::ClockEngine::Black, -1},
    };
    for (const PenaltyKey& pk : penaltyKeys) {
        auto* act = new QAction(this);
        act->setShortcut(QKeySequence(pk.mod | pk.key));
        act->setAutoRepeat(false);
        addAction(act);
        connect(act, &QAction::triggered, this, [this, pk] { onPenalty(pk.side, pk.sign); });
    }

    // ---- bottom bar
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("bar"));
    bar->setStyleSheet(QStringLiteral(
        "#bar { background: #1b1b1b; }"
        "#bar QLabel { color: #d6d6d6; }"
        "#bar QPushButton { background: #2c2c2c; color: #e6e6e6; border: 1px solid #444;"
        "                   border-radius: 4px; padding: 5px 12px; }"
        "#bar QPushButton:hover { background: #3a3a3a; }"
        "#bar QPushButton:disabled { color: #777; }"));
    m_status = new QLabel(bar);
    m_pauseBtn = new QPushButton(bar);
    auto* resetBtn = new QPushButton(tr("Reset (Ctrl+R)"), bar);
    auto* settingsBtn = new QPushButton(tr("Settings (Alt+S)"), bar);
    auto* fullBtn = new QPushButton(tr("Fullscreen (F11)"), bar);
    for (auto* b : {m_pauseBtn, resetBtn, settingsBtn, fullBtn}) b->setFocusPolicy(Qt::NoFocus);
    connect(m_pauseBtn, &QPushButton::clicked, m_pauseAct, &QAction::trigger);
    connect(resetBtn, &QPushButton::clicked, m_resetAct, &QAction::trigger);
    connect(settingsBtn, &QPushButton::clicked, m_settingsAct, &QAction::trigger);
    connect(fullBtn, &QPushButton::clicked, m_fullAct, &QAction::trigger);

    auto* barLay = new QHBoxLayout(bar);
    barLay->setContentsMargins(10, 6, 10, 6);
    barLay->addWidget(m_status, 1);
    barLay->addWidget(m_pauseBtn);
    barLay->addWidget(resetBtn);
    barLay->addWidget(settingsBtn);
    barLay->addWidget(fullBtn);

    auto* central = new QWidget(this);
    auto* lay = new QVBoxLayout(central);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(m_clockWidget, 1);
    lay->addWidget(bar);
    setCentralWidget(central);
    setFocusPolicy(Qt::StrongFocus);

    applySettings(m_settings, true);

    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(20);
    connect(&m_timer, &QTimer::timeout, this, &MainWindow::onTick);
    m_timer.start();
    resize(1000, 640);
}

void MainWindow::applySettings(const AppSettings& s, bool resetClock) {
    m_settings = s;
    m_clockWidget->applyDisplay(m_settings);
    if (resetClock) m_engine.reset(m_settings.timeControl);
    refresh();
}

void MainWindow::refresh() {
    m_clockWidget->setNow(now());
    m_clockWidget->update();
    updateStatus();
}

void MainWindow::updateStatus() {
    using State = cc::ClockEngine::State;
    const QString name = m_engine.active() == cc::ClockEngine::White ? tr("White") : tr("Black");
    QString text;
    switch (m_engine.state()) {
    case State::Idle:
        text = tr("Ready. Press Space or Enter, or click White's side, to start White's clock.");
        break;
    case State::Running:
        text = tr("%1 to move. Press Space or Enter, or click their side, after each move.").arg(name);
        break;
    case State::Paused:
        text = tr("Paused. Press P to resume.");
        break;
    case State::Finished:
        text = tr("%1 ran out of time. Press Ctrl+R for a new game.")
                   .arg(m_engine.flagged() == cc::ClockEngine::White ? tr("White") : tr("Black"));
        break;
    }
    m_status->setText(text);
    m_pauseBtn->setText(m_engine.state() == State::Paused ? tr("Resume (P)") : tr("Pause (P)"));
    m_pauseBtn->setEnabled(m_engine.state() == State::Running || m_engine.state() == State::Paused);
}

void MainWindow::onTick() {
    const qint64 t = now();
    if (m_engine.tick(t)) {
        onFlagFell();
        return;
    }
    if (m_engine.state() == cc::ClockEngine::State::Running) {
        m_clockWidget->setNow(t);
        m_clockWidget->update();
    }
}

void MainWindow::onFlagFell() {
    if (m_settings.sound) QApplication::beep();
    refresh();
}

void MainWindow::onMovePressed() {
    const qint64 t = now();
    if (m_engine.press(t)) refresh();
    else if (m_engine.state() == cc::ClockEngine::State::Finished) onFlagFell();   // flag fell on the press
}

void MainWindow::onPanelClicked(int side) {
    // Clicking the side whose clock is running ends that player's move, like Space or Enter.
    // Before the game starts, clicking White starts it (White is the active side while Idle).
    // Clicks on the waiting side, while paused, or after a flag has fallen do nothing.
    using State = cc::ClockEngine::State;
    const bool canAct = m_engine.state() == State::Running || m_engine.state() == State::Idle;
    if (canAct && m_engine.active() == side) onMovePressed();
}

void MainWindow::onPenalty(int side, int sign) {
    if (m_settings.penaltyMs <= 0) return;   // penalties are switched off
    const qint64 t = now();
    if (m_engine.adjust(side, sign * m_settings.penaltyMs, t)) onFlagFell();
    else refresh();
}

void MainWindow::togglePause() {
    const qint64 t = now();
    if (m_engine.state() == cc::ClockEngine::State::Running) m_engine.pause(t);
    else if (m_engine.state() == cc::ClockEngine::State::Paused) m_engine.resume(t);
    refresh();
}

void MainWindow::resetGame() {
    using State = cc::ClockEngine::State;
    if (m_settings.confirmReset &&
        (m_engine.state() == State::Running || m_engine.state() == State::Paused)) {
        const bool wasRunning = m_engine.state() == State::Running;
        if (wasRunning) m_engine.pause(now());   // do not burn time while the question is open
        const auto answer = QMessageBox::question(this, tr("Reset clock"),
                                                  tr("Abandon the current game and reset the clock?"));
        if (answer != QMessageBox::Yes) {
            if (wasRunning) m_engine.resume(now());
            refresh();
            return;
        }
    }
    m_engine.reset(m_settings.timeControl);
    refresh();
}

void MainWindow::openSettings() {
    using State = cc::ClockEngine::State;
    const bool wasRunning = m_engine.state() == State::Running;
    if (wasRunning) m_engine.pause(now());   // the clock does not run while settings are open

    SettingsDialog dlg(m_settings, this);
    bool resetClock = false;
    bool applied = false;
    if (dlg.exec() == QDialog::Accepted) {
        const AppSettings next = dlg.settings();
        resetClock = !sameTimeControl(next.timeControl, m_settings.timeControl);
        const bool gameInProgress = m_engine.state() == State::Running || m_engine.state() == State::Paused;
        if (resetClock && gameInProgress) {
            const auto answer = QMessageBox::question(
                this, tr("Apply new time control?"),
                tr("Changing the time control resets the current game. Continue?"));
            if (answer != QMessageBox::Yes) {
                // Keep the old time control but still accept the display options.
                AppSettings kept = next;
                kept.timeControl = m_settings.timeControl;
                applySettings(kept, false);
                saveSettings(m_settings);
                if (wasRunning) m_engine.resume(now());
                refresh();
                return;
            }
        }
        applySettings(next, resetClock);
        saveSettings(m_settings);
        applied = true;
    }
    if (wasRunning && !(applied && resetClock)) m_engine.resume(now());
    refresh();
}

void MainWindow::toggleFullscreen() {
    if (isFullScreen()) showNormal();
    else showFullScreen();
}

void MainWindow::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (!e->isAutoRepeat()) onMovePressed();   // holding the key must not register extra moves
        e->accept();
        return;
    default:
        break;
    }
    QMainWindow::keyPressEvent(e);
}

void MainWindow::closeEvent(QCloseEvent* e) {
    saveSettings(m_settings);
    QMainWindow::closeEvent(e);
}

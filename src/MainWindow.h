#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QTimer>

#include "ClockEngine.h"
#include "Storage.h"

class ClockWidget;
class QAction;
class QKeyEvent;
class QLabel;
class QPushButton;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void closeEvent(QCloseEvent* e) override;

private:
    qint64 now() const { return m_elapsed.elapsed(); }

    void onTick();
    void onMovePressed();
    void onPenalty(int side, int sign);
    void onPanelClicked(int side);
    void togglePause();
    void resetGame();
    void openSettings();
    void toggleFullscreen();
    void onFlagFell();
    void refresh();
    void updateStatus();
    void applySettings(const AppSettings& s, bool resetClock);

    AppSettings m_settings;
    cc::ClockEngine m_engine;
    QElapsedTimer m_elapsed;
    QTimer m_timer;

    ClockWidget* m_clockWidget;
    QLabel* m_status;
    QPushButton* m_pauseBtn;
    QAction* m_pauseAct;
    QAction* m_resetAct;
    QAction* m_settingsAct;
    QAction* m_fullAct;
};

#pragma once

#include <QDialog>

#include "Editors.h"
#include "Storage.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QStackedWidget;

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(const AppSettings& current, QWidget* parent = nullptr);
    AppSettings settings() const;

    void accept() override;

private:
    cc::TimeControl buildTimeControl() const;
    void loadTimeControl(const cc::TimeControl& tc);
    void refreshPresets(const QString& selectPath = QString());
    void updateWhiteSideItems();
    void updateTenthsEnabled();
    void updateUnifyVisibility();
    void setStackPage(int index);

    void onAnyEdit();
    void onCopy(int from);
    void onUndo();
    void clearUndo();

    void onLoadPreset();
    void onSavePreset();
    void onRestoreBuiltins();

    AppSettings m_base;
    QString m_tcName;
    QList<PresetEntry> m_presets;

    QComboBox* m_presetCombo;
    QLabel* m_presetProblems;
    QCheckBox* m_stagesCheck;
    QStackedWidget* m_stack;
    QCheckBox* m_unify;
    PlayerEditor* m_player[2];
    PlayerEditor* m_both;
    StagesEditor* m_stages;
    QComboBox* m_stageMode;
    QComboBox* m_layout;
    QComboBox* m_whiteSide;
    QComboBox* m_tenths;
    DurationEdit* m_tenthsBelow;
    DurationEdit* m_penalty;
    QCheckBox* m_sound;
    QCheckBox* m_confirmReset;

    // Undo for "Copy to other side": remembers what the target held before the copy.
    cc::Stage m_undoPrev;
    int m_undoTarget = -1;
};

// Small reusable editor widgets used by the settings dialog.
#pragma once

#include <QGroupBox>
#include <QWidget>

#include <vector>

#include "ClockEngine.h"

class QComboBox;
class QPushButton;
class QSpinBox;
class QTableWidget;

// Hours / minutes / seconds / tenths of a second, each in its own field (hours optional).
// Programmatic setMs() never emits changed(); user edits do.
class DurationEdit : public QWidget {
    Q_OBJECT
public:
    explicit DurationEdit(bool withHours, QWidget* parent = nullptr);
    qint64 ms() const;
    void setMs(qint64 ms);

signals:
    void changed();

private:
    QSpinBox* m_h = nullptr;
    QSpinBox* m_m = nullptr;
    QSpinBox* m_s = nullptr;
    QSpinBox* m_t = nullptr;   // tenths of a second, 0-9
};

// Time, increment type and increment for one player, plus "Copy to other side" and Undo.
class PlayerEditor : public QGroupBox {
    Q_OBJECT
public:
    PlayerEditor(const QString& title, const QString& otherName, QWidget* parent = nullptr);
    cc::Stage value() const;
    void setValue(const cc::Stage& s);   // does not emit edited()
    void setUndoVisible(bool visible);

signals:
    void edited();
    void copyClicked();
    void undoClicked();

private:
    DurationEdit* m_time;
    QComboBox* m_type;
    DurationEdit* m_inc;
    QPushButton* m_copy;
    QPushButton* m_undo;
};

// Table of stages (shared by both players).
class StagesEditor : public QWidget {
    Q_OBJECT
public:
    explicit StagesEditor(QWidget* parent = nullptr);
    std::vector<cc::Stage> value() const;
    void setValue(const std::vector<cc::Stage>& stages);   // does not emit edited()

signals:
    void edited();

private:
    struct Row {
        QSpinBox* moves = nullptr;      // null for the last stage ("rest of game")
        DurationEdit* time = nullptr;
        QComboBox* type = nullptr;
        DurationEdit* inc = nullptr;
    };
    void rebuild(const std::vector<cc::Stage>& stages);
    void addStage();
    void removeStage();

    QTableWidget* m_table;
    QPushButton* m_add;
    QPushButton* m_remove;
    std::vector<Row> m_rows;
};

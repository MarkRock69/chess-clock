#include "Editors.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

// ---------------------------------------------------------------- helpers

static void fillIncrementCombo(QComboBox* c) {
    c->addItem(QObject::tr("Fischer"), static_cast<int>(cc::IncrementType::Fischer));
    c->addItem(QObject::tr("Bronstein"), static_cast<int>(cc::IncrementType::Bronstein));
    c->addItem(QObject::tr("Delay"), static_cast<int>(cc::IncrementType::Delay));
    c->setItemData(0, QObject::tr("Fischer: the increment is added to your clock after every move."), Qt::ToolTipRole);
    c->setItemData(1, QObject::tr("Bronstein: after each move you get back the time you spent, up to the increment."), Qt::ToolTipRole);
    c->setItemData(2, QObject::tr("Delay: your clock waits for the increment at the start of every turn before counting down."), Qt::ToolTipRole);
}

static cc::IncrementType incrementOf(const QComboBox* c) {
    return static_cast<cc::IncrementType>(c->currentData().toInt());
}

static void setIncrement(QComboBox* c, cc::IncrementType t) {
    const int i = c->findData(static_cast<int>(t));
    if (i >= 0) c->setCurrentIndex(i);
}

// ---------------------------------------------------------------- DurationEdit

DurationEdit::DurationEdit(bool withHours, QWidget* parent) : QWidget(parent) {
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(3);
    // The unit sits outside the input field, as a label to its right.
    auto make = [this, lay](int max, const QString& unit, int gapAfter) {
        auto* sb = new QSpinBox(this);
        sb->setRange(0, max);
        sb->setAlignment(Qt::AlignRight);
        connect(sb, qOverload<int>(&QSpinBox::valueChanged), this, &DurationEdit::changed);
        lay->addWidget(sb);
        lay->addWidget(new QLabel(unit, this));
        if (gapAfter > 0) lay->addSpacing(gapAfter);
        return sb;
    };
    // Layout: [h] h  [m] m  [s] . [tenths] s
    if (withHours) m_h = make(99, QStringLiteral("h"), 6);
    m_m = make(59, QStringLiteral("m"), 6);
    m_s = make(59, QStringLiteral("."), 0);
    m_t = make(9, QStringLiteral("s"), 0);
    m_t->setToolTip(QObject::tr("Tenths of a second"));
}

qint64 DurationEdit::ms() const {
    const qint64 sec = (m_h ? m_h->value() : 0) * 3600 + m_m->value() * 60 + m_s->value();
    return sec * 1000 + m_t->value() * 100;
}

void DurationEdit::setMs(qint64 ms) {
    const qint64 tenthsTotal = std::max<qint64>(0, (ms + 50) / 100);   // round to the nearest tenth
    const qint64 sec = tenthsTotal / 10;
    int h = static_cast<int>(std::min<qint64>(99, sec / 3600));
    int m = static_cast<int>((sec / 60) % 60);
    int s = static_cast<int>(sec % 60);
    int t = static_cast<int>(tenthsTotal % 10);
    if (!m_h && sec >= 3600) {   // no hours field: clamp to 59:59.9
        m = 59;
        s = 59;
        t = 9;
    }
    if (m_h) {
        const QSignalBlocker b(m_h);
        m_h->setValue(h);
    }
    {
        const QSignalBlocker b(m_m);
        m_m->setValue(m);
    }
    {
        const QSignalBlocker b(m_s);
        m_s->setValue(s);
    }
    {
        const QSignalBlocker b(m_t);
        m_t->setValue(t);
    }
}

// ---------------------------------------------------------------- PlayerEditor

PlayerEditor::PlayerEditor(const QString& title, const QString& otherName, QWidget* parent)
    : QGroupBox(title, parent) {
    m_time = new DurationEdit(true, this);
    m_type = new QComboBox(this);
    fillIncrementCombo(m_type);
    m_inc = new DurationEdit(false, this);

    auto* form = new QFormLayout;
    form->addRow(tr("Time"), m_time);
    form->addRow(tr("Increment type"), m_type);
    form->addRow(tr("Increment"), m_inc);

    m_copy = new QPushButton(tr("Copy to %1").arg(otherName), this);
    m_copy->setAutoDefault(false);
    m_undo = new QPushButton(tr("Undo"), this);
    m_undo->setAutoDefault(false);
    const bool hasCopy = !otherName.isEmpty();   // the "both players" editor has no copy/undo
    QSizePolicy sp = m_undo->sizePolicy();
    sp.setRetainSizeWhenHidden(hasCopy);   // showing Undo must not make the dialog jump
    m_undo->setSizePolicy(sp);
    m_undo->hide();
    m_copy->setVisible(hasCopy);

    auto* v = new QVBoxLayout(this);
    v->addLayout(form);
    v->addWidget(m_copy);
    v->addWidget(m_undo);
    v->addStretch(1);

    connect(m_time, &DurationEdit::changed, this, &PlayerEditor::edited);
    connect(m_inc, &DurationEdit::changed, this, &PlayerEditor::edited);
    connect(m_type, qOverload<int>(&QComboBox::currentIndexChanged), this, &PlayerEditor::edited);
    connect(m_copy, &QPushButton::clicked, this, &PlayerEditor::copyClicked);
    connect(m_undo, &QPushButton::clicked, this, &PlayerEditor::undoClicked);
}

cc::Stage PlayerEditor::value() const {
    cc::Stage s;
    s.moves = 0;
    s.timeMs = m_time->ms();
    s.increment = incrementOf(m_type);
    s.incrementMs = m_inc->ms();
    return s;
}

void PlayerEditor::setValue(const cc::Stage& s) {
    m_time->setMs(s.timeMs);
    m_inc->setMs(s.incrementMs);
    const QSignalBlocker b(m_type);
    setIncrement(m_type, s.increment);
}

void PlayerEditor::setUndoVisible(bool visible) {
    m_undo->setVisible(visible);
}

// ---------------------------------------------------------------- StagesEditor

StagesEditor::StagesEditor(QWidget* parent) : QWidget(parent) {
    m_table = new QTableWidget(0, 5, this);
    m_table->setHorizontalHeaderLabels({tr("Stage"), tr("Moves (each player)"), tr("Time"),
                                        tr("Increment type"), tr("Increment")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setFocusPolicy(Qt::NoFocus);
    const int widths[5] = {60, 150, 310, 130, 220};
    for (int i = 0; i < 5; ++i) {
        m_table->setColumnWidth(i, widths[i]);
        m_table->horizontalHeader()->setSectionResizeMode(i, QHeaderView::Fixed);
    }
    m_table->setMinimumWidth(900);

    m_add = new QPushButton(tr("Add stage"), this);
    m_remove = new QPushButton(tr("Remove last stage"), this);
    m_add->setAutoDefault(false);
    m_remove->setAutoDefault(false);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_add);
    buttons->addWidget(m_remove);
    buttons->addStretch(1);

    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_table);
    v->addLayout(buttons);

    connect(m_add, &QPushButton::clicked, this, &StagesEditor::addStage);
    connect(m_remove, &QPushButton::clicked, this, &StagesEditor::removeStage);
}

std::vector<cc::Stage> StagesEditor::value() const {
    std::vector<cc::Stage> out;
    for (const Row& r : m_rows) {
        cc::Stage s;
        s.moves = r.moves ? r.moves->value() : 0;
        s.timeMs = r.time->ms();
        s.increment = incrementOf(r.type);
        s.incrementMs = r.inc->ms();
        out.push_back(s);
    }
    return out;
}

void StagesEditor::setValue(const std::vector<cc::Stage>& stages) {
    rebuild(stages);
}

void StagesEditor::rebuild(const std::vector<cc::Stage>& input) {
    std::vector<cc::Stage> stages = input;
    if (stages.empty()) {
        cc::Stage s;
        s.timeMs = 15 * 60 * 1000;
        stages.push_back(s);
    }
    m_rows.clear();
    m_table->clearContents();
    m_table->setRowCount(static_cast<int>(stages.size()));

    const int last = static_cast<int>(stages.size()) - 1;
    for (int i = 0; i <= last; ++i) {
        const cc::Stage& st = stages[i];
        Row r;

        auto* num = new QTableWidgetItem(QString::number(i + 1));
        num->setFlags(Qt::ItemIsEnabled);
        num->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 0, num);

        if (i < last) {
            r.moves = new QSpinBox;
            r.moves->setRange(1, 999);
            r.moves->setValue(std::max(1, st.moves));
            r.moves->setAlignment(Qt::AlignRight);
            connect(r.moves, qOverload<int>(&QSpinBox::valueChanged), this, &StagesEditor::edited);
            m_table->setCellWidget(i, 1, r.moves);
        } else {
            auto* label = new QLabel(tr("rest of game"));
            label->setAlignment(Qt::AlignCenter);
            m_table->setCellWidget(i, 1, label);
        }

        r.time = new DurationEdit(true);
        r.time->setMs(st.timeMs);
        connect(r.time, &DurationEdit::changed, this, &StagesEditor::edited);
        m_table->setCellWidget(i, 2, r.time);

        r.type = new QComboBox;
        fillIncrementCombo(r.type);
        setIncrement(r.type, st.increment);
        connect(r.type, qOverload<int>(&QComboBox::currentIndexChanged), this, &StagesEditor::edited);
        m_table->setCellWidget(i, 3, r.type);

        r.inc = new DurationEdit(false);
        r.inc->setMs(st.incrementMs);
        connect(r.inc, &DurationEdit::changed, this, &StagesEditor::edited);
        m_table->setCellWidget(i, 4, r.inc);

        m_table->setRowHeight(i, 40);
        m_rows.push_back(r);
    }

    const int visibleRows = std::min<int>(static_cast<int>(stages.size()), 4);
    m_table->setMinimumHeight(m_table->horizontalHeader()->height() + visibleRows * 40 + 6);
    m_remove->setEnabled(stages.size() > 1);
}

void StagesEditor::addStage() {
    std::vector<cc::Stage> st = value();
    if (!st.empty()) st.back().moves = 20;   // the old last stage now needs a move count
    cc::Stage s;
    s.moves = 0;
    s.timeMs = 15 * 60 * 1000;
    s.increment = st.empty() ? cc::IncrementType::Fischer : st.back().increment;
    s.incrementMs = st.empty() ? 0 : st.back().incrementMs;
    st.push_back(s);
    rebuild(st);
    emit edited();
}

void StagesEditor::removeStage() {
    std::vector<cc::Stage> st = value();
    if (st.size() <= 1) return;
    st.pop_back();
    st.back().moves = 0;
    rebuild(st);
    emit edited();
}

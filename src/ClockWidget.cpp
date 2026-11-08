#include "ClockWidget.h"

#include <QFontDatabase>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace {

const QColor kWhiteBg(0xF1, 0xF0, 0xEA);
const QColor kWhiteFg(0x1E, 0x1E, 0x1E);
const QColor kBlackBg(0x26, 0x26, 0x26);
const QColor kBlackFg(0xEE, 0xEE, 0xEE);
const QColor kFlagBg(0xB3, 0x26, 0x1E);
const QColor kAccent(0x2E, 0xA0, 0x5C);

QString compactDuration(qint64 ms) {
    const qint64 sec = ms / 1000;
    if (ms % 1000 != 0) return QString::number(ms / 1000.0, 'f', 1) + QLatin1Char('s');
    if (sec % 60 == 0 && sec >= 60) return QString::number(sec / 60) + QLatin1Char('m');
    if (sec < 60) return QString::number(sec) + QLatin1Char('s');
    return QString::number(sec / 60) + QStringLiteral("m") + QString::number(sec % 60) + QLatin1Char('s');
}

}  // namespace

ClockWidget::ClockWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setAutoFillBackground(false);
}

void ClockWidget::applyDisplay(const AppSettings& s) {
    m_layout = s.layout;
    m_whiteFirst = s.whiteFirst;
    m_tenths = s.tenths;
    m_tenthsBelowMs = s.tenthsBelowMs;
    m_penaltyMs = s.penaltyMs;
    update();
}

// ---------------------------------------------------------------- geometry

ClockWidget::Parts ClockWidget::partsFor(const QRectF& u) const {
    Parts p;
    const bool hasButtons = m_penaltyMs > 0;   // a penalty of zero hides the buttons
    const qreal lineH = u.height() * 0.07;
    p.info1 = QRectF(u.left(), u.top(), u.width(), lineH);
    p.info2 = QRectF(u.left(), u.top() + lineH, u.width(), lineH);
    // Without the button row the time gets that space too.
    p.time = QRectF(u.left(), u.top() + 2 * lineH + u.height() * 0.02, u.width(),
                    u.height() * (hasButtons ? 0.56 : 0.76));
    const qreal bh = std::min<qreal>(u.height() * 0.2, 90.0);
    p.buttons = QRectF(u.left(), u.bottom() - bh, u.width(), bh);
    return p;
}

void ClockWidget::computeLayout() {
    const qreal w = width();
    const qreal h = height();
    m_buttons.clear();

    for (int side = 0; side < 2; ++side) {
        const int pos = m_whiteFirst ? side : 1 - side;   // 0 = left / top / upper-left
        QPolygonF shape;
        QRectF usable;
        switch (m_layout) {
        case LayoutMode::Vertical: {
            const QRectF r(pos * w / 2, 0, w / 2, h);
            shape = QPolygonF(r);
            const qreal m = std::min(r.width(), r.height()) * 0.07;
            usable = r.adjusted(m, m, -m, -m);
            break;
        }
        case LayoutMode::Horizontal: {
            const QRectF r(0, pos * h / 2, w, h / 2);
            shape = QPolygonF(r);
            const qreal m = std::min(r.width(), r.height()) * 0.07;
            usable = r.adjusted(m, m, -m, -m);
            break;
        }
        case LayoutMode::Diagonal:
            // The dividing line runs from the top-right to the bottom-left corner.
            if (pos == 0) {
                shape << QPointF(0, 0) << QPointF(w, 0) << QPointF(0, h);
                usable = QRectF(0.04 * w, 0.08 * h, 0.30 * w, 0.50 * h);
            } else {
                shape << QPointF(w, 0) << QPointF(w, h) << QPointF(0, h);
                usable = QRectF(0.66 * w, 0.42 * h, 0.30 * w, 0.50 * h);
            }
            break;
        case LayoutMode::DiagonalAlt:
            // The dividing line runs from the top-left to the bottom-right corner.
            if (pos == 0) {
                shape << QPointF(0, 0) << QPointF(w, 0) << QPointF(w, h);
                usable = QRectF(0.66 * w, 0.08 * h, 0.30 * w, 0.50 * h);
            } else {
                shape << QPointF(0, 0) << QPointF(w, h) << QPointF(0, h);
                usable = QRectF(0.04 * w, 0.42 * h, 0.30 * w, 0.50 * h);
            }
            break;
        }
        m_shape[side] = shape;
        m_usable[side] = usable;

        if (m_penaltyMs <= 0) continue;   // no penalty buttons: nothing to draw or click

        const Parts parts = partsFor(usable);
        const qreal bh = parts.buttons.height();
        const qreal gap = bh * 0.3;
        const qreal bw = std::min((parts.buttons.width() - gap) / 2, bh * 2.6);
        const qreal x0 = parts.buttons.center().x() - (2 * bw + gap) / 2;
        m_buttons.push_back({QRectF(x0, parts.buttons.top(), bw, bh), side, -1});
        m_buttons.push_back({QRectF(x0 + bw + gap, parts.buttons.top(), bw, bh), side, +1});
    }
}

int ClockWidget::buttonAt(const QPointF& pos) {
    computeLayout();
    for (size_t i = 0; i < m_buttons.size(); ++i)
        if (m_buttons[i].rect.contains(pos)) return static_cast<int>(i);
    return -1;
}

// ---------------------------------------------------------------- text helpers

QString ClockWidget::formatTime(qint64 ms) const {
    if (ms < 0) ms = 0;
    const bool tenths = m_tenths == TenthsMode::Always ||
                        (m_tenths == TenthsMode::Below && ms <= m_tenthsBelowMs);
    // Round up, like a real clock: it shows 0:01 until the time is truly gone.
    const qint64 shown = tenths ? (ms + 99) / 100 * 100 : (ms + 999) / 1000 * 1000;
    const qint64 totalSec = shown / 1000;
    const int t = static_cast<int>((shown % 1000) / 100);
    const int h = static_cast<int>(totalSec / 3600);
    const int m = static_cast<int>((totalSec / 60) % 60);
    const int s = static_cast<int>(totalSec % 60);
    QString out;
    if (h > 0)
        out = QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(s, 2, 10, QLatin1Char('0'));
    else
        out = QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
    if (tenths) out += QLatin1Char('.') + QString::number(t);
    return out;
}

QString ClockWidget::incrementText(const cc::Stage& s) const {
    if (s.incrementMs <= 0) return tr("no increment");
    switch (s.increment) {
    case cc::IncrementType::Fischer: return tr("Fischer +%1").arg(compactDuration(s.incrementMs));
    case cc::IncrementType::Bronstein: return tr("Bronstein %1").arg(compactDuration(s.incrementMs));
    case cc::IncrementType::Delay: return tr("Delay %1").arg(compactDuration(s.incrementMs));
    }
    return {};
}

// ---------------------------------------------------------------- painting

void ClockWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(rect(), QColor(0x14, 0x14, 0x14));
    if (!m_engine) return;
    computeLayout();
    drawPanel(p, cc::ClockEngine::White);
    drawPanel(p, cc::ClockEngine::Black);
}

void ClockWidget::drawPanel(QPainter& p, int side) {
    const cc::ClockEngine& e = *m_engine;
    const auto state = e.state();
    const bool isWhite = side == cc::ClockEngine::White;
    const bool flagged = e.flagged() == side;
    const bool highlighted = !flagged && state != cc::ClockEngine::State::Finished && e.active() == side;
    const bool paused = state == cc::ClockEngine::State::Paused;

    QColor bg = isWhite ? kWhiteBg : kBlackBg;
    QColor fg = isWhite ? kWhiteFg : kBlackFg;
    if (flagged) {
        bg = kFlagBg;
        fg = Qt::white;
    }

    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawPolygon(m_shape[side]);
    if (!highlighted && !flagged) {
        p.setBrush(QColor(128, 128, 128, 95));   // dim the side that is not on move
        p.drawPolygon(m_shape[side]);
    }
    if (highlighted) {
        const qreal pw = std::max<qreal>(4, std::min(width(), height()) * 0.012);
        QPainterPath path;
        path.addPolygon(m_shape[side]);
        p.save();
        p.setClipPath(path);
        p.setPen(QPen(paused ? QColor(0xE0, 0xA0, 0x20) : kAccent, pw * 2));
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(m_shape[side]);
        p.restore();
    }

    const Parts parts = partsFor(m_usable[side]);
    const qint64 remaining = e.remainingMs(side, m_now);

    // --- time
    const QString text = formatTime(remaining);
    QFont tf = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    tf.setBold(true);
    int px = std::max(10, static_cast<int>(parts.time.height() * 0.95));
    tf.setPixelSize(px);
    const qreal adv = QFontMetricsF(tf).horizontalAdvance(text);
    if (adv > parts.time.width()) {
        px = std::max(10, static_cast<int>(px * parts.time.width() / adv * 0.98));
        tf.setPixelSize(px);
    }
    QColor timeColor = fg;
    if (!flagged && remaining > 0 && remaining <= 10000)
        timeColor = isWhite ? QColor(0xC6, 0x28, 0x28) : QColor(0xFF, 0x6B, 0x6B);
    p.setFont(tf);
    p.setPen(timeColor);
    p.drawText(parts.time, Qt::AlignCenter, text);

    // --- info lines
    QFont inf = font();
    inf.setPixelSize(std::max(9, static_cast<int>(parts.info1.height() * 0.62)));
    p.setFont(inf);
    p.setPen(fg);

    QString line1 = isWhite ? tr("WHITE") : tr("BLACK");
    line1 += QStringLiteral("  ·  ") + tr("move %1").arg(e.moves(side) + 1);
    if (e.stageCount(side) > 1)
        line1 += QStringLiteral("  ·  ") + tr("stage %1/%2").arg(e.stageIndex(side) + 1).arg(e.stageCount(side));
    p.drawText(parts.info1, Qt::AlignCenter, line1);

    QString line2;
    if (flagged) line2 = tr("OUT OF TIME");
    else if (paused && highlighted) line2 = tr("PAUSED");
    else line2 = incrementText(e.currentStage(side));
    QColor c2 = fg;
    c2.setAlpha(190);
    p.setPen(c2);
    p.drawText(parts.info2, Qt::AlignCenter, line2);

    // --- penalty buttons
    QFont bf = font();
    bf.setBold(true);
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const Button& b = m_buttons[i];
        if (b.side != side) continue;
        const bool hover = static_cast<int>(i) == m_hover;
        QColor fill = fg;
        fill.setAlpha(hover ? 80 : 32);
        QColor border = fg;
        border.setAlpha(140);
        p.setBrush(fill);
        p.setPen(QPen(border, 1.5));
        p.drawRoundedRect(b.rect, b.rect.height() * 0.2, b.rect.height() * 0.2);
        bf.setPixelSize(std::max(9, static_cast<int>(b.rect.height() * 0.45)));
        p.setFont(bf);
        p.setPen(fg);
        const QString sign = b.sign < 0 ? QStringLiteral("−") : QStringLiteral("+");
        p.drawText(b.rect, Qt::AlignCenter, sign + compactDuration(m_penaltyMs));
    }
}

// ---------------------------------------------------------------- mouse

int ClockWidget::clickablePanelAt(const QPointF& pos) const {
    using State = cc::ClockEngine::State;
    if (!m_engine) return -1;
    // Before the game starts White is the side "on move", so clicking White starts the clock.
    if (m_engine->state() != State::Running && m_engine->state() != State::Idle) return -1;
    const int side = m_engine->active();
    return m_shape[side].containsPoint(pos, Qt::OddEvenFill) ? side : -1;
}

void ClockWidget::updateCursor(const QPointF& pos) {
    const bool clickable = buttonAt(pos) >= 0 || clickablePanelAt(pos) >= 0;
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void ClockWidget::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const QPointF pos = e->position();
    const int i = buttonAt(pos);   // also refreshes the panel shapes used below
    if (i >= 0) {
        // The penalty buttons sit inside the panels, so they win over the panel itself.
        emit penaltyRequested(m_buttons[i].side, m_buttons[i].sign);
        return;
    }
    const int side = clickablePanelAt(pos);
    if (side >= 0) {
        emit panelClicked(side);
        updateCursor(pos);   // the clock has switched sides, so the pointer may no longer be over it
    }
}

void ClockWidget::mouseMoveEvent(QMouseEvent* e) {
    const int i = buttonAt(e->position());
    if (i != m_hover) {
        m_hover = i;
        update();
    }
    updateCursor(e->position());
}

void ClockWidget::leaveEvent(QEvent*) {
    if (m_hover != -1) {
        m_hover = -1;
        unsetCursor();
        update();
    }
}

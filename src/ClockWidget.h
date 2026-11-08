// The two clock faces, custom painted. Supports vertical, horizontal and diagonal splits.
#pragma once

#include <QPolygonF>
#include <QRectF>
#include <QWidget>

#include <vector>

#include "ClockEngine.h"
#include "Storage.h"

class QPainter;

class ClockWidget : public QWidget {
    Q_OBJECT
public:
    explicit ClockWidget(QWidget* parent = nullptr);

    void setEngine(const cc::ClockEngine* engine) { m_engine = engine; }
    void setNow(qint64 now) { m_now = now; }
    void applyDisplay(const AppSettings& s);

    QSize sizeHint() const override { return {1000, 600}; }
    QSize minimumSizeHint() const override { return {520, 320}; }

signals:
    void penaltyRequested(int side, int sign);   // sign: +1 adds time, -1 removes time
    void panelClicked(int side);                 // the side whose clock is running was clicked

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    struct Button {
        QRectF rect;
        int side;
        int sign;
    };
    struct Parts {
        QRectF info1, info2, time, buttons;
    };

    void computeLayout();
    Parts partsFor(const QRectF& usable) const;
    void drawPanel(QPainter& p, int side);
    QString formatTime(qint64 ms) const;
    QString incrementText(const cc::Stage& s) const;
    int buttonAt(const QPointF& pos);
    // Side whose panel contains pos and may be clicked (the running side, or White before the start).
    int clickablePanelAt(const QPointF& pos) const;
    void updateCursor(const QPointF& pos);

    const cc::ClockEngine* m_engine = nullptr;
    qint64 m_now = 0;

    LayoutMode m_layout = LayoutMode::Vertical;
    bool m_whiteFirst = true;
    TenthsMode m_tenths = TenthsMode::Below;
    qint64 m_tenthsBelowMs = 15000;
    qint64 m_penaltyMs = 30000;

    QPolygonF m_shape[2];
    QRectF m_usable[2];
    std::vector<Button> m_buttons;
    int m_hover = -1;
};

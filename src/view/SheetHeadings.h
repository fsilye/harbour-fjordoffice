// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The letters above a SheetView's columns, or the numbers beside its rows. Place it along the
// view, as long as that is; it follows when the sheet is scrolled.

#pragma once

#include "SheetView.h"

#include <QColor>
#include <QFont>
#include <QPointer>
#include <QQuickPaintedItem>

class SheetHeadings : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(SheetView *view READ view WRITE setView NOTIFY changed)
    Q_PROPERTY(Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY changed)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY changed)
    Q_PROPERTY(QColor lineColor READ lineColor WRITE setLineColor NOTIFY changed)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY changed)

public:
    explicit SheetHeadings(QQuickItem *parent = nullptr);

    SheetView *view() const { return m_view; }
    void setView(SheetView *view);
    // Horizontal: the columns'
    Qt::Orientation orientation() const { return m_orientation; }
    void setOrientation(Qt::Orientation orientation) { set(m_orientation, orientation); }
    QColor color() const { return m_color; }
    void setColor(const QColor &color) { set(m_color, color); }
    QColor lineColor() const { return m_lineColor; }
    void setLineColor(const QColor &color) { set(m_lineColor, color); }
    // Drawn smaller when the rows are lower
    QFont font() const { return m_font; }
    void setFont(const QFont &font) { set(m_font, font); }

    void paint(QPainter *painter) override;

signals:
    void changed();

private:
    template <typename Value>
    void set(Value &member, const Value &value)
    {
        if (member == value)
            return;
        member = value;
        update();
        emit changed();
    }
    void follow() { update(); }
    void paintRange(QPainter *painter, double from, double to, double offset) const;

    QPointer<SheetView> m_view;
    Qt::Orientation m_orientation = Qt::Horizontal;
    QColor m_color = Qt::black;
    QColor m_lineColor = Qt::gray;
    QFont m_font;
};

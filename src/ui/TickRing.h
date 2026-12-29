// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

namespace jx {

// Corona de marcas de una perilla (270°): apagadas en gris y encendidas entre «origin» y «value» (0..1).
// Sólo se vuelve a pintar cuando cambia qué marcas están encendidas, no con cada movimiento.
class TickRing : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY changed)
    Q_PROPERTY(double origin READ origin WRITE setOrigin NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY changed)
public:
    explicit TickRing(QQuickItem* parent = nullptr);
    double value() const { return m_value; }
    void setValue(double v);
    double origin() const { return m_origin; }
    void setOrigin(double v);
    QColor accent() const { return m_accent; }
    void setAccent(const QColor& c);
    void paint(QPainter* p) override;
signals:
    void changed();
protected:
    void geometryChange(const QRectF& n, const QRectF& o) override;
private:
    static constexpr int kTicks = 41;
    void refresh();
    double m_value = 0, m_origin = 0;
    int m_first = 0, m_last = -1;
    QColor m_accent = Qt::white;
};

} // namespace jx

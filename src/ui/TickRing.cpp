// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "TickRing.h"

#include <QPainter>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace jx {

TickRing::TickRing(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setMipmap(true);   // la interfaz se escala según la ventana (DesktopUi.uiScale)
}

void TickRing::setValue(double v) {
    if (v == m_value) return;
    m_value = v;
    emit changed();
    refresh();
}
void TickRing::setOrigin(double v) {
    if (v == m_origin) return;
    m_origin = v;
    emit changed();
    refresh();
}
void TickRing::setAccent(const QColor& c) {
    if (c == m_accent) return;
    m_accent = c;
    emit changed();
    update();
}

void TickRing::refresh() {
    const double a = std::clamp(std::min(m_value, m_origin), 0.0, 1.0) * (kTicks - 1);
    const double b = std::clamp(std::max(m_value, m_origin), 0.0, 1.0) * (kTicks - 1);
    int first = static_cast<int>(std::ceil(a - 0.25)), last = static_cast<int>(std::floor(b + 0.25));
    if (std::abs(m_value - m_origin) < 0.004) { first = 0; last = -1; }   // en su valor neutro: nada encendido
    if (first == m_first && last == m_last) return;
    m_first = first;
    m_last = last;
    update();
}

void TickRing::geometryChange(const QRectF& n, const QRectF& o) {
    QQuickPaintedItem::geometryChange(n, o);
    // Al doble de resolución: las marcas son muy finas
    setTextureSize((n.size() * 2).toSize());
    update();
}

void TickRing::paint(QPainter* p) {
    const double c = width() / 2, r1 = c - 0.6;
    p->setRenderHint(QPainter::Antialiasing);
    p->translate(c, height() / 2);
    for (int i = 0; i < kTicks; ++i) {
        const bool lit = i >= m_first && i <= m_last, major = i % 10 == 0;
        const double a = qDegreesToRadians(135.0 + 270.0 * i / (kTicks - 1));
        const double r0 = c * (major ? 0.80 : 0.86);
        QPen pen(lit ? m_accent : QColor(255, 255, 255, major ? 165 : 88), major ? 1.3 : (lit ? 1.15 : 0.9));
        pen.setCapStyle(Qt::FlatCap);
        p->setPen(pen);
        p->drawLine(QPointF(std::cos(a) * r0, std::sin(a) * r0), QPointF(std::cos(a) * r1, std::sin(a) * r1));
    }
}

} // namespace jx

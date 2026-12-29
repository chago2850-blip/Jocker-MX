// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "VisualRenderer.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <algorithm>
#include <cmath>

namespace jx {

QStringList VisualRenderer::styleNames() {
    return {QStringLiteral("Espectro"), QStringLiteral("Ondas"), QStringLiteral("Partículas"), QStringLiteral("Túnel"),
            QStringLiteral("Láser")};
}

QStringList videoFxNames() {
    return {QStringLiteral("Ninguno"), QStringLiteral("Blanco y negro"), QStringLiteral("Invertir"), QStringLiteral("Estrobo"),
            QStringLiteral("Espejo"), QStringLiteral("Caleidoscopio"), QStringLiteral("Pulso")};
}

QColor VisualRenderer::hue(double h, double s, double v, double a) {
    h = h - std::floor(h);
    return QColor::fromHsvF(float(h), float(std::clamp(s, 0.0, 1.0)), float(std::clamp(v, 0.0, 1.0)), float(std::clamp(a, 0.0, 1.0)));
}

void VisualRenderer::render(QPainter* p, const QRectF& area, const VisualFrame& f, int style) {
    if (m_lastTime < 0) m_hue += 0.21 * style;              // cada estilo arranca con su propia paleta
    const double dt = m_lastTime < 0 ? 1.0 / 30 : std::clamp(f.time - m_lastTime, 0.0, 0.2);
    m_lastTime = f.time;
    m_hue += dt * (0.02 + 0.08 * f.mid);                  // el color va girando más rápido con la música
    if (f.beatCount != m_lastBeat) { if (m_lastBeat >= 0) m_hue += 0.04; m_lastBeat = f.beatCount; }
    m_spin += dt * (0.2 + 1.5 * f.mid);
    m_zoom += dt * (0.25 + 1.6 * f.bass + 0.6 * f.beat);

    // Fondo: casi negro con un resplandor que respira con el bajo
    p->fillRect(area, QColor(4, 4, 10));
    QRadialGradient glow(area.center(), std::max(area.width(), area.height()) * 0.7);
    glow.setColorAt(0, hue(m_hue + 0.5, 0.85, 0.10 + 0.30 * f.bass, 1));
    glow.setColorAt(1, QColor(4, 4, 10));
    p->fillRect(area, glow);
    p->setRenderHint(QPainter::Antialiasing, true);
    p->save();
    p->setClipRect(area);
    switch (std::clamp(style, 0, StyleCount - 1)) {
    case Espectro: spectrum(p, area, f); break;
    case Ondas: rings(p, area, f); break;
    case Particulas: particles(p, area, f); break;
    case Tunel: tunnel(p, area, f); break;
    case Laser: lasers(p, area, f); break;
    }
    p->restore();
    if (f.beat > 0.6) p->fillRect(area, QColor(255, 255, 255, int((f.beat - 0.6) * 70)));   // destello leve en el golpe
}

void VisualRenderer::spectrum(QPainter* p, const QRectF& r, const VisualFrame& f) {
    const int n = VisualFrame::kBands;
    const double gap = r.width() * 0.004, w = (r.width() - gap * (n * 2 + 1)) / (n * 2);
    const double mid = r.center().y();
    for (int i = 0; i < n * 2; ++i) {   // simétrico: graves al centro
        const int b = i < n ? n - 1 - i : i - n;
        const double v = std::pow(f.bands[b], 1.6) * (0.85 + 0.25 * f.beat);
        const double h = std::max(2.0, v * r.height() * 0.46);
        const double x = r.left() + gap + i * (w + gap);
        QLinearGradient g(0, mid - h, 0, mid + h);
        const QColor c = hue(m_hue + b * 0.012);
        g.setColorAt(0, hue(m_hue + b * 0.012 + 0.15, 0.6, 1));
        g.setColorAt(0.5, c);
        g.setColorAt(1, hue(m_hue + b * 0.012 + 0.15, 0.6, 1));
        p->fillRect(QRectF(x, mid - h, w, h * 2), g);
    }
    // Línea de la forma de onda por encima
    QPainterPath path;
    for (int i = 0; i < int(f.wave.size()); ++i) {
        const double x = r.left() + r.width() * i / (f.wave.size() - 1);
        const double y = mid + f.wave[i] * r.height() * 0.3;
        if (i == 0) path.moveTo(x, y); else path.lineTo(x, y);
    }
    p->setPen(QPen(QColor(255, 255, 255, 160), std::max(1.5, r.height() / 300)));
    p->drawPath(path);
}

void VisualRenderer::rings(QPainter* p, const QRectF& r, const VisualFrame& f) {
    const QPointF c = r.center();
    const double base = std::min(r.width(), r.height()) * (0.18 + 0.06 * f.bass + 0.05 * f.beat);
    // Anillo de espectro radial (dos vueltas simétricas)
    QPainterPath path;
    const int pts = VisualFrame::kBands * 4;
    for (int i = 0; i <= pts; ++i) {
        const int k = i % pts;
        const int b = k < pts / 2 ? (k * 2 * VisualFrame::kBands / pts) : ((pts - k) * 2 * VisualFrame::kBands / pts);
        auto band = [&](int i) { return double(f.bands[std::clamp(i, 0, VisualFrame::kBands - 1)]); };
        const double v = (band(b - 1) + 2 * band(b) + band(b + 1)) / 4;   // suavizado entre vecinas
        const double rad = base * (1.0 + 0.9 * v);
        const double a = m_spin * 0.3 + 2 * M_PI * k / pts;
        const QPointF q(c.x() + rad * std::cos(a), c.y() + rad * std::sin(a));
        if (i == 0) path.moveTo(q); else path.lineTo(q);
    }
    path.closeSubpath();
    p->setPen(QPen(hue(m_hue, 0.7, 1), std::max(2.0, base / 40)));
    p->setBrush(hue(m_hue + 0.1, 0.9, 0.6, 0.35));
    p->drawPath(path);
    // Ondas que salen del centro con cada golpe
    for (int k = 0; k < 6; ++k) {
        const double ph = std::fmod(m_zoom * 0.35 + k / 6.0, 1.0);
        const double rad = base * (1.1 + ph * 3.2);
        p->setPen(QPen(hue(m_hue + 0.3 + k * 0.05, 0.8, 1, (1 - ph) * (0.35 + 0.6 * f.level)), 2 + 6 * (1 - ph) * f.bass));
        p->setBrush(Qt::NoBrush);
        p->drawEllipse(c, rad, rad);
    }
    p->setPen(Qt::NoPen);
    p->setBrush(hue(m_hue + 0.5, 0.4, 1, 0.5 + 0.5 * f.beat));
    const double core = base * (0.35 + 0.4 * f.beat);
    p->drawEllipse(c, core, core);
}

void VisualRenderer::particles(QPainter* p, const QRectF& r, const VisualFrame& f) {
    const double dt = 1.0 / 30;
    std::uniform_real_distribution<double> u(0, 1);
    const QPointF c = r.center();
    int spawn = int(2 + 30 * f.level * f.level);
    if (f.beat > 0.9) spawn += 60;                          // estallido en el golpe
    for (int i = 0; i < spawn && m_parts.size() < 900; ++i) {
        const double a = u(m_rng) * 2 * M_PI, sp = (0.05 + 0.5 * u(m_rng)) * (0.5 + f.bass + f.beat);
        m_parts.push_back({0, 0, std::cos(a) * sp, std::sin(a) * sp, 1.0, m_hue + u(m_rng) * 0.25, 0.4 + u(m_rng)});
    }
    const double scale = std::min(r.width(), r.height());
    const double speed = 1.0 + 2.5 * f.level;
    p->setPen(Qt::NoPen);
    for (auto& q : m_parts) {
        q.x += q.vx * dt * speed;
        q.y += q.vy * dt * speed;
        q.life -= dt * 0.5;
        const double s = scale * 0.006 * q.size * (1 + 1.5 * f.high);
        p->setBrush(hue(q.hue, 0.7, 1, std::max(0.0, q.life)));
        p->drawEllipse(QPointF(c.x() + q.x * scale, c.y() + q.y * scale), s, s);
    }
    m_parts.erase(std::remove_if(m_parts.begin(), m_parts.end(),
                                 [](const Particle& q) { return q.life <= 0 || std::abs(q.x) > 1.2 || std::abs(q.y) > 1.2; }),
                  m_parts.end());
}

void VisualRenderer::tunnel(QPainter* p, const QRectF& r, const VisualFrame& f) {
    const QPointF c = r.center();
    const double maxR = std::hypot(r.width(), r.height()) * 0.6;
    const int rings = 14;
    p->setBrush(Qt::NoBrush);
    for (int k = rings - 1; k >= 0; --k) {
        const double ph = std::fmod(k / double(rings) + m_zoom * 0.12, 1.0);
        const double d = std::pow(ph, 2.2);                 // perspectiva: los lejanos se juntan
        const double rad = maxR * d;
        const int sides = 6;
        QPolygonF poly;
        const double rot = m_spin * 0.5 + ph * 1.5;
        for (int s = 0; s < sides; ++s) {
            const double a = rot + 2 * M_PI * s / sides;
            const double wob = 1 + 0.25 * f.bands[(k * 2 + s) % VisualFrame::kBands];
            poly << QPointF(c.x() + rad * wob * std::cos(a), c.y() + rad * wob * std::sin(a));
        }
        p->setPen(QPen(hue(m_hue + ph * 0.4, 0.85, 1, 0.25 + 0.75 * ph), 1 + ph * (3 + 10 * f.bass)));
        p->drawPolygon(poly);
    }
}

void VisualRenderer::lasers(QPainter* p, const QRectF& r, const VisualFrame& f) {
    const QPointF origin(r.center().x(), r.bottom() + r.height() * 0.05);
    const int beams = 12;
    p->setCompositionMode(QPainter::CompositionMode_Plus);   // los rayos se suman como luz
    for (int i = 0; i < beams; ++i) {
        const int b = i * VisualFrame::kBands / beams;
        const double v = f.bands[b];
        const double sweep = std::sin(m_spin * (0.6 + i * 0.07) + i) * 0.55;
        const double a = -M_PI / 2 + sweep + (i - beams / 2.0) * 0.09;
        const double len = r.height() * (0.6 + 0.8 * v);
        const QPointF end(origin.x() + len * std::cos(a), origin.y() + len * std::sin(a));
        const QColor col = hue(m_hue + i * 0.08, 0.9, 1, 0.3 + 0.7 * v);
        p->setPen(QPen(QColor(col.red(), col.green(), col.blue(), col.alpha() / 3), 6 + 14 * v * (1 + f.beat), Qt::SolidLine, Qt::RoundCap));
        p->drawLine(origin, end);                            // halo
        p->setPen(QPen(col, 1.5 + 2.5 * v, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(origin, end);                            // núcleo
    }
    p->setCompositionMode(QPainter::CompositionMode_SourceOver);
    // Bruma en el piso
    QLinearGradient haze(0, r.bottom() - r.height() * 0.3, 0, r.bottom());
    haze.setColorAt(0, QColor(0, 0, 0, 0));
    haze.setColorAt(1, hue(m_hue, 0.6, 0.6, 0.3 + 0.4 * f.bass));
    p->fillRect(QRectF(r.left(), r.bottom() - r.height() * 0.3, r.width(), r.height() * 0.3), haze);
}

void VisualRenderer::drawTitle(QPainter* p, const QRectF& area, const QString& title, const QString& dj, float beat, bool titleRight) {
    if (title.isEmpty() && dj.isEmpty()) return;
    p->save();
    const double h = area.height();
    QFont f(QStringLiteral("Jocker Sans"));
    f.setWeight(QFont::Bold);
    f.setPixelSize(int(std::max(12.0, h * 0.045)));
    p->setFont(f);
    const QRectF band(area.left(), area.bottom() - h * 0.16, area.width(), h * 0.16);
    QLinearGradient g(0, band.top(), 0, band.bottom());
    g.setColorAt(0, QColor(0, 0, 0, 0));
    g.setColorAt(1, QColor(0, 0, 0, 170));
    p->fillRect(band, g);
    p->setPen(QColor(255, 255, 255, 235));
    p->drawText(band.adjusted(h * 0.04, 0, -h * 0.04, -h * 0.05), (titleRight ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignBottom, title);
    if (!dj.isEmpty()) {
        f.setPixelSize(int(std::max(10.0, h * 0.032 * (1 + 0.08 * beat))));
        f.setLetterSpacing(QFont::PercentageSpacing, 115);
        p->setFont(f);
        p->setPen(QColor(255, 210, 90));
        p->drawText(area.adjusted(h * 0.04, h * 0.04, -h * 0.04, 0), Qt::AlignRight | Qt::AlignTop, dj.toUpper());
    }
    p->restore();
}

// ------------------------------------------------------------------ efectos de video
QImage applyVideoFx(const QImage& srcIn, int fx, float beat) {
    if (fx <= 0 || fx >= int(VideoFx::Count) || srcIn.isNull()) return srcIn;
    QImage src = srcIn.format() == QImage::Format_RGB32 ? srcIn : srcIn.convertToFormat(QImage::Format_RGB32);
    const int w = src.width(), h = src.height();
    switch (VideoFx(fx)) {
    case VideoFx::BlancoNegro: {
        for (int y = 0; y < h; ++y) {
            QRgb* row = reinterpret_cast<QRgb*>(src.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const int l = (qRed(row[x]) * 77 + qGreen(row[x]) * 150 + qBlue(row[x]) * 29) >> 8;
                row[x] = qRgb(l, l, l);
            }
        }
        return src;
    }
    case VideoFx::Invertir:
        src.invertPixels(QImage::InvertRgb);
        return src;
    case VideoFx::Estrobo: {
        // En el golpe: destello blanco; entre golpes, la imagen se oscurece un poco.
        QPainter p(&src);
        if (beat > 0.75) p.fillRect(src.rect(), QColor(255, 255, 255, int(255 * (beat - 0.75) / 0.25)));
        else p.fillRect(src.rect(), QColor(0, 0, 0, int(110 * (1 - beat))));
        return src;
    }
    case VideoFx::Espejo: {
        // La mitad izquierda se refleja en la derecha.
        QImage out = src.copy();
        const QImage left = src.copy(0, 0, w / 2, h).mirrored(true, false);
        QPainter p(&out);
        p.drawImage(w - w / 2, 0, left);
        return out;
    }
    case VideoFx::Caleidoscopio: {
        // El cuarto superior izquierdo se refleja en los cuatro.
        const int hw = (w + 1) / 2, hh = (h + 1) / 2;
        const QImage q = src.copy(0, 0, hw, hh);
        QImage out(w, h, QImage::Format_RGB32);
        QPainter p(&out);
        p.drawImage(0, 0, q);
        p.drawImage(w - hw, 0, q.mirrored(true, false));
        p.drawImage(0, h - hh, q.mirrored(false, true));
        p.drawImage(w - hw, h - hh, q.mirrored(true, true));
        return out;
    }
    case VideoFx::Pulso: {
        // Acercamiento al ritmo.
        const double s = 1.0 + 0.12 * beat;
        QImage out(w, h, QImage::Format_RGB32);
        out.fill(Qt::black);
        QPainter p(&out);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QRectF r(w / 2.0 - w * s / 2, h / 2.0 - h * s / 2, w * s, h * s);
        p.drawImage(r, src);
        return out;
    }
    default: return src;
    }
}

} // namespace jx

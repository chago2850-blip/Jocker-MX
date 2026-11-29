// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Spectrum.h"

#include <QColor>
#include <QImage>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <random>
#include <vector>

class QPainter;

namespace jx {

// Visuales generados que se mueven con la música (sólo QPainter: funcionan igual en todas las plataformas).
class VisualRenderer {
public:
    enum Style { Espectro = 0, Ondas, Particulas, Tunel, Laser, StyleCount };
    static QStringList styleNames();

    // Dibuja un cuadro. Llamar en orden: guarda el estado de las partículas y el giro.
    void render(QPainter* p, const QRectF& area, const VisualFrame& f, int style);
    // Nombre de la pista y del DJ encima de los visuales.
    static void drawTitle(QPainter* p, const QRectF& area, const QString& title, const QString& dj, float beat, bool titleRight = false);
    static QColor hue(double h, double s = 0.9, double v = 1.0, double a = 1.0);

private:
    void spectrum(QPainter* p, const QRectF& r, const VisualFrame& f);
    void rings(QPainter* p, const QRectF& r, const VisualFrame& f);
    void particles(QPainter* p, const QRectF& r, const VisualFrame& f);
    void tunnel(QPainter* p, const QRectF& r, const VisualFrame& f);
    void lasers(QPainter* p, const QRectF& r, const VisualFrame& f);

    struct Particle { double x, y, vx, vy, life, hue, size; };
    std::vector<Particle> m_parts;
    std::mt19937 m_rng{1234};
    double m_lastTime = -1, m_spin = 0, m_zoom = 0, m_hue = 0.55;
    int m_lastBeat = -1;
};

// Efectos de video (se aplican a la mezcla de video o a los visuales).
enum class VideoFx { Ninguno = 0, BlancoNegro, Invertir, Estrobo, Espejo, Caleidoscopio, Pulso, Count };
QStringList videoFxNames();
// beat: pulso 0..1 del golpe (estrobo y pulso lo usan).
QImage applyVideoFx(const QImage& src, int fx, float beat);

} // namespace jx

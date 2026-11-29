// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QRectF>

class QPainter;

namespace jx {

class DeckController;

// Dibuja una imagen ajustada (sin deformar) o recortada para llenar.
void drawFitted(QPainter* p, const QImage& img, const QRectF& area, bool fill);

// Mezcla de video de los dos decks siguiendo el crossfader (-1 = A, +1 = B). transition: 0 fundido, 1 barrido, 2 corte.
// Si sólo un deck tiene video, se muestra ese.
void paintVideoMix(QPainter* p, const QRectF& area, DeckController* a, DeckController* b, double crossfader, int transition, bool fill);

} // namespace jx

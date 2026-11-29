// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <QImage>
#include <QRectF>

class QPainter;

namespace jx {

// Cómo se ve la cámara encima del programa.
struct CameraLook {
    enum Position { BottomRight = 0, BottomLeft, TopRight, TopLeft };
    enum Shape { Rounded = 0, Circle };
    int position = BottomRight;
    int sizePercent = 28;          // ancho del recuadro, en % del ancho del programa
    int shape = Rounded;
    bool mirror = true;            // como un espejo (lo natural para quien se ve)
    bool fullscreen = false;       // la cámara ocupa todo el programa
    QColor border = QColor(0xf5, 0xb9, 0x42);
};

// Recuadro de la cámara dentro del programa (en esquina, con margen). camSize: tamaño del cuadro de la cámara.
QRectF cameraRect(const QRectF& area, const QSize& camSize, const CameraLook& look);
// Dibuja la cámara encima (o a pantalla completa si look.fullscreen).
void drawCamera(QPainter* p, const QRectF& area, const QImage& cam, const CameraLook& look);

} // namespace jx

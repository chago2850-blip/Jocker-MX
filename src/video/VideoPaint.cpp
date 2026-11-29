// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "VideoPaint.h"

#include "DeckVideo.h"
#include "app/DeckController.h"

#include <QPainter>
#include <algorithm>

namespace jx {

void drawFitted(QPainter* p, const QImage& img, const QRectF& area, bool fill) {
    if (img.isNull() || area.isEmpty()) return;
    const double sx = area.width() / img.width(), sy = area.height() / img.height();
    const double s = fill ? std::max(sx, sy) : std::min(sx, sy);
    const QRectF r(area.center().x() - img.width() * s / 2, area.center().y() - img.height() * s / 2,
                   img.width() * s, img.height() * s);
    p->save();
    p->setClipRect(area, Qt::IntersectClip);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    p->drawImage(r, img);
    p->restore();
}

void paintVideoMix(QPainter* p, const QRectF& area, DeckController* a, DeckController* b, double xf, int transition, bool fill) {
    p->fillRect(area, Qt::black);
    const bool va = a && a->hasVideo(), vb = b && b->hasVideo();
    if (!va && !vb) return;
    if (va != vb) {
        drawFitted(p, (va ? a : b)->video()->image(), area, fill);
        return;
    }
    const double w = DeckVideo::mixWeightB(xf, transition);
    const QImage& ia = a->video()->image();
    const QImage& ib = b->video()->image();
    if (transition == 1) {   // barrido de izquierda a derecha
        const double split = area.width() * w;
        p->save();
        p->setClipRect(QRectF(area.left() + split, area.top(), area.width() - split, area.height()));
        drawFitted(p, ia, area, fill);
        p->setClipRect(QRectF(area.left(), area.top(), split, area.height()));
        drawFitted(p, ib, area, fill);
        p->restore();
        return;
    }
    if (w < 1.0) drawFitted(p, ia, area, fill);
    if (w > 0.0) {
        p->setOpacity(w);
        drawFitted(p, ib, area, fill);
        p->setOpacity(1.0);
    }
}

} // namespace jx

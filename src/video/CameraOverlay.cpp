// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "CameraOverlay.h"

#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace jx {

QRectF cameraRect(const QRectF& area, const QSize& camSize, const CameraLook& look) {
    const double w = area.width() * std::clamp(look.sizePercent, 10, 70) / 100.0;
    double h = w * 9.0 / 16.0;
    if (look.shape == CameraLook::Circle) h = w;
    else if (camSize.width() > 0 && camSize.height() > 0) h = w * std::clamp(double(camSize.height()) / camSize.width(), 0.5, 1.4);
    const double m = area.height() * 0.035;
    const bool right = look.position == CameraLook::BottomRight || look.position == CameraLook::TopRight;
    const bool bottom = look.position == CameraLook::BottomRight || look.position == CameraLook::BottomLeft;
    const double x = right ? area.right() - m - w : area.left() + m;
    const double y = bottom ? area.bottom() - m - h : area.top() + m;
    return QRectF(x, y, w, h);
}

static void drawCover(QPainter* p, const QImage& img, const QRectF& r, bool mirror) {
    // Recorta para llenar r sin deformar
    const double s = std::max(r.width() / img.width(), r.height() / img.height());
    const QSizeF sz(img.width() * s, img.height() * s);
    QRectF dst(r.center().x() - sz.width() / 2, r.center().y() - sz.height() / 2, sz.width(), sz.height());
    p->save();
    if (mirror) {
        p->translate(r.center().x() * 2, 0);
        p->scale(-1, 1);
    }
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    p->drawImage(dst, img);
    p->restore();
}

void drawCamera(QPainter* p, const QRectF& area, const QImage& cam, const CameraLook& look) {
    if (cam.isNull() || area.isEmpty()) return;
    if (look.fullscreen) {
        p->save();
        p->setClipRect(area);
        p->fillRect(area, Qt::black);
        drawCover(p, cam, area, look.mirror);
        p->restore();
        return;
    }
    const QRectF r = cameraRect(area, cam.size(), look);
    QPainterPath clip;
    const double bw = std::max(2.0, area.height() * 0.006);
    if (look.shape == CameraLook::Circle) clip.addEllipse(r);
    else clip.addRoundedRect(r, r.height() * 0.08, r.height() * 0.08);
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    // Sombra suave
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0, 0, 0, 90));
    p->drawPath(clip.translated(0, bw * 1.5));
    p->setClipPath(clip);
    p->fillRect(r, Qt::black);
    drawCover(p, cam, r, look.mirror);
    p->setClipping(false);
    p->setPen(QPen(look.border, bw));
    p->setBrush(Qt::NoBrush);
    p->drawPath(clip);
    p->restore();
}

} // namespace jx

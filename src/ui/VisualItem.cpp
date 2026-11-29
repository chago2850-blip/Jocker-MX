// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "VisualItem.h"

#include "app/StreamController.h"
#include "video/CameraOverlay.h"
#include "video/VideoPaint.h"

#include <QPainter>

namespace jx {

VisualItem::VisualItem(QQuickItem* parent) : QQuickPaintedItem(parent) { setOpaquePainting(true); }

void VisualItem::setSource(VisualController* s) {
    if (s == m_src) return;
    if (m_src) disconnect(m_src, nullptr, this, nullptr);
    m_src = s;
    if (m_src) connect(m_src, &VisualController::frameUpdated, this, [this]() { update(); });
    syncViewer();
    emit changed();
    update();
}

void VisualItem::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickPaintedItem::itemChange(change, data);
    if (change == ItemVisibleHasChanged || change == ItemSceneChange) syncViewer();
}

void VisualItem::paint(QPainter* p) {
    const QRectF area = boundingRect();
    if (!m_src) { p->fillRect(area, Qt::black); return; }
    const VisualFrame& f = m_src->frame();
    const int style = m_style >= 0 ? m_style : m_src->activeStyle();
    const int fx = m_effect >= 0 ? m_effect : m_src->effect();
    const bool title = m_overlay && m_src->showTitle();
    if (fx <= 0) {
        m_renderer.render(p, area, f, style);
        if (title) VisualRenderer::drawTitle(p, area, m_src->title(), m_src->djName(), f.beat);
        return;
    }
    QImage img(area.size().toSize().expandedTo(QSize(1, 1)), QImage::Format_RGB32);
    {
        QPainter ip(&img);
        m_renderer.render(&ip, QRectF(QPointF(0, 0), img.size()), f, style);
    }
    p->drawImage(area.topLeft(), applyVideoFx(img, fx, f.beat));
    if (title) VisualRenderer::drawTitle(p, area, m_src->title(), m_src->djName(), f.beat);
}

// ------------------------------------------------------------------ cámara encima
CameraOverlayItem::CameraOverlayItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setOpaquePainting(false);
    setFillColor(Qt::transparent);
}

void CameraOverlayItem::setSource(CameraController* s) {
    if (s == m_src) return;
    if (m_src) disconnect(m_src, nullptr, this, nullptr);
    m_src = s;
    if (m_src) {
        connect(m_src, &CameraController::frameChanged, this, [this]() { if (isVisible()) update(); });
        connect(m_src, &CameraController::settingsChanged, this, [this]() { update(); });
        connect(m_src, &CameraController::stateChanged, this, [this]() { update(); });
    }
    emit changed();
    update();
}

void CameraOverlayItem::paint(QPainter* p) {
    if (!m_src || !m_src->active()) return;
    drawCamera(p, boundingRect(), m_src->frame(), m_src->look());
}

// ------------------------------------------------------------------ vista previa del video en vivo
StreamPreviewItem::StreamPreviewItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setOpaquePainting(true);
    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (!m_src || m_src->onAir()) return;
        const QSize full = m_src->frameSize();
        m_preview = m_src->composeFrame(QSize(480, 480 * full.height() / std::max(1, full.width())));
        update();
    });
}

void StreamPreviewItem::setSource(StreamController* s) {
    if (s == m_src) return;
    if (m_src) disconnect(m_src, nullptr, this, nullptr);
    m_src = s;
    if (m_src) {
        connect(m_src, &StreamController::frameReady, this, [this]() { update(); });
        connect(m_src, &StreamController::statusChanged, this, [this]() { sync(); });
    }
    sync();
    emit changed();
}

void StreamPreviewItem::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickPaintedItem::itemChange(change, data);
    if (change == ItemVisibleHasChanged || change == ItemSceneChange) sync();
}

void StreamPreviewItem::sync() {
    const bool rehearse = m_src && isVisible() && !m_src->onAir();
    if (rehearse && !m_timer.isActive()) m_timer.start();
    if (!rehearse) m_timer.stop();
    m_link.sync(m_src ? m_src->visuals() : nullptr, rehearse);
}

void StreamPreviewItem::paint(QPainter* p) {
    p->fillRect(boundingRect(), Qt::black);
    if (!m_src) return;
    const QImage& img = m_src->onAir() ? m_src->lastFrame() : m_preview;
    drawFitted(p, img, boundingRect(), false);
}

} // namespace jx

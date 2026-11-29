// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "app/CameraController.h"
#include "app/StreamController.h"
#include "app/VisualController.h"
#include "visuals/VisualRenderer.h"

#include <QPointer>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace jx {

// Registra un elemento como «espectador» del analizador mientras está visible y lo necesita.
class ViewerLink {
public:
    void sync(VisualController* src, bool want) {
        if (src != m_src && m_on) { if (m_src) m_src->removeViewer(); m_on = false; }
        m_src = src;
        want = want && src;
        if (want != m_on) { m_on = want; if (want) src->addViewer(); else src->removeViewer(); }
    }
    ~ViewerLink() { if (m_on && m_src) m_src->removeViewer(); }
private:
    QPointer<VisualController> m_src;
    bool m_on = false;
};

// Visuales que se mueven con la música.
class VisualItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(jx::VisualController* source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(int style READ style WRITE setStyle NOTIFY changed)       // -1 = el del controlador (con cambio automático)
    Q_PROPERTY(int effect READ effect WRITE setEffect NOTIFY changed)    // -1 = el del controlador
    Q_PROPERTY(bool overlay READ overlay WRITE setOverlay NOTIFY changed) // título y DJ (si el controlador lo permite)
public:
    explicit VisualItem(QQuickItem* parent = nullptr);
    VisualController* source() const { return m_src; }
    void setSource(VisualController* s);
    int style() const { return m_style; }
    void setStyle(int s) { m_style = s; emit changed(); update(); }
    int effect() const { return m_effect; }
    void setEffect(int e) { m_effect = e; emit changed(); update(); }
    bool overlay() const { return m_overlay; }
    void setOverlay(bool o) { m_overlay = o; emit changed(); update(); }
    void paint(QPainter* p) override;
signals:
    void changed();
protected:
    void itemChange(ItemChange change, const ItemChangeData& data) override;
private:
    void syncViewer() { m_link.sync(m_src, isVisible()); }
    QPointer<VisualController> m_src;
    VisualRenderer m_renderer;
    ViewerLink m_link;
    int m_style = -1, m_effect = -1;
    bool m_overlay = true;
};



// Vista previa del programa que sale en el video en vivo (lo enviado, o un ensayo a 10 cps si no se transmite).
// Cámara encima de lo que haya debajo (pantalla del público y vistas previas). Fondo transparente.
class CameraOverlayItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(jx::CameraController* source READ source WRITE setSource NOTIFY changed)
public:
    explicit CameraOverlayItem(QQuickItem* parent = nullptr);
    CameraController* source() const { return m_src; }
    void setSource(CameraController* s);
    void paint(QPainter* p) override;
signals:
    void changed();
private:
    QPointer<CameraController> m_src;
};

class StreamPreviewItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(jx::StreamController* source READ source WRITE setSource NOTIFY changed)
public:
    explicit StreamPreviewItem(QQuickItem* parent = nullptr);
    StreamController* source() const { return m_src; }
    void setSource(StreamController* s);
    void paint(QPainter* p) override;
signals:
    void changed();
protected:
    void itemChange(ItemChange change, const ItemChangeData& data) override;
private:
    void sync();
    QPointer<StreamController> m_src;
    QTimer m_timer;
    QImage m_preview;
    ViewerLink m_link;
};

} // namespace jx

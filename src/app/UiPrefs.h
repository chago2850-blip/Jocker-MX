// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QSettings>
#include <QtQml/qqmlregistration.h>

namespace jx {

// Preferencias de la interfaz: táctil (botones grandes, pestañas abajo, control remoto de TV) o escritorio.
class UiPrefs : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool touch READ touch WRITE setTouch NOTIFY touchChanged)
    Q_PROPERTY(bool android READ android CONSTANT)
    // Zoom de la interfaz de escritorio, encima del ajuste automático a la ventana (Ctrl + / Ctrl - / Ctrl 0)
    Q_PROPERTY(double zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
public:
    explicit UiPrefs(QObject* parent = nullptr) : QObject(parent) {
        m_touch = QSettings().value("ui/touch", android()).toBool();
        m_zoom = clampZoom(QSettings().value("ui/zoom", 1.0).toDouble());
    }
    static constexpr double kMinZoom = 0.5;
    static constexpr double kMaxZoom = 2.0;
    static double clampZoom(double z) { return z != z ? 1.0 : (z < kMinZoom ? kMinZoom : (z > kMaxZoom ? kMaxZoom : z)); }
    static constexpr bool isAndroid() {
#ifdef Q_OS_ANDROID
        return true;
#else
        return false;
#endif
    }
    bool android() const { return isAndroid(); }
    bool touch() const { return m_touch; }
    void setTouch(bool t) {
        if (t == m_touch) return;
        m_touch = t;
        QSettings().setValue("ui/touch", t);
        emit touchChanged();
    }
    void forceTouch(bool t) { m_touch = t; emit touchChanged(); }   // desde la línea de comandos, sin guardar
    double zoom() const { return m_zoom; }
    void setZoom(double z) {
        z = clampZoom(z);
        if (qFuzzyCompare(z, m_zoom)) return;
        m_zoom = z;
        QSettings().setValue("ui/zoom", z);
        emit zoomChanged();
    }
    Q_INVOKABLE void zoomIn() { setZoom(m_zoom * 1.1); }
    Q_INVOKABLE void zoomOut() { setZoom(m_zoom / 1.1); }
    Q_INVOKABLE void zoomReset() { setZoom(1.0); }
signals:
    void touchChanged();
    void zoomChanged();
private:
    bool m_touch = false;
    double m_zoom = 1.0;
};

} // namespace jx

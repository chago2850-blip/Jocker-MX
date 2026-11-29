// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "video/CameraOverlay.h"

#include <QImage>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace jx {

// Cámara web encima del programa (video en vivo y, si se quiere, la pantalla del público).
// La cámara sólo se enciende cuando el DJ lo pide; nunca sola al abrir la app.
// JX_FAKE_CAMERA=1 (pruebas) ofrece una «cámara de prueba» con una imagen animada.
class CameraController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool supported READ supported CONSTANT)                 // compilado con Qt Multimedia
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int device READ device WRITE setDevice NOTIFY settingsChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)            // llegan cuadros
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString formatText READ formatText NOTIFY stateChanged)
    Q_PROPERTY(int position READ position WRITE setPosition NOTIFY settingsChanged)   // CameraLook::Position
    Q_PROPERTY(int sizePercent READ sizePercent WRITE setSizePercent NOTIFY settingsChanged)
    Q_PROPERTY(int shape READ shape WRITE setShape NOTIFY settingsChanged)
    Q_PROPERTY(bool mirror READ mirror WRITE setMirror NOTIFY settingsChanged)
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY settingsChanged)
    Q_PROPERTY(bool onStream READ onStream WRITE setOnStream NOTIFY settingsChanged)
    Q_PROPERTY(bool onAudience READ onAudience WRITE setOnAudience NOTIFY settingsChanged)
public:
    explicit CameraController(QObject* parent = nullptr);
    ~CameraController() override;

    static bool supported();
    QStringList devices() const { return m_devices; }
    int device() const { return m_device; }
    void setDevice(int d);
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    bool active() const { return m_enabled && !m_frame.isNull(); }
    QString errorText() const { return m_error; }
    QString formatText() const { return m_format; }

    int position() const { return m_look.position; }
    void setPosition(int p);
    int sizePercent() const { return m_look.sizePercent; }
    void setSizePercent(int s);
    int shape() const { return m_look.shape; }
    void setShape(int s);
    bool mirror() const { return m_look.mirror; }
    void setMirror(bool m);
    bool fullscreen() const { return m_look.fullscreen; }
    void setFullscreen(bool f);
    bool onStream() const { return m_onStream; }
    void setOnStream(bool on);
    bool onAudience() const { return m_onAudience; }
    void setOnAudience(bool on);

    const CameraLook& look() const { return m_look; }
    const QImage& frame();                       // último cuadro (vacío si no hay)
    void setTestFrame(const QImage& img);        // pruebas: un cuadro como si viniera de la cámara

    Q_INVOKABLE void refreshDevices();

signals:
    void devicesChanged();
    void settingsChanged();
    void stateChanged();
    void frameChanged();

private:
    void save();
    void startCamera();
    void stopCamera();
    void fakeTick();

    struct Impl;
    std::unique_ptr<Impl> d;
    QStringList m_devices;
    int m_device = 0;
    bool m_enabled = false, m_onStream = true, m_onAudience = false, m_dirty = false, m_fake = false;
    QString m_error, m_format;
    CameraLook m_look;
    QImage m_frame;
    QTimer m_fakeTimer;
    int m_fakeN = 0;
};

} // namespace jx

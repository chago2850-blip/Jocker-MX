// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "CameraController.h"

#include "video/DeckVideo.h"

#include <QCoreApplication>
#include <QPainter>
#include <QSettings>
#include <algorithm>
#include <cmath>

#ifdef JX_HAVE_VIDEO
#include <QCamera>
#include <QCameraDevice>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QVideoFrame>
#include <QVideoSink>
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QGuiApplication>
#include <QPermissions>
#endif
#endif

namespace jx {

struct CameraController::Impl {
#ifdef JX_HAVE_VIDEO
    std::unique_ptr<QMediaDevices> mediaDevices;
    QList<QCameraDevice> inputs;
    std::unique_ptr<QCamera> camera;
    std::unique_ptr<QMediaCaptureSession> session;
    std::unique_ptr<QVideoSink> sink;
    QVideoFrame frame;
#endif
};

CameraController::CameraController(QObject* parent) : QObject(parent), d(std::make_unique<Impl>()) {
    QSettings s;
    m_look.position = std::clamp(s.value("camera/position", 0).toInt(), 0, 3);
    m_look.sizePercent = std::clamp(s.value("camera/size", 28).toInt(), 10, 70);
    m_look.shape = std::clamp(s.value("camera/shape", 0).toInt(), 0, 1);
    m_look.mirror = s.value("camera/mirror", true).toBool();
    m_look.fullscreen = s.value("camera/fullscreen", false).toBool();
    m_onStream = s.value("camera/onStream", true).toBool();
    m_onAudience = s.value("camera/onAudience", false).toBool();
    m_device = std::max(0, s.value("camera/device", 0).toInt());
    m_fake = qEnvironmentVariableIsSet("JX_FAKE_CAMERA");
    m_fakeTimer.setInterval(33);
    connect(&m_fakeTimer, &QTimer::timeout, this, &CameraController::fakeTick);
}

CameraController::~CameraController() { stopCamera(); }

bool CameraController::supported() {
#ifdef JX_HAVE_VIDEO
    return true;
#else
    return qEnvironmentVariableIsSet("JX_FAKE_CAMERA");
#endif
}

void CameraController::save() {
    QSettings s;
    s.setValue("camera/position", m_look.position);
    s.setValue("camera/size", m_look.sizePercent);
    s.setValue("camera/shape", m_look.shape);
    s.setValue("camera/mirror", m_look.mirror);
    s.setValue("camera/fullscreen", m_look.fullscreen);
    s.setValue("camera/onStream", m_onStream);
    s.setValue("camera/onAudience", m_onAudience);
    s.setValue("camera/device", m_device);
    emit settingsChanged();
}

void CameraController::setPosition(int p) { p = std::clamp(p, 0, 3); if (p != m_look.position) { m_look.position = p; save(); } }
void CameraController::setSizePercent(int sz) { sz = std::clamp(sz, 10, 70); if (sz != m_look.sizePercent) { m_look.sizePercent = sz; save(); } }
void CameraController::setShape(int sh) { sh = std::clamp(sh, 0, 1); if (sh != m_look.shape) { m_look.shape = sh; save(); } }
void CameraController::setMirror(bool m) { if (m != m_look.mirror) { m_look.mirror = m; save(); } }
void CameraController::setFullscreen(bool f) { if (f != m_look.fullscreen) { m_look.fullscreen = f; save(); } }
void CameraController::setOnStream(bool on) { if (on != m_onStream) { m_onStream = on; save(); } }
void CameraController::setOnAudience(bool on) { if (on != m_onAudience) { m_onAudience = on; save(); } }

void CameraController::setDevice(int dv) {
    dv = std::max(0, dv);
    if (dv == m_device) return;
    m_device = dv;
    save();
    if (m_enabled) { stopCamera(); startCamera(); }
}

void CameraController::refreshDevices() {
    QStringList names;
    if (m_fake) names << QCoreApplication::translate("jx", "Cámara de prueba");
#ifdef JX_HAVE_VIDEO
    if (!m_fake) {
        // Primero se piden las cámaras (eso arranca Qt Multimedia) y después se escucha el cambio, en diferido: con
        // GStreamer (Linux, Qt 6.4) el aviso llega mientras Qt Multimedia arranca, y atenderlo ahí mismo dejaba la
        // app colgada sin abrir ventana (vuelve a pedir el mismo candado).
        d->inputs = QMediaDevices::videoInputs();
        if (!d->mediaDevices) {
            d->mediaDevices = std::make_unique<QMediaDevices>();
            connect(d->mediaDevices.get(), &QMediaDevices::videoInputsChanged, this, &CameraController::refreshDevices,
                    Qt::QueuedConnection);
        }
        for (const QCameraDevice& c : d->inputs) names << c.description();
    }
#endif
    if (names != m_devices) { m_devices = names; emit devicesChanged(); }
}

void CameraController::setEnabled(bool on) {
    if (on == m_enabled) return;
    m_enabled = on;
    if (on) startCamera(); else stopCamera();
    emit stateChanged();
}

void CameraController::startCamera() {
    m_error.clear();
    m_format.clear();
    m_frame = QImage();
    refreshDevices();
    if (m_fake) { m_format = QStringLiteral("1280×720 · prueba"); m_fakeTimer.start(); emit stateChanged(); return; }
#ifdef JX_HAVE_VIDEO
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // macOS y Android piden permiso para usar la cámara
    if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        QCameraPermission perm;
        switch (app->checkPermission(perm)) {
        case Qt::PermissionStatus::Undetermined:
            app->requestPermission(perm, this, [this](const QPermission& p) {
                if (p.status() == Qt::PermissionStatus::Granted && m_enabled) startCamera();
                else if (m_enabled) { m_error = QCoreApplication::translate("jx", "Sin permiso para usar la cámara"); emit stateChanged(); }
            });
            return;
        case Qt::PermissionStatus::Denied:
            m_error = QCoreApplication::translate("jx", "Sin permiso para usar la cámara (actívalo en los ajustes del sistema)");
            emit stateChanged();
            return;
        default: break;
        }
    }
#endif
    if (d->inputs.isEmpty()) { m_error = QCoreApplication::translate("jx", "No se encontró ninguna cámara"); emit stateChanged(); return; }
    const QCameraDevice dev = d->inputs.value(std::min(m_device, int(d->inputs.size()) - 1));
    d->camera = std::make_unique<QCamera>(dev);
    // Formato: hasta 1280×720 y al menos 24 cps (lo que sobra sólo gasta procesador)
    QCameraFormat best;
    int bestScore = -1;
    for (const QCameraFormat& f : dev.videoFormats()) {
        const QSize r = f.resolution();
        if (r.width() > 1280 || r.height() > 720) continue;
        int score = r.width() * r.height() / 1000 + (f.maxFrameRate() >= 24 ? 10000 : 0) + (f.pixelFormat() != QVideoFrameFormat::Format_Jpeg ? 50 : 0);
        if (score > bestScore) { bestScore = score; best = f; }
    }
    if (!best.isNull()) d->camera->setCameraFormat(best);
    d->session = std::make_unique<QMediaCaptureSession>();
    d->sink = std::make_unique<QVideoSink>();
    d->session->setCamera(d->camera.get());
    d->session->setVideoSink(d->sink.get());
    connect(d->sink.get(), &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame& f) {
        if (!f.isValid()) return;
        const bool first = m_frame.isNull() && !m_dirty;
        d->frame = f;
        m_dirty = true;
        if (first) emit stateChanged();
        emit frameChanged();
    });
    connect(d->camera.get(), &QCamera::errorOccurred, this, [this](QCamera::Error, const QString& msg) {
        m_error = msg.isEmpty() ? QCoreApplication::translate("jx", "Error de la cámara") : msg;
        emit stateChanged();
    });
    d->camera->start();
    if (!best.isNull())
        m_format = QStringLiteral("%1×%2 · %3 cps").arg(best.resolution().width()).arg(best.resolution().height()).arg(qRound(best.maxFrameRate()));
    m_format = dev.description() + (m_format.isEmpty() ? QString() : QStringLiteral(" · ") + m_format);
#else
    m_error = QCoreApplication::translate("jx", "Esta versión se compiló sin Qt Multimedia");
#endif
    emit stateChanged();
}

void CameraController::stopCamera() {
    m_fakeTimer.stop();
#ifdef JX_HAVE_VIDEO
    if (d->camera) d->camera->stop();
    if (d->sink) disconnect(d->sink.get(), nullptr, this, nullptr);
    d->session.reset();
    d->sink.reset();
    d->camera.reset();
    d->frame = QVideoFrame();
#endif
    m_frame = QImage();
    m_dirty = false;
}

const QImage& CameraController::frame() {
#ifdef JX_HAVE_VIDEO
    if (m_dirty && d->frame.isValid()) {
        QImage img = DeckVideo::frameToImage(d->frame);
        if (!img.isNull()) m_frame = img;
        m_dirty = false;
    }
#endif
    return m_frame;
}

void CameraController::setTestFrame(const QImage& img) {
    const bool was = active();
    m_enabled = true;
    m_frame = img.convertToFormat(QImage::Format_RGB32);
    m_dirty = false;
    if (was != active()) emit stateChanged();
    emit frameChanged();
}

void CameraController::fakeTick() {
    // Imagen de prueba: una «persona» (círculos) que se mueve sobre un fondo con degradado y la hora
    QImage img(1280, 720, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient g(0, 0, 1280, 720);
    g.setColorAt(0, QColor(40, 70, 110));
    g.setColorAt(1, QColor(15, 20, 35));
    p.fillRect(img.rect(), g);
    const double t = ++m_fakeN / 30.0;
    const double x = 640 + 120 * std::sin(t * 0.8);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(230, 180, 140));
    p.drawEllipse(QPointF(x, 300), 110, 130);                 // cabeza
    p.setBrush(QColor(200, 40, 90));
    p.drawRoundedRect(QRectF(x - 220, 450, 440, 320), 120, 120);   // cuerpo
    p.setBrush(QColor(20, 20, 20));
    p.drawRoundedRect(QRectF(x - 150, 230, 300, 40), 20, 20);  // audífonos
    p.setBrush(QColor(255, 210, 90));
    p.drawRect(QRectF(60, 60, 80, 80));                         // marca arriba a la izquierda (para ver el espejo)
    p.end();
    m_frame = img;
    m_dirty = false;
    if (m_fakeN == 1) emit stateChanged();
    emit frameChanged();
}

} // namespace jx

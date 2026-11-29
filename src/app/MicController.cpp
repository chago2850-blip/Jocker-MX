// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MicController.h"

#include "engine/AudioEngine.h"
#include "engine/MicChannel.h"
#include "engine/MicInput.h"

#include <QCoreApplication>
#include <QSettings>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
#include <QGuiApplication>
#include <QPermissions>
#endif

namespace jx {

MicController::MicController(AudioEngine* engine, QObject* parent)
    : QObject(parent), m_engine(engine), m_input(std::make_unique<MicInput>()) {
    QSettings s;
    MicChannel& c = ch();
    m_device = s.value("mic/device", -1).toInt();
    c.gainDb = float(std::clamp(s.value("mic/gainDb", 0.0).toDouble(), -12.0, 24.0));
    c.volume = float(std::clamp(s.value("mic/volume", 1.0).toDouble(), 0.0, 1.5));
    c.lowCut = s.value("mic/lowCut", true).toBool();
    c.gateDb = s.value("mic/gate", true).toBool() ? -50.f : -80.f;
    c.compressor = s.value("mic/compressor", true).toBool();
    c.echo = s.value("mic/echo", false).toBool();
    c.talkover = std::clamp(s.value("mic/talkover", 1).toInt(), 0, 2);
    c.duckDb = float(std::clamp(s.value("mic/duckDb", -12.0).toDouble(), -30.0, -3.0));
    c.toSpeakers = s.value("mic/toSpeakers", true).toBool();
    c.toStream = s.value("mic/toStream", true).toBool();
    m_fake = qEnvironmentVariableIsSet("JX_FAKE_MIC");
    m_meter.setInterval(50);
    connect(&m_meter, &QTimer::timeout, this, &MicController::levelChanged);
}

MicController::~MicController() { closeCapture(); }

MicChannel& MicController::ch() const { return m_engine->mic(); }

void MicController::save() {
    QSettings s;
    const MicChannel& c = ch();
    s.setValue("mic/device", m_device);
    s.setValue("mic/gainDb", double(c.gainDb.load()));
    s.setValue("mic/volume", double(c.volume.load()));
    s.setValue("mic/lowCut", c.lowCut.load());
    s.setValue("mic/gate", c.gateDb.load() > -79.f);
    s.setValue("mic/compressor", c.compressor.load());
    s.setValue("mic/echo", c.echo.load());
    s.setValue("mic/talkover", c.talkover.load());
    s.setValue("mic/duckDb", double(c.duckDb.load()));
    s.setValue("mic/toSpeakers", c.toSpeakers.load());
    s.setValue("mic/toStream", c.toStream.load());
    emit settingsChanged();
}

void MicController::refreshDevices() {
    QStringList d = m_fake ? QStringList{QCoreApplication::translate("jx", "Micrófono de prueba")} : MicInput::devices();
    if (d != m_devices) { m_devices = d; emit devicesChanged(); }
}

void MicController::setDevice(int d) {
    d = std::max(-1, d);
    if (d == m_device) return;
    m_device = d;
    save();
    if (m_capturing) { closeCapture(); openCapture(); emit stateChanged(); }
}

bool MicController::on() const { return ch().on.load(); }

void MicController::setOn(bool want) {
    if (want == on()) return;
    if (want) {
        if (!m_capturing && !openCapture()) { emit stateChanged(); return; }
        ch().on = true;
        m_meter.start();
    } else {
        ch().on = false;
        // La captura sigue abierta un rato no: se cierra (el sistema deja de mostrar el micrófono en uso)
        QTimer::singleShot(300, this, [this]() { if (!on()) { closeCapture(); m_meter.stop(); emit levelChanged(); emit stateChanged(); } });
    }
    emit stateChanged();
}

bool MicController::openCapture() {
    m_error.clear();
    refreshDevices();
    if (m_fake) {
        // Voz de prueba: vocal con armónicos y vibrato, 2,5 s hablando y 2 s callado
        ch().resetInput();
        m_fakeRun = true;
        const double sr = m_engine->sampleRate();
        m_fakeThread = std::thread([this, sr] {
            std::vector<float> buf(480);
            double ph = 0, t = 0;
            auto next = std::chrono::steady_clock::now();
            while (m_fakeRun) {
                for (float& v : buf) {
                    const bool talk = std::fmod(t, 4.5) < 2.5;
                    const double f0 = 170 + 25 * std::sin(t * 3.1) + 8 * std::sin(t * 31);
                    ph += 2 * M_PI * f0 / sr;
                    const double syl = 0.5 + 0.5 * std::sin(t * 2 * M_PI * 4.0);   // sílabas ~4 por segundo
                    double s = 0;
                    for (int h = 1; h <= 8; ++h) s += std::sin(ph * h) * (h == 3 || h == 4 ? 0.6 : 0.3) / h;
                    v = float(talk ? 0.35 * syl * s : 0.002 * std::sin(ph * 37));
                    t += 1.0 / sr;
                }
                ch().pushInput(buf.data(), int(buf.size()));
                next += std::chrono::microseconds(int64_t(480 * 1e6 / sr));
                std::this_thread::sleep_until(next);
            }
        });
        m_capturing = true;
        m_deviceName = QCoreApplication::translate("jx", "Micrófono de prueba");
        return true;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        QMicrophonePermission perm;
        switch (app->checkPermission(perm)) {
        case Qt::PermissionStatus::Undetermined:
            app->requestPermission(perm, this, [this](const QPermission& p) {
                if (p.status() == Qt::PermissionStatus::Granted) setOn(true);
                else { m_error = QCoreApplication::translate("jx", "Sin permiso para usar el micrófono"); emit stateChanged(); }
            });
            m_error = QCoreApplication::translate("jx", "Esperando permiso para el micrófono…");
            return false;
        case Qt::PermissionStatus::Denied:
            m_error = QCoreApplication::translate("jx", "Sin permiso para usar el micrófono (actívalo en los ajustes del sistema)");
            return false;
        default: break;
        }
    }
#endif
    QString err;
    if (!m_input->start(m_device, m_engine->sampleRate(), &m_engine->mic(), &err)) {
        m_error = err;
        m_capturing = false;
        return false;
    }
    m_capturing = true;
    m_deviceName = m_input->deviceName();
    return true;
}

void MicController::closeCapture() {
    if (m_fakeThread.joinable()) { m_fakeRun = false; m_fakeThread.join(); }
    m_input->stop();
    m_capturing = false;
}

double MicController::gainDb() const { return ch().gainDb.load(); }
void MicController::setGainDb(double g) { ch().gainDb = float(std::clamp(g, -12.0, 24.0)); save(); }
double MicController::volume() const { return ch().volume.load(); }
void MicController::setVolume(double v) { ch().volume = float(std::clamp(v, 0.0, 1.5)); save(); }
bool MicController::lowCut() const { return ch().lowCut.load(); }
void MicController::setLowCut(bool on) { ch().lowCut = on; save(); }
bool MicController::gate() const { return ch().gateDb.load() > -79.f; }
void MicController::setGate(bool on) { ch().gateDb = on ? -50.f : -80.f; save(); }
bool MicController::compressor() const { return ch().compressor.load(); }
void MicController::setCompressor(bool on) { ch().compressor = on; save(); }
bool MicController::echo() const { return ch().echo.load(); }
void MicController::setEcho(bool on) { ch().echo = on; save(); }
int MicController::talkover() const { return ch().talkover.load(); }
void MicController::setTalkover(int m) { ch().talkover = std::clamp(m, 0, 2); save(); }
double MicController::duckDb() const { return ch().duckDb.load(); }
void MicController::setDuckDb(double d) { ch().duckDb = float(std::clamp(d, -30.0, -3.0)); save(); }
bool MicController::toSpeakers() const { return ch().toSpeakers.load(); }
void MicController::setToSpeakers(bool on) { ch().toSpeakers = on; save(); }
bool MicController::toStream() const { return ch().toStream.load(); }
void MicController::setToStream(bool on) { ch().toStream = on; save(); }
double MicController::level() const { return ch().level.load(); }
double MicController::inputLevel() const { return ch().inputLevel.load(); }
double MicController::duck() const { return ch().duckNow.load(); }
bool MicController::talking() const { return ch().talking.load(); }

} // namespace jx

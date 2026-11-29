// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/AudioEngine.h"

#include <QImage>
#include <QMutex>
#include <QString>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace jx {

// Transmisión de video en vivo por RTMP/RTMPS (YouTube, Facebook, Twitch, Kick, Restream, OBS/nginx…).
// La interfaz entrega cuadros con submitFrame(); el motor de audio entrega la mezcla con push().
// Un hilo propio codifica H.264 + AAC, envía en FLV, descarta cuadros si la red no da abasto
// y se reconecta solo. Opcionalmente guarda una copia .flv en el equipo.
class VideoStreamer : public AudioTap {
public:
    enum State { Off = 0, Connecting, Live, Error, Retrying };
    struct Config {
        QString server;            // rtmp://a.rtmp.youtube.com/live2
        QString key;               // clave de transmisión
        int width = 1280, height = 720, fps = 30;
        int videoKbps = 3000, audioKbps = 160;
        int threads = 2;
        int retrySeconds = 5;
        QString recordPath;        // vacío = sin copia local
        bool network = true;       // false = sólo grabar (sin servidor)
    };

    VideoStreamer() = default;
    ~VideoStreamer() override;

    bool start(const Config& cfg, double engineRate, QString* error);
    void stop();
    bool running() const { return m_running.load(); }

    // Hilo de la interfaz: un cuadro listo para enviar (se escala si hace falta). ms: reloj de captura.
    void submitFrame(const QImage& frame, qint64 captureMs);
    static qint64 nowMs();               // el reloj que usa submitFrame

    void push(const float* stereo, int frames) override;   // hilo de audio

    State state() const { return State(m_state.load()); }
    QString lastError() const;
    double secondsLive() const;
    qint64 bytesSent() const { return m_bytes.load(); }
    int reconnects() const { return m_reconnects.load(); }
    qint64 framesSent() const { return m_framesSent.load(); }
    qint64 framesDropped() const { return m_dropped.load(); }
    double encodeMs() const { return m_encodeUs.load() / 1000.0; }   // media móvil por cuadro
    double outFps() const { return m_outFps.load() / 100.0; }
    QString recordPath() const;

private:
    void run();
    size_t pullAudio(std::vector<float>& out);
    void setError(const QString& e);
    void setState(State s) { m_state.store(int(s)); }

    Config m_cfg;
    double m_engineRate = 48000;
    std::thread m_thread;
    std::atomic<bool> m_running{false}, m_stop{false}, m_accept{false};
    std::atomic<int> m_state{Off}, m_reconnects{0};
    std::atomic<qint64> m_bytes{0}, m_framesSent{0}, m_dropped{0}, m_liveSinceMs{0}, m_encodeUs{0}, m_outFps{0};
    mutable QMutex m_textMutex;
    QString m_error, m_recordPath;

    // Audio: anillo SPSC escrito por el hilo de audio
    std::vector<float> m_ring;
    size_t m_capacity = 0;
    std::atomic<size_t> m_head{0}, m_tail{0};

    // Video: cola corta (si se llena, se descarta el más viejo)
    std::mutex m_frameMutex;
    std::condition_variable m_frameCv;
    struct Pending { QImage img; qint64 ms; };
    std::deque<Pending> m_frames;
};

} // namespace jx

// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "stream/VideoStreamer.h"

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace jx {

class AudioEngine;
class CameraController;
class DeckController;
class KaraokeController;
class Mixer;
class RecordingController;
class VisualController;
class VisualRenderer;

// Video en vivo para YouTube, Facebook, Twitch o cualquier servidor RTMP.
// Arma la imagen del programa (lo mismo que ve el público: karaoke, mezcla de video con su efecto,
// visuales o pantalla de espera, con canción y DJ) a la cadencia elegida y la manda junto con la mezcla.
class StreamController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QStringList serviceNames READ serviceNames CONSTANT)
    Q_PROPERTY(QStringList qualityNames READ qualityNames CONSTANT)
    Q_PROPERTY(int service READ service WRITE setService NOTIFY configChanged)     // 0 YouTube · 1 Facebook · 2 Twitch · 3 otro
    Q_PROPERTY(QString server READ server WRITE setServer NOTIFY configChanged)
    Q_PROPERTY(QString streamKey READ streamKey WRITE setStreamKey NOTIFY configChanged)
    Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY configChanged)     // 0 480p · 1 720p · 2 1080p
    Q_PROPERTY(int fps READ fps WRITE setFps NOTIFY configChanged)
    Q_PROPERTY(int videoKbps READ videoKbps WRITE setVideoKbps NOTIFY configChanged)
    Q_PROPERTY(int audioKbps READ audioKbps WRITE setAudioKbps NOTIFY configChanged)
    Q_PROPERTY(bool saveCopy READ saveCopy WRITE setSaveCopy NOTIFY configChanged)
    Q_PROPERTY(QString keyHelp READ keyHelp NOTIFY configChanged)
    Q_PROPERTY(int transition READ transition WRITE setTransition NOTIFY configChanged)   // de la pantalla del público
    Q_PROPERTY(bool fill READ fill WRITE setFill NOTIFY configChanged)

    Q_PROPERTY(bool onAir READ onAir NOTIFY statusChanged)
    Q_PROPERTY(bool recordingOnly READ recordingOnly NOTIFY statusChanged)   // grabando video sin transmitir
    Q_PROPERTY(int state READ state NOTIFY statusChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY statusChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY statusChanged)
    Q_PROPERTY(double seconds READ seconds NOTIFY statusChanged)
    Q_PROPERTY(double kbps READ kbps NOTIFY statusChanged)
    Q_PROPERTY(double outFps READ outFps NOTIFY statusChanged)
    Q_PROPERTY(int dropped READ dropped NOTIFY statusChanged)
    Q_PROPERTY(double encodeMs READ encodeMs NOTIFY statusChanged)
    Q_PROPERTY(int reconnects READ reconnects NOTIFY statusChanged)
    Q_PROPERTY(QString recordPath READ recordPath NOTIFY statusChanged)
    Q_PROPERTY(QString resolutionText READ resolutionText NOTIFY configChanged)
public:
    StreamController(AudioEngine* engine, DeckController* a, DeckController* b, Mixer* mixer, KaraokeController* karaoke,
                     VisualController* visuals, RecordingController* recorder, QObject* parent = nullptr);
    ~StreamController() override;

    QStringList serviceNames() const;
    QStringList qualityNames() const;
    int service() const { return m_service; }
    void setService(int s);
    QString server() const { return m_server; }
    void setServer(const QString& s);
    QString streamKey() const { return m_key; }
    void setStreamKey(const QString& k);
    int quality() const { return m_quality; }
    void setQuality(int q);
    int fps() const { return m_fps; }
    void setFps(int f);
    int videoKbps() const { return m_videoKbps; }
    void setVideoKbps(int k);
    int audioKbps() const { return m_audioKbps; }
    void setAudioKbps(int k);
    bool saveCopy() const { return m_saveCopy; }
    void setSaveCopy(bool on);
    QString keyHelp() const;
    int transition() const { return m_transition; }
    void setTransition(int t) { if (t != m_transition) { m_transition = t; emit configChanged(); } }
    bool fill() const { return m_fill; }
    void setFill(bool f) { if (f != m_fill) { m_fill = f; emit configChanged(); } }
    QSize frameSize() const;
    QString resolutionText() const;

    bool onAir() const { return m_streamer.running(); }
    bool recordingOnly() const { return onAir() && m_recordOnly; }
    int state() const { return int(m_streamer.state()); }
    QString stateText() const;
    QString errorText() const { return m_error.isEmpty() ? m_streamer.lastError() : m_error; }
    double seconds() const { return m_streamer.secondsLive(); }
    double kbps() const { return m_kbps; }
    double outFps() const { return m_streamer.outFps(); }
    int dropped() const { return int(m_streamer.framesDropped()); }
    double encodeMs() const { return m_streamer.encodeMs(); }
    int reconnects() const { return m_streamer.reconnects(); }
    QString recordPath() const { return m_streamer.recordPath(); }

    Q_INVOKABLE bool start();
    // Sin servidor: sólo guarda el programa (video + audio) en un archivo .flv.
    Q_INVOKABLE bool startRecordingOnly(const QString& path = {});
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle() { onAir() ? stop() : (void)start(); }
    Q_INVOKABLE void toggleRecording() { onAir() ? stop() : (void)startRecordingOnly(); }   // MP4 en la carpeta de grabaciones

    // La imagen del programa en este momento (también para pruebas y la vista previa).
    QImage composeFrame(const QSize& size);
    const QImage& lastFrame() const { return m_last; }
    VideoStreamer& streamer() { return m_streamer; }
    VisualController* visuals() const { return m_visuals; }
    void setCamera(CameraController* c);

    static QString defaultServer(int service);

signals:
    void configChanged();
    void statusChanged();
    void frameReady();

private:
    bool begin(bool network, const QString& path);
    void save();
    void tick();
    void stats();
    DeckController* karaokeDeck() const;
    void drawKaraoke(QPainter* p, const QRectF& r, DeckController* d);
    void drawIdle(QPainter* p, const QRectF& r);

    AudioEngine* m_engine;
    QPointer<DeckController> m_a, m_b;
    QPointer<Mixer> m_mixer;
    QPointer<KaraokeController> m_karaoke;
    QPointer<VisualController> m_visuals;
    QPointer<RecordingController> m_recorder;
    bool m_recordOnly = false;
    QPointer<CameraController> m_camera;
    VideoStreamer m_streamer;
    std::unique_ptr<VisualRenderer> m_renderer;
    QTimer m_frameTimer, m_statsTimer;
    QImage m_last, m_logo;
    bool m_viewing = false;
    qint64 m_lastBytes = 0, m_lastStatsMs = 0;
    double m_kbps = 0;
    QString m_error;

    int m_service = 0, m_quality = 1, m_fps = 30, m_videoKbps = 3000, m_audioKbps = 160, m_transition = 0;
    bool m_saveCopy = false, m_fill = true;
    QString m_server, m_key;
};

} // namespace jx

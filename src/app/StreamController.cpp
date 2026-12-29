// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "StreamController.h"

#include <QCoreApplication>

#include "CameraController.h"
#include "DeckController.h"
#include "KaraokeController.h"
#include "Mixer.h"
#include "RecordingController.h"
#include "VisualController.h"
#include "engine/AudioEngine.h"
#include "video/CameraOverlay.h"
#include "video/VideoPaint.h"
#include "visuals/VisualRenderer.h"

#include <QDateTime>
#include <QDir>
#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QSettings>
#include <QThread>
#include <algorithm>

namespace jx {

static constexpr int kTapSlot = 3;

StreamController::StreamController(AudioEngine* engine, DeckController* a, DeckController* b, Mixer* mixer, KaraokeController* karaoke,
                                   VisualController* visuals, RecordingController* recorder, QObject* parent)
    : QObject(parent), m_engine(engine), m_a(a), m_b(b), m_mixer(mixer), m_karaoke(karaoke), m_visuals(visuals), m_recorder(recorder),
      m_renderer(std::make_unique<VisualRenderer>()) {
    QSettings s;
    m_service = std::clamp(s.value("stream/service", 0).toInt(), 0, 3);
    m_server = s.value("stream/server", defaultServer(m_service)).toString();
    m_key = s.value("stream/key").toString();
    m_quality = std::clamp(s.value("stream/quality",
#ifdef Q_OS_ANDROID
                                    0
#else
                                    1
#endif
                                    ).toInt(), 0, 2);
    m_fps = s.value("stream/fps", 30).toInt();
    if (m_fps != 24 && m_fps != 30 && m_fps != 60) m_fps = 30;
    m_videoKbps = std::clamp(s.value("stream/videoKbps", m_quality == 0 ? 1500 : m_quality == 1 ? 3000 : 4500).toInt(), 300, 12000);
    m_audioKbps = std::clamp(s.value("stream/audioKbps", 160).toInt(), 64, 320);
    m_saveCopy = s.value("stream/saveCopy", false).toBool();
    m_logo.load(QStringLiteral(":/JockerMX/resources/logo-3d-256.png"));
    m_frameTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_frameTimer, &QTimer::timeout, this, &StreamController::tick);
    m_statsTimer.setInterval(1000);
    connect(&m_statsTimer, &QTimer::timeout, this, &StreamController::stats);
}

StreamController::~StreamController() {
    if (m_engine) m_engine->setTap(kTapSlot, nullptr);
    m_streamer.stop();
    if (m_viewing && m_visuals) m_visuals->removeViewer();
}

QStringList StreamController::serviceNames() const {
    return {QStringLiteral("YouTube"), QStringLiteral("Facebook"), QStringLiteral("Twitch"), QCoreApplication::translate("jx", "Otro (RTMP o SRT)")};
}
QStringList StreamController::qualityNames() const { return {QStringLiteral("480p"), QStringLiteral("720p"), QStringLiteral("1080p")}; }

QString StreamController::defaultServer(int service) {
    switch (service) {
    case 0: return QStringLiteral("rtmp://a.rtmp.youtube.com/live2");
    case 1: return QStringLiteral("rtmps://live-api-s.facebook.com:443/rtmp/");
    case 2: return QStringLiteral("rtmp://live.twitch.tv/app");
    default: return QStringLiteral("rtmp://");
    }
}

QString StreamController::keyHelp() const {
    switch (m_service) {
    case 0: return QCoreApplication::translate("jx", "YouTube Studio → Crear → Transmitir en vivo → «Clave de transmisión».");
    case 1: return QCoreApplication::translate("jx", "Facebook → Video en vivo → «Usar clave de transmisión» (rtmps).");
    case 2: return QCoreApplication::translate("jx", "Twitch → Panel del creador → Configuración → Transmisión → «Clave de transmisión principal».");
    default: return QCoreApplication::translate("jx", "Dirección RTMP de tu servidor (Kick, Restream, nginx, OBS…) y su clave. "
                                                      "También SRT, de baja latencia: srt://equipo:9000 (la clave va como streamid; sin cifrado).");
    }
}

void StreamController::save() {
    QSettings s;
    s.setValue("stream/service", m_service);
    s.setValue("stream/server", m_server);
    s.setValue("stream/key", m_key);
    s.setValue("stream/quality", m_quality);
    s.setValue("stream/fps", m_fps);
    s.setValue("stream/videoKbps", m_videoKbps);
    s.setValue("stream/audioKbps", m_audioKbps);
    s.setValue("stream/saveCopy", m_saveCopy);
    emit configChanged();
}

void StreamController::setService(int sv) {
    sv = std::clamp(sv, 0, 3);
    if (sv == m_service) return;
    m_service = sv;
    if (sv != 3) m_server = defaultServer(sv);
    save();
}
void StreamController::setServer(const QString& s) { if (s.trimmed() != m_server) { m_server = s.trimmed(); save(); } }
void StreamController::setStreamKey(const QString& k) { if (k.trimmed() != m_key) { m_key = k.trimmed(); save(); } }
void StreamController::setQuality(int q) {
    q = std::clamp(q, 0, 2);
    if (q == m_quality) return;
    m_quality = q;
    m_videoKbps = int((q == 0 ? 1500 : q == 1 ? 3000 : 4500) * (m_fps == 60 ? 1.5 : 1.0));   // lo que recomiendan las plataformas
    save();
}
void StreamController::setFps(int f) {
    if (f != 24 && f != 30 && f != 60) f = 30;
    if (f == m_fps) return;
    m_fps = f;
    m_videoKbps = int((m_quality == 0 ? 1500 : m_quality == 1 ? 3000 : 4500) * (f == 60 ? 1.5 : 1.0));
    save();
}
void StreamController::setVideoKbps(int k) { k = std::clamp(k, 300, 12000); if (k != m_videoKbps) { m_videoKbps = k; save(); } }
void StreamController::setAudioKbps(int k) { k = std::clamp(k, 64, 320); if (k != m_audioKbps) { m_audioKbps = k; save(); } }
void StreamController::setSaveCopy(bool on) { if (on != m_saveCopy) { m_saveCopy = on; save(); } }

QSize StreamController::frameSize() const {
    switch (m_quality) {
    case 0: return {854, 480};
    case 2: return {1920, 1080};
    default: return {1280, 720};
    }
}
QString StreamController::resolutionText() const {
    const QSize s = frameSize();
    return QStringLiteral("%1×%2 · %3 cps · %4 kbps").arg(s.width()).arg(s.height()).arg(m_fps).arg(m_videoKbps + m_audioKbps);
}

QString StreamController::stateText() const {
    if (!m_error.isEmpty()) return QStringLiteral("Error");
    switch (m_streamer.state()) {
    case VideoStreamer::Connecting: return QCoreApplication::translate("jx", "Conectando…");
    case VideoStreamer::Live: return m_recordOnly ? QCoreApplication::translate("jx", "GRABANDO") : QCoreApplication::translate("jx", "EN VIVO");
    case VideoStreamer::Retrying: return QCoreApplication::translate("jx", "Reconectando…");
    case VideoStreamer::Error: return QStringLiteral("Error");
    default: return QCoreApplication::translate("jx", "Apagado");
    }
}

void StreamController::setCamera(CameraController* c) { m_camera = c; }

bool StreamController::start() { return begin(true, {}); }

bool StreamController::startRecordingOnly(const QString& path) { return begin(false, path); }

bool StreamController::begin(bool network, const QString& pathIn) {
    stop();
    m_error.clear();
    VideoStreamer::Config c;
    const QSize sz = frameSize();
    c.server = m_server;
    c.key = m_key;
    c.width = sz.width();
    c.height = sz.height();
    c.fps = m_fps;
    c.videoKbps = m_videoKbps;
    c.audioKbps = m_audioKbps;
    c.threads = std::clamp(QThread::idealThreadCount() - 1, 1, 4);
    c.network = network;
    QString path = pathIn;
    if (path.isEmpty() && (m_saveCopy || !network)) {
        const QString folder = m_recorder ? m_recorder->folder() : QDir::homePath();
        QDir().mkpath(folder);
        path = folder + (network ? QStringLiteral("/Jocker-MX en vivo %1.mp4") : QStringLiteral("/Jocker-MX video %1.mp4"))
                            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH.mm.ss")));
    }
    c.recordPath = path;
    m_recordOnly = !network;
    QString err;
    if (!m_streamer.start(c, m_engine ? m_engine->sampleRate() : 48000, &err)) {
        m_error = err;
        emit statusChanged();
        return false;
    }
    if (m_engine) m_engine->setTap(kTapSlot, &m_streamer);
    if (m_visuals && !m_viewing) { m_visuals->addViewer(); m_viewing = true; }
    m_lastBytes = 0;
    m_lastStatsMs = VideoStreamer::nowMs();
    m_kbps = 0;
    m_frameTimer.setInterval(std::max(5, 1000 / m_fps));
    m_frameTimer.start();
    m_statsTimer.start();
    emit statusChanged();
    return true;
}

void StreamController::stop() {
    const bool was = m_streamer.running();
    m_frameTimer.stop();
    m_statsTimer.stop();
    if (m_engine) m_engine->setTap(kTapSlot, nullptr);
    m_streamer.stop();
    if (m_viewing && m_visuals) { m_visuals->removeViewer(); m_viewing = false; }
    m_kbps = 0;
    if (was) emit statusChanged();
}

void StreamController::tick() {
    m_last = composeFrame(frameSize());
    m_streamer.submitFrame(m_last, VideoStreamer::nowMs());
    emit frameReady();
    if (m_streamer.state() == VideoStreamer::Error) { m_frameTimer.stop(); emit statusChanged(); }
}

void StreamController::stats() {
    const qint64 now = VideoStreamer::nowMs();
    const qint64 b = m_streamer.bytesSent();
    if (now > m_lastStatsMs) m_kbps = (b - m_lastBytes) * 8.0 / (now - m_lastStatsMs);
    m_lastBytes = b;
    m_lastStatsMs = now;
    emit statusChanged();
    if (!m_streamer.running() || m_streamer.state() == VideoStreamer::Error) m_statsTimer.stop();
}

DeckController* StreamController::karaokeDeck() const {
    if (!m_karaoke || !m_a || !m_b) return nullptr;
    if (m_karaoke->karaokeDeck() == 0) return m_a;
    if (m_karaoke->karaokeDeck() == 1) return m_b;
    const bool ka = m_a->hasCdg() || m_a->hasLyrics(), kb = m_b->hasCdg() || m_b->hasLyrics();
    if (kb && m_b->playing() && !(ka && m_a->playing())) return m_b;
    if (ka) return m_a;
    if (kb) return m_b;
    return nullptr;
}

QImage StreamController::composeFrame(const QSize& size) {
    QImage img(size, QImage::Format_RGB32);
    img.fill(Qt::black);
    const QRectF area(QPointF(0, 0), size);
    DeckController* kd = karaokeDeck();
    const bool showKaraoke = kd && ((m_karaoke && m_karaoke->karaokeDeck() >= 0) || kd->playing());
    const int mode = m_visuals ? m_visuals->mode() : 2;
    const bool anyVideo = (m_a && m_a->hasVideo()) || (m_b && m_b->hasVideo());
    const bool anyPlaying = (m_a && m_a->playing()) || (m_b && m_b->playing());
    const bool videoOut = !showKaraoke && anyVideo && mode != 1;
    const bool visualsOut = !showKaraoke && !videoOut && mode != 2 && (mode == 1 || anyPlaying);
    const QImage cam = (m_camera && m_camera->onStream() && m_camera->active()) ? m_camera->frame() : QImage();
    const bool camFull = !cam.isNull() && m_camera->fullscreen() && !showKaraoke;
    if (!camFull) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        if (showKaraoke) drawKaraoke(&p, area, kd);
        else if (videoOut) paintVideoMix(&p, area, m_a, m_b, m_mixer ? m_mixer->crossfader() : 0, m_transition, m_fill);
        else if (visualsOut) m_renderer->render(&p, area, m_visuals->frame(), m_visuals->activeStyle());
        else drawIdle(&p, area);
    }
    if (m_visuals && !camFull && !showKaraoke && (videoOut || visualsOut) && m_visuals->effect() > 0)
        img = applyVideoFx(img, m_visuals->effect(), float(m_visuals->beat()));
    if (!cam.isNull()) {                                   // cámara encima (o a pantalla completa)
        QPainter p(&img);
        CameraLook look = m_camera->look();
        look.fullscreen = camFull;
        drawCamera(&p, area, cam, look);
    }
    if (m_visuals && !showKaraoke && m_visuals->showTitle()) {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        const bool camLeft = !cam.isNull() && !camFull && m_camera->position() == CameraLook::BottomLeft;
        VisualRenderer::drawTitle(&p, area, m_visuals->title(), m_visuals->djName(), float(m_visuals->beat()), camLeft);
    }
    return img;
}

void StreamController::drawKaraoke(QPainter* p, const QRectF& r, DeckController* d) {
    if (d->hasCdg()) {
        const QImage& f = d->cdgFrame();
        p->fillRect(r, QColor(d->cdgBorderColor()));
        if (!f.isNull()) {
            const double s = std::min(r.width() / f.width(), r.height() / f.height());
            p->setRenderHint(QPainter::SmoothPixmapTransform, true);
            p->drawImage(QRectF(r.center().x() - f.width() * s / 2, r.center().y() - f.height() * s / 2, f.width() * s, f.height() * s), f);
        }
        return;
    }
    // Letra .lrc: anterior, actual con barrido dorado y dos siguientes
    p->fillRect(r, Qt::black);
    const QStringList lines = d->lyricsLines();
    const int cur = d->lyricLine();
    const double h = r.height();
    QFont f(QStringLiteral("Jocker Sans"));
    auto line = [&](const QString& t, double y, double px, QColor c, bool bold) {
        f.setPixelSize(int(px));
        f.setWeight(bold ? QFont::Bold : QFont::Medium);
        p->setFont(f);
        p->setPen(c);
        p->drawText(QRectF(r.left() + h * 0.05, y, r.width() - h * 0.1, px * 1.5), Qt::AlignCenter, t);
    };
    const double mid = r.center().y() - h * 0.06;
    if (cur > 0) line(lines.value(cur - 1), mid - h * 0.16, h * 0.05, QColor(0x5c, 0x5a, 0x78), false);
    const QString now = cur >= 0 ? lines.value(cur) : (lines.isEmpty() ? QString() : QStringLiteral("♪  ") + lines.first());
    f.setPixelSize(int(h * 0.085));
    f.setWeight(QFont::Bold);
    p->setFont(f);
    const QRectF box(r.left() + h * 0.05, mid, r.width() - h * 0.1, h * 0.13);
    p->setPen(Qt::white);
    p->drawText(box, Qt::AlignCenter, now);
    if (cur >= 0) {
        const double tw = std::min(box.width(), double(p->fontMetrics().horizontalAdvance(now)));
        const double x0 = box.center().x() - tw / 2;
        p->save();
        p->setClipRect(QRectF(x0, box.top(), tw * d->lyricProgress(), box.height()));
        p->setPen(QColor(0xf5, 0xb9, 0x42));
        p->drawText(box, Qt::AlignCenter, now);
        p->restore();
    }
    line(lines.value(cur + 1), mid + h * 0.16, h * 0.065, QColor(0xc9, 0xc7, 0xe8), false);
    line(lines.value(cur + 2), mid + h * 0.27, h * 0.05, QColor(0x6f, 0x6c, 0x90), false);
}

void StreamController::drawIdle(QPainter* p, const QRectF& r) {
    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0, QColor(0x16, 0x10, 0x22));
    g.setColorAt(1, QColor(0x0a, 0x07, 0x12));
    p->fillRect(r, g);
    const double h = r.height();
    if (!m_logo.isNull()) {
        const double s = h * 0.36;
        p->setRenderHint(QPainter::SmoothPixmapTransform, true);
        p->drawImage(QRectF(r.center().x() - s / 2, r.center().y() - s * 0.75, s, s), m_logo);
    }
    QFont f(QStringLiteral("Jocker Sans"));
    f.setWeight(QFont::Bold);
    f.setPixelSize(int(h * 0.07));
    p->setFont(f);
    p->setPen(QColor(0xf5, 0xb9, 0x42));
    const QString dj = m_visuals ? m_visuals->djName() : QString();
    p->drawText(QRectF(r.left(), r.center().y() + h * 0.28 - h * 0.05, r.width(), h * 0.1), Qt::AlignCenter,
                dj.isEmpty() ? QStringLiteral("JOCKER-MX") : dj.toUpper());
    f.setWeight(QFont::Medium);
    f.setPixelSize(int(h * 0.035));
    p->setFont(f);
    p->setPen(QColor(0xb0, 0xa7, 0xc8));
    p->drawText(QRectF(r.left(), r.center().y() + h * 0.36, r.width(), h * 0.06), Qt::AlignCenter, QCoreApplication::translate("jx", "La música empieza en un momento…"));
}

} // namespace jx

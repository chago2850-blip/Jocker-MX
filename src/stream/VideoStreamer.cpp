// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "VideoStreamer.h"

#include <QCoreApplication>

#include "Flv.h"
#include "Mp4.h"
#include "MediaEncoders.h"
#include "Rtmp.h"
#include "MpegTs.h"
#include "SrtSender.h"
#include "miniaudio.h"

#include <QElapsedTimer>
#include <QTcpSocket>
#ifndef QT_NO_SSL
#include <QSslSocket>
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace jx {

static QElapsedTimer& clock0() {
    static QElapsedTimer t = [] { QElapsedTimer e; e.start(); return e; }();
    return t;
}
qint64 VideoStreamer::nowMs() { return clock0().elapsed(); }

VideoStreamer::~VideoStreamer() { stop(); }

QString VideoStreamer::lastError() const { QMutexLocker l(&m_textMutex); return m_error; }
QString VideoStreamer::recordPath() const { QMutexLocker l(&m_textMutex); return m_recordPath; }
void VideoStreamer::setError(const QString& e) { QMutexLocker l(&m_textMutex); m_error = e; }

double VideoStreamer::secondsLive() const {
    const qint64 s = m_liveSinceMs.load();
    return state() == Live && s > 0 ? (nowMs() - s) / 1000.0 : 0.0;
}

bool VideoStreamer::start(const Config& cfg, double engineRate, QString* error) {
    stop();
    m_cfg = cfg;
    m_cfg.width = std::clamp(cfg.width, 160, 1920) & ~1;
    m_cfg.height = std::clamp(cfg.height, 120, 1080) & ~1;
    m_cfg.fps = std::clamp(cfg.fps, 10, 60);
    if (m_cfg.network && SrtUrl::isSrt(m_cfg.server)) {
        QString err;
        const SrtUrl su = SrtUrl::parse(m_cfg.server, m_cfg.key, &err);
        if (su.host.isEmpty()) { if (error) *error = err; return false; }
        if (!SrtSender::available()) { if (error) *error = QCoreApplication::translate("jx", "Esta versión no tiene SRT"); return false; }
        if (!su.passphrase.isEmpty()) {
            if (error) *error = QCoreApplication::translate("jx", "Esta versión envía SRT sin cifrado: quita «passphrase» de la dirección");
            return false;
        }
    } else if (m_cfg.network) {
        QString err;
        const RtmpUrl u = RtmpUrl::parse(m_cfg.server, m_cfg.key, &err);
        if (u.host.isEmpty()) { if (error) *error = err; return false; }
        if (m_cfg.key.trimmed().isEmpty() && u.stream.isEmpty()) { if (error) *error = QCoreApplication::translate("jx", "Falta la clave de transmisión"); return false; }
#ifndef QT_NO_SSL
        if (u.tls && !QSslSocket::supportsSsl()) {
            if (error) *error = QCoreApplication::translate("jx", "Este equipo no tiene soporte TLS para rtmps://; prueba con rtmp://");
            return false;
        }
#else
        if (u.tls) { if (error) *error = QCoreApplication::translate("jx", "Esta versión no tiene soporte TLS para rtmps://"); return false; }
#endif
    } else if (m_cfg.recordPath.isEmpty()) {
        if (error) *error = QCoreApplication::translate("jx", "Nada que hacer: sin servidor ni archivo");
        return false;
    }
    m_engineRate = engineRate > 0 ? engineRate : 48000;
    m_capacity = size_t(m_engineRate * 4);
    m_ring.assign(m_capacity * 2, 0.f);
    m_head.store(0);
    m_tail.store(0);
    { std::lock_guard<std::mutex> l(m_frameMutex); m_frames.clear(); }
    setError({});
    { QMutexLocker l(&m_textMutex); m_recordPath = m_cfg.recordPath; }
    m_bytes = 0; m_framesSent = 0; m_dropped = 0; m_reconnects = 0; m_liveSinceMs = 0; m_encodeUs = 0; m_outFps = 0;
    m_stop = false;
    m_running = true;
    setState(Connecting);
    m_accept.store(true, std::memory_order_release);
    m_thread = std::thread([this] { run(); });
    return true;
}

void VideoStreamer::stop() {
    if (!m_thread.joinable()) { m_running = false; return; }
    m_accept.store(false, std::memory_order_release);
    m_stop = true;
    m_frameCv.notify_all();
    m_thread.join();
    m_running = false;
    setState(Off);
}

void VideoStreamer::push(const float* stereo, int frames) {
    if (!m_accept.load(std::memory_order_acquire) || m_capacity == 0) return;
    const size_t head = m_head.load(std::memory_order_relaxed);
    const size_t tail = m_tail.load(std::memory_order_acquire);
    const size_t n = std::min<size_t>(size_t(frames), m_capacity - (head - tail));
    for (size_t i = 0; i < n; ++i) {
        const size_t idx = ((head + i) % m_capacity) * 2;
        m_ring[idx] = stereo[2 * i];
        m_ring[idx + 1] = stereo[2 * i + 1];
    }
    m_head.store(head + n, std::memory_order_release);
}

size_t VideoStreamer::pullAudio(std::vector<float>& out) {
    const size_t head = m_head.load(std::memory_order_acquire);
    const size_t tail = m_tail.load(std::memory_order_relaxed);
    const size_t n = head - tail;
    out.resize(n * 2);
    for (size_t i = 0; i < n; ++i) {
        const size_t idx = ((tail + i) % m_capacity) * 2;
        out[2 * i] = m_ring[idx];
        out[2 * i + 1] = m_ring[idx + 1];
    }
    m_tail.store(tail + n, std::memory_order_release);
    return n;
}

void VideoStreamer::submitFrame(const QImage& frame, qint64 captureMs) {
    if (!m_accept.load(std::memory_order_acquire) || frame.isNull()) return;
    {
        std::lock_guard<std::mutex> l(m_frameMutex);
        if (m_frames.size() >= 3) { m_frames.pop_front(); m_dropped.fetch_add(1); }   // el codificador va atrasado
        m_frames.push_back({frame, captureMs});
    }
    m_frameCv.notify_one();
}

void VideoStreamer::run() {
    // ---- Codificadores
    const int aacRate = (std::abs(m_engineRate - 44100) < 1) ? 44100 : 48000;
    const bool resample = std::abs(m_engineRate - aacRate) > 0.5;
    H264Encoder video;
    AacEncoder audio;
    QString err;
    H264Encoder::Config vc;
    vc.width = m_cfg.width; vc.height = m_cfg.height; vc.fps = m_cfg.fps; vc.kbps = m_cfg.videoKbps; vc.threads = m_cfg.threads;
    if (!video.open(vc, &err) || !audio.open(aacRate, m_cfg.audioKbps, &err)) {
        setError(err);
        setState(Error);
        m_accept = false;
        return;
    }
    ma_resampler rs;
    if (resample) {
        ma_resampler_config rc = ma_resampler_config_init(ma_format_f32, 2, ma_uint32(m_engineRate), ma_uint32(aacRate), ma_resample_algorithm_linear);
        ma_resampler_init(&rc, nullptr, &rs);
    }
    const QByteArray aacHeader = flv::aacSequenceHeader(audio.audioSpecificConfig());
    const amf0::Object meta = {
        {QStringLiteral("width"), double(m_cfg.width)}, {QStringLiteral("height"), double(m_cfg.height)},
        {QStringLiteral("framerate"), double(m_cfg.fps)}, {QStringLiteral("videocodecid"), 7.0},
        {QStringLiteral("videodatarate"), double(m_cfg.videoKbps)}, {QStringLiteral("audiocodecid"), 10.0},
        {QStringLiteral("audiodatarate"), double(m_cfg.audioKbps)}, {QStringLiteral("audiosamplerate"), double(aacRate)},
        {QStringLiteral("audiosamplesize"), 16.0}, {QStringLiteral("stereo"), true},
        {QStringLiteral("encoder"), QStringLiteral("Jocker-MX")},
    };

    // ---- Copia local
    flv::FileWriter file;
    mp4::FragmentedWriter mp4file;
    qint64 fileT0 = -1;
    QByteArray fileSps;
    if (m_cfg.recordPath.endsWith(QLatin1String(".mp4"), Qt::CaseInsensitive)) {
        if (!mp4file.open(m_cfg.recordPath, m_cfg.width, m_cfg.height, m_cfg.fps, aacRate, audio.audioSpecificConfig()))
            setError(QCoreApplication::translate("jx", "No se pudo crear %1").arg(m_cfg.recordPath));
    } else if (!m_cfg.recordPath.isEmpty()) {
        if (file.open(m_cfg.recordPath, true, true)) {
            file.write(18, 0, flv::metadata(meta));
            file.write(8, 0, aacHeader);
        } else {
            setError(QCoreApplication::translate("jx", "No se pudo crear %1").arg(m_cfg.recordPath));
        }
    }
    int64_t fileAudioSamples = 0;

    const bool useSrt = m_cfg.network && SrtUrl::isSrt(m_cfg.server);
    const RtmpUrl url = m_cfg.network && !useSrt ? RtmpUrl::parse(m_cfg.server, m_cfg.key, nullptr) : RtmpUrl{};
    const SrtUrl surl = useSrt ? SrtUrl::parse(m_cfg.server, m_cfg.key, nullptr) : SrtUrl{};
    std::vector<float> in, out;
    const qint64 maxBacklog = qint64(m_cfg.videoKbps + m_cfg.audioKbps) * 1000 / 8 * 2;   // ~2 s de datos
    bool firstConnect = true;

    while (!m_stop.load()) {
        // ---- Conectar
        std::unique_ptr<QTcpSocket> sock;
        std::unique_ptr<RtmpSession> rtmp;
        std::unique_ptr<SrtSender> srt;
        TsMuxer tsmux;
        tsmux.setAudioConfig(aacRate, 2);
        if (useSrt) {
            setState(firstConnect ? Connecting : Retrying);
            srt = std::make_unique<SrtSender>();
            if (srt->connect(surl, 10000, &err)) err.clear();
            if (!err.isEmpty()) {
                setError(err);
                const bool fatal = err.contains(QLatin1String("passphrase")) || err.contains(QLatin1String("rechazó"));
                setState(fatal ? Error : Retrying);
                if (fatal) break;
                firstConnect = false;
                for (int i = 0; i < m_cfg.retrySeconds * 10 && !m_stop.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                m_reconnects.fetch_add(1);
                continue;
            }
        } else if (m_cfg.network) {
            setState(firstConnect ? Connecting : Retrying);
#ifndef QT_NO_SSL
            if (url.tls) {
                auto* s = new QSslSocket;
                s->connectToHostEncrypted(url.host, quint16(url.port));
                sock.reset(s);
                if (!s->waitForEncrypted(10000)) err = QCoreApplication::translate("jx", "No se pudo conectar de forma segura a %1: %2").arg(url.host, s->errorString());
                else err.clear();
            } else
#endif
            {
                sock = std::make_unique<QTcpSocket>();
                sock->connectToHost(url.host, quint16(url.port));
                if (!sock->waitForConnected(10000)) err = QCoreApplication::translate("jx", "No se pudo conectar a %1:%2 (%3)").arg(url.host).arg(url.port).arg(sock->errorString());
                else err.clear();
            }
            if (err.isEmpty()) {
                sock->setSocketOption(QAbstractSocket::LowDelayOption, 1);
                rtmp = std::make_unique<RtmpSession>(sock.get());
                if (rtmp->handshake(10000, &err) && rtmp->connectApp(url, 10000, &err) && rtmp->publish(url.stream, 10000, &err)) err.clear();
                else if (err.isEmpty()) err = QCoreApplication::translate("jx", "Error de RTMP");
            }
            if (!err.isEmpty()) {
                setError(err);
                const bool fatal = err.contains(QLatin1String("Clave")) || err.contains(QLatin1String("rechazó"));
                setState(fatal ? Error : Retrying);
                if (fatal) break;
                firstConnect = false;
                for (int i = 0; i < m_cfg.retrySeconds * 10 && !m_stop.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                m_reconnects.fetch_add(1);
                continue;
            }
            rtmp->sendMetadata(meta);
            rtmp->sendAudio(0, aacHeader);
        }

        // ---- En vivo
        setError({});
        setState(m_cfg.network ? Live : Live);
        const qint64 t0 = nowMs();
        if (fileT0 < 0) fileT0 = t0;
        m_liveSinceMs = t0;
        m_tail.store(m_head.load());                        // descartar el audio viejo
        { std::lock_guard<std::mutex> l(m_frameMutex); m_frames.clear(); }
        video.forceKeyframe();
        int64_t audioSamples = 0;
        int64_t lastSlot = -1;                              // cuadros en una rejilla fija de 1/fps
        int64_t lastKeyTs = -100000;
        const int64_t fileSlotOffset = llround((t0 - fileT0) * double(m_cfg.fps) / 1000.0);
        QByteArray sentSps;
        bool waitKey = true;
        qint64 lastFpsMs = t0, framesAtLast = m_framesSent.load();
        firstConnect = false;

        bool netFail = false;
        while (!m_stop.load() && !netFail) {
            bool worked = false;
            // Audio
            const size_t n = pullAudio(in);
            if (n > 0) {
                worked = true;
                const float* src = in.data();
                ma_uint64 frames = n;
                if (resample) {
                    const ma_uint64 cap = ma_uint64(double(n) * aacRate / m_engineRate) + 64;
                    out.resize(size_t(cap) * 2);
                    ma_uint64 inF = n, outF = cap;
                    ma_resampler_process_pcm_frames(&rs, in.data(), &inF, out.data(), &outF);
                    src = out.data();
                    frames = outF;
                }
                for (const QByteArray& f : audio.encode(src, int(frames))) {
                    const QByteArray payload = flv::aacFrame(f);
                    if (rtmp) { rtmp->sendAudio(uint32_t(audioSamples * 1000 / aacRate), payload); m_bytes.fetch_add(payload.size()); }
                    if (srt) {
                        const QByteArray pk = tsmux.audio(audioSamples * 1000 / aacRate, f);
                        QString serr;
                        if (!srt->send(pk, &serr)) { setError(serr); netFail = true; }
                        m_bytes.fetch_add(pk.size());
                    }
                    if (file.isOpen()) file.write(8, uint32_t(fileAudioSamples * 1000 / aacRate), payload);
                    if (mp4file.isOpen()) mp4file.addAudio(fileAudioSamples, f, audio.frameSamples());
                    audioSamples += audio.frameSamples();
                    fileAudioSamples += audio.frameSamples();
                }
            }
            // Video
            Pending pf;
            bool have = false;
            {
                std::unique_lock<std::mutex> l(m_frameMutex);
                if (m_frames.empty() && !worked) m_frameCv.wait_for(l, std::chrono::milliseconds(5));
                if (!m_frames.empty()) { pf = std::move(m_frames.front()); m_frames.pop_front(); have = true; }
            }
            const int64_t slot = have ? llround((pf.ms - t0) * double(m_cfg.fps) / 1000.0) : -1;
            if (have && pf.ms >= t0 && slot > lastSlot) {
                worked = true;
                lastSlot = slot;
                if ((rtmp && rtmp->pendingBytes() > maxBacklog) || (srt && srt->pendingBytes() > maxBacklog)) {
                    m_dropped.fetch_add(1);                   // la red no da abasto: se salta el cuadro
                    if (!waitKey) { waitKey = true; video.forceKeyframe(); }
                } else {
                    QElapsedTimer et;
                    et.start();
                    H264Encoder::Frame fr;
                    const uint32_t ts = uint32_t(slot * 1000 / m_cfg.fps);
                    if (int64_t(ts) - lastKeyTs >= 2000) video.forceKeyframe();   // cuadro clave cada 2 s aunque baje la cadencia
                    if (video.encode(pf.img, ts, fr) && !fr.empty()) {
                        if (fr.key) lastKeyTs = ts;
                        const qint64 us = et.nsecsElapsed() / 1000;
                        m_encodeUs.store((m_encodeUs.load() * 7 + us) / 8);
                        if (waitKey && !fr.key) { video.forceKeyframe(); }
                        else {
                            waitKey = false;
                            if (fr.key && video.sps() != sentSps && !video.sps().isEmpty()) {
                                const QByteArray hdr = flv::avcSequenceHeader(video.sps(), video.pps());
                                if (rtmp) rtmp->sendVideo(ts, hdr);
                                sentSps = video.sps();
                            }
                            const QByteArray payload = flv::avcFrame(fr.nalus, fr.key);
                            if (rtmp) { rtmp->sendVideo(ts, payload); m_bytes.fetch_add(payload.size()); }
                            if (srt) {
                                const QByteArray pk = tsmux.video(ts, fr.nalus, fr.key, video.sps(), video.pps());
                                QString serr;
                                if (!srt->send(pk, &serr)) { setError(serr); netFail = true; }
                                m_bytes.fetch_add(pk.size());
                            }
                            if (file.isOpen() && fileT0 >= 0) {
                                const uint32_t fts = uint32_t((slot + fileSlotOffset) * 1000 / m_cfg.fps);
                                if (fr.key && video.sps() != fileSps) { file.write(9, fts, flv::avcSequenceHeader(video.sps(), video.pps())); fileSps = video.sps(); }
                                if (!fileSps.isEmpty()) file.write(9, fts, payload);
                            }
                            if (mp4file.isOpen() && fileT0 >= 0)
                                mp4file.addVideo((slot + fileSlotOffset) * 1000 / m_cfg.fps, fr.nalus, fr.key, video.sps(), video.pps());
                            m_framesSent.fetch_add(1);
                        }
                    }
                }
            }
            const qint64 now = nowMs();
            if (now - lastFpsMs >= 1000) {
                const qint64 sent = m_framesSent.load();
                m_outFps.store((sent - framesAtLast) * 100000 / (now - lastFpsMs));
                framesAtLast = sent;
                lastFpsMs = now;
            }
            // Red
            if (srt) {
                QString perr;
                if (!srt->alive(&perr)) { setError(perr); break; }
            }
            if (rtmp) {
                rtmp->flush();
                if (rtmp->pendingBytes() > 0) sock->waitForBytesWritten(0);
                QString perr;
                if (!rtmp->poll(&perr)) { setError(perr); break; }
            }
        }
        if (rtmp && m_stop.load()) {
            rtmp->unpublish(url.stream);
            sock->waitForBytesWritten(1000);
        }
        if (sock) sock->abort();
        if (srt) srt->close();
        m_liveSinceMs = 0;
        if (!m_cfg.network || m_stop.load()) break;
        setState(Retrying);                               // se cayó: reintentar
        m_reconnects.fetch_add(1);
        for (int i = 0; i < 20 && !m_stop.load(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    file.close();
    mp4file.close();
    if (resample) ma_resampler_uninit(&rs, nullptr);
    m_accept.store(false, std::memory_order_release);
    if (state() != Error) setState(Off);
}

} // namespace jx

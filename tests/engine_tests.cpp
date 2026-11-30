// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Pruebas del motor: decodificación, BPM/beatgrid, reproducción, key lock, mezclador y sync.
// Genera sus propias pistas sintéticas (no requiere archivos externos).
#include "analysis/Analyzer.h"
#include "analysis/KeyDetector.h"
#include "analysis/PlatformDecoder.h"
#include "app/DeckController.h"
#include "app/SandboxController.h"
#include "app/LinkController.h"
#include "app/LightsController.h"
#include "stream/MpegTs.h"
#ifdef JX_HAVE_SRT
#include <srt.h>
#endif
#include "app/Mixer.h"
#include "stems/StemSeparator.h"
#include "engine/ClapPlugin.h"
#include "engine/Timecode.h"
#include "control/HidManager.h"
#include "engine/Biquad.h"
#include "app/AutomixController.h"
#include "app/EventScheduler.h"
#include "app/KaraokeController.h"
#include "karaoke/Cdg.h"
#include "karaoke/Lrc.h"
#include "video/DeckVideo.h"
#ifdef JX_HAVE_VIDEO
#include <QVideoFrame>
#include <QVideoFrameFormat>
#endif
#include "broadcast/Broadcaster.h"
#include "broadcast/Encoders.h"
#include "broadcast/LocalRadio.h"
#include "requests/RequestServer.h"
#include "assistant/LyricsFinder.h"
#include "assistant/Suggester.h"
#include "engine/Timecode.h"
#include "engine/DvsInput.h"
#include "app/DvsController.h"
#include "control/MidiManager.h"
#include "app/Language.h"
#include <QRegularExpression>
#include "karaoke/Midi.h"
#include "stream/Mp4.h"
#include "ui/QrItem.h"
#include "visuals/Spectrum.h"
#include "visuals/VisualRenderer.h"
#include "app/VisualController.h"
#include "app/StreamController.h"
#include "app/CameraController.h"
#include "app/MicController.h"
#include "engine/MicChannel.h"
#include "video/CameraOverlay.h"
#include "stream/Amf0.h"
#include "stream/Flv.h"
#include "stream/MediaEncoders.h"
#include "stream/Rtmp.h"
#include "stream/VideoStreamer.h"
#include <QImage>
#include <QPainter>
#include "miniaudio.h"
#include <opus.h>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QRandomGenerator>
#include <functional>
#include <atomic>
#include <mutex>
#include <thread>
#include <chrono>
#include <map>
#include <memory>
#include "app/AutomixPlan.h"
#include "analysis/Structure.h"
#include "app/RecordingController.h"
#include "app/SamplerController.h"
#include "control/MidiManager.h"
#include "engine/AudioEngine.h"
#include "library/LibraryDb.h"
#include "library/TagReader.h"
#include "library/Importers.h"
#include "app/UpdateChecker.h"
#include "app/RemoteController.h"
#include "app/CrashLog.h"
#include <QtEndian>
#include <QHostAddress>
#include "stems/StemModel.h"
#include "stems/StemsService.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <random>
#include <vector>

static int g_fail = 0, g_pass = 0;
#define CHECK(cond, msg, ...)                                                                \
    do {                                                                                     \
        if (cond) { ++g_pass; std::printf("  ✔ " msg "\n", ##__VA_ARGS__); }                 \
        else { ++g_fail; std::printf("  ✘ FALLO: " msg "\n", ##__VA_ARGS__); }               \
    } while (0)

// Pista sintética: bombo en cada beat (en los instantes dados), hi-hat a contratiempo y bajo.
static void writeBeatTimesWav(const QString& path, const std::vector<double>& times, double secs, int sr = 44100) {
    const int n = static_cast<int>(secs * sr);
    std::vector<float> l(n, 0.f), r(n, 0.f);
    std::mt19937 rng(42);
    std::normal_distribution<float> noise(0.f, 1.f);
    for (size_t k = 0; k < times.size(); ++k) {
        const double tb = times[k];
        if (tb >= secs) break;
        const double beat = k + 1 < times.size() ? times[k + 1] - tb : (k > 0 ? tb - times[k - 1] : 0.5);
        const int s = static_cast<int>(tb * sr);
        double ph = 0;
        for (int i = 0; i < sr / 4 && s + i < n; ++i) {
            const double t = static_cast<double>(i) / sr;
            ph += 2 * M_PI * (50 + 120 * std::exp(-t * 25)) / sr;
            const float v = static_cast<float>(std::sin(ph) * std::exp(-t * 9) * 0.8);
            l[s + i] += v; r[s + i] += v;
        }
        const int h = static_cast<int>((tb + beat / 2) * sr);
        float prev = 0;
        for (int i = 0; i < sr / 20 && h + i < n; ++i) {
            const float x = noise(rng) * 0.15f * static_cast<float>(std::exp(-i / (double)sr * 80));
            l[h + i] += x - prev; r[h + i] += (x - prev) * 0.8f; prev = x;
        }
        for (int i = 0; i < static_cast<int>(beat / 2 * sr * 0.9) && h + i < n; ++i) {
            const double t = static_cast<double>(i) / sr;
            const float v = static_cast<float>((std::sin(2 * M_PI * 55 * t) > 0 ? 0.1 : -0.1) * std::exp(-t * 4));
            l[h + i] += v; r[h + i] += v;
        }
    }
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF"); w32(36 + n * 4); f.write("WAVEfmt "); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    f.write("data"); w32(n * 4);
    for (int i = 0; i < n; ++i) {
        w16(static_cast<uint16_t>(static_cast<int16_t>(std::clamp(l[i], -1.f, 1.f) * 32000)));
        w16(static_cast<uint16_t>(static_cast<int16_t>(std::clamp(r[i], -1.f, 1.f) * 32000)));
    }
}

static void writeTestWav(const QString& path, double bpm, double firstBeat, double secs, int sr = 44100,
                         double soundUntil = -1) {
    std::vector<double> times;
    for (int k = 0;; ++k) {
        const double tb = firstBeat + k * 60.0 / bpm;
        if (tb >= secs || (soundUntil > 0 && tb >= soundUntil)) break;
        times.push_back(tb);
    }
    writeBeatTimesWav(path, times, secs, sr);
}


// Pista con estructura conocida: cada parte dice cuántos compases dura y qué instrumentos suenan.
struct Part { int bars; bool kick, bass, hat; };
static void writeStructuredWav(const QString& path, double bpm, double firstBeat, const std::vector<Part>& parts, int sr = 44100) {
    const double beat = 60.0 / bpm;
    int totalBars = 0; for (const Part& p : parts) totalBars += p.bars;
    const double secs = firstBeat + totalBars * 4 * beat + 1.0;
    const int n = static_cast<int>(secs * sr);
    std::vector<float> l(n, 0.f), r(n, 0.f);
    std::mt19937 rng(7);
    std::normal_distribution<float> noise(0.f, 1.f);
    int k = 0;
    for (const Part& part : parts) {
        for (int b = 0; b < part.bars * 4; ++b, ++k) {
            const double tb = firstBeat + k * beat;
            const int s = static_cast<int>(tb * sr);
            if (part.kick) {
                double ph = 0;
                for (int i = 0; i < sr / 4 && s + i < n; ++i) {
                    const double t = static_cast<double>(i) / sr;
                    ph += 2 * M_PI * (50 + 120 * std::exp(-t * 25)) / sr;
                    const float v = static_cast<float>(std::sin(ph) * std::exp(-t * 9) * 0.7);
                    l[s + i] += v; r[s + i] += v;
                }
            }
            if (part.hat) {
                const int h = static_cast<int>((tb + beat / 2) * sr);
                float prev = 0;
                for (int i = 0; i < sr / 20 && h + i < n; ++i) {
                    const float x = noise(rng) * 0.2f * static_cast<float>(std::exp(-i / (double)sr * 80));
                    l[h + i] += x - prev; r[h + i] += (x - prev) * 0.8f; prev = x;
                }
            }
            if (part.bass) {     // bajo sostenido durante todo el beat
                for (int i = 0; i < static_cast<int>(beat * sr) && s + i < n; ++i) {
                    const double t = static_cast<double>(i) / sr;
                    const float v = static_cast<float>(std::sin(2 * M_PI * 55 * t) * 0.35);
                    l[s + i] += v; r[s + i] += v;
                }
            }
        }
    }
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF"); w32(36 + n * 4); f.write("WAVEfmt "); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    f.write("data"); w32(n * 4);
    for (int i = 0; i < n; ++i) {
        w16(static_cast<uint16_t>(static_cast<int16_t>(std::clamp(l[i], -1.f, 1.f) * 30000)));
        w16(static_cast<uint16_t>(static_cast<int16_t>(std::clamp(r[i], -1.f, 1.f) * 30000)));
    }
}


// Paquete CD+G (24 bytes): comando 0x09, instrucción y 16 bytes de datos.
static void cdgPacket(QByteArray& f, int index, uint8_t instr, std::initializer_list<uint8_t> data) {
    if (f.size() < (index + 1) * 24) f.append(QByteArray((index + 1) * 24 - f.size(), '\0'));
    char* p = f.data() + index * 24;
    p[0] = 0x09; p[1] = char(instr);
    int i = 0;
    for (uint8_t d : data) p[4 + i++] = char(d);
}
static void writeSineWav(const QString& path, double hz, double secs, int sr = 44100) {
    const int n = int(secs * sr);
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF"); w32(36 + n * 4); f.write("WAVEfmt "); w32(16); w16(1); w16(2); w32(sr); w32(sr * 4); w16(4); w16(16);
    f.write("data"); w32(n * 4);
    for (int i = 0; i < n; ++i) {
        const int16_t v = int16_t(std::sin(2 * M_PI * hz * i / sr) * 12000);
        w16(uint16_t(v)); w16(uint16_t(v));
    }
}
// Frecuencia dominante por cruces por cero (canal izquierdo)
static double zeroCrossHz(const std::vector<float>& st, int sr) {
    int c = 0;
    for (size_t i = 2; i < st.size(); i += 2) if ((st[i - 2] < 0) != (st[i] < 0)) ++c;
    return c / 2.0 / (double(st.size() / 2) / sr);
}


// --- Ayudas para transmisión: separar páginas Ogg, decodificar Opus/MP3 y un servidor de prueba
struct OggPacketList { std::vector<QByteArray> packets; bool crcOk = true; bool bosFirst = false; int pages = 0; int64_t lastGranule = -1; };
static OggPacketList parseOgg(const QByteArray& d) {
    OggPacketList r;
    QByteArray cur;
    int pos = 0;
    while (pos + 27 <= d.size()) {
        if (d.mid(pos, 4) != "OggS") { r.crcOk = false; break; }
        const uint8_t flags = uint8_t(d[pos + 5]);
        if (r.pages == 0) r.bosFirst = (flags & 2) != 0;
        int64_t gran = 0;
        for (int i = 0; i < 8; ++i) gran |= int64_t(uint8_t(d[pos + 6 + i])) << (8 * i);
        const int nseg = uint8_t(d[pos + 26]);
        if (pos + 27 + nseg > d.size()) break;
        int body = 0;
        for (int i = 0; i < nseg; ++i) body += uint8_t(d[pos + 27 + i]);
        if (pos + 27 + nseg + body > d.size()) break;
        QByteArray page = d.mid(pos, 27 + nseg + body);
        uint32_t stored = 0;
        for (int i = 0; i < 4; ++i) stored |= uint32_t(uint8_t(page[22 + i])) << (8 * i);
        for (int i = 0; i < 4; ++i) page[22 + i] = 0;
        if (jx::OggWriter::crc(reinterpret_cast<const uint8_t*>(page.constData()), size_t(page.size())) != stored) r.crcOk = false;
        int off = pos + 27 + nseg;
        for (int i = 0; i < nseg; ++i) {
            const int l = uint8_t(d[pos + 27 + i]);
            cur += d.mid(off, l);
            off += l;
            if (l < 255) { r.packets.push_back(cur); cur.clear(); }
        }
        if (gran >= 0) r.lastGranule = gran;
        ++r.pages;
        pos = off;
    }
    return r;
}
static std::vector<float> decodeOpusPackets(const std::vector<QByteArray>& pk, int preSkip) {
    std::vector<float> out;
    int err = 0;
    OpusDecoder* dec = opus_decoder_create(48000, 2, &err);
    if (!dec) return out;
    std::vector<float> buf(5760 * 2);
    for (size_t i = 2; i < pk.size(); ++i) {   // 0 = OpusHead, 1 = OpusTags
        const int n = opus_decode_float(dec, reinterpret_cast<const unsigned char*>(pk[i].constData()), pk[i].size(), buf.data(), 5760, 0);
        if (n > 0) out.insert(out.end(), buf.begin(), buf.begin() + n * 2);
    }
    opus_decoder_destroy(dec);
    if (int(out.size()) > preSkip * 2) out.erase(out.begin(), out.begin() + preSkip * 2);
    return out;
}
static std::vector<float> decodeMp3(const QByteArray& mp3, int* rate) {
    std::vector<float> out;
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, 0);
    cfg.encodingFormat = ma_encoding_format_mp3;
    ma_decoder dec;
    if (ma_decoder_init_memory(mp3.constData(), size_t(mp3.size()), &cfg, &dec) != MA_SUCCESS) return out;
    *rate = int(dec.outputSampleRate);
    std::vector<float> buf(4096 * 2);
    for (;;) {
        ma_uint64 got = 0;
        ma_decoder_read_pcm_frames(&dec, buf.data(), 4096, &got);
        if (!got) break;
        out.insert(out.end(), buf.begin(), buf.begin() + long(got * 2));
    }
    ma_decoder_uninit(&dec);
    return out;
}
static std::vector<float> sineStereo(double hz, double secs, int sr) {
    std::vector<float> v(size_t(secs * sr) * 2);
    for (size_t i = 0; i < v.size() / 2; ++i) v[2 * i] = v[2 * i + 1] = float(0.4 * std::sin(2 * M_PI * hz * double(i) / sr));
    return v;
}
// Servidor de prueba: guarda lo recibido por cada conexión y responde con las reglas dadas.
struct FakeServer {
    QTcpServer server;
    QList<QByteArray> received;            // por conexión, en orden
    std::function<QByteArray(int idx, const QByteArray& head)> reply;   // respuesta al encabezado
    QList<QTcpSocket*> sockets;
    bool listen(quint16 port = 0) {
        if (!server.listen(QHostAddress::LocalHost, port)) return false;
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            while (QTcpSocket* c = server.nextPendingConnection()) {
                const int idx = int(received.size());
                received << QByteArray();
                sockets << c;
                auto replied = std::make_shared<bool>(false);
                QObject::connect(c, &QTcpSocket::readyRead, [this, c, idx, replied]() {
                    received[idx] += c->readAll();
                    const QByteArray& b = received[idx];
                    const bool headDone = b.contains("\r\n\r\n") || (b.endsWith("\r\n") && !b.contains(' ') && !b.contains(':'));
                    if (!*replied && headDone && reply) {
                        *replied = true;
                        const QByteArray r = reply(idx, b);
                        if (r == "CLOSE") c->disconnectFromHost();
                        else c->write(r);
                    }
                });
            }
        });
        return true;
    }
    quint16 port() const { return server.serverPort(); }
};

// ---- Servidor RTMP de prueba (bloqueante, en su propio hilo)
struct RtmpMsg { int type = 0; uint32_t ts = 0; uint32_t msid = 0; QByteArray body; };
struct FakeRtmpServer {
    bool rejectKey = false;
    std::atomic<bool> stop{false}, connected{false};
    std::atomic<int> port{0};
    std::mutex mu;
    std::vector<RtmpMsg> msgs;
    QString app, tcUrl, publishName;
    bool gotPong = false, gotUnpublish = false;
    std::thread th;

    static void be(QByteArray& o, uint32_t v, int n) { for (int i = n - 1; i >= 0; --i) o.append(char((v >> (i * 8)) & 0xff)); }
    static void send(QTcpSocket& s, int csid, int type, uint32_t msid, const QByteArray& body) {
        QByteArray o;
        o.append(char(csid)); be(o, 0, 3); be(o, uint32_t(body.size()), 3); o.append(char(type));
        for (int i = 0; i < 4; ++i) o.append(char((msid >> (i * 8)) & 0xff));
        for (int pos = 0; pos < body.size(); pos += 128) {
            if (pos) o.append(char(0xc0 | csid));
            o.append(body.mid(pos, 128));
        }
        s.write(o);
        s.waitForBytesWritten(1000);
    }
    void start() {
        th = std::thread([this] {
            QTcpServer srv;
            srv.listen(QHostAddress::LocalHost, 0);
            port = srv.serverPort();
            while (!stop && !srv.waitForNewConnection(50)) {}
            if (stop) return;
            std::unique_ptr<QTcpSocket> s(srv.nextPendingConnection());
            QByteArray in;
            auto need = [&](int n) { while (in.size() < n && !stop) { if (s->waitForReadyRead(50)) in += s->readAll(); else if (s->state() != QAbstractSocket::ConnectedState) return false; } return in.size() >= n; };
            if (!need(1537)) return;
            QByteArray s012; s012.append(char(3)); s012.append(QByteArray(1536, 7)); s012.append(in.mid(1, 1536));
            s->write(s012); s->waitForBytesWritten(1000);
            in.remove(0, 1537);
            if (!need(1536)) return;
            in.remove(0, 1536);
            connected = true;
            int inChunk = 128;
            struct St { uint32_t ts = 0, len = 0, msid = 0; int type = 0; QByteArray buf; };
            QHash<int, St> st;
            bool pinged = false;
            while (!stop) {
                if (s->waitForReadyRead(20)) in += s->readAll();
                else if (s->state() != QAbstractSocket::ConnectedState) break;
                for (;;) {   // el cliente sólo usa fmt 0 y 3
                    if (in.isEmpty()) break;
                    const int fmt = uint8_t(in[0]) >> 6, cs = uint8_t(in[0]) & 0x3f;
                    St x = st.value(cs);
                    int pos = 1;
                    if (fmt == 0) {
                        if (in.size() < 12) break;
                        auto rd = [&](int p, int n) { uint32_t v = 0; for (int i = 0; i < n; ++i) v = v << 8 | uint8_t(in[p + i]); return v; };
                        x.ts = rd(1, 3); x.len = rd(4, 3); x.type = uint8_t(in[7]);
                        x.msid = uint32_t(uint8_t(in[8])) | uint32_t(uint8_t(in[9])) << 8;
                        pos = 12;
                        if (x.ts == 0xffffff) { if (in.size() < 16) break; x.ts = rd(12, 4); pos = 16; }
                    }
                    const int n = std::min(int(x.len) - int(x.buf.size()), inChunk);
                    if (in.size() < pos + n) break;
                    x.buf += in.mid(pos, n);
                    in.remove(0, pos + n);
                    if (x.buf.size() >= int(x.len)) {
                        RtmpMsg m{x.type, x.ts, x.msid, x.buf};
                        x.buf.clear();
                        if (m.type == 1) inChunk = int(uint8_t(m.body[0]) << 24 | uint8_t(m.body[1]) << 16 | uint8_t(m.body[2]) << 8 | uint8_t(m.body[3]));
                        if (m.type == 4 && m.body.size() >= 2 && uint8_t(m.body[1]) == 7) { std::lock_guard<std::mutex> l(mu); gotPong = true; }
                        if (m.type == 20) {
                            const QVariantList v = jx::amf0::readAll(m.body);
                            const QString name = v.value(0).toString();
                            const double tx = v.value(1).toDouble();
                            QByteArray r;
                            if (name == "connect") {
                                { std::lock_guard<std::mutex> l(mu); app = v.value(2).toMap().value("app").toString(); tcUrl = v.value(2).toMap().value("tcUrl").toString(); }
                                QByteArray win; be(win, 2500000, 4); send(*s, 2, 5, 0, win);
                                jx::amf0::writeString(r, "_result"); jx::amf0::writeNumber(r, tx);
                                jx::amf0::writeObject(r, {{"fmsVer", QString("FMS/3,0,1,123")}, {"capabilities", 31.0}});
                                jx::amf0::writeObject(r, {{"level", QString("status")}, {"code", QString("NetConnection.Connect.Success")},
                                                          {"description", QString("Connection succeeded. Una descripción bastante larga para pasar de 128 bytes y obligar a partir el mensaje.")}});
                                send(*s, 3, 20, 0, r);
                            } else if (name == "createStream") {
                                jx::amf0::writeString(r, "_result"); jx::amf0::writeNumber(r, tx); jx::amf0::writeNull(r); jx::amf0::writeNumber(r, 1);
                                send(*s, 3, 20, 0, r);
                            } else if (name == "publish") {
                                { std::lock_guard<std::mutex> l(mu); publishName = v.value(3).toString(); }
                                jx::amf0::writeString(r, "onStatus"); jx::amf0::writeNumber(r, 0); jx::amf0::writeNull(r);
                                jx::amf0::writeObject(r, {{"level", QString(rejectKey ? "error" : "status")},
                                                          {"code", QString(rejectKey ? "NetStream.Publish.BadName" : "NetStream.Publish.Start")},
                                                          {"description", QString(rejectKey ? "Stream key invalid" : "Publishing")}});
                                send(*s, 5, 20, 1, r);
                            } else if (name == "FCUnpublish" || name == "deleteStream") {
                                std::lock_guard<std::mutex> l(mu); gotUnpublish = true;
                            }
                        }
                        if (m.type == 8 || m.type == 9 || m.type == 18) {
                            std::lock_guard<std::mutex> l(mu);
                            msgs.push_back(m);
                            if (!pinged && msgs.size() > 20) {   // ping del servidor: el cliente debe contestar
                                pinged = true;
                                QByteArray p; be(p, 6, 2); be(p, 12345, 4); send(*s, 2, 4, 0, p);
                            }
                        }
                    }
                    st.insert(cs, x);
                }
            }
        });
        while (port == 0) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    ~FakeRtmpServer() { stop = true; if (th.joinable()) th.join(); }
};

static void pump(int ms) {
    QElapsedTimer t; t.start();
    while (t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
}

static double rms(const std::vector<float>& v) {
    double s = 0;
    for (float x : v) s += x * x;
    return std::sqrt(s / std::max<size_t>(1, v.size()));
}

static bool waitLoaded(jx::DeckController& d, int ms = 20000) {
    QElapsedTimer t; t.start();
    while ((d.loading() || !d.loaded()) && t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    return d.loaded();
}

int main(int argc, char** argv) {
    // Sin búfer: si el proceso cae, el registro de la CI muestra hasta la última prueba que corrió
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("Jocker-MX-tests");
    QCoreApplication::setApplicationName("jx-tests");
    QTemporaryDir tmp;
    const double sr = 48000.0;
    CHECK(jx::LibraryDb::open(tmp.filePath("biblioteca.sqlite")), "base de datos SQLite creada");
    QSettings().setValue("stems/auto", false);     // las pruebas de stems se hacen explícitamente

    std::printf("\n[1] Análisis de BPM y beatgrid\n");
    struct Case { double bpm, first; };
    const Case cases[] = {{124, 0.37}, {128, 0.10}, {174, 0.52}, {95, 0.25}, {140, 0.0}};
    for (const Case& c : cases) {
        const QString p = tmp.filePath(QStringLiteral("t%1.wav").arg(c.bpm));
        writeTestWav(p, c.bpm, c.first, 60);
        QString err;
        auto t = jx::loadAndAnalyze(p, sr, &err);
        CHECK(t != nullptr, "decodifica WAV (%s)", qPrintable(err));
        if (!t) continue;
        CHECK(std::abs(t->bpm - c.bpm) < 0.1, "BPM %.2f detectado como %.2f", c.bpm, t->bpm);
        const double beatLen = 60.0 / c.bpm;
        double d = std::fmod(t->firstBeat / sr - c.first, beatLen);
        if (d > beatLen / 2) d -= beatLen;
        if (d < -beatLen / 2) d += beatLen;
        CHECK(std::abs(d) < 0.015, "fase del beatgrid: error %.1f ms", d * 1000);
        CHECK(std::abs(t->durationSec() - 60.0) < 0.05, "duración %.2f s tras remuestrear a 48 kHz", t->durationSec());
        CHECK(!t->wfLow.empty() && t->wfLow.size() == t->wfMid.size(), "forma de onda (%zu bins)", t->wfLow.size());
        CHECK(!t->hasFluidGrid(), "tempo fijo: sin Fluid BeatGrid");
    }

    std::printf("\n[2] Reproducción, pitch y key lock\n");
    jx::AudioEngine eng(2);
    eng.prepareOffline(sr);
    jx::DeckController a(&eng, 0), b(&eng, 1);
    a.setPartner(&b); b.setPartner(&a);
    a.load(tmp.filePath("t124.wav"));
    b.load(tmp.filePath("t128.wav"));
    CHECK(waitLoaded(a) && waitLoaded(b), "carga asíncrona de los dos decks");

    const int block = 512;
    std::vector<float> out(block * 2);
    auto renderSecs = [&](double secs, std::vector<float>* capture = nullptr) {
        const int blocks = static_cast<int>(secs * sr / block);
        for (int i = 0; i < blocks; ++i) {
            eng.render(out.data(), block);
            if (capture) capture->insert(capture->end(), out.begin(), out.end());
        }
    };
    renderSecs(0.05);  // aplica el seek inicial al cue
    const double start = a.positionFrames();
    a.playPause();
    std::vector<float> cap;
    renderSecs(2.0, &cap);
    const double adv = (a.positionFrames() - start) / sr;
    CHECK(std::abs(adv - 2.0) < 0.05, "avance a tempo normal: %.3f s en 2 s", adv);
    CHECK(rms(cap) > 0.02, "salida con audio (RMS %.3f)", rms(cap));

    a.setPitchRange(0.08);
    a.setPitch(1.0);  // +8 %
    double p0 = a.positionFrames();
    renderSecs(2.0);
    double rate = (a.positionFrames() - p0) / sr / 2.0;
    CHECK(std::abs(rate - 1.08) < 0.01, "pitch +8 %% sin key lock → velocidad %.3f", rate);

    a.setKeyLock(true);
    renderSecs(0.3);
    p0 = a.positionFrames();
    cap.clear();
    renderSecs(2.0, &cap);
    rate = (a.positionFrames() - p0) / sr / 2.0;
    CHECK(std::abs(rate - 1.08) < 0.02, "pitch +8 %% con key lock (Rubber Band) → velocidad %.3f", rate);
    CHECK(rms(cap) > 0.02, "key lock produce audio (RMS %.3f)", rms(cap));
    a.setKeyLock(false);
    a.setPitch(0);

    std::printf("\n[3] Mezclador\n");
    a.setEqLow(-1.0); a.setEqMid(-1.0); a.setEqHigh(-1.0);
    renderSecs(0.2);
    cap.clear(); renderSecs(1.0, &cap);
    CHECK(rms(cap) < 0.01, "kill de las 3 bandas silencia el canal (RMS %.4f)", rms(cap));
    a.setEqLow(0); a.setEqMid(0); a.setEqHigh(0);
    a.setVolume(0);
    renderSecs(0.1);
    cap.clear(); renderSecs(0.5, &cap);
    CHECK(rms(cap) < 0.001, "fader en 0 silencia el canal");
    a.setVolume(1);
    eng.crossfader.store(1.f);
    renderSecs(0.1);
    cap.clear(); renderSecs(0.5, &cap);
    CHECK(rms(cap) < 0.001, "crossfader a B silencia el deck A");
    eng.crossfader.store(0.f);
    a.setGain(1.0);
    eng.masterVolume.store(1.f);
    cap.clear(); renderSecs(1.0, &cap);
    float mx = 0; for (float v : cap) mx = std::max(mx, std::abs(v));
    CHECK(mx <= 0.98f, "limitador maestro: pico %.3f ≤ 0.98", mx);
    a.setGain(0);
    eng.masterVolume.store(0.85f);

    std::printf("\n[4] Sync\n");
    b.playPause();
    renderSecs(1.0);
    a.sync();
    renderSecs(0.5);
    CHECK(std::abs(a.bpm() - b.bpm()) < 0.01, "tempo igualado: A %.2f / B %.2f BPM", a.bpm(), b.bpm());
    double dphase = a.beatPhase() - b.beatPhase();
    if (dphase > 0.5) dphase -= 1; if (dphase < -0.5) dphase += 1;
    CHECK(std::abs(dphase) < 0.03, "fases alineadas (diferencia %.3f beat)", dphase);
    renderSecs(10.0);
    dphase = a.beatPhase() - b.beatPhase();
    if (dphase > 0.5) dphase -= 1; if (dphase < -0.5) dphase += 1;
    CHECK(std::abs(dphase) < 0.03, "siguen en fase tras 10 s (diferencia %.3f beat)", dphase);

    std::printf("\n[5] Loops y cues\n");
    a.autoLoop(4);
    const double ls = a.loopStart(), le = a.loopEnd();
    CHECK(std::abs((le - ls) - 4 * 60.0 / 124) < 0.002, "loop de 4 beats = %.3f s", le - ls);
    renderSecs(8.0);
    CHECK(a.position() >= ls - 0.01 && a.position() <= le + 0.01, "el cabezal permanece dentro del loop (%.2f s)", a.position());
    a.loopExit();
    a.hotCue(0);
    const double hc = a.hotCues()[0].toDouble();
    CHECK(hc >= 0, "hot cue 1 fijado en %.2f s", hc);
    a.clearHotCue(0);

    std::printf("\n[6] Etiquetas (ID3, FLAC, WAV)\n");
    {
        // MP3: etiqueta ID3v2.4 (UTF-8) + una trama MPEG-1 Layer III a 320 kbps
        auto frame = [](const char* id, const QByteArray& text) {
            QByteArray body = QByteArray(1, '\x03') + text;
            QByteArray f(id);
            const int n = body.size();
            f.append(char((n >> 21) & 0x7f)); f.append(char((n >> 14) & 0x7f));
            f.append(char((n >> 7) & 0x7f)); f.append(char(n & 0x7f));
            f.append(2, '\0');
            return f + body;
        };
        QByteArray frames = frame("TIT2", "Canción de Prueba") + frame("TPE1", "Jocker Ñandú") +
                            frame("TALB", "Álbum MX") + frame("TCON", "(17)") + frame("TBPM", "126") + frame("TKEY", "8A");
        QByteArray id3("ID3\x04\x00\x00", 6);
        const int n = frames.size();
        id3.append(char((n >> 21) & 0x7f)); id3.append(char((n >> 14) & 0x7f));
        id3.append(char((n >> 7) & 0x7f)); id3.append(char(n & 0x7f));
        QByteArray mp3 = id3 + frames;
        QByteArray audio(400000, '\0');
        audio[0] = char(0xFF); audio[1] = char(0xFB); audio[2] = char(0xE0); audio[3] = char(0x44);   // 320 kbps, 44.1 kHz
        mp3 += audio;
        QFile f(tmp.filePath("prueba.mp3")); f.open(QIODevice::WriteOnly); f.write(mp3); f.close();
        const jx::TrackTags t = jx::readTags(f.fileName());
        CHECK(t.title == QStringLiteral("Canción de Prueba") && t.artist == QStringLiteral("Jocker Ñandú"),
              "ID3v2.4 título/artista con acentos: %s / %s", qPrintable(t.title), qPrintable(t.artist));
        CHECK(t.album == QStringLiteral("Álbum MX") && t.genre == "Rock" && t.bpm == 126 && t.key == "8A",
              "ID3 álbum, género (17 → Rock), BPM y tonalidad");
        CHECK(std::abs(t.duration - 400000 * 8.0 / 320000) < 0.05, "duración MP3 estimada: %.2f s", t.duration);

        // FLAC: STREAMINFO + VORBIS_COMMENT (sin audio)
        QByteArray fl("fLaC");
        QByteArray si(34, '\0');
        const uint32_t srate = 44100; const uint64_t total = 44100ull * 200;
        si[10] = char(srate >> 12); si[11] = char(srate >> 4); si[12] = char(((srate & 0xF) << 4) | (1 << 1));
        si[13] = char(0x10 | ((total >> 32) & 0x0F)); si[14] = char(total >> 24); si[15] = char(total >> 16);
        si[16] = char(total >> 8); si[17] = char(total);
        fl += QByteArray("\x00\x00\x00\x22", 4) + si;
        auto le = [](uint32_t v) { QByteArray b(4, '\0'); for (int i = 0; i < 4; ++i) b[i] = char(v >> (8 * i)); return b; };
        QByteArray vc = le(6) + "jocker";
        const QList<QByteArray> cs = {"TITLE=Sombra", "ARTIST=MX Crew", "GENRE=House", "BPM=124.5"};
        vc += le(static_cast<uint32_t>(cs.size()));
        for (const auto& c : cs) vc += le(static_cast<uint32_t>(c.size())) + c;
        const int vl = vc.size();
        fl += QByteArray(1, char(0x84)) + char(vl >> 16) + char(vl >> 8) + char(vl) + vc;
        QFile ff(tmp.filePath("prueba.flac")); ff.open(QIODevice::WriteOnly); ff.write(fl); ff.close();
        const jx::TrackTags tf = jx::readTags(ff.fileName());
        CHECK(tf.title == "Sombra" && tf.artist == "MX Crew" && tf.genre == "House" && std::abs(tf.bpm - 124.5) < 1e-6,
              "FLAC Vorbis comment: %s / %s / %s / %.1f", qPrintable(tf.title), qPrintable(tf.artist), qPrintable(tf.genre), tf.bpm);
        CHECK(std::abs(tf.duration - 200.0) < 0.01, "duración FLAC (STREAMINFO): %.2f s", tf.duration);

        const jx::TrackTags tw = jx::readTags(tmp.filePath("t124.wav"));
        CHECK(std::abs(tw.duration - 60.0) < 0.01, "duración WAV por encabezado: %.2f s", tw.duration);
    }

    std::printf("\n[7] Biblioteca\n");
    {
        QList<jx::ScanEntry> es;
        for (const QString n : {"prueba.mp3", "prueba.flac", "t124.wav"}) {
            jx::ScanEntry e; e.path = tmp.filePath(n); e.tags = jx::readTags(e.path); e.mtime = 1; es << e;
        }
        jx::LibraryDb::upsertScanned(es);
        const QString pre = tmp.path() + "/";
        auto all = jx::LibraryDb::query(jx::LibraryDb::View::All, pre, "", "artist", true);
        CHECK(all.size() >= 3, "pistas en la biblioteca: %lld", static_cast<long long>(all.size()));
        auto r1 = jx::LibraryDb::query(jx::LibraryDb::View::All, pre, "ñandú", "artist", true);
        CHECK(r1.size() == 1 && r1[0].title.startsWith(QStringLiteral("Canción")), "búsqueda sin acentos ni mayúsculas (ñandú → Ñandú)");
        CHECK(jx::LibraryDb::query(jx::LibraryDb::View::All, pre, "cancion", "artist", true).size() == 1, "«cancion» encuentra «Canción»");
        auto r2 = jx::LibraryDb::query(jx::LibraryDb::View::All, pre, "bpm:124-125", "bpm", true);
        bool hasFlac = false; for (auto& r : r2) hasFlac |= r.path.endsWith(".flac");
        CHECK(hasFlac, "filtro bpm:124-125");
        jx::LibraryDb::addHistory(tmp.filePath("prueba.flac"), 0);
        auto h = jx::LibraryDb::query(jx::LibraryDb::View::History, pre, "", "", true);
        CHECK(h.size() == 3 && h[0].path.endsWith(".flac"), "historial: %lld reproducciones, la más reciente primero", static_cast<long long>(h.size()));
        QVector<double> hot(8, -1.0); hot[2] = 12.3456;
        jx::LibraryDb::saveHotCues(tmp.filePath("prueba.flac"), hot);
        jx::LibraryDb::saveCue(tmp.filePath("prueba.flac"), 1234.0);
        const jx::TrackState st = jx::LibraryDb::state(tmp.filePath("prueba.flac"));
        CHECK(st.found && st.cue == 1234.0 && std::abs(st.hotCues[2] - 12.3456) < 1e-4 && st.hotCues[0] < 0, "cues guardados y restaurados");
        jx::LibraryDb::saveGrid(tmp.filePath("t124.wav"), 62.0, 100.0);
        CHECK(jx::LibraryDb::state(tmp.filePath("t124.wav")).gridLocked, "beatgrid editado queda bloqueado");
        QSet<QString> present = {tmp.filePath("prueba.mp3"), tmp.filePath("prueba.flac")};
        jx::LibraryDb::removeMissing(pre, present);
        CHECK(jx::LibraryDb::query(jx::LibraryDb::View::All, pre, "", "artist", true).size() == 2, "elimina archivos borrados");
    }

    std::printf("\n[8] Controladores MIDI\n");
    {
        jx::Mixer mx(&eng, {&a, &b});
        jx::MidiManager midi({&a, &b}, &mx);
        midi.clearAll();
        midi.learn("A.volume");
        midi.injectMessage(0xB0, 7, 100);           // CC 7, canal 1
        CHECK(midi.learning().isEmpty() && midi.bindings().value("A.volume").toString().startsWith("CC 7"),
              "MIDI learn asigna CC 7 al fader A (%s)", qPrintable(midi.bindings().value("A.volume").toString()));
        midi.injectMessage(0xB0, 7, 0);
        CHECK(a.volume() == 0.0, "CC 7 = 0 baja el fader A");
        midi.injectMessage(0xB0, 7, 127);
        CHECK(a.volume() == 1.0, "CC 7 = 127 sube el fader A");
        midi.learn("B.play");
        midi.injectMessage(0x91, 36, 127);           // nota 36, canal 2
        midi.injectMessage(0x81, 36, 0);
        const bool before = b.playing();
        midi.injectMessage(0x91, 36, 127);
        CHECK(b.playing() != before, "nota 36 (canal 2) alterna play en B");
        midi.learn("xfader");
        midi.injectMessage(0xB0, 8, 30);            // este mensaje sólo asigna
        midi.injectMessage(0xB0, 8, 0);
        CHECK(mx.crossfader() == -1.0, "crossfader por MIDI a la izquierda");
        midi.injectMessage(0xB0, 8, 64);
        CHECK(std::abs(mx.crossfader()) < 0.02, "crossfader centrado");
        midi.learn("A.eqlow");
        midi.injectMessage(0xB0, 9, 30);
        midi.injectMessage(0xB0, 9, 0);
        CHECK(a.eqLow() == -1.0, "EQ graves A al mínimo (kill)");
        midi.injectMessage(0xB0, 9, 64);
        CHECK(a.eqLow() == 0.0, "EQ graves A al centro");
        CHECK(midi.saveMapping(tmp.filePath("mapeo.json")), "mapeo guardado en JSON");
        midi.clearAll();
        CHECK(midi.loadMapping(tmp.filePath("mapeo.json")) && midi.bindings().size() == 4, "mapeo recargado (%lld acciones)", static_cast<long long>(midi.bindings().size()));
    }

    std::printf("\n[9] Tonalidad\n");
    {
        // Progresiones con acordes de 3 notas + bajo, 2 s por acorde
        auto synth = [&](const std::vector<std::vector<int>>& chords, double secs) {
            const int n = static_cast<int>(secs * sr);
            std::vector<float> pcm(static_cast<size_t>(n) * 2, 0.f);
            const int per = static_cast<int>(2.0 * sr);
            for (int i = 0; i < n; ++i) {
                const auto& ch = chords[(i / per) % chords.size()];
                double v = 0;
                for (size_t k = 0; k < ch.size(); ++k) {
                    const double f = 440.0 * std::pow(2.0, (ch[k] - 69) / 12.0);
                    double tone = std::sin(2 * M_PI * f * i / sr) + 0.3 * std::sin(4 * M_PI * f * i / sr);
                    v += tone * (k == 0 ? 0.5 : 0.25);
                }
                pcm[2 * i] = pcm[2 * i + 1] = static_cast<float>(v * 0.3);
            }
            return pcm;
        };
        struct KCase { const char* name; const char* expect; std::vector<std::vector<int>> chords; };
        const std::vector<KCase> kc = {
            {"La menor (Am-F-C-G)", "8A", {{45, 69, 72, 76}, {41, 65, 69, 72}, {48, 67, 72, 76}, {43, 67, 71, 74}, {45, 69, 72, 76}}},
            {"Do mayor (C-F-G-C)", "8B", {{48, 60, 64, 67}, {41, 65, 69, 72}, {43, 67, 71, 74}, {48, 64, 67, 72}}},
            {"Mi menor (Em-C-D-Em)", "9A", {{40, 64, 67, 71}, {48, 64, 67, 72}, {50, 66, 69, 74}, {40, 64, 67, 71}, {47, 66, 71, 74}}},
            {"Sol mayor (G-C-D-G)", "9B", {{43, 67, 71, 74}, {48, 64, 67, 72}, {50, 66, 69, 74}, {43, 67, 71, 74}}},
            {"Re menor (Dm-Bb-C-A-Dm)", "7A", {{50, 62, 65, 69}, {46, 62, 65, 70}, {48, 64, 67, 72}, {45, 61, 64, 69}, {50, 62, 65, 69}}},
            {"Mi mayor (E-A-B-E)", "12B", {{40, 64, 68, 71}, {45, 64, 69, 73}, {47, 63, 66, 71}, {40, 64, 68, 71}}},
            {"Fa♯ menor (F#m-D-E-F#m)", "11A", {{42, 66, 69, 73}, {50, 66, 69, 74}, {52, 64, 68, 71}, {42, 66, 69, 73}}},
        };
        for (const KCase& c : kc) {
            const auto pcm = synth(c.chords, 40);
            const jx::KeyResult k = jx::detectKey(pcm.data(), static_cast<int64_t>(pcm.size() / 2), sr);
            CHECK(k.camelot() == c.expect, "%s → %s (%s, confianza %.2f)", c.name, qPrintable(k.camelot()), qPrintable(k.name()), k.confidence);
        }
        CHECK(jx::normalizeKeyToCamelot("Am") == "8A" && jx::normalizeKeyToCamelot("F#m") == "11A" &&
              jx::normalizeKeyToCamelot("Bb") == "6B" && jx::normalizeKeyToCamelot("1m") == "8A" &&
              jx::normalizeKeyToCamelot("C major") == "8B", "conversión de notaciones (Am, F#m, Bb, Open Key) a Camelot");
        CHECK(jx::keysCompatible("8A", "9A") && jx::keysCompatible("8A", "8B") && jx::keysCompatible("12B", "1B") &&
              !jx::keysCompatible("8A", "10A") && !jx::keysCompatible("8A", "9B"), "compatibilidad armónica en la rueda de Camelot");
        CHECK(jx::keyFromCamelot("8A").openKey() == "1m" && jx::keyFromCamelot("8B").openKey() == "1d", "notación Open Key");
    }

    std::printf("\n[10] Efectos\n");
    {
        b.stop();
        a.setVolume(1); a.setEqLow(0); a.setEqMid(0); a.setEqHigh(0); a.setFilter(0); a.setGain(0);
        eng.crossfader.store(0.f);
        if (!a.playing()) a.playPause();
        renderSecs(0.5);
        std::vector<float> dry; renderSecs(1.0, &dry);
        const double dryRms = rms(dry);
        for (int t = 1; t < jx::EffectUnit::Count; ++t) {
            a.setFxType(t); a.setFxWet(0.8); a.setFxBeats(t == jx::EffectUnit::Gate ? 0.5 : 1.0);
            renderSecs(0.3);
            std::vector<float> wet; renderSecs(1.0, &wet);
            bool finite = true; float mx = 0;
            for (float v : wet) { finite &= std::isfinite(v); mx = std::max(mx, std::abs(v)); }
            double diff = 0; const size_t m = std::min(wet.size(), dry.size());
            for (size_t i = 0; i < m; ++i) diff += std::abs(wet[i] - dry[i]);
            CHECK(finite && mx <= 0.98f && rms(wet) > 0.01 && diff / m > 0.002,
                  "%s: activo, estable (pico %.2f, RMS %.3f vs %.3f seco)", jx::EffectUnit::name(t), mx, rms(wet), dryRms);
        }
        // El eco deja cola al pausar el deck
        a.setFxType(jx::EffectUnit::Echo); a.setFxWet(0.8); a.setFxBeats(0.5);
        renderSecs(1.0);
        a.playPause();   // pausa
        renderSecs(0.05);
        std::vector<float> tail; renderSecs(0.4, &tail);
        CHECK(rms(tail) > 0.005, "eco: la cola sigue sonando tras pausar (RMS %.3f)", rms(tail));
        a.setFxType(0);
        renderSecs(0.5);
        std::vector<float> off; renderSecs(0.3, &off);
        CHECK(rms(off) < 0.001, "efecto apagado y deck en pausa: silencio");
    }

    std::printf("\n[11] Sampler\n");
    {
        if (a.playing()) a.playPause();
        if (b.playing()) b.playPause();
        a.setFxType(0); b.setFxType(0);
        renderSecs(0.5);
        jx::SamplerController smp(&eng);
        for (int i = 0; i < 8; ++i) { smp.resetSlot(i); smp.setMode(i, 0); }
        CHECK(smp.names().size() == 8 && smp.names()[0] == "BOCINA" && smp.names()[3] == "BOMBO", "8 sonidos incluidos (%s…)", qPrintable(smp.names().mid(0, 4).join(", ")));
        std::vector<float> c1; renderSecs(0.3, &c1);
        CHECK(rms(c1) < 0.001, "sampler en silencio sin disparar");
        smp.press(3);
        std::vector<float> c2; renderSecs(0.3, &c2);
        CHECK(rms(c2) > 0.05, "pad 4 (BOMBO) suena al dispararlo (RMS %.3f)", rms(c2));
        renderSecs(1.0);
        std::vector<float> c3; renderSecs(0.2, &c3);
        CHECK(rms(c3) < 0.001, "modo ONE: termina solo");
        smp.setMode(4, jx::Sampler::Loop);
        smp.press(4);
        renderSecs(2.0);                                  // más largo que la muestra (0.5 s)
        std::vector<float> c4; renderSecs(0.3, &c4);
        CHECK(rms(c4) > 0.01, "modo LOOP: sigue sonando tras el final de la muestra");
        smp.press(4);
        renderSecs(0.1);
        std::vector<float> c5; renderSecs(0.2, &c5);
        CHECK(rms(c5) < 0.001, "modo LOOP: otro toque lo detiene");
        smp.setMode(1, jx::Sampler::Hold);
        smp.press(1);
        renderSecs(0.3);
        smp.release(1);
        renderSecs(0.05);
        std::vector<float> c6; renderSecs(0.2, &c6);
        CHECK(rms(c6) < 0.001, "modo HOLD: se detiene al soltar");
        CHECK(smp.loadFile(2, tmp.filePath("t124.wav")) && smp.names()[2] == "T124", "cargar sonido propio en un pad (%s)", qPrintable(smp.names()[2]));
        smp.resetSlot(2);
    }

    std::printf("\n[12] Grabación\n");
    {
        jx::RecordingController rec(&eng, {&a, &b});
        rec.setFolder(tmp.filePath("grabaciones"));
        a.playPause();                                   // ya sonando: entra al inicio de la lista
        CHECK(rec.start() && rec.recording(), "grabación iniciada");
        renderSecs(3.0);
        QElapsedTimer w; w.start();
        while (rec.seconds() < 2.9 && w.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        rec.stop();
        a.playPause();
        QFile f(rec.lastFile());
        const bool opened = f.open(QIODevice::ReadOnly);
        const QByteArray hdr = f.read(44);
        const qint64 size = f.size();
        auto le32 = [&](int off) { return static_cast<uint32_t>(static_cast<uchar>(hdr[off]) | (static_cast<uchar>(hdr[off + 1]) << 8) |
                                                              (static_cast<uchar>(hdr[off + 2]) << 16) | (static_cast<uchar>(hdr[off + 3]) << 24)); };
        const double secs = opened ? le32(40) / (sr * 6.0) : 0;
        CHECK(opened && hdr.startsWith("RIFF") && le32(40) + 44 == size, "WAV válido de 24 bits (%lld bytes)", static_cast<long long>(size));
        CHECK(std::abs(secs - 3.0) < 0.1, "duración grabada %.2f s (3 s mezclados)", secs);
        f.seek(44 + static_cast<qint64>(sr * 6));
        const QByteArray pcm = f.read(6000);
        int nonzero = 0; for (char c : pcm) nonzero += c != 0;
        CHECK(nonzero > 1000, "la grabación contiene audio");
        const QString base = rec.lastFile().left(rec.lastFile().size() - 4);
        QFile txt(base + ".txt"); txt.open(QIODevice::ReadOnly);
        const QString list = QString::fromUtf8(txt.readAll());
        QFile cue(base + ".cue"); cue.open(QIODevice::ReadOnly);
        const QString cueText = QString::fromUtf8(cue.readAll());
        CHECK(list.contains("t124") && cueText.contains("TRACK 01") && cueText.contains("INDEX 01 00:00"),
              "lista de canciones (.txt) y hoja .cue generadas");
    }

    std::printf("\n[13] AAC / M4A (%s)\n", jx::platformDecoderName());
    {
        const QString m4a = QStringLiteral(JX_TEST_DATA_DIR) + "/prueba-aac.m4a";
        const jx::TrackTags tg = jx::readTags(m4a);
        CHECK(tg.title == "Tono de Prueba" && tg.artist == "Jocker-MX" && tg.album == "Pruebas" && tg.genre == "House",
              "etiquetas MP4: %s / %s / %s / %s", qPrintable(tg.title), qPrintable(tg.artist), qPrintable(tg.album), qPrintable(tg.genre));
        CHECK(std::abs(tg.duration - 6.0) < 0.1, "duración MP4 (mvhd): %.2f s", tg.duration);
        if (std::strlen(jx::platformDecoderName()) > 0) {
            QString err;
            auto t = jx::loadAndAnalyze(m4a, sr, &err);
            CHECK(t != nullptr, "decodifica AAC con %s (%s)", jx::platformDecoderName(), qPrintable(err));
            if (t) {
                CHECK(std::abs(t->durationSec() - 6.0) < 0.15, "duración decodificada %.2f s", t->durationSec());
                CHECK(std::abs(t->bpm - 124.0) < 0.5, "BPM de la pista AAC: %.2f", t->bpm);
                std::vector<float> v(t->pcm.begin(), t->pcm.end());
                CHECK(rms(v) > 0.05, "audio AAC con señal (RMS %.3f)", rms(v));
            }
        } else {
            std::printf("  (sin decodificador del sistema en esta compilación)\n");
        }
        std::vector<float> mono = {0.5f, -0.5f, 0.25f, 0.f};
        std::vector<float> st;
        CHECK(jx::convertToStereo(mono.data(), 4, 1, 48000, 48000, st) && st.size() == 8 && st[0] == st[1],
              "conversión mono → estéreo");
    }

    std::printf("\n[14] Stems (IA)\n");
    {
        // Bombo separado de la batería por DSP (no necesita el modelo): una «batería» de bombo + hi-hat
        writeStructuredWav(tmp.filePath("bateria.wav"), 124, 0.2, {{8, true, false, true}});
        if (a.playing()) a.playPause();
        if (b.playing()) b.playPause();
        QSettings().setValue("stems/auto", false);    // que nadie más separe esta pista mientras tanto
        a.load(tmp.filePath("bateria.wav"));
        CHECK(waitLoaded(a), "pista de batería cargada");
        const std::shared_ptr<jx::Track> bt = a.trackPtr();
        auto sd = std::make_shared<jx::StemData>();
        sd->frames = bt->frames;
        sd->stem[0].assign(size_t(bt->frames) * 2, 0);
        sd->stem[2].assign(size_t(bt->frames) * 2, 0);
        sd->stem[1].resize(size_t(bt->frames) * 2);
        for (size_t i = 0; i < sd->stem[1].size(); ++i)
            sd->stem[1][i] = int16_t(std::lround(std::clamp(bt->pcm[i], -1.f, 1.f) * 32767.f));   // toda la pista es batería
        jx::splitKick(*sd, bt->sampleRate);
        double kLow = 0, kAll = 0;
        for (size_t i = 0; i < sd->stem[3].size(); ++i) { const double k = sd->stem[3][i]; kAll += k * k; }
        for (size_t i = 0; i < sd->stem[1].size(); ++i) { const double d = sd->stem[1][i]; kLow += d * d; }
        CHECK(sd->stem[3].size() == sd->stem[1].size() && kAll > 0.4 * kLow, "bombo separado: %.0f %% de la energía de la batería", 100.0 * kAll / std::max(1.0, kLow));
        b.installTrack(bt, sd);
        bt->stems.store(sd.get());
        b.setVolume(1); b.setGain(0); b.setFxType(0); b.setPfl(false); eng.crossfader.store(0.f);
        a.setVolume(0);
        b.seekFraction(0.2);
        b.playPause();
        renderSecs(0.2);
        std::vector<float> all5; renderSecs(2.0, &all5);
        b.setStem(1, false);                           // sólo el bombo (la batería sin bombo apagada)
        renderSecs(0.1);
        std::vector<float> kickOnly; renderSecs(2.0, &kickOnly);
        b.setStem(1, true); b.setStem(4, false);       // batería sin bombo: caja/hi-hat
        renderSecs(0.1);
        std::vector<float> hatsOnly; renderSecs(2.0, &hatsOnly);
        b.setStem(4, true);
        renderSecs(0.1);
        std::vector<float> back5; renderSecs(2.0, &back5);
        b.playPause();
        const double zh = zeroCrossHz(hatsOnly, int(sr));
        auto lowShare = [&](const std::vector<float>& v) {   // fracción de la energía por debajo de 300 Hz
            jx::Biquad lp; lp.set(jx::Biquad::Type::LowPass, sr, 300.0, 0.7071, 0.0);
            double lo = 0, all = 0;
            for (size_t i = 0; i < v.size(); i += 2) { const double y = lp.process(v[i], 0); lo += y * y; all += double(v[i]) * v[i]; }
            return all > 0 ? lo / all : 0.0;
        };
        auto highEnergy = [&](const std::vector<float>& v) {   // energía por encima de 2 kHz (el hi-hat)
            jx::Biquad hp; hp.set(jx::Biquad::Type::HighPass, sr, 2000.0, 0.7071, 0.0);
            double e = 0;
            for (size_t i = 0; i < v.size(); i += 2) { const double y = hp.process(v[i], 0); e += y * y; }
            return e;
        };
        CHECK(rms(kickOnly) > 0.3 * rms(all5) && lowShare(kickOnly) > 0.95 && highEnergy(kickOnly) < 0.02 * highEnergy(all5),
              "sólo bombo: %.1f %% de graves y %.2f %% del hi-hat de la pista, RMS %.3f", 100 * lowShare(kickOnly),
              100 * highEnergy(kickOnly) / std::max(1e-12, highEnergy(all5)), rms(kickOnly));
        CHECK(rms(hatsOnly) > 0.01 && zh > 1500, "batería sin bombo: hi-hat (%.0f Hz, RMS %.3f)", zh, rms(hatsOnly));
        CHECK(std::abs(rms(back5) - rms(all5)) < rms(all5) * 0.1, "los 5 stems juntos suenan como la pista (RMS %.3f / %.3f)", rms(back5), rms(all5));
        b.acapella();
        CHECK(b.stemOn().size() == 5 && !b.stemOn()[4].toBool() && b.stemOn()[0].toBool(), "acapella también apaga el bombo");
        b.acapella();
        a.setVolume(1);
        bt->stems.store(nullptr);
        a.load(tmp.filePath("t124.wav"));
        b.load(tmp.filePath("t128.wav"));
        waitLoaded(a);
        waitLoaded(b);
        QSettings().remove("stems/auto");

        const QString modelPath = jx::StemModel::findModelFile();
        if (modelPath.isEmpty()) {
            std::printf("  (modelo jx-stems-4.bin no disponible: pruebas de stems omitidas)\n");
        } else {
            jx::StemModel m;
            QString err;
            CHECK(m.load(modelPath, &err) && m.count() == 4, "modelo cargado: %s", qPrintable(m.names().join(", ")));
            // Comparación numérica con la salida de TensorFlow (tests/data/stems-referencia.json)
            const int T = jx::StemModel::kT, F = jx::StemModel::kF;
            std::vector<float> x(static_cast<size_t>(T) * F * 2);
            for (int t = 0; t < T; ++t) for (int f = 0; f < F; ++f) for (int c = 0; c < 2; ++c)
                x[(static_cast<size_t>(t) * F + f) * 2 + c] = static_cast<float>(std::fabs(std::sin(0.37 * t + 0.011 * f * (c + 1))) * (1.5 - f / 1024.0) + 0.05);
            std::vector<std::vector<float>> out;
            QElapsedTimer tm; tm.start();
            m.run(x.data(), out, 2);
            const double secs = tm.elapsed() / 1000.0;
            QFile rf(QStringLiteral(JX_TEST_DATA_DIR) + "/stems-referencia.json");
            rf.open(QIODevice::ReadOnly);
            const QJsonObject ref = QJsonDocument::fromJson(rf.readAll()).object()["instruments"].toObject();
            double worst = 0;
            for (int i = 0; i < m.count(); ++i) {
                const QJsonObject r = ref[m.names()[i]].toObject();
                double mean = 0; for (float v : out[i]) mean += v; mean /= out[i].size();
                worst = std::max(worst, std::abs(mean - r["mean"].toDouble()) / (r["mean"].toDouble() + 1e-9));
                for (const auto& sv : r["samples"].toArray()) {
                    const QJsonArray a = sv.toArray();
                    const double got = out[i][(static_cast<size_t>(a[0].toInt()) * F + a[1].toInt()) * 2 + a[2].toInt()];
                    worst = std::max(worst, std::abs(got - a[3].toDouble()) / (std::abs(a[3].toDouble()) + 0.02));
                }
            }
            CHECK(worst < 0.03, "red U-Net igual a TensorFlow (desviación máx. %.4f; %.2f s por bloque de 11.9 s)", worst, secs);

            // Separación completa en un deck
            if (a.playing()) a.playPause();
            a.load(tmp.filePath("t124.wav"));
            CHECK(waitLoaded(a), "pista cargada para stems");
            a.prepareStems();
            CHECK(a.waitForStems(240000) && a.stemsState() == 2, "stems listos (%s)", qPrintable(a.stemsError()));
            a.setVolume(1); a.setGain(0); a.setFxType(0); eng.crossfader.store(0.f);
            a.seekFraction(0.3);
            a.playPause();
            renderSecs(0.3);
            std::vector<float> full; renderSecs(2.0, &full);
            a.setStem(1, false);                         // sin batería (ni bombo)
            a.setStem(4, false);
            renderSecs(0.2);
            std::vector<float> noDrums; renderSecs(2.0, &noDrums);
            a.setStem(1, true);
            a.setStem(4, true);
            a.acapella();                                // sólo voz
            renderSecs(0.2);
            std::vector<float> voc; renderSecs(2.0, &voc);
            a.acapella();                                // de nuevo todo
            renderSecs(0.2);
            std::vector<float> back; renderSecs(2.0, &back);
            bool finite = true; for (float v : noDrums) finite &= std::isfinite(v);
            CHECK(finite && rms(noDrums) < rms(full) * 0.5,
                  "quitar la batería (la pista de prueba es casi pura batería): RMS %.3f → %.3f", rms(full), rms(noDrums));
            CHECK(rms(voc) < rms(full) * 0.3, "acapella de una pista sin voz casi en silencio (RMS %.3f)", rms(voc));
            CHECK(std::abs(rms(back) - rms(full)) < rms(full) * 0.15, "con todos los stems vuelve el sonido original (RMS %.3f)", rms(back));
            a.playPause();
        }
    }


    std::printf("\n[15] Listas de reproducción\n");
    {
        const QString p1 = tmp.filePath("t124.wav"), p2 = tmp.filePath("t128.wav"), p3 = tmp.filePath("t95.wav");
        const qint64 id = jx::LibraryDb::createPlaylist("  Boda sábado ");
        CHECK(id > 0, "lista creada");
        jx::LibraryDb::addToPlaylist(id, {p2, p1});
        jx::LibraryDb::addToPlaylist(id, {p3});
        auto rows = jx::LibraryDb::query(jx::LibraryDb::View::Playlist, {}, {}, {}, true, 100, id);
        CHECK(rows.size() == 3 && rows[0].path == p2 && rows[1].path == p1 && rows[2].path == p3,
              "la lista conserva su orden (%d pistas)", int(rows.size()));
        auto pls = jx::LibraryDb::playlists();
        CHECK(pls.size() == 1 && pls[0].name == "Boda sábado" && pls[0].count == 3, "nombre y conteo (%s)",
              pls.isEmpty() ? "-" : qPrintable(pls[0].name));
        QStringList ps = jx::LibraryDb::playlistPaths(id);
        ps.move(2, 0);
        jx::LibraryDb::setPlaylistPaths(id, ps);
        CHECK(jx::LibraryDb::playlistPaths(id).first() == p3, "reordenar");
        auto f = jx::LibraryDb::query(jx::LibraryDb::View::Playlist, {}, "t128", {}, true, 100, id);
        CHECK(f.size() == 1 && f[0].path == p2, "buscar dentro de la lista");
        CHECK(jx::LibraryDb::renamePlaylist(id, "Boda") && jx::LibraryDb::playlists()[0].name == "Boda", "renombrar");
        jx::LibraryDb::deletePlaylist(id);
        CHECK(jx::LibraryDb::playlists().isEmpty() && jx::LibraryDb::playlistPaths(id).isEmpty(), "borrar la lista y sus pistas");
    }

    std::printf("\n[16] Automix\n");
    {
        CHECK(jx::tempoCompatible(124, 128) && !jx::tempoCompatible(124, 90) && jx::tempoCompatible(174, 87.5),
              "compatibilidad de tempo (±8 %%, medio tiempo)");
        const QString m1 = tmp.filePath("am1.wav"), m2 = tmp.filePath("am2.wav"), m3 = tmp.filePath("am3.wav");
        writeTestWav(m1, 124, 1.5, 32, 44100, 29.0);    // 1.5 s de silencio al principio y ~3 s al final
        writeTestWav(m2, 126, 0.2, 30);
        writeTestWav(m3, 90, 0.3, 16);                  // tempo incompatible: fundido sin sincronizar
        QString err;
        auto t1 = jx::loadAndAnalyze(m1, sr, &err);
        CHECK(t1 != nullptr, "pista de prueba analizada");
        if (t1) {
            const jx::MixPoints mp = jx::computeMixPoints(*t1, 16);
            const double beat = 60.0 / t1->bpm, fb = t1->firstBeat / sr;
            const double barPos = (mp.mixOut - fb) / beat / 4.0;
            CHECK(std::abs(mp.firstAudible - 1.5) < 0.05 && std::abs(mp.mixIn - 1.5) < 0.03,
                  "salta el silencio inicial y entra en el primer beat (%.3f s)", mp.mixIn);
            CHECK(mp.lastAudible > 28.9 && mp.lastAudible < 29.6, "ignora el silencio final (último sonido %.2f s)", mp.lastAudible);
            CHECK(mp.beatAligned && std::abs(barPos - std::round(barPos)) < 0.01, "la salida empieza en un compás (%.2f s)", mp.mixOut);
            CHECK(std::abs(mp.transition - 16 * beat) < 1e-6 && mp.mixOut + mp.transition <= mp.lastAudible + 0.01,
                  "transición de 16 beats que termina antes del silencio (%.2f s)", mp.transition);
        }

        jx::Mixer mx(&eng, {&a, &b});
        if (a.playing()) a.pause();
        if (b.playing()) b.pause();
        jx::AutomixController am(&a, &b, &mx);
        am.clear();
        am.setTransitionBeats(8);
        am.setBassSwap(true);
        am.setTempoReturn(false);
        am.setRepeat(false);
        am.add({m1, m2, m3});
        CHECK(am.queue().count() == 3, "tres pistas en la cola");
        am.setEnabled(true);

        double simT = 0, mix1At = -1, mix2At = -1, aPosAtMix = -1, maxPhaseErr = 0, bpmDiff = 1e9;
        bool sawBassKill = false, mix2Synced = true, endedOk = false;
        int finishedMixes = 0;
        bool prevMixing = false;
        double xfAfter1 = 0, eqAfter1 = 1, aPausedAfter1 = 0;
        QElapsedTimer wall; wall.start();
        while (simT < 90 && wall.elapsed() < 120000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
            // La carga real tarda en tiempo de reloj; la simulación avanza más rápido que el tiempo real.
            if (a.loading() || b.loading()) { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); continue; }
            am.step();
            renderSecs(0.025);
            simT += 0.025;
            if (am.mixing() && !prevMixing) {
                if (mix1At < 0) { mix1At = simT; aPosAtMix = a.position(); }
                else if (mix2At < 0) { mix2At = simT; mix2Synced = am.nextSynced(); }
            }
            if (am.mixing() && mix2At < 0 && am.mixProgress() > 0.2 && am.mixProgress() < 0.8 && b.playing()) {
                double d = std::abs(a.beatPhase() - b.beatPhase());
                d = std::min(d, 1.0 - d);
                if (am.mixProgress() > 0.3) maxPhaseErr = std::max(maxPhaseErr, d);
                bpmDiff = std::abs(a.bpm() - b.bpm());
                if (am.mixProgress() < 0.4 && b.eqLow() < -0.99) sawBassKill = true;
            }
            if (!am.mixing() && prevMixing) {
                ++finishedMixes;
                if (finishedMixes == 1) { xfAfter1 = mx.crossfader(); eqAfter1 = std::abs(a.eqLow()) + std::abs(b.eqLow()); aPausedAfter1 = a.playing() ? 0 : 1; }
            }
            prevMixing = am.mixing();
            if (qEnvironmentVariableIsSet("JX_AM_DEBUG") && int(simT * 40) % 40 == 0)
                std::printf("    t=%.1f %s act=%d A=%.2f(%d) B=%.2f(%d) xf=%.2f\n", simT, qPrintable(am.status()), am.activeDeck(),
                            a.position(), a.playing(), b.position(), b.playing(), mx.crossfader());
            if (am.status() == QStringLiteral("Fin de la cola")) { endedOk = true; break; }
        }
        CHECK(mix1At > 0 && t1, "empezó la primera mezcla a los %.1f s", mix1At);
        if (t1 && mix1At > 0) {
            const jx::MixPoints mp = jx::computeMixPoints(*t1, 8);
            CHECK(std::abs(aPosAtMix - mp.mixOut) < 0.1, "sale en su punto de mezcla (%.2f s, previsto %.2f s)", aPosAtMix, mp.mixOut);
        }
        CHECK(bpmDiff < 0.05, "tempo igualado durante la mezcla (diferencia %.3f BPM)", bpmDiff);
        CHECK(maxPhaseErr < 0.03, "beats en fase durante la mezcla (error máx. %.1f %% de beat)", maxPhaseErr * 100);
        CHECK(sawBassKill, "graves del deck entrante cortados al inicio");
        CHECK(finishedMixes >= 1 && xfAfter1 > 0.99 && eqAfter1 < 1e-6 && aPausedAfter1 == 1,
              "al terminar: crossfader en B, EQ restaurado y deck A en pausa");
        CHECK(mix2At > mix1At && !mix2Synced, "segunda mezcla sin sincronizar (90 BPM es incompatible)");
        CHECK(endedOk && am.queue().count() == 0, "la cola se reprodujo completa (%.0f s simulados)", simT);
        am.setEnabled(false);
        a.pause(); b.pause();
    }


    std::printf("\n[17] Estructura de la pista\n");
    {
        // intro (bombo+hats) 16 · cuerpo (todo) 32 · break (hats) 8 · drop (todo) 16 · outro (bombo+hats) 16 compases
        const std::vector<Part> song = {{16, true, false, true}, {32, true, true, true}, {8, false, false, true},
                                        {16, true, true, true}, {16, true, false, true}};
        const QString sp = tmp.filePath("estructura.wav");
        writeStructuredWav(sp, 126, 0.25, song);
        QString err;
        auto st = jx::loadAndAnalyze(sp, sr, &err);
        CHECK(st && std::abs(st->bpm - 126) < 0.2, "pista estructurada analizada (%.2f BPM)", st ? st->bpm : 0.0);
        CHECK(st && !st->hasFluidGrid(), "con un break sin bombo sigue siendo de tempo fijo (sin Fluid BeatGrid)");
        if (st) {
            const auto secs = jx::analyzeStructure(*st);
            QStringList names;
            for (const auto& x : secs) names << QStringLiteral("%1(%2)").arg(jx::Section::name(x.kind)).arg(x.bars);
            const bool kindsOk = secs.size() == 5 && secs[0].kind == jx::Section::Intro && secs[1].kind == jx::Section::Body &&
                                 secs[2].kind == jx::Section::Break && secs[3].kind == jx::Section::Drop && secs[4].kind == jx::Section::Outro;
            CHECK(kindsOk, "secciones detectadas: %s", qPrintable(names.join(" · ")));
            if (kindsOk) {
                const double bar = 4 * 60.0 / st->bpm;
                const int expect[] = {16, 48, 56, 72};
                double worst = 0;
                for (int i = 0; i < 4; ++i) worst = std::max(worst, std::abs(secs[i + 1].start - (0.25 + expect[i] * bar)));
                CHECK(worst < 0.05, "límites en el compás exacto (error máx. %.0f ms)", worst * 1000);
            }
            // Una pista sin cambios no se inventa secciones
            auto flat = jx::loadAndAnalyze(tmp.filePath("t128.wav"), sr, &err);
            const auto fs = flat ? jx::analyzeStructure(*flat) : std::vector<jx::Section>{};
            CHECK(fs.size() == 1 && fs[0].kind == jx::Section::Body, "pista uniforme: una sola sección (%d)", int(fs.size()));

            // Plan de transición: outro de A (16 compases) sobre intro de B (16 compases) → el cuerpo de B entra al acabar A.
            const QString sp2 = tmp.filePath("estructura2.wav");
            writeStructuredWav(sp2, 124, 0.4, {{8, true, false, true}, {24, true, true, true}, {8, true, false, true}});
            auto st2 = jx::loadAndAnalyze(sp2, sr, &err);
            if (st2) {
                const jx::MixPoints po = jx::computeMixPoints(*st, 0), pi = jx::computeMixPoints(*st2, 0);
                const auto s2 = jx::analyzeStructure(*st2);
                const jx::TransitionPlan plan = jx::planTransition(*st, po, *st2, pi, 0, true);
                const double introEnd2 = s2.empty() ? -1 : s2[0].end;
                const double outroEnd = secs.back().start + 16 * 4 * 60.0 / st->bpm;
                CHECK(plan.structural && plan.beats == 32, "mezcla por estructura de %d beats (%s)", plan.beats, qPrintable(plan.describe));
                CHECK(std::abs(plan.outStart + plan.length - outroEnd) < 0.05, "la mezcla termina al final de la outro");
                CHECK(std::abs(plan.inStart + plan.beats * 60.0 / st2->bpm - introEnd2) < 0.05,
                      "el cuerpo de la nueva entra justo al terminar la mezcla");
                const jx::TransitionPlan fixed = jx::planTransition(*st, po, *st2, pi, 8, true);
                CHECK(!fixed.structural, "con duración fija se respetan los puntos fijos");
                const jx::TransitionPlan unsynced = jx::planTransition(*st, po, *st2, pi, 0, false);
                CHECK(!unsynced.structural, "sin sincronía no se usa la estructura");

                // De extremo a extremo con el Automix en modo automático
                if (a.playing()) a.pause();
                if (b.playing()) b.pause();
                jx::Mixer mx2(&eng, {&a, &b});
                mx2.setCrossfader(-1);
                jx::AutomixController am2(&a, &b, &mx2);
                am2.clear();
                am2.setTransitionBeats(0);
                am2.setTempoReturn(false);
                am2.setRepeat(false);
                am2.add({sp, sp2});
                am2.setEnabled(true);
                bool jumped = false, wasMixing = false;
                double startPos = -1, bAtEnd = -1;
                QString planTxt;
                QElapsedTimer wall; wall.start();
                for (double sim = 0; sim < 60 && wall.elapsed() < 120000;) {
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
                    if (a.loading() || b.loading()) { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); continue; }
                    am2.step();
                    if (!jumped && am2.activeDeck() == 0 && !am2.planText().isEmpty() && a.playing()) {
                        planTxt = am2.planText();
                        a.seekSeconds(plan.outStart - 4.0);      // adelantar hasta poco antes de la mezcla
                        jumped = true;
                    }
                    renderSecs(0.025);
                    sim += 0.025;
                    if (am2.mixing() && !wasMixing) startPos = a.position();
                    if (!am2.mixing() && wasMixing) { bAtEnd = b.position(); break; }
                    wasMixing = am2.mixing();
                }
                am2.setEnabled(false);
                a.pause(); b.pause();
                CHECK(planTxt.contains("outro → intro"), "el Automix anuncia la mezcla «%s»", qPrintable(planTxt));
                CHECK(std::abs(startPos - plan.outStart) < 0.1, "empieza en la outro planeada (%.2f s, previsto %.2f s)", startPos, plan.outStart);
                CHECK(std::abs(bAtEnd - introEnd2) < 0.15, "al terminar, la nueva está en su cuerpo (%.2f s, previsto %.2f s)", bAtEnd, introEnd2);

                // Estilos de transición: corte, eco y filtro
                struct StyleRun { double aAtCut = -1, bAtCut = -1, maxWet = 0, maxFilt = 0, xfAtTail = 9;
                                  bool restored = false, finished = false; QString plan; };
                auto runStyle = [&](int style) {
                    StyleRun r;
                    if (a.playing()) a.pause();
                    if (b.playing()) b.pause();
                    a.setFxType(0); a.setFxWet(0.5); a.setFilter(0); b.setFilter(0);
                    jx::Mixer mx3(&eng, {&a, &b});
                    mx3.setCrossfader(-1);
                    jx::AutomixController am3(&a, &b, &mx3);
                    am3.clear(); am3.setTransitionBeats(0); am3.setStyle(style);
                    am3.setTempoReturn(false); am3.setRepeat(false);
                    am3.add({sp, sp2});
                    am3.setEnabled(true);
                    bool jumpedS = false, mixingPrev = false, bWasPlaying = false;
                    QElapsedTimer w; w.start();
                    for (double sim = 0; sim < 60 && w.elapsed() < 120000;) {
                        QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
                        if (a.loading() || b.loading()) { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); continue; }
                        am3.step();
                        if (!jumpedS && am3.activeDeck() == 0 && !am3.planText().isEmpty() && a.playing()) {
                            r.plan = am3.planText();
                            a.seekSeconds(plan.outStart - 4.0);
                            jumpedS = true;
                        }
                        renderSecs(0.025);
                        sim += 0.025;
                        if (b.playing() && !bWasPlaying) { r.aAtCut = a.position(); r.bAtCut = b.position(); }
                        if (am3.mixing()) {
                            r.maxWet = std::max(r.maxWet, a.fxType() == 1 ? a.fxWet() : 0.0);
                            r.maxFilt = std::max(r.maxFilt, a.filter());
                            if (b.playing() && !a.playing() && r.xfAtTail > 1) r.xfAtTail = mx3.crossfader();
                        }
                        bWasPlaying = b.playing();
                        if (!am3.mixing() && (mixingPrev || (jumpedS && am3.activeDeck() == 1))) {
                            r.finished = true;
                            r.restored = a.fxType() == 0 && std::abs(a.fxWet() - 0.5) < 1e-6 && std::abs(a.filter()) < 1e-6 &&
                                         std::abs(b.filter()) < 1e-6 && mx3.crossfader() > 0.99 && !a.playing();
                            break;
                        }
                        mixingPrev = am3.mixing();
                    }
                    am3.setEnabled(false);
                    a.pause(); b.pause();
                    return r;
                };
                const double cutAt = plan.outStart + plan.length;
                const StyleRun rc = runStyle(jx::AutomixController::StyleCut);
                CHECK(rc.plan.startsWith("Corte"), "estilo corte anunciado («%s»)", qPrintable(rc.plan));
                CHECK(std::abs(rc.aAtCut - cutAt) < 0.1 && std::abs(rc.bAtCut - introEnd2) < 0.1,
                      "corte: la nueva entra en su cuerpo justo al final de la outro (A %.2f/%.2f s, B %.2f/%.2f s)",
                      rc.aAtCut, cutAt, rc.bAtCut, introEnd2);
                CHECK(rc.finished && rc.restored, "corte: crossfader en B y deck A en pausa");
                const StyleRun re = runStyle(jx::AutomixController::StyleEcho);
                const double bar1 = 4 * 60.0 / st->bpm;
                CHECK(re.maxWet > 0.5, "eco: repeticiones en el deck que sale (mezcla de eco %.0f %%)", re.maxWet * 100);
                CHECK(std::abs(re.aAtCut - cutAt) < 0.1 && std::abs(re.bAtCut - introEnd2) < 0.1,
                      "eco: el corte cae al final de la outro (A %.2f s, previsto %.2f s; eco desde %.2f s)", re.aAtCut, cutAt, cutAt - bar1);
                CHECK(std::abs(re.xfAtTail) < 0.2, "eco: la cola del eco se oye tras el corte (crossfader %.2f)", re.xfAtTail);
                CHECK(re.finished && re.restored, "eco: efecto, mezcla y crossfader restaurados al terminar");
                const StyleRun rf = runStyle(jx::AutomixController::StyleFilter);
                CHECK(rf.maxFilt > 0.6, "filtro: el deck que sale se va a paso alto (%.2f)", rf.maxFilt);
                CHECK(rf.finished && rf.restored, "filtro: filtros restaurados al terminar");
            }
            // El deck expone las secciones a la interfaz y salta a ellas
            a.load(sp);
            CHECK(waitLoaded(a) && a.sections().size() == 5, "el deck publica %d secciones", int(a.sections().size()));
            a.jumpToSection(3);
            renderSecs(0.05);
            a.tick();
            CHECK(a.sectionIndex() == 3, "saltar al drop (sección %d)", a.sectionIndex());
        }
    }


    std::printf("\n[18] Programador de eventos\n");
    {
        if (a.playing()) a.pause();
        if (b.playing()) b.pause();
        QSettings().remove("scheduler/events");
        jx::Mixer mxs(&eng, {&a, &b});
        jx::AutomixController ams(&a, &b, &mxs);
        ams.clear();
        const qint64 pl = jx::LibraryDb::createPlaylist("Cena");
        jx::LibraryDb::setPlaylistPaths(pl, {tmp.filePath("t124.wav"), tmp.filePath("t128.wav")});
        QDateTime fake(QDate(2026, 12, 31), QTime(21, 59, 30));
        int firedCount = 0;
        {
            jx::EventScheduler sc(&ams, &a, &b, &mxs, nullptr);
            sc.setClock([&]() { return fake; });
            QObject::connect(&sc, &jx::EventScheduler::fired, [&](const QString&) { ++firedCount; });
            const int i = sc.addEvent();
            CHECK(sc.setEventTime(i, "22:00") && !sc.setEventTime(i, "25:99"), "hora válida aceptada y hora inválida rechazada");
            sc.setEventAction(i, jx::EventScheduler::PlayPlaylist);
            sc.setEventParam(i, pl);
            CHECK(sc.nextText().contains("22:00") && sc.nextText().contains("Cena"), "próximo evento: %s", qPrintable(sc.nextText()));
            sc.check();
            CHECK(firedCount == 0 && !ams.enabled(), "no se dispara antes de su hora");
            fake = QDateTime(QDate(2026, 12, 31), QTime(22, 0, 4));
            sc.check();
            CHECK(firedCount == 1 && ams.enabled() && ams.queue().count() == 1 && (a.loading() || b.loading()),
                  "a las 22:00 pone la lista «Cena» en el Automix (la primera ya se está cargando)");
            sc.check();
            CHECK(firedCount == 1, "no se repite en el mismo día");
            ams.setEnabled(false);
            ams.clear();
            fake = QDateTime(QDate(2027, 1, 1), QTime(22, 0, 40));
            sc.check();
            CHECK(firedCount == 2 && ams.enabled(), "se repite al día siguiente");
            ams.setEnabled(false);
            // Un evento de una sola vez se desactiva solo; uno desactivado no se dispara.
            const int j = sc.addEvent();
            sc.setEventTime(j, "23:15");
            sc.setEventAction(j, jx::EventScheduler::AutomixOn);
            sc.setEventOnce(j, true);
            const int k = sc.addEvent();
            sc.setEventTime(k, "23:15");
            sc.setEventAction(k, jx::EventScheduler::MixNow);
            sc.setEventEnabled(k, false);
            fake = QDateTime(QDate(2027, 1, 1), QTime(23, 15, 1));
            sc.check();
            CHECK(firedCount == 3 && ams.enabled() && !sc.list()[j].enabled, "evento de una sola vez: se dispara y se desactiva");
            ams.setEnabled(false);
            // Un evento perdido (app cerrada) no se dispara horas después.
            fake = QDateTime(QDate(2027, 1, 2), QTime(23, 59, 0));
            sc.check();
            CHECK(firedCount == 3, "un evento perdido no se dispara tarde");
        }
        {
            jx::EventScheduler sc2(&ams, &a, &b, &mxs, nullptr);
            CHECK(sc2.list().size() == 3 && sc2.list()[0].time == QTime(22, 0) && sc2.list()[0].param == pl,
                  "los eventos se guardan y se recuperan (%d)", int(sc2.list().size()));
            // Bajar volumen y parar
            a.load(tmp.filePath("t124.wav"));
            waitLoaded(a);
            a.play();
            mxs.setMasterVolume(0.8);
            const int f = sc2.addEvent();
            sc2.setEventAction(f, jx::EventScheduler::FadeOutStop);
            sc2.setEventParam(f, 1);
            sc2.runNow(f);
            CHECK(sc2.fading(), "fundido en marcha");
            QElapsedTimer w; w.start();
            double minVol = 1;
            while (sc2.fading() && w.elapsed() < 5000) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                if (sc2.fading()) minVol = std::min(minVol, mxs.masterVolume());
            }
            CHECK(!sc2.fading() && minVol < 0.05 && !a.playing() && std::abs(mxs.masterVolume() - 0.8) < 1e-6,
                  "baja el volumen hasta silencio, para los decks y deja el volumen como estaba (mín. %.2f)", minVol);
        }
        QSettings().remove("scheduler/events");
        jx::LibraryDb::deletePlaylist(pl);
    }


    std::printf("\n[19] Karaoke\n");
    {
        // --- CD+G sintético
        QByteArray cdg;
        cdgPacket(cdg, 0, 30, {0, 0, 60, 0, 3, 48});                        // colores: 0 negro, 1 rojo, 2 verde
        cdgPacket(cdg, 1, 1, {0});                                            // borrar pantalla con color 0
        cdgPacket(cdg, 150, 6, {0, 1, 1, 1, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F});
        cdgPacket(cdg, 210, 38, {0, 1, 1, 1, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F});
        cdgPacket(cdg, 240, 2, {2});                                          // borde verde
        cdgPacket(cdg, 255, 6, {0, 1, 2, 2, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F, 0x3F});
        cdgPacket(cdg, 270, 20, {0, 0x20, 0});                                // desplazar 6 px a la izquierda
        cdgPacket(cdg, 299, 0, {});
        jx::CdgPlayer cp;
        CHECK(cp.loadData(cdg) && std::abs(cp.duration() - 1.0) < 1e-9, "CD+G cargado (%.2f s)", cp.duration());
        cp.frameAt(0.4);
        CHECK(cp.colorIndexAt(6, 12) == 0, "antes del bloque la pantalla está vacía");
        const QImage& im = cp.frameAt(0.6);
        CHECK(cp.colorIndexAt(6, 12) == 1 && cp.colorIndexAt(11, 23) == 1 && cp.colorIndexAt(12, 12) == 0 &&
              im.pixel(8, 15) == qRgb(255, 0, 0), "bloque de 6×12 dibujado en rojo en su sitio");
        cp.frameAt(0.75);
        CHECK(cp.colorIndexAt(6, 12) == 0, "bloque XOR lo borra");
        cp.frameAt(0.85);
        CHECK(cp.colorIndexAt(0, 0) == 2 && cp.borderColor() == qRgb(0, 255, 0) && cp.colorIndexAt(150, 100) == 0,
              "borde verde sin tocar el centro");
        cp.frameAt(0.95);
        CHECK(cp.colorIndexAt(6, 24) == 1 && cp.colorIndexAt(12, 24) == 0, "desplazamiento a la izquierda de 6 px");
        cp.frameAt(0.6);
        CHECK(cp.colorIndexAt(6, 12) == 1 && cp.colorIndexAt(0, 0) == 0, "retroceder vuelve a dibujar el estado correcto");

        // --- Letras LRC (con desfase, marcas repetidas y tiempos por palabra)
        jx::Lyrics ly;
        ly.parse("[ti:Cielito]\n[ar:Trad]\n[offset:500]\n[00:01.00]Uno\n[00:03.00][00:09.00]Coro repetido\n"
                 "[00:05.50]<00:05.50>Ay <00:06.00>ay <00:06.50>ay\nlínea sin tiempo\n");
        CHECK(ly.lines().size() == 4 && ly.title() == "Cielito" && ly.artist() == "Trad", "LRC: 4 líneas y etiquetas");
        CHECK(ly.lineAt(0.2) == -1 && ly.lineAt(3.0) == 1 && ly.lines()[1].text == "Coro repetido" && ly.lineAt(9.0) == 3,
              "LRC: línea correcta en cada momento (desfase de 0,5 s aplicado)");
        const double pw = ly.progressAt(5.75, 2);
        CHECK(pw > 0.45 && pw < 0.55, "LRC: avance por palabra (%.2f)", pw);
        const double pl = ly.progressAt(1.5, 0);
        CHECK(pl > 0.2 && pl < 0.8, "LRC: barrido proporcional sin tiempos por palabra (%.2f)", pl);

        // --- El deck encuentra los archivos de karaoke junto al audio
        const QString kw = tmp.filePath("karaoke.wav");
        writeTestWav(kw, 120, 0.5, 10);
        { QFile f(tmp.filePath("karaoke.lrc")); f.open(QIODevice::WriteOnly);
          f.write("[00:01.00]Primera\n[00:02.50]Segunda línea\n[00:06.00]Tercera\n"); }
        { QFile f(tmp.filePath("karaoke.CDG")); f.open(QIODevice::WriteOnly); f.write(cdg); }
        CHECK(jx::KaraokeController::hasKaraokeFiles(kw) && !jx::KaraokeController::hasKaraokeFiles(tmp.filePath("t124.wav")),
              "detecta qué canciones tienen karaoke");
        if (a.playing()) a.pause();
        a.load(kw);
        CHECK(waitLoaded(a) && a.hasCdg() && a.hasLyrics() && a.lyricsLines().size() == 3, "el deck carga .CDG y .lrc del mismo nombre");
        a.seekSeconds(3.0);
        renderSecs(0.05);
        a.tick();
        CHECK(a.lyricLine() == 1 && a.lyricProgress() > 0.1, "línea actual de la letra en el deck (%d, %.2f)", a.lyricLine(), a.lyricProgress());
        a.seekSeconds(0.6);
        renderSecs(0.02);
        const QImage fr = a.cdgFrame();
        CHECK(!fr.isNull() && fr.pixel(8, 15) == qRgb(255, 0, 0), "cuadro CD+G sincronizado con la posición del deck");

        // --- Cambio de tono (semitonos) con el motor real
        const QString sine = tmp.filePath("la440.wav");
        writeSineWav(sine, 440.0, 6.0);
        if (b.playing()) b.pause();
        b.load(sine);
        waitLoaded(b);
        b.setVolume(1.0);
        b.setKeyShift(5);
        CHECK(b.keyShift() == 5, "tono +5 semitonos");
        b.setKeyShift(9);
        CHECK(b.keyShift() == 6, "el tono se limita a ±6");
        b.setKeyShift(5);
        b.seekSeconds(0.5);
        b.play();
        renderSecs(0.6);
        std::vector<float> cap;
        renderSecs(1.0, &cap);
        b.pause();
        const double hz = zeroCrossHz(cap, sr), expect = 440.0 * std::pow(2.0, 5 / 12.0);
        CHECK(std::abs(hz - expect) / expect < 0.02, "suena %.1f Hz (esperado %.1f Hz)", hz, expect);
        b.load(sine);
        waitLoaded(b);
        CHECK(b.keyShift() == 0, "al cargar otra pista el tono vuelve a 0");

        // --- Rotación de cantantes
        QSettings().remove("karaoke/singers");
        jx::Mixer mxk(&eng, {&a, &b});
        a.pause(); b.pause();
        jx::KaraokeController kc(&a, &b, &mxk);
        kc.setAutoPlay(true);
        kc.addSinger("Ana", kw, -2);
        kc.addSinger("Luis", tmp.filePath("t124.wav"), 1);
        CHECK(kc.count() == 2 && kc.singers()[0].toMap().value("karaoke").toBool(), "dos cantantes en la rotación");
        CHECK(kc.startNext() && kc.currentName() == "Ana", "turno de Ana");
        const int dk = kc.karaokeDeck();
        jx::DeckController& kd = dk == 0 ? a : b;
        QElapsedTimer wk; wk.start();
        while ((kd.loading() || !kd.playing()) && wk.elapsed() < 10000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        renderSecs(0.05);   // aplicar en el motor la posición pedida
        CHECK(kd.playing() && kd.keyShift() == -2 && kd.position() < 0.5 && kd.hasCdg(),
              "su canción suena desde el principio, en su tono (-2) y con gráficos (%d, %d, %.2f s, %d)",
              kd.playing(), kd.keyShift(), kd.position(), kd.hasCdg());
        CHECK(std::abs(mxk.crossfader() - (dk == 0 ? -1.0 : 1.0)) < 1e-9, "crossfader hacia el deck del karaoke");
        CHECK(kc.startNext() && kc.currentName() == "Luis" && kc.karaokeDeck() == 1 - dk, "el siguiente va al otro deck sin cortar a Ana");
        CHECK(!kc.startNext(), "sin más cantantes");
        {
            jx::KaraokeController kc2(&a, &b, &mxk);
            CHECK(kc2.count() == 0 && kc2.autoPlay(), "la rotación y las opciones se guardan");
        }

        // --- Karaoke MIDI (.kar): lectura, letra y sintetizador
        {
            auto vlq = [](uint32_t v) {
                QByteArray out(1, char(v & 0x7F));
                while (v >>= 7) out.prepend(char(0x80 | (v & 0x7F)));
                return out;
            };
            auto meta = [&](uint32_t dt, uint8_t type, const QByteArray& d) { return vlq(dt) + char(0xFF) + char(type) + vlq(d.size()) + d; };
            auto midi = [&](uint32_t dt, uint8_t st, uint8_t a, int b = -1) {
                QByteArray e = vlq(dt) + char(st) + char(a);
                if (b >= 0) e += char(b);
                return e;
            };
            auto chunk = [](const QByteArray& id, const QByteArray& body) {
                QByteArray c = id;
                const uint32_t n = uint32_t(body.size());
                c += char(n >> 24); c += char(n >> 16); c += char(n >> 8); c += char(n);
                return c + body;
            };
            // 480 ticks por negra; 120 BPM y a partir de 1 s, 60 BPM
            QByteArray t0 = meta(0, 0x51, QByteArray("\x07\xA1\x20", 3)) + meta(960, 0x51, QByteArray("\x0F\x42\x40", 3)) + meta(0, 0x2F, {});
            QByteArray words = meta(0, 0x03, "Words") + meta(0, 0x01, "@KMIDI KARAOKE FILE") + meta(0, 0x01, "@TMi canci\xf3n") +
                               meta(0, 0x01, "@TJocker") + meta(240, 0x01, "\\Hola ") + meta(240, 0x01, "mun") + meta(240, 0x01, "do") +
                               meta(240, 0x01, "/Se") + meta(240, 0x01, "gun") + meta(480, 0x01, "da") + meta(0, 0x2F, {});
            QByteArray notes = midi(0, 0xC0, 73) + midi(0, 0x90, 69, 110) + midi(960, 0x80, 69, 0) +   // flauta La 440 durante 1 s
                               midi(0, 0x99, 36, 120) + midi(240, 0x89, 36, 0) +                      // bombo en el segundo 1
                               midi(0, 0xB0, 64, 127) + midi(0, 0x90, 72, 90) + midi(240, 0x80, 72, 0) + // con pedal: se sostiene
                               midi(480, 0xB0, 64, 0) + meta(0, 0x2F, {});
            const QByteArray smf = chunk("MThd", QByteArray("\x00\x01\x00\x03\x01\xE0", 6)) + chunk("MTrk", t0) + chunk("MTrk", words) + chunk("MTrk", notes);
            jx::MidiFile mf;
            QString merr;
            CHECK(mf.parse(smf, &merr) && mf.noteCount() == 3, "lee un MIDI de 3 pistas (%d notas) %s", mf.noteCount(), qPrintable(merr));
            CHECK(mf.title() == QString::fromUtf8("Mi canción") && mf.artist() == "Jocker", "título y artista de las etiquetas @T (Latin-1)");
            // Cambio de tempo: el último evento (tick 960+240+240+480=1920) cae en 1 s + 960/480 s = 3 s
            CHECK(std::abs(mf.duration() - 3.0) < 0.01, "mapa de tempo: duración %.3f s (esperado 3 s)", mf.duration());
            const QVector<jx::LrcLine> ly = mf.lyrics();
            CHECK(ly.size() == 2 && ly[0].text == "Hola mundo" && ly[1].text == "Segunda" && std::abs(ly[0].time - 0.25) < 0.01 &&
                      ly[0].words.size() == 3 && ly[0].words[1].second == 5 && std::abs(ly[1].time - 1.0) < 0.01,
                  "letra del .kar: 2 líneas, sílabas con tiempo («%s» %.2f s / «%s» %.2f s)",
                  qPrintable(ly.value(0).text), ly.value(0).time, qPrintable(ly.value(1).text), ly.value(1).time);
            jx::Lyrics lyr;
            lyr.setLines(ly);
            CHECK(lyr.lineAt(0.6) == 0 && lyr.progressAt(0.55, 0) > 0.45 && lyr.progressAt(0.55, 0) < 0.85 && lyr.lineAt(1.2) == 1,
                  "barrido por sílaba (%.2f)", lyr.progressAt(0.55, 0));
            QElapsedTimer rt; rt.start();
            const std::vector<float> pcm = mf.render(48000);
            CHECK(pcm.size() / 2 >= size_t(3.0 * 48000), "sintetiza %.1f s en %lld ms", pcm.size() / 2 / 48000.0, (long long)rt.elapsed());
            const std::vector<float> seg(pcm.begin() + 2 * 9600, pcm.begin() + 2 * 43200);   // 0,2 … 0,9 s
            const double fh = zeroCrossHz(seg, 48000);
            CHECK(std::abs(fh - 440) < 6, "la flauta suena en La 440 (%.1f Hz)", fh);
            auto rms = [&](double a, double b) {
                double e = 0; size_t n = 0;
                for (size_t i = size_t(a * 48000) * 2; i < size_t(b * 48000) * 2 && i < pcm.size(); ++i, ++n) e += pcm[i] * pcm[i];
                return std::sqrt(e / std::max<size_t>(1, n));
            };
            CHECK(rms(1.0, 1.15) > 0.05, "el bombo del canal 10 suena (%.3f)", rms(1.0, 1.15));
            CHECK(rms(1.9, 2.4) > 0.01 && rms(3.4, 3.9) < rms(1.9, 2.4) * 0.2,
                  "el pedal sostiene la nota hasta soltarlo (%.3f → %.4f)", rms(1.9, 2.4), rms(3.4, 3.9));
            float peak = 0;
            for (float x : pcm) peak = std::max(peak, std::abs(x));
            CHECK(peak > 0.8f && peak <= 0.9f, "nivel final sin saturar (pico %.2f)", peak);
            CHECK(!mf.parse("basura") && !mf.parse(QByteArray("MThd\x00\x00\x00\x06\x00\x01\x00\x05\x00\x00", 14)), "archivos dañados: rechazados");
            QByteArray cut = smf.left(smf.size() - 7);   // truncado: no se cuelga ni lee de más
            jx::MidiFile mcut;
            mcut.parse(cut);
            CHECK(true, "archivo truncado: sin cuelgues");

            const QString karPath = tmp.filePath("Jocker - Mi canción.kar");
            { QFile f(karPath); f.open(QIODevice::WriteOnly); f.write(smf); }
            std::vector<float> kp;
            QString kerr;
            const jx::TrackTags kt = jx::readTags(karPath);
            CHECK(jx::decodeToStereo(karPath, sr, kp, &kerr) && kp.size() / 2 > size_t(2.9 * sr) && std::abs(kt.duration - 3.0) < 0.01 &&
                      kt.title == QString::fromUtf8("Mi canción") && jx::KaraokeController::hasKaraokeFiles(karPath),
                  "un .kar se decodifica como cualquier pista y la biblioteca lo reconoce como karaoke");
            b.load(karPath);
            waitLoaded(b);
            CHECK(b.loaded() && b.hasLyrics() && b.lyricsLines().size() == 2 && !b.hasCdg(), "en el deck: suena y muestra su letra");
        }

        // --- Música de fondo entre cantantes
        {
            a.pause(); b.pause();
            QSettings().remove("karaoke/singers");
            const qint64 pl = jx::LibraryDb::createPlaylist("Fondo");
            jx::LibraryDb::setPlaylistPaths(pl, {tmp.filePath("t124.wav"), kw});
            jx::KaraokeController kb(&a, &b, &mxk);
            kb.setAutoPlay(true);
            kb.setBgVolume(0.6);
            kb.setBgEnabled(true);
            CHECK(!kb.bgPlaying() && kb.bgStatus().contains("elige"), "sin lista: avisa que hay que elegir una");
            kb.setBgPlaylist(pl);
            a.setVolume(0.9); b.setVolume(0.9);
            QElapsedTimer w; w.start();
            while (!(kb.bgPlaying() && kb.bgDeck() >= 0 && (kb.bgDeck() == 0 ? a : b).playing()) && w.elapsed() < 10000) pump(50);
            const int bd = kb.bgDeck();
            CHECK(bd >= 0 && kb.bgPlaying() && w.elapsed() >= jx::KaraokeController::kIdleMs - 300,
                  "con los decks parados entra sola la música de fondo (%.1f s)", w.elapsed() / 1000.0);
            jx::DeckController& bgd = bd == 0 ? a : b;
            CHECK(bgd.volume() < 0.3 && std::abs(mxk.crossfader() - (bd == 0 ? -1.0 : 1.0)) < 1e-9, "empieza bajito, con el crossfader hacia ella");
            pump(jx::KaraokeController::kFadeInMs + 400);
            CHECK(std::abs(bgd.volume() - 0.6) < 0.02, "sube hasta su volumen (%.2f)", bgd.volume());
            kb.addSinger("Eva", kw, 0);
            CHECK(kb.startNext() && kb.karaokeDeck() == 1 - bd, "el cantante va al otro deck");
            w.restart();
            while (bgd.playing() && w.elapsed() < 8000) pump(50);
            jx::DeckController& sd = bd == 0 ? b : a;
            CHECK(!bgd.playing() && !kb.bgPlaying() && w.elapsed() >= jx::KaraokeController::kFadeOutMs - 500 && sd.playing(),
                  "al cantar, el fondo baja con fundido (%.1f s) y se detiene", w.elapsed() / 1000.0);
            CHECK(std::abs(bgd.volume() - 0.9) < 1e-6 && std::abs(mxk.crossfader() - (bd == 0 ? 1.0 : -1.0)) < 1e-9,
                  "se restaura el volumen del deck y el crossfader queda en el cantante");
            sd.pause();
            kb.setBgEnabled(false);
            pump(jx::KaraokeController::kIdleMs + 500);
            CHECK(!kb.bgPlaying(), "apagada no vuelve a entrar");
            QSettings().remove("karaoke/bgEnabled");
            QSettings().remove("karaoke/bgPlaylist");
            QSettings().remove("karaoke/bgVolume");
            a.setVolume(1.0); b.setVolume(1.0);
        }
        QSettings().remove("karaoke/singers");
        QSettings().remove("karaoke/autoPlay");
        a.pause(); b.pause();
    }


    std::printf("\n[20] Video\n");
    {
        CHECK(jx::DeckVideo::isVideoFile("/m/a.MP4") && jx::DeckVideo::isVideoFile("x.mkv") && !jx::DeckVideo::isVideoFile("x.mp3"),
              "reconoce archivos de video por extensión");
        if (!jx::DeckVideo::available()) {
            std::printf("  · compilado sin Qt Multimedia: pruebas de video omitidas\n");
        } else {
            const QString vid = tmp.filePath("prueba-video.mp4");
            QFile::remove(vid);
            QFile::copy(QStringLiteral(JX_TEST_DATA_DIR) + "/prueba-video.mp4", vid);
            std::vector<float> vpcm;
            QString verr;
            const bool qd = jx::qtMultimediaDecode(vid, sr, vpcm, &verr);
            const double vsec = vpcm.size() / 2.0 / sr;
            CHECK(qd && std::abs(vsec - 4.0) < 0.15, "decodificador de respaldo (Qt Multimedia): %.2f s de audio %s", vsec, qPrintable(verr));
            if (a.playing()) a.pause();
            a.load(vid);
            CHECK(waitLoaded(a) && std::abs(a.duration() - 4.0) < 0.15, "el deck carga el audio del video (%.2f s)", a.duration());
            QElapsedTimer w; w.start();
            while (!a.hasVideo() && w.elapsed() < 8000) { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); a.tick(); }
            CHECK(a.hasVideo(), "el deck tiene video");
            // Color del centro del cuadro mostrado tras dejar que el video se acomode a la posición del deck
            auto colorAt = [&](double sec) {
                a.seekSeconds(sec);
                renderSecs(0.02);
                QElapsedTimer ww; ww.start();
                while (ww.elapsed() < 900) { QCoreApplication::processEvents(QEventLoop::AllEvents, 15); a.tick(); }
                const QImage im = a.video()->image();
                return im.isNull() ? QColor() : QColor(im.pixel(im.width() / 2, im.height() / 2));
            };
            auto dominant = [](const QColor& c) {
                if (!c.isValid()) return QStringLiteral("nada");
                if (c.red() > 200 && c.green() > 200 && c.blue() > 200) return QStringLiteral("blanco");
                if (c.red() > 150 && c.green() < 90 && c.blue() < 90) return QStringLiteral("rojo");
                if (c.green() > 150 && c.red() < 90 && c.blue() < 90) return QStringLiteral("verde");
                if (c.blue() > 150 && c.red() < 90 && c.green() < 90) return QStringLiteral("azul");
                return QStringLiteral("otro");
            };
            const QString c25 = dominant(colorAt(2.5)), c05 = dominant(colorAt(0.5)), c35 = dominant(colorAt(3.5));
            CHECK(c25 == "azul" && c05 == "rojo" && c35 == "blanco",
                  "en pausa muestra el cuadro de la posición del deck (2,5 s %s · 0,5 s %s · 3,5 s %s)",
                  qPrintable(c25), qPrintable(c05), qPrintable(c35));
            // Reproduciendo al ritmo del reloj, con el tempo subido un 8 %
            a.seekSeconds(0.2);
            renderSecs(0.02);
            a.setPitchRange(0.08);
            a.setPitch(1.0);
            a.play();
            double maxDrift = 0;
            QElapsedTimer pw; pw.start();
            const double blk = double(block) / sr;
            double rendered = 0;
            while (pw.elapsed() < 2200) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
                const qint64 now = pw.elapsed();
                bool any = false;
                while (rendered + blk <= now / 1000.0) { renderSecs(blk); rendered += blk; any = true; }   // audio al ritmo del reloj
                if (any) a.tick();
                if (now > 900 && a.playing()) maxDrift = std::max(maxDrift, std::abs(a.video()->videoSeconds() - a.position()));
            }
            const double endPos = a.position();
            a.pause();
            a.setPitch(0.0);
            CHECK(endPos > 2.3 && maxDrift < 0.2, "con +8 %% de tempo el video sigue al audio (desfase máx. %.0f ms, llegó a %.2f s)",
                  maxDrift * 1000, endPos);
            CHECK(jx::DeckVideo::mixWeightB(-1, 0) == 0.0 && jx::DeckVideo::mixWeightB(0, 0) == 0.5 && jx::DeckVideo::mixWeightB(1, 0) == 1.0 &&
                  jx::DeckVideo::mixWeightB(-0.1, 2) == 0.0 && jx::DeckVideo::mixWeightB(0.1, 2) == 1.0,
                  "mezcla de video: fundido proporcional y corte en el centro");
            a.load(tmp.filePath("t124.wav"));
            waitLoaded(a);
            CHECK(!a.hasVideo(), "al cargar una pista de audio se quita el video");
        }
    }


    std::printf("\n[21] Transmisión en vivo\n");
    {
        // --- Opus en Ogg: codificar y decodificar de vuelta
        {
            jx::OpusStreamEncoder enc(96);
            QByteArray ogg = enc.start("Artista - Tema");
            const auto sine = sineStereo(440, 2.0, 48000);
            for (size_t i = 0; i < sine.size(); i += 2 * 1000)
                ogg += enc.encode(sine.data() + i, int(std::min<size_t>(1000, (sine.size() - i) / 2)));
            ogg += enc.finish();
            const OggPacketList pl = parseOgg(ogg);
            CHECK(pl.crcOk && pl.bosFirst && pl.packets.size() > 50 && pl.packets[0].startsWith("OpusHead") &&
                  pl.packets[1].startsWith("OpusTags") && pl.packets[1].contains("TITLE=Artista - Tema"),
                  "Ogg/Opus válido: CRC, cabeceras y título (%d páginas, %d paquetes)", pl.pages, int(pl.packets.size()));
            const auto dec = decodeOpusPackets(pl.packets, enc.preSkip());
            const double hz = zeroCrossHz(std::vector<float>(dec.begin() + 9600, dec.end() - 9600), 48000);
            CHECK(std::abs(dec.size() / 2.0 / 48000 - 2.0) < 0.05 && std::abs(hz - 440) < 3,
                  "Opus se decodifica de vuelta: %.2f s a %.1f Hz", dec.size() / 2.0 / 48000, hz);
        }
        // --- MP3 (Shine)
        {
            QString e;
            auto enc = jx::StreamEncoder::create(jx::StreamEncoder::Mp3, 128, 44100, &e);
            CHECK(enc && enc->inputRate() == 44100 && enc->mimeType() == "audio/mpeg", "codificador MP3 a 44,1 kHz");
            QByteArray mp3 = enc->start({});
            const auto sine = sineStereo(440, 3.0, 44100);
            mp3 += enc->encode(sine.data(), int(sine.size() / 2));
            mp3 += enc->finish();
            int rate = 0;
            const auto dec = decodeMp3(mp3, &rate);
            const double hz = dec.size() > 20000 ? zeroCrossHz(std::vector<float>(dec.begin() + 8820, dec.end() - 8820), rate) : 0;
            const double kbps = mp3.size() * 8.0 / 3.0 / 1000.0;
            CHECK(rate == 44100 && std::abs(dec.size() / 2.0 / 44100 - 3.0) < 0.1 && std::abs(hz - 440) < 3 && std::abs(kbps - 128) < 8,
                  "MP3 se decodifica de vuelta: %.2f s a %.1f Hz, %.0f kbps", dec.size() / 2.0 / std::max(1, rate), hz, kbps);
        }

        // --- Icecast simulado
        auto feed = [](jx::Broadcaster& bc, int sr, double secs) {   // audio al ritmo del reloj
            const auto sine = sineStereo(440, secs, sr);
            QElapsedTimer t; t.start();
            size_t done = 0;
            while (done < sine.size() / 2) {
                const size_t due = std::min(sine.size() / 2, size_t(t.elapsed() / 1000.0 * sr));
                if (due > done) { bc.push(sine.data() + done * 2, int(due - done)); done = due; }
                QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            }
        };
        jx::Broadcaster::Config cfg;
        cfg.host = "127.0.0.1";
        cfg.mount = "prueba";
        cfg.user = "source";
        cfg.password = "secreto";
        cfg.name = "Radio Prueba";
        cfg.genre = "House";
        cfg.format = jx::StreamEncoder::Opus;
        cfg.bitrate = 96;
        cfg.retrySeconds = 1;
        {
            FakeServer ice;
            CHECK(ice.listen(), "servidor Icecast de prueba escuchando");
            ice.reply = [](int, const QByteArray&) { return QByteArray("HTTP/1.1 200 OK\r\n\r\n"); };
            cfg.port = ice.port();
            jx::Broadcaster bc;
            QString err;
            CHECK(bc.start(cfg, 44100, &err), "transmisión iniciada %s", qPrintable(err));
            bc.setTitle("Jocker - Noche Larga");
            pump(400);
            feed(bc, 44100, 2.0);
            pump(300);
            const QByteArray got = ice.received.value(0);
            const int bodyAt = got.indexOf("\r\n\r\n") + 4;
            const QByteArray head = got.left(bodyAt), body = got.mid(bodyAt);
            CHECK(head.startsWith("PUT /prueba HTTP/1.1\r\n") && head.contains("Authorization: Basic " + QByteArray("source:secreto").toBase64()) &&
                  head.contains("Content-Type: audio/ogg") && head.contains("Ice-Name: Radio Prueba") && head.contains("Ice-Genre: House"),
                  "petición Icecast (PUT, autenticación, tipo y datos de la emisión)");
            CHECK(bc.state() == jx::Broadcaster::Live && bc.bytesSent() > 15000, "en vivo: %.1f kB enviados", bc.bytesSent() / 1024.0);
            const OggPacketList pl = parseOgg(body);
            const auto dec = decodeOpusPackets(pl.packets, 312);
            const double hz = dec.size() > 48000 ? zeroCrossHz(std::vector<float>(dec.begin() + 9600, dec.end()), 48000) : 0;
            CHECK(pl.crcOk && pl.bosFirst && body.contains("TITLE=Jocker - Noche Larga") && std::abs(hz - 440) < 4,
                  "el servidor recibe Ogg/Opus válido con el título; se oye a %.1f Hz (convertido de 44,1 a 48 kHz)", hz);
            // Se cae el servidor → se reconecta solo
            for (QTcpSocket* c : ice.sockets) c->abort();
            QElapsedTimer w; w.start();
            bool sawError = false;
            while (w.elapsed() < 8000 && (ice.received.size() < 2 || bc.state() != jx::Broadcaster::Live)) {
                std::vector<float> z(441 * 2, 0.f);
                bc.push(z.data(), 441);
                if (bc.state() == jx::Broadcaster::Error) sawError = true;
                pump(10);
            }
            CHECK(sawError && ice.received.size() >= 2 && bc.state() == jx::Broadcaster::Live && bc.reconnects() >= 1,
                  "si se cae la conexión se reconecta sola (%d reconexión)", bc.reconnects());
            CHECK(ice.received.value(1).contains("OggS") || ice.received.value(1).startsWith("PUT"), "la nueva conexión empieza un flujo nuevo");
            bc.stop();
            CHECK(bc.state() == jx::Broadcaster::Off, "detener");
        }
        {   // contraseña incorrecta
            FakeServer ice;
            ice.listen();
            ice.reply = [](int, const QByteArray&) { return QByteArray("HTTP/1.1 401 Unauthorized\r\n\r\n"); };
            cfg.port = ice.port();
            jx::Broadcaster bc;
            QString err;
            bc.start(cfg, 48000, &err);
            QElapsedTimer w; w.start();
            while (w.elapsed() < 4000 && bc.state() != jx::Broadcaster::Error) pump(20);
            CHECK(bc.state() == jx::Broadcaster::Error && bc.lastError() == "Usuario o contraseña incorrectos",
                  "contraseña incorrecta: «%s»", qPrintable(bc.lastError()));
            bc.stop();
        }
        {   // Icecast antiguo: rechaza PUT y acepta SOURCE
            FakeServer ice;
            ice.listen();
            ice.reply = [](int idx, const QByteArray&) {
                return idx == 0 ? QByteArray("HTTP/1.0 405 Method Not Allowed\r\n\r\n") : QByteArray("HTTP/1.0 200 OK\r\n\r\n");
            };
            cfg.port = ice.port();
            jx::Broadcaster bc;
            QString err;
            bc.start(cfg, 48000, &err);
            QElapsedTimer w; w.start();
            while (w.elapsed() < 4000 && bc.state() != jx::Broadcaster::Live) pump(20);
            CHECK(bc.state() == jx::Broadcaster::Live && ice.received.value(1).startsWith("SOURCE /prueba ICE/1.0\r\n"),
                  "servidor antiguo: vuelve a intentar con SOURCE");
            bc.stop();
        }
        {   // SHOUTcast: fuente en puerto+1 y títulos por admin.cgi en el puerto de oyentes
            FakeServer listeners, source;
            bool okPorts = false;
            for (int tries = 0; tries < 20 && !okPorts; ++tries) {
                const quint16 p = quint16(20000 + QRandomGenerator::global()->bounded(20000));
                if (listeners.listen(p)) { if (source.listen(quint16(p + 1))) okPorts = true; else listeners.server.close(); }
            }
            CHECK(okPorts, "servidores SHOUTcast de prueba");
            source.reply = [](int, const QByteArray& b) {
                return b.startsWith("secreto\r\n") ? QByteArray("OK2\r\nicy-caps:11\r\n\r\n") : QByteArray("invalid password\r\n");
            };
            listeners.reply = [](int, const QByteArray&) { return QByteArray("HTTP/1.0 200 OK\r\n\r\n"); };
            jx::Broadcaster::Config sc = cfg;
            sc.server = jx::Broadcaster::Shoutcast;
            sc.port = listeners.port();
            sc.mount = "/";
            sc.format = jx::StreamEncoder::Mp3;
            sc.bitrate = 128;
            jx::Broadcaster bc;
            QString err;
            jx::Broadcaster::Config bad = sc;
            bad.format = jx::StreamEncoder::Opus;
            CHECK(!bc.start(bad, 48000, &err) && err.contains("MP3"), "SHOUTcast con Opus: «%s»", qPrintable(err));
            CHECK(bc.start(sc, 48000, &err), "SHOUTcast iniciado");
            pump(300);
            feed(bc, 48000, 1.5);
            bc.setTitle("Jocker - Sube");
            feed(bc, 48000, 0.6);
            pump(600);
            const QByteArray got = source.received.value(0);
            const int sync = got.indexOf("\xFF\xFB");
            CHECK(bc.state() == jx::Broadcaster::Live && got.startsWith("secreto\r\n") && got.contains("icy-name: Radio Prueba") &&
                  got.contains("content-type: audio/mpeg") && sync > 0, "SHOUTcast: contraseña, cabeceras icy y cuadros MP3");
            QByteArray meta;
            for (const QByteArray& r : listeners.received) if (r.contains("admin.cgi")) meta = r;
            CHECK(meta.startsWith("GET /admin.cgi?pass=secreto&mode=updinfo&song=Jocker%20-%20Sube "), "título enviado a SHOUTcast");
            bc.stop();
        }
        // --- Cabeceras sin inyección de líneas
        jx::Broadcaster::Config inj = cfg;
        inj.name = "Mi radio\r\nX-Malo: 1";
        CHECK(!jx::Broadcaster::icecastRequest(inj, "audio/ogg", 48000, false).contains("\r\nX-Malo"), "los datos de la emisión no pueden inyectar cabeceras");
    }


    std::printf("\n[22] Radio local\n");
    {
        jx::LocalRadio radio;
        jx::LocalRadio::Config rc;
        rc.port = 0;
        rc.name = "Fiesta <Prueba>";
        QString err;
        CHECK(radio.start(rc, 44100, &err) && radio.port() > 0, "servidor de radio en el puerto %d %s", radio.port(), qPrintable(err));
        radio.setTitle("Jocker - Sube");
        // Alimentar audio al ritmo del reloj en segundo plano (como el hilo de audio)
        std::atomic<bool> feeding{true};
        std::thread feeder([&]() {
            const auto sine = sineStereo(440, 1.0, 44100);
            size_t pos = 0;
            auto t0 = std::chrono::steady_clock::now();
            size_t sent = 0;
            while (feeding.load()) {
                const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                const size_t due = size_t(el * 44100);
                while (sent < due) {
                    const size_t n = std::min<size_t>(512, due - sent);
                    std::vector<float> buf(n * 2);
                    for (size_t i = 0; i < n; ++i) { buf[2 * i] = sine[(pos % 44100) * 2]; buf[2 * i + 1] = buf[2 * i]; ++pos; }
                    radio.push(buf.data(), int(n));
                    sent += n;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        });
        auto httpGet = [&](const QByteArray& path, int ms, QTcpSocket* keep = nullptr) {
            QTcpSocket local;
            QTcpSocket& s = keep ? *keep : local;
            s.connectToHost(QHostAddress::LocalHost, quint16(radio.port()));
            s.waitForConnected(3000);
            s.write("GET " + path + " HTTP/1.1\r\nHost: x\r\n\r\n");
            s.waitForBytesWritten(1000);
            QByteArray r;
            QElapsedTimer t; t.start();
            while (t.elapsed() < ms && (keep || s.state() == QAbstractSocket::ConnectedState || s.bytesAvailable())) {
                if (s.waitForReadyRead(50)) r += s.readAll();
                if (!keep && s.state() != QAbstractSocket::ConnectedState) { r += s.readAll(); break; }
            }
            return r;
        };
        pump(800);
        const QByteArray page = httpGet("/", 2000);
        CHECK(page.startsWith("HTTP/1.0 200 OK") && page.contains("text/html") && page.contains("<audio") == false &&
              page.contains("/stream.mp3") && page.contains("Fiesta &lt;Prueba&gt;"), "página para el celular (nombre escapado)");
        QTcpSocket l1;
        const QByteArray mp3resp = httpGet("/stream.mp3", 2500, &l1);
        const int body = mp3resp.indexOf("\r\n\r\n") + 4;
        int rate = 0;
        const auto dec = decodeMp3(mp3resp.mid(body), &rate);
        const double hz = dec.size() > 9600 ? zeroCrossHz(std::vector<float>(dec.begin() + 4800, dec.end()), rate) : 0;
        CHECK(mp3resp.startsWith("HTTP/1.0 200 OK") && mp3resp.contains("Content-Type: audio/mpeg") && rate == 48000 && std::abs(hz - 440) < 4,
              "oyente MP3: %.1f s recibidos a %.1f Hz", dec.size() / 2.0 / std::max(1, rate), hz);
        CHECK(radio.listeners() == 1, "1 oyente conectado");
        const QByteArray js = httpGet("/status.json", 1500);
        CHECK(js.contains("\"listeners\":1") && js.contains("\"title\":\"Jocker - Sube\""), "estado: oyentes y título");
        // Un oyente nuevo arranca al instante con lo reciente
        QTcpSocket l2;
        const QByteArray quick = httpGet("/stream.mp3", 300, &l2);
        CHECK(quick.size() - quick.indexOf("\r\n\r\n") > 20000, "un oyente nuevo recibe de golpe %.0f kB para arrancar ya",
              (quick.size() - quick.indexOf("\r\n\r\n")) / 1024.0);
        QTcpSocket l3;
        const QByteArray oggresp = httpGet("/stream.ogg", 2000, &l3);
        const OggPacketList pl = parseOgg(oggresp.mid(oggresp.indexOf("\r\n\r\n") + 4));
        const auto od = decodeOpusPackets(pl.packets, 312);
        const double ohz = od.size() > 9600 ? zeroCrossHz(std::vector<float>(od.begin() + 4800, od.end()), 48000) : 0;
        CHECK(pl.crcOk && pl.packets.size() > 10 && pl.packets[0].startsWith("OpusHead") && std::abs(ohz - 440) < 4,
              "oyente Opus: cabeceras primero y audio a %.1f Hz", ohz);
        CHECK(radio.listeners() == 3, "3 oyentes a la vez (%d)", radio.listeners());
        l1.abort(); l2.abort(); l3.abort();
        QElapsedTimer w; w.start();
        while (radio.listeners() != 0 && w.elapsed() < 3000) pump(50);
        CHECK(radio.listeners() == 0, "al cerrar, los oyentes se descuentan");
        CHECK(httpGet("/nada", 1000).startsWith("HTTP/1.0 404"), "ruta desconocida: 404");
        jx::LocalRadio other;
        jx::LocalRadio::Config busy = rc;
        busy.port = radio.port();
        CHECK(!other.start(busy, 48000, &err) && err.contains("puerto"), "puerto ocupado: «%s»", qPrintable(err));
        feeding.store(false);
        feeder.join();
        radio.stop();
        CHECK(!radio.running() && radio.port() == 0, "detener la radio");
        CHECK(!jx::LocalRadio::lanAddresses().contains("127.0.0.1"), "las direcciones para el celular no incluyen localhost");

        // Código QR
        const auto qr = jx::QrItem::encode("http://192.168.1.50:8000/");
        const size_t n = qr.size();
        auto finder = [&](size_t ox, size_t oy) {   // patrón de posición: borde oscuro 7×7 y centro 3×3
            for (size_t i = 0; i < 7; ++i)
                if (!qr[oy][ox + i] || !qr[oy + 6][ox + i] || !qr[oy + i][ox] || !qr[oy + i][ox + 6]) return false;
            return qr[oy + 3][ox + 3] && !qr[oy + 1][ox + 1];
        };
        CHECK(n >= 21 && (n - 17) % 4 == 0 && finder(0, 0) && finder(n - 7, 0) && finder(0, n - 7),
              "código QR válido de %zu×%zu módulos con sus tres marcas de posición", n, n);
    }

    std::printf("\n[23] Visuales y efectos de video\n");
    {
        const int vsr = 48000;
        auto tone = [&](double hz) {
            std::vector<float> v(jx::SpectrumAnalysis::kFft);
            for (size_t i = 0; i < v.size(); ++i) v[i] = float(0.5 * std::sin(2 * M_PI * hz * i / vsr));
            return v;
        };
        auto peakBand = [](const jx::VisualFrame& f) {
            return int(std::max_element(f.bands.begin(), f.bands.end()) - f.bands.begin());
        };
        auto bandOf = [](double hz) { return int(std::floor(std::log(hz / 40.0) / std::log(16000.0 / 40.0) * jx::VisualFrame::kBands)); };
        {
            jx::SpectrumAnalysis an;
            const auto t = tone(1000);
            an.process(t.data(), int(t.size()), vsr, 1.0 / 30);
            CHECK(peakBand(an.frame()) == bandOf(1000) && an.frame().bands[bandOf(1000)] > 0.8f,
                  "espectro: una senoidal de 1 kHz cae en su banda (%d, %.2f)", peakBand(an.frame()), an.frame().bands[peakBand(an.frame())]);
            jx::SpectrumAnalysis lo, hi;
            const auto t60 = tone(60), t6k = tone(6000);
            lo.process(t60.data(), int(t60.size()), vsr, 1.0 / 30);
            hi.process(t6k.data(), int(t6k.size()), vsr, 1.0 / 30);
            CHECK(lo.frame().bass > 0.7f && lo.frame().high < 0.3f && hi.frame().high > 0.7f && hi.frame().bass < 0.3f,
                  "graves y agudos separados (60 Hz: %.2f/%.2f · 6 kHz: %.2f/%.2f)", lo.frame().bass, lo.frame().high, hi.frame().bass, hi.frame().high);
            std::vector<float> quiet(jx::SpectrumAnalysis::kFft, 0.f);
            jx::SpectrumAnalysis si;
            si.process(quiet.data(), int(quiet.size()), vsr, 1.0 / 30);
            CHECK(si.frame().level < 0.01f && si.frame().bass < 0.01f, "en silencio todo queda en cero");
        }

        // Pista de bombos a 124 BPM con hi-hat: el golpe del bajo da el tempo
        auto kicks = [&](double bpm, double secs) {
            std::vector<float> v(size_t(secs * vsr), 0.f);
            std::mt19937 rng(7);
            std::uniform_real_distribution<float> nz(-1, 1);
            const double beat = 60.0 / bpm;
            for (double t0 = 0.1; t0 < secs; t0 += beat) {
                const size_t s0 = size_t(t0 * vsr);
                for (size_t i = 0; i < size_t(0.15 * vsr) && s0 + i < v.size(); ++i) {
                    const double tt = double(i) / vsr;
                    v[s0 + i] += float(0.8 * std::exp(-tt * 25) * std::sin(2 * M_PI * (50 + 80 * std::exp(-tt * 40)) * tt));
                }
                const size_t h0 = size_t((t0 + beat / 2) * vsr);   // hi-hat a contratiempo
                for (size_t i = 0; i < size_t(0.03 * vsr) && h0 + i < v.size(); ++i) v[h0 + i] += 0.15f * nz(rng) * float(std::exp(-double(i) / vsr * 120));
            }
            return v;
        };
        {
            const auto k = kicks(124, 10);
            jx::SpectrumAnalysis an;
            const int hop = 400;
            int onsets = 0;
            for (size_t pos = jx::SpectrumAnalysis::kFft; pos <= k.size(); pos += hop) {
                an.process(k.data() + pos - jx::SpectrumAnalysis::kFft, jx::SpectrumAnalysis::kFft, vsr, double(hop) / vsr);
                if (an.onsetNow()) ++onsets;
            }
            CHECK(std::abs(an.estimatedBpm() - 124) < 4 && onsets >= 18 && onsets <= 22,
                  "golpes del bajo: %d en 10 s, tempo estimado %.1f BPM (real 124)", onsets, an.estimatedBpm());
        }

        // Controlador: sin nadie mirando no analiza; con BPM del bajo, cambia de estilo cada 16 compases
        {
            jx::AudioEngine eng(2);
            eng.prepareOffline(vsr);
            jx::VisualController vc(&eng, nullptr, nullptr, nullptr);
            vc.setStyle(0);
            vc.setAutoCycle(true);
            vc.setEffect(0);
            CHECK(!vc.active(), "sin espectadores, el analizador está apagado");
            vc.addViewer();
            vc.addViewer();
            vc.removeViewer();
            CHECK(vc.active(), "con un espectador se enciende (se cuentan)");
            const auto k = kicks(124, 34);
            const int hop = 400;
            int changes = 0;
            QObject::connect(&vc, &jx::VisualController::activeStyleChanged, [&]() { ++changes; });
            double maxBeat = 0, minBeat = 1;
            for (size_t pos = 0; pos + hop <= k.size(); pos += hop) {
                std::vector<float> st(hop * 2);
                for (int i = 0; i < hop; ++i) st[2 * i] = st[2 * i + 1] = k[pos + i];
                vc.push(st.data(), hop);
                vc.analyzeNow(double(hop) / vsr);
                if (pos > size_t(4 * vsr)) { maxBeat = std::max(maxBeat, vc.beat()); minBeat = std::min(minBeat, vc.beat()); }
            }
            CHECK(std::abs(vc.bpm() - 124) < 4 && maxBeat > 0.9 && minBeat < 0.2, "pulso al ritmo: %.1f BPM, golpe de %.2f a %.2f", vc.bpm(), minBeat, maxBeat);
            CHECK(changes == 1 && vc.activeStyle() == 1, "cambio automático de estilo a los 64 golpes (%d cambio, estilo %d)", changes, vc.activeStyle());
            vc.removeViewer();
            CHECK(!vc.active(), "al cerrar la vista se apaga");
            vc.setStyle(3);
            vc.setEffect(5);
            jx::VisualController again(&eng, nullptr, nullptr, nullptr);
            CHECK(again.style() == 3 && again.effect() == 5 && again.styleNames().size() == 5 && again.fxNames().size() == 7,
                  "estilo y efecto se guardan; 5 estilos y 7 efectos");
            vc.setStyle(0); vc.setEffect(0);
        }

        // Renderizador: cada estilo dibuja y reacciona a la energía
        {
            auto brightness = [](const QImage& im) {
                double s = 0;
                for (int y = 0; y < im.height(); y += 2)
                    for (int x = 0; x < im.width(); x += 2) { const QRgb c = im.pixel(x, y); s += qRed(c) + qGreen(c) + qBlue(c); }
                return s / (im.width() * im.height() / 4.0) / 3.0;
            };
            QStringList report;
            bool allReact = true;
            for (int st = 0; st < jx::VisualRenderer::StyleCount; ++st) {
                double val[2];
                for (int loud = 0; loud < 2; ++loud) {
                    jx::VisualRenderer r;
                    jx::VisualFrame f;
                    QImage im(320, 180, QImage::Format_RGB32);
                    for (int i = 0; i < 12; ++i) {
                        f.time = i / 30.0;
                        for (int b = 0; b < jx::VisualFrame::kBands; ++b) f.bands[b] = loud ? 0.85f - b * 0.01f : 0.02f;
                        for (size_t w = 0; w < f.wave.size(); ++w) f.wave[w] = loud ? float(0.7 * std::sin(w * 0.3)) : 0.f;
                        f.bass = f.mid = f.high = f.level = loud ? 0.9f : 0.02f;
                        f.beat = loud ? float(std::exp(-(i % 8) * 0.8)) : 0.f;
                        f.beatCount = loud ? i / 8 : 0;
                        QPainter p(&im);
                        r.render(&p, QRectF(0, 0, 320, 180), f, st);
                    }
                    val[loud] = brightness(im);
                }
                report << QStringLiteral("%1 %2→%3").arg(jx::VisualRenderer::styleNames()[st]).arg(val[0], 0, 'f', 0).arg(val[1], 0, 'f', 0);
                if (!(val[1] > val[0] * 1.3 && val[1] > 15)) allReact = false;
            }
            CHECK(allReact, "los 5 estilos se encienden con la música (brillo %s)", qPrintable(report.join(", ")));
        }

        // Efectos de video sobre una imagen de prueba
        {
            QImage src(64, 36, QImage::Format_RGB32);
            for (int y = 0; y < 36; ++y)
                for (int x = 0; x < 64; ++x) src.setPixel(x, y, qRgb(x * 4, y * 7, 255 - x * 3));
            auto all = [&](const QImage& im, auto pred) {
                for (int y = 0; y < im.height(); ++y)
                    for (int x = 0; x < im.width(); ++x) if (!pred(im, x, y)) return false;
                return true;
            };
            const QImage bn = jx::applyVideoFx(src, int(jx::VideoFx::BlancoNegro), 0);
            CHECK(all(bn, [](const QImage& im, int x, int y) { const QRgb c = im.pixel(x, y); return qRed(c) == qGreen(c) && qGreen(c) == qBlue(c); }),
                  "blanco y negro: sin color en ningún píxel");
            const QImage inv = jx::applyVideoFx(src, int(jx::VideoFx::Invertir), 0);
            CHECK(all(inv, [&](const QImage& im, int x, int y) { return qRed(im.pixel(x, y)) == 255 - qRed(src.pixel(x, y)) && qBlue(im.pixel(x, y)) == 255 - qBlue(src.pixel(x, y)); }),
                  "invertir: cada color queda al revés");
            const QImage mir = jx::applyVideoFx(src, int(jx::VideoFx::Espejo), 0);
            CHECK(all(mir, [](const QImage& im, int x, int y) { return im.pixel(x, y) == im.pixel(im.width() - 1 - x, y); }) && mir.pixel(5, 5) == src.pixel(5, 5),
                  "espejo: la mitad izquierda se refleja en la derecha");
            const QImage kal = jx::applyVideoFx(src, int(jx::VideoFx::Caleidoscopio), 0);
            CHECK(all(kal, [](const QImage& im, int x, int y) { return im.pixel(x, y) == im.pixel(im.width() - 1 - x, y) && im.pixel(x, y) == im.pixel(x, im.height() - 1 - y); }),
                  "caleidoscopio: simetría en los dos ejes");
            const QImage on = jx::applyVideoFx(src, int(jx::VideoFx::Estrobo), 1.f);
            const QImage off = jx::applyVideoFx(src, int(jx::VideoFx::Estrobo), 0.f);
            CHECK(on.pixel(10, 10) == qRgb(255, 255, 255) && qRed(off.pixel(40, 30)) < qRed(src.pixel(40, 30)),
                  "estrobo: destello blanco en el golpe y más oscuro entre golpes");
            const QImage pz = jx::applyVideoFx(src, int(jx::VideoFx::Pulso), 1.f);
            const QImage p0 = jx::applyVideoFx(src, int(jx::VideoFx::Pulso), 0.f);
            CHECK(p0 == src && pz.pixel(0, 0) != src.pixel(0, 0) && std::abs(qRed(pz.pixel(32, 18)) - qRed(src.pixel(32, 18))) <= 8,
                  "pulso: acerca la imagen en el golpe y la deja igual entre golpes");
            CHECK(jx::applyVideoFx(src, 0, 1.f) == src, "sin efecto, la imagen no cambia");
        }
    }

    std::printf("\n[24] Video en vivo (RTMP)\n");
    {
        // AMF0 de ida y vuelta
        QByteArray a;
        jx::amf0::writeString(a, "connect");
        jx::amf0::writeNumber(a, 1);
        jx::amf0::writeObject(a, {{"app", QString("live2")}, {"n", 2.5}, {"ok", true}});
        jx::amf0::writeNull(a);
        bool aok = false;
        const QVariantList av = jx::amf0::readAll(a, &aok);
        CHECK(aok && av.size() == 4 && av[0] == "connect" && av[1].toDouble() == 1 && av[2].toMap().value("app") == "live2"
              && av[2].toMap().value("n").toDouble() == 2.5 && av[2].toMap().value("ok").toBool() && !av[3].isValid(),
              "AMF0: cadena, número, objeto y nulo de ida y vuelta");

        // Direcciones de las plataformas
        QString uerr;
        const jx::RtmpUrl yt = jx::RtmpUrl::parse("rtmp://a.rtmp.youtube.com/live2", "abcd-1234", &uerr);
        const jx::RtmpUrl fb = jx::RtmpUrl::parse("rtmps://live-api-s.facebook.com:443/rtmp/", "FB-99?s_bl=1", &uerr);
        const jx::RtmpUrl one = jx::RtmpUrl::parse("rtmp://localhost:1936/live/miclave", "", &uerr);
        const jx::RtmpUrl bad = jx::RtmpUrl::parse("http://youtube.com/live", "x", &uerr);
        CHECK(yt.host == "a.rtmp.youtube.com" && yt.port == 1935 && yt.app == "live2" && yt.tcUrl == "rtmp://a.rtmp.youtube.com/live2" && !yt.tls
              && fb.tls && fb.port == 443 && fb.app == "rtmp" && fb.stream == "FB-99?s_bl=1" && fb.tcUrl == "rtmps://live-api-s.facebook.com/rtmp"
              && one.port == 1936 && one.app == "live" && one.stream == "miclave" && bad.host.isEmpty() && uerr.contains("rtmp://"),
              "direcciones: YouTube, Facebook (rtmps), clave en la URL y una inválida");

        // Conversión de color BT.709 (rango limitado)
        QImage white(4, 4, QImage::Format_RGB32); white.fill(Qt::white);
        QImage red(4, 4, QImage::Format_RGB32); red.fill(Qt::red);
        uint8_t y[16], u[4], v[4];
        jx::H264Encoder::rgbToI420(white, y, u, v);
        const bool wOk = y[0] == 235 && u[0] == 128 && v[0] == 128;
        jx::H264Encoder::rgbToI420(red, y, u, v);
        CHECK(wOk && std::abs(y[0] - 63) <= 1 && std::abs(v[0] - 240) <= 1 && std::abs(u[0] - 102) <= 1,
              "RGB → YUV BT.709: blanco (235,128,128), rojo (%d,%d,%d)", y[0], u[0], v[0]);

        // H.264
        jx::H264Encoder h;
        jx::H264Encoder::Config hc; hc.width = 320; hc.height = 180; hc.fps = 30; hc.kbps = 600; hc.threads = 1;
        QString herr;
        const bool hopen = h.open(hc, &herr);
        int keys = 0, frames = 0; bool firstKey = false; size_t hbytes = 0;
        for (int i = 0; i < 70 && hopen; ++i) {
            QImage im(320, 180, QImage::Format_RGB32);
            im.fill(QColor::fromHsv((i * 5) % 360, 200, 220));
            QPainter(&im).fillRect(i * 3 % 300, 40, 40, 40, Qt::white);
            if (i == 40) h.forceKeyframe();
            jx::H264Encoder::Frame f;
            if (h.encode(im, i * 33, f) && !f.empty()) {
                if (frames == 0) firstKey = f.key;
                ++frames; keys += f.key;
                for (auto& n : f.nalus) hbytes += size_t(n.size());
            }
        }
        int sw = 0, shh = 0, prof = 0;
        CHECK(hopen && frames == 70 && firstKey && keys >= 2 && jx::flv::spsDimensions(h.sps(), &sw, &shh, &prof) && sw == 320 && shh == 180 && prof == 66 && !h.pps().isEmpty(),
              "H.264: %d cuadros, el primero clave, %d claves (una forzada), SPS %d×%d perfil %d, %.0f kbps", frames, keys, sw, shh, prof, hbytes * 8.0 / (70 / 30.0) / 1000);
        const QByteArray seq = jx::flv::avcSequenceHeader(h.sps(), h.pps());
        CHECK(uint8_t(seq[0]) == 0x17 && seq[1] == 0 && seq[5] == 1 && seq[6] == h.sps()[1] && uint8_t(seq[9]) == 0xff && uint8_t(seq[10]) == 0xe1,
              "FLV: cabecera AVC (AVCDecoderConfigurationRecord)");

        // AAC
        jx::AacEncoder aac;
        QString aerr;
        const bool aopen = aac.open(48000, 128, &aerr);
        const auto tone = sineStereo(440, 1.0, 48000);
        size_t abytes = 0, aframes = 0;
        for (size_t pos = 0; pos + 960 * 2 <= tone.size(); pos += 960 * 2)
            for (const QByteArray& f : aac.encode(tone.data() + pos, 960)) { abytes += size_t(f.size()); ++aframes; }
        const QByteArray asc = aac.audioSpecificConfig();
        const double akbps = aframes ? abytes * 8.0 / (aframes * 1024.0 / 48000) / 1000 : 0;
        CHECK(aopen && asc.size() == 2 && uint8_t(asc[0]) == 0x11 && uint8_t(asc[1]) == 0x90 && aframes >= 44 && aframes <= 47 && akbps > 60 && akbps < 200,
              "AAC-LC 48 kHz estéreo: ASC 11 90, %zu tramas en 1 s, %.0f kbps (%s)", aframes, akbps, qPrintable(aerr));

        // Transmisión completa contra un servidor RTMP de prueba
        int submitted = 0;
        auto runStream = [&](FakeRtmpServer& srv, double secs, jx::VideoStreamer& vs, const QString& rec) {
            jx::VideoStreamer::Config c;
            c.server = QString("rtmp://127.0.0.1:%1/live").arg(srv.port.load());
            c.key = "secreta";
            c.width = 320; c.height = 180; c.fps = 30; c.videoKbps = 600; c.audioKbps = 128; c.threads = 1; c.retrySeconds = 1;
            c.recordPath = rec;
            QString err;
            if (!vs.start(c, 48000, &err)) return err;
            std::atomic<bool> feed{true};
            std::thread feeder([&] {   // audio en tiempo real
                const auto t = sineStereo(440, 0.01, 48000);
                auto next = std::chrono::steady_clock::now();
                while (feed) { vs.push(t.data(), 480); next += std::chrono::milliseconds(10); std::this_thread::sleep_until(next); }
            });
            QElapsedTimer t; t.start();
            int i = 0;
            auto next = std::chrono::steady_clock::now();
            const qint64 base = jx::VideoStreamer::nowMs() + 100;   // tiempos de captura exactos (los temporizadores de macOS se agrupan)
            while (t.elapsed() < secs * 1000) {
                QImage im(320, 180, QImage::Format_RGB32);
                im.fill(QColor::fromHsv((i * 7) % 360, 220, 230));
                vs.submitFrame(im, base + i * 1000 / 30);
                ++i;
                next += std::chrono::milliseconds(33);
                std::this_thread::sleep_until(next);   // (en macOS los temporizadores pueden atrasarse)
            }
            submitted = i;
            vs.stop();
            feed = false;
            feeder.join();
            return QString();
        };
        {
            FakeRtmpServer srv;
            srv.start();
            jx::VideoStreamer vs;
            QTemporaryDir td;
            const QString rec = td.filePath("copia.flv");
            const QString err = runStream(srv, 3.0, vs, rec);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            std::lock_guard<std::mutex> l(srv.mu);
            CHECK(err.isEmpty() && srv.app == "live" && srv.tcUrl == QString("rtmp://127.0.0.1:%1/live").arg(srv.port.load()) && srv.publishName == "secreta",
                  "RTMP: saludo, connect (app «%s») y publish con la clave", qPrintable(srv.app));
            int vids = 0, auds = 0, keysR = 0;
            bool order = !srv.msgs.empty() && srv.msgs[0].type == 18, vHead = false, aHead = false, mono = true, vFirstKey = false;
            uint32_t lastV = 0, lastA = 0, maxV = 0;
            int vw = 0, vh = 0;
            for (const RtmpMsg& m : srv.msgs) {
                if (m.type == 9) {
                    if (uint8_t(m.body[1]) == 0) {
                        vHead = true;
                        const int sl = uint8_t(m.body[11]) << 8 | uint8_t(m.body[12]);
                        jx::flv::spsDimensions(m.body.mid(13, sl), &vw, &vh);
                        continue;
                    }
                    if (!vHead) order = false;
                    if (vids == 0) vFirstKey = uint8_t(m.body[0]) == 0x17;
                    keysR += uint8_t(m.body[0]) == 0x17;
                    if (vids && m.ts <= lastV) mono = false;
                    lastV = m.ts; maxV = std::max(maxV, m.ts); ++vids;
                } else if (m.type == 8) {
                    if (uint8_t(m.body[1]) == 0) { aHead = m.body.size() == 4 && uint8_t(m.body[0]) == 0xaf; continue; }
                    if (!aHead) order = false;
                    if (auds && m.ts <= lastA) mono = false;
                    lastA = m.ts; ++auds;
                }
            }
            const QVariantList meta = jx::amf0::readAll(srv.msgs.empty() ? QByteArray() : srv.msgs[0].body);
            CHECK(order && vHead && aHead && vw == 320 && vh == 180 && vFirstKey && meta.value(2).toMap().value("width").toDouble() == 320,
                  "metadatos, cabeceras AVC/AAC primero, video %d×%d que empieza en cuadro clave", vw, vh);
            CHECK(auds >= 125 && auds <= 150 && vids >= submitted * 3 / 4 && vids >= 20 && vids <= 95 && mono && keysR >= 2 && std::abs(int(lastA) - int(maxV)) < 300,
                  "3 s al aire: %d tramas AAC y %d de %d cuadros (%d claves, %lld descartados), tiempos crecientes, audio y video a la par (%u / %u ms)",
                  auds, vids, submitted, keysR, (long long)vs.framesDropped(), lastA, maxV);
            CHECK(srv.gotPong && srv.gotUnpublish, "contesta el ping del servidor y al detener cierra el flujo (FCUnpublish)");
            CHECK(vs.framesSent() == vids && vs.bytesSent() > 20000 && vs.state() == jx::VideoStreamer::Off,
                  "estadísticas: %lld cuadros, %.0f kB enviados", (long long)vs.framesSent(), vs.bytesSent() / 1024.0);
            QFile f(rec);
            const QByteArray flvData = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            int ftags[32] = {}; int pos = 13;
            while (pos + 11 <= flvData.size()) {
                const int type = uint8_t(flvData[pos]);
                const int len = uint8_t(flvData[pos + 1]) << 16 | uint8_t(flvData[pos + 2]) << 8 | uint8_t(flvData[pos + 3]);
                if (type < 32) ftags[type]++;
                pos += 11 + len + 4;
            }
            CHECK(flvData.startsWith("FLV\x01\x05") && pos == flvData.size() && ftags[18] == 1 && ftags[9] >= vids && ftags[8] >= auds,
                  "copia local .flv bien formada (%d etiquetas de video, %d de audio)", ftags[9], ftags[8]);
        }
        {
            // Sólo grabar (sin servidor) en MP4 fragmentado
            QTemporaryDir td;
            const QString rec = td.filePath("set.mp4");
            jx::VideoStreamer vs;
            jx::VideoStreamer::Config c;
            c.width = 320; c.height = 180; c.fps = 30; c.videoKbps = 600; c.audioKbps = 128; c.threads = 1;
            c.network = false;
            c.recordPath = rec;
            QString err;
            CHECK(vs.start(c, 48000, &err), "grabar video sin transmitir %s", qPrintable(err));
            std::atomic<bool> feed{true};
            std::thread feeder([&] {
                const auto t = sineStereo(440, 0.01, 48000);
                auto next = std::chrono::steady_clock::now();
                while (feed) { vs.push(t.data(), 480); next += std::chrono::milliseconds(10); std::this_thread::sleep_until(next); }
            });
            const qint64 base = jx::VideoStreamer::nowMs() + 100;
            auto next = std::chrono::steady_clock::now();
            int frames = 0;
            for (; frames < 150; ++frames) {   // 5 s
                QImage im(320, 180, QImage::Format_RGB32);
                im.fill(QColor::fromHsv((frames * 7) % 360, 220, 230));
                vs.submitFrame(im, base + frames * 1000 / 30);
                next += std::chrono::milliseconds(33);
                std::this_thread::sleep_until(next);
            }
            vs.stop();
            feed = false;
            feeder.join();
            QFile f(rec);
            const QByteArray d = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            auto be32 = [&](int at) { return at + 4 <= d.size() ? uint32_t(uint8_t(d[at])) << 24 | uint32_t(uint8_t(d[at + 1])) << 16 | uint32_t(uint8_t(d[at + 2])) << 8 | uint8_t(d[at + 3]) : 0u; };
            QStringList top;
            int pos = 0, moofs = 0, vSamples = 0, aSamples = 0;
            bool offsetsOk = true, tfdtUp = true;
            uint64_t lastVt = 0;
            while (pos + 8 <= d.size()) {
                const uint32_t sz = be32(pos);
                const QByteArray type = d.mid(pos + 4, 4);
                if (sz < 8 || pos + int(sz) > d.size()) break;
                top << QString::fromLatin1(type);
                if (type == "moof") {
                    ++moofs;
                    // trafs: tfhd (id), tfdt, trun (n, offset)
                    int p = pos + 8;
                    while (p < pos + int(sz)) {
                        const uint32_t bs = be32(p);
                        if (bs < 8) break;
                        if (d.mid(p + 4, 4) == "traf") {
                            const int tf = p + 8;
                            const uint32_t id = be32(tf + 12);
                            const int tfdtAt = tf + be32(tf);
                            const uint64_t t = uint64_t(be32(tfdtAt + 12)) << 32 | be32(tfdtAt + 16);
                            const int trunAt = tfdtAt + be32(tfdtAt);
                            const uint32_t n = be32(trunAt + 12), off = be32(trunAt + 16);
                            const int mdatAt = pos + int(sz);
                            if (d.mid(mdatAt + 4, 4) != "mdat" || off < sz + 8 || pos + int(off) > mdatAt + int(be32(mdatAt))) offsetsOk = false;
                            if (id == 1) { vSamples += int(n); if (moofs > 1 && t <= lastVt) tfdtUp = false; lastVt = t; }
                            else aSamples += int(n);
                        }
                        p += int(bs);
                    }
                }
                pos += int(sz);
            }
            CHECK(pos == d.size() && top.value(0) == "ftyp" && top.value(1) == "moov" && d.contains("avcC") && d.contains("esds") && d.contains("mvex"),
                  "MP4: ftyp + moov (avcC, esds, mvex) y cajas completas (%s…)", qPrintable(top.mid(0, 4).join(' ')));
            CHECK(moofs >= 2 && offsetsOk && tfdtUp && vSamples >= 100 && vSamples <= 152 && aSamples >= 200 && aSamples <= 240,
                  "%d fragmentos de ~2 s, %d cuadros y %d tramas AAC con offsets válidos", moofs, vSamples, aSamples);
            CHECK(jx::mp4::FragmentedWriter::esds(QByteArray("\x11\x90", 2)).contains(QByteArray("\x05\x80\x80\x80\x02\x11\x90", 7)),
                  "esds con la configuración AAC");
        }
        {
            FakeRtmpServer srv;
            srv.rejectKey = true;
            srv.start();
            jx::VideoStreamer vs;
            jx::VideoStreamer::Config c;
            c.server = QString("rtmp://127.0.0.1:%1/live").arg(srv.port.load());
            c.key = "mala"; c.width = 320; c.height = 180; c.threads = 1;
            QString err;
            vs.start(c, 48000, &err);
            QElapsedTimer t; t.start();
            while (vs.state() != jx::VideoStreamer::Error && t.elapsed() < 5000) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            CHECK(vs.state() == jx::VideoStreamer::Error && vs.lastError().contains("Clave"), "clave rechazada: «%s»", qPrintable(vs.lastError()));
            vs.stop();
        }
        {
            jx::VideoStreamer vs;
            jx::VideoStreamer::Config c;
            c.server = "rtmp://127.0.0.1:1/live"; c.key = "x"; c.width = 320; c.height = 180; c.threads = 1; c.retrySeconds = 1;
            QString err;
            vs.start(c, 48000, &err);
            QElapsedTimer t; t.start();
            while (vs.reconnects() < 1 && t.elapsed() < 6000) std::this_thread::sleep_for(std::chrono::milliseconds(20));
            CHECK(vs.state() == jx::VideoStreamer::Retrying && vs.reconnects() >= 1 && !vs.lastError().isEmpty(),
                  "sin servidor: reintenta solo («%s»)", qPrintable(vs.lastError()));
            vs.stop();
            CHECK(vs.state() == jx::VideoStreamer::Off, "detener corta los reintentos");
        }
        {
            // Imagen del programa: visuales siempre, con efecto
            jx::AudioEngine eng(2);
            eng.prepareOffline(48000);
            jx::VisualController vcx(&eng, nullptr, nullptr, nullptr);
            vcx.setMode(1); vcx.setShowTitle(false); vcx.setEffect(int(jx::VideoFx::Caleidoscopio));
            jx::StreamController sc(&eng, nullptr, nullptr, nullptr, nullptr, &vcx, nullptr);
            const QImage fr = sc.composeFrame(QSize(320, 180));
            bool sym = true;
            for (int yy = 0; yy < 180; yy += 7) for (int xx = 0; xx < 160; xx += 5) if (fr.pixel(xx, yy) != fr.pixel(319 - xx, yy)) sym = false;
            CHECK(fr.size() == QSize(320, 180) && sym && fr.pixel(160, 90) != qRgb(0, 0, 0),
                  "la imagen del programa lleva los visuales y el efecto (caleidoscopio)");
            CHECK(jx::StreamController::defaultServer(0).contains("youtube") && jx::StreamController::defaultServer(1).startsWith("rtmps://")
                  && jx::StreamController::defaultServer(2).contains("twitch"), "servidores de YouTube, Facebook (rtmps) y Twitch");
            vcx.setMode(0); vcx.setShowTitle(true); vcx.setEffect(0);
        }
    }

    std::printf("\n[25] Cámara web encima\n");
    {
        jx::CameraLook look;
        const QRectF area(0, 0, 1280, 720);
        look.sizePercent = 25; look.shape = jx::CameraLook::Rounded;
        const QRectF br = jx::cameraRect(area, QSize(1280, 720), look);
        look.position = jx::CameraLook::TopLeft;
        const QRectF tl = jx::cameraRect(area, QSize(640, 480), look);
        look.shape = jx::CameraLook::Circle;
        const QRectF ci = jx::cameraRect(area, QSize(1280, 720), look);
        CHECK(std::abs(br.width() - 320) < 0.5 && std::abs(br.height() - 180) < 0.5 && br.right() < 1280 && br.bottom() < 720 && br.left() > 900
              && tl.left() < 40 && tl.top() < 40 && std::abs(tl.height() - 240) < 0.5 && std::abs(ci.width() - ci.height()) < 0.5,
              "recuadro: esquina, 16:9 o 4:3 según la cámara, círculo cuadrado");

        QImage cam(160, 90, QImage::Format_RGB32);   // mitad izquierda roja, derecha azul
        for (int yy = 0; yy < 90; ++yy) for (int xx = 0; xx < 160; ++xx) cam.setPixel(xx, yy, xx < 80 ? qRgb(255, 0, 0) : qRgb(0, 0, 255));
        auto canvas = [] { QImage c(640, 360, QImage::Format_RGB32); c.fill(Qt::black); return c; };
        jx::CameraLook l2; l2.sizePercent = 30; l2.mirror = true;
        QImage c1 = canvas();
        { QPainter p(&c1); jx::drawCamera(&p, QRectF(0, 0, 640, 360), cam, l2); }
        const QRectF r1 = jx::cameraRect(QRectF(0, 0, 640, 360), cam.size(), l2);
        const QRgb leftIn = c1.pixel(int(r1.left() + r1.width() * 0.25), int(r1.center().y()));
        const QRgb rightIn = c1.pixel(int(r1.left() + r1.width() * 0.75), int(r1.center().y()));
        l2.mirror = false;
        QImage c2 = canvas();
        { QPainter p(&c2); jx::drawCamera(&p, QRectF(0, 0, 640, 360), cam, l2); }
        CHECK(qBlue(leftIn) > 200 && qRed(rightIn) > 200 && qRed(c2.pixel(int(r1.left() + r1.width() * 0.25), int(r1.center().y()))) > 200
              && c1.pixel(20, 20) == qRgb(0, 0, 0),
              "espejo: con espejo la izquierda se ve a la derecha; sin espejo, tal cual; el resto no se toca");
        jx::CameraLook l3; l3.shape = jx::CameraLook::Circle; l3.sizePercent = 30;
        QImage c3 = canvas();
        { QPainter p(&c3); jx::drawCamera(&p, QRectF(0, 0, 640, 360), cam, l3); }
        const QRectF r3 = jx::cameraRect(QRectF(0, 0, 640, 360), cam.size(), l3);
        const QRgb corner = c3.pixel(int(r3.left()) + 3, int(r3.top()) + 3), mid = c3.pixel(int(r3.left() + r3.width() * 0.3), int(r3.center().y()));
        const QRgb edge = c3.pixel(int(r3.center().x()), int(r3.top()) + 1);
        CHECK(qRed(corner) < 30 && qBlue(corner) < 30 && (qRed(mid) > 200 || qBlue(mid) > 200) && qRed(edge) > 180 && qGreen(edge) > 80,
              "círculo: las esquinas quedan fuera y lleva borde dorado (esq %06x, centro %06x, borde %06x)", corner & 0xffffff, mid & 0xffffff, edge & 0xffffff);
        jx::CameraLook l4; l4.fullscreen = true; l4.mirror = false;
        QImage c4 = canvas();
        { QPainter p(&c4); jx::drawCamera(&p, QRectF(0, 0, 640, 360), cam, l4); }
        CHECK(qRed(c4.pixel(5, 5)) > 200 && qBlue(c4.pixel(634, 354)) > 200, "pantalla completa: la cámara ocupa todo");

        // En la imagen del video en vivo
        jx::AudioEngine eng(2);
        eng.prepareOffline(48000);
        jx::VisualController vcx(&eng, nullptr, nullptr, nullptr);
        vcx.setMode(1); vcx.setShowTitle(false);   // (la pantalla de espera dibuja texto: requiere aplicación gráfica)
        jx::CameraController camc;
        camc.setFullscreen(false); camc.setPosition(0); camc.setSizePercent(28); camc.setShape(0); camc.setOnStream(true);
        jx::StreamController sc(&eng, nullptr, nullptr, nullptr, nullptr, &vcx, nullptr);
        sc.setCamera(&camc);
        QImage green(320, 180, QImage::Format_RGB32); green.fill(qRgb(0, 220, 0));
        const QImage before = sc.composeFrame(QSize(640, 360));
        camc.setTestFrame(green);
        const QImage withCam = sc.composeFrame(QSize(640, 360));
        const QRectF rc = jx::cameraRect(QRectF(0, 0, 640, 360), green.size(), camc.look());
        const QPoint pc = rc.center().toPoint();
        camc.setOnStream(false);
        const QImage hidden = sc.composeFrame(QSize(640, 360));
        camc.setOnStream(true); camc.setFullscreen(true);
        const QImage full = sc.composeFrame(QSize(640, 360));
        auto isGreen = [](QRgb c) { return qRed(c) < 40 && qGreen(c) > 200 && qBlue(c) < 40; };
        CHECK(camc.active() && isGreen(withCam.pixel(pc)) && !isGreen(before.pixel(pc)) && !isGreen(hidden.pixel(pc))
              && isGreen(full.pixel(30, 30)) && !isGreen(withCam.pixel(30, 30)),
              "video en vivo: la cámara sale en su esquina, se puede ocultar y poner a pantalla completa");
        camc.setFullscreen(false); vcx.setMode(0); vcx.setShowTitle(true);
#ifdef JX_HAVE_VIDEO
        // Cuadro YUYV (como el de muchas cámaras web) → RGB
        QVideoFrame vf(QVideoFrameFormat(QSize(4, 2), QVideoFrameFormat::Format_YUYV));
        bool yuyvOk = false;
        if (vf.map(QVideoFrame::WriteOnly)) {
            uchar* b = vf.bits(0);
            const int bpl = vf.bytesPerLine(0);
            for (int yy = 0; yy < 2; ++yy) {
                uchar* r = b + yy * bpl;
                const uchar px[8] = {235, 128, 235, 128, 63, 102, 63, 240};   // blanco, blanco, rojo, rojo (BT.601 aprox.)
                std::memcpy(r, px, 8);
            }
            vf.unmap();
            const QImage im = jx::DeckVideo::frameToImage(vf);
            yuyvOk = im.width() == 4 && qRed(im.pixel(0, 0)) > 240 && qGreen(im.pixel(0, 0)) > 240 && qRed(im.pixel(3, 1)) > 200 && qGreen(im.pixel(3, 1)) < 90;
        }
        CHECK(yuyvOk, "cuadros YUYV de cámara web se convierten a color");
#endif
    }

    std::printf("\n[26] Micrófono del DJ y talkover\n");
    {
        const int msr = 48000;
        auto feed = [&](jx::MicChannel& m, const std::vector<float>& in, std::vector<float>* outMic, std::vector<float>* outDuck) {
            std::vector<float> mic(256), duck(256);
            for (size_t pos = 0; pos + 256 <= in.size(); pos += 256) {
                m.pushInput(in.data() + pos, 256);
                m.process(mic.data(), duck.data(), 256);
                if (outMic) outMic->insert(outMic->end(), mic.begin(), mic.end());
                if (outDuck) outDuck->insert(outDuck->end(), duck.begin(), duck.end());
            }
        };
        auto tone = [&](double hz, double amp, double secs) {
            std::vector<float> v(size_t(secs * msr));
            for (size_t i = 0; i < v.size(); ++i) v[i] = float(amp * std::sin(2 * M_PI * hz * i / msr));
            return v;
        };
        auto rms = [](const std::vector<float>& v, size_t a, size_t b) {
            double s = 0; b = std::min(b, v.size());
            for (size_t i = a; i < b; ++i) s += double(v[i]) * v[i];
            return b > a ? std::sqrt(s / double(b - a)) : 0.0;
        };
        {
            jx::MicChannel m; m.prepare(msr);
            m.on = true; m.talkover = jx::MicChannel::TalkAuto; m.duckDb = -12; m.gateDb = -80; m.compressor = false;
            std::vector<float> in = tone(300, 0.3, 1.0), silence(size_t(1.6 * msr), 0.f);
            in.insert(in.end(), silence.begin(), silence.end());
            std::vector<float> mic, duck;
            feed(m, in, &mic, &duck);
            // la entrada llega con ~10 ms de colchón; buscar cuándo baja la música
            size_t down = 0; while (down < duck.size() && duck[down] > 0.3f) ++down;
            const double downMs = down * 1000.0 / msr;
            const float during = duck[size_t(0.8 * msr)];
            const float after15 = duck[size_t(2.5 * msr)];
            const float atHold = duck[size_t(1.3 * msr)];
            CHECK(downMs < 200 && std::abs(during - 0.251f) < 0.02f && atHold < 0.35f && after15 > 0.85f,
                  "talkover: la música baja %.0f dB en %.0f ms al hablar, espera al callar y vuelve (%.2f a 1,5 s)",
                  20 * std::log10(during), downMs, after15);
            CHECK(rms(mic, size_t(0.3 * msr), size_t(0.8 * msr)) > 0.18 && rms(mic, size_t(1.4 * msr), size_t(2.4 * msr)) < 0.001,
                  "la voz pasa a la mezcla y el silencio queda en silencio");
        }
        {
            jx::MicChannel m; m.prepare(msr);
            m.on = true; m.talkover = jx::MicChannel::TalkOff; m.gateDb = -80; m.compressor = false; m.lowCut = true;
            std::vector<float> lo, hi, duck;
            feed(m, tone(40, 0.3, 0.6), &lo, &duck);
            feed(m, tone(1000, 0.3, 0.6), &hi, nullptr);
            const double rlo = rms(lo, size_t(0.3 * msr), lo.size()), rhi = rms(hi, size_t(0.3 * msr), hi.size());
            CHECK(rlo < rhi * 0.35 && rhi > 0.19 && *std::min_element(duck.begin(), duck.end()) > 0.999f,
                  "filtro de graves: 40 Hz baja %.0f dB, 1 kHz pasa; sin talkover la música no se toca", 20 * std::log10(rlo / rhi));
        }
        {
            jx::MicChannel g; g.prepare(msr);
            g.on = true; g.talkover = jx::MicChannel::TalkOff; g.compressor = false; g.lowCut = false; g.gateDb = -50;
            std::vector<float> withGate, noGate;
            feed(g, tone(500, 0.001, 0.8), &withGate, nullptr);   // ruido de fondo a -60 dB
            g.gateDb = -80;
            feed(g, tone(500, 0.001, 0.8), &noGate, nullptr);
            CHECK(rms(withGate, size_t(0.5 * msr), withGate.size()) < 0.00005 && rms(noGate, size_t(0.5 * msr), noGate.size()) > 0.0005,
                  "quitar ruido: el zumbido de fondo desaparece con la compuerta y se oye sin ella");
        }
        {
            jx::MicChannel c; c.prepare(msr);
            c.on = true; c.talkover = jx::MicChannel::TalkAlways; c.duckDb = -18; c.gateDb = -80; c.compressor = true;
            std::vector<float> quiet, loud, duck;
            feed(c, tone(400, 0.05, 0.6), &quiet, &duck);
            feed(c, tone(400, 0.8, 0.6), &loud, nullptr);
            const double rq = rms(quiet, size_t(0.3 * msr), quiet.size()), rl = rms(loud, size_t(0.3 * msr), loud.size());
            CHECK(rl / rq < 6.0 && std::abs(duck.back() - 0.126f) < 0.02f,
                  "compresor: 24 dB de diferencia en la entrada quedan en %.1f dB; «siempre» baja la música %.0f dB", 20 * std::log10(rl / rq), 20 * std::log10(duck.back()));
            c.on = false;
            std::vector<float> off, duckOff;
            feed(c, tone(400, 0.5, 2.5), &off, &duckOff);
            CHECK(rms(off, size_t(0.2 * msr), off.size()) < 0.0001 && duckOff.back() > 0.97f, "micrófono cerrado: nada de voz y la música vuelve");
        }
        {
            // En el motor: voz sólo a la transmisión (no a las bocinas)
            struct Cap : jx::AudioTap { std::vector<float> d; void push(const float* s, int n) override { d.insert(d.end(), s, s + 2 * n); } };
            jx::AudioEngine eng(2);
            eng.prepareOffline(msr);
            Cap cap;
            eng.setTap(0, &cap);
            jx::MicChannel& m = eng.mic();
            m.on = true; m.gateDb = -80; m.compressor = false; m.toSpeakers = false; m.toStream = true;
            const auto v = tone(500, 0.3, 0.5);
            std::vector<float> out(512 * 2), spk;
            for (size_t pos = 0; pos + 512 <= v.size(); pos += 512) {
                m.pushInput(v.data() + pos, 512);
                eng.render(out.data(), 512);
                spk.insert(spk.end(), out.begin(), out.end());
            }
            const double rSpk = rms(spk, spk.size() / 2, spk.size()), rStr = rms(cap.d, cap.d.size() / 2, cap.d.size());
            m.toSpeakers = true;
            for (size_t pos = 0; pos + 512 <= v.size(); pos += 512) { m.pushInput(v.data() + pos, 512); eng.render(out.data(), 512); }
            const double rSpk2 = rms(out, 0, out.size());
            eng.setTap(0, nullptr);
            m.on = false;
            CHECK(rSpk < 0.0005 && rStr > 0.15 && rSpk2 > 0.15, "destinos: sólo a la transmisión (bocinas %.4f, transmisión %.2f) y luego también a las bocinas", rSpk, rStr);
        }
        {
            // Controlador con la voz de prueba en tiempo real
            qputenv("JX_FAKE_MIC", "1");
            jx::AudioEngine eng(2);
            eng.prepareOffline(msr);
            jx::MicController mc(&eng);
            mc.setTalkover(1); mc.setGate(true);
            mc.setOn(true);
            bool talked = false; double minDuck = 1;
            std::vector<float> out(480 * 2);
            QElapsedTimer t; t.start();
            auto next = std::chrono::steady_clock::now();
            while (t.elapsed() < 2200) {
                eng.render(out.data(), 480);
                talked = talked || mc.talking();
                minDuck = std::min(minDuck, mc.duck());
                next += std::chrono::milliseconds(10);
                std::this_thread::sleep_until(next);
            }
            CHECK(mc.capturing() && mc.on() && talked && minDuck < 0.3 && mc.devices().value(0) == "Micrófono de prueba",
                  "controlador: abre el micrófono de prueba, detecta la voz y baja la música (%.2f)", minDuck);
            mc.setOn(false);
            pump(400);
            CHECK(!mc.on() && !mc.capturing(), "al cerrar el micrófono se libera la entrada");
            qunsetenv("JX_FAKE_MIC");
        }
    }

    std::printf("\n[27] Pide-MX: peticiones del público\n");
    {
        jx::RequestServer rs;
        qint64 clock = 1'000'000;
        rs.setClock([&]() { return clock; });
        rs.setSearch([](const QString& q, int limit) {
            QList<jx::RequestServer::Track> all = {
                {11, "/musica/sube.mp3", "Sube", "Jocker", 200, 126},
                {12, "/musica/baja.mp3", "Baja <b>", "Los Ñ", 185, 98},
                {13, "/musica/canción.mp3", "Canción", "Árbol", 230, 120}};
            QList<jx::RequestServer::Track> out;
            for (const auto& t : all)
                if (t.title.contains(q, Qt::CaseInsensitive) || t.artist.contains(q, Qt::CaseInsensitive)) out << t;
            return out.mid(0, limit);
        });
        jx::RequestServer::Config cfg;
        cfg.port = 0;
        cfg.name = "Boda <Ana>";
        cfg.maxPending = 2;
        cfg.cooldownSec = 30;
        QString err;
        CHECK(rs.start(cfg, &err) && rs.port() > 0, "servidor de peticiones en el puerto %d %s", rs.port(), qPrintable(err));
        rs.setNowPlaying("Jocker - Sube");
        auto http = [&](const QByteArray& method, const QByteArray& path, const QByteArray& guest = {}, const QByteArray& body = {}) {
            QTcpSocket s;
            s.connectToHost(QHostAddress::LocalHost, quint16(rs.port()));
            s.waitForConnected(3000);
            QByteArray req = method + " " + path + " HTTP/1.1\r\nHost: x\r\n";
            if (!guest.isEmpty()) req += "X-Guest: " + guest + "\r\n";
            if (!body.isEmpty()) req += "Content-Type: application/json\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n";
            req += "\r\n";
            // El cuerpo llega en otro paquete, como pasa a veces en la red real
            s.write(req);
            s.flush();
            pump(30);
            if (!body.isEmpty()) s.write(body);
            QByteArray r;
            QElapsedTimer t; t.start();
            while (t.elapsed() < 3000) {
                pump(10);
                if (s.waitForReadyRead(20)) r += s.readAll();
                if (s.state() != QAbstractSocket::ConnectedState) { r += s.readAll(); break; }
            }
            return r;
        };
        auto bodyJson = [](const QByteArray& r) { return QJsonDocument::fromJson(r.mid(r.indexOf("\r\n\r\n") + 4)).object(); };

        const QByteArray page = http("GET", "/");
        CHECK(page.startsWith("HTTP/1.0 200 OK") && page.contains("text/html") && page.contains("Boda &lt;Ana&gt;") &&
              page.contains("/api/search") && !page.contains("%1"), "página para el celular (título escapado)");
        const QJsonObject st = bodyJson(http("GET", "/api/status"));
        CHECK(st.value("open").toBool() && st.value("now").toString() == "Jocker - Sube" && st.value("allowText").toBool(), "estado: abierto y qué suena");
        const QJsonArray found = bodyJson(http("GET", "/api/search?q=sub", "aaaaaaaa1")).value("results").toArray();
        CHECK(found.size() == 1 && found[0].toObject().value("title").toString() == "Sube" && found[0].toObject().value("id").toString() == "11" &&
              !http("GET", "/api/search?q=sub").contains("/musica/"), "búsqueda: devuelve la pista sin revelar rutas");
        http("GET", "/api/search?q=a", "aaaaaaaa1");   // el público "ve" las tres

        QJsonObject r1 = bodyJson(http("POST", "/api/request", "aaaaaaaa1", R"({"track":"11","name":"Ana","message":"¡para los novios!"})"));
        CHECK(r1.value("ok").toBool() && r1.value("position").toInt() == 1, "pedir una canción de la biblioteca (lugar %d)", r1.value("position").toInt());
        QJsonObject r2 = bodyJson(http("POST", "/api/request", "aaaaaaaa1", R"({"track":"12"})"));
        CHECK(!r2.value("ok").toBool() && r2.value("error").toString().contains("Espera"), "hay que esperar entre peticiones: «%s»",
              qPrintable(r2.value("error").toString()));
        clock += 31'000;
        r2 = bodyJson(http("POST", "/api/request", "aaaaaaaa1", R"({"text":"  La   Bamba – Ritchie Valens "})"));
        CHECK(r2.value("ok").toBool(), "pedir una canción que no está en la biblioteca (texto libre)");
        clock += 31'000;
        QJsonObject r3 = bodyJson(http("POST", "/api/request", "aaaaaaaa1", R"({"track":"13"})"));
        CHECK(!r3.value("ok").toBool() && r3.value("error").toString().contains("2 peticiones"), "límite de peticiones pendientes por persona");
        // Otro invitado pide la misma: cuenta como voto y sube en la lista
        QJsonObject r4 = bodyJson(http("POST", "/api/request", "bbbbbbbb2", R"({"text":"la bamba - ritchie valens"})"));
        CHECK(r4.value("ok").toBool() && r4.value("id").toInt() == r2.value("id").toInt() && rs.find(r2.value("id").toInt())->votes() == 2,
              "pedir otra vez la misma suma un voto (sin acentos ni mayúsculas)");
        QJsonObject v = bodyJson(http("POST", "/api/vote", "cccccccc3", "{\"id\":" + QByteArray::number(r2.value("id").toInt()) + "}"));
        QJsonObject v2 = bodyJson(http("POST", "/api/vote", "cccccccc3", "{\"id\":" + QByteArray::number(r2.value("id").toInt()) + "}"));
        CHECK(v.value("ok").toBool() && !v2.value("ok").toBool(), "un voto por persona");
        QList<jx::RequestServer::Request> list = rs.requests();
        CHECK(list.size() == 2 && list[0].votes() == 3 && list[0].trackId == 0 && list[0].title == "La Bamba – Ritchie Valens",
              "la más votada va primero (%d votos)", list.value(0).votes());
        const QJsonArray q1 = bodyJson(http("GET", "/api/queue", "aaaaaaaa1")).value("requests").toArray();
        CHECK(q1.size() == 2 && q1[1].toObject().value("mine").toBool() && q1[1].toObject().value("by").toString() == "Ana", "lista pública: marca las mías");
        CHECK(bodyJson(http("POST", "/api/request", "dddddddd4", R"({"track":"999"})")).value("error").toString().contains("biblioteca") &&
              !bodyJson(http("POST", "/api/request", "dddddddd4", "no es json")).value("ok").toBool(), "pistas inventadas o datos rotos: rechazados");

        // Lado del DJ
        const int sube = r1.value("id").toInt();
        rs.setStatus(sube, jx::RequestServer::Status::Accepted);
        CHECK(rs.markPlayed("/musica/sube.mp3") == 1 && rs.find(sube)->status == jx::RequestServer::Status::Played,
              "al sonar en un deck se marca como tocada");
        rs.setStatus(r2.value("id").toInt(), jx::RequestServer::Status::Rejected);
        const QJsonArray q2 = bodyJson(http("GET", "/api/queue", "bbbbbbbb2")).value("requests").toArray();
        const QJsonArray q3 = bodyJson(http("GET", "/api/queue", "aaaaaaaa1")).value("requests").toArray();
        CHECK(q2.size() == 1 && q3.size() == 2, "las rechazadas sólo las ve quien las pidió (%d / %d)", int(q2.size()), int(q3.size()));
        rs.setOpen(false);
        CHECK(bodyJson(http("POST", "/api/request", "eeeeeeee5", R"({"track":"12"})")).value("error").toString().contains("no está recibiendo"),
              "con las peticiones en pausa no entran nuevas");
        rs.setOpen(true);
        rs.clearFinished();
        CHECK(rs.requests().isEmpty() && rs.pendingCount() == 0, "limpiar tocadas y rechazadas");
        jx::RequestServer::Config noText = cfg;
        noText.allowText = false;
        rs.setConfig(noText);
        CHECK(!bodyJson(http("POST", "/api/request", "ffffffff6", R"({"text":"algo"})")).value("ok").toBool(), "texto libre desactivado");
        CHECK(http("GET", "/nada").startsWith("HTTP/1.0 404") && http("DELETE", "/").startsWith("HTTP/1.0 405"), "rutas y métodos desconocidos");
        rs.stop();
        CHECK(!rs.running() && rs.port() == 0, "detener Pide-MX");
    }

    {
        std::printf("\n[28] Asistente: qué tocar después y letras sincronizadas\n");
        using jx::Suggester;
        int kind = -1;
        CHECK(Suggester::harmonic("8A", "8A", &kind) == 1.0 && kind == 0, "misma tonalidad");
        CHECK(Suggester::harmonic("8A", "9A") > 0.8 && Suggester::harmonic("8A", "7A") > 0.8 && Suggester::harmonic("8A", "8B") > 0.8,
              "vecinas y relativa compatibles");
        CHECK(Suggester::harmonic("12A", "1A") > 0.8, "la rueda da la vuelta (12A → 1A)");
        CHECK(Suggester::harmonic("8A", "3B") < 0.3, "tonalidades que chocan");
        double ratio = 1;
        CHECK(Suggester::tempo(126, 127, &ratio) == 1.0, "tempo casi igual");
        CHECK(Suggester::tempo(140, 70, &ratio) == 1.0 && std::abs(ratio - 1.0) < 1e-9, "medio tiempo cuenta como el mismo (140 ↔ 70)");
        CHECK(Suggester::tempo(126, 160) < 0.1, "tempo muy distinto");

        auto tr = [](const char* p, const char* a, const char* k, double bpm, const char* g = "House", int plays = 0) {
            jx::SuggestTrack t; t.path = p; t.title = QString(p).section('/', -1); t.artist = a; t.key = k; t.bpm = bpm; t.genre = g; t.playCount = plays; return t;
        };
        const jx::SuggestTrack cur = tr("/m/actual.mp3", "DJ Uno", "8A", 126);
        const QVector<jx::SuggestTrack> lib = {
            tr("/m/ideal.mp3", "Otra", "8A", 126, "House", 3),
            tr("/m/vecina.mp3", "Tres", "9A", 127),
            tr("/m/sube.mp3", "Cuatro", "10A", 129),
            tr("/m/baja.mp3", "Cinco", "7A", 122),
            tr("/m/choca.mp3", "Seis", "3B", 126),
            tr("/m/lenta.mp3", "Siete", "8A", 90, "Balada"),
            tr("/m/mismoartista.mp3", "DJ Uno", "8A", 126),
            tr("/m/yasono.mp3", "Ocho", "8A", 126),
            tr("/m/actual.mp3", "DJ Uno", "8A", 126),
        };
        const QSet<QString> excl = {"/m/yasono.mp3"};
        const auto keep = Suggester::suggest(cur, lib, excl, Suggester::Keep, 10);
        CHECK(!keep.isEmpty() && keep.first().track.path == "/m/ideal.mp3", "mantener: primero la de misma tonalidad y tempo (%s)",
              keep.isEmpty() ? "-" : qPrintable(keep.first().track.path));
        bool noneExcluded = true; int posChoca = -1, posArtista = -1, posVecina = -1;
        for (int i = 0; i < keep.size(); ++i) {
            const QString& p = keep[i].track.path;
            if (p == "/m/yasono.mp3" || p == "/m/actual.mp3") noneExcluded = false;
            if (p == "/m/choca.mp3") posChoca = i;
            if (p == "/m/mismoartista.mp3") posArtista = i;
            if (p == "/m/vecina.mp3") posVecina = i;
        }
        CHECK(noneExcluded && keep.size() == 7, "no sugiere lo que ya sonó ni la que suena (%d)", int(keep.size()));
        CHECK(posVecina >= 0 && posChoca > posVecina, "la que choca queda por debajo de la vecina");
        CHECK(posArtista > 0, "el mismo artista no va primero");
        CHECK(keep.first().reasons.join(" ").contains("misma tonalidad") && keep.first().score > 80,
              "motivos legibles: %s (%.0f)", qPrintable(keep.first().reasons.join(" · ")), keep.first().score);
        const auto up = Suggester::suggest(cur, lib, excl, Suggester::Up, 3);
        const auto down = Suggester::suggest(cur, lib, excl, Suggester::Down, 3);
        auto rank = [](const QVector<jx::Suggestion>& v, const char* p) { for (int i = 0; i < v.size(); ++i) if (v[i].track.path == p) return i; return 99; };
        CHECK(rank(up, "/m/sube.mp3") < rank(up, "/m/baja.mp3") && rank(up, "/m/sube.mp3") < 3, "subir: prefiere más rápida y +1/+2 en la rueda");
        CHECK(rank(down, "/m/baja.mp3") < rank(down, "/m/sube.mp3") && rank(down, "/m/baja.mp3") < 3, "bajar: prefiere más lenta");
        CHECK(Suggester::suggest(cur, lib, excl, Suggester::Keep, 2).size() == 2, "respeta el máximo pedido");

        // LRCLIB falso
        const QByteArray synced = "[00:01.00]Primera línea\n[00:03.50]Segunda línea\n";
        const QByteArray searchJson = QByteArray(R"([{"duration":300,"syncedLyrics":"[00:01.00]Otra versión"},)") +
                                      R"({"duration":200,"syncedLyrics":null,"plainLyrics":"sin tiempos"},)" +
                                      R"({"duration":181,"syncedLyrics":"[00:01.00]Primera línea\n[00:03.50]Segunda línea\n"}])";
        CHECK(jx::LyricsFinder::pickSynced(searchJson, 180) == QString::fromUtf8(synced), "elige la letra sincronizada de duración parecida");
        CHECK(jx::LyricsFinder::pickSynced(searchJson, 240).isEmpty(), "descarta otras versiones (duración distinta)");
        QTcpServer lrclib;
        lrclib.listen(QHostAddress::LocalHost, 0);
        QStringList seen;
        QObject::connect(&lrclib, &QTcpServer::newConnection, [&]() {
            QTcpSocket* c = lrclib.nextPendingConnection();
            QObject::connect(c, &QTcpSocket::readyRead, c, [&, c]() {
                const QByteArray req = c->readAll();
                const QByteArray target = req.split(' ').value(1);
                seen << QString::fromUtf8(QByteArray::fromPercentEncoding(target));
                QByteArray body, status = "200 OK";
                if (target.startsWith("/api/get") && target.contains("Exacta")) body = R"({"duration":180,"syncedLyrics":"[00:02.00]Exacta"})";
                else if (target.startsWith("/api/get")) { status = "404 Not Found"; body = R"({"code":404})"; }
                else if (target.startsWith("/api/search") && target.contains("Nada")) body = "[]";
                else body = searchJson;
                c->write("HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " + QByteArray::number(body.size()) +
                         "\r\nConnection: close\r\n\r\n" + body);
                c->disconnectFromHost();
            });
            QObject::connect(c, &QTcpSocket::disconnected, c, &QObject::deleteLater);
        });
        QTemporaryDir lyrDir;
        jx::LyricsFinder finder;
        finder.setBaseUrl(QStringLiteral("http://127.0.0.1:%1").arg(lrclib.serverPort()));
        bool fin = false, ok = false; QString msg;
        QObject::connect(&finder, &jx::LyricsFinder::finished, [&](const QString&, bool o, const QString& m) { fin = true; ok = o; msg = m; });
        auto run = [&](const QString& audio, const QString& artist, const QString& title, double dur) {
            fin = ok = false; msg.clear();
            finder.find(audio, artist, title, dur);
            for (int i = 0; i < 2500 && !fin; ++i) pump(10);   // en Windows y macOS un puerto cerrado tarda ~2 s en fallar
        };
        const QString song = lyrDir.filePath("Artista - Canción.mp3");
        run(song, "Artista", "Canción", 180);
        QFile lrcFile(lyrDir.filePath("Artista - Canción.lrc"));
        CHECK(fin && ok && lrcFile.open(QIODevice::ReadOnly) && lrcFile.readAll() == synced, "sin coincidencia exacta busca y guarda el .lrc junto a la canción (%s)", qPrintable(msg));
        CHECK(seen.size() == 2 && seen[0].contains("track_name=Canción") && seen[0].contains("artist_name=Artista") && seen[0].contains("duration=180")
              && seen[1].startsWith("/api/search"), "consulta /api/get y luego /api/search");
        jx::Lyrics parsed;
        CHECK(parsed.load(lyrDir.filePath("Artista - Canción.lrc")) && parsed.lines().size() == 2, "la letra descargada se lee como karaoke");
        run(lyrDir.filePath("Exacta.mp3"), "Artista", "Exacta", 180);
        CHECK(ok && seen.size() == 3 && QFile::exists(lyrDir.filePath("Exacta.lrc")), "coincidencia exacta en una sola consulta");
        run(lyrDir.filePath("Nada.mp3"), "", "Nada", 100);
        CHECK(fin && !ok && msg.contains("No hay letra"), "sin resultados lo dice: %s", qPrintable(msg));
        lrclib.close();
        finder.setBaseUrl(QStringLiteral("http://127.0.0.1:1"));
        run(lyrDir.filePath("Otra.mp3"), "A", "Otra", 100);
        CHECK(fin && !ok && msg.startsWith("Sin conexión"), "sin internet avisa: %s", qPrintable(msg));
        CHECK(jx::lyricsCachePath("/solo/lectura/x.mp3").endsWith(".lrc") && jx::lyricsCachePath("/a/x.mp3") != jx::lyricsCachePath("/b/x.mp3"),
              "caché de letras por canción");
    }

    {
        std::printf("\n[29] Vinilos de control (DVS) y mapeos de controladores\n");
        // Señal de timecode sintética: portadora estéreo en cuadratura con modulación de amplitud (como los bits de Serato)
        auto timecode = [&](double carrier, std::function<double(double)> speedAt, double secs, double amp = 0.4, double noise = 0.0) {
            const int n = int(secs * sr);
            std::vector<float> buf(size_t(n) * 4, 0.f);
            std::mt19937 rng(7);
            std::normal_distribution<double> g(0.0, 1.0);
            double ph = 0;
            for (int i = 0; i < n; ++i) {
                ph += 2 * M_PI * carrier / sr * speedAt(double(i) / sr);
                const double am = amp * (1.0 - 0.25 * ((int(ph / (2 * M_PI)) * 2654435761u >> 7) & 1));   // «bits»
                buf[size_t(i) * 4] = float(am * std::cos(ph) + noise * g(rng));
                buf[size_t(i) * 4 + 1] = float(am * std::sin(ph) + noise * g(rng));
            }
            return buf;
        };
        auto decode = [&](jx::TimecodeDecoder& dec, const std::vector<float>& buf) {
            const int frames = int(buf.size() / 4);
            for (int off = 0; off < frames; off += 256) dec.process(buf.data() + size_t(off) * 4, std::min(256, frames - off), 4, 0);
        };
        struct SCase { double carrier, speed; const char* what; };
        for (const SCase& c : {SCase{1000, 1.0, "Serato a 33⅓"}, SCase{1000, 1.08, "Serato +8 %"}, SCase{2000, 0.92, "Traktor −8 %"},
                               SCase{1000, -0.5, "hacia atrás a media velocidad"}, SCase{2000, 3.0, "scratch rápido (×3)"}}) {
            jx::TimecodeDecoder dec;
            dec.setup(sr, c.carrier);
            decode(dec, timecode(c.carrier, [&](double) { return c.speed; }, 0.5, 0.4, 0.01));
            CHECK(dec.signal() && std::abs(dec.speed() - c.speed) < 0.01 * std::max(1.0, std::abs(c.speed)),
                  "%s: velocidad %.3f (esperada %.2f)", c.what, dec.speed(), c.speed);
        }
        {
            jx::TimecodeDecoder dec;
            dec.setup(sr, 1000);
            decode(dec, timecode(1000, [](double) { return 1.0; }, 0.3));
            decode(dec, std::vector<float>(size_t(sr * 0.2) * 4, 0.f));
            CHECK(!dec.signal() && dec.speed() == 0.0, "al levantar la aguja: sin señal y velocidad 0");
            decode(dec, timecode(1000, [](double) { return 1.0; }, 0.3, 0.005, 0.002));
            CHECK(!dec.signal(), "el ruido de fondo no cuenta como disco");
            dec.setSwap(true);
            decode(dec, timecode(1000, [](double) { return 1.0; }, 0.3));
            CHECK(dec.signal() && std::abs(dec.speed() + 1.0) < 0.02, "con izquierda/derecha cruzadas va al revés (%.3f); el botón lo corrige", dec.speed());
            // Respuesta al scratch: de 1 a −1 en un instante
            jx::TimecodeDecoder fast;
            fast.setup(sr, 1000);
            decode(fast, timecode(1000, [](double t) { return t < 0.3 ? 1.0 : -1.0; }, 0.33));
            CHECK(fast.speed() < -0.8, "sigue el cambio de sentido en 30 ms (%.2f)", fast.speed());
        }

        // El tocadiscos mueve la pista del deck
        if (!a.loaded()) { a.load(tmp.filePath("t124.wav")); waitLoaded(a); }
        if (a.playing()) a.playPause();
        a.loopExit();
        a.seekSeconds(20.0);
        { std::vector<float> o(512 * 2); for (int i = 0; i < 8; ++i) eng.render(o.data(), 512); }   // aplica el salto
        std::vector<float> scratchOut(512 * 2);
        auto render = [&](double secs, jx::DvsController& dvs, const std::vector<float>& tc) {
            const int frames = int(tc.size() / 4);
            for (int off = 0; off + 512 <= frames; off += 512) {
                dvs.input().feed(tc.data() + size_t(off) * 4, 512, 4);
                dvs.tick();
                eng.render(scratchOut.data(), 512);
            }
            (void)secs;
        };
        {
            jx::DvsController dvs(&eng, &a, &b);
            dvs.setTestMode(true);
            dvs.setDeckA(true); dvs.setDeckB(true); dvs.setSwapA(false); dvs.setSwapB(false); dvs.setCarrier(0);
            dvs.setOn(true);
            CHECK(dvs.running() && dvs.channels() == 4, "DVS encendido (4 canales)");
            const double p0 = a.positionFrames();
            render(1.0, dvs, timecode(1000, [](double) { return 1.0; }, 1.0));
            const double moved = (a.positionFrames() - p0) / sr;
            CHECK(dvs.signalA() && std::abs(moved - 1.0) < 0.05, "a 33⅓ la pista avanza a velocidad normal (%.3f s en 1 s)", moved);
            CHECK(!dvs.signalB(), "sin disco en el tocadiscos B, el deck B no se toca");
            const double p1 = a.positionFrames();
            render(1.0, dvs, timecode(1000, [](double) { return -0.5; }, 1.0));
            const double back = (a.positionFrames() - p1) / sr;
            CHECK(back < -0.4 && back > -0.6, "girando hacia atrás retrocede (%.3f s)", back);
            const double p2 = a.positionFrames();
            std::vector<float> lifted(size_t(sr) * 4, 0.f);
            render(1.0, dvs, lifted);
            CHECK(std::abs(a.positionFrames() - p2) / sr < 0.05, "al levantar la aguja la pista se queda quieta");
            dvs.setOn(false);
            CHECK(!dvs.running(), "DVS apagado devuelve el deck a sus controles");
        }

        // Modo absoluto: los bits de la portadora dicen en qué lugar del disco está la aguja
        {
            const jx::TimecodeFormat& fmt = *jx::TimecodeFormat::find(0);
            auto lut = std::make_shared<const jx::TimecodeLookup>(fmt);
            CHECK(lut->find(fmt.seed) == 0 && lut->find(fmt.next(fmt.next(fmt.seed))) == 2, "tabla de posiciones de Serato (%d ciclos)", fmt.length);
            // Disco sintético desde el ciclo `start`: en cada pico del canal izquierdo, amplitud alta = bit 1
            auto absTc = [&](int start, double speed, double secs) {
                uint32_t code = fmt.seed;
                for (int k = 0; k < start; ++k) code = fmt.next(code);
                const int n = int(secs * sr);
                std::vector<float> buf(size_t(n) * 4, 0.f);
                double ph = 0;
                int cyc = 0;
                for (int i = 0; i < n; ++i) {
                    ph += 2 * M_PI * fmt.resolution / sr * speed;
                    const int c = int(std::floor((ph + M_PI) / (2 * M_PI)));   // el ciclo cuyo pico está más cerca
                    while (cyc < c) { code = fmt.next(code); ++cyc; }
                    const double am = (code >> (fmt.bits - 1)) & 1 ? 0.5 : 0.35;
                    buf[size_t(i) * 4] = float(am * std::cos(ph));
                    buf[size_t(i) * 4 + 1] = float(am * std::sin(ph));
                }
                return buf;
            };
            jx::TimecodeDecoder dec;
            dec.setup(sr, fmt.resolution);
            dec.setLookup(lut);
            decode(dec, absTc(300000, 1.0, 0.25));
            CHECK(dec.positionValid() && std::abs(dec.position() - 300.25) < 0.01, "posición leída del disco: %.3f s (esperada 300.25)", dec.position());
            decode(dec, std::vector<float>(size_t(sr * 0.1) * 4, 0.f));
            decode(dec, absTc(42000, 1.08, 0.2));
            CHECK(dec.positionValid() && std::abs(dec.position() - (42.0 + 0.2 * 1.08)) < 0.01,
                  "la aguja cae en otro lugar (a +8 %%): %.3f s", dec.position());

            jx::DvsController dvs(&eng, &a, &b);
            dvs.setTestMode(true);
            dvs.setDeckA(true); dvs.setDeckB(false); dvs.setCarrier(0);
            dvs.setAbsolute(true);
            dvs.setOn(true);
            a.seekSeconds(2.0);
            { std::vector<float> o(512 * 2); for (int i = 0; i < 8; ++i) eng.render(o.data(), 512); }
            render(0.3, dvs, absTc(15000, 1.0, 0.3));
            CHECK(dvs.lockedA() && std::abs(a.positionFrames() / sr - 15.3) < 0.1, "needle drop: el deck salta a %.2f s (esperado 15.3)", a.positionFrames() / sr);
            dvs.setOn(false);
            dvs.setAbsolute(false);
        }

        // Mapeos: 14 bits, codificación del plato, luces, plantillas, importar/exportar
        jx::Mixer mx(&eng, {&a, &b});
        jx::MidiManager midi({&a, &b}, &mx);
        midi.clearAll();
        midi.learn("A.volume");
        midi.injectMessage(0xB0, 0x13, 64);
        midi.injectMessage(0xB0, 0x13, 64);
        midi.injectMessage(0xB0, 0x33, 127);   // LSB
        CHECK(std::abs(a.volume() - ((64 << 7) | 127) / 16383.0) < 1e-6, "fader de 14 bits (MSB + LSB): %.5f", a.volume());
        std::vector<std::vector<unsigned char>> leds;
        midi.setLedSink([&](const std::vector<unsigned char>& m) { leds.push_back(m); });
        midi.learn("A.keylock");
        midi.injectMessage(0x90, 0x20, 127);
        midi.injectMessage(0x80, 0x20, 0);
        const bool kl = a.keyLock();
        midi.updateLeds();
        CHECK(!leds.empty() && leds.back()[0] == 0x90 && leds.back()[1] == 0x20 && leds.back()[2] == (kl ? 127 : 0), "la luz del botón sigue al estado (key lock)");
        const size_t sent = leds.size();
        midi.updateLeds();
        CHECK(leds.size() == sent, "las luces sólo se envían al cambiar");
        midi.injectMessage(0x90, 0x20, 127);
        midi.updateLeds();
        CHECK(leds.size() == sent + 1 && leds.back()[2] == (kl ? 0 : 127), "al pulsar de nuevo la luz cambia");
        const QString ddj = QStringLiteral(JX_TEST_DATA_DIR "/../../resources/mapeos/ddj-400.json");
        CHECK(midi.importMapping(ddj) && midi.mappingName().startsWith("Pioneer DJ DDJ-400") && midi.jogEncoding() == 2,
              "plantilla DDJ-400: %s", qPrintable(midi.mappingName()));
        CHECK(midi.bindings().value("A.hotcue8").toString().contains("canal 8") && midi.bindings().value("B.play").toString() == "Nota 11 · canal 2",
              "pads y botones de la plantilla");
        midi.injectMessage(0xB6, 0x1F, 0);
        CHECK(mx.crossfader() == -1.0, "crossfader de la plantilla");
        const QString exported = tmp.filePath("mi-mapeo");
        CHECK(midi.exportMapping(QUrl::fromLocalFile(exported).toString()) && QFile::exists(exported + ".json"), "exportar el mapeo para compartirlo");
        midi.clearAll();
        CHECK(midi.importMapping(exported + ".json") && midi.bindings().size() > 20, "importar un mapeo compartido");
        QFile junk(tmp.filePath("otro.json"));
        junk.open(QIODevice::WriteOnly); junk.write("{\"hola\":1}"); junk.close();
        CHECK(!midi.importMapping(tmp.filePath("otro.json")), "rechaza archivos que no son mapeos");
        const QString pads = QStringLiteral(JX_TEST_DATA_DIR "/../../resources/mapeos/teclado-pads.json");
        CHECK(midi.importMapping(pads) && midi.bindings().value("sampler1").toString().contains("Nota 36"), "plantilla de pads genéricos");
        // Cada plantilla incluida carga y trae lo básico de los dos decks
        QStringList incomplete;
        int presetCount = 0;
        for (const QVariant& pv : midi.presets()) {
            const QString id = pv.toMap().value("id").toString();
            if (id == "teclado-pads") continue;
            ++presetCount;
            const bool ok = midi.importMapping(QStringLiteral(JX_TEST_DATA_DIR "/../../resources/mapeos/%1.json").arg(id));
            const QVariantMap b = midi.bindings();
            for (const char* need : {"A.play", "B.play", "A.cue", "B.cue", "A.jog", "B.jog", "xfader"})
                if (!ok || b.value(QString::fromLatin1(need)).toString().isEmpty()) incomplete << id + ":" + need;
        }
        CHECK(presetCount >= 15 && incomplete.isEmpty(), "%d plantillas de controladores completas%s%s", presetCount,
              incomplete.isEmpty() ? "" : " — faltan: ", qPrintable(incomplete.mid(0, 6).join(", ")));

        // Capa SHIFT: el mismo botón hace otra cosa mientras se mantiene SHIFT
        midi.clearAll();
        midi.learn("shift");
        midi.injectMessage(0x90, 0x40, 127);
        midi.injectMessage(0x80, 0x40, 0);
        midi.learn("A.keylock");
        midi.injectMessage(0x90, 0x21, 127);
        midi.injectMessage(0x80, 0x21, 0);
        midi.learn("A.quantize");
        midi.injectMessage(0x90, 0x40, 127);         // SHIFT pulsado mientras se aprende…
        CHECK(midi.shift() && midi.learning() == "A.quantize", "SHIFT funciona durante el MIDI learn");
        midi.injectMessage(0x90, 0x21, 127);         // …el mismo botón queda en la capa SHIFT
        midi.injectMessage(0x80, 0x21, 0);
        midi.injectMessage(0x80, 0x40, 0);
        CHECK(!midi.shift() && midi.bindings().value("A.keylock").toString() == "Nota 33 · canal 1"
              && midi.bindings().value("A.quantize").toString() == "SHIFT + Nota 33 · canal 1",
              "aprendido en la capa SHIFT (%s)", qPrintable(midi.bindings().value("A.quantize").toString()));
        const bool kl0 = a.keyLock(), q0 = a.quantize();
        midi.injectMessage(0x90, 0x21, 127); midi.injectMessage(0x80, 0x21, 0);
        CHECK(a.keyLock() != kl0 && a.quantize() == q0, "sin SHIFT: función normal (key lock)");
        midi.injectMessage(0x90, 0x40, 127);
        midi.injectMessage(0x90, 0x21, 127); midi.injectMessage(0x80, 0x21, 0);
        CHECK(a.keyLock() != kl0 && a.quantize() != q0, "con SHIFT: segunda función (cuantizar)");
        midi.learn("A.volume");
        midi.injectMessage(0xB0, 7, 10);             // aprendido con SHIFT pulsado, pero no tiene capa normal
        midi.injectMessage(0x80, 0x40, 0);
        a.setVolume(0.5);
        midi.injectMessage(0xB0, 7, 0);
        CHECK(a.volume() == 0.5, "un control sólo en la capa SHIFT no responde sin SHIFT");
        midi.injectMessage(0x90, 0x40, 127);
        midi.injectMessage(0xB0, 7, 127);
        CHECK(a.volume() == 1.0, "…y sí con SHIFT");
        midi.injectMessage(0xB0, 7, 0);
        CHECK(a.volume() == 0.0, "fader en la capa SHIFT");
        midi.injectMessage(0x80, 0x40, 0);
        midi.clearBinding("A.volume");
        // Un botón pulsado con SHIFT se suelta en la misma función aunque SHIFT se suelte antes
        midi.learn("A.cue");
        midi.injectMessage(0x90, 0x22, 127); midi.injectMessage(0x80, 0x22, 0);
        midi.setLearnShift(true);
        CHECK(midi.learnShift(), "capa SHIFT para aprender sin mantener el botón");
        midi.learn("A.censor");
        midi.injectMessage(0x90, 0x22, 127); midi.injectMessage(0x80, 0x22, 0);
        midi.setLearnShift(false);
        CHECK(midi.bindings().value("A.censor").toString() == "SHIFT + Nota 34 · canal 1", "censura en SHIFT + cue");
        a.setReverse(false);
        midi.injectMessage(0x90, 0x40, 127);
        midi.injectMessage(0x90, 0x22, 127);
        CHECK(a.reverse(), "SHIFT + cue: censura mientras se mantiene");
        midi.injectMessage(0x80, 0x40, 0);
        midi.injectMessage(0x80, 0x22, 0);
        CHECK(!a.reverse(), "al soltar cue después de SHIFT la censura termina");
        // Las luces muestran la capa activa
        leds.clear();
        const bool kNow = a.keyLock(), qNow = a.quantize();
        midi.updateLeds();
        auto ledOf = [&](int note) { int v = -1; for (const auto& m : leds) if (m[1] == note) v = m[2]; return v; };
        CHECK(ledOf(0x21) == (kNow ? 127 : 0), "luz del botón: key lock sin SHIFT");
        midi.injectMessage(0x90, 0x40, 127);
        midi.updateLeds();
        CHECK(ledOf(0x21) == (qNow ? 127 : 0) && ledOf(0x40) == 127, "con SHIFT: luz de cuantizar y del propio SHIFT");
        midi.injectMessage(0x80, 0x40, 0);
        // Inicio y borrar hot cues
        a.hotCue(0);
        CHECK(a.hotCues().value(0).toDouble() >= 0, "hot cue 1 fijado");
        midi.learn("A.clearcue1");
        midi.injectMessage(0x90, 0x23, 127); midi.injectMessage(0x80, 0x23, 0);
        midi.injectMessage(0x90, 0x23, 127); midi.injectMessage(0x80, 0x23, 0);
        CHECK(a.hotCues().value(0).toDouble() < 0, "borrar hot cue por MIDI");
        // Se guarda y se recarga con la capa
        CHECK(midi.saveMapping(tmp.filePath("shift.json")), "mapeo con capa SHIFT guardado");
        QFile sj(tmp.filePath("shift.json"));
        sj.open(QIODevice::ReadOnly);
        const QByteArray sjson = sj.readAll();
        midi.clearAll();
        CHECK(sjson.contains("\"shift\": true") && midi.loadMapping(tmp.filePath("shift.json"))
              && midi.bindings().value("A.quantize").toString() == "SHIFT + Nota 33 · canal 1"
              && midi.bindings().value("A.keylock").toString() == "Nota 33 · canal 1", "recargado con su capa SHIFT");
        // Las plantillas con botón SHIFT traen su segunda capa
        QStringList noShift;
        for (const QVariant& pv : midi.presets()) {
            const QString id = pv.toMap().value("id").toString();
            QFile pf(QStringLiteral(JX_TEST_DATA_DIR "/../../resources/mapeos/%1.json").arg(id));
            pf.open(QIODevice::ReadOnly);
            const QJsonObject po = QJsonDocument::fromJson(pf.readAll()).object();
            bool hasShift = false, hasLayer = false;
            for (const QJsonValue& v : po.value("bindings").toArray()) {
                hasShift |= v.toObject().value("action").toString() == "shift";
                const QString act = v.toObject().value("action").toString();
                hasLayer |= v.toObject().value("shift").toBool() || act.contains("clearcue") || act.endsWith(".start");
            }
            // Con botón SHIFT: debe estar asignado. Sin él (SHIFT por hardware): deben venir las segundas funciones.
            if (id != "teclado-pads" && id != "party-mix" && (po.value("hasShiftButton").toBool() ? !hasShift : !hasLayer)) noShift << id;
        }
        CHECK(noShift.isEmpty(), "plantillas con SHIFT y segunda función%s%s", noShift.isEmpty() ? "" : " — faltan: ",
              qPrintable(noShift.join(", ")));
        midi.clearAll();
    }

    {
        std::printf("\n[30] Idiomas: español e inglés\n");
        jx::JsonTranslator en;
        CHECK(en.loadJson(QStringLiteral(JX_TEST_DATA_DIR "/../../resources/i18n/en.json")) && en.size() > 500, "diccionario de inglés (%d frases)", en.size());
        CHECK(en.lookup("🎵  Biblioteca") == "🎵  Library" && en.lookup(" esperando") == " waiting", "traduce frases y fragmentos con espacios");
        CHECK(en.lookup("Sonando deck %1") == "Playing deck %1", "también los textos del motor");
        CHECK(en.lookup("una frase que no existe").isEmpty(), "lo que no está queda en español (no se rompe)");
        // Cada texto marcado en la interfaz debe estar en el diccionario: si alguien agrega uno, esta prueba lo avisa
        QStringList missing;
        const QRegularExpression re(QStringLiteral(R"re(qsTr\("((?:[^"\\]|\\.)*)"\))re"));
        for (const QFileInfo& fi : QDir(QStringLiteral(JX_TEST_DATA_DIR "/../../qml")).entryInfoList({"*.qml"}, QDir::Files)) {
            QFile f(fi.filePath());
            f.open(QIODevice::ReadOnly);
            const QString src = QString::fromUtf8(f.readAll());
            for (auto it = re.globalMatch(src); it.hasNext();) {
                QString k = it.next().captured(1);
                k.replace(QStringLiteral("\\n"), QStringLiteral("\n")).replace(QStringLiteral("\\\""), QStringLiteral("\""));
                if (en.lookup(k).isEmpty()) missing << fi.fileName() + ": " + k;
            }
        }
        CHECK(missing.isEmpty(), "toda la interfaz tiene traducción%s%s", missing.isEmpty() ? "" : " — faltan: ",
              qPrintable(missing.mid(0, 5).join(" | ")));
        QCoreApplication::installTranslator(&en);
        CHECK(QCoreApplication::translate("jx", "Automix apagado") == "Automix off", "traducción activa en la aplicación");
        QCoreApplication::removeTranslator(&en);
        CHECK(QCoreApplication::translate("jx", "Automix apagado") == "Automix apagado", "al volver a español");
    }

    std::printf("\n[31] 4 decks, curvas del crossfader y mezcladora externa\n");
    {
        float l = 0, r = 0;
        jx::AudioEngine::crossfaderGains(0.f, 0, &l, &r);
        CHECK(l == 1.f && r == 1.f, "suave: los dos lados completos al centro");
        jx::AudioEngine::crossfaderGains(0.f, 1, &l, &r);
        CHECK(std::abs(l * l + r * r - 1.f) < 1e-4 && std::abs(l - r) < 1e-4, "mezcla larga: potencia constante al centro (%.3f)", l);
        jx::AudioEngine::crossfaderGains(-0.85f, 2, &l, &r);
        CHECK(l == 1.f && r == 1.f, "corte: el otro lado entra completo casi en el borde");
        jx::AudioEngine::crossfaderGains(-1.f, 2, &l, &r);
        CHECK(l == 1.f && r == 0.f, "corte: en el borde, el otro lado en silencio");

        jx::AudioEngine e4(4);
        e4.prepareOffline(sr, 4);
        jx::DeckController d0(&e4, 0), d1(&e4, 1), d2(&e4, 2), d3(&e4, 3);
        d0.setPartner(&d1); d1.setPartner(&d0); d2.setPartner(&d0); d3.setPartner(&d1);
        const QList<jx::DeckController*> all{&d0, &d1, &d2, &d3};
        for (auto* d : all) d->setPeers(all);
        CHECK(d2.name() == "C" && d3.name() == "D", "decks C y D");
        d0.load(tmp.filePath("t124.wav"));
        d2.load(tmp.filePath("t128.wav"));
        CHECK(waitLoaded(d0) && waitLoaded(d2), "carga en los decks A y C");
        std::vector<float> o4(512 * 4);
        auto run = [&](double secs, std::vector<float>* cap = nullptr) {
            for (int i = 0; i < int(secs * sr / 512); ++i) {
                e4.render(o4.data(), 512);
                if (cap) cap->insert(cap->end(), o4.begin(), o4.end());
            }
        };
        auto chanRms = [](const std::vector<float>& v, int ch) {
            double s2 = 0; size_t n = 0;
            for (size_t i = ch; i < v.size(); i += 4) { s2 += double(v[i]) * v[i]; ++n; }
            return n ? std::sqrt(s2 / n) : 0.0;
        };
        run(0.05);
        d2.playPause();
        std::vector<float> c4;
        run(0.5, &c4);
        CHECK(chanRms(c4, 0) > 0.02, "el deck C suena por el master (RMS %.3f)", chanRms(c4, 0));
        // C va al lado izquierdo del crossfader por defecto: con el crossfader a la derecha se calla
        e4.crossfader.store(1.f);
        run(0.1); c4.clear(); run(0.3, &c4);
        CHECK(chanRms(c4, 0) < 0.001, "C sigue el lado izquierdo del crossfader");
        d2.setXfAssign(2);
        run(0.1); c4.clear(); run(0.3, &c4);
        CHECK(chanRms(c4, 0) > 0.02 && d2.xfAssign() == 2, "asignado a la derecha, C vuelve a sonar");
        d2.setXfAssign(1);
        e4.crossfader.store(-1.f);
        run(0.1); c4.clear(); run(0.3, &c4);
        CHECK(chanRms(c4, 0) > 0.02, "en «fuera» (thru) C ignora el crossfader");
        // Sync con 4 decks: A se sincroniza con el que suena (C), no con su pareja B
        CHECK(d0.syncTarget() == &d2, "sync con 4 decks: el deck que suena (C) y no la pareja");
        d0.sync();
        run(0.2);
        CHECK(std::abs(d0.bpm() - d2.bpm()) < 0.05, "A toma el tempo de C (%.2f → %.2f)", d0.bpm(), d2.bpm());
        // Mezcladora externa: el deck C sale por su propio par de salidas, aunque el fader esté abajo
        d2.setVolume(0);
        e4.externalMixer.store(true);
        run(0.1); c4.clear(); run(0.3, &c4);
        CHECK(chanRms(c4, 0) < 1e-6 && chanRms(c4, 1) < 1e-6 && chanRms(c4, 2) < 1e-6,
              "externa: A (parado) y B en silencio en 1-2 y 3-4");
        e4.externalMixer.store(false);
        d2.setVolume(1);

        jx::Mixer m4(&e4, all);
        jx::MidiManager midi4(all, &m4);
        m4.setDeckCount(4);
        CHECK(m4.deckCount() == 4, "el mezclador pasa a 4 decks");
        m4.setLayerC(false);
        midi4.clearAll();
        midi4.learn("A.volume");
        midi4.injectMessage(0xB0, 7, 100);
        midi4.injectMessage(0xB0, 7, 0);
        CHECK(d0.volume() == 0.0, "sin capa, el fader A del controlador mueve A");
        d0.setVolume(1);
        midi4.learn("layerleft");
        midi4.injectMessage(0x90, 60, 127);
        midi4.injectMessage(0x80, 60, 0);
        midi4.injectMessage(0x90, 60, 127);
        midi4.injectMessage(0x80, 60, 0);
        CHECK(m4.layerC() && m4.sideDeck(0) == 2, "el botón de capa cambia el lado izquierdo a C");
        midi4.injectMessage(0xB0, 7, 0);
        CHECK(d2.volume() == 0.0 && d0.volume() == 1.0, "con la capa C, el mismo fader mueve C y deja A");
        m4.setDeckCount(2);
        CHECK(!m4.layerC() && m4.sideDeck(0) == 0, "al volver a 2 decks, la capa se apaga");
    }

    std::printf("\n[32] Reversa, slip, freno, backspin, censura y slicer\n");
    {
        jx::AudioEngine e5(2);
        e5.prepareOffline(sr);
        jx::DeckController p(&e5, 0), q(&e5, 1);
        p.setPartner(&q); q.setPartner(&p);
        p.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(p), "pista cargada");
        std::vector<float> o5(512 * 2);
        auto run = [&](double secs) { for (int i = 0; i < int(secs * sr / 512); ++i) e5.render(o5.data(), 512); };
        const double bl = sr * 60.0 / p.bpm();
        run(0.05);
        p.beatJump(16);
        run(0.05);
        p.playPause();
        run(1.0);
        double p0 = p.positionFrames();
        p.setReverse(true);
        run(0.6);
        CHECK(p.positionFrames() < p0 - 0.3 * sr, "reversa: la pista va hacia atrás (%.2f s)", (p.positionFrames() - p0) / sr);
        p.setReverse(false);
        run(0.3);
        // Slip con scratch: el plato se detiene 1 s, pero al soltar la pista sigue donde iba
        p.setSlip(true);
        p0 = p.positionFrames();
        p.scratchBegin(); p.scratchMove(0);
        run(1.0);
        CHECK(p.slipping(), "slip activo mientras se detiene el plato");
        p.scratchEnd();
        run(0.1);
        double expect = p0 + 1.1 * sr;
        CHECK(std::abs(p.positionFrames() - expect) < 0.08 * sr, "slip: vuelve a la posición que llevaba (%.3f s de diferencia)",
              (p.positionFrames() - expect) / sr);
        p.setSlip(false);
        // Censura: reversa momentánea con slip
        p0 = p.positionFrames();
        p.censor(true);
        run(0.5);
        CHECK(p.reverse() && p.positionFrames() < p0, "censura: reversa mientras se mantiene");
        p.censor(false);
        run(0.1);
        expect = p0 + 0.6 * sr;
        CHECK(std::abs(p.positionFrames() - expect) < 0.08 * sr && !p.slip(), "censura: al soltar sigue a tempo (%.3f s)", (p.positionFrames() - expect) / sr);
        // Slicer: el pad 3 repite el tercer beat de la ventana de 8; al soltar, vuelve con slip
        p.setPadMode(1);
        p0 = p.positionFrames();
        p.slicePress(2);
        run(1.2);
        const double rel = p.positionFrames() - p.loopStart() * sr;
        CHECK(p.loopActive() && rel >= -1 && rel <= bl + 1, "slicer: repite su tramo de 1 beat");
        CHECK(p.activeSlice() == 2 && p.currentSlice() >= 0, "slicer: pad 3 activo");
        p.sliceRelease();
        run(0.1);
        expect = p0 + 1.3 * sr;
        CHECK(!p.loopActive() && std::abs(p.positionFrames() - expect) < 0.08 * sr, "slicer: al soltar vuelve a donde iba la pista (%.3f s)",
              (p.positionFrames() - expect) / sr);
        p.setPadMode(0);
        // Freno: se detiene en el tiempo configurado y queda en pausa
        p.setBrakeSeconds(0.5);
        p0 = p.positionFrames();
        p.brake();
        run(0.25);
        CHECK(p.playing() && p.spinning(), "freno: todavía girando a la mitad");
        run(0.5);
        const double stopped = p.positionFrames();
        CHECK(!p.playing() && !p.spinning() && stopped - p0 > 0.15 * sr && stopped - p0 < 0.4 * sr,
              "freno: se detiene solo (avanzó %.2f s en vez de 0.5)", (stopped - p0) / sr);
        // Backspin: gira hacia atrás y para
        p.playPause();
        run(0.3);
        p0 = p.positionFrames();
        p.backspin();
        run(1.2);
        CHECK(!p.playing() && p.positionFrames() < p0 - 0.3 * sr, "backspin: gira hacia atrás y se detiene (%.2f s)", (p.positionFrames() - p0) / sr);
        // Play durante el freno: sigue tocando
        p.playPause();
        run(0.2);
        p.brake();
        run(0.1);
        p.playPause();
        run(0.8);
        CHECK(p.playing() && !p.spinning(), "play durante el freno: sigue tocando");
    }

    std::printf("\n[33] Importar de Rekordbox, Traktor y Serato; carpetas inteligentes\n");
    {
        QDir().mkpath(tmp.filePath("importar/Mi Música"));
        const QString p1 = tmp.filePath("importar/Mi Música/uno (mix).wav");
        const QString p2 = tmp.filePath("importar/Mi Música/dos.wav");
        const QString p3 = tmp.filePath("importar/Mi Música/tres.wav");
        writeTestWav(p1, 126, 0.1, 4);
        writeTestWav(p2, 122, 0.2, 4);
        writeTestWav(p3, 128, 0.0, 4);
        auto loc = [](const QString& p) { return QStringLiteral("file://localhost") + QString::fromUtf8(QUrl::toPercentEncoding(p, "/")); };
        CHECK(jx::rekordboxLocationToPath(loc(p1)) == p1, "Rekordbox: ruta con espacios y acentos");
        CHECK(jx::rekordboxLocationToPath("file://localhost/C:/Users/dj/M%C3%BAsica/a.mp3") == "C:/Users/dj/Música/a.mp3", "Rekordbox: ruta de Windows");
        const QByteArray rb = QStringLiteral(R"RB(<?xml version="1.0" encoding="UTF-8"?>
<DJ_PLAYLISTS Version="1.0.0"><PRODUCT Name="rekordbox" Version="6.8"/>
<COLLECTION Entries="3">
 <TRACK TrackID="11" Name="Uno" Artist="Artista Uno" Album="Disco" Genre="House" Year="2021" AverageBpm="126.00" TotalTime="4" PlayCount="7" Rating="204" Tonality="Am" Location="%1">
  <TEMPO Inizio="0.104" Bpm="126.00" Metro="4/4" Battito="1"/>
  <POSITION_MARK Name="" Type="0" Start="0.500" Num="-1"/>
  <POSITION_MARK Name="Drop" Type="0" Start="1.250" Num="0" Red="40" Green="226" Blue="20"/>
  <POSITION_MARK Name="Voz" Type="0" Start="2.000" Num="3" Red="255" Green="0" Blue="0"/>
  <POSITION_MARK Name="Coro" Type="4" Start="1.000" End="2.904" Num="-1"/>
 </TRACK>
 <TRACK TrackID="12" Name="Dos" Artist="Artista Dos" Genre="Techno" AverageBpm="122.00" Tonality="8A" Location="%2"/>
 <TRACK TrackID="13" Name="Perdida" Artist="X" Location="file://localhost/no/existe/tres.wav"/>
</COLLECTION>
<PLAYLISTS><NODE Type="0" Name="ROOT" Count="1">
 <NODE Type="0" Name="Bodas" Count="1"><NODE Name="Cena" Type="1" KeyType="0" Entries="3"><TRACK Key="12"/><TRACK Key="11"/><TRACK Key="13"/></NODE></NODE>
</NODE></PLAYLISTS></DJ_PLAYLISTS>)RB").arg(loc(p1), loc(p2)).toUtf8();
        // «tres.wav» ya está en la biblioteca en otra carpeta: se reubica por nombre
        jx::ScanEntry known;
        known.path = p3;
        known.tags.title = "Tres";
        jx::LibraryDb::upsertScanned({known});
        const jx::ImportResult r = jx::importRekordboxXmlData(rb);
        CHECK(r.error.isEmpty() && r.tracks.size() == 3 && r.playlists.size() == 1, "Rekordbox: 3 pistas y 1 lista (%s)", qPrintable(r.error));
        CHECK(r.playlists.value(0).name == "Bodas / Cena" && r.playlists.value(0).paths.size() == 3, "Rekordbox: lista dentro de carpeta");
        CHECK(r.tracks.value(0).key == "8A" && r.tracks.value(0).rating == 4, "Rekordbox: tonalidad Am → 8A y 4 estrellas");
        const jx::ImportStats st = jx::applyImport(r);
        CHECK(st.tracks == 3 && st.relocated == 1 && st.missing == 0, "importadas %d, reubicadas %d, sin encontrar %d", st.tracks, st.relocated, st.missing);
        const jx::TrackState s1 = jx::LibraryDb::state(p1);
        CHECK(s1.gridLocked && std::abs(s1.bpm - 126) < 0.01 && std::abs(s1.firstBeat - 0.104) < 0.001, "beatgrid importado y fijado");
        CHECK(std::abs(s1.cue - 0.5) < 1e-6, "cue de memoria → cue");
        CHECK(std::abs(s1.hotCues[0] - 1.25) < 1e-6 && std::abs(s1.hotCues[3] - 2.0) < 1e-6 && s1.hotCues[1] < 0, "hot cues 1 y 4");
        CHECK(s1.hotNames[0] == "Drop" && s1.hotColors[0] == "#28e214" && s1.hotColors[3] == "#ff0000", "nombres y colores de los hot cues");
        CHECK(s1.loops.size() == 1 && s1.loops[0].name == "Coro" && std::abs(s1.loops[0].end - 2.904) < 1e-6, "loop guardado «Coro»");
        const qint64 pl = jx::LibraryDb::playlistByName("Rekordbox: Bodas / Cena");
        CHECK(pl > 0 && jx::LibraryDb::playlistPaths(pl) == QStringList({p2, p1, p3}), "lista «Rekordbox: Bodas / Cena» en orden, con la reubicada");
        const jx::TrackRow row = jx::LibraryDb::trackInfo(p2);
        CHECK(row.title == "Dos" && row.artist == "Artista Dos", "pista nueva con sus datos");
        const jx::ImportStats again = jx::applyImport(r);
        CHECK(again.added == 0 && again.cues == 0 && again.loops == 0 && jx::LibraryDb::playlistPaths(pl).size() == 3, "importar dos veces no duplica");
        CHECK(!jx::importRekordboxXmlData("<hola/>").error.isEmpty(), "XML que no es de Rekordbox: error claro");

        // Traktor: DIR con «/:» y MUSICAL_KEY numérica
        // Como lo escribe Traktor: en Windows la unidad va en VOLUME («C:») y DIR empieza en la raíz
        QString dir = QFileInfo(p2).absolutePath();
        QString tvol;
        if (dir.size() >= 2 && dir[1] == ':') { tvol = dir.left(2); dir = dir.mid(2); }
        const QString tdir = dir.split('/', Qt::SkipEmptyParts).join("/:").prepend("/:") + "/:";
        const QByteArray nml = QStringLiteral(R"NML(<?xml version="1.0" encoding="UTF-8" standalone="no" ?>
<NML VERSION="19"><COLLECTION ENTRIES="1">
 <ENTRY TITLE="Dos (Traktor)" ARTIST="Artista Dos"><LOCATION DIR="%1" FILE="dos.wav" VOLUME="%2" VOLUMEID=""/>
  <ALBUM TITLE="Álbum T"/><INFO GENRE="Techno" PLAYCOUNT="2" RANKING="255" PLAYTIME="4"/>
  <TEMPO BPM="122.000000" BPM_QUALITY="100.000000"/><MUSICAL_KEY VALUE="21"/>
  <CUE_V2 NAME="AutoGrid" DISPL_ORDER="0" TYPE="4" START="200.0" LEN="0" REPEATS="-1" HOTCUE="0"/>
  <CUE_V2 NAME="Entrada" DISPL_ORDER="0" TYPE="0" START="1500.0" LEN="0" REPEATS="-1" HOTCUE="2"/>
  <CUE_V2 NAME="Loop" DISPL_ORDER="0" TYPE="5" START="2000.0" LEN="984.0" REPEATS="-1" HOTCUE="-1"/>
 </ENTRY></COLLECTION>
<PLAYLISTS><NODE TYPE="FOLDER" NAME="$ROOT"><SUBNODES COUNT="1"><NODE TYPE="PLAYLIST" NAME="Viernes"><PLAYLIST ENTRIES="1" TYPE="LIST" UUID="x">
 <ENTRY><PRIMARYKEY TYPE="TRACK" KEY="%2%1dos.wav"></PRIMARYKEY></ENTRY></PLAYLIST></NODE></SUBNODES></NODE></PLAYLISTS></NML>)NML").arg(tdir, tvol).toUtf8();
        CHECK(jx::traktorKeyName(21) == "Am" && jx::traktorKeyName(0) == "C", "Traktor: claves numéricas");
        const jx::ImportResult tr = jx::importTraktorNmlData(nml);
        CHECK(tr.error.isEmpty() && tr.tracks.size() == 1 && tr.tracks[0].path == p2, "Traktor: ruta %s", qPrintable(tr.tracks.value(0).path));
        CHECK(tr.tracks[0].key == "8A" && std::abs(tr.tracks[0].firstBeat - 0.2) < 1e-6 && tr.tracks[0].rating == 5, "Traktor: tonalidad, rejilla y estrellas");
        const jx::ImportStats ts = jx::applyImport(tr);
        const jx::TrackState s2 = jx::LibraryDb::state(p2);
        CHECK(ts.cues == 1 && std::abs(s2.hotCues[2] - 1.5) < 1e-6 && s2.hotNames[2] == "Entrada", "Traktor: hot cue 3 «Entrada»");
        CHECK(s2.loops.size() == 1 && std::abs(s2.loops[0].end - 2.984) < 1e-6, "Traktor: loop guardado");
        CHECK(jx::LibraryDb::playlistByName("Traktor: Viernes") > 0, "Traktor: lista «Viernes»");

        // Serato: database V2 y un crate, rutas relativas a la raíz del disco
        auto chunk = [](const char* tag, const QByteArray& data) {
            QByteArray out(tag, 4);
            const quint32 n = qToBigEndian<quint32>(quint32(data.size()));
            out.append(reinterpret_cast<const char*>(&n), 4);
            return out + data;
        };
        auto u16 = [](const QString& s) {
            QByteArray b;
            for (QChar c : s) { b.append(char(c.unicode() >> 8)); b.append(char(c.unicode() & 0xff)); }
            return b;
        };
        // Relativa a la raíz del disco: sin la «/» inicial (o sin «C:/» en Windows)
        const QString sroot = (p1.size() >= 3 && p1[1] == ':') ? p1.left(3) : QStringLiteral("/");
        const QString rel1 = p1.mid(sroot.size());
        QByteArray dbv2 = chunk("vrsn", u16("2.0/Serato Scratch LIVE Database"));
        dbv2 += chunk("otrk", chunk("pfil", u16(rel1)) + chunk("tsng", u16("Uno Serato")) + chunk("tbpm", u16("126.00")) + chunk("tkey", u16("Am")));
        const QString sdir = tmp.filePath("importar/_Serato_");
        QDir().mkpath(sdir + "/Subcrates");
        QFile f1(sdir + "/database V2"); f1.open(QIODevice::WriteOnly); f1.write(dbv2); f1.close();
        QFile f2(sdir + "/Subcrates/Fiestas%%Quince.crate"); f2.open(QIODevice::WriteOnly);
        f2.write(chunk("vrsn", u16("1.0/Serato ScratchLive Crate")) + chunk("otrk", chunk("ptrk", u16(rel1)))); f2.close();
        QList<QByteArray> tags;
        CHECK(jx::seratoChunks(dbv2, &tags).size() == 2 && tags.value(1) == "otrk", "Serato: lectura de bloques");
        const jx::ImportResult sr2 = jx::importSeratoFolder(sdir, sroot);
        CHECK(sr2.error.isEmpty() && sr2.tracks.size() == 1 && sr2.tracks[0].path == p1 && sr2.tracks[0].key == "8A", "Serato: pista con ruta y tonalidad");
        CHECK(sr2.playlists.size() == 1 && sr2.playlists[0].name == "Fiestas / Quince" && sr2.playlists[0].paths == QStringList{p1}, "Serato: crate anidado");
        CHECK(jx::importAny(sdir).source == "Serato" && jx::importAny(tmp.filePath("x.nml")).source == "Traktor", "detección por carpeta y extensión");

        // Carpetas inteligentes y búsqueda avanzada
        const qint64 sf = jx::LibraryDb::saveSmartFolder(0, "House de 4 estrellas", "genre:house rating:4");
        auto paths = [](const QList<jx::TrackRow>& rows) { QStringList o; for (const auto& x : rows) o << x.path; return o; };
        CHECK(sf > 0 && paths(jx::LibraryDb::query(jx::LibraryDb::View::Smart, {}, {}, "title", true, 100, sf)) == QStringList{p1},
              "carpeta inteligente «genre:house rating:4»");
        CHECK(paths(jx::LibraryDb::query(jx::LibraryDb::View::All, {}, "importar plays:5", "title", true)) == QStringList{p1}, "plays:5 (tocadas 5 veces o más)");
        CHECK(!paths(jx::LibraryDb::query(jx::LibraryDb::View::All, {}, "importar -genre:house", "title", true)).contains(p1), "«-genre:house» excluye");
        CHECK(paths(jx::LibraryDb::query(jx::LibraryDb::View::All, {}, "importar added:1d bpm:121-123", "title", true)) == QStringList{p2}, "added:1d y bpm:121-123");
        CHECK(paths(jx::LibraryDb::query(jx::LibraryDb::View::All, {}, "importar year:2020-2022", "title", true)) == QStringList{p1}, "year:2020-2022");
        CHECK(jx::LibraryDb::saveSmartFolder(sf, "House", "genre:house") == sf && jx::LibraryDb::smartRule(sf) == "genre:house", "editar la regla");
        jx::LibraryDb::deleteSmartFolder(sf);
        CHECK(jx::LibraryDb::smartFolders().isEmpty(), "borrar la carpeta inteligente");
    }

    std::printf("\n[34] POI: 16 hot cues con nombre y color, loops guardados\n");
    {
        jx::AudioEngine e2(2);
        e2.prepareOffline(sr, 2);
        jx::DeckController d0(&e2, 0), d1(&e2, 1);
        d0.setPartner(&d1); d1.setPartner(&d0);
        d0.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(d0), "pista cargada");
        std::vector<float> buf(512 * 2);
        auto run = [&](double secs) { for (int i = 0; i < int(secs * sr / 512); ++i) e2.render(buf.data(), 512); };
        run(0.05);
        CHECK(d0.hotCues().size() == 16, "16 hot cues por pista");
        d0.setHotCuePage(1);
        d0.hotCue(12);
        d0.setHotCueName(12, "  Drop   grande ");
        d0.setHotCueColor(12, "#00FF88");
        d0.setHotCueColor(11, "rojo");
        CHECK(d0.hotCues()[12].toDouble() >= 0 && d0.hotCueNames()[12] == "Drop grande" && d0.hotCueColors()[12] == "#00ff88", "hot cue 13 con nombre y color");
        CHECK(d0.hotCueColors()[11].isEmpty(), "color no válido se ignora");
        d0.playPause();
        run(1.0);
        d0.autoLoop(4);
        const int li = d0.saveCurrentLoop("Intro");
        d0.loopExit();
        CHECK(li == 0 && d0.savedLoops().size() == 1 && d0.savedLoops()[0].toMap()["beats"].toDouble() == 4.0, "loop de 4 beats guardado");
        d0.renameLoop(0, "Intro larga");
        d1.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(d1), "la misma pista en el otro deck");
        CHECK(d1.hotCueNames()[12] == "Drop grande" && d1.hotCueColors()[12] == "#00ff88" &&
              d1.savedLoops().value(0).toMap()["name"].toString() == "Intro larga", "nombres, colores y loops se guardan en la biblioteca");
        d1.recallLoop(0);
        run(0.05);
        CHECK(d1.loopActive() && std::abs(d1.loopBeats() - 4.0) < 1e-6, "recuperar el loop guardado lo activa");
        d1.deleteLoop(0);
        d1.clearHotCue(12);
        CHECK(d1.savedLoops().isEmpty() && d1.hotCueNames()[12].isEmpty(), "borrar loop y hot cue (con su nombre)");
        d0.pause();
    }

    std::printf("\n[35] Actualizaciones, control remoto web y reporte de fallos\n");
    {
        using U = jx::UpdateChecker;
        CHECK(U::compareVersions("1.0.1", "1.0.0") > 0 && U::compareVersions("v1.0.10", "1.0.9") > 0 && U::compareVersions("1.0.0", "v1.0.0") == 0,
              "comparar versiones");
        CHECK(U::compareVersions("1.1.0-dev", "1.1.0") < 0 && U::compareVersions("0.29.0-dev.42", "0.29.0-dev.7") > 0, "versiones de prueba");
        const QByteArray rel = R"JS({"tag_name":"v1.1.0","html_url":"https://example.org/r","prerelease":false,"body":"## Novedades\n| tabla |\n- Importar de Rekordbox",
            "assets":[{"name":"jocker-mx_1.1.0_amd64.deb","browser_download_url":"https://example.org/a.deb"},{"name":"jocker-mx-1.1.0-Windows.exe","browser_download_url":"https://example.org/a.exe"}]})JS";
        const U::Release r = U::parseRelease(rel, "windows");
        CHECK(r.ok && r.version == "1.1.0" && r.downloadUrl == "https://example.org/a.exe" && r.notes == "## Novedades\n- Importar de Rekordbox",
              "leer la versión publicada y elegir el instalador de Windows");
        CHECK(U::parseRelease(rel, "linux-deb").downloadUrl.endsWith(".deb") && !U::parseRelease("{}", "macos").ok, "instalador .deb; respuesta vacía");

        jx::AudioEngine e2(2);
        e2.prepareOffline(sr, 2);
        jx::DeckController d0(&e2, 0), d1(&e2, 1);
        d0.setPartner(&d1); d1.setPartner(&d0);
        jx::Mixer mx(&e2, {&d0, &d1});
        jx::RemoteController rc({&d0, &d1}, &mx, nullptr, nullptr, nullptr);
        d0.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(d0), "pista en el deck A");
        jx::RemoteServer& srv = rc.server();
        qint64 clock = 1000000;
        srv.setClock([&]() { return clock; });
        const QString pin = rc.pin();
        CHECK(pin.size() == 4, "PIN de 4 cifras");
        QHash<QByteArray, QByteArray> h;
        CHECK(srv.handle("GET", "/", h, {}, "1.2.3.4").contains("JOCKER-MX"), "la página abre sin PIN");
        CHECK(srv.handle("GET", "/api/state", h, {}, "1.2.3.4").startsWith("HTTP/1.0 401"), "sin PIN: 401");
        h.insert("x-pin", pin.toLatin1());
        const QByteArray st = srv.handle("GET", "/api/state", h, {}, "1.2.3.4");
        CHECK(st.startsWith("HTTP/1.0 200") && st.contains("\"bpm\":124") && srv.clients() == 1, "estado con PIN (BPM del deck A, 1 control)");
        srv.handle("POST", "/api/cmd", h, R"({"cmd":"play","deck":0})", "1.2.3.4");
        srv.handle("POST", "/api/cmd", h, R"({"cmd":"crossfader","value":0.5})", "1.2.3.4");
        srv.handle("POST", "/api/cmd", h, R"({"cmd":"volume","deck":1,"value":0.3})", "1.2.3.4");
        CHECK(d0.playing() && std::abs(mx.crossfader() - 0.5) < 1e-6 && std::abs(d1.volume() - 0.3) < 1e-6, "play, crossfader y volumen desde el celular");
        CHECK(srv.handle("POST", "/api/cmd", h, R"({"cmd":"hotcue"})", "1.2.3.4").contains("Falta el deck") &&
              srv.handle("POST", "/api/cmd", h, R"({"cmd":"borrar_todo"})", "1.2.3.4").contains("desconocida"), "órdenes incompletas o desconocidas");
        QHash<QByteArray, QByteArray> bad{{"x-pin", "0000"}};
        if (pin == "0000") bad["x-pin"] = "1111";
        for (int i = 0; i < 5; ++i) srv.handle("GET", "/api/state", bad, {}, "9.9.9.9");
        CHECK(srv.handle("GET", "/api/state", h, {}, "9.9.9.9").startsWith("HTTP/1.0 429"), "5 PIN equivocados: esa IP espera");
        clock += 61000;
        CHECK(srv.handle("GET", "/api/state", h, {}, "9.9.9.9").startsWith("HTTP/1.0 200"), "después de un minuto vuelve a entrar");
        const QString oldPin = rc.pin();
        rc.newPin();
        CHECK(srv.handle("GET", "/api/state", h, {}, "1.2.3.4").startsWith("HTTP/1.0 401") || rc.pin() == oldPin, "PIN nuevo invalida el anterior");
        CHECK(rc.start(), "servidor en marcha (puerto %d)", rc.server().port());
        {
            QTcpSocket sock;
            sock.connectToHost(QHostAddress::LocalHost, quint16(rc.server().port()));
            sock.waitForConnected(2000);
            sock.write("GET /api/state HTTP/1.0\r\nX-Pin: " + rc.pin().toLatin1() + "\r\n\r\n");
            QByteArray resp;
            QElapsedTimer t; t.start();
            while (t.elapsed() < 3000 && sock.state() != QAbstractSocket::UnconnectedState) {
                QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
                sock.waitForReadyRead(20);
                resp += sock.readAll();
            }
            resp += sock.readAll();
            CHECK(resp.startsWith("HTTP/1.0 200") && resp.contains("\"decks\""), "estado por la red (HTTP real)");
        }
        rc.stop();
        d0.pause();

        jx::CrashLog::install(tmp.filePath("datos"), "9.9.9-prueba");
        qWarning("mensaje de prueba antes del fallo");
        jx::CrashLog::writeCrashReportForTest("SIGSEGV (prueba)");
        jx::CrashLog cl;
        CHECK(cl.hasReport() && cl.reportText().contains("9.9.9-prueba") && cl.reportText().contains("SIGSEGV (prueba)") &&
              cl.reportText().contains("mensaje de prueba antes del fallo"), "reporte de fallo con versión, motivo y últimos mensajes");
        QFile lf(cl.logPath());
        CHECK(lf.open(QIODevice::ReadOnly) && lf.readAll().contains("mensaje de prueba antes del fallo"), "registro de la sesión en disco");
        cl.dismiss();
        CHECK(!cl.hasReport(), "marcar el reporte como visto");
        qInstallMessageHandler(nullptr);
    }

    std::printf("\n[36] Fluid BeatGrid y BPM Stabilizer\n");
    {
        // Batería «en vivo»: el tempo sube y baja entre 114 y 126 BPM a lo largo de la pista
        const double secs = 80, first = 0.3;
        std::vector<double> truth{first};
        while (truth.back() < secs) {
            const double t = truth.back();
            truth.push_back(t + 60.0 / (120.0 + 6.0 * std::sin(2 * M_PI * t / 40.0)));
        }
        const QString vp = tmp.filePath("fluida.wav");
        writeBeatTimesWav(vp, truth, secs);
        QString err;
        auto vt = jx::loadAndAnalyze(vp, sr, &err);
        CHECK(vt && vt->hasFluidGrid(), "tempo variable: se crea el mapa de beats (%zu beats)", vt ? vt->beats.size() : size_t(0));
        if (vt && vt->hasFluidGrid()) {
            CHECK(vt->bpm > 117 && vt->bpm < 123, "BPM medio %.2f", vt->bpm);
            int good = 0, total = 0;
            double worst = 0;
            for (double tb : truth) {
                if (tb < 2 || tb > secs - 2) continue;
                const double f = tb * sr;
                auto it = std::lower_bound(vt->beats.begin(), vt->beats.end(), f);
                double d = 1e9;
                if (it != vt->beats.end()) d = std::abs(*it - f);
                if (it != vt->beats.begin()) d = std::min(d, std::abs(*(it - 1) - f));
                ++total;
                if (d / sr < 0.020) ++good;
                worst = std::max(worst, d / sr);
            }
            CHECK(good >= total * 95 / 100, "beats a menos de 20 ms del real: %d de %d (peor %.1f ms)", good, total, worst * 1000);
            const double mid = truth[truth.size() / 2] * sr;
            CHECK(std::abs(vt->beatAt(mid) - std::round(vt->beatAt(mid))) < 0.05 && std::abs(vt->frameOfBeat(vt->beatAt(mid)) - mid) < 1,
                  "beatAt y frameOfBeat son inversas y caen en el beat");
        }
        auto ct = jx::loadAndAnalyze(tmp.filePath("t124.wav"), sr, &err);
        CHECK(ct && !ct->hasFluidGrid(), "tempo constante: sin mapa de beats (rejilla fija)");

        // BPM Stabilizer: con el mapa activo, el deck suena a tempo constante
        jx::AudioEngine e6(2);
        e6.prepareOffline(sr);
        jx::DeckController f0(&e6, 0), f1(&e6, 1);
        f0.setPartner(&f1); f1.setPartner(&f0);
        f0.load(vp);
        f1.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(f0) && waitLoaded(f1) && f0.hasFluidGrid() && f0.fluidGrid(), "deck con Fluid BeatGrid");
        std::vector<float> o6(512 * 2);
        auto run6 = [&](double s6) { for (int i = 0; i < int(s6 * sr / 512); ++i) { e6.render(o6.data(), 512); if (i % 4 == 0) { f0.tick(); f1.tick(); } } };
        auto beatNow = [](jx::DeckController& d) { return d.track()->beatAt(d.positionFrames()); };
        run6(0.05);
        f0.setStabilizer(true);
        f0.playPause();
        run6(2.0);
        std::vector<double> per;
        for (int k = 0; k < 6; ++k) { const double b0 = beatNow(f0); run6(8.0); per.push_back((beatNow(f0) - b0) / 8.0 * 60.0); }
        const auto [mn, mx] = std::minmax_element(per.begin(), per.end());
        CHECK(*mx - *mn < 0.6, "estabilizado: %.2f–%.2f BPM en tramos de 8 s", *mn, *mx);
        f0.setStabilizer(false);
        f0.seekSeconds(5.0);
        run6(0.5);
        per.clear();
        for (int k = 0; k < 4; ++k) { const double b0 = beatNow(f0); run6(8.0); per.push_back((beatNow(f0) - b0) / 8.0 * 60.0); }
        const auto [mn2, mx2] = std::minmax_element(per.begin(), per.end());
        CHECK(*mx2 - *mn2 > 2.0, "sin estabilizar el tempo varía: %.2f–%.2f BPM", *mn2, *mx2);

        // Sync con una pista de tempo constante: la fase se mantiene aunque el tempo de la fluida cambie
        f0.seekSeconds(1.0);
        if (!f0.playing()) f0.playPause();
        f1.playPause();
        run6(1.0);
        f1.setSyncLock(true);
        f1.sync();
        double worstPh = 0;
        for (int k = 0; k < 30; ++k) {
            run6(1.0);
            double dp = f0.beatPhase() - f1.beatPhase();
            if (dp > 0.5) dp -= 1; if (dp < -0.5) dp += 1;
            if (k >= 2) worstPh = std::max(worstPh, std::abs(dp));
        }
        CHECK(worstPh < 0.05, "sync bloqueado sigue a la pista fluida (desfase máximo %.3f beat en 30 s)", worstPh);
        f0.setFluidGrid(false);
        CHECK(!f0.fluidGrid() && f0.hasFluidGrid(), "volver a la rejilla fija sin perder el mapa");
        f0.pause(); f1.pause();
        QSettings().remove("deck/stabilizer");
    }

    std::printf("\n[37] Sandbox\n");
    {
        jx::AudioEngine e7(2);
        e7.prepareOffline(sr, 4);   // 1-2 público, 3-4 audífonos
        jx::DeckController s0(&e7, 0), s1(&e7, 1);
        s0.setPartner(&s1); s1.setPartner(&s0);
        jx::Mixer m7(&e7, {&s0, &s1});
        jx::SandboxController sb(&e7, {&s0, &s1}, &m7);
        const QString tone = tmp.filePath("tono997.wav");
        writeSineWav(tone, 997, 40);
        s0.load(tmp.filePath("t124.wav"));
        s1.load(tone);
        CHECK(waitLoaded(s0) && waitLoaded(s1), "dos decks cargados");
        m7.setCueMix(1.0);           // audífonos = la mezcla (en Sandbox, tu ensayo)
        s0.setVolume(1.0);
        s1.setVolume(0.0);
        std::vector<float> o7(512 * 4);
        std::vector<float> pub, hp;
        auto run7 = [&](double secs, bool keep) {
            if (keep) { pub.clear(); hp.clear(); }
            for (int i = 0; i < int(secs * sr / 512); ++i) {
                e7.render(o7.data(), 512);
                if (keep) for (int k = 0; k < 512; ++k) { pub.push_back(o7[size_t(k) * 4]); hp.push_back(o7[size_t(k) * 4 + 2]); }
            }
        };
        // Amplitud de un tono (Goertzel) en una señal mono
        auto toneAmp = [&](const std::vector<float>& x, double hz) {
            const double w = 2 * M_PI * hz / sr, c = 2 * std::cos(w);
            double s1g = 0, s2g = 0;
            for (float v : x) { const double s0g = v + c * s1g - s2g; s2g = s1g; s1g = s0g; }
            const double re = s1g - s2g * std::cos(w), im = s2g * std::sin(w);
            return 2 * std::sqrt(re * re + im * im) / std::max<size_t>(1, x.size());
        };
        auto rmsMono = [](const std::vector<float>& x) { double q = 0; for (float v : x) q += v * v; return std::sqrt(q / std::max<size_t>(1, x.size())); };
        run7(0.05, false);
        s0.playPause();
        run7(2.0, false);
        sb.enter();
        CHECK(sb.active(), "Sandbox activo");
        run7(0.1, false);
        CHECK(e7.sandbox.load(), "el motor entró en Sandbox");
        const double before = s0.positionFrames();
        // Ensayo: bajas A, subes y arrancas B (tono), saltas en A
        s0.setVolume(0.0);
        s1.setVolume(1.0);
        s1.playPause();
        s0.seekSeconds(30);
        run7(2.0, true);
        CHECK(rmsMono(pub) > 0.02, "el público sigue oyendo el deck A (RMS %.3f)", rmsMono(pub));
        CHECK(toneAmp(pub, 997) < 0.01, "el público no oye el ensayo (tono %.4f)", toneAmp(pub, 997));
        CHECK(toneAmp(hp, 997) > 0.05, "tú sí lo oyes en audífonos (tono %.3f)", toneAmp(hp, 997));
        const double ghostPos = e7.ghost(0).position.load();
        CHECK(std::abs((ghostPos - before) / sr - 2.0) < 0.05, "la mezcla del público sigue su curso (%.2f s)", (ghostPos - before) / sr);
        CHECK(s0.position() > 29, "el deck real saltó en el ensayo (%.1f s)", s0.position());
        // Cargar otra pista durante el ensayo
        s0.load(tone);
        CHECK(waitLoaded(s0) && s0.filePath() == tone, "cargar otra pista dentro del Sandbox");
        run7(0.5, false);
        sb.exit();
        const double ghostAtExit = e7.ghost(0).position.load();
        run7(0.1, false);
        CHECK(!e7.sandbox.load() && !sb.active(), "salir del Sandbox");
        CHECK(s0.filePath().endsWith("t124.wav"), "el deck A vuelve a la pista del público");
        const double expect = ghostAtExit + int(0.1 * sr / 512) * 512.0;   // y siguió sonando los bloques de después
        CHECK(std::abs(s0.positionFrames() - expect) / sr < 0.05 && s0.playing(), "y a su posición (%.2f s), sonando", s0.position());
        CHECK(std::abs(s0.volume() - 1.0) < 1e-6 && std::abs(s1.volume()) < 1e-6 && !s1.playing(), "volúmenes y transporte restaurados");
        run7(1.0, true);
        CHECK(rmsMono(pub) > 0.02 && toneAmp(pub, 997) < 0.01, "el público no notó nada al salir");
        s0.pause();
    }

    std::printf("\n[38] Ableton Link\n");
    if (!jx::LinkController::available()) {
        std::printf("  (compilado sin Ableton Link: pruebas omitidas)\n");
    } else {
        jx::AudioEngine e8(2);
        e8.prepareOffline(sr);
        jx::DeckController k0(&e8, 0), k1(&e8, 1);
        k0.setPartner(&k1); k1.setPartner(&k0);
        k0.load(tmp.filePath("t124.wav"));
        k1.load(tmp.filePath("t128.wav"));
        CHECK(waitLoaded(k0) && waitLoaded(k1), "decks cargados");
        QSettings().remove("link");
        jx::LinkController lk(&e8, {&k0, &k1});
        // Reloj de la prueba: avanza con el audio renderizado, no con el reloj real
        const auto t0 = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch());
        double rendered = 0;
        lk.setClock([&]() { return t0 + std::chrono::microseconds(llround(rendered / sr * 1e6)); });
        std::vector<float> o8(512 * 2);
        auto run8 = [&](double secs) {
            for (int i = 0; i < int(secs * sr / 512); ++i) {
                e8.render(o8.data(), 512);
                rendered += 512;
                if (i % 2 == 0) { k0.tick(); k1.tick(); lk.tick(); }
            }
        };
        lk.setMode(0);
        lk.setEnabled(true);
        CHECK(lk.enabled(), "Link activado");
        run8(0.05);
        k0.playPause();
        run8(1.0);
        CHECK(std::abs(lk.tempo() - k0.bpm()) < 0.01, "Jocker-MX manda: la sesión va a %.2f BPM (deck %.2f)", lk.tempo(), k0.bpm());
        k0.setPitch(0.25);   // +2 %
        run8(1.0);
        CHECK(std::abs(lk.tempo() - k0.bpm()) < 0.01, "al mover el pitch la sesión lo sigue (%.2f BPM)", lk.tempo());
        double phErr = 0;
        for (int k = 0; k < 10; ++k) {
            run8(0.5);
            const double dk = std::fmod(lk.phase(), 1.0) - k0.beatPhase();
            phErr = std::max(phErr, std::abs(dk - std::round(dk)));
        }
        CHECK(phErr < 0.03, "la sesión va en fase con el deck (error máx. %.3f beat)", phErr);
        k0.pause();

        // Seguir a Link: otra app pone 131 BPM y el deck con SYNC bloqueado la sigue
        lk.setMode(1);
        lk.setSessionTempo(131.0);
        k1.setSyncLock(true);
        k1.playPause();
        run8(6.0);
        CHECK(std::abs(k1.bpm() - 131.0) < 0.05, "el deck sigue el tempo de la sesión (%.2f BPM)", k1.bpm());
        phErr = 0;
        for (int k = 0; k < 10; ++k) {
            run8(0.5);
            const double dk = std::fmod(lk.phase(), 1.0) - k1.beatPhase();
            phErr = std::max(phErr, std::abs(dk - std::round(dk)));
        }
        CHECK(phErr < 0.03, "y su fase (error máx. %.3f beat)", phErr);
        lk.setSessionTempo(126.0);
        run8(3.0);
        CHECK(std::abs(k1.bpm() - 126.0) < 0.05, "cambio de tempo de la sesión: %.2f BPM", k1.bpm());
        k1.pause();
        lk.setEnabled(false);
        CHECK(!k1.externalClock(), "al apagar Link el sync vuelve a los decks");
        QSettings().remove("link");
    }

    std::printf("\n[39] SRT y MPEG-TS\n");
    {
        // Lector mínimo de MPEG-TS: PIDs, contadores de continuidad, PAT/PMT con CRC y PTS de cada PES
        struct TsInfo {
            bool sync = true, ccOk = true, patOk = false, pmtOk = false, crcOk = true;
            int videoPes = 0, audioPes = 0, keyRai = 0, pcrs = 0;
            std::vector<int64_t> audioPts, videoPts;
            QByteArray firstVideo;
        };
        auto parseTs = [](const QByteArray& d) {
            TsInfo r;
            if (d.size() % 188 != 0) r.sync = false;
            std::map<int, int> cc;
            for (int o = 0; o + 188 <= d.size(); o += 188) {
                const auto* p = reinterpret_cast<const uint8_t*>(d.constData() + o);
                if (p[0] != 0x47) { r.sync = false; continue; }
                const int pid = ((p[1] & 0x1F) << 8) | p[2];
                const bool pusi = p[1] & 0x40;
                const int afc = (p[3] >> 4) & 3, c = p[3] & 0x0F;
                if (afc & 1) {
                    if (cc.count(pid) && ((cc[pid] + 1) & 0x0F) != c) r.ccOk = false;
                    cc[pid] = c;
                }
                int i = 4;
                if (afc & 2) {
                    const int al = p[4];
                    if (al > 0 && (p[5] & 0x40)) ++r.keyRai;
                    if (al > 0 && (p[5] & 0x10)) ++r.pcrs;
                    i += 1 + al;
                }
                if (!(afc & 1) || i >= 188) continue;
                if (pid == 0 || pid == jx::TsMuxer::kPmtPid) {
                    const int ptr = p[i];
                    const uint8_t* sec = p + i + 1 + ptr;
                    const int len = ((sec[1] & 0x0F) << 8) | sec[2];
                    if (jx::TsMuxer::crc32(sec, size_t(len + 3)) != 0) r.crcOk = false;   // con el CRC incluido da 0
                    if (pid == 0 && sec[0] == 0 && (((sec[10] & 0x1F) << 8) | sec[11]) == jx::TsMuxer::kPmtPid) r.patOk = true;
                    if (pid == jx::TsMuxer::kPmtPid && sec[0] == 2 && sec[12] == 0x1B && sec[17] == 0x0F) r.pmtOk = true;
                } else if (pusi && p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1) {
                    const uint8_t* h = p + i;
                    const int64_t pts = (int64_t(h[9] & 0x0E) << 29) | (int64_t(h[10]) << 22) | (int64_t(h[11] & 0xFE) << 14) |
                                        (int64_t(h[12]) << 7) | (h[13] >> 1);
                    if (pid == jx::TsMuxer::kVideoPid) {
                        ++r.videoPes; r.videoPts.push_back(pts);
                        if (r.firstVideo.isEmpty()) r.firstVideo = QByteArray(reinterpret_cast<const char*>(h + 14), 188 - i - 14);
                    }
                    if (pid == jx::TsMuxer::kAudioPid) { ++r.audioPes; r.audioPts.push_back(pts); }
                }
            }
            return r;
        };
        const QByteArray adts = jx::TsMuxer::adtsHeader(48000, 2, 300);
        CHECK(adts.size() == 7 && uint8_t(adts[0]) == 0xFF && ((uint8_t(adts[3]) & 3) << 11 | uint8_t(adts[4]) << 3 | uint8_t(adts[5]) >> 5) == 307,
              "cabecera ADTS (AAC-LC 48 kHz, 307 bytes)");
        jx::TsMuxer mux;
        QByteArray all;
        const QByteArray sps = QByteArray::fromHex("6742c01fda0140"), pps = QByteArray::fromHex("68ce3c80");
        for (int f = 0; f < 30; ++f) {
            const bool key = f % 15 == 0;
            all += mux.video(f * 1000 / 30, {QByteArray(key ? 900 : 300, char(key ? 0x65 : 0x41))}, key, sps, pps);
            all += mux.audio(f * 1000 / 30, QByteArray(f % 7 == 0 ? 1 : 250, '\x21'));   // incluye un cuadro diminuto (relleno)
        }
        const TsInfo ti = parseTs(all);
        CHECK(ti.sync && ti.ccOk, "paquetes de 188 bytes con contadores de continuidad correctos");
        CHECK(ti.patOk && ti.pmtOk && ti.crcOk, "PAT y PMT (H.264 + AAC) con CRC válido");
        CHECK(ti.videoPes == 30 && ti.audioPes == 30 && ti.keyRai == 2 && ti.pcrs >= 30, "30 PES de video (2 claves) y 30 de audio, PCR en el video");
        CHECK(ti.audioPts.size() == 30 && ti.audioPts[3] - ti.audioPts[0] == 9000 && ti.videoPts[0] == ti.audioPts[0],
              "PTS en reloj de 90 kHz, audio y video alineados");
        CHECK(ti.firstVideo.startsWith(QByteArray::fromHex("00000001" "09f0" "00000001") + sps), "cuadro clave: AUD + SPS + PPS");

#ifdef JX_HAVE_SRT
        // Extremo a extremo: un receptor SRT local (como OBS en modo «listener»)
        srt_startup();
        const SRTSOCKET ls = srt_create_socket();
        sockaddr_in sa{};
        sa.sin_family = AF_INET;
        sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        sa.sin_port = 0;
        const int yes = 1;
        srt_setsockflag(ls, SRTO_RCVSYN, &yes, sizeof(yes));
        const bool bound = srt_bind(ls, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) != SRT_ERROR && srt_listen(ls, 1) != SRT_ERROR;
        int alen = sizeof(sa);
        srt_getsockname(ls, reinterpret_cast<sockaddr*>(&sa), &alen);
        const int port = ntohs(sa.sin_port);
        CHECK(bound && port > 0, "receptor SRT de prueba en el puerto %d", port);
        QByteArray got;
        std::string sid;
        std::atomic<bool> done{false};
        std::thread rx([&] {
            sockaddr_storage peer{};
            int pl = sizeof(peer);
            const SRTSOCKET c = srt_accept(ls, reinterpret_cast<sockaddr*>(&peer), &pl);
            if (c == SRT_INVALID_SOCK) return;
            char sidb[600] = {};
            int sl = sizeof(sidb);
            srt_getsockflag(c, SRTO_STREAMID, sidb, &sl);
            sid.assign(sidb, size_t(std::max(0, sl)));
            const int to = 300;
            srt_setsockflag(c, SRTO_RCVTIMEO, &to, sizeof(to));
            char buf[1500];
            while (!done) {
                const int n = srt_recvmsg(c, buf, sizeof(buf));
                if (n > 0) got.append(buf, n);
                else if (srt_getsockstate(c) != SRTS_CONNECTED) break;
            }
            srt_close(c);
        });
        jx::VideoStreamer vs;
        jx::VideoStreamer::Config c;
        c.server = QString("srt://127.0.0.1:%1?latency=120").arg(port);
        c.key = "prueba-jocker";
        c.width = 320; c.height = 180; c.fps = 30; c.videoKbps = 600; c.audioKbps = 128; c.threads = 1; c.retrySeconds = 1;
        QString serr;
        const bool started = vs.start(c, 48000, &serr);
        CHECK(started, "transmisión SRT iniciada (%s)", qPrintable(serr));
        if (started) {
            std::atomic<bool> feed{true};
            std::thread feeder([&] {
                const auto t = sineStereo(440, 0.01, 48000);
                auto next = std::chrono::steady_clock::now();
                while (feed) { vs.push(t.data(), 480); next += std::chrono::milliseconds(10); std::this_thread::sleep_until(next); }
            });
            const qint64 base = jx::VideoStreamer::nowMs() + 100;
            auto next = std::chrono::steady_clock::now();
            for (int i = 0; i < 75; ++i) {
                QImage im(320, 180, QImage::Format_RGB32);
                im.fill(QColor::fromHsv((i * 7) % 360, 220, 230));
                vs.submitFrame(im, base + i * 1000 / 30);
                next += std::chrono::milliseconds(33);
                std::this_thread::sleep_until(next);
            }
            CHECK(vs.state() == jx::VideoStreamer::Live, "SRT en vivo (%s)", qPrintable(vs.lastError()));
            vs.stop();
            feed = false;
            feeder.join();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        done = true;
        rx.join();
        srt_close(ls);
        const TsInfo rt = parseTs(got);
        CHECK(sid == "prueba-jocker", "la clave llega como streamid («%s»)", sid.c_str());
        CHECK(got.size() > 20000 && rt.sync && rt.patOk && rt.pmtOk && rt.crcOk, "llega MPEG-TS válido por SRT (%lld bytes)", (long long)got.size());
        CHECK(rt.videoPes >= 40 && rt.audioPes >= 60 && rt.keyRai >= 1 && rt.ccOk,
              "con video (%d cuadros, %d claves) y audio (%d tramas) sin huecos", rt.videoPes, rt.keyRai, rt.audioPes);
        jx::VideoStreamer bad;
        c.server = QString("srt://127.0.0.1:%1?passphrase=secreta123").arg(port);
        CHECK(!bad.start(c, 48000, &serr) && serr.contains("passphrase"), "aviso claro si la dirección pide cifrado");
#else
        std::printf("  (compilado sin SRT: prueba de red omitida)\n");
#endif
    }

    std::printf("\n[40] Luces: OS2L y DMX por Art-Net\n");
    {
        const QJsonObject bm = QJsonDocument::fromJson(jx::os2l::beatMessage(true, 17, 124.004, 0.734)).object();
        CHECK(bm.value("evt").toString() == "beat" && bm.value("change").toBool() && bm.value("pos").toInt() == 17 &&
              std::abs(bm.value("bpm").toDouble() - 124.0) < 1e-9 && std::abs(bm.value("strength").toDouble() - 0.73) < 1e-9,
              "mensaje OS2L de beat");
        const QByteArray ap = jx::artnet::dmxPacket(0x123, 9, QByteArray(3, '\x7f'));
        CHECK(ap.startsWith(QByteArray("Art-Net\0", 8)) && uint8_t(ap[8]) == 0x00 && uint8_t(ap[9]) == 0x50 && uint8_t(ap[11]) == 14 &&
              uint8_t(ap[12]) == 9 && uint8_t(ap[14]) == 0x23 && uint8_t(ap[15]) == 0x01 && uint8_t(ap[16]) == 0 && uint8_t(ap[17]) == 4 &&
              ap.size() == 18 + 4 && uint8_t(ap[18]) == 0x7f && ap[21] == 0, "paquete ArtDmx (universo 0x123, longitud par)");
        jx::LightShow show;
        show.fixtures = 4; show.channelsPer = 3; show.start = 10; show.mode = 0;
        auto sum = [](const QByteArray& f, int from, int n) { int t = 0; for (int i = from; i < from + n; ++i) t += uint8_t(f[i]); return t; };
        const QByteArray onBeat = show.frame(8, 0.0, 0.5), offBeat = show.frame(8, 0.7, 0.5);
        CHECK(sum(onBeat, 0, 9) == 0 && sum(onBeat, 9, 12) > 3 * sum(offBeat, 9, 12) && sum(onBeat, 21, 512 - 21) == 0,
              "pulso: destello en el beat, sólo en los canales de los focos (10-21)");
        show.mode = 1;
        const QByteArray ch = show.frame(6, 0.3, 0.5);   // beat 6 → foco 3 (6 % 4 = 2)
        CHECK(sum(ch, 9 + 2 * 3, 3) > 4 * sum(ch, 9, 3), "persecución: se enciende un foco por beat");
        show.channelsPer = 4; show.mode = 3; show.brightness = 0.5;
        const QByteArray dm = show.frame(0, 0.0, 1.0);
        CHECK(uint8_t(dm[9]) == 127 && uint8_t(dm[13]) == 127, "focos de 4 canales: dimmer al brillo general");
        show.blackout = true;
        CHECK(sum(show.frame(0, 0.0, 1.0), 0, 512) == 0, "apagón");

        // De extremo a extremo: un «programa de luces» OS2L y un nodo Art-Net locales
        QSettings().remove("lights");
        QTcpServer os2lSrv;
        CHECK(os2lSrv.listen(QHostAddress::LocalHost, 0), "programa de luces de prueba (OS2L)");
        QUdpSocket node;
        const bool nodeOk = node.bind(QHostAddress::LocalHost, jx::artnet::kPort);
        jx::AudioEngine e9(2);
        e9.prepareOffline(sr);
        jx::DeckController l0(&e9, 0), l1(&e9, 1);
        l0.setPartner(&l1); l1.setPartner(&l0);
        l0.load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(l0), "deck cargado");
        jx::LightsController lc({&l0, &l1});
        lc.setOs2lHost("127.0.0.1");
        lc.setOs2lPort(os2lSrv.serverPort());
        lc.setOs2lEnabled(true);
        lc.setDmxTarget("127.0.0.1");
        lc.setDmxUniverse(3);
        lc.setDmxEnabled(true);
        QTcpSocket* peer = nullptr;
        QElapsedTimer w; w.start();
        while (!peer && w.elapsed() < 3000) { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); if (os2lSrv.hasPendingConnections()) peer = os2lSrv.nextPendingConnection(); }
        pump(100);
        CHECK(peer && lc.os2lConnected(), "Jocker-MX se conecta al programa de luces");
        std::vector<float> o9(512 * 2);
        auto run9 = [&](double secs) { for (int i = 0; i < int(secs * sr / 512); ++i) { e9.render(o9.data(), 512); l0.tick(); lc.tick(); } };
        run9(0.05);
        l0.playPause();
        QByteArray os2lIn;
        int dmxPk = 0, dmxLit = 0, dmxUni = -1;
        for (int k = 0; k < 40; ++k) {
            run9(0.1);
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
            if (peer) os2lIn += peer->readAll();
            while (nodeOk && node.hasPendingDatagrams()) {
                QByteArray d(int(node.pendingDatagramSize()), '\0');
                node.readDatagram(d.data(), d.size());
                if (d.startsWith(QByteArray("Art-Net\0", 8)) && d.size() >= 18 + 12) {
                    ++dmxPk;
                    dmxUni = uint8_t(d[14]) | (uint8_t(d[15]) << 8);
                    int lit = 0;
                    for (int i = 18; i < 18 + 12; ++i) lit += uint8_t(d[i]);
                    if (lit > 0) ++dmxLit;
                }
            }
        }
        l0.pause();
        int beats = 0, changes = 0;
        double bpmSeen = 0;
        qint64 lastPos = -1;
        bool increasing = true;
        for (const QByteArray& line : os2lIn.replace("}{", "}\n{").split('\n')) {
            const QJsonObject o = QJsonDocument::fromJson(line).object();
            if (o.value("evt").toString() != "beat") continue;
            ++beats;
            if (o.value("change").toBool()) ++changes;
            bpmSeen = o.value("bpm").toDouble();
            const qint64 pos = o.value("pos").toInteger();
            if (lastPos >= 0 && pos != lastPos + 1) increasing = false;
            lastPos = pos;
        }
        CHECK(beats >= 7 && beats <= 10 && changes == 1 && increasing && std::abs(bpmSeen - 124) < 0.01,
              "OS2L: %d beats en 4 s a %.2f BPM, numerados en orden", beats, bpmSeen);
        if (nodeOk) CHECK(dmxPk > 30 && dmxLit > 20 && dmxUni == 3, "Art-Net: %d paquetes al universo %d con luz", dmxPk, dmxUni);
        else std::printf("  (puerto 6454 ocupado: prueba de Art-Net por red omitida)\n");
        lc.setOs2lEnabled(false);
        lc.setDmxEnabled(false);
        QSettings().remove("lights");
    }

    std::printf("\n[41] Hasta 99 decks\n");
    {
        constexpr int N = jx::Mixer::kMaxDecks;
        jx::AudioEngine e99(N);
        e99.prepareOffline(sr, 2);
        std::vector<std::unique_ptr<jx::DeckController>> store;
        QList<jx::DeckController*> all;
        for (int i = 0; i < N; ++i) { store.push_back(std::make_unique<jx::DeckController>(&e99, i)); all << store.back().get(); }
        for (auto* d : all) { d->setPartner(all[d->index() < 2 ? 1 - d->index() : d->index() % 2]); d->setPeers(all); }
        CHECK(all[3]->name() == "D" && all[4]->name() == "5" && all[98]->name() == "99", "nombres: A-D y luego 5…99");
        QSettings().setValue("mixer/decks", 120);
        CHECK(jx::Mixer::savedDecksSetting() == 99, "como máximo 99 decks");
        QSettings().setValue("mixer/decks", 99);
        jx::Mixer m99(&e99, all);
        CHECK(m99.deckCount() == 99 && m99.deckList().size() == 99 && m99.leftDeck() == 0 && m99.rightDeck() == 1, "99 decks en uso; A y B a la vista");
        m99.selectDeck(56);
        m99.stepDeck(1, 1);
        CHECK(m99.leftDeck() == 56 && m99.rightDeck() == 3 && !m99.layerC() && m99.layerD(), "elegir el deck 57 a la izquierda y pasar a D a la derecha");
        m99.stepDeck(0, -1);
        CHECK(m99.leftDeck() == 54, "anterior del lado izquierdo (55)");
        m99.selectDeck(98);
        m99.stepDeck(0, 1);
        CHECK(m99.leftDeck() == 0, "después del 99 vuelve a A");
        CHECK(m99.sideDecks(0).size() == 50 && m99.sideDecks(1).size() == 49, "50 decks a la izquierda y 49 a la derecha");
        jx::MidiManager m99midi(all, &m99);
        m99midi.clearAll();
        CHECK(m99midi.actions().size() < 400, "el MIDI ofrece acciones para A-D, no para los 99 (%lld)", static_cast<long long>(m99midi.actions().size()));
        m99midi.learn("layerleft");
        m99midi.injectMessage(0x90, 0x50, 127); m99midi.injectMessage(0x80, 0x50, 0);
        m99midi.injectMessage(0x90, 0x50, 127); m99midi.injectMessage(0x80, 0x50, 0);
        m99midi.injectMessage(0x90, 0x50, 127); m99midi.injectMessage(0x80, 0x50, 0);
        CHECK(m99.leftDeck() == 4, "botón de capa del controlador: A → C → 5");
        m99midi.learn("A.play");
        m99midi.injectMessage(0x90, 0x51, 127); m99midi.injectMessage(0x80, 0x51, 0);
        all[4]->load(tmp.filePath("t124.wav"));
        CHECK(waitLoaded(*all[4]), "pista en el deck 5");
        m99midi.injectMessage(0x90, 0x51, 127); m99midi.injectMessage(0x80, 0x51, 0);
        CHECK(all[4]->playing() && !all[0]->playing(), "play del controlador en el deck 5 (el lado izquierdo)");
        m99midi.clearAll();
        // El motor mezcla los 99 decks en tiempo real
        std::vector<float> o99(512 * 2);
        m99.setCrossfader(-1.0);
        QElapsedTimer w99; w99.start();
        double e2 = 0;
        const int blocks = int(2.0 * sr / 512);
        for (int i = 0; i < blocks; ++i) {
            e99.render(o99.data(), 512);
            for (float v : o99) e2 += double(v) * v;
        }
        const double secs = w99.nsecsElapsed() / 1e9;
        CHECK(e2 > 1.0, "se oye el deck 5 por el lado izquierdo");
        CHECK(secs < 1.0, "2 s de audio con 99 decks en %.3f s", secs);
        all[4]->playPause();
        m99.setDeckCount(6);
        CHECK(m99.deckCount() == 6 && m99.leftDeck() == 4 && m99.rightDeck() == 3, "al bajar a 6 decks se quedan el 5 y D a la vista");
        m99.setDeckCount(4);
        CHECK(m99.leftDeck() == 0, "con 4 decks el 5 ya no se usa: vuelve a A");
        QSettings().setValue("mixer/decks", 2);
    }

    std::printf("\n[42] Controladores HID\n");
    {
        const uint8_t desc[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x01,
            0x05, 0x09, 0x19, 0x01, 0x29, 0x08, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,   // 8 botones
            0x05, 0x01, 0x09, 0x30, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02,         // X 0-255
            0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,                           // rueda relativa
            0x09, 0x31, 0x15, 0x00, 0x26, 0xFF, 0x03, 0x75, 0x0A, 0x95, 0x01, 0x81, 0x02,                     // Y de 10 bits
            0x75, 0x06, 0x95, 0x01, 0x81, 0x03,                                                               // relleno
            0x85, 0x02, 0x09, 0x32, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02,         // reporte 2: Z (contador)
            0xC0};
        const jx::HidLayout lay = jx::HidLayout::parse(desc, sizeof desc);
        CHECK(lay.hasReportIds && lay.inputs.size() == 12, "descriptor leído: %zu controles", lay.inputs.size());
        CHECK(lay.inputs[10].bitOffset == 24 && lay.inputs[10].bitSize == 10 && lay.inputs[10].logicalMax == 1023
              && lay.inputs[9].relative && lay.inputs[9].logicalMin == -127 && lay.inputs[11].reportId == 2 && lay.inputs[0].usagePage == 9,
              "posiciones, tamaños y rangos de cada control");
        jx::HidDecoder dec(lay);
        auto rep1 = [](uint8_t buttons, uint8_t x, int8_t wheel, int y) {
            return QByteArray::fromRawData(nullptr, 0) + QByteArray(1, char(1)) + char(buttons) + char(x) + char(wheel)
                   + char(y & 0xFF) + char((y >> 8) & 0x03);
        };
        auto feed = [&](const QByteArray& r) { return dec.feed(reinterpret_cast<const uint8_t*>(r.constData()), size_t(r.size())); };
        CHECK(feed(rep1(0, 0, 0, 0)).empty(), "el primer reporte sólo da el estado inicial");
        auto ev = feed(rep1(0x04, 255, -3, 512));
        bool btn = false, xs = false, wh = false, ys = false;
        for (const auto& e : ev) {
            btn |= e.field == 2 && e.kind == 0 && e.pressed;
            xs |= e.field == 8 && e.kind == 1 && e.value == 1.0;
            wh |= e.field == 9 && e.kind == 2 && e.delta == -3;
            ys |= e.field == 10 && e.kind == 1 && std::abs(e.value - 512.0 / 1023) < 1e-9;
        }
        CHECK(ev.size() == 4 && btn && xs && wh && ys, "botón 3, X al máximo, rueda −3 y Y a la mitad (%zu eventos)", ev.size());
        CHECK(feed(rep1(0x04, 255, 0, 512)).empty(), "sin cambios, sin eventos");
        const QByteArray z1("\x02\xFA", 2), z2("\x02\x03", 2);
        feed(z1);
        const auto zev = feed(z2);
        CHECK(zev.size() == 1 && zev[0].field == 11 && zev[0].delta == 9, "un contador que da la vuelta (250 → 3 = +9)");

        // De extremo a extremo: el equipo se aprende y se usa como uno MIDI
        QSettings().remove("hid");
        jx::Mixer hmx(&eng, {&a, &b});
        jx::MidiManager hm(QList<jx::DeckController*>{&a, &b}, &hmx);
        hm.clearAll();
        jx::HidManager hidm(&hm);
        const QString hidId = QStringLiteral("1234:abcd");
        hidm.feedForTest(hidId, lay, rep1(0, 128, 0, 0));
        CHECK(hidm.devices().size() == 1 && hidm.devices()[0].toMap().value("slot").toInt() == 1, "equipo HID en la ranura 1");
        hm.learn("A.keylock");
        hidm.feedForTest(hidId, lay, rep1(0x01, 128, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0x00, 128, 0, 0));
        CHECK(hm.bindings().value("A.keylock").toString() == "HID 1 · botón 0", "aprender un botón HID (%s)", qPrintable(hm.bindings().value("A.keylock").toString()));
        const bool kl0 = a.keyLock();
        hidm.feedForTest(hidId, lay, rep1(0x01, 128, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0x00, 128, 0, 0));
        CHECK(a.keyLock() != kl0, "el botón HID alterna key lock");
        hm.learn("xfader");
        hidm.feedForTest(hidId, lay, rep1(0, 100, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0, 0, 0, 0));
        CHECK(hmx.crossfader() == -1.0, "crossfader con un control HID absoluto");
        hidm.feedForTest(hidId, lay, rep1(0, 255, 0, 0));
        CHECK(hmx.crossfader() == 1.0, "…al otro lado");
        hm.learn("A.jog");
        hidm.feedForTest(hidId, lay, QByteArray("\x02\x10", 2));
        hidm.feedForTest(hidId, lay, QByteArray("\x02\x14", 2));
        CHECK(hm.bindings().value("A.jog").toString() == "HID 1 · giro 11", "un plato con contador se aprende como giro (%s)",
              qPrintable(hm.bindings().value("A.jog").toString()));
        hm.learn("A.pitch");
        hidm.feedForTest(hidId, lay, rep1(0, 255, 5, 0));   // la rueda relativa
        CHECK(hm.bindings().value("A.pitch").toString() == "HID 1 · giro 9", "control relativo");
        hm.clearBinding("A.pitch");
        CHECK(hm.saveMapping(tmp.filePath("hid.json")), "mapeo con controles HID guardado");
        hm.clearAll();
        CHECK(hm.loadMapping(tmp.filePath("hid.json")) && hm.bindings().value("A.keylock").toString() == "HID 1 · botón 0"
              && hm.bindings().value("A.jog").toString() == "HID 1 · giro 11", "y recargado");
        // La capa SHIFT también vale para HID
        hm.learn("shift");
        hidm.feedForTest(hidId, lay, rep1(0x80, 255, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0x00, 255, 0, 0));
        hm.learn("A.quantize");
        hidm.feedForTest(hidId, lay, rep1(0x80, 255, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0x81, 255, 0, 0));
        hidm.feedForTest(hidId, lay, rep1(0x00, 255, 0, 0));
        CHECK(hm.bindings().value("A.quantize").toString() == "SHIFT + HID 1 · botón 0", "SHIFT + botón HID (%s)", qPrintable(hm.bindings().value("A.quantize").toString()));
        hm.clearAll();
        QSettings().remove("hid");
    }

    std::printf("\n[43] Efectos CLAP\n");
    {
        const QVector<jx::ClapPlugin::Info> found = jx::ClapPlugin::scan({QStringLiteral(JX_TEST_CLAP_DIR)});
        CHECK(found.size() == 1 && found[0].name == "Ganancia de prueba" && found[0].id == "org.jockermx.test-gain",
              "efecto CLAP encontrado en la carpeta (%lld)", static_cast<long long>(found.size()));
        if (!found.isEmpty()) {
            if (b.playing()) b.playPause();
            if (a.playing()) a.playPause();
            a.load(tmp.filePath("t124.wav"));
            waitLoaded(a);
            a.setVolume(1); a.setGain(0); a.setFxType(0); a.setPfl(false); eng.crossfader.store(0.f);
            a.seekFraction(0.2);
            a.playPause();
            renderSecs(0.2);
            std::vector<float> dry; renderSecs(1.0, &dry);
            CHECK(a.loadPlugin(found[0].path, found[0].id) && a.pluginName() == "Ganancia de prueba", "cargado en el deck A (%s)", qPrintable(a.pluginError()));
            const QVariantList prm = a.pluginParams();
            CHECK(prm.size() == 1 && prm[0].toMap().value("name").toString() == "Gain" && prm[0].toMap().value("max").toDouble() == 2.0,
                  "sus parámetros: %s", prm.isEmpty() ? "-" : qPrintable(prm[0].toMap().value("name").toString()));
            a.setPluginParam(0, 0.5);
            renderSecs(0.1);
            std::vector<float> half; renderSecs(1.0, &half);
            CHECK(std::abs(rms(half) / rms(dry) - 0.5) < 0.05, "Gain 0.5: la mitad de nivel (%.3f → %.3f)", rms(dry), rms(half));
            a.setPluginBypass(true);
            renderSecs(0.1);
            std::vector<float> byp; renderSecs(1.0, &byp);
            CHECK(std::abs(rms(byp) / rms(dry) - 1.0) < 0.1, "en bypass suena como antes (%.3f)", rms(byp));
            a.setPluginBypass(false);
            a.setPluginParam(0, 0.0);
            renderSecs(0.1);
            std::vector<float> mute; renderSecs(0.5, &mute);
            CHECK(rms(mute) < 0.002, "Gain 0: silencio");
            a.unloadPlugin();
            renderSecs(0.1);
            std::vector<float> back; renderSecs(1.0, &back);
            CHECK(a.pluginName().isEmpty() && std::abs(rms(back) / rms(dry) - 1.0) < 0.1, "al quitarlo vuelve el sonido");
            CHECK(!a.loadPlugin(QStringLiteral(JX_TEST_DATA_DIR) + "/stems-referencia.json", "x") && !a.pluginError().isEmpty(),
                  "un archivo que no es plugin da un error claro (%s)", qPrintable(a.pluginError()));
            a.playPause();
        }
    }

    const QByteArray extra = qgetenv("JX_EXTRA_AUDIO");
    if (!extra.isEmpty()) {
        std::printf("\n[10] Archivos externos (%s)\n", extra.constData());
        for (const QFileInfo& fi : QDir(QString::fromLocal8Bit(extra)).entryInfoList(QDir::Files)) {
            QString err;
            auto t = jx::loadAndAnalyze(fi.filePath(), sr, &err);
            const jx::TrackTags tg = jx::readTags(fi.filePath());
            CHECK(t != nullptr, "%s → %.2f BPM, %s, %.1f s, etiqueta «%s»", qPrintable(fi.fileName()), t ? t->bpm : 0.0,
                  t ? qPrintable(t->musicalKey) : "-", tg.duration, qPrintable(tg.title));
        }
    }

    std::printf("\nResultado: %d correctas, %d fallidas\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

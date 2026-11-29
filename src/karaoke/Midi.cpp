// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Midi.h"

#include <QCoreApplication>

#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>

namespace jx {

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr size_t kMaxEvents = 2'000'000;

QString decodeText(QByteArray raw) {
    while (raw.endsWith('\0')) raw.chop(1);
    const QString u = QString::fromUtf8(raw);
    if (!u.contains(QChar::ReplacementCharacter)) return u;
    return QString::fromLatin1(raw);   // los .kar suelen venir en Latin-1 / Windows-1252
}

struct Reader {
    const uchar* d;
    size_t n, p = 0;
    bool ok = true;
    uint8_t u8() { if (p >= n) { ok = false; return 0; } return d[p++]; }
    uint32_t be(int bytes) { uint32_t v = 0; for (int i = 0; i < bytes; ++i) v = (v << 8) | u8(); return v; }
    uint32_t varlen() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) { const uint8_t c = u8(); v = (v << 7) | (c & 0x7F); if (!(c & 0x80)) return v; }
        return v;
    }
};

// ------------------------------------------------------------------ síntesis
struct Rng {
    uint32_t s = 0x12345678u;
    float next() { s = s * 1664525u + 1013904223u; return float(int32_t(s)) / 2147483648.0f; }
};

constexpr int kTable = 2048;

// Tabla de un ciclo con armónicos (limitados para no pasar de Nyquist)
using Table = std::array<float, kTable + 1>;
std::shared_ptr<Table> makeTable(const std::vector<float>& harmonics) {
    auto t = std::make_shared<Table>();
    double peak = 0;
    std::vector<double> v(kTable, 0.0);
    for (size_t h = 0; h < harmonics.size(); ++h) {
        if (harmonics[h] == 0) continue;
        for (int i = 0; i < kTable; ++i) v[i] += harmonics[h] * std::sin(kTwoPi * double(h + 1) * i / kTable);
    }
    for (double x : v) peak = std::max(peak, std::abs(x));
    for (int i = 0; i < kTable; ++i) (*t)[i] = float(peak > 0 ? v[i] / peak : 0);
    (*t)[kTable] = (*t)[0];
    return t;
}

inline float readTable(const Table& t, double phase) {   // fase en ciclos [0,1)
    const double x = phase * kTable;
    const int i = int(x);
    const float f = float(x - i);
    return t[i] + (t[i + 1] - t[i]) * f;
}

enum class Voice { Piano, Bell, Organ, Pluck, Bass, Strings, Brass, Reed, Pipe, Lead, Pad, Fx };

Voice voiceFor(int program) {
    switch (program / 8) {
    case 0: return Voice::Piano;
    case 1: return Voice::Bell;
    case 2: return Voice::Organ;
    case 3: return Voice::Pluck;
    case 4: return Voice::Bass;
    case 5: case 6: return Voice::Strings;
    case 7: return Voice::Brass;
    case 8: return Voice::Reed;
    case 9: return Voice::Pipe;
    case 10: return Voice::Lead;
    case 11: return Voice::Pad;
    case 12: return Voice::Pad;
    case 13: return Voice::Pluck;
    case 14: return Voice::Bell;
    default: return Voice::Fx;
    }
}

std::vector<float> spectrum(Voice v, int maxH) {
    std::vector<float> h(size_t(std::max(1, maxH)), 0.f);
    for (int i = 0; i < maxH; ++i) {
        const float n = float(i + 1);
        switch (v) {
        case Voice::Piano: h[i] = std::pow(0.62f, float(i)) * (i == 1 ? 1.1f : 1.f); break;
        case Voice::Organ: { static const float o[] = {1, 0.8f, 0.6f, 0.5f, 0.15f, 0.3f, 0, 0.25f}; h[i] = i < 8 ? o[i] : 0; break; }
        case Voice::Strings: case Voice::Brass: case Voice::Pad: h[i] = 1.f / n; break;
        case Voice::Reed: case Voice::Lead: h[i] = (i % 2 == 0) ? 1.f / n : (v == Voice::Reed ? 0.12f / n : 0.f); break;
        case Voice::Pipe: h[i] = i == 0 ? 1.f : (i == 1 ? 0.12f : (i == 2 ? 0.05f : 0)); break;
        default: h[i] = i == 0 ? 1.f : 0.f; break;
        }
    }
    return h;
}

struct Note {
    double on = 0, off = -1;
    int ch = 0, key = 60, vel = 100, program = 0;
    float gain = 1, pan = 0.5f, bend = 0;
};

// Batería GM en el canal 10
void renderDrum(int key, float amp, double sr, std::vector<float>& out, Rng& rng) {
    auto len = [&](double s) { return size_t(s * sr); };
    float prev = 0;
    auto hp = [&](float x) { const float y = x - prev; prev = x; return y; };
    double phase = 0;
    if (key == 35 || key == 36) {   // bombo
        out.resize(len(0.45));
        for (size_t i = 0; i < out.size(); ++i) {
            const double t = i / sr;
            const double f = 45 + 85 * std::exp(-t / 0.035);
            phase += f / sr;
            out[i] = amp * float(std::sin(kTwoPi * phase) * std::exp(-t / 0.22) + (t < 0.004 ? rng.next() * 0.3 : 0));
        }
    } else if (key == 38 || key == 40 || key == 37 || key == 39) {   // caja, aro, palmas
        const bool clap = key == 39, rim = key == 37;
        out.resize(len(rim ? 0.08 : 0.3));
        for (size_t i = 0; i < out.size(); ++i) {
            const double t = i / sr;
            phase += 190.0 / sr;
            const double tone = rim ? std::sin(kTwoPi * phase * 2.6) * std::exp(-t / 0.015) : std::sin(kTwoPi * phase) * std::exp(-t / 0.05) * 0.6;
            double env = std::exp(-t / (clap ? 0.09 : 0.12));
            if (clap) env *= (t < 0.03 ? (std::fmod(t, 0.01) < 0.004 ? 1.0 : 0.3) : 1.0);
            out[i] = amp * float(tone + (rim ? 0 : hp(rng.next()) * env * 0.9));
        }
    } else if (key == 42 || key == 44 || key == 46) {   // charles
        const double d = key == 46 ? 0.32 : (key == 44 ? 0.07 : 0.045);
        out.resize(len(d * 5));
        for (size_t i = 0; i < out.size(); ++i) out[i] = amp * 0.55f * hp(rng.next()) * float(std::exp(-(i / sr) / d));
    } else if (key == 41 || key == 43 || key == 45 || key == 47 || key == 48 || key == 50) {   // toms
        const double f0 = key == 41 ? 80 : key == 43 ? 95 : key == 45 ? 110 : key == 47 ? 130 : key == 48 ? 150 : 175;
        out.resize(len(0.5));
        for (size_t i = 0; i < out.size(); ++i) {
            const double t = i / sr;
            phase += f0 * (1 + 0.5 * std::exp(-t / 0.05)) / sr;
            out[i] = amp * 0.9f * float(std::sin(kTwoPi * phase) * std::exp(-t / 0.18));
        }
    } else if (key == 49 || key == 57 || key == 52 || key == 55 || key == 51 || key == 59 || key == 53) {   // platillos
        const bool ride = key == 51 || key == 59 || key == 53;
        const double d = ride ? 0.55 : 1.0;
        out.resize(len(d * 3));
        for (size_t i = 0; i < out.size(); ++i) {
            const double t = i / sr;
            phase += 620.0 / sr;
            out[i] = amp * float((hp(rng.next()) * (ride ? 0.28 : 0.45) + (ride ? std::sin(kTwoPi * phase) * 0.12 : 0)) * std::exp(-t / d));
        }
    } else if (key == 56) {   // cencerro
        out.resize(len(0.3));
        double p2 = 0;
        for (size_t i = 0; i < out.size(); ++i) {
            phase += 545.0 / sr; p2 += 815.0 / sr;
            const float s = (std::fmod(phase, 1.0) < 0.5 ? 0.5f : -0.5f) + (std::fmod(p2, 1.0) < 0.5 ? 0.5f : -0.5f);
            out[i] = amp * 0.3f * s * float(std::exp(-(i / sr) / 0.08));
        }
    } else {   // pandero, maracas, claves… : golpe corto de ruido
        out.resize(len(0.2));
        for (size_t i = 0; i < out.size(); ++i) out[i] = amp * 0.4f * hp(rng.next()) * float(std::exp(-(i / sr) / 0.05));
    }
}

// Instrumentos melódicos
void renderNote(const Note& n, double sr, std::vector<float>& out, Rng& rng,
                std::map<std::pair<int, int>, std::shared_ptr<Table>>& tables) {
    const Voice v = voiceFor(n.program);
    const double f = 440.0 * std::pow(2.0, (n.key + n.bend - 69) / 12.0);
    const double held = std::clamp(n.off - n.on, 0.02, 12.0);
    const bool percussive = v == Voice::Piano || v == Voice::Bell || v == Voice::Pluck || v == Voice::Bass;
    // Envolvente: ataque, caída y relajación
    double atk = 0.005, rel = 0.12, decayT = 0, sustain = 1;
    switch (v) {
    case Voice::Piano: decayT = std::clamp(2.2 - (n.key - 40) * 0.035, 0.35, 2.6); sustain = 0; rel = 0.12; break;
    case Voice::Bell: decayT = 1.4; sustain = 0; rel = 0.4; break;
    case Voice::Organ: atk = 0.01; rel = 0.06; break;
    case Voice::Strings: atk = 0.12; rel = 0.35; break;
    case Voice::Pad: atk = 0.35; rel = 0.8; break;
    case Voice::Brass: atk = 0.04; rel = 0.12; break;
    case Voice::Reed: case Voice::Pipe: atk = 0.03; rel = 0.1; break;
    case Voice::Lead: atk = 0.01; rel = 0.1; break;
    case Voice::Fx: atk = 0.05; rel = 0.3; break;
    default: break;
    }
    const size_t total = size_t((held + rel) * sr);
    out.assign(total, 0.f);
    const size_t offAt = size_t(held * sr);

    if (v == Voice::Pluck || v == Voice::Bass) {
        // Karplus-Strong: cuerda pulsada (guitarras, bajos, arpas)
        const double period = sr / f;
        const size_t L = std::max<size_t>(2, size_t(period));
        const double frac = period - double(L);
        std::vector<float> buf(L);
        const float bright = v == Voice::Bass ? 0.35f : 0.75f;
        float lp = 0;
        for (size_t i = 0; i < L; ++i) { const float x = rng.next(); lp += (x - lp) * bright; buf[i] = lp; }
        const double decay = v == Voice::Bass ? 0.996 : 0.994;
        size_t idx = 0;
        float last = 0;
        double relEnv = 1.0;
        const double relK = std::exp(-1.0 / (0.03 * sr));
        for (size_t i = 0; i < total; ++i) {
            const size_t j = (idx + 1) % L;
            const float cur = buf[idx];
            const float avg = float(decay * (0.5 * cur + 0.5 * buf[j]));
            const float y = float(cur * (1 - frac) + buf[j] * frac);
            buf[idx] = avg;
            idx = j;
            last = y;
            if (i >= offAt) relEnv *= relK;
            out[i] = last * float(relEnv) * (v == Voice::Bass ? 1.4f : 1.f);
        }
        return;
    }
    if (v == Voice::Bell) {
        static const double ratio[] = {1.0, 2.76, 5.4, 8.93};
        static const double amp[] = {1.0, 0.5, 0.25, 0.12};
        static const double dec[] = {1.0, 0.6, 0.35, 0.2};
        double ph[4] = {0, 0, 0, 0}, env[4] = {1, 1, 1, 1}, k4[4];
        for (int k = 0; k < 4; ++k) k4[k] = std::exp(-1.0 / (decayT * dec[k] * sr));
        static const Table sine = *makeTable({1.f});
        const double relK = std::exp(-1.0 / (rel / 4.6 * sr));
        double relEnv = 1.0;
        for (size_t i = 0; i < total; ++i) {
            double s = 0;
            for (int k = 0; k < 4; ++k) {
                if (f * ratio[k] > sr * 0.45) continue;
                ph[k] += f * ratio[k] / sr; ph[k] -= std::floor(ph[k]);
                env[k] *= k4[k];
                s += amp[k] * readTable(sine, ph[k]) * env[k];
            }
            double e = i < size_t(0.002 * sr) ? i / (0.002 * sr) : 1.0;
            if (i >= offAt) { relEnv *= relK; e *= relEnv; }
            out[i] = float(s * e * 0.6);
        }
        return;
    }
    const int maxH = std::clamp(int(sr * 0.45 / f), 1, v == Voice::Pipe ? 3 : 24);
    auto& tab = tables[{int(v), maxH}];
    if (!tab) tab = makeTable(spectrum(v, maxH));
    const bool detune = v == Voice::Strings || v == Voice::Pad || v == Voice::Brass;
    const bool vibrato = v == Voice::Strings || v == Voice::Reed || v == Voice::Pipe;
    // Envolvente y filtro calculados por bloques (32 muestras) para que un .kar completo se sintetice en segundos
    constexpr size_t kBlock = 32;
    const double atkSamples = std::max(1.0, atk * sr);
    const double decayK = decayT > 0 ? std::exp(-1.0 / (decayT * sr)) : 1.0;
    const double relK = std::exp(-1.0 / (rel / 4.6 * sr));
    double decayEnv = 1.0, relEnv = 1.0;
    double p1 = 0, p2 = 0.37;
    float lp = 0, a = 1;
    double vib = 1.0;
    for (size_t i = 0; i < total; ++i) {
        if (i % kBlock == 0) {
            const double t = i / sr;
            vib = vibrato && t > 0.3 ? 1 + 0.0025 * std::sin(kTwoPi * 5.5 * t) : 1.0;
            // Paso bajo: más brillante al principio (metales, piano) y suave en cuerdas/pads
            double cutoff = v == Voice::Brass ? 1200 + 3500 * std::min(1.0, t / 0.08) * std::exp(-t / 0.8)
                          : v == Voice::Pad ? 1800 : v == Voice::Strings ? 3500 : v == Voice::Piano ? 1500 + 5000 * std::exp(-t / 0.25) : 9000;
            cutoff = std::max(cutoff, f * 1.5);
            a = float(1 - std::exp(-kTwoPi * cutoff / sr));
        }
        p1 += f * vib / sr; p1 -= std::floor(p1);
        float x = readTable(*tab, p1);
        if (detune) { p2 += f * vib * 1.004 / sr; p2 -= std::floor(p2); x = 0.5f * (x + readTable(*tab, p2)); }
        if (v == Voice::Pipe) x += rng.next() * 0.04f;
        lp += (x - lp) * a;
        double e = i < atkSamples ? i / atkSamples : 1.0;
        if (decayT > 0) { if (i >= atkSamples) decayEnv *= decayK; e *= sustain + (1 - sustain) * decayEnv; }
        if (i >= offAt) { relEnv *= relK; e *= relEnv; }
        out[i] = lp * float(e) * (percussive ? 1.0f : 0.8f);
    }
}

// Reverberación pequeña (Freeverb simplificado) para que no suene seco
class Reverb {
public:
    explicit Reverb(double sr, int spread) {
        static const int comb[] = {1116, 1188, 1277, 1356};
        static const int ap[] = {556, 441};
        const double k = sr / 44100.0;
        for (int c : comb) m_comb.push_back({std::vector<float>(size_t((c + spread) * k), 0.f), 0, 0.f});
        for (int a : ap) m_ap.push_back({std::vector<float>(size_t((a + spread) * k), 0.f), 0});
    }
    float process(float x) {
        float out = 0;
        for (auto& c : m_comb) {
            float& y = c.buf[c.i];
            c.store = y * 0.8f + c.store * 0.2f;
            const float o = y;
            y = x + c.store * 0.78f;
            if (++c.i >= c.buf.size()) c.i = 0;
            out += o;
        }
        for (auto& a : m_ap) {
            float& y = a.buf[a.i];
            const float o = -out + y;
            y = out + y * 0.5f;
            if (++a.i >= a.buf.size()) a.i = 0;
            out = o;
        }
        return out;
    }
private:
    struct Comb { std::vector<float> buf; size_t i; float store; };
    struct Ap { std::vector<float> buf; size_t i; };
    std::vector<Comb> m_comb;
    std::vector<Ap> m_ap;
};

} // namespace

// ================================================================== lectura
bool MidiFile::isMidiFile(const QString& path) {
    const QString s = QFileInfo(path).suffix().toLower();
    return s == QLatin1String("mid") || s == QLatin1String("midi") || s == QLatin1String("kar");
}

bool MidiFile::load(const QString& path, QString* error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (error) *error = QCoreApplication::translate("jx", "No se pudo abrir el archivo"); return false; }
    if (f.size() > 16 * 1024 * 1024) { if (error) *error = QCoreApplication::translate("jx", "Archivo MIDI demasiado grande"); return false; }
    return parse(f.readAll(), error);
}

bool MidiFile::parse(const QByteArray& bytes, QString* error) {
    m_events.clear();
    m_duration = 0;
    m_notes = 0;
    m_title.clear();
    m_artist.clear();
    const int start = bytes.indexOf("MThd");   // también RIFF/RMID con el MIDI dentro
    if (start < 0 || start > 64) { if (error) *error = QCoreApplication::translate("jx", "No es un archivo MIDI"); return false; }
    Reader r{reinterpret_cast<const uchar*>(bytes.constData()), size_t(bytes.size()), size_t(start) + 4};
    const uint32_t hdrLen = r.be(4);
    const size_t hdrStart = r.p;
    r.be(2);   // formato
    const int ntrks = int(r.be(2));
    const uint16_t division = uint16_t(r.be(2));
    if (!r.ok || division == 0) { if (error) *error = QCoreApplication::translate("jx", "Encabezado MIDI dañado"); return false; }
    r.p = hdrStart + hdrLen;

    struct Raw { uint64_t tick; size_t order; MidiEvent e; };
    std::vector<Raw> raws;
    for (int t = 0; t < ntrks && r.p + 8 <= r.n; ++t) {
        // Saltar bloques desconocidos hasta MTrk
        while (r.p + 8 <= r.n && std::memcmp(r.d + r.p, "MTrk", 4) != 0) { r.p += 4; const uint32_t l = r.be(4); r.p += l; }
        if (r.p + 8 > r.n) break;
        r.p += 4;
        const uint32_t len = r.be(4);
        const size_t end = std::min(r.n, r.p + len);
        uint64_t tick = 0;
        uint8_t running = 0;
        while (r.p < end && r.ok && raws.size() < kMaxEvents) {
            tick += r.varlen();
            uint8_t st = r.d[r.p < r.n ? r.p : r.n - 1];
            if (st < 0x80) {
                if (!running) break;
                st = running;
            } else {
                ++r.p;
            }
            MidiEvent e;
            e.track = t;
            e.status = st;
            if (st == 0xFF) {
                e.meta = r.u8();
                const uint32_t l = r.varlen();
                if (r.p + l > r.n) { r.ok = false; break; }
                e.data = QByteArray(reinterpret_cast<const char*>(r.d + r.p), int(l));
                r.p += l;
                if (e.meta == 0x2F) break;   // fin de pista
                raws.push_back({tick, raws.size(), e});
            } else if (st == 0xF0 || st == 0xF7) {
                const uint32_t l = r.varlen();
                r.p += l;
            } else if (st >= 0xF1) {
                // mensajes de sistema sin datos en archivos: ignorar
            } else {
                running = st;
                e.a = r.u8() & 0x7F;
                const int k = st & 0xF0;
                if (k != 0xC0 && k != 0xD0) e.b = r.u8() & 0x7F;
                raws.push_back({tick, raws.size(), e});
            }
        }
        r.ok = true;
        r.p = end;
    }
    if (raws.empty()) { if (error) *error = QCoreApplication::translate("jx", "El archivo MIDI está vacío"); return false; }
    std::stable_sort(raws.begin(), raws.end(), [](const Raw& a, const Raw& b) { return a.tick < b.tick; });

    // Mapa de tempo: ticks → segundos
    const bool smpte = division & 0x8000;
    const double ticksPerSecond = smpte ? double(-int8_t(division >> 8)) * (division & 0xFF) : 0;
    double usPerQuarter = 500000, seconds = 0;
    uint64_t lastTick = 0;
    m_events.reserve(raws.size());
    int titles = 0;
    for (Raw& x : raws) {
        if (smpte) seconds = ticksPerSecond > 0 ? x.tick / ticksPerSecond : 0;
        else seconds += double(x.tick - lastTick) * usPerQuarter / 1e6 / division;
        lastTick = x.tick;
        x.e.time = seconds;
        if (x.e.status == 0xFF && x.e.meta == 0x51 && x.e.data.size() == 3) {
            const auto* d = reinterpret_cast<const uchar*>(x.e.data.constData());
            const double us = (d[0] << 16) | (d[1] << 8) | d[2];
            if (us > 0) usPerQuarter = us;
        }
        if (x.e.status == 0xFF && x.e.meta == 0x01 && x.e.data.startsWith("@T")) {
            const QString v = decodeText(x.e.data.mid(2)).trimmed();
            if (titles == 0) m_title = v; else if (titles == 1) m_artist = v;
            ++titles;
        }
        if ((x.e.status & 0xF0) == 0x90 && x.e.b > 0) ++m_notes;
        m_events.push_back(std::move(x.e));
    }
    m_duration = m_events.back().time;
    return true;
}

QVector<LrcLine> MidiFile::lyrics() const {
    // Fuente: el texto del karaoke (.kar) en la pista que más tiene, o los metas «lyric»
    std::map<int, int> textCount;
    int lyricCount = 0;
    for (const MidiEvent& e : m_events) {
        if (e.status != 0xFF || e.data.isEmpty()) continue;
        if (e.meta == 0x01 && !e.data.startsWith('@')) ++textCount[e.track];
        if (e.meta == 0x05) ++lyricCount;
    }
    int bestTrack = -1, best = 0;
    for (auto [t, c] : textCount) if (c > best) { best = c; bestTrack = t; }
    const bool useText = best >= 4 && best >= lyricCount;
    if (!useText && lyricCount < 4) return {};

    QVector<LrcLine> out;
    LrcLine cur;
    auto flush = [&]() {
        const QString trimmed = cur.text.trimmed();
        if (!trimmed.isEmpty()) {
            const int lead = int(cur.text.indexOf(trimmed));
            cur.text = trimmed;
            for (auto& w : cur.words) w.second = std::clamp(w.second - lead, 0, int(trimmed.size()));
            out << cur;
        }
        cur = LrcLine();
    };
    for (const MidiEvent& e : m_events) {
        if (e.status != 0xFF) continue;
        if (useText ? (e.meta != 0x01 || e.track != bestTrack || e.data.startsWith('@')) : e.meta != 0x05) continue;
        QString s = decodeText(e.data);
        if (s.startsWith('\\') || s.startsWith('/')) { flush(); s = s.mid(1); }
        const bool endAfter = s.endsWith('\r') || s.endsWith('\n');
        s.remove('\r');
        s.remove('\n');
        if (!s.isEmpty()) {
            if (cur.text.trimmed().isEmpty()) cur.time = e.time;
            cur.words << qMakePair(e.time, int(cur.text.size()));
            cur.text += s;
        }
        if (endAfter) flush();
    }
    flush();
    return out;
}

// ================================================================== síntesis
std::vector<float> MidiFile::render(double sr, double maxSeconds) const {
    std::vector<Note> notes;
    std::array<int, 16> program{}, volume{}, expr{}, pan{};
    std::array<float, 16> bend{};
    std::array<bool, 16> sustain{};
    std::array<std::vector<size_t>, 16> held;
    std::map<int, std::vector<size_t>> active;   // canal*128+nota → notas sonando (FIFO)
    volume.fill(100); expr.fill(127); pan.fill(64);
    auto release = [&](size_t idx, int ch, double t) {
        if (sustain[ch]) held[ch].push_back(idx);
        else notes[idx].off = t;
    };
    for (const MidiEvent& e : m_events) {
        if (e.status == 0xFF || e.time > maxSeconds) continue;
        const int ch = e.channel();
        switch (e.kind()) {
        case 0x90:
            if (e.b > 0) {
                Note n;
                n.on = e.time; n.ch = ch; n.key = e.a; n.vel = e.b; n.program = program[ch]; n.bend = bend[ch];
                n.gain = float(std::pow(volume[ch] / 127.0, 2) * std::pow(expr[ch] / 127.0, 2));
                n.pan = float(pan[ch] / 127.0);
                active[ch * 128 + e.a].push_back(notes.size());
                notes.push_back(n);
                break;
            }
            [[fallthrough]];
        case 0x80: {
            auto& v = active[ch * 128 + e.a];
            if (!v.empty()) { release(v.front(), ch, e.time); v.erase(v.begin()); }
            break;
        }
        case 0xB0:
            if (e.a == 7) volume[ch] = e.b;
            else if (e.a == 11) expr[ch] = e.b;
            else if (e.a == 10) pan[ch] = e.b;
            else if (e.a == 64) {
                const bool on = e.b >= 64;
                if (sustain[ch] && !on) { for (size_t i : held[ch]) if (notes[i].off < 0) notes[i].off = e.time; held[ch].clear(); }
                sustain[ch] = on;
            } else if (e.a == 121) { expr[ch] = 127; bend[ch] = 0; sustain[ch] = false; }
            else if (e.a == 120 || e.a == 123) {
                for (auto& [k, v] : active) if (k / 128 == ch) { for (size_t i : v) notes[i].off = e.time; v.clear(); }
                for (size_t i : held[ch]) if (notes[i].off < 0) notes[i].off = e.time;
                held[ch].clear();
            }
            break;
        case 0xC0: program[ch] = e.a; break;
        case 0xE0: bend[ch] = float(((e.b << 7) | e.a) - 8192) / 8192.f * 2.f; break;
        default: break;
        }
    }
    const double end = std::min(maxSeconds, m_duration);
    for (Note& n : notes) if (n.off < 0) n.off = std::max(n.on + 0.05, end);

    const size_t frames = size_t((end + 2.5) * sr);
    std::vector<float> L(frames, 0.f), R(frames, 0.f);
    std::map<std::pair<int, int>, std::shared_ptr<Table>> tables;
    Rng rng;
    std::vector<float> buf;
    for (const Note& n : notes) {
        const float vel = float(std::pow(n.vel / 127.0, 1.5));
        if (n.ch == 9) renderDrum(n.key, vel * n.gain * 0.5f, sr, buf, rng);
        else renderNote(n, sr, buf, rng, tables);
        const float g = n.ch == 9 ? 1.f : vel * n.gain * 0.22f;
        const float gl = g * float(std::cos(n.pan * kTwoPi / 4)), gr = g * float(std::sin(n.pan * kTwoPi / 4));
        const size_t s0 = size_t(n.on * sr);
        const size_t cnt = std::min(buf.size(), frames > s0 ? frames - s0 : 0);
        for (size_t i = 0; i < cnt; ++i) { L[s0 + i] += buf[i] * gl; R[s0 + i] += buf[i] * gr; }
    }
    // Reverberación ligera y nivel final (pico a -1 dB)
    Reverb rl(sr, 0), rr(sr, 23);
    std::vector<float> out(frames * 2);
    float peak = 0;
    for (size_t i = 0; i < frames; ++i) {
        const float m = (L[i] + R[i]) * 0.5f * 0.03f;
        out[2 * i] = L[i] + rl.process(m);
        out[2 * i + 1] = R[i] + rr.process(m);
        peak = std::max({peak, std::abs(out[2 * i]), std::abs(out[2 * i + 1])});
    }
    if (peak > 1e-6f) { const float k = 0.89f / peak; for (float& x : out) x *= k; }
    return out;
}

} // namespace jx

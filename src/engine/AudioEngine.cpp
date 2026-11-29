// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "AudioEngine.h"
#include "MicChannel.h"

#include "miniaudio.h"

#include <QDebug>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace jx {

namespace {
constexpr int kMaxBlock = 4096;
constexpr float kHalfPi = 1.57079632679f;

void dataCallback(ma_device* dev, void* out, const void*, ma_uint32 frames) {
    auto* eng = static_cast<AudioEngine*>(dev->pUserData);
    float* o = static_cast<float*>(out);
    // Procesa en bloques acotados para no exceder buffers preasignados.
    ma_uint32 done = 0;
    const int ch = static_cast<int>(dev->playback.channels);
    while (done < frames) {
        const ma_uint32 n = std::min<ma_uint32>(frames - done, kMaxBlock);
        eng->render(o + static_cast<size_t>(done) * ch, static_cast<int>(n));
        done += n;
    }
}
} // namespace

AudioEngine::AudioEngine(int numDecks) {
    for (int i = 0; i < numDecks; ++i) {
        m_decks.push_back(std::make_unique<Deck>(i));
        m_channels.push_back(std::make_unique<ChannelParams>());
        m_fx.push_back(std::make_unique<EffectUnit>());
    }
    m_dsp.resize(numDecks);
    m_deckBuf.assign(numDecks, std::vector<float>(kMaxBlock * 2, 0.f));
    m_master.assign(kMaxBlock * 2, 0.f);
    m_cue.assign(kMaxBlock * 2, 0.f);
    m_stream.assign(kMaxBlock * 2, 0.f);
    m_micBuf.assign(kMaxBlock, 0.f);
    m_duckBuf.assign(kMaxBlock, 1.f);
}

AudioEngine::~AudioEngine() { m_recorder.stop(); stop(); }

QStringList AudioEngine::playbackDevices() {
    QStringList out;
    ma_context ctx;
    if (ma_context_init(nullptr, 0, nullptr, &ctx) != MA_SUCCESS) return out;
    ma_device_info* infos = nullptr;
    ma_uint32 count = 0;
    if (ma_context_get_devices(&ctx, &infos, &count, nullptr, nullptr) == MA_SUCCESS)
        for (ma_uint32 i = 0; i < count; ++i) out << QString::fromUtf8(infos[i].name);
    ma_context_uninit(&ctx);
    out.removeDuplicates();
    return out;
}

bool AudioEngine::restart(const QString& device, int periodFrames) {
    stop();   // la grabación sigue: escribe desde su propio hilo y no depende del dispositivo
    m_null = false;
    if (start(device, periodFrames)) return true;
    return start({}, 256);   // si la tarjeta elegida falla, vuelve a la del sistema
}

bool AudioEngine::start(const QString& device, int periodFrames) {
    if (m_dev) return true;
    m_ctx = new ma_context;
    m_dev = new ma_device;
    const bool firstStart = m_deviceName.isEmpty();
    const QByteArray wanted = device.toUtf8();

    auto tryInit = [&](const ma_backend* backends, ma_uint32 count) -> bool {
        if (ma_context_init(backends, count, nullptr, m_ctx) != MA_SUCCESS) return false;
        ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
        // Tarjeta elegida por nombre (si no aparece, la del sistema)
        ma_device_id chosen{};
        bool haveId = false;
        if (!wanted.isEmpty()) {
            ma_device_info* infos = nullptr;
            ma_uint32 n = 0;
            if (ma_context_get_devices(m_ctx, &infos, &n, nullptr, nullptr) == MA_SUCCESS)
                for (ma_uint32 i = 0; i < n && !haveId; ++i)
                    if (wanted == infos[i].name) { chosen = infos[i].id; haveId = true; }
        }
        if (haveId) cfg.playback.pDeviceID = &chosen;
        cfg.playback.format = ma_format_f32;
        cfg.playback.channels = 0;            // canales nativos (4+ habilita audífonos)
        cfg.sampleRate = firstStart ? 0 : static_cast<ma_uint32>(m_sr);   // al cambiar de tarjeta se conserva (las pistas ya están a esa frecuencia)
        cfg.periodSizeInFrames = static_cast<ma_uint32>(std::clamp(periodFrames, 64, 4096));
        cfg.performanceProfile = ma_performance_profile_low_latency;
        cfg.dataCallback = dataCallback;
        cfg.pUserData = this;
        if (ma_device_init(m_ctx, &cfg, m_dev) != MA_SUCCESS) {
            ma_context_uninit(m_ctx);
            return false;
        }
        return true;
    };

    bool ok = tryInit(nullptr, 0);
    if (!ok) {
        const ma_backend nullBackend[] = {ma_backend_null};
        ok = tryInit(nullBackend, 1);
        m_null = ok;
    }
    if (!ok) {
        delete m_dev; m_dev = nullptr;
        delete m_ctx; m_ctx = nullptr;
        return false;
    }

    m_sr = m_dev->sampleRate;
    m_outCh = static_cast<int>(m_dev->playback.channels);
    if (m_outCh < 1) m_outCh = 2;
    m_block = static_cast<int>(m_dev->playback.internalPeriodSizeInFrames);
    m_deviceName = QString::fromUtf8(m_dev->playback.name);
    m_backend = QString::fromUtf8(ma_get_backend_name(m_ctx->backend));
    for (auto& d : m_decks) d->prepare(m_sr, kMaxBlock);
    for (auto& f : m_fx) f->prepare(m_sr);
    m_sampler.prepare(m_sr);
    m_mic.prepare(m_sr);

    if (ma_device_start(m_dev) != MA_SUCCESS) {
        qWarning() << "No se pudo iniciar el dispositivo de audio";
        return false;
    }
    qInfo().noquote() << "Audio:" << m_backend << "|" << m_deviceName << "|" << m_sr << "Hz |"
                      << m_outCh << "canales | periodo" << m_block;
    return true;
}

void AudioEngine::prepareOffline(double sampleRate, int outChannels) {
    m_sr = sampleRate;
    m_outCh = std::max(1, outChannels);
    m_null = true;
    for (auto& d : m_decks) d->prepare(m_sr, kMaxBlock);
    for (auto& f : m_fx) f->prepare(m_sr);
    m_sampler.prepare(m_sr);
    m_mic.prepare(m_sr);
}

void AudioEngine::stop() {
    if (m_dev) {
        ma_device_uninit(m_dev);
        delete m_dev; m_dev = nullptr;
    }
    if (m_ctx) {
        ma_context_uninit(m_ctx);
        delete m_ctx; m_ctx = nullptr;
    }
}

void AudioEngine::updateDsp(ChannelDsp& d, ChannelParams& p) {
    const float lo = p.eqLowDb.load(std::memory_order_relaxed);
    const float mi = p.eqMidDb.load(std::memory_order_relaxed);
    const float hi = p.eqHighDb.load(std::memory_order_relaxed);
    const float fi = p.filter.load(std::memory_order_relaxed);
    if (lo != d.lastLow) { d.low.set(Biquad::Type::LowShelf, m_sr, 200.0, 0.7, lo); d.lastLow = lo; }
    if (mi != d.lastMid) { d.mid.set(Biquad::Type::Peak, m_sr, 1000.0, 0.7, mi); d.lastMid = mi; }
    if (hi != d.lastHigh) { d.high.set(Biquad::Type::HighShelf, m_sr, 4000.0, 0.7, hi); d.lastHigh = hi; }
    if (fi != d.lastFilt) {
        if (fi < -0.02f) {
            const double f = 20000.0 * std::pow(0.0075, -fi);   // 20 kHz → 150 Hz
            d.filt.set(Biquad::Type::LowPass, m_sr, f, 0.9, 0);
        } else if (fi > 0.02f) {
            const double f = 20.0 * std::pow(400.0, fi);         // 20 Hz → 8 kHz
            d.filt.set(Biquad::Type::HighPass, m_sr, f, 0.9, 0);
        }
        if ((d.lastFilt >= -0.02f && d.lastFilt <= 0.02f) || d.lastFilt == 999) d.filt.reset();
        d.lastFilt = fi;
    }
}

void AudioEngine::crossfaderGains(float xf, int curve, float* left, float* right) {
    xf = std::clamp(xf, -1.f, 1.f);
    const float t = (xf + 1.f) * 0.5f;   // 0 = todo a la izquierda, 1 = todo a la derecha
    switch (curve) {
    case 1:   // mezcla larga: potencia constante de punta a punta
        *left = std::cos(t * kHalfPi);
        *right = std::sin(t * kHalfPi);
        break;
    case 2:   // corte: el lado contrario entra completo en el primer 5 % (scratch)
        *left = t < 0.95f ? 1.f : (1.f - t) / 0.05f;
        *right = t > 0.05f ? 1.f : t / 0.05f;
        break;
    default:  // suave con meseta: ambos al 100 % en el centro
        *left = xf <= 0.f ? 1.f : std::cos(xf * kHalfPi);
        *right = xf >= 0.f ? 1.f : std::cos(-xf * kHalfPi);
        break;
    }
}

void AudioEngine::render(float* out, int n) {
    const int outCh = m_outCh;
    std::fill(m_master.begin(), m_master.begin() + n * 2, 0.f);
    std::fill(m_cue.begin(), m_cue.begin() + n * 2, 0.f);

    float xA = 1.f, xB = 1.f;
    crossfaderGains(crossfader.load(std::memory_order_relaxed), xfCurve.load(std::memory_order_relaxed), &xA, &xB);

    for (int d = 0; d < numDecks(); ++d) {
        float* buf = m_deckBuf[d].data();
        m_decks[d]->process(buf, n);
        ChannelParams& p = *m_channels[d];
        ChannelDsp& dsp = m_dsp[d];
        updateDsp(dsp, p);

        // Posición musical del deck para sincronizar los efectos
        double beatPos = 0, beatSamples = 0;
        if (const Track* tr = m_decks[d]->track(); tr && tr->bpm > 0) {
            const double bl = tr->sampleRate * 60.0 / tr->bpm;
            const double rate = std::max(0.05, m_decks[d]->baseRate());
            beatPos = (m_decks[d]->position.load(std::memory_order_relaxed) - tr->firstBeat) / bl;
            beatSamples = bl / rate;
        }

        const float targetGain = std::pow(10.f, p.gainDb.load(std::memory_order_relaxed) / 20.f);
        const float fader = p.fader.load(std::memory_order_relaxed);
        int side = p.xfSide.load(std::memory_order_relaxed);
        if (side < 0) side = numDecks() >= 2 ? (d % 2 == 0 ? 0 : 2) : 1;
        const float xg = side == 0 ? xA : side == 2 ? xB : 1.f;
        const float targetFader = fader * fader * xg;   // curva cuadrática del fader
        const bool pfl = p.pfl.load(std::memory_order_relaxed);
        const float fi = p.filter.load(std::memory_order_relaxed);
        const bool filtOn = fi < -0.02f || fi > 0.02f;

        float peak = 0.f;
        const float gStep = (targetGain - dsp.curGain) / n;
        const float fStep = (targetFader - dsp.curFader) / n;
        // 1) Gain + EQ + filtro (en sitio)
        for (int i = 0; i < n; ++i) {
            dsp.curGain += gStep;
            for (int c = 0; c < 2; ++c) {
                float s = buf[2 * i + c] * dsp.curGain;
                s = dsp.low.process(s, c);
                s = dsp.mid.process(s, c);
                s = dsp.high.process(s, c);
                if (filtOn) s = dsp.filt.process(s, c);
                buf[2 * i + c] = s;
            }
        }
        // 2) Efectos sincronizados al beat (pre-fader)
        m_fx[d]->process(buf, n, beatPos, beatSamples);
        // 3) Audífonos, fader y suma al master
        for (int i = 0; i < n; ++i) {
            dsp.curFader += fStep;
            for (int c = 0; c < 2; ++c) {
                const float s = buf[2 * i + c];
                if (pfl) m_cue[2 * i + c] += s;
                const float post = s * dsp.curFader;
                m_master[2 * i + c] += post;
                peak = std::max(peak, std::abs(post));
            }
        }
        dsp.curGain = targetGain;
        dsp.curFader = targetFader;
        p.peak.store(peak, std::memory_order_relaxed);
    }

    // Sampler directo al master (y a audífonos si está en PFL)
    m_sampler.process(m_master.data(), m_cue.data(), n);

    // Micrófono del DJ con talkover: la música baja mientras hablas. Puede ir a las bocinas, a la
    // transmisión/grabación, o a ambas; si los destinos difieren se arma un segundo bus para la transmisión.
    m_mic.process(m_micBuf.data(), m_duckBuf.data(), n);
    const bool micSpk = m_mic.toSpeakers.load(std::memory_order_relaxed);
    const bool micStr = m_mic.toStream.load(std::memory_order_relaxed);
    const bool twoBuses = micSpk != micStr;
    for (int i = 0; i < n; ++i) {
        const float dk = m_duckBuf[i], v = m_micBuf[i];
        const float ml = m_master[2 * i], mr = m_master[2 * i + 1];
        if (twoBuses) {
            m_stream[2 * i] = micStr ? ml * dk + v : ml;
            m_stream[2 * i + 1] = micStr ? mr * dk + v : mr;
        }
        if (micSpk) { m_master[2 * i] = ml * dk + v; m_master[2 * i + 1] = mr * dk + v; }
    }

    // Volumen maestro + limitador (ataque instantáneo, liberación ~120 ms)
    const float mv = masterVolume.load(std::memory_order_relaxed);
    const float rel = std::exp(-1.f / (0.12f * static_cast<float>(m_sr)));
    const float ceiling = 0.97f;
    auto limit = [&](float* buf, float& env, float* pkLo, float* pkRo, float* minGo) {
        float pkL = 0.f, pkR = 0.f, minG = 1.f;
        for (int i = 0; i < n; ++i) {
            float l = buf[2 * i] * mv, r = buf[2 * i + 1] * mv;
            const float pk = std::max(std::abs(l), std::abs(r));
            const float need = pk > ceiling ? ceiling / pk : 1.f;
            env = need < env ? need : (1.f - (1.f - env) * rel);
            env = std::min(env, 1.f);
            l *= env; r *= env;
            minG = std::min(minG, env);
            buf[2 * i] = l; buf[2 * i + 1] = r;
            pkL = std::max(pkL, std::abs(l)); pkR = std::max(pkR, std::abs(r));
        }
        if (pkLo) *pkLo = pkL;
        if (pkRo) *pkRo = pkR;
        if (minGo) *minGo = minG;
    };
    float pkL = 0.f, pkR = 0.f, minG = 1.f;
    limit(m_master.data(), m_limEnv, &pkL, &pkR, &minG);
    const float* busOut = m_master.data();
    if (twoBuses) { limit(m_stream.data(), m_limEnv2, nullptr, nullptr, nullptr); busOut = m_stream.data(); }
    m_recorder.push(busOut, n);              // grabación del master final (sin bloqueos)
    for (auto& slot : m_taps)
        if (AudioTap* tap = slot.load(std::memory_order_acquire)) tap->push(busOut, n);
    masterPeakL.store(pkL, std::memory_order_relaxed);
    masterPeakR.store(pkR, std::memory_order_relaxed);
    limiterGainReduction.store(1.f - minG, std::memory_order_relaxed);

    // Salida: master en 1-2; audífonos en 3-4 si existen; o "split cue" en estéreo.
    const float cm = cueMix.load(std::memory_order_relaxed);
    const float hv = headphoneVolume.load(std::memory_order_relaxed);
    const bool split = splitCue.load(std::memory_order_relaxed) && outCh >= 2;
    if (externalMixer.load(std::memory_order_relaxed) && outCh >= 4) {
        // Mezcladora externa: el deck A sale por 1-2, el B por 3-4 (y C/D por 5-6/7-8 si la tarjeta los tiene).
        // Fader y crossfader los pone la mezcladora; aquí sólo gain, EQ, filtro y efectos.
        for (int i = 0; i < n; ++i) {
            float* o = out + static_cast<size_t>(i) * outCh;
            for (int c = 0; c < outCh; ++c) o[c] = 0.f;
            for (int d = 0; d < numDecks() && 2 * d + 1 < outCh; ++d) {
                o[2 * d] = std::clamp(m_deckBuf[d][2 * i], -1.f, 1.f);
                o[2 * d + 1] = std::clamp(m_deckBuf[d][2 * i + 1], -1.f, 1.f);
            }
        }
        return;
    }
    for (int i = 0; i < n; ++i) {
        float* o = out + static_cast<size_t>(i) * outCh;
        const float l = m_master[2 * i], r = m_master[2 * i + 1];
        const float hl = (m_cue[2 * i] * (1.f - cm) + l * cm) * hv;
        const float hr = (m_cue[2 * i + 1] * (1.f - cm) + r * cm) * hv;
        if (outCh == 1) {
            o[0] = 0.5f * (l + r);
        } else if (split) {
            o[0] = std::clamp(0.5f * (hl + hr), -1.f, 1.f);
            o[1] = 0.5f * (l + r);
            for (int c = 2; c < outCh; ++c) o[c] = 0.f;
        } else {
            o[0] = l; o[1] = r;
            if (outCh >= 4) {
                o[2] = std::clamp(hl, -1.f, 1.f);
                o[3] = std::clamp(hr, -1.f, 1.f);
                for (int c = 4; c < outCh; ++c) o[c] = 0.f;
            } else {
                for (int c = 2; c < outCh; ++c) o[c] = 0.f;
            }
        }
    }
}

} // namespace jx

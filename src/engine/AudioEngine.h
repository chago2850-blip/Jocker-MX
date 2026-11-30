// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Biquad.h"
#include "Deck.h"
#include "Effects.h"
#include "MicChannel.h"
#include "Recorder.h"
#include "Sampler.h"

#include <QString>
#include <QStringList>
#include <atomic>
#include <memory>
#include <vector>

struct ma_device;
struct ma_context;

namespace jx {

class ClapPlugin;

// Parámetros de un canal del mezclador (escritos por la UI, leídos por el hilo de audio).
struct ChannelParams {
    std::atomic<float> gainDb{0.f};     // -12..+12
    std::atomic<float> eqLowDb{0.f};    // -40 (kill)..+6
    std::atomic<float> eqMidDb{0.f};
    std::atomic<float> eqHighDb{0.f};
    std::atomic<float> filter{0.f};     // -1 = LPF, 0 = neutro, +1 = HPF
    std::atomic<float> fader{1.f};      // 0..1
    std::atomic<bool>  pfl{false};      // escucha previa en audífonos
    std::atomic<float> peak{0.f};       // VU (post-fader)
    std::atomic<int>   xfSide{-1};      // crossfader: -1 automático (A/C izquierda, B/D derecha), 0 izquierda, 1 fuera (thru), 2 derecha
};

// Motor de audio: dispositivo, decks y mezclador maestro.
// Receptor del master final (transmisión en vivo, etc.). push() se llama desde el hilo de audio:
// debe ser sin bloqueos.
class AudioTap {
public:
    virtual ~AudioTap() = default;
    virtual void push(const float* stereo, int frames) = 0;
};

class AudioEngine {
public:
    explicit AudioEngine(int numDecks = 2);
    ~AudioEngine();

    bool start(const QString& device = {}, int periodFrames = 256);   // vacío = el del sistema (o el nulo si no hay audio)
    bool restart(const QString& device, int periodFrames);            // cambia de tarjeta sin cerrar la app
    static QStringList playbackDevices();                             // nombres de las salidas de audio
    void stop();
    void prepareOffline(double sampleRate, int outChannels = 2);   // pruebas / render sin dispositivo

    int numDecks() const { return static_cast<int>(m_decks.size()); }
    Deck& deck(int i) { return *m_decks[i]; }
    ChannelParams& channel(int i) { return *m_channels[i]; }
    EffectUnit& effects(int i) { return *m_fx[i]; }
    Sampler& sampler() { return m_sampler; }
    Recorder& recorder() { return m_recorder; }
    MicChannel& mic() { return m_mic; }
    static constexpr int kTapSlots = 4;   // 0 = transmisión a servidor, 1 = radio local, 2 = visuales, 3 = video en vivo
    void setTap(int slot, AudioTap* t) { m_taps[slot].store(t, std::memory_order_release); }   // nullptr = quitar

    double sampleRate() const { return m_sr; }
    int outputChannels() const { return m_outCh; }
    int blockSize() const { return m_block; }
    QString deviceName() const { return m_deviceName; }
    QString backendName() const { return m_backend; }
    bool isNullDevice() const { return m_null; }

    std::atomic<float> crossfader{0.f};      // -1 (A) .. +1 (B)
    std::atomic<int>   xfCurve{0};           // 0 suave (meseta al centro), 1 mezcla larga (potencia constante), 2 corte (scratch)
    std::atomic<bool>  externalMixer{false}; // modo mezcladora externa: cada deck (con gain, EQ y FX) a su salida 1-2, 3-4…
    static void crossfaderGains(float xf, int curve, float* left, float* right);
    std::atomic<float> masterVolume{0.85f};
    std::atomic<float> cueMix{0.5f};         // 0 = sólo cue, 1 = sólo master (audífonos)
    std::atomic<float> headphoneVolume{0.8f};
    std::atomic<bool>  splitCue{false};      // 2 canales: izquierda = cue, derecha = master (mono)
    std::atomic<float> masterPeakL{0.f}, masterPeakR{0.f};
    std::atomic<float> limiterGainReduction{0.f};

    // Sandbox: el público sigue oyendo la mezcla tal como estaba al entrar (decks «fantasma» con gain, EQ, filtro,
    // volumen y crossfader congelados; sin efectos) mientras ensayas en audífonos con los decks reales.
    // Al salir, cada deck real retoma la reproducción del fantasma. Quien llama mantiene vivas las pistas.
    void enterSandbox(const std::vector<const Track*>& tracks);   // una por deck (la que suena ahora)
    void exitSandbox();
    std::atomic<bool> sandbox{false};          // (salida) activo en el hilo de audio
    const Deck& ghost(int i) const { return *m_ghosts[i]; }

    // Efecto CLAP de un deck (lo dueño es el DeckController). setPlugin devuelve cuando el hilo de audio ya no usa el anterior.
    void setPlugin(int deck, class ClapPlugin* p);
    static constexpr int kMaxBlockFrames = 4096;

    // Hilo de audio
    void render(float* out, int frames);

private:
    struct ChannelDsp {
        Biquad low, mid, high, filt;
        float lastLow = 999, lastMid = 999, lastHigh = 999, lastFilt = 999;
        float curGain = 1.f, curFader = 1.f;
    };
    void updateDsp(ChannelDsp& d, ChannelParams& p);
    void applySandboxRequest();
    void mixChannel(Deck& deck, ChannelParams& p, ChannelDsp& dsp, EffectUnit* fx, int d, float* buf, int n, float xA, float xB,
                    float* bus, float* cue, bool publishPeak);

    std::vector<std::unique_ptr<Deck>> m_decks;
    std::unique_ptr<std::atomic<ClapPlugin*>[]> m_plug;
    std::atomic<int> m_rendering{0};
    std::vector<std::unique_ptr<ChannelParams>> m_channels;
    std::vector<std::unique_ptr<EffectUnit>> m_fx;
    std::vector<ChannelDsp> m_dsp;
    std::vector<std::vector<float>> m_deckBuf;
    std::vector<std::unique_ptr<Deck>> m_ghosts;            // Sandbox
    std::vector<std::unique_ptr<ChannelParams>> m_ghostParams;
    std::vector<ChannelDsp> m_ghostDsp;
    std::vector<float> m_sbxBuf;
    std::atomic<int> m_sbxRequest{0};                       // 1 entrar, 2 salir
    bool m_sbx = false;
    float m_ghostXf = 0.f;
    int m_ghostXfCurve = 0;
    std::vector<float> m_master, m_cue;
    Sampler m_sampler;
    Recorder m_recorder;
    MicChannel m_mic;
    std::vector<float> m_micBuf, m_duckBuf, m_stream;
    float m_limEnv2 = 1.f;
    std::atomic<AudioTap*> m_taps[kTapSlots] = {};

    ma_context* m_ctx = nullptr;
    ma_device* m_dev = nullptr;
    double m_sr = 48000.0;
    int m_outCh = 2;
    int m_block = 512;
    bool m_null = false;
    QString m_deviceName, m_backend;
    float m_limEnv = 1.f;
};

} // namespace jx

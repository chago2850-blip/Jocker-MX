// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DvsInput.h"

#include <QCoreApplication>

#include "miniaudio.h"

namespace jx {

struct DvsInput::Impl {
    ma_context ctx;
    ma_device dev;
    bool ctxOk = false, devOk = false;
    DvsInput* self = nullptr;
};

static void dvsCallback(ma_device* dev, void*, const void* input, ma_uint32 frames) {
    auto* d = static_cast<DvsInput::Impl*>(dev->pUserData);
    if (d->self && input) d->self->feed(static_cast<const float*>(input), int(frames), int(dev->capture.channels));
}

DvsInput::DvsInput() : d(std::make_unique<Impl>()) { d->self = this; }
DvsInput::~DvsInput() { stop(); }

bool DvsInput::running() const { return d->devOk && ma_device_is_started(&d->dev); }

void DvsInput::configure(double sampleRate, double carrierHz, bool swapA, bool swapB) {
    for (int i = 0; i < 2; ++i) {
        m_dec[i].setup(sampleRate, carrierHz);
        m_dec[i].setSwap(i == 0 ? swapA : swapB);
        m_dec[i].setLookup(m_lut);
        m_state[i].positionValid.store(false);
        m_state[i].speed.store(0.0);
        m_state[i].level.store(0.0);
        m_state[i].signal.store(false);
    }
}

void DvsInput::feed(const float* in, int frames, int ch) {
    for (int i = 0; i < 2; ++i) {
        if (ch < (i + 1) * 2) break;   // con 2 canales sólo hay deck A
        m_dec[i].process(in, frames, ch, i * 2);
        m_state[i].speed.store(m_dec[i].speed(), std::memory_order_relaxed);
        m_state[i].level.store(m_dec[i].level(), std::memory_order_relaxed);
        m_state[i].signal.store(m_dec[i].signal(), std::memory_order_relaxed);
        m_state[i].position.store(m_dec[i].position(), std::memory_order_relaxed);
        m_state[i].positionValid.store(m_dec[i].positionValid(), std::memory_order_relaxed);
    }
}

bool DvsInput::start(int index, double sampleRate, double carrierHz, bool swapA, bool swapB, QString* error) {
    stop();
    configure(sampleRate, carrierHz, swapA, swapB);
    if (ma_context_init(nullptr, 0, nullptr, &d->ctx) != MA_SUCCESS) {
        if (error) *error = QCoreApplication::translate("jx", "No se pudo abrir el sistema de audio");
        return false;
    }
    d->ctxOk = true;
    ma_device_info* infos = nullptr;
    ma_uint32 count = 0;
    ma_device_id* id = nullptr;
    if (ma_context_get_devices(&d->ctx, nullptr, nullptr, &infos, &count) == MA_SUCCESS && index >= 0 && ma_uint32(index) < count)
        id = &infos[index].id;
    if (count == 0) {
        if (error) *error = QCoreApplication::translate("jx", "No se encontró ninguna entrada de audio");
        stop();
        return false;
    }
    // Primero 4 canales (dos tocadiscos); si la tarjeta no puede, 2 (uno)
    for (int ch : {4, 2}) {
        ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
        cfg.capture.pDeviceID = id;
        cfg.capture.format = ma_format_f32;
        cfg.capture.channels = ma_uint32(ch);
        cfg.capture.channelMixMode = ma_channel_mix_mode_simple;   // sin mezclar canales: 3-4 vacíos si no existen
        cfg.sampleRate = ma_uint32(sampleRate);
        cfg.periodSizeInFrames = 128;
        cfg.performanceProfile = ma_performance_profile_low_latency;
        cfg.dataCallback = dvsCallback;
        cfg.pUserData = d.get();
        if (ma_device_init(&d->ctx, &cfg, &d->dev) == MA_SUCCESS) {
            d->devOk = true;
            // Si la tarjeta tiene sólo 2 canales de verdad, miniaudio rellena con ceros: lo dirá el nivel del deck B
            m_channels = int(d->dev.capture.internalChannels) >= 4 ? 4 : 2;
            if (ch == 4 && m_channels == 2) { ma_device_uninit(&d->dev); d->devOk = false; continue; }
            break;
        }
    }
    if (!d->devOk) {
        if (error) *error = QCoreApplication::translate("jx", "No se pudo abrir la entrada (¿permiso o en uso por otra app?)");
        stop();
        return false;
    }
    m_name = QString::fromUtf8(d->dev.capture.name);
    if (ma_device_start(&d->dev) != MA_SUCCESS) {
        if (error) *error = QCoreApplication::translate("jx", "No se pudo iniciar la entrada de audio");
        stop();
        return false;
    }
    return true;
}

void DvsInput::stop() {
    if (d->devOk) { ma_device_uninit(&d->dev); d->devOk = false; }
    if (d->ctxOk) { ma_context_uninit(&d->ctx); d->ctxOk = false; }
    m_channels = 0;
}

} // namespace jx

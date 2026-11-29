// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MicInput.h"

#include <QCoreApplication>

#include "MicChannel.h"
#include "miniaudio.h"

namespace jx {

struct MicInput::Impl {
    ma_context ctx;
    ma_device dev;
    bool ctxOk = false, devOk = false;
    MicChannel* sink = nullptr;
};

static void captureCallback(ma_device* dev, void*, const void* input, ma_uint32 frames) {
    auto* d = static_cast<MicInput::Impl*>(dev->pUserData);
    if (d->sink && input) d->sink->pushInput(static_cast<const float*>(input), int(frames));
}

MicInput::MicInput() : d(std::make_unique<Impl>()) {}
MicInput::~MicInput() { stop(); }

QStringList MicInput::devices(QString* defaultName) {
    QStringList out;
    ma_context ctx;
    if (ma_context_init(nullptr, 0, nullptr, &ctx) != MA_SUCCESS) return out;
    ma_device_info* infos = nullptr;
    ma_uint32 count = 0;
    if (ma_context_get_devices(&ctx, nullptr, nullptr, &infos, &count) == MA_SUCCESS) {
        for (ma_uint32 i = 0; i < count; ++i) {
            out << QString::fromUtf8(infos[i].name);
            if (infos[i].isDefault && defaultName) *defaultName = out.last();
        }
    }
    ma_context_uninit(&ctx);
    return out;
}

bool MicInput::running() const { return d->devOk && ma_device_is_started(&d->dev); }

bool MicInput::start(int index, double sampleRate, MicChannel* sink, QString* error) {
    stop();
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
        if (error) *error = QCoreApplication::translate("jx", "No se encontró ningún micrófono");
        stop();
        return false;
    }
    ma_device_config cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.pDeviceID = id;
    cfg.capture.format = ma_format_f32;
    cfg.capture.channels = 1;               // miniaudio mezcla a mono
    cfg.sampleRate = ma_uint32(sampleRate); // y convierte a la frecuencia del motor
    cfg.periodSizeInFrames = 256;
    cfg.performanceProfile = ma_performance_profile_low_latency;
    cfg.dataCallback = captureCallback;
    cfg.pUserData = d.get();
    d->sink = sink;
    if (ma_device_init(&d->ctx, &cfg, &d->dev) != MA_SUCCESS) {
        if (error) *error = QCoreApplication::translate("jx", "No se pudo abrir el micrófono (¿permiso o en uso por otra app?)");
        stop();
        return false;
    }
    d->devOk = true;
    m_name = QString::fromUtf8(d->dev.capture.name);
    sink->resetInput();
    if (ma_device_start(&d->dev) != MA_SUCCESS) {
        if (error) *error = QCoreApplication::translate("jx", "No se pudo iniciar el micrófono");
        stop();
        return false;
    }
    return true;
}

void MicInput::stop() {
    if (d->devOk) { ma_device_uninit(&d->dev); d->devOk = false; }
    if (d->ctxOk) { ma_context_uninit(&d->ctx); d->ctxOk = false; }
    d->sink = nullptr;
}

} // namespace jx

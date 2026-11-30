// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "StemModel.h"

#include <QString>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace jx {

// Stems de una pista a la frecuencia del motor. Se guardan voz, batería, bajo y bombo (int16 estéreo);
// "melodía/otros" = mezcla − (voz + batería + bajo), porque las máscaras suman 1. El bombo sale de la
// batería por DSP (graves de fase cero) y el resto de la batería (caja, hi-hat, platillos) = batería − bombo.
// Índices de las ganancias del deck: voz, batería sin bombo, bajo, melodía, bombo.
struct StemData {
    enum { Vocals = 0, Drums = 1, Bass = 2, Other = 3, Kick = 4, Count = 5 };
    int64_t frames = 0;
    std::vector<int16_t> stem[4];      // voz, batería completa, bajo, bombo (vacío = sin separar)
    static constexpr float kScale = 1.f / 32767.f;
};

// Separa `pcm` (estéreo intercalado a `sampleRate`) con el modelo. Bloquea el hilo que la llama.
// progress recibe 0..1. Devuelve nullptr si se cancela o falla.
// Separa el bombo de la batería (stem[1] → stem[3]): pasa bajos de fase cero, así batería − bombo es exacto.
void splitKick(StemData& sd, double sampleRate, double cutoffHz = 150.0);

std::unique_ptr<StemData> separateStems(const StemModel& model, const float* pcm, int64_t frames, double sampleRate,
                                        int threads, const std::function<void(double)>& progress,
                                        const std::atomic<bool>* cancel, QString* error);

} // namespace jx

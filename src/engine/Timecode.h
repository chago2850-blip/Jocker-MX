// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace jx {

// DVS en modo relativo: lee la señal de un vinilo o CD de control (timecode) y da la velocidad y el sentido del plato.
// Los vinilos de control llevan una portadora estéreo en cuadratura (izquierda y derecha desfasadas 90°):
// Serato a 1 kHz y Traktor a 2 kHz. La fase de esa portadora avanza más rápido o más lento según gira el disco
// y retrocede al girarlo hacia atrás; de ahí sale la velocidad (1 = 33⅓ rpm normal) sin depender de la marca.
// Seguro para el hilo de audio: sin memoria dinámica ni bloqueos.
class TimecodeDecoder {
public:
    void setup(double sampleRate, double carrierHz);
    void setSwap(bool s) { m_swap = s; }          // si el disco va al revés (cables izquierda/derecha cruzados)
    void reset();

    // Procesa un bloque intercalado; ch = canales por cuadro, offset = primer canal del par (0 para 1-2, 2 para 3-4)
    void process(const float* interleaved, int frames, int ch, int offset);

    double speed() const { return m_speed; }      // con signo; 0 si no hay señal
    double level() const { return m_level; }      // nivel de la portadora 0..1
    bool signal() const { return m_signal; }      // hay aguja sobre el disco
    double carrier() const { return m_carrier; }

private:
    double m_sr = 48000, m_carrier = 1000, m_omega = 0;
    bool m_swap = false;
    double m_dcL = 0, m_dcR = 0, m_prevPhase = 0;
    bool m_havePhase = false;
    double m_env = 0, m_level = 0;
    double m_speed = 0, m_fast = 0;
    bool m_signal = false;
    int m_quiet = 0;
};

} // namespace jx

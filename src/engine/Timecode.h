// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace jx {

// Modo absoluto: además de la portadora, cada ciclo lleva un bit (la amplitud del canal principal es alta o baja).
// Los bits forman una secuencia pseudoaleatoria (LFSR) que no se repite en todo el disco: con los últimos
// N bits se sabe en qué ciclo está la aguja, y por lo tanto el segundo exacto de la pista.
struct TimecodeFormat {
    const char* id;
    int bits;            // largo del registro
    uint32_t seed, taps;
    int length;          // ciclos útiles del lado del disco
    double resolution;   // ciclos por segundo a 33⅓ (= la portadora)
    static const TimecodeFormat* find(int carrier);   // 0 Serato CV02 lado A, 1 Traktor MK2 lado A
    uint32_t next(uint32_t code) const;               // el código siguiente de la secuencia
};

// Tabla código → ciclo, armada fuera del hilo de audio (inmutable)
class TimecodeLookup {
public:
    explicit TimecodeLookup(const TimecodeFormat& f);
    const TimecodeFormat& format() const { return m_f; }
    int find(uint32_t code) const;   // −1 si no está
private:
    TimecodeFormat m_f;
    std::vector<std::pair<uint32_t, int32_t>> m_table;
};

// DVS en modo relativo: lee la señal de un vinilo o CD de control (timecode) y da la velocidad y el sentido del plato.
// Los vinilos de control llevan una portadora estéreo en cuadratura (izquierda y derecha desfasadas 90°):
// Serato a 1 kHz y Traktor a 2 kHz. La fase de esa portadora avanza más rápido o más lento según gira el disco
// y retrocede al girarlo hacia atrás; de ahí sale la velocidad (1 = 33⅓ rpm normal) sin depender de la marca.
// Seguro para el hilo de audio: sin memoria dinámica ni bloqueos.
class TimecodeDecoder {
public:
    void setup(double sampleRate, double carrierHz);
    void setSwap(bool s) { m_swap = s; }          // si el disco va al revés (cables izquierda/derecha cruzados)
    void setLookup(std::shared_ptr<const TimecodeLookup> l) { m_lut = std::move(l); m_valid = 0; }   // modo absoluto (o nullptr)
    void reset();

    // Procesa un bloque intercalado; ch = canales por cuadro, offset = primer canal del par (0 para 1-2, 2 para 3-4)
    void process(const float* interleaved, int frames, int ch, int offset);

    double speed() const { return m_speed; }      // con signo; 0 si no hay señal
    double level() const { return m_level; }      // nivel de la portadora 0..1
    bool signal() const { return m_signal; }      // hay aguja sobre el disco
    double carrier() const { return m_carrier; }
    bool positionValid() const { return m_lut && m_valid >= kValidBits; }
    double position() const { return m_lut ? m_index / m_lut->format().resolution : 0.0; }   // segundos desde el inicio del disco
    static constexpr int kValidBits = 24;         // bits seguidos que coinciden antes de confiar en la posición

private:
    double m_sr = 48000, m_carrier = 1000, m_omega = 0;
    bool m_swap = false;
    double m_dcL = 0, m_dcR = 0, m_prevPhase = 0;
    bool m_havePhase = false;
    double m_env = 0, m_level = 0;
    double m_speed = 0, m_fast = 0;
    bool m_signal = false;
    int m_quiet = 0;
    // Modo absoluto
    std::shared_ptr<const TimecodeLookup> m_lut;
    double m_prevR = 0, m_ref = 0;
    uint32_t m_bits = 0, m_code = 0;
    int m_index = 0, m_valid = 0, m_read = 0;
};

} // namespace jx

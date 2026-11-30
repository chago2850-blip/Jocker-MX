// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <cstdint>
#include <vector>

namespace jx {

// Multiplexor MPEG-TS mínimo (H.264 + AAC en ADTS), como lo esperan SRT, OBS, vMix y los decodificadores de hardware.
// Tiempos en milisegundos desde el inicio; la salida son paquetes de 188 bytes.
class TsMuxer {
public:
    static constexpr int kPacket = 188;
    static constexpr uint16_t kPmtPid = 0x1000, kVideoPid = 0x100, kAudioPid = 0x101;

    void setAudioConfig(int sampleRate, int channels) { m_rate = sampleRate; m_channels = channels; }

    // NALUs sin prefijo; en un cuadro clave se repiten PAT/PMT y SPS/PPS
    QByteArray video(int64_t ms, const std::vector<QByteArray>& nalus, bool key, const QByteArray& sps, const QByteArray& pps);
    QByteArray audio(int64_t ms, const QByteArray& rawAac);   // un cuadro AAC-LC (1024 muestras)

    static uint32_t crc32(const uint8_t* d, size_t n);         // CRC-32/MPEG-2
    static QByteArray adtsHeader(int sampleRate, int channels, int payloadBytes);

private:
    QByteArray psi();
    void pes(QByteArray& out, uint16_t pid, uint8_t streamId, int64_t pts90, const QByteArray& payload, bool pcr, bool rai);

    int m_rate = 48000, m_channels = 2;
    uint8_t m_cc[0x2000] = {};
    bool m_sentPsi = false;
    int64_t m_lastPsiMs = -1000000;
};

} // namespace jx

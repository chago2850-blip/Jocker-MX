// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MpegTs.h"

#include <algorithm>
#include <cstring>

namespace jx {

namespace {
constexpr int64_t kDelay90 = 90 * 700;   // PTS = PCR + 700 ms: margen para el búfer del receptor
const int kAacRates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350};
}

uint32_t TsMuxer::crc32(const uint8_t* d, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        crc ^= uint32_t(d[i]) << 24;
        for (int b = 0; b < 8; ++b) crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : crc << 1;
    }
    return crc;
}

QByteArray TsMuxer::adtsHeader(int sampleRate, int channels, int payloadBytes) {
    int idx = 3;
    for (int i = 0; i < 13; ++i) if (kAacRates[i] == sampleRate) { idx = i; break; }
    const int len = payloadBytes + 7;
    QByteArray h(7, '\0');
    auto* p = reinterpret_cast<uint8_t*>(h.data());
    p[0] = 0xFF;
    p[1] = 0xF1;                                            // MPEG-4, capa 0, sin CRC
    p[2] = uint8_t((1 << 6) | (idx << 2) | ((channels >> 2) & 1));   // perfil AAC-LC (2 - 1)
    p[3] = uint8_t(((channels & 3) << 6) | ((len >> 11) & 3));
    p[4] = uint8_t((len >> 3) & 0xFF);
    p[5] = uint8_t(((len & 7) << 5) | 0x1F);
    p[6] = 0xFC;
    return h;
}

QByteArray TsMuxer::psi() {
    QByteArray out;
    auto section = [&](uint16_t pid, const std::vector<uint8_t>& body) {
        uint8_t pkt[kPacket];
        std::memset(pkt, 0xFF, sizeof(pkt));
        pkt[0] = 0x47;
        pkt[1] = uint8_t(0x40 | (pid >> 8));
        pkt[2] = uint8_t(pid & 0xFF);
        pkt[3] = uint8_t(0x10 | (m_cc[pid]++ & 0x0F));
        pkt[4] = 0;                                         // pointer_field
        std::memcpy(pkt + 5, body.data(), body.size());
        const uint32_t c = crc32(body.data(), body.size());
        uint8_t* e = pkt + 5 + body.size();
        e[0] = uint8_t(c >> 24); e[1] = uint8_t(c >> 16); e[2] = uint8_t(c >> 8); e[3] = uint8_t(c);
        out.append(reinterpret_cast<const char*>(pkt), kPacket);
    };
    // PAT: programa 1 → PMT
    std::vector<uint8_t> pat = {0x00, 0xB0, 13, 0x00, 0x01, 0xC1, 0x00, 0x00,
                                0x00, 0x01, uint8_t(0xE0 | (kPmtPid >> 8)), uint8_t(kPmtPid & 0xFF)};
    section(0, pat);
    // PMT: PCR en el video; H.264 (0x1B) y AAC ADTS (0x0F)
    std::vector<uint8_t> pmt = {0x02, 0xB0, 0, 0x00, 0x01, 0xC1, 0x00, 0x00,
                                uint8_t(0xE0 | (kVideoPid >> 8)), uint8_t(kVideoPid & 0xFF), 0xF0, 0x00,
                                0x1B, uint8_t(0xE0 | (kVideoPid >> 8)), uint8_t(kVideoPid & 0xFF), 0xF0, 0x00,
                                0x0F, uint8_t(0xE0 | (kAudioPid >> 8)), uint8_t(kAudioPid & 0xFF), 0xF0, 0x00};
    pmt[2] = uint8_t(pmt.size() - 3 + 4);
    section(kPmtPid, pmt);
    return out;
}

void TsMuxer::pes(QByteArray& out, uint16_t pid, uint8_t streamId, int64_t pts90, const QByteArray& payload, bool pcr, bool rai) {
    // Cabecera PES con PTS
    QByteArray h;
    const int64_t pts = pts90 & 0x1FFFFFFFFLL;
    const int pesLen = streamId == 0xE0 ? 0 : int(payload.size() + 8);   // video: longitud libre
    h.append(char(0)); h.append(char(0)); h.append(char(1)); h.append(char(streamId));
    h.append(char((pesLen >> 8) & 0xFF)); h.append(char(pesLen & 0xFF));
    h.append(char(0x80)); h.append(char(0x80)); h.append(char(5));
    h.append(char(0x21 | ((pts >> 29) & 0x0E)));
    h.append(char((pts >> 22) & 0xFF));
    h.append(char(0x01 | ((pts >> 14) & 0xFE)));
    h.append(char((pts >> 7) & 0xFF));
    h.append(char(0x01 | ((pts << 1) & 0xFE)));
    const QByteArray data = h + payload;

    int pos = 0;
    bool first = true;
    while (pos < data.size()) {
        uint8_t pkt[kPacket];
        pkt[0] = 0x47;
        pkt[1] = uint8_t((first ? 0x40 : 0) | (pid >> 8));
        pkt[2] = uint8_t(pid & 0xFF);
        // Campo de adaptación: PCR / acceso aleatorio en el primero; relleno en el último
        uint8_t af[184];
        int afLen = 0;   // bytes después del campo de longitud
        bool hasAf = false;
        if (first && (pcr || rai)) {
            hasAf = true;
            af[0] = uint8_t((rai ? 0x40 : 0) | (pcr ? 0x10 : 0));
            afLen = 1;
            if (pcr) {
                const int64_t base = std::max<int64_t>(0, pts90 - kDelay90) & 0x1FFFFFFFFLL;
                af[1] = uint8_t(base >> 25); af[2] = uint8_t(base >> 17); af[3] = uint8_t(base >> 9); af[4] = uint8_t(base >> 1);
                af[5] = uint8_t(((base & 1) << 7) | 0x7E); af[6] = 0;
                afLen = 7;
            }
        }
        int room = 184 - (hasAf ? 1 + afLen : 0);
        const int remain = int(data.size()) - pos;
        if (remain < room) {
            // Rellenar con el campo de adaptación
            const int stuff = room - remain;
            if (!hasAf) {
                hasAf = true;
                if (stuff == 1) { afLen = -1; }            // sólo el byte de longitud (= 0)
                else { af[0] = 0; afLen = 1; std::memset(af + 1, 0xFF, size_t(stuff - 2)); afLen += stuff - 2; }
            } else {
                std::memset(af + afLen, 0xFF, size_t(stuff));
                afLen += stuff;
            }
            room = remain;
        }
        pkt[3] = uint8_t((hasAf ? 0x30 : 0x10) | (m_cc[pid]++ & 0x0F));
        int o = 4;
        if (hasAf) {
            if (afLen < 0) { pkt[o++] = 0; }
            else { pkt[o++] = uint8_t(afLen); std::memcpy(pkt + o, af, size_t(afLen)); o += afLen; }
        }
        std::memcpy(pkt + o, data.constData() + pos, size_t(room));
        pos += room;
        out.append(reinterpret_cast<const char*>(pkt), kPacket);
        first = false;
    }
}

QByteArray TsMuxer::video(int64_t ms, const std::vector<QByteArray>& nalus, bool key, const QByteArray& sps, const QByteArray& pps) {
    QByteArray out;
    if (key || !m_sentPsi || ms - m_lastPsiMs >= 500) { out += psi(); m_sentPsi = true; m_lastPsiMs = ms; }
    static const char sc[4] = {0, 0, 0, 1};
    QByteArray es;
    es.append(sc, 4); es.append(char(0x09)); es.append(char(0xF0));   // delimitador de unidad de acceso
    if (key && !sps.isEmpty() && !pps.isEmpty()) { es.append(sc, 4); es += sps; es.append(sc, 4); es += pps; }
    for (const QByteArray& n : nalus) {
        const uint8_t t = n.isEmpty() ? 0 : uint8_t(n[0]) & 0x1F;
        if (t == 7 || t == 8 || t == 9) continue;              // ya puestos arriba
        es.append(sc, 4);
        es += n;
    }
    pes(out, kVideoPid, 0xE0, ms * 90 + kDelay90, es, true, key);
    return out;
}

QByteArray TsMuxer::audio(int64_t ms, const QByteArray& rawAac) {
    QByteArray out;
    if (!m_sentPsi) { out += psi(); m_sentPsi = true; m_lastPsiMs = ms; }
    pes(out, kAudioPid, 0xC0, ms * 90 + kDelay90, adtsHeader(m_rate, m_channels, int(rawAac.size())) + rawAac, false, false);
    return out;
}

} // namespace jx

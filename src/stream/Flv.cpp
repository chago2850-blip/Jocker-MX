// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Flv.h"

namespace jx::flv {

static void be16(QByteArray& o, uint32_t v) { o.append(char((v >> 8) & 0xff)); o.append(char(v & 0xff)); }
static void be24(QByteArray& o, uint32_t v) { o.append(char((v >> 16) & 0xff)); be16(o, v); }
static void be32(QByteArray& o, uint32_t v) { o.append(char((v >> 24) & 0xff)); be24(o, v); }

QByteArray avcSequenceHeader(const QByteArray& sps, const QByteArray& pps) {
    QByteArray o;
    o.append(char(0x17)); o.append(char(0)); be24(o, 0);
    o.append(char(1));                                     // configurationVersion
    o.append(sps.size() > 1 ? sps[1] : char(66));          // perfil
    o.append(sps.size() > 2 ? sps[2] : char(0));           // compatibilidad
    o.append(sps.size() > 3 ? sps[3] : char(31));          // nivel
    o.append(char(0xff));                                  // longitud de NAL = 4
    o.append(char(0xe1)); be16(o, uint32_t(sps.size())); o.append(sps);
    o.append(char(1)); be16(o, uint32_t(pps.size())); o.append(pps);
    return o;
}

QByteArray avcFrame(const std::vector<QByteArray>& nalus, bool key) {
    QByteArray o;
    o.append(char(key ? 0x17 : 0x27)); o.append(char(1)); be24(o, 0);   // composition time 0 (sin cuadros B)
    for (const QByteArray& n : nalus) { be32(o, uint32_t(n.size())); o.append(n); }
    return o;
}

QByteArray aacSequenceHeader(const QByteArray& asc) { QByteArray o; o.append(char(0xaf)); o.append(char(0)); o.append(asc); return o; }
QByteArray aacFrame(const QByteArray& raw) { QByteArray o; o.append(char(0xaf)); o.append(char(1)); o.append(raw); return o; }

QByteArray metadata(const amf0::Object& props) {
    QByteArray o;
    amf0::writeString(o, QStringLiteral("onMetaData"));
    amf0::writeEcmaArray(o, props);
    return o;
}

namespace {
struct Bits {
    const QByteArray d;   // sin bytes de prevención de emulación
    size_t pos = 0;
    bool ok = true;
    int bit() { if (pos >= size_t(d.size()) * 8) { ok = false; return 0; } const int b = (uint8_t(d[int(pos / 8)]) >> (7 - pos % 8)) & 1; ++pos; return b; }
    uint32_t bits(int n) { uint32_t v = 0; while (n--) v = v << 1 | uint32_t(bit()); return v; }
    uint32_t ue() { int z = 0; while (ok && bit() == 0 && z < 32) ++z; return z ? (1u << z) - 1 + bits(z) : 0; }
    int32_t se() { const uint32_t k = ue(); return (k & 1) ? int32_t((k + 1) / 2) : -int32_t(k / 2); }
};
QByteArray unescape(const QByteArray& n) {
    QByteArray o;
    int zeros = 0;
    for (char c : n) {
        if (zeros >= 2 && uint8_t(c) == 3) { zeros = 0; continue; }
        o.append(c);
        zeros = c == 0 ? zeros + 1 : 0;
    }
    return o;
}
} // namespace

bool spsDimensions(const QByteArray& sps, int* width, int* height, int* profile) {
    if (sps.size() < 4 || (uint8_t(sps[0]) & 0x1f) != 7) return false;
    Bits b{unescape(sps.mid(1))};
    const uint32_t prof = b.bits(8);
    b.bits(16);                     // restricciones + nivel
    b.ue();                         // seq_parameter_set_id
    int chroma = 1;
    if (prof == 100 || prof == 110 || prof == 122 || prof == 244 || prof == 44 || prof == 83 || prof == 86 || prof == 118 || prof == 128) {
        chroma = int(b.ue());
        if (chroma == 3) b.bit();
        b.ue(); b.ue(); b.bit();
        if (b.bit()) for (int i = 0; i < (chroma != 3 ? 8 : 12); ++i) if (b.bit()) {
            int last = 8, next = 8;
            for (int j = 0; j < (i < 6 ? 16 : 64); ++j) { if (next) next = (last + b.se() + 256) % 256; last = next ? next : last; }
        }
    }
    b.ue();                         // log2_max_frame_num
    const uint32_t poc = b.ue();
    if (poc == 0) b.ue();
    else if (poc == 1) { b.bit(); b.se(); b.se(); const uint32_t n = b.ue(); for (uint32_t i = 0; i < n; ++i) b.se(); }
    b.ue(); b.bit();                // max_num_ref_frames, gaps
    const uint32_t wmb = b.ue() + 1, hmu = b.ue() + 1;
    const int frameMbsOnly = b.bit();
    if (!frameMbsOnly) b.bit();
    b.bit();                        // direct_8x8_inference
    int cl = 0, cr = 0, ct = 0, cb = 0;
    if (b.bit()) { cl = int(b.ue()); cr = int(b.ue()); ct = int(b.ue()); cb = int(b.ue()); }
    if (!b.ok) return false;
    const int cropX = chroma == 0 ? 1 : 2, cropY = (chroma == 1 ? 2 : 1) * (2 - frameMbsOnly);
    if (width) *width = int(wmb * 16) - (cl + cr) * cropX;
    if (height) *height = int(hmu * 16 * (2 - frameMbsOnly)) - (ct + cb) * cropY;
    if (profile) *profile = int(prof);
    return true;
}

bool FileWriter::open(const QString& path, bool hasVideo, bool hasAudio) {
    close();
    m_file.setFileName(path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    QByteArray h("FLV", 3);
    h.append(char(1));
    h.append(char((hasAudio ? 4 : 0) | (hasVideo ? 1 : 0)));
    be32(h, 9);
    be32(h, 0);
    m_file.write(h);
    return true;
}

void FileWriter::write(int type, uint32_t ts, const QByteArray& payload) {
    if (!m_file.isOpen()) return;
    QByteArray t;
    t.append(char(type));
    be24(t, uint32_t(payload.size()));
    be24(t, ts & 0xffffff);
    t.append(char((ts >> 24) & 0xff));
    be24(t, 0);
    t.append(payload);
    be32(t, uint32_t(11 + payload.size()));
    m_file.write(t);
}

void FileWriter::close() { if (m_file.isOpen()) m_file.close(); }

} // namespace jx::flv

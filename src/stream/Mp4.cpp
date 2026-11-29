// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Mp4.h"

#include <algorithm>

namespace jx::mp4 {

namespace {
void u8(QByteArray& o, uint32_t v) { o.append(char(v & 0xff)); }
void u16(QByteArray& o, uint32_t v) { u8(o, v >> 8); u8(o, v); }
void u24(QByteArray& o, uint32_t v) { u8(o, v >> 16); u16(o, v); }
void u32(QByteArray& o, uint32_t v) { u16(o, v >> 16); u16(o, v); }
void u64(QByteArray& o, uint64_t v) { u32(o, uint32_t(v >> 32)); u32(o, uint32_t(v)); }

QByteArray box(const char* type, const QByteArray& body) {
    QByteArray o;
    u32(o, uint32_t(body.size() + 8));
    o.append(type, 4);
    return o + body;
}
QByteArray fullBox(const char* type, int version, uint32_t flags, const QByteArray& body) {
    QByteArray h;
    u8(h, uint32_t(version));
    u24(h, flags);
    return box(type, h + body);
}
QByteArray matrix() {
    QByteArray o;
    for (uint32_t v : {0x00010000u, 0u, 0u, 0u, 0x00010000u, 0u, 0u, 0u, 0x40000000u}) u32(o, v);
    return o;
}
QByteArray dinf() {
    QByteArray dref;
    u32(dref, 1);
    dref += fullBox("url ", 0, 1, {});
    return box("dinf", fullBox("dref", 0, 0, dref));
}
QByteArray emptyTables() {
    QByteArray z; u32(z, 0);
    QByteArray stsz; u32(stsz, 0); u32(stsz, 0);
    return fullBox("stts", 0, 0, z) + fullBox("stsc", 0, 0, z) + fullBox("stsz", 0, 0, stsz) + fullBox("stco", 0, 0, z);
}
QByteArray descriptor(int tag, const QByteArray& body) {
    QByteArray o;
    u8(o, uint32_t(tag));
    // longitud en 4 bytes (forma extendida: la aceptan todos los reproductores)
    const uint32_t n = uint32_t(body.size());
    u8(o, 0x80 | ((n >> 21) & 0x7f)); u8(o, 0x80 | ((n >> 14) & 0x7f)); u8(o, 0x80 | ((n >> 7) & 0x7f)); u8(o, n & 0x7f);
    return o + body;
}
}

QByteArray FragmentedWriter::avcC(const QByteArray& sps, const QByteArray& pps) {
    QByteArray o;
    u8(o, 1);
    o.append(sps.size() > 1 ? sps[1] : char(66));
    o.append(sps.size() > 2 ? sps[2] : char(0));
    o.append(sps.size() > 3 ? sps[3] : char(31));
    u8(o, 0xff);                     // longitud de NAL = 4
    u8(o, 0xe1); u16(o, uint32_t(sps.size())); o.append(sps);
    u8(o, 1); u16(o, uint32_t(pps.size())); o.append(pps);
    return o;
}

QByteArray FragmentedWriter::esds(const QByteArray& asc, int avgBitrate) {
    QByteArray dcd;
    u8(dcd, 0x40);                   // MPEG-4 Audio
    u8(dcd, 0x15);                   // audio, upstream 0, reservado 1
    u24(dcd, 0);
    u32(dcd, uint32_t(avgBitrate)); u32(dcd, uint32_t(avgBitrate));
    dcd += descriptor(0x05, asc);
    QByteArray es;
    u16(es, 0); u8(es, 0);
    es += descriptor(0x04, dcd);
    QByteArray sl; u8(sl, 2);
    es += descriptor(0x06, sl);
    return fullBox("esds", 0, 0, descriptor(0x03, es));
}

bool FragmentedWriter::open(const QString& path, int width, int height, int fps, int audioRate, const QByteArray& asc) {
    close();
    m_file.setFileName(path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    m_w = width; m_h = height; m_fps = std::max(1, fps); m_rate = audioRate; m_asc = asc;
    m_init = false; m_seq = 0;
    m_video.clear(); m_audio.clear();
    return true;
}

void FragmentedWriter::writeInit() {
    QByteArray ftyp;
    ftyp.append("isom", 4); u32(ftyp, 0x200);
    for (const char* b : {"isom", "iso5", "iso6", "avc1", "mp41"}) ftyp.append(b, 4);

    QByteArray mvhd;
    u32(mvhd, 0); u32(mvhd, 0); u32(mvhd, 1000); u32(mvhd, 0);
    u32(mvhd, 0x00010000); u16(mvhd, 0x0100); u16(mvhd, 0); u32(mvhd, 0); u32(mvhd, 0);
    mvhd += matrix();
    for (int i = 0; i < 6; ++i) u32(mvhd, 0);
    u32(mvhd, 3);                    // siguiente id de pista

    auto trak = [&](int id, bool video) {
        QByteArray tkhd;
        u32(tkhd, 0); u32(tkhd, 0); u32(tkhd, uint32_t(id)); u32(tkhd, 0); u32(tkhd, 0);
        u32(tkhd, 0); u32(tkhd, 0);
        u16(tkhd, 0); u16(tkhd, video ? 0 : 1);           // capa, grupo
        u16(tkhd, video ? 0 : 0x0100); u16(tkhd, 0);       // volumen
        tkhd += matrix();
        u32(tkhd, video ? uint32_t(m_w) << 16 : 0); u32(tkhd, video ? uint32_t(m_h) << 16 : 0);
        QByteArray mdhd;
        u32(mdhd, 0); u32(mdhd, 0); u32(mdhd, video ? 1000 : uint32_t(m_rate)); u32(mdhd, 0);
        u16(mdhd, 0x55c4); u16(mdhd, 0);                   // idioma «und»
        QByteArray hdlr;
        u32(hdlr, 0); hdlr.append(video ? "vide" : "soun", 4); u32(hdlr, 0); u32(hdlr, 0); u32(hdlr, 0);
        hdlr.append(video ? "Jocker-MX video" : "Jocker-MX audio"); u8(hdlr, 0);
        QByteArray entry;
        if (video) {
            for (int i = 0; i < 6; ++i) u8(entry, 0);
            u16(entry, 1);                                  // índice de referencia de datos
            for (int i = 0; i < 16; ++i) u8(entry, 0);
            u16(entry, uint32_t(m_w)); u16(entry, uint32_t(m_h));
            u32(entry, 0x00480000); u32(entry, 0x00480000); u32(entry, 0); u16(entry, 1);
            QByteArray name(32, '\0');
            name[0] = 9; name.replace(1, 9, "Jocker-MX");
            entry += name;
            u16(entry, 0x18); u16(entry, 0xffff);
            entry += box("avcC", avcC(m_sps, m_pps));
        } else {
            for (int i = 0; i < 6; ++i) u8(entry, 0);
            u16(entry, 1);
            u32(entry, 0); u32(entry, 0);
            u16(entry, 2); u16(entry, 16); u16(entry, 0); u16(entry, 0);
            u32(entry, uint32_t(m_rate) << 16);
            entry += esds(m_asc);
        }
        QByteArray stsd;
        u32(stsd, 1);
        stsd += box(video ? "avc1" : "mp4a", entry);
        QByteArray stbl = box("stbl", fullBox("stsd", 0, 0, stsd) + emptyTables());
        QByteArray vmhd; u16(vmhd, 0); u16(vmhd, 0); u16(vmhd, 0); u16(vmhd, 0);
        QByteArray smhd; u16(smhd, 0); u16(smhd, 0);
        const QByteArray header = video ? fullBox("vmhd", 0, 1, vmhd) : fullBox("smhd", 0, 0, smhd);
        const QByteArray minf = box("minf", header + dinf() + stbl);
        const QByteArray mdia = box("mdia", fullBox("mdhd", 0, 0, mdhd) + fullBox("hdlr", 0, 0, hdlr) + minf);
        return box("trak", fullBox("tkhd", 0, 3, tkhd) + mdia);
    };
    auto trex = [](int id) {
        QByteArray t; u32(t, uint32_t(id)); u32(t, 1); u32(t, 0); u32(t, 0); u32(t, 0);
        return fullBox("trex", 0, 0, t);
    };
    const QByteArray moov = box("moov", fullBox("mvhd", 0, 0, mvhd) + trak(1, true) + trak(2, false) + box("mvex", trex(1) + trex(2)));
    m_file.write(box("ftyp", ftyp) + moov);
    m_init = true;
}

void FragmentedWriter::addVideo(int64_t tsMs, const std::vector<QByteArray>& nalus, bool key, const QByteArray& sps, const QByteArray& pps) {
    if (!m_file.isOpen()) return;
    if (!m_init) {
        if (!key || sps.isEmpty() || pps.isEmpty()) return;   // esperar el primer cuadro clave
        m_sps = sps; m_pps = pps;
        writeInit();
        m_fragStartMs = tsMs;
        // el audio llegado antes del primer cuadro se descarta para que ambas pistas empiecen juntas
        const int64_t startSample = tsMs * m_rate / 1000;
        m_audio.erase(std::remove_if(m_audio.begin(), m_audio.end(), [&](const Sample& s) { return s.dts < startSample; }), m_audio.end());
    }
    if (!m_video.empty() && tsMs <= m_video.back().dts) return;   // tiempos siempre crecientes
    // Nuevo fragmento en cada cuadro clave tras ~2 s
    if (key && !m_video.empty() && tsMs - m_fragStartMs >= 1900) {
        flush(false);
        m_fragStartMs = tsMs;
    }
    Sample s;
    s.dts = tsMs;
    s.key = key;
    for (const QByteArray& n : nalus) { u32(s.data, uint32_t(n.size())); s.data += n; }
    m_video.push_back(std::move(s));
}

void FragmentedWriter::addAudio(int64_t samplePos, const QByteArray& raw, int samples) {
    if (!m_file.isOpen() || raw.isEmpty()) return;
    if (!m_init) {   // antes del primer cuadro: guardar sólo ~1 s
        if (m_audio.size() > size_t(m_rate / samples + 1)) m_audio.erase(m_audio.begin());
    }
    Sample s;
    s.dts = samplePos;
    s.data = raw;
    s.duration = uint32_t(samples);
    m_audio.push_back(std::move(s));
}

void FragmentedWriter::flush(bool final) {
    if (!m_init || (m_video.empty() && m_audio.empty())) return;
    // El último cuadro de video se queda para el siguiente fragmento (su duración depende del que sigue)
    std::vector<Sample> vids;
    if (final) { vids.swap(m_video); }
    else if (m_video.size() > 1) { vids.assign(m_video.begin(), m_video.end() - 1); m_video.erase(m_video.begin(), m_video.end() - 1); }
    for (size_t i = 0; i < vids.size(); ++i) {
        const int64_t next = i + 1 < vids.size() ? vids[i + 1].dts : (!m_video.empty() ? m_video.front().dts : vids[i].dts + 1000 / m_fps);
        vids[i].duration = uint32_t(std::max<int64_t>(1, next - vids[i].dts));
    }
    // Audio hasta el final del video de este fragmento (o todo si es el último)
    std::vector<Sample> auds;
    const int64_t until = final || vids.empty() ? INT64_MAX : (vids.back().dts + vids.back().duration) * m_rate / 1000;
    size_t take = 0;
    while (take < m_audio.size() && m_audio[take].dts < until) ++take;
    auds.assign(m_audio.begin(), m_audio.begin() + long(take));
    m_audio.erase(m_audio.begin(), m_audio.begin() + long(take));
    if (vids.empty() && auds.empty()) return;

    ++m_seq;
    auto traf = [&](int id, const std::vector<Sample>& ss, bool video, uint32_t dataOffset) {
        QByteArray tfhd; u32(tfhd, uint32_t(id));
        QByteArray tfdt; u64(tfdt, uint64_t(ss.empty() ? 0 : ss.front().dts));
        QByteArray trun;
        u32(trun, uint32_t(ss.size()));
        u32(trun, dataOffset);
        for (const Sample& s : ss) {
            u32(trun, s.duration);
            u32(trun, uint32_t(s.data.size()));
            if (video) u32(trun, s.key ? 0x02000000u : 0x01010000u);
        }
        const uint32_t flags = video ? 0x000701 : 0x000301;   // offset, duración, tamaño (+ banderas en video)
        return box("traf", fullBox("tfhd", 0, 0x020000, tfhd) + fullBox("tfdt", 1, 0, tfdt) + fullBox("trun", 0, flags, trun));
    };
    QByteArray mfhd; u32(mfhd, uint32_t(m_seq));
    // Primero se calcula el tamaño del moof con offsets provisionales, luego se escribe con los reales
    auto build = [&](uint32_t vOff, uint32_t aOff) {
        QByteArray body = fullBox("mfhd", 0, 0, mfhd);
        if (!vids.empty()) body += traf(1, vids, true, vOff);
        if (!auds.empty()) body += traf(2, auds, false, aOff);
        return box("moof", body);
    };
    const int moofSize = int(build(0, 0).size());
    qint64 vBytes = 0;
    for (const Sample& s : vids) vBytes += s.data.size();
    const QByteArray moof = build(uint32_t(moofSize + 8), uint32_t(moofSize + 8 + vBytes));
    QByteArray mdat;
    for (const Sample& s : vids) mdat += s.data;
    for (const Sample& s : auds) mdat += s.data;
    m_file.write(moof + box("mdat", mdat));
    m_file.flush();
}

void FragmentedWriter::close() {
    if (!m_file.isOpen()) return;
    flush(true);
    m_file.close();
}

} // namespace jx::mp4

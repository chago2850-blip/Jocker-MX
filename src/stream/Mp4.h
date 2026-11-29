// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QFile>
#include <QString>
#include <cstdint>
#include <vector>

namespace jx::mp4 {

// Grabación en MP4 fragmentado (H.264 + AAC). Se abre en cualquier teléfono, QuickTime, Windows,
// VLC y editores de video. Cada ~2 s se escribe un fragmento completo: si el equipo se apaga
// a media grabación, el archivo sigue siendo válido hasta el último fragmento.
class FragmentedWriter {
public:
    ~FragmentedWriter() { close(); }
    bool open(const QString& path, int width, int height, int fps, int audioRate, const QByteArray& audioSpecificConfig);
    // Cuadro H.264 (NAL sin prefijo). tsMs: tiempo de presentación en ms. Los primeros cuadros hasta
    // el primer cuadro clave con SPS/PPS se descartan.
    void addVideo(int64_t tsMs, const std::vector<QByteArray>& nalus, bool key, const QByteArray& sps, const QByteArray& pps);
    // Cuadro AAC crudo de `samples` muestras; samplePos: posición en muestras desde el inicio.
    void addAudio(int64_t samplePos, const QByteArray& raw, int samples = 1024);
    void close();
    bool isOpen() const { return m_file.isOpen(); }
    QString path() const { return m_file.fileName(); }
    int fragments() const { return m_seq; }

    static QByteArray avcC(const QByteArray& sps, const QByteArray& pps);
    static QByteArray esds(const QByteArray& asc, int avgBitrate = 0);

private:
    struct Sample { int64_t dts = 0; QByteArray data; bool key = false; uint32_t duration = 0; };
    void writeInit();
    void flush(bool final);

    QFile m_file;
    int m_w = 0, m_h = 0, m_fps = 30, m_rate = 48000;
    QByteArray m_asc, m_sps, m_pps;
    bool m_init = false;
    int m_seq = 0;
    std::vector<Sample> m_video, m_audio;
    int64_t m_fragStartMs = 0;
};

} // namespace jx::mp4

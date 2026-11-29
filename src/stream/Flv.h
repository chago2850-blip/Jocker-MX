// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Amf0.h"

#include <QByteArray>
#include <QFile>
#include <QString>
#include <cstdint>
#include <vector>

namespace jx::flv {

// Cargas útiles de etiquetas FLV (las mismas que viajan en los mensajes RTMP de audio y video).
QByteArray avcSequenceHeader(const QByteArray& sps, const QByteArray& pps);   // AVCDecoderConfigurationRecord
QByteArray avcFrame(const std::vector<QByteArray>& nalus, bool key);          // NAL con longitud de 4 bytes
QByteArray aacSequenceHeader(const QByteArray& asc);
QByteArray aacFrame(const QByteArray& raw);
QByteArray metadata(const amf0::Object& props);                               // onMetaData (para archivo)

// Lectura mínima de un SPS: ancho y alto codificados (para verificar).
bool spsDimensions(const QByteArray& sps, int* width, int* height, int* profile = nullptr);

// Copia local en archivo .flv (se abre con VLC, mpv o cualquier editor).
class FileWriter {
public:
    bool open(const QString& path, bool hasVideo, bool hasAudio);
    void write(int type, uint32_t tsMs, const QByteArray& payload);   // 8 audio · 9 video · 18 datos
    void close();
    bool isOpen() const { return m_file.isOpen(); }
    QString path() const { return m_file.fileName(); }
private:
    QFile m_file;
};

} // namespace jx::flv

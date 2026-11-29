// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>
#include <cstdint>
#include <vector>

class ISVCEncoder;
struct faac_encoder;

namespace jx {

// Video H.264 (openh264, perfil Baseline) para transmitir: recibe imágenes RGB y entrega unidades NAL.
class H264Encoder {
public:
    struct Config {
        int width = 1280, height = 720;
        int fps = 30;
        int kbps = 3000;
        int keyframeSeconds = 2;    // YouTube y Facebook piden un cuadro clave cada 2 s
        int threads = 2;
    };
    struct Frame {
        std::vector<QByteArray> nalus;   // sin el prefijo 00 00 00 01
        bool key = false;
        bool empty() const { return nalus.empty(); }
    };

    H264Encoder() = default;
    ~H264Encoder();
    H264Encoder(const H264Encoder&) = delete;
    H264Encoder& operator=(const H264Encoder&) = delete;

    bool open(const Config& c, QString* error);
    void close();
    bool isOpen() const { return m_enc != nullptr; }
    // img se escala si no mide width×height. tsMs: tiempo de presentación.
    bool encode(const QImage& img, int64_t tsMs, Frame& out);
    void forceKeyframe();
    const QByteArray& sps() const { return m_sps; }
    const QByteArray& pps() const { return m_pps; }
    const Config& config() const { return m_cfg; }

    // RGB32 → I420 (BT.709, rango limitado), con submuestreo 2×2 promediado.
    static void rgbToI420(const QImage& img, uint8_t* y, uint8_t* u, uint8_t* v);
    static std::vector<QByteArray> splitAnnexB(const uint8_t* data, size_t n);

private:
    ISVCEncoder* m_enc = nullptr;
    Config m_cfg;
    std::vector<uint8_t> m_y, m_u, m_v;
    QByteArray m_sps, m_pps;
};

// Audio AAC-LC (FAAC) en tramas crudas de 1024 muestras, para FLV/RTMP.
class AacEncoder {
public:
    AacEncoder() = default;
    ~AacEncoder();
    AacEncoder(const AacEncoder&) = delete;
    AacEncoder& operator=(const AacEncoder&) = delete;

    bool open(int sampleRate, int kbps, QString* error);   // estéreo
    void close();
    bool isOpen() const { return m_enc != nullptr; }
    // Estéreo float intercalado; devuelve las tramas completas producidas.
    std::vector<QByteArray> encode(const float* stereo, int frames);
    QByteArray audioSpecificConfig() const { return m_asc; }
    int sampleRate() const { return m_rate; }
    int frameSamples() const { return 1024; }
    int delaySamples() const { return m_delay; }

private:
    faac_encoder* m_enc = nullptr;
    QByteArray m_asc;
    int m_rate = 48000, m_delay = 0;
    uint32_t m_maxOut = 0;
    std::vector<float> m_pending;
    std::vector<uint8_t> m_out;
};

} // namespace jx

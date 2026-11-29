// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MediaEncoders.h"

#include <codec_api.h>
#include <faac.h>

#include <algorithm>
#include <cstring>

namespace jx {

// ------------------------------------------------------------------ H.264
H264Encoder::~H264Encoder() { close(); }

void H264Encoder::close() {
    if (m_enc) {
        m_enc->Uninitialize();
        WelsDestroySVCEncoder(m_enc);
        m_enc = nullptr;
    }
    m_sps.clear();
    m_pps.clear();
}

bool H264Encoder::open(const Config& c, QString* error) {
    close();
    m_cfg = c;
    m_cfg.width &= ~1;
    m_cfg.height &= ~1;
    if (WelsCreateSVCEncoder(&m_enc) != 0 || !m_enc) {
        if (error) *error = QStringLiteral("No se pudo crear el codificador de video");
        m_enc = nullptr;
        return false;
    }
    int quiet = WELS_LOG_QUIET;
    m_enc->SetOption(ENCODER_OPTION_TRACE_LEVEL, &quiet);
    SEncParamExt p;
    m_enc->GetDefaultParams(&p);
    p.iUsageType = CAMERA_VIDEO_REAL_TIME;
    p.iPicWidth = m_cfg.width;
    p.iPicHeight = m_cfg.height;
    p.fMaxFrameRate = float(m_cfg.fps);
    p.iTargetBitrate = m_cfg.kbps * 1000;
    p.iMaxBitrate = m_cfg.kbps * 1200;
    p.iRCMode = RC_BITRATE_MODE;
    p.bEnableFrameSkip = false;             // las plataformas esperan una cadencia fija
    p.iSpatialLayerNum = 1;
    p.iTemporalLayerNum = 1;
    p.uiIntraPeriod = unsigned(std::max(1, m_cfg.fps * m_cfg.keyframeSeconds * 2));   // respaldo; el transmisor fuerza uno cada 2 s
    p.eSpsPpsIdStrategy = CONSTANT_ID;
    p.bPrefixNalAddingCtrl = false;
    p.iEntropyCodingModeFlag = 0;
    p.iComplexityMode = LOW_COMPLEXITY;
    p.iMultipleThreadIdc = std::clamp(m_cfg.threads, 1, 4);
    p.bEnableDenoise = false;
    p.bEnableBackgroundDetection = true;
    p.bEnableAdaptiveQuant = true;
    p.bEnableSceneChangeDetect = false;   // cuadros clave sólo cada 2 s (los visuales cambian mucho)
    p.iLtrMarkPeriod = 30;
    SSpatialLayerConfig& l = p.sSpatialLayers[0];
    l.iVideoWidth = m_cfg.width;
    l.iVideoHeight = m_cfg.height;
    l.fFrameRate = float(m_cfg.fps);
    l.iSpatialBitrate = p.iTargetBitrate;
    l.iMaxSpatialBitrate = p.iMaxBitrate;
    l.uiProfileIdc = PRO_BASELINE;
    l.uiLevelIdc = LEVEL_UNKNOWN;
    l.sSliceArgument.uiSliceMode = p.iMultipleThreadIdc > 1 ? SM_FIXEDSLCNUM_SLICE : SM_SINGLE_SLICE;
    l.sSliceArgument.uiSliceNum = unsigned(p.iMultipleThreadIdc);
    l.bVideoSignalTypePresent = true;
    l.uiVideoFormat = VF_UNDEF;
    l.bFullRange = false;
    l.bColorDescriptionPresent = true;
    l.uiColorPrimaries = CP_BT709;
    l.uiTransferCharacteristics = TRC_BT709;
    l.uiColorMatrix = CM_BT709;
    if (m_enc->InitializeExt(&p) != 0) {
        if (error) *error = QStringLiteral("El codificador de video no acepta %1×%2 a %3 kbps").arg(m_cfg.width).arg(m_cfg.height).arg(m_cfg.kbps);
        WelsDestroySVCEncoder(m_enc);
        m_enc = nullptr;
        return false;
    }
    int fmt = videoFormatI420;
    m_enc->SetOption(ENCODER_OPTION_DATAFORMAT, &fmt);
    int level = WELS_LOG_QUIET;
    m_enc->SetOption(ENCODER_OPTION_TRACE_LEVEL, &level);
    m_y.assign(size_t(m_cfg.width) * m_cfg.height, 16);
    m_u.assign(m_y.size() / 4, 128);
    m_v.assign(m_y.size() / 4, 128);
    return true;
}

void H264Encoder::forceKeyframe() { if (m_enc) m_enc->ForceIntraFrame(true); }

void H264Encoder::rgbToI420(const QImage& img, uint8_t* yp, uint8_t* up, uint8_t* vp) {
    const int w = img.width() & ~1, h = img.height() & ~1;
    // BT.709 rango limitado, coeficientes ×256
    for (int j = 0; j < h; j += 2) {
        const QRgb* r0 = reinterpret_cast<const QRgb*>(img.constScanLine(j));
        const QRgb* r1 = reinterpret_cast<const QRgb*>(img.constScanLine(j + 1));
        uint8_t* y0 = yp + size_t(j) * w;
        uint8_t* y1 = y0 + w;
        uint8_t* uu = up + size_t(j / 2) * (w / 2);
        uint8_t* vv = vp + size_t(j / 2) * (w / 2);
        for (int i = 0; i < w; i += 2) {
            int sr = 0, sg = 0, sb = 0;
            const QRgb px[4] = {r0[i], r0[i + 1], r1[i], r1[i + 1]};
            uint8_t* dst[4] = {y0 + i, y0 + i + 1, y1 + i, y1 + i + 1};
            for (int k = 0; k < 4; ++k) {
                const int r = qRed(px[k]), g = qGreen(px[k]), b = qBlue(px[k]);
                *dst[k] = uint8_t((47 * r + 157 * g + 16 * b + 128) / 256 + 16);
                sr += r; sg += g; sb += b;
            }
            sr /= 4; sg /= 4; sb /= 4;
            *uu++ = uint8_t(std::clamp((-26 * sr - 87 * sg + 112 * sb + 128) / 256 + 128, 0, 255));
            *vv++ = uint8_t(std::clamp((112 * sr - 102 * sg - 10 * sb + 128) / 256 + 128, 0, 255));
        }
    }
}

std::vector<QByteArray> H264Encoder::splitAnnexB(const uint8_t* d, size_t n) {
    std::vector<QByteArray> out;
    size_t i = 0, start = std::string::npos;
    auto startCode = [&](size_t k, size_t& len) {
        if (k + 3 <= n && d[k] == 0 && d[k + 1] == 0 && d[k + 2] == 1) { len = 3; return true; }
        if (k + 4 <= n && d[k] == 0 && d[k + 1] == 0 && d[k + 2] == 0 && d[k + 3] == 1) { len = 4; return true; }
        return false;
    };
    while (i < n) {
        size_t len = 0;
        if (startCode(i, len)) {
            if (start != std::string::npos) {
                size_t end = i;
                while (end > start && d[end - 1] == 0) --end;   // ceros de relleno
                if (end > start) out.emplace_back(reinterpret_cast<const char*>(d + start), int(end - start));
            }
            i += len;
            start = i;
        } else {
            ++i;
        }
    }
    if (start != std::string::npos && start < n) out.emplace_back(reinterpret_cast<const char*>(d + start), int(n - start));
    return out;
}

bool H264Encoder::encode(const QImage& src, int64_t tsMs, Frame& out) {
    out = Frame{};
    if (!m_enc || src.isNull()) return false;
    QImage img = src;
    if (img.width() != m_cfg.width || img.height() != m_cfg.height)
        img = img.scaled(m_cfg.width, m_cfg.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (img.format() != QImage::Format_RGB32 && img.format() != QImage::Format_ARGB32)
        img = img.convertToFormat(QImage::Format_RGB32);
    rgbToI420(img, m_y.data(), m_u.data(), m_v.data());
    SSourcePicture pic;
    std::memset(&pic, 0, sizeof pic);
    pic.iColorFormat = videoFormatI420;
    pic.iPicWidth = m_cfg.width;
    pic.iPicHeight = m_cfg.height;
    pic.iStride[0] = m_cfg.width;
    pic.iStride[1] = pic.iStride[2] = m_cfg.width / 2;
    pic.pData[0] = m_y.data();
    pic.pData[1] = m_u.data();
    pic.pData[2] = m_v.data();
    pic.uiTimeStamp = tsMs;
    SFrameBSInfo info;
    std::memset(&info, 0, sizeof info);
    if (m_enc->EncodeFrame(&pic, &info) != cmResultSuccess) return false;
    if (info.eFrameType == videoFrameTypeSkip || info.eFrameType == videoFrameTypeInvalid) return true;
    for (int l = 0; l < info.iLayerNum; ++l) {
        const SLayerBSInfo& li = info.sLayerInfo[l];
        size_t len = 0;
        for (int k = 0; k < li.iNalCount; ++k) len += size_t(li.pNalLengthInByte[k]);
        for (QByteArray& nal : splitAnnexB(li.pBsBuf, len)) {
            const int type = uint8_t(nal[0]) & 0x1f;
            if (type == 7) { m_sps = nal; continue; }   // los parámetros van en la cabecera del flujo
            if (type == 8) { m_pps = nal; continue; }
            if (type == 5) out.key = true;
            if (type == 9) continue;                    // delimitador de unidad de acceso
            out.nalus.push_back(std::move(nal));
        }
    }
    return true;
}

// ------------------------------------------------------------------ AAC
AacEncoder::~AacEncoder() { close(); }

void AacEncoder::close() {
    if (m_enc) faac_encoder_close(&m_enc);
    m_enc = nullptr;
    m_pending.clear();
}

bool AacEncoder::open(int sampleRate, int kbps, QString* error) {
    close();
    m_rate = sampleRate;
    faac_params p;
    faac_params_init(&p, sizeof p);
    p.sample_rate = uint32_t(sampleRate);
    p.num_channels = 2;
    p.mpeg_version = FAAC_MPEG4;
    p.object_type = FAAC_OBJ_LOW;
    p.joint_mode = FAAC_JOINT_MS;
    p.use_tns = true;
    p.bit_rate = uint32_t(kbps * 1000 / 2);    // por canal
    p.output_format = FAAC_STREAM_RAW;
    p.input_format = FAAC_INPUT_FLOAT;
    p.rate_control = FAAC_RC_CBR;
    const faac_status st = faac_encoder_open(&p, &m_enc);
    if (st != FAAC_OK || !m_enc) {
        if (error) *error = QStringLiteral("Codificador AAC: %1").arg(QString::fromLatin1(faac_strerror(st)));
        m_enc = nullptr;
        return false;
    }
    faac_encoder_info info;
    std::memset(&info, 0, sizeof info);
    info.struct_size = sizeof info;
    faac_encoder_get_info(m_enc, &info);
    m_maxOut = std::max<uint32_t>(info.max_output_bytes, 8192);
    m_delay = int(info.encoder_delay);
    m_out.resize(m_maxOut);
    const uint8_t* asc = nullptr;
    uint32_t ascLen = 0;
    if (faac_encoder_asc(m_enc, &asc, &ascLen) == FAAC_OK && asc) m_asc = QByteArray(reinterpret_cast<const char*>(asc), int(ascLen));
    return true;
}

std::vector<QByteArray> AacEncoder::encode(const float* stereo, int frames) {
    std::vector<QByteArray> out;
    if (!m_enc) return out;
    // FAAC espera float en escala de 16 bits (±32768)
    const size_t old = m_pending.size();
    m_pending.resize(old + size_t(frames) * 2);
    for (size_t i = 0; i < size_t(frames) * 2; ++i) m_pending[old + i] = std::clamp(stereo[i], -1.f, 1.f) * 32767.f;
    const size_t block = 1024 * 2;
    size_t pos = 0;
    while (m_pending.size() - pos >= block) {
        uint32_t written = 0;
        if (faac_encoder_encode(m_enc, m_pending.data() + pos, uint32_t(block), m_out.data(), m_maxOut, &written) == FAAC_OK && written > 0)
            out.emplace_back(reinterpret_cast<const char*>(m_out.data()), int(written));
        pos += block;
    }
    m_pending.erase(m_pending.begin(), m_pending.begin() + long(pos));
    return out;
}

} // namespace jx

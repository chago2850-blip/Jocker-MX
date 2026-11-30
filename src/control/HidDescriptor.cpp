// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "HidDescriptor.h"

#include <algorithm>

namespace jx {

namespace {
struct Globals {
    unsigned usagePage = 0;
    int64_t logicalMin = 0, logicalMax = 0;
    int reportSize = 0, reportCount = 0, reportId = 0;
};
} // namespace

HidLayout HidLayout::parse(const uint8_t* d, size_t len) {
    HidLayout out;
    Globals g;
    std::vector<Globals> stack;
    std::vector<unsigned> usages;           // usos locales (página << 16 | uso, o sólo uso)
    unsigned usageMin = 0, usageMax = 0;
    bool haveRange = false;
    std::map<int, int> bits;                // bits usados de cada reporte de entrada
    size_t i = 0;
    while (i < len) {
        const uint8_t b = d[i];
        if (b == 0xFE) {                    // ítem largo: se salta
            if (i + 1 >= len) break;
            i += 3 + d[i + 1];
            continue;
        }
        const int size = (b & 3) == 3 ? 4 : (b & 3);
        if (i + 1 + size > len) break;
        uint32_t u = 0;
        for (int k = 0; k < size; ++k) u |= static_cast<uint32_t>(d[i + 1 + k]) << (8 * k);
        int64_t sv = u;                     // con signo (mínimos y máximos lógicos)
        if (size == 1) sv = static_cast<int8_t>(u);
        else if (size == 2) sv = static_cast<int16_t>(u);
        else if (size == 4) sv = static_cast<int32_t>(u);
        const int tag = b & 0xFC;
        switch (tag) {
        // Globales
        case 0x04: g.usagePage = u; break;
        case 0x14: g.logicalMin = sv; break;
        case 0x24: g.logicalMax = sv; break;
        case 0x74: g.reportSize = static_cast<int>(u); break;
        case 0x84: g.reportId = static_cast<int>(u); out.hasReportIds = true; break;
        case 0x94: g.reportCount = static_cast<int>(u); break;
        case 0xA4: stack.push_back(g); break;
        case 0xB4: if (!stack.empty()) { g = stack.back(); stack.pop_back(); } break;
        // Locales
        case 0x08: usages.push_back(size == 4 ? u : (g.usagePage << 16 | u)); break;
        case 0x18: usageMin = u; haveRange = true; break;
        case 0x28: usageMax = u; haveRange = true; break;
        // Principales
        case 0x80: {                        // Input
            const bool constant = u & 0x01, variable = u & 0x02, relative = u & 0x04;
            int& off = bits[g.reportId];
            if (!constant && variable && g.reportSize > 0 && g.reportSize <= 32) {
                int64_t lmin = g.logicalMin, lmax = g.logicalMax;
                if (lmin >= 0 && lmax < lmin) lmax = static_cast<int64_t>(static_cast<uint32_t>(lmax));   // máximo sin signo
                if (g.reportSize < 32 && lmin >= 0) lmax = std::min<int64_t>(lmax, (int64_t(1) << g.reportSize) - 1);
                for (int k = 0; k < g.reportCount; ++k) {
                    HidField f;
                    f.reportId = g.reportId;
                    f.bitOffset = off + k * g.reportSize;
                    f.bitSize = g.reportSize;
                    f.relative = relative;
                    f.logicalMin = lmin;
                    f.logicalMax = lmax > lmin ? lmax : lmin + 1;
                    unsigned us = 0;
                    if (!usages.empty()) us = usages[std::min<size_t>(k, usages.size() - 1)];
                    else if (haveRange) us = g.usagePage << 16 | std::min(usageMin + k, usageMax);
                    f.usagePage = us >> 16 ? us >> 16 : g.usagePage;
                    f.usage = us & 0xFFFF;
                    out.inputs.push_back(f);
                }
            }
            off += g.reportSize * g.reportCount;
            usages.clear(); haveRange = false; usageMin = usageMax = 0;
            break;
        }
        case 0x90: case 0xB0: case 0xA0: case 0xC0:   // Output, Feature, Collection, End Collection
            usages.clear(); haveRange = false; usageMin = usageMax = 0;
            break;
        default: break;
        }
        i += 1 + size;
    }
    return out;
}

std::vector<HidEvent> HidDecoder::feed(const uint8_t* data, size_t len) {
    std::vector<HidEvent> ev;
    if (!data || len == 0) return ev;
    int id = 0;
    if (m_layout.hasReportIds) { id = data[0]; ++data; --len; }
    for (size_t fi = 0; fi < m_layout.inputs.size(); ++fi) {
        const HidField& f = m_layout.inputs[fi];
        if (f.reportId != id) continue;
        if (static_cast<size_t>(f.bitOffset + f.bitSize) > len * 8) continue;
        uint64_t raw = 0;
        for (int bIdx = 0; bIdx < f.bitSize; ++bIdx) {
            const int bit = f.bitOffset + bIdx;
            if (data[bit >> 3] & (1u << (bit & 7))) raw |= uint64_t(1) << bIdx;
        }
        int64_t v = static_cast<int64_t>(raw);
        if (f.logicalMin < 0 && f.bitSize < 64 && (raw >> (f.bitSize - 1)) & 1) v -= int64_t(1) << f.bitSize;   // con signo
        const int key = static_cast<int>(fi);
        if (f.relative) {
            if (v != 0) {
                HidEvent e; e.field = key; e.kind = 2; e.delta = static_cast<int>(v);
                ev.push_back(e);
            }
            continue;
        }
        const auto it = m_last.find(key);
        if (it == m_last.end()) { m_last[key] = v; continue; }   // el primer reporte sólo da el estado inicial
        if (it->second == v) continue;
        HidEvent e;
        e.field = key;
        if (f.isButton()) {
            e.kind = 0;
            e.pressed = v != 0;
            e.value = e.pressed ? 1.0 : 0.0;
        } else {
            e.kind = 1;
            const double span = double(f.logicalMax - f.logicalMin);
            e.value = std::clamp((double(v) - double(f.logicalMin)) / span, 0.0, 1.0);
            int64_t dl = v - it->second;
            const int64_t range = f.logicalMax - f.logicalMin + 1;
            if (dl > range / 2) dl -= range;          // un contador que dio la vuelta (platos)
            else if (dl < -range / 2) dl += range;
            e.delta = static_cast<int>(dl);
        }
        it->second = v;
        ev.push_back(e);
    }
    return ev;
}

} // namespace jx

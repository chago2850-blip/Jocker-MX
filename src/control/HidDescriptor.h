// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace jx {

// Un control de entrada de un equipo HID (un botón, una perilla, un fader o un plato),
// leído del descriptor de reportes que publica el propio equipo.
struct HidField {
    int reportId = 0;
    int bitOffset = 0;      // dentro del reporte, sin contar el byte del número de reporte
    int bitSize = 1;
    bool relative = false;  // el equipo manda cuánto se movió (no la posición)
    int64_t logicalMin = 0, logicalMax = 1;
    unsigned usagePage = 0, usage = 0;
    bool isButton() const { return bitSize == 1; }
};

struct HidLayout {
    std::vector<HidField> inputs;
    bool hasReportIds = false;
    static HidLayout parse(const uint8_t* desc, size_t len);
};

struct HidEvent {
    int field = 0;          // índice en HidLayout::inputs (número del control)
    int kind = 0;           // 0 botón, 1 absoluto, 2 relativo
    bool pressed = false;
    double value = 0.0;     // absoluto: 0..1
    int delta = 0;          // relativo: lo que se movió; absoluto: cambio desde el valor anterior (con vuelta)
};

// Convierte reportes en eventos: sólo los controles que cambiaron.
class HidDecoder {
public:
    explicit HidDecoder(HidLayout layout = {}) : m_layout(std::move(layout)) {}
    const HidLayout& layout() const { return m_layout; }
    std::vector<HidEvent> feed(const uint8_t* data, size_t len);

private:
    HidLayout m_layout;
    std::map<int, int64_t> m_last;      // campo → último valor
};

} // namespace jx

// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Amf0.h"

#include <cstring>

namespace jx::amf0 {

namespace {
void putKey(QByteArray& out, const QString& k) {
    const QByteArray u = k.toUtf8();
    out.append(char((u.size() >> 8) & 0xff));
    out.append(char(u.size() & 0xff));
    out.append(u);
}

struct Reader {
    const QByteArray& d;
    int pos = 0;
    bool ok = true;
    bool need(int n) { if (pos + n > d.size()) { ok = false; return false; } return true; }
    uint8_t u8() { return need(1) ? uint8_t(d[pos++]) : 0; }
    uint16_t u16() { if (!need(2)) return 0; const uint16_t v = uint16_t(uint8_t(d[pos]) << 8 | uint8_t(d[pos + 1])); pos += 2; return v; }
    uint32_t u32() { if (!need(4)) return 0; uint32_t v = 0; for (int i = 0; i < 4; ++i) v = v << 8 | uint8_t(d[pos + i]); pos += 4; return v; }
    double num() {
        if (!need(8)) return 0;
        uint64_t b = 0;
        for (int i = 0; i < 8; ++i) b = b << 8 | uint8_t(d[pos + i]);
        pos += 8;
        double v;
        std::memcpy(&v, &b, 8);
        return v;
    }
    QString str(int len) { if (!need(len)) return {}; const QString s = QString::fromUtf8(d.constData() + pos, len); pos += len; return s; }
    QVariantMap props() {
        QVariantMap m;
        while (ok && pos < d.size()) {
            const int klen = u16();
            if (klen == 0) { if (u8() != 9) ok = false; break; }   // fin de objeto (0x00 0x00 0x09)
            const QString k = str(klen);
            m.insert(k, value());
        }
        return m;
    }
    QVariant value() {
        const uint8_t t = u8();
        switch (t) {
        case 0: return num();
        case 1: return bool(u8());
        case 2: return str(u16());
        case 3: return props();
        case 5: case 6: return QVariant();
        case 8: u32(); return props();              // arreglo ECMA
        case 10: {                                    // arreglo estricto
            const uint32_t n = u32();
            QVariantList l;
            for (uint32_t i = 0; i < n && ok; ++i) l << value();
            return l;
        }
        case 12: return str(int(u32()));              // cadena larga
        default: ok = false; return QVariant();
        }
    }
};
} // namespace

void writeNumber(QByteArray& out, double v) {
    out.append(char(0));
    uint64_t b;
    std::memcpy(&b, &v, 8);
    for (int i = 7; i >= 0; --i) out.append(char((b >> (i * 8)) & 0xff));
}
void writeBool(QByteArray& out, bool v) { out.append(char(1)); out.append(char(v ? 1 : 0)); }
void writeString(QByteArray& out, const QString& s) {
    const QByteArray u = s.toUtf8();
    if (u.size() > 0xffff) {
        out.append(char(12));
        for (int i = 3; i >= 0; --i) out.append(char((u.size() >> (i * 8)) & 0xff));
    } else {
        out.append(char(2));
        out.append(char((u.size() >> 8) & 0xff));
        out.append(char(u.size() & 0xff));
    }
    out.append(u);
}
void writeNull(QByteArray& out) { out.append(char(5)); }
static void writeProps(QByteArray& out, const Object& o) {
    for (const auto& [k, v] : o) { putKey(out, k); writeValue(out, v); }
    out.append(char(0)); out.append(char(0)); out.append(char(9));
}
void writeObject(QByteArray& out, const Object& o) { out.append(char(3)); writeProps(out, o); }
void writeEcmaArray(QByteArray& out, const Object& o) {
    out.append(char(8));
    const uint32_t n = uint32_t(o.size());
    for (int i = 3; i >= 0; --i) out.append(char((n >> (i * 8)) & 0xff));
    writeProps(out, o);
}
void writeValue(QByteArray& out, const QVariant& v) {
    switch (v.typeId()) {
    case QMetaType::Bool: writeBool(out, v.toBool()); break;
    case QMetaType::Int: case QMetaType::UInt: case QMetaType::LongLong: case QMetaType::ULongLong:
    case QMetaType::Double: case QMetaType::Float: writeNumber(out, v.toDouble()); break;
    case QMetaType::QString: writeString(out, v.toString()); break;
    case QMetaType::QVariantMap: {
        Object o;
        const QVariantMap m = v.toMap();
        for (auto it = m.begin(); it != m.end(); ++it) o.emplace_back(it.key(), it.value());
        writeObject(out, o);
        break;
    }
    default: writeNull(out);
    }
}

QVariantList readAll(const QByteArray& data, bool* ok) {
    Reader r{data};
    QVariantList out;
    while (r.ok && r.pos < data.size()) out << r.value();
    if (ok) *ok = r.ok;
    return out;
}

} // namespace jx::amf0

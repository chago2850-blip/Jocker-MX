// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "HidManager.h"
#include "MidiManager.h"

#include <QCoreApplication>
#include <QPointer>
#include <QSettings>

#ifdef JX_HAVE_HID
#include "hidapi.h"
#endif

namespace jx {

struct HidManager::Dev {
    QString id, name, path, error;
    bool enabled = true;
    int slot = 0;
    HidDecoder decoder;
#ifdef JX_HAVE_HID
    hid_device* handle = nullptr;
#endif
    std::thread reader;
    std::atomic<bool> stop{false};
};

namespace {
QString idOf(unsigned short vid, unsigned short pid) {
    return QStringLiteral("%1:%2").arg(vid, 4, 16, QChar('0')).arg(pid, 4, 16, QChar('0'));
}
bool isKeyboardOrMouse(unsigned short page, unsigned short usage) {
    return page == 0x01 && (usage == 0x02 || usage == 0x06 || usage == 0x07 || usage == 0x80);   // ratón, teclado, sistema
}
} // namespace

bool HidManager::available() {
#ifdef JX_HAVE_HID
    return true;
#else
    return false;
#endif
}

HidManager::HidManager(MidiManager* midi, QObject* parent) : QObject(parent), m_midi(midi) {
#ifdef JX_HAVE_HID
    hid_init();
    m_poll.setInterval(3000);
    connect(&m_poll, &QTimer::timeout, this, &HidManager::refresh);
    m_poll.start();
    QTimer::singleShot(0, this, &HidManager::refresh);
#endif
}

HidManager::~HidManager() {
    closeAll();
#ifdef JX_HAVE_HID
    hid_exit();
#endif
}

void HidManager::closeAll() {
    for (auto& d : m_devs) d->stop = true;
    for (auto& d : m_devs) {
        if (d->reader.joinable()) d->reader.join();
#ifdef JX_HAVE_HID
        if (d->handle) hid_close(d->handle);
        d->handle = nullptr;
#endif
    }
    m_devs.clear();
}

int HidManager::slotFor(const QString& id) {
    QSettings st;
    QStringList known = st.value("hid/slots").toStringList();
    int i = int(known.indexOf(id));
    if (i < 0) {
        if (known.size() >= 16) known.removeFirst();   // como mucho 16 equipos recordados
        known << id;
        st.setValue("hid/slots", known);
        i = int(known.size()) - 1;
    }
    return i;
}

QVariantList HidManager::devices() const {
    QVariantList out;
    for (const auto& d : m_devs) {
        bool open = false;
#ifdef JX_HAVE_HID
        open = d->handle != nullptr;
#endif
        out << QVariantMap{{"id", d->id}, {"name", d->name}, {"open", open}, {"enabled", d->enabled}, {"error", d->error},
                           {"slot", d->slot + 1}, {"controls", int(d->decoder.layout().inputs.size())}};
    }
    return out;
}

void HidManager::setEnabled(const QString& id, bool on) {
    QSettings st;
    QStringList off = st.value("hid/disabled").toStringList();
    off.removeAll(id);
    if (!on) off << id;
    st.setValue("hid/disabled", off);
    m_seen.clear();      // reabrir con el nuevo estado
    refresh();
}

void HidManager::refresh() {
#ifdef JX_HAVE_HID
    struct Found { QString id, name, path; };
    std::vector<Found> found;
    QStringList keys;
    hid_device_info* list = hid_enumerate(0, 0);
    for (hid_device_info* i = list; i; i = i->next) {
        if (isKeyboardOrMouse(i->usage_page, i->usage)) continue;
        if (i->usage_page == 0x0D || i->usage_page == 0xFF00 + 0x0D) continue;   // pantallas táctiles y tabletas
        const QString id = idOf(i->vendor_id, i->product_id);
        QString name = i->product_string ? QString::fromWCharArray(i->product_string).trimmed() : QString();
        if (name.isEmpty()) name = QStringLiteral("HID ") + id;
        found.push_back({id, name, QString::fromLocal8Bit(i->path)});
        keys << QString::fromLocal8Bit(i->path);
    }
    hid_free_enumeration(list);
    if (keys == m_seen) return;
    m_seen = keys;
    closeAll();
    const QStringList disabled = QSettings().value("hid/disabled").toStringList();
    for (const Found& f : found) {
        auto d = std::make_unique<Dev>();
        d->id = f.id; d->name = f.name; d->path = f.path;
        d->enabled = !disabled.contains(f.id);
        d->slot = slotFor(f.id);
        if (d->enabled) {
            d->handle = hid_open_path(f.path.toLocal8Bit().constData());
            if (!d->handle) {
#ifdef Q_OS_LINUX
                d->error = QCoreApplication::translate("jx", "Sin permiso: agrega una regla udev para /dev/hidraw");
#else
                d->error = QCoreApplication::translate("jx", "No se pudo abrir (¿lo usa otro programa?)");
#endif
            } else {
                unsigned char desc[4096];
                const int n = hid_get_report_descriptor(d->handle, desc, sizeof desc);
                if (n > 0) d->decoder = HidDecoder(HidLayout::parse(desc, size_t(n)));
                if (d->decoder.layout().inputs.empty()) {
                    d->error = QCoreApplication::translate("jx", "No se pudo leer qué controles tiene");
                    hid_close(d->handle);
                    d->handle = nullptr;
                }
            }
            if (d->handle) {
                Dev* raw = d.get();
                QPointer<HidManager> self(this);
                d->reader = std::thread([raw, self]() {
                    unsigned char buf[1024];
                    while (!raw->stop.load()) {
                        const int n = hid_read_timeout(raw->handle, buf, sizeof buf, 50);
                        if (n < 0) break;   // desconectado: lo verá la próxima búsqueda
                        if (n == 0) continue;
                        const QByteArray r(reinterpret_cast<const char*>(buf), n);
                        QMetaObject::invokeMethod(self.data(), [self, raw, r]() { if (self) self->onReport(raw, r); }, Qt::QueuedConnection);
                    }
                });
            }
        }
        m_devs.push_back(std::move(d));
    }
    emit devicesChanged();
#endif
}

void HidManager::onReport(Dev* d, const QByteArray& r) {
    bool known = false;
    for (const auto& x : m_devs) known |= x.get() == d;
    if (!known || !m_midi) return;
    for (const HidEvent& e : d->decoder.feed(reinterpret_cast<const uint8_t*>(r.constData()), size_t(r.size())))
        m_midi->injectHid(e.kind, d->slot, e.field, e.value, e.delta, e.pressed);
}

void HidManager::feedForTest(const QString& id, const HidLayout& layout, const QByteArray& report) {
    Dev* d = nullptr;
    for (const auto& x : m_devs) if (x->id == id) d = x.get();
    if (!d) {
        auto nd = std::make_unique<Dev>();
        nd->id = id; nd->name = QStringLiteral("Prueba ") + id;
        nd->slot = slotFor(id);
        nd->decoder = HidDecoder(layout);
        d = nd.get();
        m_devs.push_back(std::move(nd));
        emit devicesChanged();
    }
    onReport(d, report);
}

} // namespace jx

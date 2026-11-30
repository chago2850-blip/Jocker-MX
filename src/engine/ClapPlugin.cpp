// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ClapPlugin.h"

#include <clap/clap.h>

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLibrary>
#include <QStandardPaths>
#include <algorithm>
#include <cstring>

namespace jx {

struct ClapPlugin::Host {
    clap_host_t host{};
    static const void* getExtension(const clap_host_t*, const char*) { return nullptr; }
    static void noop(const clap_host_t*) {}
    Host() {
        host.clap_version = CLAP_VERSION;
        host.host_data = this;
        host.name = "Jocker-MX";
        host.vendor = "Jocker-MX";
        host.url = "https://github.com/chago2850-blip/Jocker-MX";
        host.version = "1.1";
        host.get_extension = &Host::getExtension;
        host.request_restart = &Host::noop;
        host.request_process = &Host::noop;
        host.request_callback = &Host::noop;
    }
};

namespace {

// El binario dentro de un .clap (en macOS es una carpeta-paquete)
QString binaryOf(const QString& path) {
#ifdef Q_OS_MACOS
    const QFileInfo fi(path);
    if (fi.isDir()) {
        const QDir macos(path + "/Contents/MacOS");
        const QStringList bins = macos.entryList(QDir::Files);
        return bins.isEmpty() ? QString() : macos.filePath(bins.first());
    }
#endif
    return path;
}

struct Opened {
    std::unique_ptr<QLibrary> lib;
    const clap_plugin_entry_t* entry = nullptr;
    const clap_plugin_factory_t* factory = nullptr;
};

bool open(const QString& path, Opened& o, QString* error) {
    o.lib = std::make_unique<QLibrary>(binaryOf(path));
    if (!o.lib->load()) { if (error) *error = o.lib->errorString(); return false; }
    o.entry = reinterpret_cast<const clap_plugin_entry_t*>(o.lib->resolve("clap_entry"));
    if (!o.entry || !clap_version_is_compatible(o.entry->clap_version)) { if (error) *error = QStringLiteral("No es un plugin CLAP compatible"); return false; }
    if (!o.entry->init(QFileInfo(path).absoluteFilePath().toUtf8().constData())) { if (error) *error = QStringLiteral("El plugin no pudo iniciar"); return false; }
    o.factory = static_cast<const clap_plugin_factory_t*>(o.entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    if (!o.factory) { o.entry->deinit(); if (error) *error = QStringLiteral("El plugin no ofrece efectos"); return false; }
    return true;
}

bool isEffect(const clap_plugin_descriptor_t* d) {
    if (!d->features) return true;
    bool fx = false, instrument = false;
    for (const char* const* f = d->features; *f; ++f) {
        fx |= std::strcmp(*f, CLAP_PLUGIN_FEATURE_AUDIO_EFFECT) == 0;
        instrument |= std::strcmp(*f, CLAP_PLUGIN_FEATURE_INSTRUMENT) == 0;
    }
    return fx || !instrument;
}

// Lista de eventos de entrada (cambios de parámetros) para un bloque
struct EventList {
    clap_input_events_t in{};
    clap_event_param_value_t ev[64];
    uint32_t count = 0;
    EventList() {
        in.ctx = this;
        in.size = [](const clap_input_events_t* l) { return static_cast<const EventList*>(l->ctx)->count; };
        in.get = [](const clap_input_events_t* l, uint32_t i) -> const clap_event_header_t* {
            const auto* s = static_cast<const EventList*>(l->ctx);
            return i < s->count ? &s->ev[i].header : nullptr;
        };
    }
};
clap_output_events_t kNoOutput{nullptr, [](const clap_output_events_t*, const clap_event_header_t*) { return true; }};

} // namespace

QStringList ClapPlugin::searchPaths() {
    QStringList dirs;
    const QString home = QDir::homePath();
#if defined(Q_OS_WIN)
    dirs << qEnvironmentVariable("COMMONPROGRAMFILES") + "/CLAP" << qEnvironmentVariable("LOCALAPPDATA") + "/Programs/Common/CLAP";
#elif defined(Q_OS_MACOS)
    dirs << home + "/Library/Audio/Plug-Ins/CLAP" << "/Library/Audio/Plug-Ins/CLAP";
#else
    dirs << home + "/.clap" << "/usr/lib/clap" << "/usr/local/lib/clap";
#endif
    for (const QString& p : qEnvironmentVariable("CLAP_PATH").split(QDir::listSeparator(), Qt::SkipEmptyParts)) dirs.prepend(p);
    return dirs;
}

QVector<ClapPlugin::Info> ClapPlugin::scan(const QStringList& dirsIn) {
    QVector<Info> out;
    const QStringList dirs = dirsIn.isEmpty() ? searchPaths() : dirsIn;
    for (const QString& dir : dirs) {
        QDirIterator it(dir, {"*.clap"}, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            Opened o;
            if (!open(path, o, nullptr)) continue;
            const uint32_t n = o.factory->get_plugin_count(o.factory);
            for (uint32_t i = 0; i < n; ++i) {
                const clap_plugin_descriptor_t* d = o.factory->get_plugin_descriptor(o.factory, i);
                if (!d || !isEffect(d)) continue;
                out.push_back({path, QString::fromUtf8(d->id), QString::fromUtf8(d->name), QString::fromUtf8(d->vendor ? d->vendor : ""), int(i)});
            }
            o.entry->deinit();
        }
    }
    return out;
}

std::unique_ptr<ClapPlugin> ClapPlugin::load(const QString& path, const QString& id, double sampleRate, int maxBlock, QString* error) {
    std::unique_ptr<ClapPlugin> p(new ClapPlugin());
    Opened o;
    if (!open(path, o, error)) return nullptr;
    p->m_lib = std::move(o.lib);
    p->m_entry = o.entry;
    p->m_host = std::make_unique<Host>();
    p->m_plugin = o.factory->create_plugin(o.factory, &p->m_host->host, id.toUtf8().constData());
    if (!p->m_plugin || !p->m_plugin->init(p->m_plugin)) {
        if (error) *error = QStringLiteral("No se pudo crear el efecto «%1»").arg(id);
        if (p->m_plugin) { p->m_plugin->destroy(p->m_plugin); p->m_plugin = nullptr; }
        return nullptr;
    }
    // Sólo efectos estéreo (o mono) con una entrada y una salida principales
    if (auto* ports = static_cast<const clap_plugin_audio_ports_t*>(p->m_plugin->get_extension(p->m_plugin, CLAP_EXT_AUDIO_PORTS))) {
        clap_audio_port_info_t in{}, outp{};
        if (ports->count(p->m_plugin, true) < 1 || ports->count(p->m_plugin, false) < 1 || !ports->get(p->m_plugin, 0, true, &in)
            || !ports->get(p->m_plugin, 0, false, &outp) || in.channel_count > 2 || outp.channel_count > 2) {
            if (error) *error = QStringLiteral("El efecto no tiene entrada y salida estéreo");
            return nullptr;
        }
    }
    p->m_maxBlock = std::max(maxBlock, 64);
    if (!p->m_plugin->activate(p->m_plugin, sampleRate, 1, uint32_t(p->m_maxBlock))) {
        if (error) *error = QStringLiteral("El efecto no se pudo activar");
        return nullptr;
    }
    p->m_activated = true;
    for (auto* v : {&p->m_inL, &p->m_inR, &p->m_outL, &p->m_outR}) v->assign(size_t(p->m_maxBlock), 0.f);
    p->m_params = static_cast<const clap_plugin_params_t*>(p->m_plugin->get_extension(p->m_plugin, CLAP_EXT_PARAMS));
    if (p->m_params) {
        const uint32_t n = p->m_params->count(p->m_plugin);
        for (uint32_t i = 0; i < n; ++i) {
            clap_param_info_t info{};
            if (!p->m_params->get_info(p->m_plugin, i, &info)) continue;
            if (info.flags & (CLAP_PARAM_IS_HIDDEN | CLAP_PARAM_IS_READONLY)) continue;
            Param prm;
            prm.id = info.id; prm.name = QString::fromUtf8(info.name);
            prm.min = info.min_value; prm.max = info.max_value; prm.def = info.default_value;
            double v = info.default_value;
            p->m_params->get_value(p->m_plugin, info.id, &v);
            prm.value = v;
            p->m_paramCache.push_back(prm);
        }
    }
    const clap_plugin_descriptor_t* d = p->m_plugin->desc;
    p->m_name = d && d->name ? QString::fromUtf8(d->name) : id;
    p->m_id = id;
    p->m_path = path;
    return p;
}

ClapPlugin::~ClapPlugin() {
    if (m_plugin) {
        if (m_started) m_plugin->stop_processing(m_plugin);   // el motor ya no lo usa
        if (m_activated) m_plugin->deactivate(m_plugin);
        m_plugin->destroy(m_plugin);
    }
    if (m_entry) m_entry->deinit();
}

QVector<ClapPlugin::Param> ClapPlugin::params() const { return m_paramCache; }

void ClapPlugin::setParam(uint32_t id, double value) {
    for (Param& p : m_paramCache) if (p.id == id) { value = std::clamp(value, p.min, p.max); p.value = value; }
    const int w = m_qw.load(std::memory_order_relaxed);
    const int next = (w + 1) % kQueue;
    if (next == m_qr.load(std::memory_order_acquire)) return;   // llena: se pierde (la perilla manda otro enseguida)
    m_queue[w] = {id, value};
    m_qw.store(next, std::memory_order_release);
}

void ClapPlugin::process(float* buf, int frames) {
    if (!m_plugin || frames <= 0) return;
    if (!m_started) { m_started = m_plugin->start_processing(m_plugin); if (!m_started) return; }
    EventList events;
    for (int r = m_qr.load(std::memory_order_relaxed); r != m_qw.load(std::memory_order_acquire) && events.count < 64; r = (r + 1) % kQueue) {
        clap_event_param_value_t& e = events.ev[events.count++];
        std::memset(&e, 0, sizeof e);
        e.header.size = sizeof e;
        e.header.type = CLAP_EVENT_PARAM_VALUE;
        e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.param_id = m_queue[r].id;
        e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
        e.value = m_queue[r].value;
        m_qr.store((r + 1) % kQueue, std::memory_order_release);
    }
    if (bypass.load(std::memory_order_relaxed)) {
        if (events.count && m_params) m_params->flush(m_plugin, &events.in, &kNoOutput);
        return;
    }
    for (int off = 0; off < frames; off += m_maxBlock) {
        const int n = std::min(m_maxBlock, frames - off);
        for (int i = 0; i < n; ++i) { m_inL[i] = buf[2 * (off + i)]; m_inR[i] = buf[2 * (off + i) + 1]; }
        float* inCh[2] = {m_inL.data(), m_inR.data()};
        float* outCh[2] = {m_outL.data(), m_outR.data()};
        clap_audio_buffer_t in{inCh, nullptr, 2, 0, 0};
        clap_audio_buffer_t out{outCh, nullptr, 2, 0, 0};
        clap_process_t pr{};
        pr.steady_time = m_time;
        pr.frames_count = uint32_t(n);
        pr.audio_inputs = &in; pr.audio_inputs_count = 1;
        pr.audio_outputs = &out; pr.audio_outputs_count = 1;
        EventList none;
        pr.in_events = off == 0 ? &events.in : &none.in;
        pr.out_events = &kNoOutput;
        if (m_plugin->process(m_plugin, &pr) == CLAP_PROCESS_ERROR) return;   // deja el audio como estaba
        for (int i = 0; i < n; ++i) { buf[2 * (off + i)] = m_outL[i]; buf[2 * (off + i) + 1] = m_outR[i]; }
        m_time += n;
    }
}

} // namespace jx

// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "RequestsController.h"

#include "AutomixController.h"
#include "DeckController.h"
#include "LibraryModel.h"
#include "Mixer.h"
#include "broadcast/LocalRadio.h"
#include "library/LibraryDb.h"

#include <QFileInfo>
#include <QSettings>
#include <algorithm>

namespace jx {

RequestsController::RequestsController(LibraryModel* library, AutomixController* automix, DeckController* a, DeckController* b,
                                       Mixer* mixer, QObject* parent)
    : QObject(parent), m_library(library), m_automix(automix), m_a(a), m_b(b), m_mixer(mixer) {
    QSettings s;
    m_cfg.port = s.value("requests/port", 8090).toInt();
    m_cfg.name = s.value("requests/name", QStringLiteral("Pide tu canción")).toString();
    m_cfg.allowText = s.value("requests/allowText", true).toBool();
    m_cfg.maxPending = s.value("requests/maxPending", 3).toInt();
    m_autoQueue = s.value("requests/autoQueue", false).toBool();
    m_server.setConfig(m_cfg);
    m_server.setSearch([this](const QString& q, int limit) {
        QList<RequestServer::Track> out;
        const QString folder = m_library ? m_library->folder() : QString();
        const QString prefix = folder.isEmpty() ? QString() : folder + '/';
        const QList<TrackRow> rows = q.isEmpty() ? QList<TrackRow>()
                                                 : LibraryDb::query(LibraryDb::View::All, prefix, q, QString(), true, limit);
        for (const TrackRow& r : rows) {
            RequestServer::Track t;
            t.id = r.id;
            t.path = r.path;
            t.title = r.title.isEmpty() ? QFileInfo(r.path).completeBaseName() : r.title;
            t.artist = r.artist;
            t.duration = r.duration;
            t.bpm = r.bpm;
            out << t;
        }
        return out;
    });
    connect(&m_server, &RequestServer::requestsChanged, this, &RequestsController::requestsChanged);
    connect(&m_server, &RequestServer::newRequest, this, [this](int id) {
        const RequestServer::Request* r = m_server.find(id);
        if (!r) return;
        m_last = (r->artist.isEmpty() ? r->title : r->artist + QStringLiteral(" - ") + r->title) +
                 (r->guestName.isEmpty() ? QString() : QStringLiteral(" (") + r->guestName + ')');
        emit newRequest();
        if (m_autoQueue && !r->path.isEmpty()) accept(id, 1);
    });
    for (DeckController* d : {m_a, m_b})
        connect(d, &DeckController::played, this, [this](const QString& path) { m_server.markPlayed(path); });
    m_timer.setInterval(2000);
    connect(&m_timer, &QTimer::timeout, this, &RequestsController::tick);
}

void RequestsController::save() {
    QSettings s;
    s.setValue("requests/port", m_cfg.port);
    s.setValue("requests/name", m_cfg.name);
    s.setValue("requests/allowText", m_cfg.allowText);
    s.setValue("requests/maxPending", m_cfg.maxPending);
    s.setValue("requests/autoQueue", m_autoQueue);
    m_server.setConfig(m_cfg);
    emit configChanged();
}

void RequestsController::setPort(int p) { p = std::clamp(p, 1024, 65535); if (p != m_cfg.port) { m_cfg.port = p; save(); } }
void RequestsController::setName(const QString& n) { if (!n.trimmed().isEmpty() && n.trimmed() != m_cfg.name) { m_cfg.name = n.trimmed(); save(); } }
void RequestsController::setAllowText(bool v) { if (v != m_cfg.allowText) { m_cfg.allowText = v; save(); } }
void RequestsController::setMaxPending(int n) { n = std::clamp(n, 1, 20); if (n != m_cfg.maxPending) { m_cfg.maxPending = n; save(); } }
void RequestsController::setAutoQueue(bool v) { if (v != m_autoQueue) { m_autoQueue = v; save(); } }
void RequestsController::setOpen(bool o) { if (o != m_server.isOpen()) { m_server.setOpen(o); emit configChanged(); } }

QStringList RequestsController::urls() const {
    QStringList out;
    if (!running()) return out;
    for (const QString& ip : LocalRadio::lanAddresses()) out << QStringLiteral("http://%1:%2/").arg(ip).arg(m_server.port());
    if (out.isEmpty()) out << QStringLiteral("http://localhost:%1/").arg(m_server.port());
    return out;
}

QString RequestsController::url() const { const QStringList u = urls(); return u.isEmpty() ? QString() : u.first(); }

bool RequestsController::start() {
    m_error.clear();
    const bool ok = m_server.start(m_cfg, &m_error);
    if (ok) { tick(); m_timer.start(); }
    emit statusChanged();
    return ok;
}

void RequestsController::stop() {
    m_server.stop();
    m_timer.stop();
    emit statusChanged();
}

void RequestsController::tick() {
    const double xf = m_mixer ? m_mixer->crossfader() : 0.0;
    const double ga = (m_a->playing() ? 1.0 : 0.0) * m_a->volume() * (xf <= 0 ? 1.0 : 1.0 - xf);
    const double gb = (m_b->playing() ? 1.0 : 0.0) * m_b->volume() * (xf >= 0 ? 1.0 : 1.0 + xf);
    DeckController* d = ga >= gb ? m_a : m_b;
    QString t;
    if (std::max(ga, gb) > 0.01 && d->loaded()) t = d->artist().isEmpty() ? d->title() : d->artist() + QStringLiteral(" - ") + d->title();
    m_server.setNowPlaying(t);
}

QVariantList RequestsController::requests() const {
    static const char* names[] = {"pendiente", "aceptada", "tocada", "rechazada"};
    QVariantList out;
    for (const RequestServer::Request& r : m_server.requests()) {
        out << QVariantMap{{"id", r.id}, {"title", r.title}, {"artist", r.artist}, {"by", r.guestName}, {"message", r.message},
                           {"votes", r.votes()}, {"status", int(r.status)}, {"statusName", names[int(r.status)]},
                           {"inLibrary", !r.path.isEmpty()}, {"path", r.path}, {"time", r.time}};
    }
    return out;
}

void RequestsController::accept(int id, int where) {
    const RequestServer::Request* r = m_server.find(id);
    if (!r) return;
    const QString path = r->path;
    if (!path.isEmpty()) {
        switch (where) {
        case 0: m_automix->addNext({path}); break;
        case 1: m_automix->add({path}); break;
        case 2: m_a->load(path); break;
        case 3: m_b->load(path); break;
        default: break;
        }
    }
    m_server.setStatus(id, RequestServer::Status::Accepted);
}

void RequestsController::reject(int id) { m_server.setStatus(id, RequestServer::Status::Rejected); }
void RequestsController::markPlayed(int id) { m_server.setStatus(id, RequestServer::Status::Played); }

} // namespace jx

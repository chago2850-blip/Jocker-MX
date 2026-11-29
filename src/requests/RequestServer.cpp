// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "RequestServer.h"

#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QRegularExpression>
#include <QUrlQuery>
#include <algorithm>

namespace jx {

namespace {
constexpr int kMaxRequestBytes = 16384;
constexpr int kMaxKnown = 5000;
constexpr int kMaxText = 120, kMaxName = 30, kMaxMessage = 140;

QString clean(QString s, int max) {
    s.replace(QRegularExpression(QStringLiteral("[\\x00-\\x1F\\x7F]")), QStringLiteral(" "));
    s = s.simplified();
    if (s.size() > max) s = s.left(max).trimmed();
    return s;
}

QString fold(const QString& s) {   // para comparar textos libres: sin acentos, mayúsculas ni signos («La Bamba – X» = «la bamba - x»)
    const QString n = s.normalized(QString::NormalizationForm_D);
    QString out;
    for (QChar c : n) {
        if (c.category() == QChar::Mark_NonSpacing) continue;
        out += c.isLetterOrNumber() ? c.toLower() : QChar(' ');
    }
    return out.simplified();
}

QString statusName(RequestServer::Status s) {
    switch (s) {
    case RequestServer::Status::Pending: return QStringLiteral("pendiente");
    case RequestServer::Status::Accepted: return QStringLiteral("aceptada");
    case RequestServer::Status::Played: return QStringLiteral("tocada");
    case RequestServer::Status::Rejected: return QStringLiteral("rechazada");
    }
    return {};
}
}

RequestServer::RequestServer() = default;
RequestServer::~RequestServer() { stop(); }

qint64 RequestServer::now() const { return m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch(); }

bool RequestServer::start(const Config& cfg, QString* error) {
    stop();
    m_cfg = cfg;
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, quint16(cfg.port))) {
        if (error) *error = QStringLiteral("No se pudo abrir el puerto %1 (%2)").arg(cfg.port).arg(m_server->errorString());
        delete m_server;
        m_server = nullptr;
        return false;
    }
    connect(m_server, &QTcpServer::newConnection, this, &RequestServer::accept);
    return true;
}

void RequestServer::stop() {
    for (auto it = m_buf.begin(); it != m_buf.end(); ++it) { it.key()->disconnect(this); it.key()->abort(); it.key()->deleteLater(); }
    m_buf.clear();
    if (m_server) { m_server->close(); delete m_server; m_server = nullptr; }
}

bool RequestServer::running() const { return m_server && m_server->isListening(); }
int RequestServer::port() const { return running() ? m_server->serverPort() : 0; }

void RequestServer::setConfig(const Config& cfg) {
    const int port = m_cfg.port;
    m_cfg = cfg;
    if (running()) m_cfg.port = port;
}

void RequestServer::setOpen(bool open) { m_open = open; }

// ------------------------------------------------------------------ lógica
QString RequestServer::submit(const QString& guest, qint64 trackId, const QString& text, const QString& name,
                              const QString& message, int* outId) {
    if (!m_open) return QStringLiteral("El DJ no está recibiendo peticiones en este momento");
    Track t;
    QString freeText;
    if (trackId > 0) {
        auto it = m_known.constFind(trackId);
        if (it == m_known.constEnd()) return QStringLiteral("Esa canción ya no está en la biblioteca");
        t = *it;
    } else {
        if (!m_cfg.allowText) return QStringLiteral("Elige una canción de la lista");
        freeText = clean(text, kMaxText);
        if (freeText.size() < 2) return QStringLiteral("Escribe la canción y el artista");
    }
    // ¿Ya la pidió alguien? Entonces cuenta como voto.
    for (Request& r : m_reqs) {
        if (r.status != Status::Pending && r.status != Status::Accepted) continue;
        const bool same = trackId > 0 ? r.trackId == trackId : (r.trackId == 0 && fold(r.title) == fold(freeText));
        if (!same) continue;
        r.voters.insert(guest);
        if (outId) *outId = r.id;
        emit requestsChanged();
        return {};
    }
    int mine = 0;
    for (const Request& r : m_reqs) if (r.guest == guest && r.status == Status::Pending) ++mine;
    if (mine >= m_cfg.maxPending)
        return QStringLiteral("Ya tienes %1 peticiones esperando; espera a que suene alguna").arg(mine);
    const auto last = m_lastSubmit.constFind(guest);
    if (last != m_lastSubmit.constEnd() && m_cfg.cooldownSec > 0) {
        const qint64 wait = (*last + qint64(m_cfg.cooldownSec) * 1000 - now() + 999) / 1000;
        if (wait > 0) return QStringLiteral("Espera %1 s para pedir otra").arg(wait);
    }
    Request r;
    r.id = m_nextId++;
    r.trackId = trackId > 0 ? trackId : 0;
    r.path = t.path;
    r.title = trackId > 0 ? t.title : freeText;
    r.artist = t.artist;
    r.guestName = clean(name, kMaxName);
    r.message = clean(message, kMaxMessage);
    r.guest = guest;
    r.time = now();
    r.voters.insert(guest);
    m_reqs.append(r);
    m_lastSubmit[guest] = r.time;
    if (outId) *outId = r.id;
    emit requestsChanged();
    emit newRequest(r.id);
    return {};
}

QString RequestServer::vote(const QString& guest, int id) {
    for (Request& r : m_reqs) {
        if (r.id != id) continue;
        if (r.status != Status::Pending && r.status != Status::Accepted) return QStringLiteral("Esa petición ya no está en la lista");
        if (r.voters.contains(guest)) return QStringLiteral("Ya votaste por esta");
        r.voters.insert(guest);
        emit requestsChanged();
        return {};
    }
    return QStringLiteral("No existe esa petición");
}

QList<RequestServer::Request> RequestServer::requests() const {
    QList<Request> out = m_reqs;
    auto rank = [](Status s) { return s == Status::Pending ? 0 : s == Status::Accepted ? 1 : s == Status::Played ? 2 : 3; };
    std::stable_sort(out.begin(), out.end(), [&](const Request& a, const Request& b) {
        if (rank(a.status) != rank(b.status)) return rank(a.status) < rank(b.status);
        if (a.status == Status::Pending && a.votes() != b.votes()) return a.votes() > b.votes();
        if (a.status == Status::Played || a.status == Status::Rejected) return a.time > b.time;
        return a.time < b.time;
    });
    return out;
}

const RequestServer::Request* RequestServer::find(int id) const {
    for (const Request& r : m_reqs) if (r.id == id) return &r;
    return nullptr;
}

bool RequestServer::setStatus(int id, Status s) {
    for (Request& r : m_reqs) {
        if (r.id != id) continue;
        if (r.status == s) return true;
        r.status = s;
        emit requestsChanged();
        return true;
    }
    return false;
}

int RequestServer::markPlayed(const QString& path) {
    if (path.isEmpty()) return 0;
    int n = 0;
    for (Request& r : m_reqs)
        if (r.path == path && (r.status == Status::Pending || r.status == Status::Accepted)) { r.status = Status::Played; ++n; }
    if (n) emit requestsChanged();
    return n;
}

void RequestServer::clearFinished() {
    const auto before = m_reqs.size();
    m_reqs.removeIf([](const Request& r) { return r.status == Status::Played || r.status == Status::Rejected; });
    if (m_reqs.size() != before) emit requestsChanged();
}

void RequestServer::clearAll() {
    if (m_reqs.isEmpty()) return;
    m_reqs.clear();
    m_lastSubmit.clear();
    emit requestsChanged();
}

int RequestServer::pendingCount() const {
    return int(std::count_if(m_reqs.begin(), m_reqs.end(), [](const Request& r) { return r.status == Status::Pending; }));
}

int RequestServer::queuePosition(int id) const {
    int pos = 0;
    for (const Request& r : requests()) {
        if (r.status != Status::Pending && r.status != Status::Accepted) continue;
        ++pos;
        if (r.id == id) return pos;
    }
    return 0;
}

// ------------------------------------------------------------------ HTTP
void RequestServer::accept() {
    while (QTcpSocket* s = m_server->nextPendingConnection()) {
        m_buf.insert(s, {});
        connect(s, &QTcpSocket::readyRead, this, [this, s]() { onRead(s); });
        connect(s, &QTcpSocket::disconnected, this, [this, s]() { m_buf.remove(s); s->deleteLater(); });
    }
}

void RequestServer::onRead(QTcpSocket* s) {
    auto it = m_buf.find(s);
    if (it == m_buf.end()) { s->readAll(); return; }
    QByteArray& buf = *it;
    buf += s->readAll();
    if (buf.size() > kMaxRequestBytes) { m_buf.erase(it); s->abort(); s->deleteLater(); return; }
    const int end = buf.indexOf("\r\n\r\n");
    if (end < 0) return;
    const QList<QByteArray> lines = buf.left(end).split('\n');
    const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
    QHash<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        const int c = lines[i].indexOf(':');
        if (c > 0) headers.insert(lines[i].left(c).trimmed().toLower(), lines[i].mid(c + 1).trimmed());
    }
    const qint64 len = headers.value("content-length").toLongLong();
    if (len < 0 || len > kMaxRequestBytes) { m_buf.erase(it); s->abort(); s->deleteLater(); return; }
    if (buf.size() < end + 4 + len) return;   // falta el cuerpo
    const QByteArray body = buf.mid(end + 4, len);
    const QByteArray reply = handle(first.value(0), first.value(1), headers, body, s->peerAddress().toString());
    m_buf.erase(it);
    s->write(reply);
    s->disconnectFromHost();
}

QByteArray RequestServer::handle(const QByteArray& method, const QByteArray& target, const QHash<QByteArray, QByteArray>& headers,
                                 const QByteArray& body, const QString& peer) {
    const bool head = method == "HEAD";
    auto reply = [&](const QByteArray& status, const QByteArray& type, const QByteArray& content) {
        QByteArray r = "HTTP/1.0 " + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(content.size()) +
                       "\r\nCache-Control: no-cache, no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n";
        if (!head) r += content;
        return r;
    };
    auto json = [&](const QJsonObject& o, const QByteArray& status = "200 OK") {
        return reply(status, "application/json; charset=utf-8", QJsonDocument(o).toJson(QJsonDocument::Compact));
    };
    const int q = target.indexOf('?');
    const QByteArray path = q >= 0 ? target.left(q) : target;
    const QUrlQuery query(QString::fromUtf8(q >= 0 ? target.mid(q + 1) : QByteArray()));
    // Invitado: código del navegador (sólo letras, números y guiones) o la IP
    QString guest = QString::fromLatin1(headers.value("x-guest")).left(64);
    if (guest.isEmpty() || guest.contains(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]")))) guest = QStringLiteral("ip:") + peer;

    if (method == "GET" || head) {
        if (path == "/" || path == "/index.html") return reply("200 OK", "text/html; charset=utf-8", pageHtml(m_cfg.name));
        if (path == "/logo.png") {
            QFile f(QStringLiteral(":/JockerMX/resources/icon-256.png"));
            if (f.open(QIODevice::ReadOnly)) return reply("200 OK", "image/png", f.readAll());
            return reply("404 Not Found", "text/plain; charset=utf-8", "No encontrado");
        }
        if (path == "/api/status")
            return json({{"name", m_cfg.name}, {"open", m_open}, {"now", m_now}, {"allowText", m_cfg.allowText},
                         {"maxPending", m_cfg.maxPending}});
        if (path == "/api/search") {
            const QString text = clean(query.queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded), 80);
            QJsonArray arr;
            if (m_search) {
                for (const Track& t : m_search(text, 40)) {
                    if (t.id <= 0) continue;
                    if (m_known.size() > kMaxKnown) m_known.clear();
                    m_known.insert(t.id, t);
                    arr.append(QJsonObject{{"id", QString::number(t.id)}, {"title", t.title}, {"artist", t.artist},
                                           {"duration", int(t.duration)}, {"bpm", int(t.bpm + 0.5)}});
                }
            }
            return json({{"results", arr}});
        }
        if (path == "/api/queue") {
            QJsonArray arr;
            int played = 0;
            for (const Request& r : requests()) {
                if (r.status == Status::Rejected) continue;
                if (r.status == Status::Played && ++played > 5) continue;
                arr.append(QJsonObject{{"id", r.id}, {"title", r.title}, {"artist", r.artist}, {"by", r.guestName},
                                       {"votes", r.votes()}, {"status", statusName(r.status)},
                                       {"voted", r.voters.contains(guest)}, {"mine", r.guest == guest}});
            }
            // Las rechazadas sólo las ve quien las pidió
            for (const Request& r : m_reqs)
                if (r.status == Status::Rejected && r.guest == guest)
                    arr.append(QJsonObject{{"id", r.id}, {"title", r.title}, {"artist", r.artist}, {"by", r.guestName},
                                           {"votes", r.votes()}, {"status", statusName(r.status)}, {"voted", true}, {"mine", true}});
            return json({{"open", m_open}, {"now", m_now}, {"requests", arr}});
        }
        return reply("404 Not Found", "text/plain; charset=utf-8", "No encontrado");
    }
    if (method == "POST") {
        QJsonParseError pe{};
        const QJsonObject o = QJsonDocument::fromJson(body, &pe).object();
        if (pe.error != QJsonParseError::NoError) return json({{"ok", false}, {"error", "Datos no válidos"}}, "400 Bad Request");
        if (path == "/api/request") {
            int id = 0;
            const QString err = submit(guest, o.value("track").toVariant().toLongLong(), o.value("text").toString(),
                                       o.value("name").toString(), o.value("message").toString(), &id);
            if (!err.isEmpty()) return json({{"ok", false}, {"error", err}});
            return json({{"ok", true}, {"id", id}, {"position", queuePosition(id)}});
        }
        if (path == "/api/vote") {
            const QString err = vote(guest, o.value("id").toInt());
            return json(err.isEmpty() ? QJsonObject{{"ok", true}} : QJsonObject{{"ok", false}, {"error", err}});
        }
        return reply("404 Not Found", "text/plain; charset=utf-8", "No encontrado");
    }
    return reply("405 Method Not Allowed", "text/plain; charset=utf-8", "Método no permitido");
}

QByteArray RequestServer::pageHtml(const QString& name) {
    const QString n = name.toHtmlEscaped();
    QString html = QStringLiteral(R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%1</title>
<style>
  :root { color-scheme: dark; --gold:#f5b942; --mag:#ff2d8c; --cyan:#3fe0ff; --green:#55e08a; --red:#ff4d5e;
          --panel:#1c1230; --border:#3a2c5c; --dim:#a9a4cc; }
  * { box-sizing:border-box; }
  html { background:#0d0818; }
  body { margin:0; min-height:100vh; background: radial-gradient(circle at 50% 0%, #2a1648, #0d0818 70%) no-repeat; color:#f2f0ff;
         font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
  main { max-width:560px; margin:0 auto; padding:16px 16px 40px; }
  header { display:flex; align-items:center; gap:12px; margin-bottom:10px; }
  header img { width:52px; height:52px; border-radius:14px; }
  h1 { font-size:1.35rem; margin:0; color:var(--gold); }
  .now { color:var(--dim); font-size:.9rem; min-height:1.2em; }
  .closed { display:none; padding:10px 12px; border-radius:12px; border:1px solid var(--red); color:var(--red); margin:8px 0; }
  h2 { font-size:.8rem; letter-spacing:.12em; color:var(--dim); margin:20px 0 8px; }
  input { width:100%; padding:13px 14px; font-size:1rem; border-radius:12px; border:1px solid var(--border); background:#120b20; color:#fff; }
  input:focus { outline:2px solid var(--mag); }
  .row { display:flex; gap:8px; margin-top:8px; }
  .item { display:flex; align-items:center; gap:10px; padding:10px 12px; border-radius:12px; background:var(--panel);
          border:1px solid var(--border); margin-bottom:8px; }
  .item .t { flex:1; min-width:0; }
  .item .t b { display:block; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
  .item .t span { color:var(--dim); font-size:.85rem; }
  .mine { border-color:var(--gold); }
  button { border:0; border-radius:10px; padding:10px 14px; font-size:.95rem; font-weight:700; cursor:pointer;
           background:var(--mag); color:#fff; white-space:nowrap; }
  button.ghost { background:transparent; border:1px solid var(--border); color:#fff; }
  button.voted { background:transparent; border:1px solid var(--mag); color:var(--mag); }
  button:disabled { opacity:.5; }
  .tag { font-size:.72rem; font-weight:700; padding:2px 8px; border-radius:8px; border:1px solid; }
  .aceptada { color:var(--green); } .tocada { color:var(--cyan); } .rechazada { color:var(--red); } .pendiente { color:var(--gold); }
  .toast { position:fixed; left:50%; bottom:20px; transform:translateX(-50%); max-width:90%; padding:12px 16px; border-radius:12px;
           background:#24183c; border:1px solid var(--gold); display:none; }
  .empty { color:var(--dim); font-size:.9rem; padding:6px 2px; }
  footer { margin-top:24px; color:#6f6a92; font-size:.8rem; text-align:center; }
</style></head><body><main>
<header><img src="/logo.png" alt=""><div><h1>%1</h1><div class="now" id="now"></div></div></header>
<div class="closed" id="closed" data-t>El DJ pausó las peticiones por ahora. Puedes votar por las que ya están en la lista.</div>
<h2 data-t>TU NOMBRE (OPCIONAL)</h2>
<input id="name" maxlength="30" data-tp placeholder="Para que el DJ sepa quién pidió" autocomplete="nickname">
<h2 data-t>BUSCA TU CANCIÓN</h2>
<input id="q" type="search" data-tp placeholder="Título o artista" autocomplete="off">
<div id="results"></div>
<div id="free" style="display:none">
  <h2 data-t>¿NO ESTÁ? ESCRÍBELA</h2>
  <div class="row"><input id="text" maxlength="120" data-tp placeholder="Canción – artista"><button id="sendText" data-t>Pedir</button></div>
</div>
<h2 data-t>LA LISTA</h2>
<div id="queue"><div class="empty" data-t>Todavía nadie ha pedido nada. ¡Sé el primero!</div></div>
<footer data-t>Pide-MX · Hecho con Jocker-MX · software libre</footer>
</main><div class="toast" id="toast"></div>
<script>
// Idioma: el del teléfono de cada invitado (español o inglés); ?lang=en / ?lang=es lo fuerza
const LANG = (new URLSearchParams(location.search).get('lang') || navigator.language || 'es').toLowerCase().startsWith('es') ? 'es' : 'en';
const EN = {
  'El DJ pausó las peticiones por ahora. Puedes votar por las que ya están en la lista.': 'The DJ has paused requests for now. You can still vote for the ones already on the list.',
  'TU NOMBRE (OPCIONAL)': 'YOUR NAME (OPTIONAL)', 'Para que el DJ sepa quién pidió': 'So the DJ knows who asked',
  'BUSCA TU CANCIÓN': 'FIND YOUR SONG', 'Título o artista': 'Title or artist', '¿NO ESTÁ? ESCRÍBELA': 'NOT THERE? TYPE IT',
  'Canción – artista': 'Song – artist', 'Pedir': 'Request', 'LA LISTA': 'THE LIST',
  'Todavía nadie ha pedido nada. ¡Sé el primero!': 'Nobody has requested anything yet. Be the first!',
  'Pide-MX · Hecho con Jocker-MX · software libre': 'Pide-MX · Made with Jocker-MX · free software',
  'Sin conexión con el DJ': 'No connection to the DJ', 'No se pudo enviar': 'Could not send',
  'No la encontramos en la música del DJ.': "We couldn't find it in the DJ's music.", '(sin título)': '(untitled)',
  'Escribe la canción y el artista': 'Type the song and the artist', '♪ Suena: ': '♪ Now playing: ', 'pidió ': 'requested by ',
  'pendiente': 'pending', 'aceptada': 'accepted', 'tocada': 'played', 'rechazada': 'declined',
  'El DJ no está recibiendo peticiones en este momento': "The DJ isn't taking requests right now",
  'Esa canción ya no está en la biblioteca': 'That song is no longer in the library', 'Elige una canción de la lista': 'Pick a song from the list',
  'Esa petición ya no está en la lista': 'That request is no longer on the list', 'Ya votaste por esta': 'You already voted for this one',
  'No existe esa petición': "That request doesn't exist",
};
const EN_RE = [
  [/^¡Listo! Tu canción va en el lugar (\d+) de la lista$/, 'Done! Your song is number $1 on the list'],
  [/^Ya tienes (\d+) peticiones esperando; espera a que suene alguna$/, 'You already have $1 requests waiting; wait until one plays'],
  [/^Espera (\d+) s para pedir otra$/, 'Wait $1 s before requesting another'],
];
function t(s) {
  if (LANG === 'es' || !s) return s;
  if (EN[s]) return EN[s];
  for (const [re, out] of EN_RE) if (re.test(s)) return s.replace(re, out);
  return s;
}
document.documentElement.lang = LANG;
document.querySelectorAll('[data-t]').forEach(e => e.textContent = t(e.textContent));
if (LANG === 'en' && document.querySelector('h1').textContent === 'Pide tu canción') {   // el nombre de fábrica
  document.querySelector('h1').textContent = document.title = 'Request your song';
}
document.querySelectorAll('[data-tp]').forEach(e => e.placeholder = t(e.placeholder));
const $ = (id) => document.getElementById(id);
let guest = '';
try { guest = localStorage.getItem('jxGuest') || ''; } catch (e) {}
if (!/^[A-Za-z0-9_-]{8,64}$/.test(guest)) {
  guest = Array.from(crypto.getRandomValues(new Uint8Array(12)), b => b.toString(16).padStart(2, '0')).join('');
  try { localStorage.setItem('jxGuest', guest); } catch (e) {}
}
try { $('name').value = localStorage.getItem('jxName') || ''; } catch (e) {}
$('name').addEventListener('change', () => { try { localStorage.setItem('jxName', $('name').value); } catch (e) {} });
const H = { 'X-Guest': guest, 'Content-Type': 'application/json' };
function toast(msg) { const b = $('toast'); b.textContent = t(msg); b.style.display = 'block'; clearTimeout(toast.h); toast.h = setTimeout(() => b.style.display = 'none', 3500); }
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; }
function fmt(s) { return s > 0 ? Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0') : ''; }
async function post(url, data) {
  try { const r = await fetch(url, { method: 'POST', headers: H, body: JSON.stringify(data) }); return await r.json(); }
  catch (e) { return { ok: false, error: 'Sin conexión con el DJ' }; }
}
async function ask(data) {
  data.name = $('name').value;
  const r = await post('/api/request', data);
  if (r.ok) { toast('¡Listo! Tu canción va en el lugar ' + r.position + ' de la lista'); loadQueue(); return true; }
  toast(r.error || 'No se pudo enviar'); return false;
}
let timer = 0;
$('q').addEventListener('input', () => { clearTimeout(timer); timer = setTimeout(search, 250); });
async function search() {
  const box = $('results'); const q = $('q').value.trim();
  if (q.length < 2) { box.replaceChildren(); return; }
  let r; try { r = await (await fetch('/api/search?q=' + encodeURIComponent(q), { headers: H })).json(); } catch (e) { return; }
  box.replaceChildren();
  if (!r.results.length) { box.append(el('div', 'empty', t('No la encontramos en la música del DJ.'))); return; }
  for (const tr of r.results) {
    const it = el('div', 'item'); const tx = el('div', 't');
    tx.append(el('b', '', tr.title || t('(sin título)')), el('span', '', [tr.artist, fmt(tr.duration)].filter(Boolean).join(' · ')));
    const b = el('button', '', t('Pedir'));
    b.onclick = async () => { b.disabled = true; if (await ask({ track: tr.id })) { $('q').value = ''; box.replaceChildren(); } b.disabled = false; };
    it.append(tx, b); box.append(it);
  }
}
$('sendText').onclick = async () => { const v = $('text').value.trim(); if (v.length < 2) return toast('Escribe la canción y el artista');
  if (await ask({ text: v })) $('text').value = ''; };
async function loadQueue() {
  let r; try { r = await (await fetch('/api/queue', { headers: H })).json(); } catch (e) { return; }
  $('now').textContent = r.now ? t('♪ Suena: ') + r.now : '';
  $('closed').style.display = r.open ? 'none' : 'block';
  const box = $('queue'); box.replaceChildren();
  if (!r.requests.length) { box.append(el('div', 'empty', t('Todavía nadie ha pedido nada. ¡Sé el primero!'))); return; }
  for (const q of r.requests) {
    const it = el('div', 'item' + (q.mine ? ' mine' : '')); const tx = el('div', 't');
    tx.append(el('b', '', q.title), el('span', '', [q.artist, q.by ? t('pidió ') + q.by : ''].filter(Boolean).join(' · ')));
    it.append(tx, el('span', 'tag ' + q.status, t(q.status)));
    const live = q.status === 'pendiente' || q.status === 'aceptada';
    const v = el('button', q.voted ? 'voted' : 'ghost', '♥ ' + q.votes);
    v.disabled = q.voted || !live;
    v.onclick = async () => { const x = await post('/api/vote', { id: q.id }); if (!x.ok) toast(x.error); loadQueue(); };
    it.append(v); box.append(it);
  }
}
(async () => { try { const s = await (await fetch('/api/status')).json(); $('free').style.display = s.allowText ? 'block' : 'none'; } catch (e) {} })();
loadQueue(); setInterval(loadQueue, 5000);
</script></body></html>)HTML").arg(n);
    return html.toUtf8();
}

} // namespace jx

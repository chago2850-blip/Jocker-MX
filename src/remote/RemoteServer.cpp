// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "RemoteServer.h"

#include <QDateTime>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <algorithm>

namespace jx {

namespace {
constexpr int kMaxRequestBytes = 8192;
constexpr int kMaxFailures = 5;
constexpr qint64 kLockoutMs = 60000;
}

RemoteServer::RemoteServer() { m_pin = randomPin(); }
RemoteServer::~RemoteServer() { stop(); }

QString RemoteServer::randomPin() { return QString::number(QRandomGenerator::system()->bounded(1000, 10000)); }

qint64 RemoteServer::now() const { return m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch(); }

bool RemoteServer::start(int port, QString* error) {
    stop();
    m_server = new QTcpServer(this);
    if (!m_server->listen(QHostAddress::Any, quint16(port))) {
        if (error) *error = tr("No se pudo abrir el puerto %1 (%2)").arg(port).arg(m_server->errorString());
        delete m_server;
        m_server = nullptr;
        return false;
    }
    connect(m_server, &QTcpServer::newConnection, this, &RemoteServer::accept);
    return true;
}

void RemoteServer::stop() {
    for (auto it = m_buf.begin(); it != m_buf.end(); ++it) { it.key()->disconnect(this); it.key()->abort(); it.key()->deleteLater(); }
    m_buf.clear();
    if (m_server) { m_server->close(); delete m_server; m_server = nullptr; }
    m_seen.clear();
}

bool RemoteServer::running() const { return m_server && m_server->isListening(); }
int RemoteServer::port() const { return running() ? m_server->serverPort() : 0; }

int RemoteServer::clients() const {
    int n = 0;
    const qint64 t = now();
    for (qint64 v : m_seen) if (t - v < 10000) ++n;
    return n;
}

void RemoteServer::accept() {
    while (QTcpSocket* s = m_server->nextPendingConnection()) {
        m_buf.insert(s, {});
        connect(s, &QTcpSocket::readyRead, this, [this, s]() { onRead(s); });
        connect(s, &QTcpSocket::disconnected, this, [this, s]() { m_buf.remove(s); s->deleteLater(); });
    }
}

void RemoteServer::onRead(QTcpSocket* s) {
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
    if (buf.size() < end + 4 + len) return;
    const QByteArray body = buf.mid(end + 4, len);
    const QByteArray reply = handle(first.value(0), first.value(1), headers, body, s->peerAddress().toString());
    m_buf.erase(it);
    s->write(reply);
    s->disconnectFromHost();
}

QByteArray RemoteServer::handle(const QByteArray& method, const QByteArray& target, const QHash<QByteArray, QByteArray>& headers,
                                const QByteArray& body, const QString& peer) {
    auto reply = [&](const QByteArray& status, const QByteArray& type, const QByteArray& content) {
        return "HTTP/1.0 " + status + "\r\nContent-Type: " + type + "\r\nContent-Length: " + QByteArray::number(content.size()) +
               "\r\nCache-Control: no-cache, no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n" +
               (method == "HEAD" ? QByteArray() : content);
    };
    auto json = [&](const QJsonObject& o, const QByteArray& status = "200 OK") {
        return reply(status, "application/json; charset=utf-8", QJsonDocument(o).toJson(QJsonDocument::Compact));
    };
    const int q = target.indexOf('?');
    const QByteArray path = q >= 0 ? target.left(q) : target;

    if ((method == "GET" || method == "HEAD") && (path == "/" || path == "/index.html"))
        return reply("200 OK", "text/html; charset=utf-8", pageHtml());
    if (method == "GET" && path == "/logo.png") {
        QFile f(QStringLiteral(":/JockerMX/resources/icon-256.png"));
        if (f.open(QIODevice::ReadOnly)) return reply("200 OK", "image/png", f.readAll());
        return reply("404 Not Found", "text/plain; charset=utf-8", "No encontrado");
    }
    if (!path.startsWith("/api/")) return reply("404 Not Found", "text/plain; charset=utf-8", "No encontrado");

    // PIN (con espera tras varios intentos fallidos)
    QList<qint64>& fails = m_failures[peer];
    const qint64 t = now();
    fails.erase(std::remove_if(fails.begin(), fails.end(), [&](qint64 v) { return t - v > kLockoutMs; }), fails.end());
    if (fails.size() >= kMaxFailures) return json({{"ok", false}, {"error", tr("Demasiados intentos; espera un minuto")}}, "429 Too Many Requests");
    if (QString::fromLatin1(headers.value("x-pin")) != m_pin) {
        fails << t;
        return json({{"ok", false}, {"error", tr("PIN incorrecto")}}, "401 Unauthorized");
    }
    fails.clear();

    if (method == "GET" && path == "/api/state") {
        const bool isNew = !m_seen.contains(peer) || t - m_seen.value(peer) >= 10000;
        m_seen[peer] = t;
        if (isNew) emit clientsChanged();
        QJsonObject o = m_state ? m_state() : QJsonObject();
        o["ok"] = true;
        return json(o);
    }
    if (method == "POST" && path == "/api/cmd") {
        QJsonParseError pe{};
        const QJsonObject o = QJsonDocument::fromJson(body, &pe).object();
        if (pe.error != QJsonParseError::NoError || o.value("cmd").toString().isEmpty())
            return json({{"ok", false}, {"error", tr("Datos no válidos")}}, "400 Bad Request");
        const QString err = m_command ? m_command(o) : tr("Sin control");
        emit commandReceived(o.value("cmd").toString());
        return json(err.isEmpty() ? QJsonObject{{"ok", true}} : QJsonObject{{"ok", false}, {"error", err}});
    }
    return reply("405 Method Not Allowed", "text/plain; charset=utf-8", "Método no permitido");
}

QByteArray RemoteServer::pageHtml() {
    return QByteArrayLiteral(R"HTML(<!doctype html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#0d0f14"><title>Jocker-MX · Control</title>
<link rel="icon" href="/logo.png">
<style>
:root{--bg:#0d0f14;--panel:#171a22;--panel2:#20242f;--border:#2c3240;--text:#eef1f7;--faint:#8b93a7;--gold:#f5c542;--cyan:#3cc8ff;--magenta:#ff4fa3;--green:#50e678;--red:#ff4646}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;background:var(--bg);color:var(--text);font:15px/1.3 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;user-select:none;-webkit-user-select:none}
header{display:flex;align-items:center;gap:10px;padding:10px 16px;border-bottom:1px solid var(--border)}
header img{width:30px;height:30px}header b{color:var(--gold);letter-spacing:1px}
#conn{margin-left:auto;font-size:12px;color:var(--faint)}
main{padding:12px 16px 24px;display:grid;gap:12px;grid-template-columns:1fr}
@media(min-width:720px){main{grid-template-columns:1fr 1fr}.wide{grid-column:1/-1}}
.card{background:var(--panel);border:1px solid var(--border);border-radius:14px;padding:12px}
.deck h2{margin:0;font-size:13px;letter-spacing:2px;color:var(--faint)}
.deck.a h2 span{color:var(--cyan)}.deck.b h2 span{color:var(--magenta)}
.title{font-weight:700;font-size:17px;margin-top:4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.artist{color:var(--faint);font-size:13px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-height:17px}
.meta{display:flex;gap:12px;font-size:12px;color:var(--faint);margin:6px 0}
.bar{height:6px;background:var(--panel2);border-radius:3px;overflow:hidden;margin:6px 0 10px}.bar i{display:block;height:100%;width:0;background:var(--gold)}
.row{display:flex;gap:8px;margin-top:8px}.row>*{flex:1}
button{background:var(--panel2);color:var(--text);border:1px solid var(--border);border-radius:10px;padding:12px 4px;font:700 14px system-ui,sans-serif;min-height:46px;touch-action:manipulation}
button:active{transform:scale(.97)}
button.on{background:var(--gold);color:#111;border-color:var(--gold)}
button.play.on{background:var(--green);border-color:var(--green)}
button.rec.on{background:var(--red);border-color:var(--red);color:#fff}
label{display:block;font-size:11px;letter-spacing:1px;color:var(--faint);margin-top:10px}
input[type=range]{width:100%;height:36px;accent-color:var(--gold)}
.pads{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin-top:8px}
#login{position:fixed;inset:0;background:var(--bg);display:none;flex-direction:column;align-items:center;justify-content:center;gap:14px;padding:24px;text-align:center}
#login input{font-size:28px;letter-spacing:10px;width:180px;text-align:center;padding:10px;border-radius:12px;border:1px solid var(--gold);background:var(--panel);color:var(--text)}
#err{color:var(--red);min-height:20px}
.next{font-size:13px;color:var(--faint);margin-top:6px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
</style></head><body>
<header><img src="/logo.png" alt=""><b>JOCKER-MX</b><span id="conn">…</span></header>
<main>
 <section class="card deck a" data-d="0"></section>
 <section class="card deck b" data-d="1"></section>
 <section class="card wide">
  <label data-t="xfader">CROSSFADER</label><input id="xf" type="range" min="-1" max="1" step="0.01">
  <label data-t="master">MASTER</label><input id="master" type="range" min="0" max="1" step="0.01">
  <div class="row"><button id="automix" data-t="automix">AUTOMIX</button><button id="mixnow" data-t="mixnow">MEZCLAR YA</button><button id="skip" data-t="skip">SALTAR</button><button id="rec" class="rec">REC</button></div>
  <div class="next" id="next"></div>
 </section>
 <section class="card wide"><label data-t="sampler">SAMPLER</label><div class="pads" id="pads"></div></section>
</main>
<div id="login"><img src="/logo.png" width="72" alt=""><div data-t="pinask">Escribe el PIN que aparece en Jocker-MX</div>
<input id="pin" inputmode="numeric" maxlength="4" autocomplete="off"><button id="go" style="width:180px" data-t="enter">ENTRAR</button><div id="err"></div></div>
<script>
const EN=(navigator.language||'').toLowerCase().startsWith('en');
const T=EN?{xfader:'CROSSFADER',master:'MASTER',automix:'AUTOMIX',mixnow:'MIX NOW',skip:'SKIP',sampler:'SAMPLER',pinask:'Type the PIN shown in Jocker-MX',enter:'ENTER',vol:'VOLUME',pitch:'TEMPO',live:'Connected',lost:'No connection',empty:'Empty',next:'Next: '}
:{xfader:'CROSSFADER',master:'MASTER',automix:'AUTOMIX',mixnow:'MEZCLAR YA',skip:'SALTAR',sampler:'SAMPLER',pinask:'Escribe el PIN que aparece en Jocker-MX',enter:'ENTRAR',vol:'VOLUMEN',pitch:'TEMPO',live:'Conectado',lost:'Sin conexión',empty:'Vacío',next:'Sigue: '};
document.querySelectorAll('[data-t]').forEach(e=>{if(T[e.dataset.t])e.textContent=T[e.dataset.t]});
const qs=new URLSearchParams(location.search);let pin=qs.get('pin')||localStorage.getItem('jxpin')||'';
if(qs.get('pin')){localStorage.setItem('jxpin',pin);history.replaceState(null,'','/')}
const $=id=>document.getElementById(id);
function deckHtml(d){return `<h2>DECK <span>${'AB'[d]}</span></h2><div class="title" id="t${d}"></div><div class="artist" id="ar${d}"></div>
<div class="meta"><span id="bpm${d}"></span><span id="key${d}"></span><span id="time${d}"></span></div><div class="bar"><i id="pr${d}"></i></div>
<div class="row"><button id="cue${d}">CUE</button><button class="play" id="play${d}">▶︎ ❚❚</button><button id="sync${d}">SYNC</button></div>
<div class="pads">${[1,2,3,4].map(i=>`<button id="hc${d}_${i}">${i}</button>`).join('')}</div>
<div class="row"><button id="lp${d}">LOOP 4</button><button id="jb${d}">◀ 4</button><button id="jf${d}">4 ▶</button></div>
<label>${T.vol}</label><input id="vol${d}" type="range" min="0" max="1" step="0.01">
<label>${T.pitch} <span id="pp${d}"></span></label><input id="pitch${d}" type="range" min="-1" max="1" step="0.01">`}
document.querySelectorAll('.deck').forEach(s=>s.innerHTML=deckHtml(+s.dataset.d));
$('pads').innerHTML=[0,1,2,3,4,5,6,7].map(i=>`<button id="sp${i}">${i+1}</button>`).join('');
async function api(path,body){const r=await fetch(path,{method:body?'POST':'GET',headers:{'X-Pin':pin,'Content-Type':'application/json'},body:body?JSON.stringify(body):undefined});
 if(r.status===401||r.status===429){const j=await r.json().catch(()=>({}));showLogin(j.error||'');throw 0}return r.json()}
function cmd(c,deck,value){return api('/api/cmd',{cmd:c,deck:deck,value:value}).catch(()=>{})}
function showLogin(e){$('login').style.display='flex';$('err').textContent=e||''}
$('go').onclick=()=>{pin=$('pin').value.trim();localStorage.setItem('jxpin',pin);$('login').style.display='none';poll()};
$('pin').addEventListener('keydown',e=>{if(e.key==='Enter')$('go').click()});
function tap(id,fn){const e=$(id);e.addEventListener('click',fn)}
function hold(id,down,up){const e=$(id);e.addEventListener('pointerdown',ev=>{ev.preventDefault();down()});['pointerup','pointercancel','pointerleave'].forEach(t=>e.addEventListener(t,()=>{if(e._d){e._d=0;up()}}));e.addEventListener('pointerdown',()=>e._d=1)}
let dragging={};function slider(id,c,deck){const e=$(id);let last=0,timer=null;e.addEventListener('input',()=>{dragging[id]=Date.now();const now=Date.now();clearTimeout(timer);
 if(now-last>60){last=now;cmd(c,deck,+e.value)}else timer=setTimeout(()=>cmd(c,deck,+e.value),70)})}
for(const d of [0,1]){hold('cue'+d,()=>cmd('cuedown',d),()=>cmd('cueup',d));tap('play'+d,()=>cmd('play',d));tap('sync'+d,()=>cmd('sync',d));
 for(const i of [1,2,3,4])tap(`hc${d}_${i}`,()=>cmd('hotcue',d,i-1));tap('lp'+d,()=>cmd('loop',d,4));tap('jb'+d,()=>cmd('jump',d,-4));tap('jf'+d,()=>cmd('jump',d,4));
 slider('vol'+d,'volume',d);slider('pitch'+d,'pitch',d)}
slider('xf','crossfader');slider('master','master');
tap('automix',()=>cmd('automix'));tap('mixnow',()=>cmd('mixnow'));tap('skip',()=>cmd('skip'));tap('rec',()=>cmd('rec'));
for(let i=0;i<8;i++)hold('sp'+i,()=>cmd('samplerdown',undefined,i),()=>cmd('samplerup',undefined,i));
function fmt(s){s=Math.max(0,Math.round(s));return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
function setSlider(id,v){if(Date.now()-(dragging[id]||0)>800&&v!==undefined)$(id).value=v}
async function poll(){try{const s=await api('/api/state');$('conn').textContent=T.live;$('conn').style.color='var(--green)';
 (s.decks||[]).forEach((k,d)=>{if(d>1)return;$('t'+d).textContent=k.title||T.empty;$('ar'+d).textContent=k.artist||'';
  $('bpm'+d).textContent=k.bpm?k.bpm.toFixed(1)+' BPM':'';$('key'+d).textContent=k.key||'';$('time'+d).textContent=k.duration?'-'+fmt(k.duration-k.position):'';
  $('pr'+d).style.width=(k.duration?100*k.position/k.duration:0)+'%';$('play'+d).classList.toggle('on',!!k.playing);$('sync'+d).classList.toggle('on',!!k.syncLock);
  $('lp'+d).classList.toggle('on',!!k.loop);(k.hotCues||[]).forEach((h,i)=>{const b=$(`hc${d}_${i+1}`);if(b){b.classList.toggle('on',h>=0);b.textContent=(k.hotNames&&k.hotNames[i])||(i+1)}});
  setSlider('vol'+d,k.volume);setSlider('pitch'+d,k.pitch);$('pp'+d).textContent=(k.pitchPercent>=0?'+':'')+(k.pitchPercent||0).toFixed(1)+'%'});
 setSlider('xf',s.crossfader);setSlider('master',s.master);$('automix').classList.toggle('on',!!s.automix);$('rec').classList.toggle('on',!!s.recording);
 $('next').textContent=s.next?T.next+s.next:'';(s.sampler||[]).forEach((p,i)=>{const b=$('sp'+i);if(b){b.classList.toggle('on',!!p.playing);b.textContent=p.name||(i+1)}});
}catch(e){if(e!==0){$('conn').textContent=T.lost;$('conn').style.color='var(--red)'}}}
if(!pin)showLogin('');poll();setInterval(()=>{if($('login').style.display!=='flex')poll()},700);
</script></body></html>)HTML");
}

} // namespace jx

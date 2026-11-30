// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MidiManager.h"
#include "app/AutomixController.h"
#include "app/SandboxController.h"

#include "app/DeckController.h"
#include "app/Mixer.h"
#include "app/RecordingController.h"
#include "app/SamplerController.h"

#include "RtMidi.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDebug>
#include <algorithm>
#include <cmath>

namespace jx {

struct MidiManager::Input {
    std::unique_ptr<RtMidiIn> in;
    QString name;
};

namespace {
struct ActionDef { const char* id; const char* label; };
// Acciones por deck (prefijo "A." / "B.")
// «hotcue1..8» siguen la página de pads (1-8 o 9-16); «hotcue9..16» siempre son esos
int hotSlot(const DeckController* d, const QString& a) {
    const int n = a.mid(6).toInt();
    return n <= 8 ? d->hotCuePage() * 8 + n - 1 : n - 1;
}

const ActionDef kDeckActions[] = {
    {"play", "Play / pausa"}, {"cue", "Cue"}, {"sync", "Sync"}, {"synclock", "Sync permanente (LOCK)"},
    {"keylock", "Key lock"}, {"quantize", "Cuantizar"}, {"pfl", "Audífonos (PFL)"},
    {"jog", "Plato (jog, relativo)"}, {"jogtouch", "Toque del plato (scratch)"},
    {"pitch", "Fader de pitch"}, {"nudgeminus", "Empujón −"}, {"nudgeplus", "Empujón +"},
    {"volume", "Fader de canal"}, {"gain", "Gain"}, {"eqhigh", "EQ agudos"}, {"eqmid", "EQ medios"},
    {"eqlow", "EQ graves"}, {"filter", "Filtro"},
    {"hotcue1", "Hot cue 1"}, {"hotcue2", "Hot cue 2"}, {"hotcue3", "Hot cue 3"}, {"hotcue4", "Hot cue 4"},
    {"hotcue5", "Hot cue 5"}, {"hotcue6", "Hot cue 6"}, {"hotcue7", "Hot cue 7"}, {"hotcue8", "Hot cue 8"},
    {"hotcue9", "Hot cue 9"}, {"hotcue10", "Hot cue 10"}, {"hotcue11", "Hot cue 11"}, {"hotcue12", "Hot cue 12"},
    {"hotcue13", "Hot cue 13"}, {"hotcue14", "Hot cue 14"}, {"hotcue15", "Hot cue 15"}, {"hotcue16", "Hot cue 16"},
    {"hotcuepage", "Pads: hot cues 1-8 / 9-16"}, {"saveloop", "Guardar el loop activo"},
    {"loop1", "Loop 1 beat"}, {"loop2", "Loop 2 beats"}, {"loop4", "Loop 4 beats"}, {"loop8", "Loop 8 beats"},
    {"loophalve", "Loop ÷2"}, {"loopdouble", "Loop ×2"}, {"loopexit", "Salir del loop"},
    {"jumpback", "Saltar 4 beats atrás"}, {"jumpfwd", "Saltar 4 beats adelante"},
    {"fx1", "Efecto: eco"}, {"fx2", "Efecto: reverb"}, {"fx3", "Efecto: flanger"}, {"fx4", "Efecto: phaser"},
    {"fx5", "Efecto: crush"}, {"fx6", "Efecto: gate"}, {"fxwet", "Cantidad del efecto"},
    {"stem1", "Stem: voz"}, {"stem2", "Stem: batería (sin bombo)"}, {"stem3", "Stem: bajo"}, {"stem4", "Stem: melodía"},
    {"stem5", "Stem: bombo"},
    {"acapella", "Acapella (sólo voz)"}, {"instrumental", "Instrumental (sin voz)"},
    {"reverse", "Reversa"}, {"slip", "Slip"}, {"censor", "Censura (reversa momentánea)"},
    {"brake", "Freno"}, {"backspin", "Backspin"}, {"padmode", "Pads: hot cues / slicer"},
    {"slice1", "Slicer 1"}, {"slice2", "Slicer 2"}, {"slice3", "Slicer 3"}, {"slice4", "Slicer 4"},
    {"slice5", "Slicer 5"}, {"slice6", "Slicer 6"}, {"slice7", "Slicer 7"}, {"slice8", "Slicer 8"},
    {"start", "Volver al inicio de la pista"},
    {"clearcue1", "Borrar hot cue 1"}, {"clearcue2", "Borrar hot cue 2"}, {"clearcue3", "Borrar hot cue 3"},
    {"clearcue4", "Borrar hot cue 4"}, {"clearcue5", "Borrar hot cue 5"}, {"clearcue6", "Borrar hot cue 6"},
    {"clearcue7", "Borrar hot cue 7"}, {"clearcue8", "Borrar hot cue 8"},
};
const ActionDef kGlobalActions[] = {
    {"xfader", "Crossfader"}, {"master", "Volumen master"}, {"cuemix", "Mezcla cue / master"},
    {"phones", "Volumen de audífonos"}, {"rec", "Grabar mezcla"}, {"samplervol", "Volumen del sampler"},
    {"sampler1", "Pad de sampler 1"}, {"sampler2", "Pad de sampler 2"}, {"sampler3", "Pad de sampler 3"},
    {"sampler4", "Pad de sampler 4"}, {"sampler5", "Pad de sampler 5"}, {"sampler6", "Pad de sampler 6"},
    {"sampler7", "Pad de sampler 7"}, {"sampler8", "Pad de sampler 8"},
    {"layerleft", "Cambiar deck izquierdo (A → C → E…)"}, {"layerright", "Cambiar deck derecho (B → D → F…)"},
    {"automix", "Automix encendido/apagado"}, {"automixnow", "Automix: mezclar ya"}, {"automixskip", "Automix: saltar siguiente"},
    {"sandbox", "Sandbox: ensayar en audífonos"},
    {"shift", "SHIFT (mantener para la segunda función)"},
};
double centered(double v) { const double x = v * 2.0 - 1.0; return std::abs(x) < 0.02 ? 0.0 : x; }
} // namespace

MidiManager::MidiManager(QList<DeckController*> decks, Mixer* mixer, SamplerController* sampler,
                         RecordingController* recorder, QObject* parent)
    : QObject(parent), m_decks(std::move(decks)), m_mixer(mixer), m_sampler(sampler), m_recorder(recorder) {
    loadMapping();
    refreshDevices();
    m_pollTimer.setInterval(2500);
    connect(&m_pollTimer, &QTimer::timeout, this, &MidiManager::refreshDevices);
    m_pollTimer.start();
    m_jogTimer.setInterval(16);
    m_jogTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_jogTimer, &QTimer::timeout, this, &MidiManager::jogTick);
    m_jogTimer.start();
    m_ledTimer.setInterval(80);
    connect(&m_ledTimer, &QTimer::timeout, this, &MidiManager::updateLeds);
    m_ledTimer.start();
}

MidiManager::~MidiManager() {
    // Apagar las luces al salir
    for (auto it = m_ledSent.begin(); it != m_ledSent.end(); ++it) {
        if (it.value() <= 0) continue;
        const std::vector<unsigned char> off{static_cast<unsigned char>(0x90 | ((it.key() >> 8) & 0x0F)), static_cast<unsigned char>(it.key() & 0x7F), 0};
        for (auto& o : m_outputs) { try { o->sendMessage(&off); } catch (...) {} }
    }
    for (auto& i : m_inputs) {
        try { i->in->closePort(); } catch (...) {}
    }
}

QString MidiManager::mappingFile() const {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/mapeo-midi.json";
}

void MidiManager::refreshDevices() {
    QStringList names;
    std::unique_ptr<RtMidiIn> probe;
    try {
        probe = std::make_unique<RtMidiIn>();
        const unsigned n = probe->getPortCount();
        for (unsigned i = 0; i < n; ++i) names << QString::fromStdString(probe->getPortName(i));
    } catch (const std::exception& e) {
        static bool warned = false;
        if (!warned) { qInfo() << "MIDI no disponible:" << e.what(); warned = true; }
        return;
    }
    if (names == m_deviceNames) return;

    for (auto& i : m_inputs) { try { i->in->closePort(); } catch (...) {} }
    m_inputs.clear();
    for (int p = 0; p < names.size(); ++p) {
        // Evitar el puerto "Through" del sistema y nuestros propios puertos
        if (names[p].contains("Through", Qt::CaseInsensitive)) continue;
        try {
            auto inp = std::make_unique<Input>();
            inp->in = std::make_unique<RtMidiIn>();
            inp->name = names[p];
            inp->in->ignoreTypes(true, true, true);     // sin sysex, timing ni active sensing
            inp->in->setCallback(
                [](double, std::vector<unsigned char>* msg, void* user) {
                    auto* self = static_cast<MidiManager*>(user);
                    const std::vector<unsigned char> copy = *msg;
                    QMetaObject::invokeMethod(self, [self, copy]() { self->handle(copy); }, Qt::QueuedConnection);
                },
                this);
            inp->in->openPort(static_cast<unsigned>(p), "Jocker-MX");
            m_inputs.push_back(std::move(inp));
        } catch (const std::exception& e) {
            qWarning() << "No se pudo abrir" << names[p] << e.what();
        }
    }
    m_deviceNames = names;
    openOutputs(names);
    emit devicesChanged();
}

void MidiManager::openOutputs(const QStringList& inputs) {
    for (auto& o : m_outputs) { try { o->closePort(); } catch (...) {} }
    m_outputs.clear();
    m_ledSent.clear();
    try {
        RtMidiOut probe;
        const unsigned n = probe.getPortCount();
        for (unsigned p = 0; p < n; ++p) {
            const QString name = QString::fromStdString(probe.getPortName(p));
            if (name.contains("Through", Qt::CaseInsensitive) || name.contains("Jocker-MX")) continue;
            // Salida del mismo equipo que una entrada (los nombres coinciden hasta el número de puerto)
            const QString base = name.section(':', 0, 0).trimmed();
            const bool match = std::any_of(inputs.begin(), inputs.end(), [&](const QString& in) {
                return in.section(':', 0, 0).trimmed().compare(base, Qt::CaseInsensitive) == 0;
            });
            if (!match) continue;
            auto out = std::make_unique<RtMidiOut>();
            out->openPort(p, "Jocker-MX luces");
            m_outputs.push_back(std::move(out));
        }
    } catch (const std::exception& e) {
        qInfo() << "Salida MIDI no disponible:" << e.what();
    }
}

QVariantList MidiManager::actions() const {
    QVariantList out;
    for (int d = 0; d < m_decks.size() && d < 4; ++d) {   // los controladores tienen hasta 4 decks; A y B siguen al lado elegido
        const QString pre = QString(QChar('A' + d)) + '.';
        for (const ActionDef& a : kDeckActions)
            out << QVariantMap{{"id", pre + a.id}, {"label", QString::fromUtf8(a.label)}, {"group", "Deck " + QString(QChar('A' + d))}};
    }
    for (const ActionDef& a : kGlobalActions)
        out << QVariantMap{{"id", QString::fromLatin1(a.id)}, {"label", QString::fromUtf8(a.label)},
                           {"group", QString::fromLatin1(a.id).startsWith("sampler") ? "Sampler"
                                    : QString::fromLatin1(a.id).startsWith("automix") ? "Automix"
                                    : QString::fromLatin1(a.id).startsWith("layer") ? "4 decks"
                                    : QString::fromLatin1(a.id) == "shift" ? "Controlador" : "Mezclador y grabación"}};
    return out;
}

QString MidiManager::describe(int key) {
    const int type = (key >> 16) & 0xFF, ch = (key >> 8) & 0xFF, num = key & 0xFF;
    const QString pre = (key & kShiftLayer) ? QStringLiteral("SHIFT + ") : QString();
    if (type == kHidButton || type == kHidAbsolute || type == kHidRelative)
        return pre + QStringLiteral("HID %1 · %2 %3").arg(ch + 1)
                         .arg(type == kHidButton ? QStringLiteral("botón") : type == kHidRelative ? QStringLiteral("giro") : QStringLiteral("control"))
                         .arg(num);
    QString t = pre + (type == 0x90 ? QStringLiteral("Nota %1").arg(num)
              : type == 0xB0 ? QStringLiteral("CC %1").arg(num)
              : type == 0xE0 ? QStringLiteral("Pitch bend") : QStringLiteral("0x%1").arg(type, 0, 16));
    return t + QStringLiteral(" · canal %1").arg(ch + 1);
}

QVariantMap MidiManager::bindings() const {
    QVariantMap m;
    for (auto it = m_map.begin(); it != m_map.end(); ++it) {
        const QString prev = m.value(it.value()).toString();
        m.insert(it.value(), prev.isEmpty() ? describe(it.key()) : prev + ", " + describe(it.key()));
    }
    return m;
}

void MidiManager::setTicksPerTurn(int t) {
    t = std::clamp(t, 16, 8192);
    if (t == m_ticksPerTurn) return;
    m_ticksPerTurn = t;
    saveMapping();
    emit settingsChanged();
}

void MidiManager::learn(const QString& action) { m_learning = action; emit learningChanged(); }
void MidiManager::setLearnShift(bool v) {
    if (v == m_learnShift) return;
    m_learnShift = v;
    emit shiftChanged();
}
void MidiManager::cancelLearn() { m_learning.clear(); emit learningChanged(); }

void MidiManager::clearBinding(const QString& action) {
    for (auto it = m_map.begin(); it != m_map.end();) it = it.value() == action ? m_map.erase(it) : std::next(it);
    saveMapping();
    emit bindingsChanged();
}

void MidiManager::clearAll() {
    m_map.clear();
    saveMapping();
    emit bindingsChanged();
}

void MidiManager::injectMessage(int status, int data1, int data2) {
    handle({static_cast<unsigned char>(status), static_cast<unsigned char>(data1), static_cast<unsigned char>(data2)});
}

void MidiManager::handle(const std::vector<unsigned char>& msg) {
    if (msg.size() < 2) return;
    const int status = msg[0];
    int type = status & 0xF0;
    const int ch = status & 0x0F;
    const int d1 = msg[1];
    const int d2 = msg.size() > 2 ? msg[2] : 0;
    bool pressed = false;
    int number = d1;
    if (type == 0x80) { type = 0x90; pressed = false; }
    else if (type == 0x90) pressed = d2 > 0;
    else if (type == 0xB0) pressed = d2 > 0;
    else if (type == 0xE0) number = 0;
    else return;
    m_lastMessage = describe(keyOf(type, ch, number)) + QStringLiteral(" = %1").arg(type == 0xE0 ? ((d2 << 7) | d1) : d2);
    emit activity();
    if (type == 0xB0 && number < 32) m_msb[ch][number] = static_cast<unsigned char>(d2);
    const double v = type == 0xE0 ? ((d2 << 7) | d1) / 16383.0 : d2 / 127.0;
    process(type, ch, number, pressed, d2, v);
}

void MidiManager::injectHid(int kind, int device, int element, double v, int delta, bool pressed) {
    if (device < 0 || device > 15 || element < 0 || element > 255) return;
    int type = kind == 0 ? kHidButton : kind == 2 ? kHidRelative : kHidAbsolute;
    // Un control absoluto que da vueltas (el plato de muchos equipos HID) se puede usar como giro relativo
    const bool asJog = type == kHidAbsolute && delta != 0
                       && (m_learning.endsWith(QLatin1String(".jog")) || m_map.contains(keyOf(kHidRelative, device, element))
                           || m_map.contains(keyOf(kHidRelative, device, element) | kShiftLayer));
    if (asJog) type = kHidRelative;
    if (type == kHidAbsolute && m_learning.endsWith(QLatin1String(".jog"))) return;   // sin movimiento todavía
    m_lastMessage = describe(keyOf(type, device, element))
                    + (type == kHidButton ? (pressed ? QStringLiteral(" = 1") : QStringLiteral(" = 0"))
                       : type == kHidRelative ? QStringLiteral(" = %1").arg(delta) : QStringLiteral(" = %1").arg(v, 0, 'f', 2));
    emit activity();
    if (type == kHidRelative && delta == 0) return;
    process(type, device, element, type == kHidButton ? pressed : (type == kHidRelative ? true : v > 0.0),
            type == kHidRelative ? delta : static_cast<int>(std::lround(v * 127.0)), v);
}

void MidiManager::process(int type, int ch, int number, bool pressed, int raw, double v) {
    const int key = keyOf(type, ch, number);
    const bool button = type == 0x90 || type == kHidButton;

    // El botón SHIFT: mientras está pulsado, los demás controles usan su capa SHIFT (si la tienen)
    const auto setShift = [this, key](bool down) {
        const bool was = shift();
        if (down) m_shiftHeld.insert(key); else m_shiftHeld.remove(key);
        if (was != shift()) emit shiftChanged();
    };
    const bool isShiftButton = m_map.value(key) == QLatin1String("shift");
    if (!m_learning.isEmpty()) {
        if (isShiftButton && m_learning != QLatin1String("shift")) { setShift(pressed); return; }   // aprender con SHIFT
        if (button && !pressed) return;                       // aprender con la pulsación, no al soltar
        const int layer = m_learning != QLatin1String("shift") && (m_learnShift || shift()) ? kShiftLayer : 0;
        for (auto it = m_map.begin(); it != m_map.end();)
            it = (it.value() == m_learning && (it.key() & kShiftLayer) == layer) ? m_map.erase(it) : std::next(it);
        m_map.insert(key | layer, m_learning);
        m_learning.clear();
        saveMapping();
        emit bindingsChanged();
        emit learningChanged();
        return;
    }
    if (isShiftButton) { setShift(pressed); return; }
    // Capa activa: con SHIFT pulsado se usa la función SHIFT si existe; si no, la normal.
    const auto layered = [this](int k) { return shift() && m_map.contains(k | kShiftLayer) ? (k | kShiftLayer) : k; };
    int k = layered(key);
    if (button) {   // un botón se suelta en la misma acción en la que se pulsó, aunque SHIFT ya se haya soltado
        if (pressed) m_pressedVia.insert(key, k);
        else k = m_pressedVia.contains(key) ? m_pressedVia.take(key) : k;
    }
    auto it = m_map.find(k);
    if (it == m_map.end()) {
        // CC de 14 bits: el LSB (32-63) afina el control asignado al MSB (0-31)
        if (type == 0xB0 && number >= 32 && number < 64) {
            const auto msb = m_map.find(layered(keyOf(0xB0, ch, number - 32)));
            if (msb != m_map.end() && !msb.value().endsWith(".jog"))
                dispatch(msb.value(), type, m_msb[ch][number - 32], ((m_msb[ch][number - 32] << 7) | raw) / 16383.0, pressed);
        }
        return;
    }
    dispatch(it.value(), type, raw, v, pressed);
}

void MidiManager::dispatch(const QString& action, int type, int value, double v, bool pressed) {
    const int dot = action.indexOf('.');
    if (dot < 0) {
        if (action == "xfader") m_mixer->setCrossfader(centered(v));
        else if (action == "master") m_mixer->setMasterVolume(v);
        else if (action == "cuemix") m_mixer->setCueMix(v);
        else if (action == "phones") m_mixer->setHeadphoneVolume(v);
        else if (action == "samplervol" && m_sampler) m_sampler->setVolume(v);
        else if (action == "rec" && m_recorder && pressed) m_recorder->toggle();
        else if (action == "automix" && m_automix && pressed) m_automix->toggle();
        else if (action == "layerleft" && pressed) m_mixer->stepDeck(0, 1);
        else if (action == "layerright" && pressed) m_mixer->stepDeck(1, 1);
        else if (action == "automixnow" && m_automix && pressed) m_automix->mixNow();
        else if (action == "automixskip" && m_automix && pressed) m_automix->skipNext();
        else if (action == "sandbox" && m_sandbox && pressed) m_sandbox->toggle();
        else if (action.startsWith("sampler") && m_sampler) {
            const int slot = action.mid(7).toInt() - 1;
            pressed ? m_sampler->press(slot) : m_sampler->release(slot);
        }
        return;
    }
    int di = action.at(0).unicode() - 'A';
    if (di < 2 && di >= 0 && m_mixer && m_decks.size() >= 4) di = m_mixer->sideDeck(di);   // capa C/D del controlador
    if (di < 0 || di >= m_decks.size()) return;
    DeckController* d = m_decks[di];
    const QString a = action.mid(dot + 1);

    if (a == "jog") {
        int delta = value < 64 ? value : value - 128;               // complemento a dos
        if (m_jogEncoding == 2 || (m_jogEncoding == 0 && value >= 57 && value <= 71)) delta = value - 64;   // centrada en 64
        if (type == kHidRelative) delta = value;                     // HID: el giro ya viene con signo
        m_jog[di].accum += delta;
        return;
    }
    if (a == "jogtouch") {
        m_jog[di].touch = pressed;
        if (pressed) { d->scratchBegin(); m_jog[di].scratching = true; }
        else { d->scratchEnd(); m_jog[di].scratching = false; }
        return;
    }
    // Controles continuos
    if (a == "volume") { d->setVolume(v); return; }
    if (a == "gain") { d->setGain(centered(v)); return; }
    if (a == "eqhigh") { d->setEqHigh(centered(v)); return; }
    if (a == "eqmid") { d->setEqMid(centered(v)); return; }
    if (a == "eqlow") { d->setEqLow(centered(v)); return; }
    if (a == "filter") { d->setFilter(centered(v)); return; }
    if (a == "pitch") { d->setSyncLock(false); d->setPitch(centered(v)); return; }
    if (a == "fxwet") { d->setFxWet(v); return; }

    // Botones
    if (a == "cue") { pressed ? d->cueDown() : d->cueUp(); return; }
    if (a == "nudgeminus") { d->nudge(pressed ? -0.04 : 0.0); return; }
    if (a == "nudgeplus") { d->nudge(pressed ? 0.04 : 0.0); return; }
    if (a == "censor") { d->censor(pressed); return; }
    if (a.startsWith("slice")) { pressed ? d->slicePress(a.mid(5).toInt() - 1) : d->sliceRelease(); return; }
    // Con los pads en modo slicer, los botones de hot cue tocan los tramos
    if (a.startsWith("hotcue") && d->padMode() == 1) { pressed ? d->slicePress(a.mid(6).toInt() - 1) : d->sliceRelease(); return; }
    if (!pressed) return;
    if (a == "play") d->playPause();
    else if (a == "sync") d->sync();
    else if (a == "synclock") d->setSyncLock(!d->syncLock());
    else if (a == "keylock") d->setKeyLock(!d->keyLock());
    else if (a == "quantize") d->setQuantize(!d->quantize());
    else if (a == "pfl") d->setPfl(!d->pfl());
    else if (a == "hotcuepage") d->setHotCuePage(d->hotCuePage() == 0 ? 1 : 0);
    else if (a == "saveloop") d->saveCurrentLoop();
    else if (a.startsWith("hotcue")) d->hotCue(hotSlot(d, a));
    else if (a.startsWith("loop") && a.mid(4).toInt() > 0) d->autoLoop(a.mid(4).toInt());
    else if (a == "loophalve") d->loopHalve();
    else if (a == "loopdouble") d->loopDouble();
    else if (a == "loopexit") d->loopExit();
    else if (a == "jumpback") d->beatJump(-4);
    else if (a == "jumpfwd") d->beatJump(4);
    else if (a.startsWith("fx") && a.mid(2).toInt() > 0) d->toggleFx(a.mid(2).toInt());
    else if (a.startsWith("stem")) d->toggleStem(a.mid(4).toInt() - 1);
    else if (a == "acapella") d->acapella();
    else if (a == "instrumental") d->instrumental();
    else if (a == "reverse") d->setReverse(!d->reverse());
    else if (a == "slip") d->setSlip(!d->slip());
    else if (a == "brake") d->brake();
    else if (a == "backspin") d->backspin();
    else if (a == "padmode") d->setPadMode(d->padMode() == 0 ? 1 : 0);
    else if (a == "start") d->seekFraction(0.0);
    else if (a.startsWith("clearcue")) d->clearHotCue(hotSlot(d, "hotcue" + a.mid(8)));
}

void MidiManager::jogTick() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = 0; i < m_decks.size() && i < 4; ++i) {
        JogState& j = m_jog[i];
        DeckController* d = m_decks[i];
        const double dt = j.lastMs ? std::max<qint64>(4, now - j.lastMs) / 1000.0 : 0.016;
        j.lastMs = now;
        const double turns = j.accum / m_ticksPerTurn;
        const bool moving = j.accum != 0;
        j.accum = 0;
        if (j.touch || (!d->playing() && (moving || j.scratching))) {
            // Scratch: con el plato tocado, o búsqueda con el deck detenido
            if (!j.scratching) { d->scratchBegin(); j.scratching = true; }
            d->scratchMove(turns * 1.8 / dt);
            if (!j.touch && !moving) { d->scratchEnd(); j.scratching = false; }
        } else if (moving) {
            d->nudge(std::clamp(turns * 1.8 / dt * 0.25, -0.3, 0.3));   // pitch bend por el aro
            j.nudging = true;
        } else if (j.nudging) {
            d->nudge(0);
            j.nudging = false;
        }
    }
}

void MidiManager::setJogEncoding(int e) {
    e = std::clamp(e, 0, 2);
    if (e == m_jogEncoding) return;
    m_jogEncoding = e;
    saveMapping();
    emit settingsChanged();
}

void MidiManager::setLedFeedback(bool v) {
    if (v == m_led) return;
    m_led = v;
    if (!v) {   // apagar lo que estaba encendido
        for (auto it = m_ledSent.begin(); it != m_ledSent.end(); ++it) it.value() = it.value() > 0 ? -2 : it.value();
        updateLeds();
    }
    saveMapping();
    emit settingsChanged();
}

namespace {
struct PresetDef { const char* id; const char* name; const char* match; };
const PresetDef kPresets[] = {
    {"ddj-400", "Pioneer DJ DDJ-400 (beta)", "DDJ-400"},
    {"ddj-flx4", "Pioneer DJ DDJ-FLX4 (beta)", "DDJ-FLX4"},
    {"ddj-200", "Pioneer DJ DDJ-200 (beta)", "DDJ-200"},
    {"ddj-sb3", "Pioneer DJ DDJ-SB3 (beta)", "DDJ-SB3"},
    {"ddj-sb2", "Pioneer DJ DDJ-SB2 (beta)", "DDJ-SB2"},
    {"inpulse-300", "Hercules DJControl Inpulse 300 (beta)", "Inpulse 300"},
    {"starlight", "Hercules DJControl Starlight (beta)", "Starlight"},
    {"mixtrack-platinum-fx", "Numark Mixtrack Platinum FX (beta)", "Platinum FX"},
    {"mixtrack-platinum", "Numark Mixtrack Platinum (beta)", "Mixtrack Platinum"},
    {"mixtrack-pro-fx", "Numark Mixtrack Pro FX (beta)", "Pro FX"},
    {"mixtrack-3", "Numark Mixtrack (Pro) 3 (beta)", "Mixtrack Pro 3|Mixtrack 3"},
    {"party-mix", "Numark Party Mix (beta)", "Party Mix|PartyMix"},
    {"mixstream-pro", "Numark Mixstream Pro (beta)", "Mixstream"},
    {"mc4000", "Denon DJ MC4000 (beta)", "MC4000"},
    {"mc7000", "Denon DJ MC7000 (beta)", "MC7000"},
    {"mc6000mk2", "Denon DJ MC6000MK2 (beta)", "MC6000"},
    {"mixage", "Reloop Mixage (beta)", "Mixage"},
    {"teclado-pads", "Teclado o pads MIDI genéricos (notas 36-51)", ""},
};
QString localPath(const QString& fileOrUrl) {
    const QUrl u(fileOrUrl);
    return u.isLocalFile() ? u.toLocalFile() : fileOrUrl;
}
} // namespace

QVariantList MidiManager::presets() const {
    QVariantList out;
    for (const PresetDef& p : kPresets)
        out << QVariantMap{{"id", QString::fromLatin1(p.id)}, {"name", QString::fromUtf8(p.name)}};
    return out;
}

QString MidiManager::suggestedPreset() const {
    for (const PresetDef& p : kPresets) {
        if (!*p.match) continue;
        for (const QString& m : QString::fromLatin1(p.match).split('|'))
            for (const QString& d : m_deviceNames)
                if (d.contains(m, Qt::CaseInsensitive)) return QString::fromLatin1(p.id);
    }
    return {};
}

bool MidiManager::loadPreset(const QString& id) {
    if (!loadMapping(QStringLiteral(":/JockerMX/resources/mapeos/%1.json").arg(id))) return false;
    saveMapping();
    return true;
}

bool MidiManager::importMapping(const QString& fileOrUrl) {
    const QString path = localPath(fileOrUrl);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    if (root.value("format").toString() != "jocker-mx-midi") return false;
    f.close();
    if (!loadMapping(path)) return false;
    if (m_mappingName.isEmpty()) m_mappingName = QFileInfo(path).completeBaseName();
    saveMapping();
    emit bindingsChanged();
    return true;
}

bool MidiManager::exportMapping(const QString& fileOrUrl) const {
    QString path = localPath(fileOrUrl);
    if (!path.endsWith(".json", Qt::CaseInsensitive)) path += ".json";
    return saveMapping(path);
}

int MidiManager::ledState(const QString& action) const {
    const int dot = action.indexOf('.');
    if (dot < 0) {
        if (action == "rec") return m_recorder && m_recorder->recording() ? 1 : 0;
        if (action == "automix") return m_automix && m_automix->enabled() ? 1 : 0;
        if (action == "sandbox") return m_sandbox && m_sandbox->active() ? 1 : 0;
        if (action == "shift") return shift() ? 1 : 0;
        if (action == "layerleft") return m_mixer && m_mixer->leftDeck() != 0 ? 1 : 0;
        if (action == "layerright") return m_mixer && m_mixer->rightDeck() != 1 ? 1 : 0;
        return -1;
    }
    int di = action.at(0).unicode() - 'A';
    if (di < 2 && di >= 0 && m_mixer && m_decks.size() >= 4) di = m_mixer->sideDeck(di);
    if (di < 0 || di >= m_decks.size()) return -1;
    const DeckController* d = m_decks[di];
    const QString a = action.mid(dot + 1);
    if (a == "play") return d->playing() ? 1 : 0;
    if (a == "cue") return d->loaded() && !d->playing() ? 1 : 0;
    if (a == "synclock" || a == "sync") return d->syncLock() ? 1 : 0;
    if (a == "keylock") return d->keyLock() ? 1 : 0;
    if (a == "quantize") return d->quantize() ? 1 : 0;
    if (a == "pfl") return d->pfl() ? 1 : 0;
    if (a.startsWith("hotcue") && d->padMode() == 1) return d->currentSlice() == a.mid(6).toInt() - 1 ? 1 : 0;
    if (a.startsWith("slice")) return d->currentSlice() == a.mid(5).toInt() - 1 ? 1 : 0;
    if (a == "reverse" || a == "censor") return d->reverse() ? 1 : 0;
    if (a == "slip") return d->slip() || d->slipping() ? 1 : 0;
    if (a == "brake" || a == "backspin") return d->spinning() ? 1 : 0;
    if (a == "padmode") return d->padMode();
    if (a == "hotcuepage") return d->hotCuePage();
    if (a == "saveloop") return d->loopActive() ? 1 : 0;
    if (a.startsWith("hotcue")) return d->hotCues().value(hotSlot(d, a)).toDouble() >= 0 ? 1 : 0;
    if (a.startsWith("loop") && a.mid(4).toInt() > 0)
        return d->loopActive() && std::abs(d->loopBeats() - a.mid(4).toInt()) < 1e-6 ? 1 : 0;
    if (a == "loopexit") return d->loopActive() ? 1 : 0;
    if (a.startsWith("fx") && a.mid(2).toInt() > 0) return d->fxType() == a.mid(2).toInt() ? 1 : 0;
    if (a.startsWith("stem") && a.mid(4).toInt() > 0) return d->stemOn().value(a.mid(4).toInt() - 1).toBool() ? 1 : 0;
    return -1;
}

void MidiManager::updateLeds() {
    if (m_outputs.empty() && !m_ledSink) return;
    for (auto it = m_map.begin(); it != m_map.end(); ++it) {
        const int type = (it.key() >> 16) & 0xFF;
        if (type != 0x90) continue;   // las luces van en los botones (notas)
        // Cada botón muestra la luz de la capa que está activa
        const bool shifted = it.key() & kShiftLayer;
        const int phys = it.key() & ~kShiftLayer;
        if (shifted != shift() && (shifted || m_map.contains(phys | kShiftLayer))) continue;
        const int prev = m_ledSent.value(phys, -1);
        int st = m_led ? ledState(it.value()) : (prev == -2 ? 0 : -1);
        if (st < 0) continue;
        const int val = st ? 127 : 0;
        if (prev == val) continue;
        m_ledSent.insert(phys, val);
        const std::vector<unsigned char> msg{static_cast<unsigned char>(0x90 | ((phys >> 8) & 0x0F)),
                                             static_cast<unsigned char>(phys & 0x7F), static_cast<unsigned char>(val)};
        if (m_ledSink) m_ledSink(msg);
        for (auto& o : m_outputs) { try { o->sendMessage(&msg); } catch (...) {} }
    }
}

bool MidiManager::loadMapping(const QString& file) {
    QFile f(file.isEmpty() ? mappingFile() : file);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    m_map.clear();
    for (const QJsonValue& v : root.value("bindings").toArray()) {
        const QJsonObject o = v.toObject();
        const QString t = o.value("type").toString();
        const int type = t == "note" ? 0x90 : t == "cc" ? 0xB0 : t == "pitchbend" ? 0xE0
                       : t == "hidbutton" ? kHidButton : t == "hidabs" ? kHidAbsolute : t == "hidrel" ? kHidRelative : 0;
        if (!type) continue;
        m_map.insert(keyOf(type, o.value("channel").toInt() - 1, o.value("number").toInt()) | (o.value("shift").toBool() ? kShiftLayer : 0),
                     o.value("action").toString());
    }
    m_ticksPerTurn = root.value("ticksPerTurn").toInt(400);
    const QString enc = root.value("jogEncoding").toString();
    m_jogEncoding = enc == "twos" ? 1 : enc == "centered64" ? 2 : 0;
    m_led = root.value("ledFeedback").toBool(true);
    m_mappingName = root.value("name").toString();
    m_ledSent.clear();
    m_pressedVia.clear();
    if (!m_shiftHeld.isEmpty()) { m_shiftHeld.clear(); emit shiftChanged(); }
    emit bindingsChanged();
    emit settingsChanged();
    return true;
}

bool MidiManager::saveMapping(const QString& file) const {
    QJsonArray arr;
    for (auto it = m_map.begin(); it != m_map.end(); ++it) {
        const int type = (it.key() >> 16) & 0xFF;
        QJsonObject o{{"type", type == 0x90 ? "note" : type == 0xB0 ? "cc" : type == 0xE0 ? "pitchbend"
                               : type == kHidButton ? "hidbutton" : type == kHidAbsolute ? "hidabs" : "hidrel"},
                      {"channel", ((it.key() >> 8) & 0xFF) + 1},
                      {"number", it.key() & 0xFF},
                      {"action", it.value()}};
        if (it.key() & kShiftLayer) o.insert("shift", true);
        arr.append(o);
    }
    QJsonObject root{{"format", "jocker-mx-midi"}, {"version", 1}, {"ticksPerTurn", m_ticksPerTurn}, {"bindings", arr},
                     {"jogEncoding", m_jogEncoding == 1 ? "twos" : m_jogEncoding == 2 ? "centered64" : "auto"},
                     {"ledFeedback", m_led}};
    if (!m_mappingName.isEmpty()) root.insert("name", m_mappingName);
    QFile f(file.isEmpty() ? mappingFile() : file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(root).toJson());
    return true;
}

} // namespace jx

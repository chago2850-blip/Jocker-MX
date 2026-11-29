// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Suggester.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>

namespace jx {

namespace {
bool parseCamelot(const QString& k, int* num, bool* minor) {
    const QString s = k.trimmed().toUpper();
    if (s.size() < 2) return false;
    const QChar l = s.back();
    if (l != 'A' && l != 'B') return false;
    bool ok = false;
    const int n = s.left(s.size() - 1).toInt(&ok);
    if (!ok || n < 1 || n > 12) return false;
    *num = n;
    *minor = l == 'A';
    return true;
}
int wheelStep(int from, int to) {   // pasos en la rueda (−5..+6)
    int d = (to - from + 12) % 12;
    return d > 6 ? d - 12 : d;
}
QString norm(const QString& s) { return s.trimmed().toLower(); }
}

double Suggester::harmonic(const QString& from, const QString& to, int* kind) {
    int a = 0, b = 0;
    bool ma = false, mb = false;
    if (kind) *kind = -1;
    if (!parseCamelot(from, &a, &ma) || !parseCamelot(to, &b, &mb)) return 0.4;   // sin dato
    const int step = wheelStep(a, b);
    if (step == 0 && ma == mb) { if (kind) *kind = 0; return 1.0; }
    if (step == 0) { if (kind) *kind = 3; return 0.85; }              // relativa mayor/menor
    if (ma == mb && (step == 1 || step == -1)) { if (kind) *kind = step > 0 ? 1 : 2; return 0.85; }
    if (ma == mb && step == 2) { if (kind) *kind = 4; return 0.55; }  // +2: subidón de energía
    if (ma != mb && (step == 1 || step == -1)) { if (kind) *kind = 5; return 0.5; }   // diagonal
    if (ma == mb && step == 7 - 12) { if (kind) *kind = 6; return 0.45; }             // +1 semitono (−5 en la rueda)
    return 0.1;
}

double Suggester::tempo(double from, double to, double* ratio) {
    if (from <= 0 || to <= 0) { if (ratio) *ratio = 1; return 0.4; }
    double best = 1e9, r = 1;
    for (double m : {1.0, 2.0, 0.5}) {
        const double t = to * m;
        const double d = std::abs(t / from - 1.0);
        if (d < best) { best = d; r = from / t; }
    }
    if (ratio) *ratio = r;
    if (best <= 0.02) return 1.0;
    if (best <= 0.06) return 0.8;
    if (best <= 0.08) return 0.55;
    if (best <= 0.12) return 0.25;
    return 0.05;
}

QVector<Suggestion> Suggester::suggest(const SuggestTrack& cur, const QVector<SuggestTrack>& lib, const QSet<QString>& exclude,
                                       Mode mode, int count) {
    QVector<Suggestion> out;
    out.reserve(lib.size());
    int maxPlays = 1;
    for (const SuggestTrack& t : lib) maxPlays = std::max(maxPlays, t.playCount);
    for (const SuggestTrack& t : lib) {
        if (t.path.isEmpty() || t.path == cur.path || exclude.contains(t.path)) continue;
        Suggestion s;
        s.track = t;
        int hk = -1;
        double ratio = 1;
        const double h = harmonic(cur.key, t.key, &hk);
        const double tp = tempo(cur.bpm, t.bpm, &ratio);
        // Rumbo de energía: subir premia tempo más alto y +1/+2 en la rueda; bajar, lo contrario
        double dir = 0.5;
        if (mode != Keep && cur.bpm > 0 && t.bpm > 0) {
            const double change = 1.0 / ratio - 1.0;   // >0: la nueva es más rápida
            dir = mode == Up ? (change > 0.005 ? 1.0 : change < -0.005 ? 0.0 : 0.5) : (change < -0.005 ? 1.0 : change > 0.005 ? 0.0 : 0.5);
            if (mode == Up && (hk == 1 || hk == 4)) dir = std::min(1.0, dir + 0.4);
            if (mode == Down && hk == 2) dir = std::min(1.0, dir + 0.4);
        }
        const bool sameGenre = !cur.genre.isEmpty() && norm(cur.genre) == norm(t.genre);
        const double g = cur.genre.isEmpty() || t.genre.isEmpty() ? 0.6 : (sameGenre ? 1.0 : 0.45);
        const bool sameArtist = !cur.artist.isEmpty() && norm(cur.artist) == norm(t.artist);
        const double pop = std::log1p(t.playCount) / std::log1p(maxPlays);
        double score = mode == Keep ? 40 * h + 34 * tp + 16 * g + 10 * pop
                                    : 34 * h + 28 * tp + 12 * g + 6 * pop + 20 * dir;
        if (sameArtist) score *= 0.75;   // no dos seguidas del mismo artista
        s.score = std::clamp(score, 0.0, 100.0);

        // Motivos legibles
        switch (hk) {
        case 0: s.reasons << QCoreApplication::translate("jx", "misma tonalidad %1").arg(t.key); break;
        case 1: case 2: s.reasons << QCoreApplication::translate("jx", "tonalidad vecina %1").arg(t.key); break;
        case 3: s.reasons << QCoreApplication::translate("jx", "relativa %1").arg(t.key); break;
        case 4: s.reasons << QCoreApplication::translate("jx", "%1: sube la energía").arg(t.key); break;
        default: if (h < 0.3 && !t.key.isEmpty()) s.reasons << QCoreApplication::translate("jx", "tonalidad %1 choca").arg(t.key); break;
        }
        if (t.bpm > 0 && cur.bpm > 0) {
            const int pct = int(std::lround((ratio - 1.0) * 100));
            s.reasons << (pct == 0 ? QCoreApplication::translate("jx", "%1 BPM, mismo tempo").arg(int(std::lround(t.bpm)))
                                             : QCoreApplication::translate("jx", "%1 BPM (%2%3 %)").arg(int(std::lround(t.bpm))).arg(pct > 0 ? "+" : "").arg(pct));
        }
        if (sameGenre) s.reasons << QCoreApplication::translate("jx", "mismo género");
        if (sameArtist) s.reasons << QCoreApplication::translate("jx", "mismo artista");
        if (t.playCount > 0 && pop > 0.6) s.reasons << QCoreApplication::translate("jx", "de tus favoritas");
        out << s;
    }
    std::stable_sort(out.begin(), out.end(), [](const Suggestion& a, const Suggestion& b) { return a.score > b.score; });
    if (out.size() > count) out.resize(count);
    return out;
}

} // namespace jx

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
"""Convierte un mapeo MIDI de Mixxx (.midi.xml) en una plantilla de Jocker-MX (.json).

Toma sólo los controles de entrada que tienen equivalente directo (play, cue, sync, faders, EQ, filtro,
hot cues, loops, plato, sampler, crossfader…) y deja fuera las capas con SHIFT y la lógica de los
scripts de Mixxx. El resultado es un punto de partida «beta»: hay que probarlo con el equipo.

Uso: tools/mixxx-a-jocker.py ENTRADA.midi.xml SALIDA.json "Nombre (beta)" [--ticks 720] [--jog auto|twos|centered64]
Los mapeos de Mixxx son GPL-2.0-o-posterior; se acredita a sus autores en el campo "source".
"""
import json
import re
import sys
import xml.etree.ElementTree as ET

DIRECT = {
    "play": "play", "cue_default": "cue", "cue_cdj": "cue", "sync_enabled": "sync", "beatsync": "sync",
    "pfl": "pfl", "keylock": "keylock", "quantize": "quantize", "volume": "volume", "pregain": "gain",
    "rate": "pitch", "loop_halve": "loophalve", "loop_double": "loopdouble", "reloop_toggle": "loopexit",
    "reloop_exit": "loopexit", "beatjump_backward": "jumpback", "beatjump_forward": "jumpfwd",
    "beatjump_4_backward": "jumpback", "beatjump_4_forward": "jumpfwd", "reverseroll": "censor",
    "reverse": "reverse", "slip_enabled": "slip",
}
MASTER = {"crossfader": "xfader", "volume": "master", "gain": "master", "headMix": "cuemix", "headGain": "phones"}


def deck_of(group):
    m = re.match(r"\[Channel([1-4])\]", group or "")
    if m:
        return "ABCD"[int(m.group(1)) - 1]
    m = re.search(r"\[Channel([1-4])\]", group or "")
    return "ABCD"[int(m.group(1)) - 1] if m else None


def script_action(group, key, desc, deck):
    kl = key.lower().replace(".input", "").replace("_", "")
    last = re.sub(r"\[\d+\]", "", kl.split(".")[-1])
    last = re.sub(r"^(handle|recv)", "", last)
    dl = desc.lower()
    if "lsb" in last or "shift" in kl:
        return None
    if group in ("[Master]", "[Mixer]"):
        if "crossfader" in last:
            return "xfader"
        if "headmix" in last:
            return "cuemix"
        return None
    if not deck:
        return None
    if "jog" in last or "wheel" in last or last in ("scratch", "touch"):
        if "touch" in last or last == "touch":
            return deck + ".jogtouch"
        if "search" in last or "seek" in last:
            return None
        return deck + ".jog"
    if "seek" in last:
        return None
    if re.search(r"(tempo|rate|pitch)(fader|slider)?(msb)?$", last) or "tempofader" in kl:
        return deck + ".pitch"
    m = re.search(r"hotcue\D*(\d)", dl) or re.search(r"hotcuebuttons\[(\d)\]", kl)
    if "hotcue" in last and m and 1 <= int(m.group(1)) <= 8:
        return deck + ".hotcue" + m.group(1)
    if group.startswith("[EqualizerRack1_") or last in ("eq", "eqknob"):
        if "low" in dl:
            return deck + ".eqlow"
        if "mid" in dl:
            return deck + ".eqmid"
        if "high" in dl or "hi " in dl:
            return deck + ".eqhigh"
        return None
    if group.startswith("[QuickEffectRack1_") or "filter" in last or last == "super1":
        return deck + ".filter" if "button" not in last else None
    table = [
        (("playbutton", "play"), "play"), (("cuebutton", "cuedefault", "cue"), "cue"),
        (("syncbutton", "syncenabled", "syncpressed", "sync"), "sync"), (("pflbutton", "pfl", "headphonebutton"), "pfl"),
        (("keylockbutton", "recvkeylockbutton", "keylock"), "keylock"), (("volume", "volumemsb", "volumefader"), "volume"),
        (("reloopexit", "reloop", "looptoggle"), "loopexit"), (("loophalvebutton", "loophalve"), "loophalve"),
        (("loopdoublebutton", "loopdouble"), "loopdouble"), (("slipbutton", "slip"), "slip"),
        (("censorbutton", "censor"), "censor"), (("reversebutton", "reverse"), "reverse"),
    ]
    for names, act in table:
        if last in names:
            return deck + "." + act
    return None


def action_for(group, key, desc):
    k = key or ""
    kl = k.lower()
    if "shift" in kl or re.search(r"\bshift\b", desc or "", re.I):
        return None
    deck = deck_of(group)
    # Funciones de script: se reconocen por el nombre de la función y la descripción
    if "." in k:
        return script_action(group, k, desc or "", deck)
    if group in ("[Master]", "[Mixer]") and k in MASTER:
        return MASTER[k]
    m = re.match(r"\[Sampler([1-8])\]", group or "")
    if m and k in ("cue_gotoandplay", "start_play", "cue_gotoandplay_toggle"):
        return "sampler" + m.group(1)
    if not deck:
        return None
    if group.startswith("[EqualizerRack1_"):
        return {"parameter3": deck + ".eqhigh", "parameter2": deck + ".eqmid", "parameter1": deck + ".eqlow"}.get(k)
    if group.startswith("[QuickEffectRack1_"):
        return deck + ".filter" if k == "super1" else None
    if not re.fullmatch(r"\[Channel[1-4]\]", group):
        return None
    if k in DIRECT:
        return deck + "." + DIRECT[k]
    m = re.fullmatch(r"hotcue_([1-8])_activate", k)
    if m:
        return deck + ".hotcue" + m.group(1)
    m = re.fullmatch(r"beatloop_(1|2|4|8)_(toggle|activate)", k)
    if m:
        return deck + ".loop" + m.group(1)
    return None


def convert(src, dst, name, ticks, jog):
    root = ET.parse(src).getroot()
    info = root.find("info")
    author = (info.findtext("author") or "").strip() if info is not None else ""
    seen, bindings = set(), []
    for c in root.iter("control"):
        try:
            status = int(c.findtext("status"), 0)
            num = int(c.findtext("midino"), 0)
        except (TypeError, ValueError):
            continue
        kind = status & 0xF0
        ch = (status & 0x0F) + 1
        if kind == 0x90:
            typ = "note"
        elif kind == 0xB0:
            typ = "cc"
        elif kind == 0xE0:
            typ = "pitchbend"
        else:
            continue   # notas apagadas y demás: Jocker las toma del mismo botón
        if typ == "cc" and 32 <= num < 64 and ("cc", ch, num - 32) in seen:
            continue   # LSB de un control de 14 bits: Jocker lo combina solo
        act = action_for(c.findtext("group"), c.findtext("key"), c.findtext("description"))
        if not act or (typ, ch, num) in seen:
            continue
        seen.add((typ, ch, num))
        bindings.append({"type": typ, "channel": ch, "number": num, "action": act})
    # LSB de controles de 14 bits (CC 32-63 con su MSB en 0-31): Jocker los combina solo
    msb = {(x["channel"], x["number"]): x["action"] for x in bindings if x["type"] == "cc" and x["number"] < 32}
    bindings = [x for x in bindings if not (x["type"] == "cc" and 32 <= x["number"] < 64
                                            and msb.get((x["channel"], x["number"] - 32)) == x["action"])]
    out = {"format": "jocker-mx-midi", "version": 1, "name": name, "ticksPerTurn": ticks, "jogEncoding": jog,
           "ledFeedback": True, "source": "Convertido del mapeo de Mixxx" + (f" de {author}" if author else "") + " (GPL-2.0+)",
           "bindings": bindings}
    with open(dst, "w", encoding="utf-8") as f:
        json.dump(out, f, ensure_ascii=False, indent=1)
        f.write("\n")
    return bindings


if __name__ == "__main__":
    args = sys.argv[1:]
    ticks, jog = 400, "auto"
    if "--ticks" in args:
        i = args.index("--ticks"); ticks = int(args[i + 1]); del args[i:i + 2]
    if "--jog" in args:
        i = args.index("--jog"); jog = args[i + 1]; del args[i:i + 2]
    if len(args) != 3:
        sys.exit(__doc__)
    b = convert(args[0], args[1], args[2], ticks, jog)
    acts = sorted({x["action"] for x in b})
    print(f"{len(b)} controles: {', '.join(acts)}")

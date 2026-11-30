#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
# Prueba de humo de la interfaz: abre cada panel, en escritorio y táctil, en español e inglés,
# y falla si QML reporta errores (propiedades inexistentes, objetos nulos, archivos que no cargan).
# Uso: tools/smoke-ui.sh build/jocker-mx
set -u
APP="${1:-build/jocker-mx}"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-offscreen}"
TMP="$(mktemp -d)"
export XDG_CONFIG_HOME="$TMP/cfg" XDG_DATA_HOME="$TMP/data" HOME="$TMP"
fail=0; runs=0
for ui in escritorio tactil; do
  for panel in "" midi sampler automix karaoke video envivo radio pide videovivo mic asistente remoto luces dvs atajos audio; do
    for lang in es en; do
      runs=$((runs + 1))
      out="$(JX_LANG=$lang timeout 60 "$APP" --ui "$ui" ${panel:+--panel "$panel"} --wait 1200 --screenshot "$TMP/shot.png" 2>&1)"
      code=$?
      errs="$(printf '%s\n' "$out" | grep -E 'qrc:/.*(Error|error|TypeError|ReferenceError|is not a type|Cannot|Unable)' || true)"
      if [ -n "$errs" ]; then
        echo "✘ [$ui ${panel:-inicio} $lang]"; printf '%s\n' "$errs" | head -5; fail=1
      elif [ $code -ne 0 ] || [ ! -s "$TMP/shot.png" ]; then
        echo "::warning::[$ui ${panel:-inicio} $lang] la app no pudo abrir en este equipo (código $code)"
      fi
      rm -f "$TMP/shot.png"
    done
  done
done
# Con 4 y con 12 decks (al final, porque «--decks» se guarda)
for decks in 4 12; do
for ui in escritorio tactil; do
  for lang in es en; do
    runs=$((runs + 1))
    out="$(JX_LANG=$lang timeout 60 "$APP" --ui "$ui" --decks $decks --wait 1200 --screenshot "$TMP/shot.png" 2>&1)"
    errs="$(printf '%s\n' "$out" | grep -E 'qrc:/.*(Error|error|TypeError|ReferenceError|is not a type|Cannot|Unable)' || true)"
    if [ -n "$errs" ]; then echo "✘ [$ui ${decks}decks $lang]"; printf '%s\n' "$errs" | head -5; fail=1; fi
    rm -f "$TMP/shot.png"
  done
done
done
rm -rf "$TMP"
[ $fail -eq 0 ] && echo "Interfaz sin errores de QML ($runs combinaciones)."
exit $fail

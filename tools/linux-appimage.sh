#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
# Empaqueta Jocker-MX para cualquier Linux x86_64 (glibc 2.35+: Ubuntu 22.04+, Zorin 17+, Mint 21+, Fedora 36+…)
# con su propio Qt incluido: un AppImage y un .tar.gz portátil. No depende de las versiones de Qt o FFmpeg del sistema.
# Uso: tools/linux-appimage.sh <carpeta de compilación> <versión>   (requiere QT_ROOT_DIR o qmake en el PATH)
set -euo pipefail
BUILD="${1:?carpeta de compilación}"
VER="${2:?versión}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$PWD"
WORK="$(mktemp -d)"
APPDIR="$WORK/Jocker-MX"

DESTDIR="$APPDIR" cmake --install "$BUILD" --prefix /usr

cd "$WORK"
base=https://github.com/linuxdeploy
curl -fsSLo linuxdeploy "$base/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
curl -fsSLo linuxdeploy-plugin-qt "$base/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
curl -fsSLo appimagetool https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
chmod +x linuxdeploy linuxdeploy-plugin-qt appimagetool

export QMAKE="${QMAKE:-${QT_ROOT_DIR:+$QT_ROOT_DIR/bin/qmake}}"
export QML_SOURCES_PATHS="$ROOT/qml"
# X11 y Wayland (con sus integraciones de ventanas), métodos de entrada (compose, ibus) y lectores de imagen
export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so;libqwayland-egl.so"
export EXTRA_QT_MODULES="waylandclient"
export APPIMAGE_EXTRACT_AND_RUN=1
PATH="$WORK:$PATH" ./linuxdeploy --appdir "$APPDIR" --plugin qt \
  -d "$APPDIR/usr/share/applications/jocker-mx.desktop" \
  -i "$APPDIR/usr/share/icons/hicolor/256x256/apps/jocker-mx.png"

echo "Plataformas incluidas:"; ls "$APPDIR/usr/plugins/platforms" || true

ARCH=x86_64 ./appimagetool "$APPDIR" "$OUT/jocker-mx-$VER-x86_64.AppImage"
tar -C "$WORK" -czf "$OUT/jocker-mx-$VER-linux-x86_64.tar.gz" Jocker-MX
ls -la "$OUT"/jocker-mx-"$VER"-*

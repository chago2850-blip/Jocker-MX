#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
# SPDX-License-Identifier: GPL-3.0-or-later
"""Dibuja las piezas de los controles (perillas, tiradores de fader, platos y medidor) en resources/ui.

Todo es procedural: distancias con signo, normales y una luz desde arriba. Se pintan una sola vez aquí y la app sólo
las gira o desplaza en la GPU, así que mover un control no vuelve a dibujar nada.

Uso:  pip install numpy pillow && python3 tools/render_controls.py
"""
import os

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "resources/ui")
SS = 3          # sobremuestreo
RNG = np.random.default_rng(7)


def grid(w, h):
    y, x = np.mgrid[0:h * SS, 0:w * SS].astype(np.float32)
    return (x + .5) / SS, (y + .5) / SS


def cov(d):
    """Cobertura (0-1) de una distancia con signo en píxeles; el sobremuestreo hace el resto del suavizado."""
    return np.clip(.5 - d * SS, 0, 1)


def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def rbox(x, y, cx, cy, hw, hh, r):
    qx, qy = np.abs(x - cx) - hw + r, np.abs(y - cy) - hh + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


class Layer:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.rgb = np.zeros((h * SS, w * SS, 3), np.float32)      # premultiplicado
        self.a = np.zeros((h * SS, w * SS), np.float32)

    def paint(self, alpha, color):
        c = np.asarray(color, np.float32)
        if c.ndim == 0:
            c = np.repeat(c, 3)
        if c.ndim == 2:
            c = np.repeat(c[..., None], 3, 2)
        alpha = np.clip(alpha, 0, 1)
        self.rgb = c * alpha[..., None] + self.rgb * (1 - alpha[..., None])
        self.a = alpha + self.a * (1 - alpha)

    def save(self, name):
        s = lambda v: v.reshape(self.h, SS, self.w, SS, -1).mean((1, 3))
        rgb, a = s(self.rgb), s(self.a[..., None])
        rgb = np.where(a > 1e-4, rgb / np.maximum(a, 1e-4), 0)
        im = np.concatenate([np.clip(rgb, 0, 1), np.clip(a, 0, 1)], 2)
        noise = RNG.random(im.shape[:2] + (1,)) - .5               # evita bandas en los degradados
        im[..., :3] += noise * (1.2 / 255)
        path = os.path.join(OUT, name)
        Image.fromarray((np.clip(im, 0, 1) * 255 + .5).astype(np.uint8), "RGBA").save(path, optimize=True)
        print(path, os.path.getsize(path) // 1024, "KB")


def knob():
    n, c = 192, 96.0
    x, y = grid(n, n)
    dx, dy = x - c, y - c
    r, th = np.hypot(dx, dy), np.arctan2(dy, dx)
    R = 70.0
    # Base fija: sombra, faldón estriado y tapa iluminada desde arriba
    L = Layer(n, n)
    sh = np.hypot(dx, dy - 9)
    L.paint(.62 * (1 - smooth(R - 12, R + 20, sh)), 0.0)
    L.paint(cov(r - R), .035)
    knurl = .5 + .5 * np.cos(th * 48)
    up = .5 - .5 * dy / np.maximum(r, 1)                             # 1 arriba, 0 abajo
    L.paint(cov(r - (R - 1.5)), .055 + .20 * up ** 2 * (.45 + .55 * knurl))
    L.paint(cov(r - (R - 9)), .03)
    top = .215 - .105 * smooth(-R, R, dy) + .012 * np.cos(2 * th)
    L.paint(cov(r - (R - 10.5)), top)
    rim = np.exp(-((r - (R - 12)) / 1.5) ** 2) * up ** 3
    L.paint(cov(r - (R - 10.5)) * rim * .55, .75)
    L.save("knob-base.png")
    # Pieza que gira: lomo de agarre con la línea indicadora (apunta hacia arriba)
    P = Layer(n, n)
    half = 13.5 + 5.5 * (dy + R) / (2 * R)                           # se ensancha hacia atrás
    d = np.maximum(np.abs(dx) - half, r - (R - 11))
    P.paint(.5 * (1 - smooth(-2, 9, d)), 0.0)
    side = dx / half
    face = .20 + .05 * (1 - smooth(.0, .62, np.abs(side)))
    bevel = smooth(.62, .74, np.abs(side))
    face = face * (1 - bevel) + bevel * np.where(side < 0, .42, .085)
    P.paint(cov(d), face)
    line = rbox(x, y, c, c - 37, 3.1, 22.5, 3)
    P.paint(cov(line - 1.4) * .7, 0.02)
    P.paint(cov(line), .97)
    P.save("knob-pointer.png")


def caps():
    """Tiradores: 34 × 24 y 24 × 34 unidades a 4×, con 6 unidades de margen para la sombra."""
    k, m = 4, 6
    for name, w, h in (("cap-v.png", 34, 24), ("cap-h.png", 24, 34)):
        W, H = (w + 2 * m) * k, (h + 2 * m) * k
        x, y = grid(W, H)
        cx, cy, hw, hh = W / 2, H / 2, w * k / 2, h * k / 2
        L = Layer(W, H)
        s = rbox(x, y, cx, cy + 9, hw, hh, 14)
        L.paint(.7 * (1 - smooth(-14, 15, s)), 0.0)
        d = rbox(x, y, cx, cy, hw, hh, 11)
        L.paint(cov(d), .03)
        vert = w > h
        t = (y - cy) / hh if vert else (x - cx) / hw                 # eje del recorrido
        v = (y - cy) / hh
        # perfil: rampas a los lados y centro hundido, como el tirador de una consola
        if vert:
            body = np.where(t < 0, .36 - .17 * smooth(-1, -.25, t), .10 + .10 * smooth(1, .3, t))
        else:
            body = (.27 - .13 * smooth(-1, 1, v)) * (1 - .28 * smooth(.3, 1, np.abs(t)))
        groove = .5 + .5 * np.cos(t * (h if vert else w) * 1.05)
        body = body * (1 - .26 * groove * (np.abs(t) > .30) * (np.abs(t) < .88))
        L.paint(cov(d + 4), body)
        L.paint(cov(d + 4) * np.exp(-((d + 5.5) / 1.6) ** 2) * smooth(.2, -1, v) * .6, .85)
        ax, ay = (hw - 13, 6.2) if vert else (6.2, hh - 13)
        slot = rbox(x, y, cx, cy, ax + 3, ay + 3.4, 5)
        L.paint(cov(slot), .025)
        L.paint(cov(rbox(x, y, cx, cy, ax, ay, 4)), .96 - .10 * smooth(-1, 1, v))
        L.save(name)


def jog():
    n, c = 640, 320.0
    x, y = grid(n, n)
    dx, dy = x - c, y - c
    r, th = np.hypot(dx, dy), np.arctan2(dy, dx)
    up = .5 - .5 * dy / np.maximum(r, 1)
    R = 306.0
    L = Layer(n, n)
    L.paint(.75 * (1 - smooth(R - 6, R + 13, np.hypot(dx, dy - 5))), 0.0)
    # Aro metálico biselado
    L.paint(cov(r - R), .05)
    conic = .5 + .5 * np.cos(2 * (th + np.pi / 2))                    # brillos de metal torneado arriba y abajo
    brushed = np.repeat(RNG.normal(0, 1, (1, 2048)), 1, 0)[0][(r * 3).astype(int) % 2048]
    L.paint(cov(r - (R - 3)), .13 + .16 * conic ** 3 + .10 * up + .006 * brushed)
    L.paint(cov(r - (R - 3)) * np.exp(-((r - (R - 5)) / 2.0) ** 2) * up ** 2 * .8, .85)
    # Canal hundido del anillo luminoso y de los puntos
    L.paint(cov(r - (R - 14)), .03)
    L.paint(cov(r - (R - 16)), .075 + .035 * (1 - up))
    L.paint(cov(r - (R - 52)), .02)
    L.paint(cov(r - (R - 54)), .17 + .12 * up)
    # Vinilo: surcos y reflejo anisótropo fijo (la luz no gira con el disco)
    V = R - 58
    g = np.sin(r * 2.05) * .5 + np.sin(r * .83 + 1.3) * .3
    gap = np.zeros_like(r)
    for q in (.52, .66, .79, .91):
        gap += np.exp(-((r - V * q) / 2.6) ** 2)
    sheen = np.abs(np.cos(th + .75)) ** 22 + .55 * np.abs(np.cos(th + .75 + np.pi / 2.6)) ** 30
    vin = .052 + .010 * g + (.17 + .035 * g) * sheen * smooth(V * .3, V * .7, r) - .03 * gap
    L.paint(cov(r - V), np.clip(vin, .015, 1))
    L.paint(cov(r - V) * np.exp(-((r - (V - 1.6)) / 1.4) ** 2) * up * .5, .6)
    # Asiento de la etiqueta
    L.paint(cov(r - V * .455), .02)
    L.paint(cov(r - (V * .455 - 2)), .16 - .07 * smooth(-90, 90, dy))
    L.save("jog-base.png")
    # Puntos estroboscópicos del aro: giran con la pista
    D = Layer(n, n)
    for ring, count, size, lum in ((R - 26, 90, 2.9, .74), (R - 37, 84, 2.1, .46)):
        a = (th / (2 * np.pi) * count) % 1 - .5
        d = np.hypot(a * 2 * np.pi * ring / count, r - ring) - size
        D.paint(cov(d), lum)
    D.save("jog-dots.png")


def meter():
    """Medidor maestro: trama de puntos que se afina hacia la derecha; se recorta según el nivel."""
    cols, k = 24, 20                                                 # 120 × 10 unidades a 4×
    W, H = cols * k, 40
    x, y = grid(W, H)
    L = Layer(W, H)
    f = x / W
    a, b, z = np.array([.98, .62, .22]), np.array([.96, .39, .16]), np.array([.93, .17, .16])
    t = smooth(.25, .72, f)[..., None]
    u = smooth(.80, .92, f)[..., None]
    col = (a * (1 - t) + b * t) * (1 - u) + z * u
    for row in range(2):
        off = .5 * (row % 2)
        i = np.floor(x / k + off)
        ccx, ccy = (i + .5 - off) * k, 10 + row * 20
        size = 9.2 - 4.0 * smooth(.0, 1, ccx / W)
        L.paint(cov(np.abs(x - ccx) + np.abs(y - ccy) - size * 1.18), col)
    L.save("meter-dots.png")
    # Separaciones de los LED del medidor vertical (mosaico de 4 unidades)
    t = np.zeros((4, 4, 4), np.uint8)
    t[3, :] = (13, 14, 15, 255)
    Image.fromarray(t, "RGBA").save(os.path.join(OUT, "meter-gaps.png"))


os.makedirs(OUT, exist_ok=True)
knob()
caps()
jog()
meter()

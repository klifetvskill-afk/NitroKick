#!/usr/bin/env python3
"""Erzeugt die Karten von Umbra als ASCII-Raster (source/maps_data.h) und prueft die Erreichbarkeit.

Legende (siehe level.c):
  #  Wand            .  Boden (Ebene 0)   -  Weg (Ebene 0)   `  Asche (Ebene 0)
  ,  Boden Ebene 1   ;  Ebene 2           :  Ebene 3         _  Ebene -1
  /  Rampe           (Leerzeichen) Grube  ~  Wasser           ^  Lava
  T  Baum/Saeule     g  Grabstein         R  Fels             %  rissige Wand (Bombe)
  D  Tuer (kleiner Schluessel)   B  Bosstuer (grosser Schluessel)   0  Siegeltor   1-9 Gitter (Gruppe)
  >  Durchgang       P  Block            C  Truhe            S  Lichtschrein   t  Feuerschale
  c  Kristallschalter  e  Augenschalter  p  Druckplatte      O  Hakenpfosten   *  Topf
  N  NPC             @  Start            M  Spiegel
  h Hohlwicht  d Schattenhund  a Knochenschuetze  k Steinwaechter  w Irrlicht  b Boss
"""
import math, random, sys, os
from collections import deque

MAPS = ['MAP_OVER', 'MAP_FOREST', 'MAP_CRYPT', 'MAP_ASH', 'MAP_TOWER']


class M:
    def __init__(self, name, w, h, fill='#'):
        self.name, self.w, self.h = name, w, h
        self.g = [[fill] * w for _ in range(h)]
        self.meta = {}

    def get(self, x, z):
        return self.g[z][x] if 0 <= x < self.w and 0 <= z < self.h else '#'

    def set(self, x, z, ch, meta=None):
        if 0 <= x < self.w and 0 <= z < self.h:
            self.g[z][x] = ch
            if meta is not None:
                self.meta[(x, z)] = meta
            elif (x, z) in self.meta:
                del self.meta[(x, z)]

    def rect(self, x0, z0, x1, z1, ch):
        for z in range(z0, z1 + 1):
            for x in range(x0, x1 + 1):
                self.set(x, z, ch)

    def ell(self, cx, cz, rx, rz, ch, only=None):
        for z in range(int(cz - rz) - 1, int(cz + rz) + 2):
            for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
                if ((x - cx) / rx) ** 2 + ((z - cz) / rz) ** 2 <= 1.0:
                    if only is None or self.get(x, z) in only:
                        self.set(x, z, ch)

    def path(self, pts, ch, width=1, only=None):
        for (ax, az), (bx, bz) in zip(pts, pts[1:]):
            n = max(abs(bx - ax), abs(bz - az)) * 2 + 1
            for i in range(n + 1):
                t = i / n
                x, z = ax + (bx - ax) * t, az + (bz - az) * t
                for dz in range(-(width // 2), width - width // 2):
                    for dx in range(-(width // 2), width - width // 2):
                        xx, zz = int(round(x)) + dx, int(round(z)) + dz
                        if only is None or self.get(xx, zz) in only:
                            self.set(xx, zz, ch)

    def scatter(self, ch, prob, on='.', seed=1, region=None, keep=2):
        rnd = random.Random(seed)
        x0, z0, x1, z1 = region or (0, 0, self.w - 1, self.h - 1)
        for z in range(z0, z1 + 1):
            for x in range(x0, x1 + 1):
                if self.get(x, z) == on and rnd.random() < prob:
                    # Wege und Objekte frei halten
                    ok = all(self.get(x + dx, z + dz) not in '-@SN>CDB0123456789%P' for dx in range(-keep, keep + 1) for dz in range(-keep, keep + 1))
                    if ok:
                        self.set(x, z, ch)

    def edge_trees(self, prob, seed=3, floors='.,-'):
        # Waende, die an Boden grenzen, werden teilweise zu Baeumen (Waldrand)
        rnd = random.Random(seed)
        cand = []
        for z in range(1, self.h - 1):
            for x in range(1, self.w - 1):
                if self.g[z][x] == '#' and any(self.get(x + dx, z + dz) in floors for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    cand.append((x, z))
        for x, z in cand:
            if rnd.random() < prob:
                self.set(x, z, 'T')

    def rows(self):
        return [''.join(r) for r in self.g]


# ---------------------------------------------------------------- Oberwelt
def overworld():
    m = M('Veyra', 64, 58)
    # Dorf
    m.ell(32, 31, 12.5, 8.5, '.')
    # Turmplateau (Ebene 2) mit Rampe und Siegeltor
    m.rect(24, 2, 39, 10, ';')
    m.ell(31.5, 6, 9, 5.5, ';')
    m.rect(30, 11, 33, 13, '/')
    m.rect(30, 14, 33, 14, '0')
    m.rect(30, 15, 33, 23, '.')
    m.set(31, 1, '>', ('MAP_TOWER', 'in'))
    m.set(32, 1, '#')
    m.set(26, 3, 't'); m.set(37, 3, 't')
    # Wald im Westen
    m.ell(12, 21, 10, 13, '.')
    m.path([(21, 30), (14, 25), (8, 17), (3, 14)], '-', 2)
    m.set(1, 14, '>', ('MAP_FOREST', 'in')); m.set(2, 14, '-'); m.set(1, 13, '#'); m.set(1, 15, '#')
    m.scatter('T', 0.16, '.', seed=11, region=(2, 8, 22, 34), keep=1)
    # Friedhof im Osten (umschlossen), Tor mit Augenschalter
    m.rect(44, 6, 58, 20, '.')
    m.rect(43, 5, 59, 5, '#'); m.rect(43, 21, 59, 21, '#'); m.rect(43, 5, 43, 21, '#')
    m.path([(41, 29), (46, 25), (50, 23)], '-', 3, only='.#T')
    m.rect(49, 22, 52, 22, '-')
    m.rect(43, 21, 59, 21, '#')
    m.set(50, 21, '1'); m.set(51, 21, '1')
    m.set(47, 24, 'e', 1)
    for (x, z) in [(46, 8), (49, 8), (52, 8), (55, 8), (46, 12), (55, 12), (46, 16), (49, 16), (52, 17), (56, 16), (49, 12)]:
        m.set(x, z, 'g')
    m.set(59, 11, '>', ('MAP_CRYPT', 'in')); m.set(58, 11, '.')
    m.set(52, 12, 'S')
    # Glutfelder im Sueden hinter der rissigen Wand
    m.rect(29, 39, 34, 39, '#')
    m.path([(31, 38), (31, 42)], '-', 2, only='.#')
    m.set(31, 40, '%'); m.set(32, 40, '%')
    m.rect(30, 40, 30, 41, '#'); m.rect(33, 40, 33, 41, '#')
    m.ell(32, 48, 17, 6.5, '`')
    m.rect(31, 42, 32, 43, '`')
    for (cx, cz, rx, rz) in [(22, 47, 3, 2), (41, 46, 2.5, 1.6), (30, 50, 3.2, 1.6), (45, 50, 2, 1.5)]:
        m.ell(cx, cz, rx, rz, '^', only='`')
    m.set(32, 55, '>', ('MAP_ASH', 'in'))
    m.rect(31, 54, 33, 54, '`')
    m.set(30, 54, 't'); m.set(34, 54, 't')
    m.set(37, 45, 'S')
    # Teich
    m.ell(39, 34, 3, 2, '~')
    # Rand
    m.edge_trees(0.55, seed=5)
    m.rect(0, 0, 63, 0, '#'); m.rect(0, 57, 63, 57, '#')
    for z in range(58):
        if m.get(0, z) != '>': m.set(0, z, '#')
        if m.get(63, z) != '>': m.set(63, z, '#')
    # Dorf: Schrein, Leute, Feuer, Ruinen
    m.set(31, 29, 'S')
    m.set(34, 26, 'N', 0)
    m.set(26, 33, 'N', 1)
    m.set(45, 26, 'N', 2)
    m.set(31, 34, '@')
    for (x, z) in [(27, 27), (36, 27), (27, 35), (36, 36)]:
        m.set(x, z, 't')
    for (x, z) in [(23, 30), (40, 30), (24, 36), (38, 25)]:
        m.set(x, z, 'R')
    m.set(29, 36, '*'); m.set(35, 33, '*')
    # Gegner
    for (x, z, c) in [(10, 25, 'h'), (14, 16, 'h'), (6, 20, 'd'), (17, 28, 'h'), (11, 11, 'h'), (4, 25, 'd'),
                      (48, 10, 'w'), (54, 15, 'h'), (50, 18, 'w'), (47, 14, 'h'), (56, 9, 'a'),
                      (24, 48, 'd'), (39, 49, 'd'), (36, 52, 'k'), (27, 51, 'a'), (44, 47, 'h'), (20, 51, 'h'),
                      (14, 33, 'd')]:
        if m.get(x, z) in '.`':
            m.set(x, z, c)
    return m


# ---------------------------------------------------------------- Hain der Dornen
def forest():
    m = M('Hain der Dornen', 48, 52)
    # Bossarena
    m.rect(12, 2, 35, 13, '.')
    for (x, z) in [(16, 5), (31, 5), (16, 10), (31, 10), (23, 3), (24, 12)]:
        m.set(x, z, 'T')
    m.set(23, 7, 'b')
    for (x, z) in [(13, 3), (34, 3), (13, 12), (34, 12)]:
        m.set(x, z, 't')
    m.set(23, 14, 'B')
    # Nordhalle: grosser Schluessel, Ritter, Schrein
    m.rect(14, 15, 33, 22, '.')
    m.set(23, 14, 'B')
    m.set(16, 16, 'C', 'K'); m.set(31, 16, 'C', 'f')
    m.set(23, 18, 'k')
    m.set(30, 21, 'S')
    m.set(15, 21, 't'); m.set(32, 18, 't')
    m.set(23, 23, '3')
    # Innenhof mit Baeumen, erhoehter Mitte
    m.rect(12, 24, 35, 38, '.')
    m.rect(20, 29, 27, 33, ',')
    m.set(23, 28, '/'); m.set(24, 28, '/'); m.set(23, 34, '/'); m.set(24, 34, '/')
    m.scatter('T', 0.10, '.', seed=7, region=(12, 25, 35, 38), keep=1)
    m.set(14, 25, 'e', 3)
    m.set(23, 25, '.'); m.set(24, 25, '.'); m.set(23, 24, '.'); m.set(24, 24, '.')
    for (x, z, c) in [(16, 30, 'h'), (30, 28, 'h'), (25, 36, 'h'), (21, 31, 'h'), (32, 35, 'd')]:
        m.set(x, z, c)
    m.set(33, 37, 'N', 3)
    m.set(20, 37, '*'); m.set(13, 37, '*')
    # Eingang
    m.rect(18, 40, 29, 47, '.')
    m.rect(23, 39, 24, 39, '.')
    m.set(23, 48, '>', ('MAP_OVER', 'forest'))
    m.set(20, 42, 'S')
    m.set(19, 46, 't'); m.set(28, 46, 't')
    m.set(27, 41, '*')
    # Westraum: Kampfraum, Truhe hinter Kampfgitter
    m.rect(2, 26, 10, 36, '.')
    m.rect(11, 30, 11, 31, '.')
    m.rect(4, 26, 4, 29, '#'); m.set(4, 28, '1')
    m.rect(2, 29, 3, 29, '#')
    m.set(3, 27, 'C', 'k')
    for (x, z, c) in [(6, 31, 'd'), (8, 34, 'd'), (7, 28, 'h')]:
        m.set(x, z, c)
    m.set(9, 35, 't')
    # Ostraum: Tuer, Gruben, Blockraetsel
    m.rect(37, 26, 45, 36, '.')
    m.set(36, 31, 'D')
    m.set(41, 28, 'p', 2)
    m.set(41, 33, 'P')
    for x in range(37, 40):
        m.set(x, 30, ' ')
    for x in range(43, 46):
        m.set(x, 30, ' ')
    m.set(41, 25, '2')
    m.set(44, 35, 't')
    # Bogenraum
    m.rect(37, 15, 45, 24, '.')
    m.set(44, 16, 'C', 'b')
    m.set(38, 17, 'a'); m.set(43, 22, 'a')
    m.set(38, 23, 't')
    return m


# ---------------------------------------------------------------- Kristallgruft
def crypt():
    m = M('Kristallgruft', 50, 64)
    m.rect(14, 1, 35, 12, '.')
    for (x, z) in [(17, 4), (32, 4), (17, 10), (32, 10)]:
        m.set(x, z, 'T')
    m.set(24, 6, 'b')
    for (x, z) in [(15, 2), (34, 2), (15, 11), (34, 11), (24, 2)]:
        m.set(x, z, 't')
    m.set(24, 13, 'B')
    # Vorraum mit grossem Schluessel
    m.rect(16, 14, 33, 23, '.')
    m.set(18, 16, 'C', 'K'); m.set(31, 16, 'C', 'f')
    m.set(28, 21, 'S')
    m.set(20, 20, 'a'); m.set(27, 18, 'k')
    m.set(17, 22, 't'); m.set(32, 22, 't')
    m.set(24, 24, '%'); m.set(25, 24, '%')
    # Kluft mit schmaler Bruecke
    m.rect(16, 25, 33, 34, '.')
    m.rect(16, 27, 33, 30, ' ')
    m.rect(24, 27, 25, 30, ',')
    m.set(24, 26, '/'); m.set(25, 26, '/'); m.set(24, 31, '/'); m.set(25, 31, '/')
    m.set(19, 33, 'w'); m.set(30, 32, 'w'); m.set(22, 25, 'w')
    m.set(20, 34, 'N', 4)
    m.set(15, 32, '.')
    m.set(34, 32, 'D')
    # Westraum (Schluessel)
    m.rect(3, 25, 14, 36, '.')
    m.set(4, 26, 'C', 'k')
    m.set(8, 30, 'd'); m.set(11, 34, 'd'); m.set(6, 34, 'h')
    m.set(13, 26, 't')
    m.scatter('T', 0.06, '.', seed=4, region=(3, 25, 14, 36))
    # Ostraum (Bomben, Waechter)
    m.rect(35, 25, 46, 36, '.')
    m.set(45, 34, 'C', 'o')
    m.set(40, 30, 'k')
    m.set(36, 26, 't'); m.set(45, 26, 't')
    m.set(42, 35, '*'); m.set(37, 35, '*')
    # Gitter (Kristallschalter) zwischen Kristallhalle und Kluft
    m.set(24, 35, '1'); m.set(25, 35, '1')
    # Kristallhalle mit Seitenemporen
    m.rect(16, 36, 33, 46, '.')
    m.rect(16, 37, 18, 45, ','); m.rect(31, 37, 33, 45, ',')
    m.set(19, 41, '/'); m.set(30, 41, '/')
    m.set(17, 38, 'c', 1)
    m.set(17, 44, 'a'); m.set(32, 39, 'a')
    m.set(22, 42, 'h'); m.set(28, 40, 'h')
    m.scatter('T', 0.05, '.', seed=9, region=(20, 37, 29, 46))
    # Eingang
    m.rect(24, 47, 25, 47, '.')
    m.rect(20, 48, 29, 54, '.')
    m.set(24, 55, '>', ('MAP_OVER', 'crypt'))
    m.set(21, 49, 'S')
    m.set(20, 54, 't'); m.set(29, 54, 't')
    return m


# ---------------------------------------------------------------- Aschefeste
def ash():
    m = M('Aschefeste', 52, 70)
    m.rect(12, 1, 39, 14, '.')
    for (x, z) in [(15, 4), (36, 4), (15, 11), (36, 11)]:
        m.set(x, z, 'T')
    m.ell(17, 8, 1.6, 2.2, '^'); m.ell(34, 8, 1.6, 2.2, '^')
    m.set(25, 3, 'b')
    for (x, z) in [(13, 2), (38, 2), (13, 13), (38, 13)]:
        m.set(x, z, 't')
    m.set(25, 15, 'B')
    # Landeplatz nach der Lavakluft
    m.rect(14, 16, 37, 21, '.')
    m.set(16, 18, 'C', 'K')
    m.set(34, 18, 'S')
    m.set(25, 21, 'O')
    m.set(14, 20, 't'); m.set(37, 20, 't')
    # Lavakluft
    m.rect(14, 22, 37, 27, '^')
    # Hakenraum
    m.rect(14, 28, 37, 40, '.')
    m.set(26, 28, 'O')
    m.rect(22, 29, 29, 31, '#')
    m.rect(23, 29, 28, 30, '.')
    m.set(25, 29, 'C', 'h')
    m.rect(23, 31, 28, 31, '1')
    for (x, z, c) in [(18, 34, 'k'), (32, 35, 'k'), (16, 39, 'a'), (35, 39, 'a'), (25, 37, 'h')]:
        m.set(x, z, c)
    m.set(15, 29, 't'); m.set(36, 29, 't')
    m.rect(14, 33, 16, 36, '^'); m.rect(35, 31, 37, 34, '^')
    m.set(25, 41, 'D')
    # Lavahalle
    m.rect(14, 42, 37, 52, '.')
    m.ell(19, 47, 3, 2.5, '^'); m.ell(32, 46, 3, 2, '^'); m.ell(26, 50, 2.5, 1.2, '^')
    for (x, z, c) in [(22, 44, 'd'), (29, 49, 'd'), (34, 51, 'h'), (17, 51, 'h')]:
        m.set(x, z, c)
    m.set(14, 43, 't'); m.set(37, 43, 't')
    # Westraum (Schluessel)
    m.rect(2, 42, 12, 52, '.')
    m.set(13, 47, '.')
    m.set(3, 44, 'C', 'k')
    m.set(7, 47, 'k'); m.set(4, 50, 'a')
    m.set(11, 51, 't')
    # Ostraum hinter rissiger Wand
    m.rect(39, 29, 49, 52, '.')
    m.set(38, 47, '%')
    m.ell(44, 40, 3, 5, '^')
    m.set(45, 32, 'C', 'f'); m.set(47, 49, 'C', 'G')
    m.set(42, 36, 'w'); m.set(46, 44, 'w'); m.set(41, 49, 'h')
    # Eingang
    m.rect(25, 53, 26, 53, '.')
    m.rect(20, 54, 31, 60, '.')
    m.set(25, 61, '>', ('MAP_OVER', 'ash'))
    m.set(21, 55, 'S')
    m.set(29, 57, 'N', 5)
    m.set(20, 60, 't'); m.set(31, 60, 't')
    return m


# ---------------------------------------------------------------- Spiegelturm
def tower():
    m = M('Spiegelturm', 40, 58)
    m.rect(5, 1, 34, 11, '.')
    for (x, z) in [(7, 3), (7, 9), (32, 3), (32, 9), (12, 1), (27, 1), (12, 11), (27, 11)]:
        m.set(x, z, 'M')
    m.set(19, 5, 'b')
    for (x, z) in [(6, 2), (33, 2), (6, 10), (33, 10), (19, 1)]:
        m.set(x, z, 't')
    m.rect(18, 12, 21, 12, '.')
    # Vorraum
    m.rect(8, 13, 31, 19, '.')
    m.set(10, 15, 'S')
    m.set(19, 19, 'O')
    m.set(9, 18, 't'); m.set(30, 18, 't'); m.set(9, 14, 't'); m.set(30, 14, 't')
    m.set(25, 16, 'k')
    # Abgrund mit Insel
    m.rect(8, 20, 31, 29, ' ')
    m.rect(18, 23, 21, 26, ',')
    m.set(20, 23, 'O')
    m.set(20, 26, 'O')
    # Spiegelhalle
    m.rect(8, 30, 31, 44, '.')
    m.set(19, 30, 'O')
    for (x, z) in [(10, 33), (29, 33), (10, 41), (29, 41)]:
        m.set(x, z, 'M')
    for (x, z, c) in [(14, 36, 'k'), (25, 36, 'k'), (12, 43, 'a'), (27, 43, 'a'), (19, 38, 'h'), (16, 32, 'w'), (23, 32, 'w')]:
        m.set(x, z, c)
    m.set(30, 31, 'C', 'G')
    # Eingang
    m.rect(18, 45, 21, 45, '.')
    m.rect(13, 46, 26, 52, '.')
    m.set(19, 53, '>', ('MAP_OVER', 'tower'))
    m.set(15, 48, 'S')
    m.set(23, 49, 'N', 6)
    m.set(13, 52, 't'); m.set(26, 52, 't')
    return m


def warp_names(m):
    # Name je Durchgang auf dieser Karte (fuer Zielaufloesung)
    names = {}
    return names


def scan(m, chars):
    out = []
    for z in range(m.h):
        for x in range(m.w):
            if m.g[z][x] in chars:
                out.append((x, z, m.g[z][x], m.meta.get((x, z))))
    return out


def build():
    maps = {'MAP_OVER': overworld(), 'MAP_FOREST': forest(), 'MAP_CRYPT': crypt(), 'MAP_ASH': ash(), 'MAP_TOWER': tower()}
    # Durchgaenge: jede Karte nennt Ziel (Karte, Name). Name 'in' = Eingang der Zielkarte, sonst Name des Durchgangs in der Oberwelt
    # Oberwelt-Durchgaenge heissen nach ihrer Zielkarte
    own = {}
    for key, m in maps.items():
        lst = scan(m, '>')
        names = []
        for (x, z, ch, meta) in lst:
            dest, nm = meta
            if key == 'MAP_OVER':
                names.append({'MAP_FOREST': 'forest', 'MAP_CRYPT': 'crypt', 'MAP_ASH': 'ash', 'MAP_TOWER': 'tower'}[dest])
            else:
                names.append('in')
        own[key] = names
    out = []
    out.append('// Automatisch erzeugt von tools/mapgen.py - nicht von Hand bearbeiten\n')
    for key, m in maps.items():
        sym = key.lower()
        out.append(f'static const char* const {sym}_rows[] = {{\n')
        for r in m.rows():
            out.append('\t"' + r.replace('\\', '\\\\').replace('"', '\\"') + '",\n')
        out.append('\t0,\n};\n')
        chests = ''.join(meta for (_, _, _, meta) in scan(m, 'C'))
        groups = ''.join(str(meta) for (_, _, _, meta) in scan(m, 'cep'))
        npcs = ''.join(str(meta) for (_, _, _, meta) in scan(m, 'N'))
        warps = []
        for (x, z, ch, meta) in scan(m, '>'):
            dest, nm = meta
            idx = own[dest].index(nm)
            warps.append(f'{{ {dest}, {idx} }}')
        out.append(f'static const char {sym}_chests[] = "{chests}";\n')
        out.append(f'static const char {sym}_groups[] = "{groups}";\n')
        out.append(f'static const char {sym}_npcs[] = "{npcs}";\n')
        out.append(f'static const WarpDef {sym}_warps[] = {{ {", ".join(warps) if warps else "{ 0, 0 }"} }};\n\n')
    return maps, ''.join(out)


# ---------------------------------------------------------------- Pruefung: Erreichbarkeit mit Fortschritt
LV = {'.': 0, '-': 0, '`': 0, ',': 1, '=': 1, ';': 2, ':': 3, '_': -1}
SOLID = set('#TgR%DB0123456789PCSt ceO~^')


def level_of(m, x, z, cache):
    if (x, z) in cache:
        return cache[(x, z)]
    ch = m.get(x, z)
    if ch in LV:
        return LV[ch]
    return None


def check(maps):
    ok = True
    for key, m in maps.items():
        w = [r for r in m.rows() if len(r) != m.w]
        if w:
            print(key, 'Zeilenlaengen falsch'); ok = False
        # einfacher Flood-Fill: alle begehbaren Zellen (ohne Hoehenregeln) zaehlen, Tore/Tueren als begehbar
        start = None
        for z in range(m.h):
            for x in range(m.w):
                if m.g[z][x] in '>@':
                    start = (x, z)
        seen = set([start]); q = deque([start])
        walk = set('.-`,=;:_/>@NhdakwbSCpPt*cOe%DB0123456789')
        while q:
            x, z = q.popleft()
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = (x + dx, z + dz)
                if n not in seen and m.get(*n) in walk:
                    seen.add(n); q.append(n)
        # Hakenpfosten verbinden ueber Gruben/Lava
        posts = [(x, z) for z in range(m.h) for x in range(m.w) if m.g[z][x] == 'O']
        changed = True
        while changed:
            changed = False
            for p in posts:
                if p in seen:
                    for p2 in posts:
                        if p2 not in seen and math.hypot(p[0] - p2[0], p[1] - p2[1]) <= 8:
                            seen.add(p2); q.append(p2); changed = True
            while q:
                x, z = q.popleft()
                for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    n = (x + dx, z + dz)
                    if n not in seen and m.get(*n) in walk:
                        seen.add(n); q.append(n)
        miss = [(x, z, m.g[z][x]) for z in range(m.h) for x in range(m.w) if m.g[z][x] in 'CSbN>' and (x, z) not in seen]
        if miss:
            print(key, 'nicht erreichbar:', miss); ok = False
        print(f'{key}: {m.w}x{m.h}, Truhen "{"".join(meta for (_, _, _, meta) in scan(m, "C"))}", Gegner {len(scan(m, "hdakw"))}')
    return ok


if __name__ == '__main__':
    maps, src = build()
    good = check(maps)
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, '..', 'source', 'maps_data.h'), 'w') as f:
        f.write(src)
    if '-p' in sys.argv:
        for key, m in maps.items():
            print(key)
            print('\n'.join(m.rows()))
    sys.exit(0 if good else 1)

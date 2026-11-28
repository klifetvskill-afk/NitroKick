# NitroKick

**3D-Autofußball für den (New) Nintendo 3DS / 2DS**: Homebrew mit eigenen Modellen, eigener Physik und eigenen Arenen.

![Screenshots](meta/screenshots.png)

## Features
- **3D-Grafik** (citro3d) in Seitenansicht: Fahren, Springen, Flips, Boost, Fliegen, Fahren an Wänden und Decke
- **Spielerzahl einstellbar:** 1 gegen 1, 2 gegen 2 oder 3 gegen 3 (Mitspieler und Gegner sind Bots)
- **3 Bot-Stufen:** Anfänger, Profi, Champion (macht auch Luftangriffe)
- **5 Arenen:**
  1. **Stadion**: klassische Arena bei Tag
  2. **Neon-City**: kleine Arena, schnelle Tore
  3. **Wüstenarena**: riesig und weit
  4. **Eispalast**: spiegelglatter Boden
  5. **Orbit**: geringe Schwerkraft im All
- **Garage:** 4 Karosserien, 6 Lackfarben pro Team, 12 Akzentfarben, 4 Felgen, 5 Aufsätze, 8 Boost-Farben
- Spielzeit 2, 3 oder 5 Minuten, Verlängerung mit Golden Goal
- Statistik (Siege, Niederlagen, Tore), Soundeffekte, Minikarte auf dem Touchscreen
- Speicherstand: `sdmc:/3ds/NitroKick/save.bin`

## Installation per QR-Code (FBI)
1. Auf dem 3DS **FBI** öffnen → **Remote Install** → **Scan QR Code**
2. Den QR-Code unten scannen und die Installation bestätigen
3. NitroKick erscheint im HOME-Menü

![QR-Code fuer FBI](meta/qr_fbi.png)

Download-Link: https://github.com/klifetvskill-afk/NitroKick/releases/latest/download/NitroKick.cia

Falls der QR-Download nicht klappt: `NitroKick.cia` von der Releases-Seite auf die SD-Karte kopieren und in FBI über **SD → Datei → Install CIA** installieren. Alternativ läuft auch `NitroKick.3dsx` über den Homebrew Launcher.

> **Ton:** Für Soundeffekte braucht der 3DS die DSP-Firmware (`sdmc:/3ds/dspfirm.cdc`). Bei Luma3DS einmal das Homebrew **DSP1** ausführen. Ohne die Datei läuft das Spiel trotzdem, nur ohne Ton.

## Steuerung
| Taste | Aktion |
|---|---|
| Schiebepad / Steuerkreuz | Fahren; in der Luft drehen. Gedrückt halten = an Wand und Decke weiterfahren |
| A oder X | Springen; nochmal = Doppelsprung; mit Richtung = Flip (harter Schuss) |
| B, R oder ZR | Boost (auch zum Fliegen) |
| L oder ZL | Luftrolle (Richtung wechseln) |
| Y | Ball-/Autokamera |
| START | Pause |

Gelbe Kugeln am Boden füllen den Boost auf (große Kugel = 100).

## Selbst bauen
Benötigt [devkitPro](https://devkitpro.org) mit `3ds-dev` (devkitARM, libctru, citro3d, citro2d).
```sh
make          # NitroKick.3dsx
make cia      # NitroKick.cia (braucht makerom, optional bannertool)
```
GitHub Actions baut bei jedem Push automatisch `.3dsx` und `.cia`. Jeder Push auf `main` veröffentlicht automatisch ein neues Release.

### Tests am PC
Die Spiellogik ist plattformunabhängig und lässt sich ohne 3DS testen:
```sh
gcc -O2 -o sim pc/sim_test.c source/game.c -lm && ./sim                 # Bots gegen Bots, alle Arenen
gcc -O2 -o shots pc/shots.c pc/gfx_soft.c source/scene.c source/mesh.c source/game.c -lm && ./shots .   # Screenshots (Software-Renderer)
```

## Projektaufbau
| Datei | Inhalt |
|---|---|
| `source/game.c` | Physik, Kollisionen, Bot-KI, Regeln |
| `source/scene.c` | prozedurale 3D-Modelle (Autos, Ball, Arenen) und Kamera |
| `source/gfx_3ds.c`, `vshader.v.pica` | citro3d-Renderer mit Beleuchtung im Vertex-Shader |
| `source/main.c` | Menüs, HUD, Eingabe, Speicherstand |
| `source/audio.c` | synthetisierte Soundeffekte (NDSP) |
| `pc/` | Tests und Software-Renderer für den PC |

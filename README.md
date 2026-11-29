# NitroKick

Homebrew für den (New) Nintendo 3DS / 2DS, mit eigenen Modellen, eigener Physik und eigenen Arenen.

![Screenshots](meta/screenshots.png)

> **Neu: [UMBRA: Schatten von Veyra](umbra/README.md)**, ein düsteres 3D-Action-Adventure für den New 3DS / New 2DS XL: Souls-artige Kämpfe, Dungeons mit Rätseln, Bosse, Begleiter Lumi, Steuerung mit C-Stick. Installation per QR-Code, siehe [umbra/README.md](umbra/README.md).
>
> **[NeonDash](neondash/README.md)**, ein 3D-Endlos-Runner für den 3DS: drei Gleise, springen, rutschen, Münzen und Power-ups. Installation ebenfalls per QR-Code, siehe [neondash/README.md](neondash/README.md).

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
- Tore mittig in der Seitenwand mit 90°-Kanten (Ball muss hochgeschossen werden), Boost lädt sich am Boden auf, Flip-Resets
- **Profil:** Spielername (3DS-Tastatur), Profilbild (8 Symbole, 12 Farben), Profilbanner (6 Muster, 8 Farbkombis); Hauptmenü zeigt dein Auto im Showroom
- 5 Torjubel zur Wahl (Klassisch, Fontäne, Schockwelle, Feuerwerk, Konfetti), Spezialschuss-Tore werden angesagt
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

## Steuerung (wie Sideswipe am Controller)
| Taste | Aktion |
|---|---|
| Schiebepad | Fahren; in der Luft zeigt die Autonase in Stick-Richtung. Gedrückt halten = an Wand und Decke weiterfahren |
| A | Springen; nochmal = Doppelsprung; mit Richtung = Flip in jede Richtung (auch hoch/runter) |
| B | Boost (auch zum Fliegen, in der Luft extra stark) |
| L / R antippen | 180-Grad-Wende |
| L / R halten | Air Roll nach links / rechts |
| START | Pause |

- Boost lädt sich automatisch auf, solange du am Boden (oder an der Wand) fährst.
- **Flip-Reset:** Landest du in der Luft mit allen Rädern auf dem Ball, bekommst du deinen Flip zurück.
- Autos fahren durcheinander hindurch (keine Kollisionen untereinander).
- **Purple Shot:** springen, während die Unterseite des Autos den Ball berührt → Ball schießt lila leuchtend vom Unterboden weg.
- **Gold Shot:** springen, während das Heck den Ball berührt → Ball schießt golden nach hinten weg.
- **Kritischer Schuss:** Flip trifft den Ball ganz am Anfang mit der Front → extra Wucht.
- **Pinch:** Ball mit Tempo zwischen Auto und Wand/Boden einklemmen → Ball schießt an der Wand entlang heraus.

## Selbst bauen
Benötigt [devkitPro](https://devkitpro.org) mit `3ds-dev` (devkitARM, libctru, citro3d, citro2d).
```sh
make          # NitroKick.3dsx
make cia      # NitroKick.cia (braucht makerom, optional bannertool)
```
GitHub Actions baut bei jedem Push automatisch `.3dsx` und `.cia`. Jeder Push auf `main` veröffentlicht automatisch ein neues Release.

### Tests am PC
`pc/tests/` enthält Mechanik-Tests (Spezialschüsse, Landung, Wende/Air Roll, Flip-Reset, Eigentor-Analyse der Bots):
```sh
gcc -O2 -Isource -o t pc/tests/spezialschuesse.c source/game.c -lm && ./t
```
Menü-Screenshots (Oberfläche wird am PC als Zeichenbefehle protokolliert und mit Python gerendert):
```sh
gcc -O2 -o ui pc/ui_shots.c pc/ui_log.c pc/audio_stub.c pc/gfx_soft.c source/ui.c source/scene.c source/mesh.c source/game.c -lm && ./ui out && python3 pc/render_ui.py out
```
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
| `source/ui.c` | Menüs, HUD, Spielablauf, Speicherstand (plattformunabhängig) |
| `source/main.c` | 3DS-Start, Eingabe, Tastatur, citro2d-Zeichenfunktionen |
| `source/audio.c` | synthetisierte Soundeffekte (NDSP) |
| `pc/` | Tests und Software-Renderer für den PC |

# NeonDash

**3D-Endlos-Runner für den (New) Nintendo 3DS / 2DS**: eigenes Homebrew mit eigenen Figuren, eigener Stadt und prozedural erzeugter Strecke.

![Screenshots](meta/screenshots.png)

## Installation per QR-Code (FBI)
1. Auf dem 3DS **FBI** öffnen → **Remote Install** → **Scan QR Code**
2. Den QR-Code unten scannen und die Installation bestätigen
3. NeonDash erscheint im HOME-Menü

![QR-Code fuer FBI](meta/qr_fbi.png)

Download-Link: https://github.com/klifetvskill-afk/NitroKick/releases/latest/download/NeonDash.cia

Falls der QR-Download nicht klappt: `NeonDash.cia` von der Releases-Seite auf die SD-Karte kopieren und in FBI über **SD → Datei → Install CIA** installieren. Alternativ läuft `NeonDash.3dsx` über den Homebrew Launcher.

> **Ton:** Für Musik und Soundeffekte braucht der 3DS die DSP-Firmware (`sdmc:/3ds/dspfirm.cdc`). Bei Luma3DS einmal das Homebrew **DSP1** ausführen. Ohne die Datei läuft das Spiel trotzdem, nur ohne Ton.

## Spielprinzip
Du rennst auf drei Gleisen durch die Stadt, weichst Hindernissen aus und sammelst Münzen. Das Tempo steigt immer weiter.
- **Hindernisse:** tiefe Sperre (springen), hohe Schranke (rutschen), Wand (ausweichen), Schwebewaggons (ausweichen oder über die Rampe aufs Dach laufen), entgegenkommende Waggons
- **Stolpern:** Seitlich anecken bringt dich ins Stolpern, beim zweiten Mal kurz danach ist der Lauf vorbei
- **Power-ups:** Magnet, Jetpack, Sprungfedern, Doppelpunkte, Schild
- **Shop:** Power-ups mit Münzen verlängern (je 5 Stufen)
- **4 Läufer:** Nova, Kito, Byte (Roboter), Juna, freischaltbar mit Münzen
- **4 Zonen** wechseln sich ab: Abendstadt, Hafenviertel, Neon-City, Grünpark
- **Weiterlaufen** nach einem Unfall gegen Münzen (wird jedes Mal teurer)
- Punkte-Multiplikator steigt mit der Strecke, Highscore und Münzkonto werden gespeichert: `sdmc:/3ds/NeonDash/save.bin`
- Eigene Musikschleife und Soundeffekte (synthetisiert)

## Steuerung
| Taste | Aktion |
|---|---|
| Links / Rechts (Steuerkreuz oder Schiebepad), L / R | Spur wechseln |
| Oben, A oder X | Springen |
| Unten, B oder Y | Rutschen (in der Luft: schnell landen) |
| Touchscreen wischen | ← → Spur, ↑ Springen, ↓ Rutschen |
| START oder Pause-Symbol | Pause |

## Selbst bauen
Benötigt [devkitPro](https://devkitpro.org) mit `3ds-dev` (devkitARM, libctru, citro3d, citro2d).
```sh
cd neondash
make          # NeonDash.3dsx
make cia      # NeonDash.cia (braucht makerom, optional bannertool)
```
GitHub Actions baut NeonDash zusammen mit NitroKick bei jedem Push, jeder Push auf `main` veröffentlicht ein Release mit beiden Spielen.

### Tests am PC
```sh
cd neondash/pc
gcc -O2 -o sim sim.c ../source/run.c -lm && ./sim     # Bot läuft 40 Runden (prüft, ob die Strecke schaffbar ist)
gcc -O2 -o shots shots.c gfx_soft.c ../source/world.c ../source/run.c ../source/mesh.c -lm && ./shots .   # Screenshots
```

## Projektaufbau
| Datei | Inhalt |
|---|---|
| `source/run.c` | Laufphysik, Kollisionen, Streckengenerator (immer mindestens ein sicherer Weg), Power-ups |
| `source/world.c` | prozedurale 3D-Modelle (Läufer, Waggons, Stadt) und Kamera |
| `source/gfx_3ds.c`, `vshader.v.pica` | citro3d-Renderer mit Beleuchtung und Nebel im Vertex-Shader |
| `source/main.c` | Menüs, Shop, HUD, Eingabe (Tasten + Wischen), Speicherstand |
| `source/audio.c` | synthetisierte Soundeffekte und Musik (NDSP) |
| `pc/` | Bot-Test, Software-Renderer, Banner/Icon-Generator |

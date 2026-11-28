# UMBRA: Schatten von Veyra

**3D-Action-Adventure für den New Nintendo 3DS / New 2DS XL.** Düstere Dämmerwelt, Souls-artige Kämpfe, Dungeons mit Rätseln, Schlüsseln, Gegenständen und Wächtern. Eigene Welt, eigene Figuren, eigene Musik, alles im Code erzeugt.

![Screenshots](meta/screenshots.png)

## Installation per QR-Code (FBI)
1. Auf dem 3DS **FBI** öffnen → **Remote Install** → **Scan QR Code**
2. Den QR-Code unten scannen und die Installation bestätigen
3. Umbra erscheint im HOME-Menü

![QR-Code für FBI](meta/qr_fbi.png)

Download-Link: https://github.com/klifetvskill-afk/NitroKick/releases/latest/download/Umbra.cia

Falls der QR-Download nicht klappt: `Umbra.cia` von der Releases-Seite auf die SD-Karte kopieren und in FBI über **SD → Datei → Install CIA** installieren. Alternativ läuft `Umbra.3dsx` über den Homebrew Launcher.

> **Ton:** Für Musik und Soundeffekte braucht der 3DS die DSP-Firmware (`sdmc:/3ds/dspfirm.cdc`). Bei Luma3DS einmal das Homebrew **DSP1** ausführen. Ohne die Datei läuft das Spiel trotzdem, nur ohne Ton.

## Geschichte
Seit die Sonne erlosch, ist Abend in Veyra. In jener Stunde löste sich dein Schatten von dir: **Umbra**. Er stahl die drei Siegel des Lichts und verbarg sie in den alten Tempeln. Als **Kael** holst du sie zurück, öffnest den Spiegelturm und stellst dich dir selbst.

## Steuerung
| Taste | Aktion |
|---|---|
| Schiebepad (oder Steuerkreuz) | Laufen |
| **C-Stick** | Kamera drehen / Ziel wechseln beim Anvisieren |
| **A antippen** | Ausweichrolle (unverwundbar während der Rolle) |
| **A halten** | Rennen (kostet Ausdauer) |
| A bei Objekten | Öffnen, Sprechen, Ausruhen |
| **B** | Schwert (3er-Kombo) |
| **B halten** | Wirbelschlag |
| **ZR** | Schwerer Schlag |
| **R halten** | Schild (Blocken kostet Ausdauer) |
| R im Moment des Treffers | **Parade**, danach **B** für einen Konter |
| **L** | Feind anvisieren / Kamera hinter den Helden |
| **X** | Tränenflasche (Heilung) |
| **Y** | Gegenstand benutzen (Bogen: halten, zielen, loslassen) |
| **ZL** | Gegenstand wechseln (auch per Touchscreen) |
| START | Pause, Steuerung, Speichern |

## Spielprinzip
- **Souls-artig:** Ausdauer für Schläge, Rollen und Blocken, Gegner mit klaren Angriffsmustern, Paraden und Konter. Es ist schwer.
- **Lichtschreine:** Ausruhen heilt und füllt die Tränenflaschen. Hier stärkst du dich mit **Glut** (Vitalität, Ausdauer, Stärke) und reist zu anderen Schreinen. Aber jede Rast weckt die besiegten Gegner wieder auf.
- **Tod:** Deine Glut bleibt dort liegen, wo du gefallen bist. Hol sie zurück, bevor du ein zweites Mal stirbst.
- **Dungeons wie in klassischen Abenteuern:** kleine Schlüssel und verschlossene Türen, Truhen, Kampfgitter, Kristall- und Augenschalter, Druckplatten mit Schiebeblöcken, rissige Wände, Abgründe, ein großer Schlüssel für die Wächtertür.
- **Gegenstände öffnen neue Wege:**
  - **Bogen** (Hain der Dornen): steinerne Augen wecken, Gegner aus der Ferne treffen
  - **Bomben** (Kristallgruft): rissige Wände sprengen, magische Barrieren brechen
  - **Enterhaken** (Aschefeste): an goldene Pfosten über Abgründe und Lava ziehen
- **Wächter:** Der Dornenhirsch, die Knochenkönigin und der Glutkoloss. Jeder hat eine Schwachstelle, die zum Gegenstand seines Tempels passt.
- **Finale:** Im Spiegelturm wartet Umbra. Er kämpft wie du, weicht aus, blockt und kontert.
- Gegner: Hohlwicht, Schattenhund, Knochenschütze, Steinwächter, Irrlicht
- Speicherstand: `sdmc:/3ds/Umbra/save.bin` (automatisch beim Ausruhen, bei Kartenwechseln und Gegenständen)

## Selbst bauen
Benötigt [devkitPro](https://devkitpro.org) mit `3ds-dev` (devkitARM, libctru, citro3d, citro2d).
```sh
cd umbra
make          # Umbra.3dsx
make cia      # Umbra.cia (braucht makerom, optional bannertool)
```
GitHub Actions baut Umbra zusammen mit NitroKick und NeonDash bei jedem Push. Jeder Push auf `main` veröffentlicht ein Release.

### Tests am PC
```sh
cd umbra/pc
SRC="../source/game.c ../source/player.c ../source/enemy.c ../source/level.c ../source/mesh.c ../source/models.c ../source/render.c ../source/maps.c ../source/story.c ../source/tex.c"
gcc -O2 -o sim sim.c gfx_soft.c audio_stub.c $SRC -lm && ./sim          # Logiktests (Rätsel, Gegenstände, Bosse, Zufallseingaben)
gcc -O2 -o shots shots.c gfx_soft.c audio_stub.c $SRC -lm && ./shots .  # Screenshots mit dem Software-Renderer
```
Die Karten erzeugt `tools/mapgen.py` (prüft auch die Erreichbarkeit). Icon, Banner und QR-Code erzeugt `tools/make_meta.py`.

## Projektaufbau
| Datei | Inhalt |
|---|---|
| `source/level.c` | Zellraster mit Höhenstufen, Rampen, Kollision, Strahltests, vorberechnetes Licht mit Schatten, Chunk-Meshes |
| `source/player.c` | Bewegung, Rolle, Rennen, Kombos, Wirbel- und schwerer Schlag, Schild, Parade, Bogen, Bomben, Enterhaken |
| `source/enemy.c` | Gegner-KI und die vier Bosskämpfe |
| `source/game.c` | Karten, Objekte, Rätsel, Geschosse, Partikel, Kamera, Fortschritt |
| `source/models.c` | prozedurale Gelenkfiguren und Objektmodelle |
| `source/render.c` | Himmel mit Sonnenfinsternis, Posen und Animationen, Schwertspuren, Partikel |
| `source/tex.c` | prozedural erzeugter Texturatlas (Stein, Moos, Gras, Kristall, Lava, Obsidian ...) |
| `source/gfx_3ds.c`, `vshader.v.pica` | citro3d-Renderer: Texturen mit Mipmaps, Licht, Nebel, Transparenz |
| `source/main.c` | Menüs, HUD, Karte und Schreinmenü auf dem Touchscreen, Speichern |
| `source/audio.c` | synthetisierte Soundeffekte und Musik (NDSP) |
| `source/story.c` | Einleitung, Dialoge, Abspann |

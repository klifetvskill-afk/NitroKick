# UMBRA: Schatten von Veyra

**Für den New Nintendo 3DS / New 2DS XL.** Düstere Dämmerwelt, Souls-artige Kämpfe, Dungeons mit Rätseln, Schlüsseln, Gegenständen und Wächtern. Eigene Welt, eigene Figuren, eigene Musik, alles im Code erzeugt.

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
Seit die Sonne erlosch, ist Abend in Veyra. In jener Stunde löste sich ein Schatten von seinem Träger: **Umbra**. Er stahl die drei Siegel des Lichts und verbarg sie in den alten Tempeln. **Kael**, ein schweigsamer Junge, erwacht am letzten Lichtschrein. Aus dessen Flamme springt **Lumi**, ein kleiner Lichtgeist, der fortan an seiner Seite bleibt und für ihn spricht.

## Lumi, der Lichtfunke
- Lumi folgt Kael als leuchtende Blüte mit Lichtschweif, fliegt zu anvisierten Gegnern und zu Truhen, Türen und Schreinen in der Nähe.
- Kael spricht nie selbst. In Gesprächen übernimmt Lumi das Reden, Kael nickt und hört zu. Im Kampf hört man nur seine Schreie.
- **Steuerkreuz oben** (oder „Lumi“ auf dem Touchscreen): Lumi gibt einen Hinweis, passend zum Ort (verschlossene Tür, steinernes Auge, Hakenpfosten, rissige Wand, Bosstür, wenig Leben ...).
- Bei einem neuen Gegnertyp und bei kritischem Leben meldet sich Lumi von selbst.

## Steuerung
| Taste | Aktion |
|---|---|
| Schiebepad | Laufen |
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
| Anvisiert + **A** mit Schiebepad | links/rechts: **Seitenrolle**, vorn: **Sprung** zum Ziel, hinten: **Rückwärtssalto** (alle unverwundbar im Flug) |
| **X** | Tränenflasche (Heilung) |
| **Y** | Gegenstand benutzen (Bogen: halten, zielen, loslassen) |
| **ZL** oder Steuerkreuz links/rechts | Gegenstand wechseln (auch per Touchscreen) |
| **Steuerkreuz oben** | Lumi um Rat fragen |
| START | Pause, Steuerung, Speichern |

## Grafik und Animation
- Abgerundete Figuren mit Gelenkskelett (Ellbogen, Knie), Gesichtern mit Augen und Brauen, einzelnen Haarsträhnen und Gürteln, alles im Code modelliert.
- Weiches Überblenden zwischen allen Bewegungen, Gang- und Laufzyklen mit Gewichtsverlagerung, Angriffe mit Ausholen, Durchziehen und Ausklang, nachschwingendes Haar, Blick zum Gegner.
- Vorberechnetes Licht mit Schatten, Himmels- und Kantenlicht für Figuren, Nebel, fließende Lava und Wasser, weiche Flammen.
- Effekte: Schwertspur, Funken, Druckwellen, Staub beim Rennen, Rauch, Glut, die zum Helden fliegt, Partikel je Gebiet (Glühwürmchen, Sporen, Blätter, Kristallstaub, Asche).
- Dungeons mit Treppen, Simsen, Torbögen, Wandfackeln, Lichtstrahlen, Ranken, leuchtenden Pilzen, Kristallen, Ketten und Glutrissen.
- Für flüssige Darstellung: entfernte Figuren in vereinfachter Fassung, kleine Details nur in der Nähe, gepacktes Vertexformat.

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
./build.sh      # baut sim und shots
./sim           # Logiktests (Erwachen, Lumi, Rätsel, Gegenstände, Bosse, Zufallseingaben)
./shots .       # Screenshots mit dem Software-Renderer (zeigt auch Vertices pro Bild)
```
Die Karten erzeugt `tools/mapgen.py` (prüft auch die Erreichbarkeit). Icon, Banner und QR-Code erzeugt `tools/make_meta.py`.

## Projektaufbau
| Datei | Inhalt |
|---|---|
| `source/level.c` | Zellraster mit Höhenstufen, Rampen, Kollision, Strahltests, vorberechnetes Licht mit Schatten, Chunk-Meshes |
| `source/player.c` | Bewegung, Rolle, Rennen, Kombos, Wirbel- und schwerer Schlag, Schild, Parade, Bogen, Bomben, Enterhaken |
| `source/enemy.c` | Gegner-KI und die vier Bosskämpfe |
| `source/game.c` | Karten, Objekte, Rätsel, Geschosse, Partikel, Kamera, Fortschritt |
| `source/models.c` | abgerundete Gelenkfiguren (zwei Detailstufen) |
| `source/objmodels.c` | Objektmodelle (Truhen, Türen, Schalter, Schrein, Lumi ...) |
| `source/anim.c` | Animation: Posen je Zustand, Überblenden, Nachschwingen |
| `source/render.c` | Himmel mit Sonnenfinsternis, Posen und Animationen, Schwertspuren, Partikel |
| `source/tex.c` | prozedural erzeugter Texturatlas (Stein, Moos, Gras, Kristall, Lava, Obsidian ...) |
| `source/gfx_3ds.c`, `vshader.v.pica` | citro3d-Renderer: Texturen mit Mipmaps, Licht, Nebel, Transparenz |
| `source/main.c` | Menüs, HUD, Karte und Schreinmenü auf dem Touchscreen, Speichern |
| `source/audio.c` | synthetisierte Soundeffekte, Kaels Stimme (Formant-Synthese), Lumis Klang und Musik (NDSP) |
| `source/story.c` | Einleitung, Dialoge, Abspann |

# INKBOUND

**Ein Cartoon-Run-&-Gun-Boss-Rush für den New Nintendo 2DS XL / 3DS** – Homebrew in C mit libctru und citro2d.
Handgezeichneter Look im Stil der Zeichentrickfilme der 1930er-Jahre, eigene Figuren, eigene Musik, eigene Bosse.

![Screenshots](meta/screenshots.png)

Du spielst **Nibs**, einen kleinen Tintentropfen mit Fliege. Die fünf Schurken der Inkwell Isles
haben die Inseln unter sich aufgeteilt – Nibs schießt sich mit Tinte durch drei Run-&-Gun-Level und fünf Bosskämpfe.

## Inhalt

| | |
|---|---|
| **5 Bosse** mit je 3 Phasen, eigener Arena, eigener Musik, eigener Todesanimation | Baron Bubbles, Madame Marionette, Professor Clockwork, The Rotten King, The Grand Illusionist |
| **3 Run-&-Gun-Level** mit Gegnern, Hindernissen, Checkpoint, versteckten Bereichen, 5 Münzen und Mini-Boss | Inkwell Woods, Gaslight Alley, Candlewick Factory |
| **4 Waffen** + EX-Schüsse + Super-Attacke | Quill Shot, Splatter, Return Nib (Bumerang), Ink Bomb (aufladbar), *Ink Tsunami* |
| **Fortschritt** | Weltkarte mit 3 Inseln, Shop, Waffen-Upgrades, Charms, Doppelsprung (nach Boss 1), Noten S bis D |
| **Schwierigkeit** | Easy (4 HP, langsamer, Note max. B+), Normal, Expert (schneller, mehr Projektile, S-Rang möglich) |

### Die Bosse
1. **Baron Bubbles** – *The Sudsy Aristocrat* (Dampfbad): Seifenblasen-Salven, Seifenbomben mit Schaumwellen, Quietscheenten auf drei Höhen (springen / ducken / ignorieren). Phase 2: Wanne steigt auf einer Schaumsäule, Schaumflut und Tropfregen. Phase 3: Riesenblase, die durch die Arena prallt. Tod: platzt – übrig bleibt ein nasser Baron im Handtuch.
2. **Madame Marionette** – *Prima Donna on a String* (Puppentheater): ausfahrende Arme (hoch = ducken, tief = springen), Knopfwürfe, Stampfer. Phase 2: Nadeln fallen in angekündigten Spalten, Pirouetten-Sprint. Phase 3: Fäden reißen, schwebender Kopf schickt marschierende Holzsoldaten, die abgetrennte Hand jagt dich. Tod: Gliederhaufen, Vorhang fällt.
3. **Professor Clockwork** – *The Mad Horologist* (Uhrturm mit Plattformen): rollende Zahnräder, zielsuchende Kuckucksvögel. Phase 2: riesiges Pendel, Zeitbomben mit Countdown. Phase 3: **Zeitstopp** – Projektile frieren ein, richten sich neu aus und fliegen weiter; der Minutenzeiger fegt durch den Raum.
4. **The Rotten King** – *Monarch of the Compost Heap* (verwilderter Garten): Giftsporen (abschießbar), Wurzelstöße unter dir, Samen-Fächer. Phase 2: riesige Venusfliegenfalle, faule Früchte, die in Samen zerplatzen. Phase 3: wird zur Ranken-Kürbis-Gestalt, Rankenpeitschen auf zwei Höhen, Fruchtregen.
5. **The Grand Illusionist** – *Master of Mirage* (Zirkuszelt, Finale): Kartenfächer, Taubenschwärme, Teleport. Phase 2: **Spiegelkabinett** – drei Kopien, nur die echte wirft einen Schatten. Phase 3: lebender Zylinderhut mit Riesenhandschuhen, Scheinwerfer-Säulen und hüpfende Hasen.

Jeder Angriff wird angekündigt (rote Warnzonen, Ausholbewegungen, aufgeblähte Backen, Countdown-Zahlen …).
**Rosa** Objekte können pariert werden.

## Steuerung (komplett umbelegbar unter Optionen → Controls)

| Taste | Aktion |
|---|---|
| Steuerkreuz / Schiebepad | Laufen, ↓ ducken, ↑ nach oben zielen, ↓+Richtung in der Luft = schräg nach unten |
| A | Springen (gedrückt halten = höher). In der Luft: **Parry** an rosa Objekten, sonst Doppelsprung (nach Boss 1) |
| B | Dash (kurz unverwundbar, auch einmal in der Luft) |
| Y | Schießen (Ink Bomb: halten zum Aufladen, loslassen) |
| X | Waffe wechseln |
| L | Aim-Lock: stehen bleiben und in 8 Richtungen zielen |
| R | EX-Schuss (1 Karte) bzw. Super *Ink Tsunami* (5 Karten) |
| START | Pause (Fortsetzen, Neustart, Checkpoint, Optionen, Karte) |
| SELECT | Optionen |
| Touchscreen | Alle Menüs, Pause-Knopf im HUD, Knoten auf der Mini-Karte antippen |
| START + SELECT (1 s halten) | Spiel beenden |

Energie-Karten füllen sich durch Treffer am Gegner und durch Parrys (eine ganze Karte pro Parry).

## Die zwei Bildschirme
- **Oben:** Spielgeschehen, optional mit **Stereo-3D** (Parallax-Ebenen, abschaltbar; der New 2DS XL hat keinen 3D-Bildschirm – das Spiel funktioniert vollständig ohne).
- **Unten:** Boss-Porträt und Lebensbalken mit Phasenmarken, Herzen, Super-Karten, Waffe mit Stufe, Zeit/Parrys/Treffer, Pause-Knopf. Im Level: Fortschrittsbalken mit Checkpoint, gefundene Münzen, Mini-Boss-Balken. Auf der Weltkarte: antippbare Mini-Karte.

![HUD](meta/hud_bottom.png)

## Bewertung nach dem Kampf
Zeit (unter Par-Zeit = volle Punkte), verbleibende HP, erlittene Treffer, Parrys, Super-Einsatz und Schwierigkeit
ergeben 0–100 Punkte → Note **D, C, C+, B-, B, B+, A-, A, A+, S** (S nur auf Expert, Easy max. B+).

## Installation

### Per QR-Code (FBI)
1. Auf dem 3DS **FBI** öffnen → **Remote Install** → **Scan QR Code**
2. Diesen Code scannen:

   ![QR-Code](meta/qr_fbi.png)

Direkter Link: https://github.com/klifetvskill-afk/NitroKick/releases/download/inkbound-latest/Inkbound.cia
(Der Release wird von GitHub Actions bei jedem Push mit Änderungen unter `inkbound/` neu gebaut.)

### Manuell
- `Inkbound.cia` auf die SD-Karte kopieren und mit FBI installieren, **oder**
- `Inkbound.3dsx` nach `sdmc:/3ds/` kopieren und über den Homebrew Launcher starten.

Speicherstand: `sdmc:/3ds/Inkbound/save.bin` (mit Prüfsumme).

> **Ton:** NDSP braucht die DSP-Firmware `sdmc:/3ds/dspfirm.cdc` (bei Luma3DS einmal das Homebrew **DSP1** starten). Ohne sie läuft das Spiel stumm.

## Selbst bauen

### Benötigte Software
- [devkitPro](https://devkitpro.org/wiki/Getting_Started) mit der Gruppe **3ds-dev** (enthält devkitARM, libctru, citro3d, citro2d, 3dsxtool, smdhtool)
  ```sh
  # Linux/macOS (nach Installation von devkitpro-pacman):
  sudo dkp-pacman -S 3ds-dev
  # Windows: devkitProUpdater, Komponente "3DS Development" auswählen
  ```
- optional für die `.cia`: [makerom](https://github.com/3DSGuy/Project_CTR/releases) und [bannertool](https://github.com/Epicpkmn11/bannertool/releases) im `PATH`
- alternativ ohne Installation: Docker-Image `devkitpro/devkitarm`

### Kompilieren
```sh
cd inkbound
make            # -> Inkbound.3dsx (+ .smdh)
make cia        # -> Inkbound.cia (braucht makerom, optional bannertool)
make clean

# oder per Docker:
docker run --rm -v "$PWD":/src -w /src devkitpro/devkitarm make
```
Der Build läuft ohne Warnungen (`-Wall`).

### Tests am PC (ohne 3DS)
Die gesamte Spiellogik ist plattformunabhängig. Ein Software-Renderer und Test-Bots laufen auf jedem PC mit gcc:
```sh
cd inkbound
gcc -O2 -std=gnu11 -o pc/inktest pc/main_pc.c pc/gfx_soft.c $(ls source/*.c | grep -v _3ds) -lm
./pc/inktest sim                 # Bots spielen alle 5 Bosse auf allen 3 Stufen und alle 3 Level durch
mkdir -p pc/out && ./pc/inktest shots pc/out && python3 pc/shots.py pc/out   # Screenshots (braucht Pillow)
./pc/inktest music pc/out        # alle Musikstücke als WAV
./pc/inktest meta pc/out         # Rohbilder für Icon/Banner
```
`sim` ist der Regressionstest (auch in CI): Ein unverwundbarer Bot muss jeden Boss in jeder Schwierigkeit
besiegen und jedes Level inkl. Mini-Boss beenden können; ein normaler Bot zeigt, wie weit man ohne Ausweichen kommt.

## Technik

### Architektur (`source/`)
| Modul | Aufgabe |
|---|---|
| `main_3ds.c` | **Main Game Loop** (Input → Update → Render oben [2× bei 3D] → unten), 60 Hz V-Sync, FPS-Anzeige, Dateizugriff |
| `game.c/.h` | Szenen-Zustandsautomat (Titel, Karte, Shop, Boss, Level, Ergebnis, Game Over, Abspann), Kampfablauf |
| `input.c/.h` | **Input Manager**: frei belegbare Aktionen, Menü-Auto-Repeat, Touch |
| `player.c/.h` | **Player Controller** als State Machine (Idle, Run, Air, Duck, Dash, Parry, Hurt, EX, Super, Dead, Win) inkl. Coyote-Time, Jump-Buffer, variabler Sprunghöhe |
| `physics.c/.h` | **Physics Engine**: Solids (fest, One-Way, beweglich, zerbröselnd, Gefahr, Geheimwand), Achsen-getrennte Auflösung, Mitfahren auf Plattformen |
| `collision.h` | **Collision System**: AABB-, Kreis- und Kreis/AABB-Tests |
| `projectile.c/.h` | **Projectile System**: Spielerschüsse, ~27 Arten Gegnerprojektile (parierbar, abschießbar, zielsuchend, Schwerkraft, Zeitstopp), Gefahrenzonen, Hurtboxes |
| `weapons.c/.h` | Waffen, Upgrades, EX-Schüsse, Super |
| `enemy.c/.h` | **Enemy System**: 9 Levelgegner + 3 Mini-Bosse |
| `boss.c/.h` + `boss_*.c` | **Boss AI**: Framework (Phasen, Telegraphs, Schwierigkeits-Skalierung, Tod) + je eine State Machine pro Boss |
| `ink.c/.h` | **Animation System / Renderer**: Vektor-Cartoon-Zeichner mit Transform-Stack, Tinten-Outlines, „Line Boil“, Gummischlauch-Gliedmaßen, Tortenstück-Augen, Filmkorn/Kratzer/Flackern/Vignette |
| `particles.c/.h` | **Particle System**: Staub, Rauch, Tintenspritzer, Funken, Sterne, Ringe, Trümmer, Konfetti, Blasen, Text |
| `level.c/.h` | **Level Manager**: Levelaufbau, Kamera, Münzen, Geheimbereiche, Checkpoint, Mini-Boss-Arena |
| `worldmap.c/.h` | Weltkarte mit Wegfindung (BFS) und freischaltbaren Inseln |
| `ui.c/.h` | **UI Manager**: HUD, Titel, Pause, Optionen, Tastenbelegung, Shop, Ergebnisse, Game Over, Abspann |
| `save.c/.h` | **Save System** (Magic, Version, FNV-Prüfsumme) |
| `audio_3ds.c`, `music.c`, `sfx.c` | **Audio Manager**: NDSP; Musik-Streaming per Thread, 31 Soundeffekte |
| `gfx.h`, `gfx_3ds.c` | dünne Grafikschicht über citro2d (PC-Gegenstück: `pc/gfx_soft.c`) |

### Hardware-Entscheidungen für den New 2DS XL
- **Keine Bitmap-Sprites:** Alle Figuren werden zur Laufzeit aus Vektorformen gezeichnet (citro2d-Dreiecke/Kreise). Das spart RAM, Ladezeiten entfallen komplett, und Animationen sind beliebig flüssig (Squash & Stretch, Rotation). Der handgezeichnete Eindruck entsteht durch dunkle Outlines, leicht zitternde Konturen, die sich wie bei echter Cel-Animation alle 5 Frames neu „zeichnen“, sowie Filmkorn.
- **Budget:** maximal ca. 13 000 Vertices pro Bild (gemessen mit dem PC-Renderer), citro2d-Puffer für 72 000 – auch im Stereo-Modus genug Reserve.
- **Musik wird live synthetisiert** (Wavetable-Big-Band: Trompete, Klarinette, Posaune, Klavier, Kontrabass, Schlagzeug) in einem eigenen Thread mit höherer Priorität, der vom NDSP-Callback geweckt wird. Jedes Stück wird aus einem Seed komponiert (Akkordfolge, Walking Bass, Charleston-Comping, Swing-Drums, AABA-Melodie) – vollständig eigenes Material, kein Sample.
- **804 MHz + L2-Cache** werden auf New-3DS-Modellen per `osSetSpeedupEnable` aktiviert.
- Feste Pools statt `malloc` im Spielbetrieb (Projektile, Partikel, Gegner).

## Bekannte Grenzen
- Getestet wurden Build (devkitARM, 0 Warnungen) und die komplette Spiellogik per PC-Bots und Software-Renderer. Ein Test auf echter Hardware/Emulator steht noch aus – Rückmeldungen zu Bildrate, Ton oder Steuerung bitte als Issue.
- Die Texte nutzen die Systemschrift des 3DS (sauber lesbar, aber nicht im Vintage-Stil).

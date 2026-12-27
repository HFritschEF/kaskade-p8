# Kaskade auf dem M-VAVE SMK-37 Elite (S3)

Dieselbe Firmware wie Kaskade Raw auf dem FM-1 (beide Kerne, 12 Stimmen, Hall, Loopstation, Arpeggiator,
eigene Klänge, USB-Audio), gebaut mit `BOARD=smk37 MODEL=elite`. Die Board-Schicht (Tastatur mit Anschlag,
Tasten, Drehknöpfe, Pads, Fader, Räder, Display, TRS MIDI OUT, Flash-Plan, Update-Kennungen) stammt aus SLOOPs
SMK-37-Zweig (genkigenki/sloop-fm1, `smk37`, GPL-3.0-only) und dem Kit genkigenki/fm1-to-smk37.

**Noch nie auf einem SMK-37 gelaufen.** Vor der Installation eine vollständige Flash-Sicherung machen (unten).

## Bedienung

| Bedienelement | Funktion |
|---|---|
| 37 Tasten | spielen Kaskade mit Anschlag (C3–C6, OCT −/+ verschiebt um ±2 Oktaven) |
| Pitch-Rad / Mod-Rad | Pitch Bend (Bereich: VOICE › BEND) / Modulation (CC 1) |
| Pedal | Haltepedal (CC 64), jede Polarität |
| K1–K4 | die vier Werte der aktuellen Seite |
| K5 / K6 / K7 | Seite / Preset / Stimme (SELECT) |
| K8 | MASTER-Lautstärke (immer) |
| KNOB BANK | zeigt die Belegung der Knöpfe an |
| < > | Seite zurück / vor |
| Fader, Bank A | CUTOFF, RESONANZ, FILTER-HÜLLKURVE, LEVEL |
| Fader, Bank B (FADER BANK leuchtet, Druck zeigt die Belegung) | Amp-Hüllkurve ATTACK, DECAY, SUSTAIN, RELEASE |
| | Fader übernehmen erst, wenn sie den aktuellen Wert erreichen (Pickup) |
| Pads | spielen chromatisch ab C4 mit Anschlag (OCT verschiebt mit) |
| PATCH gehalten + Pads | obere Reihe Kategorie, untere Reihe Klang; Pad 8 einer Reihe blättert weiter |
| PATCH | Programmseite (wie HOME am FM-1) |
| PARA / SCALE / CHORD / NOTE REPEAT / FX | Oszillatoren / Filter / Hüllkurven / LFO / Effekte (wie EDIT, SCL, ENV, LFO, FX) |
| GLOBE | eigene Klänge (USER SOUNDS) |
| BT | Speichern (wie SAVE) |
| ARP | Arpeggiator an/aus, gehalten: Einstellungen |
| SEQ / SEQ PLAY / SEQ REC | Loopstation / Start-Stopp / Aufnahme (wie SEQ, PLAY, REC) |
| Kombinationen wie am FM-1 | PATCH + SEQ PLAY = Notaus, PATCH + SEQ REC 2 s = dunkel, PATCH + OCT+ 2 s = Messzeile |
| OCT − beim Einschalten | sicherer Start (nur USB/Update) |

Nicht hier: Loops werden auf dem SMK nicht dauerhaft gespeichert (das VM ist kleiner als der Speicherplan
des FM-1). TRS ist nur MIDI OUT. Bluetooth gibt es nicht.

## Flash-Plan

Beim ersten Start löscht Kaskade einmal die Stock-Marke `usrdata` (0xEA000), seine Fenster
0x9D000–0xB6FFF (Projekte, Klänge, Bibliothek) und 0xC2000–0xD2FFF (Werkskopien) und schreibt dann die
Besitzmarke bei 0xB6000. Nie berührt: Kopf 0x0–0x3FFF, BTIF/USRTRIM 0xC0000–0xC1FFF (Tasten- und
Pad-Kalibrierung, nur gelesen), USR 0xF4000–0xFDFFF, key_mac 0xFF000–0xFFFFF. `make test` prüft das
(tests/smk_flash.c).

## Sicherung, Installation, Rückweg

1. `tools/smk_backup_prep.py PAKET` führt nur den Prüfschritt aus (der App-Bereich bleibt unverändert) und
   schickt dem Kaskade-Lader den UBOOT-Softkey. Das Keyboard meldet sich als Laufwerk „WL82 UBOOT1.00“.
2. Mit [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool) den ganzen Flash zweimal lesen (Linux mit root
   oder Windows als Administrator; macOS geht nicht direkt). Beide Dateien 1048576 Bytes, gleiche SHA-256,
   „trimdat“ an 0xC1224.
3. Aus- und einschalten (das Keyboard bleibt im Update-Modus), dann installieren:
   `tools/smk_install.py PAKET` (SLOOPs Installer, prüft Modell und SMK-Layout).
4. Zurück zur M-VAVE-Firmware: das Originalpaket des SMK-37 Elite mit M-UPGRADE einspielen.

## Drum-Kits (ab S3 / FM-1 B22)

Kategorien DRUMS und DRUMS 2: 20 Kits, jede Taste ein Instrument (in jeder Oktave: C Bassdrum, C# Rim,
D Snare, D# Clap, E/F/G Toms, F# Hi-Hat zu, G# Shaker, A Hi-Hat offen, A# Cowbell, B Becken; eine Oktave
höher/tiefer = ±3 Halbtöne). Seiten DRUM KIT (KIT, TUNE, DECAY, TONE) und DRUM SHAPE (SNAP, DRIVE,
VELOCITY, FINE). Fader auf Drum-Ebenen: A = TONE, SNAP, DRIVE, LEVEL; B = TUNE, DECAY, VELOCITY, FINE.
Im Multi-Modus und in der Loopstation kann jede Ebene ein Kit oder ein Synth sein.

## Loopstation: Quantisierung

Nach jeder Aufnahme und jedem Overdub rücken die Anschläge auf das 16tel-Raster; die Notenlänge bleibt.

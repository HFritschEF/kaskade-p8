# Kaskade Raw (beide Kerne, ohne FM1-Open-SDK)

Kaskade P8 auf der offenen FM-1-Hardware-Schicht von MC-1 (dspaudio, GPL-3.0-only;
Linie SLOOP/Felucca/X0X/Melodee). Klangerzeugung: `fm1/app/kaskade.c` (dieselbe Datei
wie in der FM1-Open-Version, mit `-DKASKADE_RAW`).

## Phase A (Messversion)
- Klang, 27 Tasten, OCT−/OCT+, USB- und TRS-MIDI, Master-Regler
- Regler: CUTOFF, RESO, PRESET, FLT ENV, A REL, FX MIX, VOLUME
- PLAY: zweiter Kern an/aus (Vergleich), HOME: Messwerte zurücksetzen
- Anzeige: Zeit im Audio-Interrupt (Budget 2902 µs je 128 Samples), Zeit auf Kern 2, Aussetzer
- Kein Speichern, keine volle Oberfläche (Phase B)

## Sicherer Start
OCT− beim Einschalten gedrückt halten: kein Klang, kein zweiter Kern, nur USB/Update.
So lässt sich immer eine neue Version überspielen.

## Bauen
`.github/workflows/raw-firmware.yml` (Linux, offizielle JieLi-Linux-Toolchain), Artefakt
`Kaskade-Raw-A.fwsc` (Kennung FM-1_900, Update über M-UPGRADE wie MC-1/Felucca).

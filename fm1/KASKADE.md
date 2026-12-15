# Kaskade P8 für den M-VAVE FM-1

Dieser Ordner ist **FM1 Open V14** von M-VAVE (github.com/m-vave/fm1_open), umgebaut zu einem reinen Synthesizer:
Der FM-1 ist nur noch **Kaskade P8** (Moog/Prophet-Hybrid, 6 Stimmen, Multi-Modus). Spuren-Übersicht, Step-Sequencer
und die anderen Klangerzeuger erscheinen nicht mehr (`KASKADE_SYNTH` in `app/kaskade_config.h`; mit 0 entsteht wieder
die Groovebox mit Kaskade als Quelle).

## Bedienung

- Einschalten und spielen: Kaskade ist sofort aktiv. **OCT −/+** transponiert.
- **ALGORITHM** blättert die 15 Seiten, **K1–K4** ändern die vier Werte. Bernsteinfarbene Namen gelten für das ganze Instrument.
- **PRESETS** blättert durch alle 130 Presets (10 Kategorien), **SELECT** wählt die Stimme (ALL oder V1–V6 = Multi).
- **HOME** Programmliste (K1 Kategorie, K2 Preset, K3 Modus, K4 Stimmenzahl) · **EDIT** Oszillatoren / Osc 2 ·
  **SCL** Filter / Filter-Mod · **ENV** Filter- / Amp-Hüllkurve · **LFO** LFO / Poly Mod · **FX** Mod-FX / Delay ·
  **GLO** eigene Klänge (6 Plätze, Werk-Presets überschreiben)
- **ARP** Arpeggiator an/aus, halten: Einstellungen (Rate, Richtung, Umfang, Gate, Swing, Hold). **SEQ** Tempo tippen.
- **SAVE** speichert Klang, Arpeggiator und Tempo dauerhaft („SAVE?“ oben zeigt ungespeicherte Änderungen).
- **Delay:** eigenes Stereo-Delay in Kaskade, tempo-synchron (1/16 … 1/4), bis 0,74 s. Hall und Delay des FM-1
  selbst erreichen Kaskade nicht (sie liegen im geschlossenen Teil der Engine).
- Bei Überlast des Prozessors gibt Kaskade automatisch Stimmen ab („OVERLOAD: KASKADE n VOICES“).
- HOME + PLAY: alle Noten aus.

Presets: alle 130 aus dem Plugin, auf gleiche Lautheit eingemessen (`tools/kaskade/normalize.sh`).

## Was dafür aus FM1 Open entfernt wurde

Der Programmspeicher des FM-1 war mit FM1 Open schon zu 99,9 % voll. Für Kaskade sind deshalb raus:
- die 128 eingebauten DX7-Stimmen (Original V15). Eigene DX7-Bänke lädst du wie gewohnt über die Workbench in die DX7-Bibliothek.
- die 16 Demo-Projekte – die Werksplätze sind jetzt leere Projekte „INIT 1–16“.
- die Sample-Bank: die Quelle SAMPLER ist abgeschaltet (808-Drums bleiben). Kaskade nutzt zwei Flash-Sektoren am Ende des früheren Sample-Bereichs; eine dort liegende Sample-Bank wird beim ersten Speichern beschädigt (nach Rückkehr zur Original-Firmware die Samples neu laden).
- statt 16 Demo-DX7-Stimmen gibt es nur eine DX7-Init-Stimme; eigene DX7-Bänke lädst du über die Workbench.

## Unterschiede zum Plugin

Wegen der Rechenleistung: höchstens 6 Stimmen, kein Oversampling, einfacheres Ladder-Modell (Sättigung am Eingang), Hochpass 6 dB, ein LFO plus Modrad-Vibrato. Delay und Hall des Plugins fehlen; Mod-FX: Chorus, Ensemble, Flanger. Tritt „AUDIO OVERLOAD“ auf: auf Seite 1 die Stimmenzahl auf 4 oder 5 stellen.

## Technik

- `app/kaskade.c/.h` – Klangerzeugung (float, läuft im Audio-Interrupt nach der Instrument-Engine), Stimmenverwaltung, Presets, Speicher
- `app/kaskade_ui.inc` – Bildschirmseiten (in `screen.c` eingebunden)
- `app/kaskade_presets.inc` – erzeugt von `tools/kaskade/gen_presets.py`, Pegel mit `tools/kaskade/normalize.sh`
- Geänderte FM1-Open-Dateien (Änderungen 2026-12 für Kaskade): `app/audio_output.c` (Kaskade addieren), `app/midi_router.c` (Noten der Kaskade-Spur), `app/screen.c` (Quelle KASKADE, Seiten, Lautstärke), `app/project.c` (Kaskade je Projektplatz speichern), `app/instrument.h` (zwei Flash-Sektoren vor den DX7-Bänken; der Sample-Speicher ist dadurch 8 KiB kleiner), `app/presets.c` (Demo-Projekte entfernt), `app/fm_factory.c` (Init-Stimme statt 128 DX7-Werksstimmen; `app/fm_factory.inc` entfernt), `app/samples.c` (Sample-Bank abgeschaltet)
- Lizenz wie FM1 Open: APP unter GPLv3 mit SDK-Linking-Ausnahme, Engine-Bibliothek nach `THIRD_PARTY.md`

## Bauen

GitHub Actions (`.github/workflows/fm1-firmware.yml`) baut unter Windows mit der JieLi-Toolchain 2.5.3 (aus dem Installer entpackt) und liefert als Artefakt „Kaskade-FM1-Firmware“ die `FM1-Official-Open-Source.html` (Workbench mit Firmware, Simulator und Original-Firmware V15) sowie die `.fwsc`.
Browser-Simulator unter Linux/Mac: `FM1_WASI_SDK=/pfad/wasi-sdk-27 tools/kaskade/build-web-linux.sh` → `build/preview/index.html`.

### Loopstation (Synth-Modus)
4 Spuren, jede mit eigenem Klang. **SEQ** öffnet die Seite LOOPS (dort tippt SEQ das Tempo).
- **K1 TRACK** (oder SELECT) wählt die Spur. Tasten, Arpeggiator und MIDI spielen die gewählte Spur;
  **PRESETS** und alle Klangseiten ändern nur deren Klang. Effekte, Delay und Modus gelten für alle.
- **REC** auf leerer Spur: aufnehmen. Die erste Spur beginnt mit der ersten Note (Metronom läuft schon),
  REC am Ende legt die Länge fest: immer aufgerundet auf 2, 4, 8, 12 oder 16 Schläge (darüber ganze 4er-Takte),
  auch wenn man vorher aufhört. Weitere Spuren nehmen sofort auf und werden auf 1–8 × diese Länge aufgerundet.
- **REC** auf Spur mit Inhalt: Overdub an/aus. **K4 UNDO** nimmt den letzten Take der Spur zurück.
- **K2 MUTE**, **K3 SOLO** (rechts an, links aus). **REC 1 s halten**: Spur löschen.
- **PLAY**: alle Loops anhalten / von vorn. **SAVE** speichert die Loops mit dem Projekt.
- Mit Arpeggiator wird aufgenommen, was er spielt. Höchstens 960 Ereignisse insgesamt.
- Sind Spuren 2–4 im Spiel, spielt Kaskade polyphon (Mono/Unison wirken dann nicht); die 6 Stimmen teilen sich alle Spuren.

### Arpeggiator-Rhythmus (Synth-Modus)
ARP halten öffnet die Einstellungen; mit ALGORITHM zur dritten Seite **RHYTHM**.
8 Schritte wie beim microKORG: jeder Arp-Schritt spielt oder pausiert, die Notenfolge läuft weiter.
- **K1 LENGTH** 1–8 Schritte, **K2 STEP** wählt den Schritt, **K3** rechts = spielt, links = Pause,
  **K4 PATTERN** fertige Muster (1 3 5 7, OFFBEAT, GALLOP, 3+3+2, TRESILLO, TRIPLET …).
- Die erste Taste nach dem Loslassen aller Tasten beginnt wieder bei Schritt 1.
- Der Rhythmus gehört zum Instrument wie das Delay: Er bleibt beim Durchblättern der Presets,
  wird mit dem Projekt (SAVE) und in USER-Klängen gespeichert. Ältere Speicherstände bleiben gültig.

### Dritter Oszillator
Seite **OSC 3** (EDIT dreimal): Lage 16'–2', Wellenform wie OSC 1/2, Stimmung ±7 Halbtöne in 0,1-Schritten,
Pegel (0 = aus, kostet dann keine Rechenzeit). Eigene leichte Drift. Ältere Speicherstände werden beim Lesen
umgerechnet (OSC 3 aus) und beim nächsten Speichern des Sektors ins neue Format gebracht.

### Filter
Ladder nach Art des Minimoog: Rückkopplung über einen Nachlauf-Pol (Emphasis-Netz), Transistorpaare mit kleiner
Vorspannung am Eingang und vor der zweiten Stufe. Selbstoszillation ab RESO 98. Angeregt durch FMini-1
(Guilherme Ruppert, GPL-3.0), eigene Umsetzung.


# Kaskade – gesammelte Wünsche für die nächste Version

Gesammelt, noch nicht gebaut. Gebaut wird erst nach dem „Go“ (dann FM-1 B23 und SMK S4 zusammen).

## 1. Keyboard-Tracking und Velocity-Tracking, zuweisbar (29.12.)

Neue Seite **TRACKING** je Klangebene (auch für Multi-Ebenen):

| Knopf | Wert | Bedeutung |
|---|---|---|
| K1 | VEL > CUTOFF | fest: Anschlag öffnet den Filter (−100…+100 %) |
| K2 | VEL ZIEL | frei: wohin der Anschlag zusätzlich wirkt |
| K3 | VEL MENGE | −100…+100 % (negativ = leiser Anschlag gibt mehr) |
| K4 | – | |
| K5–K8 der nächsten Seite | KEY ZIEL / KEY MENGE | Tonhöhe (Mitte C4) wirkt auf ein Ziel, ±100 % |

Fest bleiben die bestehenden: VELOCITY (Anschlag → Lautstärke) und KBD TRACK (Taste → Cutoff).

Ziele für VEL ZIEL und KEY ZIEL: Cutoff, Resonanz, Filter-Hüllkurve (Menge), Drive, Amp Attack, Amp Decay/Release,
Filter Attack, OSC2-Mischung, Rauschen, LFO-Tiefe, LFO-Tempo, Glide, Panorama, Pegel, Hall-Anteil, Delay-Anteil,
Mod-FX-Anteil. Hall/Delay/Mod-FX sind Summen-Effekte: dort wirkt das Tracking je Note auf den Send (jede Note
schickt mehr oder weniger in den Hall), damit z. B. leise Noten verhallter klingen.

Umsetzung: vier neue Ebenen-Parameter → neues Speicherformat v4 mit Umwandlung der alten Klänge (alte Klänge:
Tracking aus). Drum-Kits: VEL ZIEL/KEY ZIEL wirken dort auf TONE, DECAY, Pegel, Hall/Delay-Send.
FM-1-Tastatur sendet keinen Anschlag (immer 100), externe Keyboards und das SMK schon.

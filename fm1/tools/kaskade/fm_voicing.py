# FM-1-eigene Abstimmung einzelner Presets (über library.py gelegt), Stand B5: Bässe nach dem Vorbild der
# FMini-1 (Minimoog-Emulation): Filter offener und mit Keyboard-Tracking wie am Model D (~30 %), mehr Emphasis,
# dritter Oszillator als Unteroktave, Röhren-Drive (DIST) hinter dem Filter – dort entsteht der Biss.
# Werte in den Einheiten von library.py (Lage -2 = 32'); 'o3' wie in osc3.py (Lage, Welle, Stimmung, Pegel) oder None = aus.
VOICING = {
    'Ladder Bass':     {'o1oct': -1, 'o1wave': 1, 'o2wave': 2, 'o2oct': -1, 'o2freq': 0.11, 'msub': 0, 'm2': 0.75,
                        'o3': (-2, 2.0, 0.0, 0.95), 'cut': 450, 'res': 0.5, 'drive': 2, 'kbd': 0.3,
                        'feg': 3.3, 'fa': 0.002, 'fd': 0.35, 'fs': 0.35, 'fr': 0.2,
                        'ad': 0.6, 'as_': 0.75, 'ar': 0.12, 'vel': 0.3, 'dist': 0.3},
    'Sub Thump':       {'cut': 260, 'kbd': 0.3, 'res': 0.22, 'dist': 0.12},
    'Acid Squelch':    {'cut': 300, 'kbd': 0.3, 'res': 0.82, 'drive': 2.5, 'dist': 0.32},
    'Prophet Bass':    {'hcut': 20, 'cut': 480, 'kbd': 0.35, 'res': 0.28, 'm2': 0.9, 'dist': 0.14},
    'Growl FM':        {'cut': 650, 'kbd': 0.3, 'res': 0.35, 'dist': 0.34},
    'Feedback Rumble': {'kbd': 0.3, 'cut': 420, 'res': 0.45, 'dist': 0.16},
    'Reese':           {'cut': 650, 'kbd': 0.3, 'res': 0.22, 'dist': 0.26},
    'Pluck Bass':      {'cut': 420, 'kbd': 0.6, 'res': 0.5, 'dist': 0.2},
    'Sync Bass':       {'kbd': 0.3, 'res': 0.2, 'dist': 0.22},
    'Pedal Low':       {'cut': 520, 'kbd': 0.3, 'res': 0.32, 'dist': 0.1},
}

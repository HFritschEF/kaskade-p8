# Dritter Oszillator je Preset: Name -> (Lage, Welle, Stimmung, Pegel)
# Lage wie o1oct (-1 = 16', 0 = 8', 1 = 4', 2 = 2'), Welle 0 Dreieck .. 1 Säge .. 2 Rechteck .. 3 Puls,
# Stimmung in Halbtönen (Auflösung 0,1), Pegel 0..1. Nicht aufgeführt = aus.
# Leitlinien: Flächen, Streicher, Bläser – dritte Säge gegenläufig verstimmt (drei Schwebungen statt einer);
# Moog-Bässe und -Leads – dritte Stimme verstimmt oder eine Oktave tiefer; Orgeln – zusätzliches Fußlagen-Register;
# aus bleiben: Glocken/FM/Poly-Mod (reine Obertonverhältnisse), Unison (schon gestapelt), kurze Plucks und
# Perkussives, Rauschklänge und Presets, die ein bestimmtes Zwei-Oszillator-Instrument nachbilden (Prophet, 303).
OSC3 = {
    # Bass
    'Ladder Bass':      (0, 1.0, -0.1, 0.55),
    'Pluck Bass':       (-1, 2.0, 0.0, 0.35),
    'Sync Bass':        (0, 1.0, 0.0, 0.50),   # Grundton unter dem Sync-Oszillator
    'Pedal Low':        (0, 1.0, 0.1, 0.40),
    # Lead
    'Kaskade Lead':     (0, 1.0, -0.1, 0.60),
    'Sync Scream':      (0, 1.0, 0.0, 0.40),
    'Fifth Glide':      (-1, 1.0, 0.0, 0.50),  # Quinte + Unteroktave wie beim Model D
    'Acid Lead':        (0, 1.0, -0.1, 0.50),
    'Feedback Lead':    (0, 1.0, -0.1, 0.45),
    'Dist Lead':        (-1, 1.0, 0.0, 0.40),
    # Pad
    'Warm Pad':         (0, 1.6, -0.1, 0.50),
    'Dark Matter':      (0, 1.0, -0.1, 0.50),
    'Sweep Pad':        (0, 1.0, -0.1, 0.50),
    'Choir Air':        (0, 2.0, -0.1, 0.45),
    'Breathing':        (0, 1.0, -0.1, 0.45),
    'Poly Shimmer':     (0, 1.0, -0.1, 0.40),
    'Super Wall':       (0, 1.0, -0.2, 0.60),
    'Slow Phase':       (0, 1.5, -0.1, 0.50),
    'Analog Dawn':      (0, 1.0, -0.1, 0.50),
    'Velvet Fog':       (-1, 0.0, 0.0, 0.40),  # weicher Grund eine Oktave tiefer
    'Pulse Clouds':     (0, 2.3, -0.1, 0.50),
    'Cathedral':        (0, 1.0, 0.0, 0.45),   # 16' + 8' + Quinte: Orgelpfeifen-Stapel
    'Nebula':           (0, 1.0, -0.1, 0.45),
    'Brass Pad':        (0, 1.0, -0.1, 0.50),
    'Wide Choir':       (0, 1.7, -0.2, 0.45),
    'Ladder Pad':       (0, 1.0, -0.1, 0.50),
    'Tape Pad':         (0, 1.0, -0.1, 0.45),
    'Aurora':           (0, 1.0, -0.1, 0.45),
    'Soft Saw Pad':     (0, 1.0, -0.1, 0.50),
    'Dark Cave':        (-1, 1.0, -0.1, 0.45),
    'Evolving Phase':   (0, 2.2, -0.1, 0.45),
    'Glacier':          (-1, 0.0, 0.0, 0.40),
    'Sunset Saw':       (0, 1.0, -0.2, 0.55),
    'Ambient Swell':    (-1, 0.5, 0.0, 0.40),
    # Keys
    'Poly Organ':       (2, 2.0, 0.0, 0.30),   # 2'-Register
    'Reed Organ':       (-1, 2.0, 0.0, 0.30),  # 16'-Register
    'Stab Keys':        (0, 1.0, -0.1, 0.45),
    'Poly Stab 80s':    (0, 1.0, -0.1, 0.45),
    # Brass
    'Brass Section':    (0, 1.0, -0.1, 0.55),
    'Synth Horns':      (0, 1.3, -0.1, 0.50),
    'Bright Stab':      (0, 1.0, -0.1, 0.50),
    'Leap Brass':       (0, 1.0, -0.1, 0.50),
    'Soft Horns':       (0, 1.5, -0.1, 0.45),
    'Low Brass':        (0, 1.0, 0.0, 0.45),
    'Brass Swell':      (0, 1.0, -0.1, 0.50),
    # Strings
    'String Machine':   (0, 1.0, -0.2, 0.55),
    'Ensemble':         (0, 1.0, -0.1, 0.50),
    'Cello Section':    (0, 1.0, -0.1, 0.45),
    'Slow Strings':     (0, 1.0, -0.1, 0.50),
    'High Strings':     (1, 1.0, -0.1, 0.45),
    'Dark Strings':     (0, 1.0, -0.1, 0.50),
    'PWM Strings':      (0, 2.4, -0.1, 0.50),
    'Orchestral Swell': (0, 1.0, -0.1, 0.50),
    # Arp / Atmos
    'Arp Pad':          (0, 1.0, -0.1, 0.45),
    'Space Drone':      (0, 1.0, 0.1, 0.45),
    'Sci-Fi Sweep':     (0, 1.0, -0.1, 0.45),
}

/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* Synth-Modus (KASKADE_SYNTH): der FM-1 ist nur Kaskade. Keine Spuren-Übersicht,
 * kein Step-Sequencer, keine anderen Klangerzeuger auf dem Bildschirm; die
 * Groovebox-Seiten von screen.c werden nicht mehr erreicht und vom Compiler entfernt.
 *
 * Bedienung:
 *   Tasten        spielen Kaskade (Spur 1), OCT -/+ transponiert
 *   ALGORITHM     Seite, K1–K4 die vier Werte, SELECT Stimme (ALL/V1–V6), PRESETS Klang
 *   HOME          Programmliste    EDIT  Oszillatoren    SCL  Filter
 *   ENV           Filter-/Amp-Hüllkurve    LFO  LFO      FX   Mod-FX / Delay
 *   GLO           eigene Klänge (USER)     SEQ  Tempo tippen
 *   ARP           Arpeggiator an/aus, halten: Einstellungen (3 Seiten mit ALGORITHM:
 *                 Noten, Swing/Hold, Rhythmus mit 8 Schritten wie beim microKORG)
 *   SAVE          Klang, Arpeggiator und Tempo dauerhaft speichern
 *   PLAY          Takt starten/stoppen (für Arpeggiator mit MIDI-Clock)
 *   REC           Phrasen-Recorder: tippen = bereit, die erste Note startet die Aufnahme,
 *                 nochmal tippen = Schleife läuft (Länge auf ganze Schläge gerundet).
 *                 Während sie läuft: tippen = Overdub an/aus. 1 s halten = Schleife löschen.
 *                 PLAY hält die Schleife an bzw. startet sie von vorn.
 *   HOME + REC    2 s halten: Bildschirm und alle Lichter aus (Kaskade spielt weiter),
 *                 nochmal 2 s: wieder an. Im Dunkeln wirken nur Tasten und MASTER. */
#if KASKADE_SYNTH
static void boot_draw(void);
static int release_keys(void);
/* Das Firmware-Paket verlangt, dass die Bluetooth-Funktionen gelinkt sind, auch wenn
 * der Synth-Modus keine Bluetooth-Seite zeigt (BLE-MIDI läuft über die Einstellungen weiter). */
static volatile unsigned synth_keep_ble;
static void synth_keep(void)
{
    if (!synth_keep_ble) return;
    struct fm1_ble_device d; struct fm1_bluetooth_status b;
    (void)fm1_ble_scan(); (void)fm1_ble_connect(0); (void)fm1_ble_disconnect(); (void)fm1_ble_get_device(0, &d);
    fm1_bluetooth_get_status(&b); (void)fm1_ble_set_role(FM1_BLE_PERIPHERAL); (void)fm1_bluetooth_configure(0);
}
/* ---- Phrasen-Recorder ----
 * Merkt sich die gespielten Tasten (und MIDI-Noten auf dem Kaskade-Kanal) mit ihrer Zeit in
 * Schlag-Bruchteilen. Die Schleife folgt so dem Tempo und dem Delay. Nur im Arbeitsspeicher. */
enum { LP_EMPTY, LP_ARMED, LP_REC, LP_PLAY, LP_DUB, LP_STOP };
enum { LP_EVENTS = 640, LP_TPB = 480 };          /* Ereignisse, Ticks pro Schlag */
static uint32_t lp_t[LP_EVENTS];
static uint8_t lp_n[LP_EVENTS], lp_v[LP_EVENTS];   /* Note, Anschlag (0 = loslassen) */
static uint32_t lp_on_t[128];                      /* Aufnahmezeit der gehaltenen Note */
static uint32_t lp_rec_on[4], lp_sound[4];         /* gehaltene Aufnahme-Noten, klingende Schleifen-Noten */
static unsigned lp_state, lp_count, lp_full, lp_len;
static float lp_pos;
static uint32_t lp_ms;
static volatile uint32_t lp_midi_q[16];
static volatile unsigned lp_midi_w, lp_midi_r;
#define LP_BIT(a, n) ((a)[(n) >> 5] & (1U << ((n) & 31U)))
#define LP_SET(a, n, on) ((on) ? ((a)[(n) >> 5] |= 1U << ((n) & 31U)) : ((a)[(n) >> 5] &= ~(1U << ((n) & 31U))))
/* Vom MIDI-Empfang: Note für Kaskade (nur Zeiger weiterreichen, keine Arbeit hier) */
void synth_loop_midi(uint8_t status, uint8_t note, uint8_t vel)
{
    unsigned w = lp_midi_w;
    if (w - lp_midi_r >= 16U || note > 127) return;
    unsigned on = (status & 0xf0U) == 0x90U && vel;
    lp_midi_q[w & 15U] = note | ((uint32_t)(on ? vel : 0) << 8);
    lp_midi_w = w + 1U;
}
static void lp_insert(uint32_t t, unsigned note, unsigned vel)
{
    if (lp_count >= LP_EVENTS) { lp_full = 1; return; }
    unsigned i = lp_count;
    while (i && lp_t[i - 1] > t) { lp_t[i] = lp_t[i - 1]; lp_n[i] = lp_n[i - 1]; lp_v[i] = lp_v[i - 1]; --i; }
    lp_t[i] = t; lp_n[i] = (uint8_t)note; lp_v[i] = (uint8_t)vel; ++lp_count;
}
/* Eine gespielte Note (live) in die Aufnahme bzw. den Overdub übernehmen */
static void lp_note(unsigned note, unsigned vel, uint32_t now)
{
    if (note > 127) return;
    if (lp_state == LP_ARMED && vel) {
        /* Die Aufnahme beginnt auf dem Schlag des Metronoms, der der ersten Note am nächsten liegt */
        float beat = (float)(int)((lp_pos + LP_TPB / 2) / LP_TPB) * LP_TPB;
        lp_state = LP_REC; lp_pos -= beat; lp_count = lp_full = 0; (void)now;
    }
    if (lp_state != LP_REC && lp_state != LP_DUB) return;
    uint32_t t = lp_pos < 0 ? 0 : (uint32_t)lp_pos;
    if (vel) {
        if (lp_count + 2U > LP_EVENTS) { lp_full = 1; return; }  /* Platz für das Loslassen lassen */
        lp_insert(t, note, vel); lp_on_t[note] = t; LP_SET(lp_rec_on, note, 1);
    } else if (LP_BIT(lp_rec_on, note)) {
        LP_SET(lp_rec_on, note, 0);
        if (lp_state == LP_DUB && t < lp_on_t[note]) t = lp_len - 1U;   /* über das Ende gehalten */
        lp_insert(t, note, 0);
    }
}
static void lp_silence(void)
{
    unsigned ch = groove_midi_input_channel(track);
    for (unsigned n = 0; n < 128; ++n)
        if (LP_BIT(lp_sound, n)) (void)post((uint8_t)(0x80 + ch), (uint8_t)n, 0, 3);
    memset(lp_sound, 0, sizeof lp_sound);
}
static void lp_clear(void)
{
    lp_silence();
    lp_state = LP_EMPTY; lp_count = lp_len = lp_full = 0; memset(lp_rec_on, 0, sizeof lp_rec_on);
}
/* Wiedergabe: alle Ereignisse im Fenster (a, b] spielen */
static void lp_span(float a, float b, unsigned ch)
{
    for (unsigned i = 0; i < lp_count; ++i) {
        float t = (float)lp_t[i];
        if (t <= a || t > b) continue;
        unsigned n = lp_n[i];
        if (lp_v[i]) {
            if (LP_BIT(lp_sound, n)) (void)post((uint8_t)(0x80 + ch), (uint8_t)n, 0, 3);
            (void)post((uint8_t)(0x90 + ch), (uint8_t)n, lp_v[i], 3); LP_SET(lp_sound, n, 1);
        } else if (LP_BIT(lp_sound, n)) { (void)post((uint8_t)(0x80 + ch), (uint8_t)n, 0, 3); LP_SET(lp_sound, n, 0); }
    }
}
/* Erste Aufnahme abschließen: Länge auf ganze Schläge, offene Noten schließen */
static void lp_finish(void)
{
    if (!lp_count) { lp_clear(); return; }
    unsigned beats = ((uint32_t)lp_pos + LP_TPB / 2U) / LP_TPB;
    if (!beats) beats = 1;
    lp_len = beats * LP_TPB;
    unsigned j = 0;
    for (unsigned i = 0; i < lp_count; ++i) {
        if (lp_t[i] >= lp_len) { if (lp_v[i]) continue; lp_t[i] = lp_len - 1U; }
        lp_t[j] = lp_t[i]; lp_n[j] = lp_n[i]; lp_v[j] = lp_v[i]; ++j;
    }
    lp_count = j;
    /* noch gehaltene oder abgeschnittene Noten: am Ende loslassen */
    uint32_t open[4] = {0};
    for (unsigned i = 0; i < lp_count; ++i) LP_SET(open, lp_n[i], lp_v[i] != 0);
    for (unsigned n = 0; n < 128; ++n) if (LP_BIT(open, n)) lp_insert(lp_len - 1U, n, 0);
    memset(lp_rec_on, 0, sizeof lp_rec_on);
    lp_state = LP_PLAY;
    /* REC etwas zu spät getippt: die Noten vom Schleifenanfang sofort nachspielen
     * (bis eine Sechzehntel), sonst fehlt im ersten Durchgang die Eins */
    if (lp_pos >= (float)lp_len) {
        lp_pos -= (float)lp_len;
        if (lp_pos < LP_TPB / 4) lp_span(-1.0f, lp_pos, groove_midi_input_channel(track));
    }
}
static void lp_run(uint32_t now, unsigned bpm)
{
    uint32_t dt = now - lp_ms; lp_ms = now;
    if (dt > 200U) dt = 200U;                       /* nach einer Pause nicht nachholen */
    if (lp_state != LP_REC && lp_state != LP_PLAY && lp_state != LP_DUB && lp_state != LP_ARMED) return;
    float a = lp_pos, b = a + (float)dt * (float)(bpm ? bpm : 120U) * ((float)LP_TPB / 60000.0f);
    lp_pos = b;
    if (lp_state == LP_ARMED) { if (lp_pos >= 64.0f * LP_TPB) lp_pos -= 64.0f * LP_TPB; return; }
    if (lp_state == LP_REC) {
        if (b >= 960.0f * LP_TPB) lp_finish();     /* höchstens 960 Schläge */
        return;
    }
    unsigned ch = groove_midi_input_channel(track);
    if (b >= (float)lp_len) {
        lp_span(a, (float)lp_len, ch);
        b -= (float)lp_len; lp_pos = b;
        lp_span(-1.0f, b, ch);
    } else lp_span(a, b, ch);
}
/* Optisches Metronom beim Aufnehmen und Overdub: Schlag im 4er-Takt, Blitz im ersten Viertel */
static int lp_metro(unsigned *beat, unsigned *flash)
{
    if (lp_state != LP_ARMED && lp_state != LP_REC && lp_state != LP_DUB) return 0;
    float p = lp_pos < 0 ? lp_pos + 4.0f * LP_TPB : lp_pos;
    unsigned b = (unsigned)(p / LP_TPB);
    *beat = b & 3U; *flash = p - (float)b * LP_TPB < LP_TPB / 4;
    return 1;
}
static void lp_play_toggle(void)
{
    if (lp_state == LP_PLAY || lp_state == LP_DUB) { lp_silence(); memset(lp_rec_on, 0, sizeof lp_rec_on); lp_state = LP_STOP; }
    else if (lp_state == LP_STOP) { lp_state = LP_PLAY; lp_pos = -0.5f; }
}
static unsigned k_find(const char *title)
{
    for (unsigned i = 0; i < K_PAGES; ++i) if (!strcmp(k_pages[i].title, title)) return i;
    return 0;
}
static void k_jump(const char *a, const char *b)
{
    unsigned pa = k_find(a), pb = b ? k_find(b) : pa;
    k_page = page == KASKADE && k_page == pa ? pb : pa;
    page = KASKADE;
    if (!k_page) k_sync_browser();
}
/* Akku: ADC-Kanal des Spannungsteilers, langsam gemittelt. Schwellen wie in der Original-Firmware
 * (531/561/591 → 0–3 Balken). Am USB-Kabel misst er die Ladespannung und zeigt voll. */
static int32_t batt_raw;
static void synth_battery_read(unsigned raw)
{
    if (raw) batt_raw = batt_raw ? batt_raw + ((int32_t)raw - batt_raw) / 32 : (int32_t)raw;
}
static int synth_battery_bars(void)
{
    if (!batt_raw) return -1;
    return batt_raw >= 591 ? 3 : batt_raw >= 561 ? 2 : batt_raw >= 531 ? 1 : 0;
}
static __attribute__((noinline)) void synth_header(const struct groove_view *v)
{
    if (paint_rendering && paint_top >= 30) return;
    unsigned arp = groove_arp_enabled(track) != 0, dirty = groove_project_dirty() != 0;
    unsigned lpb = lp_len ? (unsigned)(lp_pos < 0 ? 0 : lp_pos) * 40U / lp_len : 0;
    unsigned lbeats = lp_state == LP_REC ? (lp_pos < 0 ? 0U : (unsigned)lp_pos / LP_TPB) + 1U : lp_len / LP_TPB;
    uint32_t sig = v->tempo | ((uint32_t)v->playing << 10) | (arp << 11) | (dirty << 12) |
                   ((uint32_t)(octave + 2) << 13) | ((uint32_t)v->clock_mode << 16) |
                   ((uint32_t)lp_state << 17) | ((uint32_t)lpb << 20) | ((uint32_t)(lbeats & 255U) << 26) | (lp_full << 25);
    unsigned mb = 0, mf = 0, metro = lp_metro(&mb, &mf);
    sig ^= metro ? (((mb << 1) | mf) + 1U) << 28 : 0;
    sig ^= lp_state == LP_ARMED ? ((frame_time / 250U) & 1U) << 31 : 0;
    int bars = synth_battery_bars();
    unsigned bl_blink = bars == 0 && ((frame_time / 500U) & 1U);
    sig ^= (uint32_t)(bars + 2 + 5 * (int)bl_blink) * 0x9e3779b9U;
    if (sig == cache->header_cache) return;
    cache->header_cache = sig;
    paint_fill(0, 0, 240, 29, BACK);
    if (v->clock_mode && !v->tempo) text(8, 8, "---", 2, K_LINE, BACK);
    else number(8, 8, v->tempo, 3, 2, K_CREAM, BACK);
    text(45, 15, v->clock_mode ? "EXT" : "BPM", 1, K_LINE, BACK);
    if (metro) {   /* Metronom: vier Felder, der aktuelle Schlag leuchtet, die Eins hell */
        for (unsigned i = 0; i < 4; ++i) {
            unsigned x = 74 + i * 11;
            if (i == mb) paint_fill(x, 7, 9, 15, mf ? (i ? K_LED : K_CREAM) : (i ? 0x9000 : K_LINE));
            else frame(x, 7, 9, 15, PANEL);
        }
    } else text(76, 8, v->playing ? "PLAY" : "STOP", 1, v->playing ? K_LED : K_LINE, BACK);
    if (octave && !metro) {
        char o[] = "OCT +0";
        o[4] = octave < 0 ? '-' : '+'; o[5] = (char)('0' + (octave < 0 ? -octave : octave));
        text(76, 18, o, 1, K_CREAM, BACK);
    }
    if (lp_state) {
        static const char *const names[] = {"", "REC?", "REC", "LOOP", "DUB", "LOOP"};
        static const uint16_t cols[] = {0, 0xf862, 0xf862, 0xf79a, 0xfd20, 0x9490};
        int on = lp_state != LP_ARMED || !((frame_time / 250U) & 1U);
        text(122, 4, names[lp_state], 1, on ? cols[lp_state] : PANEL, BACK);
        if (lp_state != LP_ARMED) {
            char b[8]; decimal(b, (int)lbeats, 1);
            text(152, 4, b, 1, K_LINE, BACK);
        }
        if (lp_len) {
            paint_fill(122, 14, 40, 3, PANEL);
            paint_fill(122, 14, lpb + 1U, 3, lp_state == LP_STOP ? K_LINE : cols[lp_state]);
        }
        if (lp_full) text(122, 20, "FULL", 1, AMBER, BACK);
        else if (dirty) text(122, 20, "SAVE?", 1, AMBER, BACK);
    } else if (dirty) text(134, 12, "SAVE?", 1, AMBER, BACK);
    if (arp) text(174, 12, "ARP", 1, K_LED, BACK);
    /* Akku-Symbol rechts oben: drei Balken, fast leer orange, leer rot blinkend */
    if (bars >= 0) {
        uint16_t c = bars >= 2 ? K_CREAM : bars == 1 ? AMBER : K_LED;
        frame(200, 8, 28, 14, bl_blink ? BACK : c);
        paint_fill(228, 12, 3, 6, bl_blink ? BACK : c);
        for (int i = 0; i < 3; ++i) paint_fill(203 + 8 * (unsigned)i, 11, 6, 8, i < bars ? c : BACK);
    }
}
/* Arpeggiator-Rhythmus: fertige Muster für K4 (Bit 0 = Schritt 1) */
static const struct { const char *name; uint8_t len, steps; } ar_patterns[] = {
    {"ALL", 8, 0xff}, {"1 3 5 7", 8, 0x55}, {"OFFBEAT", 8, 0xaa}, {"GALLOP", 8, 0xdb},
    {"3+3+2", 8, 0x49}, {"SKIP 4", 8, 0x77}, {"TRESILLO", 8, 0x6d}, {"PUSH", 8, 0xb5},
    {"DOTTED", 6, 0x09}, {"TRIPLET", 6, 0x2d}, {"1 OF 3", 3, 0x01}, {"2 OF 3", 3, 0x03},
};
enum { AR_PATTERNS = sizeof ar_patterns / sizeof ar_patterns[0] };
static unsigned ar_cursor, ar_pattern;
static int ar_pattern_index(const struct kaskade_patch *p)
{
    for (unsigned i = 0; i < AR_PATTERNS; ++i)
        if (ar_patterns[i].len == p->arp_len && ((ar_patterns[i].steps ^ p->arp_steps) & ((1U << p->arp_len) - 1U)) == 0) return (int)i;
    return -1;
}
static void synth_rhythm_edit(unsigned i, int d)
{
    const struct kaskade_patch *p = kaskade_patch_get();
    unsigned len = p->arp_len, steps = p->arp_steps;
    if (i == 0) len = (unsigned)clamp((int)len + d, 1, 8);
    else if (i == 1) ar_cursor = (unsigned)clamp((int)ar_cursor + d, 0, 7);
    else if (i == 2) steps = d > 0 ? steps | (1U << ar_cursor) : steps & ~(1U << ar_cursor);
    else {
        int k = ar_pattern_index(p);
        ar_pattern = (unsigned)clamp((k < 0 ? (int)ar_pattern : k) + d, 0, AR_PATTERNS - 1);
        len = ar_patterns[ar_pattern].len; steps = ar_patterns[ar_pattern].steps;
    }
    if (ar_cursor >= len) ar_cursor = len - 1U;
    if (!(steps & ((1U << len) - 1U))) steps |= 1U;   /* mindestens ein Schritt spielt */
    kaskade_arp_rhythm(len, steps);
    groove_project_touch();
}
static void synth_rhythm_draw(void)
{
    const struct kaskade_patch *p = kaskade_patch_get();
    unsigned pos = kaskade_arp_position(), run = groove_arp_enabled(track) != 0;
    for (unsigned i = 0; i < 8; ++i) {
        unsigned x = 13 + i * 27, in = i < p->arp_len, on = in && ((p->arp_steps >> i) & 1U);
        paint_fill(x, 122, 24, 26, BACK);
        if (in) frame(x, 122, 24, 26, i == ar_cursor ? K_CREAM : K_LINE);
        else frame(x, 122, 24, 26, PANEL);
        if (on) paint_fill(x + 3, 125, 18, 20, run && i == pos ? K_CREAM : K_LED);
        else if (in && run && i == pos) paint_fill(x + 9, 132, 6, 6, K_LINE);
        char n[2] = {(char)('1' + i), 0};
        text(x + 9, 152, n, 1, in ? (i == ar_cursor ? K_CREAM : K_LINE) : PANEL, BACK);
    }
    paint_fill(13 + ar_cursor * 27, 162, 24, 2, K_CREAM);
}
static __attribute__((noinline)) void synth_arp_draw(void)
{
    if (paint_rendering && paint_top + PAINT_ROWS <= 32) return;
    if (!paint_rendering) {
        uint32_t sig = (groove_arp_enabled(track) << 8) + (arp_page << 9);
        for (unsigned i = 0; i < 6; ++i) sig = sig * 33U + groove_arp_setting(track, i);
        if (arp_page == 2) {
            const struct kaskade_patch *p = kaskade_patch_get();
            sig = sig * 33U + p->arp_len; sig = sig * 257U + p->arp_steps; sig = sig * 9U + ar_cursor;
            sig = sig * 9U + kaskade_arp_position();
        }
        if (notice) sig = signature(sig, notice, (unsigned)strlen(notice));
        if (cache->middle_cache == sig) return;
        cache->middle_cache = sig;
    }
    paint_fill(0, 32, 240, 208, BACK);
    memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
    k_cheeks(32);
    text(10, 40, "ARPEGGIATOR", 2, K_CREAM, BACK);
    k_section(62, arp_page == 2 ? "RHYTHM" : arp_page ? "SWING / HOLD" : "NOTES");
    if (arp_page == 2) {
        const struct kaskade_patch *p = kaskade_patch_get();
        text(10, 84, "STEPS OFF REST - NOTES KEEP MOVING", 1, K_CREAM, BACK);
        text(10, 100, groove_arp_enabled(track) ? "ARP ON" : "ARP OFF - TAP ARP TO HEAR IT", 1, K_LINE, BACK);
        synth_rhythm_draw();
        char a[4], b[4];
        decimal(a, p->arp_len, 1); decimal(b, (int)ar_cursor + 1, 1);
        int k = ar_pattern_index(p);
        knob(0, "LENGTH", a, K_LED);
        knob(1, "STEP", b, K_LED);
        knob(2, "PLAY/REST", (p->arp_steps >> ar_cursor) & 1U ? "PLAY" : "REST", K_LED);
        knob(3, "PATTERN", k < 0 ? "CUSTOM" : ar_patterns[k].name, K_LED);
        if (notice) text(10, 231, notice, 1, AMBER, BACK);
        return;
    }
    text(10, 84, !groove_arp_enabled(track) ? "OFF - TAP ARP TO ENABLE" : groove_arp_setting(track, 5) ? "ON - HOLD LATCHES YOUR CHORD" : "ON - HOLD KEYS TO PLAY", 1, K_CREAM, BACK);
    text(10, 104, "RATE FOLLOWS BPM / MIDI CLOCK", 1, K_LINE, BACK);
    text(10, 120, "SEQ TAP TEMPO  FX DELAY", 1, K_LINE, BACK);
    static const char *const rates[] = {"1/4", "1/8", "1/16", "1/32"};
    static const char *const modes[] = {"UP", "DOWN", "UP-DN", "RANDOM"};
    char a[12], b[12];
    if (!arp_page) {
        decimal(a, groove_arp_setting(track, 2) + 1, 1); strcat(a, " OCT");
        decimal(b, (groove_arp_setting(track, 3) + 1) * 25, 1); strcat(b, "%");
        knob(0, "RATE", rates[groove_arp_setting(track, 0) & 3], K_LED);
        knob(1, "DIRECTION", modes[groove_arp_setting(track, 1) & 3], K_LED);
        knob(2, "RANGE", a, K_LED);
        knob(3, "GATE", b, K_LED);
    } else {
        decimal(a, groove_arp_setting(track, 4), 1); strcat(a, "%");
        knob(0, "SWING", a, K_LED);
        knob(1, "HOLD", groove_arp_setting(track, 5) ? "ON" : "OFF", K_LED);
        knob(2, "", "", K_LED); knob(3, "", "", K_LED);
    }
    if (notice) text(10, 231, notice, 1, AMBER, BACK);
}
static void synth_leds(const struct groove_view *v)
{
    uint32_t bits = 0;
    for (unsigned key = 0; key < 27; ++key)
        if (key_note[key] != 0xff) bits |= 1U << key;
    uint32_t changed = bits ^ led_cache;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (bits >> key) & 1U);
    led_cache = bits;
    /* Alle belegten Tasten leuchten, damit ihre Beschriftung lesbar ist. Was gerade gilt,
     * blinkt: die Taste der offenen Seite, ARP wenn an, PLAY im Lauf, SAVE bei Ungespeichertem,
     * OCT bei Transposition. REC ist nicht belegt und bleibt aus. */
    unsigned kp = page == KASKADE ? k_page : ~0U, blink = (frame_time / 300U) & 1U;
    uint32_t active = ((octave < 0) << OCT_DOWN) | ((octave > 0) << OCT_UP)
        | ((kp == 0) << HOME) | ((kp == k_find("MOD FX") || kp == k_find("DELAY")) << FX)
        | ((kp == k_find("FILTER ENV") || kp == k_find("AMP ENV")) << ENV) | ((kp == k_find("LFO") || kp == k_find("POLY MOD")) << LFO)
        | ((kp == k_find("OSCILLATORS") || kp == k_find("OSC 2 / GLIDE")) << EDIT)
        | ((kp == k_find("LADDER FILTER") || kp == k_find("FILTER MOD")) << SCL)
        | ((kp == k_find("USER SOUNDS")) << GLO)
        | ((groove_arp_enabled(track) != 0 || page == ARP_EDIT) << ARP) | ((v->playing != 0) << PLAY)
        | ((groove_project_dirty() != 0) << SAVE);
    bits = (0x3fffU & ~BUTTON(REC)) & ~(blink ? active : 0U);
    /* REC: blinkt schnell beim Aufnehmen, leuchtet bei laufender Schleife, blinkt langsam beim Overdub */
    unsigned fast = (frame_time / 150U) & 1U;
    if ((lp_state == LP_ARMED && fast) || lp_state == LP_REC || lp_state == LP_PLAY || (lp_state == LP_DUB && blink))
        bits |= BUTTON(REC);
    /* Metronom: PLAY und SEQ blitzen auf jedem Schlag, auf der Eins zusätzlich OCT - und OCT + */
    unsigned mb = 0, mf = 0;
    if (lp_metro(&mb, &mf)) {
        uint32_t m = BUTTON(PLAY) | BUTTON(SEQ) | BUTTON(OCT_DOWN) | BUTTON(OCT_UP);
        bits &= ~m;
        if (mf) bits |= BUTTON(PLAY) | BUTTON(SEQ) | (mb ? 0U : BUTTON(OCT_DOWN) | BUTTON(OCT_UP));
    }
    changed = bits ^ button_led_cache;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (bits >> key) & 1U);
    button_led_cache = (uint16_t)bits;
}
static unsigned synth_dark;   /* Bildschirm und Lichter aus */
static void synth_body(void)
{
    if (synth_dark) {
        /* einmal schwarz malen und jedes Licht ausschalten */
        if (cache->shown_page != 0xd0) {
            cache->shown_page = 0xd0;
            paint_fill(0, 0, 240, 240, 0);
            if (!paint_rendering) {
                for (unsigned k = 0; k < 41; ++k) fm1_led_set(k, 0);
                led_cache = 0; button_led_cache = 0;
            }
        }
        return;
    }
    unsigned visible = boot_active ? STARTUP : page;
    if (visible != cache->shown_page) {
        cache->shown_page = visible;
        paint_fill(0, 0, 240, 240, BACK);
        if (visible != STARTUP) paint_fill(0, 29, 240, 1, PANEL);
        cache->header_cache = cache->title_cache = cache->middle_cache = cache->hint_cache = cache->hold_cache = ~0U;
        memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
    }
    if (visible == STARTUP) { boot_draw(); return; }
    const struct groove_view *v = &frame_views[track];
    if (!paint_rendering) synth_leds(v);
    synth_header(v);
    if (visible == ARP_EDIT) synth_arp_draw(); else kaskade_draw();
}
static int synth_apply(const struct fm1_controls *controls, uint32_t now)
{
    uint32_t pressed = controls->buttons & ~previous_buttons;
    previous_buttons = controls->buttons;
    previous_keys = controls->keys;
    blocked_keys &= controls->keys;
    if (pressed || encoder_active(controls->encoders)) notice = NULL;
    read_encoders(controls, now, 0);   /* Beschleunigung beim schnellen Drehen */
    if (retry_reset) {
        blocked_keys = controls->keys;
        if (!post(0xff, 0, 0, 1)) return 0;
        retry_reset = 0;
        memset(key_note, 0xff, sizeof key_note); project_keys = 0;
    }
    synth_battery_read(controls->battery);
    if (kaskade_track() < GROOVE_TRACKS) track = kaskade_track();
    if (page != KASKADE && page != ARP_EDIT) page = KASKADE;
    /* HOME + REC 2 s halten: dunkel schalten bzw. wieder hell (REC ist sonst unbelegt) */
    {
        static uint32_t dark_ms; static unsigned dark_done;
        const uint32_t both = BUTTON(HOME) | BUTTON(REC);
        if ((controls->buttons & both) == both) {
            if (!dark_ms) dark_ms = now | 1U;
            else if (!dark_done && now - dark_ms >= 2000U) {
                dark_done = 1; synth_dark = !synth_dark;
                cache->shown_page = ~0U; notice = NULL;
            }
        } else { dark_ms = 0; dark_done = 0; }
    }
    /* Phrasen-Recorder: REC tippen / 1 s halten (nicht zusammen mit HOME) */
    {
        static uint32_t rec_t; static unsigned rec_st;   /* 1 gedrückt, 2 verbraucht */
        if (controls->buttons & BUTTON(HOME)) rec_st = rec_st ? 2 : 0;
        if ((pressed & BUTTON(REC)) && !(controls->buttons & BUTTON(HOME))) { rec_st = 1; rec_t = now; }
        if (rec_st == 1 && (controls->buttons & BUTTON(REC)) && now - rec_t >= 1000U && !synth_dark) {
            rec_st = 2;
            if (lp_state) {
                unsigned had = lp_state >= LP_PLAY;
                lp_clear(); notice = "LOOP DELETED"; notice_until = now + 2000U;
                if (had) (void)post(0xfc, 0, 0, 1);   /* Takt mit anhalten */
            }
        }
        if (!(controls->buttons & BUTTON(REC))) {
            if (rec_st == 1 && !synth_dark) {
                notice_until = now + 2500U;
                switch (lp_state) {
                case LP_EMPTY: lp_state = LP_ARMED; lp_pos = 0; lp_count = lp_full = 0; notice = "REC READY - FIRST NOTE STARTS"; break;
                case LP_ARMED: lp_state = LP_EMPTY; notice = "REC CANCELLED"; break;
                case LP_REC:
                    lp_finish(); notice = lp_state ? "LOOP - REC OVERDUB  HOLD REC DELETE" : "NOTHING RECORDED";
                    if (lp_state) { struct groove_view tv = {0}; groove_get_view(track, 0, &tv); if (!tv.playing) (void)post(0xfa, 0, 0, 1); }
                    break;
                case LP_PLAY: lp_state = LP_DUB; notice = "OVERDUB - PLAY ALONG"; break;
                case LP_DUB: lp_state = LP_PLAY; memset(lp_rec_on, 0, sizeof lp_rec_on); notice = "OVERDUB OFF"; break;
                default: lp_play_toggle(); notice = "LOOP"; (void)post(0xfa, 0, 0, 1); break;
                }
            }
            rec_st = 0;
        }
    }
    if (synth_dark) goto play;   /* im Dunkeln: nur spielen */
    /* Notaus wie überall: HOME + PLAY */
    if ((controls->buttons & (BUTTON(HOME) | BUTTON(PLAY))) == (BUTTON(HOME) | BUTTON(PLAY)) &&
        (pressed & (BUTTON(HOME) | BUTTON(PLAY)))) {
        blocked_keys |= controls->keys;
        if (!post(0xff, 0, 0, 1)) return 0;
        memset(key_note, 0xff, sizeof key_note); project_keys = 0;
        page = KASKADE;
        return 1;
    }
    unsigned arp_tap = arp_down && !(controls->buttons & BUTTON(ARP)) && !arp_long;
    if (!(controls->buttons & BUTTON(ARP))) arp_down = arp_long = 0;
    if (pressed & BUTTON(ARP)) { arp_down = 1; arp_long = 0; arp_ms = now; }
    if (arp_down && !arp_long && now - arp_ms >= 600U) { arp_long = 1; arp_page = 0; page = ARP_EDIT; }
    if (arp_tap) {
        if (!release_keys()) return 0;
        blocked_keys |= controls->keys;
        groove_arp_set(track, !groove_arp_enabled(track));
        notice = groove_arp_enabled(track) ? "ARP ON - HOLD ARP FOR SETTINGS" : "ARP OFF";
        notice_until = now + 2000U;
    }
    if (pressed & BUTTON(HOME)) k_jump("PROGRAM", 0);
    if (pressed & BUTTON(EDIT)) k_jump("OSCILLATORS", "OSC 2 / GLIDE");
    if (pressed & BUTTON(SCL)) k_jump("LADDER FILTER", "FILTER MOD");
    if (pressed & BUTTON(ENV)) k_jump("FILTER ENV", "AMP ENV");
    if (pressed & BUTTON(LFO)) k_jump("LFO", "POLY MOD");
    if (pressed & BUTTON(FX)) k_jump("MOD FX", "DELAY");
    if (pressed & BUTTON(GLO)) k_jump("USER SOUNDS", 0);
    if (pressed & BUTTON(SEQ)) groove_screen_tap(now);
    if (pressed & BUTTON(SAVE)) {
        int r = groove_project_save_slot(groove_project_slot());
        notice = r ? "SAVE FAILED - TRY AGAIN" : "SAVED"; notice_until = now + 2000U;
    }
    octave = clamp(octave + !!(pressed & BUTTON(OCT_UP)) - !!(pressed & BUTTON(OCT_DOWN)), -2, 2);
    if (page == ARP_EDIT) {
        arp_page = (unsigned)clamp((int)arp_page + controls->encoders[1], 0, 2);
        for (unsigned i = 0; i < 4; ++i)
            if (controls->encoders[2 + i] && arp_page == 2) synth_rhythm_edit(i, controls->encoders[2 + i]);
            else if (controls->encoders[2 + i] && (!arp_page || i < 2))
                groove_arp_edit(track, arp_page ? i + 4 : i, controls->encoders[2 + i]);
    } else kaskade_controls(controls, now);
    if (pressed & BUTTON(PLAY)) {
        struct groove_view view = {0};
        groove_get_view(track, 0, &view);
        unsigned want = !view.playing;
        if (lp_state >= LP_PLAY) {   /* mit Schleife: PLAY hält sie an bzw. startet sie von vorn */
            lp_play_toggle(); want = lp_state != LP_STOP;
            if (lp_state == LP_STOP) notice = "LOOP STOPPED - PLAY RESTARTS"; else notice = "LOOP";
            notice_until = now + 2000U;
        }
        if (want != !!view.playing && !post(want ? 0xfa : 0xfc, 0, 0, 1)) return 0;
    }
    /* Tasten spielen Kaskade */
play:;
    {
        struct groove_view tv = {0};
        groove_get_view(track, 0, &tv);
        lp_run(now, tv.tempo);
        while (lp_midi_r != lp_midi_w) {   /* Noten von MIDI in die Aufnahme */
            uint32_t e = lp_midi_q[lp_midi_r & 15U]; lp_midi_r = lp_midi_r + 1U;
            lp_note(e & 127U, (e >> 8) & 127U, now);
        }
    }
    uint32_t keys = controls->keys & ~blocked_keys;
    {   /* erste Taste nach dem Loslassen aller Tasten: Arp-Rhythmus beginnt bei Schritt 1 */
        unsigned held = 0;
        for (unsigned key = 0; key < 27; ++key) held |= key_note[key] != 0xff;
        if (!held && keys) kaskade_arp_restart();
    }
    for (unsigned key = 0; key < 27; ++key) {
        unsigned note = groove_key_note(track, key, octave);
        if (key_note[key] != 0xff && (!(keys & (1U << key)) || key_note[key] != note || key_track[key] != track)) {
            if (!post((uint8_t)(0x80 + groove_midi_input_channel(key_track[key])), key_note[key], 0, 3)) return 0;
            lp_note(key_note[key], 0, now);
            key_note[key] = 0xff;
        }
        if (note < 128 && (keys & (1U << key)) && key_note[key] == 0xff) {
            if (!post((uint8_t)(0x90 + groove_midi_input_channel(track)), (uint8_t)note, 100, 3)) return 0;
            lp_note(note, 100, now);
            key_note[key] = (uint8_t)note;
            key_track[key] = (uint8_t)track;
        }
    }
    return 1;
}
#endif

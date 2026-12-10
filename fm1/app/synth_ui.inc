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
 *   ARP           Arpeggiator an/aus, halten: Einstellungen
 *   SAVE          Klang, Arpeggiator und Tempo dauerhaft speichern
 *   PLAY          Takt starten/stoppen (für Arpeggiator mit MIDI-Clock)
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
static __attribute__((noinline)) void synth_header(const struct groove_view *v)
{
    if (paint_rendering && paint_top >= 30) return;
    unsigned arp = groove_arp_enabled(track) != 0, dirty = groove_project_dirty() != 0;
    uint32_t sig = v->tempo | ((uint32_t)v->playing << 10) | (arp << 11) | (dirty << 12) |
                   ((uint32_t)(octave + 2) << 13) | ((uint32_t)v->clock_mode << 16);
    if (sig == cache->header_cache) return;
    cache->header_cache = sig;
    paint_fill(0, 0, 240, 29, BACK);
    if (v->clock_mode && !v->tempo) text(8, 8, "---", 2, K_LINE, BACK);
    else number(8, 8, v->tempo, 3, 2, K_CREAM, BACK);
    text(45, 15, v->clock_mode ? "EXT" : "BPM", 1, K_LINE, BACK);
    text(76, 8, v->playing ? "PLAY" : "STOP", 1, v->playing ? K_LED : K_LINE, BACK);
    if (octave) {
        char o[] = "OCT +0";
        o[4] = octave < 0 ? '-' : '+'; o[5] = (char)('0' + (octave < 0 ? -octave : octave));
        text(76, 18, o, 1, K_CREAM, BACK);
    }
    if (dirty) text(134, 12, "SAVE?", 1, AMBER, BACK);
    paint_fill(181, 7, 51, 16, arp ? K_SEL : PANEL);
    text(192, 12, arp ? "ARP" : "LIVE", 1, arp ? K_LED : K_CREAM, arp ? K_SEL : PANEL);
}
static __attribute__((noinline)) void synth_arp_draw(void)
{
    if (paint_rendering && paint_top + PAINT_ROWS <= 32) return;
    if (!paint_rendering) {
        uint32_t sig = (groove_arp_enabled(track) << 8) + (arp_page << 9);
        for (unsigned i = 0; i < 6; ++i) sig = sig * 33U + groove_arp_setting(track, i);
        if (notice) sig = signature(sig, notice, (unsigned)strlen(notice));
        if (cache->middle_cache == sig) return;
        cache->middle_cache = sig;
    }
    paint_fill(0, 32, 240, 208, BACK);
    memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
    k_cheeks(32);
    text(10, 40, "ARPEGGIATOR", 2, K_CREAM, BACK);
    k_section(62, arp_page ? "SWING / HOLD" : "NOTES");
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
    text(10, 231, notice ? notice : "ALGO PAGE  ARP ON/OFF  HOME BACK", 1, notice ? AMBER : K_LINE, BACK);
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
        arp_page = (unsigned)clamp((int)arp_page + controls->encoders[1], 0, 1);
        for (unsigned i = 0; i < 4; ++i)
            if (controls->encoders[2 + i] && (!arp_page || i < 2))
                groove_arp_edit(track, arp_page ? i + 4 : i, controls->encoders[2 + i]);
    } else kaskade_controls(controls, now);
    if (pressed & BUTTON(PLAY)) {
        struct groove_view view = {0};
        groove_get_view(track, 0, &view);
        if (!post(view.playing ? 0xfc : 0xfa, 0, 0, 1)) return 0;
    }
    /* Tasten spielen Kaskade */
play:;
    uint32_t keys = controls->keys & ~blocked_keys;
    for (unsigned key = 0; key < 27; ++key) {
        unsigned note = groove_key_note(track, key, octave);
        if (key_note[key] != 0xff && (!(keys & (1U << key)) || key_note[key] != note || key_track[key] != track)) {
            if (!post((uint8_t)(0x80 + groove_midi_input_channel(key_track[key])), key_note[key], 0, 3)) return 0;
            key_note[key] = 0xff;
        }
        if (note < 128 && (keys & (1U << key)) && key_note[key] == 0xff) {
            if (!post((uint8_t)(0x90 + groove_midi_input_channel(track)), (uint8_t)note, 100, 3)) return 0;
            key_note[key] = (uint8_t)note;
            key_track[key] = (uint8_t)track;
        }
    }
    return 1;
}
#endif

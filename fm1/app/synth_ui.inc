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
 *   GLO           eigene Klänge (USER)     SEQ  Loopstation (dort: Tempo tippen)
 *   ARP           Arpeggiator an/aus, halten: Einstellungen (3 Seiten mit ALGORITHM:
 *                 Noten, Swing/Hold, Rhythmus mit 8 Schritten wie beim microKORG)
 *   SAVE          Klang, Arpeggiator und Tempo dauerhaft speichern
 *   PLAY          Takt starten/stoppen (für Arpeggiator mit MIDI-Clock)
 *   REC           Loopstation, gewählte Spur: leer = aufnehmen (erste Spur: ab der ersten Note),
 *                 nochmal = Schleife; mit Inhalt = Overdub an/aus. 1 s halten = Spur löschen.
 *                 PLAY hält alle Loops an bzw. startet sie von vorn. Seite LOOPS (SEQ):
 *                 K1 Spur, K2 Stumm, K3 Solo, K4 Undo, PRESETS Klang der Spur.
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
/* ---- Loopstation: 4 Spuren, jede mit eigener Klangebene ----
 * Gespeichert werden Noten (Tasten, MIDI auf dem Kaskade-Kanal, bei Arpeggiator dessen Noten)
 * mit Zeit in Schlag-Bruchteilen; die Schleifen folgen dem Tempo. Die erste Spur legt die
 * Grundlänge fest, weitere sind 1–8 mal so lang. Jeder Aufnahmedurchgang ist ein „Take“,
 * UNDO nimmt den letzten Take einer Spur zurück. Mit SAVE landen die Loops im Projektplatz. */
enum { LS_TRACKS = 4, LS_EVENTS = 960, LP_TPB = 480 };
enum { LS_IDLE, LS_ARMED, LS_REC, LS_DUB };
struct ls_ev { int32_t t; uint8_t note, vel, trk, take; };
struct ls_track { uint32_t len; int32_t off; uint8_t take, mute, solo, used; };
static struct ls_ev ls_ev[LS_EVENTS];
static struct ls_track ls_tr[LS_TRACKS];
static unsigned ls_count, ls_full, ls_run, ls_sel, ls_mode, ls_rt;
static uint32_t ls_base;                 /* Grundlänge in Ticks, 0 = keine Loops */
static float ls_g;                       /* globale Position in Ticks */
static int32_t ls_cs;                    /* REC: globale Zeit, die Zeit 0 der Spur ist */
static uint32_t ls_ms;
static int32_t ls_on_t[128];
static uint32_t ls_rec_on[4], ls_sound[LS_TRACKS][4];
static volatile uint32_t lp_midi_q[16];
static volatile unsigned lp_midi_w, lp_midi_r;
#define LP_BIT(a, n) ((a)[(n) >> 5] & (1U << ((n) & 31U)))
#define LP_SET(a, n, on) ((on) ? ((a)[(n) >> 5] |= 1U << ((n) & 31U)) : ((a)[(n) >> 5] &= ~(1U << ((n) & 31U))))
/* Vom MIDI-Empfang: Note für Kaskade (nur weiterreichen, keine Arbeit hier) */
void synth_loop_midi(uint8_t status, uint8_t note, uint8_t vel)
{
    unsigned w = lp_midi_w;
    if (w - lp_midi_r >= 16U || note > 127) return;
    unsigned on = (status & 0xf0U) == 0x90U && vel;
    lp_midi_q[w & 15U] = note | ((uint32_t)(on ? vel : 0) << 8);
    lp_midi_w = w + 1U;
}
static unsigned ls_any(void) { for (unsigned t = 0; t < LS_TRACKS; ++t) if (ls_tr[t].used) return 1; return 0; }
static unsigned ls_audible(unsigned t)
{
    unsigned solo = 0;
    for (unsigned i = 0; i < LS_TRACKS; ++i) solo |= ls_tr[i].solo && ls_tr[i].used;
    return ls_tr[t].used && !ls_tr[t].mute && (!solo || ls_tr[t].solo);
}
static float ls_tpos(unsigned t, float g)
{
    float len = (float)ls_tr[t].len, d = g - (float)ls_tr[t].off;
    if (len <= 0) return 0;
    d -= (float)(int)(d / len) * len;
    return d < 0 ? d + len : d;
}
static void ls_insert(int32_t t, unsigned note, unsigned vel, unsigned trk, unsigned take)
{
    if (ls_count >= LS_EVENTS) { ls_full = 1; return; }
    unsigned i = ls_count++;
    while (i && ls_ev[i - 1].t > t) { ls_ev[i] = ls_ev[i - 1]; --i; }
    ls_ev[i].t = t; ls_ev[i].note = (uint8_t)note; ls_ev[i].vel = (uint8_t)vel; ls_ev[i].trk = (uint8_t)trk; ls_ev[i].take = (uint8_t)take;
}
/* Reihenfolge: Zeit, bei gleicher Zeit erst Loslassen, dann Anschlagen (sonst würgt das Loslassen einer
 * vorigen Note die neue gleich wieder ab, z. B. nach der Quantisierung) */
static int ls_after(const struct ls_ev *a, const struct ls_ev *b) { return a->t != b->t ? a->t > b->t : a->vel && !b->vel; }
static void ls_sort(void)
{
    for (unsigned i = 1; i < ls_count; ++i) {
        struct ls_ev e = ls_ev[i]; unsigned j = i;
        while (j && ls_after(&ls_ev[j - 1], &e)) { ls_ev[j] = ls_ev[j - 1]; --j; }
        ls_ev[j] = e;
    }
}
/* Nach jeder Aufnahme (auch Overdub): Anschläge auf das 16tel-Raster, das Loslassen wandert mit (Notenlänge
 * bleibt), mindestens ein 64tel lang. Nur der eben aufgenommene Take; die Zeiten sind schon in die Schleife gefaltet. */
enum { LS_Q = LP_TPB / 4 };
static void ls_quantize(unsigned t, unsigned take)
{
    int32_t len = (int32_t)ls_tr[t].len;
    if (len <= 0) return;
    static int32_t shift[128], onq[128];
    uint32_t open[4] = {0, 0, 0, 0};
    for (unsigned i = 0; i < ls_count; ++i) {
        struct ls_ev *e = &ls_ev[i];
        if (e->trk != t || e->take != take) continue;
        unsigned n = e->note;
        if (e->vel) {
            int32_t q = (e->t + LS_Q / 2) / LS_Q * LS_Q;
            shift[n] = q - e->t; onq[n] = q; LP_SET(open, n, 1);
            e->t = q;
        } else if (LP_BIT(open, n)) {
            int32_t x = e->t + shift[n];
            if (x < onq[n] + LS_Q / 4) x = onq[n] + LS_Q / 4;
            e->t = x; LP_SET(open, n, 0);
        }
    }
    for (unsigned i = 0; i < ls_count; ++i) if (ls_ev[i].trk == t && ls_ev[i].take == take) {
        int32_t x = ls_ev[i].t % len; ls_ev[i].t = x < 0 ? x + len : x;
    }
    ls_sort();
}
static void ls_silence(unsigned t)
{
    for (unsigned n = 0; n < 128; ++n) if (LP_BIT(ls_sound[t], n)) kaskade_loop_note(t, n, 0);
    memset(ls_sound[t], 0, sizeof ls_sound[t]);
}
static void ls_drop(unsigned t, int take)   /* take < 0: alle Ereignisse der Spur */
{
    unsigned j = 0;
    for (unsigned i = 0; i < ls_count; ++i)
        if (!(ls_ev[i].trk == t && (take < 0 || ls_ev[i].take == take))) ls_ev[j++] = ls_ev[i];
    ls_count = j; ls_full = 0;
}
static void ls_empty_check(void)
{
    if (ls_any()) return;
    ls_base = 0; ls_run = 0; ls_g = 0;
}
/* Eine gespielte Note in die laufende Aufnahme */
static void lp_note(unsigned note, unsigned vel, uint32_t now)
{
    (void)now;
    if (note > 127) return;
    if (ls_mode == LS_ARMED && vel) {
        /* erste Spur: beginnt auf dem Metronom-Schlag, der der ersten Note am nächsten liegt */
        float beat = (float)(int)((ls_g + LP_TPB / 2) / LP_TPB) * LP_TPB;
        ls_g -= beat; ls_mode = LS_REC; ls_cs = 0; ls_run = 1;
    }
    if (ls_mode != LS_REC && ls_mode != LS_DUB) return;
    struct ls_track *tr = &ls_tr[ls_rt];
    int32_t t = ls_mode == LS_REC ? (int32_t)(ls_g - (float)ls_cs) : (int32_t)ls_tpos(ls_rt, ls_g);
    if (vel) {
        if (ls_count + 2U > LS_EVENTS) { ls_full = 1; return; }   /* Platz für das Loslassen lassen */
        ls_insert(t, note, vel, ls_rt, tr->take); ls_on_t[note] = t; LP_SET(ls_rec_on, note, 1);
    } else if (LP_BIT(ls_rec_on, note)) {
        LP_SET(ls_rec_on, note, 0);
        if (ls_mode == LS_DUB && t < ls_on_t[note]) t = (int32_t)tr->len - 1;   /* über das Ende gehalten */
        ls_insert(t, note, 0, ls_rt, tr->take);
    }
}
/* Wiedergabe einer Spur im Fenster (a, b] ihrer eigenen Zeit */
static void ls_span(unsigned t, float a, float b)
{
    for (unsigned i = 0; i < ls_count; ++i) {
        const struct ls_ev *e = &ls_ev[i];
        if (e->trk != t) continue;
        float x = (float)e->t;
        if (x <= a || x > b) continue;
        unsigned n = e->note;
        if (e->vel) {
            if (LP_BIT(ls_sound[t], n)) kaskade_loop_note(t, n, 0);
            kaskade_loop_note(t, n, e->vel); LP_SET(ls_sound[t], n, 1);
        } else if (LP_BIT(ls_sound[t], n)) { kaskade_loop_note(t, n, 0); LP_SET(ls_sound[t], n, 0); }
    }
}
/* Aufnahme einer Spur abschließen: Länge festlegen, Zeiten in die Schleife falten */
static void ls_finish(void)
{
    unsigned t = ls_rt; struct ls_track *tr = &ls_tr[t];
    unsigned have = 0;
    for (unsigned i = 0; i < ls_count; ++i) have |= ls_ev[i].trk == t;
    ls_mode = LS_IDLE;
    if (!have) { memset(tr, 0, sizeof *tr); memset(ls_rec_on, 0, sizeof ls_rec_on); ls_empty_check(); return; }
    float span = ls_g - (float)ls_cs;
    uint32_t len; unsigned first = !ls_base;
    /* Länge immer auf die nächste feste Länge AUFrunden (wer früher aufhört, bekommt trotzdem den
     * vollen Takt); nur wer knapp nach einer Grenze tippt (< 1/4 Schlag), bleibt bei der kleineren. */
    float need = span - LP_TPB / 4;
    if (!ls_base) {
        static const uint8_t lens[] = {2, 4, 8, 12, 16};
        unsigned beats = 0;
        for (unsigned i = 0; i < sizeof lens && !beats; ++i) if ((float)(lens[i] * LP_TPB) >= need) beats = lens[i];
        if (!beats) beats = ((unsigned)(need / LP_TPB) + 4U) / 4U * 4U;   /* darüber: ganze 4er-Takte */
        if (beats > 960) beats = 960;
        ls_base = len = beats * LP_TPB;
    } else {
        int m = 1;
        while (m < 8 && (float)((uint32_t)m * ls_base) < need) ++m;
        len = (uint32_t)m * ls_base;
    }
    tr->len = len; tr->off = ls_cs; tr->used = 1;
    /* noch gehaltene Noten: an der aktuellen Stelle loslassen */
    int32_t now_t = (int32_t)span;
    for (unsigned n = 0; n < 128; ++n) if (LP_BIT(ls_rec_on, n)) {
        int32_t x = now_t; if ((((x % (int32_t)len) + (int32_t)len) % (int32_t)len) == (((ls_on_t[n] % (int32_t)len) + (int32_t)len) % (int32_t)len)) x = ls_on_t[n] + (int32_t)len - 1;
        ls_insert(x, n, 0, t, tr->take);
    }
    memset(ls_rec_on, 0, sizeof ls_rec_on);
    for (unsigned i = 0; i < ls_count; ++i) if (ls_ev[i].trk == t) {
        int32_t x = ls_ev[i].t % (int32_t)len; ls_ev[i].t = x < 0 ? x + (int32_t)len : x;
    }
    ls_sort();
    ls_quantize(t, tr->take);
    /* erste Spur, REC etwas zu spät getippt: die Noten vom Anfang sofort nachspielen */
    if (first && span >= (float)len && span - (float)len < LP_TPB / 4 && ls_audible(t))
        ls_span(t, -1.0f, span - (float)len);
}
static void ls_start(void)   /* alle Spuren von vorn */
{
    ls_g = 0; ls_run = 1;
    for (unsigned t = 0; t < LS_TRACKS; ++t) ls_tr[t].off = 0;
}
static void ls_stop(void)
{
    if (ls_mode == LS_REC) ls_finish();
    if (ls_mode == LS_DUB) { ls_mode = LS_IDLE; ls_quantize(ls_rt, ls_tr[ls_rt].take); }
    ls_run = 0; memset(ls_rec_on, 0, sizeof ls_rec_on);
    for (unsigned t = 0; t < LS_TRACKS; ++t) ls_silence(t);
}
static void lp_run(uint32_t now, unsigned bpm)
{
    uint32_t dt = now - ls_ms; ls_ms = now;
    if (dt > 200U) dt = 200U;                       /* nach einer Pause nicht nachholen */
    if (!ls_run && ls_mode != LS_ARMED) return;
    float a = ls_g, d = (float)dt * (float)(bpm ? bpm : 120U) * ((float)LP_TPB / 60000.0f), b = a + d;
    ls_g = b;
    if (ls_mode == LS_ARMED && !ls_base) { if (ls_g >= 64.0f * LP_TPB) ls_g -= 64.0f * LP_TPB; return; }
    if (ls_mode == LS_REC && b - (float)ls_cs >= 960.0f * LP_TPB) ls_finish();   /* höchstens 960 Schläge */
    for (unsigned t = 0; t < LS_TRACKS; ++t) {
        if (!ls_tr[t].used || !ls_audible(t)) continue;
        float pa = ls_tpos(t, a), len = (float)ls_tr[t].len, pb = pa + d;
        if (pb >= len) { ls_span(t, pa, len); ls_span(t, -1.0f, pb - len); }
        else ls_span(t, pa, pb);
    }
}
/* Optisches Metronom beim Aufnehmen und Overdub: Schlag im 4er-Takt, Blitz im ersten Viertel */
static int lp_metro(unsigned *beat, unsigned *flash)
{
    float p;
    if (ls_mode == LS_ARMED) p = ls_g;
    else if (ls_mode == LS_REC) p = ls_g - (float)ls_cs;
    else if (ls_mode == LS_DUB) p = ls_tpos(ls_rt, ls_g);
    else return 0;
    if (p < 0) p += 4.0f * LP_TPB;
    unsigned b = (unsigned)(p / LP_TPB);
    *beat = b & 3U; *flash = p - (float)b * LP_TPB < LP_TPB / 4;
    return 1;
}
/* Tasten, Arpeggiator und MIDI spielen die gewählte Spur; Routing nur, wenn mehr als Spur 1 im Spiel ist */
static void ls_route(void)
{
    unsigned on = ls_sel != 0;
    for (unsigned t = 1; t < LS_TRACKS; ++t) on |= ls_tr[t].used;
    static unsigned was;
    kaskade_route(on, ls_sel);
    if (on) k_target = (int)ls_sel; else if (was) k_target = -1;
    was = on;
}
/* REC getippt */
static const char *ls_rec_tap(void)
{
    struct ls_track *tr = &ls_tr[ls_sel];
    if (ls_mode == LS_ARMED) { ls_mode = LS_IDLE; ls_g = 0; return "REC CANCELLED"; }
    if (ls_mode == LS_REC) { ls_finish(); return ls_tr[ls_rt].used ? "LOOP - REC: OVERDUB  HOLD REC: CLEAR" : "NOTHING RECORDED"; }
    if (ls_mode == LS_DUB) { ls_mode = LS_IDLE; memset(ls_rec_on, 0, sizeof ls_rec_on); ls_quantize(ls_rt, ls_tr[ls_rt].take); return "OVERDUB OFF - QUANTIZED"; }
    ls_rt = ls_sel; memset(ls_rec_on, 0, sizeof ls_rec_on);
    if (!ls_base) { ls_mode = LS_ARMED; ls_g = 0; ls_count = 0; memset(ls_tr, 0, sizeof ls_tr); ls_tr[ls_sel].take = 1; return "REC READY - FIRST NOTE STARTS"; }
    if (!ls_run) ls_start();
    if (!tr->used) {
        /* neue Spur: Zeit 0 auf der nächstgelegenen Grenze der Grundlänge */
        ls_cs = (int32_t)((ls_g + (float)ls_base / 2) / (float)ls_base) * (int32_t)ls_base;
        tr->take = 1; tr->len = 0; ls_mode = LS_REC;
        return "REC - TAP REC AT THE END";
    }
    if (tr->take >= 250) return "TOO MANY TAKES - UNDO FIRST";
    ++tr->take; ls_mode = LS_DUB;
    return "OVERDUB - PLAY ALONG";
}
static const char *ls_clear(unsigned t)
{
    if (ls_mode != LS_IDLE && ls_rt == t) { ls_mode = LS_IDLE; memset(ls_rec_on, 0, sizeof ls_rec_on); }
    ls_silence(t); ls_drop(t, -1); memset(&ls_tr[t], 0, sizeof ls_tr[t]); ls_empty_check();
    return "TRACK CLEARED";
}
static const char *ls_undo(unsigned t)
{
    struct ls_track *tr = &ls_tr[t];
    if (!tr->used || !tr->take) return "NOTHING TO UNDO";
    if (ls_mode == LS_DUB && ls_rt == t) { ls_mode = LS_IDLE; memset(ls_rec_on, 0, sizeof ls_rec_on); }
    if (ls_mode == LS_REC && ls_rt == t) return "FINISH REC FIRST";
    ls_silence(t); ls_drop(t, tr->take);
    if (--tr->take == 0) { memset(tr, 0, sizeof *tr); ls_empty_check(); return "TRACK EMPTY"; }
    unsigned have = 0;
    for (unsigned i = 0; i < ls_count; ++i) have |= ls_ev[i].trk == t;
    if (!have) { memset(tr, 0, sizeof *tr); ls_empty_check(); return "TRACK EMPTY"; }
    return "LAST TAKE UNDONE";
}
/* Speichern im Projektplatz: 2 Sektoren je Platz unterhalb der Werk-Preset-Kopien */
#define LS_MAGIC 0x3153454cU   /* "LES1" */
struct ls_head { uint32_t magic, crc, count, base; struct ls_track tr[LS_TRACKS]; };
_Static_assert(sizeof(struct ls_head) + sizeof ls_ev <= 2U * FM1_FLASH_SECTOR_BYTES, "loop record");
static uint32_t ls_crc(const struct ls_head *h)
{
    uint32_t c = groove_crc32(~0U, &h->count, sizeof *h - 8U);
    return ~groove_crc32(c, ls_ev, h->count * sizeof ls_ev[0]);
}
int loopstation_store(unsigned slot)
{
    if (slot >= GROOVE_PROJECT_SLOTS) return -1;
    if (ls_mode == LS_REC) ls_finish();
    uint32_t addr = GROOVE_LOOP_OFFSET + slot * 2U * FM1_FLASH_SECTOR_BYTES;
    struct ls_head h; memset(&h, 0, sizeof h);
    h.magic = LS_MAGIC; h.count = ls_count; h.base = ls_base; memcpy(h.tr, ls_tr, sizeof h.tr);
    h.crc = ls_crc(&h);
    int r = fm1_flash_erase(addr);
    if (!r) r = fm1_flash_erase(addr + FM1_FLASH_SECTOR_BYTES);
    if (!r) r = fm1_flash_write(addr, &h, sizeof h);
    if (!r && ls_count) r = fm1_flash_write(addr + sizeof h, ls_ev, ls_count * sizeof ls_ev[0]);
    return r;
}
int loopstation_load(unsigned slot)
{
    if (slot >= GROOVE_PROJECT_SLOTS) return -1;
    for (unsigned t = 0; t < LS_TRACKS; ++t) ls_silence(t);
    ls_mode = LS_IDLE; ls_run = 0; ls_g = 0;
    uint32_t addr = GROOVE_LOOP_OFFSET + slot * 2U * FM1_FLASH_SECTOR_BYTES;
    struct ls_head h;
    int r = fm1_flash_read(addr, &h, sizeof h);
    if (!r && (h.magic != LS_MAGIC || h.count > LS_EVENTS)) r = -1;
    if (!r && h.count) r = fm1_flash_read(addr + sizeof h, ls_ev, h.count * sizeof ls_ev[0]);
    if (!r && h.crc != ls_crc(&h)) r = -1;
    if (r) { ls_count = 0; ls_base = 0; memset(ls_tr, 0, sizeof ls_tr); }
    else { ls_count = h.count; ls_base = h.base; memcpy(ls_tr, h.tr, sizeof ls_tr); }
    ls_full = 0; ls_sel = 0;
    for (unsigned t = 0; t < LS_TRACKS; ++t) ls_tr[t].off = 0;
    return r;
}
static unsigned k_find(const char *title)
{
    for (unsigned i = 0; i < K_PAGES; ++i) if (!strcmp(KPG(i).title, title)) return i;
    if (k_is_drum() && strcmp(title, "PROGRAM")) for (unsigned i = 0; i < K_PAGES; ++i) if (!strcmp(KPG(i).title, "DRUM KIT")) return i;
    return 0;
}
static void k_jump3(const char *a, const char *b, const char *c)
{
    unsigned pa = k_find(a), pb = b ? k_find(b) : pa, pc = c ? k_find(c) : pa;
    k_page = page == KASKADE && k_page == pa ? pb : page == KASKADE && k_page == pb && c ? pc : pa;
    page = KASKADE;
    if (!k_page) k_sync_browser();
}
static void k_jump(const char *a, const char *b) { k_jump3(a, b, 0); }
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
    /* Loop-Anzeige der gewählten Spur: Zustand, Schläge, Laufbalken */
    const struct ls_track *st = &ls_tr[ls_sel];
    unsigned recsel = ls_mode != LS_IDLE && ls_rt == ls_sel;
    unsigned lstate = recsel ? (ls_mode == LS_ARMED ? 1U : ls_mode == LS_REC ? 2U : 4U)
                    : st->used ? (!ls_run ? 5U : ls_audible(ls_sel) ? 3U : 6U) : ls_base ? 7U : 0U;
    float rp = ls_mode == LS_REC && recsel ? ls_g - (float)ls_cs : 0;
    unsigned lpb = st->used && st->len ? (unsigned)(ls_tpos(ls_sel, ls_g) * 40.0f / (float)st->len) : 0;
    unsigned lbeats = lstate == 2 ? (rp < 0 ? 0U : (unsigned)rp / LP_TPB) + 1U : st->len / LP_TPB;
    uint32_t sig = v->tempo | ((uint32_t)v->playing << 10) | (arp << 11) | (dirty << 12) |
                   ((uint32_t)(octave + 2) << 13) | ((uint32_t)v->clock_mode << 16) |
                   ((uint32_t)lstate << 17) | ((uint32_t)lpb << 20) | ((uint32_t)(lbeats & 255U) << 26) | (ls_full << 25);
    sig ^= (ls_sel + 1U) * 0x45d9f3bU;
    unsigned mb = 0, mf = 0, metro = lp_metro(&mb, &mf);
    sig ^= metro ? (((mb << 1) | mf) + 1U) << 28 : 0;
    sig ^= lstate == 1 ? ((frame_time / 250U) & 1U) << 31 : 0;
    int bars = synth_battery_bars();
    sig ^= (uint32_t)dc_on() * 0x2545f491U;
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
    if (lstate) {
        static const char *const names[] = {"", "REC?", "REC", "PLAY", "DUB", "STOP", "MUTE", "EMPTY"};
        static const uint16_t cols[] = {0, 0xf862, 0xf862, 0xf79a, 0xfd20, 0x9490, 0x9490, 0x9490};
        int on = lstate != 1 || !((frame_time / 250U) & 1U);
        char tn[3] = {'T', (char)('1' + ls_sel), 0};
        text(118, 4, tn, 1, K_CREAM, BACK);
        text(134, 4, names[lstate], 1, on ? cols[lstate] : PANEL, BACK);
        if (lstate != 1 && lstate != 7) {
            char b[8]; decimal(b, (int)lbeats, 1);
            text(160, 4, b, 1, K_LINE, BACK);
        }
        if (st->used && st->len) {
            paint_fill(118, 14, 50, 3, PANEL);
            paint_fill(118, 14, lpb * 50U / 40U + 1U, 3, lstate == 5 || lstate == 6 ? K_LINE : cols[lstate]);
        }
        if (ls_full) text(118, 20, "FULL", 1, AMBER, BACK);
        else if (dirty) text(118, 20, "SAVE?", 1, AMBER, BACK);
    } else if (dirty) text(134, 12, "SAVE?", 1, AMBER, BACK);
    if (arp) text(174, 12, "ARP", 1, K_LED, BACK);
    if (dc_on()) text(176, 22, "2C", 1, K_LINE, BACK);   /* zweiter Kern rechnet mit */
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
/* Vier Werte groß in den Spalten der Regler K1–K4: Name oben, Wert darunter */
static void synth_cols(const char *const lab[4], const char *const val[4], unsigned y)
{
    for (unsigned i = 0; i < 4; ++i) {
        int cx = 36 + 56 * (int)i;
        if (!lab[i][0]) continue;
        k_ctext(cx, (int)y, lab[i], K_CREAM);
        unsigned len = (unsigned)strlen(val[i]), sc = len <= 2 ? 3 : len <= 4 ? 2 : 1;
        text((unsigned)(cx - 3 * (int)sc * (int)len), y + (sc == 3 ? 13 : sc == 2 ? 17 : 20), val[i], sc, K_LED, BACK);
    }
}
static void synth_rhythm_draw(void)
{
    const struct kaskade_patch *p = kaskade_patch_get();
    unsigned pos = kaskade_arp_position(), run = groove_arp_enabled(track) != 0;
    for (unsigned i = 0; i < 8; ++i) {
        unsigned x = 13 + i * 27, in = i < p->arp_len, on = in && ((p->arp_steps >> i) & 1U);
        paint_fill(x, 82, 24, 50, BACK);
        if (in) frame(x, 82, 24, 50, i == ar_cursor ? K_CREAM : K_LINE);
        else frame(x, 82, 24, 50, PANEL);
        if (on) paint_fill(x + 3, 85, 18, 44, run && i == pos ? K_CREAM : K_LED);
        else if (in && run && i == pos) paint_fill(x + 8, 102, 8, 8, K_LINE);
        char n[2] = {(char)('1' + i), 0};
        text(x + 6, 138, n, 2, in ? (i == ar_cursor ? K_CREAM : K_LINE) : PANEL, BACK);
    }
    paint_fill(13 + ar_cursor * 27, 156, 24, 3, K_CREAM);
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
    /* Kopf wie auf den Klangseiten: Titel groß, darunter Seite und Zustand */
    static const char *const ttl[3] = {"ARP NOTES", "ARP SWING", "ARP RHYTHM"};
    text(10, 38, ttl[arp_page % 3], 2, K_CREAM, BACK);
    paint_fill(9, 59, 222, 1, K_LINE);
    text(10, 64, "PAGE", 1, K_LINE, BACK);
    number(36, 64, (int)arp_page + 1, 1, 1, K_CREAM, BACK); text(42, 64, "/3", 1, K_LINE, BACK);
    unsigned on = groove_arp_enabled(track) != 0;
    text(84, 64, on ? (groove_arp_setting(track, 5) ? "ON - HOLD LATCHES" : "ON") : "OFF - TAP ARP", 1, on ? K_LED : AMBER, BACK);
    if (arp_page == 2) {
        const struct kaskade_patch *p = kaskade_patch_get();
        synth_rhythm_draw();
        char a[4], b[4];
        decimal(a, p->arp_len, 1); decimal(b, (int)ar_cursor + 1, 1);
        int k = ar_pattern_index(p);
        const char *lab[4] = {"LENGTH", "STEP", "PLAY/REST", "PATTERN"};
        const char *val[4] = {a, b, (p->arp_steps >> ar_cursor) & 1U ? "PLAY" : "REST", k < 0 ? "CUSTOM" : ar_patterns[k].name};
        synth_cols(lab, val, 176);
        if (notice) { paint_fill(8, 230, 224, 10, BACK); text(10, 231, notice, 1, AMBER, BACK); }
        return;
    }
    static const char *const rates[] = {"1/4", "1/8", "1/16", "1/32"};
    static const char *const modes[] = {"UP", "DOWN", "UP-DN", "RANDOM"};
    char a[12], b[12];
    if (!arp_page) {
        decimal(a, groove_arp_setting(track, 2) + 1, 1);
        decimal(b, (groove_arp_setting(track, 3) + 1) * 25, 1); strcat(b, "%");
        const char *lab[4] = {"RATE", "DIRECTION", "OCTAVES", "GATE"};
        const char *val[4] = {rates[groove_arp_setting(track, 0) & 3], modes[groove_arp_setting(track, 1) & 3], a, b};
        synth_cols(lab, val, 100);
    } else {
        decimal(a, groove_arp_setting(track, 4), 1); strcat(a, "%");
        const char *lab[4] = {"SWING", "HOLD", "", ""};
        const char *val[4] = {a, groove_arp_setting(track, 5) ? "ON" : "OFF", "", ""};
        synth_cols(lab, val, 100);
    }
    if (notice) text(10, 231, notice, 1, AMBER, BACK);
}
#define LOOPS MIX   /* Seite der Loopstation (MIX ist im Synth-Modus frei) */
static const char *ls_sound_name(unsigned t)
{
    const struct kaskade_patch *kp = kaskade_patch_get();
    unsigned p = kp->layer_preset[t];
    if (!kaskade_routed() && t) p = kp->layer_preset[0];
    if (p < kaskade_preset_count()) return kaskade_preset_name(p);
    static char n[13]; memcpy(n, kp->name, 12); n[12] = 0; return n;
}
static __attribute__((noinline)) void synth_loops_draw(void)
{
    if (paint_rendering && paint_top + PAINT_ROWS <= 32) return;
    if (!paint_rendering) {
        uint32_t sig = 0x1007U + ls_sel * 7U + ls_mode * 131U + ls_rt * 977U + ls_run * 3U + ls_base + ls_full * 5U + (kaskade_routed() << 9);
        for (unsigned t = 0; t < LS_TRACKS; ++t) {
            const struct ls_track *tr = &ls_tr[t];
            sig = sig * 33U + tr->len + tr->take * 17U + tr->mute * 3U + tr->solo * 5U + tr->used;
            sig = sig * 33U + (tr->used && tr->len ? (unsigned)(ls_tpos(t, ls_g) * 104.0f / (float)tr->len) : 0U);
            sig = sig * 33U + kaskade_patch_get()->layer_preset[t];
        }
        if (ls_mode == LS_ARMED || ls_mode == LS_REC) sig ^= ((frame_time / 250U) & 1U) << 30;
        if (notice) sig = signature(sig, notice, (unsigned)strlen(notice));
        if (cache->middle_cache == sig) return;
        cache->middle_cache = sig;
    }
    paint_fill(0, 30, 240, 210, BACK);
    k_cheeks(32);
    text(10, 38, "LOOPS", 2, K_CREAM, BACK);
    if (ls_base) {
        char b[20] = "LOOP "; decimal(b + 5, (int)(ls_base / LP_TPB), 1); strcat(b, " BEATS");
        text(80, 44, b, 1, K_LINE, BACK);
    } else text(80, 44, "2/4/8/12/16 BEATS", 1, K_LINE, BACK);
    for (unsigned t = 0; t < LS_TRACKS; ++t) {
        const struct ls_track *tr = &ls_tr[t];
        unsigned y = 62 + t * 33, sel = t == ls_sel, rec = ls_mode != LS_IDLE && ls_rt == t;
        char n[2] = {(char)('1' + t), 0};
        if (sel) paint_fill(10, y, 24, 30, K_CREAM); else frame(10, y, 24, 30, K_LINE);
        text(16, y + 8, n, 2, sel ? BACK : K_CREAM, sel ? K_CREAM : BACK);
        /* Zeile 1 groß: Klang; Zeile 2: Zustand, Länge, Stumm/Solo, Takes, Laufbalken */
        text(42, y + 1, ls_sound_name(t), 2, sel ? K_CREAM : tr->used ? K_LINE : PANEL, BACK);
        const char *stt; uint16_t c;
        if (rec) {
            int on = ls_mode == LS_DUB || !((frame_time / 250U) & 1U);
            stt = ls_mode == LS_ARMED ? "REC?" : ls_mode == LS_REC ? "REC" : "DUB";
            c = on ? (ls_mode == LS_DUB ? AMBER : K_LED) : BACK;
        } else if (!tr->used) { stt = "EMPTY"; c = PANEL; }
        else if (!ls_audible(t)) { stt = tr->mute ? "MUTE" : "OFF"; c = tr->mute ? K_LED : K_LINE; }
        else { stt = ls_run ? (tr->solo ? "SOLO" : "PLAY") : "STOP"; c = tr->solo ? AMBER : ls_run ? K_CREAM : K_LINE; }
        text(42, y + 20, stt, 1, c, BACK);
        if (tr->used) {
            char m[12]; decimal(m, (int)(tr->len / LP_TPB), 1); strcat(m, " BEATS");
            text(76, y + 20, m, 1, K_LINE, BACK);
        }
        if (tr->used && tr->len) {
            unsigned w = (unsigned)(ls_tpos(t, ls_g) * 97.0f / (float)tr->len);
            paint_fill(130, y + 21, 100, 6, PANEL);
            paint_fill(131, y + 22, w + 1U, 4, ls_audible(t) && ls_run ? K_LED : K_LINE);
        }
    }
    const struct ls_track *st = &ls_tr[ls_sel];
    char a[4] = {(char)('1' + ls_sel), 0}, u[8] = "-";
    if (st->used && st->take) { strcpy(u, "TAKE "); decimal(u + 5, st->take, 1); }
    knob(0, "TRACK", a, K_LED);
    knob(1, "MUTE", st->mute ? "ON" : "OFF", K_LED);
    knob(2, "SOLO", st->solo ? "ON" : "OFF", K_LED);
    knob(3, "UNDO", u, K_LED);
    if (notice) text(10, 231, notice, 1, AMBER, BACK);
}
static int synth_loops_controls(const struct fm1_controls *controls, uint32_t now)
{
    int d = controls->encoders[2] + controls->encoders[0];
    if (d) {
        unsigned s = (unsigned)clamp((int)ls_sel + d, 0, LS_TRACKS - 1);
        if (s != ls_sel) { if (!release_keys()) return 0; ls_sel = s; ls_route(); }
    }
    struct ls_track *st = &ls_tr[ls_sel];
    if (controls->encoders[3]) {
        unsigned m = controls->encoders[3] > 0;
        if (m != st->mute) { st->mute = (uint8_t)m; if (m) ls_silence(ls_sel); }
    }
    if (controls->encoders[4]) {
        unsigned m = controls->encoders[4] > 0;
        if (m != st->solo) { st->solo = (uint8_t)m; for (unsigned t = 0; t < LS_TRACKS; ++t) if (!ls_audible(t)) ls_silence(t); }
    }
    static uint32_t undo_ms;
    if (controls->encoders[5] && now - undo_ms > 400U) { undo_ms = now; notice = ls_undo(ls_sel); notice_until = now + 2000U; ls_route(); }
    /* PRESETS: Klang der gewählten Spur */
    if (controls->encoders[6]) {
        ls_route();
        const struct kaskade_patch *kp = kaskade_patch_get();
        unsigned cur = kp->layer_preset[kaskade_routed() ? ls_sel : 0], n = kaskade_preset_count();
        int i = clamp(cur < n ? (int)cur + controls->encoders[6] : 0, 0, (int)n - 1);
        kaskade_preset_load((unsigned)i, kaskade_routed() ? (int)ls_sel : -1); groove_project_touch();
    }
    return 1;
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
        | ((kp == k_find("OSCILLATORS") || kp == k_find("OSC 2 / GLIDE") || kp == k_find("OSC 3")) << EDIT)
        | ((kp == k_find("LADDER FILTER") || kp == k_find("FILTER MOD")) << SCL)
        | ((kp == k_find("USER SOUNDS")) << GLO) | ((page == LOOPS) << SEQ)
        | ((groove_arp_enabled(track) != 0 || page == ARP_EDIT) << ARP) | ((v->playing != 0) << PLAY)
        | ((groove_project_dirty() != 0) << SAVE);
    bits = (0x3fffU & ~BUTTON(REC)) & ~(blink ? active : 0U);
    /* REC: blinkt schnell beim Aufnehmen, leuchtet bei laufender Schleife, blinkt langsam beim Overdub */
    unsigned fast = (frame_time / 150U) & 1U;
    if ((ls_mode == LS_ARMED && fast) || ls_mode == LS_REC || (ls_mode == LS_DUB && blink) || (ls_mode == LS_IDLE && ls_run && ls_any()))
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
    if (visible == ARP_EDIT) synth_arp_draw(); else if (visible == LOOPS) synth_loops_draw(); else kaskade_draw();
}
#if KASKADE_SMK
static struct kaskade_smk_input smk_in;
static uint8_t smk_reset;           /* alle SMK-Noten gelten als losgelassen (nach Notaus / Neustart des Wegs) */
static uint64_t smk_blocked;        /* gehalten beim Zurücksetzen: erst nach dem Loslassen wieder spielen */
#endif
static int synth_apply(const struct fm1_controls *controls_in, uint32_t now)
{
    const struct fm1_controls *controls = controls_in;
#if KASKADE_SMK
    /* SMK-37: Tasten, Pads, Räder, Fader und K5–K8 einmal je Schritt holen. Außerhalb der Kaskade-Seiten
     * arbeiten K5–K7 wie SELECT, SEITE (ALGORITHM) und PRESETS. */
    struct fm1_controls smk_c = *controls_in;
    kaskade_smk_input(&smk_in);
    if (page != KASKADE) {
        smk_c.encoders[0] = (int16_t)(smk_c.encoders[0] + smk_in.next[0]);
        smk_c.encoders[1] = (int16_t)(smk_c.encoders[1] + smk_in.next[1]);
        smk_c.encoders[6] = (int16_t)(smk_c.encoders[6] + smk_in.next[2]);
        smk_in.next[0] = smk_in.next[1] = smk_in.next[2] = smk_in.next[3] = 0;
    }
    controls = &smk_c;
#endif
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
#if KASKADE_SMK
        smk_reset = 1;
#endif
    }
    synth_battery_read(controls->battery);
    if (kaskade_track() < GROOVE_TRACKS) track = kaskade_track();
    if (page != KASKADE && page != ARP_EDIT && page != LOOPS) page = KASKADE;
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
            notice = ls_clear(ls_sel); notice_until = now + 2000U;
            if (!ls_any()) (void)post(0xfc, 0, 0, 1);   /* Takt mit anhalten */
        }
        if (!(controls->buttons & BUTTON(REC))) {
            if (rec_st == 1 && !synth_dark) {
                if (!release_keys()) return 0;
                unsigned was = ls_run;
                notice = ls_rec_tap(); notice_until = now + 2500U;
                ls_route();
                struct groove_view tv = {0}; groove_get_view(track, 0, &tv);
                (void)was;
                if (ls_run && !tv.playing) (void)post(0xfa, 0, 0, 1);   /* Takt läuft mit den Loops */
            }
            rec_st = 0;
        }
    }
    /* OCT - und OCT + zusammen 2 s halten: zweiter Prozessorkern an/aus.
     * Abgeschaltet: unter FM1 Open fror das Gerät ein bzw. meldete sofort Überlast (Test 16.12.2026).
     * Mit -DKASKADE_DUALCORE=1 wieder einbauen. */
#ifndef KASKADE_DUALCORE
#define KASKADE_DUALCORE 0
#endif
    if (KASKADE_DUALCORE) {
        static uint32_t c2_ms; static unsigned c2_done;
        const uint32_t both = BUTTON(OCT_DOWN) | BUTTON(OCT_UP);
        if ((controls->buttons & both) == both) {
            if (!c2_ms) c2_ms = now | 1U;
            else if (!c2_done && now - c2_ms >= 2000U) {
                c2_done = 1; notice_until = now + 3000U;
                if (dc_on()) { dc_stop(); notice = "2 CORES OFF"; }
                else {
                    int r = dc_start();
                    /* Diagnose mit Steuerregister von Kern 2 (vor dem Start), für die Fehlersuche */
                    static char m[32];
                    const char *t = r == -2 ? "CORE 2 IN USE " : r ? "CORE 2 FAILED " : "2 CORES ON ";
                    unsigned v = dc_c1con(), n = 0;
                    while (t[n]) { m[n] = t[n]; ++n; }
                    for (int sh = 28; sh >= 0; sh -= 4) { unsigned d = (v >> sh) & 15U; m[n++] = (char)(d < 10 ? '0' + d : 'A' + d - 10); }
                    m[n] = 0; notice = m; notice_until = now + 8000U;
                }
            }
        } else { c2_ms = 0; c2_done = 0; }
        static unsigned c2_seen;
        if (dc_failed() == 1 && !c2_seen && !dc_on()) { c2_seen = 1; notice = "CORE 2 STOPPED - 1 CORE"; notice_until = now + 3000U; }
    }
    if (synth_dark) goto play;   /* im Dunkeln: nur spielen */
    /* Notaus wie überall: HOME + PLAY */
    if ((controls->buttons & (BUTTON(HOME) | BUTTON(PLAY))) == (BUTTON(HOME) | BUTTON(PLAY)) &&
        (pressed & (BUTTON(HOME) | BUTTON(PLAY)))) {
        blocked_keys |= controls->keys;
        if (!post(0xff, 0, 0, 1)) return 0;
        memset(key_note, 0xff, sizeof key_note); project_keys = 0;
#if KASKADE_SMK
        smk_reset = 1;
#endif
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
    if (pressed & BUTTON(EDIT)) k_jump3("OSCILLATORS", "OSC 2 / GLIDE", "OSC 3");
    if (pressed & BUTTON(SCL)) k_jump("LADDER FILTER", "FILTER MOD");
    if (pressed & BUTTON(ENV)) k_jump("FILTER ENV", "AMP ENV");
    if (pressed & BUTTON(LFO)) k_jump("LFO", "POLY MOD");
#if KASKADE_VOICES_N > 6
    if (pressed & BUTTON(FX)) k_jump3("MOD FX", "DELAY", "REVERB");
#else
    if (pressed & BUTTON(FX)) k_jump("MOD FX", "DELAY");
#endif
    if (pressed & BUTTON(GLO)) k_jump("USER SOUNDS", 0);
    /* SEQ: Loopstation öffnen; dort tippt SEQ das Tempo */
    if (pressed & BUTTON(SEQ)) { if (page == LOOPS) groove_screen_tap(now); else page = LOOPS; }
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
    } else if (page == LOOPS) { if (!synth_loops_controls(controls, now)) return 0; }
    else if (kaskade_routed()) {
        /* Loopstation aktiv: SELECT wählt die Spur statt der Multi-Stimme */
        struct fm1_controls c2 = *controls;
        if (c2.encoders[0]) {
            unsigned s = (unsigned)clamp((int)ls_sel + c2.encoders[0], 0, LS_TRACKS - 1);
            if (s != ls_sel) { if (!release_keys()) return 0; ls_sel = s; ls_route(); }
            c2.encoders[0] = 0;
        }
        kaskade_controls(&c2, now);
    } else kaskade_controls(controls, now);
#if KASKADE_SMK
    if (smk_in.help & 1U) { notice = "K5 SEITE K6 PRESET K7 STIMME K8 VOL"; notice_until = now + 2500U; }
    if (smk_in.help & 2U) {
        notice = k_is_drum() ? (smk_in.fader_bank ? "FADER B: TUNE DECAY VELO FINE" : "FADER A: TONE SNAP DRIVE LEVEL")
                             : smk_in.fader_bank ? "FADER B: ATTACK DECAY SUSTAIN REL" : "FADER A: CUTOFF RESO F-ENV LEVEL";
        notice_until = now + 2500U;
    }
    if (smk_in.pick) kaskade_smk_pick(smk_in.pick, now);
    if (page == KASKADE) kaskade_smk_next(&smk_in, now);
    kaskade_smk_faders(&smk_in, now);
#endif
    if (pressed & BUTTON(PLAY)) {
        struct groove_view view = {0};
        groove_get_view(track, 0, &view);
        unsigned want = !view.playing;
        if (ls_any()) {   /* mit Loops: PLAY hält alle an bzw. startet alle von vorn */
            if (ls_run) { ls_stop(); notice = "LOOPS STOPPED - PLAY RESTARTS"; }
            else { ls_start(); notice = "LOOPS"; }
            want = ls_run; notice_until = now + 2000U;
        }
        if (want != !!view.playing && !post(want ? 0xfa : 0xfc, 0, 0, 1)) return 0;
    }
    /* Tasten spielen Kaskade */
play:;
    {
        struct groove_view tv = {0};
        groove_get_view(track, 0, &tv);
        lp_run(now, tv.tempo);
        /* Aufnahme: mit Arpeggiator das, was er spielt; sonst Tasten und MIDI */
        unsigned arp_on = groove_arp_enabled(track) != 0, an, av;
        while (kaskade_arp_take(&an, &av)) if (arp_on) lp_note(an, av, now);
        while (lp_midi_r != lp_midi_w) {
            uint32_t e = lp_midi_q[lp_midi_r & 15U]; lp_midi_r = lp_midi_r + 1U;
            if (!arp_on) lp_note(e & 127U, (e >> 8) & 127U, now);
        }
        ls_route();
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
            if (!groove_arp_enabled(track)) lp_note(key_note[key], 0, now);
            key_note[key] = 0xff;
        }
        if (note < 128 && (keys & (1U << key)) && key_note[key] == 0xff) {
            if (!post((uint8_t)(0x90 + groove_midi_input_channel(track)), (uint8_t)note, 100, 3)) return 0;
            if (!groove_arp_enabled(track)) lp_note(note, 100, now);
            key_note[key] = (uint8_t)note;
            key_track[key] = (uint8_t)track;
        }
    }
#if KASKADE_SMK
    /* SMK-37: 37 Tasten (C bis C, Taste 5 = F3 wie beim FM-1) und 16 Pads (chromatisch ab C4) mit Anschlag,
     * Pitch- und Mod-Rad, Haltepedal. OCT verschiebt beides. */
    {
        static uint8_t sn[KSMK_NOTES], strk[KSMK_NOTES], sinit, last_mod, last_sus;
        static int16_t last_bend;
        if (!sinit || smk_reset) {
            memset(sn, 0xff, sizeof sn);
            if (sinit) smk_blocked = smk_in.down;
            sinit = 1; smk_reset = 0;
        }
        smk_blocked &= smk_in.down;
        unsigned ch = groove_midi_input_channel(track), held = 0;
        uint64_t down = smk_in.down & ~smk_blocked;
        for (unsigned i = 0; i < KSMK_NOTES; ++i) held |= sn[i] != 0xff;
        for (unsigned key = 0; key < 27; ++key) held |= key_note[key] != 0xff;
        if (!held && down) kaskade_arp_restart();
        for (unsigned i = 0; i < KSMK_NOTES; ++i) {
            int n = (i < KSMK_KEYS ? 48 + (int)i : 60 + (int)(i - KSMK_KEYS)) + octave * 12;
            unsigned note = (unsigned)(n < 0 ? 0 : n > 127 ? 127 : n), on = (unsigned)(down >> i & 1U);
            if (sn[i] != 0xff && (!on || sn[i] != note || strk[i] != track)) {
                if (!post((uint8_t)(0x80 + groove_midi_input_channel(strk[i])), sn[i], 0, 3)) return 0;
                if (!groove_arp_enabled(track)) lp_note(sn[i], 0, now);
                sn[i] = 0xff;
            }
            if (on && sn[i] == 0xff) {
                unsigned v = smk_in.vel[i] ? smk_in.vel[i] : 100U;
                if (!post((uint8_t)(0x90 + ch), (uint8_t)note, (uint8_t)v, 3)) return 0;
                if (!groove_arp_enabled(track)) lp_note(note, v, now);
                sn[i] = (uint8_t)note; strk[i] = (uint8_t)track;
            }
        }
        if (smk_in.bend != last_bend) {
            unsigned b = (unsigned)(smk_in.bend + 8192);
            if (!post((uint8_t)(0xe0 + ch), (uint8_t)(b & 127U), (uint8_t)(b >> 7), 3)) return 0;
            last_bend = smk_in.bend;
        }
        if (smk_in.mod != last_mod) { if (!post((uint8_t)(0xb0 + ch), 1, smk_in.mod, 3)) return 0; last_mod = smk_in.mod; }
        if (smk_in.sustain != last_sus) { if (!post((uint8_t)(0xb0 + ch), 64, smk_in.sustain ? 127 : 0, 3)) return 0; last_sus = smk_in.sustain; }
        kaskade_smk_pads(&smk_in);
    }
#endif
    return 1;
}
#endif

/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "audio_output.h"
#include "fm1_engine_control.h"
#include "fm1_audio_io.h"
#include "kaskade.h"
#include "kaskade_config.h"

static unsigned output_gain;
static uint32_t gain_prev;   /* MASTER des letzten Blocks (Q16): innerhalb des Blocks gleitend, ohne Knacken */
static int32_t usb_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
static int16_t bluetooth_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
#if defined(KASKADE_VOICES_N) && KASKADE_VOICES_N > 6
#define K_USB_PRE 1
/* Kaskade Raw: USB-Audio bekommt den Klang vor MASTER, MASTER regelt nur Lautsprecher/Kopfhörer (wie Resonator R2.22) */
static int32_t usb_pre[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
#else
#define K_USB_PRE 0
#endif

void fm1_output_reset(void) { output_gain = 0; gain_prev = 0; }
static inline __attribute__((always_inline)) int32_t limit(int64_t value)
{
    /* Bias signed 24-bit PCM into [0, 2^24). Unsigned arithmetic also
     * defines the check at the int64 limits, without two wide compares. */
    if (((uint64_t)value + 8388608U) >> 24)
        return value < 0 ? -8388608 : 8388607;
    return (int32_t)value;
}
FM1_AUDIO_CODE void fm1_output_mix(int32_t *output)
{
    if (!output) return;
    kaskade_render_add(output); /* Kaskade-Spur vor Master-Pegel und USB/Bluetooth */
#if K_USB_PRE
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) usb_pre[i] = limit(output[i]);
#endif
    unsigned target = fm1_engine_output_level();
    if (target > 127U) target = 127U;
    int delta = (int)target - (int)output_gain;
    output_gain = (unsigned)((int)output_gain + (delta > 8 ? 8 : delta < -8 ? -8 : delta));
#if KASKADE_SYNTH
    /* MASTER mit Lautstärke-Kurve (quadratisch: Mitte -12 dB) statt linear.
     * Q16 statt Q7: auch leise Stellungen bleiben hörbar statt auf 0 zu runden. */
    uint32_t gain = (output_gain * output_gain * 1040U) >> 8;   /* = g²/127² in Q16 */
#else
    uint32_t gain = output_gain << 9;
#endif

    uint16_t usb_gain[2] = {0, 0};
    int usb_frames = fm1_usb_audio_read(usb_pcm, FM1_BLOCK_FRAMES, usb_gain);
    unsigned left = (unsigned)(((uint64_t)usb_gain[0] * gain) >> 16);
    unsigned right = (unsigned)(((uint64_t)usb_gain[1] * gain) >> 16);
    /* Accumulate USB before clipping, then add Bluetooth.
     * Discard the block if the USB stream resets. */
    /* Rampe über den Block, in 1/256 Q16 (vorher sprang der Pegel blockweise und knackte) */
    int32_t g8 = (int32_t)gain_prev << 8, step = (((int32_t)gain - (int32_t)gain_prev) << 8) / (int32_t)FM1_BLOCK_FRAMES;
    gain_prev = gain;
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
        if (!(i & 1U)) g8 += step;
        int64_t value = ((int64_t)output[i] * (g8 >> 8)) >> 16;
        if (usb_frames == FM1_BLOCK_FRAMES)
            value += ((int64_t)usb_pcm[i] * ((i & 1U) ? right : left)) >> 7;
        output[i] = usb_frames == -2 ? 0 : limit(value);
    }
    if (fm1_bluetooth_audio_read(bluetooth_pcm, FM1_BLOCK_FRAMES) == FM1_BLOCK_FRAMES) {
        /* output is already clipped to 24 bits. Adding signed 16-bit PCM
         * times at most 254 fits in 25 bits, so this stage needs no int64. */
        for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
            int32_t value = output[i] + (int32_t)(((int64_t)bluetooth_pcm[i] * gain) >> 8);
            output[i] = value > 8388607 ? 8388607 : value < -8388608 ? -8388608 : value;
        }
    }
#if K_USB_PRE
    (void)fm1_usb_audio_write(usb_pre, FM1_BLOCK_FRAMES);
#else
    (void)fm1_usb_audio_write(output, FM1_BLOCK_FRAMES);
#endif
}

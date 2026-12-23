/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test: Kaskade auf dem SMK-37. Jedes Objekt des Speicherplans von fm1/app (instrument.h) liegt nach
 * smk_vmap in einem freigegebenen Fenster und nie in einem geschützten Bereich (Kopf, BTIF/USRTRIM-Kalibrierung,
 * USR, key_mac); die Abbildung ist eindeutig; die Loop-Ablage ist ausgelassen; die Update-Fenster (ota.c, Loader)
 * bleiben unter BTIF. Dazu: die Kennungen des SMK-Pakets. */
#define BOARD_SMK37 1
#define SMK_MODEL "SMK-37 Elite"
#include <stdio.h>
#include <string.h>
#include "smk_flash.h"
#include "../firmware/update/ota_flash.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    static uint8_t used[0x100];                       /* physische Sektoren */
    uint32_t mapped = 0, phys;
    for (uint32_t off = 0; off < GROOVE_FLASH_BYTES; off += 0x1000u) {
        int r = smk_vmap(off, &phys);
        int loop = off >= GROOVE_LOOP_OFFSET && off < GROOVE_KASKADE_FACTORY_OFFSET;
        int sample = off >= V_LOW_END && off < GROOVE_LOOP_OFFSET;
        if (loop || sample) { CHECK(r != 0, "virtuell 0x%x (Loops/Samples) darf nicht abgebildet sein", off); continue; }
        CHECK(r == 0, "virtuell 0x%x nicht abgebildet", off);
        if (r) continue;
        mapped++;
        CHECK(phys % 0x1000u == 0, "0x%x nicht sektorgenau", phys);
        CHECK(FL_GUARD(phys, 0x1000u), "0x%x -> 0x%x nicht freigegeben", off, phys);
        CHECK(!FL_PROTECTED(phys, 0x1000u), "0x%x -> 0x%x geschützt", off, phys);
        CHECK(phys != SMK_P_TAG, "0x%x landet auf der Besitzmarke", off);
        CHECK(!used[phys >> 12], "0x%x doppelt belegt", phys);
        used[phys >> 12] = 1;
        /* ganze Seiten und das letzte Byte des Sektors */
        uint32_t p2;
        CHECK(smk_vmap(off + 0xFFFu, &p2) == 0 && p2 == phys + 0xFFFu, "Sektor 0x%x nicht linear", off);
    }
    CHECK(mapped == 17u + 8u + 17u, "abgebildet %u Sektoren, erwartet 42", mapped);
    /* geschützte Bereiche: nie freigegeben, auch nicht teilweise */
    static const uint32_t prot[] = {0x0, 0x3000, 0xC0000, 0xC1000, 0xC1224, 0xF4000, 0xFD000, 0xFF000, 0xFFFFF};
    for (unsigned i = 0; i < sizeof prot / sizeof prot[0]; ++i) {
        CHECK(!FL_GUARD(prot[i] & ~0xFFFu, 0x1000u), "geschützter Sektor 0x%x freigegeben", prot[i]);
        CHECK(FL_PROTECTED(prot[i], 1u), "0x%x nicht als geschützt erkannt", prot[i]);
    }
    CHECK(!FL_GUARD(0xBF000u, 0x2000u), "über BTIF hinweg freigegeben");
    CHECK(!FL_GUARD(SMK_P_FEND - 0x1000u, 0x2000u), "über das Werkskopien-Fenster hinaus");
    CHECK(!FL_GUARD(0xFFFFF000u, 0x2000u), "Überlauf nicht abgefangen");
    CHECK(!FL_GUARD(0xBB000u, 0x1000u), "die App darf die Update-Ablage nicht beschreiben (nur ota_flash.c)");
    /* Besitzmarke und Stock-Marke */
    CHECK(FL_GUARD(SMK_P_TAG, 16u), "Besitzmarke nicht beschreibbar");
    CHECK(FL_GUARD(FL_STOCKTAG_LO, 0x1000u), "Stock-Marke nicht löschbar");
    CHECK(!FL_GUARD(FL_STOCKTAG_LO, 16u), "Stock-Marke darf nur als ganzer Sektor gelöscht werden");
    /* App-Fenster und Update-Ablage */
    CHECK(FL_APP_HI == 0x9D000u && SMK_P_LOW == FL_APP_HI, "App-Ende / Datenanfang");
    CHECK(FL_OTA_LO == 0xBB000u && FL_OTA_HI == 0xC0000u, "Update-Ablage");
    CHECK(SMK_P_END <= FL_OTA_LO, "Daten in der Update-Ablage");
    CHECK(FL_LDR_RANGE_OK(0x4000u, 0x1000u) && FL_LDR_RANGE_OK(0x9C000u, 0x1000u) && !FL_LDR_RANGE_OK(0xC0000u, 0x1000u) &&
          !FL_LDR_RANGE_OK(0x3000u, 0x1000u) && !FL_LDR_RANGE_OK(0xF4000u, 0x1000u), "Loader-Fenster");
    CHECK(FL_JEDEC_OK(0xEB6014u), "SMK-Flash 0xEB6014 nicht erkannt");
    CHECK(MC_OTA_LO == FL_OTA_LO && MC_OTA_HI == FL_OTA_HI, "ota_flash.c schreibt nicht in die SMK-Update-Ablage");
    CHECK(!FL_PROTECTED(MC_OTA_LO, MC_OTA_HI - MC_OTA_LO), "Update-Ablage geschützt");
    /* Kennungen */
    CHECK(!strcmp("ota-" SMK_MODEL "_016", "ota-SMK-37 Elite_016") && sizeof("ota-" SMK_MODEL "_016") - 1 == 20, "Update-Kennung");
    CHECK(!strcmp(SMK_MODEL "_900", "SMK-37 Elite_900"), "Paket-Kennung");
    if (!fails) printf("ok smk flash: %u Sektoren abgebildet, geschützte Bereiche gesperrt\n", mapped);
    return fails != 0;
}

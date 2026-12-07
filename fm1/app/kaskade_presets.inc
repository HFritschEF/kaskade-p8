/* Erzeugt von tools/kaskade/gen_presets.py – nicht von Hand ändern. */
enum { KP_COUNT = 1, KP_CATEGORIES = 1, KP_BYTES = 57 };
struct kp_category { const char *name; uint8_t first, size; };
_Static_assert(KG_COUNT == 11 && KL_COUNT == 39, "Preset-Tabelle passt nicht zu kaskade.h");
static const struct kp_category kp_categories[KP_CATEGORIES] = {
    {"PAD", 0, 1},
};
static const uint16_t kp_offset[KP_COUNT] = {0};
static const uint8_t kp_data[KP_BYTES] = {
    87,65,82,77,32,80,65,68,32,32,32,32,1,31,4,63,5,23,12,68,13,18,15,2,17,73,19,99,20,106,21,60,
    22,108,23,98,24,105,25,90,26,109,28,33,30,18,33,80,38,59,69,1,70,30,71,60,255,
};

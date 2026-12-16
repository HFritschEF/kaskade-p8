/* SPDX-License-Identifier: GPL-3.0-only */
/* Kaskade Raw: das bisschen libc, das fm1/app und die Instrument-Engine brauchen.
 * Speicher: einfacher First-Fit-Allokator im freien RAM zwischen Pool und Stapel. */
#include <stddef.h>
#include <stdint.h>

void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *a = d; const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
int memcmp(const void *x, const void *y, size_t n)
{ const uint8_t *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
void *memchr(const void *s, int c, size_t n)
{ const uint8_t *p = s; for (; n; n--, p++) if (*p == (uint8_t)c) return (void *)p; return 0; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (uint8_t)*a - (uint8_t)*b; }
int strncmp(const char *a, const char *b, size_t n)
{ for (; n; n--, a++, b++) { if (*a != *b) return (uint8_t)*a - (uint8_t)*b; if (!*a) return 0; } return 0; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n) { char *r = d; for (; n && *s; n--) *d++ = *s++; while (n--) *d++ = 0; return r; }
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strncat(char *d, const char *s, size_t n) { char *e = d + strlen(d); while (n-- && *s) *e++ = *s++; *e = 0; return d; }
char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }

/* ---- Speicher ---- */
extern uint8_t _heap_start[], _heap_end[];
struct blk { size_t size; struct blk *next; };      /* size inkl. Kopf; frei, wenn in der Liste */
static struct blk *free_list; static uint8_t heap_ready;
static void heap_init(void)
{
    uintptr_t a = ((uintptr_t)_heap_start + 15u) & ~(uintptr_t)15u;
    free_list = (struct blk *)a; free_list->size = (size_t)((uintptr_t)_heap_end - a); free_list->next = 0;
    heap_ready = 1;
}
void *malloc(size_t n)
{
    if (!heap_ready) heap_init();
    if (!n) n = 1;
    size_t need = (n + sizeof(struct blk) + 15u) & ~(size_t)15u;
    for (struct blk **pp = &free_list; *pp; pp = &(*pp)->next) {
        struct blk *b = *pp;
        if (b->size < need) continue;
        if (b->size - need >= 64u) { struct blk *r = (struct blk *)((uint8_t *)b + need); r->size = b->size - need; r->next = b->next; *pp = r; b->size = need; }
        else *pp = b->next;
        return b + 1;
    }
    return 0;
}
void free(void *p)
{
    if (!p) return;
    struct blk *b = (struct blk *)p - 1, **pp = &free_list;
    while (*pp && *pp < b) pp = &(*pp)->next;              /* nach Adresse sortiert: Nachbarn zusammenlegen */
    b->next = *pp; *pp = b;
    if (b->next && (uint8_t *)b + b->size == (uint8_t *)b->next) { b->size += b->next->size; b->next = b->next->next; }
    if (pp != &free_list) {
        struct blk *prev = (struct blk *)((uint8_t *)pp - offsetof(struct blk, next));
        if ((uint8_t *)prev + prev->size == (uint8_t *)b) { prev->size += b->size; prev->next = b->next; }
    }
}
void *calloc(size_t n, size_t m)
{
    if (m && n > (size_t)-1 / m) return 0;
    void *p = malloc(n * m);
    if (p) memset(p, 0, n * m);
    return p;
}
void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    struct blk *b = (struct blk *)p - 1;
    size_t have = b->size - sizeof(struct blk);
    if (n <= have) return p;
    void *q = malloc(n);
    if (q) { memcpy(q, p, have); free(p); }
    return q;
}
size_t kaskade_heap_free(void) { size_t s = 0; for (struct blk *b = free_list; b; b = b->next) s += b->size; return s; }

/* ---- Mathe (nur außerhalb der Audio-Wege benutzt; float genügt) ---- */
static float k_expf(float x)
{
    if (x < -87.0f) return 0.0f;
    if (x > 88.0f) x = 88.0f;
    float t = x * 1.44269504f; int i = (int)t; if (t < (float)i) --i;
    float f = t - (float)i, p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f))));
    union { float f; int32_t i; } u = {p}; u.i += i << 23; return u.f;
}
static float k_sinf(float x)
{
    const float pi = 3.14159265f, tp = 6.28318531f;
    x -= tp * (float)(int)(x / tp);
    if (x > pi) x -= tp; else if (x < -pi) x += tp;
    float s = x < 0 ? -1.0f : 1.0f, a = x * s;
    if (a > pi / 2) a = pi - a;
    float a2 = a * a;
    return s * a * (1.0f - a2 / 6.0f * (1.0f - a2 / 20.0f * (1.0f - a2 / 42.0f * (1.0f - a2 / 72.0f))));
}
double exp(double x) { return k_expf((float)x); }
double sin(double x) { return k_sinf((float)x); }
double cos(double x) { return k_sinf((float)x + 1.57079633f); }
double fmin(double a, double b) { return a < b ? a : b; }
float expf(float x) { return k_expf(x); }
float sinf(float x) { return k_sinf(x); }
float cosf(float x) { return k_sinf(x + 1.57079633f); }

/* Atomarer Vergleich-und-Tausch (midi_router.c): mit gesperrten Unterbrechungen; Kern 2 rührt das nicht an.
 * Unter anderem C-Namen, weil clang die __sync-Namen als eingebaut betrachtet. */
uint32_t k_cas4(volatile uint32_t *q, uint32_t expected, uint32_t desired) __asm__("__sync_val_compare_and_swap_4");
uint32_t k_cas4(volatile uint32_t *q, uint32_t expected, uint32_t desired)
{
    uint32_t f; __asm__ volatile("%0 = icfg" : "=r"(f)); __asm__ volatile("cli" ::: "memory");
    uint32_t v = *q;
    if (v == expected) *q = desired;
    __asm__ volatile("icfg = %0" ::"r"(f) : "memory");
    return v;
}
uint32_t k_tas4(volatile uint32_t *q, uint32_t v) __asm__("__sync_lock_test_and_set_4");
uint32_t k_tas4(volatile uint32_t *q, uint32_t v)
{
    uint32_t f; __asm__ volatile("%0 = icfg" : "=r"(f)); __asm__ volatile("cli" ::: "memory");
    uint32_t o = *q; *q = v;
    __asm__ volatile("icfg = %0" ::"r"(f) : "memory");
    return o;
}
uint32_t k_fadd4(volatile uint32_t *q, uint32_t v) __asm__("__sync_fetch_and_add_4");
uint32_t k_fadd4(volatile uint32_t *q, uint32_t v)
{
    uint32_t f; __asm__ volatile("%0 = icfg" : "=r"(f)); __asm__ volatile("cli" ::: "memory");
    uint32_t o = *q; *q = o + v;
    __asm__ volatile("icfg = %0" ::"r"(f) : "memory");
    return o;
}

/* 64-Bit-Division (nur Steuerung, nicht im Audio): Schieben und Abziehen */
static uint64_t k_udivmod64(uint64_t n, uint64_t d, uint64_t *rem)
{
    if (!d) { if (rem) *rem = n; return ~(uint64_t)0; }
    uint64_t q = 0, r = 0;
    for (int i = 63; i >= 0; --i) { r = r << 1 | ((n >> i) & 1u); if (r >= d) { r -= d; q |= (uint64_t)1 << i; } }
    if (rem) *rem = r;
    return q;
}
uint64_t k_udivdi3(uint64_t n, uint64_t d) __asm__("__udivdi3");
uint64_t k_udivdi3(uint64_t n, uint64_t d) { return k_udivmod64(n, d, 0); }
uint64_t k_umoddi3(uint64_t n, uint64_t d) __asm__("__umoddi3");
uint64_t k_umoddi3(uint64_t n, uint64_t d) { uint64_t r; k_udivmod64(n, d, &r); return r; }
int64_t k_divdi3(int64_t n, int64_t d) __asm__("__divdi3");
int64_t k_divdi3(int64_t n, int64_t d)
{ int neg = (n < 0) != (d < 0); uint64_t q = k_udivmod64(n < 0 ? -(uint64_t)n : (uint64_t)n, d < 0 ? -(uint64_t)d : (uint64_t)d, 0); return neg ? -(int64_t)q : (int64_t)q; }
int64_t k_moddi3(int64_t n, int64_t d) __asm__("__moddi3");
int64_t k_moddi3(int64_t n, int64_t d)
{ uint64_t r; k_udivmod64(n < 0 ? -(uint64_t)n : (uint64_t)n, d < 0 ? -(uint64_t)d : (uint64_t)d, &r); return n < 0 ? -(int64_t)r : (int64_t)r; }

int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }
/* weitere Laufzeit-Hilfen, die clang für pi32v2 aufrufen kann (keine compiler-rt dabei) */
uint64_t k_ashldi3(uint64_t a, int b) __asm__("__ashldi3");
uint64_t k_ashldi3(uint64_t a, int b)
{ uint32_t lo = (uint32_t)a, hi = (uint32_t)(a >> 32); if (b & 32) { hi = lo << (b & 31); lo = 0; } else if (b) { hi = hi << b | lo >> (32 - b); lo <<= b; } return (uint64_t)hi << 32 | lo; }
uint64_t k_lshrdi3(uint64_t a, int b) __asm__("__lshrdi3");
uint64_t k_lshrdi3(uint64_t a, int b)
{ uint32_t lo = (uint32_t)a, hi = (uint32_t)(a >> 32); if (b & 32) { lo = hi >> (b & 31); hi = 0; } else if (b) { lo = lo >> b | hi << (32 - b); hi >>= b; } return (uint64_t)hi << 32 | lo; }
int64_t k_ashrdi3(int64_t a, int b) __asm__("__ashrdi3");
int64_t k_ashrdi3(int64_t a, int b)
{ uint32_t lo = (uint32_t)a; int32_t hi = (int32_t)(a >> 32); if (b & 32) { lo = (uint32_t)(hi >> (b & 31)); hi >>= 31; } else if (b) { lo = lo >> b | (uint32_t)hi << (32 - b); hi >>= b; } return (int64_t)((uint64_t)(uint32_t)hi << 32 | lo); }
int64_t k_fixsfdi(float f) __asm__("__fixsfdi");
int64_t k_fixsfdi(float f)
{
    union { float f; uint32_t u; } v = {f};
    int e = (int)((v.u >> 23) & 255u) - 127; uint32_t m = (v.u & 0x7fffffu) | 0x800000u;
    if (e < 0) return 0;
    if (e > 62) return (v.u >> 31) ? (int64_t)((uint64_t)1 << 63) : (int64_t)(((uint64_t)1 << 63) - 1);
    uint64_t r = e >= 23 ? (uint64_t)m << (e - 23) : (uint64_t)(m >> (23 - e));
    return (v.u >> 31) ? -(int64_t)r : (int64_t)r;
}
uint64_t k_fixunssfdi(float f) __asm__("__fixunssfdi");
uint64_t k_fixunssfdi(float f) { return f <= 0.0f ? 0 : f >= 18446744073709551616.0f ? ~(uint64_t)0 : f >= 9223372036854775808.0f ? (uint64_t)k_fixsfdi(f * 0.5f) << 1 : (uint64_t)k_fixsfdi(f); }
float k_floatundisf(uint64_t a) __asm__("__floatundisf");
float k_floatundisf(uint64_t a) { return (float)(uint32_t)(a >> 32) * 4294967296.0f + (float)(uint32_t)a; }
float k_floatdisf(int64_t a) __asm__("__floatdisf");
float k_floatdisf(int64_t a) { return a < 0 ? -k_floatundisf(-(uint64_t)a) : k_floatundisf((uint64_t)a); }
int k_clzsi2(uint32_t a) __asm__("__clzsi2");
int k_clzsi2(uint32_t a) { int n = 0; if (!a) return 32; while (!(a & 0x80000000u)) { a <<= 1; n++; } return n; }
int k_ctzsi2(uint32_t a) __asm__("__ctzsi2");
int k_ctzsi2(uint32_t a) { int n = 0; if (!a) return 32; while (!(a & 1u)) { a >>= 1; n++; } return n; }
int k_popcountsi2(uint32_t a) __asm__("__popcountsi2");
int k_popcountsi2(uint32_t a) { int n = 0; while (a) { a &= a - 1u; n++; } return n; }

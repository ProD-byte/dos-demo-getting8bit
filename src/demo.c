/* Getting 8 Bit – Effekte und Szenen.
   Alles ist eine reine Funktion der Zeit t: so kann die Demo ueberall einsteigen
   und bleibt mit der Musik synchron. Palette (Indizes):
     0       schwarz
     1..47   Himmel-Verlauf (Plasma im Herz-Teil)
     48..55  Sterne (Helligkeitsstufen)       56..63 Pixelstaub (8 Farben)
     64..71  Mond-Hof                         72..95 Mondoberflaeche / Tunnel / Copper
     96..111 Roboter                          112..119 Ufer, Gras, Baeume
     120..127 Schrift
     128..255 dunkle, blaeuliche Kopie von 0..127 (Spiegelung im See, Scanlines) */
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "demo.h"
#include "gen_font.h"
#include "gen_env.h"
#include "gen_robot.h"
#include "gen_lyrics.h"

unsigned char fb[W * H];
unsigned char pal[768];
static float fp[128][3];            /* Arbeitspalette 0..1 */

#undef PI
#define PI 3.14159265f
#define HZ 122                      /* Horizont / Seeufer */
#define ROBX 236
#define ROBY 110

static const unsigned char bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static unsigned char moontex[64 * 64];
static unsigned char tun_ang[W * H], tun_dist[W * H], tun_sh[W * H];
static unsigned char tuntex[256 * 256];
static unsigned char sin8[256];
static unsigned char heartmask[128 * 128];
static short bank_y[W];
static float frame_flash, frame_fade;
int demo_ohne_text = 0, demo_statisch = 0;   /* nur fuer die Vorschau (Game-Boy-Hintergruende) */

/* ---------- kleine Helfer ---------- */
static unsigned hash(unsigned x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
static float frand(unsigned x) { return (hash(x) & 0xFFFF) / 65535.0f; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float sstep(float a, float b, float x)
{
    float k = clampf((x - a) / (b - a), 0, 1);
    return k * k * (3 - 2 * k);
}
static float lerp(float a, float b, float k) { return a + (b - a) * k; }
/* Fenster: 0 vor a, 1 zwischen a+f und b-f, 0 nach b */
static float win(float t, float a, float b, float f) { return sstep(a, a + f, t) * (1 - sstep(b - f, b, t)); }
static float env(const unsigned char *e, float t)
{
    int i = (int)(t * 50);
    if (i < 0) i = 0;
    if (i >= ENV_N) i = ENV_N - 1;
    return e[i] / 255.0f;
}
static float env_s(const unsigned char *e, float t)   /* geglaettet */
{
    return (env(e, t) * 2 + env(e, t - 0.02f) + env(e, t - 0.04f) + env(e, t - 0.06f)) / 5;
}
static void setc(int i, float r, float g, float b) { fp[i][0] = r; fp[i][1] = g; fp[i][2] = b; }
static void setcv(int i, const float *c, float k) { setc(i, c[0] * k, c[1] * k, c[2] * k); }
static void mixc(int i, const float *a, const float *b, float k)
{
    setc(i, lerp(a[0], b[0], k), lerp(a[1], b[1], k), lerp(a[2], b[2], k));
}
static void ramp(int i0, int n, const float *a, const float *b)
{
    int i;
    for (i = 0; i < n; i++) mixc(i0 + i, a, b, n > 1 ? (float)i / (n - 1) : 0);
}
static void mix3(float *o, const float *a, const float *b, float k)
{
    o[0] = lerp(a[0], b[0], k); o[1] = lerp(a[1], b[1], k); o[2] = lerp(a[2], b[2], k);
}
static void pset(int x, int y, int c)
{
    if ((unsigned)x < W && (unsigned)y < H) fb[y * W + x] = c;
}
static void line(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

/* ---------- Schrift (VGA 8x16, CP437) ---------- */
static void draw_char(int x, int y, unsigned char ch, int col, int sx, int sy, float dis, unsigned seed)
{
    int r, c, i, j;
    for (r = 0; r < 16; r++) {
        unsigned char bits = font16[ch * 16 + r];
        if (!bits) continue;
        for (c = 0; c < 8; c++)
            if (bits & (0x80 >> c))
                for (j = 0; j < sy; j++)
                    for (i = 0; i < sx; i++) {
                        int px = x + c * sx + i, py = y + r * sy + j;
                        if (dis < 1 && bayer[(py & 3) * 4 + (px & 3)] >= dis * 16) continue;
                        (void)seed;
                        pset(px, py, col);
                    }
    }
}
static void draw_text(int x, int y, const char *s, int col, int sx, int sy, float dis)
{
    for (; *s; s++, x += 8 * sx) draw_char(x, y, (unsigned char)*s, col, sx, sy, dis, 0);
}
static void draw_text_outline(int x, int y, const char *s, int col, int sx, int sy, float dis)
{
    static const int ox[8] = {-1, 0, 1, -1, 1, -1, 0, 1}, oy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    int k;
    for (k = 0; k < 8; k++) draw_text(x + ox[k], y + oy[k], s, 120, sx, sy, dis);
    draw_text(x, y, s, col, sx, sy, dis);
}

/* ---------- Initialisierung ---------- */
void demo_init(void)
{
    int x, y, i;
    /* Mond: Kugel mit Kratern */
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            float u = (x - 31.5f) / 31.5f, v = (y - 31.5f) / 31.5f, r2 = u * u + v * v, s;
            if (r2 > 1) { moontex[y * 64 + x] = 255; continue; }
            s = 0.55f + 0.45f * sqrtf(1 - r2);                       /* Randabdunklung */
            s -= 0.10f * (sinf(u * 5.1f + 1) * sinf(v * 4.3f + 2) + 0.5f * sinf(u * 11 + v * 7));
            for (i = 0; i < 14; i++) {                                 /* Krater */
                float cx = frand(i * 3 + 1) * 1.6f - 0.8f, cy = frand(i * 3 + 2) * 1.6f - 0.8f;
                float cr = 0.07f + frand(i * 3 + 3) * 0.16f, d = sqrtf((u - cx) * (u - cx) + (v - cy) * (v - cy));
                if (d < cr) s -= 0.16f * (1 - d / cr);
                else if (d < cr * 1.25f) s += 0.07f;
            }
            s += (frand(x * 64 + y + 999) - 0.5f) * 0.08f;
            moontex[y * 64 + x] = (unsigned char)clampf(s * 23.9f, 0, 23);
        }
    /* Tunnel-Tabellen */
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            float dx = x - 160.0f, dy = (y - 100.0f) * 1.2f, r = sqrtf(dx * dx + dy * dy) + 0.01f;
            int i2 = y * W + x;
            tun_ang[i2] = (unsigned char)((int)(atan2f(dy, dx) * 128 / PI) & 255);
            tun_dist[i2] = (unsigned char)((int)(4096.0f / r) & 255);
            tun_sh[i2] = (unsigned char)clampf(26 - r * 0.22f, 0, 23);
            if (r < 14) tun_sh[i2] = 200;                                  /* Licht am Ende */
        }
    for (y = 0; y < 256; y++)
        for (x = 0; x < 256; x++) {
            float a = 2 * PI * x / 256, b = 2 * PI * y / 256;
            float v = 12 + 6 * sinf(a * 8 + 2 * sinf(b * 2)) + 5 * sinf(b * 6) * cosf(a * 4);
            if (((x + 8) & 31) < 2) v = 23;                                /* helle Ringe */
            tuntex[y * 256 + x] = (unsigned char)clampf(v, 0, 23);
        }
    for (i = 0; i < 256; i++) sin8[i] = (unsigned char)(127.5f + 127.5f * sinf(2 * PI * i / 256));
    /* Herz-Maske (implizite Herzkurve) */
    for (y = 0; y < 128; y++)
        for (x = 0; x < 128; x++) {
            float u = (x - 64) / 44.0f, v = -(y - 60) / 44.0f;
            float a = u * u + v * v - 1, f = a * a * a - u * u * v * v * v;
            heartmask[y * 128 + x] = f < 0;
        }
    /* Uferboeschung rechts */
    for (x = 0; x < W; x++) {
        float d = x < 214 ? (214 - x) : 0;
        bank_y[x] = (short)(166 + d * d / 38 + 2 * sinf(x * 0.15f) + sinf(x * 0.41f));
        if (bank_y[x] > 205) bank_y[x] = 205;
    }
}

/* ---------- Palette ---------- */
static const float C_BLACK[3] = {0, 0, 0};

typedef struct {
    float top[3], bot[3];         /* Himmel oben/unten */
    float star[3];
    float moon_lo[3], moon_hi[3];
    float halo[3];
    float light;                  /* Beleuchtung des Roboters */
    float tint[3];                /* Farbstich (Morgen) */
    float eye, heart, flute, antenna;
    float heart_warm;             /* 0 = kaltes Cyan, 1 = warmes Rot */
} Look;

static void look_night(Look *l)
{
    static const Look n = {
        {0.00f, 0.01f, 0.05f}, {0.06f, 0.08f, 0.24f}, {0.85f, 0.92f, 1.0f},
        {0.22f, 0.25f, 0.36f}, {0.97f, 0.98f, 1.0f}, {0.35f, 0.45f, 0.75f},
        0.8f, {1, 1, 1}, 1, 0.6f, 0.3f, 0.5f, 0};
    *l = n;
}

static void apply_look(const Look *l, float t)
{
    int i;
    float c[3], d[3];
    static const float dust[8][3] = {{0.3f, 1, 1}, {1, 0.4f, 1}, {0.5f, 1, 0.4f}, {1, 1, 0.45f},
                                     {0.45f, 0.6f, 1}, {1, 0.55f, 0.7f}, {1, 1, 1}, {1, 0.7f, 0.3f}};
    ramp(1, 47, l->top, l->bot);
    setc(0, 0, 0, 0);
    for (i = 0; i < 8; i++) {
        mix3(c, l->bot, l->star, (i + 1) / 8.0f);
        setcv(48 + i, c, 1);
        setc(56 + i, dust[i][0], dust[i][1], dust[i][2]);
    }
    mix3(c, l->top, l->bot, 0.4f);
    for (i = 0; i < 8; i++) mixc(64 + i, c, l->halo, (i + 1) / 9.0f);
    ramp(72, 24, l->moon_lo, l->moon_hi);
    /* Roboter */
    {
        static const float base[16][3] = {
            {0.03f, 0.03f, 0.06f}, {0.20f, 0.22f, 0.30f}, {0.38f, 0.41f, 0.50f}, {0.62f, 0.68f, 0.80f},
            {0.90f, 0.93f, 1.00f}, {0.50f, 0.27f, 0.13f}, {0.33f, 0.17f, 0.10f}, {0.10f, 0.10f, 0.14f},
            {0.75f, 0.72f, 0.60f}, {0.40f, 0.37f, 0.30f}, {0.12f, 0.10f, 0.07f}, {0, 0, 0},
            {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
        for (i = 0; i < 11; i++)
            setc(96 + i, base[i][0] * l->light * l->tint[0], base[i][1] * l->light * l->tint[1], base[i][2] * l->light * l->tint[2]);
        /* Floete gluehend */
        setc(104, lerp(base[8][0], 1.0f, l->flute) * l->light, lerp(base[8][1], 0.95f, l->flute), lerp(base[8][2], 0.7f, l->flute));
        setc(100, lerp(0.9f, 1, l->flute), lerp(0.93f, 1, l->flute), 1);
        setc(108, 0.05f + 0.35f * l->eye, 0.08f + 0.92f * l->eye, 0.10f + 0.90f * l->eye);
        c[0] = 0.2f; c[1] = 0.9f; c[2] = 1.0f;          /* kaltes Herz */
        d[0] = 1.0f; d[1] = 0.25f; d[2] = 0.35f;        /* warmes Herz */
        mix3(c, c, d, l->heart_warm);
        setc(109, 0.06f + c[0] * l->heart, 0.06f + c[1] * l->heart, 0.08f + c[2] * l->heart);
        setc(110, 0.1f + 0.9f * l->antenna, 0.08f + 0.72f * l->antenna, 0.05f + 0.35f * l->antenna);
    }
    /* Ufer & Gras */
    mix3(c, l->top, l->bot, 0.5f);
    setc(112, c[0] * 0.35f + 0.01f, c[1] * 0.35f + 0.015f, c[2] * 0.35f + 0.03f);
    setc(113, 0.015f * l->tint[0], 0.04f * l->tint[1], 0.05f * l->tint[2]);
    setc(114, 0.05f * l->tint[0], 0.13f * l->tint[1], 0.14f * l->tint[2]);
    setc(115, 0.10f * l->tint[0], 0.25f * l->tint[1], 0.25f * l->tint[2]);
    setc(116, 0.25f * l->tint[0], 0.42f * l->tint[1], 0.48f * l->tint[2]);
    setc(117, 0.16f, 0.2f, 0.3f);
    setc(118, 0.0f, 0.0f, 0.0f);
    setc(119, 0.3f, 0.35f, 0.5f);
    /* Schrift */
    setc(120, 0, 0, 0);
    setc(121, 1.0f, 0.95f, 0.55f); setc(122, 1.0f, 0.7f, 0.35f);
    setc(123, 0.95f, 0.45f, 0.55f); setc(124, 0.6f, 0.35f, 0.75f);
    setc(125, 0.45f, 0.55f, 0.75f);
    setc(126, 1, 1, 1);
    setc(127, 0.55f, 1.0f, 0.95f);
    (void)t;
}

static void finish_palette(void)
{
    int i, k;
    float fade = frame_fade, fl = frame_flash;
    for (i = 0; i < 128; i++) {
        float r = fp[i][0], g = fp[i][1], b = fp[i][2];
        float rr = r * 0.42f, rg = g * 0.48f + 0.01f, rb = b * 0.58f + 0.035f;   /* Spiegelung */
        float v[6];
        if (i == 0) { rr = 0; rg = 0; rb = 0.01f; }
        v[0] = r; v[1] = g; v[2] = b; v[3] = rr; v[4] = rg; v[5] = rb;
        for (k = 0; k < 6; k++) {
            float x = v[k] * fade + fl;
            int q = (int)(clampf(x, 0, 1) * 63 + 0.5f);
            if (k < 3) pal[i * 3 + k] = q; else pal[(i + 128) * 3 + k - 3] = q;
        }
    }
}

/* ---------- Bausteine der See-Szene ---------- */
static void draw_sky(int y1)
{
    int x, y;
    for (y = 0; y < y1; y++) {
        float f = y * 46.0f / (HZ - 1);
        int b = (int)f, fr = (int)((f - b) * 16);
        unsigned char pat[4], *p = fb + y * W;
        if (b > 46) { b = 46; fr = 0; }
        for (x = 0; x < 4; x++) pat[x] = 1 + b + (b < 46 && fr > bayer[(y & 3) * 4 + x]);
        for (x = 0; x < W; x += 4) { p[x] = pat[0]; p[x + 1] = pat[1]; p[x + 2] = pat[2]; p[x + 3] = pat[3]; }
    }
}

/* Sterne; schlaf: ab dieser Zeit verloeschen sie nacheinander (Outro) */
static void draw_stars(float t, float amount, int ymax, float schlaf_ab, float schlaf_dauer)
{
    int i;
    float tw = 0.6f + 0.8f * env_s(env_hoch, t);
    if (amount <= 0) return;
    for (i = 0; i < 190; i++) {
        int x = hash(i * 3 + 7) % W, y = hash(i * 3 + 8) % ymax;
        float b = frand(i * 3 + 9), lv;
        float s = 0.78f + 0.22f * sinf(t * (1.5f + (i % 7) * 0.6f) + i) * tw;
        if (schlaf_dauer > 0) {
            float te = schlaf_ab + frand(i + 555) * schlaf_dauer;
            s *= 1 - sstep(te, te + 0.6f, t);
        }
        lv = amount * (0.25f + b * 0.75f) * s * 8;
        if (lv < 1) continue;
        if (lv > 7.99f) lv = 7.99f;
        pset(x, y, 48 + (int)lv);
        if (b > 0.94f && lv > 3) {
            int c = 48 + (int)(lv * 0.5f);
            pset(x - 1, y, c); pset(x + 1, y, c); pset(x, y - 1, c); pset(x, y + 1, c);
        }
    }
}

/* Sternbilder: Linien zwischen hellen Sternen, wachsen mit k (0..1) */
static void draw_constellations(float k)
{
    static const short pts[][2] = {
        {30, 20}, {48, 14}, {66, 22}, {80, 12}, {96, 18}, {-1, -1},
        {130, 30}, {142, 18}, {158, 26}, {150, 40}, {130, 30}, {-1, -1},
        {190, 14}, {206, 24}, {222, 16}, {240, 28}, {262, 22}, {280, 34}, {-1, -1},
        {20, 60}, {36, 52}, {50, 64}, {-1, -1}};
    int n = sizeof pts / sizeof pts[0], i, seg = 0, total = 0;
    for (i = 0; i + 1 < n; i++) if (pts[i][0] >= 0 && pts[i + 1][0] >= 0) total++;
    for (i = 0; i + 1 < n; i++) {
        if (pts[i][0] < 0 || pts[i + 1][0] < 0) continue;
        {
            float f = clampf(k * total - seg, 0, 1);
            seg++;
            if (f <= 0) continue;
            line(pts[i][0], pts[i][1], (int)lerp(pts[i][0], pts[i + 1][0], f), (int)lerp(pts[i][1], pts[i + 1][1], f), 66);
            pset(pts[i][0], pts[i][1], 55);
            if (f >= 1) pset(pts[i + 1][0], pts[i + 1][1], 55);
        }
    }
}

static void draw_moon(float cx, float cy, float R, float glow)
{
    int x, y, x0 = (int)(cx - R * 2.6f), x1 = (int)(cx + R * 2.6f), y0 = (int)(cy - R * 2.6f), y1 = (int)(cy + R * 2.6f);
    float inv = 32.0f / R;
    static unsigned char glv[4096];
    int gmax = (int)((R * 2.6f) * (R * 2.6f) * 2 / 8) + 1, k;
    if (gmax > 4096) gmax = 4096;
    for (k = 0; k < gmax; k++) {
        float d = sqrtf(k * 8.0f + 4) - R, g = d <= 0 ? 0 : glow * 9 * expf(-d / (R * 0.55f)) * clampf(1 - d / (R * 1.55f), 0, 1);
        glv[k] = (unsigned char)clampf(g * 16, 0, 255);
    }
    if (y1 > HZ) y1 = HZ;
    if (x0 < 0) x0 = 0;
    if (x1 > W - 1) x1 = W - 1;
    if (y0 < 0) y0 = 0;
    {
    int icx = (int)cx, icy = (int)cy, R2 = (int)(R * R), iinv = (int)(inv * 256);
    for (y = y0; y < y1; y++)
        for (x = x0; x <= x1; x++) {
            int dx = x - icx, dy = y - icy, d2 = dx * dx + dy * dy;
            if (d2 < R2) {
                int u = ((dx * iinv) >> 8) + 32, v = ((dy * iinv) >> 8) + 32;
                unsigned char s;
                if (u < 0) u = 0;
                if (u > 63) u = 63;
                if (v < 0) v = 0;
                if (v > 63) v = 63;
                s = moontex[v * 64 + u];
                if (s == 255) s = 0;
                fb[y * W + x] = 72 + s;
            } else if (glow > 0) {
                int gi = d2 >> 3, lv;
                if (gi >= gmax) continue;
                lv = (glv[gi] + bayer[(y & 3) * 4 + (x & 3)]) >> 4;
                if (lv > 0) fb[y * W + x] = 64 + (lv > 8 ? 7 : lv - 1);
            }
        }}
}

static void draw_hills(void)
{
    int x, y;
    for (x = 0; x < W; x++) {
        int h = (int)(4 + 3 * sinf(x * 0.021f + 1) + 2 * sinf(x * 0.067f) + sinf(x * 0.19f));
        if (x > 40 && x < 60) h += (int)(14 - fabsf(x - 50) * 1.3f) > 0 ? (int)(14 - fabsf(x - 50) * 1.3f) : 0; /* Tanne */
        if (x > 270 && x < 286) h += (int)(10 - fabsf(x - 278) * 1.2f) > 0 ? (int)(10 - fabsf(x - 278) * 1.2f) : 0;
        for (y = HZ - h; y < HZ; y++) fb[y * W + x] = 112;
    }
}

/* Spiegelung + Wellen; Glitzer des Mondes */
static void draw_lake(float t, float amp, float moonx, float glit)
{
    int x, y, k;
    for (y = HZ; y < H; y++) {
        int k2 = y - HZ;
        int src = HZ - 1 - (int)(k2 * 1.55f);
        int dx = (int)(sinf(k2 * 0.42f - t * 2.3f) * amp * (0.4f + k2 / 35.0f) + sinf(k2 * 0.11f + t * 1.1f) * amp);
        unsigned char *d = fb + y * W, *s;
        if (src < 0) src = 0;
        s = fb + src * W;
        for (x = 0; x < W; x++) {
            int sx = x + dx;
            if (sx < 0) sx = 0;
            if (sx > W - 1) sx = W - 1;
            d[x] = s[sx] | 128;
        }
    }
    /* Glitzer */
    for (k = 0; k < (int)(60 * glit); k++) {
        float ph = frand(k + 77) * 10 + t * (0.5f + frand(k + 78));
        int y2 = HZ + 2 + (int)(frand(k + 79) * (H - HZ - 4));
        int x2 = (int)(moonx + (frand(k + 80) - 0.5f) * (10 + (y2 - HZ) * 0.9f) + sinf(ph) * 3);
        if (sinf(ph * 3) > 0.3f) { pset(x2, y2, 90); pset(x2 + 1, y2, 84); }
    }
}

static void draw_bank(float t, float wind)
{
    int x, y;
    for (x = 150; x < W; x++) {
        int yb = bank_y[x];
        for (y = yb; y < H; y++) fb[y * W + x] = 113;
    }
    for (x = 150; x < W; x++) {
        int yb = bank_y[x], h = 3 + hash(x + 5) % 7;
        float sw = sinf(t * 1.7f + x * 0.23f) * wind * (1 + h * 0.2f);
        int c = (hash(x) & 3) == 0 ? 116 : (hash(x) & 1) ? 115 : 114;
        if (yb >= H) continue;
        line(x, yb + 1, x + (int)sw, yb - h, c);
    }
}

/* Pixelstaub: steigt aus dem Gras, flackert in 8 Farben */
static void draw_dust(float t, float amount, int x0, int x1)
{
    int i, n = (int)(140 * amount);
    for (i = 0; i < n; i++) {
        float life = 2.5f + frand(i * 5 + 1) * 3, age = fmodf(t + frand(i * 5 + 2) * 20, life);
        int bx = x0 + (int)(frand(i * 5 + 3 + (int)((t + frand(i * 5 + 2) * 20) / life) * 131) * (x1 - x0));
        int by = bx >= 150 && bx < W ? bank_y[bx] : H;
        float y = by - 2 - age * (6 + frand(i * 5 + 4) * 12);
        float x = bx + sinf(age * 2.2f + i) * 4;
        if (by >= H) by = H - 2;
        if (age > life * 0.85f && ((int)(t * 20) + i) & 1) continue;
        if (((int)(t * 9 + i)) % 5 == 0) continue;
        pset((int)x, (int)y, 56 + (i & 7));
    }
}

static void draw_robot(int x0, int y0, int solid)
{
    int x, y;
    for (y = 0; y < ROBOT_H; y++)
        for (x = 0; x < ROBOT_W; x++) {
            unsigned char c = robot_spr[y * ROBOT_W + x];
            if (c) pset(x0 + x, y0 + y, solid ? solid : c);
        }
}

/* Noten aus der Floete, schweben nach links oben */
static void draw_notes(float t, float amount, int fx, int fy)
{
    static const unsigned char note[2][7] = {{0x0C, 0x0A, 0x09, 0x08, 0x38, 0x78, 0x30},
                                             {0x1F, 0x11, 0x11, 0x11, 0x77, 0xF7, 0x66}};
    int i, r, c, n = (int)(14 * amount);
    for (i = 0; i < n; i++) {
        float life = 4 + frand(i + 300) * 2, age = fmodf(t + frand(i + 301) * 30, life);
        float x = fx - age * (14 + frand(i + 302) * 10) + sinf(age * 2.5f + i) * 5;
        float y = fy - age * (9 + frand(i + 303) * 6);
        int shade = 72 + (int)(23 * (1 - age / life));
        const unsigned char *g = note[i & 1];
        for (r = 0; r < 7; r++)
            for (c = 0; c < 8; c++)
                if (g[r] & (0x80 >> c)) pset((int)x + c, (int)y + r, shade);
    }
}

/* Copper-Balken ueber dem Himmel */
static void draw_copper(float t, float amount, int nb, int ymax)
{
    int b, dy, x;
    for (b = 0; b < nb; b++) {
        float yc = ymax * 0.5f + sinf(t * 1.3f + b * 0.55f) * ymax * 0.38f * amount + cosf(t * 0.7f + b) * 6;
        for (dy = -7; dy <= 7; dy++) {
            int y = (int)yc + dy, c;
            float in = cosf(dy / 8.0f * PI * 0.5f);
            if (y < 0 || y >= ymax) continue;
            c = 72 + (int)(in * 16 * amount);
            if (in * amount < 0.25f || (dy == 0 && 0)) continue;
            for (x = 0; x < W; x++) fb[y * W + x] = c;
        }
    }
}

/* Sinus-Scroller (2x Schrift), Farbe nach Glyphenzeile */
static void draw_scroller(float t, const char *txt, float speed, int ybase, float amp)
{
    int len = (int)strlen(txt), sx;
    float off = t * speed;
    for (sx = 0; sx < W; sx++) {
        float px = sx + off;
        int ci = (int)(px / 16), col = ((int)px % 16) / 2, r;
        unsigned char ch;
        int yo;
        if (px < 0) continue;
        ch = (unsigned char)txt[ci % len];
        yo = ybase + (int)(sinf(sx * 0.025f + t * 2.6f) * amp + sinf(sx * 0.061f - t * 1.7f) * amp * 0.3f);
        for (r = 0; r < 16; r++)
            if (font16[ch * 16 + r] & (0x80 >> col)) {
                int c = 121 + r / 4;
                pset(sx, yo + r * 2, c); pset(sx, yo + r * 2 + 1, c);
                pset(sx + 1, yo + r * 2 + 2, 120);
            }
    }
}

/* ---------- Liedtext ---------- */
static int text_width(const char *s, int sx) { return (int)strlen(s) * 8 * sx; }

static void draw_lyrics(float t, int ypos)
{
    unsigned i;
    int cs = (int)(t * 100);
    for (i = 0; i < NZEILEN; i++) {
        const Zeile *z = &zeilen[i];
        float a;
        if (cs < z->start || cs > z->ende) continue;
        a = win(t, z->start / 100.0f, z->ende / 100.0f, 0.35f);
        if (z->stil == 1) {
            /* Bridge: grosse Glitch-Schrift in der Mitte */
            char buf[64];
            int sx = text_width(z->text, 2) <= 312 ? 2 : 1, x, k, w = 0, n = (int)strlen(z->text);
            int fr = (int)(t * 18);
            for (k = 0; k < n && k < 63; k++) {
                float since;
                int wi = 0, j;
                for (j = 0; j < k; j++)
                    if (z->text[j] == ' ' && j > 0 && z->text[j - 1] != '.' ) wi++;
                since = t - z->wt[wi < z->nw ? wi : z->nw - 1] / 100.0f;
                buf[k] = z->text[k];
                if (since < 0) buf[k] = ' ';
                else if (z->text[k] != ' ' && (since < 0.25f || hash(fr * 131 + k) % 100 < 6))
                    buf[k] = (char)(33 + hash(fr * 77 + k) % 90);
            }
            buf[k] = 0;
            w = text_width(buf, sx);
            x = (W - w) / 2 + (hash(fr) % 100 < 12 ? (int)(hash(fr + 1) % 9) - 4 : 0);
            draw_text_outline(x, 142, buf, 127, sx, 2, a);
            continue;
        }
        {
            /* Karaoke: gesungene Woerter weiss, kommende blaugrau */
            int x = (W - text_width(z->text, 1)) / 2, wi = 0;
            const char *p = z->text;
            char wort[48];
            while (*p) {
                int n = 0, col;
                while (p[n] && p[n] != ' ' && n < 47) { wort[n] = p[n]; n++; }
                wort[n] = 0;
                col = (wi < z->nw && cs >= z->wt[wi]) ? 126 : 125;
                draw_text_outline(x, ypos, wort, col, 1, 1, a);
                x += (n + 1) * 8;
                p += n;
                while (*p == ' ') p++;
                wi++;
            }
        }
    }
}

/* ---------- Glitch ---------- */
static void glitch(float t, float g)
{
    int k, fr = (int)(t * 25), n = (int)(g * 14);
    unsigned char tmp[W];
    for (k = 0; k < n; k++) {
        int y0 = hash(fr * 97 + k) % H, h = 1 + hash(fr * 13 + k) % 10, sh = (int)(hash(fr * 5 + k) % 61) - 30, y;
        for (y = y0; y < y0 + h && y < H; y++) {
            int x;
            for (x = 0; x < W; x++) tmp[x] = fb[y * W + ((x + sh + W) % W)];
            memcpy(fb + y * W, tmp, W);
        }
    }
    for (k = 0; k < (int)(g * 6); k++) {               /* kaputte Bloecke */
        int bx = hash(fr * 31 + k) % (W - 24), by = hash(fr * 37 + k) % (H - 8), x, y;
        int c = hash(fr * 41 + k) & 255;
        for (y = by; y < by + 4 + (int)(hash(k + fr) % 6); y++)
            for (x = bx; x < bx + 8 + (int)(hash(k * 3 + fr) % 20); x++) fb[y * W + x] = (unsigned char)(c ^ (x & 7));
    }
}

/* ---------- Die See-Szene, parametrisiert ---------- */
typedef struct {
    float stars, moonx, moony, moonr, glow;
    float copper, dust, notes, wind, waves;
    float constell;
    int robot;
    float schlaf_ab, schlaf_dauer;
    const char *title;            /* grosser Titel (wird gespiegelt) */
    float title_a;
    const char *scroll;
    float scroll_t;
} Szene;

static void scene_lake(float t, const Szene *s)
{
    draw_sky(HZ);
    draw_stars(t, s->stars, HZ - 6, s->schlaf_ab, s->schlaf_dauer);
    if (s->constell > 0) draw_constellations(s->constell);
    if (s->copper > 0) draw_copper(t, s->copper, 5, HZ);
    if (s->moonr > 0) draw_moon(s->moonx, s->moony, s->moonr, s->glow * (0.8f + 0.5f * env_s(env_bass, t)));
    if (s->title && s->title_a > 0) {
        int x = (W - text_width(s->title, 3)) / 2;
        int y = 22 + (int)(sinf(t * 1.3f) * 3);
        draw_text_outline(x, y, s->title, 121, 3, 3, s->title_a);
        draw_text(x, y, s->title, 122, 3, 3, s->title_a * 0.5f);
    }
    if (s->scroll) draw_scroller(s->scroll_t, s->scroll, 70, 56, 18);
    draw_hills();
    draw_lake(t, s->waves, s->moonx, s->moonr > 0 ? s->glow : 0);
    draw_bank(t, s->wind);
    if (s->robot) draw_robot(ROBX, ROBY, 0);
    if (s->notes > 0 && !demo_statisch) draw_notes(t, s->notes, ROBX + 2, ROBY + 30);
    if (s->dust > 0 && !demo_statisch) draw_dust(t, s->dust, 150, W);
}

static void szene_default(Szene *s)
{
    memset(s, 0, sizeof *s);
    s->stars = 1; s->moonx = 70; s->moony = 40; s->moonr = 16; s->glow = 1;
    s->wind = 1; s->waves = 1.5f; s->robot = 1; s->dust = 0.6f;
}

/* ---------- Teile des Liedes ---------- */
static void part_intro(float t)   /* 0 .. 45.6 */
{
    Look l; Szene s;
    look_night(&l);
    szene_default(&s);
    s.stars = sstep(0.5f, 8, t);
    s.moony = lerp(HZ + 20, 40, sstep(0, 42, t));
    s.moonx = 70;
    s.glow = sstep(2, 20, t);
    s.dust = sstep(15.4f, 22, t);
    s.notes = sstep(30, 40, t) * 0.5f;
    s.copper = sstep(29, 33, t) * (1 - sstep(43.5f, 45.6f, t));
    s.title = "GETTING 8 BIT";
    s.title_a = win(t, 29.2f, 45.4f, 1.2f);
    l.eye = sstep(7.0f, 7.4f, t) * ((t > 7.6f && t < 7.8f) ? 0.2f : 1) * (t > 8.1f && t < 8.2f ? 0.3f : 1);
    l.heart = sstep(21.5f, 25, t) * (0.6f + 0.4f * env_s(env_bass, t));
    l.antenna = (fmodf(t, 2) < 0.15f) ? 1 : 0;
    l.light = 0.25f + 0.6f * sstep(4, 30, t);
    l.flute = 0.1f;
    apply_look(&l, t);
    scene_lake(t, &s);
    if (s.title_a > 0) {
        const char *u = "eine Demo f\x81r die Dave Box", *m = "Musik: ProDMusicKI";
        draw_text_outline((W - text_width(u, 1)) / 2, 78, u, 126, 1, 1, win(t, 31.5f, 45, 1));
        draw_text_outline((W - text_width(m, 1)) / 2, 94, m, 121, 1, 1, win(t, 33.5f, 45, 1));
    }
}

static void part_vers1(float t)   /* 45.6 .. 75.8 */
{
    Look l; Szene s;
    look_night(&l);
    szene_default(&s);
    s.constell = sstep(53.2f, 60, t) * (1 - sstep(70, 72, t));
    s.notes = 0.4f;
    l.heart = 0.6f + 0.4f * env_s(env_bass, t);
    l.flute = 0.15f + 0.85f * win(t, 61, 69, 1.5f);
    l.antenna = (fmodf(t, 2) < 0.15f) ? 1 : 0;
    l.halo[0] += 0.1f * env_s(env_bass, t);
    apply_look(&l, t);
    scene_lake(t, &s);
    if (t > 73.6f && t < 74.3f) glitch(t, 0.7f);   /* "... zerbricht in ihm" */
}

static void part_refrain1(float t) /* 75.8 .. 103.6 */
{
    Look l; Szene s;
    float k = sstep(75.8f, 83, t), b = env_s(env_bass, t);
    float sb[3] = {0.30f, 0.38f, 0.62f}, st[3] = {0.02f, 0.03f, 0.12f};
    look_night(&l);
    szene_default(&s);
    mix3(l.bot, l.bot, sb, k * 0.7f);
    mix3(l.top, l.top, st, k);
    s.moonr = lerp(16, 34, k);
    s.moonx = lerp(70, 110, k);
    s.moony = lerp(40, 52, k);
    s.glow = 1.2f + b * 0.6f;
    s.notes = 1;
    s.dust = 0.6f + 0.6f * sstep(90, 92, t);
    l.heart = 0.7f + 0.3f * b + win(t, 97.5f, 103, 1) * 0.5f;
    l.flute = 0.5f + 0.5f * b;
    l.eye = 1;
    l.antenna = b > 0.6f;
    apply_look(&l, t);
    scene_lake(t, &s);
}

static void part_scroller(float t) /* 103.6 .. 116.4: Instrumental */
{
    Look l; Szene s;
    look_night(&l);
    szene_default(&s);
    s.moonr = 34; s.moonx = 110; s.moony = 52;
    s.copper = sstep(103.6f, 105.5f, t) * (1 - sstep(115, 116.4f, t));
    s.notes = 0.8f;
    s.scroll = "     GETTING 8 BIT  \x0f  EIN ROBOTER, EIN SEE, EIN MOND  \x0f  "
               "MUSIK: PRODMUSICKI  \x0f  GR\x9aSSE AN ALLE IN DER DAVE BOX  \x0f  ";
    s.scroll_t = t - 103.6f;
    l.flute = 0.6f + 0.4f * env_s(env_bass, t);
    l.heart = 0.8f;
    apply_look(&l, t);
    scene_lake(t, &s);
}

/* Maschinenbaum: gestufte Krone wie Zahnraeder, blinkende LEDs */
static void machine_tree(float t, int xc, int base, int hgt, int hw, int col, int leds, unsigned seed)
{
    int y, x;
    for (y = base - hgt; y < base; y++) {
        float f = (float)(y - (base - hgt)) / hgt;           /* 0 oben .. 1 unten */
        int w = (int)(hw * (0.15f + 0.85f * fmodf(f * 4, 1.0f)) * (0.3f + 0.7f * f)) + (((y >> 1) & 1) ? 1 : 0);
        if (f > 0.86f) w = hw / 6 + 1;                        /* Stamm */
        for (x = xc - w; x <= xc + w; x++) pset(x, y, col);
    }
    for (x = 0; x < leds; x++) {
        int lx = xc + (int)((frand(seed + x * 2) - 0.5f) * hw), ly = base - hgt + (int)(frand(seed + x * 2 + 1) * hgt * 0.8f);
        if (sinf(t * (2 + x % 3) + x + seed) > 0.4f) pset(lx, ly, 56 + ((x + seed) & 7));
    }
}

static void part_wald(float t)    /* 116.4 .. 146.3 */
{
    Look l; Szene s;
    float dunkel = win(t, 120.5f, 125, 1.5f), pan = (t - 116.4f) * 3;
    int i;
    float tp[3] = {0.0f, 0.02f, 0.03f}, bt[3] = {0.02f, 0.1f, 0.12f};
    look_night(&l);
    szene_default(&s);
    mix3(l.top, l.top, tp, 0.8f);
    mix3(l.bot, l.bot, bt, 0.8f);
    l.light = 0.7f - dunkel * 0.3f;
    l.heart = 0.6f + 0.4f * env_s(env_bass, t);
    l.flute = 0.3f + 0.7f * win(t, 142.9f, 146.3f, 0.5f);
    s.moonx = 250; s.moony = 30; s.moonr = 12; s.glow = 0.8f * (1 - dunkel * 0.6f);
    s.notes = 0.3f + 0.6f * sstep(143, 145, t);
    s.wind = 2.5f;
    apply_look(&l, t);
    {
        float k = 1 - dunkel * 0.5f;
        int j;
        for (j = 1; j < 48; j++) { fp[j][0] *= k; fp[j][1] *= k; fp[j][2] *= k; }
    }
    draw_sky(HZ);
    draw_stars(t, 1, HZ - 6, 0, 0);
    draw_moon(s.moonx, s.moony, s.moonr, s.glow);
    /* Sternschnuppen ab "wenn Sterne fallen" */
    for (i = 0; i < 6; i++) {
        float t0 = 138.7f + i * 1.3f + frand(i + 900) * 0.8f, a = t - t0;
        if (a > 0 && a < 0.9f) {
            int x0 = 40 + (int)(frand(i + 901) * 220), y0 = 5 + (int)(frand(i + 902) * 40), k;
            for (k = 0; k < 14; k++) {
                float q = a - k * 0.012f;
                if (q < 0) break;
                pset(x0 + (int)(q * 120), y0 + (int)(q * 60), 48 + (k < 2 ? 7 : 7 - k / 2));
            }
        }
    }
    /* ferner Maschinenwald, zieht langsam vorbei */
    for (i = 0; i < 18; i++) {
        int xc = (int)fmodf(i * 23 + frand(i + 40) * 10 - pan * 0.5f + 640, 360) - 20;
        machine_tree(t, xc, HZ, 16 + (int)(frand(i + 41) * 22), 7 + (int)(frand(i + 42) * 4), 112, 6, i * 17);
    }
    draw_lake(t, 2.5f, s.moonx, 0.5f);
    draw_bank(t, s.wind);
    /* naher Wald links, als Rahmen */
    for (i = 0; i < 5; i++) {
        int xc = (int)fmodf(i * 37 - pan * 1.2f + 400, 200) - 30;
        machine_tree(t, xc, H, 90 + (int)(frand(i + 60) * 50), 16 + (int)(frand(i + 61) * 6), 118, 12, i * 29 + 3);
    }
    draw_robot(ROBX, ROBY, 0);
    draw_notes(t, s.notes, ROBX + 2, ROBY + 30);
    draw_dust(t, 0.5f, 150, W);
}

static void part_tunnel(float t)  /* 146.3 .. 160.9 */
{
    Look l;
    int i;
    float b = env_s(env_bass, t);
    unsigned char ua = (unsigned char)(int)(t * 30 + sinf(t * 0.7f) * 40);
    unsigned char ud = (unsigned char)(int)(t * 90);
    float lo[3] = {0.02f, 0.03f, 0.10f}, hi[3] = {0.75f, 0.85f, 1.0f};
    look_night(&l);
    apply_look(&l, t);
    hi[0] += b * 0.25f; hi[1] += b * 0.15f;
    ramp(72, 24, lo, hi);
    for (i = 0; i < W * H; i += 2) {
        int sh = tun_sh[i];
        if (sh == 200) { fb[i] = fb[i + 1] = 95; continue; }
        {
            int v = tuntex[(unsigned char)(tun_dist[i] + ud) * 256 + (unsigned char)(tun_ang[i] + ua)] - sh;
            fb[i] = fb[i + 1] = 72 + (v < 0 ? 0 : v);
        }
    }
    /* der Roboter fliegt als kleine Silhouette mit */
    {
        int rx = 150 + (int)(sinf(t * 0.9f) * 50), ry = 70 + (int)(cosf(t * 1.3f) * 25);
        draw_robot(rx, ry, 72);
        draw_notes(t, 0.8f, rx + 2, ry + 30);
    }
}

static void part_refrain2b(float t) /* 160.9 .. 175.5 */
{
    Look l; Szene s;
    float b = env_s(env_bass, t);
    float sb[3] = {0.30f, 0.38f, 0.62f};
    look_night(&l);
    szene_default(&s);
    mix3(l.bot, l.bot, sb, 0.6f);
    s.moonr = 30; s.moonx = 100; s.moony = 50; s.glow = 1.3f + b * 0.5f;
    s.copper = 0.8f * (1 - sstep(173.5f, 175.5f, t));
    s.notes = 1; s.dust = 1;
    l.heart = 0.6f + 0.4f * b + win(t, 167.5f, 175, 1) * 0.6f;
    l.flute = 0.5f + 0.5f * b;
    l.antenna = b > 0.55f;
    apply_look(&l, t);
    scene_lake(t, &s);
    if (t > 174.6f) glitch(t, (t - 174.6f) * 1.5f);
}

static void part_bridge(float t)  /* 175.5 .. 203.4: kaputte Roboterstimme */
{
    Look l;
    int x, y;
    float b = env(env_bass, t), mond = sstep(190.5f, 191.5f, t);
    float top[3] = {0.03f, 0.0f, 0.06f}, bot[3] = {0.12f, 0.02f, 0.16f};
    float g = (b > 0.6f ? (b - 0.6f) * 1.8f : 0) + 0.05f + 0.6f * win(t, 176, 177, 0.3f);
    look_night(&l);
    memcpy(l.top, top, sizeof top); memcpy(l.bot, bot, sizeof bot);
    l.eye = (hash((int)(t * 12)) % 100 < 15) ? 0.2f : 1;
    l.heart = 0.5f + 0.5f * b;
    l.light = 0.9f;
    apply_look(&l, t);
    if (hash((int)(t * 10) + 7) % 100 < 20) setc(108, 1, 0.15f, 0.15f);   /* Auge flackert rot */
    draw_sky(H);
    /* Mond erscheint flackernd bei "Mond ... hoerst du mich?" */
    if (mond > 0 && hash((int)(t * 15)) % 100 < (unsigned)(30 + mond * 70))
        draw_moon(255, 45, 22, mond);
    draw_stars(t, 0.5f, H, 0, 0);
    /* Kopf in Grossaufnahme (Sprite-Ausschnitt x 19..43, y 0..22), 5-fach */
    {
        int sc = 5, ox = 30 + (int)(sinf(t * 0.8f) * 6), oy = 22 + (int)(sinf(t * 1.1f) * 4);
        for (y = 0; y < 23; y++)
            for (x = 18; x < 44; x++) {
                unsigned char c = robot_spr[y * ROBOT_W + x];
                int i, j;
                if (!c) continue;
                for (j = 0; j < sc; j++)
                    for (i = 0; i < sc; i++) pset(ox + (x - 18) * sc + i, oy + y * sc + j, c);
            }
    }
    /* Scanlines: jede zweite Zeile in die dunkle Kopie */
    for (y = 1; y < H; y += 2) {
        unsigned char *p = fb + y * W;
        for (x = 0; x < W; x++) p[x] |= 128;
    }
    glitch(t, g);
    /* Paletten-Glitch: Kanaele tauschen */
    if (b > 0.7f) {
        int i;
        for (i = 1; i < 128; i++) { float r = fp[i][0]; fp[i][0] = fp[i][2]; fp[i][2] = r; }
    }
}

static void part_herz(float t)    /* 203.4 .. 218.7: Instrumental, das Herz erwacht */
{
    int x, y, i;
    float b = env_s(env_bass, t), k = sstep(203.4f, 207, t);
    float sc = 1.0f / (0.9f + 0.35f * b + 0.4f * sstep(205, 215, t));
    unsigned char t1 = (unsigned char)(int)(t * 37), t2 = (unsigned char)(int)(t * 23), t3 = (unsigned char)(int)(t * 51);
    Look l;
    look_night(&l);
    l.heart = 1; l.heart_warm = sstep(206, 216, t); l.eye = 1;
    apply_look(&l, t);
    for (i = 0; i < 47; i++) {           /* Plasma: kuehle Toene, wandern */
        float p = (i / 47.0f + t * 0.05f) * 2 * PI;
        setc(1 + i, (0.05f + 0.12f * (1 + sinf(p))) * k, (0.06f + 0.10f * (1 + sinf(p + 2))) * k, (0.20f + 0.2f * (1 + sinf(p + 4))) * k);
    }
    for (i = 0; i < 24; i++) {           /* Herz: warm, pulsierend */
        float p = (i / 24.0f + t * 0.3f) * 2 * PI;
        setc(72 + i, 0.75f + 0.25f * sinf(p), 0.15f + 0.15f * sinf(p + 1.5f) + 0.2f * b, 0.25f + 0.1f * sinf(p + 3));
    }
    setc(127, 0.4f, 1.0f, 0.5f);
    {
        int isc = (int)(sc * 0.9f * 256), hxs[W];
        for (x = 0; x < W; x += 2) hxs[x] = (((x - 160) * isc) >> 8) + 64;
        for (y = 0; y < H; y += 2) {
            unsigned char *p = fb + y * W;
            int hy = (((y - 92) * isc) >> 8) + 60, sy = sin8[(unsigned char)(y * 2 + t2)];
            for (x = 0; x < W; x += 2) {
                int v = sin8[(unsigned char)(x + t1)] + sy + sin8[(unsigned char)(x + y + t3)] + sin8[(unsigned char)(((x - y) >> 1) - t1)];
                int hx = hxs[x], c;
                if ((unsigned)hx < 128 && (unsigned)hy < 128 && heartmask[hy * 128 + hx])
                    c = 72 + ((v * 24) >> 10);
                else
                    c = 1 + ((v * 47) >> 10);
                p[x] = p[x + 1] = p[x + W] = p[x + W + 1] = (unsigned char)c;
            }
        }
    }
    /* EKG-Linie: Basshuellkurve laeuft von rechts nach links */
    {
        int py = -1;
        for (x = 0; x < W; x++) {
            float tt = t - (W - 1 - x) / 110.0f;
            int yy = 178 - (int)(env(env_bass, tt) * env(env_bass, tt) * 40);
            if (py >= 0) line(x - 1, py, x, yy, 127);
            py = yy;
        }
    }
    draw_robot(ROBX, ROBY + 40, 120);
    if (t > 216.5f) {                     /* Uebergang: Licht wird heller */
        float w = sstep(216.5f, 218.7f, t);
        for (i = 0; i < 128; i++) { fp[i][0] = lerp(fp[i][0], 1, w); fp[i][1] = lerp(fp[i][1], 0.9f, w); fp[i][2] = lerp(fp[i][2], 0.8f, w); }
    }
}

/* Morgen: Nacht -> Morgenroete. Finale + Outro */
static void part_morgen(float t)  /* 218.7 .. 276 */
{
    Look l; Szene s;
    float d = sstep(218.7f, 245, t);                /* Morgenroete */
    float sonne = sstep(256, 266, t);               /* Sonne geht auf */
    float b = env_s(env_bass, t);
    float dtop[3] = {0.22f, 0.25f, 0.55f}, dbot[3] = {1.0f, 0.55f, 0.38f};
    float stop[3] = {0.35f, 0.55f, 0.85f}, sbot[3] = {1.0f, 0.85f, 0.55f};
    float warm[3] = {1.15f, 0.95f, 0.85f}, one[3] = {1, 1, 1};
    float c[3];
    look_night(&l);
    szene_default(&s);
    mix3(l.top, l.top, dtop, d);
    mix3(l.bot, l.bot, dbot, d);
    mix3(l.top, l.top, stop, sonne);
    mix3(l.bot, l.bot, sbot, sonne);
    mix3(l.tint, one, warm, d);
    l.light = 0.8f + 0.3f * d;
    l.heart = 0.7f + 0.3f * b;
    l.heart_warm = 0.6f + 0.4f * sstep(257, 264, t);
    l.flute = 0.4f + 0.5f * b;
    l.moon_hi[0] = lerp(0.97f, 1.0f, d); l.moon_hi[1] = lerp(0.98f, 0.92f, d); l.moon_hi[2] = lerp(1, 0.85f, d);
    mix3(l.moon_lo, l.moon_lo, l.bot, d * 0.6f);
    mix3(l.halo, l.halo, dbot, d);
    s.stars = 1 - d * 0.4f;
    s.schlaf_ab = 247; s.schlaf_dauer = 9;          /* "Spiel, bis die Sterne schlafen" */
    s.moonx = 70; s.moony = lerp(40, 108, sstep(222, 272, t)); s.moonr = 16;
    s.glow = 1 - d * 0.4f;
    s.notes = 1; s.dust = 0.7f + 0.8f * win(t, 226.4f, 234, 1.5f);
    apply_look(&l, t);
    scene_lake(t, &s);
    /* Sonne am Horizont rechts hinter dem Roboter */
    if (sonne > 0) {
        int x, y, cx = 205, cy = HZ + 4 - (int)(sonne * 22), r = 14;
        for (y = cy - r * 3; y < HZ; y++)
            for (x = cx - r * 3; x <= cx + r * 3; x++) {
                float dx = (float)(x - cx), dy = (float)(y - cy), dd = sqrtf(dx * dx + dy * dy);
                if (y < 0 || x < 0 || x >= W) continue;
                if (dd < r) fb[y * W + x] = 121;
                else if (dd < r * 3 && y < HZ && (bayer[(y & 3) * 4 + (x & 3)] / 16.0f) < sonne * 0.9f * (1 - (dd - r) / (2 * r))) fb[y * W + x] = 122;
            }
        /* nochmal spiegeln, damit die Sonne im See liegt */
        draw_lake(t, 1.5f, 205, 0);
        draw_bank(t, 1);
        draw_robot(ROBX, ROBY, 0);
        draw_notes(t, 1, ROBX + 2, ROBY + 30);
        draw_dust(t, 0.7f, 150, W);
    }
    mix3(c, one, one, 1);
    (void)c;
    /* Abspann */
    if (t > 265) {
        const char *a = "GETTING 8 BIT", *u = "eine Demo f\x81r die Dave Box", *m = "Musik: ProDMusicKI", *v = "Code: Claude  \xfa  2026";
        float k = win(t, 265, 276.5f, 1.2f);
        draw_text_outline((W - text_width(a, 3)) / 2, 18, a, 121, 3, 3, k);
        draw_text_outline((W - text_width(u, 1)) / 2, 72, u, 126, 1, 1, win(t, 266.5f, 276.5f, 1));
        draw_text_outline((W - text_width(m, 1)) / 2, 88, m, 121, 1, 1, win(t, 267, 276.5f, 1));
        draw_text_outline((W - text_width(v, 1)) / 2, 104, v, 125, 1, 1, win(t, 268.5f, 276.5f, 1));
    }
}

/* ---------- Hauptfunktion ---------- */
static const float cuts[] = {45.6f, 75.8f, 103.6f, 116.4f, 146.3f, 160.9f, 175.5f, 203.4f, 218.7f};

void demo_render(float t)
{
    unsigned i;
    frame_flash = 0;
    for (i = 0; i < sizeof cuts / sizeof cuts[0]; i++)
        if (t >= cuts[i] && t < cuts[i] + 1.5f) {
            float f = expf(-(t - cuts[i]) * 5) * 0.8f;
            if (f > frame_flash) frame_flash = f;
        }
    frame_fade = sstep(0, 3, t) * (1 - sstep(272.5f, 276, t));
    if (demo_statisch) { frame_fade = 1; frame_flash = 0; }

    if (t < 45.6f) part_intro(t);
    else if (t < 75.8f) part_vers1(t);
    else if (t < 103.6f) part_refrain1(t);
    else if (t < 116.4f) part_scroller(t);
    else if (t < 146.3f) part_wald(t);
    else if (t < 160.9f) part_tunnel(t);
    else if (t < 175.5f) part_refrain2b(t);
    else if (t < 203.4f) part_bridge(t);
    else if (t < 218.7f) part_herz(t);
    else part_morgen(t);

    if (!demo_ohne_text) draw_lyrics(t, 181);
    finish_palette();
}

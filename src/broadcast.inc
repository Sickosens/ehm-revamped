/* ---- the show player (out/broadcast_api.h, out/BROADCAST_MAP.md) ----
   A show = scenes with spoken lines; the player gives each scene a stage, draws the two hosts with the present line, the wipe between scenes and the control bar, and runs its own loop as the trophy page does: the game stands still meanwhile.
   Nothing here draws a random number of the game or writes to it. A show starts only by a click (tv_offer: gold button and menu line).
   Needs playercard.inc, eventday.inc, qol.inc, trophies.inc. Include after trophies.inc, install after trophies_install.
   [broadcast] enabled=1 speed=1 log=1 */
#include "broadcast_api.h"
#define TV_EV 0x5D8B
int g_tv_on = 1, g_tv_speed = 1; static int g_tv_up, g_tv_run, g_tv_log = 1, g_tv_nl;
#define TV_LOG(...) do { if (g_log && g_tv_log && g_tv_nl++ < 400) { fprintf(g_log, "SHOW " __VA_ARGS__); fflush(g_log); } } while (0)

/* ================= words ================= */
static void tv_wide(const char* s, WCHAR* o, int cap) {
    int n = 0; const unsigned char* p = (const unsigned char*)s;
    while (*p && n < cap - 1) { unsigned c = *p++;
        if (c >= 0xE0 && c < 0xF0 && (p[0] & 0xC0) == 0x80 && (p[1] & 0xC0) == 0x80) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
        else if (c >= 0xC2 && c < 0xE0 && (p[0] & 0xC0) == 0x80) { c = (c & 31) << 6 | (p[0] & 63); p++; }        /* a lonely byte over 127 is taken as Latin-1 */
        o[n++] = (WCHAR)c; }
    o[n] = 0; }
static void tv_utf8(const WCHAR* w, char* o, int cap) {
    int n = 0; for (; *w; w++) { unsigned c = *w; if (c < 0x80) { if (n + 1 >= cap) break; o[n++] = (char)c; } else if (c < 0x800) { if (n + 2 >= cap) break; o[n++] = (char)(0xC0 | c >> 6); o[n++] = (char)(0x80 | (c & 63)); } else { if (n + 3 >= cap) break; o[n++] = (char)(0xE0 | c >> 12); o[n++] = (char)(0x80 | (c >> 6 & 63)); o[n++] = (char)(0x80 | (c & 63)); } }
    o[n] = 0; }
static char* tv_turn(void) { static char b[16][120]; static int k; k = (k + 1) & 15; b[k][0] = 0; return b[k]; }
static unsigned char* tv_man(int pid) { unsigned char* P = pid >= 0 ? find_by_id(9, pid) : 0; return P && readable(P, 0x84) && *(int*)(P + 8) == pid ? P : 0; }
static unsigned char* tv_team(int cid) { unsigned char* c = cid >= 0 ? club_by_index(cid) : 0; return c && readable(c, 0x258) ? c : 0; }
const char* tv_person(int pid, int how) {
    char* o = tv_turn(); unsigned char* P = tv_man(pid); if (!P) return o; WCHAR w[PC_TX] = { 0 }, l[PH_NM] = { 0 };
    ph_pname(P, 1, l, PH_NM); if (how == 0) pcd_pname(P, w, PC_TX); else if (how == 1) pcd_ww(w, PC_TX, l); else { ph_pname(P, 0, l, PH_NM); pcd_ww(w, PC_TX, l); }
    if (!w[0]) pcd_pname(P, w, PC_TX); tv_utf8(w, o, 120); return o; }
const char* tv_club(int cid, int how) { char* o = tv_turn(); unsigned char* c = tv_team(cid); if (!c) return o; WCHAR w[PC_TX] = { 0 }; pcd_str(c + (how ? 0x248 : 0x244), w, PC_TX); if (!w[0]) pcd_str(c + (how ? 0x244 : 0x248), w, PC_TX); tv_utf8(w, o, 120); return o; }
const char* tv_ord(int n) {
    static const char* const W[11] = { "", "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth" }; if (n >= 1 && n <= 10) return W[n];
    char* o = tv_turn(); int t = n % 100; snprintf(o, 120, "%d%s", n, t >= 11 && t <= 13 ? "th" : n % 10 == 1 ? "st" : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th"); return o; }

typedef struct { unsigned rng; int nused; const char* used[2000]; } tv_priv_t;
unsigned tv_rnd(tv_show_t* s, unsigned n) { if (!s || !s->priv || n < 2) return 0; tv_priv_t* p = s->priv; p->rng ^= p->rng << 13; p->rng ^= p->rng >> 17; p->rng ^= p->rng << 5; return (p->rng >> 8) % n; }
static int tv_was(tv_priv_t* p, const char* t) { for (int i = 0; i < p->nused; i++) if (p->used[i] == t) return 1; return 0; }
const char* tv_pick(tv_show_t* s, const char* const* bank, int n) {
    if (n < 1 || !bank) return ""; if (!s || !s->priv) return bank[0]; tv_priv_t* p = s->priv; int left = 0; for (int i = 0; i < n; i++) left += !tv_was(p, bank[i]);
    int k = (int)tv_rnd(s, left ? left : n), i = 0; if (left) { for (; i < n; i++) if (!tv_was(p, bank[i]) && !k--) break; } else i = k; if (i >= n) i = 0;
    if (left && p->nused < 2000) p->used[p->nused++] = bank[i]; return bank[i]; }

/* ================= making a show ================= */
tv_show_t* tv_new(const char* title, const char* sub, unsigned seed) {
    tv_show_t* s = calloc(1, sizeof *s); if (!s) return 0; tv_priv_t* p = s->priv = calloc(1, sizeof *p); if (!p) { free(s); return 0; }
    snprintf(s->title, sizeof s->title, "%s", title ? title : ""); snprintf(s->sub, sizeof s->sub, "%s", sub ? sub : ""); s->seed = seed; s->c1 = 0x2B7CC4; s->c2 = 0xD8E2EC; unsigned h = seed * 2654435761u ^ 0x5BD1E995u; h ^= h >> 15; p->rng = h ? h : 1; for (int i = 0; i < 8; i++) tv_rnd(s, 7); return s; }
tv_scene_t* tv_scene(tv_show_t* s, tv_draw_fn draw, void* user, int chapter) {
    if (!s) return 0; if (s->n >= s->cap) { int c = s->cap ? s->cap * 2 : 32; tv_scene_t* q = c <= 1024 ? realloc(s->sc, c * sizeof *q) : 0; if (!q) return 0; s->sc = q; s->cap = c; }
    tv_scene_t* q = &s->sc[s->n++]; memset(q, 0, sizeof *q); q->draw = draw; q->user = user; q->chapter = chapter; q->club = -1; return q; }
/* no double blanks, none before a comma or point (but "Wild, .931"), the first letter of a sentence large */
static char* tv_clean(const char* t) {
    char* o = malloc(strlen(t) + 2); int n = 0; if (!o) return 0; while (*t == ' ') t++;
    for (; *t; t++) { if (*t == ' ' && (n && o[n - 1] == ' ')) continue; if ((*t == ',' || *t == '.' || *t == '!' || *t == '?') && n && o[n - 1] == ' ' && !(*t == '.' && t[1] >= '0' && t[1] <= '9')) n--; if (*t == '.' && n && o[n - 1] == '.' && !(n > 1 && o[n - 2] == '.') && t[1] != '.') continue; o[n++] = *t; if (n > 2 && o[n - 2] == ' ' && strchr(".!?", o[n - 3]) && !(n > 3 && o[n - 4] == '.') && *t >= 'a' && *t <= 'z') o[n - 1] -= 32; }
    while (n && o[n - 1] == ' ') n--; o[n] = 0; if (o[0] >= 'a' && o[0] <= 'z') o[0] -= 32; return o; }
int tv_say(tv_show_t* s, int who, const char* fmt, ...) {
    if (!s || !s->n) return 0; tv_scene_t* q = &s->sc[s->n - 1]; if (q->n >= TV_LINES) return 0; char b[700]; va_list a; va_start(a, fmt); int l = vsnprintf(b, sizeof b, fmt, a); va_end(a); if (l < 0) return 0; b[sizeof b - 1] = 0; char* t = tv_clean(b); if (!t || !*t) { free(t); return 0; }
    q->ln[q->n].who = (unsigned char)(who < 0 || who >= TV_WHO_N ? TV_HOST : who); q->ln[q->n].text = t; q->ln[q->n].wait_ms = 0; q->n++; return 1; }
void tv_free(tv_show_t* s) { if (!s) return; for (int i = 0; i < s->n; i++) for (int k = 0; k < s->sc[i].n; k++) free((void*)s->sc[i].ln[k].text); free(s->sc); free(s->priv); free(s); }

/* a line that looks wrong; the text says why */
static const char* tv_fault(const char* t) {
    static const char* const BAD[] = { "  ", " ,", "..", ",,", "()", "(null)", "%", " 0 points", " 0 goals", " 0 assists", " 0 games", " 1 points", " 1 goals", " 1 assists", " 1 games", "a 8 ", "a 11 ", "a 18 ", "the the", "a a ", " 's", "--", "{", "}", "a an ", " a al", " a off", " a und", " a ot" };
    if (strlen(t) < 4) return "short"; for (unsigned i = 0; i < sizeof BAD / sizeof *BAD; i++) { const char* p = strstr(t, BAD[i]); if (p && !(BAD[i][0] == 'a' && p != t && p[-1] != ' ') && !(i == 2 && p[2] == '.')) return BAD[i]; }
    int l = (int)strlen(t); if (!strchr(".!?\"", t[l - 1])) return "no end"; if (l > 330) return "long"; if (*t == ',' || *t == '.') return "starts badly";
    const char* p = t; while (*p) { const char* e = p; while (*e && *e != ' ') e++; int n = (int)(e - p); if (*e && n > 1 && !strncmp(p, e + 1, n) && (e[1 + n] == ' ' || e[1 + n] == '.' || e[1 + n] == ',' || !e[1 + n]) && strncmp(p, "very", n) && p[n - 1] != ',') return "word twice"; p = *e ? e + 1 : e; }
    return 0; }
int tv_dump(const tv_show_t* s, void* file) {
    static const char* const W[TV_WHO_N] = { "HOST", "ANALYST", "STAGE" }; FILE* f = file; int bad = 0; if (!s) return 0; if (f) fprintf(f, "== %s, %s (%d scenes)\n", s->title, s->sub, s->n);
    for (int i = 0; i < s->n; i++) for (int k = 0; k < s->sc[i].n; k++) { const char *t = s->sc[i].ln[k].text, *w = tv_fault(t); bad += w != 0; if (f) fprintf(f, "%2d.%d %-7s %s%s%s%s\n", i, s->sc[i].chapter, W[s->sc[i].ln[k].who], t, w ? "   <<<< [" : "", w ? w : "", w ? "]" : ""); }
    return bad; }

/* ================= time ================= */
double tv_ease(int ms, int from, int dur, int kind) {
    if (ms <= from) return 0; if (dur < 1 || ms >= from + dur) return 1; double t = (double)(ms - from) / dur, u = 1 - t;
    return kind == TV_OUT ? 1 - u * u * u : kind == TV_INOUT ? t * t * (3 - 2 * t) : kind == TV_BACK ? 1 + 2.7 * (t - 1) * (t - 1) * (t - 1) + 1.7 * (t - 1) * (t - 1) : t; }
int tv_count(int a, int b, int ms, int from, int dur) { return a + (int)floor((b - a) * tv_ease(ms, from, dur, TV_OUT) + .5); }

/* ================= drawing ================= */
static unsigned tv_mix1(unsigned d, unsigned c, unsigned a) { unsigned k = 256 - a; return 0xFF000000u | (((c & 0xFF00FF) * a + (d & 0xFF00FF) * k) >> 8 & 0xFF00FF) | (((c >> 8 & 0xFF) * a + (d >> 8 & 0xFF) * k) & 0xFF00); }
static unsigned tv_al(int a) { return a <= 0 ? 0 : a >= 255 ? 256 : (unsigned)(a + (a >> 7)); }
static struct { unsigned* s; int p, w, h; } g_tvs;           /* the surface of this frame */
static int tv_surf(void) { g_tvs.s = ui_surface(&g_tvs.p, &g_tvs.w, &g_tvs.h); return g_tvs.s != 0; }
static void tv_span(int y, int x0, int x1, unsigned c, unsigned a) { if (y < 0 || y >= g_tvs.h || !a) return; if (x0 < 0) x0 = 0; if (x1 > g_tvs.w) x1 = g_tvs.w; unsigned* d = g_tvs.s + y * g_tvs.p; if (a >= 256) { c |= 0xFF000000u; for (int x = x0; x < x1; x++) d[x] = c; } else for (int x = x0; x < x1; x++) d[x] = tv_mix1(d[x], c, a); }
/* a span with soft ends */
static void tv_spanf(int y, double x0, double x1, unsigned c, int al) { if (x1 <= x0 || y < 0 || y >= g_tvs.h) return; int a = (int)ceil(x0), b = (int)floor(x1); if (b < a) { tv_span(y, b, b + 1, c, tv_al((int)(al * (x1 - x0)))); return; } if (a > x0) tv_span(y, a - 1, a, c, tv_al((int)(al * (a - x0)))); tv_span(y, a, b, c, tv_al(al)); if (x1 > b) tv_span(y, b, b + 1, c, tv_al((int)(al * (x1 - b)))); }
void tv_rect(int x, int y, int w, int h, unsigned col, int alpha) { if (alpha <= 0 || !tv_surf()) return; unsigned a = tv_al(alpha); for (int j = 0; j < h; j++) tv_span(y + j, x, x + w, col, a); }
void tv_grad(int x, int y, int w, int h, unsigned t, unsigned b, int a0, int a1) { if (!tv_surf() || h < 1) return; for (int j = 0; j < h; j++) { int k = h > 1 ? j * 100 / (h - 1) : 0; tv_span(y + j, x, x + w, ui_mix(t, b, k), tv_al(a0 + (a1 - a0) * j / h)); } }
void tv_slant(int x, int y, int w, int h, int lean, unsigned col, int alpha) { if (alpha <= 0 || h < 1 || !tv_surf()) return; for (int j = 0; j < h; j++) { double k = lean * (h - 1 - j) / (double)h; tv_spanf(y + j, x + k, x + w + k, col, alpha); } }
static int tv_font(int f, int* z) { (void)z; return f == TV_BIG ? PF_HEAD : f == TV_BOLD ? PF_BOLD : PF_REG; }
/* Large letters: the game keeps every letter of every size it was asked for, and its letter store is made for small ones. So nothing larger than TV_BIGZ is asked from it: such a text is written once at that size into a mask of our own
   and the mask is drawn larger with its edges made sharp again. The same mask is used for a text that runs over the edge of the window. */
#define TV_BIGZ 96
#define TV_MW 2048
#define TV_MH 144
typedef struct { int font, size, w, used; WCHAR t[PC_TX]; unsigned char* a; } tvm_t;
static tvm_t g_tvm[24]; static int g_tvm_t; static unsigned* g_tv_mb;
static int tv_tw(int f, int z, const WCHAR* t) { return z <= TV_BIGZ ? pcd_tw(f, z, t) : (int)((double)pcd_tw(f, TV_BIGZ, t) * z / TV_BIGZ + .5); }
static void tv_masks_drop(void) { for (int i = 0; i < 24; i++) free(g_tvm[i].a); memset(g_tvm, 0, sizeof g_tvm); free(g_tv_mb); g_tv_mb = 0; }
static tvm_t* tv_mask(int f, int z, const WCHAR* t) {
    int n = 0; while (t[n]) n++; tvm_t* q = g_tvm; for (int i = 0; i < 24; i++) { tvm_t* m = &g_tvm[i]; if (m->a && m->font == f && m->size == z && !memcmp(m->t, t, (n + 1) * sizeof *t)) { m->used = ++g_tvm_t; return m; } if (m->used < q->used) q = m; }
    int w = pcd_tw(f, z, t) + 16; if (w > TV_MW) w = TV_MW; if (!g_tv_mb && !(g_tv_mb = malloc(TV_MW * TV_MH * 4))) return 0; if (!((void**)VA(0xFD8B50))[f]) return 0; for (int i = 0; i < TV_MW * TV_MH; i++) g_tv_mb[i] = 0xFF000000u;
    static struct { int ref, len; WCHAR t[PC_TX + 2]; } b; memcpy(b.t, t, n * sizeof *t); b.t[n] = 0; b.ref = 0x100000; b.len = n << 8 | 1; void* str = &b.len; int e = f == PF_HEAD && !g_pcd_head ? z * 3 / 4 : z, v[8] = { (int)g_tv_mb, TV_MW, TV_MW, TV_MH, 0, 0, TV_MW, TV_MH }, a[8] = { 8, 104, 0x80, e, ui_pack(0xFFFFFF), (int)&str, 0, 0 }; su_call(VA(0xC717F0), f, (int)v, 8, a);
    free(q->a); q->a = malloc(w * TV_MH); if (!q->a) { memset(q, 0, sizeof *q); return 0; } for (int y = 0; y < TV_MH; y++) for (int x = 0; x < w; x++) { int c = (int)(g_tv_mb[y * TV_MW + x] >> 8 & 255); q->a[y * w + x] = (unsigned char)(c > 248 ? 255 : c); } q->font = f; q->size = z; q->w = w; memcpy(q->t, t, (n + 1) * sizeof *t); q->used = ++g_tvm_t; return q; }
static void tv_puts(int f, int size, int x, int y, unsigned col, int alpha, const WCHAR* t) {
    int z = size > TV_BIGZ ? TV_BIGZ : size; tvm_t* m = tv_mask(f, z, t); if (!m) return; double k = (double)size / z; int x0 = (int)(x - 8 * k), x1 = (int)(x + (m->w - 8) * k), y0 = (int)(y - 104 * k), y1 = (int)(y + (TV_MH - 104) * k), st = (int)(65536 / k), gain = (int)(256 * k); unsigned A = tv_al(alpha);
    for (int j = y0 < 0 ? 0 : y0; j < y1 && j < g_tvs.h; j++) { int v = (int)((long long)(j - y0) * st + st / 2 - 32768); if (v < 0) v = 0; int r = v >> 16, fy = v >> 8 & 255; if (r >= TV_MH - 1) break; const unsigned char *a = m->a + r * m->w, *b = a + m->w; unsigned* d = g_tvs.s + j * g_tvs.p;
        for (int i = x0 < 0 ? 0 : x0; i < x1 && i < g_tvs.w; i++) { int u = (int)((long long)(i - x0) * st + st / 2 - 32768); if (u < 0) u = 0; int c = u >> 16, fx = u >> 8 & 255; if (c >= m->w - 1) break; int q = a[c] | a[c + 1] | b[c] | b[c + 1]; if (!q) continue; q = ((a[c] * (256 - fx) + a[c + 1] * fx) * (256 - fy) + (b[c] * (256 - fx) + b[c + 1] * fx) * fy) >> 16; if (gain > 256) { q = 128 + (q - 128) * gain / 256; if (q <= 0) continue; if (q > 255) q = 255; } d[i] = tv_mix1(d[i], col, tv_al(q) * A >> 8); } } }
/* text laid over the picture: letters are drawn by the game's font code, then mixed back by alpha */
static unsigned* g_tv_scr; static int g_tv_scrn;
static void tv_put(int font, int size, int x, int y, unsigned col, int alpha, const WCHAR* t, int w) {
    if (alpha <= 0 || !*t || x > g_tvs.w || x + w < 0) return; if (size > TV_BIGZ || x < 3 || x + w + 5 > g_tvs.w || y - size < 0 || y + size * 2 / 5 >= g_tvs.h) { tv_puts(font, size, x, y, col, alpha, t); return; } if (alpha >= 255) { pcd_put(font, size, x, y, col, t); return; }
    int x0 = x - 3, x1 = x + w + 5, y0 = y - size, y1 = y + size * 2 / 5; int n = (x1 - x0) * (y1 - y0), W = x1 - x0; if (n > g_tv_scrn) { unsigned* q = realloc(g_tv_scr, n * 4); if (!q) return; g_tv_scr = q; g_tv_scrn = n; }
    for (int j = y0; j < y1; j++) memcpy(g_tv_scr + (j - y0) * W, g_tvs.s + j * g_tvs.p + x0, W * 4); pcd_put(font, size, x, y, col, t); unsigned a = tv_al(alpha);
    for (int j = y0; j < y1; j++) { unsigned *d = g_tvs.s + j * g_tvs.p + x0, *o = g_tv_scr + (j - y0) * W; for (int i = 0; i < W; i++) if (d[i] != o[i]) d[i] = tv_mix1(o[i], d[i], a); } }
int tv_textw(int f, int size, const char* s) { WCHAR t[PC_TX]; tv_wide(s, t, PC_TX); int z = size; return tv_tw(tv_font(f, &z), z, t); }
int tv_text(int f, int size, int x, int y, unsigned col, int alpha, int al, int max, const char* s) {
    if (!s || !*s || !tv_surf()) return 0; WCHAR t[PC_TX + 4]; tv_wide(s, t, PC_TX); int n = 0, z = size; while (t[n]) n++; f = tv_font(f, &z); int w = tv_tw(f, z, t);
    if (max > 0 && w > max) { int lo = size * 6 / 10, q; if (lo < 11) lo = size < 11 ? size : 11; q = (int)((double)z * max / w); z = q < lo ? lo : q; w = tv_tw(f, z, t); while (w > max && z > lo) w = tv_tw(f, --z, t); while (w > max && n > 1) { n--; while (n > 1 && t[n - 1] == ' ') n--; t[n] = '.'; t[n + 1] = '.'; t[n + 2] = 0; w = tv_tw(f, z, t); } }
    tv_put(f, z, al == TV_MID ? x - w / 2 : al == TV_RIGHT ? x - w : x, y, col, alpha, t, w); return w; }
/* lines of at most w; show = how many letters are already spoken (-1 all). Returns the number of lines */
static int tv_flow(int f, int size, int x, int y, int w, int lh, int maxl, unsigned col, int alpha, int al, const char* s, int show) {
    WCHAR t[720]; if (!s || !tv_surf()) return 0; tv_wide(s, t, 720); int z = size, i = 0, line = 0; f = tv_font(f, &z);
    while (t[i] && line < maxl) { int e = i, last = -1; WCHAR b[PC_TX + 4]; int n = 0; while (t[e] && n < PC_TX - 2) { b[n++] = t[e++]; if (t[e] == ' ' || !t[e]) { b[n] = 0; if (pcd_tw(f, z, b) > w && last > i) break; last = e; } }
        if (last <= i) last = e; n = last - i; memcpy(b, t + i, n * sizeof *b); b[n] = 0; if (line == maxl - 1 && t[last]) { while (n > 1 && pcd_tw(f, z, b) > w - size) b[--n] = 0; b[n] = '.'; b[n + 1] = '.'; b[n + 2] = 0; }
        if (alpha > 0) { int tw = al ? pcd_tw(f, z, b) : w; if (show >= 0 && i + n > show) { n = show - i; if (n < 0) n = 0; b[n] = 0; } if (n) tv_put(f, z, al == TV_MID ? x + (w - tw) / 2 : al == TV_RIGHT ? x + w - tw : x, y + line * lh, col, alpha, b, alpha < 255 ? pcd_tw(f, z, b) : w); }
        line++; i = last; while (t[i] == ' ') i++; }
    return line; }
int tv_wrap(int f, int size, int x, int y, int w, int lh, int maxl, unsigned col, int alpha, int al, const char* s) { return tv_flow(f, size, x, y, w, lh, maxl, col, alpha, al, s, -1); }

/* pictures: kept large, with halves of it, and drawn in any size (so a slow zoom stays smooth) */
typedef struct { int key, used; short lv; pcim_t m[5]; } tvp_t;
static tvp_t g_tvp[96]; static int g_ntvp, g_tvp_t;
static void tv_pics_drop(void) { tv_masks_drop(); for (int i = 0; i < g_ntvp; i++) for (int k = 0; k < 5; k++) free(g_tvp[i].m[k].px); memset(g_tvp, 0, sizeof g_tvp); g_ntvp = 0; }
static tvp_t* tv_pic(int key) { for (int i = 0; i < g_ntvp; i++) if (g_tvp[i].key == key) { g_tvp[i].used = ++g_tvp_t; return &g_tvp[i]; }
    tvp_t* q; if (g_ntvp < 96) q = &g_tvp[g_ntvp++]; else { q = g_tvp; for (int i = 1; i < 96; i++) if (g_tvp[i].used < q->used) q = &g_tvp[i]; for (int k = 0; k < 5; k++) free(q->m[k].px); } memset(q, 0, sizeof *q); q->key = key; q->used = ++g_tvp_t; q->lv = -1; return q; }
static void tv_halves(tvp_t* q) { q->lv = 0; if (!q->m[0].px) return; for (int k = 1; k < 5; k++) { pcim_t* a = &q->m[k - 1]; if (a->w < 24 || a->h < 24) break; pcd_scale(a->px, a->w, a->h, &q->m[k], a->w / 2, a->h / 2); if (!q->m[k].px) break; q->lv = (short)k; } }
/* the picture in the box x, y, w, h, stretched; m 0..256 */
static void tv_blit(const tvp_t* q, double x, double y, double w, double h, int alpha) {
    if (!q || !q->m[0].px || alpha <= 0 || w < 1 || h < 1 || !tv_surf()) return; const pcim_t* m = &q->m[0]; for (int k = 1; k <= q->lv && q->m[k].w >= w && q->m[k].h >= h * .75; k++) m = &q->m[k];
    int x0 = (int)floor(x + .5), y0 = (int)floor(y + .5), x1 = (int)floor(x + w + .5), y1 = (int)floor(y + h + .5); unsigned A = tv_al(alpha); if (x1 <= x0 || y1 <= y0) return; int sx = (int)(((double)m->w * 65536) / (x1 - x0)), sy = (int)(((double)m->h * 65536) / (y1 - y0)), exact = x1 - x0 == m->w && y1 - y0 == m->h;
    for (int j = y0 < 0 ? 0 : y0; j < y1 && j < g_tvs.h; j++) { int v = (j - y0) * sy + sy / 2 - 32768; if (v < 0) v = 0; int r = v >> 16, fy = v >> 8 & 255, r2; if (r >= m->h - 1) { r = m->h - 1; fy = 0; } r2 = fy ? r + 1 : r; const unsigned *a = m->px + r * m->w, *b = m->px + r2 * m->w; unsigned* d = g_tvs.s + j * g_tvs.p;
        for (int i = x0 < 0 ? 0 : x0; i < x1 && i < g_tvs.w; i++) { unsigned al, R, G, B; if (exact) { unsigned c = m->px[(j - y0) * m->w + i - x0]; al = c >> 24; R = c >> 16 & 255; G = c >> 8 & 255; B = c & 255; }
            else { int u = (i - x0) * sx + sx / 2 - 32768; if (u < 0) u = 0; int c = u >> 16, fx = u >> 8 & 255; if (c >= m->w - 1) { c = m->w - 1; fx = 0; } int c2 = fx ? c + 1 : c; unsigned p[4] = { a[c], a[c2], b[c], b[c2] }, k[4] = { (unsigned)(256 - fx) * (256 - fy) >> 8, (unsigned)fx * (256 - fy) >> 8, (unsigned)(256 - fx) * fy >> 8, (unsigned)fx * fy >> 8 }; al = R = G = B = 0; unsigned s = 0;
                for (int z = 0; z < 4; z++) { unsigned e = (p[z] >> 24) * k[z]; s += e; R += (p[z] >> 16 & 255) * e; G += (p[z] >> 8 & 255) * e; B += (p[z] & 255) * e; } if (s < 128) continue; R /= s; G /= s; B /= s; al = s >> 8; }
            if (!al) continue; al = tv_al((int)al) * A >> 8; d[i] = tv_mix1(d[i], R << 16 | G << 8 | B, al); } } }
static void tv_fit(const tvp_t* q, double x, double y, double w, double h, int foot, int alpha) { if (!q || !q->m[0].px) return; double k = w / q->m[0].w < h / q->m[0].h ? w / q->m[0].w : h / q->m[0].h, W = q->m[0].w * k, H = q->m[0].h * k; tv_blit(q, x + (w - W) / 2, foot ? y + h - H : y + (h - H) / 2, W, H, alpha); }

void tv_colours(int cid, unsigned* a, unsigned* b, unsigned* ink) {
    unsigned x = 0x2F6C9E, y = 0xD8E2EC; unsigned char* c = tv_team(cid); if (c) { x = y = 0; ui_club_colour(c, &x, &y); } unsigned p = x, q = y;
    if (ui_ratio(x, 0x0C1015) < 1.7) { if (ui_ratio(y, 0x0C1015) >= 1.7 && ui_sat(y) >= 60) { p = y; q = x; } else p = ui_mix(x, 0x7F93A8, 45); } else if (ui_sat(x) < 40 && ui_strong(y)) { p = y; q = x; }
    if (ui_ratio(p, q) < 1.35) q = ui_ratio(p, 0xFFFFFF) > 2 ? 0xF3F5F7 : 0x15202B; if (a) *a = p; if (b) *b = q; if (ink) *ink = ui_ratio(p, 0xFFFFFF) >= 3.0 ? 0xFFFFFF : 0x101418; }
static void tv_disc(double cx, double cy, double rx, double ry, unsigned c, int al) { if (rx <= 0 || ry <= 0) return; for (int y = (int)floor(cy - ry); y <= cy + ry; y++) { double d = (y + .5 - cy) / ry, k = 1 - d * d; if (k <= 0) continue; k = rx * sqrt(k); tv_spanf(y, cx - k, cx + k, c, al); } }
void tv_logo(int cid, int size, int x, int y, int alpha) {
    if (alpha <= 0 || size < 4 || !tv_surf()) return; unsigned char* c = tv_team(cid); tvp_t* q = tv_pic(0x40000000 | (cid & 0xFFFFFF));
    if (q->lv < 0) { if (c) { pcd_logo(c, &q->m[0], 320, 320); if (!q->m[0].px) nth_flag(cid, &q->m[0], 320); un_edge((ui_im_t*)&q->m[0], 4); } tv_halves(q); }
    if (q->m[0].px) { tv_fit(q, x, y, size, size, 0, alpha); return; }
    unsigned a, b, k; tv_colours(cid, &a, &b, &k); double r = size * .46; tv_disc(x + size / 2.0, y + size / 2.0, r, r, a, alpha); tv_disc(x + size / 2.0, y + size / 2.0, r * .88, r * .88, ui_mix(a, 0x000000, 25), alpha); char t[8] = "NHL"; if (c) { WCHAR w[PC_TX] = { 0 }; pcd_str(c + 0x248, w, PC_TX); w[1] = 0; tv_utf8(w, t, sizeof t); } tv_text(TV_BIG, c ? size * 6 / 10 : size * 3 / 10, x + size / 2, y + size / 2 + (c ? size * 21 / 100 : size / 10), 0xFFFFFF, alpha, TV_MID, size, t); }
/* nobody's face: head, neck and shoulders */
static void tv_shape(int x, int y, int w, int h, unsigned c, int al) { double cx = x + w / 2.0, u = (h < w * 1.2 ? h : w * 1.2) / 100.0, b = y + h; if (!tv_surf()) return; for (int j = 0; j < 38 * u; j++) { double k = 1 - j / (38 * u), s = 44 * u * pow(1 - k * k * k, .38); if (s < 10 * u) s = 10 * u; tv_spanf((int)(b - 38 * u) + j, cx - s, cx + s, c, al); } tv_disc(cx, b - 57 * u, 17 * u, 22 * u, c, al); }
void tv_face(int pid, int x, int y, int w, int h, int alpha) {
    if (alpha <= 0 || w < 4 || h < 4 || !tv_surf()) return; unsigned char* P = tv_man(pid); if (!P) { tv_shape(x, y, w, h, 0x3A4857, alpha); return; }
    tvp_t* q = tv_pic(pid & 0xFFFFFF); if (q->lv < 0) { unsigned char* pd = *(unsigned char**)(P + 0x24); if (pd && readable(pd, 0x30)) pcd_photo(P, &q->m[0], 480, 480, pd[0x1F] >= 15); else { void* s = 0; ((void (__fastcall*)(unsigned char*, void**))VA(0x576950))(P, &s); pcd_load(&s, &q->m[0], 480, 480); su_call(VA(0x41E6D0), (int)&s, 0, 0, 0); } tv_halves(q); }
    if (q->m[0].px) tv_fit(q, x, y, w, h, 1, alpha); else tv_shape(x, y, w, h, 0x3A4857, alpha); }

void tv_glow(int cx, int cy, int rx, int ry, unsigned c, int alpha) {
    if (alpha <= 0 || rx < 1 || ry < 1 || !tv_surf()) return; for (int y = cy - ry; y <= cy + ry; y++) { if (y < 0 || y >= g_tvs.h) continue; int dy = (y - cy) * 256 / ry, dd = dy * dy; unsigned* d = g_tvs.s + y * g_tvs.p; int k = (int)(rx * sqrt(1 - dd / 65536.0)), a = cx - k, b = cx + k; if (a < 0) a = 0; if (b >= g_tvs.w) b = g_tvs.w - 1;
        for (int x = a; x <= b; x++) { int dx = (x - cx) * 256 / rx, q = dx * dx + dd; if (q >= 65536) continue; int f = 256 - (q >> 8); f = f * f >> 8; d[x] = tv_mix1(d[x], c, (unsigned)(f * alpha) >> 8); } } }
void tv_beam(int x, int y, int h, int half, unsigned c, int alpha) {
    if (alpha <= 0 || h < 1 || !tv_surf()) return; for (int j = 0; j < h; j++) { int Y = y + j; if (Y < 0 || Y >= g_tvs.h) continue; double r = half * (.12 + .88 * j / h); int al = (int)(alpha * (1 - .75 * j / h)), a = (int)(x - r), b = (int)(x + r); if (a < 0) a = 0; if (b >= g_tvs.w) b = g_tvs.w - 1; int inv = (int)(65536 / r); unsigned* d = g_tvs.s + Y * g_tvs.p; for (int i = a; i <= b; i++) { int k = 256 - ((i > x ? i - x : x - i) * inv >> 8); if (k > 0) d[i] = tv_mix1(d[i], c, (unsigned)(k * al) >> 8); } } }
static unsigned tv_hash(unsigned i, unsigned j) { unsigned h = i * 2654435761u ^ (j + 77) * 40503u * 65537u; h ^= h >> 15; h *= 2246822519u; return h ^ h >> 13; }
void tv_confetti(int x, int y, int w, int h, int ms, unsigned a, unsigned b) {
    if (ms <= 0 || !tv_surf()) return; int N = 60 + w / 12; if (N > 220) N = 220; for (int i = 0; i < N; i++) { unsigned r = tv_hash(i, 1), r2 = tv_hash(i, 2), r3 = tv_hash(i, 3); int per = 2600 + (int)(r3 % 1800), t = ms - (int)(r2 % 1500); if (t < 0) continue; int round = t / per; if (t - t % per > 6000) continue; if (round) r = tv_hash(i, 10 + round); double u = (double)(t % per) / per, X = x + (r % 10000) / 10000.0 * w + sin(u * 9 + i) * 14, Y = y - 12 + u * (h + 24); double sp = cos(t / 130.0 + i); int bw = 4 + (int)(r3 % 5), W = (int)(bw * fabs(sp)) + 1, H = 3 + (int)(r2 % 5), al = u > .85 ? (int)(255 * (1 - u) / .15) : 235; if (Y < y || Y + H > y + h || X < x || X + W > x + w) continue; unsigned c = i % 5 == 4 ? 0xF4C430 : i & 1 ? a : b; if (sp < 0) c = ui_mix(c, 0, 25); for (int j = 0; j < H; j++) tv_span((int)Y + j, (int)X, (int)X + W, c, tv_al(al)); } }
void tv_dust(int x, int y, int w, int h, int ms, int alpha) { if (alpha <= 0 || !tv_surf()) return; for (int i = 0; i < 46; i++) { unsigned r = tv_hash(i, 5), r2 = tv_hash(i, 6); double t = ms / (9000.0 + r2 % 9000) + (r2 % 1000) / 1000.0; t -= floor(t); double X = x + (r % 10000) / 10000.0 * w + 22 * sin(ms / 2400.0 + i), Y = y + h * (1 - t), R = 1 + (r2 >> 8) % 3 * .7; if (X < x + 3 || X > x + w - 3) continue; tv_disc(X, Y, R, R, 0xDCEBFA, (int)(alpha * sin(t * 3.1416) * (.35 + .65 * fabs(sin(ms / 900.0 + i))))); } }

/* what stands in the box now is taken and drawn again, narrower round its middle (a card that turns) */
static void tv_squeeze(const unsigned* under, int x, int y, int w, int h, double k) {
    if (k >= .995) return; if (k < 0) k = 0; unsigned* c = malloc(w * h * 4 + 4); if (!c) return; for (int j = 0; j < h; j++) if (y + j >= 0 && y + j < g_tvs.h) { unsigned* d = g_tvs.s + (y + j) * g_tvs.p; for (int i = 0; i < w; i++) c[j * w + i] = x + i >= 0 && x + i < g_tvs.w ? d[x + i] : 0; }
    double W = w * k; int a = (int)((w - W) / 2), b = (int)((w + W) / 2); for (int j = 0; j < h; j++) if (y + j >= 0 && y + j < g_tvs.h) { unsigned* d = g_tvs.s + (y + j) * g_tvs.p; for (int i = 0; i < w; i++) { if (x + i < 0 || x + i >= g_tvs.w) continue; unsigned v = under[j * w + i]; if (i >= a && i < b && b > a) { v = c[j * w + (int)((i - a) * (double)w / (b - a))]; v = tv_mix1(v, 0x000000, (unsigned)(110 * (1 - k))); } d[x + i] = v; } } free(c); }
static unsigned* tv_grab(int x, int y, int w, int h) { unsigned* u = malloc(w * h * 4 + 4); if (!u || !tv_surf()) { free(u); return 0; } for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) u[j * w + i] = y + j >= 0 && y + j < g_tvs.h && x + i >= 0 && x + i < g_tvs.w ? g_tvs.s[(y + j) * g_tvs.p + x + i] : 0; return u; }
static void tv_edge(int x, int y, int w, int h, int t, unsigned c, int al) { tv_rect(x, y, w, t, c, al); tv_rect(x, y + h - t, w, t, c, al); tv_rect(x, y + t, t, h - 2 * t, c, al); tv_rect(x + w - t, y + t, t, h - 2 * t, c, al); }
void tv_back(const tv_ctx_t* c, int cid, int x, int y, int w, int h, const char* mid) {
    (void)c; if (!tv_surf()) return; unsigned a, b, k; tv_colours(cid, &a, &b, &k); tv_grad(x, y, w, h, ui_mix(a, 0xFFFFFF, 8), ui_mix(a, 0x000000, 45), 255, 255); int t = w / 60 + 1; tv_edge(x + 3 * t, y + 3 * t, w - 6 * t, h - 6 * t, t, ui_mix(a, k, 45), 200);
    int z = (w < h ? w : h) * 6 / 10; if (cid >= 0) tv_logo(cid, z, x + (w - z) / 2, y + (h - z) / 2, 255); else if (mid && *mid) tv_text(TV_BIG, h * 5 / 10 < w * 6 / 10 ? h * 5 / 10 : w * 6 / 10, x + w / 2, y + h / 2 + h * 17 / 100, k, 235, TV_MID, w - 10 * t, mid); }
static char g_tv_name[120]; void tv_card_name(const char* n) { snprintf(g_tv_name, sizeof g_tv_name, "%s", n ? n : ""); }
void tv_card(const tv_ctx_t* c, int pid, int cid, int x, int y, int w, int h, int ms, int fl, const char* kick, const char* sub) {
    char own[120]; memcpy(own, g_tv_name, sizeof own); g_tv_name[0] = 0; if (ms <= 0 || w < 40 || h < 60 || !tv_surf()) return; unsigned a, b, k; tv_colours(cid, &a, &b, &k); double e = tv_ease(ms, 0, 480, TV_OUT); if (!(fl & TV_C_FLIP)) y += (int)((1 - e) * h * .12); int al = fl & TV_C_FLIP ? 255 : (int)(255 * e); double turn = 1; unsigned* under = 0; int back = 0;
    if ((fl & TV_C_FLIP) && ms < 700) { double t = ms / 700.0; turn = fabs(cos(t * 3.14159265)); back = t < .5; under = tv_grab(x, y, w, h); }
    if (back) tv_back(c, cid, x, y, w, h, "?");
    else { int np = h * 27 / 100, z; tv_grad(x, y, w, h - np, ui_mix(a, 0x0B0F14, 25), 0x10161D, al, al); z = (h - np) * 95 / 100; if (cid >= 0) tv_logo(cid, z, x + w - z * 3 / 4, y + (h - np - z) / 2, al * 26 / 255);
        for (int j = 0; j < h - np; j += 3) tv_span(y + j, x, x + w, 0xFFFFFF, tv_al(al * 4 / 255));
        int fw = w * 94 / 100, fh = (h - np) * 93 / 100; { int x0 = x, x1 = x + w; (void)x0; (void)x1; tv_face(pid, x + (w - fw) / 2, y + (h - np) - fh, fw, fh, al); }
        tv_rect(x, y + h - np, w, np, 0x0C1116, al); tv_rect(x, y + h - np, w, h / 90 + 2, a, al); int pad = w / 22 + 2, lz = fl & TV_C_LOGO && cid >= 0 ? np * 72 / 100 : 0; if (lz > w / 4) lz = w / 4; if (lz) tv_logo(cid, lz, x + w - pad - lz, y + h - np + (np - lz) / 2 + 2, al);
        int nz = np * 40 / 100, tw = w - 2 * pad - lz - (lz ? 6 : 0), has = sub && *sub; if (nz < 15) nz = 15; const char* nm = own[0] ? own : tv_person(pid, 0); if (!own[0] && tv_textw(TV_BIG, nz * 3 / 4, nm) > tw) nm = tv_person(pid, 1); /* no room: the last name, never a cut one */ tv_text(TV_BIG, nz, x + pad, y + h - np + np * (has ? 49 : 63) / 100, 0xFFFFFF, al, TV_LEFT, tw, *nm ? nm : "To be announced"); if (has) tv_text(TV_REG, nz * 58 / 100 < 12 ? 12 : nz * 58 / 100, x + pad, y + h - np + np * 82 / 100, 0xAEBAC6, al, TV_LEFT, tw, sub);
        if (kick && *kick) { int kz = h / 20 < 13 ? 13 : h / 20, kw = tv_textw(TV_BOLD, kz, kick) + kz; if (kw > w - 2 * pad) kw = w - 2 * pad; tv_rect(x, y + pad, kw + pad / 2, kz * 17 / 10, a, al); tv_text(TV_BOLD, kz, x + pad / 2 + 2, y + pad + kz * 12 / 10, k, al, TV_LEFT, kw - 4, kick); }
        if (fl & TV_C_WINNER) { int t = w / 90 + 2; tv_edge(x, y, w, h, t, 0xF4C430, al); int s = ms % 3200 - 700; if (s > 0 && s < 700) { double u = s / 700.0; int bx = (int)(x - w * .4 + u * w * 1.8); for (int j = 0; j < h; j++) { int q = bx - j / 3, q2 = q + w / 7; if (q < x) q = x; if (q2 > x + w) q2 = x + w; tv_span(y + j, q, q2, 0xFFFFFF, 44); } } }
        if (fl & TV_C_DIM) tv_rect(x, y, w, h, 0x0A0E13, 150); }
    if (under) { tv_squeeze(under, x, y, w, h, turn); free(under); } }
/* a sweater from the front (number and name as on the back): own lines, no club's real pattern */
void tv_jersey(int cid, const char* name, int num, int x, int y, int h, int alpha) {
    if (alpha <= 0 || h < 30 || !tv_surf()) return; unsigned a, b, k; tv_colours(cid, &a, &b, &k); double w = h * .98, cx = x + w / 2, u = h / 100.0;
    for (int j = 0; j < h; j++) { double v = j / u; double half = v < 6 ? 11 + v * 2.3 : v < 14 ? 24.8 + (v - 6) * .5 : 29 + (v - 14) * .03; unsigned c = a; if (v > 78 && v < 90) c = v < 80.5 || v > 87.5 ? k : b; double sh = 1 - fabs(v - 45) / 260; c = ui_mix(0x000000, c, (int)(100 * sh)); int Y = y + j; tv_spanf(Y, cx - half * u, cx + half * u, c, alpha);
        if (v > 5 && v < 72) { double t = (v - 5) / 67, in = v < 20 ? half - 1 : 30 + t * 4, out = 25 + 24 * pow(t < 1 ? t : 1, .55); if (v < 20) in = half - .5; unsigned s = a; if (v > 52 && v < 64) s = v < 54.5 || v > 61.5 ? k : b; s = ui_mix(0, s, 88); if (out > in) { tv_spanf(Y, cx - out * u, cx - in * u, s, alpha); tv_spanf(Y, cx + in * u, cx + out * u, s, alpha); } }
        if (v < 7) { double q = 9 * sqrt(1 - v * v / 49); tv_spanf(Y, cx - q * u, cx + q * u, 0x0C1116, alpha); } else if (v < 9.5) { double q = 6 * (1 - (v - 7) / 2.5); tv_spanf(Y, cx - q * u, cx + q * u, b, alpha); } }
    if (name && *name) tv_text(TV_BIG, (int)(11 * u), (int)cx, y + (int)(27 * u), k, alpha, TV_MID, (int)(48 * u), name); if (num >= 0) { char t[8]; snprintf(t, sizeof t, "%d", num); tv_text(TV_BIG, (int)(52 * u), (int)cx, y + (int)(70 * u), k, alpha, TV_MID, (int)(54 * u), t); } }

/* ================= the hall ================= */
static unsigned* g_tv_hall; static int g_tv_hw, g_tv_hh;
/* a dark rink seen from the stands, drawn once for each window size: light under the roof, people, boards, ice with its lines */
static void tv_hall(int w, int h) {
    if (g_tv_hall && g_tv_hw == w && g_tv_hh == h) return; free(g_tv_hall); g_tv_hall = malloc(w * h * 4); g_tv_hw = w; g_tv_hh = h; if (!g_tv_hall) return; int hz = h * 60 / 100, bd = h * 66 / 100;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { double nx = (x - w / 2.0) / w, r, g, b; if (y < hz) { double t = (double)y / hz, m = exp(-nx * nx * 5); r = 7 + 9 * t * m; g = 11 + 14 * t * m; b = 18 + 24 * t * m; unsigned q = tv_hash(x / 5 + ((y / 7) & 1) * 3, y / 7); if (t > .42 && (q & 255) < 26 + 90 * (t - .42)) { double l = (q >> 8 & 63) * .28 * (t - .2) * (.4 + .6 * m); r += l; g += l * .95; b += l; } }
        else if (y < bd) { double t = (double)(y - hz) / (bd - hz); r = 30 + 26 * t; g = 37 + 28 * t; b = 46 + 31 * t; if (t < .16) { r += 50; g += 56; b += 60; } }
        else { double t = (double)(y - bd) / (h - bd), d = 1 / (.32 + t), X = nx * d * 2.1, l = exp(-nx * nx * 3.2) * (1 - .55 * t); r = 26 + 44 * l; g = 34 + 52 * l; b = 45 + 62 * l; double c = fabs(X), px = .0045 * d; if (c < .012 + px) { r = r * .45 + 70 * l + 20; g *= .4; b *= .42; } else if (fabs(c - .52) < .014 + px) { r *= .35; g *= .5; b = b * .7 + 60 * l + 14; } double Y = (t - .42) * 1.3, R = sqrt(X * X + Y * Y * d * d * 1.5); if (fabs(R - .3) < .007 + px) { r *= .5; g *= .6; b = b * .8 + 34 * l; } int n = (int)(tv_hash(x + y / 3, y / 2) & 7) - 3; r += n * .5; g += n * .5; b += n * .5; }
        int e = (int)(tv_hash(x, y) & 1); int R_ = (int)r + e, G_ = (int)g + e, B_ = (int)b + e; g_tv_hall[y * w + x] = 0xFF000000u | (unsigned)(R_ > 255 ? 255 : R_ < 0 ? 0 : R_) << 16 | (unsigned)(G_ > 255 ? 255 : G_ < 0 ? 0 : G_) << 8 | (unsigned)(B_ > 255 ? 255 : B_ < 0 ? 0 : B_); } }

/* ================= running ================= */
enum { TZV_NONE = -1, TZV_SKIP, TZV_NEXT, TZV_PAUSE, TZV_SPEED, TZV_N };
typedef struct { int x0, y0, x1, y1; } tvz_t;
static tvz_t g_tvz[TZV_N]; static int g_tvz_hot = -1;
static const double TV_SPD[3] = { .72, 1, 1.6 };
static int tv_letters(const char* t) { int n = 0; for (; *t; t++) n += (*t & 0xC0) != 0x80; return n; }
static int tv_typed(const char* t) { return tv_letters(t) * 24; }                         /* ms until a line is written out */
static int tv_linems(const tv_scene_t* s, int k) { return s->ln[k].wait_ms + 1000 + tv_letters(s->ln[k].text) * 50; }
static int tv_btn(int id, int x, int y, int w, int h, const char* t, int hot) { g_tvz[id].x0 = x; g_tvz[id].y0 = y; g_tvz[id].x1 = x + w - 1; g_tvz[id].y1 = y + h - 1; tv_rect(x, y, w, h, hot ? 0x3A4B5D : 0x1D2731, 255); tv_text(TV_BOLD, 14, x + w / 2, y + h / 2 + 5, 0xF3F5F7, 255, TV_MID, w - 8, t); return w; }
/* a host: head with a headset; the one who speaks stands in the light and has a moving level beside him */
static void tv_host(int x, int y, int w, int h, int on, unsigned c, int ms) { tv_grad(x, y, w, h, on ? ui_mix(c, 0x0C1116, 45) : 0x151C24, 0x0E1319, 255, 255); tv_shape(x + w / 12, y + h / 12, w * 10 / 12, h * 11 / 12, on ? 0xC9D5E0 : 0x46535F, 255); double u = h / 100.0, cx = x + w / 2.0, hy = y + h - 57 * (h * 11 / 12 < w ? h * 11 / 12 : w) / 100.0; (void)u; double r = (h * 11 / 12 < w ? h * 11 / 12 : w) / 100.0; unsigned d = on ? 0x1B2530 : 0x222C36; for (int j = -24; j < 2; j++) { double q = 1 - (j * j) / 576.0, o = 20 * r * sqrt(q > 0 ? q : 0); int Y = (int)(hy + j * r); tv_spanf(Y, cx - o, cx - o + 3.2 * r, d, 255); tv_spanf(Y, cx + o - 3.2 * r, cx + o, d, 255); } tv_disc(cx - 18.5 * r, hy + 1 * r, 4 * r, 7 * r, d, 255); tv_disc(cx + 18.5 * r, hy + 1 * r, 4 * r, 7 * r, d, 255); tv_disc(cx + 9 * r, hy + 15 * r, 4 * r, 1.8 * r, d, 255); if (on) for (int i = 0; i < 4; i++) { int q = (int)(h * (.06 + .16 * fabs(sin(ms / 95.0 + i * 1.9)))); tv_rect(x + w - 6 * (4 - i) - 3, y + h - 5 - q, 4, q, 0xF4C430, 255); } }
typedef struct { int scene, line, ms, ms_line, ms_show, fast, pause; } tv_state_t;
static void tv_frame(tv_show_t* s, tv_state_t* z, int w, int h) {
    tv_scene_t* q = &s->sc[z->scene]; tv_ctx_t c; memset(&c, 0, sizeof c); c.size = sizeof c; c.w = w; c.h = h; c.small = w < 1280 || h < 800; c.k = h / 1080.0; if (w / 1920.0 < c.k) c.k = w / 1920.0; if (c.k < .62) c.k = .62; if (c.k > 1.6) c.k = 1.6; c.ms_line = z->ms_line; c.ms_show = z->ms_show; c.nlines = q->n; c.fast = z->fast; c.mx = *(int*)VA(0xFD8ACC); c.my = *(int*)VA(0xFD8AC4); c.show = s;
    if (q->club >= 0) tv_colours(q->club, &c.c1, &c.c2, &c.ink); else { c.c1 = s->c1; c.c2 = s->c2; c.ink = ui_ratio(s->c1, 0xFFFFFF) >= 3 ? 0xFFFFFF : 0x101418; } if (!tv_surf()) return;
    int bar = 40, top = (int)(64 * c.k), low = q->flags & TV_F_NOLOWER ? 0 : (int)(150 * c.k) < 112 ? 112 : (int)(150 * c.k); if (top < 46) top = 46;
    if (g_tv_hall && !(q->flags & TV_F_BARE)) for (int y = 0; y < h; y++) memcpy(g_tvs.s + y * g_tvs.p, g_tv_hall + y * w, w * 4); else tv_grad(0, 0, w, h, 0x0A0E14, 0x161F2A, 255, 255);
    if (!(q->flags & TV_F_BARE)) { int by = h * 60 / 100, bh = h * 66 / 100 - by; tv_rect(0, by + bh * 30 / 100, w, bh * 34 / 100, c.c1, 90); double t = z->ms_show / 1000.0; for (int i = 0; i < 4; i++) tv_beam((int)(w * (.14 + .24 * i) + sin(t * .23 + i * 1.7) * w * .06), 0, h * 62 / 100, (int)(w * .1), i & 1 ? c.c1 : 0xBFD6EC, 20); }
    int sy = top + 8, sh = h - bar - low - sy - 8; if (q->draw) q->draw(&c, q, z->line, z->ms, 0, sy, w, sh);
    /* title at the top */
    if (!tv_surf()) return; int tz = top * 50 / 100, x = 16; tv_grad(0, 0, w, top, 0x070A0E, 0x0B1016, 240, 200); int tw = tv_textw(TV_BIG, tz, s->title); tv_slant(-20, 0, x + tw + 34, top - 4, 16, c.c1, 255); tv_rect(0, top - 4, w, 3, c.c1, 255); tv_text(TV_BIG, tz, x, top * 64 / 100, c.ink, 255, TV_LEFT, w / 2, s->title); int hx = x + tw + 44; if (hx < w * 6 / 10) { const char* hd = q->head[0] ? q->head : s->sub; tv_text(TV_BIG, tz * 82 / 100, hx, top * 62 / 100, 0xD6DFE8, 255, TV_LEFT, w - hx - 190, hd); } { int live = z->ms_show / 700 & 1; tv_disc(w - 92, top / 2.0 - 2, 5, 5, live ? 0xE23B32 : 0x7C2420, 255); tv_text(TV_BOLD, 14, w - 80, top / 2 + 3, 0xF3F5F7, 255, TV_LEFT, 60, "ON AIR"); }
    /* the hosts and what is said */
    int ly = h - bar - low; if (low) { static const char* const N[TV_WHO_N] = { "Host", "Analyst", "On Stage" }; int k = z->line, who = q->n ? q->ln[k].who : TV_HOST, m = q->n ? z->ms_line - q->ln[k].wait_ms : 0, hw = low * 80 / 100, typ = q->n ? tv_typed(q->ln[k].text) : 0, talk = q->n && m > 0 && m < typ + 250 && !z->pause; tv_grad(0, ly, w, low, 0x0D1218, 0x0A0E13, 236, 250); tv_rect(0, ly, w, 3, c.c1, 255); int px = 12; for (int i = 0; i < 2; i++) { tv_host(px, ly + 11, hw, low - 20, who == i && q->n && m > 0, c.c1, talk ? z->ms_show : 0); px += hw + 6; } px += 14;
        if (q->n && m > 0) { int nz = low * 14 / 100; if (nz < 14) nz = 14; double e = tv_ease(m, 0, 260, TV_OUT); int nw = tv_textw(TV_BOLD, nz, N[who]) + 24; tv_slant(px - (int)((1 - e) * 60), ly + 14, nw, nz * 16 / 10, 8, c.c1, (int)(255 * e)); tv_text(TV_BOLD, nz, px + 14, ly + 14 + nz * 12 / 10, c.ink, (int)(255 * e), TV_LEFT, 0, N[who]); int fz = (int)(32 * c.k); if (fz < 20) fz = 20; int y0 = ly + 14 + nz * 16 / 10 + fz + 4, room = h - bar - 8 - y0, lh = fz * 13 / 10, nl; while ((nl = tv_flow(TV_REG, fz, px, y0, w - px - 24, lh, 9, 0, 0, 0, q->ln[k].text, -1)) > 1 && (nl - 1) * lh > room && fz > 14) { fz--; lh = fz * 13 / 10; y0 = ly + 14 + nz * 16 / 10 + fz + 4; room = h - bar - 8 - y0; }
            tv_flow(TV_REG, fz, px, y0, w - px - 24, lh, 9, 0xF3F5F7, 255, TV_LEFT, q->ln[k].text, m >= typ ? -1 : m / 24); } }
    /* the bar */
    static const char* const SP[3] = { "Speed: Slow", "Speed: Normal", "Speed: Fast" }; int by = h - bar; tv_rect(0, by, w, bar, 0x080B0F, 255); int bx = w - 12, res = q->flags & TV_F_RESULT || z->scene == s->n - 1; bx -= 92; tv_btn(TZV_SKIP, bx, by + 6, 92, bar - 12, res ? "Close" : "Skip", g_tvz_hot == TZV_SKIP); bx -= 98; tv_btn(TZV_NEXT, bx, by + 6, 92, bar - 12, "Next", g_tvz_hot == TZV_NEXT); bx -= 98; tv_btn(TZV_PAUSE, bx, by + 6, 92, bar - 12, z->pause ? "Go On" : "Pause", g_tvz_hot == TZV_PAUSE); bx -= 138; tv_btn(TZV_SPEED, bx, by + 6, 132, bar - 12, SP[g_tv_speed], g_tvz_hot == TZV_SPEED);
    int nc = 0, cur = 0, last = -99999; for (int i = 0; i < s->n; i++) { if (s->sc[i].chapter != last) { last = s->sc[i].chapter; nc++; } if (i == z->scene) cur = nc - 1; } if (nc < 1) nc = 1; int pw = bx - 28, gap = nc > 24 ? 2 : 4, cw = (pw - gap * (nc - 1)) / nc; if (cw > 90) cw = 90; if (cw < 3) cw = 3; for (int i = 0; i < nc; i++) tv_rect(14 + i * (cw + gap), by + bar / 2 - 2, cw, 4, i < cur ? ui_mix(c.c1, 0x26313D, 35) : i == cur ? 0xF4C430 : 0x26313D, 255); }
/* the new picture comes in behind a slanted bar in the scene's colours */
static void tv_wipe(const unsigned* old, int w, int h, int ms, unsigned a, unsigned b) { double t = tv_ease(ms, 0, 560, TV_INOUT), lean = h * .22, bw = w * .11; double e = -lean - 2 * bw + t * (w + 2 * lean + 3 * bw); if (!tv_surf()) return; for (int y = 0; y < h; y++) { double k = e + lean * (h - y) / h; int x0 = (int)(k + 2 * bw); if (x0 < 0) x0 = 0; if (x0 < w) memcpy(g_tvs.s + y * g_tvs.p + x0, old + y * w + x0, (w - x0) * 4); tv_spanf(y, k, k + bw * 1.1, a, 255); tv_spanf(y, k + bw * 1.1, k + bw * 1.25, 0xF3F5F7, 255); tv_spanf(y, k + bw * 1.25, k + bw * 2, b, 255); } }
static void tv_soft(const unsigned* old, int w, int h, int ms) { unsigned a = tv_al(255 - ms * 255 / 220); if (!tv_surf()) return; for (int y = 0; y < h; y++) { unsigned* d = g_tvs.s + y * g_tvs.p; const unsigned* o = old + y * w; for (int x = 0; x < w; x++) if (d[x] != o[x]) d[x] = tv_mix1(d[x], o[x], a); } }

int tv_ready_look(void) { return g_tv_on && g_tv_up; }
int tv_ready(void) { int p, w, h; return g_tv_on && g_tv_up && !g_tv_run && !g_nth_run && !g_qo_run && !g_ed_run && pcd_alone() && evx_ready() && ui_surface(&p, &w, &h) && w >= 1000 && h >= 690; }
#ifndef TV_FRAME_DONE
#define TV_FRAME_DONE(z) ((void)0)
#endif
#ifndef TV_CLOCK
static double tv_clock(void) { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return a.QuadPart * 1000.0 / f.QuadPart; }
#define TV_CLOCK tv_clock
#endif
static void tv_go(tv_show_t* s, tv_state_t* z, int sc, int fast) { z->scene = sc; z->line = 0; z->ms = z->ms_line = 0; z->fast = fast; if (fast) { tv_scene_t* q = &s->sc[sc]; z->ms = q->min_ms > 12000 ? q->min_ms : 12000; z->line = q->n ? q->n - 1 : 0; z->ms_line = q->n ? tv_linems(q, z->line) : 0; } }
int tv_run(tv_show_t* s) {
    if (!s || s->n < 1 || !tv_ready()) return TV_REFUSED; int p, w, h; unsigned* sf = ui_surface(&p, &w, &h); unsigned *keep = malloc(w * h * 4), *old = malloc(w * h * 4); if (!keep || !old) { free(keep); free(old); return TV_REFUSED; }
    ui_unhover(); for (int y = 0; y < h; y++) memcpy(keep + y * w, sf + y * p, w * 4); memcpy(old, keep, w * h * 4); static int gen = -1; if (gen != g_fz_gen) { tv_pics_drop(); gen = g_fz_gen; } g_tv_run = g_nth_run = 1; g_ed_wheel = 0;      /* g_nth_run: the wheel does not reach the page underneath (ed_whl) */
    void** slot = (void**)VA(0xFD8B60); void* was = *slot; int washead = g_pcd_head; if (!g_ui_f_state && g_ui_ok) ui_font_make(); if (g_ui_f_state == 1) *slot = g_ui_f_new; g_pcd_head = g_ui_f_state == 1; *VA(0xFD80F6) = 0; *VA(0xFD8AC0) = 0; *(int*)VA(0xFD8AD4) = 0; tv_hall(w, h); g_tvz_hot = -1;
    int out = TV_SEEN, down = 0, press = -1, frames = 0, sp0 = g_tv_speed, wipe = 0; double t0 = TV_CLOCK(), last = t0, slow = 0; tv_state_t z; memset(&z, 0, sizeof z); int skipped = 0;
    for (;;) {
        int p2, w2, h2; unsigned* s2 = ui_surface(&p2, &w2, &h2); if (!s2 || w2 != w || h2 != h) { if (s2) { out = TV_CLOSED; break; } }
        double now = TV_CLOCK(), dt = now - last; last = now; if (dt < 0) dt = 0; if (dt > slow) slow = dt; if (dt > 60) dt = 60;      /* a picture from the disk must not swallow a move */
        double adv = z.pause ? 0 : dt * TV_SPD[g_tv_speed]; static double rest; rest += adv; int st = (int)rest; rest -= st; wipe += (int)(dt + .5); z.ms += st; z.ms_line += st; z.ms_show += st; tv_scene_t* q = &s->sc[z.scene]; int go = -1;
        /* by itself */
        if (!z.pause && !z.fast) { if (q->n && z.line < q->n - 1) { if (z.ms_line >= tv_linems(q, z.line)) { z.line++; z.ms_line = 0; } } else if ((!q->n || z.ms_line >= tv_linems(q, z.line) + q->hold_ms) && z.ms >= q->min_ms && (q->n || z.ms >= 2500) && !(q->flags & (TV_F_WAIT | TV_F_RESULT))) go = z.scene + 1; }
        if (s2) { tv_frame(s, &z, w, h); if (wipe < 560 && !(q->flags & TV_F_CUT)) { unsigned a = s->c1, b = s->c2, k; if (q->club >= 0) tv_colours(q->club, &a, &b, &k); tv_wipe(old, w, h, wipe, a, b); } else if (wipe < 220) tv_soft(old, w, h, wipe); TV_FRAME_DONE(&z); *VA(0xF7F9D2) = 1; su_call(VA(0xC646F0), 0, 0, 0, 0); frames++; }
        su_call(VA(0xC62A60), 0, 0, 0, 0); if (win_closing()) { out = TV_CLOSED; break; }
        int mx = *(int*)VA(0xFD8ACC), my = *(int*)VA(0xFD8AC4), hot = -1, act = -1; for (int i = 0; i < TZV_N; i++) if (mx >= g_tvz[i].x0 && mx <= g_tvz[i].x1 && my >= g_tvz[i].y0 && my <= g_tvz[i].y1) hot = i; g_tvz_hot = hot; g_ed_wheel = 0;
        int key = *(int*)VA(0xFD8AD4); if (key) *(int*)VA(0xFD8AD4) = 0; int ch = *VA(0xFD8AC0); if (ch) *VA(0xFD8AC0) = 0;
        if (*VA(0xFD80F6)) { if (!down) press = hot; down = 1; } else if (down) { down = 0; if (press == hot) act = hot < 0 ? 100 : hot; }
        if (ch == 0x1B) act = TZV_SKIP; else if (ch == ' ' || ch == 13) act = 100; else if (ch == 'p' || ch == 'P') act = TZV_PAUSE; else if (ch == 's' || ch == 'S') act = TZV_SPEED; else if (key == 0x27) act = TZV_NEXT; else if (key == 0x25) act = 101;
        if (act == TZV_PAUSE) z.pause = !z.pause; else if (act == TZV_SPEED) g_tv_speed = (g_tv_speed + 1) % 3;
        else if (act == 100) { z.pause = 0; if (q->n && z.ms_line < q->ln[z.line].wait_ms + tv_typed(q->ln[z.line].text)) z.ms_line = q->ln[z.line].wait_ms + tv_typed(q->ln[z.line].text); else if (q->n && z.line < q->n - 1) { z.line++; z.ms_line = 0; } else if (z.ms < q->min_ms) z.ms = q->min_ms; else go = z.scene + 1; }
        else if (act == TZV_NEXT) { go = z.scene + 1; while (go < s->n && s->sc[go].chapter == q->chapter) go++; z.pause = 0; }
        else if (act == 101) { go = z.scene; while (go > 0 && s->sc[go - 1].chapter == q->chapter) go--; if (go == z.scene && go > 0 && z.ms < 1500) { go--; while (go > 0 && s->sc[go - 1].chapter == s->sc[go].chapter) go--; } }
        else if (act == TZV_SKIP) { int r = -1; for (int i = z.scene + 1; i < s->n; i++) if (s->sc[i].flags & TV_F_RESULT) r = i; skipped |= !(q->flags & TV_F_RESULT) && z.scene < s->n - 1; if (r < 0 || (q->flags & TV_F_RESULT)) break; for (int y = 0; y < h; y++) memcpy(old + y * w, s2 ? s2 + y * p2 : old + y * w, w * 4); tv_go(s, &z, r, 1); wipe = 0; z.pause = 0; go = -1; }
        if (go >= 0) { if (go >= s->n) break; if (s2) for (int y = 0; y < h; y++) memcpy(old + y * w, s2 + y * p2, w * 4); tv_go(s, &z, go, 0); wipe = 0; }
        s->last_scene = z.scene; for (int g = 0; g < 8 && TV_CLOCK() - now < 14.5; g++) Sleep(1); }
    if (out == TV_SEEN && skipped) out = TV_SKIPPED; double all = TV_CLOCK() - t0; *VA(0xFD80F6) = 0; *slot = was; g_pcd_head = washead; { int w3, h3; unsigned* e = ui_surface(&p, &w3, &h3); if (e && w3 == w && h3 == h) { for (int y = 0; y < h; y++) memcpy(e + y * p, keep + y * w, w * 4); *VA(0xF7F9D2) = 1; } } free(keep); free(old); g_tv_run = g_nth_run = 0;
    if (g_tv_speed != sp0 && g_ini[0]) { char b[8]; snprintf(b, sizeof b, "%d", g_tv_speed); WritePrivateProfileStringA("broadcast", "speed", b, g_ini); }
    TV_LOG("%s, %s: %s at scene %d of %d, %dx%d, %.0f s, %.0f pictures a second, slowest %.0f ms\n", s->title, s->sub, out == TV_SEEN ? "seen" : out == TV_SKIPPED ? "skipped" : "closed", s->last_scene + 1, s->n, w, h, all / 1000, all > 0 ? frames * 1000 / all : 0, slow); return out; }

/* ================= offers ================= */
static struct { char label[40]; tv_open_fn open; int val, last, gen; } g_tvo[TV_O_N]; static void *g_tv_click0, *g_tv_menu0, *g_tv_world0;
void tv_offer(int k, const char* label, tv_open_fn open, int val, int last) { if (k < 0 || k >= TV_O_N || !open) return; snprintf(g_tvo[k].label, sizeof g_tvo[k].label, "%s", label); g_tvo[k].val = val; g_tvo[k].last = last; g_tvo[k].gen = g_sf_gen; g_tvo[k].open = open; }
void tv_offer_end(int k) { if (k >= 0 && k < TV_O_N) g_tvo[k].open = 0; }
/* the shows look for themselves what is on today: asked when the menu bar or its menu is made, once for each day and career */
static void (*g_tv_today[4])(int); static int g_tv_ntoday;
static void tv_today(void (*f)(int)) { if (g_tv_ntoday < 4) g_tv_today[g_tv_ntoday++] = f; }
static void tv_refresh(void) { static int gen = -1, day = -1; int d; if (!g_tv_on || !evx_ready() || !role_date(&d)) return; if (gen == g_sf_gen && day == d) return; gen = g_sf_gen; day = d; for (int i = 0; i < g_tv_ntoday; i++) g_tv_today[i](d); }
static int tv_offered(int k) { int d; return g_tv_on && g_tvo[k].open && g_tvo[k].gen == g_sf_gen && role_date(&d) && d <= g_tvo[k].last; }
/* the button shows the offer that is over first */
static int tv_first(void) { static const unsigned char O[TV_O_N] = { TV_O_CUP, TV_O_PICK, TV_O_LOTTERY, TV_O_AWARDS, TV_O_PREVIEW }; for (int i = 0; i < TV_O_N; i++) if (tv_offered(O[i])) return O[i]; return -1; }
static int tv_open(int k) { if (k < 0 || k >= TV_O_N || !tv_offered(k) || !tv_ready()) return 0; g_tvo[k].open(k, g_tvo[k].val); return 0; }
static int __fastcall __attribute__((force_align_arg_pointer)) tv_click(int item, void* edx) { if ((short)item != -1 && !g_tv_run) { int it = (short)item; if ((su_call(VA(0xC6D720), SU_SM, 0, 1, &it) & 0xFFFF) == TV_EV) return tv_open(su_call(VA(0xC70660), SU_SM, 0, 1, &it)); } return ((su_click_fn)g_tv_click0)(item, edx); }
static int __fastcall __attribute__((force_align_arg_pointer)) tv_menu(int item, void* edx) { int m = ((int (__fastcall*)(int, void*))g_tv_menu0)(item, edx); if (g_tv_on && (m & 0xFFFF) != 0xFFFF && pcd_alone()) { tv_refresh(); for (int i = 0; i < TV_O_N; i++) if (tv_offered(i)) su_item(m & 0xFFFF, g_tvo[i].label, TV_EV, i, 0, 0); } return m; }
/* the gold button, left of the event day's one when that stands there too (the same 24 arguments, see ed_world) */
static int g_tv_item = -1; static int cup_due(void);      /* cupday_ui.inc: its page comes up by itself through this button; on a screen without room the button is one empty point then */
static int __fastcall __attribute__((force_align_arg_pointer)) tv_world(void* sm, void* edx, ed24_t s) { (void)edx; int r = ((ed_item_fn)g_tv_world0)(sm, s), k; g_tv_item = -1; if (g_tv_on && bx_scr()) tv_refresh(); if (!g_tv_on || !bx_scr() || (k = tv_first()) < 0 || !pcd_alone()) return r; int two = g_ed_item >= 0 && ed_real(), x2 = bx_width() - 377 - 8 - (two ? 158 : 0), x1 = x2 - 178; int point = x1 < s.a[3] + 8; if (point && (k != TV_O_CUP || !cup_due())) return r; static char t[40]; snprintf(t, sizeof t, "%s", point ? "" : g_tvo[k].label); if (point) x1 = s.a[3] + 4, x2 = s.a[3] + 5; ed24_t n = s; n.a[1] = x1; n.a[3] = x2; n.a[11] = ui_pack(PC_GOLD); n.a[12] = (int)t; n.a[14] = TV_EV; n.a[15] = k; n.a[17] = point ? 0 : 0x3E; n.a[19] = 0; int it = (short)((ed_item_fn)VA(0xC70900))(sm, n); if (k == TV_O_CUP) g_tv_item = it; return r; }
static void broadcast_install(void) {
    if (!g_ini[0]) return; g_tv_on = GetPrivateProfileIntA("broadcast", "enabled", 1, g_ini) != 0; g_tv_speed = GetPrivateProfileIntA("broadcast", "speed", 1, g_ini); if (g_tv_speed < 0 || g_tv_speed > 2) g_tv_speed = 1; g_tv_log = GetPrivateProfileIntA("broadcast", "log", 1, g_ini) != 0; if (!g_pcd_on || !g_ui_ok) { logf_("shows: need the player card's drawing ([ui] player_card), off"); return; }
    static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; if (VA(0xC646F0)[0] == 0 || !(g_tv_click0 = ed_front(0x8FDCA0, s, 6, (void*)tv_click, "common screen handler 0x8FDCA0 (shows)"))) { logf_("shows: engine differs, off"); return; }
    int a = qo_callfront(0x904783, (void*)tv_menu, &g_tv_menu0, "shows: league menu"), b = qo_callfront(0x904965, (void*)tv_world, &g_tv_world0, "shows: menu bar"); g_tv_up = a || b; logf_("shows: %s, menu %d, button %d, speed %d", g_tv_up ? "on" : "off", a, b, g_tv_speed); }

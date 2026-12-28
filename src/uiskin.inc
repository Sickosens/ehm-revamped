/* ---- the skin "Rinkside", level B: what pictures alone cannot do (out/SKIN_MAP.md) ----
   Works only while Rinkside is the skin in Preferences > Display > Skins: it is known by four of its colours in the game's own colour table, so a change of skin works at once
   and any other skin is drawn by the untouched code with the untouched bytes. Drawing only; no game data, no save.
   [ui] enabled=1 log=1   title=1 (font, size, white, no outline)   block=1 (the stronger club colour for the block in the title bar)   tabs=1 (white words, 13 px, mark under the current one)
        stripes=1   ownrow=1   hover=1   logos=1 (whole club logos in tables) */
typedef struct { int title, block, tabs, stripes, ownrow, hover, logos; } ui_cfg_t;
/* g_uisk_on, not g_ui_on: ui.inc (contract clauses) has a variable of that name that starts at 1. Both were one variable, so ui_switch never saw a change and the title font, its sizes and the 13 px tabs were never switched on */
static ui_cfg_t g_uic = { 1, 1, 1, 1, 1, 1, 1 }; static int g_ui_ok, g_uisk_on, g_ui_log = 1; static unsigned g_ui_seen;
enum { UI_S_TITLE = 1, UI_S_BLOCK = 2, UI_S_TAB = 4, UI_S_STRIPE = 8, UI_S_OWN = 16, UI_S_HOVER = 32, UI_S_LOGO = 64 };
static void ui_seen(unsigned bit, const char* what) { if ((g_ui_seen & bit) || !g_ui_log || !g_log) return; g_ui_seen |= bit; fprintf(g_log, "UI first time drawn: %s\n", what); }

/* ---- colours: 0xRRGGBB here; the engine's text colours are 5-6-5 or 5-5-5 ([0xFD8AFC] is the green mask) ---- */
static unsigned short ui_pack(unsigned c) { unsigned r = c >> 19 & 31, g = c >> 8 & 255, b = c >> 3 & 31; return (unsigned short)(*(unsigned*)VA(0xFD8AFC) == 0x7E0 ? r << 11 | (g >> 2) << 5 | b : r << 10 | (g >> 3) << 5 | b); }
static unsigned ui_unpack(unsigned v) { v &= 0xFFFF; return *(unsigned*)VA(0xFD8AFC) == 0x7E0 ? (v >> 11 & 31) << 19 | (v >> 5 & 63) << 10 | (v & 31) << 3 : (v >> 10 & 31) << 19 | (v >> 5 & 31) << 11 | (v & 31) << 3; }
/* inlined on purpose: a function that returns a double hands it over in the old x87 registers. Are they in disorder, every comparison here is false and all marks fall back to gold */
static inline __attribute__((always_inline)) double ui_lin(unsigned v) { double x = (v & 255) / 255.0; return x * x * (0.7 + 0.3 * x); }     /* close enough to the 2.4 curve, without pow() */
static inline __attribute__((always_inline)) double ui_lum(unsigned c) { return 0.2126 * ui_lin(c >> 16) + 0.7152 * ui_lin(c >> 8) + 0.0722 * ui_lin(c); }
static inline __attribute__((always_inline)) double ui_ratio(unsigned a, unsigned b) { double x = ui_lum(a) + 0.05, y = ui_lum(b) + 0.05; return x > y ? x / y : y / x; }
static int ui_sat(unsigned c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = r > g ? r : g, lo = r < g ? r : g; if (b > hi) hi = b; if (b < lo) lo = b; return hi - lo; }
static unsigned ui_mix(unsigned a, unsigned b, int pc) { unsigned o = 0; for (int s = 0; s < 24; s += 8) o |= (((a >> s & 255) * (100 - pc) + (b >> s & 255) * pc) / 100) << s; return o; }
#define UI_BODY 0x0F141Au
#define UI_PANEL 0x151B22u
static unsigned g_ui_club = 0xF4C430;           /* the club colour of the title bar drawn last */
static unsigned uh_own(void);        /* uihead.inc: the colour of the manager's club */
static int ui_strong(unsigned c) { return ui_ratio(c, UI_BODY) >= 2.0 && ui_sat(c) >= 60; }
static unsigned ui_mark(void) { if (ui_strong(g_ui_club)) return g_ui_club; unsigned c = uh_own(); if (ui_strong(c)) return c; static int n; if (g_log && n++ < 12) fprintf(g_log, "UIMARK gold: page %06x, own %06x\n", g_ui_club, c); return 0xF4C430; }        /* a black, grey or white club: the skin's gold, grey would look like a row that is lit up */

/* ---- the 32-bit surface: [0xFD8B1C] first pixel, [0xFD8B14] pixels a line, size [0xFD8ADC] x [0xFD8AE0], [0xFD8B4B] = not now, [0xF7F9D2] = something changed ---- */
static unsigned* ui_surface(int* pitch, int* w, int* h) { if (*VA(0xFD8B4B)) return 0; *pitch = *(short*)VA(0xFD8B14); *w = *(int*)VA(0xFD8ADC); *h = *(int*)VA(0xFD8AE0); if (*pitch < *w || *w < 320 || *w > 8192 || *h < 240 || *h > 8192) return 0; return *(unsigned**)VA(0xFD8B1C); }
static int ui_clip(int* x0, int* y0, int* x1, int* y1, int w, int h) { if (*x0 < 0) *x0 = 0; if (*y0 < 0) *y0 = 0; if (*x1 >= w) *x1 = w - 1; if (*y1 >= h) *y1 = h - 1; return *x0 <= *x1 && *y0 <= *y1; }
static void ui_fill(int x0, int y0, int x1, int y1, unsigned c) { int p, w, h; unsigned* s = ui_surface(&p, &w, &h); if (!s || !ui_clip(&x0, &y0, &x1, &y1, w, h)) return; for (int y = y0; y <= y1; y++) { unsigned* d = s + y * p; for (int x = x0; x <= x1; x++) d[x] = 0xFF000000u | c; } *VA(0xF7F9D2) = 1; }

/* ---- the row under the mouse: made lighter on the surface and put back pixel by pixel, only where nobody else has painted since ---- */
static struct { int on, x0, y0, w, h, area, row; } g_uih; static unsigned *g_uih_old, *g_uih_new; static int g_uih_cap;
static int ui_unhover(void) { if (!g_uih.on) return 0; g_uih.on = 0; int p, w, h; unsigned* s = ui_surface(&p, &w, &h); if (!s || g_uih.x0 + g_uih.w > w || g_uih.y0 + g_uih.h > h) return 0;
    for (int y = 0, i = 0; y < g_uih.h; y++) { unsigned* d = s + (g_uih.y0 + y) * p + g_uih.x0; for (int x = 0; x < g_uih.w; x++, i++) if (d[x] == g_uih_new[i]) d[x] = g_uih_old[i]; } *VA(0xF7F9D2) = 1; return 1; }
static int ui_hover_on(int x0, int y0, int x1, int y1) { int p, w, h; unsigned* s = ui_surface(&p, &w, &h); if (!s || !ui_clip(&x0, &y0, &x1, &y1, w, h)) return 0; int rw = x1 - x0 + 1, rh = y1 - y0 + 1, n = rw * rh; if (rh > 80) return 0;
    if (n > g_uih_cap) { unsigned *a = realloc(g_uih_old, n * 4); if (a) g_uih_old = a; unsigned* b = realloc(g_uih_new, n * 4); if (b) g_uih_new = b; if (!a || !b) return 0; g_uih_cap = n; }
    for (int y = 0, i = 0; y < rh; y++) { unsigned* d = s + (y0 + y) * p + x0; for (int x = 0; x < rw; x++, i++) { unsigned o = d[x], r = (o >> 16 & 255) + 16, g = (o >> 8 & 255) + 21, b = (o & 255) + 27; if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255; g_uih_old[i] = o; d[x] = g_uih_new[i] = (o & 0xFF000000u) | r << 16 | g << 8 | b; } }
    g_uih.x0 = x0; g_uih.y0 = y0; g_uih.w = rw; g_uih.h = rh; g_uih.on = 1; *VA(0xF7F9D2) = 1; return 1; }

/* ---- what is on the screen: areas (0x1724 bytes) and items (0x468) of the screen object ---- */
#define UI_AREA 0x1724
#define UI_ITEM 0x468
static unsigned char* ui_screen(void) { int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return 0; return *(unsigned char**)(VA(0xFDD934) + u * 0x690); }
static int ui_table(const unsigned char* a) { return (*(unsigned*)(a + 0x1C) & 0x2000000) && a[0x1650] >= 2 && a[0x1651] >= 3; }
/* row i of an area as shown now: bit 0 = has words, bit 1 = the user's own team (written in its colour, number 30 or 103 of the .col file) */
static int ui_row(const unsigned char* a, int row) { int n = *(short*)a, first = *(short*)(a + 0x1618), out = 0; const unsigned char* it = *(unsigned char* const*)(a + 0x66C); if (n <= 0 || n > 2000 || first < 0 || first >= n || !it) return 0; unsigned short own = *(unsigned short*)VA(0xFD8C4C), own2 = *(unsigned short*)VA(0xFD8C9C);
    int r0 = *(const int*)(it + *(short*)(a + 0x676 + first * 2) * UI_ITEM + 0x24), top = *(const int*)(a + 0x14);
    for (int k = first; k < n; k++) { int ix = *(short*)(a + 0x676 + k * 2); if (ix < 0 || ix > 2000) break; const unsigned char* q = it + ix * UI_ITEM; int r = *(const int*)(q + 0x24) - r0; if (r >= a[0x1651]) break; if (r + top != row || !q[0x2E4]) continue; out |= 1; if (!*(const int*)(q + 0x84)) { unsigned short c = *(const unsigned short*)(q + 0x72); if (c == own || c == own2) return 3; } } return out; }

/* ---- hooks ---- */
typedef void (__fastcall *ui_item_fn)(unsigned char*, int, int, int); static ui_item_fn g_ui_item0;
typedef void (__fastcall *ui_area_fn)(unsigned char*, int, int); static ui_area_fn g_ui_area0;
typedef unsigned (__fastcall *ui_tick_fn)(unsigned char*, int); static ui_tick_fn g_ui_tick0;
static void* g_ui_grab0 __asm__("ui_grab0") __attribute__((used));
static void ui_team_colour(unsigned words, unsigned ground, unsigned trim, unsigned* bl, unsigned* sl); static __attribute__((unused)) void ui_block_of(unsigned words, unsigned ground, unsigned* block, unsigned* slash) { ui_team_colour(words, ground, 0xF3F5F7, block, slash); }        /* the first two colours 0x4C07D0 gives */
/* uibody.inc */
static int ub_item(unsigned char* q, int a, int b, int img), ub_rowpic(const unsigned char* a, int r, int x0, int y0, int x1, int y1), ub_tiles(const unsigned char* a); static void ub_text(int on, int W), ub_tick(unsigned char* s);
/* uifinance.inc */
static void uf_row(const unsigned char* a, int r, int x0, int y0, int x1, int y1);
/* uilines.inc */
static void ul_row(const unsigned char* a, int r, int x0, int y0, int x1, int y1);
/* uitables.inc */
static int ut_item(unsigned char* q, int a); static void ut_new(const unsigned char* a), ut_reds(void);
/* uicomp.inc */
static int uq_item(unsigned char* q, int a, int img), uq_flag(const char* path, int h); static void uq_area(const unsigned char* a), uq_row(const unsigned char* a, int r, int x0, int y0, int x1, int y1), uq_tick(void);
/* uinews.inc */
struct ui_im_s; static void un_edge(struct ui_im_s* m, int thick), un_bytes(int on, int W);
/* uidialog.inc */
static int ud_item(unsigned char* q, int a, int b); static void ud_area(unsigned char* a), ud_shift(const unsigned char* q);
/* uihead.inc */
static int uh_item(unsigned char* q, int a, int b, int img), uh_bar(unsigned char* q, int a, unsigned bg, unsigned tr), uh_mbar(const unsigned char* q, unsigned bl, unsigned sl); static void __cdecl uh_grab(const unsigned* sp);
/* playercard.inc, which comes later: letters of any size and own pictures */
typedef struct ui_im_s { int w, h; unsigned* px; } ui_im_t; static int ui_word(int size, int x, int y, unsigned col, const char* s, int max); static void ui_picture(const char* path, ui_im_t* o, int w, int h);
static void ui_blend(unsigned* d, unsigned v) { unsigned a = v >> 24, o = *d, r = 0; if (!a) return; for (int k = 0; k < 24; k += 8) r |= ((o >> k & 255) * (255 - a) + (v >> k & 255) * a + 127) / 255 << k; *d = 0xFF000000u | r; }
/* the head of a match screen (0x60F5B0): on each side a bar from the edge of the window to the score (y 30 .. 128, two pictures: 143 + 212 left, 144 + 213 right) and over it an area with the name (y 30 .. 110).
   Here: a dark bar, the logo at the outer end, and beside the score a block in the club's colour, as wide on both sides. The name stands in the middle of its block, across and up and down, in white or dark, whichever can be read;
   a long name gets smaller until it fits. Second colour: a line at the outer edge of the block. Under the block a dark strip for the tabs: no colour, line or name ever meets them */
/* keep what lies under an item without drawing it. 0xC96E20 does that with its last argument set, but only when nothing is kept yet (+0x4C) and the item may keep (bit 0x20 of +0x38 clear); otherwise it would draw the stock item */
static void ui_keep(unsigned char* q, int a) { if ((q[0x38] & 0x20) || (*(int*)(q + 0x4C) && !(char)a)) return; g_ui_item0(q, 0, a, 1); }
#define UI_MB_H 66
#define UI_MB_W 300
#define UI_MB_LOGO 152
static struct { unsigned bl, sl; int ok; } g_ui_mb[2];
static const int* ui_arect(const unsigned char* q, int n) { const unsigned char* base = *(unsigned char* const*)q; return !base || n < 0 || n > 249 ? 0 : (const int*)(base + n * UI_AREA + 4); }
static int ui_is_mbar(const int* r) { int p, W, H; if (!r || !ui_surface(&p, &W, &H)) return 0; int c = (W - 1) / 2; if (r[1] != 30 || r[3] != 128) return 0; if (r[0] == 0 && r[2] > c - 160 && r[2] < c - 140) return 1; return r[0] > c + 140 && r[0] < c + 160 && r[2] >= W - 3 && r[2] < W ? 2 : 0; }
static void ui_mblock(const int* r, int side, int* x0, int* x1) { int room = r[2] - r[0] + 1 - UI_MB_LOGO, w = room < UI_MB_W ? room : UI_MB_W; if (side == 1) { *x1 = r[2]; *x0 = r[2] - w + 1; } else { *x0 = r[0] + 1; *x1 = r[0] + w; } }
/* club colours as the game keeps them (0x4C07D0): words, ground, trim. The team's colour is the ground when it is a colour (Nashville gold), else the words' (Ottawa: black ground, red), else the trim; a second one that can be seen beside it, or white */
static void ui_team_colour(unsigned words, unsigned ground, unsigned trim, unsigned* bl, unsigned* sl) { unsigned c[3] = { ground, words, trim }; int k = ui_sat(ground) >= 60 ? 0 : ui_sat(words) >= 90 ? 1 : ui_sat(trim) >= 90 ? 2 : 0; *bl = c[k]; *sl = 0xF3F5F7; int got = 0; for (int i = 2; i >= 0 && !got; i--) if (i != k && ui_sat(c[i]) >= 60 && ui_ratio(c[i], *bl) >= 1.3 && ui_ratio(c[i], UI_BODY) >= 1.15) { *sl = c[i]; got = 1; }        /* a colour before white or grey */
    for (int i = 2; i >= 0 && !got; i--) if (i != k && ui_ratio(c[i], *bl) >= 1.5 && ui_ratio(c[i], UI_BODY) >= 1.6) { *sl = c[i]; break; } if (ui_ratio(*sl, *bl) < 1.25) *sl = 0x94A2B0; if (ui_ratio(*bl, UI_BODY) < 1.15) *bl = ui_mix(*bl, 0xFFFFFF, 14); }
static __attribute__((unused)) void ui_club_colour(unsigned char* club, unsigned* bl, unsigned* sl) { unsigned short w = 0, g = 0, t = 0; int a[4] = { (int)&w, (int)&g, (int)&t, 1 }; __asm__ volatile("pushl 12(%%eax)\n\t pushl 8(%%eax)\n\t pushl 4(%%eax)\n\t pushl (%%eax)\n\t call *%%esi\n\t addl $16,%%esp" : "+a"((int[1]){ (int)a }[0]), "+c"(club), "+d"((int[1]){ 1 }[0]) : "S"(VA(0x4C07D0)) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); ui_team_colour(ui_unpack(w), ui_unpack(g), ui_unpack(t), bl, sl); }
static int ui_match_bar(const unsigned char* q, unsigned bl, unsigned sl) { const int* r = ui_arect(q, *(const short*)(q + 0x74)); int side = ui_is_mbar(r), a, b; if (!side) return 0; int t = r[1] + UI_MB_H; ui_mblock(r, side, &a, &b); { const unsigned char* k = q; for (int i = 0; i < 4; i++, k += UI_ITEM) if (*(const short*)(k + 0x74) == *(const short*)(q + 0x74) + 1 && k[0x2E4]) { ui_team_colour(ui_unpack(*(const unsigned short*)(k + 0x72)), bl, sl, &bl, &sl); break; } } g_ui_mb[side - 1].bl = bl; g_ui_mb[side - 1].sl = sl; g_ui_mb[side - 1].ok = 1;
    ui_fill(r[0], r[1], r[2], r[3], UI_PANEL); if (side == 1) ui_fill(r[0] + UI_MB_LOGO, t, r[2], r[3], 0x0D1217); else ui_fill(r[0], t, r[2] - UI_MB_LOGO, r[3], 0x0D1217); ui_fill(a, r[1], b, t - 1, bl); if (side == 1) ui_fill(a - 4, r[1], a - 1, t - 1, sl); else ui_fill(b + 1, r[1], b + 4, t - 1, sl); return 1; }
/* the name itself: item of the area made right after the bar's */
static int ui_match_name(unsigned char* q, int a) { int n = *(short*)(q + 0x74), style = *(short*)(q + 0x70); if ((style != 12 && style != 13) || !q[0x2E4] || n < 1) return 0; const int *r = ui_arect(q, n - 1), *m = ui_arect(q, n); int side = ui_is_mbar(r), x0, x1; if (!side || !g_ui_mb[side - 1].ok || !m || m[1] != 30 || m[3] != 110) return 0;
    ui_mblock(r, side, &x0, &x1); int box[4] = { x0, r[1], x1, r[1] + UI_MB_H - 1 }; if (memcmp(q + 0x10, box, 16)) memcpy(q + 0x10, box, 16);        /* the place that takes the mouse is the block now */
    ui_keep(q, a);        /* only the copy of what lies under it */ unsigned bl = g_ui_mb[side - 1].bl, ink = ui_ratio(bl, 0xFFFFFF) >= 3 ? 0xFFFFFF : 0x11161C; ui_fill(x0, box[1], x1, box[3], bl); ui_word(34, (x0 + x1 + 1) / 2, (box[1] + box[3] + 1) / 2, ink, (char*)q + 0x2E4, x1 - x0 + 1 - 24); return 1; }

/* small club logos. The usual packs hold in "small" a badge of 39 x 19 that shows only a slice of the logo. In a table the whole logo is drawn instead: the same file from "huge" or "large", in its own proportions, as high as the row allows */
/* the same club has not always the same file name in both folders: small\\Sweden\\lulea hf.png, but huge\\Sweden\\Lulea HF.png, so Lulea kept its shiny badge among all the whole logos. Then the folder is read once and the name is compared by its letters and
   numbers only, without accents. b: the path that was looked for, on success the one that is there */
typedef struct { unsigned k; char nm[84]; } uldf_t; static struct { unsigned dir; int n; uldf_t* f; } g_uld[40]; static int g_uldn;
static unsigned uld_key(const char* nm) { static const char T[] = "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy"; WCHAR w[100]; int n = MultiByteToWideChar(CP_ACP, 0, nm, -1, w, 100), any = 0, dot = -1; if (n <= 0) return 0; for (int i = 0; w[i]; i++) if (w[i] == '.') dot = i; unsigned k = 2166136261u;
    for (int i = 0; w[i] && (dot < 0 || i < dot); i++) { unsigned c = w[i]; if (c >= 0x100) c = (unsigned char)fold_ch(w[i]); else if (c >= 0xC0) c = (unsigned char)T[c - 0xC0]; if (c >= 'A' && c <= 'Z') c |= 32; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) continue; k = (k ^ c) * 16777619u; any++; } return any >= 3 ? k : 0; }
static int uld_find(char* b, int cap) { if (GetFileAttributesA(b) != INVALID_FILE_ATTRIBUTES) return 1; char* e = 0; for (char* p = b; *p; p++) if (*p == '\\' || *p == '/') e = p; if (!e) return 0; unsigned want = uld_key(e + 1), d = 2166136261u; if (!want) return 0; for (char* p = b; p < e; p++) d = (d ^ (unsigned char)(*p | 32)) * 16777619u;
    int at = -1; for (int i = 0; i < g_uldn && at < 0; i++) if (g_uld[i].dir == d) at = i;
    if (at < 0) { if (g_uldn >= 40) return 0; char q[310]; snprintf(q, sizeof q, "%.*s\\*.png", (int)(e - b), b); at = g_uldn++; g_uld[at].dir = d; WIN32_FIND_DATAA f; HANDLE h = FindFirstFileA(q, &f); if (h != INVALID_HANDLE_VALUE) { int m = 0; do { if (strlen(f.cFileName) >= sizeof g_uld[at].f->nm) continue; if (g_uld[at].n == m) { uldf_t* x = realloc(g_uld[at].f, (m += 256) * sizeof *x); if (!x) break; g_uld[at].f = x; } uldf_t* r = &g_uld[at].f[g_uld[at].n]; if ((r->k = uld_key(f.cFileName)) != 0) { strcpy(r->nm, f.cFileName); g_uld[at].n++; } } while (g_uld[at].n < 6000 && FindNextFileA(h, &f)); FindClose(h); } }
    char t[100]; snprintf(t, sizeof t, "%s", e + 1); for (int go = 0; go < 3 && want; go++) { for (int i = 0; i < g_uld[at].n; i++) if (g_uld[at].f[i].k == want && (int)(e + 1 - b) + (int)strlen(g_uld[at].f[i].nm) < cap) { strcpy(e + 1, g_uld[at].f[i].nm); return 1; }
        char *x = strrchr(t, '.'), *y; if (x) *x = 0; y = strrchr(t, ' '); if (!y || !((y[1] >= '0' && y[1] <= '9' && !y[2]) || ((y[1] | 32) == 'u' || (y[1] | 32) == 'j') && y[2] >= '0' && y[2] <= '9')) break; *y = 0; want = uld_key(t); }      /* "halmstad hf u16", "x j20 2": the logo of the club itself */ return 0; }
static struct { unsigned key; int h; ui_im_t im; unsigned at; } g_ui_lg[512]; static int g_ui_nlg;
static ui_im_t* ui_small(const char* path, int w, int h) { static ui_im_t none; const char* cut = 0; unsigned k = 2166136261u; int n = 0; for (const char* p = path; *p && n < 290; p++, n++) { k = (k ^ (unsigned char)(*p | 32)) * 16777619u; if (!_strnicmp(p, "\\small\\", 7) || !_strnicmp(p, "/small/", 7)) cut = p; } if (!cut || n >= 290) return &none; k = (k ^ (unsigned)w) * 16777619u;        /* path, w, h key */
    int at = -1; for (int i = 0; i < g_ui_nlg && at < 0; i++) if (g_ui_lg[i].key == k && g_ui_lg[i].h == h) at = i; if (at >= 0 && (g_ui_lg[at].im.px || GetTickCount() - g_ui_lg[at].at < 3000)) return &g_ui_lg[at].im;        /* a logo that could not be read (the game was busy) is tried again after 3 s */ if (at < 0 && g_ui_nlg == 512) { for (int i = 0; i < 512; i++) free(g_ui_lg[i].im.px); g_ui_nlg = 0; } if (at < 0) at = g_ui_nlg++; memset(&g_ui_lg[at], 0, sizeof g_ui_lg[0]); g_ui_lg[at].at = GetTickCount(); g_ui_lg[at].key = k; g_ui_lg[at].h = h;
    static const char* const D[2] = { "huge", "large" }; for (int i = 0; i < 2 && !g_ui_lg[at].im.px; i++) { char b[300]; if (snprintf(b, sizeof b, "%.*s%s%s", (int)(cut - path) + 1, path, D[i], cut + 6) < (int)sizeof b && uld_find(b, sizeof b)) ui_picture(b, &g_ui_lg[at].im, w, h); }
    if (!g_ui_lg[at].im.px && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) ui_picture(path, &g_ui_lg[at].im, w, h);        /* a pack without them: its badge, in the same place as the others */ un_edge(&g_ui_lg[at].im, 1); return &g_ui_lg[at].im; }
static int ui_logo(unsigned char* q, int a) { const char* path = (const char*)q + 0x1B8; int x0 = *(int*)(q + 0x10), y0 = *(int*)(q + 0x14), x1 = *(int*)(q + 0x18), y1 = *(int*)(q + 0x1C), p, W, H; if (!path[0] || y1 - y0 < 14 || y1 - y0 > 64 || x1 - x0 < 20) return 0; if (y1 <= 32) { y0 = 1; y1 = 28; } int h = y1 - y0 + 1 - 2, w = x1 - x0 + 1; { int top = y1 - y0 > 44 ? 38 : y1 > 32 ? 28 : 24; if (h > top) h = top; h = uq_flag(path, h); } if (w > h * 8 / 5) w = h * 8 / 5;      /* a wide one (HV71) no bigger to the eye than the round ones */ if (w > 48) w = 48;
    ui_im_t* m = ui_small(path, w, h); if (!m->px) return 0; ui_keep(q, a); unsigned* s = ui_surface(&p, &W, &H); if (!s) return 1; int al = *(int*)(q + 0x80), x = (al & 0x800) ? (x0 + x1 + 1 - m->w) / 2 : (al & 0x8000) ? x1 - m->w : (al & 0x4000) ? x0 + 1 : (x0 + x1 + 1 - m->w) / 2, y = (y0 + y1 + 1 - m->h) / 2;
    for (int j = 0; j < m->h; j++) for (int i = 0; i < m->w; i++) if (x + i >= 0 && y + j >= 0 && x + i < W && y + j < H) ui_blend(s + (y + j) * p + x + i, m->px[j * m->w + i]); *VA(0xF7F9D2) = 1; ui_seen(UI_S_LOGO, "whole logo in a table"); return 1; }
/* the thin bar over a title bar that uihead.inc has drawn */
static const unsigned char* g_uh_barq; static int uh_skip(const unsigned char* q) { return g_uh_barq && g_uh_barq == q - UI_ITEM; }
/* the yellow tips for new players lay the standard paper (style 0x104) over the whole page to dim it. Ours is solid and hid the page, so the page is made darker instead */
static int tip_item(unsigned char* q, int a); static void tip_place(unsigned char* s);
static int ui_is_veil(const unsigned char* q, int w, int h) { return !*(int*)(q + 0x84) && (*(unsigned*)(q + 0x38) & 0x104) == 0x104 && !q[0x2E4] && *(int*)(q + 0x10) <= 0 && *(int*)(q + 0x14) <= 0 && *(int*)(q + 0x18) >= w - 2 && *(int*)(q + 0x1C) >= h - 2; }
static int g_tip_due, g_tip_up;        /* 1 = the page has been drawn and is still bright, 2 = the card has to be drawn; done in tips.inc when the engine looks at the mouse, for pages of ours are painted after all items */
static int ui_veil(const unsigned char* q) { if (!ui_is_veil(q, *(int*)VA(0xFD8ADC), *(int*)VA(0xFD8AE0))) return 0; g_tip_due |= 3; return 1; }
/* a tip is up: no light row under the mouse, the page cannot be used */
static int ui_tip_up(const unsigned char* s) { int n = *(short*)(s + 0x3905B2), w = *(int*)VA(0xFD8ADC), h = *(int*)VA(0xFD8AE0); if (n <= 0 || n > 0x7D0) return 0; for (int i = n - 1; i >= 0 && i >= n - 4; i--) if (ui_is_veil(s + 0x169930 + i * UI_ITEM, w, h)) return 1; return 0; }
static void __fastcall __attribute__((force_align_arg_pointer)) ui_item(unsigned char* q, int dx, int a, int b) { (void)dx; ui_unhover(); ud_shift(q); if (!g_uisk_on || (char)b) { g_ui_item0(q, 0, a, b); return; } if (ui_veil(q)) { ui_keep(q, a); return; } if (tip_item(q, a)) return;
    int img = *(int*)(q + 0x84); unsigned* tint = (unsigned*)(q + 0x88); unsigned* tf = (unsigned*)(q + 0x3C); unsigned short* col = (unsigned short*)(q + 0x72); int style = *(short*)(q + 0x70);
    if (img == 29 || img == 143 || img == 144 || (img >= 211 && img <= 213)) {       /* title bar and the thin one drawn over it: two items next to each other */
        unsigned char* o = img < 200 ? q + UI_ITEM : q - UI_ITEM; int oi = *(int*)(o + 0x84), pair = img < 200 ? oi >= 211 && oi <= 213 : oi == 29 || oi == 143 || oi == 144; unsigned keep = *tint, bg = ui_unpack(img < 200 ? keep : pair ? *(unsigned*)(o + 0x88) : keep), tr = ui_unpack(img < 200 ? pair ? *(unsigned*)(o + 0x88) : keep : keep), bl, sl;
        ui_team_colour(tr, bg, tr, &bl, &sl); if (img < 200) { g_ui_club = bl; ui_seen(UI_S_BLOCK, "title bar"); } if (g_uic.block && pair && img >= 211 && img <= 213 && uh_skip(q)) { ui_keep(q, a); return; } if (img == 29) { g_uh_barq = g_uic.block && pair && uh_bar(q, a, bg, tr) ? q : 0; if (g_uh_barq) return; } if (g_uic.block && pair && (img == 143 || img == 144 || img == 212 || img == 213) && (oi == 143 || oi == 144 || oi == 212 || oi == 213) && (uh_mbar(q, bg, tr) || ui_match_bar(q, bg, tr))) return; *tint = ui_pack(img < 200 ? bl : sl); g_ui_item0(q, 0, a, b); *tint = keep; return; }
    if (g_uic.tabs && (img == 112 || img == 186)) { int on = (*tf & 0x400) != 0, off = (*(unsigned*)(q + 0x80) & 0x80) != 0 && !on; unsigned short keep = *col; unsigned f = *tf; *col = ui_pack(on ? 0xFFFFFF : off ? 0x7C8894 : 0xC4CED8); *tf = f & ~0x400u; g_ui_item0(q, 0, a, b); *col = keep; *tf = f;
        if (on) { int y = *(int*)(q + 0x1C); if (y >= 119 && y <= 125) y = 127; ui_fill(*(int*)(q + 0x10) + 2, y - 3, *(int*)(q + 0x18) - 2, y, ui_mark()); ui_seen(UI_S_TAB, "current tab"); } return; }
    if (ud_item(q, a, b)) return; if (uq_item(q, a, img)) return; if (ub_item(q, a, b, img)) return; if (g_uic.block && uh_item(q, a, b, img)) return; if (g_uic.block && !img && ui_match_name(q, a)) return; if (g_uic.logos && img == 32 && ui_logo(q, a)) return;
    if (g_uic.title && style >= 11 && style <= 14 && !img && *(int*)(q + 0x14) >= 30 && *(int*)(q + 0x1C) <= 130 && (*(int*)(q + 0x10) == 0x90 || (*(int*)(q + 0x14) >= 0x30 && *(int*)(q + 0x1C) <= 0x68) || ui_ratio(ui_unpack(*col), UI_BODY) < 4.5)) {
        unsigned short keep = *col; unsigned t = *tint; *col = ui_pack(0xFFFFFF); *tint = 0; g_ui_item0(q, 0, a, b); *col = keep; *tint = t; ui_seen(UI_S_TITLE, "title"); return; }
    if (ut_item(q, a)) return; g_ui_item0(q, 0, a, b); }
/* the mark is for one row among others (standings). Where most rows are his own men (Team Leaders, his roster) there is nothing to pick out */
/* two or more games stand side by side in one table (Scores): the same headings come again some columns further on ("Inf  Team  1st" and again "Inf  Team  1st"). n = how far, first = first column, len = columns of one block.
   A mark belongs to one block. Only rows of words count, never figures, and three headings must agree (or two that are nearly all there are) */
typedef struct { const unsigned char* a; int n, first, len; } ui_blk_t; static ui_blk_t g_ui_blk;
static int ui_letter(const char* s) { for (; *s; s++) if ((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (unsigned char)*s >= 0xC0) return 1; return 0; }
/* the same without headings: a row that holds "3rd [logo] Montr\351al ... 5th [logo] Buffalo". Two games in a row whose place in the table stands right before the logo; a schedule line (date, logo, name, score, logo, name) does not match */
static int ui_place(const char* s) { if (*s < '0' || *s > '9') return 0; while (*s >= '0' && *s <= '9') s++; while (*s == ' ') s++; return !strcmp(s, "st") || !strcmp(s, "nd") || !strcmp(s, "rd") || !strcmp(s, "th"); }
static void ui_blocks_by_logo(const unsigned char* a, ui_blk_t* b) { int n = *(short*)a, first = *(short*)(a + 0x1618), nc = a[0x1650], nl = 0, np = 0, row = 0, open = 0, lg[8], pl[8], used[40], nu = 0; const unsigned char* it = *(unsigned char* const*)(a + 0x66C); if (first < 0 || first >= n) first = 0;
    for (int k = first; k <= n; k++) { int ix = k < n ? *(short*)(a + 0x676 + k * 2) : -1; const unsigned char* q = ix < 0 || ix > 2000 ? 0 : it + ix * UI_ITEM; int r = q ? *(const int*)(q + 0x24) : 0;
        if (open && (!q || r != row)) { int l0 = 999, l1 = 999, p0 = 999, p1 = 999; for (int i = 0; i < nl; i++) { if (lg[i] < l0) { l1 = l0; l0 = lg[i]; } else if (lg[i] < l1 && lg[i] != l0) l1 = lg[i]; } for (int i = 0; i < np; i++) { if (pl[i] < p0) { p1 = p0; p0 = pl[i]; } else if (pl[i] < p1 && pl[i] != p0) p1 = pl[i]; }
            if (l1 < nc && p1 < nc && p0 < l0 && l0 < p1 && p1 < l1 && l1 - l0 == p1 - p0 && p1 - p0 >= 4) { b->n = p1 - p0; b->first = p0; b->len = l0 - p0 + 1; for (int i = 0; i < nu; i++) if (used[i] < p1 && used[i] - p0 >= b->len) b->len = used[i] - p0 + 1; return; } nl = np = nu = 0; }
        if (!q) return; row = r; open = 1; int c = *(const int*)(q + 0x20), img = *(const int*)(q + 0x84); if (nu < 40 && (img || q[0x2E4])) used[nu++] = c; if (img == 32) { if (nl < 8) lg[nl++] = c; } else if ((!img || img == 22) && ui_place((const char*)q + 0x2E4))   /* 22: the coloured ground of a place, 0x584040 */ { if (np < 8) pl[np++] = c; } } }
static void ui_find_heads(const unsigned char* a, ui_blk_t* b) { memset(b, 0, sizeof *b); b->a = a; int n = *(short*)a, nc = a[0x1650]; const unsigned char* it = *(unsigned char* const*)(a + 0x66C); if (nc < 6 || n <= 0 || n > 2000 || !it) return; int best = 0;
    for (int k = 0; k < n; ) { struct { int c; const char* s; } h[40]; int m = 0, row = 0, k0 = k; for (; k < n; k++) { int ix = *(short*)(a + 0x676 + k * 2); if (ix < 0 || ix > 2000) return; const unsigned char* q = it + ix * UI_ITEM; int r = *(const int*)(q + 0x24); if (k == k0) row = r; else if (r != row) break; const char* s = (const char*)q + 0x2E4; if (m < 40 && !*(const int*)(q + 0x84) && ui_letter(s)) { h[m].c = *(const int*)(q + 0x20); h[m++].s = s; } }
        if (m < 4) continue; for (int d = 3; d <= (nc + 1) / 2; d++) { int same = 0, lo = 999, hi = -1, end = -1, cells = 0; for (int i = 0; i < m; i++) { if (h[i].c < lo) lo = h[i].c; } for (int i = 0; i < m; i++) { if (h[i].c - lo < d) { cells++; if (h[i].c > end) end = h[i].c; } for (int j = 0; j < m; j++) if (h[j].c == h[i].c + d && !strcmp(h[i].s, h[j].s)) { same++; if (h[i].c > hi) hi = h[i].c; } }
            if (same > best && (same >= 3 || (same == 2 && cells == 2)) && hi - lo < d) { best = same; b->n = d; b->first = lo; b->len = end - lo + 1; } } } }
static void ui_find_blocks(const unsigned char* a, ui_blk_t* b) { ui_find_heads(a, b); int n = *(short*)a; if (!b->n && a[0x1650] >= 6 && n > 0 && n <= 2000 && *(unsigned char* const*)(a + 0x66C)) { ui_blocks_by_logo(a, b); static int said; if (b->n && !said && g_log) { said = 1; const unsigned char* it = *(unsigned char* const*)(a + 0x66C); fprintf(g_log, "UIBLK by logo n=%d first=%d len=%d of %d items, %d columns, from %d:", b->n, b->first, b->len, n, a[0x1650], *(short*)(a + 0x1618)); for (int k = 0; k < n && k < 30; k++) { int ix = *(short*)(a + 0x676 + k * 2); if (ix < 0 || ix > 2000) { fprintf(g_log, " (%d)", ix); continue; } const unsigned char* q = it + ix * UI_ITEM; fprintf(g_log, " %d/%d:%d:%.12s", *(const int*)(q + 0x24), *(const int*)(q + 0x20), *(const int*)(q + 0x84), (const char*)q + 0x2E4); } fputc('\n', g_log); } } }
/* columns c0 .. c1 of the block that holds column c, and where they stand; 0 = the column lies between two blocks */
static int ui_block_at(const unsigned char* a, int c, int* x0, int* x1) { const ui_blk_t* b = &g_ui_blk; int nc = a[0x1650], c0 = 0, c1 = nc - 1; if (b->a == a && b->n) { if (c < b->first) c = b->first; int k = (c - b->first) / b->n; c0 = b->first + k * b->n; c1 = c0 + b->len - 1; if (c > c1) return 0; if (c1 > nc - 1) c1 = nc - 1; } *x0 = *(const int*)(a + 0x20 + c0 * 4) + *(const int*)(a + 4); *x1 = *(const int*)(a + 0x340 + c1 * 4) + *(const int*)(a + 4); return 1; }
static int ui_col_at(const unsigned char* a, int mx) { int nc = a[0x1650], x = mx - *(const int*)(a + 4); if (nc > 200) nc = 200; for (int c = 0; c < nc; c++) if (x >= *(const int*)(a + 0x20 + c * 4) && x <= *(const int*)(a + 0x340 + c * 4)) return c; return -1; }
/* columns of row i that are written in the own team's colour */
static int ui_own_cols(const unsigned char* a, int row, int* o, int max) { int n = *(short*)a, first = *(short*)(a + 0x1618), m = 0; const unsigned char* it = *(unsigned char* const*)(a + 0x66C); if (n <= 0 || n > 2000 || first < 0 || first >= n || !it) return 0; unsigned short own = *(unsigned short*)VA(0xFD8C4C), own2 = *(unsigned short*)VA(0xFD8C9C); int r0 = *(const int*)(it + *(short*)(a + 0x676 + first * 2) * UI_ITEM + 0x24), top = *(const int*)(a + 0x14);
    for (int k = first; k < n && m < max; k++) { int ix = *(short*)(a + 0x676 + k * 2); if (ix < 0 || ix > 2000) break; const unsigned char* q = it + ix * UI_ITEM; int r = *(const int*)(q + 0x24) - r0; if (r >= a[0x1651]) break; if (r + top != row || !q[0x2E4] || *(const int*)(q + 0x84)) continue; unsigned short c = *(const unsigned short*)(q + 0x72); if (c == own || c == own2) o[m++] = *(const int*)(q + 0x20); } return m; }
static int g_ui_ownok; static int ui_own_ok(const unsigned char* a) { int n = 0, own = 0, nr = a[0x1651]; if (!ui_table(a)) return 0; for (int r = 0; r < nr; r++) { int k = ui_row(a, r); if (k & 1) n++; if (k & 2) own++; } return own == 1 || (own && own * 4 <= n); }
static void __fastcall __attribute__((force_align_arg_pointer)) ui_area(unsigned char* q, int dx, int a) { (void)dx; ui_unhover(); int was = g_ui_ownok; if (g_ui_blk.a == q) g_ui_blk.a = 0; ut_new(q); g_ui_ownok = -1; g_ui_area0(q, 0, a); g_ui_ownok = was; if (g_uisk_on) { ud_area(q); uq_area(q); } }
/* the call at 0xC8B4F2 that draws picture 51 for each row, before the words: edi = area, ebp = row. The lost instruction (number of rows into eax) is the return value */
static unsigned char* g_ui_ra __asm__("ui_ra") __attribute__((used)); static int g_ui_rr __asm__("ui_rr") __attribute__((used));
static int __fastcall ui_rowpic(void**, int, int, int, int, int, int, int, int) __asm__("ui_rowpic");
static int __fastcall __attribute__((force_align_arg_pointer, used)) ui_rowpic(void** im, int dx, int x0, int y0, int x1, int y1, int f, int c, int x) { (void)dx; unsigned char* a = g_ui_ra; int r = (short)g_ui_rr; if (g_uisk_on && ub_rowpic(a, r, x0, y0, x1, y1)) return a[0x1651];
    if (g_uisk_on && ui_table(a)) { if (g_ui_ownok < 0) { ui_find_blocks(a, &g_ui_blk); g_ui_ownok = g_uic.ownrow && ui_own_ok(a); }        /* with the first row: before that a new table is not sorted yet */
        int own = g_ui_ownok && (ui_row(a, r) & 2); int two = g_ui_blk.a == a && g_ui_blk.n; if (g_uic.stripes && !(r & 1) && (!own || two)) { ui_fill(x0, y0, x1, y1, 0x1A212A); ui_seen(UI_S_STRIPE, "striped rows"); }
        if (own) { unsigned m = ui_mark(); int co[8], nco = two ? ui_own_cols(a, r, co, 8) : 1; for (int i = 0; i < nco; i++) { int a0 = x0, a1 = x1; if (two && !ui_block_at(a, co[i], &a0, &a1)) continue; ui_fill(a0, y0, a1, y1, ui_mix(UI_PANEL, m, 22)); ui_fill(a0, y0, a0 + 3, y1, m); } ui_seen(UI_S_OWN, "own team's row"); } }
    ((void (__fastcall*)(void**, int, int, int, int, int, int, int, int))((void**)*im)[4])(im, 0, x0, y0, x1, y1, f, c, x); if (g_uisk_on) uf_row(a, r, x0, y0, x1, y1), ul_row(a, r, x0, y0, x1, y1), uq_row(a, r, x0, y0, x1, y1); return a[0x1651]; }
__attribute__((naked)) static void ui_row_stub(void) { __asm__("movl %edi, ui_ra\n\t movl %ebp, ui_rr\n\t jmp ui_rowpic"); }
/* before anything keeps a copy of the screen (0xC66000, regs + stack), the light row goes away */
static void __cdecl ui_grab(const unsigned* sp) __asm__("ui_grab");
static void __cdecl __attribute__((force_align_arg_pointer, used)) ui_grab(const unsigned* sp) { ui_unhover(); uh_grab(sp); }
__attribute__((naked)) static void ui_grab_stub(void) { __asm__("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t leal 12(%esp), %eax\n\t pushl %eax\n\t call ui_grab\n\t addl $4, %esp\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t jmp *ui_grab0"); }

/* ---- the title font: the game makes its six fonts again (0xC90430) with another file name for number 4, which only the title styles 11-14 use; the other five are put back ---- */
static int g_ui_redir __asm__("ui_redir") __attribute__((used)); static void *g_ui_f_old, *g_ui_f_new; static int g_ui_f_state; static const char g_ui_font[] __asm__("ui_font") __attribute__((used)) = "SairaCondensed-Bold"; static void* g_ui_name0 __asm__("ui_name0") __attribute__((used));
__attribute__((naked)) static void ui_name_stub(void) { __asm__("pushl 4(%esp)\n\t call *ui_name0\n\t addl $4, %esp\n\t cmpl $0, ui_redir\n\t je 1f\n\t pushl %ecx\n\t movl 8(%esp), %ecx\n\t movl $ui_font, (%ecx)\n\t popl %ecx\n\t 1: ret"); }
static int ui_font_there(void) { char p[MAX_PATH + 48]; DWORD n = GetModuleFileNameA(NULL, p, MAX_PATH); if (!n || n >= MAX_PATH) return 0; while (n && p[n - 1] != '\\') n--; strcpy(p + n, "data\\fonts\\SairaCondensed-Bold.otf"); return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
static void ui_font_make(void) { void** s = (void**)VA(0xFD8B50); void* k[6]; if (g_ui_f_state || !*VA(0x1722558) || *VA(0xFD8B4B) || !s[4]) return; g_ui_f_state = -1; if (!g_ui_name0) return; if (!ui_font_there()) { logf_("ui: data\\fonts\\SairaCondensed-Bold.otf is not there, title keeps the game's font"); return; }
    memcpy(k, s, sizeof k); g_ui_redir = 1; *VA(0x1722558) = 0; int ok = ((int (__cdecl*)(void))VA(0xC90430))() & 255; g_ui_redir = 0; *VA(0x1722558) = 1; void* f = s[4]; memcpy(s, k, sizeof k); if (ok && f && f != k[4]) { g_ui_f_old = k[4]; g_ui_f_new = f; g_ui_f_state = 1; } logf_("ui: title font %s", g_ui_f_state == 1 ? "Saira Condensed Bold ready" : "could not be made"); }

/* ---- bytes that change with the skin: {address, stock, Rinkside}; 1 = title sizes, 2 = tab words 13 px (style 3 for 2) ---- */
typedef struct { unsigned va; unsigned char a, b, kind; } ui_byte_t;
static ui_byte_t UI_B[] = { { 0xC907D1, 0x1A, 34, 1 }, { 0xC907DA, 0x14, 26, 1 }, { 0xC907E3, 0x12, 22, 1 },      /* width of a text */
    { 0xC90C65, 0x1A, 30, 1 }, { 0xC90C6C, 0x14, 23, 1 }, { 0xC90C73, 0x12, 18, 1 },                                   /* base line below the top */
    { 0xC90E40, 0x1A, 34, 1 }, { 0xC90E4E, 0x14, 26, 1 }, { 0xC90E5C, 0x12, 22, 1 },                                   /* size drawn */
    { 0xC784D8, 2, 3, 2 }, { 0xC786A6, 2, 3, 2 }, { 0xC78721, 2, 3, 2 }, { 0xC784E7, 0x0C, 0x0C, 2 } };        /* last: room around the words of a tab */
static float g_ui_h12 = 34.0f, g_ui_h13 = 26.0f; static const unsigned UI_H[2] = { 0xC90A02, 0xC90A11 }, UI_HV[2] = { 0xF6AC8C, 0xF6AC78 };       /* height of a text: address of a number */
static int g_ui_bset[3];
/* the title is bigger where there is room: 42 px from 1440 wide, 38 from 1280 */
static void ui_sizes(int w) { int z = w >= 1440 ? 42 : w >= 1280 ? 38 : 34; if (g_ui_bset[1]) return; UI_B[0].b = UI_B[6].b = (unsigned char)z; UI_B[3].b = (unsigned char)(z * 88 / 100); g_ui_h12 = (float)z; UI_B[12].b = w >= 1900 ? 26 : w >= 1440 ? 18 : 12; }
static void ui_poke(unsigned va, const void* v, int n) { DWORD o; unsigned char* t = VA(va); if (!VirtualProtect(t, n, PAGE_EXECUTE_READWRITE, &o)) return; memcpy(t, v, n); VirtualProtect(t, n, o, &o); FlushInstructionCache(GetCurrentProcess(), t, n); }
static void ui_bytes(int kind, int on) { if (g_ui_bset[kind] == on) return; g_ui_bset[kind] = on; for (int i = 0; i < (int)(sizeof UI_B / sizeof *UI_B); i++) if (UI_B[i].kind == kind) ui_poke(UI_B[i].va, on ? &UI_B[i].b : &UI_B[i].a, 1);
    if (kind == 1) for (int i = 0; i < 2; i++) { const void* p = on ? (const void*)(i ? &g_ui_h13 : &g_ui_h12) : (const void*)VA(UI_HV[i]); ui_poke(UI_H[i], &p, 4); } }
static int ui_bytes_ok(void) { for (int i = 0; i < (int)(sizeof UI_B / sizeof *UI_B); i++) if (*VA(UI_B[i].va) != UI_B[i].a) return 0; for (int i = 0; i < 2; i++) if (*(void**)VA(UI_H[i]) != (void*)VA(UI_HV[i])) return 0; return 1; }

/* ---- once per look at the mouse and keyboard (0xC7FB40) ---- */
static int ui_is_rinkside(void) { return *(unsigned short*)VA(0xFD8CC8) == ui_pack(0xF3F5F7) && *(unsigned short*)VA(0xFD8C4C) == ui_pack(0xF4C430) && *(unsigned short*)VA(0xFD8D04) == ui_pack(0x2F4258) && *(unsigned short*)VA(0xFD8BE8) == ui_pack(0x0E7C86); }
static void ui_switch(void) { int on = ui_is_rinkside(); uq_tick(); static int wide, high; int now = *(int*)VA(0xFD8ADC), nowh = *(int*)VA(0xFD8AE0); if (on == g_uisk_on && (!on || (now == wide && nowh == high))) return; wide = now; high = nowh;        /* the height, too: the rows of the message list depend on it (1920 x 1080 and x 1200) */ if (on && g_uisk_on) { ui_bytes(1, 0); ui_bytes(2, 0); }        /* another screen size */ ui_unhover(); g_uisk_on = on; int w = 0; { int p, h; if (!ui_surface(&p, &w, &h)) w = 0; }
    if (on && g_uic.title) ui_font_make(); int f = on && g_uic.title && g_ui_f_state == 1; if (on) ui_sizes(w); ub_text(on, w); un_bytes(on, w); void** s = (void**)VA(0xFD8B60); if (g_ui_f_state == 1) *s = f ? g_ui_f_new : g_ui_f_old; ui_bytes(1, f); ui_bytes(2, on && g_uic.tabs && w >= 1280);
    logf_("ui: Rinkside %s (screen %d wide, title font %d, tab words 13 px %d)", on ? "on" : "off, stock drawing", w, f, g_ui_bset[2]); }
static void ui_hover_tick(unsigned char* s) { int mx = *(int*)VA(0xFD8ACC), my = *(int*)VA(0xFD8AC4), na = *(short*)(s + 0x3905B0), hit = -1; if (*(int*)s != 0 || na <= 0 || na > 256 || ui_tip_up(s)) { if (ui_unhover()) ((void (__cdecl*)(void))VA(0xC646F0))(); return; }
    for (int i = 0; i < na; i++) { unsigned char* a = s + 4 + i * UI_AREA; if (mx < *(int*)(a + 4) || mx > *(int*)(a + 0xC) || my < *(int*)(a + 8) || my > *(int*)(a + 0x10)) continue; if (ui_table(a)) hit = ub_tiles(a) ? -1 : i; else if (*(short*)(a + 0x672) != -1) hit = -1; }        /* a dialog or menu above covers the table */
    int row = -1, x0 = 0, x1 = 0, y0 = 0, y1 = 0; if (hit >= 0) { unsigned char* a = s + 4 + hit * UI_AREA; int last = *(int*)(a + 0x18), nr = a[0x1651], nc = a[0x1650]; if (nr > 200) nr = 200; if (nc > 200) nc = 200; for (int r = 0; r < nr && r <= last; r++) { y0 = *(int*)(a + 0x1B0 + r * 4) + *(int*)(a + 8); y1 = *(int*)(a + 0x4D0 + r * 4) + *(int*)(a + 8); if (my >= y0 && my <= y1) { row = r; break; } }
        x0 = *(int*)(a + 0x20) + *(int*)(a + 4); x1 = *(int*)(a + 0x33C + nc * 4) + *(int*)(a + 4); if (row >= 0 && (mx < x0 || mx > x1 || !ui_row(a, row))) row = -1; if (row >= 0) { if (g_ui_blk.a != a) ui_find_blocks(a, &g_ui_blk); if (g_ui_blk.n) { int c = ui_col_at(a, mx); if (c < 0 || !ui_block_at(a, c, &x0, &x1)) row = -1; } } }
    if (g_uih.on && row >= 0 && g_uih.area == hit && g_uih.row == row && g_uih.x0 == (x0 < 0 ? 0 : x0)) return; int ch = ui_unhover(); if (row >= 0 && ui_hover_on(x0, y0, x1, y1)) { g_uih.area = hit; g_uih.row = row; ch = 1; ui_seen(UI_S_HOVER, "row under the mouse"); } if (ch) ((void (__cdecl*)(void))VA(0xC646F0))(); }
static int g_ui_quiet;        /* livegame.inc: its full-screen view stands over the match screen; nothing may be drawn and sent to the window from here meanwhile */
/* the x87 registers must be empty between two functions. Something that leaves values behind (eight are enough) breaks every later double that is returned, until the game is closed. Looked at with every look at the mouse, put right, and written down */
static void ui_x87(void) { unsigned short e[14]; __asm__ volatile("fnstenv %0\n\t fldenv %0" : "=m"(e) : : "memory"); if (e[4] == 0xFFFF) return; __asm__ volatile("emms"); static int n; if (g_log && n++ < 20) { fprintf(g_log, "UIX87 registers not empty: tags %04x, status %04x, emptied\n", e[4], e[2]); fflush(g_log); } }
static unsigned __fastcall __attribute__((force_align_arg_pointer)) ui_tick(unsigned char* s, int dx) { (void)dx; EF_MARK(); ui_x87(); ui_switch(); if (g_uisk_on) uh_own(); ut_reds(); if (g_uisk_on && g_uic.hover && s == ui_screen()) ui_hover_tick(s); if (g_uisk_on && s && s == ui_screen() && !g_ui_quiet) ub_tick(s); return g_ui_tick0(s, 0); }

static void uiskin_install(void) { const char* I = g_ini; if (I[0] && !GetPrivateProfileIntA("ui", "enabled", 1, I)) { logf_("ui: off"); return; }
#define UI_G(n) if (I[0]) g_uic.n = GetPrivateProfileIntA("ui", #n, 1, I) != 0
    UI_G(title); UI_G(block); UI_G(tabs); UI_G(stripes); UI_G(ownrow); UI_G(hover); UI_G(logos);
#undef UI_G
    if (I[0]) g_ui_log = GetPrivateProfileIntA("ui", "log", 1, I) != 0;
    static const unsigned char s1[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, s2[6] = { 0x83, 0xEC, 0x20, 0x53, 0x55, 0x56 }, s3[10] = { 0xFF, 0x56, 0x10, 0x0F, 0xB6, 0x87, 0x51, 0x16, 0, 0 }; unsigned char t[14] = { 0x51, 0x56, 0x8B, 0xF1, 0xC7, 0x05 }, k[10] = { 0x83, 0xEC, 0x18, 0x80, 0x3D };
    { unsigned v = (unsigned)(uintptr_t)VA(0xF82428); memcpy(t + 6, &v, 4); v = (unsigned)(uintptr_t)VA(0xFD8B4B); memcpy(k + 5, &v, 4); }       /* two addresses inside, as the loader has set them */
    if (memcmp(VA(0xC96E20), s1, 6) || memcmp(VA(0xC8B2B0), s2, 6) || memcmp(VA(0xC8B4F2), s3, 10) || memcmp(VA(0xC7FB40), t, 14) || memcmp(VA(0xC66000), k, 10) || !ui_bytes_ok()) { logf_("ui: engine differs or another part uses the same places, off"); return; }
    g_ui_item0 = (ui_item_fn)detour(0x896E20, s1, 6, (void*)ui_item, "ui: one item 0xC96E20"); g_ui_area0 = (ui_area_fn)detour(0x88B2B0, s2, 6, (void*)ui_area, "ui: one area 0xC8B2B0"); g_ui_tick0 = (ui_tick_fn)detour(0x87FB40, t, 14, (void*)ui_tick, "ui: input 0xC7FB40"); g_ui_grab0 = detour(0x866000, k, 10, (void*)ui_grab_stub, "ui: copy of the screen 0xC66000");
    if (!g_ui_item0 || !g_ui_area0 || !g_ui_tick0 || !g_ui_grab0) { g_uic.hover = 0; logf_("ui: a hook is missing"); if (!g_ui_tick0) return; }
    { unsigned char c[10] = { 0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90 }; int r = (int)((unsigned char*)ui_row_stub - (VA(0xC8B4F2) + 5)); memcpy(c + 1, &r, 4); ui_poke(0xC8B4F2, c, 10); }
    g_ui_name0 = (void*)VA(0xC71640); if (!patch_call((unsigned char*)g_exe_base, 0x89062E, 0x871640, (void*)ui_name_stub, "ui: file name of font 4")) g_ui_name0 = 0; g_ui_ok = 1; }

/* Sim speed, part "ask" (out/SPEED10_MAP.md): small questions that a fully simulated game asks some hundred thousand times. Same answers, no random number more or less, the xmm registers stay as they are.
   [speed] match_ask=1   0xB226C0, may this man stay where he is / go along (offside, forechecking, Mentality): the engine's function and the eight small ones it calls, in one piece.
   A man's Mentality (instruction 0) is asked at the same places as the engine asks it, through the same chain, unless it is certain that the chain says 0. match_verify=1: the engine answers as well */
typedef signed char (__fastcall *ma_sl_fn)(void*, void*, int); typedef char (__thiscall *ma_ask_fn)(void*, int); typedef unsigned (__thiscall *ma_fl_fn)(void*);
SH_USED void* g_ma_ask_o; static ma_sl_fn g_ma_sl; static ma_fl_fn g_ma_fl; static int g_ma_ver; static unsigned g_ma_n[2];
#define MA_I(p, o) (*(const int*)((const unsigned char*)(p) + (o)))
#define MA_P(p, o) (*(unsigned char* const*)((const unsigned char*)(p) + (o)))
/* instruction 0. T = the tactic of his team */
MQ_PURE int ma_ment(unsigned char* pl, const unsigned char* g, const unsigned char* T, int s) { int ix = (signed char)pl[0x667]; if (T[ix + 0x4C24A] && !T[ix * 10 + 0x4C490]) { if (!g_tg_live) return 0; const tgc_t* c = 0; for (int i = 0; i < 4; i++) if (g_tgc[i].used && g_tgc[i].eng == (void*)g) { c = &g_tgc[i]; break; }
        if (!c || s > 1) return 0; const tgs_t* q = &c->s[s]; if (!(q->state && q->on) && q->tone != BC_TOUGH && q->tone != BC_CALM) return 0; }
    return g_ma_sl(pl + 0x798, 0, 0); }
MQ_PURE int ma_men(const unsigned char* T) { int n = (signed char)T[4]; return n > 4 ? n : 4; }
static SD_NOFP int __fastcall ma_ask_c(unsigned char* pl, void* edx, int x) { (void)edx; const unsigned char* g = MA_P(pl, 0x24); if (MA_P(g, 0x25A0) == pl) return 1;
    int s = pl[0x664], sw = g[0x173A] != 0, h = sw ? !s : s != 0;    /* h = 1: his own goal is at the small end */
    const unsigned char *T = MA_P(g, 0x24F8 + 4 * s), *O = MA_P(g, 0x24F8 + 4 * !s); int ix = (signed char)pl[0x667], fl;
    if (T[ix + 0x4C24A] && T[ix + 0x4C20A] == pl[0x665]) fl = MA_I(T, ix * 8 + 0x4C290) & 0x4000; else fl = g_ma_fl(pl + 0x798) & 0x4000;
    const unsigned char* c = MA_P(g, 0x9F4); int w = *(const short*)(pl + 0x66A), v;
    if (c) { int a = c[0x66A] & 1;
        if (c[0x664] == s) { if (a) return MA_I(g, s ? 0xA84 : 0xA90) >= 0xA5; v = ma_ment(pl, g, T, s);
            if (ma_men(T) < ma_men(O) && (h ? x >= MA_I(g, 0x183C) - 300 : x <= MA_I(g, 0x1838) + 300)) { if ((signed char)pl[0x727] >= (signed char)pl[0x726] || (v < 0 && (w & 2))) return 0; }
            if (h ? x <= MA_I(g, 0x1840) : x >= MA_I(g, 0x1844)) return 1;
            int lim = v == -2 ? 3000 : v == -1 ? 2000 : v == 1 ? 500 : v == 2 ? 0 : 1000; if (fl) lim -= 1000; return MA_I(T, 8) >= lim; }
        if (a) return 1; if (h ? x >= MA_I(g, 0x183C) - 300 : x <= MA_I(g, 0x1838) + 300) return 0;
        if (!(h ? x <= MA_I(g, 0x1840) : x >= MA_I(g, 0x1844)) && ma_ment(pl, g, T, s) <= 0) return 0; return MA_I(O, 8) < 500; }
    const unsigned char *p = MA_P(g, 0xAC8), *q = MA_P(g, 0xAC4); if (p && q && p != q && p[0x664] == s) return 1; v = ma_ment(pl, g, T, s);
    if ((h ? x >= MA_I(g, 0x1818) : x <= MA_I(g, 0x1818)) && v <= 1 && ma_men(T) < ma_men(O)) return 0;
    if ((h ? x >= MA_I(g, 0x1844) : x <= MA_I(g, 0x1840)) && v <= 0) return 0;
    int A = MA_I(g, 0xA84 + 12 * s), B = MA_I(g, s ? 0xA84 : 0xA90), k = v == -2 ? 0xA5 : v == -1 ? 0x63 : v == 0 ? 0x21 : v == 1 ? 0 : v == 2 ? -0x42 : 0x42; if (fl) k -= 0x63;
    if (A < B - k) { if ((w & 4) || ma_men(T) > ma_men(O) || ((w & 2) && (h ? x <= MA_I(g, 0x1838) + 300 : x >= MA_I(g, 0x183C) - 300))) return 1; }
    if (w & 4) { if (v < 2 && (h ? x >= MA_I(g, 0x1844) : x <= MA_I(g, 0x1840))) return 0; if (v > -2 && (h ? x <= MA_I(g, 0x1840) : x >= MA_I(g, 0x1844))) return 1; }
    if (A <= B && (h ? x <= MA_I(g, 0x1838) + 300 : x >= MA_I(g, 0x183C) - 300)) return 1; return fl && v > 0 && !(w & 2); }
static SD_NOFP int __fastcall ma_ask_v(unsigned char* pl, void* edx, int x) { int r = ma_ask_c(pl, edx, x), o = ((ma_ask_fn)g_ma_ask_o)(pl, x) & 255; g_ma_n[0]++; if (r != o) { g_ma_n[1]++; sh_note("may he go", WY_I(pl, 0x50), r); } return o; }
/* [speed] match_roll=1   0xB11F90, one basic skill roll (behind the mod's own wrapper): one number of the game's generator and four limits. When the generator's 624 numbers are used up or somebody watches it with a lock, the engine does it */
typedef char (__thiscall *ma_roll_fn)(void*, int); static ma_roll_fn g_ma_roll_o;
MQ_PURE int ma_roll_r(const unsigned char* pl, int value, unsigned y) { y ^= y >> 11; y ^= (y & 0xFF3A58AD) << 7; y ^= (y & 0xFFFFDF8C) << 15; y ^= y >> 18; short r = (short)(((unsigned long long)(y & 0x7FFFFFFF) * 2000) >> 32), v = (short)value, crit = (short)(v / 20), cap = (short)(crit + 950); if (crit < 5) crit = 5; if (cap > 995) cap = 995;
    if (*(const short*)(pl + 0x6EC) < 5000) { cap = (short)(cap - cap / 5); crit = (short)(crit - crit / 5); int t = (int)(((long long)(int)0x99999999 * v) >> 32) >> 1; v = (short)(value + t + (int)((unsigned)t >> 31)); }
    return r >= cap ? 1 : r <= crit ? 8 : r <= v ? 4 : 2; }
static SD_NOFP char __fastcall ma_roll(unsigned char* pl, void* edx, int value) { (void)edx; unsigned char* g = MA_P(pl, 0x24); if (!g[0x2600] && g[0x1745] < 20 && (0xE405Fu >> g[0x1745] & 1)) return 4; int n = MA_I(g, 0x9C8); if (g[0x9CC] || n <= 0) return g_ma_roll_o(pl, value);
    n--; int r = ma_roll_r(pl, value, *(unsigned*)(g + 8 + 4 * n)); if (g_ma_ver) { char o = g_ma_roll_o(pl, value); g_ma_n[0]++; if (o != r || MA_I(g, 0x9C8) != n) { g_ma_n[1]++; sh_note("a skill roll", value, r); } return o; } *(int*)(g + 0x9C8) = n; return (char)r; }
/* roll1_core and ma_roll in one piece, for the ordinary roll of the mod's wrapper (roll1_wrap) */
static __attribute__((always_inline)) inline char ma_roll_q(unsigned char* pl, int value) { short v = (short)value; if (g_roll1_orig != (roll1_fn)(void*)ma_roll || g_ma_ver || v > 1000 || (g_star_apply && g_star_rolls_on && v > g_star_base)) return roll1_core(pl, value);
    unsigned char* g = MA_P(pl, 0x24); if (!g[0x2600] && g[0x1745] < 20 && (0xE405Fu >> g[0x1745] & 1)) return 4; int n = MA_I(g, 0x9C8); if (g[0x9CC] || n <= 0) return g_ma_roll_o(pl, value); n--; char r = (char)ma_roll_r(pl, value, *(unsigned*)(g + 8 + 4 * n)); *(int*)(g + 0x9C8) = n; return r; }
/* [speed] match_space=1  0xAE1A70, how tight is it around a man: the engine measures the way to every opponent in the nine squares around him with 34, 67 and 166 as limits (whole numbers, rounded down). Here the squares of the ways */
SH_USED void* g_ma_space_o; typedef char (__thiscall *ma_space_fn)(void*, const void*);
MQ_PURE unsigned ma_cell(const unsigned char* c, int k, int o, unsigned x, unsigned y) { unsigned n = 0; unsigned char* const* l = (unsigned char* const*)(c - 0x30 + 0x17 * o); do { const unsigned char* q = *l++; if (q[0x66A] & 1) continue; unsigned dx = (unsigned)MA_I(q, 0x10) - x, dy = (unsigned)MA_I(q, 0x14) - y, d = dx * dx + dy * dy; if (d < 166 * 166) n += d < 34 * 34 ? 6 : d < 67 * 67 ? 3 : 1; } while (--k); return n; }
/* c = the number of men in a square; +0x30 for side 1's list at +0, +0x31 for side 0's at +0x18. He stands in square a (0..11), b (0..4), looked at by the caller */
MQ_PURE int ma_space_c(const unsigned char* e, const unsigned char* p, int a, int b) { int o = p[0x664] == 0, k; unsigned x = MA_I(p, 0x10), y = MA_I(p, 0x14), n = 0; const unsigned char *c = e + (0x36 * 0x34 + 0x30) + o + (a * 5 + b) * 0x34, *z = a < 11 ? c + 5 * 0x34 : c; if (a) c -= 5 * 0x34;
    for (; c <= z; c += 5 * 0x34) { if (b && (k = (signed char)c[-0x34]) > 0) n += ma_cell(c - 0x34, k, o, x, y); if ((k = (signed char)c[0]) > 0) n += ma_cell(c, k, o, x, y); if (b < 4 && (k = (signed char)c[0x34]) > 0) n += ma_cell(c + 0x34, k, o, x, y); }
    return (unsigned char)n; }
static SD_NOFP int __fastcall ma_space(unsigned char* e, void* edx, const unsigned char* p) { (void)edx; int a, b; if (!p || (a = p[0x673]) > 11 || (b = p[0x674]) > 4) return ((ma_space_fn)g_ma_space_o)(e, p) & 255; int r = ma_space_c(e, p, a, b); if (g_ma_ver) { int o = ((ma_space_fn)g_ma_space_o)(e, p) & 255; g_ma_n[0]++; if (o != r) { g_ma_n[1]++; sh_note("space around a man", o, r); } } return r; }
/* [speed] match_puck=1   0xB0CBA0, a step of the puck (or of a man with it) against boards and nets. Nothing can happen when it ends on the ice, away from the round corners, and passes the net on that side further away than any piece of it reaches (108):
   then every one of the engine's questions says no and nothing is written. a = x0, y0, height, x*, y*, height*, direction*, speed*, .., .., flag, man */
SH_USED void* g_ma_puck_o; static unsigned g_ma_pn[2];
SH_USED SD_NOFP int __cdecl ma_puck(const unsigned char* g, const int* a) { int x = *(const int*)a[3], y = *(const int*)a[4], top = MA_I(g, 0x18), bot = MA_I(g, 0x1C), left = MA_I(g, 0x20), right = MA_I(g, 0x24); g_ma_pn[0]++; if (x <= left || y <= top || x >= right || y >= bot || *(const unsigned short*)a[6] >= 360) return 0;
    if (!((y > top + 260 && y < bot - 260) || (x > left + 260 && x < right - 260))) return 0;
    if ((a[10] & 255) || x < MA_I(g, 0x38) || x > MA_I(g, 0x3C)) { int b[7] = { a[0], a[1], x, y, MA_I(g, x > MA_I(g, 0x10) ? 0x34 : 0x30), MA_I(g, 0x14), 120 }; if (!mq_apart(b)) return 0; } g_ma_pn[1]++; return 1; }
typedef char (__thiscall *ma_puck_fn)(void*, int, int, int, int*, int*, int*, unsigned short*, int*, int*, int*, int, void*);
SH_USED SD_NOFP int __cdecl ma_puck_v(unsigned char* g, const int* a) { int no = ma_puck(g, a), w[7]; for (int i = 0; i < 7; i++) w[i] = i == 3 ? *(unsigned short*)a[6] : *(int*)a[3 + i]; int r = ((ma_puck_fn)g_ma_puck_o)(g, a[0], a[1], a[2], (int*)a[3], (int*)a[4], (int*)a[5], (unsigned short*)a[6], (int*)a[7], (int*)a[8], (int*)a[9], a[10], (void*)a[11]) & 255;
    if (no) { g_ma_n[0]++; int bad = r; for (int i = 0; i < 7; i++) bad |= w[i] != (i == 3 ? *(unsigned short*)a[6] : *(int*)a[3 + i]); if (bad) { g_ma_n[1]++; sh_note("a step of the puck", a[0], a[1]); } } return r; }
__attribute__((naked)) static void ma_puck_stub(void) { __asm__ volatile("pushl %ecx\n\t leal 8(%esp),%eax\n\t pushl %eax\n\t pushl %ecx\n\t call _ma_puck\n\t addl $8,%esp\n\t popl %ecx\n\t testl %eax,%eax\n\t je 1f\n\t xorl %eax,%eax\n\t ret $0x30\n1:\n\t jmp *_g_ma_puck_o"); }
__attribute__((naked)) static void ma_puck_vstub(void) { __asm__ volatile("leal 4(%esp),%eax\n\t pushl %eax\n\t pushl %ecx\n\t call _ma_puck_v\n\t addl $8,%esp\n\t ret $0x30"); }
/* [speed] match_off=1    0xB0FCE0, is this place off the ice: outside the boards, or in a corner more than 260 from the middle of its circle (whole number, rounded down) */
SH_USED void* g_ma_off_o; typedef char (__thiscall *ma_off_fn)(const void*, int, int, int);
/* in: that much further in. For rinks at least 520 long and wide (they are about 2,000 by 850); match_verify=1 would tell */
MQ_PURE int ma_off_c(const unsigned char* g, int x, int y, int in) { int l = MA_I(g, 0x20), t = MA_I(g, 0x18), r = MA_I(g, 0x24), b = MA_I(g, 0x1C); if (x <= l || y <= t || x >= r || y >= b) return 1; int dx = x - l - 260, dy = y - t - 260; if (dx > 0 && (dx = x - r + 260) < 0) return 0; if (dy > 0 && (dy = y - b + 260) < 0) return 0; in = 261 - in; return in <= 0 || dx * dx + dy * dy >= in * in; }
static SD_NOFP int __fastcall ma_off(const unsigned char* g, void* edx, int x, int y, int in) { (void)edx; return ma_off_c(g, x, y, in); }
static SD_NOFP int __fastcall ma_off_x(const unsigned char* g, void* edx, int x, int y, int in) { (void)edx; int w = ((ma_off_fn)g_ma_off_o)(g, x, y, in) & 255, o = ma_off_c(g, x, y, in); g_ma_n[0]++; if (w != o) { g_ma_n[1]++; sh_note("off the ice", x, y); } return w; }
static void matchask_install(void) { if (!g_ini[0]) return; g_ma_ver = g_mq_ver; int on[5] = { 0 }; unsigned char* h = VA(0xB1B9B0);
    static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, f[6] = { 0x83, 0xEC, 0x08, 0x53, 0x55, 0x56 }, sp[6] = { 0x83, 0xEC, 0x20, 0x53, 0x55, 0x56 }, pk[7] = { 0x83, 0xEC, 0x5C, 0x8B, 0x44, 0x24, 0x78 }, ro[8] = { 0x56, 0x57, 0x8B, 0x7D, 0x24, 0x80, 0xBF, 0x00 };
    if (sh_on("match_ask") && h[0] == 0xE9 && h + 5 + *(int*)(h + 1) == (unsigned char*)gs_slider && !memcmp(VA(0xB1B8C0), f, 6)) { g_ma_sl = (ma_sl_fn)gs_slider; g_ma_fl = (ma_fl_fn)VA(0xB1B8C0); on[0] = (g_ma_ask_o = detour(0x7226C0, s, 6, g_ma_ver ? (void*)ma_ask_v : (void*)ma_ask_c, "speed: may he go (0xB226C0)")) != 0; }
    if (sh_on("match_roll") && g_roll1_orig && !memcmp(VA(0xB11F96), ro, 8)) { g_ma_roll_o = (ma_roll_fn)g_roll1_orig; g_roll1_orig = (roll1_fn)(void*)ma_roll; on[1] = 1; }
    if (sh_on("match_space")) on[2] = (g_ma_space_o = detour(0x6E1A70, sp, 6, (void*)ma_space, "speed: space around a man (0xAE1A70)")) != 0;
    if (sh_on("match_puck")) on[3] = (g_ma_puck_o = detour(0x70CBA0, pk, 7, g_ma_ver ? (void*)ma_puck_vstub : (void*)ma_puck_stub, "speed: a step of the puck (0xB0CBA0)")) != 0;
    static const unsigned char of[8] = { 0x53, 0x55, 0x8B, 0xC1, 0x8B, 0x4C, 0x24, 0x0C }; if (sh_on("match_off")) on[4] = (g_ma_off_o = detour(0x70FCE0, of, 8, g_ma_ver ? (void*)ma_off_x : (void*)ma_off, "speed: off the ice (0xB0FCE0)")) != 0;
    logf_("speed ask: may he go %d, skill roll %d, space %d, puck %d, off the ice %d, in the middle %d, verify %d", on[0], on[1], on[2], on[3], on[4], g_wy_q, g_ma_ver); }

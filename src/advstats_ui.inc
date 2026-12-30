/* Advanced stats on the game's own screens (STATS_UI_MAP.md), every league.
   1. League > Player Stats: the "Filter" dropdown gets " Advanced", " Advanced Defensemen", " Per 60 Minutes" and " Advanced Goalies". Each is a
      column list like the vanilla ones (bytes at 0xF81650, 0xFF ends it) with new stat types 0x40..; the engine's own table, header buttons, sorting,
      "Teams" filter, stage filter, arrows and print / export work on them. The four stat functions answer for the new types, vanilla types are untouched.
   2. Player profile (history tab and the season box): the same stats as extra columns after the first nine, reached with the vanilla arrow.
   Per-60, hits, blocks, penalties come from the engine's own season record; expected goals and on-ice numbers from advstats.inc (adv_get).
   Rate stats rank only players with a fair share of the leader's ice time; the number itself is always shown. No data = "-". [stats] ui=1 min_toi_pct=25 */
#include "advstats_api.h"
/* the API has on-ice shot attempts but no on-ice shots on goal, so PDO is made from attempts (still 100 = average). If the row ever gets them, define these three. */
#ifndef ADVUI_SF
#define ADVUI_SF(r) ((r)->sf)
#define ADVUI_SA(r) ((r)->sa_on)
#define ADVUI_PDO_NAME "On-Ice Shooting % + Save % At Even Strength (100 = Average)"
#endif
enum { AT_FIRST = 0x40, AT_G60 = 0x40, AT_A60, AT_P60, AT_S60, AT_H60, AT_B60, AT_TK60, AT_GV60, AT_PND, AT_PNT, AT_PNN, AT_IXG, AT_GMX, AT_IXG60, AT_XGF, AT_XGA, AT_XGP, AT_CFP, AT_GFP, AT_PDO, AT_OZP,
       AT_GXGA, AT_GSAX, AT_GSAX60, AT_XSV, AT_DSV, AT_SA60, AT_END };   /* must stay below 0x80: the engine sign-extends the type */
typedef struct { const char *shrt, *full, *fmt; unsigned char rate, sgn, low, goalie; } av_def_t;   /* rate: needs ice time to rank; sgn: can be below 0; low: a small number is good */
static const av_def_t g_av[AT_END - AT_FIRST] = {
    { "G/60", "Goals Per 60 Minutes", "%.2f", 1 }, { "A/60", "Assists Per 60 Minutes", "%.2f", 1 }, { "P/60", "Points Per 60 Minutes", "%.2f", 1 }, { "S/60", "Shots Per 60 Minutes", "%.1f", 1 },
    { "H/60", "Hits Per 60 Minutes", "%.1f", 1 }, { "B/60", "Shots Blocked Per 60 Minutes", "%.1f", 1 }, { "TA/60", "Takeaways Per 60 Minutes", "%.2f", 1 }, { "GA/60", "Giveaways Per 60 Minutes", "%.2f", 1 },
    { "PnD", "Penalties Drawn", "%.0f" }, { "PnT", "Penalties Taken", "%.0f" }, { "Pn+/-", "Net Penalties (Drawn - Taken)", "%+.0f", 0, 1 },
    { "ixG", "Individual Expected Goals", "%.1f" }, { "G-xG", "Goals Above Expected", "%+.1f", 0, 1 }, { "xG/60", "Individual Expected Goals Per 60 Minutes", "%.2f", 1 },
    { "xGF", "Expected Goals For While On Ice (Even Strength)", "%.1f" }, { "xGA", "Expected Goals Against While On Ice (Even Strength)", "%.1f" }, { "xG%", "Share Of Expected Goals While On Ice (Even Strength)", "%.1f", 1 },
    { "CF%", "Share Of Shot Attempts While On Ice (Corsi, Even Strength)", "%.1f", 1 }, { "GF%", "Share Of Goals While On Ice (Even Strength)", "%.1f", 1 }, { "PDO", ADVUI_PDO_NAME, "%.1f", 1 }, { "OZ%", "Offensive Zone Faceoff Share While On Ice (Zone Starts)", "%.1f", 1 },
    { "xGA", "Expected Goals Against", "%.1f", 0, 0, 0, 1 }, { "GSAx", "Goals Saved Above Expected", "%+.1f", 0, 1, 0, 1 }, { "GSA60", "Goals Saved Above Expected Per 60 Minutes", "%+.2f", 1, 1, 0, 1 },
    { "xSV%", "Expected Save Percentage (Shot Quality Faced)", "%.3f", 1, 0, 0, 1 }, { "SV+/-", "Save Percentage Above Expected", "%+.3f", 1, 1, 0, 1 }, { "SA/60", "Shots Against Per 60 Minutes", "%.1f", 1, 0, 0, 1 } };
/* column lists; vanilla types: 01 GP, 02 G, 03 GA, 08 W, 0D average rating, 1E giveaways, 1F takeaways, 2B GAA, 2C SV%, 2D shots against, 2E average ice time */
static const unsigned char g_avl_adv[] = { 0x01, 0x02, AT_IXG, AT_GMX, AT_XGF, AT_XGA, AT_XGP, AT_CFP, AT_GFP, AT_PDO, AT_OZP, AT_PND, AT_PNT, AT_PNN, 0x2E, 0x0D, 0x1F, 0x1E, 0xFF, 0xFF };
static const unsigned char g_avl_p60[] = { 0x01, 0x2E, AT_G60, AT_A60, AT_P60, AT_S60, AT_IXG60, AT_H60, AT_B60, AT_TK60, AT_GV60, 0x0F, 0x0D, 0xFF, 0xFF };
static const unsigned char g_avl_gk[] = { 0x01, 0x08, 0x2C, AT_XSV, AT_DSV, 0x2B, AT_GXGA, 0x03, AT_GSAX, AT_GSAX60, 0x2D, AT_SA60, 0x0D, 0xFF, 0xFF };
/* the dropdown lines: filter value (vanilla uses -1..-5), the vanilla position filter behind it (6 = every skater, 2 = defensemen, 1 = goalies), first sort column */
static const struct { short f, pos; unsigned char sort; const unsigned char* list; const char *line, *title; } g_avf[4] = {
    { -6, 6, AT_XGP, g_avl_adv, " Advanced", "Advanced" }, { -7, 2, AT_XGP, g_avl_adv, " Advanced Defensemen", "Advanced Defensemen" },
    { -8, 6, AT_P60, g_avl_p60, " Per 60 Minutes", "Skaters" }, { -9, 1, AT_GSAX, g_avl_gk, " Advanced Goalies", "Advanced Goalies" } };
static int avf_find(int f) { for (int i = 0; i < 4; i++) if (g_avf[i].f == (short)f) return i; return -1; }
static int av_is(int t) { t &= 0xFF; return t >= AT_FIRST && t < AT_END; }
static int g_av_on, g_av_pct = 25;

/* ---- one player's numbers, from either engine record ---- */
typedef struct { int gp, g, a, sog, toi, hit, blk, tk, gv, pnd, pnt, ga, sv, hv, star; advrow_t r;  double oz; } av_src_t;
static int av_u16(const unsigned char* p) { return *(const unsigned short*)p; }
static int av_pen(int minors, int majors, int match, int fights) { int m = majors - fights; return minors + (m > 0 ? m : 0) + match; }   /* a fighting major costs no power play */
/* the "competition id" of advstats.inc: the UID (competition+0xC, 11000 = NHL) or the index (+8), whichever has rows; decided on a UID no index can reach, then kept */
static int g_av_mode = 2;   /* 0 not known yet, 1 UID, 2 index */
static int av_key(unsigned char* comp, int year) { static int ly = -1, lk = -1; static unsigned char* lc; static DWORD lt; DWORD now = GetTickCount(); int uid = *(int*)(comp + 0xC), idx = *(int*)(comp + 8);
    if (g_av_mode) return g_av_mode == 1 ? uid : idx; if (comp == lc && year == ly && now - lt < 2000) return lk;
    lc = comp; ly = year; lt = now; lk = adv_count(year, uid) > 0 ? uid : adv_count(year, idx) > 0 ? idx : -1; if (lk != -1 && uid > 5000) g_av_mode = lk == uid ? 1 : 2; return lk; }
/* stage 0 = regular season. The mod's row is not split by stage, so playoff and other stage lists show "-" for expected-goal columns instead of a wrong number */
static double g_av_oz = -1;   /* offensive-zone share of his non-neutral faceoffs, from the real faceoff spots */
static int av_adv(int pid, int year, unsigned char* comp, int stage, advrow_t* r) {
    if (pid < 0 || stage != 0 || !comp || !readable(comp, 0x10)) return 0; int k = av_key(comp, year); if (k == -1) return 0; memset(r, 0, sizeof *r); advx_t x; if (!adv_get_ex(pid, year, k, 0, r, &x) || r->gp <= 0) return 0; r->xgf = x.xgf_es; r->xga = x.xga_es; r->cf = x.cf_es; r->ca = x.ca_es; r->gf = r->gf_es; r->ga = r->ga_es; { slrec_t z; g_av_oz = sl_get(pid, year, k, 0, &z) && z.zs[0] + z.zs[2] >= 5 ? 100.0 * z.zs[0] / (z.zs[0] + z.zs[2]) : -1; } return 1; }   /* on-ice numbers at even strength, like the public stat sites */
/* the drawn count of the engine is only kept by its fast simulation, so the mod's own is used when it saw more */
static void av_merge(av_src_t* s) { if (s->hv && s->r.pen_d > s->pnd) s->pnd = s->r.pen_d; }
static int av_val(const av_src_t* s, int t, double* v) {
    const advrow_t* r = &s->r; double h = s->toi / 3600.0, rt = (r->toi_es + r->toi_pp + r->toi_sh) / 3600.0; int ok = s->toi >= 60, hv = s->hv; *v = 0;
#define PER60(x) do { if (!ok) return 0; *v = (x) / h; return 1; } while (0)
    switch (t & 0xFF) {
    case AT_G60: PER60(s->g); case AT_A60: PER60(s->a); case AT_P60: PER60(s->g + s->a); case AT_S60: PER60(s->sog); case AT_H60: PER60(s->hit); case AT_B60: PER60(s->blk);
    case AT_TK60: PER60(s->tk); case AT_GV60: PER60(s->gv); case AT_SA60: PER60(s->sv + s->ga);
    case AT_PND: *v = s->pnd; return s->gp > 0; case AT_PNT: *v = s->pnt; return s->gp > 0; case AT_PNN: *v = s->pnd - s->pnt; return s->gp > 0;
    case AT_IXG: *v = r->ixg; return hv; case AT_GMX: *v = r->g - r->ixg; return hv;      /* goals counted over the same games as the expected goals */
    case AT_IXG60: if (!hv || rt < 1 / 60.0) return 0; *v = r->ixg / rt; return 1;
    case AT_XGF: *v = r->xgf; return hv; case AT_XGA: *v = r->xga; return hv;
    case AT_XGP: if (!hv || r->xgf + r->xga < 0.01f) return 0; *v = 100.0 * r->xgf / (r->xgf + r->xga); return 1;
    case AT_CFP: if (!hv || r->cf + r->ca <= 0) return 0; *v = 100.0 * r->cf / (r->cf + r->ca); return 1;
    case AT_GFP: if (!hv || r->gf + r->ga <= 0) return 0; *v = 100.0 * r->gf / (r->gf + r->ga); return 1;
    case AT_OZP: if (!hv || s->oz < 0) return 0; *v = s->oz; return 1;
    case AT_PDO: { int sf = ADVUI_SF(r), sa = ADVUI_SA(r); if (!hv || sf <= 0 || sa <= 0) return 0; *v = 100.0 * ((double)r->gf_es / sf + 1.0 - (double)r->ga_es / sa); return 1; }
    case AT_GXGA: *v = r->gxga; return hv && r->sa > 0; case AT_GSAX: *v = r->gxga - r->gals_ga; return hv && r->sa > 0;
    case AT_GSAX60: if (!hv || r->sa <= 0 || rt < 1 / 60.0) return 0; *v = (r->gxga - r->gals_ga) / rt; return 1;
    case AT_XSV: if (!hv || r->sa <= 0) return 0; *v = 1.0 - r->gxga / r->sa; return 1; case AT_DSV: if (!hv || r->sa <= 0) return 0; *v = (r->gxga - r->gals_ga) / r->sa; return 1; }
#undef PER60
    return 0; }
/* vanilla writes ".." of at most a few characters into buffers of 200 bytes and more */
static void av_text(char* out, const av_src_t* s, int t) { double v; if (!s || !av_val(s, t, &v)) { out[0] = '-'; out[1] = 0; return; }
    const char* f = g_av[(t & 0xFF) - AT_FIRST].fmt; if (v > 99999) v = 99999; if (v < -99999) v = -99999; if (v < 0 && v > -0.0005) v = 0;
    int n = snprintf(out, 24, f, v); if (n < 0 || n > 22) { out[0] = '-'; out[1] = 0; return; } if (s->star) { out[n] = '*'; out[n + 1] = 0; } }

/* ---- the league leaderboard: COMP_STATS 88-byte records ---- */
static unsigned char* av_db(int tab, int i) { unsigned char* db = *(unsigned char**)VA(0xF815B0); if (i < 0 || !db || !readable(db, 0x50)) return 0; unsigned char* e = *(unsigned char**)(db + tab); if (!e || !readable(e, 12)) return 0;
    unsigned char* v = *(unsigned char**)(e + 8); if (!v || !readable(v, 8)) return 0; unsigned char **b = *(unsigned char***)v, **z = *(unsigned char***)(v + 4); if (!b || z < b || i >= z - b || !readable(b + i, 4)) return 0; unsigned char* o = b[i]; return o && readable(o, 0x40) ? o : 0; }   /* as at 0xB60765: +0x38 clubs, +0x44 people, +0x4C player data */
static int av_year(unsigned char* club) { int d, a, s = adv_date(&d, &a); return club && s ? adv_club_season(*(int*)(club + 8), s) : -1; }   /* the season the history tab files this club's games under */
static unsigned char* av_cs_comp(unsigned char* cs) { unsigned char* st = readable(cs + 0x2FD4, 4) ? *(unsigned char**)(cs + 0x2FD4) : 0; if (!st || !readable(st, 8)) return 0; st = *(unsigned char**)(st + 4); return st && readable(st, 0x40) ? st : 0; }
static int av_is_gk(const unsigned char* rec) { typedef unsigned (__thiscall *pos_fn)(void*); unsigned char* pd = av_db(0x4C, *(const int*)rec); return pd ? ((pos_fn)VA(0xB742B0))(pd) & 1 : 0; }   /* the test the engine's own filter makes at 0xB60826 */
static void av_from_rec(av_src_t* s, const unsigned char* c, unsigned char* comp, int year) { memset(s, 0, sizeof *s);
    s->gp = c[0xC]; s->g = c[0xD]; s->ga = av_u16(c + 0xE); s->a = c[0x12]; s->sog = av_u16(c + 0x24); s->toi = av_u16(c + 0x26) * 60 + c[0x28]; s->blk = s->sv = av_u16(c + 0x3E); s->hit = av_u16(c + 0x40);
    s->tk = av_u16(c + 0x42); s->gv = av_u16(c + 0x44); s->pnd = av_u16(c + 0x4C); s->pnt = av_pen(av_u16(c + 0x4E), c[0x50], c[0x52], c[0x54]);
    unsigned char* P = av_db(0x44, *(const int*)(c + 4)); if (P) s->hv = av_adv(*(int*)(P + 8), year, comp, *(const short*)(c + 0xA), &s->r); s->oz = g_av_oz; av_merge(s); }
/* sort values: worked out once per list, because the engine's comparator asks for both values on every comparison. The table only grows and is reused. */
typedef struct { int key, stage; float v; } av_ent_t; static av_ent_t* g_ave; static unsigned g_ave_cap; static unsigned char* g_ave_cs; static int g_ave_type = -1, g_ave_stage = -1;
static unsigned av_slot(int key, int stage) { unsigned h = ((unsigned)key * 2654435761u) ^ ((unsigned)stage * 40503u); return (h ^ (h >> 15)) & (g_ave_cap - 1); }
static int av_build(unsigned char* cs, int type, int stage, int team) {
    g_ave_cs = 0; type &= 0xFF; if (!av_is(type) || !readable(cs, 0x2C)) return 0; int n = *(int*)(cs + 0x24); unsigned char* a = *(unsigned char**)(cs + 0x1C); if (!a || n <= 0 || n > 200000 || !readable(a, (unsigned)n * 0x58)) return 0;
    unsigned cap = 1024; while (cap < (unsigned)n * 2) cap <<= 1;
    if (cap > g_ave_cap) { av_ent_t* p = (av_ent_t*)realloc(g_ave, cap * sizeof *p); if (!p) return 0; g_ave = p; g_ave_cap = cap; }
    for (unsigned i = 0; i < g_ave_cap; i++) g_ave[i].key = -1;
    const av_def_t* d = &g_av[type - AT_FIRST]; unsigned char* comp = av_cs_comp(cs); int year = -1, top = 0;
    for (int i = 0; i < n; i++) { unsigned char* c = a + i * 0x58; if (*(short*)(c + 0xA) != stage || c[0xC] == 0) continue; if (year < 0) year = av_year(av_db(0x38, *(short*)(c + 8)));
        if (d->rate) { int t = av_u16(c + 0x26) * 60 + c[0x28]; if (t > top && av_is_gk(c) == d->goalie) top = t; } }
    for (int i = 0; i < n; i++) { unsigned char* c = a + i * 0x58; if (*(short*)(c + 0xA) != stage || c[0xC] == 0 || *(int*)c < 0) continue; if (av_is_gk(c) != d->goalie) continue;
        av_src_t s; av_from_rec(&s, c, comp, year); double v; float f;
        if (!av_val(&s, type, &v)) f = team ? -2e6f : 0.0f;                                             /* 0 = left out of a league list, as vanilla does; a team list keeps everybody, so they go last */
        else if (d->rate && (double)s.toi * 100 < (double)top * g_av_pct) f = team ? (float)(-1e6 + (d->low ? -v : v)) : 0.0f;
        else { if (d->low) v = 1000.0 - v; f = (float)v; if (d->sgn && f == 0.0f) f = 1e-6f; }          /* an honest zero in a list with negative numbers stays in */
        unsigned h = av_slot(*(int*)c, stage); while (g_ave[h].key != -1 && !(g_ave[h].key == *(int*)c && g_ave[h].stage == stage)) h = (h + 1) & (g_ave_cap - 1); g_ave[h].key = *(int*)c; g_ave[h].stage = stage; g_ave[h].v = f; }
    g_ave_cs = cs; g_ave_type = type; g_ave_stage = stage; return 1; }
/* COMP_STATS::get_player_stat_value 0xB5E6F0 for our types; the float comes back as its bits */
__attribute__((used)) int __cdecl av_value(unsigned char* cs, unsigned char* rec, int type, int stage) { union { float f; int i; } u; u.f = 0; type &= 0xFF; if (!rec || !readable(rec, 0x58)) return 0; stage = (short)stage;
    if (stage < 0) stage = *(short*)(rec + 0xA); if ((cs != g_ave_cs || type != g_ave_type || stage != g_ave_stage) && !av_build(cs, type, stage, 0)) return 0;
    if (*(int*)rec < 0) return 0; int st = *(short*)(rec + 0xA); unsigned h = av_slot(*(int*)rec, st); for (unsigned k = 0; k < g_ave_cap && g_ave[h].key != -1; k++, h = (h + 1) & (g_ave_cap - 1)) if (g_ave[h].key == *(int*)rec && g_ave[h].stage == st) { u.f = g_ave[h].v; break; }
    return u.i; }
static void* g_av_val_tr;
__attribute__((naked)) static void av_value_stub(void) { __asm__ volatile(   /* ECX = COMP_STATS; stack: record, type, stage, flag; ret 0x10, result in XMM0 */
    "movb 8(%%esp),%%al\n\t cmpb $0x40,%%al\n\t jl 1f\n\t cmpb %1,%%al\n\t jge 1f\n\t"
    "pushl 12(%%esp)\n\t pushl 12(%%esp)\n\t pushl 12(%%esp)\n\t pushl %%ecx\n\t call _av_value\n\t addl $16,%%esp\n\t movd %%eax,%%xmm0\n\t ret $0x10\n"
    "1:\n\t jmp *%0\n\t" :: "m"(g_av_val_tr), "i"(AT_END)); }
/* COMP_STATS::get_player_stats_list 0xB60560: our filters are a vanilla position filter plus a column list; our types are always sorted afresh */
typedef void* (__fastcall *av_list_fn)(unsigned char*, void*, int, int*, int, int, int, int, int, int); static av_list_fn g_av_list_tr;
static void* __fastcall av_list(unsigned char* cs, void* edx, int type, int* count, int limit, int filter, int stage, int team, int f0, int f1) {
    int k = avf_find(filter); if (k >= 0) filter = g_avf[k].pos;
    if (av_is(type)) { if (!av_build(cs, type, (short)stage, (short)team != -1)) { *count = 0; return 0; } cs[0x28] = 0xFF; }   /* +0x28 = the type the array is sorted by */
    return g_av_list_tr(cs, edx, type, count, limit, filter, stage, team, f0, f1); }
/* COMP_STATS::get_player_stat_string 0xB5F5F0 */
typedef char (__fastcall *av_str_fn)(unsigned char*, void*, unsigned char*, int, char*, int, int); static av_str_fn g_av_str_tr;
static char __fastcall av_string(unsigned char* cs, void* edx, unsigned char* rec, int type, char* buf, int x, int y) {
    if (!av_is(type) || !buf) return g_av_str_tr(cs, edx, rec, type, buf, x, y); if (!rec || !readable(rec, 0x58) || av_is_gk(rec) != g_av[(type & 0xFF) - AT_FIRST].goalie) { av_text(buf, 0, type); return 1; }
    av_src_t s; av_from_rec(&s, rec, av_cs_comp(cs), av_year(av_db(0x38, *(short*)(rec + 8)))); av_text(buf, &s, type); return 1; }
/* names: ECX = type, EDX = buffer, one more argument that the caller removes. The first 8 bytes of the vanilla function test the buffer and branch away. */
typedef char (__fastcall *av_name_fn)(int, char*); static av_name_fn g_av_cl, g_av_cs, g_av_pl, g_av_ps;
static char av_put(char* b, const char* s) { int i = 0; for (; s[i] && i < 60; i++) b[i] = s[i]; b[i] = 0; return 1; }
static char __fastcall av_c_long(int t, char* b) { return b && av_is(t) ? av_put(b, g_av[(t & 0xFF) - AT_FIRST].full) : g_av_cl(t, b); }
static char __fastcall av_c_short(int t, char* b) { return b && av_is(t) ? av_put(b, g_av[(t & 0xFF) - AT_FIRST].shrt) : g_av_cs(t, b); }
static char __fastcall av_p_long(int t, char* b) { return b && av_is(t) ? av_put(b, g_av[(t & 0xFF) - AT_FIRST].full) : g_av_pl(t, b); }
static char __fastcall av_p_short(int t, char* b) { return b && av_is(t) ? av_put(b, g_av[(t & 0xFF) - AT_FIRST].shrt) : g_av_ps(t, b); }

/* ---- the Filter dropdown (0x590E6F, right after " Penalties") ---- */
static void av_row(int flag, int style, int ev, const char* text, int val, int menu) { typedef short (__thiscall *row_fn)(void*, int, int, int, int, int, int, int, int, int, int, int, int, const char*, int, int, int, int, int, int, int, int, int, int, int);
    int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return; void* scr = *(void**)(VA(0xFDD934) + u * 0x690); if (!scr) return;
    ((row_fn)VA(0xC7FED0))(scr, flag, 0, 0, 0, 0, 0, 0, style, av_u16(VA(0xFD8C44)), 1, 3, av_u16(VA(0xFD8CC8)), text, 0, ev, val, menu, 0, 0, 0, 0, 0, 0, 0); }
static void av_tabs(int cur);   /* payoffer.inc: the same lists as buttons */
__attribute__((used)) void __cdecl av_menu(int menu, int cur, const char* stage, const char* type, char* title) { if (!g_av_on) return; menu &= 0xFFFF;
    av_row(1, 0x800000, 0, 0, 0, menu);                                                                 /* the separator line drawn before " Special Teams" */
    for (int i = 0; i < 4; i++) { int on = (short)cur == g_avf[i].f; av_row(on ? 0x1001 : 2, 0, 0x1A, g_avf[i].line, g_avf[i].f, menu); if (on) snprintf(title, 200, "%.60s - %.60s (%s)", stage, type, g_avf[i].title); }   }
static void* g_av_fmt;
__attribute__((naked)) static void av_menu_stub(void) { __asm__ volatile(   /* two arguments pushed + return address = 0xC; frame: title +0xB8, type name +0x208, stage name +0x460; EDI = filter, ESI = the dropdown's row */
    "leal 0xc4(%%esp),%%eax\n\t leal 0x214(%%esp),%%ecx\n\t leal 0x46c(%%esp),%%edx\n\t pushl %%eax\n\t pushl %%ecx\n\t pushl %%edx\n\t pushl %%edi\n\t pushl %%esi\n\t call _av_menu\n\t addl $20,%%esp\n\t jmp *%0\n\t" :: "m"(g_av_fmt)); }
/* which column list a filter uses: the table (0x59135C) and the right arrow (0x5960A4) */
__attribute__((used)) const unsigned char* __cdecl av_cols(int filter) { int k = avf_find(filter); return k < 0 ? 0 : g_avf[k].list; }
static void *g_av_t1, *g_av_t2, *g_av_t3, *g_av_s1, *g_av_s2, *g_av_f1, *g_av_f2;
__attribute__((naked)) static void av_cols_stub(void) { __asm__ volatile("pushl %%edi\n\t call _av_cols\n\t addl $4,%%esp\n\t testl %%eax,%%eax\n\t jz 1f\n\t movl %%eax,%%ecx\n\t jmp *%0\n1:\n\t cmpw $1,%%di\n\t je 2f\n\t jmp *%1\n2:\n\t jmp *%2\n\t" :: "m"(g_av_t1), "m"(g_av_t2), "m"(g_av_t3)); }
__attribute__((naked)) static void av_right_stub(void) { __asm__ volatile("movzwl %%ax,%%eax\n\t pushl %%eax\n\t pushl %%eax\n\t call _av_cols\n\t addl $4,%%esp\n\t testl %%eax,%%eax\n\t jz 1f\n\t movl %%eax,%%esi\n\t addl $4,%%esp\n\t jmp *%0\n1:\n\t popl %%eax\n\t cmpw $1,%%ax\n\t jmp *%1\n\t" :: "m"(g_av_s1), "m"(g_av_s2)); }
/* a filter was picked (0x595F9A): which column to sort by. BX = old filter, AX = new; 0 = vanilla decides */
__attribute__((used)) int __cdecl av_pick(int was, int now) { int k = avf_find(now); if (k >= 0) return g_avf[k].sort; if (avf_find(was) < 0) return 0; now = (short)now; return now == 1 || now == -3 ? 0x2C : now == -4 ? 0x14 : now == -5 ? 0x11 : 0x0F; }
__attribute__((naked)) static void av_pick_stub(void) { __asm__ volatile("movzwl %%ax,%%esi\n\t pushl %%esi\n\t pushl %%ebx\n\t call _av_pick\n\t addl $8,%%esp\n\t testl %%eax,%%eax\n\t jz 1f\n\t pushl $0\n\t pushl %%eax\n\t jmp *%0\n1:\n\t cmpw $-4,%%si\n\t jmp *%1\n\t" :: "m"(g_av_f1), "m"(g_av_f2)); }

/* ---- the player's profile: PLAYER_STATS_MANAGER 74-byte bodies. History records (88 bytes) are year, club, competition, body, ..., +0x54 = type << 3 ---- */
static struct { unsigned char *P, *body; int year, comp, kind; } g_avp;   /* set just before each cell is written: who, which season */
static struct { unsigned char* body; int year, comp, kind; av_src_t s; } g_avt[64]; static int g_avt_n;   /* rows of the history tab seen since its header was drawn, for its two total lines */
static void av_from_body(av_src_t* s, const unsigned char* b) { memset(s, 0, sizeof *s); if (*(short*)(b + 0x10) < 0) return;   /* a season from the database without the detail */
    s->gp = b[0]; s->g = b[1]; s->ga = av_u16(b + 2); s->a = b[6]; s->sog = av_u16(b + 0x18); s->toi = av_u16(b + 0x1A) * 60 + b[0x1C]; s->blk = s->sv = av_u16(b + 0x32); s->hit = av_u16(b + 0x34); s->tk = av_u16(b + 0x36); s->gv = av_u16(b + 0x38);
    s->pnd = av_u16(b + 0x3E); s->pnt = av_pen(av_u16(b + 0x40), b[0x42], b[0x44], b[0x48]); }
static int av_p_gk(unsigned char* P) { typedef unsigned (__thiscall *pos_fn)(void*); unsigned char* pd = P && readable(P, 0x80) ? *(unsigned char**)(P + 0x24) : 0; return pd && readable(pd, 0x68) ? ((pos_fn)VA(0xB742B0))(pd) & 1 : 0; }
static unsigned char* av_comp(int i) { typedef unsigned char* (__thiscall *cmp_fn)(void*, int); void* db = *(void**)VA(0xF815B0); if (i < 0 || !db) return 0; unsigned char* c = ((cmp_fn)VA(0x9C9810))(db, i); return c && readable(c, 0x40) ? c : 0; }   /* the call the history tab makes at 0x63EF60 */
static void av_add(av_src_t* t, const av_src_t* s, int adv) {
    if (s->toi >= 60) { t->gp += s->gp; t->g += s->g; t->a += s->a; t->sog += s->sog; t->toi += s->toi; t->hit += s->hit; t->blk += s->blk; t->tk += s->tk; t->gv += s->gv; t->pnd += s->pnd; t->pnt += s->pnt; t->ga += s->ga; t->sv += s->sv; }
    if (!adv || !s->hv) return; t->hv = 1; const advrow_t* r = &s->r; advrow_t* q = &t->r;
#define AD(f) q->f += r->f
    AD(gp); AD(toi_es); AD(toi_pp); AD(toi_sh); AD(g); AD(a1); AD(a2); AD(sog); AD(att); AD(ixg); AD(xgf); AD(xga); AD(cf); AD(ca); AD(gf); AD(ga); AD(sa); AD(gals_ga); AD(gxga);
#undef AD
}
typedef char (__fastcall *av_pstr_fn)(void*, void*, unsigned char*, int, char*, int, int, int, int); static av_pstr_fn g_av_pstr_tr, g_av_ptot_tr;
static char __fastcall av_pstr(void* psm, void* edx, unsigned char* body, int type, char* buf, int n, int a, int b, int c) {
    if (!av_is(type) || !buf) return g_av_pstr_tr(psm, edx, body, type, buf, n, a, b, c);
    if (!body || !readable(body, 74)) { av_text(buf, 0, type); return 1; }
    av_src_t s; av_from_body(&s, body);
    if (g_avp.body == body && g_avp.P) {
        if (av_p_gk(g_avp.P) != g_av[(type & 0xFF) - AT_FIRST].goalie && !((type & 0xFF) >= AT_PND && (type & 0xFF) <= AT_PNN)) { av_text(buf, 0, type); return 1; }
        if (s.toi >= 60) { s.hv = av_adv(*(int*)(g_avp.P + 8), g_avp.year, av_comp(g_avp.comp), g_avp.kind == 1 ? 0 : 1, &s.r); s.oz = g_av_oz; if (s.hv && s.r.gp > s.gp + 1) s.star = 1; else av_merge(&s); } }   /* traded: the mod keeps one line per season, so it covers both clubs ("*") */
    av_text(buf, &s, type);
    if (g_avt_n >= 0 && g_avt_n < 64 && g_avp.body == body && g_avp.kind != -1) { int i = 0; while (i < g_avt_n && g_avt[i].body != body) i++; if (i == g_avt_n) { g_avt[i].body = body; g_avt[i].year = g_avp.year; g_avt[i].comp = g_avp.comp; g_avt[i].kind = g_avp.kind; g_avt[i].s = s; g_avt_n++; } }
    g_avp.body = 0; return 1; }
/* total lines (0x748A10 reads a wider struct; ours are added up from the rows above). g_avp.comp = -1: career, else that competition */
static char __fastcall av_ptot(void* psm, void* edx, unsigned char* body, int type, char* buf, int n, int a, int b, int c) {
    if (!av_is(type) || !buf) return g_av_ptot_tr(psm, edx, body, type, buf, n, a, b, c); av_src_t t; memset(&t, 0, sizeof t); int comp = g_avp.kind == -2 ? g_avp.comp : -1, any = 0;
    for (int i = 0; i < g_avt_n; i++) { if (comp >= 0 && g_avt[i].comp != comp) continue; int dup = 0; for (int j = 0; j < i; j++) if (g_avt[j].year == g_avt[i].year && g_avt[j].comp == g_avt[i].comp && g_avt[j].kind == g_avt[i].kind && g_avt[j].s.hv) dup = 1; av_add(&t, &g_avt[i].s, !dup); any = 1; }
    av_text(buf, any ? &t : 0, type); return 1; }
__attribute__((used)) void __cdecl av_ctx_rec(unsigned char* P, unsigned char* body) { g_avp.body = 0; if (!P || !body || !readable(body - 6, 88)) return; unsigned char* h = body - 6; g_avp.P = P; g_avp.body = body; g_avp.year = *(short*)h; g_avp.comp = *(short*)(h + 4); g_avp.kind = h[0x54] >> 3; }
__attribute__((used)) void __cdecl av_ctx_sum(unsigned char* P, unsigned char* body, int year, int kind) { g_avp.body = 0; if (!P || !body || !readable(P, 0x80)) return; unsigned char* club = *(unsigned char**)(P + 0x34); unsigned char* c = club && readable(club, 0x34) ? *(unsigned char**)(club + 0x30) : 0;
    g_avt_n = 0; g_avp.P = P; g_avp.body = body; g_avp.year = (short)year; g_avp.comp = c && readable(c, 0x10) ? *(int*)(c + 8) : -1; g_avp.kind = kind & 0xFF; }
__attribute__((used)) void __cdecl av_ctx_tot(unsigned char* comp) { g_avp.body = 0; g_avp.kind = comp && readable(comp, 0x10) ? -2 : -3; g_avp.comp = g_avp.kind == -2 ? *(int*)(comp + 8) : -1; }
static void *g_av_ps_jmp, *g_av_pt_jmp;
/* the cells: 7 arguments + return address = 0x20 above the frame; ECX (the manager) goes on unchanged */
#define AV_GO "popl %%ecx\n\t jmp *%0\n\t"
__attribute__((naked)) static void av_cell_hist(void) { __asm__ volatile("pushl %%ecx\n\t pushl 8(%%esp)\n\t pushl 0x44(%%esp)\n\t call _av_ctx_rec\n\t addl $8,%%esp\n\t" AV_GO :: "m"(g_av_ps_jmp)); }      /* 0x63FD27: frame+0x1C = player */
__attribute__((naked)) static void av_cell_box1(void) { __asm__ volatile("pushl %%ecx\n\t pushl 8(%%esp)\n\t pushl %%edi\n\t call _av_ctx_rec\n\t addl $8,%%esp\n\t" AV_GO :: "m"(g_av_ps_jmp)); }              /* 0x63936D: EDI = player */
__attribute__((naked)) static void av_cell_box2(void) { __asm__ volatile("pushl %%ecx\n\t movl 0xb4(%%esp),%%eax\n\t movl 0x8c(%%esp),%%edx\n\t pushl %%edx\n\t pushl %%eax\n\t pushl 0x10(%%esp)\n\t pushl %%edi\n\t call _av_ctx_sum\n\t addl $16,%%esp\n\t" AV_GO :: "m"(g_av_ps_jmp)); }   /* 0x6393B6: EDI = player, frame+0x90 = year, +0x68 = type */
__attribute__((naked)) static void av_cell_tot1(void) { __asm__ volatile("pushl %%ecx\n\t pushl 0x70(%%esp)\n\t call _av_ctx_tot\n\t addl $4,%%esp\n\t" AV_GO :: "m"(g_av_pt_jmp)); }                          /* 0x63FF9F "Totals": frame+0x4C = the competition */
__attribute__((naked)) static void av_cell_tot2(void) { __asm__ volatile("pushl %%ecx\n\t pushl $0\n\t call _av_ctx_tot\n\t addl $4,%%esp\n\t" AV_GO :: "m"(g_av_pt_jmp)); }                                 /* 0x64013E "Career Totals" */
static char __fastcall av_hist_head(int t, char* b) { g_avt_n = 0; return ((av_name_fn)VA(0x7465A0))(t, b); }   /* 0x63EE5D: the header is drawn before the rows */
/* 0x6393D2: no record for this season. The vanilla function looks the type up in its own tables first */
typedef char (__fastcall *av_none_fn)(void*, void*, void*, int, int, char*, int, int, int, int);
static char __fastcall av_none(void* psm, void* edx, void* pd, int kind, int type, char* buf, int n, int a, int b, int c) { if (av_is(type) && buf) { av_text(buf, 0, type); return 1; } return ((av_none_fn)VA(0x747EF0))(psm, edx, pd, kind, type, buf, n, a, b, c); }

/* the profile's four column lists (skater, goalie, and the two used for database seasons without detail), ours put in after the first nine columns */
static const unsigned char g_avx_sk[] = { AT_P60, AT_G60, AT_A60, AT_S60, AT_IXG, AT_GMX, AT_XGF, AT_XGA, AT_XGP, AT_CFP, AT_GFP, AT_PDO, AT_OZP, AT_PND, AT_PNT, AT_PNN, AT_IXG60, AT_H60, AT_B60, AT_TK60, AT_GV60 };
static const unsigned char g_avx_gk[] = { AT_GXGA, AT_GSAX, AT_GSAX60, AT_XSV, AT_DSV, AT_SA60 };
static unsigned char g_avp_list[4][96];
static int av_mklist(unsigned char* out, const unsigned char* van, const unsigned char* add, int n) { int len = 0; while (len < 60 && van[len] != 0xFF) len++; if (len < 9 || len >= 60) return 0; memset(out, 0xFF, 96); memcpy(out, van, 9); memcpy(out + 9, add, n); memcpy(out + 9 + n, van + 9, len - 9); return len; }
static int av_poke(unsigned va, const void* v, int n) { DWORD old; unsigned char* p = VA(va); if (!VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &old)) return 0; memcpy(p, v, n); VirtualProtect(p, n, old, &old); FlushInstructionCache(GetCurrentProcess(), p, n); return 1; }
static int av_jump(unsigned va, int n, void* to) { unsigned char b[8]; memset(b, 0x90, sizeof b); b[0] = 0xE9; *(int*)(b + 1) = (int)((unsigned char*)to - (VA(va) + 5)); return av_poke(va, b, n); }
/* detour of a function that starts with "test edx,edx / je far": the far branch is rebuilt in the copy */
static av_name_fn av_head(unsigned va, void* to) { unsigned char* t = VA(va); unsigned char* m = (unsigned char*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!m) return 0;
    memcpy(m, t, 8); *(int*)(m + 4) = (int)((t + 8 + *(int*)(t + 4)) - (m + 8)); m[8] = 0xE9; *(int*)(m + 9) = (int)((t + 8) - (m + 13)); return av_jump(va, 8, to) ? (av_name_fn)m : 0; }
static int av_call_ok(unsigned va, unsigned target) { unsigned char* t = VA(va); return t[0] == 0xE8 && t + 5 + *(int*)(t + 1) == VA(target); }
static const unsigned g_avp_sk[] = { 0x638FD2, 0x63915D, 0x63EE2D, 0x63F1EA, 0x63FF33, 0x6400D0 }, g_avp_gk[] = { 0x638FC9, 0x639151, 0x63EE26, 0x63F1CB, 0x63FF2A, 0x6400C7 };
static const struct { unsigned at, was; int list, off; } g_avp_x[] = { { 0x641FCC, 0xF817A9, 0, 9 }, { 0x642626, 0xF817A9, 0, 9 }, { 0x641FC3, 0xF817D9, 1, 9 }, { 0x64261D, 0xF817D9, 1, 9 }, { 0x63F1F4, 0xF817F0, 2, 0 }, { 0x63F1C6, 0xF81820, 3, 0 } };
static int av_profile_install(void) {
    static const unsigned char s_sh[6] = {0x51,0x56,0x8B,0xF2,0x85,0xF6}, s_st[7] = {0x51,0x53,0x56,0x8B,0x74,0x24,0x18}, s_to[8] = {0x51,0x53,0x56,0x57,0x8B,0x7C,0x24,0x1C}, s_hd[4] = {0x85,0xD2,0x0F,0x84};
    int ok = !memcmp(VA(0x7465A0), s_sh, 6) && !memcmp(VA(0x747FF0), s_st, 7) && !memcmp(VA(0x748A10), s_to, 8) && !memcmp(VA(0x746130), s_hd, 4) && av_call_ok(0x63FD27, 0x747FF0) && av_call_ok(0x63936D, 0x747FF0) && av_call_ok(0x6393B6, 0x747FF0)
        && av_call_ok(0x63FF9F, 0x748A10) && av_call_ok(0x64013E, 0x748A10) && av_call_ok(0x63EE5D, 0x7465A0) && av_call_ok(0x6393D2, 0x747EF0);
    for (int i = 0; i < 6; i++) ok = ok && *(unsigned char**)VA(g_avp_sk[i]) == VA(0xF817A0) && *(unsigned char**)VA(g_avp_gk[i]) == VA(0xF817D0) && *(unsigned char**)VA(g_avp_x[i].at) == VA(g_avp_x[i].was);
    if (!ok) return 0;
    int a = av_mklist(g_avp_list[0], VA(0xF817A0), g_avx_sk, sizeof g_avx_sk), b = av_mklist(g_avp_list[1], VA(0xF817D0), g_avx_gk, sizeof g_avx_gk);
    if (!a || !b || av_mklist(g_avp_list[2], VA(0xF817F0), g_avx_sk, sizeof g_avx_sk) != a || av_mklist(g_avp_list[3], VA(0xF81820), g_avx_gk, sizeof g_avx_gk) != b) return 0;   /* the lists of one player must line up */
    g_av_ps_jmp = VA(0x747FF0); g_av_pt_jmp = VA(0x748A10);
    if (!(g_av_ps = (av_name_fn)detour(0x3465A0, s_sh, 6, (void*)av_p_short, "profile stats: short names 0x7465A0")) || !(g_av_pl = av_head(0x746130, (void*)av_p_long))
        || !(g_av_pstr_tr = (av_pstr_fn)detour(0x347FF0, s_st, 7, (void*)av_pstr, "profile stats: cells 0x747FF0")) || !(g_av_ptot_tr = (av_pstr_fn)detour(0x348A10, s_to, 8, (void*)av_ptot, "profile stats: totals 0x748A10"))) return 0;
    unsigned char* e = (unsigned char*)g_exe_base;
    if (!patch_call(e, 0x23FD27, 0x347FF0, (void*)av_cell_hist, "profile stats: history row") || !patch_call(e, 0x23936D, 0x347FF0, (void*)av_cell_box1, "profile stats: season box 1") || !patch_call(e, 0x2393B6, 0x347FF0, (void*)av_cell_box2, "profile stats: season box 2")
        || !patch_call(e, 0x23FF9F, 0x348A10, (void*)av_cell_tot1, "profile stats: totals") || !patch_call(e, 0x24013E, 0x348A10, (void*)av_cell_tot2, "profile stats: career totals") || !patch_call(e, 0x23EE5D, 0x3465A0, (void*)av_hist_head, "profile stats: history header")
        || !patch_call(e, 0x2393D2, 0x347EF0, (void*)av_none, "profile stats: empty season")) return 0;
    for (int i = 0; i < 6; i++) { unsigned char *s = g_avp_list[0], *g = g_avp_list[1], *x = g_avp_list[g_avp_x[i].list] + g_avp_x[i].off; av_poke(g_avp_sk[i], &s, 4); av_poke(g_avp_gk[i], &g, 4); av_poke(g_avp_x[i].at, &x, 4); }   /* last: only now can the screens ask for our types */
    return 1; }
static void adv_ui_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("stats", "ui", 1, g_ini)) { logf_("advanced stats on screen: off"); return; } g_av_pct = GetPrivateProfileIntA("stats", "min_toi_pct", 25, g_ini); if (g_av_pct < 0 || g_av_pct > 90) g_av_pct = 25;
    static const unsigned char s_v[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}, s_l[5] = {0x83,0xEC,0x1C,0x32,0xC0}, s_s[8] = {0x51,0x53,0x56,0x57,0x8B,0x7C,0x24,0x1C}, s_hd[4] = {0x85,0xD2,0x0F,0x84},
        s_c[6] = {0x66,0x83,0xFF,0x01,0x74,0x26}, s_r[7] = {0x0F,0xB7,0xC0,0x66,0x83,0xF8,0x01}, s_f[7] = {0x0F,0xB7,0xF0,0x66,0x83,0xFE,0xFC}, s_f1[2] = {0x6A,0x23}, s_t1[4] = {0x89,0x4C,0x24,0x24};
    if (memcmp(VA(0xB5E6F0), s_v, 6) || memcmp(VA(0xB60560), s_l, 5) || memcmp(VA(0xB5F5F0), s_s, 8) || memcmp(VA(0xB5D440), s_hd, 4) || memcmp(VA(0xB5D880), s_hd, 4) || memcmp(VA(0x59135C), s_c, 6) || memcmp(VA(0x5960A4), s_r, 7) || memcmp(VA(0x595F9A), s_f, 7)
        || memcmp(VA(0x595FF1), s_f1, 2) || memcmp(VA(0x59138D), s_t1, 4) || !av_call_ok(0x590E6F, 0xC5E210)) { logf_("advanced stats on screen: bytes differ, skipped"); return; }
    g_av_fmt = VA(0xC5E210); g_av_t1 = VA(0x59138D); g_av_t2 = VA(0x591362); g_av_t3 = VA(0x591388); g_av_s1 = VA(0x5960D8); g_av_s2 = VA(0x5960AB); g_av_f1 = VA(0x595FF1); g_av_f2 = VA(0x595FA1);
    /* the functions first, the dropdown last: a new line is never offered unless everything behind it is in place */
    if (!(g_av_val_tr = detour(0x75E6F0, s_v, 6, (void*)av_value_stub, "leaderboard: stat value 0xB5E6F0")) || !(g_av_list_tr = (av_list_fn)detour(0x760560, s_l, 5, (void*)av_list, "leaderboard: sorted list 0xB60560"))
        || !(g_av_str_tr = (av_str_fn)detour(0x75F5F0, s_s, 8, (void*)av_string, "leaderboard: cells 0xB5F5F0")) || !(g_av_cl = av_head(0xB5D440, (void*)av_c_long)) || !(g_av_cs = av_head(0xB5D880, (void*)av_c_short))
        || !av_jump(0x59135C, 6, (void*)av_cols_stub) || !av_jump(0x5960A4, 7, (void*)av_right_stub) || !av_jump(0x595F9A, 7, (void*)av_pick_stub)) { logf_("advanced stats on screen: FAILED"); return; }
    g_av_on = 1; int ok = patch_call((unsigned char*)g_exe_base, 0x190E6F, 0x85E210, (void*)av_menu_stub, "leaderboard: Advanced lines in the Filter dropdown (0x590E6F)"), pr = av_profile_install();
    logf_("advanced stats: league Player Stats screen %s, player profile %s", ok ? "OK" : "FAILED", pr ? "OK" : "skipped"); }

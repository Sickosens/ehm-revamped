/* advstats.inc - real advanced stats, taken from the match engines themselves, for every league. Notes: out/ADVSTATS_MAP.md.
   xG of a shot = the engine's own chance of a goal on that shot, with the goalie (and the shooter's finishing) replaced by the average of that competition:
     quick sim : form of the final roll at 0xB2C41C-0xB2C530
     2D engine : chance that the goalie's control roll fails (0xB12170), times the share of failed rolls that end up in the net
   A slow factor per competition and engine (goals allowed / raw xG) keeps the totals equal. ADVCHK in the log shows both every 500 games.
   adv_install() has to be the LAST install call: it chains onto hooks other files placed. */
#include <stddef.h>
#include "advstats_api.h"
static int g_sl_hd = -1; static double sl_xg(unsigned char* eng, int* hd); static int sl_hd2d(unsigned char* eng, unsigned char* sh); static void sl_shot2d(unsigned char* eng, unsigned char* sh, int kind), sl_fo2d(unsigned char* eng, int side, int ix), sl_commit(unsigned char* eng, int s, int ix, int pid, int season, int comp, int stage), sl_end(unsigned char* eng); static int sl_have(void); static int sl_write(FILE* f, int day); static void sl_read(FILE* f, int day); static unsigned char* adv_player(unsigned char* eng, int s, int i);   /* shotloc.inc */
#define ADV_LIVE_N 131072
#define ADV_LIVE_MAX 110000
#define ADV_HIST_MAX 150000
#define ADV_HSEAS 12
#define ADV_CAL_N 512
#define ADV_KC 40
#define ADV_KB 24
#define ADV_SLOTS 8
#define ADV_MAGIC 0x31564441
enum { AC_GP, AC_G, AC_A1, AC_A2, AC_SOG, AC_ATT, AC_BLK, AC_HIT, AC_TK, AC_GV, AC_PT, AC_PD, AC_CF, AC_CA, AC_CFE, AC_CAE, AC_GF, AC_GA, AC_GFE, AC_GAE, AC_SF, AC_SAON, AC_SA, AC_GGA, AC_HD, AC_HDG, AC_IHD, AC_FOW, AC_FOT, AC_N };
enum { AF_IXG, AF_XGF, AF_XGA, AF_XGFE, AF_XGAE, AF_GXGA, AF_N };
typedef struct { int pid; short season, comp, stage, pad; int day; int toi[3]; float f[AF_N]; unsigned short c[AC_N]; } arec_t;
typedef struct { int pid; short season, comp, stage; unsigned short toi[3], f[AF_N], c[AC_N]; } ahist_t;   /* past seasons: ice time in 10 s, xG in 1/100 */
typedef struct { int key; float xs[2], gs[2];          /* raw xG and goals allowed, per engine (0 quick, 1 2D), decayed */
    float g_n, g_s, s_n, s_s, lf_n[6], lf_s[6];        /* quick: goalie value, shooter score; 2D: log finishing skill by shot type */
    int slot;                                          /* row in the 2D goalie-skill tables, 0 = shared */
    float w_g[2], w_x[2], w_act[2]; unsigned w_sh[2], w_gm[2]; } acal_t;   /* w_ = since the last ADVCHK */
typedef struct { unsigned char* eng; unsigned last_t, stamp; int day, id0, id1, comp, stage, club[2], quick; float qs_s; int qs_ok;
    float f[2][24][AF_N]; unsigned short c[2][24][AC_N]; float raw, act; unsigned shots;
    int ls_side, ls_hd, ls_gk; unsigned ls_t; int at_side, at_ix; unsigned at_t; float px[2][5]; } agame_t;
#define ADV_PERIODS 1
#define ADV_PER(g) ((g)->last_t >= 4800000u ? 4 : (int)((g)->last_t / 1200000u))
void adv_box_end(unsigned char* eng);
typedef struct { int magic, recsize, day, season, seq, nrec, ncal, calsize; float en_n, en_g; } ahead_t;

static int g_adv_on, g_adv_ready, g_adv_rate = 100; static CRITICAL_SECTION g_adv_cs;
static arec_t* g_adv_live; static int g_adv_nlive, g_adv_season, g_adv_day, g_adv_full; static unsigned g_adv_gen = 1;   /* g_adv_season: seasons before it are closed (history), it and later ones are live */
static ahist_t* g_adv_hist; static int g_adv_nhist;
static acal_t g_adv_cal[ADV_CAL_N], g_adv_calg; static unsigned short (*g_adv_kh)[48][ADV_KB]; static int g_adv_nk = 1;
static agame_t g_adv_gm[8]; static unsigned g_adv_stamp, g_adv_games, g_adv_drop; static float g_adv_en_n = 60, g_adv_en_g = 20;
static int g_adv_slot_day[ADV_SLOTS], g_adv_slot_seq[ADV_SLOTS], g_adv_seq, g_adv_sg = -1;
#define ALOCK() EnterCriticalSection(&g_adv_cs)
#define AUNLOCK() LeaveCriticalSection(&g_adv_cs)
#define AI32(p, o) (*(int*)((unsigned char*)(p) + (o)))
#define AI16(p, o) (*(short*)((unsigned char*)(p) + (o)))
static double adv_cl(double v, double a, double b) { return !(v > a) ? a : v > b ? b : v; }
static int adv_date(int* serial, int* arch) { int d, y, l; cur_date(&d, &y, &l); if (d < 0 || d > 366 || y < 1950 || y > 2200) return 0; *serial = (y - 1900) * 365 + (y - 1901) / 4 + d + 1; *arch = d >= 274 ? y : y - 1; return d >= 181 + (l ? 1 : 0) ? y : y - 1; }   /* seasons are closed on 1 October, when every league has rolled over */
/* the engine's season number of a club (0x4C4E80), with the null check that function leaves out */
static int adv_club_season(int club, int dflt) { unsigned char* db = *(unsigned char**)VA(0xF815B0); if (club < 0 || !db || !readable(db, 0x100)) return dflt; unsigned char* t = *(unsigned char**)(db + 0x38); if (!t || !readable(t, 12)) return dflt; unsigned char*** v = *(unsigned char****)(t + 8); if (!v || !readable(v, 8) || !v[0] || club >= v[1] - v[0] || !readable(v[0] + club, 4)) return dflt;
    unsigned char* c = v[0][club]; if (!c || !readable(c, 0xAC) || AI32(c, 8) != club) return dflt; typedef int (__fastcall *n_fn)(void*); typedef void* (__fastcall *l_fn)(void*, void*, void*, int);
    if (!(db[0xFB] && club >= ((n_fn)VA(0x9CD4A0))(db)) && !((l_fn)VA(0x8EB4E0))(VA(0xFD9F18), 0, c, 1)) return dflt; int y = (short)((n_fn)VA(0x4C4E80))(c); return y >= dflt - 1 && y <= dflt + 1 ? y : dflt; }

/* ================= probabilities ================= */
/* quick sim. Goal when trunc((rand(Q) + A + Q) * M - rand(D)) [+ doubled once in 75 while the shooting team has 0 or 1 goals] > E;
   E = 2G + rand(5G); x 4/3 if D > 285; if the goalie is "hot" E + E/2 + rand(E/8); / 5 in the 0x1806 game type. rand(n) is even on 0..n-1 (n < 0: n..-1). */
static double adv_ramp(double x, double e) { return e <= 0 ? (x > 0.5 ? 1.0 : 0.0) : adv_cl((x / e - 2.0) / 5.0, 0, 1); }
static double adv_qprob(double A, double Q, double M, double D, double G, int hot, int odd, int low) { double e = G * (D > 285 ? 4.0 / 3 : 1) * (odd ? 0.2 : 1), s = 0; if (hot) e *= 1.5625;
    for (int i = 0; i < 6; i++) for (int j = 0; j < 5; j++) { double x = (Q * (i + 0.5) / 6 + A + Q) * M - D * (j + 0.5) / 5 - 0.5, p = adv_ramp(x, e); if (low) p += (adv_ramp(2 * x, e) - p) / 75; s += p; }
    return s / 30; }
/* the same with an average goalie: his night's form D is drawn from the engine's own spread (235 wide from -15, or 0..294 for the steady ones), hot about 1 night in 70 */
/* speed: adv_qprob for two goalie forms at once in the two halves of an SSE2 register: the same operations in the same order, so the same bits. Both forms must be on the same side of 285 */
static void adv_qprob2(double A, double Q, double M, double D0, double D1, double G, int hot, int odd, int low, double* r0, double* r1) { double e = G * (D0 > 285 ? 4.0 / 3 : 1) * (odd ? 0.2 : 1); if (hot) e *= 1.5625;
    if (!(e > 0)) { *r0 = adv_qprob(A, Q, M, D0, G, hot, odd, low); *r1 = adv_qprob(A, Q, M, D1, G, hot, odd, low); return; }
    __m128d ve = _mm_set1_pd(e), two = _mm_set1_pd(2.0), five = _mm_set1_pd(5.0), one = _mm_set1_pd(1.0), zero = _mm_setzero_pd(), half = _mm_set1_pd(0.5), n75 = _mm_set1_pd(75.0), s = zero, dj[5], D = _mm_set_pd(D1, D0);
    for (int j = 0; j < 5; j++) dj[j] = _mm_div_pd(_mm_mul_pd(D, _mm_set1_pd(j + 0.5)), five);
    #define ADV_RAMP2(x) _mm_min_pd(_mm_max_pd(_mm_div_pd(_mm_sub_pd(_mm_div_pd(x, ve), two), five), zero), one)
    for (int i = 0; i < 6; i++) { __m128d b = _mm_set1_pd((Q * (i + 0.5) / 6 + A + Q) * M); for (int j = 0; j < 5; j++) { __m128d x = _mm_sub_pd(_mm_sub_pd(b, dj[j]), half), p = ADV_RAMP2(x);
            if (low) p = _mm_add_pd(p, _mm_div_pd(_mm_sub_pd(ADV_RAMP2(_mm_mul_pd(two, x)), p), n75)); s = _mm_add_pd(s, p); } }
    s = _mm_div_pd(s, _mm_set1_pd(30.0)); _mm_storel_pd(r0, s); _mm_storeh_pd(r1, s); }
static double adv_qprob_avg(double A, double Q, double M, double G, int odd, int low) { static const short F[6] = { 5, 45, 85, 125, 165, 215 }; double s = 0;
    for (int i = 0; i < 6; i += 2) { double a, b; adv_qprob2(A, Q, M, F[i], F[i + 1], G, 0, odd, low, &a, &b); s += a; s += b; } s /= 6; return s + 0.015 * (adv_qprob(A, Q, M, 200, G, 1, odd, low) - s); }
/* 0xB12170 with r = 0..999: chance that neither result bit 4 nor 8 comes back */
static double adv_pfail(int k, int d) { if (k <= -2000) return 1; int c8 = k / 20; if (c8 < 5) c8 = 5; int dd = d > 1 ? d : 1; long long th = (long long)k * 500 / dd; int t = th > 2000 ? 2000 : th < -1 ? -1 : (int)th; int s = (t > c8 ? t : c8) + 1;
    if (d > 0) { int cap = k / 100 + 950; if (cap > 995) cap = 995; if (s > cap) s = cap; } if (s > 1000) s = 1000; if (s < 0) s = 0; return 1.0 - s / 1000.0; }

/* ================= per competition calibration ================= */
static acal_t* adv_calib(int comp) { int key = comp + 8; unsigned h = ((unsigned)key * 2654435761u) >> 23; if (key <= 0) return &g_adv_calg; for (int i = 0; i < ADV_CAL_N; i++) { acal_t* c = &g_adv_cal[(h + i) & (ADV_CAL_N - 1)]; if (c->key == key) return c; if (!c->key) { if (i > 200) break; memset(c, 0, sizeof *c); c->key = key; return c; } } return &g_adv_calg; }
static double adv_factor(acal_t* c, int e) { double p0 = e ? 0.43 : 1.0, g = (g_adv_calg.gs[e] + 150 * p0) / (g_adv_calg.xs[e] + 150); return adv_cl((c->gs[e] + 150 * g) / (c->xs[e] + 150), 0.2 * p0, 3 * p0); }
static double adv_mean(float s, float n, double prior, double w) { return (s + prior * w) / (n + w); }
static void adv_ew(float* s, float* n, double v, double cap) { *s += (float)v; *n += 1; if (*n > cap) { *s *= 0.5f; *n *= 0.5f; } }

/* ================= the game being played ================= */
static int adv_first_id(unsigned char* eng, int side) { unsigned char* t = *(unsigned char**)(eng + 0x24F8 + 4 * side); if (!t || !readable(t, 0x24)) return -1; unsigned char* s = *(unsigned char**)(t + 0x20); return s && readable(s, 0x828) ? AI32(s, 0x50) : -1; }
static agame_t* adv_game(unsigned char* eng, int make) { if (!eng || !readable(eng, 0x2610)) return 0; unsigned t = (unsigned)AI32(eng, 0x1730); int day = AI32(eng, 0x17d0); agame_t *g = 0, *o = &g_adv_gm[0];
    for (int i = 0; i < 8; i++) { if (g_adv_gm[i].eng == eng) { g = &g_adv_gm[i]; break; } if (!g_adv_gm[i].eng) { if (o->eng) o = &g_adv_gm[i]; } else if (o->eng && g_adv_gm[i].stamp < o->stamp) o = &g_adv_gm[i]; }
    int i0 = adv_first_id(eng, 0), i1 = adv_first_id(eng, 1);
    if (g && (g->day != day || g->id0 != i0 || g->id1 != i1 || t + 600000u < g->last_t)) { g_adv_drop++; o = g; g = 0; }   /* a game that never reached its end */
    if (!g) { if (!make) return 0; g = o; memset(g, 0, sizeof *g); g->eng = eng; g->day = day; g->id0 = i0; g->id1 = i1; g->quick = eng[0x2600] != 0; g->comp = g->club[0] = g->club[1] = -1; g->at_side = -1;
        unsigned char* fx = *(unsigned char**)(eng + 0x17bc); if (fx && readable(fx, 0x26)) { g->comp = AI16(fx, 0); g->stage = AI16(fx, 0x24); g->club[0] = AI32(fx, 8); g->club[1] = AI32(fx, 0xC); } }
    g->last_t = t; g->stamp = ++g_adv_stamp; return g; }
/* replay.inc: this match is played again from its start (highlights, a tactics change): everything counted so far comes again. The clock alone does not tell when that happens in the first ten minutes */
void adv_again(unsigned char* eng) { if (!g_adv_ready) return; ALOCK(); for (int i = 0; i < 8; i++) if (g_adv_gm[i].eng == eng && readable(eng, 0x2610) && (unsigned)AI32(eng, 0x1730) < g_adv_gm[i].last_t) { g_adv_gm[i].eng = 0; g_adv_gm[i].stamp = 0; } AUNLOCK(); }   /* only when the clock went back: replay.inc also begins anew for a step after the final buzzer, and then the numbers are still wanted */
static int adv_who(unsigned char* p, int* side) { if (!p || !readable(p, 0x7B0)) return -1; *side = p[0x664]; int i = p[0x665]; return *side > 1 || i >= 24 ? -1 : i; }
#define ASLOT(e, s, i) (*(unsigned char**)((e) + 0x24c8 + 0x18 * (s) + 4 * (i)))
static unsigned char* adv_net(unsigned char* eng, int side) { unsigned char* p = ASLOT(eng, side, 0); return p && readable(p, 0x7B0) && (p[0x66a] & 1) ? p : 0; }
static int adv_es(unsigned char* eng) { int n[2] = { 0, 0 }; for (int s = 0; s < 2; s++) { if (!adv_net(eng, s)) return 0; for (int i = 0; i < 6; i++) { unsigned char* p = ASLOT(eng, s, i); if (p && readable(p, 0x7B0) && !(p[0x66a] & 1) && !p[0x66c]) n[s]++; } } return n[0] == n[1]; }
/* on-ice credit. cf: counter for the attacking side (+1 = defending side), cfe the same at even strength only (-1 = none); x: expected goals */
static void adv_onice(unsigned char* eng, agame_t* g, int side, int cf, int cfe, double x) { int es = adv_es(eng);
    for (int s = 0; s < 2; s++) for (int i = 0; i < 6; i++) { unsigned char* p = ASLOT(eng, s, i); int sd, ix; if (!p || (ix = adv_who(p, &sd)) < 0 || sd != s || (p[0x66a] & 1) || p[0x66c]) continue; int a = s != side;
        if (cf >= 0) g->c[s][ix][cf + a]++; if (cfe >= 0 && es) g->c[s][ix][cfe + a]++; if (x > 0) { g->f[s][ix][AF_XGF + a] += (float)x; if (es) g->f[s][ix][AF_XGFE + a] += (float)x; } } }
void bc_xg(void* eng, int sd, double x, int hd);      /* benchcalls.inc: the lines */
static void adv_shot(agame_t* g, unsigned char* eng, unsigned char* sh, unsigned char* gk, double x, double raw, double act, int sog) { int sd, ix = adv_who(sh, &sd); if (ix < 0) return; int hd = g_sl_hd >= 0 ? g_sl_hd : x >= 0.15;
    g->f[sd][ix][AF_IXG] += (float)x; g->px[sd][ADV_PER(g)] += (float)x; g->c[sd][ix][AC_IHD] += hd; if (!sog) bc_xg(eng, sd, x, hd); if (hd) { hq_show(eng, 1); hq_who(eng, 1, person_id(sh), 0); } adv_onice(eng, g, sd, -1, sog ? AC_SF : -1, x); g->ls_side = sd; g->ls_hd = hd; g->ls_t = g->last_t; g->ls_gk = -1;
    if (gk) { int gs, gi = adv_who(gk, &gs); if (gi >= 0 && gs != sd) { g->f[gs][gi][AF_GXGA] += (float)x; g->c[gs][gi][AC_HD] += hd; g->raw += (float)raw; g->act += (float)act; g->shots++; g->ls_gk = gi; } } }

/* ---- quick sim ---- */
__attribute__((used, force_align_arg_pointer)) void __cdecl adv_qs_att(unsigned char* S) { if (!g_adv_ready) return; unsigned char* p = S - 0x764; if (!readable(p, 0x7B0)) return; ALOCK(); unsigned char* eng = *(unsigned char**)(p + 0x24); int sd, ix = adv_who(p, &sd);
    agame_t* g = ix >= 0 ? adv_game(eng, 1) : 0; if (g) { g->c[sd][ix][AC_ATT]++; adv_onice(eng, g, sd, AC_CF, AC_CFE, 0); } AUNLOCK(); }
/* the shooter's own part of the shot value (get_action_score 0x195 / 0x196), as whoever hooked that call returns it */
typedef unsigned (__fastcall *adv_sv_fn)(void*, void*, int, int); static adv_sv_fn g_adv_sv0, g_adv_sv1;
static unsigned adv_score(void* pl, unsigned v) { if (g_adv_ready && pl && readable(pl, 0x30)) { ALOCK(); agame_t* g = adv_game(*(unsigned char**)((char*)pl + 0x24), 1); if (g) { g->qs_s = (float)(short)v; g->qs_ok = 1; } AUNLOCK(); } return v; }
static unsigned __fastcall adv_sv_w0(void* pl, void* edx, int a, int d) { return adv_score(pl, g_adv_sv0(pl, edx, a, d)); }
static unsigned __fastcall adv_sv_w1(void* pl, void* edx, int a, int d) { return adv_score(pl, g_adv_sv1(pl, edx, a, d)); }
/* 0xB2C41C: every input of the goal roll is ready, nothing has been rolled. sp = the engine's esp there */
__attribute__((used, force_align_arg_pointer)) void __cdecl adv_qs_shot(unsigned char* eng, unsigned char* sp) { if (!g_adv_ready) return; ALOCK(); agame_t* g = adv_game(eng, 1); unsigned char* sh = *(unsigned char**)(sp + 0x5c); int ds = AI32(sp, 0x88) & 0xff, off = AI32(sp, 0x60);
    if (g && sh && readable(sh, 0x7B0) && ds <= 1 && (off == 0 || off == 10)) {
        double A = AI32(sp, 0x20), Q = AI32(sp, 0x30), M = *(float*)(sp + 0x18), D = AI16(sp, 0xb4 + 2 * ds), G = AI16(sp, 0xa6 + off), Go = AI16(sp, 0xa6 + (off ^ 10)); M = adv_cl(M, 0, 20);
        int hot = sp[0x28 + ds] != 0, odd = eng[0x1806] != 0, low = 0; signed char* ts = *(signed char**)(sp + 0x34); if (ts && readable(ts, 8)) low = ts[0] < 2;
        unsigned char* gk = adv_net(eng, ds); acal_t* c = adv_calib(g->comp); double Aa = A;
        if (g->qs_ok) { double m = adv_mean(c->s_s, c->s_n, g->qs_s, 5); Aa = A + (sp[0x1f] ? 1.25 : 1.0) * (m - g->qs_s); adv_ew(&c->s_s, &c->s_n, g->qs_s, 4000); g->qs_ok = 0; }
        if (gk) { double act = adv_qprob(A, Q, M, D, G, hot, odd, low), ga = adv_mean(c->g_s, c->g_n, Go > 0 ? (G + Go) / 2 : G, 100); if (G > 0) adv_ew(&c->g_s, &c->g_n, G, 4000);
            int slh = -1; double sx = sl_xg(eng, &slh), raw = sx > 0 ? sx : adv_qprob_avg(Aa, Q, M, ga, odd, low); g_sl_hd = slh; adv_shot(g, eng, sh, gk, adv_cl(raw * adv_factor(c, 0), 0, 0.98), raw, act, 1); g_sl_hd = -1; }
        else adv_shot(g, eng, sh, 0, adv_qprob(Aa, Q, M, D, 0, 0, odd, low), 0, 0, 1); }
    AUNLOCK(); }

/* ---- 2D engine ---- */
static int adv_tclass(int t) { switch (t) { case 405: return 0; case 406: case 409: case 410: return 1; case 407: return 2; case 408: return 3; case 412: return 4; case 413: case 414: return 5; } return -1; }
static int adv_so(unsigned char* eng) { return AI32(eng, 0x25a0) && eng[0x1739] >= 4; }   /* shootout */
static double adv_finish(unsigned char* sh, int type) { static const short O[6] = { 0x7F6, 0x7F8, 0x7FA, 0x7FC, 0, 0x7F6 }; int tc = adv_tclass(type); if (tc < 0 || tc == 4) return 1; double f = AI16(sh, type == 414 ? 0x7FA : O[tc]); if (f < 60) f = 60;   /* what the shooter's skill does to the difficulty of the shot, with the mod's own finishing levers */
    if (g_abil_pct > 0 && pl_pos(sh) == 0) { int ca = pl_ca(sh, 0), w = AI16(sh, 0x7f8); if (ca >= 100 && w >= 200) f *= adv_cl(1.0 + (abil_expect(ca) / (double)w - 1.0) * g_abil_pct / 100.0, 0.75, 1.30); }
    if (g_star_apply && g_star_fin > 0) f *= 1.0 + star_ks(sh) * (double)g_star_fin / 100000.0; return f; }
static short g_adv_rep[ADV_KB];
static double adv_khist(int slot, int cell, int d, int* n) { unsigned short* h = g_adv_kh[slot][cell]; double s = 0; int t = 0; for (int b = 0; b < ADV_KB; b++) if (h[b]) { if (!g_adv_rep[b]) g_adv_rep[b] = (short)adv_cl(pow(2.0, (b + 6.5) / 2.0), 1, 32000); s += h[b] * adv_pfail(g_adv_rep[b], d); t += h[b]; } *n = t; return t ? s / t : 0; }
static void adv_kadd(int slot, int cell, int k) { unsigned short* h = g_adv_kh[slot][cell]; int b = k < 8 ? 0 : (int)(2.0 * log(k) / 0.69314718 - 6.0); if (b < 0) b = 0; if (b >= ADV_KB) b = ADV_KB - 1; if (++h[b] > 3000) for (int i = 0; i < ADV_KB; i++) h[i] >>= 1; }
/* Expected goals is the chance a shot has by what it is (kind of shot, danger area), before it is known how well this one was hit. The raw value holds that as well (a wrist shot of the
   same kind runs from .01 to .8), so two or three hard hit shots used to decide the number of a whole match (7.3 against 2.0 with even attempts and danger chances). The larger part is now the mean
   of its class, over 6900 shots of the 2D engine; the sum over many matches stays the same. [stats] xg_class_pct=60 (0: as before) */
static int g_adv_clp = 60;
static double adv_2d_class(double raw, int tc, int hd) { static const float M[6][2] = { { .055f, .213f }, { .124f, .236f }, { .166f, .220f }, { .245f, .324f }, { .118f, .138f }, { .167f, .340f } };
    if (hd < 0 || hd > 1 || tc < 0 || tc > 5 || g_adv_clp <= 0) return raw; return raw + (M[tc][hd] - raw) * g_adv_clp / 100; }
static void adv_2d_roll(unsigned char* gk, int k, int d) { unsigned char* eng = *(unsigned char**)(gk + 0x24); if (!eng || !readable(eng, 0x2610) || eng[0x2600]) return; int type = AI32(eng, 0xae8), tc = adv_tclass(type); unsigned char* sh = *(unsigned char**)(eng + 0xae0);
    if (tc < 0 || !sh || !readable(sh, 0x828) || (sh[0x66a] & 1) || sh[0x664] == gk[0x664] || adv_so(eng)) return;   /* no live shot (the second control roll comes here too, with the shot already cleared) */
    ALOCK(); agame_t* g = adv_game(eng, 1); if (g) { acal_t* c = adv_calib(g->comp);
        int sd = eng[0x173a] ? (sh[0x664] != 0) : !sh[0x664]; double dx = AI32(eng, 0x1838 + 4 * sd) - AI32(sh, 0x10), dy = AI32(eng, 0x181c) - AI32(sh, 0x14); int db = (int)adv_cl(sqrt(dx * dx + dy * dy) / 100, 0, 7), cell = tc * 8 + db;
        double f = log(adv_finish(sh, type)), m = adv_mean(c->lf_s[tc], c->lf_n[tc], f, 5); adv_ew(&c->lf_s[tc], &c->lf_n[tc], f, 3000); int da = d <= 0 ? d : (int)adv_cl(d * exp(adv_cl(m - f, -0.5, 0.5)), 1, 32000);
        if (!c->slot && g_adv_nk < ADV_KC && c != &g_adv_calg) c->slot = g_adv_nk++;
        adv_kadd(0, cell, k); if (c->slot) adv_kadd(c->slot, cell, k);
        int n1 = 0, n0 = 0; double p1 = c->slot ? adv_khist(c->slot, cell, da, &n1) : 0, p0 = adv_khist(0, cell, da, &n0), w1 = n1 / (n1 + 40.0), w0 = n0 / (n0 + 40.0), raw = w1 * p1 + (1 - w1) * (w0 * p0 + (1 - w0) * adv_pfail(k, da));
        g_sl_hd = sl_hd2d(eng, sh); raw = adv_2d_class(raw, tc, g_sl_hd); adv_shot(g, eng, sh, gk, adv_cl(raw * adv_factor(c, 1), 0, 0.98), raw, adv_pfail(k, d), 0); g_sl_hd = -1; }
    AUNLOCK(); }
static roll2_fn g_adv_roll2;
static unsigned __fastcall adv_roll2(void* pl, void* edx, int skill, int diff) { (void)edx; if (g_adv_ready && pl && readable(pl, 0x7B0) && (((unsigned char*)pl)[0x66a] & 1)) adv_2d_roll((unsigned char*)pl, (short)skill, (short)diff); return g_adv_roll2(pl, skill, diff); }
/* 0xADE660 "shot on goal" (called on a save and on a goal): on-ice shots at even strength */
typedef unsigned (__fastcall *adv_sog_fn)(void*, void*, int); static adv_sog_fn g_adv_sog;
static unsigned __fastcall adv_sog_w(void* eng, void* edx, int side) { unsigned char *e = eng, *sh = g_adv_ready && e && readable(e, 0x2610) ? *(unsigned char**)(e + 0xae0) : 0; unsigned r = g_adv_sog(eng, edx, side); int sd;
    if (sh && (r & 0xff) && !adv_so(e) && adv_who(sh, &sd) >= 0) { ALOCK(); agame_t* g = adv_game(e, 1); if (g) { adv_onice(e, g, sd, -1, AC_SF, 0); sl_shot2d(e, sh, 1); } AUNLOCK(); } return r; }
/* events: goals in both engines, shot releases in the 2D engine. a = the arguments of add_event */
__attribute__((used, force_align_arg_pointer)) void __cdecl adv_event(int* a) { if (!g_adv_ready) return; int ev = a[0]; unsigned char* eng = (unsigned char*)a[1]; if (ev == 8120) { ALOCK(); sl_fo2d(eng, a[3] & 0xff, a[2] & 0xff); AUNLOCK(); return; } int rel = (ev >= 8139 && ev <= 8146 && ev != 8144) || ev == 8136 || ev == 8441 || ev == 8442, goal = ev == 8157 || ev == 8158 || ev == 8159 || ev == 8164; if (!rel && !goal) return;
    int ix = a[2] & 0xff, sd = a[3] & 0xff; if (ix >= 24 || sd > 1 || !eng || !readable(eng, 0x2610)) return; if (adv_so(eng) || (rel && eng[0x2600])) return;
    ALOCK(); agame_t* g = adv_game(eng, 1); if (g) { unsigned char* gk = adv_net(eng, sd ^ 1);
        if (rel) { int tip = ev == 8142 && g->at_side == sd && g->last_t - g->at_t < 3000; g->c[sd][ix][AC_ATT]++;   /* a tip takes the attempt over from the first shooter, as the NHL counts it */
            if (tip) { if (g->c[sd][g->at_ix][AC_ATT]) g->c[sd][g->at_ix][AC_ATT]--; } else { sl_shot2d(eng, adv_player(eng, sd, ix), 0); double x = 0; if (!gk) { x = adv_cl(g_adv_en_g / g_adv_en_n, 0.05, 0.9); g_adv_en_n++; g->f[sd][ix][AF_IXG] += (float)x; g->px[sd][ADV_PER(g)] += (float)x; bc_xg(eng, sd, x, 0); } adv_onice(eng, g, sd, AC_CF, AC_CFE, x); }
            g->at_side = sd; g->at_ix = ix; g->at_t = g->last_t; }
        else { stat2_goal(g->comp, g->stage, ADV_PER(g)); sl_shot2d(eng, adv_player(eng, sd, ix), 2); int a1 = a[4] & 0xff, a2 = a[6] & 0xff; if (a1 < 24) g->c[sd][a1][AC_A1]++; if (a2 < 24) g->c[sd][a2][AC_A2]++; adv_onice(eng, g, sd, AC_GF, AC_GFE, 0);
            if (!gk) { if (!g->quick) g_adv_en_g++; if (g_adv_en_n > 2000) { g_adv_en_n /= 2; g_adv_en_g /= 2; } } else if (g->ls_side == sd && g->ls_hd && g->ls_gk >= 0 && g->last_t - g->ls_t < 10000) { g->c[sd ^ 1][g->ls_gk][AC_HDG]++; g->ls_hd = 0; } } }
    AUNLOCK(); }
/* 0xB20D76: the 2D referee writes up a foul. The quick sim already counts penalties drawn (0xB28DC0); the 2D engine never did, so its counter is filled here and the game's own column works too */
__attribute__((used, force_align_arg_pointer)) void __cdecl adv_drawn(unsigned char* off, unsigned char* vic) { if (!g_adv_ready || !off || !vic || off == vic || !readable(off, 0x7B0) || !readable(vic, 0x7B0)) return; int a, b; if (adv_who(off, &a) < 0 || adv_who(vic, &b) < 0 || a == b || off[0x666] == 0xFF) return; if (vic[0x784] < 250) vic[0x784]++; }

/* ================= season records ================= */
static arec_t* adv_find(int pid, int season, int comp, int stage) { if (!g_adv_live || pid < 0) return 0; unsigned h = ((unsigned)pid * 2654435761u) >> 15; for (int i = 0; i < ADV_LIVE_N; i++) { arec_t* r = &g_adv_live[(h + i) & (ADV_LIVE_N - 1)];   /* finds or makes; gp = 0 marks a free place */
        if (!r->c[AC_GP]) { if (g_adv_nlive >= ADV_LIVE_MAX) { g_adv_full++; return 0; } memset(r, 0, sizeof *r); r->pid = pid; r->season = (short)season; r->comp = (short)comp; r->stage = (short)stage; g_adv_nlive++; return r; }
        if (r->pid == pid && r->season == season && r->comp == comp && r->stage == stage) return r; } return 0; }
static unsigned short adv_u16(double v) { return (unsigned short)adv_cl(v + 0.5, 0, 65535); }
static int adv_hcmp(const void* x, const void* y) { const ahist_t *a = x, *b = y; if (a->season != b->season) return a->season < b->season ? -1 : 1; if (a->pid != b->pid) return a->pid < b->pid ? -1 : 1; if (a->comp != b->comp) return a->comp < b->comp ? -1 : 1; return a->stage < b->stage ? -1 : a->stage > b->stage; }
static void adv_path(char* b, int n, const char* kind, int k) { snprintf(b, n, "%sehm_modern_adv_%s%s%d.dat", g_dir, g_save_old, kind, k); }   /* v1.17 and older */
static int adv_put_file(const char* path, const void* h, unsigned hn, const void* a, unsigned an, const void* b, unsigned bn) { char t[600]; snprintf(t, sizeof t, "%s.tmp", path); FILE* f = fopen(t, "wb"); if (!f) return 0;
    int ok = fwrite(h, 1, hn, f) == hn && fwrite(a, 1, an, f) == an && fwrite(b, 1, bn, f) == bn; if (fclose(f)) ok = 0; if (ok) ok = MoveFileExA(t, path, MOVEFILE_REPLACE_EXISTING) != 0; if (!ok) remove(t); return ok; }
/* a closed season never changes, so it is kept once: the file's name is season + check sum, and each save lists the ones it needs. Saves of one career share them,
   and two versions of the same season (an older save played on) do not touch each other */
#define ADV_HL 64
typedef struct { int season; unsigned sum; int n; } ahl_t;
static unsigned adv_hsum(const ahist_t* a, int n) { const unsigned char* p = (const unsigned char*)a; unsigned h = 2166136261u, w; for (size_t i = 0, m = (size_t)n * sizeof *a; i + 4 <= m; i += 4) { memcpy(&w, p + i, 4); h = (h ^ w) * 16777619u; h ^= h >> 15; } return h; }
typedef char adv_h4_check[sizeof(ahist_t) % 4 == 0 ? 1 : -1];
static void adv_hname(char* b, int n, const ahl_t* l) { snprintf(b, n, "%sehm_modern_season_%d_%08x.dat", g_dir, l->season, l->sum); }
static int adv_hist_files(ahl_t* L) { int n = 0; for (int a = 0, b; a < g_adv_nhist && n < ADV_HL; a = b) { b = a; while (b < g_adv_nhist && g_adv_hist[b].season == g_adv_hist[a].season) b++; ahl_t l = { g_adv_hist[a].season, adv_hsum(g_adv_hist + a, b - a), b - a };
        char p[560]; adv_hname(p, sizeof p, &l); ahead_t h; memset(&h, 0, sizeof h); h.magic = ADV_MAGIC; h.recsize = sizeof(ahist_t); h.season = l.season; h.nrec = l.n; WIN32_FILE_ATTRIBUTE_DATA fa;
        if ((GetFileAttributesExA(p, GetFileExInfoStandard, &fa) && fa.nFileSizeLow == sizeof h + l.n * sizeof(ahist_t)) || adv_put_file(p, &h, sizeof h, g_adv_hist + a, (unsigned)l.n * sizeof(ahist_t), "", 0)) L[n++] = l; } return n; }
static void adv_hist_drop(int from) { int n = 0; for (int i = 0; i < g_adv_nhist; i++) if (g_adv_hist[i].season < from) g_adv_hist[n++] = g_adv_hist[i]; g_adv_nhist = n; }
static void adv_hist_room(int need) { while (g_adv_nhist && g_adv_nhist + need > ADV_HIST_MAX) { int s = g_adv_hist[0].season, k = 0; while (k < g_adv_nhist && g_adv_hist[k].season == s) k++; memmove(g_adv_hist, g_adv_hist + k, (g_adv_nhist - k) * sizeof(ahist_t)); g_adv_nhist -= k; } }
/* 1 October: records of seasons before `season` go to the compact history (all but the players with under 20 minutes, to keep it small) */
static void adv_rollover(int season) { if (!g_adv_live || !g_adv_hist) return; int n = 0, k = 0, n0; arec_t* keep = malloc((g_adv_nlive + 1) * sizeof(arec_t)); if (!keep) return;
    for (int i = 0; i < ADV_LIVE_N; i++) { arec_t* r = &g_adv_live[i]; if (!r->c[AC_GP]) continue; if (r->season >= season) { if (k < g_adv_nlive) keep[k++] = *r; } else if (r->toi[0] + r->toi[1] + r->toi[2] >= 1200) n++; }
    if (n > ADV_HIST_MAX) n = ADV_HIST_MAX; adv_hist_room(n); n0 = g_adv_nhist;
    for (int i = 0; i < ADV_LIVE_N && g_adv_nhist < ADV_HIST_MAX; i++) { arec_t* r = &g_adv_live[i]; if (!r->c[AC_GP] || r->season >= season || r->toi[0] + r->toi[1] + r->toi[2] < 1200) continue; ahist_t* h = &g_adv_hist[g_adv_nhist++]; h->pid = r->pid; h->season = r->season; h->comp = r->comp; h->stage = r->stage;
        for (int j = 0; j < 3; j++) h->toi[j] = adv_u16(r->toi[j] / 10.0); for (int j = 0; j < AF_N; j++) h->f[j] = adv_u16(r->f[j] * 100); memcpy(h->c, r->c, sizeof h->c); }
    if (g_adv_nhist > n0) qsort(g_adv_hist, g_adv_nhist, sizeof(ahist_t), adv_hcmp); if (g_log) fprintf(g_log, "ADVSEASON before %d closed: %d records, history %d, still live %d\n", season, g_adv_nhist - n0, g_adv_nhist, k);
    memset(g_adv_live, 0, ADV_LIVE_N * sizeof(arec_t)); g_adv_nlive = 0; for (int i = 0; i < k; i++) { arec_t* e = adv_find(keep[i].pid, keep[i].season, keep[i].comp, keep[i].stage); if (e) *e = keep[i]; } free(keep); g_adv_season = season; g_adv_gen++; }

/* ---- files: one snapshot of the running season for each save, and one file per closed season (above) ---- */
static ahl_t g_adv_lost[ADV_HL]; static int g_adv_nlost;   /* closed seasons of this save whose file could not be read when it was loaded (held by another program, not there, damaged) */
static void adv_snap(void) { ahl_t L[ADV_HL]; int nl = adv_hist_files(L), n = 0, nc = 0; for (int i = 0; i < g_adv_nlost && nl < ADV_HL; i++) { int in = 0; for (int j = 0; j < nl; j++) in |= L[j].season == g_adv_lost[i].season; if (!in) L[nl++] = g_adv_lost[i]; }   /* else this save would forget them for good */ FILE* f = sf_create("modern_adv"); if (!f) return;
    arec_t* t = malloc((g_adv_nlive + 1) * sizeof(arec_t)); acal_t* c = malloc((ADV_CAL_N + 1) * sizeof(acal_t)); int ok = t && c;
    if (ok) { for (int i = 0; i < ADV_LIVE_N && n < g_adv_nlive; i++) if (g_adv_live[i].c[AC_GP]) t[n++] = g_adv_live[i]; c[nc++] = g_adv_calg; for (int i = 0; i < ADV_CAL_N; i++) if (g_adv_cal[i].key) c[nc++] = g_adv_cal[i];
        ahead_t h = { ADV_MAGIC, sizeof(arec_t), g_adv_day, g_adv_season, 1, n, nc, sizeof(acal_t), g_adv_en_n, g_adv_en_g };
        ok = fwrite(&nl, 4, 1, f) == 1 && fwrite(L, sizeof *L, nl, f) == (size_t)nl && fwrite(&h, sizeof h, 1, f) == 1 && fwrite(t, sizeof *t, n, f) == (size_t)n && fwrite(c, sizeof *c, nc, f) == (size_t)nc; }
    free(t); free(c); ok = sf_commit(f, ok); if (sl_have() && (f = sf_create("modern_shot"))) sf_commit(f, sl_write(f, g_adv_day)); if (g_log) fprintf(g_log, "ADVSAVE ok=%d records=%d seasons=%d\n", ok, n, nl); }
static int adv_head(FILE* f, ahead_t* h, int rs) { return fread(h, sizeof *h, 1, f) == 1 && h->magic == ADV_MAGIC && h->recsize == rs && h->nrec >= 0 && h->nrec <= ADV_HIST_MAX && h->season > 1950 && h->season < 2200; }
static void adv_read_heads(void) { g_adv_seq = 0; if (!sf_named() || !g_save_old[0]) { memset(g_adv_slot_day, 0, sizeof g_adv_slot_day); memset(g_adv_slot_seq, 0, sizeof g_adv_slot_seq); return; } for (int i = 0; i < ADV_SLOTS; i++) { g_adv_slot_day[i] = g_adv_slot_seq[i] = 0; char p[560]; adv_path(p, sizeof p, "_s", i); FILE* f = fopen(p, "rb"); if (!f) continue; ahead_t h; if (adv_head(f, &h, sizeof(arec_t)) && h.seq > 0) { g_adv_slot_day[i] = h.day; g_adv_slot_seq[i] = h.seq; if (h.seq > g_adv_seq) g_adv_seq = h.seq; } fclose(f); } }
static int adv_okf(float v, float hi) { return v >= 0 && v <= hi; }   /* false for NaN too */
static int adv_cal_ok(const acal_t* c) { for (int e = 0; e < 2; e++) if (!adv_okf(c->xs[e], 1e7f) || !adv_okf(c->gs[e], 1e7f)) return 0; for (int i = 0; i < 6; i++) if (!adv_okf(c->lf_n[i], 1e5f) || !adv_okf(c->lf_s[i], 1e6f)) return 0; return adv_okf(c->g_n, 1e5f) && adv_okf(c->g_s, 1e9f) && adv_okf(c->s_n, 1e5f) && c->s_s > -1e9f && c->s_s < 1e9f; }
static void adv_load(int day, int season) { int best = -1; char p[560]; g_adv_nlost = 0; memset(g_adv_live, 0, ADV_LIVE_N * sizeof(arec_t)); g_adv_nlive = 0; g_adv_nhist = 0; memset(g_adv_cal, 0, sizeof g_adv_cal); memset(&g_adv_calg, 0, sizeof g_adv_calg); memset(g_adv_kh, 0, ADV_KC * sizeof *g_adv_kh); g_adv_nk = 1; g_adv_season = season; g_adv_gen++; ahead_t sh; ahl_t L[ADV_HL]; int nl = 0, legacy;
    FILE* sf = sf_open("modern_adv"); if (sf && (fread(&nl, 4, 1, sf) != 1 || nl < 0 || nl > ADV_HL || fread(L, sizeof *L, nl, sf) != (size_t)nl || !adv_head(sf, &sh, sizeof(arec_t)) || sh.day > day)) { fclose(sf); sf = 0; }
    legacy = !sf && sf_named() && g_save_old[0]; if (legacy) adv_read_heads(); else memset(g_adv_slot_seq, 0, sizeof g_adv_slot_seq);
    if (sf) for (int j = 0; j < nl; j++) { if (L[j].season < season - ADV_HSEAS) continue; adv_hname(p, sizeof p, &L[j]); FILE* f = sf_rb(p); int bad = 1; ahead_t h; if (f && adv_head(f, &h, sizeof(ahist_t)) && h.season == L[j].season && h.nrec == L[j].n) { adv_hist_room(h.nrec); if (fread(g_adv_hist + g_adv_nhist, sizeof(ahist_t), h.nrec, f) == (size_t)h.nrec && adv_hsum(g_adv_hist + g_adv_nhist, h.nrec) == L[j].sum) { g_adv_nhist += h.nrec; bad = 0; } } if (f) fclose(f); if (bad && L[j].season <= season && L[j].n > 0 && L[j].n <= ADV_HIST_MAX) { g_adv_lost[g_adv_nlost++] = L[j]; if (g_log) fprintf(g_log, "ADVSTATS season %d: %s, kept on the list\n", L[j].season, f ? "its file is damaged" : "its file cannot be read"); } }
    for (int y = season - ADV_HSEAS; legacy && y < season; y++) { adv_path(p, sizeof p, "_h", y); FILE* f = fopen(p, "rb"); if (!f) continue; ahead_t h; if (adv_head(f, &h, sizeof(ahist_t)) && h.season == y) { adv_hist_room(h.nrec); int n0 = g_adv_nhist, got = (int)fread(g_adv_hist + n0, sizeof(ahist_t), h.nrec, f), n = n0; for (int i = n0; i < n0 + got; i++) if (g_adv_hist[i].pid >= 0 && g_adv_hist[i].season == y) g_adv_hist[n++] = g_adv_hist[i]; g_adv_nhist = n; } fclose(f); }
    if (g_adv_nhist) qsort(g_adv_hist, g_adv_nhist, sizeof(ahist_t), adv_hcmp);
    for (int i = 0; i < ADV_SLOTS; i++) if (g_adv_slot_seq[i] && g_adv_slot_day[i] <= day && (best < 0 || g_adv_slot_day[i] > g_adv_slot_day[best] || (g_adv_slot_day[i] == g_adv_slot_day[best] && g_adv_slot_seq[i] > g_adv_slot_seq[best]))) best = i;
    int from = 0; if (sf || best >= 0) { FILE* f = sf; ahead_t h; if (sf) h = sh; else { adv_path(p, sizeof p, "_s", best); f = fopen(p, "rb"); } if (f) { if ((sf || adv_head(f, &h, sizeof(arec_t))) && h.nrec <= ADV_LIVE_MAX && h.season <= season) { from = h.day; g_adv_season = h.season; adv_hist_drop(h.season); arec_t r; int i, n;   /* a season the snapshot still has open comes from the snapshot, not from a file written later */
                for (i = 0; i < h.nrec && fread(&r, sizeof r, 1, f) == 1; i++) { int ok = r.pid >= 0 && r.c[AC_GP] && r.season > 1950 && r.season < 2200; for (int k = 0; k < AF_N; k++) if (!adv_okf(r.f[k], 5000)) ok = 0; for (int k = 0; k < 3; k++) if (r.toi[k] < 0 || r.toi[k] > 4000000) ok = 0; arec_t* e = ok ? adv_find(r.pid, r.season, r.comp, r.stage) : 0; if (e) *e = r; }
                if (i == h.nrec && h.calsize == sizeof(acal_t) && h.ncal > 0 && h.ncal <= ADV_CAL_N + 1) { acal_t c; for (n = 0; n < h.ncal && fread(&c, sizeof c, 1, f) == 1; n++) { c.slot = 0; if (!adv_cal_ok(&c)) continue; memset(c.w_g, 0, sizeof c - offsetof(acal_t, w_g)); if (!n) { c.key = 0; g_adv_calg = c; } else if (c.key > 0) { acal_t* e = adv_calib(c.key - 8); if (e != &g_adv_calg) *e = c; } } }
                if (adv_okf(h.en_n, 1e5f) && h.en_n >= 10 && adv_okf(h.en_g, h.en_n)) { g_adv_en_n = h.en_n; g_adv_en_g = h.en_g; } } fclose(f); } }
    { char q[560]; FILE* z = 0; if (sf) z = sf_open("modern_shot"); else if (from) { adv_path(q, sizeof q, "_z", best); z = fopen(q, "rb"); } sl_read(z, from); if (z) fclose(z); }
    if (g_log) fprintf(g_log, "ADVLOAD tag=%s day=%d season=%d own=%d old slot=%d of day %d records=%d history=%d\n", g_save_tag, day, season, sf != 0, best, from, g_adv_nlive, g_adv_nhist); if (g_adv_season < season) adv_rollover(season); }
/* which career, which date. The same career going on: nothing. Another one loaded or started (g_sf_gen), or a date going back: its own file */
static int adv_sync(void) { career_poll(); int day, arch, season = adv_date(&day, &arch); if (!season || !g_adv_live || !g_adv_hist || !g_adv_kh) return 0;
    if (g_adv_sg != g_sf_gen || day < g_adv_day) { g_adv_sg = g_sf_gen; g_adv_day = day; adv_load(day, arch); }
    else { g_adv_day = day; if (arch > g_adv_season) adv_rollover(arch); } return season; }
static void adv_saved(void) { if (!g_adv_ready) return; ALOCK(); if (g_adv_sg == g_sf_gen && adv_sync()) adv_snap(); AUNLOCK(); }
void adv_daily(void) { if (!g_adv_ready) return; ALOCK(); adv_sync(); AUNLOCK(); }
void adv_loaded(void) { if (!g_adv_ready) return; ALOCK(); for (int i = 0; i < 8; i++) g_adv_gm[i].eng = 0; adv_sync(); AUNLOCK(); }

/* ================= end of a game ================= */
static unsigned char* adv_player(unsigned char* eng, int s, int i) { unsigned char* t = *(unsigned char**)(eng + 0x24F8 + 4 * s); if (!t || !readable(t, 0x24)) return 0; unsigned char* b = *(unsigned char**)(t + (i < 3 ? 0x1C : 0x20)); if (!b) return 0; b += i < 3 ? i * 0x810 : (i - 3) * 0x828; return readable(b, i < 3 ? 0x810 : 0x828) && b[0x665] < 24 && b[0x664] == s ? b : 0; }
static void adv_check(void) { if (!g_log) return; static const char* nm[2] = { "quick", "2D" }; double tg[2] = { 0, 0 }, tx[2] = { 0, 0 }, ta[2] = { 0, 0 }; unsigned n[2] = { 0, 0 }, sh[2] = { 0, 0 };
    for (int i = -1; i < ADV_CAL_N; i++) { acal_t* c = i < 0 ? &g_adv_calg : &g_adv_cal[i]; for (int e = 0; e < 2; e++) if (c->w_gm[e]) { tg[e] += c->w_g[e]; tx[e] += c->w_x[e]; ta[e] += c->w_act[e]; n[e] += c->w_gm[e]; sh[e] += c->w_sh[e];
            if (i >= 0 && c->w_gm[e] >= 20) fprintf(g_log, "ADVCHK %s comp=%d games=%u shots=%u goals=%.0f xg=%.1f own=%.1f factor=%.3f\n", nm[e], c->key - 8, c->w_gm[e], c->w_sh[e], c->w_g[e], c->w_x[e], c->w_act[e], adv_factor(c, e)); c->w_gm[e] = c->w_sh[e] = 0; c->w_g[e] = c->w_x[e] = c->w_act[e] = 0; } }
    for (int e = 0; e < 2; e++) if (n[e]) fprintf(g_log, "ADVCHK %s ALL games=%u shots=%u goals=%.0f xg=%.1f own=%.1f (%s) factor=%.3f\n", nm[e], n[e], sh[e], tg[e], tx[e], ta[e], e ? "own = failed control rolls expected" : "own = expected goals with the real goalie and shooter", adv_factor(&g_adv_calg, e));
    fprintf(g_log, "ADVCHK games=%u records=%d history=%d unfinished=%u full=%d emptynet=%.0f/%.0f\n", g_adv_games, g_adv_nlive, g_adv_nhist, g_adv_drop, g_adv_full, g_adv_en_g, g_adv_en_n); }
/* 7000 = an average night. Skaters: chances for and against while on the ice at even strength (zero-sum) and chances he created against his position's rate in this game.
   Goalies: goals saved above expected replace the engine's shots-and-goals count. Skater credits are centred on 0 in every game. */
static void adv_rate_game(agame_t* g, unsigned char* eng) { unsigned char* pl[46]; double cr[46], rx[2] = { 0, 0 }, rt[2] = { 0, 0 }, sum = 0; int n = 0; float tot = 0;
    for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); if (!p) continue; float* f = g->f[s][p[0x665]]; tot += f[AF_IXG];
        if (p[0x66a] & 1) { int ga = RS(p, 8), sa = ga + RS(p, 0xA); if (sa < 1 || f[AF_GXGA] <= 0) continue; double w0 = AI16(p, 0x680), w = 7000 + 900 * (f[AF_GXGA] - ga); AI16(p, 0x680) = (short)adv_cl(w0 + (w - w0) * g_adv_rate / 100.0, 2500, 10000); continue; }
        double toi = RS(p, 0xE) + RS(p, 0x10) + RS(p, 0x12); if (toi < 3) continue; int d = (p[0x66a] & 2) != 0; rx[d] += f[AF_IXG]; rt[d] += toi; pl[n++] = p; }
    if (n < 20 || tot < 1) return;
    for (int k = 0; k < n; k++) { unsigned char* p = pl[k]; float* f = g->f[p[0x664]][p[0x665]]; int d = (p[0x66a] & 2) != 0; double toi = RS(p, 0xE) + RS(p, 0x10) + RS(p, 0x12);
        cr[k] = adv_cl(240.0 * (f[AF_XGFE] - f[AF_XGAE]), -300, 300) + adv_cl(260.0 * (f[AF_IXG] - (rt[d] > 0 ? rx[d] / rt[d] * toi : 0)), -200, 200); sum += cr[k]; }
    for (int k = 0; k < n; k++) { double w = AI16(pl[k], 0x680) + (cr[k] - sum / n) * g_adv_rate / 100.0; AI16(pl[k], 0x680) = (short)adv_cl(w, 0, 10000); } }
static void adv_store(agame_t* g, unsigned char* eng, int season) { acal_t* c = adv_calib(g->comp); int e = !g->quick; double ga = 0, gx = 0;
    for (int s = 0; s < 2; s++) { int ys = g->comp >= 0 && season ? adv_club_season(g->club[s], season) : season; for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); if (!p) continue; int ix = p[0x665], pid = AI32(p, 0x50); unsigned short* t = g->c[s][ix]; float* f = g->f[s][ix]; int gk = p[0x66a] & 1;
        if (gk) { ga += RS(p, 8); gx += f[AF_GXGA]; } int toi[3] = { RS(p, 0xE) * 60 + RS(p, 0xF), RS(p, 0x10) * 60 + RS(p, 0x11), RS(p, 0x12) * 60 + RS(p, 0x13) }; if (toi[0] + toi[1] + toi[2] <= 0 || g->comp < 0 || pid < 0 || !season) continue;
        arec_t* r = adv_find(pid, ys, g->comp, g->stage); if (!r) continue; int as = RS(p, 1); if (t[AC_A1] > as) t[AC_A1] = (unsigned short)as; t[AC_A2] = (unsigned short)(as - t[AC_A1]);
        t[AC_GP] = 1; t[AC_G] = RS(p, 0); t[AC_SOG] = RS(p, 0x15); if (t[AC_ATT] < t[AC_SOG]) t[AC_ATT] = t[AC_SOG]; t[AC_BLK] = RS(p, 0x21); t[AC_HIT] = RS(p, 0x28); t[AC_TK] = RS(p, 0x26); t[AC_GV] = RS(p, 0x27); t[AC_PT] = RS(p, 0x19) + RS(p, 0x1A) + RS(p, 0x1C); t[AC_PD] = RS(p, 0x20);
        t[AC_FOW] = RS(p, 0x16); t[AC_FOT] = RS(p, 0x16) + RS(p, 0x17); t[AC_SA] = gk ? RS(p, 8) + RS(p, 0xA) : 0; t[AC_GGA] = gk ? RS(p, 8) : 0; r->day = g_adv_day; sl_commit(eng, s, ix, pid, ys, g->comp, g->stage);
        for (int k = 0; k < 3; k++) r->toi[k] += toi[k]; for (int k = 0; k < AF_N; k++) r->f[k] += f[k]; for (int k = 0; k < AC_N; k++) { unsigned v = (unsigned)r->c[k] + t[k]; r->c[k] = v > 65535 ? 65535 : (unsigned short)v; } } }
    acal_t* cc[2] = { c, &g_adv_calg }; for (int k = 0; k < (c == &g_adv_calg ? 1 : 2); k++) { acal_t* q = cc[k]; q->xs[e] += g->raw; q->gs[e] += (float)ga; if (q->gs[e] > 6000) { q->gs[e] *= 0.5f; q->xs[e] *= 0.5f; } }
    c->w_g[e] += (float)ga; c->w_x[e] += (float)gx; c->w_act[e] += g->act; c->w_sh[e] += g->shots; c->w_gm[e]++; }
void adv_rating(unsigned char* eng) { if (!g_adv_ready || !eng || !readable(eng, 0x2610)) return; ALOCK(); int season = adv_sync(); agame_t* g = adv_game(eng, 0);
    if (g && g->shots) { if (g_adv_rate > 0) adv_rate_game(g, eng); adv_store(g, eng, season); adv_box_end(eng); g_adv_gen++; if (++g_adv_games % 500 == 0) adv_check(); } if (g) g->eng = 0; sl_end(eng); AUNLOCK(); }

/* ================= reading ================= */
static void adv_add(advrow_t* o, advx_t* x, const int* toi, const float* f, const unsigned short* c) { o->gp += c[AC_GP]; o->toi_es += toi[0]; o->toi_pp += toi[1]; o->toi_sh += toi[2]; o->g += c[AC_G]; o->a1 += c[AC_A1]; o->a2 += c[AC_A2]; o->sog += c[AC_SOG]; o->att += c[AC_ATT]; o->blk += c[AC_BLK]; o->hit += c[AC_HIT]; o->tk += c[AC_TK]; o->gv += c[AC_GV]; o->pen_t += c[AC_PT]; o->pen_d += c[AC_PD];
    o->ixg += f[AF_IXG]; o->xgf += f[AF_XGF]; o->xga += f[AF_XGA]; o->cf += c[AC_CF]; o->ca += c[AC_CA]; o->gf += c[AC_GF]; o->ga += c[AC_GA]; o->sa += c[AC_SA]; o->gals_ga += c[AC_GGA]; o->gxga += f[AF_GXGA]; o->sf += c[AC_SF]; o->sa_on += c[AC_SAON]; o->hd_sa += c[AC_HD]; o->hd_ga += c[AC_HDG]; o->gf_es += c[AC_GFE]; o->ga_es += c[AC_GAE];
    if (x) { x->xgf_es += f[AF_XGFE]; x->xga_es += f[AF_XGAE]; x->cf_es += c[AC_CFE]; x->ca_es += c[AC_CAE]; x->hd_att += c[AC_IHD]; x->fo_won += c[AC_FOW]; x->fo_taken += c[AC_FOT]; } }
static int adv_hist_at(int season, int pid) { int a = 0, b = g_adv_nhist; while (a < b) { int m = (a + b) / 2; if (g_adv_hist[m].season < season || (g_adv_hist[m].season == season && g_adv_hist[m].pid < pid)) a = m + 1; else b = m; } return a; }
static int adv_read(int pid, int season, int comp, int stage, advrow_t* o, advx_t* x) { int n = 0; if (x) memset(x, 0, sizeof *x); if (!o) return 0; memset(o, 0, sizeof *o); o->pid = pid; o->season = season; o->comp = comp; o->stage = stage; if (pid < 0 || !g_adv_live || !g_adv_hist) return 0;
    unsigned h = ((unsigned)pid * 2654435761u) >> 15; for (int i = 0; i < ADV_LIVE_N; i++) { arec_t* r = &g_adv_live[(h + i) & (ADV_LIVE_N - 1)]; if (!r->c[AC_GP]) break; if (r->pid == pid && r->season == season && (comp == -1 || r->comp == comp) && (stage == -1 || r->stage == stage)) { adv_add(o, x, r->toi, r->f, r->c); n++; } }
    if (season < g_adv_season) for (int i = adv_hist_at(season, pid); i < g_adv_nhist && g_adv_hist[i].season == season && g_adv_hist[i].pid == pid; i++) { ahist_t* r = &g_adv_hist[i]; if ((comp != -1 && r->comp != comp) || (stage != -1 && r->stage != stage)) continue; int t[3]; float f[AF_N]; for (int k = 0; k < 3; k++) t[k] = r->toi[k] * 10; for (int k = 0; k < AF_N; k++) f[k] = r->f[k] / 100.0f; adv_add(o, x, t, f, r->c); n++; }
    return n > 0; }
int adv_get_ex(int pid, int season, int comp, int stage, advrow_t* out, advx_t* x) { if (!g_adv_ready) return 0; ALOCK(); int r = adv_read(pid, season, comp, stage, out, x); AUNLOCK(); return r; }
int adv_get_stage(int pid, int season, int comp, int stage, advrow_t* out) { return adv_get_ex(pid, season, comp, stage, out, 0); }
int adv_get(int pid, int season, int comp, advrow_t* out) { return adv_get_ex(pid, season, comp, 0, out, 0); }
static int *g_adv_ix, g_adv_ixn, g_adv_ixs = -1, g_adv_ixc = -9; static unsigned g_adv_ixg;   /* person ids of the last (season, competition) asked for */
static int adv_icmp(const void* a, const void* b) { int x = *(const int*)a, y = *(const int*)b; return x < y ? -1 : x > y; }
static void adv_index(int season, int comp) { if (g_adv_ixs == season && g_adv_ixc == comp && g_adv_ixg == g_adv_gen) return; const int cap = ADV_LIVE_N + ADV_HIST_MAX; if (!g_adv_ix) g_adv_ix = malloc(cap * sizeof(int)); int n = 0; if (g_adv_ix && g_adv_live && g_adv_hist) {
        for (int i = 0; i < ADV_LIVE_N; i++) { arec_t* r = &g_adv_live[i]; if (r->c[AC_GP] && r->season == season && !r->stage && (comp == -1 || r->comp == comp)) g_adv_ix[n++] = r->pid; }
        if (season < g_adv_season) for (int i = adv_hist_at(season, -1); i < g_adv_nhist && g_adv_hist[i].season == season && n < cap; i++) if (!g_adv_hist[i].stage && (comp == -1 || g_adv_hist[i].comp == comp)) g_adv_ix[n++] = g_adv_hist[i].pid;
        qsort(g_adv_ix, n, sizeof(int), adv_icmp); int m = 0; for (int i = 0; i < n; i++) if (!m || g_adv_ix[m - 1] != g_adv_ix[i]) g_adv_ix[m++] = g_adv_ix[i]; n = m; }
    g_adv_ixn = n; g_adv_ixs = season; g_adv_ixc = comp; g_adv_ixg = g_adv_gen; }
int adv_count(int season, int comp) { if (!g_adv_ready) return 0; ALOCK(); adv_index(season, comp); int n = g_adv_ixn; AUNLOCK(); return n; }
int adv_row(int i, int season, int comp, advrow_t* out) { if (!g_adv_ready) return 0; ALOCK(); adv_index(season, comp); int r = i >= 0 && i < g_adv_ixn ? adv_read(g_adv_ix[i], season, comp, 0, out, 0) : 0; AUNLOCK(); return r; }
int adv_active(void) { return g_adv_ready && g_adv_rate > 0; }

/* ================= hooks ================= */
#ifndef ADV_TEST
void *g_adv_ev_next, *g_adv_qs_next, *g_adv_pen_next;
__attribute__((naked)) static void adv_ev_stub(void) { __asm__ volatile("movl 4(%esp),%eax\n\t subl $8120,%eax\n\t cmpl $44,%eax\n\t jbe 1f\n\t subl $321,%eax\n\t cmpl $1,%eax\n\t ja 2f\n1:\n\t pushal\n\t leal 0x24(%esp),%eax\n\t pushl %eax\n\t call _adv_event\n\t addl $4,%esp\n\t popal\n2:\n\t jmp *_g_adv_ev_next"); }   /* 0xB051A0 entry: eax is free there */
__attribute__((naked)) static void adv_att_stub(void) { __asm__ volatile("incb 0x14(%ecx)\n\t pushal\n\t pushl %ecx\n\t call _adv_qs_att\n\t addl $4,%esp\n\t popal\n\t ret"); }                                              /* 0xAD8910, the whole function */
__attribute__((naked)) static void adv_qs_stub(void) { __asm__ volatile("pushal\n\t leal 0x20(%esp),%eax\n\t pushl %eax\n\t pushl %ebp\n\t call _adv_qs_shot\n\t addl $8,%esp\n\t popal\n\t jmp *_g_adv_qs_next"); }     /* 0xB2C41C: ebp = engine, xmm and flags are dead */
__attribute__((naked)) static void adv_pen_stub(void) { __asm__ volatile("pushal\n\t pushl %ebp\n\t pushl 0x28(%esp)\n\t call _adv_drawn\n\t addl $8,%esp\n\t popal\n\t jmp *_g_adv_pen_next"); }                            /* call at 0xB20D76: first argument = offender, ebp = the man he fouled */
static int adv_write(unsigned char* t, unsigned char op, void* to) { DWORD old; if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) return 0; t[0] = op; *(int*)(t + 1) = (int)((unsigned char*)to - (t + 5)); VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5); return 1; }
static void* adv_target(unsigned char* t) { return t + 5 + *(int*)(t + 1); }
static void adv_install(void) { g_adv_on = !g_ini[0] || GetPrivateProfileIntA("stats", "advanced", 1, g_ini); if (!g_adv_on) { logf_("advanced stats: off"); return; } g_adv_rate = g_ini[0] ? GetPrivateProfileIntA("stats", "rating_pct", 100, g_ini) : 100; g_adv_clp = g_ini[0] ? GetPrivateProfileIntA("stats", "xg_class_pct", 60, g_ini) : 60; if (g_adv_clp > 100) g_adv_clp = 100; if (g_adv_rate < 0 || g_adv_rate > 200) g_adv_rate = 100;
    unsigned char *ev = VA(0xB051A0), *at = VA(0xAD8910), *qs = VA(0xB2C41C), *s0 = VA(0xB2BCC2), *s1 = VA(0xB2BD15);
    static const unsigned char s_at[5] = { 0xFE, 0x41, 0x14, 0xC3, 0xCC }, s_qs[6] = { 0x8B, 0x5C, 0x24, 0x60, 0x8B, 0xCD }, s_ev[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    if (!g_roll2_orig) { logf_("advanced stats: adv_install was called before the other hooks were placed - off"); return; }
    int e_ok = ev[0] == 0xE9 || !memcmp(ev, s_ev, 6); if (!e_ok || memcmp(at, s_at, 5) || memcmp(qs, s_qs, 6) || s0[0] != 0xE8 || s1[0] != 0xE8) { logf_("advanced stats: bytes differ - off"); return; }   /* checked before anything is changed */
    g_adv_live = VirtualAlloc(0, ADV_LIVE_N * sizeof(arec_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); g_adv_hist = VirtualAlloc(0, ADV_HIST_MAX * sizeof(ahist_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); g_adv_kh = VirtualAlloc(0, ADV_KC * sizeof *g_adv_kh, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_adv_live || !g_adv_hist || !g_adv_kh) { logf_("advanced stats: no memory - off"); return; }
    InitializeCriticalSection(&g_adv_cs);
    if (ev[0] == 0xE9) { g_adv_ev_next = adv_target(ev); adv_write(ev, 0xE9, (void*)adv_ev_stub); } else { static unsigned char* m; m = VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (m) { memcpy(m, ev, 6); m[6] = 0xE9; *(int*)(m + 7) = (int)(ev + 6 - (m + 11)); g_adv_ev_next = m; adv_write(ev, 0xE9, (void*)adv_ev_stub); } }
    { unsigned char* m = VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (m) { memcpy(m, qs, 6); m[6] = 0xE9; *(int*)(m + 7) = (int)(qs + 6 - (m + 11)); g_adv_qs_next = m; adv_write(qs, 0xE9, (void*)adv_qs_stub); } }   /* the trampoline address is set before the jump is written */
    adv_write(at, 0xE9, (void*)adv_att_stub); g_adv_sv0 = (adv_sv_fn)adv_target(s0); adv_write(s0, 0xE8, (void*)adv_sv_w0); g_adv_sv1 = (adv_sv_fn)adv_target(s1); adv_write(s1, 0xE8, (void*)adv_sv_w1);
    g_adv_roll2 = g_roll2_orig; g_roll2_orig = (roll2_fn)adv_roll2;   /* roll2_wrap (ehm_modern.c) calls this with the final skill and difficulty */
    g_adv_sog = (adv_sog_fn)VA(0xADE660); int g_ok = patch_call((unsigned char*)g_exe_base, 0x6DB17E, 0x6DE660, (void*)adv_sog_w, "on-ice shots, goal (0xADB17E)") + patch_call((unsigned char*)g_exe_base, 0x6E557E, 0x6DE660, (void*)adv_sog_w, "on-ice shots, save (0xAE557E)");
    g_adv_pen_next = VA(0xB21590); int p_ok = patch_call((unsigned char*)g_exe_base, 0x720D76, 0x721590, (void*)adv_pen_stub, "penalties drawn in the 2D engine");
    g_adv_ready = 1; logf_("advanced stats: on (events %d, quick roll %d, 2D shots %d, penalties drawn %d)", g_adv_ev_next != 0, g_adv_qs_next != 0, g_ok, p_ok); }
#endif

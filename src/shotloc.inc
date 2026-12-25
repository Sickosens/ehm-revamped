/* shotloc.inc - shot location, shot type and context as part of the quick sim itself, and zone starts for both engines. Notes: out/SHOTLOC_MAP.md.
   The engine decides who has the puck, whether he gets a shot (Q, the territorial advantage of the possession), who shoots, who passes and who tries to block.
   This file adds WHERE and HOW: a cell = type (6) x context (4) x distance band (6) x centre/wide (2), drawn from tables built from public NHL numbers and
   tilted by Q (a strong possession ends closer to the net), the shooter, the passer, the defenders on the ice and both teams' tactics.
   The cell then moves the engine's own three rolls (block 0xB2BBB4, accuracy 0xB2BDC7, goal 0xB2C41C) by changing the number that goes INTO the roll.
   Normalisation is closed form: every factor is divided by its own expected value over all cells the shot could have had (moments M[]), so blocks, misses and
   goals keep the engine's expected value for that very shooter and possession (v2: no bonus for men or systems is left in, only the place moves). The engine's random generator is never touched: all draws here come from a generator of this file.
   shotloc_install() goes after adv_install(): it chains onto the stub adv placed at 0xB2C41C. ini [engine] shot_location, zone_starts, zone_deploy: a missing key = 0. zone_deploy moves goals between lines (first line +25% at even strength in the harness): leave it 0. */
#define SL_T 6            /* wrist, snap, slap, backhand, tip / deflection, one-timer */
#define SL_C 4            /* settled (cycle / point), rush, rebound, power-play setup */
#define SL_B 6            /* feet from the net: 0-10, 10-20, 20-30, 30-45, 45-60, 60+ */
#define SL_K (SL_T * SL_C)
#define SL_N (SL_B * 2)   /* cells of one type and context: band * 2 + wide */
#define SL_TH 21          /* tilt -2.5 .. +2.5 in steps of 1/4 */
#define SL_CLS 6          /* forward / defenceman x even, power play, short-handed */
#define SL_ZN 131072
#define SL_ZMAX 100000
#define SL_MAGIC 0x31304C53
enum { SM_1, SM_B, SM_M, SM_BM, SM_X, SM_BX, SM_MX, SM_BMX, SM_N };   /* moments: 1, block, miss, both; the same times x */
enum { SZ_IN, SZ_OUT, SZ_PT, SZ_WIDE };                               /* shot map: inner slot, outer slot, points, wide */
typedef struct { int key; float qm, qn, xp[3][SL_B], xs[3][SL_B]; } slcal_t;   /* mean Q; per strength and distance band: chances the engine really rolled and sum of x */
typedef struct { unsigned char* eng; int day, id0, id1, comp; unsigned t, stamp; unsigned long long rng;
    int stage, side, cls, th; unsigned at; unsigned char *sh, *ts; int att0, g0; float w[SL_K], pb /* block chance / ef */, ec /* mean x of the shots this one could have been */, x, xg, px, py; unsigned char type, ctx, cell, zone, hd;
    int last_side, last_out; unsigned last_t;            /* previous attempt: 0 blocked, 1 missed, 2 saved, 3 goal, -1 none */
    int pz, pz_used, cause, pim[2]; unsigned pz_t; signed char owe[2], got[2];
    unsigned char att[2][24][4], sog[2][24][4], goal[2][24][4], ty[2][24][SL_T], zs[2][24][3], z2[2]; } slgame_t;
static int g_sl_on, g_sl_zone, g_sl_dep, g_sl_ready; static CRITICAL_SECTION g_sl_cs;
static float g_sl_xk[SL_K][SL_N], g_sl_xg[SL_K][SL_N], g_sl_e[SL_CLS][SL_TH]; static float g_sl_w[SL_CLS][SL_TH][SL_K][SL_N], g_sl_m[SL_CLS][SL_TH][SL_K][SM_N], g_sl_cm[SL_CLS][SL_TH][SM_N], g_sl_x[SL_K][SL_N], g_sl_fb[SL_K][SL_N], g_sl_fm[SL_K][SL_N];
static slgame_t g_sl_g[8]; static unsigned g_sl_stamp; static slcal_t g_sl_cal[256], g_sl_calg; static slrec_t* g_sl_z; static int g_sl_nz;
static struct { unsigned games, n[SL_B][3]; double x[SL_B]; unsigned blk, miss, sog, goal, zs[3], swaps; double xs, ps; } g_sl_log;
static double sl_cl(double v, double a, double b) { return !(v > a) ? a : v > b ? b : v; }
#define SI32(p, o) (*(int*)((unsigned char*)(p) + (o)))
#define SI16(p, o) (*(short*)((unsigned char*)(p) + (o)))

/* ================= tables (sources in the notes) ================= */
/* share of shots on goal by type; distance band given the type; [0] forwards, [1] defencemen */
static const float SL_TY[2][SL_T] = { { .52f, .15f, .06f, .095f, .09f, .085f }, { .51f, .08f, .27f, .01f, .01f, .12f } };
static const float SL_BD[2][SL_T][SL_B] = {
    { { .09f, .26f, .19f, .29f, .13f, .04f }, { .07f, .27f, .22f, .32f, .10f, .02f }, { .01f, .05f, .14f, .38f, .33f, .09f }, { .33f, .42f, .14f, .08f, .02f, .01f }, { .36f, .47f, .12f, .04f, .01f, 0 }, { .04f, .25f, .27f, .31f, .11f, .02f } },
    { { .01f, .04f, .06f, .20f, .43f, .26f }, { .01f, .06f, .09f, .24f, .41f, .19f }, { 0, .01f, .03f, .12f, .46f, .38f }, { .20f, .32f, .20f, .20f, .06f, .02f }, { .40f, .42f, .13f, .05f, 0, 0 }, { 0, .02f, .05f, .18f, .47f, .28f } } };
static const float SL_WIDE[SL_B] = { .25f, .33f, .42f, .50f, .45f, .40f };          /* chance of a bad angle */
static const float SL_REB[SL_B] = { .30f, .19f, .06f, .015f, .005f, 0 };            /* rebounds, all types but slap shots and one-timers */
static const float SL_RUSH[2][SL_T] = { { .24f, .28f, .20f, .26f, .05f, .12f }, { .08f, .08f, .05f, .30f, .20f, .03f } };
/* goal chance of a shot on goal, relative: distance x angle x type x context */
static const float SL_GB[SL_B] = { .150f, .131f, .094f, .053f, .029f, .019f }, SL_GW[SL_B] = { .55f, .55f, .60f, .70f, .85f, .90f };
static const float SL_GT[SL_T] = { 1.09f, 1.12f, 1.36f, .85f, .93f, 1.27f }, SL_GC[SL_C] = { 1.0f, 1.25f, 1.75f, 1.10f };
static const float SL_FB[SL_B] = { .35f, .55f, .80f, 1.05f, 1.45f, 1.55f }, SL_FBT[SL_T] = { 1.0f, 1.0f, 1.15f, .75f, .40f, 1.10f };
static const float SL_FM[SL_B] = { .40f, .85f, 1.00f, 1.05f, 1.15f, 1.15f }, SL_FMT[SL_T] = { 1.0f, 1.0f, 1.05f, .95f, 1.30f, 1.10f };
static const float SL_XC[3][SL_B] = { { 1.02f, 1.09f, 1.27f, 1.28f, 1.09f, .85f }, { 3.6f, 3.7f, 4.4f, 4.9f, 4.8f, 3.9f }, { .29f, .27f, .26f, .22f, .15f, .08f } };   /* start value of the xG factor by strength (even, power play, short-handed) and distance, from the harness; it then follows the games of each competition */
#ifndef SL_KAPPA
#define SL_KAPPA 0.65
#endif
#ifndef SL_GAMMA
#define SL_GAMMA 1.15
#endif
#ifndef SL_RHO
#define SL_RHO 0.35
#endif
static double sl_ex(const float* m, double b, double pm) { double w1 = m[SM_1] - b * m[SM_B], wm = m[SM_M] - b * m[SM_BM], c = pm * w1 / wm; return ((m[SM_X] - b * m[SM_BX]) - c * (m[SM_MX] - b * m[SM_BMX])) / (w1 - c * wm); }   /* mean x of the shots that get through both rolls; b = block chance of a cell / its block factor, pm = mean miss chance */
static float g_sl_rq[10];
static void sl_tables(void) { static const float Y[10] = { .02f, .06f, .26f, .68f, 1.14f, 1.68f, 2.30f, 3.50f, 5.0f, 5.0f }; for (int i = 0; i < 10; i++) g_sl_rq[i] = (float)pow(Y[i], SL_RHO); memset(g_sl_m, 0, sizeof g_sl_m); memset(g_sl_cm, 0, sizeof g_sl_cm);
    for (int t = 0; t < SL_T; t++) for (int c = 0; c < SL_C; c++) for (int n = 0; n < SL_N; n++) { int b = n >> 1, w = n & 1, k = t * SL_C + c; double nw = SL_WIDE[b];
        g_sl_x[k][n] = (float)(SL_GB[b] * (w ? SL_GW[b] : (1 - nw * SL_GW[b]) / (1 - nw)) * SL_GT[t] * SL_GC[c]); g_sl_fb[k][n] = SL_FB[b] * SL_FBT[t] * (c == 1 ? .8f : c == 2 ? .7f : 1); g_sl_fm[k][n] = SL_FM[b] * SL_FMT[t]; g_sl_xk[k][n] = (float)pow(g_sl_x[k][n], SL_KAPPA); g_sl_xg[k][n] = (float)(.08 * pow(g_sl_x[k][n] / .08, SL_GAMMA) * (c == 2 ? .86 : 1)); }   /* what goes into the roll; what the shot is worth on average once the engine's own spread is in */
    for (int cl = 0; cl < SL_CLS; cl++) { int d = cl / 3, st = cl % 3; for (int h = 0; h < SL_TH; h++) { double th = (h - SL_TH / 2) * 0.25;
        for (int t = 0; t < SL_T; t++) for (int c = 0; c < SL_C; c++) for (int n = 0; n < SL_N; n++) { int b = n >> 1, w = n & 1, k = t * SL_C + c; double reb = t == 2 || t == 5 ? 0 : SL_REB[b] * (st == 1 ? 1.2 : 1), rush = (1 - reb) * SL_RUSH[d][t] * (st == 1 ? .25 : st == 2 ? 2.2 : 1), pp = st == 1 ? (1 - reb - rush) * .75 : 0;
            double q = c == 2 ? reb : c == 1 ? rush : c == 3 ? pp : 1 - reb - rush - pp, ty = SL_TY[d][t] * (st == 1 ? t == 5 ? 1.8 : t == 4 ? 1.15 : .88 : st == 2 ? t >= 4 ? .4 : 1.1 : 1);
            double v = ty * SL_BD[d][t][b] * q * (w ? SL_WIDE[b] : 1 - SL_WIDE[b]) / ((1 - .23 * g_sl_fb[k][n]) * (1 - .28 * g_sl_fm[k][n]));   /* back to attempts */
            v *= pow(g_sl_x[k][n] / 0.08, th); double u[4] = { 1, g_sl_fb[k][n], g_sl_fm[k][n], g_sl_fb[k][n] * g_sl_fm[k][n] }, x = g_sl_xk[k][n]; g_sl_w[cl][h][k][n] = (float)v;
            for (int i = 0; i < 4; i++) { g_sl_m[cl][h][k][i] += (float)(v * u[i]); g_sl_m[cl][h][k][i + 4] += (float)(v * u[i] * x); } }
        for (int k = 0; k < SL_K; k++) for (int i = 0; i < SM_N; i++) g_sl_cm[cl][h][i] += g_sl_m[cl][h][k][i]; g_sl_e[cl][h] = (float)sl_ex(g_sl_cm[cl][h], .23 * g_sl_cm[cl][h][SM_1] / g_sl_cm[cl][h][SM_B], .28); }
        double e0 = g_sl_e[cl][SL_TH / 2]; for (int h = 0; h < SL_TH; h++) g_sl_e[cl][h] /= (float)e0; } }

/* ================= helpers ================= */
static double sl_rnd(slgame_t* g) { g->rng ^= g->rng << 13; g->rng ^= g->rng >> 7; g->rng ^= g->rng << 17; return (double)(g->rng >> 12) / 4503599627370496.0; }
static slcal_t* sl_cal(int comp) { int key = comp + 8; if (key <= 0) return &g_sl_calg; unsigned h = ((unsigned)key * 2654435761u) >> 24; for (int i = 0; i < 64; i++) { slcal_t* c = &g_sl_cal[(h + i) & 255]; if (c->key == key) return c; if (!c->key) { memset(c, 0, sizeof *c); c->key = key; return c; } } return &g_sl_calg; }
static int sl_id0(unsigned char* eng, int s) { unsigned char* t = *(unsigned char**)(eng + 0x24F8 + 4 * s); if (!t || !readable(t, 0x24)) return -1; unsigned char* p = *(unsigned char**)(t + 0x20); return p && readable(p, 0x60) ? SI32(p, 0x50) : -1; }
static slgame_t* sl_game(unsigned char* eng, int make) { if (!eng) return 0; slgame_t *g = 0, *o = &g_sl_g[0]; for (int i = 0; i < 8; i++) if (g_sl_g[i].eng == eng) { g = &g_sl_g[i]; break; }
    unsigned t = (unsigned)SI32(eng, 0x1730); if (g && t == g->t) return g;   /* same half minute: nothing to check */
    int day = SI32(eng, 0x17d0); if (g && g->day == day && t > g->t && t - g->t <= 60000) { g->t = t; return g; }
    int i0 = sl_id0(eng, 0), i1 = sl_id0(eng, 1); if (g && g->day == day && g->id0 == i0 && g->id1 == i1 && t >= g->t) { g->t = t; return g; }
    if (!make) return 0; EnterCriticalSection(&g_sl_cs); if (!g) { for (int i = 1; i < 8; i++) if (o->eng && (!g_sl_g[i].eng || g_sl_g[i].stamp < o->stamp)) o = &g_sl_g[i]; g = o; }
    memset(g, 0, sizeof *g); g->day = day; g->id0 = i0; g->id1 = i1; g->t = t; g->stamp = ++g_sl_stamp; g->last_side = g->last_out = -1; g->pz_t = ~0u; g->owe[0] = g->owe[1] = g->got[0] = g->got[1] = -1; g->comp = -99;
    unsigned char* fx = *(unsigned char**)(eng + 0x17bc); if (fx && readable(fx, 4)) g->comp = SI16(fx, 0);
    g->rng = ((unsigned long long)(unsigned)SI32(eng, 8) << 32 | (unsigned)SI32(eng, 12)) ^ ((unsigned long long)(unsigned)day * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long)(unsigned)i0 << 20) ^ (unsigned)i1; if (!g->rng) g->rng = 88172645463325252ull; for (int i = 0; i < 4; i++) sl_rnd(g);
    g->eng = eng; LeaveCriticalSection(&g_sl_cs); return g; }
static int sl_who(unsigned char* p, int* s) { if (!p) return -1; *s = p[0x664]; int i = p[0x665]; return *s > 1 || i >= 24 ? -1 : i; }
static void sl_inc(unsigned char* c) { if (*c < 255) ++*c; }
/* the engine's skill roll 0xB11F90 as a probability, and the skill value that gives a wanted probability */
static double sl_p1(unsigned char* p, int k) { int crit = k / 20, cap = k / 20 + 950; if (crit < 5) crit = 5; if (cap > 995) cap = 995; if (SI16(p, 0x6ec) < 5000) { crit -= crit / 5; cap -= cap / 5; k -= k / 5; } int s = (k > crit ? k : crit) + 1; if (s > cap) s = cap; return s / 1000.0; }
static int sl_k1(unsigned char* p, double want) { double k = want * 1000 - 1; if (SI16(p, 0x6ec) < 5000) k /= 0.8; return (int)sl_cl(k + 0.5, 1, 999); }

/* ================= the goal roll: chance of a goal and its slope in A (form of 0xB2C41C-0xB2C530, see advstats.inc) ================= */
static double sl_goal(double A, double Q, double M, double D, double e, int low, double* slope) { double p = 0, s = 0, ie = 1 / e;
    for (int j = 0; j < 5; j++) { double d = D * (j + .5) / 5 + .5; for (int i = 0; i < 6; i++) { double x = ((Q * (i + .5) / 6 + A + Q) * M - d) * ie, v = (x - 2) * .2, r = v <= 0 ? 0 : v >= 1 ? 1 : v; int in = v > 0 && v < 1; if (low) { double y = (2 * x - 2) * .2; r += ((y <= 0 ? 0 : y >= 1 ? 1 : y) - r) / 75; } p += r; s += in; } }
    *slope = s * M * ie * .2 / 30; return p / 30; }

/* ================= drawing the shot ================= */
/* what a possession of strength q (1 = average) is worth in the engine's own goal roll, relative to the average shot: measured on the machine code */
static double sl_rq(double q) { static const float X[10] = { 0, .3f, .6f, .9f, 1.2f, 1.5f, 1.85f, 2.4f, 3.2f, 99 }; const float* Y = g_sl_rq; int i = 0; while (i < 8 && q > X[i + 1]) i++; return Y[i] + (Y[i + 1] - Y[i]) * sl_cl((q - X[i]) / (X[i + 1] - X[i]), 0, 1); }
static double sl_sk(unsigned char* p, int o, double mid, double span, double lim) { return sl_cl((SI16(p, o) - mid) / span, -lim, lim); }
#define SLOT(e, s, i) (*(unsigned char**)((e) + 0x24c8 + 0x18 * (s) + 4 * (i)))
/* fr = the engine's stack frame: +5c shooter, +34 his team's counters, +30 Q, +16 strength; pass = the man who set him up or 0 */
static void sl_draw(slgame_t* g, unsigned char* eng, unsigned char* fr, unsigned char* sh, unsigned char* pass, int side) { slcal_t* c = sl_cal(g->comp); double Q = SI32(fr, 0x30); g->stage = 0; if (!sh || side > 1) return; int d = (SI16(sh, 0x66a) >> 1) & 1, st = (signed char)fr[0x16];
    g->cls = d * 3 + (st > 0 ? 1 : st < 0 ? 2 : 0); g->sh = sh; g->side = side; g->at = g->t; g->ts = *(unsigned char**)(fr + 0x34); g->att0 = g->ts ? g->ts[6] : 0; g->g0 = sh[0x764];
    double qm = (c->qm + 3260.0 * 300) / (c->qn + 300); if (Q > 0) { c->qm += (float)Q; if (++c->qn > 20000) { c->qm *= .5f; c->qn *= .5f; } }
    float r = (float)sl_rq(Q > 0 ? Q / qm : 0); int h = 0; while (h < SL_TH - 1 && g_sl_e[g->cls][h] < r) h++;
    /* the men: a forward who gets to the net, a defenceman who joins the attack; the defenders who keep shots outside; both teams' systems */
    double dl = d ? .10 * sl_cl((sh[0x726] - sh[0x727]) / 8.0, -1, 1.2) : .22 * (sl_sk(sh, 0x80c, 400, 100, 1) + sl_sk(sh, 0x6f2, 355, 110, 1) * .5 + sl_sk(sh, 0x80a, 410, 100, 1) * .5);
    double df = 0; int nd = 0; for (int i = 1; i < 6; i++) { unsigned char* p = SLOT(eng, side ^ 1, i); if (!p || (p[0x66a] & 1) || p[0x66c]) continue; int w = p[0x66a] & 2 ? 3 : 1; df += w * (sl_sk(p, 0x80e, 375, 90, 1.2) + .6 * sl_sk(p, 0x812, 370, 90, 1.2)); nd += w; } if (nd) dl -= .22 * df / nd;
    double tempo = 0, dump = 0; { unsigned char *ta = *(unsigned char**)(eng + 0x24f8 + 4 * side), *tb = *(unsigned char**)(eng + 0x24f8 + 4 * (side ^ 1)); if (ta && tb) { unsigned char *u = ta + 0x4c740, *v = tb + 0x4c740; tempo = sl_cl((signed char)u[8 + 6], -2, 2); dump = sl_cl((signed char)u[8 + 9], -2, 2);
        dl += .04 * sl_cl((signed char)u[8], -2, 2) - .04 * sl_cl((signed char)u[8 + 8], -2, 2); if (u[0x14] == 1) dl += .06; dl += .03 * sl_cl((signed char)v[8], -2, 2) + .03 * sl_cl((signed char)v[8 + 3], -2, 2); if (v[0x17] == 1) dl -= .10; else if (v[0x17] == 2) dl += .06; } }   /* mentality, shoot from anywhere, overload slot | their mentality, gap; collapse / open */
    dl = sl_cl(dl, -.6, .6) * 4; int di = (int)floor(dl); if (sl_rnd(g) < dl - di) di++; h += di; if (h < 0) h = 0; if (h > SL_TH - 1) h = SL_TH - 1; g->th = h;
    double tf[SL_T], cf[SL_C] = { 1, 1, 1, 1 }; tf[0] = 1; tf[1] = 1 + .25 * sl_sk(sh, 0x7fa, 380, 100, 1); tf[2] = 1 + .8 * sl_sk(sh, 0x7f6, d ? 335 : 375, 110, .9); tf[3] = 1 + .4 * sl_sk(sh, 0x800, 385, 110, 1); tf[4] = 1 + .8 * sl_sk(sh, 0x7fe, d ? 265 : 390, 110, .9);
    tf[5] = pass ? 1.35 * (1 + .3 * sl_sk(pass, 0x806, 385, 100, 1)) * (1 + .3 * sl_sk(sh, 0x7f6, d ? 335 : 375, 110, 1)) : 0; if (!pass) { tf[4] *= .6; tf[3] *= 1.2; }
    cf[1] = (1 + .3 * sl_sk(sh, 0x6f8, 370, 110, 1)) * (1 + .10 * tempo - .10 * dump); cf[2] = g->last_side == side && g->last_out < 3 && g->t - g->last_t <= 30000 ? 1.7 : .25;   /* a rebound needs a shot just before */
    float* m = 0; float s[SM_N] = { 0 }; double tot = 0; for (int k = 0; k < SL_K; k++) { m = g_sl_m[g->cls][h][k]; double w = tf[k / SL_C] * cf[k % SL_C]; g->w[k] = (float)w; for (int i = 0; i < SM_N; i++) s[i] += (float)(w * m[i]); } tot = s[SM_1]; if (!(tot > 0)) return;
    double u = sl_rnd(g) * tot; int k = 0; for (; k < SL_K - 1; k++) { u -= g->w[k] * g_sl_m[g->cls][h][k][SM_1]; if (u < 0) break; } while (k > 0 && !(g->w[k] * g_sl_m[g->cls][h][k][SM_1] > 0)) k--;
    const float* cw = g_sl_w[g->cls][h][k]; u = sl_rnd(g) * g_sl_m[g->cls][h][k][SM_1]; int n = 0; for (; n < SL_N - 1; n++) { u -= cw[n]; if (u < 0) break; } while (n > 0 && !(cw[n] > 0)) n--;
    memcpy(g->w, s, sizeof s); g->type = (unsigned char)(k / SL_C); g->ctx = (unsigned char)(k % SL_C); g->cell = (unsigned char)n; g->x = g_sl_xg[k][n]; g->pb = 0; g->ec = 1; g->xg = 0;
    { static const float L[SL_B + 1] = { 3, 10, 20, 30, 45, 60, 72 }; int b = n >> 1; double r0 = L[b], r1 = L[b + 1], ds = sqrt(r0 * r0 + sl_rnd(g) * (r1 * r1 - r0 * r0)), lim = b < 4 ? .995 : 42 / ds, cut = b < 2 ? .68 : b < 4 ? .56 : .42 * lim, a; if (lim > .995) lim = .995;
        a = n & 1 ? cut + sl_rnd(g) * (lim - cut) : sl_rnd(g) * cut; if (sl_rnd(g) < .5) a = -a; g->px = (float)(ds * sqrt(1 - a * a)); g->py = (float)(ds * a); if (g->px > 64) g->px = 64;   /* feet out from the goal line, feet off the middle; the blue line is 64 ft out */
        double ay = g->py < 0 ? -g->py : g->py; g->hd = ds <= 29 && ay <= 5 + g->px * .85; g->zone = n & 1 && ds < 45 ? SZ_WIDE : ds <= 20 ? SZ_IN : ds <= 45 ? SZ_OUT : SZ_PT; }   /* high danger: within 29 ft and inside the lines from 2 ft outside the post to the faceoff dot (NHL EDGE) */
    g->stage = 1; }
/* the last attempt is over: file it, and remember what it means for the next stoppage */
static void sl_settle(slgame_t* g) { if (!g->stage) return; int s, ix = sl_who(g->sh, &s), out; if (ix < 0 || !g->ts || g->ts[6] == (unsigned char)g->att0) { g->stage = 0; return; }   /* the engine dropped the shot (first half minute of a period) */
    out = g->stage < 2 ? 0 : g->stage < 3 ? 1 : g->sh[0x764] > g->g0 ? 3 : 2; int b = g->cell >> 1; g->last_side = g->side; g->last_out = out; g->last_t = g->at; g->stage = 0;
    sl_inc(&g->att[s][ix][g->zone]); sl_inc(&g->ty[s][ix][g->type]); if (out >= 2) sl_inc(&g->sog[s][ix][g->zone]); if (out == 3) { sl_inc(&g->goal[s][ix][g->zone]); g->cause = 1; }
    g_sl_log.n[b][0]++; if (out >= 2) { g_sl_log.n[b][1]++; g_sl_log.x[b] += g->xg; } g_sl_log.n[b][2] += out == 3; g_sl_log.blk += !out; g_sl_log.miss += out == 1; g_sl_log.sog += out >= 2; g_sl_log.goal += out == 3;
#ifdef SL_TRACE
    SL_TRACE(g, out);
#endif
}

/* ================= hooks: a = the arguments of the call that was intercepted, the frame of the engine follows them ================= */
#define SLHOOK __attribute__((used, force_align_arg_pointer)) void __cdecl
/* 0xB2BB91: a shot is coming, the engine picks the man who will try to block it */
SLHOOK sl_attempt(unsigned char* eng, int* a, unsigned char* pass) { if (!g_sl_on) return; slgame_t* g = sl_game(eng, 1); if (!g) return; unsigned char* fr = (unsigned char*)(a + 1); sl_settle(g); sl_draw(g, eng, fr, *(unsigned char**)(fr + 0x5c), pass, fr[0x40] & 1); }
/* 0xB2BBB4: his block roll (0xB11F90). A second roll of his (bravery) has to succeed too */
SLHOOK sl_block(unsigned char* eng, int* a, unsigned char* bl) { slgame_t* g = g_sl_on ? sl_game(eng, 0) : 0; if (!g || g->stage != 1 || g->at != g->t || !bl) return; int k = (short)a[0]; const float* s = g->w; double ef = s[SM_B] / s[SM_1], p2 = sl_p1(bl, SI16(bl, 0x708) * 2), p1 = sl_p1(bl, k);
    if (k >= 1000) return; double w = p1 * g_sl_fb[g->type * SL_C + g->ctx][g->cell] / ef; if (w > .96) w = .96; g->pb = (float)(p1 * p2 / ef); a[0] = sl_k1(bl, w); }   /* divided by the mean of all places this shot could have come from: the shooter is blocked as often as the engine wants, only the place decides which shots */
/* 0xB2BDC7: accuracy roll of the shooter; a failed roll misses only while the team has 55% of its attempts on goal */
SLHOOK sl_miss(unsigned char* eng, int* a, unsigned char* sh) { slgame_t* g = g_sl_on ? sl_game(eng, 1) : 0; if (!g || !sh) return; unsigned char* fr = (unsigned char*)(a + 1); if (fr[0x2e]) { sl_settle(g); return; }
    if (g->stage != 1 || g->at != g->t || g->side != (fr[0x40] & 1) || g->sh != sh) { sl_settle(g); sl_draw(g, eng, fr, sh, *(unsigned char**)(fr + 0x44), fr[0x40] & 1); if (g->stage != 1) return; g->att0 = (g->att0 - 1) & 255; }   /* a lucky shot out of nothing: no block roll came before */
    const float* s = g->w; int k = (short)a[0]; double pm = 1 - sl_p1(sh, k), b = g->pb, ef = (s[SM_M] - b * s[SM_BM]) / (s[SM_1] - b * s[SM_B]), w = pm * g_sl_fm[g->type * SL_C + g->ctx][g->cell] / ef; g->stage = 2; if (w > .95) w = .95;
    unsigned char* ts = *(unsigned char**)(fr + 0x34); int gate = ts && (signed char)ts[7] >= (signed char)ts[6] * 55 / 100; if (k < 990) a[0] = sl_k1(sh, 1 - w); else pm = 0;
    g->ec = (float)sl_ex(s, g->pb, gate ? pm : 0); }   /* x is divided by his own mean over the places of this very shot: his goal chance stays the engine's, whoever he is */
/* 0xB2C41C: the goal roll. The shot's value A is moved until the engine's own roll has the chance p * x / mean x */
SLHOOK sl_shot(unsigned char* eng, unsigned char* fr) { slgame_t* g = g_sl_on ? sl_game(eng, 0) : 0; unsigned char* sh = *(unsigned char**)(fr + 0x5c); if (!g || g->stage != 2 || g->sh != sh || g->at != g->t || fr[0x2e]) return; g->stage = 3; int ds = SI32(fr, 0x88) & 1, off = SI32(fr, 0x60); if (off != 0 && off != 10) return;
    double A = SI32(fr, 0x20), Q = SI32(fr, 0x30), M = sl_cl(*(float*)(fr + 0x18), 0, 20), D = SI16(fr, 0xb4 + 2 * ds), G = SI16(fr, 0xa6 + off); int low = g->ts && (signed char)g->ts[0] < 2, st = g->cls % 3; slcal_t* c = sl_cal(g->comp);
    unsigned char* gk = SLOT(eng, ds, 0); double p = 0, w = 0, x = g_sl_xk[g->type * SL_C + g->ctx][g->cell]; if (gk && (gk[0x66a] & 1) && G > 0 && M > 0) { double e = G * (D > 285 ? 4.0 / 3 : 1) * (eng[0x1806] ? .2 : 1) * (fr[0x28 + ds] ? 1.5625 : 1), sl; p = sl_goal(A, Q, M, D, e, low, &sl);
        double k = x / g->ec; w = p < .999 ? p * k : p;
        if (p > 0 && p < .999) { double top = p > .12 ? .97 : .9; if (p * 6 > .97) { double lo = 1; for (int it = 0; it < 3; it++) { double q = 0, z = 0; const float* cw; for (int kk = 0; kk < SL_K; kk++) { cw = g_sl_w[g->cls][g->th][kk]; if (!(g_sl_m[g->cls][g->th][kk][0] > 0)) continue; for (int n = 0; n < SL_N; n++) { double v = p * lo * g_sl_xk[kk][n] / g->ec; q += cw[n] * (v > top ? top : v); z += cw[n] * v / lo; } } if (q > 0) lo *= sl_cl(z / q, 1, 3); } w *= lo; }   /* very good chances: what is cut off at the top goes back to the other cells */
            if (w > top) w = top; double a = A, q = p; for (int it = 0; it < 6 && fabs(q - w) > .004 * w + .0004; it++) { if (sl <= 1e-9) { a += w > q ? 400 : -400; } else a += sl_cl((w - q) / sl, -4000, 4000); a = sl_cl(a, -30000, 30000); q = sl_goal(a, Q, M, D, e, low, &sl); } SI32(fr, 0x20) = (int)floor(a + .5);
#ifdef SL_TRACE
            SL_TRACE2(g, p, w, q, k);
#endif
        } }
    int bd = g->cell >> 1; float *xp = &c->xp[st][bd], *xs = &c->xs[st][bd]; double sc = (*xp + 4 * SL_XC[st][bd]) / (*xs + 4); g->xg = (float)sl_cl(g->x * sl_cl(sc, .02, 8), 0, .95); if (gk) { *xp += (float)(p > 0 ? w : 0); *xs += (float)(g->xg / sc); if (*xs > 400) { *xs *= .5f; *xp *= .5f; } } g_sl_log.xs += g->xg; g_sl_log.ps += p; }
/* for advstats: expected goals of the shot that is being rolled (average shooter and goalie; its place, type, context and strength), before adv's own per-league factor; 0 = no location (penalty shot, switched off) */
static double sl_xg(unsigned char* eng, int* hd) { slgame_t* g = g_sl_on ? sl_game(eng, 0) : 0; if (!g || g->stage != 3 || g->at != g->t) return 0; *hd = g->hd; return g->xg; }

/* ================= faceoffs ================= */
/* what stopped play decides the spot. Result: 0 / 1 = the end that side 0 / 1 attacks, 2 = neutral zone */
static int sl_spot(slgame_t* g, unsigned char* eng) { unsigned t = g->t; double r = sl_rnd(g); int c = g->cause; g->cause = 0; int bad = -1; for (int s = 0; s < 2; s++) { unsigned char* T = *(unsigned char**)(eng + 0x24f8 + 4 * s); int v = T ? (unsigned short)SI16(T, 0x4c160) : 0; if (v != g->pim[s]) { bad = bad < 0 ? s : 2; g->pim[s] = v; } }
    if (t % 1200000 == 0 || c == 1) return 2;                                                   /* start of a period, goal: centre ice */
    if (bad >= 0) return bad < 2 ? bad ^ 1 : r < .5;                                            /* penalty: end zone of the team that took it */
    if (g->last_side >= 0 && g->last_out >= 0 && g->last_out < 3 && t - g->last_t <= 30000 && sl_rnd(g) < (g->last_out == 2 ? .42 : .16)) return g->last_side;   /* the goalie freezes it, or the puck leaves the ice off a shot */
    if (r < .56) return 2;                                                                      /* offside, high stick, puck out between the blue lines */
    int press = g->last_side < 0 ? -1 : g->last_side; double e = sl_rnd(g); return press < 0 ? e < .5 : e < .58 ? press : press ^ 1; }   /* icing and pucks out in an end: more often the end under pressure */
/* 0xB2AC49 won / 0xB2AC8E lost by the team with the puck next: the engine's +-750 on the possession, more in the attacking end, less in the own end */
static void sl_draw_fo(unsigned char* eng, unsigned char* fr, int won) { static const short ADD[2][3] = { { 150, -10, -190 }, { 300, -60, -340 } }; SI32(fr, 0x78) += won ? 750 : -750; if (!g_sl_zone) return; slgame_t* g = sl_game(eng, 1); if (!g) return; sl_settle(g); int side = fr[0x40] & 1;
    if (g->pz_t != g->t || g->pz_used) g->pz = sl_spot(g, eng); g->pz_t = g->t; g->pz_used = 1; int z = g->pz == 2 ? 1 : g->pz == side ? 0 : 2; if (!fr[0x16]) SI32(fr, 0x78) += ADD[won][z];   /* even strength only: a power play keeps the engine's draw */
#ifdef SL_TRACE
    SL_TRACE3(g, side, z, won);
#endif
   
    for (int s = 0; s < 2; s++) { int k = g->pz == 2 ? 1 : g->pz == s ? 0 : 2; for (int i = 0; i < 6; i++) { unsigned char* p = SLOT(eng, s, i); int q, ix = sl_who(p, &q); if (ix >= 0 && !(p[0x66a] & 1) && !p[0x66c]) sl_inc(&g->zs[q][ix][k]); } } g_sl_log.zs[g->pz == 2 ? 1 : 0]++; }
SLHOOK sl_fo_won(unsigned char* eng, unsigned char* fr) { sl_draw_fo(eng, fr, 1); }
SLHOOK sl_fo_lost(unsigned char* eng, unsigned char* fr) { sl_draw_fo(eng, fr, 0); }
/* 2D engine, event 8120 (faceoff won): the zone of the spot the two men stand on */
static void sl_fo2d(unsigned char* eng, int side, int ix) { if (!g_sl_zone || !g_sl_ready || side > 1 || !eng || !readable(eng, 0x2610) || eng[0x2600]) return; unsigned char* w = 0; for (int i = 0; i < 6; i++) { unsigned char* p = SLOT(eng, side, i); if (p && readable(p, 0x7B0) && p[0x665] == ix) w = p; } if (!w) return;
    slgame_t* g = sl_game(eng, 1); if (!g) return; int e = eng[0x173a] ? (side != 0) : !side; double own = SI32(eng, 0x1838 + 4 * (e ^ 1)), opp = SI32(eng, 0x1838 + 4 * e); if (fabs(opp - own) < 100) return; double u = (SI32(w, 0x10) - own) / (opp - own); int z = u > 114.0 / 178 ? 0 : u < 64.0 / 178 ? 2 : 1;   /* goal lines 178 ft apart, blue lines 64 ft out */
    for (int s = 0; s < 2; s++) for (int i = 0; i < 6; i++) { unsigned char* p = SLOT(eng, s, i); int q, x; if (!p || !readable(p, 0x7B0) || (p[0x66a] & 1) || p[0x66c] || (x = sl_who(p, &q)) < 0) continue; sl_inc(&g->zs[q][x][s == side ? z : 2 - z]); } }

/* where a man of side s stands, in feet from the net he attacks: 2D engine, real coordinates (goal lines 178 ft apart). 0 = unusable */
static int sl_xy2d(unsigned char* eng, unsigned char* sh, int s, double* x, double* y) { int e = eng[0x173a] ? (s != 0) : !s; double gx = SI32(eng, 0x1838 + 4 * e), len = fabs(gx - SI32(eng, 0x1838 + 4 * (e ^ 1))); if (len < 100) return 0; *x = fabs(gx - SI32(sh, 0x10)) * 178 / len; *y = fabs((double)SI32(eng, 0x181c) - SI32(sh, 0x14)) * 178 / len; return 1; }
/* high danger by place in the 2D engine; -1 = unknown */
static int sl_hd2d(unsigned char* eng, unsigned char* sh) { double x, y; if (!g_sl_on || !sl_xy2d(eng, sh, sh[0x664] & 1, &x, &y)) return -1; return x * x + y * y <= 29 * 29 && y <= 5 + x * .85; }
/* shot map in the 2D engine. kind 0 attempt (the place is read now), 1 on goal, 2 goal */
static void sl_shot2d(unsigned char* eng, unsigned char* sh, int kind) { if (!g_sl_on || !g_sl_ready || !eng || !sh || eng[0x2600]) return; int s, ix = sl_who(sh, &s); double x, y; if (ix < 0) return; slgame_t* g = sl_game(eng, 1); if (!g) return;
    if (!kind) { if (!sl_xy2d(eng, sh, s, &x, &y)) return; double d = sqrt(x * x + y * y), r = d > 0 ? y / d : 0; g->z2[s] = (unsigned char)(d < 45 && r > (d < 20 ? .68 : .56) ? SZ_WIDE : d <= 20 ? SZ_IN : d <= 45 ? SZ_OUT : SZ_PT); sl_inc(&g->att[s][ix][g->z2[s]]); } else sl_inc(kind == 1 ? &g->sog[s][ix][g->z2[s]] : &g->goal[s][ix][g->z2[s]]); }

/* ================= who goes out: 0xB29A08, the line change of the quick sim (0xB2D810 side, line) ================= */
/* offensive minus defensive role of the three forwards of a line */
static int sl_line_off(unsigned char* T, int u) { unsigned char *ska = *(unsigned char**)(T + 0x20), *tb = VA(0xD39870) + u * 6; int s = 0, n = 0; if (!ska) return 0; for (int k = 3; k < 6; k++) { int sl = tb[k]; if (sl > 63) continue; int ix = (signed char)T[0x4c20a + sl]; if (ix < 3 || ix > 22) continue; unsigned char* p = ska + (ix - 3) * 0x828; if (p[0x665] == 0xff || (p[0x66a] & 3)) continue; s += (signed char)p[0x726] - (signed char)p[0x727]; n++; } return n ? s * 10 / n : 0; }
SLHOOK sl_line(unsigned char* eng, int* a) { if (!g_sl_zone) return; unsigned char* fr = (unsigned char*)(a + 2); slgame_t* g = sl_game(eng, 1); if (!g) return; sl_settle(g); if (g->pz_t != g->t) { g->pz = sl_spot(g, eng); g->pz_t = g->t; g->pz_used = 0; }
    int s = a[0] & 0xff, u = (signed char)a[1]; if (!g_sl_dep || s > 1 || u < 0 || u > 3 || fr[0x16] || eng[0x1806]) return; unsigned char* T = *(unsigned char**)(eng + 0x24f8 + 4 * s); if (!T || T[0x4c152] == 1 || (T[0x4c710] & 0x18)) return;   /* not on special teams, not for a human coach, not with a shortened bench */
    if (g->owe[s] >= 0 && u == g->got[s]) { a[1] = g->owe[s]; g->owe[s] = -1; return; }                                       /* the line that waited gets its shift back */
    if (g->owe[s] >= 0 || u > 2 || g->pz == 2) return; int x = sl_line_off(T, u), y = sl_line_off(T, u + 1), oz = g->pz == s; if (oz ? y - x < 15 : x - y < 15) return; if (sl_rnd(g) > .8) return; g->owe[s] = (signed char)u; g->got[s] = (signed char)(u + 1); a[1] = u + 1; g_sl_log.swaps++; }

/* ================= season counts by zone (advstats.inc calls these under its own lock) ================= */
static slrec_t* sl_find(int pid, int season, int comp, int stage, int make) { if (!g_sl_z || pid <= 0) return 0; unsigned h = ((unsigned)pid * 2654435761u) >> 15; for (int i = 0; i < SL_ZN; i++) { slrec_t* r = &g_sl_z[(h + i) & (SL_ZN - 1)]; if (!r->pid) { if (!make || g_sl_nz >= SL_ZMAX) return 0; memset(r, 0, sizeof *r); r->pid = pid; r->season = (short)season; r->comp = (short)comp; r->stage = (short)stage; g_sl_nz++; return r; }
        if (r->pid == pid && r->season == season && r->comp == comp && r->stage == stage) return r; } return 0; }
static void sl_add16(unsigned short* d, int v) { v += *d; *d = (unsigned short)(v > 65535 ? 65535 : v); }
static void sl_drop_oldest(void) { int o = 9999, n = 0; for (int i = 0; i < SL_ZN; i++) if (g_sl_z[i].pid && g_sl_z[i].season < o) o = g_sl_z[i].season; slrec_t* k = malloc((g_sl_nz + 1) * sizeof *k); if (!k) return; for (int i = 0; i < SL_ZN; i++) if (g_sl_z[i].pid && g_sl_z[i].season != o && n < g_sl_nz) k[n++] = g_sl_z[i]; memset(g_sl_z, 0, SL_ZN * sizeof *g_sl_z); g_sl_nz = 0; for (int i = 0; i < n; i++) { slrec_t* r = sl_find(k[i].pid, k[i].season, k[i].comp, k[i].stage, 1); if (r) *r = k[i]; } free(k); }
static void sl_commit(unsigned char* eng, int s, int ix, int pid, int season, int comp, int stage) { if (!g_sl_ready || s > 1 || ix < 0 || ix >= 24) return; slgame_t* g = 0; for (int i = 0; i < 8; i++) if (g_sl_g[i].eng == eng) g = &g_sl_g[i]; if (!g) return; sl_settle(g); int any = 0; for (int i = 0; i < 4; i++) any |= g->att[s][ix][i]; for (int i = 0; i < 3; i++) any |= g->zs[s][ix][i]; if (!any) return;
    if (g_sl_nz >= SL_ZMAX) sl_drop_oldest(); slrec_t* r = sl_find(pid, season, comp, stage, 1); if (!r) return; for (int i = 0; i < 4; i++) { sl_add16(&r->att[i], g->att[s][ix][i]); sl_add16(&r->sog[i], g->sog[s][ix][i]); sl_add16(&r->goal[i], g->goal[s][ix][i]); } for (int i = 0; i < SL_T; i++) sl_add16(&r->ty[i], g->ty[s][ix][i]); for (int i = 0; i < 3; i++) sl_add16(&r->zs[i], g->zs[s][ix][i]); }
static void sl_end(unsigned char* eng) { if (!g_sl_ready) return; for (int i = 0; i < 8; i++) if (g_sl_g[i].eng == eng) { g_sl_g[i].eng = 0; g_sl_g[i].stamp = 0; }
    if (++g_sl_log.games % 500 == 0 && g_log) { static const char* B[SL_B] = { "0-10", "10-20", "20-30", "30-45", "45-60", "60+" }; fprintf(g_log, "SLCHK games=%u attempts: blocked=%u missed=%u sog=%u goals=%u xg=%.1f engine=%.1f lineswaps=%u faceoffs end=%u neutral=%u rows=%d\n", g_sl_log.games, g_sl_log.blk, g_sl_log.miss, g_sl_log.sog, g_sl_log.goal, g_sl_log.xs, g_sl_log.ps, g_sl_log.swaps, g_sl_log.zs[0], g_sl_log.zs[1], g_sl_nz);
        for (int b = 0; b < SL_B; b++) fprintf(g_log, "SLCHK %s ft: attempts=%u sog=%u goals=%u xg=%.1f\n", B[b], g_sl_log.n[b][0], g_sl_log.n[b][1], g_sl_log.n[b][2], g_sl_log.x[b]); } }
/* comp -1 / stage -1 = all. 1 = found */
int sl_get(int pid, int season, int comp, int stage, slrec_t* o) { int n = 0; memset(o, 0, sizeof *o); o->pid = pid; o->season = (short)season; if (!g_sl_z || pid <= 0) return 0; unsigned h = ((unsigned)pid * 2654435761u) >> 15; for (int i = 0; i < SL_ZN; i++) { slrec_t* r = &g_sl_z[(h + i) & (SL_ZN - 1)]; if (!r->pid) break; if (r->pid != pid || r->season != season || (comp != -1 && r->comp != comp) || (stage != -1 && r->stage != stage)) continue;
        for (int k = 0; k < 4; k++) { sl_add16(&o->att[k], r->att[k]); sl_add16(&o->sog[k], r->sog[k]); sl_add16(&o->goal[k], r->goal[k]); } for (int k = 0; k < SL_T; k++) sl_add16(&o->ty[k], r->ty[k]); for (int k = 0; k < 3; k++) sl_add16(&o->zs[k], r->zs[k]); n++; } return n > 0; }
/* the file next to the adv snapshot of the same save. f is closed by the caller */
static int sl_have(void) { return g_sl_z != 0; }
static int sl_write(FILE* f, int day) { int hd[4] = { SL_MAGIC, sizeof(slrec_t), day, g_sl_nz }; int ok = fwrite(hd, sizeof hd, 1, f) == 1; for (int i = 0; i < SL_ZN && ok; i++) if (g_sl_z[i].pid) ok = fwrite(&g_sl_z[i], sizeof(slrec_t), 1, f) == 1; return ok; }
static void sl_read(FILE* f, int day) { if (!g_sl_z) return; int hd[4]; memset(g_sl_z, 0, SL_ZN * sizeof *g_sl_z); g_sl_nz = 0; if (!f) return; if (fread(hd, sizeof hd, 1, f) == 1 && hd[0] == SL_MAGIC && hd[1] == (int)sizeof(slrec_t) && hd[2] == day && hd[3] >= 0 && hd[3] <= SL_ZMAX) { slrec_t r; for (int i = 0; i < hd[3] && fread(&r, sizeof r, 1, f) == 1; i++) { if (r.pid <= 0 || r.season < 1950 || r.season > 2200) continue; slrec_t* e = sl_find(r.pid, r.season, r.comp, r.stage, 1); if (e) *e = r; } } }

/* ================= installing ================= */
#ifndef SL_US
#define SL_US "_"
#endif
void *g_sl_o_line, *g_sl_o_att, *g_sl_o_blk, *g_sl_o_miss, *g_sl_o_shot;
/* the return address of the intercepted call lies between the saved registers (0x20) and its arguments */
#define SLSTUB(name, fn, extra, n) __attribute__((naked)) static void name(void) { __asm__ volatile("pushal\n\t leal 0x24(%esp),%eax\n\t " extra "pushl %eax\n\t pushl %ebp\n\t call " SL_US fn "\n\t addl $" n ",%esp\n\t popal\n\t jmp *" SL_US
SLSTUB(sl_st_line, "sl_line", "", "8") "g_sl_o_line"); }
SLSTUB(sl_st_blk, "sl_block", "pushl %ecx\n\t ", "12") "g_sl_o_blk"); }
SLSTUB(sl_st_miss, "sl_miss", "pushl %ecx\n\t ", "12") "g_sl_o_miss"); }
SLSTUB(sl_st_att, "sl_attempt", "pushl %edi\n\t ", "12") "g_sl_o_att"); }   /* edi = the passer or 0 */
__attribute__((naked)) static void sl_st_shot(void) { __asm__ volatile("pushal\n\t leal 0x20(%esp),%eax\n\t pushl %eax\n\t pushl %ebp\n\t call " SL_US "sl_shot\n\t addl $8,%esp\n\t popal\n\t jmp *" SL_US "g_sl_o_shot"); }
__attribute__((naked)) static void sl_st_won(void) { __asm__ volatile("pushal\n\t leal 0x24(%esp),%eax\n\t pushl %eax\n\t pushl %ebp\n\t call " SL_US "sl_fo_won\n\t addl $8,%esp\n\t popal\n\t ret"); }
__attribute__((naked)) static void sl_st_lost(void) { __asm__ volatile("pushal\n\t leal 0x24(%esp),%eax\n\t pushl %eax\n\t pushl %ebp\n\t call " SL_US "sl_fo_lost\n\t addl $8,%esp\n\t popal\n\t ret"); }
static void shotloc_install(void) { int on = g_ini[0] && GetPrivateProfileIntA("engine", "shot_location", 0, g_ini), zn = g_ini[0] && GetPrivateProfileIntA("engine", "zone_starts", 0, g_ini), dp = g_ini[0] && GetPrivateProfileIntA("engine", "zone_deploy", 0, g_ini); if (!on && !zn) { logf_("shot location and zone starts: off"); return; }
    static const unsigned char s_won[8] = { 0x81, 0x44, 0x24, 0x78, 0xEE, 0x02, 0, 0 }, s_lost[8] = { 0x81, 0x6C, 0x24, 0x78, 0xEE, 0x02, 0, 0 }, s_qs[6] = { 0x8B, 0x5C, 0x24, 0x60, 0x8B, 0xCD }; unsigned char *ln = VA(0xB29A08), *at = VA(0xB2BB91), *bl = VA(0xB2BBB4), *ms = VA(0xB2BDC7), *sh = VA(0xB2C41C), *wo = VA(0xB2AC49), *lo = VA(0xB2AC8E);
    int zok = ln[0] == 0xE8 && !memcmp(wo, s_won, 8) && !memcmp(lo, s_lost, 8), sok = at[0] == 0xE8 && bl[0] == 0xE8 && ms[0] == 0xE8 && (sh[0] == 0xE9 || !memcmp(sh, s_qs, 6)); if ((on && !sok) || (zn && !zok)) { logf_("shot location: bytes differ (%d %d) - off", sok, zok); return; }   /* checked before anything is changed */
    g_sl_z = VirtualAlloc(0, SL_ZN * sizeof(slrec_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); unsigned char* m = VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!g_sl_z || !m) { logf_("shot location: no memory - off"); return; }
    InitializeCriticalSection(&g_sl_cs); sl_tables();
    if (on) { g_sl_o_att = adv_target(at); g_sl_o_blk = adv_target(bl); g_sl_o_miss = adv_target(ms); if (sh[0] == 0xE9) g_sl_o_shot = adv_target(sh); else { memcpy(m, sh, 6); m[6] = 0xE9; *(int*)(m + 7) = (int)(sh + 6 - (m + 11)); g_sl_o_shot = m; }
        adv_write(at, 0xE8, (void*)sl_st_att); adv_write(bl, 0xE8, (void*)sl_st_blk); adv_write(ms, 0xE8, (void*)sl_st_miss); adv_write(sh, 0xE9, (void*)sl_st_shot); }
    if (zn) { g_sl_o_line = adv_target(ln); adv_write(ln, 0xE8, (void*)sl_st_line); unsigned char* f[2] = { wo, lo }; void* to[2] = { (void*)sl_st_won, (void*)sl_st_lost }; for (int i = 0; i < 2; i++) { DWORD old; if (VirtualProtect(f[i], 8, PAGE_EXECUTE_READWRITE, &old)) { memset(f[i] + 5, 0x90, 3); VirtualProtect(f[i], 8, old, &old); adv_write(f[i], 0xE8, to[i]); } } }
    g_sl_on = on; g_sl_zone = zn; g_sl_dep = zn && dp; g_sl_ready = 1; logf_("shot location: %s, zone starts: %s, lines by zone: %s", on ? "on" : "off", zn ? "on" : "off", g_sl_dep ? "on" : "off"); }

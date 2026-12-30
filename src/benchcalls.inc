/* What a head coach does during a match: three choices that combine (out/BENCHCALLS_MAP.md, benchcalls_api.h). 2D engine only, every enhanced league.
     Plan    Our Game | Push the Pace (D joins the rush) | Pucks Deep (simple, low risk) | Protect the Lead (sit back) | Go For It (everyone up)
     Tone    Steady | Finish Checks | Stay Disciplined
     Bench   Roll Four Lines | Shorten the Bench | Match Top Line
   - who: the head coach, also a manager's club's when he stands behind the bench (coach+0x66A = 1); the manager who coaches himself (human_bench()) chooses in the live game screen and the AI does nothing for him
   - Plan: the engine asks 0xB1B9B0 for a man's instruction, the answer is shifted; nothing is written into a tactic. The rest is the quality of the chances at BOTH ends (difficulty at the goalie roll). Everything gives and costs
   - Tone: how readily men hit, take risks and lose their heads (in-match values, taken back exactly; 0xB3B661 the check itself). Checks cost penalties, position and energy, discipline costs an edge along the boards
   - Bench: the ORDER of the lines (matchup.inc). A short bench plays with the engine's own fatigue: more ice for the best, less in the tank later. A match needs the last change: easy at home, on the fly on the road
   - it takes a shift or two to take hold, wears off when it goes on for long (the price does not), and works as well as coach (Tactics, Motivating, Discipline), roster, age and morale allow
   - AI: score, clock, the other bench, tired legs, penalties and power plays against tonight, their top line. One to three changes a night, mostly in the third. The coach's type (coachmind.inc) decides how
   Replaces the seven calls. [benchcalls] enabled=1 ai=1 human=1 pct=100 (how often the AI, 0..200) strength_pct=100 (0..200) lines=1 keys=1 log=1; [tougher] enabled / pct = the AI's Tone. Runs under g_cs, except bc_slider, bc_check
   and the roll, which only read. All state of a match is in g_tgc (replay.inc): the same match gives the same calls. */
enum { BC_NONE, BC_PUSH, BC_ALLOUT, BC_SMART, BC_LOCK, BC_TOUGH, BC_CALM, BC_N };   /* the inner numbers: Plan = 0..4 in this order, Tone = 0, TOUGH, CALM */
static const unsigned char BC_OFPLAN[BP_N] = { BC_NONE, BC_PUSH, BC_SMART, BC_LOCK, BC_ALLOUT };
static const char* const BC_TITLE[BM_N] = { "Plan", "Tone", "Bench" }; static const unsigned char BC_CNT[BM_N] = { BP_N, BT_N, BB_N };
static const char* const BC_NAMES[BM_N][5] = { { "Our Game", "Push the Pace", "Pucks Deep", "Protect the Lead", "Go For It" }, { "Steady", "Finish Checks", "Stay Disciplined" }, { "Roll Four Lines", "Shorten the Bench", "Match Top Line" } };
static const char* const BC_HINTS[BM_N][5] = { { "Play the way we prepared", "D joins the rush", "Keep it simple, low risk", "Sit back, block the middle", "Everyone up, big risk" }, { "No special message", "Hit everything, more penalties", "Stay out of the box" }, { "Everybody plays, fresh legs", "Best lines more, tired later", "Our checkers on their best line" } };
static const char* const BC_TAGS[BM_N][5] = { { "ourgame", "pace", "deep", "protect", "goforit" }, { "steady", "checks", "disciplined" }, { "roll", "short", "match" } };
/* sl = shift of the ten instructions (0 mentality 1 aggressiveness 2 backchecking 3 gap 4 puck pressure 5 hitting 6 tempo 7 passing 8 shooting 9 dumping);
   own / opp = log of the difficulty of the own shots and of the shots against (1% difficulty is worth about 0.5% goals); good = 1: the own side is the gain, 2: the other side is */
typedef struct { signed char sl[10]; float own, opp; unsigned char good; } bcdef_t;
#ifndef BC_TUNE
#define BC_TUNE static const
#endif
BC_TUNE bcdef_t BCD[BC_N] = {
  { { 0 }, 0, 0, 0 },
  { { 1, 0, 0, 0, 1, 0, 0, 0, 1, 0 }, .10f, .09f, 1 },       /* the instructions alone already give the other side more */
  { { 2, 0, -1, 0, 2, 0, 0, 0, 2, 0 }, .45f, .52f, 1 },
  { { 0, 0, 1, 0, 0, 0, 0, -1, 0, 1 }, .12f, -.35f, 2 },     /* pucks in deep and safe passes cost more offense than they save: part of it is given back */
  { { 0, 0, 1, 0, 0, 0, 0, 0, -1, 1 }, -.15f, -.58f, 2 },    /* mentality down would lose the puck and the game (TACTICS_MAP: -0.7 goals) */
  { { 0 }, 0, 0, 0 }, { { 0 }, 0, 0, 0 } };
static int g_tg_on, g_tg_wired, g_tg_pct = 100, g_tg_log = 1, g_bc_on, g_bc_ai = 1, g_bc_hum = 1, g_bc_pct = 100, g_bc_str = 100, g_bc_lines = 1, g_bc_keys = 1; static unsigned g_tg_inigen;
#ifndef TG_BASE
#define TG_BASE 0.0125f            /* chance at one look (every 45 s of play), usual coach, reasons worth 1 */
#define TG_CBASE 0.0070f
#endif
#ifndef TG_CONV
#define TG_CONV 80                 /* per mille of the stick plays of a man with hit = .75 */
#endif
#ifndef BC_CALMO
#define BC_CALMO .16f               /* Stay Disciplined: what it costs, log of the difficulty of the shots */
#define BC_CALMP .22f
#endif
#define TG_CCONV 9u               /* per cent of the checks left out while disciplined */
#define TG_TARGET 0.20             /* share of games with a Tone of the AI; the base drifts slowly towards it */
#define TG_F 4
/* per mille: men who hit, the others, calm, deep / protect. Finishing checks costs position */
static const struct { unsigned short off; short hit, oth, calm, smart; } TGF[TG_F] = { { 0x710, 90, 40, -60, -25 }, { 0x706, 60, 25, -50, -25 }, { 0x71E, 25, 0, 0, 0 }, { 0x80E, -12, -15, 0, 0 } };
typedef struct { unsigned char* pl; int id; float hit, star, ca, e0; short add[TG_F]; unsigned char pts, gls; } tgm_t;
typedef struct { int sec; short cf, ca, gf, ga; float xf, xa; short hf, ha, hit; } bcl_t;      /* xf, xa expected goals, hf, ha chances from close in, hit hits of the team while they were out */
typedef struct { int since[BM_N], last[BM_N], until, look, blook, tlook, pen[4], npen, pen0, hits, nt, nc, g0, att, ppa, says, nsay, changes; float tough, calm, power, star, q, off, def, att_, disc, mor, young, dspd, jug, det, hot, used[BC_N], legs; volatile float own, opp;
    unsigned char ok, human, bench, pulled, out, camp, tgt, thits, tlooked, ch[BM_N]; volatile unsigned char state, tone, on; signed char cl, cp; bcl_t ln[4], pr[3]; char why[64]; tgm_t m[23]; } tgs_t;
typedef struct { unsigned char* eng; int club, t, tl, used, called, replay, per, ot; signed char l2; tgs_t s[2]; } tgc_t;
static tgc_t g_tgc[4]; static volatile int g_tg_live; static unsigned g_tg_turn, g_tg_games, g_tg_nlog, g_bc_nlog, g_tg_rn = 0x2545F491u; static double g_tg_rate = 1, g_tg_ema = TG_TARGET;
static struct { double sec, hit, pen, gf, ga, sf, sa, fight; unsigned n; } g_tgt[BC_N]; static unsigned g_tg_called, g_tg_why[8]; static struct { double sec; unsigned n; } g_bcb[BB_N]; static unsigned g_bc_chg[4];   /* by period */
static struct { double sec, gf; } g_bcl[5][2], g_bcx[3][2];   /* x: the last ten minutes when tied; own goalie out late, behind by one; by more */
#ifndef BC_EXTRA
#define BC_EXTRA 1.0f
#endif
static int g_bc_tie = 100, g_bc_ext = 100, g_bc_ot = 100; static struct { double sec, sh, gl; unsigned n; } g_bcot;
#ifndef BC_OT3
#define BC_OT3 2.0f
#endif
static unsigned g_bc_cmb[3][3], g_bc_hums;        /* third period by score (-2, -1, 0, +1, +2) and own / other goals; after two periods: led by 1, 2, 3+: won, overtime, lost */
static float tg_c(float v, float a, float b) { return !(v > a) ? a : v > b ? b : v; }
static unsigned tg_rnd(void) { g_tg_rn ^= g_tg_rn << 13; g_tg_rn ^= g_tg_rn >> 17; g_tg_rn ^= g_tg_rn << 5; return g_tg_rn; }
static tgc_t* tg_ctx(void* e) { for (int i = 0; i < 4; i++) if (g_tgc[i].used && g_tgc[i].eng == e) return &g_tgc[i]; return 0; }
static unsigned char* tg_team(unsigned char* e, int sd) { return *(unsigned char**)(e + 0x24F8 + 4 * sd); }
static int bc_int(const char* k, int d, int hi) { int x = GetPrivateProfileIntA("benchcalls", k, d, g_ini); return x < 0 ? 0 : x > hi ? hi : x; }
static void tg_ini(void) { if (g_tg_inigen == g_ini_gen && g_tg_inigen) return; g_tg_inigen = g_ini_gen; if (!g_ini[0]) return; g_bc_on = g_tg_wired && bc_int("enabled", 1, 1); g_bc_ai = bc_int("ai", 1, 1); g_bc_hum = bc_int("human", 1, 1); g_bc_pct = bc_int("pct", 100, 200); g_bc_str = bc_int("strength_pct", 100, 200); g_bc_lines = bc_int("lines", 1, 1); g_bc_keys = bc_int("keys", 1, 1); g_bc_tie = bc_int("tie_pct", 100, 200); g_bc_ext = bc_int("extra_man_pct", 100, 200); g_bc_ot = bc_int("overtime_pct", 100, 200);
    g_tg_on = g_tg_wired && GetPrivateProfileIntA("tougher", "enabled", 1, g_ini) != 0; int x = GetPrivateProfileIntA("tougher", "pct", 100, g_ini); g_tg_pct = x < 0 ? 0 : x > 300 ? 300 : x; g_tg_log = bc_int("log", 1, 1) && GetPrivateProfileIntA("tougher", "log", 1, g_ini) != 0; }
/* what the human asked for. Kept apart from the match: the engine rebuilds a game (it plays it ahead to find the highlights) and the call must survive that */
#define BCW_N 100
#define BM_TARGET BM_N         /* the man to go after: a slot 3-22 of the other side, 0 nobody */
typedef struct { int seed, day, club, n; unsigned stamp; struct { unsigned ev; int ck; unsigned short call; /* menu << 8 | choice */ } h[BCW_N]; } bcw_t; static bcw_t g_bcw[4]; static unsigned g_bcw_n; static unsigned rp_ev_of(unsigned char* e);   /* every call with the number of match events before it (replay.inc): when the match is played again he says it at the same moment */
static bcw_t* bc_wish(unsigned char* e, int sd, int make) { unsigned char* T = tg_team(e, sd); if (!T || !readable(T + 0x4C110, 4)) return 0; int club = *(int*)(T + 0x4C110), day = game_day(e), seed = *(int*)(e + 4); bcw_t* o = &g_bcw[0]; for (int i = 0; i < 4; i++) { bcw_t* w = &g_bcw[i]; if (w->stamp && w->seed == seed && w->day == day && w->club == club) return w; if (w->stamp < o->stamp) o = w; }
    if (!make) return 0; memset(o, 0, sizeof *o); o->seed = seed; o->day = day; o->club = club; o->stamp = ++g_bcw_n; return o; }
/* and never before the clock he said it at, even if the events should not agree */
static int bc_wish_at(const bcw_t* w, int menu, unsigned ev, int ck) { int k = 0; for (int i = 0; w && i < w->n && ((w->h[i].ev < ev && w->h[i].ck <= ck) || w->h[i].ck + 60000 < ck); i++) if (w->h[i].call >> 8 == menu) k = w->h[i].call & 255; return k < (menu == BM_TARGET ? 23 : menu == BM_FIGHT ? 2 : BC_CNT[menu]) ? k : 0; }
/* what the head coach has been told: heard between the periods, so a word during a period counts from the next one on */
static int bct_from(int per) { return (per < 1 ? 0 : per - 1) * 1200000 + 1500; }
static int bct_at(const bcw_t* w, int menu, int per) { int k = 0, ck = bct_from(per); for (int i = 0; w && i < w->n && w->h[i].ck <= ck; i++) if (w->h[i].call >> 8 == menu && (menu != BM_FIGHT || per < 2 || w->h[i].ck > bct_from(per - 1))) k = w->h[i].call & 255; return k < (menu == BM_TARGET ? 23 : menu == BM_FIGHT ? 2 : BC_CNT[menu]) ? k : 0; }
static void bc_wish_add(bcw_t* w, int menu, int k, unsigned ev, int ck) { if (w->n && w->h[w->n - 1].ev > ev) while (w->n && w->h[w->n - 1].ev > ev) w->n--; if (w->n == BCW_N) { for (int i = 0; i < BCW_N - 1; i++) if (w->h[i].call >> 8 == menu) { memmove(w->h + i, w->h + i + 1, (BCW_N - 1 - i) * sizeof *w->h); w->n--; break; } if (w->n == BCW_N) w->n--; } w->h[w->n].ev = ev; w->h[w->n].ck = ck; w->h[w->n++].call = (unsigned short)(menu << 8 | k); }
/* ---- how much of a message is left: the same one for a long time is heard less and less; an intermission helps ---- */
static float bc_fade(const tgs_t* s, int k) { return k ? tg_c(1 - (s->used[k] - 600) / 3000, .45f, 1) : 1; }
/* ---- in-match values: the exact amount added is remembered, as in pest.inc; both may work on the same value ---- */
static void tg_values(tgc_t* c, int sd, int plan, int tone) { tgs_t* s = &c->s[sd]; float pw = s->power * bc_fade(s, BC_TOUGH), over = 1 + .35f * s->young + .5f * tg_c(.55f - s->disc, 0, .4f), pc_ = bc_fade(s, BC_CALM) * tg_c(.75f + .5f * s->disc, .7f, 1.2f);   /* young or undisciplined men overdo the hitting */
    for (int i = 3; i < 23; i++) { tgm_t* m = &s->m[i]; if (!m->pl) continue; if (!readable(m->pl, 0x828) || *(unsigned char**)(m->pl + 0x24) != c->eng || *(int*)(m->pl + 0x50) != m->id) { m->pl = 0; continue; }
        for (int f = 0; f < TG_F; f++) { short* v = (short*)(m->pl + TGF[f].off); int b = *v - m->add[f]; float x = tone == BC_TOUGH ? (m->hit * TGF[f].hit + (1 - m->hit) * TGF[f].oth) * (f < 2 ? pw * over : pw) : tone == BC_CALM ? TGF[f].calm * pc_ : 0;
            if (plan == BC_SMART || plan == BC_LOCK) x += TGF[f].smart; int k = (int)x, w = b > 50 ? b * k / 1000 : 0; if (w > 0 && b + w > 700) w = b > 700 ? 0 : 700 - b; if (w < 0 && b + w < 50) w = 50 - b; *v = (short)(b + w); m->add[f] = (short)w; } } }
/* legs, 0-100. The engine's own energy (+0x6E8) moves little in a game: a usual night takes 3 points, a whole night on a short bench 8. Here a usual night ends near 75. Who starts tired starts lower */
static float bc_leg(float e0, float e) { return tg_c(100 - 8 * (e0 - e) - 2 * (100 - e0), 0, 100); }
/* exhibition games: everybody comes from camp at about 70 (condition times match fitness). Only what tonight took counts there, or both benches stand at the bottom of the scale from the second period on. [benchcalls] camp_legs=0: as before */
static float bc_legx(const tgs_t* s, float e0, float e) { return s->camp ? tg_c(100 - 8 * (e0 - e), 0, 100) : bc_leg(e0, e); }
static float bc_legs(const tgs_t* s, unsigned char* T) { static const unsigned char P[13] = { 4, 5, 6, 9, 10, 11, 14, 15, 16, 2, 3, 7, 8 }; float a = 0; int n = 0; for (int i = 0; i < 13; i++) { int ix = (signed char)T[0x4C20A + P[i]]; if (ix < 3 || ix > 22 || !s->m[ix].pl || !readable(s->m[ix].pl, 0x828)) continue; a += bc_legx(s, s->m[ix].e0, *(short*)(s->m[ix].pl + 0x6E8) / 100.0f); n++; } return n ? a / n : 100; }
/* no legs left: a step late at both ends */
static float bc_tire(const tgs_t* s) { return s->pulled ? 0 : tg_c((64 - s->legs) * .005f, 0, .18f); }
/* how much of the plan there is right now. The gain needs the men for it: speed and skill (and D who can skate) to push, defenders to sit back */
/* three against three: nobody is left to cover, a lost puck is a two on one or a breakaway the other way. For the engine it was a quiet five minutes: .11 goals a minute, half of the overtimes went to the shoot-out (NHL about .2 and a third).
   Good for both teams, a little more for the one with speed and hands. Regular season only; four against four a third of it. [benchcalls] overtime_pct=100 */
static float bc_ot(tgc_t* c, const tgs_t* s) { unsigned char *e = c->eng, *A = tg_team(e, 0), *B = tg_team(e, 1); if (e[0x1739] != 4 || e[0x17B2] >= 10 || s->pulled || A[4] != B[4] || A[4] > 5) return 0; return BC_OT3 * g_bc_ot / 100.0f * (A[4] <= 4 ? 1 : .33f) * (1 + .15f * s->off); }
static void bc_level(tgc_t* c, int sd) { tgs_t* s = &c->s[sd]; int k = s->state; float ti = bc_tire(s), mo = s->ch[BM_BENCH] == BB_MATCH && !s->pulled ? .05f * g_bc_str / 100.0f : 0;   /* matching: the scorers wait for their shift, changes on the fly */
    float so = 0, sp = 0; if (s->tone == BC_CALM && !s->pulled) { float x = tg_c((c->t - s->since[BM_TONE]) / 90.0f, 0, 1) * tg_c(1.25f - .5f * s->disc, .7f, 1.3f) * g_bc_str / 100.0f; so = BC_CALMO * x; sp = BC_CALMP * x; }   /* nobody fights for the inside of the ice: easier shots against, harder ones for */
    if (k == BC_NONE || s->pulled || g_bc_str <= 0) { s->own = -.5f * ti - mo - so + (s->out ? BC_EXTRA * g_bc_ext / 100.0f * (1 + .15f * s->off) : 0) + bc_ot(c, s);   /* six against five: one man more at the net and at every rebound. The engine gave it nothing: 3.2 goals per 60 for the team behind, real about 6 */ s->opp = ti + sp; s->on = 0; return; } const bcdef_t* d = &BCD[k]; float age = (float)(c->t - s->since[BM_PLAN]), r = tg_c(age / 90, 0, 1) * g_bc_str / 100.0f;
    int up = k == BC_PUSH || k == BC_ALLOUT; float fit = up ? s->off : s->def, sk = .20f * s->q + .10f * fit + .06f * s->mor, gain = tg_c(1 + sk, .65f, 1.35f) * bc_fade(s, k), cost = tg_c(1 - .5f * sk + (up ? .10f * s->young - .14f * s->dspd : 0), .80f, 1.30f);
    s->own = d->own * r * (d->good == 1 ? gain : cost) - .5f * ti - mo - so + bc_ot(c, s); s->opp = d->opp * r * (d->good == 2 ? gain : cost) + ti + sp; s->on = age >= 25; }
static int bc_sgn(int k) { return k == BC_PUSH || k == BC_ALLOUT ? 1 : k == BC_SMART || k == BC_LOCK ? -1 : 0; }
/* ---- a change is made ---- */
static void bc_say(tgc_t* c, int sd, int menu, int was, int now) { tgs_t* s = &c->s[sd]; if (!g_bc_lines) return; unsigned x = rnd(100); if (s->nsay >= 3 || c->t - s->says < 240 || x >= (menu == BM_PLAN ? 55u : 35u) || (!now && menu != BM_PLAN)) return;   /* rare: only when somebody in the booth would notice */
    static const char* const P[BM_N][5] = { { "MOD_BENCH_BACK", "MOD_BENCH_PACE", "MOD_BENCH_DEEP", "MOD_BENCH_PROTECT", "MOD_BENCH_GOFORIT" }, { 0, "MOD_BENCH_CHECKS", "MOD_BENCH_DISCIPLINE" }, { 0, "MOD_BENCH_SHORT", "MOD_BENCH_MATCH" } };
    void *p = 0, *q = 0; for (int i = 1; i < 6 && !p; i++) { void* z = *(void**)(c->eng + 0x24C8 + 0x18 * sd + 4 * i); if (readable(z, 0x800) && !(PB(z, 0x66A) & 1)) p = z; } for (int i = 1; i < 6 && !q; i++) { void* z = *(void**)(c->eng + 0x24C8 + 0x18 * (sd ^ 1) + 4 * i); if (readable(z, 0x800) && !(PB(z, 0x66A) & 1)) q = z; } if (!p || !q) return;
    int ok = fire_pool(c->eng, P[menu][now], p, q); if (!ok && menu == BM_PLAN) { int a = bc_sgn(BC_OFPLAN[was]), b = bc_sgn(BC_OFPLAN[now]), ev = now == BP_GOFORIT ? 432 : b > 0 ? (a < 0 ? 438 : 433) : b < 0 ? (a > 0 ? 439 : now == BP_PROTECT ? 435 : 434) : a > 0 ? 436 : 437; if (*(unsigned short*)VA(0x171198C + ev * 20)) { fire_event(c->eng, 8000 + ev, p, 0); ok = 1; } }   /* without the new lines: the game's own for tactics that change */
    if (ok) { s->says = c->t; s->nsay++; } }
static void bc_set(tgc_t* c, int sd, int menu, int k, const char* why) { tgs_t* s = &c->s[sd]; int was = s->ch[menu]; if (was == k) return; s->ch[menu] = (unsigned char)k; s->since[menu] = s->last[menu] = c->t;
    if (menu == BM_PLAN) s->state = BC_OFPLAN[k]; else if (menu == BM_TONE) s->tone = k == BT_CHECKS ? BC_TOUGH : k == BT_DISCIPLINE ? BC_CALM : 0; if (menu != BM_BENCH) tg_values(c, sd, s->state, s->tone); bc_level(c, sd); int n = 0; for (int i = 0; i < 4; i++) if (g_tgc[i].used) n += g_tgc[i].s[0].state + g_tgc[i].s[1].state + g_tgc[i].s[0].tone + g_tgc[i].s[1].tone + 1; g_tg_live = n;
    if (!why) return;   /* the match is over */
    snprintf(s->why, sizeof s->why, "%s", why); s->changes++; int per = c->eng[0x1739]; if (!c->replay) { if (k) { if (menu == BM_BENCH) g_bcb[k].n++; else g_tgt[menu == BM_PLAN ? s->state : s->tone].n++; } g_bc_chg[per > 3 ? 3 : per < 1 ? 0 : per - 1]++; if (s->bench) g_bc_hums++; }
    if (g_log && g_tg_log && !c->replay && (s->bench || ++g_bc_nlog <= 600 || g_bc_nlog % 50 == 0)) fprintf(g_log, "BENCH %s %s->%s club=%d %s per=%d min=%d lead=%d why=\"%s\" coach=%.2f attack=%.2f roster=%.2f/%.2f legs=%.0f\n", BC_TITLE[menu], BC_TAGS[menu][was], BC_TAGS[menu][k], club_id(*(void**)(c->eng + 0x24C8 + 0x18 * sd + 4)), s->bench ? "manager" : s->human ? "manager's head coach" : "ai", per, c->eng[0x1735], pest_score_of(c->eng, sd) - pest_score_of(c->eng, sd ^ 1), why, s->q, s->att_, s->off, s->def, s->legs);
    bc_say(c, sd, menu, was, k); }
static void bc_off(tgc_t* c) { for (int i = 0; i < 2; i++) for (int k = 0; k < BM_N; k++) bc_set(c, i, k, 0, 0); }
/* ---- a match starts ---- */
static void tg_begin(unsigned char* e) { tgc_t* c = tg_ctx(e); if (!c) { for (int i = 0; i < 4 && !c; i++) if (!g_tgc[i].used) c = &g_tgc[i]; if (!c) c = &g_tgc[g_tg_turn++ & 3]; }   /* a context left behind is dropped without touching its players: that match is gone */
    memset(c, 0, sizeof *c); c->eng = e; c->t = c->tl = pest_clock(e); c->per = e[0x1739]; c->l2 = -99; c->club = club_id(*(void**)(e + 0x24C8 + 4)); c->replay = e[0x9F1] != 0 || e[0x9F0] != 0; c->used = 1; g_tg_live = 1; unsigned char* fx = bc_int("camp_legs", 1, 1) ? cp_fixture(e) : 0; int camp = fx && readable(fx, 0x40) && (cp_friendly(fx) || *(short*)fx == *(int*)VA(0xF80F08));
    for (int sd = 0; sd < 2; sd++) { tgs_t* s = &c->s[sd]; s->camp = (unsigned char)camp; unsigned char* T = tg_team(e, sd); if (!T || !readable(T, 0x700) || !readable(T + 0x4C100, 0x100)) continue; s->hits = T[0x4C17B]; rprof_t t = {0}, q, u; int n = 0, nd = 0, ny = 0; float ca = 0, mor = 0, dsp = 0; s->cl = s->cp = -1; s->legs = 100; unsigned char* club = 0; s->tough = s->calm = s->power = 1;
        for (int i = 3; i < 23; i++) { unsigned char* p = roster_at(e, sd, i); if (!p || !readable(p, 0x828) || (p[0x66A] & 1)) continue; unsigned* st = staff_of(p); if (!readable(st, 0x84)) continue; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) continue; if (!club) club = (unsigned char*)st[13];
            tgm_t* m = &s->m[i]; m->pl = p; m->id = *(int*)(p + 0x50); role_prof(pd, &q); t.grit += q.grit; t.skill += q.skill; t.speed += q.speed; t.def += q.def; if (i >= 15) { dsp += (float)q.speed; nd++; } { int ag = person_age((unsigned char*)st); ny += ag > 0 && ag < 24; } mor += pd[0x1B] >= 1 && pd[0x1B] <= 20 ? pd[0x1B] : 12; m->hit = tg_c((float)(at_(pd, 0x39) * .5 + at_(pd, 0x29) * .3 + at_(pd, 0x4B) * .2 - (q.grit + q.skill + q.speed + q.def) / 4) / 20 + .4f, 0, 1); m->star = m->ca = *(short*)(pd + 12); m->e0 = *(short*)(p + 0x6E8) / 100.0f; ca += m->star; n++; }
        if (n < 10 || !club || !readable(club, 0x258)) continue; for (int i = 3; i < 23; i++) if (s->m[i].pl) s->m[i].star = tg_c((s->m[i].star - ca / n - 6) / 30, 0, 1);
        unsigned char* hc = *(unsigned char**)(club + 0xA4); if (hc && (!readable(hc, 0x80) || !*(void**)(hc + 0x2C))) hc = 0; s->human = (unsigned char)club_human(club); s->bench = (unsigned char)human_bench(T + 0x28); s->ok = hc && T[0x28 + 0x66A];   /* bench: the manager stands there himself; ok: a head coach does (also the human's) */
        role_usual((t.grit + t.skill + t.speed + t.def) / 4 / n, &u); float z = tg_c((float)((t.grit / n - u.grit) / 2.6), -2, 2); s->off = tg_c((float)((t.skill / n - u.skill) / 1.8 * .5 + (t.speed / n - u.speed) / 2.3 * .5), -1.5f, 1.5f); s->def = tg_c((float)((t.def / n - u.def) / 2.4), -1.5f, 1.5f); s->mor = tg_c((mor / n - 12) / 6, -1, 1); s->young = tg_c((ny / (float)n - .25f) * 2.5f, -.4f, 1); s->dspd = nd ? tg_c((float)((dsp / nd - u.speed) / 2.5), -1.5f, 1.5f) : 0;
        float ph = (float)rattr(hc, 22, 55), mo = (float)rattr(hc, 10, 50), di = (float)rattr(hc, 4, 55), mm = (float)rattr(hc, 9, 50), ta = (float)rattr(hc, 14, 55); s->att_ = (float)rattr(hc, 0, 50) / 100; s->disc = di / 100; s->q = tg_c((.5f * ta + .3f * mo + .1f * di + .1f * mm - 60) / 25, -1, 1);
        rsys_t* rs = rsys_rec(*(int*)(club + 8), 0); int sys = rs && rs->season ? rs->sys : 0;
        s->tough = tg_c(1 + (ph - 55) / 45 + (mo - 50) / 90 - (di - 55) / 70, .10f, 2.2f) * (z > 0 ? 1 + .35f * z : 1 + .42f * z) * (sys == RS_HEAVY ? 1.4f : sys == RS_SKILL ? .55f : sys == RS_STRUCT ? .8f : 1);   /* a small skilled team: .16 x .55 */
        s->calm = tg_c(1 + (di - 55) / 50 + (mm - 50) / 90, .15f, 2.0f); s->power = tg_c(1 + (mo - 50) / 120, .7f, 1.35f); if (sys == RS_STRUCT) s->att_ -= .12f; if (sys == RS_SKILL) s->att_ += .10f; s->att_ += .10f * (float)cmi_trait(hc, CMIT_ATT); s->jug = (float)cmi_trait(hc, CMIT_JUGGLE); s->det = (float)cmi_trait(hc, CMIT_DETAIL); s->hot = (float)cmi_trait(hc, CMIT_HOT); } }
/* ---- BCSTAT, every 500 games ---- */
static void tg_stat(void) { if (!g_log) return; double all = 0, G = g_tg_games; for (int k = 0; k <= BC_LOCK; k++) all += g_tgt[k].sec; for (int k = 0; k < BC_N; k++) { double h = g_tgt[k].sec / 3600; if (h > 0) fprintf(g_log, "BCSTAT %s a game=%.3f time=%.1f%% per 60: goals=%.2f against=%.2f shots=%.1f against=%.1f hits=%.1f minors=%.2f fights=%.3f\n", k == BC_TOUGH ? "checks" : k == BC_CALM ? "disciplined" : BC_TAGS[0][k == BC_PUSH ? 1 : k == BC_SMART ? 2 : k == BC_LOCK ? 3 : k == BC_ALLOUT ? 4 : 0], g_tgt[k].n / G, 100 * g_tgt[k].sec / all, g_tgt[k].gf / h, g_tgt[k].ga / h, g_tgt[k].sf / h, g_tgt[k].sa / h, g_tgt[k].hit / h, g_tgt[k].pen / h, g_tgt[k].fight / h); }
    fprintf(g_log, "BCSTAT games=%u changes a team=%.2f by period %.2f/%.2f/%.2f/%.2f short a game=%.3f (%.1f%% of the time) match=%.3f (%.1f%%) their top line met=%.1f%% by pair=%.1f%% of %u | tone rate=%.2f", g_tg_games, (g_bc_chg[0] + g_bc_chg[1] + g_bc_chg[2] + g_bc_chg[3]) / G / 2, g_bc_chg[0] / G / 2, g_bc_chg[1] / G / 2, g_bc_chg[2] / G / 2, g_bc_chg[3] / G / 2, g_bcb[1].n / G, 100 * g_bcb[1].sec / all, g_bcb[2].n / G, 100 * g_bcb[2].sec / all, g_mu_hard[0] ? 100.0 * g_mu_hard[1] / g_mu_hard[0] : 0, g_mu_hard[0] ? 100.0 * g_mu_hard[2] / g_mu_hard[0] : 0, g_mu_hard[0], g_tg_rate);
    for (int i = 0; i < 3; i++) fprintf(g_log, " | led by %d after two: %u won %u to overtime %u lost", i + 1, g_bc_cmb[i][0], g_bc_cmb[i][1], g_bc_cmb[i][2]); fprintf(g_log, " | manager's changes=%u\n", g_bc_hums);
    fprintf(g_log, "BCTHIRD hours / goals of the team"); for (int i = 0; i < 5; i++) fprintf(g_log, "%s %+d: %.1f / %.0f", i ? "," : "", i - 2, g_bcl[i][0].sec / 3600, g_bcl[i][0].gf); fprintf(g_log, " | last ten minutes, tied %.2f / %.0f | goalie out, down one %.2f / %.0f for %.0f against, down two or more %.2f / %.0f for %.0f against\n", g_bcx[0][0].sec / 3600, g_bcx[0][0].gf, g_bcx[1][0].sec / 3600, g_bcx[1][0].gf, g_bcx[1][1].gf, g_bcx[2][0].sec / 3600, g_bcx[2][0].gf, g_bcx[2][1].gf);
    fprintf(g_log, "BCOT overtimes=%u minutes %.0f shots %.0f goals %.0f, decided before the shoot-out %.0f%%\n", g_bcot.n, g_bcot.sec / 60, g_bcot.sh, g_bcot.gl, g_bcot.n ? 100 * g_bcot.gl / g_bcot.n : 0); }
static void bc_view_keep(tgc_t* c);
static void tg_end(tgc_t* c) { unsigned char* e = c->eng; bc_view_keep(c); bc_off(c); c->used = 0; if (c->replay || (!c->s[0].ok && !c->s[1].ok)) return; g_tg_games++; if (c->called) g_tg_called++; g_tg_ema += ((c->called ? 1 : 0) - g_tg_ema) * .003;
    if (c->l2 != -99 && c->l2) { int s = c->l2 > 0 ? 0 : 1, n = c->l2 > 0 ? c->l2 : -c->l2, f = pest_score_of(e, s) - pest_score_of(e, s ^ 1); if (n > 3) n = 3; g_bc_cmb[n - 1][e[0x1739] > 3 ? 1 : f > 0 ? 0 : 2]++; }
    if (g_tg_pct) g_tg_rate = tg_c((float)(g_tg_rate * (1 + .02 * (TG_TARGET * g_tg_pct / 100.0 - g_tg_ema))), .4f, 2.5f); if (g_tg_games % 500 == 0) tg_stat(); }
/* ---- what score and clock ask for, for this coach. A bold coach (Attacking, his system, his type) goes for it sooner and sits on a lead later. In the playoffs everybody is tighter; when the other side
   comes with everything, a leading team drops back sooner ---- */
static int bc_plan(tgc_t* c, int sd, int lead, int rem) { tgs_t *s = &c->s[sd], *o = &c->s[sd ^ 1]; unsigned char* e = c->eng; int po = e[0x17B2] >= 10; float a = tg_c(s->att_ - (po ? .06f : 0), .1f, .95f), m = rem / 60.0f, push = o->state == BC_ALLOUT ? 2.0f : o->state == BC_PUSH ? .8f : 0;
    if (e[0x1739] > 3) return 0; if (lead < 0) { if (lead >= -3 && m <= (lead == -1 ? 2.0f + 4 * a : lead == -2 ? 4.5f + 4 * a : 7.0f + 3 * a)) return BP_GOFORIT; if (lead >= -4 && m <= (lead == -1 ? 11.0f + 12 * a : 20.0f + 10 * a)) return s->legs < 62 && lead >= -2 && m > 8 ? 0 : BP_PACE; return 0; }   /* no legs left for a long chase: he waits for the last minutes */
    if (lead == 0) return m <= (g_bc_tie ? (11.5f - 9 * a) * g_bc_tie / 100.0f + (po ? 1 : 0) : a < .33f && !po ? 5 : 0) && m > (g_bc_tie ? .4f : 1) ? BP_DEEP : 0;                                                       /* a careful coach plays for the point */
    if (lead <= 2 && m <= (lead == 1 ? 10.0f : 7.5f) - 6 * a + 3 * s->disc + push + (po ? 1 : 0)) return BP_PROTECT; if (m <= (lead == 1 ? 15.0f : lead == 2 ? 20.0f : 27.0f) - 9 * a + push + (s->legs < 62 ? 3 : 0)) return BP_DEEP; return 0; }
static const char* const BC_NUM[10] = { "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine" };
static const char* bc_when(char* b, int lead, int rem, int po) { int m = (rem + 30) / 60; const char* n = BC_NUM[lead < 0 ? (lead < -9 ? 9 : -lead) : lead > 9 ? 9 : lead]; char x[24]; if (m > 9) snprintf(x, sizeof x, "%d minutes", m); else snprintf(x, sizeof x, m <= 0 ? "seconds" : m == 1 ? "a minute" : "%s minutes", BC_NUM[m < 0 ? 0 : m]); snprintf(b, 60, lead < 0 ? "Down %s, %s left" : lead > 0 ? "Up %s, %s left" : po ? "Tied, %s left" : "Tied, %s left: play for the point", lead ? n : x, x); return b; }
/* their best line tonight: attempts for minus against with it on the ice, goals count double and more */
static int bc_topline(tgc_t* c, int sd, float* v) { tgs_t* s = &c->s[sd]; unsigned char* T = tg_team(c->eng, sd); int t = -1; float b = -1; for (int l = 0; l < 4; l++) { float a = 0; int n = 0; for (int k = 0; k < 3; k++) { int ix = (signed char)T[0x4C20A + 5 * l + 4 + k]; if (ix >= 3 && ix < 23 && s->m[ix].pl) { a += s->m[ix].ca; n++; } } if (n && a / n > b) { b = a / n; t = l; } } *v = t >= 0 ? s->ln[t].cf - s->ln[t].ca + 4.0f * (s->ln[t].gf - s->ln[t].ga) : 0; return t; }
/* ---- the man to go after ---- */
static void bc_tset(tgc_t* c, int sd, int slot) { tgs_t* s = &c->s[sd]; if (s->tgt == slot) return; s->tgt = (unsigned char)slot; s->thits = 0; if (slot) hg_note(c->eng, 5); bc_level(c, sd); unsigned char* o = slot ? roster_at(c->eng, sd ^ 1, slot) : 0; if (g_log && !c->replay) fprintf(g_log, "BENCH Target club=%d %s pid=%d\n", club_id(*(void**)(c->eng + 0x24C8 + 0x18 * sd + 4)), s->bench ? "manager" : "ai", o ? person_id(o) : 0);
    if (!o || !g_bc_lines) return; void* p = 0; int best = -1; for (int i = 1; i < 6; i++) { void* z = *(void**)(c->eng + 0x24C8 + 0x18 * sd + 4 * i); if (readable(z, 0x800) && !(PB(z, 0x66A) & 1) && PS(z, 0x710) > best) best = PS(z, 0x710), p = z; } if (p) fire_pool(c->eng, "MOD_TARGET", p, o); }
/* a coach of the game: the star who wanted out of his club, always; in a hot game a tough coach sometimes picks the best man of the other side. Looked at once a match */
static void bc_tai(tgc_t* c, int sd) { tgs_t *s = &c->s[sd], *o = &c->s[sd ^ 1]; if (s->tlooked) return; s->tlooked = 1; const hg_t* h = hg_of(c->eng); int pid = (h->retk[sd ^ 1] & 255) >= 18 ? h->ret[sd ^ 1] : 0, t = 0; float b = .5f; if (!pid && (h->hot < 40 || s->tough < 1.1f || rnd(100) >= (unsigned)(h->hot / 2))) return; for (int i = 3; i < 23; i++) { if (!o->m[i].pl) continue; if (pid) { if (person_id(o->m[i].pl) == pid) t = i; } else if (o->m[i].star > b) b = o->m[i].star, t = i; } if (t) bc_tset(c, sd, t); }
/* ---- a stoppage or a line change: does he change something? ---- */
static void tg_look(tgc_t* c, int sd) { tgs_t *s = &c->s[sd], *o = &c->s[sd ^ 1]; unsigned char *e = c->eng, *T = tg_team(e, sd), *O = tg_team(e, sd ^ 1); int t = c->t, per = e[0x1739], min = e[0x1735], lead = pest_score_of(e, sd) - pest_score_of(e, sd ^ 1), late = per == 3 && min >= 10, sh = T[4] < O[4], rem = per <= 3 ? 3600 - t : 0, po = e[0x17B2] >= 10; char wb[64];
    if (s->bench) { bcw_t* w = g_bc_on && g_bc_hum ? bc_wish(e, sd, 0) : 0; for (int k = 0; k < BM_N; k++) bc_set(c, sd, k, bc_wish_at(w, k, g_game_events, *(int*)(e + 0x1730)), "The manager's call"); bc_tset(c, sd, bc_wish_at(w, BM_TARGET, g_game_events, *(int*)(e + 0x1730))); return; }
    int told[BM_N] = { 0 }; if (g_bc_on && g_bc_hum && s->ok && s->human) { bcw_t* w = bc_wish(e, sd, 0); if (w && w->n) { for (int k = 0; k < BM_N; k++) { told[k] = bct_at(w, k, per); if (k == BM_PLAN && per >= 3 && rem < 300 && lead < 0) told[k] = 0;      /* the last five minutes from behind are the coach's own */
            if (told[k] && s->ch[k] != told[k] && g_log && !c->replay) fprintf(g_log, "COACHTALK taken up menu %d choice %d per=%d %d:%02d\n", k, told[k], per, min, e[0x1736]); if (told[k]) bc_set(c, sd, k, told[k], "What the GM asked for"); } int tg = bct_at(w, BM_TARGET, per); if (tg >= 3) bc_tset(c, sd, tg); else if (s->tgt && per > 1 && bct_at(w, BM_TARGET, per - 1) == s->tgt) bc_tset(c, sd, 0); } }
    if (g_bc_on && g_bc_ai && s->ok && !s->tgt) bc_tai(c, sd);
    if (g_bc_on && g_bc_ai && s->ok) { int want = bc_plan(c, sd, lead, rem), st = s->ch[BM_PLAN];
        if (told[BM_PLAN]) ; else if (st && want != st) { int turn = bc_sgn(BC_OFPLAN[want]) != bc_sgn(BC_OFPLAN[st]); if (turn ? t - s->last[BM_PLAN] >= 25 || lead * bc_sgn(BC_OFPLAN[st]) >= 0 : (int)rnd(100) < 30) bc_set(c, sd, BM_PLAN, want, want ? bc_when(wb, lead, rem, po) : lead == 0 ? "All square, back to our game" : per > 3 ? "Overtime" : "Back to our game"); }
        else if (want && want != st && t >= s->look) { s->look = t + 45; int p = (int)((want == BP_GOFORIT ? 60 : want == BP_PROTECT ? 40 : !lead ? 45 : 26) * (1 + .4f * s->q)) * g_bc_pct / 100; if ((int)rnd(100) < p) bc_set(c, sd, BM_PLAN, want, bc_when(wb, lead, rem, po)); }
        /* the bench: ends when its reason is gone */
        int b = s->ch[BM_BENCH]; float tv; int tl = bc_topline(c, sd ^ 1, &tv); if (told[BM_BENCH]) ; else if (b == BB_SHORT && (lead > 2 || lead < -3 || per > 3 || s->legs < 48 || (lead == 0 && t - s->since[BM_BENCH] > 240))) bc_set(c, sd, BM_BENCH, 0, s->legs < 48 ? "Tired legs, everybody plays" : "Back to four lines"); if (!told[BM_BENCH] && b == BB_MATCH && (lead < -1 || lead > 2 || per > 3)) bc_set(c, sd, BM_BENCH, 0, "No need to match any more");
        if (!told[BM_BENCH] && t >= s->blook) { s->blook = t + 60; b = s->ch[BM_BENCH]; float k = g_bc_pct / 100.0f, p = 0; int x = (int)rnd(1000);
            if (!b && per == 3 && rem > 60 && s->legs > 66 && lead >= -2 && lead <= 1 && lead && rem < (lead < 0 ? 660 : 400) + 120 * s->jug) { p = (lead < 0 ? 95 : 60) * (1 + .5f * s->jug + .3f * s->hot) * (1 + .2f * s->q) * (po ? 1.3f : 1) * k; if (x < p) { bc_set(c, sd, BM_BENCH, BB_SHORT, bc_when(wb, lead, rem, po)); b = BB_SHORT; } }
            if (!b && tl >= 0 && per <= 3 && t > 900 && lead >= -1 && lead <= 2 && (tv >= 7 || (late && lead > 0 && tv > 0))) { p = (sd ? 22 : 40) * (1 + .6f * s->det) * (1 + .3f * s->q) * (tv >= 12 ? 1.6f : 1) * (po ? 1.4f : 1) * k; if (x < p) bc_set(c, sd, BM_BENCH, BB_MATCH, tv >= 7 ? "Their top line is taking over" : "Keep their top line quiet"); } } }
    int np = 0; for (int i = 0; i < 4; i++) if (s->pen[i] && t - s->pen[i] < 720) np++;
    if (told[BM_TONE]) return; if (s->ch[BM_TONE]) { if (s->ok && (t >= s->until || (s->ch[BM_TONE] == BT_CHECKS && (s->npen - s->pen0 >= 2 || lead >= 2 || (late && lead > 0))))) bc_set(c, sd, BM_TONE, 0, s->npen - s->pen0 >= 2 ? "That cost too many penalties" : "Message delivered"); return; }
    if (!g_tg_on || !s->ok || t < s->tlook) return; s->tlook = t + 45; if (per > 3 || (s->last[BM_TONE] && t - s->last[BM_TONE] < 600)) return;
    pctx_t* pc_ = pest_ctx(e); float tilt = pc_ ? pc_->tilt[sd] : 0, hv = pc_ ? pc_->heavy[sd ^ 1] : 0, r[4], v[4]; int d = o->hits - s->hits;
    r[0] = tg_c(s->star, 0, 1.6f) * .55f; r[1] = hv >= 1.5f && tilt > 12 ? .10f + tilt / 90 : 0; r[2] = d >= 6 ? tg_c((d - 5) / 10.0f, 0, 1) * .5f : 0; r[3] = (lead == -1 || lead == -2) && (per == 2 || (per == 3 && min < 10)) ? .30f + ((signed char)T[0x4C15B] + 3 < (signed char)O[0x4C15B] ? .25f : 0) : 0;
    v[0] = late && lead >= 1 && lead <= 3 ? .60f : 0; v[1] = np >= 3 ? 1.0f : np == 2 ? .60f : 0; v[2] = s->ppa ? .45f * s->ppa : sh ? .30f : 0; v[3] = tilt > 40 ? .35f : 0;   /* ppa: goals against on their power play tonight */
    float a = 0, b = 0; int ia = 0, ib = 0; for (int i = 0; i < 4; i++) { a += r[i]; b += v[i]; if (r[i] > r[ia]) ia = i; if (v[i] > v[ib]) ib = i; } if (lead >= 2) a *= .3f; if (np >= 2 || sh || (per == 3 && min >= 12)) a = 0; if (s->legs < 60) a *= .4f;
    a *= s->nt ? 0 : s->tough * TG_BASE; b *= s->nc ? 0 : s->calm * TG_CBASE; float k = (float)(g_tg_rate * g_tg_pct / 100.0), x = rnd(100000) / 100000.0f; int st = x < a * k ? BT_CHECKS : x < (a + b) * k ? BT_DISCIPLINE : 0; if (!st) return;
    static const char* const W[8] = { "They went after our best man", "Tired of their pests", "They are outhitting us", "We need a spark", "Protect the lead, no penalties", "Too many penalties tonight", "Their power play is hurting us", "Heads are getting hot" };
    s->until = t + (st == BT_CHECKS ? 420 : 300) + (int)rnd(180); s->pen0 = s->npen; if (st == BT_CHECKS) s->nt++; else s->nc++; c->called = 1; g_tg_why[st == BT_CHECKS ? ia : 4 + ib]++; bc_set(c, sd, BM_TONE, st, W[st == BT_CHECKS ? ia : 4 + ib]); }
/* ---- matchup.inc asks ---- */
static int bc_bench_mode(unsigned char* co) { if (!g_tg_wired || !g_bc_on) return 0; tgc_t* c = tg_ctx(*(void**)(co + 0x24)); int s = co[0x668]; return c && s < 2 && !c->s[s].pulled ? c->s[s].ch[BM_BENCH] : 0; }
/* a short bench rides who is going tonight: attempts and goals with the line on the ice, on top of what it is worth; a line with nothing in the tank sits */
static int bc_unit(const tgs_t* s, unsigned char* T, int f, int n) { float a = 0; int k = 0; for (int i = 0; i < n; i++) { int ix = (signed char)T[0x4C20A + f + i]; if (ix >= 3 && ix < 23 && s->m[ix].pl) { a += bc_legx(s, s->m[ix].e0, *(short*)(s->m[ix].pl + 0x6E8) / 100.0f); k++; } } return k ? (int)(a / k) : 100; }
static int bc_hot_line(unsigned char* co, int r, const float* fo, const unsigned char* fv) { tgc_t* c = tg_ctx(*(void**)(co + 0x24)); if (!c) return r; tgs_t* s = &c->s[co[0x668]]; unsigned char* T = *(unsigned char**)(co + 0x664); int cur = (signed char)co[0x66D], en[4], b = r; float bv = -99, top = 0; for (int l = 0; l < 4; l++) if (fv[l] && fo[l] > top) top = fo[l];
    for (int l = 0; l < 4; l++) { if (!fv[l]) continue; en[l] = bc_unit(s, T, 5 * l + 4, 3); if (l == cur && l != r) continue; const bcl_t* x = &s->ln[l]; float v = (l == r) * .55f + (fo[l] - top) / 22 + tg_c((x->cf - x->ca) / (4 + .5f * (x->cf + x->ca)) * 2 + .30f * (x->gf - x->ga), -.8f, .8f) * (1 + .3f * s->hot) - (en[l] < 60 ? (60 - en[l]) / 30.0f : 0) + rnd(1000) / 3300.0f; if (v > bv) { bv = v; b = l; } } return b; }
static int bc_short_pair(unsigned char* co, int r) { unsigned char* T = *(unsigned char**)(co + 0x664); int cur = (signed char)co[0x66E], a, b; tgc_t* c = tg_ctx(*(void**)(co + 0x24)); if (!c) return r; tgs_t* s = &c->s[co[0x668]]; a = bc_unit(s, T, 2, 2); b = bc_unit(s, T, 7, 2); if (rnd(100) < 40) return r; int k = cur == 0 ? 1 : cur == 1 ? 0 : a >= b ? 0 : 1; return (k ? b : a) < 45 ? r : k; }
/* a shot was taken (advstats.inc): what it was worth goes to the lines that are out */
void bc_xg(void* eng, int sd, double x, int hd) { tgc_t* c = eng ? tg_ctx(eng) : 0; if (!c || sd < 0 || sd > 1 || !(x > 0)) return; for (int i = 0; i < 2; i++) { tgs_t* s = &c->s[i]; for (int k = 0; k < 2; k++) { int z = k ? s->cp : s->cl; if (z < 0) continue; bcl_t* q = k ? &s->pr[z] : &s->ln[z]; if (i == sd) q->xf += (float)x, q->hf += hd != 0; else q->xa += (float)x, q->ha += hd != 0; } } }
/* ---- from the add_event handler after pest_event: ev = the engine's event, a = its arguments (a[0] may have become a big hit) ---- */
static int bc_rel(int ev) { return (ev >= 8139 && ev <= 8146 && ev != 8144) || ev == 8136 || ev == 8441 || ev == 8442; }
static int bc_five(unsigned char* e) { unsigned char *A = tg_team(e, 0), *B = tg_team(e, 1); return A[4] == 6 && B[4] == 6; }
static void bc_lines(tgc_t* c, int dt) { unsigned char* e = c->eng; int five = bc_five(e); for (int i = 0; i < 2; i++) { tgs_t* s = &c->s[i]; unsigned char* co = tg_team(e, i) + 0x28; if (five && dt > 0) { if (s->cl >= 0) s->ln[s->cl].sec += dt; if (s->cp >= 0) s->pr[s->cp].sec += dt; } int l = (signed char)co[0x66D], p = (signed char)co[0x66E]; s->cl = (signed char)(five && l >= 0 && l < 4 ? l : -1); s->cp = (signed char)(five && p >= 0 && p < 3 ? p : -1); } }
static int g_bc_busy; static void tg_event_in(int ev, unsigned* a) { unsigned char* e = (unsigned char*)a[1]; if (!readable(e, 0x2600)) return; tgc_t* c = tg_ctx(e);
    if (ev == 8385 || ev == 8115) { tg_ini(); if ((!g_tg_on && !g_bc_on) || e[0x2600]) { if (c) { bc_off(c); c->used = 0; } return; } if (!g_game_detailed) return; int cl = club_id(*(void**)(e + 0x24C8 + 4)); if (!c || pest_clock(e) + 5 < c->t || (cl >= 0 && c->club != cl)) { tg_begin(e); c = tg_ctx(e); } }
    if (!c) return; int t = pest_clock(e); { int d = t - c->tl; c->tl = t; if (!e[0x259C] && !*(int*)(e + 0x25A0)) bc_lines(c, d < 0 || d > 1200 ? 0 : d); }
    int sd = (int)(a[3] & 0xFF), os = (int)(a[5] & 0xFF), hi = (int)(a[2] & 0xFF), oi = (int)(a[4] & 0xFF), so = e[0x259C] || *(int*)(e + 0x25A0);
    if (bc_rel(ev)) { if (sd > 1 || so) return; c->s[sd].att++; for (int i = 0; i < 2; i++) { tgs_t* s = &c->s[i]; if (s->cl >= 0) { if (i == sd) s->ln[s->cl].cf++; else s->ln[s->cl].ca++; } if (s->cp >= 0) { if (i == sd) s->pr[s->cp].cf++; else s->pr[s->cp].ca++; } } return; }
    int dt = t - c->t; if (dt < 0 || dt > 1200) dt = 0; c->t = t; int lead = pest_score_of(e, 0) - pest_score_of(e, 1);
    if (e[0x1739] != c->per) { if (c->per == 2 && e[0x1739] == 3) c->l2 = (signed char)lead; c->per = e[0x1739]; for (int i = 0; i < 2; i++) for (int k = 0; k < BC_N; k++) c->s[i].used[k] *= .7f; }   /* the intermission gives something back */
    for (int i = 0; i < 2; i++) { tgs_t* s = &c->s[i]; unsigned char* T = tg_team(e, i); if (readable(T + 0x4C150, 0x30)) { int h = T[0x4C17B], n = T[0x4C15B]; if (h > s->hits) { if (s->cl >= 0) s->ln[s->cl].hit += h - s->hits; if (s->cp >= 0) s->pr[s->cp].hit += h - s->hits; } if (!c->replay) { if (h > s->hits) { g_tgt[s->state].hit += h - s->hits; if (s->tone) g_tgt[s->tone].hit += h - s->hits; } if (n > s->g0 && e[0x1739] == 4 && e[0x17B2] < 10) g_bcot.sh += n - s->g0; if (n > s->g0) { g_tgt[s->state].sf += n - s->g0; g_tgt[c->s[i ^ 1].state].sa += n - s->g0; } } s->hits = h; s->g0 = n; }   /* the engine's own counts: in a collision it decides itself whose hit it was */
        if (dt) { s->used[s->state] += dt; if (s->tone) s->used[s->tone] += dt; if (!c->replay) { g_tgt[s->state].sec += dt; if (s->tone) g_tgt[s->tone].sec += dt; g_bcb[s->ch[BM_BENCH]].sec += dt; } if (s->star > 0) s->star *= powf(.5f, dt / 420.0f); if (e[0x1739] == 3 && !c->replay) { int l = i ? -lead : lead; l = l < -2 ? 0 : l > 2 ? 4 : l + 2; g_bcl[l][0].sec += dt; } }
        if (ev == 8100 || ev == 8385) { s->legs += .25f * (bc_legs(s, T) - s->legs); if (s->tone && ev == 8385) tg_values(c, i, s->state, s->tone); }
        s->pulled = !goalie_on(e, 0) || !goalie_on(e, 1); s->out = !goalie_on(e, i) && goalie_on(e, i ^ 1) && e[0x1739] == 3 && t >= 3000; bc_level(c, i);
        if (!i && dt && !c->replay && e[0x1739] == 4 && e[0x17B2] < 10 && !so) { if (!c->ot) { c->ot = 1; g_bcot.n++; } g_bcot.sec += dt; }
        if (dt && !c->replay && e[0x1739] == 3 && t >= 3000) { int l = i ? -lead : lead; if (!l) g_bcx[0][0].sec += dt; else if (s->out && l < 0) g_bcx[l < -1 ? 2 : 1][0].sec += dt; } }
    switch (ev) {
    case 8343: tg_end(c); return;
    case 8109: case 8393: return;
    case 8043: case 8044: if (sd > 1 || os > 1 || sd == os) return; if (oi >= 3 && oi < 23) c->s[os].star += c->s[os].m[oi].star * ((short)a[0] == 8041 || (short)a[0] == 8042 ? .8f : .10f); return;
    case 8164: case 8157: case 8158: case 8159: if (sd > 1) return; if (!so) for (int i = 2; i <= 6; i += 2) { int ix = (int)(a[i] & 0xFF); if (ix >= 3 && ix < 23) { c->s[sd].m[ix].pts++; c->s[sd].m[ix].gls += i == 2; } } if (!so && tg_team(e, sd)[4] > tg_team(e, sd ^ 1)[4]) c->s[sd ^ 1].ppa++; if (!so && ev != 8159) for (int i = 0; i < 2; i++) { tgs_t* s = &c->s[i]; if (s->cl >= 0) { if (i == sd) s->ln[s->cl].gf++; else s->ln[s->cl].ga++; } if (s->cp >= 0) { if (i == sd) s->pr[s->cp].gf++; else s->pr[s->cp].ga++; } }
        if (!c->replay && e[0x1739] == 4 && e[0x17B2] < 10 && !so) g_bcot.gl++;
        if (!c->replay && e[0x1739] == 3 && t >= 3000 && !so) { int l = sd ? -lead : lead; if (!l) g_bcx[0][0].gf++; else if (c->s[sd].out && l < 0) g_bcx[l < -1 ? 2 : 1][0].gf++; else if (c->s[sd ^ 1].out && l > 0) g_bcx[l > 1 ? 2 : 1][1].gf++; }
        if (c->replay) return; g_tgt[c->s[sd].state].gf++; g_tgt[c->s[sd ^ 1].state].ga++; for (int i = 0; i < 2; i++) if (c->s[i].tone) { if (i == sd) g_tgt[c->s[i].tone].gf++; else g_tgt[c->s[i].tone].ga++; } if (e[0x1739] == 3 && ev != 8159) { int l = sd ? -lead : lead; for (int i = 0; i < 2; i++) { int x = i ? -l : l; x = x < -2 ? 0 : x > 2 ? 4 : x + 2; g_bcl[x][i].gf++; } } return;   /* the score still is the one before the goal */
    case 8400: case 8401: if (sd > 1 || os > 1) return; if (!c->replay) { g_tgt[c->s[sd].state].fight += .5; g_tgt[c->s[os].state].fight += .5; } if (hi >= 3 && hi < 23) c->s[sd].star += .8f * c->s[sd].m[hi].star; if (oi >= 3 && oi < 23) c->s[os].star += c->s[os].m[oi].star; return;
    default: if (so) return; tg_look(c, 0); tg_look(c, 1); } }
static void tg_event(int ev, unsigned* a) { if (!g_tg_wired || g_bc_busy) return; if (!bc_rel(ev)) switch (ev) { case 8385: case 8115: case 8100: case 8043: case 8044: case 8164: case 8157: case 8158: case 8159: case 8400: case 8401: case 8343: case 8109: case 8393: break; default: return; } g_bc_busy = 1; tg_event_in(ev, a); g_bc_busy = 0; }
/* H_ASSESS, before pest_assess: every minor counts, whoever called it */
static void tg_assess(unsigned* a) { int mn = a[2] & 0xFF; if (!g_tg_wired || (mn != 2 && mn != 4)) return; unsigned char* p = (unsigned char*)a[0]; if (!readable(p, 0x810) || p[0x664] > 1) return; tgc_t* c = tg_ctx(*(void**)(p + 0x24)); if (!c) return; tgs_t* s = &c->s[p[0x664]]; s->pen[s->npen++ & 3] = pest_clock(c->eng) + 1; if (!c->replay) { g_tgt[s->state].pen++; if (s->tone) g_tgt[s->tone].pen++; } }
/* ---- 0xB1B9B0, a man's instruction: in front of systems.inc. A man told to take it easy (a minus, set before the game) is left out of Finish Checks; shorthanded nobody chases hits or offense ---- */
static signed char (__fastcall *g_tg_sl)(void*, void*, int);
static inline __attribute__((always_inline)) signed char bc_add(unsigned char* pi, int k, signed char v);
static signed char __fastcall bc_slider(unsigned char* pi, void* edx, int k) { signed char v; if (!g_mq_sl || (void*)g_tg_sl != (void*)sy_slider || !mq_slider(pi, k, &v) || (v && (k & 255) != 1 && (k & 255) != 2 && (k & 255) != 3 && (k & 255) != 4 && (k & 255) != 5 && (k & 255) != 7 && (k & 255) != 8)) v = g_tg_sl(pi, edx, k); return bc_add(pi, k, v); }
/* what the bench adds to a man's instruction v */
static inline __attribute__((always_inline)) signed char bc_add(unsigned char* pi, int k, signed char v) { if (!g_tg_live) return v; k = (signed char)k; if ((unsigned)k > 9) return v; unsigned char* pl = *(unsigned char**)pi; tgc_t* c = tg_ctx(*(void**)(pl + 0x24)); int sd = pl[0x664]; if (!c || sd > 1) return v; tgs_t* s = &c->s[sd];
    int st = s->state, tn = s->tone; if (!(st && s->on) && tn != BC_TOUGH && tn != BC_CALM) return v;   /* most of the time */
    int sh = tg_team(c->eng, sd)[4] < tg_team(c->eng, sd ^ 1)[4], d = v; if (st && s->on && !(bc_sgn(st) > 0 && sh)) d += BCD[st].sl[k];
    if (tn == BC_TOUGH) { if ((k == 4 || k == 5) && v == 0 && !sh) d += 1; } else if (tn == BC_CALM) { if ((k == 5 || (k == 1 && !(tg_rnd() & 3))) && v >= 0) d -= 1; }   /* Aggressiveness -1 all the time takes away 35% of the minors: a quarter of the time is enough */
    return (signed char)(d == v ? v : d > 2 ? 2 : d < -2 ? -2 : d); }
/* ---- 0xB3B661, the only call of 0xB239B0: a defending man in reach of an opponent chooses what to do. 100 stay with him, 500 / 501 / 509 stick on the puck, 600.. body. Told to finish
   his checks, a man who likes to hit takes the body instead of the stick now and then; calmed down, the stick instead of the body ---- */
typedef int (__thiscall *tgchk_fn)(void*, void*, unsigned char*, int); static tgchk_fn g_tg_chk;
static int grd_check(unsigned char* pl, unsigned char* tgt, int r);   /* grind.inc */
#ifndef BC_H1
#define BC_H1 160
#define BC_H2 340
#define BC_A1 60
#define BC_A2 130
#endif
/* Up from Normal the engine does not react to Hitting and Aggressiveness: Hard and Very Hard gave no hit more. The missing half: a man told to hit takes the body instead of the stick, the more the better he hits; Aggressive does a little of the same,
   and the referee looks harder at him (tc_wild). Not shorthanded, and not on the goalie. [tactics] hit_up=100, 0 = the engine's way */
#ifndef BC_TGTCONV
#define BC_TGTCONV 260
#endif
static int g_bc_hitup = 100, g_bc_hitai = 35;   /* [tactics] hit_up_ai: the share of it for the other clubs. Half of them play Hard or Aggressive, and with all of it the league had 32 hits a team and game (NHL 2025-26: 21 to 22) and a penalty minute more */ static signed char __fastcall bc_slider(unsigned char* pi, void* edx, int k);
static int bc_up(unsigned char* pl, unsigned char* tgt, int r) { if (g_bc_hitup <= 0 || (r != 500 && r != 501 && r != 509) || !tgt || (tgt[0x66A] & 1) || (pl[0x66A] & 1) || pl[0x6C6] || pl[0x664] > 1) return r; unsigned char* e = *(unsigned char**)(pl + 0x24); int s = pl[0x664]; if (tg_team(e, s)[4] < tg_team(e, s ^ 1)[4]) return r;
    int h = bc_slider(pl + 0x798, 0, 5), a = bc_slider(pl + 0x798, 0, 1); if (h <= 0 && a <= 0) return r; if (h < 0) return r; static const short H[3] = { 0, BC_H1, BC_H2 }, A[3] = { 0, BC_A1, BC_A2 }; unsigned* st = staff_of(pl); unsigned char* d = readable(st, 0x84) ? (unsigned char*)st[9] : 0; if (!d || !readable(d, 0x68)) return r;
    float q = (.50f * d[0x39] + .30f * d[0x29] + .20f * d[0x4B]) / 60.0f; q = q < .3f ? .3f : q > 1.5f ? 1.5f : q; int p = (int)((H[h > 2 ? 2 : h] + A[a <= 0 ? 0 : a > 2 ? 2 : a]) * q * g_bc_hitup / 100); if (g_bc_hitai < 100) { tgc_t* c = tg_ctx(e); if (!c || !c->s[s].human) p = p * g_bc_hitai / 100; } return (int)(tg_rnd() % 1000) < p ? 600 : r; }
static int __fastcall bc_check(unsigned char* pl, void* edx, unsigned char* tgt, unsigned char* out, int dist) { int r = bc_up(pl, tgt, grd_check(pl, tgt, g_tg_chk(pl, tgt, out, dist))); (void)edx; if (!g_tg_live || (r != 500 && r != 501 && r != 509 && r != 600) || !tgt || (tgt[0x66A] & 1) || pl[0x6C6]) return r; tgc_t* c = tg_ctx(*(void**)(pl + 0x24)); int sd = pl[0x664], i = pl[0x665]; if (!c || sd > 1 || i > 22) return r;
    tgs_t* s = &c->s[sd]; if (r != 600 && s->tgt && s->tgt == tgt[0x665] && s->tone != BC_CALM && s->m[i].pl == pl && tg_rnd() % 1000 < (unsigned)(BC_TGTCONV * (.35f + s->m[i].hit))) return 600;   /* the man they were told to go after: the body, not the stick */
    if (r == 600) return s->tone == BC_CALM && tg_rnd() % 100 < TG_CCONV ? 500 : r;
    if (s->tone != BC_TOUGH || s->m[i].pl != pl || tg_team(c->eng, sd)[4] < tg_team(c->eng, sd ^ 1)[4]) return r; return tg_rnd() % 1000 < (unsigned)(TG_CONV * (.25f + s->m[i].hit) * bc_fade(s, BC_TOUGH)) ? 600 : r; }
/* ---- the goalie roll: chances for and against ---- */
static roll2_fn g_bc_roll;
static unsigned __fastcall bc_roll2(unsigned char* gk, void* edx, int skill, int diff) { (void)edx; if (g_tg_live && diff > 0 && gk && (gk[0x66A] & 1) && gk[0x664] < 2) { unsigned char* e = *(unsigned char**)(gk + 0x24); tgc_t* c = tg_ctx(e); if (c) { int d = gk[0x664]; unsigned char* sh = *(unsigned char**)(e + 0xAE0); if (sh && readable(sh, 0x670) && sh[0x664] == (d ^ 1)) { float L = c->s[d ^ 1].own + c->s[d].opp; if (L > .001f || L < -.001f) { double x = diff * exp(tg_c(L, -1.2f, 1.2f)) + .5; int lim = diff > 30000 ? diff : 30000; diff = x > lim ? lim : x < 1 ? 1 : (int)x; } } } } return g_bc_roll(gk, skill, diff); }
#include "benchview.inc"
#ifndef BC_NO_UI
#include "benchcalls_ui.inc"
#endif
/* after systems_install and after the goalie roll is wired (adv_install, shotloc_install, staffrole_match_install) */
static void tougher_install(void) { if (!g_ini[0] || !g_exe_base || (!GetPrivateProfileIntA("tougher", "enabled", 1, g_ini) && !bc_int("enabled", 1, 1))) { logf_("bench calls: off"); return; }
    unsigned char* q = VA(0xB1B9B0); DWORD old; if (g_sy_sl && q[0] == 0xE9 && VirtualProtect(q, 5, PAGE_EXECUTE_READWRITE, &old)) { g_tg_sl = (signed char (__fastcall *)(void*, void*, int))(q + 5 + *(int*)(q + 1)); *(int*)(q + 1) = (int)((unsigned char*)bc_slider - (q + 5)); VirtualProtect(q, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), q, 5); }
    else { static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; g_tg_sl = (signed char (__fastcall *)(void*, void*, int))detour(0x71B9B0, s, 6, (void*)bc_slider, "bench calls: a man's instruction (0xB1B9B0)"); }
    if (!g_tg_sl) { logf_("bench calls: 0xB1B9B0 differs, off"); return; }
    if (g_roll2_orig) { g_bc_roll = g_roll2_orig; g_roll2_orig = (roll2_fn)bc_roll2; } else logf_("bench calls: goalie roll not wired, half effect");
    g_tg_chk = (tgchk_fn)VA(0xB239B0); if (!patch_call((unsigned char*)g_exe_base, 0x73B661, 0x7239B0, (void*)bc_check, "bench calls: finish the check (0xB3B661)")) logf_("bench calls: 0xB3B661 differs, no extra checks"); g_tg_wired = 1; g_tg_inigen = 0; tg_ini();
#ifndef BC_NO_UI
    bc_ui_install();
#endif
    logf_("bench calls: %s, ai=%d human=%d pct=%d strength=%d; tougher %s pct=%d", g_bc_on ? "on" : "off", g_bc_ai, g_bc_hum, g_bc_pct, g_bc_str, g_tg_on ? "on" : "off", g_tg_pct); }

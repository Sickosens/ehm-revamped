/* v1.09 pests: agitators go after the other team's best and shortest-fused players, to draw penalties, to drag teammates into it and to get the whole
   team off its game. Notes, targets and wiring: out/PEST_MAP.md. 2D engine only (every enhanced league); the quick sim is left alone.
   - an attempt is one MOVE from a repertoire (chirp, facewash, slash behind the play, late finish, snow the goalie, ...); each move has its own chance
     of being called, its own anger and effect, and the players and moments it suits
   - what comes of it is rolled from both players' attributes and the situation: shrugged off, the pest is called, the target snaps (penalty), both go,
     a teammate steps in, the target is rattled for some minutes, or he plays better angry
   - every team has a TILT (0-100): incidents against its best players raise it, temperament spreads it, leaders damp it, the coach talks it down in the
     intermission. Tilt costs discipline and structure (decisions, positioning). Disciplined, well-led teams play through it and use the power play
   - skill changes are kept as the exact amount added to each in-match value, so they are taken back to the unit, whatever else changed the value meanwhile
   - penalties this file calls are taken out again at the same rate from the engine's ordinary contact fouls (pest_foul_wrap): totals stay, who takes them moves
   Everything except pest_foul_wrap's engine calls runs under g_cs. */
typedef struct { const char* tag; const char* pool; unsigned char sit; unsigned char w[5]; short risk, draw, eff, tilt; unsigned char type; } pmove_t;
enum { PS_DRAW = 1, PS_FREEZE = 2, PS_HIT = 4, PS_LIVE = 8, PS_GOAL = 16, PS_LEAD = 32, PS_CHANGE = 64 };
enum { PO_IGNORED, PO_OWN, PO_DRAWN, PO_BOTH, PO_STEPUP, PO_RATTLED, PO_FIRED, PO_N };
/* w = how much the move suits Agitation, Dirtiness, Aggression, Hitting, Bravery (sum 10). risk = called, per mille, average referee.
   draw = chance the target hits back, per mille; eff, tilt = strength on him / on his team in per cent.
   type = the engine's penalty code: 5 charging 8 cross-checking 10 diving 17 holding 18 holding the stick 21 interference 24 roughing 25 slashing 27 tripping 29 unsportsmanlike */
static const pmove_t PMOVE[] = {
  { "chirp-draw",  "MOD_PEST_CHIRP_DRAW",  PS_DRAW,                     {8,0,1,0,1},   8,  45,  80,  50, 29 },
  { "chirp-bench", "MOD_PEST_CHIRP_BENCH", PS_CHANGE,                   {8,0,1,0,1},   8,  25,  70, 110, 29 },
  { "scoreboard",  "MOD_PEST_CHIRP_SCORE", PS_DRAW | PS_LEAD,           {8,1,1,0,0},  12,  55,  95,  90, 29 },
  { "facewash",    "MOD_PEST_FACEWASH",    PS_DRAW | PS_FREEZE,         {4,2,3,0,1},  60, 120, 110, 100, 24 },
  { "jersey-tug",  "MOD_PEST_TUG",         PS_LIVE | PS_FREEZE,         {4,4,1,0,1},  50,  65,  80,  50, 17 },
  { "hold-stick",  "MOD_PEST_TUG",         PS_LIVE,                     {4,5,0,0,1},  65,  60,  80,  40, 18 },
  { "slash",       "MOD_PEST_SLASH",       PS_LIVE,                     {2,6,2,0,0},  90, 140, 120, 100, 25 },   /* behind the play: seldom seen, bad when it is */
  { "cross-check", "MOD_PEST_CROSSCHECK",  PS_LIVE | PS_FREEZE,         {1,4,3,1,1}, 105, 120, 110, 100,  8 },
  { "late-finish", "MOD_PEST_LATE_HIT",    PS_HIT,                      {2,2,2,3,1},  80, 105, 115, 110, 21 },
  { "big-hit",     "MOD_PEST_BIG_HIT",     PS_HIT,                      {0,1,3,5,1},  45,  70, 125, 130,  5 },
  { "snow-goalie", "MOD_PEST_GOALIE",      PS_FREEZE,                   {5,3,0,0,2},  45, 100,  60, 120, 29 },
  { "bump-goalie", "MOD_PEST_GOALIE",      PS_FREEZE | PS_LIVE,         {2,3,2,1,2}, 150, 125,  80, 150, 21 },
  { "slew",        "MOD_PEST_SUBTLE",      PS_LIVE,                     {2,7,1,0,0},  95, 110, 110,  90, 27 },
  { "block-path",  "MOD_PEST_SUBTLE",      PS_CHANGE | PS_LIVE,         {6,2,1,0,1},  35,  55,  75,  50, 21 },
  { "embellish",   "MOD_PEST_EMBELLISH",   PS_LIVE | PS_HIT,            {6,4,0,0,0}, 130,  30,  70,  90, 10 },   /* draws by selling it, see pest_roll */
  { "after-goal",  "MOD_PEST_AFTER_GOAL",  PS_GOAL,                     {6,1,2,0,1},  35,  90, 120, 120, 29 },
};
#define PMOVE_N ((int)(sizeof PMOVE / sizeof PMOVE[0]))
enum { PM_SNOW = 10, PM_BUMP = 11, PM_EMB = 14 };
typedef struct { float agit, dirt, aggr, hit, brav, smart, rep; } ppest_t;             /* 0..1 each; rep = known to referees */
typedef struct { float susc, undisc, star, fire, grudge; } ptarg_t;                     /* susceptible, undisciplined, star value, plays better angry, history */
typedef struct { float s, strict, warned, careful, spirit; int po; } psit_t;            /* situation weight, referee, teammates' readiness to step in */
static float pc(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
/* one attempt. r = three rolls 0..999. *imp = how well it landed (about 0..1.6), *permille = size of the effect on the target */
static int pest_roll(const pmove_t* m, const ppest_t* p, const ptarg_t* t, const psit_t* s, unsigned r1, unsigned r2, unsigned r3, float* imp, int* permille) {
    float q = 0.45f * p->agit + 0.25f * p->smart + 0.15f * p->dirt + 0.15f * p->aggr;
    float I = m->eff / 100.0f * (0.45f + q) * (0.35f + 1.15f * t->susc) * (0.85f + 0.3f * t->grudge) * s->s; I = pc(I, 0.05f, 1.6f); *imp = I; *permille = 0;
    /* called on the pest: the move, the referee, his reputation; the clever ones pick their moment. Fewer calls in the playoffs */
    float own = m->risk / 1000.0f * s->strict * (1.55f - 1.1f * p->smart) * (1 + 0.6f * p->rep) * (s->warned > 0 ? 1.5f : 1) * (s->careful > 0 ? 0.6f : 1) * (s->po ? 0.75f : 1);
    /* the target hits back and is the one who is seen. A known pest gets less sympathy */
    float draw = m->draw / 1000.0f * I * (0.5f + 3.5f * t->undisc) * (1 - 0.35f * p->rep) * (s->po ? 0.75f : 1);
    if (m == &PMOVE[PM_EMB]) draw = 0.10f * (0.5f + p->smart) * (1 - 0.7f * p->rep) * s->strict;      /* the referee has to buy it */
    own = pc(own, 0, 0.35f); draw = pc(draw, 0, 0.30f); float both = draw * (s->po ? 0.40f : 0.28f); draw -= both;
    float step = pc(0.13f * I * s->spirit * (0.6f + 0.8f * t->star) * m->tilt / 100.0f, 0, 0.25f), x = r1 / 1000.0f;
    if ((x -= own) < 0) return PO_OWN;
    if ((x -= draw) < 0) return PO_DRAWN;
    if ((x -= both) < 0) return PO_BOTH;
    if ((x -= step) < 0) return PO_STEPUP;
    if (r2 / 1000.0f >= pc(0.52f * I, 0.03f, 0.75f)) return PO_IGNORED;
    *permille = (int)(pc(26 + 40 * I, 24, s->po ? 80 : 68) * (0.8f + r3 / 2500.0f)); if (*permille > 80) *permille = 80;
    if (r3 % 100 < (unsigned)(45 * t->fire)) { *permille = *permille * 2 / 5; return PO_FIRED; }
    return PO_RATTLED; }
/* appetite from the agitator score (0..100). NHL database: median 47, best tenth 66+, best 5% 73+, top 90. Nothing under 58 (four in five players never play this way), 1.0 at 80 */
static float pest_appetite(float score) { return score <= 58 ? 0 : pc((score - 58) / 22, 0, 1.35f); }
static float pest_score(const ppest_t* p, float work, int type) { float s = 100 * (0.34f * p->agit + 0.26f * p->dirt + 0.14f * p->aggr + 0.09f * p->brav + 0.07f * work + 0.10f * p->smart); switch (type) {   /* natural player type (PLAYER_ROLE_MAP 1a) */
    case 30: case 44: s += 7; break; case 31: case 45: s += 5; break; case 17: s += 4; break; case 21: case 35: case 15: s += 3; break; case 24: case 27: case 38: case 41: s += 2; break;
    case 18: case 32: case 46: s += 1; break;   /* enforcers settle it another way */ case 5: case 8: case 11: case 14: case 20: case 23: case 26: case 29: case 34: case 37: case 40: case 43: s -= 7; break; default: break; } return pc(s, 0, 100); }
#ifndef PEST_CORE_ONLY

/* ---- state ---- */
static int g_pest_box = 100, g_pest_on, g_pest_wired, g_pest_pct = 100, g_pest_lines = 45, g_pest_comp = 1, g_pest_max = 80, g_pest_gen; static unsigned g_pest_inigen;
#define PSTF_N 17
/* in-match values that move. ind = share of the target's own rattle, team = share of his team's tilt, sign: + the value drops, - it climbs. kind 1 = temper (never improved by playing angry) */
static const struct { unsigned short off; short ind, team; unsigned char kind; } PF[PSTF_N] = {
  { 0x70C, 100, 100, 0 }, { 0x7F0 + 30, 80, 100, 0 }, { 0x7F0 + 26, 60, 70, 0 }, { 0x7F0 + 22, 100, 30, 0 }, { 0x7F0 + 24, 90, 20, 0 }, { 0x7F0 + 2, 70, 0, 0 }, { 0x7F0 + 16, 80, 0, 0 }, { 0x7F0 + 6, 90, 0, 0 },
  { 0x7F0 + 8, 90, 0, 0 }, { 0x7F0 + 10, 90, 0, 0 }, { 0x7F0 + 12, 90, 0, 0 }, { 0x7F0 + 20, 90, 0, 0 }, { 0x7F0 + 34, 40, 50, 0 }, { 0x714, 220, 220, 1 }, { 0x71A, 160, 160, 1 }, { 0x710, -220, -200, 2 }, { 0x706, -60, -80, 1 } };
typedef struct { unsigned char* pl; int id; float pest, star, app, work, infl; ppest_t p; ptarg_t t; float cool, tilt_w; short add[PSTF_N]; short mag; int until, dur; unsigned char tries, warned, goalie, type; float box; } pslot_t;
typedef struct { void *off, *vic; int offid, vicid; unsigned char type, vtype, both, kind; int born, till; } pq_t;   /* kind: PO_OWN / PO_DRAWN / PO_BOTH / PO_STEPUP */
typedef struct { unsigned char* eng; int used, t, per, po, clubs[2], pts[2]; float s; float tilt[2], cool[2], lead[2], disc[2], heavy[2], push[2], strict; int thr_until[2]; short thr[2], shown[2]; pslot_t sl[2][23]; pq_t q[3]; int nq, nlog, day; unsigned last_ev[2], goal_ev; int goal_side, warmed[2], recs[2]; } pctx_t;
static pctx_t g_pc[4]; static unsigned g_pc_turn, g_pest_games, g_pest_logn;
static struct { unsigned att, out[PO_N], issued, issued_step, lost, skip, eng_min, stars, warn, through, boil, inc; double dose; } g_ps[2];   /* 0 regular, 1 playoffs */
static int lgx_calls(unsigned char* e);   /* leagues.inc */
static unsigned g_ps_move[PMOVE_N], g_ps_g[2], g_ps_stars[2], g_ps_pts[2], g_ps_drift; static double g_pcomp_g = 0.55, g_pcomp_e = 6.3, g_pest_x; static double g_pc_gen, g_pc_eng; static float g_pest_thin;
static float a20(void* p, int off) { float v = PS(p, off) / 20.0f - 5; return pc(v / 20.0f, 0, 1); }   /* in-match mental / technical value -> 0..1 */
static void mark_highlight(void* eng, int type, int extra_ms);
static int pest_clock(unsigned char* e) { int per = e[0x1739]; if (per < 1) per = 1; return (per - 1) * 1200 + e[0x1735] * 60 + e[0x1736]; }
static int pest_ok(pctx_t* c, pslot_t* s) { return s->pl && readable(s->pl, s->goalie ? 0x810 : 0x828) && *(unsigned char**)(s->pl + 0x24) == c->eng && *(int*)(s->pl + 0x50) == s->id; }
/* bring one player's values to what his state asks for: take back what was added, work out the new amount from the untouched value, add it */
static void pest_apply(pctx_t* c, int sd, pslot_t* s, int off) { if (!s->pl) return; if (!pest_ok(c, s)) { s->pl = 0; return; }
    int ind = 0, tm = 0, left = s->until - c->t;
    if (!off) { if (s->mag && left > 0 && s->dur > 0) ind = 2 * left >= s->dur ? s->mag : s->mag * 2 * left / s->dur; else s->mag = 0;
        if (!s->goalie) { tm = c->tilt[sd] < 8 ? 0 : (int)(c->tilt[sd] * 0.60f * s->tilt_w); if (c->thr[sd] && c->t < c->thr_until[sd]) tm -= c->thr[sd]; } }
    for (int f = 0; f < PSTF_N; f++) { if (s->goalie) { if (PF[f].off < 0x7F0 && PF[f].off != 0x70C) continue; if (PF[f].off > 0x7F0 + 28) continue; }
        short* v = (short*)(s->pl + PF[f].off); int cur = *v, base = cur - s->add[f];
        int k = ind * (s->goalie ? 25 : ind < 0 && PF[f].kind == 1 ? 0 : ind < 0 && PF[f].kind == 2 ? -PF[f].ind / 2 : PF[f].ind) + (tm < 0 && PF[f].kind ? 0 : tm * PF[f].team);   /* per mille x 100; playing angry still means more aggression */
        int lim = (PF[f].kind ? 180 : g_pest_max) * 100; if (k > lim) k = lim; if (k < -lim) k = -lim;
        int want = base > 50 ? -(base * k / 100000) : 0; if (want == s->add[f]) continue; if (base + want < 50) want = base < 50 ? 0 : 50 - base; if (base + want > 700 && want > 0) want = base > 700 ? 0 : 700 - base;
        *v = (short)(base + want); s->add[f] = (short)want; } }
static void pest_sync(pctx_t* c, int off) { for (int sd = 0; sd < 2; sd++) for (int i = 0; i < 23; i++) if (c->sl[sd][i].pl) pest_apply(c, sd, &c->sl[sd][i], off); }
static pctx_t* pest_ctx(void* eng) { for (int i = 0; i < 4; i++) if (g_pc[i].used && g_pc[i].eng == eng) return &g_pc[i]; return 0; }
static void pest_ini(void) { if (g_pest_inigen == g_ini_gen && g_pest_inigen) return; g_pest_inigen = g_ini_gen; if (!g_ini[0]) return; int x = GetPrivateProfileIntA("pests", "enabled", 1, g_ini); g_pest_on = g_pest_wired && x != 0;
    x = GetPrivateProfileIntA("pests", "pct", 100, g_ini); g_pest_pct = x < 0 ? 0 : x > 300 ? 300 : x; x = GetPrivateProfileIntA("pests", "lines_pct", 45, g_ini); g_pest_lines = x < 0 ? 0 : x > 100 ? 100 : x;
    g_pest_comp = GetPrivateProfileIntA("pests", "compensate", 1, g_ini) != 0; x = GetPrivateProfileIntA("pests", "box_pct", 100, g_ini); g_pest_box = x < 0 ? 0 : x > 200 ? 200 : x; x = GetPrivateProfileIntA("pests", "max_effect", 80, g_ini); g_pest_max = x < 0 ? 0 : x > 120 ? 120 : x; }
/* v1.61 who sits in the box. The game had the right number of penalty minutes, but too many of them on the same five men (234 against a real 152). A man who is always in the box hears it from his coach, and one with two or three minors tonight
   keeps his stick down: some of the fouls he would be called for do not happen. The others make up for it, so the league's total stays. box = penalty minutes a game this season, read once a day, so a match played again finds the same number.
   [pests] box_pct=100 (0 off) */
static struct { int pid, day; float v; } g_pbx[4096];
static float rp_phys(unsigned char* e, int k, int sd, int i, float now);   /* replay.inc */
static float pest_box(unsigned char* S, int day) { int pid = *(int*)(S + 8); unsigned h = ((unsigned)pid * 2654435761u) >> 20; if (g_pbx[h].pid == pid && g_pbx[h].day == day) return g_pbx[h].v; unsigned char* r = season_rec(S); float v = 0; if (r && readable(r, 0x4C) && r[0xC] >= 4) v = *(unsigned short*)(r + 0x4A) / (r[0xC] + 3.0f); g_pbx[h].pid = pid; g_pbx[h].day = day; g_pbx[h].v = v; return v; }
static float pest_more(unsigned char* p, const pslot_t* s) { if (g_pest_box <= 0) return 1; int mn = p[0x764 + 0x19]; float m = 1.05f - .30f * pc(s->box - .55f, 0, 2.2f); if (mn >= 2) m *= mn > 2 ? .6f : .8f; return 1 + (pc(m, .35f, 1.05f) - 1) * g_pest_box / 100.0f; }   /* 1.05 for a clean man, .75 at 1.5 minutes a game, .45 at 2.5 */
static void pest_fill(pctx_t* c, int sd, int i, unsigned char* p, int goalie) { pslot_t* s = &c->sl[sd][i]; unsigned* st = staff_of(p); if (!readable(st, 0x84)) return; unsigned char* S = (unsigned char*)st; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) return;
    s->pl = p; s->id = *(int*)(p + 0x50); s->goalie = (unsigned char)goalie; s->type = pd[0x1C]; float prof = pc(S[0x7D] / 20.0f, 0, 1), temp = a20(p, 0x714), sport = a20(p, 0x71A), press = a20(p, 0x71C), big = a20(p, 0x718), det = a20(p, 0x722), aggr = a20(p, 0x710), team = a20(p, 0x720), dec = a20(p, 0x70C);
    s->p.agit = a20(p, 0x712); s->p.dirt = a20(p, 0x706); s->p.aggr = aggr; s->p.brav = a20(p, 0x708); s->p.hit = pc(pd[57] / 100.0f, 0, 1); s->p.smart = pc(0.45f * dec + 0.35f * pc(pd[43] / 100.0f, 0, 1) + 0.20f * press, 0, 1); s->work = 0.5f * (a20(p, 0x71E) + team);
    s->p.rep = g_heat_on ? pc(mem_dirty_rep(&g_mem, (int)st[2]) / 60.0f, 0, 1) : 0; s->infl = a20(p, 0x704);
    s->t.undisc = pc(0.45f * (1 - temp) + 0.20f * (1 - sport) + 0.20f * (1 - prof) + 0.15f * aggr, 0, 1); float calm = 0.45f * temp + 0.2f * prof + 0.2f * press + 0.15f * dec;
    if (c->po) calm = 0.6f * calm + 0.2f * press + 0.2f * big;   /* the big games show who has the head for them */
    s->t.susc = pc(1.12f - calm * 1.08f, 0.12f, 1); s->t.fire = pc((det + big + aggr) / 3 * 1.6f - 0.55f, 0, 1) * (0.4f + 0.6f * prof); s->cool = calm; s->tilt_w = pc(1.45f - 0.7f * calm - 0.3f * team, 0.5f, 1.4f);
    if (!goalie) { s->pest = pest_score(&s->p, s->work, s->type); s->app = pest_appetite(s->pest); }
    s->box = rp_phys(c->eng, 1, sd, i, pest_box(S, c->day)); int ca = *(short*)(pd + 12); float ppg = 0; unsigned char* r = season_rec(S); if (r && readable(r, 0x20) && r[0xC] >= 8) { int pts = r[0xD] + *(unsigned short*)(r + 0x12); if (pts < 300) ppg = (float)pts / r[0xC]; } s->t.star = goalie ? 0.8f : ca + 22 * ppg; }   /* made relative in pest_begin */
static void pest_begin(unsigned char* e) { pctx_t* c = pest_ctx(e); if (!c) { for (int i = 0; i < 4 && !c; i++) if (!g_pc[i].used) c = &g_pc[i]; if (!c) c = &g_pc[g_pc_turn++ & 3]; }   /* a context left behind (match abandoned) is reused without touching its players: they are set up again for their next match */
    memset(c, 0, sizeof *c); if (!readable(e, 0x2600)) return; unsigned char* fx = *(unsigned char**)(e + 0x17bc); if (!fx) fx = rp_fixture(e); int stage = readable(fx, 0x26) ? *(short*)(fx + 0x24) : 0; c->eng = e; c->t = pest_clock(e); c->per = e[0x1739]; c->day = game_day(e);
    c->po = stage > 0 && (e[0x17b2] >= 10 || !(e[0x17b8] & 0x40)); int doy = *(unsigned short*)(e + 0x17d0), n = 0; c->goal_side = -1;
    c->s = c->po ? 1.30f : (doy >= 45 && doy <= 112) ? 1.10f : (doy >= 225 && doy < 274) ? 0.85f : 1.0f; if (e[0x1807]) c->s *= 1.12f; c->s *= 1 + hg_of(e)->hot / 220.0f;   /* playoffs > the race > an ordinary night > preseason; rivalry on top */
    { int v = *(short*)(e + 0x1874 + 0x738); c->strict = v >= 50 && v <= 600 ? pc(0.40f + v / 500.0f, 0.65f, 1.40f) : 1; }
    for (int sd = 0; sd < 2; sd++) { unsigned char* rec = *(unsigned char**)(e + 0x24f8 + 4 * sd); if (!readable(rec + 0x4c200, 0x60)) return;
        void* g = *(void**)(e + 0x24c8 + 0x18 * sd); if (readable(g, 0x810) && (PB(g, 0x66a) & 1) && PB(g, 0x665) < 3) pest_fill(c, sd, PB(g, 0x665), g, 1);
        float sum = 0, w = 0, best[3] = { 0, 0, 0 }, lead, d = 0; int k = 0; for (int i = 3; i <= 22; i++) { unsigned char* q = roster_at(e, sd, i); if (!q || (q[0x66a] & 1)) continue; pest_fill(c, sd, i, q, 0); pslot_t* s = &c->sl[sd][i]; if (!s->pl) continue; k++; n++; sum += s->t.star; d += 1 - s->t.undisc;
            float x = s->infl; for (int j = 0; j < 3; j++) if (x > best[j]) { float y = best[j]; best[j] = x; x = y; } }
        if (k < 10) return; sum /= k; lead = (best[0] + best[1] + best[2]) / 3; void* any = *(void**)(e + 0x24c8 + 0x18 * sd + 4); c->clubs[sd] = club_id(any); unsigned* st = staff_of(any); unsigned char* club = readable(st, 0x84) ? (unsigned char*)st[13] : 0, *hc = 0; void* cap = 0;
        if (readable(club, 0x240)) { hc = *(unsigned char**)(club + 0xA4); cap = *(void**)(club + 0x234); } if (hc && !readable(hc, 0x80)) hc = 0;
        for (int i = 3; i <= 22; i++) { pslot_t* s = &c->sl[sd][i]; if (!s->pl) continue; unsigned* q = staff_of(s->pl); if (cap && ((void*)q == cap || (q && (int)q[2] == (int)cap))) lead = 0.5f * lead + 0.5f * s->infl;   /* the captain's own Influence counts half */
            s->t.star = pc((s->t.star - sum - 4) / 34, 0, 1); }
        for (int j = 2; j <= 6; j++) { int idx = (signed char)rec[0x4c206 + j]; if (idx >= 3 && idx <= 22 && c->sl[sd][idx].pl) c->sl[sd][idx].t.star = pc(c->sl[sd][idx].t.star + 0.10f, 0, 1); }   /* the first unit */
        for (int i = 3; i <= 22; i++) if (c->sl[sd][i].pl) w += c->sl[sd][i].app;
        c->heavy[sd] = w; c->lead[sd] = lead; c->disc[sd] = d / k; double ph = rattr(hc, 22, 55), di = rattr(hc, 4, 55); c->push[sd] = pc((float)(1 + (ph - 55) / 140 - (di - 55) / 140), 0.65f, 1.4f);   /* the coach: Physical lets them loose, Discipline reins them in */
        c->cool[sd] = pc((float)(rattr(hc, 9, 50) + rattr(hc, 10, 50)) / 200, 0, 1); }
    if (n >= 20) c->used = 1; }
/* PESTSTAT */
static int g_rw_pct = 100; static struct { unsigned look[3], let[3], min[3]; } g_rw[2];
static int pest_score_of(unsigned char* e, int s); static int rw_seg(unsigned char* e) { int d = pest_score_of(e, 0) - pest_score_of(e, 1), per = e[0x1739]; return per < 3 || d > 1 || d < -1 ? 0 : per > 3 || e[0x1735] >= 15 ? 2 : e[0x1735] >= 10; }   /* 2 = the last five minutes or overtime of a game with one goal or none between them, 1 = from the 10th minute on */
static void pest_stat(void) { if (!g_log) return; for (int k = 0; k < 2; k++) { unsigned a = g_ps[k].att, g = g_ps_g[k]; if (!g) continue; double G = g;
        { int k_ = k; fprintf(g_log, "WHISTLE %s let go: %u of %u, tight 10-15 min %u of %u, last five and overtime %u of %u; minors %u, %u, %u\n", k_ ? "playoffs" : "regular", g_rw[k_].let[0], g_rw[k_].look[0], g_rw[k_].let[1], g_rw[k_].look[1], g_rw[k_].let[2], g_rw[k_].look[2], g_rw[k_].min[0], g_rw[k_].min[1], g_rw[k_].min[2]); }
        fprintf(g_log, "PESTSTAT %s games=%u att=%.2f onstars=%.2f ignored=%.2f own=%.2f drawn=%.2f both=%.2f stepup=%.2f rattled=%.2f fired=%.2f issued=%.2f notcalled=%.2f removed=%.2f enginemin=%.2f warned=%.2f through=%.2f boil=%.2f incidents=%.2f lowered=%.0f\n", k ? "playoffs" : "regular", g, a / G, g_ps[k].stars / G, g_ps[k].out[0] / G, g_ps[k].out[1] / G, g_ps[k].out[2] / G, g_ps[k].out[3] / G, g_ps[k].out[4] / G, g_ps[k].out[5] / G, g_ps[k].out[6] / G, g_ps[k].issued / G, g_ps[k].lost / G, g_ps[k].skip / G, g_ps[k].eng_min / G, g_ps[k].warn / G, g_ps[k].through / G, g_ps[k].boil / G, g_ps[k].inc / G, g_ps[k].dose / G); }
    fprintf(g_log, "PESTSTAT stars pts/game: vs pest-heavy %.3f (%u) vs others %.3f (%u) thin=%.3f gen=%.2f eng=%.2f moves", g_ps_stars[1] ? (double)g_ps_pts[1] / g_ps_stars[1] : 0, g_ps_stars[1], g_ps_stars[0] ? (double)g_ps_pts[0] / g_ps_stars[0] : 0, g_ps_stars[0], g_pest_thin, g_pcomp_g, g_pcomp_e);
    for (int i = 0; i < PMOVE_N; i++) fprintf(g_log, " %s:%u", PMOVE[i].tag, g_ps_move[i]); fprintf(g_log, "\n"); }
static void pest_end(pctx_t* c) { pest_sync(c, 1); c->used = 0; int k = c->po ? 1 : 0; g_ps_g[k]++; g_pest_games++;
    for (int sd = 0; sd < 2; sd++) { int hv = c->heavy[sd ^ 1] >= 2.2f, n = 0; for (int i = 3; i <= 22; i++) if (c->sl[sd][i].pl && c->sl[sd][i].t.star >= 0.6f) n++; g_ps_stars[hv] += (unsigned)n; g_ps_pts[hv] += (unsigned)c->pts[sd]; }
    /* the balance: what this file added (penalties called here + the part of the engine's own calls that tilt caused) against what the engine would call by itself */
    double e0 = g_pc_eng / (1 - (g_pest_thin < 0.3f ? g_pest_thin : 0.3f)), w = 0.004; if (e0 < 25) { g_pcomp_g += (g_pc_gen - g_pcomp_g) * w; g_pcomp_e += (e0 - g_pcomp_e) * w; } g_pc_gen = g_pc_eng = 0;
    g_pest_thin = g_pest_comp && g_pcomp_e > 0.5 ? pc((float)(g_pcomp_g / g_pcomp_e), 0, 0.25f) : 0; if (g_pest_games % 200 == 0) pest_stat(); }
static void pest_log(pctx_t* c, const char* what, pslot_t* p, pslot_t* t, const pmove_t* m, float I, int x) { if (!g_log || c->nlog >= 8 || (g_pest_logn > 1500 && g_pest_logn % 12)) { g_pest_logn++; return; } g_pest_logn++; c->nlog++;
    fprintf(g_log, "PEST %s by=%d (%.0f) on=%d star=%.2f susc=%.2f move=%s imp=%.2f x=%d per=%d t=%d po=%d tilt=%.0f/%.0f\n", what, person_id(p->pl), p->pest, t ? person_id(t->pl) : -1, t ? t->t.star : 0, t ? t->t.susc : 0, m ? m->tag : "-", I, x, c->per, c->t, c->po, c->tilt[0], c->tilt[1]); }
static void pest_queue(pctx_t* c, int kind, pslot_t* off, pslot_t* vic, int type, int vtype) { if (c->nq >= 3) { g_ps[c->po].lost++; return; } pq_t* q = &c->q[c->nq++]; memset(q, 0, sizeof *q); q->off = off->pl; q->vic = vic->pl; q->offid = off->id; q->vicid = vic->id; q->type = (unsigned char)type; q->vtype = (unsigned char)vtype; q->both = kind == PO_BOTH; q->kind = (unsigned char)kind; q->born = c->t; q->till = c->t + 75; }
static void pest_tilt(pctx_t* c, int sd, float d) { float was = c->tilt[sd], k = d > 0 ? pc(1.30f - 0.55f * c->lead[sd] - 0.55f * c->disc[sd], 0.45f, 1.2f) : 1; c->tilt[sd] = pc(was + d * k, 0, 100); if (was < 40 && c->tilt[sd] >= 40) { g_ps[c->po].boil++; c->shown[sd] |= 2; } }
static pslot_t* pest_onice(pctx_t* c, int sd, int k) { unsigned char* q = *(unsigned char**)(c->eng + 0x24c8 + 0x18 * sd + 4 * k); if (!readable(q, 0x800) || q[0x664] != sd || q[0x665] > 22) return 0; pslot_t* s = &c->sl[sd][q[0x665]]; return s->pl == q && pest_ok(c, s) ? s : 0; }
static int pest_line(pctx_t* c, const char* pool, pslot_t* a, pslot_t* b) { return g_chirps_on && a && b ? fire_pool(c->eng, pool, a->pl, b->pl) : 0; }
static int pest_score_of(unsigned char* e, int sd) { unsigned char* r = *(unsigned char**)(e + 0x24f8 + 4 * sd); return readable(r + 0x4c100, 0x60) ? (signed char)r[0x4c154] : 0; }
/* who does he go after: the star first, then the short fuse, then the man he has history with; a much tougher man is left alone unless he has the nerve */
static pslot_t* pest_target(pctx_t* c, int sd, pslot_t* p) { float w[6], sum = 0; pslot_t* o[6]; for (int i = 1; i < 6; i++) { o[i] = pest_onice(c, sd ^ 1, i); w[i] = 0; if (!o[i] || o[i]->goalie) continue;
        float h = g_heat_on ? mem_pair_heat(&g_mem, person_id(p->pl), person_id(o[i]->pl)) : 0; o[i]->t.grudge = pc(h / 60, 0, 1); float x = 0.10f + 1.50f * o[i]->t.star + 0.50f * o[i]->t.undisc * o[i]->t.susc + 0.45f * o[i]->t.grudge;
        if (g_ff_on) x *= ff_shy(p->pl, o[i]->pl); else { int gap = PS(o[i]->pl, 0x6fe) - PS(p->pl, 0x6fe); if (gap > 120) x *= 0.35f + 0.5f * p->p.brav; } x *= (float)hg_nudge(c->eng, p->pl, o[i]->pl); w[i] = x * x; sum += w[i]; }
    if (sum <= 0) return 0; float r = rnd(10000) / 10000.0f * sum; for (int i = 1; i < 6; i++) if (w[i] > 0 && (r -= w[i]) <= 0) return o[i]; return 0; }
/* the teammate who will not have it: willing, tough, a team man */
static pslot_t* pest_friend(pctx_t* c, int sd, pslot_t* t, float* spirit) { pslot_t* b = 0; float bs = 0; for (int i = 1; i < 6; i++) { pslot_t* s = pest_onice(c, sd, i); if (!s || s == t || s->goalie) continue; float x = 0.35f * s->p.aggr + 0.25f * s->p.brav + 0.20f * a20(s->pl, 0x6fe) + 0.20f * a20(s->pl, 0x720); if (x > bs) { bs = x; b = s; } } *spirit = 0.4f + 1.2f * bs; return b; }
/* who bothers a goalie has to stand in front of him: within a fifth of the way between the two nets, some 35 feet */
static int pest_there(unsigned char* e, const unsigned char* p, const unsigned char* g) { float L = fabsf((float)(*(int*)(e + 0x1838) - *(int*)(e + 0x183C))), dx = (float)(*(int*)(p + 0x10) - *(int*)(g + 0x10)), dy = (float)(*(int*)(p + 0x14) - *(int*)(g + 0x14)); return L < 100 || dx * dx + dy * dy < L * L * .04f; }
static void pest_try(pctx_t* c, int sd, pslot_t* p, pslot_t* t, int sit, int forced) { unsigned char* e = c->eng; int vs = sd ^ 1, K = c->po, lead = pest_score_of(e, sd) - pest_score_of(e, vs), late = c->per >= 3 && e[0x1735] >= 14; if (sit & PS_DRAW && lead > 0) sit |= PS_LEAD;
    /* which move: what suits the man and the moment */
    int mi = forced, sum = 0, w[PMOVE_N]; if (mi < 0) { for (int i = 0; i < PMOVE_N; i++) { const pmove_t* m = &PMOVE[i]; w[i] = 0; if (!(m->sit & sit) || ((m->sit & PS_LEAD) && !(sit & PS_LEAD))) continue; if (t && t->goalie && i != PM_SNOW && i != PM_BUMP) continue;
            float f = (m->w[0] * p->p.agit + m->w[1] * p->p.dirt + m->w[2] * p->p.aggr + m->w[3] * p->p.hit + m->w[4] * p->p.brav) / 10; f = f * f * 100; if (i == PM_BUMP) f *= (sit & PS_LIVE) ? 0.25f : 0.5f; if (i == PM_EMB) f *= (1 - p->p.brav) * 0.7f; if (m->risk > 80 && (K || p->warned || (late && lead > -2 && lead < 2))) f *= 0.55f; w[i] = (int)f; sum += w[i]; }
        if (sum <= 0) return; int r = (int)rnd((unsigned)sum); for (mi = 0; mi < PMOVE_N - 1; mi++) if ((r -= w[mi]) < 0) break; }
    const pmove_t* m = &PMOVE[mi]; if (mi == PM_SNOW || mi == PM_BUMP) { pslot_t* g = pest_onice(c, vs, 0); if (!g || !g->goalie || !pest_there(e, p->pl, g->pl)) return; t = g; } if (!t) t = pest_target(c, sd, p); if (!t) return; if (!t->goalie && g_ff_on && rnd(1000) >= (unsigned)(1000 * ff_shy(p->pl, t->pl))) { g_ff_c[4]++; return; }
    psit_t s; pslot_t* fr = pest_friend(c, vs, t, &s.spirit); s.po = K; s.strict = c->strict; s.warned = p->warned; s.s = c->s * (c->per >= 3 && (lead >= 4 || lead <= -4) ? 0.6f : 1) * (0.9f + 0.2f * c->tilt[vs] / 60);   /* a team already boiling is easier to get at */
    s.careful = (p->warned || (late && (lead == 0 || lead == 1 || lead == -1))) ? 1.0f : 0.0f; if (c->tilt[vs] > 30) s.spirit *= 1.25f;
    ptarg_t tt = t->t; if (t->goalie) tt.star = 0.8f; float I; int pm, day = c->day, o = pest_roll(m, &p->p, &tt, &s, rnd(1000), rnd(1000), rnd(1000), &I, &pm); if (o == PO_STEPUP && !fr) o = PO_IGNORED;
    if (t->goalie && (o == PO_DRAWN || o == PO_BOTH)) { if (fr) t = fr; else o = PO_IGNORED; }   /* it is the defenceman who answers for his goalie */
    p->tries++; hg_note(e, 2); c->last_ev[sd] = g_game_events; g_ps[K].att++; g_ps[K].out[o]++; g_ps_move[mi]++; if (tt.star >= 0.5f) g_ps[K].stars++;
    int pid = person_id(p->pl), tid = person_id(t->pl), pcl = c->clubs[sd], tcl = c->clubs[vs], show = o == PO_OWN || o == PO_DRAWN || o == PO_BOTH || o == PO_STEPUP || rnd(100) < (unsigned)g_pest_lines; if (show) pest_line(c, m->pool, p, t);
    float hurt = m->tilt / 100.0f * I * (0.5f + tt.star); if (o != PO_IGNORED && o != PO_FIRED) pest_tilt(c, vs, 46.0f * hurt * (o == PO_OWN ? 0.6f : o == PO_RATTLED ? 1.0f : 1.3f));
    switch (o) {
    case PO_OWN: pest_queue(c, o, p, t, m->type, 0); break;
    case PO_DRAWN: case PO_BOTH: { unsigned r = rnd(100); int ty = r < 48 ? 24 : r < 78 ? 25 : r < 92 ? 8 : 29; pest_queue(c, o, t, p, mi == PM_EMB ? (r < 60 ? 27 : 17) : ty, o == PO_BOTH ? 24 : 0); if (mi != PM_EMB && rnd(100) < 60) pest_line(c, "MOD_PEST_RETALIATE", t, p);
        if (tt.star >= 0.6f && mi != PM_EMB) mark_highlight(e, 1, 2500); if (!t->goalie) { t->mag = (short)(g_pest_max < 30 ? g_pest_max : 30); t->dur = 300; t->until = c->t + 300; } break; }
    case PO_STEPUP: { unsigned r = rnd(100); if (rnd(100) < 70) pest_line(c, "MOD_PEST_STEPUP", p, fr); if (r < 26) pest_queue(c, o, fr, p, r < 18 ? 24 : 8, 0); else if (r < 38) pest_queue(c, PO_BOTH, fr, p, 24, 24);
        else if (r < 62 && g_heat_on) { inc_add_k(e, pid, pcl, tcl, 0); g_ps[K].inc++; } else mark_highlight(e, 1, 2500);   /* a score to settle: the engine's own fight decision takes it from there */
        signed char* vr = *(signed char**)(e + 0x24f8 + 4 * vs); if (readable(vr, 32) && vr[13] < 10) anger_add(e, vs, 1); break; }
    case PO_RATTLED: case PO_FIRED: if (pm > g_pest_max) pm = g_pest_max; if (o == PO_FIRED) pm = -pm; if (pm > 0 && t->mag > 0 && t->until > c->t) { pm += t->mag / 3; if (pm > g_pest_max) pm = g_pest_max; } t->mag = (short)pm; t->dur = 240 + (int)(rnd(200) + 200 * I); t->until = c->t + t->dur; g_ps[K].dose += pm > 0 ? (double)pm * t->dur * 0.75 / 60 : 0;
        if (show && rnd(100) < 40) pest_line(c, o == PO_FIRED ? "MOD_PEST_IGNORED" : "MOD_PEST_RATTLED", p, t); break;
    default: if (show && rnd(100) < 35) pest_line(c, "MOD_PEST_IGNORED", p, t); break; }
    if (g_heat_on && day && c->recs[sd] < 2 && I > 0.5f && o != PO_IGNORED && o != PO_FIRED) { c->recs[sd]++; mem_add(&g_mem, MT_CHIRP, pid, tid, pcl, tcl, day, K ? MF_PLAYOFF : 0, tt.star >= 0.6f, e[0x1807], grudge_of(t->pl)); g_mem_dirty = 1; }   /* carried to the next meeting; a playoff series builds night by night */
    if (!p->warned && p->tries >= 3 && m->risk >= 35 && o != PO_OWN && rnd(100) < 22) { p->warned = 1; g_ps[K].warn++; pest_line(c, "MOD_PEST_WARNED", p, t); }
    if ((c->shown[vs] & 2) && !(c->shown[vs] & 4)) { c->shown[vs] |= 4; pest_line(c, "MOD_PEST_TEAM_TILT", p, t); }
    pest_apply(c, vs, t, 0);
    { static const char* N[PO_N] = { "ignored", "own", "drawn", "both", "stepup", "rattled", "fired" }; pest_log(c, N[o], p, t, m, I, o == PO_STEPUP ? person_id(fr->pl) : pm); } }
/* called once from the add_event handler, ev = original event id (8000+), a = its arguments */
static int g_pest_busy; static void pest_event_in(int ev, unsigned* a) { unsigned char* e = (unsigned char*)a[1]; if (!readable(e, 0x2600)) return;
    if (ev == 8115 || ev == 8385) { pest_ini(); pctx_t* c = pest_ctx(e); if (!g_pest_on) { if (c) { pest_sync(c, 1); c->used = 0; } return; } if (e[0x2600] || !g_game_detailed) return;
        int now = pest_clock(e); int cl = club_id(*(void**)(e + 0x24c8 + 4)); if (!c || now + 5 < c->t || (cl >= 0 && c->clubs[0] != cl)) { if (c && c->per >= 4 && c->day == game_day(e) && cl >= 0 && c->clubs[0] == cl) pest_sync(c, 1); pest_begin(e); c = pest_ctx(e); if (!c) return; } }   /* clock went back or other clubs = another match in the same memory: its players are fresh, nothing to take back */
    pctx_t* c = pest_ctx(e); if (!c || !g_pest_on) return; int t = pest_clock(e), dt = t - c->t; if (dt < 0) dt = 0; c->t = t;
    if (e[0x1739] != c->per) { c->per = e[0x1739]; for (int sd = 0; sd < 2; sd++) { c->tilt[sd] *= 1 - (0.35f + 0.40f * c->cool[sd]); for (int i = 0; i < 23; i++) if (c->sl[sd][i].mag) c->sl[sd][i].until -= (int)(c->sl[sd][i].dur * (0.3f + 0.4f * c->cool[sd])); } }   /* the intermission: a coach who handles men talks them down */
    if (ev == 8343) { pest_end(c); return; }
    if (dt > 0) { float k = powf(0.5f, dt / 600.0f); c->tilt[0] *= k; c->tilt[1] *= k; }
    if (c->nq) { int n = 0; for (int i = 0; i < c->nq; i++) if (c->t <= c->q[i].till) c->q[n++] = c->q[i]; else g_ps[c->po].lost++; c->nq = n; }
    if (e[0x259c] || *(int*)(e + 0x25a0)) return;   /* a fight or a penalty shot is on */
    if (ev == 8164) { int sd = (int)a[3] & 1; pest_tilt(c, sd, -8); if (c->tilt[sd ^ 1] > 20) pest_tilt(c, sd ^ 1, 3); c->goal_ev = g_game_events; c->goal_side = sd;
        for (int k = 2; k <= 6; k += 2) { int i = (int)(a[k] & 0xff); if (i >= 3 && i <= 22 && c->sl[sd][i].pl && c->sl[sd][i].t.star >= 0.6f) c->pts[sd]++; } return; }
    int sit = 0, base = 0, sd = -1, tries = 1; pslot_t *p = 0, *v = 0;
    if (ev == 8385 || ev == 8115) { pest_sync(c, 0); sit = PS_DRAW; tries = 2; if (rnd(100) < 25) sit = PS_CHANGE; if (c->goal_side >= 0 && g_game_events - c->goal_ev < 40) sit = PS_GOAL; base = sit == PS_GOAL ? 130 : 78; if (sit != PS_GOAL) c->goal_side = -1; }
    else if (ev == 8176) { int g = (int)a[3] & 0xff; if (g > 1) return; sd = g ^ 1; sit = PS_FREEZE; base = 62; }
    else if (ev == 8043 || ev == 8044) { int hs = (int)a[3] & 0xff, hi = (int)a[2] & 0xff, os = (int)a[5] & 0xff, oi = (int)a[4] & 0xff; if (hs > 1 || os > 1 || hs == os || hi > 22 || oi > 22 || oi < 3) return; hg_hit(e, hs, oi); p = &c->sl[hs][hi]; v = &c->sl[os][oi]; if (!p->pl || !v->pl || !pest_ok(c, p) || !pest_ok(c, v)) return; sd = hs;
        if (((int)(short)a[0] == 8041 || (int)(short)a[0] == 8042) && v->t.star >= 0.5f) pest_tilt(c, os, 5 * v->t.star);   /* somebody big just ran our best player */
        sit = PS_HIT; base = (int)(55 + 260 * v->t.star); }
    else if (ev == 8010) { if (rnd(12)) return; sd = (int)rnd(2); sit = PS_LIVE; base = 420; }
    else return;
    for (int k = 0; k < tries; k++) { int s = sd >= 0 ? sd : k; if (g_game_events - c->last_ev[s] < 30 && c->last_ev[s]) continue; pslot_t* q = p; int ch = 0;
        if (q) ch = (int)(base * q->app); else { int off = (int)rnd(5), nb = sit == PS_LIVE ? 1 : 5; float best = 0; for (int i = 0; i < nb; i++) { pslot_t* x = pest_onice(c, s, 1 + (off + i) % 5); if (!x || x->goalie) continue; float y = x->app * (0.6f + rnd(1000) / 1250.0f); if (y > best) { best = y; q = x; } } if (q) ch = (int)(base * q->app); }
        if (!q || ch <= 0 || q->tries >= 6) continue; ch = (int)(ch * c->push[s] * c->s * (q->warned ? 0.6f : 1)) * g_pest_pct / 100; if (hg_onice(c->eng, s ^ 1, hg_target(c->eng, s))) ch = ch * 14 / 10;
        if (sit == PS_GOAL && c->goal_side != s) ch = ch * 3 / 4;
        if ((int)rnd(1000) < ch) pest_try(c, s, q, v, sit, -1); }
    if (c->t > c->thr_until[0]) c->thr[0] = 0; if (c->t > c->thr_until[1]) c->thr[1] = 0; if (c->goal_side >= 0 && sit == PS_GOAL) c->goal_side = -1; }
static void pest_event(int ev, unsigned* a) { if (g_pest_busy || !g_pest_wired) return; if (ev != 8385 && ev != 8010 && ev != 8115 && ev != 8176 && ev != 8043 && ev != 8044 && ev != 8164 && ev != 8343) return; g_pest_busy = 1; pest_event_in(ev, a); g_pest_busy = 0; }
/* assess-penalty hook: 1 = a penalty of this file (leave its name alone); otherwise count the engine's own minors */
static int pest_assess(unsigned* a) { if (g_pest_gen) return 1; int mn = a[2] & 0xff; if (!g_pest_on || !g_game_detailed || (mn != 2 && mn != 4)) return 0; unsigned char* p = (unsigned char*)a[0]; if (!readable(p, 0x810)) return 0; hg_note(*(void**)(p + 0x24), 3); pctx_t* c = pest_ctx(*(void**)(p + 0x24)); if (!c) return 0; g_ps[c->po].eng_min++; g_rw[c->po != 0].min[rw_seg(c->eng)]++; g_pc_eng += 100.0 / lgx_calls(c->eng);   /* the balance is the NHL's too: count what the engine would have called without the league's factor */
    int sd = p[0x664] & 1, i = p[0x665]; if (i < 23 && c->sl[sd][i].pl == p) { int d = c->sl[sd][i].add[15] - c->sl[sd][i].add[13]; if (d > 0) { double x = d / 600.0; g_pc_gen += x > 0.5 ? 0.5 : x; } }   /* part of this call is the tilt's doing */
    return 0; }

/* ---- penalties: written up where the engine writes its own, right after it has judged a contact (0xB1FED0: this = eng+0x1874, offender, action code, fouled man) ---- */
typedef unsigned (__thiscall *pfoul_fn)(void* foul, void* off, int code, void* vic); static pfoul_fn g_pfoul_orig;
static int pest_live(unsigned char* foul) { unsigned char* e = foul - 0x1874; return e[0x1734] && e[0x1745] == 7 && !e[0x259c] && !e[0x259d] && !*(int*)(e + 0x25a0) && !foul[0x72c] && !*(int*)(foul + 0x730); }
static int pest_can(unsigned char* e, void* pl, int id) { unsigned char* p = pl; if (!readable(p, 0x810) || *(unsigned char**)(p + 0x24) != e || *(int*)(p + 0x50) != id || p[0x664] > 1 || p[0x666] == 0xFF || p[0x665] < 3 || player_at(e, p[0x664], p[0x665]) != pl) return 0; return 1; }
/* the league's own number of calls (leagues.inc): below 1 some contacts are let go, above 1 the referee looks a second time if nothing came of the first look */
static int g_pest_again, g_pest_dy;   /* g_pest_dy: dirty.inc stands between this file and the engine */
static int pest_look(pctx_t* c, unsigned char* e, float t) { /*CNT*/int L = lgx_calls(e); if (L != 100) t = 1 - (1 - t) * L / 100.0f; if (t > 0 && rnd(10000) < (unsigned)(t * 10000)) { g_ps[c->po].skip++; return 1; } if (L > 100 && t < 0) { int k = (int)-t; g_pest_again = k + (rnd(10000) < (unsigned)((-t - k) * 10000)); } return 0; }
#include "whistle.inc"
static unsigned pest_judge(pfoul_fn fn, unsigned char* foul, void* off, int code, void* vic) { if (rw_lets(foul)) { g_pest_again = 0; return 0; } int again = readable(off, 0x810) ? g_pest_again : 0, pm = again ? PB(off, 0x764 + 0x18) : 0, pend = again ? foul[0x72c] : 0; g_pest_again = 0; unsigned r = fn(foul, off, code, vic);
    while (again-- > 0 && PB(off, 0x764 + 0x18) == pm && foul[0x72c] == pend && !*(int*)(foul + 0x730) && PB(off, 0x666) != 0xFF) { unsigned* tol = (unsigned*)(foul + 0x734); unsigned was = *tol; unsigned char* st = (unsigned char*)off + 0x2b, stw = *st; *tol = 100u << 16 | 100u; if (stw < 0x80) *st = 0xff; r = fn(foul, off, code, vic); if (stw < 0x80 && *st == 0xff) *st = stw; *tol = was; }   /* he looks harder: under 150 of his tolerance (stick work, body work) the engine counts a contact a quarter heavier, and by a man who is off balance (+0x2b below 0, read once at 0xB1FEF2) more than twice as heavy. Without that nearly all contacts that came to nothing would do so again */
    return r; }
static int pest_foul_pre(unsigned char* foul, int code, pq_t* out, unsigned char* off) { if (!g_game_detailed || !readable(foul, 0x750)) return 0; unsigned char* e = *(unsigned char**)(foul + 0x24); if (e != foul - 0x1874 || !readable(e, 0x2600) || e[0x2600]) return 0; pctx_t* c = pest_ctx(e); if (!c) return 0;
    if (c->nq && pest_live(foul)) for (int i = 0; i < c->nq; i++) { pq_t q = c->q[i]; if (pest_clock(e) > q.till || !pest_can(e, q.off, q.offid) || !pest_can(e, q.vic, q.vicid)) continue; unsigned char* rec = *(unsigned char**)(e + 0x24f8 + 4 * PB(q.off, 0x664)); if (!readable(rec, 32) || (!q.both && (signed char)rec[4] <= 5)) continue;   /* nobody is put two men short by this */
            *out = q; for (int k = i + 1; k < c->nq; k++) c->q[k - 1] = c->q[k]; c->nq--; return 2; }
    { int i = readable(off, 0x828) ? off[0x665] : 0, sd = i ? off[0x664] & 1 : 0; if (i >= 3 && i < 23 && c->sl[sd][i].pl == off && !(code >= 603 && code <= 606)) { float m = pest_more(off, &c->sl[sd][i]), t = code == 607 ? 0 : g_pest_thin; t = 1 - (1 - t) * m; return pest_look(c, e, t); } }
    return pest_look(c, e, code >= 603 && code <= 607 ? 0 : g_pest_thin); }
static void pest_done(unsigned char* e, const pq_t* q) { pctx_t* c = pest_ctx(e); if (!c) return; g_ps[c->po].issued++; if (q->kind == PO_STEPUP) g_ps[c->po].issued_step++; g_pc_gen += 1;   /* matching minors count once: they cost no power play */
    int os = PB(q->off, 0x664) & 1, vs = os ^ 1; if (q->both) return; c->tilt[os] = pc(c->tilt[os] + 2, 0, 100);
    float x = 0.5f * (c->disc[vs] + c->lead[vs]); if (x > 0.50f) { c->thr[vs] = (short)pc(60 * (x - 0.42f), 4, 25); c->thr_until[vs] = c->t + 130; c->tilt[vs] *= 0.65f; g_ps[c->po].through++; pest_sync(c, 0); }   /* answer on the power play */
    if (q->kind == PO_OWN && x > 0.50f && rnd(100) < 35) { g_pest_busy = 1; if (g_chirps_on && readable(q->off, 0x800) && readable(q->vic, 0x800)) fire_pool(e, "MOD_PEST_PLAYS_THROUGH", q->off, q->vic); g_pest_busy = 0; } }
static void pest_issue(unsigned char* foul, const pq_t* q) { typedef void (__thiscall *as_fn)(void*, void*, int, int); typedef void (__thiscall *rt_fn)(void*, int); typedef void (__thiscall *wh_fn)(void*, int); typedef void (__thiscall *wr_fn)(void*);
    unsigned char* e = foul - 0x1874; as_fn assess = (as_fn)VA(0xB21590); rt_fn rate = (rt_fn)VA(0xAD8A90); int tm = PB(q->off, 0x664);
    g_pest_gen = 1; assess(foul, q->off, q->type, 2); rate(q->off, -600); adv_drawn(q->off, q->vic); if (q->both) { assess(foul, q->vic, q->vtype, 2); rate(q->vic, -600); adv_drawn(q->vic, q->off); } else rate(q->vic, 200); g_pest_gen = 0;
    void* cr = *(void**)(e + 0x9f4); if (foul[0x72c] && cr && readable(cr, 0x670) && PB(cr, 0x664) == tm) { ((wh_fn)VA(0xADF870))(e, tm); ((wr_fn)VA(0xB21780))(foul); } }   /* the offender's side has the puck: whistle now, as at 0xB20DFF; otherwise the call is delayed by the engine */
static unsigned __fastcall pest_foul_wrap(unsigned char* foul, void* edx, void* off, int code, void* vic) { (void)edx; int act = 0; pq_t q; if (g_pest_on) { EnterCriticalSection(&g_cs); act = pest_foul_pre(foul, code, &q, off); LeaveCriticalSection(&g_cs); }
    if (act == 1) return 0; unsigned r = g_pest_dy ? g_pfoul_orig(foul, off, code, vic) : pest_judge(g_pfoul_orig, foul, off, code, vic); g_pest_again = 0;
    if (act == 2) { EnterCriticalSection(&g_cs); if (pest_live(foul) && pest_can(foul - 0x1874, q.off, q.offid) && pest_can(foul - 0x1874, q.vic, q.vicid)) { pest_issue(foul, &q); pest_done(foul - 0x1874, &q); } else { pctx_t* c = pest_ctx(foul - 0x1874); if (c && c->nq < 3) c->q[c->nq++] = q; else if (c) g_ps[c->po].lost++; } LeaveCriticalSection(&g_cs); }
    return r; }
static void pest_install(void) { if (!g_ini[0] || !g_exe_base || !GetPrivateProfileIntA("pests", "enabled", 1, g_ini)) { logf_("pests: off"); return; } unsigned char* b = (unsigned char*)g_exe_base;
    static const struct { unsigned va; unsigned char n; unsigned char sig[8]; } CK[] = { { 0xB1FED0, 6, { 0x83, 0xEC, 0x30, 0x53, 0x55, 0x8B } }, { 0xAD8A90, 7, { 0x66, 0x8B, 0x81, 0x80, 0x06, 0, 0 } }, { 0xADF870, 4, { 0x56, 0x8B, 0xF1, 0xE8 } }, { 0xB21780, 6, { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 } } };
    for (unsigned i = 0; i < sizeof CK / sizeof CK[0]; i++) if (memcmp(VA(CK[i].va), CK[i].sig, CK[i].n)) { logf_("pests: bytes differ at 0x%X, off", CK[i].va); return; }
    if (VA(0xB21590)[0] != 0x55 && VA(0xB21590)[0] != 0xE9) { logf_("pests: assess penalty differs, off"); return; }
    static const unsigned SITE[5] = { 0x6E106C, 0x6E1295, 0x6E3554, 0x6E3637, 0x73DAB0 }; g_pfoul_orig = (pfoul_fn)VA(0xB1FED0); int ok = 0; for (int i = 0; i < 5; i++) ok += patch_call(b, SITE[i], 0x71FED0, (void*)pest_foul_wrap, "contact judged by the referee");
    if (!ok) { logf_("pests: no call site, off"); return; } g_pest_thin = 0; g_pest_wired = 1; g_pest_inigen = 0; g_pest_on = 1; pest_ini(); if (g_pest_comp) g_pest_thin = (float)(g_pcomp_g / g_pcomp_e); logf_("pests: on, pct=%d, %d of 5 referee sites", g_pest_pct, ok); g_rw_pct = GetPrivateProfileIntA("playoffs", "let_go_pct", 100, g_ini); if (g_rw_pct < 0 || g_rw_pct > 300) g_rw_pct = 100; }
#endif

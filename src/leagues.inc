/* scoring and penalties of the other leagues, quick simulation (the NHL has no line here and is not touched).
   The engine gets a league factor in these places; who shoots, who fouls and who scores is still its own work:
     0xB2C52E  goal or save: chance x goal factor x how good the attackers on the ice are (a goal can become a save and the other way round)
     0xB2EFAE  weight of a skater when the shooter is picked: x (his ability / the league's mean) ^ star factor, defencemen x D factor. The stock engine looks at the position only, so stars of a junior league scored like everybody else
     0xB30464, 0xB30689  the same for the man who has the puck before the shot (first assist), 0xB2F74A for the second assist, without the D factor
     0xB2AD7B  the referee's threshold: + penalty offset
   The factors start from the table and follow the league's own results slowly (every 100 games, half of the difference; the star factor from the points of the tenth scorer), so they fit any database.
   ini [leagues] enabled=1 learn=1, <competition uid>=goals,p10,dshare,minors to change a line or to add a league (up to 40; the NHL, 11000, cannot be added): goals a team and game, points a game of the tenth scorer, share of the goals by defencemen, minors a team and game without the scrum and dirty-play modules. */
typedef struct { int uid; float g, p10, d, m; float kg, ks, kd, kp, k2, pim, p2; short n2; } lgt_t;
static lgt_t g_lgt[40] = {   /* uid, goals, tenth scorer, D share, minors; then the start values: goals x, star exponent, D x, penalty offset, 2D x */
    { 11004, 3.07f, 0.92f, .14f, 3.6f, 0.62f, 5.4f, 2.2f, 600, 1 },
    { 11005, 3.03f, 0.95f, .14f, 3.7f, 0.51f, 6.3f, 2.6f, 900, 1 },
    { 11009, 2.75f, 0.99f, .14f, 3.4f, 0.37f, 7.7f, 2.4f, 1100, 1 },
    { 11091, 2.50f, 0.86f, .14f, 3.5f, 0.31f, 6.5f, 2.0f, 1600, 1 },
    { 11003, 2.74f, 0.93f, .14f, 2.9f, 0.40f, 6.1f, 1.8f, 1350, 1 },
    { 11020, 2.71f, 0.93f, .14f, 3.1f, 0.33f, 5.7f, 1.4f, 1300, 1 },
    { 11001, 2.83f, 0.91f, .14f, 3.1f, 0.42f, 5.3f, 1.8f, 1250, 1 },
    { 11014, 2.75f, 0.97f, .14f, 3.3f, 0.37f, 6.5f, 2.1f, 1050, 1 },
    { 11010, 3.10f, 0.95f, .14f, 3.3f, 0.59f, 4.4f, 2.3f, 1050, 1 },
    { 11011, 2.64f, 0.87f, .14f, 3.1f, 0.33f, 5.6f, 1.7f, 1300, 1 },
    { 11019, 2.93f, 1.03f, .14f, 3.5f, 0.43f, 6.3f, 2.1f, 900, 1 },
    { 11015, 2.95f, 1.01f, .14f, 3.5f, 0.42f, 5.0f, 2.0f, 1200, 1 },
    { 11065, 3.08f, 1.09f, .13f, 3.4f, 0.47f, 5.0f, 2.0f, 1150, 1 },
    { 11007, 3.39f, 1.31f, .14f, 3.7f, 0.79f, 6.8f, 2.3f, 850, 1 },
    { 11006, 3.53f, 1.33f, .14f, 3.7f, 0.95f, 6.0f, 1.9f, 900, 1 },
    { 11008, 3.42f, 1.31f, .14f, 3.7f, 0.81f, 6.6f, 2.0f, 750, 1 },
    { 11119, 3.25f, 1.03f, .13f, 4.3f, 0.66f, 5.3f, 1.7f, 250, 1 },
    { 11029, 3.05f, 1.24f, .14f, 3.9f, 0.47f, 7.5f, 1.8f, 1150, 1 },
    { 11121, 3.30f, 1.26f, .13f, 3.9f, 0.68f, 4.6f, 2.0f, 1250, 1 } };
static int g_lgx_ast = 80, g_lgx_top = 0;   /* star factor for assists, per cent of the one for shots; extra weight of the very best */
/* the detailed match engine (2D, and every game of an Enhanced league): k2 = how hard shots are to stop, p2 = how many of the engine's own penalty calls stand (under 1 some contacts are let go, 1.4 = four in ten are looked at a second time), n2 = hundreds of games learned from.
   The start values are measured (log 1.64, Aug to Nov 2026, 193 to 876 team games a league, and the bench). pim = target of the penalty minutes a team, fights included */
static const struct { int uid; float pim, k2, p2; } LG2[] = {
    { 11004, 11.20f, 0.88f, 1.10f },
    { 11005, 12.25f, 0.66f, 1.94f },
    { 11009, 8.40f, 0.81f, 0.72f },
    { 11091, 8.80f, 0.65f, 0.79f },
    { 11003, 7.05f, 0.91f, 0.81f },
    { 11020, 7.65f, 0.68f, 0.97f },
    { 11001, 7.75f, 0.82f, 0.82f },
    { 11014, 8.30f, 0.75f, 0.84f },
    { 11010, 8.35f, 1.05f, 0.68f },
    { 11011, 7.70f, 0.71f, 0.75f },
    { 11019, 9.60f, 0.78f, 1.12f },
    { 11015, 8.80f, 0.85f, 1.00f },
    { 11065, 9.60f, 0.81f, 0.99f },
    { 11007, 10.55f, 0.94f, 1.25f },
    { 11006, 10.70f, 0.98f, 1.20f },
    { 11008, 9.80f, 0.89f, 0.95f },
    { 11119, 13.25f, 0.78f, 3.30f },
    { 11029, 9.80f, 0.68f, 1.83f },
    { 11121, 11.40f, 0.78f, 1.83f }
};
#define LG2_N ((int)(sizeof LG2 / sizeof *LG2))
#define LG2_E 2.0   /* bench: finish x0.70 gives about x0.84 goals, calls x0.6 gives x0.7 minors, calls x2 only x1.3 */
static struct { unsigned n, g, dg, m, pim, f, fp, tot; } g_lg2[40];   /* one count for a league, however many competitions it has (the college conferences) */
static int g_lgt_n = 19, g_lgt_on = 1, g_lgt_learn = 1, g_lgt_log = 1, g_lgt_test; typedef struct { int comp; lgt_t* t; unsigned n, g, dg, m, games, gm2, g2; double ca[2], off[2], cn[2]; } lgc_t; static lgc_t g_lgc[64]; static int g_lgc_n; static unsigned g_lgt_rng = 0x2545F491;
void leagues_loaded(void), leagues_saved(void); static void lgx_recall(lgc_t* c); static float lgx_cl(double v, double a, double b);
static lgc_t* lgx_comp(int comp) { static int last, gen; if (gen != g_sf_gen) { gen = g_sf_gen; g_lgc_n = 0; leagues_loaded(); }   /* another career: other competition numbers */ if (last < g_lgc_n && g_lgc[last].comp == comp) return &g_lgc[last]; for (int i = 0; i < g_lgc_n; i++) if (g_lgc[i].comp == comp) { last = i; return &g_lgc[i]; } if (g_lgc_n >= 64 || comp < 0) return 0;
    lgc_t* c = &g_lgc[g_lgc_n]; memset(c, 0, sizeof *c); c->comp = comp; int uid = g_lgt_test ? g_lgt_test : comp_uid_by_index(comp);   /* the competitions are table 14 of the database (its +0x58, set up at 0x9C6AED). Up to v1.68 this read table 20, whose records have a number at +8 too: no league was ever recognised in the game, and nothing of this file worked there (no PENSTAT line in any log) */
    if (uid == 11012 || (uid >= 11021 && uid <= 11023) || uid == 11132 || uid == 11133) uid = 11029;   /* the college conferences */
    for (int i = 0; i < g_lgt_n; i++) if (g_lgt[i].uid == uid) c->t = &g_lgt[i]; lgx_recall(c); g_lgc_n++; return c; }
static int lgx_of(unsigned char* eng) { unsigned char* fx = *(unsigned char**)(eng + 0x17bc); return fx && readable(fx, 0x26) ? AI16(fx, 0) : -1; }
static unsigned char* g_lgx_eng; static unsigned g_lgx_clock; static lgc_t* g_lgx_c;
static lgc_t* lgx_eng(unsigned char* eng) { return lgx_comp(lgx_of(eng)); }
static double lgx_rnd(void) { g_lgt_rng ^= g_lgt_rng << 13; g_lgt_rng ^= g_lgt_rng >> 17; g_lgt_rng ^= g_lgt_rng << 5; return g_lgt_rng / 4294967296.0; }
/* attack skill of a skater in this match: shots, passing and hands, as the engine's own picker reads them */
static double lgx_off(unsigned char* p) { return (AI16(p, 0x7f6) + AI16(p, 0x7f8) + AI16(p, 0x80a) + AI16(p, 0x6f8)) / 4.0; }
static void lgx_means(lgc_t* c, unsigned char* eng) { for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); if (!p || (p[0x66a] & 1)) continue; int ca = pl_ca(p, 0); if (ca < 5) continue; int d = (p[0x66a] >> 1) & 1; c->ca[d] += ca; c->off[d] += lgx_off(p); c->cn[d]++; } }
/* 1 = an average man of his league and position */
static double lgx_rel(lgc_t* c, unsigned char* eng, unsigned char* p) { int d = (p[0x66a] >> 1) & 1; if (c->cn[d] < 1) { lgx_means(c, eng); if (c->cn[d] < 1) return 1; } if (c->off[d] <= 0 || c->ca[d] <= 0) return 1; double r = .5 * pl_ca(p, 0) * c->cn[d] / c->ca[d] + .5 * lgx_off(p) * c->cn[d] / c->off[d]; return r >= .4 ? r > 2 ? 2 : r : .4; }
static double lgx_mult(lgc_t* c, unsigned char* eng, unsigned char* p) { int d = (p[0x66a] >> 1) & 1; double q = lgx_rel(c, eng, p), m = pow(q, c->t->ks * .6); if (q > 1.12) m *= 1 + g_lgx_top * .01 * (q - 1.12) / .1; m = m < .1 ? .1 : m > 8 ? 8 : m; return d ? m * c->t->kd : m; }
__attribute__((used, force_align_arg_pointer)) int __cdecl lgx_weight(unsigned char* p, int w) { w = (short)w; if (w <= 0 || !p || !readable(p, 0x830)) return w; unsigned char* eng = *(unsigned char**)(p + 0x24); if (!eng || !eng[0x2600]) return w; lgc_t* c = lgx_eng(eng); if (!c || !c->t) return w; double x = w * lgx_mult(c, eng, p); return x < 1 ? 1 : x > 3000 ? 3000 : (int)x; }
__attribute__((used, force_align_arg_pointer)) int __cdecl lgx_goal(unsigned char* eng, int v, int e, int def) { int goal = v > e; if (!eng[0x2600]) return goal; lgc_t* c = lgx_eng(eng); if (!c || !c->t) return goal; double k = c->t->kg, w = 0, x = 0; if (c->t->ks > 0 && (unsigned)def < 2) {   /* the men on the ice who attack: the forwards count twice. A stock line of juniors scores no more than the third line, because the lines meet their equals */
        for (int i = 0; i < 6; i++) { unsigned char* p = *(unsigned char**)(eng + 0x24c8 + 0x18 * (def ^ 1) + 4 * i); if (!p || !readable(p, 0x830) || (p[0x66a] & 1)) continue; double z = p[0x66a] & 2 ? 1 : 2; x += z * lgx_rel(c, eng, p); w += z; } if (w > 0) k *= pow(x / w, c->t->ks); if (k > 4) k = 4; }
    if (goal) return k >= 1 || lgx_rnd() < k; return k > 1 && lgx_rnd() < (k - 1) * .11; }   /* about one shot in ten goes in, so (k - 1) x 0.1 of the saves make k times the goals */
__attribute__((used, force_align_arg_pointer)) int __cdecl lgx_pen(unsigned char* eng) { int b = g_qpen_base; lgc_t* c = eng[0x2600] ? lgx_eng(eng) : 0; if (c && c->t) b = 2250 + (int)c->t->kp;   /* from the engine's own number, whatever [tune] quick_pen_base says: that one is for the leagues without a line */ return b < 0 ? 0 : b; }
__attribute__((used, force_align_arg_pointer)) int __cdecl lgx_pass(unsigned char* p, int w) { w = (short)w; if (w <= 0 || !p || !readable(p, 0x830) || (p[0x66a] & 1)) return w; unsigned char* eng = *(unsigned char**)(p + 0x24); if (!eng || !eng[0x2600]) return w; lgc_t* c = lgx_eng(eng); if (!c || !c->t) return w;
    double q = lgx_rel(c, eng, p), x = pow(q, c->t->ks * g_lgx_ast * (p[0x66a] & 2 ? .004 : .01)); if (q > 1.12) x *= 1 + g_lgx_top * .01 * (q - 1.12) / .1; x = w * (x > 8 ? 8 : x); return x < 1 ? 1 : x > 3000 ? 3000 : (int)x; }
static void *g_lgx_yes, *g_lgx_no, *g_lgx_w, *g_lgx_p1, *g_lgx_p2, *g_lgx_p3;
__attribute__((naked)) static void lgx_pass1_stub(void) { __asm__ volatile("pushal\n\t pushl %%ebp\n\t pushl %%ebx\n\t call _lgx_pass\n\t addl $8,%%esp\n\t movl %%eax,8(%%esp)\n\t popal\n\t cmpb $0,0x9cc(%%esi)\n\t jmp *%0\n\t" :: "m"(g_lgx_p1)); }
__attribute__((naked)) static void lgx_pass2_stub(void) { __asm__ volatile("pushal\n\t pushl %%ebp\n\t pushl %%ebx\n\t call _lgx_pass\n\t addl $8,%%esp\n\t movl %%eax,8(%%esp)\n\t popal\n\t cmpb $0,0x9cc(%%ecx)\n\t jmp *%0\n\t" :: "m"(g_lgx_p2)); }
__attribute__((naked)) static void lgx_pass3_stub(void) { __asm__ volatile("pushal\n\t pushl %%ebp\n\t pushl %%ebx\n\t call _lgx_pass\n\t addl $8,%%esp\n\t movl %%eax,8(%%esp)\n\t popal\n\t movb 0x66a(%%ebx),%%al\n\t jmp *%0\n\t" :: "m"(g_lgx_p3)); }
__attribute__((naked)) static void lgx_goal_stub(void) { __asm__ volatile("pushal\n\t pushl %%esi\n\t pushl %%edi\n\t pushl %%ebx\n\t pushl %%ebp\n\t call _lgx_goal\n\t addl $16,%%esp\n\t testl %%eax,%%eax\n\t popal\n\t jz 1f\n\t jmp *%0\n1:\n\t jmp *%1\n\t" :: "m"(g_lgx_yes), "m"(g_lgx_no)); }
__attribute__((naked)) static void lgx_weight_stub(void) { __asm__ volatile("pushal\n\t pushl %%ebp\n\t pushl %%ebx\n\t call _lgx_weight\n\t addl $8,%%esp\n\t movl %%eax,8(%%esp)\n\t popal\n\t cmpb $0,0x34(%%esp)\n\t jmp *%0\n\t" :: "m"(g_lgx_w)); }
__attribute__((naked)) static void lgx_pen_stub(void) { __asm__ volatile("pushal\n\t pushl %ebp\n\t call _lgx_pen\n\t addl $4,%esp\n\t addl %eax,24(%esp)\n\t popal\n\t ret\n\t"); }
/* every 100 games of a league: half of the way from what it did to what it should do */
static float lgx_cl(double v, double a, double b) { return (float)(v < a ? a : v > b ? b : v); }
static double fg_target(int uid), fg_k2d(int uid, double set); static void fg_career(void); static int fg_out(int uid);   /* fightstat.inc */
/* penalty minutes without the ones that fights bring: what they should be against what they are. Fights have a balance of their own (five minutes, 25 where a man is out after one) */
static double lgx_penq(int uid, double want, double ft, double P, double fp) { double a = want - ft * (fg_out(uid) ? 25 : 5), b = P - fp; if (a < 2) a = 2; if (b < 1) b = 1; return a / b; }
/* the same for the detailed engine. The step is large for the first hundreds of games and small later (0.7, 0.5, 0.4, then 0.3 of the difference; goals follow k2 only with the power 1 / LG2_E), a limit on each, so chance does not push a league to and fro */
static void lgx_end2(lgt_t* q, unsigned char* eng, int g) { int z = (int)(q - g_lgt); unsigned f = 0; g_lg2[z].n++; g_lg2[z].tot++; g_lg2[z].g += g;
    for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); if (!p) continue; g_lg2[z].m += RS(p, 0x19); g_lg2[z].pim += RS(p, 0x18); if (p[0x66a] & 2) g_lg2[z].dg += RS(p, 0); if (!(p[0x66a] & 1) && p[0x78E] && p[0x78E] < 10) { int a = 5 * p[0x78E]; f += p[0x78E]; g_lg2[z].fp += RS(p, 0x18) >= a + 20 ? a + 20 : a; } } g_lg2[z].f += f;
    if (g_lg2[z].n < 100) return; double n = 2.0 * g_lg2[z].n, G = g_lg2[z].g / n, M = g_lg2[z].m / n, P = g_lg2[z].pim / n, F = g_lg2[z].f / n, D = g_lg2[z].g ? g_lg2[z].dg / (double)g_lg2[z].g : 0, want = q->pim > 0 ? q->pim : 2.45 * q->m, x = q->n2 <= 0 ? .7 : q->n2 == 1 ? .5 : q->n2 == 2 ? .4 : .3;
    double ft = fg_target(q->uid), r = lgx_penq(q->uid, want, ft, P, g_lg2[z].fp / n);
    if (g_log && g_lgt_log) fprintf(g_log, "PENSTAT2 league=%d games=%u goals %.2f (target %.2f) minors %.2f pim %.2f (%.2f) fights %.3f (%.3f) d share %.3f (%.3f) | finish x%.3f calls x%.2f fight start x%.2f step %.1f\n", q->uid, g_lg2[z].tot, G, q->g, M, P, want, F, ft, D, q->d, q->k2, q->p2, fg_k2d(q->uid, 0), x);
    if (g_lgt_learn) { double xg = x < .5 && fabs(log(q->g / (G + .01))) > .07 ? .5 : x;   /* clearly off (Czech league: 2.38 against 2.64 after a summer, a whole season to come back): the larger step again. By chance alone 100 games are 4% out */
        double a = pow(q->g / (G + .01), xg * LG2_E), b = pow(r, x * (q->p2 * r > 1 ? 2 : 1.2)); q->k2 = lgx_cl(q->k2 * lgx_cl(a, .8, 1.25), .3, 1.8); q->p2 = lgx_cl(q->p2 * lgx_cl(b, .8, 1.35), .3, 5); if (q->n2 < 1000) q->n2++; } g_lg2[z].n = g_lg2[z].g = g_lg2[z].dg = g_lg2[z].m = g_lg2[z].pim = g_lg2[z].f = g_lg2[z].fp = 0; }
static void lgx_end(unsigned char* eng) { if (!g_lgt_on || !eng || !readable(eng, 0x2610) || (!eng[0x2600] && (eng[0x9F0] || eng[0x9F1]))) return;   /* a replay counts once */ int comp = lgx_of(eng); if (comp < 0) return; unsigned char *fx = *(unsigned char**)(eng + 0x17bc), *t[2] = { *(unsigned char**)(eng + 0x24f8), *(unsigned char**)(eng + 0x24fc) }; if (AI16(fx, 0x24) || !t[0] || !t[1]) return; lgc_t* c = lgx_comp(comp); if (!c || !c->t) return; int g = t[0][0x4c154] + t[1][0x4c154];
    if (!eng[0x2600]) { lgx_end2(c->t, eng, g); return; }
    c->games++; c->n++; c->g += g; if (c->cn[0] < 60000) lgx_means(c, eng); for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); if (!p) continue; c->m += RS(p, 0x19); if (p[0x66a] & 2) c->dg += RS(p, 0); }
    if (c->n < 100) return; lgt_t* q = c->t; double G = c->g / 200.0, D = c->g ? c->dg / (double)c->g : 0, M = c->m / 200.0;
    if (g_log && g_lgt_log) fprintf(g_log, "PENSTAT league=%d games=%u minors a team %.2f (target %.2f) goals %.2f (%.2f) d share %.3f (%.3f) | goal x%.2f star ^%.2f d x%.2f pen %+.0f\n", q->uid, c->games, M, q->m, G, q->g, D, q->d, q->kg, q->ks, q->kd, q->kp);
    if (g_lgt_learn) { q->kg = lgx_cl(q->kg * pow(q->g / (G + .01), .7), .15, 2); q->kd = lgx_cl(q->kd * pow((q->d + .01) / (D + .01), .5), .3, 8); q->kp = lgx_cl(q->kp + 1200 * log((M + .1) / (q->m + .1)), -4500, 9000); } c->n = c->g = c->dg = c->m = 0; }
static int g_lgx_c2; static int lgx_p2(unsigned char* fx) { lgc_t* c = g_lgt_on && fx ? lgx_comp(*(short*)fx) : 0; return c && c->t ? (int)(100 * c->t->p2 + .5) : 100; }
/* pest.inc, before the referee looks at a contact: the share of the calls that stands, in this match */
static int lgx_calls(unsigned char* e) { if (g_lgx_c2) return g_lgx_c2; return g_lgt_on && e && readable(e, 0x2610) ? lgx_p2(*(unsigned char**)(e + 0x17bc)) : 100; }
/* 2D: the factor is taken once for a match and kept for its replays (replay.inc, cfg[5], cfg[6] for the penalties); 0 = nobody has taken it */
static int g_lgx_k2; static int lgx_k2(unsigned char* fx) { lgc_t* c = g_lgt_on && fx ? lgx_comp(*(short*)fx) : 0; return c && c->t ? (int)(100 * c->t->k2 + .5) : 100; }
static int s2_finish2(unsigned char* sh) { if (g_lgx_k2) return g_lgx_k2; unsigned char* e = *(unsigned char**)(sh + 0x24); if (!g_lgt_on || !e || !readable(e, 0x2610)) return 100; lgc_t* c = lgx_eng(e); return c && c->t ? (int)(100 * c->t->k2 + .5) : 100; }
/* once a week: the tenth scorer's points a game against the target. Only men with at least 60% of the games, from 12 games on */
static void lgx_stars(void) { for (int i = 0; i < g_lgc_n; i++) { lgc_t* c = &g_lgc[i]; if (!c->t || c->games < 40) continue; unsigned char* cs = s2_cs(c->comp); if (!cs) continue; unsigned char* a = *(unsigned char**)(cs + 0x1C); int n = *(int*)(cs + 0x24), lg = 0; if (!a || n <= 0 || n > 200000 || !readable(a, (unsigned)n * 0x58)) continue;
        for (int k = 0; k < n; k++) if (!*(short*)(a + k * 0x58 + 0xA) && a[k * 0x58 + 0xC] > lg) lg = a[k * 0x58 + 0xC]; if (lg < 12) continue; double T[10] = { 0 }; for (int k = 0; k < n; k++) { unsigned char* r = a + k * 0x58; if (*(short*)(r + 0xA) || r[0xC] * 10 < lg * 6) continue; double p = (r[0xD] + r[0x12]) / (double)r[0xC]; int j = 9; if (p <= T[9]) continue; while (j > 0 && T[j - 1] < p) { T[j] = T[j - 1]; j--; } T[j] = p; }
        if (T[9] <= 0) continue; double want = c->t->p10 * (1 + 2.2 / (lg + 8)) , was = c->t->ks; if (g_lgt_learn) c->t->ks = lgx_cl(was + 1.2 * (want / T[9] - 1), 0, 16); if (g_log && g_lgt_log) fprintf(g_log, "LGSTAR league=%d games=%d first %.2f tenth %.2f points a game (target %.2f) star ^%.2f -> %.2f\n", c->t->uid, lg, T[0], T[9], want, was, c->t->ks); } }
static void lgx_daily(void) { static int last = -99; if (g_lgt_on && !g_load_pending && g_day_seq - last >= 7) { last = g_day_seq; lgx_stars(); } }
static int lgx_patch(unsigned va, const char* was, int n, void* to, int call) { unsigned char* t = VA(va); if (!readable(t, 16) || memcmp(t, was, n)) { logf_("leagues: other code at %06X, left alone", va); return 0; } DWORD o; if (!VirtualProtect(t, n, PAGE_EXECUTE_READWRITE, &o)) return 0; t[0] = call ? 0xE8 : 0xE9; *(int*)(t + 1) = (int)((unsigned char*)to - (t + 5)); for (int i = 5; i < n; i++) t[i] = 0x90; VirtualProtect(t, n, o, &o); FlushInstructionCache(GetCurrentProcess(), t, n); return 1; }
/* ---- what was learned belongs to the career: ehm_modern_leagues_<save>.dat, the factors and the league means ---- */
typedef struct { int uid; float kg, ks, kd, kp, k2, ca[2], off[2], cn[2]; float p2, f2; int n2; } lgs_t; static lgt_t g_lgt0[40]; static lgs_t g_lgs[40]; static int g_lgs_gen = -1;
#define LGX_VER 0x3253474C   /* "LGS2" */
#define LGX_VER1 0x3153474C   /* "LGS1", up to v1.68: without the last three. The detailed engine learned nothing in them, so it starts from the table */
#define LGX_LEN1 48
static int lgx_sane(const float* v) { return v[0] > 1 && v[0] < 8 && v[1] > .2 && v[1] < 4 && v[2] >= 0 && v[2] < .5 && v[3] >= 0 && v[3] < 15; }
static int lgx_ok(float v, double a, double b) { return v >= a && v <= b; }   /* false for a number that is none */
void leagues_loaded(void) { if (!g_lgt_on || g_lgs_gen == g_sf_gen) return; g_lgs_gen = g_sf_gen; g_lgc_n = 0;   /* the means of the career before must not go into this one's file */ memset(g_lgs, 0, sizeof g_lgs); for (int i = 0; i < g_lgt_n; i++) { lgt_t *t = &g_lgt[i], *o = &g_lgt0[i]; t->kg = o->kg; t->ks = o->ks; t->kd = o->kd; t->kp = o->kp; t->k2 = o->k2; t->p2 = o->p2; t->n2 = 0; } memset(g_lg2, 0, sizeof g_lg2); fg_career();   /* another career begins at the table */
    FILE* f = sf_open("modern_leagues"); if (!f) return; int h[3] = { 0 }, n = 0; if (fread(h, sizeof h, 1, f) == 1 && ((h[0] == LGX_VER && h[1] == (int)sizeof(lgs_t)) || (h[0] == LGX_VER1 && h[1] == LGX_LEN1)) && h[2] > 0 && h[2] <= 40) for (int k = 0; k < h[2]; k++) { lgs_t r; memset(&r, 0, sizeof r); if (fread(&r, h[1], 1, f) != 1) break; int v2 = h[0] == LGX_VER && lgx_ok(r.p2, .3, 5) && lgx_ok(r.f2, .25, 4) && r.n2 >= 0 && r.n2 <= 1000; if (!lgx_ok(r.kg, .15, 2) || !lgx_ok(r.ks, 0, 16) || !lgx_ok(r.kd, .3, 8) || !lgx_ok(r.kp, -4500, 9000) || !lgx_ok(r.k2, .3, 1.8)) continue; for (int d = 0; d < 2; d++) if (!lgx_ok(r.cn[d], 1, 3001) || !lgx_ok(r.ca[d] / r.cn[d], 5, 250) || !lgx_ok(r.off[d] / r.cn[d], 1, 5000)) { r.cn[0] = r.cn[1] = 0; break; }   /* no means yet, or a damaged file */
        for (int i = 0; i < g_lgt_n; i++) if (g_lgt[i].uid == r.uid) { lgt_t* t = &g_lgt[i]; if (g_lgt_learn) { t->kg = r.kg; t->ks = r.ks; t->kd = r.kd; t->kp = r.kp; if (v2) { t->k2 = r.k2; t->p2 = r.p2; t->n2 = (short)r.n2; fg_k2d(r.uid, r.f2); } } g_lgs[i] = r; n++; } } fclose(f); if (g_log) fprintf(g_log, "LGLOAD %d of %d leagues\n", n, g_lgt_n); }
void leagues_saved(void) { if (!g_lgt_on) return; leagues_loaded(); FILE* f = sf_create("modern_leagues"); if (!f) return; int h[3] = { LGX_VER, sizeof(lgs_t), g_lgt_n }, ok = fwrite(h, sizeof h, 1, f) == 1; for (int i = 0; i < g_lgt_n; i++) { lgt_t* t = &g_lgt[i]; lgs_t r = g_lgs[i]; r.uid = t->uid; r.kg = t->kg; r.ks = t->ks; r.kd = t->kd; r.kp = t->kp; r.k2 = t->k2; r.p2 = t->p2; r.n2 = t->n2; r.f2 = (float)fg_k2d(t->uid, 0);
        for (int k = 0; k < g_lgc_n; k++) if (g_lgc[k].t == t && g_lgc[k].cn[0] > r.cn[0] * .5) for (int d = 0; d < 2; d++) { double z = g_lgc[k].cn[d] > 3000 ? 3000 / g_lgc[k].cn[d] : 1; r.ca[d] = (float)(g_lgc[k].ca[d] * z); r.off[d] = (float)(g_lgc[k].off[d] * z); r.cn[d] = (float)(g_lgc[k].cn[d] * z); } ok = ok && fwrite(&r, sizeof r, 1, f) == 1; } sf_commit(f, ok); }
/* the means of the last session, so that the first games of a league are not measured against themselves. A weight of 3,000 men: the new season takes over in a few weeks */
static void lgx_recall(lgc_t* c) { if (!c->t) return; lgs_t* r = &g_lgs[c->t - g_lgt]; if (r->uid != c->t->uid || !(r->cn[0] > 50) || !(r->cn[1] > 20)) return; for (int d = 0; d < 2; d++) { c->ca[d] = r->ca[d]; c->off[d] = r->off[d]; c->cn[d] = r->cn[d]; } }
static void leagues_install(void) { for (int i = 0; i < g_lgt_n; i++) { g_lgt[i].p2 = 1; for (int k = 0; k < LG2_N; k++) if (LG2[k].uid == g_lgt[i].uid) { g_lgt[i].pim = LG2[k].pim; g_lgt[i].k2 = LG2[k].k2; g_lgt[i].p2 = LG2[k].p2; } }
    if (g_ini[0]) { int x = GetPrivateProfileIntA("leagues", "star_start", 0, g_ini); if (x > 0 && x <= 1600) for (int i = 0; i < g_lgt_n; i++) g_lgt[i].ks = x / 100.0f; }
    if (g_ini[0]) { g_lgt_on = GetPrivateProfileIntA("leagues", "enabled", 1, g_ini) != 0; g_lgt_learn = GetPrivateProfileIntA("leagues", "learn", 1, g_ini) != 0; g_lgt_log = GetPrivateProfileIntA("leagues", "log", 1, g_ini) != 0; g_lgt_test = GetPrivateProfileIntA("leagues", "test_uid", 0, g_ini);
        /* a line for a league that is not in the table: the number of the competition is the key, the start values are those of an average league */
        static char all[6000]; DWORD len = GetPrivateProfileStringA("leagues", 0, "", all, sizeof all - 2, g_ini); all[len < sizeof all - 2 ? len : sizeof all - 2] = 0; all[sizeof all - 1] = 0;
        for (char* k = all; *k && g_lgt_n < 40; k += strlen(k) + 1) { int uid = atoi(k), j = 0; if (uid <= 11000 || strspn(k, "0123456789") != strlen(k)) continue; while (j < g_lgt_n && g_lgt[j].uid != uid) j++; if (j < g_lgt_n) continue; char b[96]; float v[4]; GetPrivateProfileStringA("leagues", k, "", b, sizeof b, g_ini);
            if (sscanf(b, "%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3]) != 4 || !lgx_sane(v)) { logf_("leagues: line %s not understood", k); continue; } lgt_t* t = &g_lgt[g_lgt_n++]; t->uid = uid; t->g = v[0]; t->p10 = v[1]; t->d = v[2]; t->m = v[3]; t->kg = lgx_cl(.85 * pow(t->g / 3.39, 2.2), .3, 1.5); t->ks = 5.5f; t->kd = 2; t->kp = 1000; t->k2 = 1; t->p2 = 1; }
        for (int i = 0; i < g_lgt_n; i++) { char k[16], b[96]; snprintf(k, sizeof k, "%d", g_lgt[i].uid); GetPrivateProfileStringA("leagues", k, "", b, sizeof b, g_ini); lgt_t* t = &g_lgt[i]; float v[4] = { t->g, t->p10, t->d, t->m }; if (sscanf(b, "%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3]) == 4 && lgx_sane(v)) { t->pim *= v[3] / t->m; t->g = v[0]; t->p10 = v[1]; t->d = v[2]; t->m = v[3]; } } }
    if (g_ini[0]) { int x = GetPrivateProfileIntA("leagues", "assist_pct", 80, g_ini); if (x >= 0 && x <= 200) g_lgx_ast = x; x = GetPrivateProfileIntA("leagues", "top_pct", 0, g_ini); if (x >= 0 && x <= 300) g_lgx_top = x; }
    memcpy(g_lgt0, g_lgt, sizeof g_lgt);
    if (!g_lgt_on) return; g_lgx_yes = VA(0xB2C5BE); g_lgx_no = VA(0xB2C536); g_lgx_w = VA(0xB2EFB3);
    int a = lgx_patch(0xB2C52E, "\x3B\xDF\x0F\x8F\x88\x00\x00\x00", 8, lgx_goal_stub, 0), b = lgx_patch(0xB2EFAE, "\x80\x7C\x24\x34\x00", 5, lgx_weight_stub, 0), c = lgx_patch(0xB2AD7B, "\x81\xC1", 2, lgx_pen_stub, 1); if (c) { unsigned char* t = VA(0xB2AD7B); DWORD o; if (VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &o)) { t[5] = 0x90; VirtualProtect(t, 6, o, &o); } } g_lgx_p1 = VA(0xB3046B); g_lgx_p2 = VA(0xB30690); g_lgx_p3 = VA(0xB2F750); int d = lgx_patch(0xB30464, "\x80\xBE\xCC\x09\x00\x00\x00", 7, lgx_pass1_stub, 0) + lgx_patch(0xB30689, "\x80\xB9\xCC\x09\x00\x00\x00", 7, lgx_pass2_stub, 0) + lgx_patch(0xB2F74A, "\x8A\x83\x6A\x06\x00\x00", 6, lgx_pass3_stub, 0);
    logf_("leagues: %d in the table, goals %d shooters %d assists %d of 3 penalties %d", g_lgt_n, a, b, d, c); }

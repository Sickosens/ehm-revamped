/* Good teams stay together (out/KEEPCORE_MAP.md). Measured in two careers of v1.7x to v1.95: a contender lost 2 to 4 of last season's regulars, about like real contenders, but nothing in the mod knew who had won the Cup or how
   long a team had been together, and the clubs in the middle changed more men than real ones. Real: Vegas 2023 lost 2 of 19, Florida 2024 5 of 18, Florida 2025 1 of 20, Carolina 2026 1 of 23.
   gl_win: how much a club has to lose by changing, 0..1: the champion of its league 1, the finalist .6, a strong contender up to .45, a rebuilding club nothing. It is read from the game's own list of winners, in every league, so
   nothing is saved. It goes into decisions that exist: whom the club wants to keep (office.inc), whether he wants to stay and what he gives up for it (keepcore.inc, money.inc), whom it offers in a trade (deadline.inc) and whom it
   puts on waivers (waivercut.inc). The cap, a player's age, a bad contract and a man who has asked out count as before.
   Two men who have been at one club for years know each other: a very small gain on the same line or pair, a very small loss for new ones (relations.inc, inside its limit of 1%). Three or more long-time regulars gone within two
   months: the long-time ones who are left lose a point of morale, once.  Winning itself needs nothing: the engine raises morale after a win and lowers it after a loss (0xAFA790..0xAFA83A).
   [office] keep_together=1  [relations] time_together=1  break_up=1 */
static int g_gl_on, g_gl_time, g_gl_break;
/* begin gl_math */
static double gl_cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
/* place: 1 champion, 2 finalist, 0 neither */
static double gl_win_math(int place, double window) { double w = gl_cl((window - 0.30) / 0.50, 0, 1) * 0.45, t = place == 1 ? 1 : place == 2 ? 0.6 : 0; if (window < -0.10) t *= gl_cl(1 + (window + 0.10) / 0.40, 0, 1);   /* it won, and is old and weak now */ return t > w ? t : w; }
static double gl_age_math(int age) { return age <= 30 ? 1 : age <= 33 ? 0.80 : age <= 35 ? 0.45 : 0.15; }
static double gl_time_math(double y) { return gl_cl(y, 0, 3) / 3; }
static double gl_keep_math(double win, double yrs, int age, double window) { return window < -0.35 || yrs < 0.4 ? 0 : 0.10 * win * gl_age_math(age); }
static double gl_stay_math(double win, double tight, double yrs, int loy) { return yrs < 0.4 ? 0 : (0.07 * win + 0.03 * tight * win) * gl_cl(0.6 + 0.04 * loy, 0.6, 1.4); }
/* what he leaves on the table for a winner, share of his worth: Bennett, Ekblad and Marchand signed with the champion for clearly less than the market was said to pay (Florida, June 2025) */
static double gl_less_math(double win, int loy) { return 0.04 * win * gl_cl(0.6 + 0.04 * loy, 0.6, 1.4); }
/* points on the scale of td_find: 10 of them are luck there */
static double gl_sell_math(double win, double yrs, int age, double over, int left) { double k = over > 1.25 ? 0.4 : 1; if (left < 1) k *= 0.5; return yrs < 0.4 ? 0 : -(8 * win + 2 * gl_time_math(yrs)) * gl_age_math(age) * k; }
static double gl_cut_math(double win, double yrs, int age) { return yrs < 0.4 ? 0 : (8 * win + 3) * gl_age_math(age); }
/* what a pair on one line gains, share of the technical skills: t = years both have been there. About nought for the usual 1 to 2 years */
static double gl_pair_math(double t) { return 0.0016 * ((1 - exp(-gl_cl(t, 0, 10) / 1.5)) - 0.5); }
/* end gl_math */
/* the latest winner and finalist of each competition; one pass through the list every third day */
static struct { short cal; int a, b; } g_gl_c[4096]; static int g_gl_day = -1000, g_gl_gen = -1;
static int gl_place(unsigned char* club) { unsigned char* k = *(unsigned char**)(club + 0x30); if (!k || !readable(k, 0x10)) return 0; int comp = *(int*)(k + 8), cid = *(int*)(club + 8), y = *(unsigned short*)(VA(0xFDA046) + 2); if (comp < 0 || comp >= 4096) return 0;
    if (g_gl_gen != g_fz_gen || g_day_seq < g_gl_day || g_day_seq - g_gl_day >= 3) { g_gl_gen = g_fz_gen; g_gl_day = g_day_seq; memset(g_gl_c, 0, sizeof g_gl_c); hs_hw_t w; int c; for (int i = 0; i < 200000 && hs_hrow(i, &c, &w); i++) if (c >= 0 && c < 4096 && w.cal <= y && w.cal >= y - 1 && w.cal > g_gl_c[c].cal && w.c[0] >= 0) { g_gl_c[c].cal = w.cal; g_gl_c[c].a = w.c[0]; g_gl_c[c].b = w.c[1]; } }
    return !g_gl_c[comp].cal ? 0 : g_gl_c[comp].a == cid ? 1 : g_gl_c[comp].b == cid ? 2 : 0; }
static double gl_years(unsigned char* P) { if (*(unsigned short*)(P + 0x61) <= 1950) return 0; double d = wc_days_here(P) / 365.0; return d < 0 ? 0 : d > 25 ? 25 : d; }
static int gl_reg(unsigned char* P, unsigned char* club) { if (!P || !readable(P, 0x80) || P[0x77] != 0xB || *(unsigned char**)(P + 0x34) != club) return 0; unsigned char* c = main_contract(P); return c && readable(c, 0xFC) && c[0xFB] >= 1 && c[0xFB] <= 3; }   /* squad status: the lineup */
/* win, and tight: years together of the regulars, 0..1 */
static double gl_club(unsigned char* club, double* tight) { static struct { unsigned char* c; int day, gen; float w, t; } M[512]; if (tight) *tight = 0; if (!g_gl_on || !club || !readable(club, 0x258)) return 0; unsigned h = ((unsigned)(uintptr_t)club * 2654435761u) >> 23; __typeof__(M[0])* m = &M[h];
    if (m->c != club || m->day != g_day_seq || m->gen != g_fz_gen) { m->c = club; m->day = g_day_seq; m->gen = g_fz_gen; plan_t* p = club_plan(club); int pl = gl_place(club), n = 0; double s = 0; m->w = p ? (float)gl_win_math(pl, p->window) : 0; for (int i = 0; i < 75; i++) { unsigned char* Q = *(unsigned char**)(club + 0xAC + 4 * i); if (gl_reg(Q, club)) { s += gl_time_math(gl_years(Q)); n++; } } m->t = n >= 8 ? (float)(s / n) : 0;
        static int said[64], sn, sg = -1, sy; if (sg != g_fz_gen || sy != g_season_year) { sg = g_fz_gen; sy = g_season_year; sn = 0; } if (pl && g_log && sn < 64) { int id = *(int*)(club + 8), z = 0; while (z < sn && said[z] != id * 4 + pl) z++; if (z == sn) { said[sn++] = id * 4 + pl; fprintf(g_log, "GLUE y=%d d=%d club=%d %s value=%.2f together=%.2f\n", *(unsigned short*)(VA(0xFDA046) + 2), g_doy, id, pl == 1 ? "champion" : "finalist", m->w, m->t); } } }
    if (tight) *tight = m->t; return m->w; }
/* the summer decisions look at the winners only. For every contender they made nine clubs a little stronger at once: the spread of the league went up (measured), and contenders already kept as many men as real ones */
static double gl_won(unsigned char* club, double* tight) { double w = gl_club(club, tight); return w > 0 && gl_place(club) ? w : 0; }
static double gl_keep(unsigned char* P, unsigned char* club) { if (!g_gl_on) return 0; plan_t* p = club_plan(club); return p ? gl_keep_math(gl_won(club, 0), gl_years(P), person_age(P) + 1, p->window) : 0; }
static double gl_stay(unsigned char* P, unsigned char* club) { double t, w = gl_won(club, &t); return w > 0 ? gl_stay_math(w, t, gl_years(P), P[0x7B]) : 0; }
static double gl_less(unsigned char* P, unsigned char* club) { return g_gl_on && gl_years(P) >= 0.4 ? gl_less_math(gl_won(club, 0), P[0x7B]) : 0; }
static double gl_sell(unsigned char* P, unsigned char* club, int out, double hit, double worth, int left) { if (!g_gl_on || out || !gl_reg(P, club)) return 0; plan_t* p = club_plan(club); if (!p || p->window < -0.35) return 0; return gl_sell_math(gl_won(club, 0), gl_years(P), person_age(P), worth > 0 ? hit / worth : 1, left); }
/* is he not for sale this year? The champion offers nobody of its team, the others leave some of theirs out: each GM has his own mind about each man, the same all season */
static int gl_hold(unsigned char* P, unsigned char* club, int out, double hit, double worth) { if (!g_gl_on || out || !gl_reg(P, club) || gl_years(P) < 0.4 || (worth > 0 && hit > 1.5 * worth)) return 0; return of_noise(*(int*)(P + 8), *(int*)(club + 8), 171 + g_season_year) < 0.9 * gl_won(club, 0) * gl_age_math(person_age(P)); }
#define GL_SHOP 12
/* and in a trade for a man with years left, points on the scale of td_find */
static double gl_buy(unsigned char* club) { return g_gl_on ? 12 * gl_won(club, 0) : 0; }
/* the other side of it: a winner that keeps its men has few open jobs and is less keen on the men of others in July. Without this the good clubs got a little stronger (measured) */
static double gl_shop(unsigned char* club) { return GL_SHOP * gl_club(club, 0); }
static double gl_cut(unsigned char* P, unsigned char* club) { return g_gl_on && gl_reg(P, club) ? gl_cut_math(gl_won(club, 0), gl_years(P), person_age(P)) : 0; }
static double gl_pair(int a, int b, unsigned char* club) { if (!g_gl_time) return 0; unsigned char *A = find_by_id(9, a), *B = find_by_id(9, b); if (!A || !B || !readable(A, 0x80) || !readable(B, 0x80)) return 0; double x = *(unsigned char**)(A + 0x34) == club ? gl_years(A) : 0, y = *(unsigned char**)(B + 0x34) == club ? gl_years(B) : 0; return gl_pair_math(x < y ? x : y); }
/* ---- a tight room that is taken apart. The list of long-time regulars is kept in memory only: after a load it starts from the men of that day ---- */
#define GL_CLUBS 1024
static struct { int cid, n, gone, day, hit; int pid[24]; } g_gl_r[GL_CLUBS]; static int g_gl_rgen = -1;
static void gl_room(unsigned char* club, int day) { int cid = *(int*)(club + 8), h = cid & (GL_CLUBS - 1); __typeof__(g_gl_r[0])* r = &g_gl_r[h]; if (r->n && r->cid != cid) return; if (!r->n) { r->cid = cid; r->gone = 0; r->hit = -10000; r->day = day; } int left = 0, w = 0, keep[24];
    for (int i = 0; i < r->n; i++) { unsigned char* P = find_by_id(9, r->pid[i]); if (P && readable(P, 0x80) && *(int*)(P + 8) == r->pid[i] && P[0x77] == 0xB && person_age(P) < 36 && *(unsigned char**)(P + 0x34) != club) { if (*(void**)(P + 0x34)) left++; else if (g_doy >= 175 && g_doy < 274) keep[w++] = r->pid[i]; } }   /* a man without a deal in summer may come back: he counts when he has signed elsewhere */
    if (day - r->day > 60) { r->gone = 0; } if (left) { if (!r->gone) r->day = day; r->gone += left; }
    memcpy(r->pid, keep, w * sizeof(int)); r->n = w; for (int i = 0; i < 75 && r->n < 24; i++) { unsigned char* P = *(unsigned char**)(club + 0xAC + 4 * i); if (gl_reg(P, club) && gl_years(P) >= 1.5) r->pid[r->n++] = *(int*)(P + 8); }
    if (r->gone < 3 || day - r->hit < 200 || r->n < 4 || !rl_affects()) return; r->hit = day; int k = 0;
    for (int i = 0; i < r->n; i++) { unsigned char *P = find_by_id(9, r->pid[i]), *pd = P ? *(unsigned char**)(P + 0x24) : 0; int id = r->pid[i]; if (!pd || *(unsigned char**)(P + 0x34) != club || !readable(pd, 0x60) || id <= 0 || id >= RL_P || (g_rl_cool[id] && (short)(day - g_rl_cool[id]) >= 0 && (short)(day - g_rl_cool[id]) < RL_FOLD)) continue; int v = (signed char)pd[0x1B]; if (v < 6 || v > 20) continue; pd[0x1B] = (unsigned char)(v - 1); g_rl_cool[id] = (short)day; k++; }
    if (g_log) fprintf(g_log, "GLUEROOM y=%d d=%d club=%d %d long-time regulars gone within %d days, morale -1 for %d\n", *(unsigned short*)(VA(0xFDA046) + 2), g_doy, cid, r->gone, day - r->day, k);
    if (k && club_human(club)) for (int i = 0; i < 30; i++) { unsigned char* m = ev_human(i); if (!m || *(unsigned char**)(m + 0x34) != club) continue; char b[200]; snprintf(b, sizeof b, "The room is quieter these days. %d men who had been here for years have left in a short time, and the others miss them.", r->gone); ev_send(m, "Dressing Room", b); } r->gone = 0; }
void glue_daily(void) { static int done = -1; int day; if (!g_gl_break || !g_rl_on || g_load_pending || !role_date(&day)) return; if (g_gl_rgen != g_fz_gen) { g_gl_rgen = g_fz_gen; memset(g_gl_r, 0, sizeof g_gl_r); done = -1; } if (done == day) return; done = day; int n = 0; unsigned char** v = tbl_vec(6, &n); for (int i = day % 7; v && i < n; i += 7) if (rl_room_ok(v[i])) gl_room(v[i], day); }
static void glue_install(void) { g_gl_on = GetPrivateProfileIntA("office", "keep_together", 1, g_ini) != 0; g_gl_time = GetPrivateProfileIntA("relations", "time_together", 1, g_ini) != 0; g_gl_break = GetPrivateProfileIntA("relations", "break_up", 1, g_ini) != 0; logf_("good teams stay together: %d%d%d", g_gl_on, g_gl_time, g_gl_break); }

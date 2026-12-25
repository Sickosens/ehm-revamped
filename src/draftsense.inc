/* ---- draftsense.inc: what a club can really know about a prospect (out/DRAFTSENSE_MAP.md) ----
   Everybody sees his season: points, average rating, ice time, for his league, his age, his team. Everybody sees how good he is now. How good he may become is only known as far as he has been watched: strong leagues, many games,
   the big tournaments, a name, and a club with good scouts. The rest of the picture is what men who play like that usually turn into. So a boy nobody has seen is not taken early for a potential nobody can know, and a man who
   sits or plays badly falls; steals and busts stay, because what usually happens is not what always happens. Nobody's ability or potential is touched.   [draft] sense=1 (0 = as before) */
static int prospect_mult_x1000(unsigned char* P); static int dra_stage(void); static double dra_age(unsigned char* P); double intl_seen(int pid);
#define DSN_C 16384
static unsigned char g_dsn_mg[DSN_C]; static struct { float gp, pts; } g_dsn_cl[DSN_C]; static float g_dsn_lg[DRA_L][4];   /* most games of a man of the club; points of its skaters; league: games, points, skaters, of them up to 19 */
static double dsn_f(double age) { static const double F[] = { 1, 1, 1, .8, .55, .3, .1, 0 }; double a = dra_c(age - 17, 0, 6.999); int i = (int)a; return F[i] + (F[i + 1] - F[i]) * (a - i); }
static int dsn_club(unsigned char* P) { unsigned char* c = *(unsigned char**)(P + 0x34); int i = c && readable(c, 0x34) ? *(int*)(c + 8) : -1; return i >= 0 && i < DSN_C ? i : -1; }
static void dsn_clear(void) { memset(g_dsn_mg, 0, sizeof g_dsn_mg); memset(g_dsn_cl, 0, sizeof g_dsn_cl); memset(g_dsn_lg, 0, sizeof g_dsn_lg); }
static void dsn_add(unsigned char* P, int l, int g, int gp, double pts, int band) { int c = dsn_club(P); if (c < 0) return; if (gp > g_dsn_mg[c]) g_dsn_mg[c] = (unsigned char)gp; if (!g) return; g_dsn_cl[c].gp += gp; g_dsn_cl[c].pts += (float)(pts * gp); float* L = g_dsn_lg[l]; L[0] += gp; L[1] += (float)(pts * gp); L[2]++; L[3] += band <= 2; }
/* the league as a school: log units against the CHL, from what 18-year-olds of a league are worth on average (a season of all leagues on the engine) */
static double dsn_lf(int uid) { return uid == 11117 || uid == 11108 ? .10 : league_factor(uid); }   /* the U20 leagues of Switzerland and Germany are not on the list of factors */
static double dsn_league(double lf) { return .06 * dra_c(log(lf / .29), -.9, 1) - (lf < .095 ? .12 + (.095 - lf) * 1.5 : 0); }
/* a boy among men (or in college among men of 22): measured against what such boys do there, not against the men */
static int dsn_men(int l, int band) { float* L = g_dsn_lg[l]; return band <= 2 && L[2] >= 12 && L[3] < .3f * L[2]; }
/* his season in log units */
static double dsn_season(unsigned char* P, int l, int g, int band, int gp, double pts, double rat, double toi, const dra_cell* c0, const dra_acc* e, double lf) { dra_cell c = *c0; int k = dsn_club(P), men = dsn_men(l, band), mg = k >= 0 ? g_dsn_mg[k] : 0; double w = gp / (gp + (g ? 12.0 : 8.0)), x;
    if (g && gp) { if (men) { c.mp *= .74; if (c.sp > .8 * c.mp) c.sp = .8 * c.mp; if (c.sp < .10) c.sp = .10; } float* L = g_dsn_lg[l];   /* a good team lifts everybody's points, a bad one costs him some */ if (k >= 0 && g_dsn_cl[k].gp > 100 && L[0] > 500 && L[1] > 0) pts /= dra_c(1 + .5 * (g_dsn_cl[k].pts / g_dsn_cl[k].gp / (L[1] / L[0]) - 1), .8, 1.25); }
    double zp = gp && c.sp > 0 ? dra_c((pts - c.mp) / c.sp, -2.5, 3) : 0, zr = gp && c.sr > 0 && rat > 3 ? dra_c((rat - c.mr) / c.sr, -2.5, 3) : 0, zt = 0; if (gp && g && toi > 2 && e->n >= 12) { double m = e->t / e->n, v = e->tt / e->n - m * m; if (men) m *= .8; zt = v > .5 ? dra_c((toi - m) / sqrt(v), -2, 2) : 0; }
    double z = g == 2 ? .54 * zp + .36 * zr + .16 * zt : g == 1 ? .42 * zp + .44 * zr + .22 * zt : .55 * zp + .45 * zr; x = .22 * z * w + dsn_league(lf) * (lf > .29 ? .4 + .6 * w : 1);
    /* the men who hardly played: nobody can point at anything */ double out = 1; if (mg >= 20) { double s = gp / ((!g ? .40 : lf >= .095 && lf < .15 ? .50 : .72) * mg);   /* boys of the European U20 leagues also dress for the men and the national teams */ out = s < 1 ? 1 - s : 0; } else if (gp >= 10) out = 0; return x - (men ? .10 : .22) * out; }
/* passed over: 32 clubs have watched him for a year or two and said no. One draftee in seven is such a man, one in 25 in the first two rounds; the game took 40 to 70 in 100. Not for a man who has been drafted */
static double dsn_over(unsigned char* P, double age) { if (age < 19) return 0; int id = *(int*)(P + 8); unsigned char* t = *(unsigned char**)VA(0xFA25B4); if (t && id >= 0 && readable(t + id * 48, 48) && *(short*)(t + id * 48 + 8) > 1900) return 0; return age < 20 ? .19 : age < 21 ? .27 : .31; }
/* how well the hockey world knows him, 0..1; eye 0..1.4 = the judge */
static double dsn_know(unsigned char* P, unsigned char* pd, double age, double lf, double eye) { unsigned char* b = dra_now(pd); int gp = b ? b[0] : 0; double k = lf >= .16 ? .97 : lf >= .095 ? .94 : lf >= .08 ? .58 : .40; k *= .6 + .4 * gp / (gp + 12.0); k += .12 * dra_c((*(short*)(pd + 0x12) - 3500) / 3000.0, 0, 1) + 1.3 * (1 - intl_seen(*(int*)(P + 8))) - (age < 19.5 ? dra_stage() == 0 ? .14 : dra_stage() == 1 ? .06 : 0 : 0) + .24 * (eye - .5);
    k = dra_c(k, .15, .97); if (g_dra_pct2 < 100) k += (1 - k) * (1 - g_dra_pct2 / 100.0); return k + (1 - k) * dra_known() * .9; }
/* what a man with this ability, age, league and season usually becomes (3,300 men of 18 and 19 of the owner's database after a season; left over: 20 points) */
static double dsn_usual(int ca, double age, double x, double lf) { double o = 6 * dra_c(log(lf / .22) / .45, -1.2, 1); return dra_c(97 + 1.2 * (ca - 70) - 3.5 * (age - 18.5) + 13 * x + o, ca + 4, 190); }
static double dsn_seen(unsigned char* P, unsigned char* pd, int ca, double pa, double age, double eye) { int uid = 0; if (dra_comp(P, &uid) < 0) uid = 0; double lf = dsn_lf(uid), f = dsn_f(age), k = 1 - f * (1 - dsn_know(P, pd, age, lf, eye)); double u = dsn_usual(ca, age, log(prospect_mult_x1000(P) / 1000.0), lf); return u + k * (pa - u); }
/* E */
/* when a club goes for a goalie: hardly in round 1, then each when it suits it. With the same number for all of them they all waited together, and once the engine lets a need beat the best man (round 4) half a round went to goalies
   (June 2032: 0, 0, 0, 15, 2, 1, 5). Some clubs of a year want one early, some hardly at all */
/* what a club has done in this draft: the engine's need word does not change with its picks, so one club took five goalies in June 2032. A goalie who was first on its board and is its property now was taken */
#ifndef DSN_HAS
static int dsn_has(unsigned char* P, int club) { int c = *(int*)VA(0xF7FA1C); typedef unsigned char* (__fastcall *r_fn)(void*, void*, void*, int); unsigned char* o = c >= 0 ? ((r_fn)VA(0x743730))(VA(0xFD9F00), 0, P, c) : 0; return o && readable(o, 12) && *(int*)(o + 8) == club; }
#endif
static struct { int gen, year, club, rd, have, n; int v[2]; unsigned char* top[2]; struct { int club; unsigned char* P; } got[96]; } g_dsn_d;
static void dsn_series(int club, int rd) { typeof(g_dsn_d)* d = &g_dsn_d; if (d->gen != g_sf_gen || d->year != g_season_year) { memset(d, 0, sizeof *d); d->gen = g_sf_gen; d->year = g_season_year; } if (d->club == club && d->rd == rd) return;
    for (int k = 0; k < 2; k++) { unsigned char* P = d->top[k]; if (!P || (k && P == d->top[0]) || !readable(P, 0x80)) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); int old = 0; for (int i = 0; i < d->n; i++) old |= d->got[i].P == P && d->got[i].club == d->club; if (!old && pd && readable(pd, 0x30) && dra_group(pd) == 0 && d->n < 96) { d->got[d->n].club = d->club; d->got[d->n++].P = P; } }
    d->club = club; d->rd = rd; d->top[0] = d->top[1] = 0; d->have = 0; for (int i = 0; i < d->n; i++) if (d->got[i].club == club && readable(d->got[i].P, 0x80) && dsn_has(d->got[i].P, club)) d->have++; }
static void dsn_top(unsigned char* P, int N, int S) { typeof(g_dsn_d)* d = &g_dsn_d; if (!d->top[0] || N > d->v[0]) { d->top[0] = P; d->v[0] = N; } if (!d->top[1] || S > d->v[1]) { d->top[1] = P; d->v[1] = S; } }
static double dsn_goalie(unsigned char* club, int rd) { static const double B[8] = { 0, .80, .91, 1.00, .98, .98, 1.05, 1.10 }; int id = club && readable(club, 12) ? *(int*)(club + 8) : 0; double e = eye_err(id, g_season_year, 7411); dsn_series(id, rd); int h = g_dsn_d.have; return B[rd > 7 ? 7 : rd] * (1 + .30 * e) * (h == 0 ? 1 : h == 1 ? .88 : h == 2 ? .74 : .5); }

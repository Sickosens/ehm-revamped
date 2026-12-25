/* What an NHL contract looks like (out/CONTRACT_REALITY.md, 394 real deals of 2025 and 2026; out/contract_cal/calibrate.py fits the numbers).
   Pay: share of the cap from position, ability and standing, production, age, and for young players the ceiling. Under the middle class pay drops quickly to the minimum.
   Term: a draw from the real terms given to players of that age and pay, moved by the GM, the bidding and the date.
   One deal: short deals of restricted players are bridges (cheaper), long ones buy free-agent years (dearer); every player, club and summer differs a little.
   The value itself (cm_share) has no luck in it: waivers, trades and the front office read it. Only an offer gets the spread. [free_agency] contract_model=1 */
static int g_cm_on = 1; static int g_fz_gen;
static int g_mo_on; int mo_shape(unsigned char* c, int S, int i0, int want); int mo_years(unsigned char* P, unsigned char* club, double share, int age, int y, int own); int mo_clamp(unsigned char* P, unsigned char* club, unsigned char* c, int lift, int own, double share, int age, int cap, int mn, double dm, int i0, double aav);   /* money.inc */
static int ro_group(unsigned char* pd); static int ev_free(unsigned char* P);
/* begin cm_math (plain arithmetic, tested by out/contract_cal/cm_test.c) */
#define CM_KNEE 4.0
#define CM_BASE 0.9
#define CM_MIN 0.817
/* percent of the cap. g = 0 goalie, 1 defence, 2 forward; x = ability on the CA scale; up = potential above ability (25 and younger) */
static double cm_share(int g, double x, double up, int age, int rfa, double pm) {
    static const double LV[3] = { 3.693, 4.221, 4.791 }, T[3] = { 60.0, 38.4, 32.4 }, E[3] = { 0, 1.156, 0.846 }; if (g < 0 || g > 2) g = 2;
    if (up < 0) up = 0; if (up > 20) up = 20; if (pm < 0.7) pm = 0.7; if (pm > 1.45) pm = 1.45;
    double s = LV[g] * exp((x + 0.168 * up - 150.0) / T[g]) * pow(pm, E[g]); int a = age > 35 ? 35 : age; if (a > 30) s *= exp(-0.037 * (a - 30)); if (age > 35) s *= exp(-0.078 * (age - 35)); if (rfa) s *= 0.932;
    if (s > 10.0) s = 10.0 + 7.5 * (1.0 - exp(-(s - 10.0) / 7.5));                                                     /* 17.5% is the ceiling: Makar 18.0, Carlsson 17.3, Kaprizov 16.4 */
    if (s < CM_KNEE) { double k = (s - CM_BASE) / (CM_KNEE - CM_BASE); s = CM_MIN + (CM_KNEE - CM_MIN) * (k > 0 ? pow(k, 3.37) : 0); } return s; }
/* The same value read from two sides. cm_raw: what his ability is worth, before the middle class drops to the minimum. cm_points: what real clubs paid for these points (fit on 217 forwards and 100 defencemen of
   CONTRACT_REALITY.csv: F 4.49 x (points a game + 0.48)^2.14, D 11.3 x (points a game + 0.16)^1.30, 11.5% and 9.2% less for every year past 31; young men a little more). 177 real deals whose player is in the
   database miss by 0.49 (log) with the ability alone and by 0.42 with 55% points for forwards, 0.60 and 0.56 with 50% for defence. The game scores like the NHL: its 5th, 20th, 60th and 100th forward have 101, 85, 65 and 55 points, real ones 103, 84, 65 and 52 */
static double cm_raw(int g, double x, double up, int age, int rfa) { static const double LV[3] = { 3.693, 4.221, 4.791 }, T[3] = { 60.0, 38.4, 32.4 }; if (g < 0 || g > 2) g = 2; if (up < 0) up = 0; if (up > 20) up = 20; double s = LV[g] * exp((x + 0.168 * up - 150.0) / T[g]); int a = age > 35 ? 35 : age; if (a > 30) s *= exp(-0.037 * (a - 30)); if (age > 35) s *= exp(-0.078 * (age - 35)); if (rfa) s *= age >= 25 ? 0.98 : 0.932; if (x > 175) s *= 1 + 0.12 * (x > 187 ? 1 : (x - 175) / 12); return s; }   /* the very best are one of a kind */
static double cm_points(int g, double p, int age) { double s = g == 1 ? 11.3 * pow(p + 0.16, 1.30) : 4.49 * pow(p + 0.48, 2.14); if (age > 31) s *= exp((g == 1 ? -0.092 : -0.115) * (age - 31)); return s * (age <= 22 ? 1.25 : age <= 24 ? 0.98 : age <= 26 ? 1.18 : 1.0); }
/* a goalie: games and saves (34 deals; a weak fit, so it counts little) */
static double cm_saves(double gp, double sv, int age) { double d = (sv - 0.900) * 100; if (d > 2) d = 2; if (d < -2) d = -2; if (gp > 60) gp = 60; if (gp < 10) gp = 10; double s = 3.8 * pow(gp / 50.0, 0.5) * exp(0.28 * d); if (age > 33) s *= exp(-0.04 * (age - 33)); return s; }
/* how much the points count: k = how well his seasons are known, 0..1 */
static double cm_mix(int g, double x, double a, double b, double k, double mn) { static const double W[3] = { 0.35, 0.50, 0.55 }; double w = W[g] * k; if (x > 172) w *= x >= 187 ? 0.55 : 1 - 0.45 * (x - 172) / 15;   /* a star is a star in a poor year too */ { double t = (a - mn) / 1.5; w *= t >= 1 ? 1 : 0.4 + 0.6 * (t > 0 ? t : 0); }   /* the public lists hold few fourth-line deals, so the points curve is too high there */ return b > 0 && a > 0 ? exp((1 - w) * log(a) + w * log(b)) : a; }
/* the ceiling and the drop below the middle class; mn = the minimum salary in percent of this year's cap */
static double cm_finish(double s, double mn) { if (s > 10.0) s = 10.0 + 7.5 * (1.0 - exp(-(s - 10.0) / 7.5)); if (s < CM_KNEE) { double k = (s - CM_BASE) / (CM_KNEE - CM_BASE); s = mn + (CM_KNEE - mn) * (k > 0 ? pow(k, 3.0) : 0); } return s < mn ? mn : s; }
/* years, 1..7. u = 0..1, the player's place in the real terms for his age and pay (percent of deals with 1, 2, ... 7+ years) */
static int cm_term(double share, int age, double u) {
    static const unsigned char Q[6][5][7] = {
        { {25,60,15,0,0,0,0}, {20,60,15,5,0,0,0}, {5,25,40,10,8,6,6}, {0,8,14,10,22,16,30}, {0,6,4,6,28,24,32} },      /* to 23 */
        { {60,28,12,0,0,0,0}, {40,50,6,4,0,0,0}, {18,28,27,15,9,2,1}, {7,9,22,18,12,15,17}, {0,3,5,19,9,24,40} },      /* 24-26 */
        { {70,28,2,0,0,0,0}, {42,35,13,5,5,0,0}, {8,33,15,18,10,7,9}, {14,6,6,14,24,14,22}, {4,5,5,4,8,12,62} },       /* 27-30 */
        { {82,18,0,0,0,0,0}, {20,58,13,4,2,3,0}, {13,22,26,20,12,7,0}, {4,34,24,17,18,3,0}, {0,15,40,25,12,8,0} },     /* 31-33 */
        { {85,15,0,0,0,0,0}, {48,36,10,2,4,0,0}, {24,37,35,4,0,0,0}, {6,36,24,26,4,4,0}, {10,60,25,5,0,0,0} },         /* 34-35 */
        { {98,2,0,0,0,0,0}, {82,14,2,0,0,2,0}, {68,18,14,0,0,0,0}, {40,30,25,0,0,5,0}, {20,65,15,0,0,0,0} } };          /* 36+ */
    if (age >= 39) return 1; int r = age <= 23 ? 0 : age <= 26 ? 1 : age <= 30 ? 2 : age <= 33 ? 3 : age <= 35 ? 4 : 5, b = share < 1.1 ? 0 : share < 2.5 ? 1 : share < 4.5 ? 2 : share < 7.0 ? 3 : 4;
    if (u < 0) u = 0; if (u > 0.999) u = 0.999; double s = 0; for (int i = 0; i < 7; i++) { s += Q[r][b][i]; if (u * 100.0 < s) return i + 1; } return 7; }
/* what the length does to the yearly pay: about half of the gap seen in the real deals, the other half is who gets long deals */
static double cm_term_pay(double share, int age, int rfa, int years) {
    if (rfa) return years <= 3 ? (share < 2.0 ? 1.0 : age <= 24 ? 0.92 : 0.90) : years >= 5 ? 1.12 : 1.0;                /* real men of 23 and 24: one to three years 1.05 of what their points are worth (30 deals), five and more 1.15 (12 deals) */
    if (share < 1.5) return 1.0; if (age >= 31) return years >= 3 ? 1.08 : 1.0; return years == 1 ? 0.86 : years == 2 ? 0.92 : 1.08; }
/* free agents who wait: 14 days after July 1 the money is going, by late August it is gone (Tolvanen 1.5M, Kreider 2.15M, Tarasenko 2.69M) */
static double cm_late(double share, int days) { if (days < 14) return 1.0; double k = days >= 50 ? 0.62 : 0.85 - 0.23 * (days - 14) / 36.0; if (share > 6.0) { double w = (share - 6.0) / 4.0; if (w > 1) w = 1; k += (0.92 - k) * w; } return k; }
/* end cm_math */
static double cm_ability(unsigned char* pd) { int ca = *(short*)(pd + 0xC), rep = *(short*)(pd + 0x12); return rep > 0 ? (2 * ca + 90 + rep / 100.0) / 3.0 : ca; }
static int g_pm_free;   /* 1 while overpay.inc measures the league as it was priced before */
double op_pay(unsigned char* P, unsigned char* pd, int age, double sh); double op_factor(unsigned char* P);   /* overpay.inc: what the clubs have seen of him; 1 = nothing to say */
/* overpay.inc */ double op_known(unsigned char* P), op_norm(void); int op_book(unsigned char* P, double* p, double* k); static void fin_schedule(int S, int* cap, int* floor_, int* mn, int* elc);
static int g_pv_on = 1;   /* [free_agency] pay_by_points */ static int g_cm_bare;   /* 1 while overpay.inc adds up the league */
static double cm_least(void) { static int S = -1; static double v; if (S != g_season_year) { int cap, flo, mn, elc; S = g_season_year; fin_schedule(S < 2026 ? 2026 : S, &cap, &flo, &mn, &elc); v = 100.0 * mn / cap; } return v; }
/* a, b = the two readings, k = how much is known, f = few games or hurt; for the log */
static double cm_value2(unsigned char* P, unsigned char* pd, double* o) { int g = ro_group(pd), age = person_age(P); if (g < 0 || g > 2) g = 2; double a = cm_raw(g, cm_ability(pd), age <= 25 ? *(short*)(pd + 14) - *(short*)(pd + 0xC) : 0, age, age < 27), p = 0, k = 0, b = 0;
    if (op_book(P, &p, &k)) b = g ? cm_points(g, p, age) : p; double f = op_known(P), mn = cm_least(), s; a = cm_finish(a, mn); if (b > 12) b = 12 + 6 * (1 - exp(-(b - 12) / 6)); if (b > 0 && b < mn) b = mn; s = cm_mix(g, cm_ability(pd), a, b, k, mn); s = mn + (s - mn) * f; if (!g_cm_bare) { double n = op_norm(); if (s > 9 && n != 1) { double t = (s - 9) / 4; n = 1 + (n - 1) * (t > 1 ? 0 : 1 - t); } s = mn + (s - mn) * n; } if (o) { o[0] = a; o[1] = b; o[2] = p; o[3] = k; o[4] = f; } return s < mn ? mn : s; }
static double cm_value_share(unsigned char* P) { if (g_pv_on) { unsigned char* pq = *(unsigned char**)(P + 0x24); return pq && readable(pq, 0x60) ? cm_value2(P, pq, 0) : cm_least(); } unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60)) return CM_MIN; int age = person_age(P);
    double pm_ = prod_mult_x1000(P) / 1000.0; if (!g_pm_free && age >= 34 && pm_ > 1.15 && cm_ability(pd) < 175) pm_ = 1.15;   /* nobody pays a man of 34 and more for a hot year as if it came again */ if (!g_pm_free) { double x_ = (cm_ability(pd) - 135) / 25.0, y_ = (cm_ability(pd) - 165) / 15.0, t_; x_ = x_ < 0 ? 0 : x_ > 1 ? 1 : x_; y_ = y_ < 0 ? 0 : y_ > 1 ? 1 : y_; t_ = ro_group(pd) == 1 ? 1.10 + 0.10 * x_ + 0.25 * y_ : 1.25 + 0.10 * x_ + 0.10 * y_; if (pm_ > t_) pm_ = t_; }   /* a depth man with a good half season is still one: Matinpalo, CA 133, came out at 5.5M; real ones got 1.2 to 1.75M */
    double sh_ = cm_share(ro_group(pd), cm_ability(pd), age <= 25 ? *(short*)(pd + 14) - *(short*)(pd + 0xC) : 0, age, age < 27, pm_) * op_factor(P); if (!g_pm_free && age >= 32 && sh_ > 5.5 && cm_ability(pd) < 180) { sh_ = 5.5 + (sh_ - 5.5) * 0.65; if (sh_ > 7.6) sh_ = 7.6 + (sh_ - 7.6) * 0.7; }   /* real top deals at 32 and older: Panarin 10.6%, Carlson 8.2%, Trouba and Stone 7.9% */ if (!g_pm_free) sh_ = op_pay(P, pd, age, sh_); return sh_ < CM_MIN ? CM_MIN : sh_; }
/* who is left on the market, by job: goalies, left / right defence, forwards; counted every third day of the summer */
static int cm_job(unsigned char* pd) { int g = ro_group(pd); return g == 0 ? 0 : g == 2 ? 3 : pd[0x21] > pd[0x20] ? 2 : 1; }
static double cm_scarce(unsigned char* P, int days) { static int day = -1000, gen = -1, n[4], tot; static const double DEM[4] = { 0.10, 0.15, 0.15, 0.60 }; unsigned char* pd = *(unsigned char**)(P + 0x24); if (days < 0 || days > 60 || !pd || !readable(pd, 0x60)) return 1.0;
    if (gen != g_fz_gen || g_day_seq < day || g_day_seq - day >= 3) { gen = g_fz_gen; day = g_day_seq; memset(n, 0, sizeof n); tot = 0; int m = 0; unsigned char** v = tbl_vec(9, &m); for (int i = 0; v && i < m; i++) { unsigned char* Q = v[i]; if (!Q || !readable(Q, 0x80) || Q[0x77] != 0xB) continue;
            unsigned char* qd = *(unsigned char**)(Q + 0x24); if (!qd || !readable(qd, 0x60) || cm_ability(qd) < 136 || !ev_free(Q)) continue; n[cm_job(qd)]++; tot++; }
        if (g_log) fprintf(g_log, "CMSUPPLY day=%d goalies=%d leftD=%d rightD=%d forwards=%d\n", days, n[0], n[1], n[2], n[3]); }
    if (tot < 8) return 1.0; int j = cm_job(pd); double k = log((n[j] + 1.0) / (tot * DEM[j] + 1.0)) / 0.693; if (k > 1) k = 1; if (k < -1) k = -1; return 1.0 - 0.08 * k; }
static double cm_u(unsigned a, unsigned b, unsigned c) { return (hash3(a, b, c) & 4095) / 4095.0; }
static int cm_days(void) { unsigned char* d = VA(0xFDA046); int doy = *(unsigned short*)d, j1 = 181 + (d[4] ? 1 : 0); return doy >= j1 ? doy - j1 : doy + 184; }   /* days since July 1 */
/* the years this club puts on the table. The same answer all summer, so an offer can pass here twice */
static int cm_years(unsigned char* P, unsigned char* club, plan_t* pl, double share, int age, int own) { int pid = *(int*)(P + 8), days = cm_days(); double u = 0.6 * cm_u(pid, lk(), 401) + 0.4 * cm_u(pid, *(int*)(club + 8), 409 + lk());
    u = u < 0.5 ? 0.5 - 0.5 * pow(1 - 2 * u, 0.72) : 0.5 + 0.5 * pow(2 * u - 1, 0.72);   /* a mix of two draws bunches in the middle: spread it again */
    if (pl) { u += 0.10 * (pl->risk - 0.5); if (age >= 30) u += pl->window > 0.3 ? 0.05 : pl->window < -0.3 ? -0.15 : 0; else if (age <= 25 && pl->window < -0.3) u += 0.06; }
    if (!own && days >= 14) u *= days >= 50 ? 0.35 : 0.65; u += 0.08 * ag_c(P, AG_TERM); int y = cm_term(share, age, u), mx = own ? 7 : 6; if (age >= 27 && mx > 5 && (g_pv_on ? op_known(P) : op_factor(P)) < 0.92) mx = 5; if (age >= 32 && share >= 7 && mx > 4) mx = 4; if (age >= 31 && share >= 3 && mx > 37 - age) mx = age >= 35 ? 2 : 37 - age;   /* past 37 only small money gets years */   /* nobody gives six years to a man he has seen for one */ if (age >= 34 && age < 39 && mx > 39 - age) mx = 39 - age;   /* nor a deal that ends past 39: the table holds one old 6-year deal at 36 */ return y > mx ? mx : y; }
/* everything that makes this deal differ from the value: length, agent, the club's read, the GM, home, the date, the choice left on the market, a brother there (a third of what he is worth to him) */
double rl_kinpull(unsigned char* P, unsigned char* club, int since);   /* relations.inc */
static double cm_deal(unsigned char* P, unsigned char* club, plan_t* pl, double share, int age, int years, int own) { int pid = *(int*)(P + 8), days = cm_days(); double m = cm_term_pay(share, age, age < 27, years);
    { double e = 0.20 * eye_err(pid, lk(), 211) + (0.05 + 0.10 * (pl ? 1 - pl->eye_a : 0.5)) * eye_err(*(int*)(club + 8), pid, lk()); m *= exp(e > 0.16 ? 0.16 : e < -0.16 ? -0.16 : e); }   /* both misses in the same direction gave 1.47 x worth to a 22-year-old */ if (pl) m *= 1 + 0.06 * (pl->risk - 0.5);
    m *= ag_ask(P, club); if (own) { double a = club_affinity(P, club); if (a > 0) m *= 1 - 0.008 * (a > 6 ? 6 : a); } else m *= cm_late(share, days) * cm_scarce(P, days); m *= 1 - 0.35 * rl_kinpull(P, club, 0); return m > 1.28 ? 1.28 : m; }
/* write the length into the offer. Line i (+0x10 + 4 * i) is season S + i - 1; the new years start at line i0 */
static void cm_shape(unsigned char* c, int S, int i0, int want) { if (g_mo_on && mo_shape(c, S, i0, want)) return; int st = S + i0 - 1, n = *(unsigned short*)(c + 0xD7) - st; if (n < 1 || n > 9 || n == want) return; int* w = (int*)(c + 0x10); int last = 0; for (int i = i0; i < i0 + n && i <= 10; i++) if (w[i] > 0) last = w[i]; if (last <= 0) return;
    if (i0 + want - 1 > 10) want = 11 - i0; for (int i = i0; i <= 10; i++) { if (i >= i0 + want) w[i] = 0; else if (w[i] <= 0) w[i] = last; } *(unsigned short*)(c + 0xD7) = (unsigned short)(st + want); }

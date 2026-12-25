/* v0.89 production-first draft (AI picks and the draft rankings). See DRAFT_HOOK_MAP.md.
   Each prospect's score from the engine (ability/potential as judged by the club's GM or the ranking scout) is multiplied by his production this
   season translated to an NHL-equivalent rate (NHLe-style league factors: pro leagues > NCAA D1 > CHL > USHL > lower junior), weighted by games played.
   Defencemen also get their average rating. Clamped 0.60..1.60, so production ranks first, then ability, then potential. [draft] production_pct. */
static int g_draft_pct = 100; static unsigned g_draft_n, g_rank_n;
static double league_factor(int uid) {   /* NHL-equivalence factors (approximate public NHLe values); UIDs as read from the game's database */
    switch (uid) { case 11000: return 1.00; case 11009: return 0.74; case 11003: return 0.58; case 11014: return 0.46; case 11001: return 0.45; case 11004: return 0.45;
        case 11011: return 0.43; case 11010: return 0.40; case 11091: return 0.38; case 11020: return 0.33; case 11015: return 0.30; case 11019: return 0.28;
        case 11029: case 11012: case 11021: case 11022: case 11023: case 11132: case 11133: return 0.40;
        case 11006: case 11007: return 0.30; case 11008: return 0.27; case 11005: return 0.25; case 11101: case 11102: return 0.25; case 11002: case 11097: return 0.22;
        case 11847: return 0.20; case 11027: case 11030: case 11031: case 11065: case 11118: return 0.20; case 11119: return 0.16;
        case 11526: case 11556: return 0.14; case 11462: return 0.13; case 11582: case 11758: case 11131: case 11114: return 0.10;
        case 11121: case 11123: return 0.08; case 11120: case 11124: case 11126: case 11284: case 11285: return 0.06;
        case 1152970: return 0.05; case 11528: case 11529: case 11532: case 11535: case 11540: case 11543: case 11555: case 1144894: return 0.03; }
    if (uid >= 11334 && uid <= 11348) return 0.05; return 0.07; }
/* ---- v1.57 what the hockey world thinks of a prospect ----
   His season: average rating and points a game (goalies: save percentage and goals against) against the men of his league, position group and age, the strength of the league on top, few games count less,
   last season a quarter. Then the birthday (the youngest of a class have more to come) and size and skating as scouts see them.
   His future: nobody sees the true potential. Everybody shares one misread of him (dra_miss), larger in October than in April, larger in small leagues, smaller for men everybody has watched; it fades until 24.
   A club with good judges sees part of the way through it, and every club, scout and GM still adds his own error (brain.inc, scouts.inc). So busts and late finds come from the same place as in life. [draft] hidden_pct */
static int g_dra_pct2 = 100, g_dsn_on = 1;
static unsigned char* av_db(int tab, int i);   /* advstats_ui.inc */
/*DRA_CORE*/
static double g_dra_sd = 30, g_dra_z = .18, g_dra_l = .26;
static double dra_c(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double dra_n(int pid, int born, int k) { double s = 0; for (int i = 0; i < 4; i++) s += ((hash3((unsigned)pid * 37u + 5u, (unsigned)born * 3u + 1u, (unsigned)(k * 8 + i) * 101u + 13u) & 0xFFFFF) + 0.5) / 1048576.0; return (s - 2.0) * 1.7320508; }   /* about normal, sd 1 */
/* points of potential off the truth. g 0 goalie 1 D 2 F; age on 15 September of the draft year; lf = strength of his league; rep = current reputation; stage 0 October 1 January 2 April and the draft */
static double dra_miss(int pid, int born, int g, double age, double lf, int rep, int stage) { static const double F[] = { 1, 1, .86, .72, .55, .38, .2, 0 }; double a = dra_c(age - 17, 0, 6.999); int i = (int)a; double f = F[i] + (F[i + 1] - F[i]) * (a - i); if (f <= 0) return 0;
    double sd = (g_dsn_on ? .8 : 1) * g_dra_sd * g_dra_pct2 / 100.0 * f * (g == 0 ? 1.25 : g == 1 ? 1.08 : 1) * (lf < .10 ? 1.2 : 1) * (1 - .35 * dra_c((rep - 3500) / 3000.0, 0, 1)); double e = sd * dra_n(pid, born, 1); if (stage < 2) e += sd * (stage ? .45 : .75) * dra_n(pid, born, 2 + stage); return e; }
typedef struct { double n, mp, sp, mr, sr; } dra_cell;
/* one season in log units, about -0.9 .. 0.9. pts = points a game (goalies: save percentage in points minus goals against a game), rat = average rating */
static double dra_season(int g, int gp, double pts, double rat, const dra_cell* c, double lf) { double zp = c->sp > 0 ? dra_c((pts - c->mp) / c->sp, -2.5, 3.5) : 0, zr = c->sr > 0 && rat > 3 ? dra_c((rat - c->mr) / c->sr, -2.5, 3.5) : 0, w = gp / (gp + (g ? 12.0 : 8.0)); double z = g == 2 ? .62 * zp + .38 * zr : g == 1 ? .42 * zp + .58 * zr : .55 * zp + .45 * zr;
    double l = g_dra_l * log((lf + .02) / .22); if (l > 0) l = (l > .2 ? .2 : l) * w;   /* v1.61: a strong league counts for a boy only as far as he plays in it. Before, a name on a KHL list was worth a third more with no games at all, and boys nobody has heard of went in the first round */
    return g_dra_z * z * w + l; }
/*DRA_CORE_END*/
/* ---- v1.61 the first classes of a career ---- The boys of 2027 are real, and so is what the world thinks of them. Two things say it: their numbers in the database, and ehm_modern_prospects.csv (person, birth year, rank, name: the
   mean of the public lists of December 2026, free to edit). It is only the starting OPINION: nobody's ability is touched, the season still moves everybody, the clubs still differ and err, and the list is worth less by June than in October.
   In the first draft the shared misread is about a third of the usual and the season weighs 60%; both are back to normal over two more drafts. Who is on no list, or was passed over twice in life, is not taken for a top pick just because of his number.
   [draft] first_class=1 (0 off) real_list_pct=100 (0..130) */
static int g_dra_first = 1, g_dra_list = 100, g_dra_ln = -1; static struct { int pid, num; short born, rank; char name[40]; } g_dra_r[160];
static double dra_known(void) { int y = g_season_year + 1; return !g_dra_first ? 0 : y == 2027 ? 1 : y == 2028 ? .6 : y == 2029 ? .3 : 0; }
static void name_ascii(unsigned char* P, char* out, int cap);
static void dra_list_read(void) { g_dra_ln = 0; char p[MAX_PATH + 40], l[200]; snprintf(p, sizeof p, "%s", g_ini); char* q = strrchr(p, '\\'); if (!q) q = strrchr(p, '/'); snprintf(q ? q + 1 : p, 32, "ehm_modern_prospects.csv"); FILE* f = fopen(p, "rb"); if (!f) { logf_("real draft list: no ehm_modern_prospects.csv"); return; }
    while (g_dra_ln < 160 && fgets(l, sizeof l, f)) { int a, b, c; char nm[40] = ""; if (l[0] == '#' || sscanf(l, "%d,%d,%d,%39[^\r\n]", &a, &b, &c, nm) < 3 || a <= 0 || b < 2006 || b > 2012 || c < 1 || c > 200) continue; g_dra_r[g_dra_ln].pid = g_dra_r[g_dra_ln].num = a; g_dra_r[g_dra_ln].born = (short)b; strcpy(g_dra_r[g_dra_ln].name, nm); g_dra_r[g_dra_ln++].rank = (short)c; } fclose(f); logf_("real draft list: %d prospects", g_dra_ln); }
/* the number of a boy is only his place in one version of the database: name and birth year decide, once after every load; the number of the list stays when nobody has that name */
static int g_fz_gen; static void dra_names(void) { static int gen = -1; if (gen == g_fz_gen || g_dra_ln <= 0) return; gen = g_fz_gen; int n = 0, moved = 0, there = 0; unsigned char** v = tbl_vec(9, &n); static unsigned char ok[160]; memset(ok, 0, sizeof ok); for (int k = 0; k < g_dra_ln; k++) g_dra_r[k].pid = g_dra_r[k].num;
    for (int i = 0; v && i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x80)) continue; int by = *(unsigned short*)(P + 0x52); if (by < 2006 || by > 2012 || P[0x77] != 0xB) continue; char nm[48]; nm[0] = 0;
        for (int k = 0; k < g_dra_ln; k++) if (!ok[k] && g_dra_r[k].born == by && g_dra_r[k].name[0]) { if (!nm[0]) name_ascii(P, nm, sizeof nm); if (!strcmp(nm, g_dra_r[k].name)) { ok[k] = 1; there++; if (g_dra_r[k].pid != *(int*)(P + 8)) moved++; g_dra_r[k].pid = *(int*)(P + 8); } } }
    logf_("real draft list: %d of %d prospects found by name, %d of them under another number", there, g_dra_ln, moved); }
/*DRA_LIST*/
static double dra_worth(double r) { static const double T[][2] = { { 1, 34500 }, { 2, 31400 }, { 3, 30600 }, { 5, 29500 }, { 8, 28500 }, { 12, 27700 }, { 16, 27200 }, { 24, 26500 }, { 32, 25900 }, { 48, 24900 }, { 64, 24000 }, { 90, 22800 } }; if (r <= 1) return T[0][1]; for (int i = 1; i < 12; i++) if (r <= T[i][0]) return T[i - 1][1] + (T[i][1] - T[i - 1][1]) * (r - T[i - 1][0]) / (T[i][0] - T[i - 1][0]); return T[11][1]; }   /* what the n-th best of that class is worth on the engine's own scale (133 x potential + 83 x ability - 1650) */
static double dra_opinion(int rank, double age, int ca, double pa, double b) { double v = 133 * pa + 83 * ca - 1650, w = v; if (rank > 0) w += b * (dra_worth(rank) - v); else { double t = dra_worth(age >= 19 ? 64 : 48); if (v > t) w = t + (1 - .67 * b) * (v - t); } return (w + 1650 - 83 * ca) / 133; }
/*DRA_LIST_END*/
static double dra_public(unsigned char* P, int ca, int pa) { if (!g_dra_first || g_dra_list <= 0 || g_season_year != 2026) return pa; if (g_dra_ln < 0) dra_list_read(); if (g_dra_ln < 20) return pa; dra_names(); int by = *(unsigned short*)(P + 0x52), bd = *(unsigned short*)(P + 0x50) % 400, pid = *(int*)(P + 8), rk = 0; double age = 2027 - by + (258 - bd) / 365.0; if (age < 18 || age >= 21) return pa;
    for (int i = 0; i < g_dra_ln; i++) if (g_dra_r[i].pid == pid && g_dra_r[i].born == by) { rk = g_dra_r[i].rank; break; } double b = (g_doy >= 181 ? .85 : g_doy < 90 ? .8 : .75) * g_dra_list / 100.0; return dra_opinion(rk, age, ca, pa, b > 1 ? 1 : b); }
#define DRA_L 4096
typedef struct { float n, p, pp, r, rr, t, tt; } dra_acc; static dra_acc g_dra_a[DRA_L][3][6]; static int g_dra_day = -1000, g_dra_gen = -1;   /* league, group, age band; band 5 = everybody */
static struct { int pid, day; float x; } g_dra_x[8192];
static int dra_group(unsigned char* pd) { if (pd[31] >= 15) return 0; int d = pd[32] > pd[33] ? pd[32] : pd[33], f = pd[34] > pd[35] ? pd[34] : pd[35]; if (pd[36] > f) f = pd[36]; return d > f ? 1 : 2; }
static int dra_band(int by) { int a = g_season_year - by; return a <= 16 ? 0 : a == 17 ? 1 : a == 18 ? 2 : a <= 20 ? 3 : 4; }
/* 74 bytes of a season: games +0, goals +1, goals against +2, assists +6, ratings +0x10, saves +0x32 */
static int dra_line(const unsigned char* b, int g, double* pts, double* rat) { int gp = b[0]; if (gp < 1) return 0; *rat = *(unsigned short*)(b + 0x10) / (double)gp; if (g) *pts = (b[1] + b[6]) / (double)gp; else { int ga = *(unsigned short*)(b + 2), sv = *(unsigned short*)(b + 0x32); if (sv + ga < 30) return 0; *pts = 100.0 * sv / (sv + ga) - (double)ga / gp; } return gp; }
/* 0x749500 reads the table of season records (PSM+0x30, 0x44 bytes a man, by pd+8) without any check. The filler men a new career adds at the end of the people table have no row after a save is loaded: crash of 23 Dec 01:57 (real cure: tables.inc, the four load sites). This test is the second guard */
unsigned char* psm_season(unsigned char* pd) { unsigned char* psm = *(unsigned char**)VA(0xFA257C); if (!pd || !readable(pd, 12) || !psm || !readable(psm, 0x34)) return 0; int id = *(int*)(pd + 8), n = 0; unsigned char *t = *(unsigned char**)(psm + 0x30), *rec = *(unsigned char**)(psm + 4);   /* the number of men who have an entry: the engine's own test (0x749E7A). Behind it lies other memory, and readable() alone lets that pass */ if (!tbl_vec(9, &n) || id < 0 || id >= n - 0x947 || !t || !rec || !readable(t + id * 0x44, 0x44)) return 0;
    int k = *(int*)(t + id * 0x44 + 0xC); if (k < 0 || k > 8000000) return 0; unsigned char* b = rec + k * 0x4A; return readable(b, 0x4A) ? b : 0; }
static unsigned char* dra_now(unsigned char* pd) { return psm_season(pd); }
static int dra_comp(unsigned char* P, int* uid) { unsigned char* c = *(unsigned char**)(P + 0x34); if (!c || !readable(c, 0x34)) return -1; unsigned char* k = *(unsigned char**)(c + 0x30); if (!k || !readable(k, 0x10)) return -1; *uid = *(int*)(k + 0xC); int i = *(int*)(k + 8); return i >= 0 && i < DRA_L ? i : -1; }
#include "draftsense.inc"
static void dra_scan(void) { int n = 0, uid, seen = 0; unsigned char** v = tbl_vec(9, &n); g_dra_day = g_day_seq; g_dra_gen = g_sf_gen; memset(g_dra_a, 0, sizeof g_dra_a); memset(g_dra_x, 0, sizeof g_dra_x); dsn_clear();
    for (int i = 0; v && i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x80) || P[0x77] != 0xB) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) continue; int l = dra_comp(P, &uid); if (l < 0) continue; unsigned char* b = dra_now(pd); double p, r; int g = dra_group(pd); if (!b || b[0] < 6 || dra_line(b, g, &p, &r) < 6 || r < 3 || r > 10) continue; seen++;
        int bn = dra_band(*(unsigned short*)(P + 0x52)); double tm = *(unsigned short*)(b + 0x1A) / (double)b[0]; dsn_add(P, l, g, b[0], p, bn); for (int q = 0; q < 2; q++) { dra_acc* a = &g_dra_a[l][g][q ? 5 : bn]; a->n++; a->p += (float)p; a->pp += (float)(p * p); a->r += (float)r; a->rr += (float)(r * r); a->t += (float)tm; a->tt += (float)(tm * tm); } }
    if (g_log) fprintf(g_log, "DRAFTSCAN season=%d day=%d players with a season=%d\n", g_season_year, g_doy, seen); }
static void dra_board(int club, int rd, unsigned char* P, const int* v, int seen);
static void dra_ready(void) { if (g_dra_gen != g_sf_gen || g_day_seq < g_dra_day || g_day_seq - g_dra_day >= 7) dra_scan(); }
/* mean and spread of his age group, pulled towards the whole league when it is small. 0 = nothing to compare with */
static int dra_cellof(int l, int g, int band, dra_cell* c) { static const double SP[3] = { 1.4, .20, .32 }; const dra_acc *a = &g_dra_a[l][g][band], *e = &g_dra_a[l][g][5]; if (e->n < 6) return 0; double k = 10, mp = e->p / e->n, mr = e->r / e->n, vp = e->pp / e->n - mp * mp, vr = e->rr / e->n - mr * mr;
    if (a->n > 0) { double w = a->n / (a->n + k), ap = a->p / a->n, ar = a->r / a->n, wp = a->pp / a->n - ap * ap, wr = a->rr / a->n - ar * ar; mp += w * (ap - mp); mr += w * (ar - mr); vp += w * (wp - vp); vr += w * (wr - vr); }
    c->n = e->n; c->mp = mp; c->mr = mr; c->sp = dra_c(sqrt(vp > 0 ? vp : 0), .5 * SP[g], 3 * SP[g]); c->sr = dra_c(sqrt(vr > 0 ? vr : 0), .12, .8); return 1; }
double intl_event(unsigned char* P, double lf), intl_seen(int pid);   /* intlev.inc: U18 Worlds, Hlinka Gretzky Cup, U20 Worlds of this season */
static double scouts_shape(unsigned char* P);   /* scouts.inc: size and skating, about -.06 .. .06 */
static double dra_age(unsigned char* P) { return g_season_year + 1 - *(unsigned short*)(P + 0x52) + (258 - *(unsigned short*)(P + 0x50) % 400) / 365.0; }   /* on 15 September after this season */
/* last season from the career list: the league with most games */
static void dra_try(unsigned char* P, int g, int c, const unsigned char* e, int* bg, int* ok, double* x) { if (e[0] <= *bg) return; unsigned char* K = av_db(0x58, c); double p, r; int gp; if (!K || !readable(K, 0x10) || !(gp = dra_line(e, g, &p, &r))) return;
    dra_cell q; int b = dra_band(*(unsigned short*)(P + 0x52)); if (!dra_cellof(c, g, b > 0 ? b - 1 : 0, &q)) return; *bg = gp; *x = dra_season(g, gp, p, r, &q, league_factor(*(int*)(K + 0xC))); *ok = gp; }
static int dra_last(unsigned char* P, int g, double* x) { int cnt = 0, ok = 0, bg = 0; void* psm = *(void**)VA(0xFA257C); if (!psm) return 0; int hit, vok = 0; double vx = 0; sdr_man* m = sdr_of(P, &hit);   /* speed_draft.inc: his lines of last season, read once a day slot */
    if (hit) { unsigned char b[0x4A]; for (int i = 0; i < m->n; i++) { sdr_unpack(&m->e[i], b); dra_try(P, g, m->e[i].c, b, &bg, &ok, x); } if (!g_sdr_check) return ok; vok = ok; vx = *x; ok = bg = 0; }
    typedef unsigned char* (__fastcall *car_fn)(void*, void*, void*, int*, int); unsigned char* h = ((car_fn)VA(0x749E10))(psm, 0, P, &cnt, 0); if (!h) return 0; int n = 0;
    if (cnt >= 14 && cnt < 7 * 60 && readable(h, cnt * 88u)) { int now = *(short*)h; for (int i = 7; i + 6 < cnt; i += 7) { unsigned char* e = h + i * 88; int y = *(short*)e, c = *(short*)(e + 4); if (y < 1950 || y != now - 1 || c < 0 || c >= DRA_L || e[6] < 5) continue; if (m && !hit) { if (n < SDR_E) sdr_pack(&m->e[n], c, e + 6); n++; } dra_try(P, g, c, e + 6, &bg, &ok, x); } }
    ((void (__cdecl*)(void*))VA(0xCF1268))(h); if (hit && (vok != ok || (ok && vx != *x)) && g_sdr_bad++ < 20) logf_("speed draft: DIFFERENT, person %d: %d %f, read %d %f, rows %d, kept %d, year %d", *(int*)(P + 8), vok, vx, ok, *x, cnt, m->n, m->now);
    if (m && !hit && n <= SDR_E) { m->n = (short)n; m->gen = g_sln_chg; } return ok; }
static int prospect_mult_x1000(unsigned char* P) {
    if (!P || !readable(P, 0x80)) return 1000; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) return 1000; int uid = 0, l = dra_comp(P, &uid); if (l < 0) return g_dsn_on && dra_age(P) < 22 ? 740 : 1000;   /* no club: nobody has seen him play */
    { static int seen[256]; static int ns; int k; for (k = 0; k < ns && seen[k] != uid; k++) ; if (k == ns && ns < 256 && g_log) { unsigned char* comp = *(unsigned char**)(*(unsigned char**)(P + 0x34) + 0x30); if (readable(comp, 0x30)) { seen[ns++] = uid; unsigned char* nm = *(unsigned char**)(comp + 0x2C); char a[80]; int n = 0;
        if (nm && readable(nm, 8)) { int c = nm[1]; if (c > 70) c = 70; if (readable(nm, 4 + 2 * c)) for (int i = 0; i < c; i++) { unsigned short w = ((unsigned short*)(nm + 4))[i]; a[n++] = (w >= 32 && w < 127) ? (char)w : '?'; } } a[n] = 0;
        fprintf(g_log, "COMPU uid=%d factor=%.2f name=%s\n", uid, league_factor(uid), a); } } }
    dra_ready(); int pid = *(int*)(P + 8); unsigned h = ((unsigned)pid * 2654435761u) >> 19; if (g_dra_x[h].pid == pid + 1 && g_dra_x[h].day == g_dra_day) return (int)(1000 * g_dra_x[h].x);
    int g = dra_group(pd), gp = 0; unsigned char* b = dra_now(pd); double p = 0, r = 0, lf = league_factor(uid), age = dra_age(P); dra_cell c = { 0 }; if (b) gp = dra_line(b, g, &p, &r); if (gp && !dra_cellof(l, g, dra_band(*(unsigned short*)(P + 0x52)), &c)) gp = 0;
    double x = g_dsn_on ? dsn_season(P, l, g, dra_band(*(unsigned short*)(P + 0x52)), gp, p, r, gp ? *(unsigned short*)(b + 0x1A) / (double)gp : 0, &c, &g_dra_a[l][g][5], dsn_lf(uid)) : dra_season(g, gp, p, r, &c, lf), x0; if (age < 22 && *(short*)(pd + 14) >= 95) { double w = gp / (gp + (g ? 12.0 : 8.0)); int n = dra_last(P, g, &x0); if (n) { double u = dra_c((.25 + .45 * (1 - w)) * (n / 25.0 > 1 ? 1 : n / 25.0), 0, .7); x += u * (x0 - x); } }
    x += dra_c(.05 * (18.45 - age), -.03, .03) + scouts_shape(P) + (age < 22 ? intl_event(P, lf) : 0); if (age < 21) x *= 1 - .4 * dra_known(); if (g_dsn_on) x -= dsn_over(P, age); x = dra_c(exp(x * g_draft_pct / 100.0), .55, 1.75); g_dra_x[h].pid = pid + 1; g_dra_x[h].day = g_dra_day; g_dra_x[h].x = (float)x; return (int)(1000 * x); }
/* the shared misread in points of potential; eye 0..1 = how good the judge is: the best see through 40% of it */
static int dra_stage(void) { return g_doy >= 90 && g_doy < 181 ? 2 : g_doy < 90 ? 1 : 0; }
double draft_miss(unsigned char* P, double eye) { unsigned char* pd = P && readable(P, 0x80) ? *(unsigned char**)(P + 0x24) : 0; int uid = 0; if (g_dra_pct2 <= 0 || !pd || !readable(pd, 0x30) || g_season_year < 1901) return 0; double age = dra_age(P); if (age >= 24 || age < 14) return 0; dra_comp(P, &uid);
    return dra_miss(*(int*)(P + 8), *(unsigned short*)(P + 0x52) * 400 + *(unsigned short*)(P + 0x50) % 400, dra_group(pd), age, league_factor(uid), *(short*)(pd + 0x12), age < 19.5 ? dra_stage() : 2) * (1 - .4 * dra_c(eye, 0, 1.4)) * intl_seen(*(int*)(P + 8)) * (1 - .65 * dra_known()); }
int draft_seen_pa(unsigned char* P, double eye) { unsigned char* pd = *(unsigned char**)(P + 0x24); int ca = *(short*)(pd + 12), pa = *(short*)(pd + 14), s; double v = dra_public(P, ca, pa) + draft_miss(P, eye), age = dra_age(P); if (g_dsn_on && age < 24 && age >= 14 && g_season_year >= 1901) v = dsn_seen(P, pd, ca, v, age, eye); s = (int)floor(v + .5); return s < ca ? ca : s > 200 ? 200 : s; }
/* the engine's score is about wp x potential + wc x ability - 1678 (fitted to 300 players of a real draft day, off by 4%); it sees the potential within 4 or 5 points. This puts the seen potential in its place */
static double dra_swap(unsigned char* P, double eye, double wp, double wc) { unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) return 1; int ca = *(short*)(pd + 12), pa = *(short*)(pd + 14); double a = wp * pa + wc * ca - 1650; if (a < 1500) return 1; return dra_c((wp * draft_seen_pa(P, eye) + wc * ca - 1650 + (g_dsn_on ? 50 * dra_c(ca - 74 - 4 * (dra_age(P) - 18.5), -40, 60) * dsn_f(dra_age(P)) : 0)) / a, .4, 2.5); }   /* 50: how good he is now counts for itself */
int brain_draft_err_x1000(unsigned char* club, unsigned char* judge, unsigned char* P); int brain_draft_style_x1000(unsigned char* club, unsigned char* P); int style_draft_x1000(unsigned char* club, unsigned char* P); int scouts_draft_x1000(unsigned char* club, unsigned char* P);
/* log only: how the club that asked last saw him on draft day (the season is gone when the class is written down in July) */
static struct { int pid; short seen, m; } g_dra_note[8192];
static int draft_note(int pid, int seen) { unsigned h = ((unsigned)pid * 2654435761u) >> 19; return g_dra_note[h].pid == pid ? (seen ? g_dra_note[h].seen : g_dra_note[h].m) : -1; }
static struct { int n, year, stage; struct { int pid, score; } t[33]; } g_dra_top;   /* log only: the head of the rankings */
static void dra_top_out(void) { if (g_log && g_dra_top.n) { fprintf(g_log, "DRAFTRANK y=%d %s", g_dra_top.year + 1, g_dra_top.stage == 0 ? "autumn" : g_dra_top.stage == 1 ? "winter" : "spring"); for (int i = 0; i < g_dra_top.n && i < 32; i++) fprintf(g_log, " %d", g_dra_top.t[i].pid); fputc('\n', g_log); } g_dra_top.n = 0; }
/* log only: the first man on the club's board at every pick, with the season he was judged by (OFDRAFT in July says who was taken) */
static struct { int club, rd, n[2], pid[2], uid[2], ca[2], pa[2], seen[2], m[2]; double age[2], pts[2], rat[2]; int gp[2]; } g_dra_b;
static void dra_board(int club, int rd, unsigned char* P, const int* v, int seen) { if (g_dra_b.n[0] && (g_dra_b.club != club || g_dra_b.rd != rd || !P)) { for (int k = 0; k < 2; k++) if (!k || g_dra_b.pid[1] != g_dra_b.pid[0]) fprintf(g_log, "DRAFTBOARD y=%d rd=%d club=%d %s pid=%d age=%.1f league=%d gp=%d ppg=%.2f rat=%.2f ca=%d pa=%d seen=%d m=%d\n", g_season_year + 1, g_dra_b.rd, g_dra_b.club, k ? "best" : "need", g_dra_b.pid[k], g_dra_b.age[k], g_dra_b.uid[k], g_dra_b.gp[k], g_dra_b.pts[k], g_dra_b.rat[k], g_dra_b.ca[k], g_dra_b.pa[k], g_dra_b.seen[k], g_dra_b.m[k]); memset(&g_dra_b, 0, sizeof g_dra_b); }
    if (!P) return; g_dra_b.club = club; g_dra_b.rd = rd; for (int k = 0; k < 2; k++) if (!g_dra_b.pid[k] || v[k] > g_dra_b.n[k]) { unsigned char *pd = *(unsigned char**)(P + 0x24), *b = dra_now(pd); double p = 0, r = 0; int u = 0; g_dra_b.n[k] = v[k] ? v[k] : 1; g_dra_b.pid[k] = *(int*)(P + 8); dra_comp(P, &u); g_dra_b.uid[k] = u; g_dra_b.gp[k] = b ? dra_line(b, dra_group(pd), &p, &r) : 0; g_dra_b.pts[k] = p; g_dra_b.rat[k] = r; g_dra_b.ca[k] = *(short*)(pd + 12); g_dra_b.pa[k] = *(short*)(pd + 14); g_dra_b.seen[k] = seen; g_dra_b.m[k] = prospect_mult_x1000(P); g_dra_b.age[k] = dra_age(P); } }
__attribute__((used)) void __cdecl draft_pick_adj(int* N, int* S, unsigned char* P, unsigned char* club, unsigned char* judge, unsigned char* ev) { if (g_dra_top.n) dra_top_out(); int rd = ev && readable(ev, 0x20) ? ev[0x17] : 1; if (rd < 1 || rd > 12) rd = 1; plan_t* pl = club_plan(club); double eye = pl ? pl->eye_p : .5;
    double m = prospect_mult_x1000(P) / 1000.0 * dra_swap(P, eye, rd < 4 ? 133 : rd < 6 ? 153 : 167, rd < 4 ? 83 : rd < 6 ? 60 : 43) * (1 + (brain_draft_err_x1000(club, judge, P) / 1000.0 - 1) * (g_dsn_on ? .6 : 1)); int gmmind_draft_x1000(unsigned char*, unsigned char*);
    double t = brain_draft_style_x1000(club, P) / 1000.0 * style_draft_x1000(club, P) / 1000.0 * scouts_draft_x1000(club, P) / 1000.0 * gmmind_draft_x1000(club, P) / 1000.0; { unsigned char* gd = *(unsigned char**)(P + 0x24); if (gd && readable(gd, 0x30) && dra_group(gd) == 0) m *= g_dsn_on ? dsn_goalie(club, rd) : rd == 1 ? .78 : rd == 2 ? .87 : rd == 3 ? .94 : 1; }   /* goalies take longest and miss most: clubs wait with them (real: one or two in the first round, 24 to 32 in all) */
    if (rd > 3) t = 1 + 1.4 * (t - 1);   /* what this GM and his men like counts more when the clear choices are gone */
    double rt_draft(unsigned char*, unsigned char*); m *= rt_draft(P, club);   /* roots.inc: he may never come over */
    m = dra_c(m * t, .25, 4); if (g_log) { unsigned h = ((unsigned)*(int*)(P + 8) * 2654435761u) >> 19; g_dra_note[h].pid = *(int*)(P + 8); g_dra_note[h].seen = (short)draft_seen_pa(P, eye); g_dra_note[h].m = (short)prospect_mult_x1000(P); } *N = *N >= 0 ? (int)(*N * m) : (int)(*N / m); *S = *S >= 0 ? (int)(*S * m) : (int)(*S / m);   /* need scores are often negative: better must still mean higher */ if (g_dsn_on && club && readable(club, 12)) { dsn_series(*(int*)(club + 8), rd); dsn_top(P, *N, *S); }
    if (g_log && club && readable(club, 12)) { int v[2] = { *N, *S }; dra_board(*(int*)(club + 8), rd, P, v, draft_seen_pa(P, eye)); }
    if (g_log && g_draft_n < 300) { g_draft_n++; fprintf(g_log, "DRAFTP pid=%d rd=%d season=%d m=%.0f N=%d S=%d\n", *(int*)(P + 8), rd, prospect_mult_x1000(P), 1000 * m, *N, *S); } }
__attribute__((used)) void __cdecl draft_rank_adj(int* score, unsigned char* P, int draft_id) {
    if (draft_id != *(int*)VA(0xF814B4)) return; double m = prospect_mult_x1000(P) / 1000.0 * dra_swap(P, .5, 79, 104); { unsigned char* gd = *(unsigned char**)(P + 0x24); if (gd && readable(gd, 0x30) && dra_group(gd) == 0) m *= .85; } if (*score > 0) *score = (int)(*score * m);
    { int st = dra_stage(); if (g_dra_top.n && (g_dra_top.stage != st || g_dra_top.year != g_season_year)) dra_top_out(); g_dra_top.stage = st; g_dra_top.year = g_season_year; int k = g_dra_top.n < 32 ? g_dra_top.n++ : g_dra_top.t[31].score < *score ? 31 : -1; if (k >= 0) { while (k > 0 && g_dra_top.t[k - 1].score < *score) { g_dra_top.t[k] = g_dra_top.t[k - 1]; k--; } g_dra_top.t[k].pid = *(int*)(P + 8); g_dra_top.t[k].score = *score; } }
    if (g_log && g_rank_n < 300) { g_rank_n++; fprintf(g_log, "DRAFTR pid=%d m=%.0f score=%d\n", *(int*)(P + 8), 1000 * m, *score); } }
static unsigned char *g_pick_back, *g_rank_back;
/* pushad frame: [esp+0] edi, +4 esi, +8 ebp, +0x10 ebx. xmm0..7 saved around the C call. */
__attribute__((naked)) static void pick_stub(void) { __asm__ volatile(
    "pushal\n\t subl $128,%%esp\n\t movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
    "pushl 144(%%esp)\n\t pushl 0xd8(%%esp)\n\t pushl 0xe0(%%esp)\n\t pushl 148(%%esp)\n\t leal 148(%%esp),%%eax\n\t pushl %%eax\n\t leal 148(%%esp),%%eax\n\t pushl %%eax\n\t call _draft_pick_adj\n\t addl $24,%%esp\n\t"
    "movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t addl $128,%%esp\n\t popal\n\t"
    "cmpl $0,0x18(%%esp)\n\t jmp *%0\n\t" :: "m"(g_pick_back)); }
__attribute__((naked)) static void rank_stub(void) { __asm__ volatile(
    "cvttsd2si %%xmm1,%%esi\n\t pushal\n\t subl $128,%%esp\n\t movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
    "pushl 136(%%esp)\n\t pushl 148(%%esp)\n\t leal 140(%%esp),%%eax\n\t pushl %%eax\n\t call _draft_rank_adj\n\t addl $12,%%esp\n\t"
    "movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t addl $128,%%esp\n\t popal\n\t"
    "testl %%ecx,%%ecx\n\t jmp *%0\n\t" :: "m"(g_rank_back)); }
static void draft_install(void) {
    if (!g_ini[0]) return; g_draft_pct = GetPrivateProfileIntA("draft", "production_pct", 100, g_ini); if (g_draft_pct <= 0) { logf_("draft production: off"); return; } if (g_draft_pct > 150) g_draft_pct = 150; g_dra_pct2 = GetPrivateProfileIntA("draft", "hidden_pct", 100, g_ini); if (g_dra_pct2 < 0) g_dra_pct2 = 0; if (g_dra_pct2 > 200) g_dra_pct2 = 200; g_dra_first = GetPrivateProfileIntA("draft", "first_class", 1, g_ini) != 0; g_dsn_on = GetPrivateProfileIntA("draft", "sense", 1, g_ini) != 0; g_dra_list = GetPrivateProfileIntA("draft", "real_list_pct", 100, g_ini); if (g_dra_list < 0) g_dra_list = 0; if (g_dra_list > 130) g_dra_list = 130; dra_list_read();
    static const unsigned char sp[5] = {0x83,0x7C,0x24,0x18,0x00}, sr[6] = {0xF2,0x0F,0x2C,0xF1,0x85,0xC9};
    unsigned char* t = VA(0x6CA9A4); DWORD old;
    if (memcmp(t, sp, 5) == 0 && VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) { g_pick_back = VA(0x6CA9A9); t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)pick_stub - (t + 5)); VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5); logf_("patch AI draft pick: production-first (0x6CA9A4): OK"); } else logf_("patch AI draft pick: bytes differ, skipped");
    t = VA(0x6C6FAD);
    if (memcmp(t, sr, 6) == 0 && VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) { g_rank_back = VA(0x6C6FB3); t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)rank_stub - (t + 5)); t[5] = 0x90; VirtualProtect(t, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 6); logf_("patch draft rankings: production-first (0x6C6FAD): OK"); } else logf_("patch draft rankings: bytes differ, skipped"); }

/* v0.89 reputation follows performance in contracts: the player's worth score 0x98DC90 (true CA + reputations; drives the base wage 0x9895F0 he asks
   for and is offered) is scaled by his production this season for NHL players (same production multiplier as the trade value, at 60% strength).
   Wrapped at its two call sites in the base-wage function. [contracts] production_pct */
static int g_worth_pct = 60;
typedef int (__fastcall *worth_fn)(void*, void*, void*, void*, int, int, int, int, int);
static worth_fn g_worth;
static int __fastcall worth_wrap(void* ecx, void* edx, void* a1, unsigned char* P, int a3, int a4, int a5, int a6, int a7) {
    int r = g_worth(ecx, edx, a1, P, a3, a4, a5, a6, a7); int v = r & 0xFFFF;
    if (g_worth_pct <= 0 || v <= 0 || v > 12000 || !P || !readable(P, 0x80)) return r; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) return r;
    unsigned char* club = *(unsigned char**)(P + 0x34); if (!club || !club_plan(club)) return r;   /* every league: production is judged against his own league */
    int m = prod_mult_x1000(P), age = person_age(P), af = age >= 35 ? 85 : age >= 33 ? 92 : 100; if (m == 1000 && af == 100) return r; int k = 1000 + (m - 1000) * g_worth_pct / 100; int nv = v * k / 1000 * af / 100;   /* veterans know their market: 33+ and 35+ ask for less */ if (nv > 10000) nv = 10000; if (nv < 1) nv = 1;
    return (r & ~0xFFFF) | nv; }
static void worth_install(void) {
    if (!g_ini[0]) return; g_worth_pct = GetPrivateProfileIntA("contracts", "production_pct", 60, g_ini); if (g_worth_pct <= 0) return; if (g_worth_pct > 100) g_worth_pct = 100;
    g_worth = (worth_fn)VA(0x98DC90); int ok = patch_call((unsigned char*)g_exe_base, 0x589BA2, 0x58DC90, (void*)worth_wrap, "player worth for wages (0x989BA2)"); ok += patch_call((unsigned char*)g_exe_base, 0x589D97, 0x58DC90, (void*)worth_wrap, "player worth for wages (0x989D97)"); (void)ok; }

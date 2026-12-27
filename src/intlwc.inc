/* International hockey, part 3: the World Cup every four years in February, growing from 8 to 32 nations, with a qualification (out/INTL_MAP.md, chapters 4c and 7).
   It is the World Cup the database has (10004). Its rules record is made anew before each edition from its own stages: groups, then a play-off; the draw fills the record's list of teams, so the
   engine's own screens and the save hold it. The qualification is competition 10013 of the database, dead until now, with a copy of the rules of an Olympic qualification.
   2028: 8 nations, 2032: 16, 2036: 24, 2040 and later: 32. A step waits for the next edition only when the hockey world has not enough nations with a real team.
   The NHL's schedule for a season is drawn on July 1, so the February edition has to be in place before; a career past that day keeps its September edition and changes afterwards.
   [intl] world_cup=1, world_cup_growth=1 (0: always 8), world_cup_qualifying=1 */
static void iev_draw(int k, int year, unsigned char* r); static void iev_grow(int y, int before, int now, int plan, int able);      static int iev_r16code(unsigned char* r); static void iev_r16(void);      /* intlev.inc: news, the name of a round */
#define WCUP_UID 10004
#define WCUP_QUID 10013
static int g_wcup_on, g_wcup_grow, g_wcup_qual, g_wcup_ok;
static const short WCUP_SIZE[4] = { 8, 16, 24, 32 };
#ifdef WCUP_TEST      /* harness only: the first edition with the size asked for, and its qualification */
static int wcup_year2(int y) { return atoi(getenv("WCN") ? getenv("WCN") : "8"); }
#define WCUP_QFIRST 2028
#else
#define WCUP_QFIRST 2032
static int wcup_year2(int y) { int e = (y - 2028) / 4; return !g_wcup_grow || y < 2032 ? 8 : WCUP_SIZE[e > 3 ? 3 : e]; }      /* what the edition of year y should have */
#endif
/* is this record already ours: group games in February, every fourth year */
static int wcup_feb(unsigned char* r) { unsigned char **s, **d; int n; if (!r || j8_stages(r, &s) < 3 || s[0][0x42] != 2 || !(*(int*)(r + 0x4C) & 0x400)) return 0; d = j8_dates(s[0], &n); return n > 0 && d[0][8] == 1 && *(short*)(d[0] + 4) >= 31 && *(short*)(d[0] + 4) < 60; }
/* a record we can build from: groups and a play-off with at least three rounds */
static int wcup_known(unsigned char* r) { unsigned char **s; int n = r ? j8_stages(r, &s) : 0, k; if (n < 3 || !j8_div(r) || s[0][0x42] != 2 || s[1][0x42] != 2 || s[n - 1][0x42] != 1) return 0; j8_dates(s[0], &k); if (k != 3) return 0; j8_dates(s[1], &k); if (k != 3) return 0; j8_dates(s[n - 1], &k); return k >= 3; }

/* ---- the nations: place in the world ranking (nation record at [0xFA25C8]+0x1C, 0x2C bytes, +0x10; 0 = none), and who can put a real team on the ice ---- */
typedef struct { unsigned char* nat; short rank, sk, g; } wcup_nat; static wcup_nat g_wcup_nat[J8_N];
static int wcup_nations(void) { int n, m = 0, np = 0; unsigned char **v = j8_nats(&n), *t = *(unsigned char**)VA(0xFA25C8), *q = t && readable(t, 0x40) ? *(unsigned char**)(t + 0x1C) : 0, *a = q && readable(q, 4) ? *(unsigned char**)q : 0; if (!v || !a) return 0; static short S[J8_N][2]; memset(S, 0, sizeof S); int y = *(unsigned short*)(VA(0xFDA046) + 2);
    unsigned char** pv = tbl_vec(9, &np); for (int i = 0; pv && i < np - IN_VIRT; i++) { unsigned char *P = pv[i], *pd = in_pd(P); if (!pd) continue; int k = in_nid(*(unsigned char**)(P + 0x1C)), by = *(unsigned short*)(P + 0x52); if (k < 0 || k >= J8_N || y - by < 18 || y - by > 38 || *(short*)(pd + 0xC) < 1) continue; S[k][pd[0x1F] >= 15]++; }
    for (int i = 0; i < n && i < J8_N; i++) { unsigned char* c = v[i] ? in_club(v[i], 0) : 0; if (!c || v[i][0x75] == 4 || !*(void**)(v[i] + 0x10)) continue; int rk = readable(a + i * 0x2C, 0x2C) ? *(short*)(a + i * 0x2C + 0x10) : 0; if (rk <= 0 && S[i][0] < 10) continue; wcup_nat w = { v[i], (short)(rk > 0 ? rk : 900), S[i][0], S[i][1] }; int j = m++; while (j > 0 && g_wcup_nat[j - 1].rank > w.rank) { g_wcup_nat[j] = g_wcup_nat[j - 1]; j--; } g_wcup_nat[j] = w; }
    return m; }
static int wcup_real(const wcup_nat* w) { return w->sk >= 20 && w->g >= 2; }
static int wcup_able(int m) { int k = 0; for (int i = 0; i < m; i++) k += wcup_real(&g_wcup_nat[i]); return k; }
/* the size of the edition of year y: one step at a time, and never more nations than can play */
static int wcup_size(int y, int before, int able) { int n = wcup_year2(y); if (before) for (int i = 0; i < 3; i++) if (WCUP_SIZE[i] == before && n > WCUP_SIZE[i + 1]) n = WCUP_SIZE[i + 1]; for (int i = 3; i > 0; i--) if (n == WCUP_SIZE[i] && able < n) n = WCUP_SIZE[i - 1]; return n; }
static int wcup_direct(int n) { return n == 16 ? 12 : n == 24 ? 16 : n == 32 ? 24 : n; }

/* ---- the rules record for n nations ---- */
static void wcup_slots(unsigned char* d, const unsigned char (*e)[2], int n, int cup) { for (int i = 0; i < 6; i++) { *(int*)(d + 0xC + 8 * i) = i < n ? e[i][0] : cup ? 0 : -1; *(int*)(d + 0x10 + 8 * i) = i < n ? (int)(0x0300FFFF | e[i][1] << 16) : cup ? (int)0xFF04FFFF : -1; } }
/* the arrays of pointers in these records come from the engine's own pool (0x41CBA0 the pool, 0x41CCF0 thiscall(pool, bytes) ret 4): it gives them back there when another career is loaded */
static unsigned char** wcup_array(int n) { void* pool = ((void* (__cdecl*)(void))VA(0x41CBA0))(); return pool ? ((unsigned char** (__fastcall*)(void*, void*, int))VA(0x41CCF0))(pool, 0, 4 * n) : 0; }
static int wcup_build(unsigned char* r, int n) { int G = n == 8 ? 2 : n == 16 ? 4 : 8, gs = n / G, cn = n == 8 ? 6 : n == 16 ? 8 : 16, cr = cn == 16 ? 4 : 3, k; unsigned char *c[8], **s, **d, *S = *(unsigned char**)(r + 0x1C); if (!wcup_known(r) || !S) return 0;
    for (int i = 0; i < G; i++) if (!(c[i] = j8_copy(r)) || !wcup_known(c[i])) return 0;      /* one copy for each group; the stages are taken out of them */
    unsigned char** nv = wcup_array(G + 1); unsigned char** cd = wcup_array(cr); if (!nv || !cd) return 0;
    static const short D3[3] = { 40, 42, 44 }; static const unsigned char EA[3][2] = { { 0x40, 1 }, { 0x40, 2 }, { 0x40, 0 } }, EB[3][2] = { { 0x80, 1 }, { 0x80, 2 }, { 0x80, 0 } }, EM[3][2] = { { 0x40, 1 }, { 0x80, 2 }, { 0x40, 0 } }, EN[3][2] = { { 0x80, 1 }, { 0x40, 2 }, { 0x80, 0 } };      /* February 10, 12, 14; where and at which hour */
    for (int i = 0; i < G; i++) { j8_stages(c[i], &s); unsigned char* g = nv[i] = s[i ? 1 : 0]; *(int*)(g + 8) = n == 8 ? 0x201 : 0x200; *(int*)(g + 0x2C) = 2; *(int*)(g + 0x30) = 8; *(int*)(g + 0x34) = 0x12D + i; g[0x3A] = (unsigned char)(gs - 1); g[0x3B] = (unsigned char)gs; g[0x40] = i ? (unsigned char)(G - 1) : 0xF9; g[0x41] = 0xF9; g[0x43] = 0;
        d = j8_dates(g, &k); for (int j = 0; j < 3; j++) { j8_day(d[j], D3[j], 1); d[j][9] = 1; wcup_slots(d[j], G == 2 ? (i ? EB : EA) : i & 1 ? EN : EM, 3, 0); } }
    unsigned char* cup; j8_stages(c[0], &s); cup = s[j8_stages(c[0], &s) - 1]; d = j8_dates(cup, &k); for (int j = 0; j < cr; j++) { unsigned char** x; int kk; if (j < k) { cd[j] = d[j]; continue; } int q = j8_stages(c[1], &s); x = j8_dates(s[q - 1], &kk); cd[j] = x[0]; }
    static const unsigned char E8[6][2] = { { 0x40, 1 }, { 0x80, 1 }, { 0x40, 2 }, { 0x80, 2 }, { 0x40, 0 }, { 0x80, 0 } }; static const short T[3][4][5] = { { { 4, 2, 4, 0, 120 }, { 4, 2, 2, 4, 130 }, { 2, 1, 0, 0, 150 } }, { { 8, 4, 8, 0, 120 }, { 4, 2, 0, 0, 130 }, { 2, 1, 0, 0, 150 } }, { { 16, 8, 16, 0, 160 }, { 8, 4, 0, 0, 120 }, { 4, 2, 0, 0, 130 }, { 2, 1, 0, 0, 150 } } };
    const short (*t)[5] = T[cn == 6 ? 0 : cn == 8 ? 1 : 2]; for (int j = 0; j < cr; j++) { unsigned char* q = cd[j]; int left = t[j][1]; j8_cup(q, j, 47 + 2 * j, 1); q[9] = 1; wcup_slots(q, E8 + (left == 1 ? 2 : 0), left == 1 ? 1 : left == 2 ? 4 : 6, 1); *(short*)(q + 0x58) = t[j][0]; *(short*)(q + 0x5A) = t[j][1]; *(short*)(q + 0x5C) = t[j][2]; *(short*)(q + 0x5E) = t[j][3]; *(short*)(q + 0x62) = t[j][4] == 160 ? (short)iev_r16code(r) : t[j][4]; q[0x6B] = 0xFF; }      /* from February 17, every second day */
    *(unsigned char***)(cup + 0xC) = cd; *(unsigned char***)(cup + 0x10) = *(unsigned char***)(cup + 0x14) = cd + cr; *(int*)(cup + 0x2C) = n == 8 ? 0x400 : 0x200; *(int*)(cup + 0x30) = 1; cup[0x3A] = cup[0x3C] = (unsigned char)cr; cup[0x3B] = (unsigned char)cn; cup[0x40] = cup[0x41] = 0xF9; nv[G] = cup;
    *(unsigned char***)(r + 0x10) = nv; *(unsigned char***)(r + 0x14) = *(unsigned char***)(r + 0x18) = nv + G + 1; r[0x58] = (unsigned char)n; r[0x59] = (unsigned char)G; r[0x5A] = (unsigned char)(G + 1); r[0x5F] = (unsigned char)(G - 1); r[0x62] = 0;
    *(int*)(r + 0x4C) = (*(int*)(r + 0x4C) & ~0x304) | 0x400; *(short*)(S + 0x1C) = 273; *(short*)(S + 0x30) = (short)(gs - 1); S[0x36] = 3; return 1; }      /* every four years; drawn on October 1; three points for a win, as at the Worlds; no "skip Olympic years" */

/* ---- who plays ---- */
static int wcup_ishost(unsigned char* n, unsigned char** ho) { return n && (n == ho[0] || n == ho[1]); }
/* the hosts and the best of the ranking, as many as go in without qualifying */
static int wcup_first(unsigned char** t, int want, int m, unsigned char** ho) { int n = 0; for (int i = 0; i < 2; i++) if (ho[i]) t[n++] = ho[i]; for (int i = 0; i < m && n < want; i++) if (!wcup_ishost(g_wcup_nat[i].nat, ho) && wcup_real(&g_wcup_nat[i])) t[n++] = g_wcup_nat[i].nat; return n; }
static int wcup_rank(unsigned char* nat, int m) { for (int i = 0; i < m; i++) if (g_wcup_nat[i].nat == nat) return i; return 999; }
/* pots by the ranking, one of each pot into each group; the hosts head the first two groups. In: any order; out: group after group */
static void wcup_draw(unsigned char** t, int n, int G, unsigned char** ho, int m) { int gs = n / G, k = 0; unsigned char *o[32], *x[32]; if (n > 32) return; for (int h = 0; h < 2; h++) if (ho[h]) for (int i = 0; i < n; i++) if (t[i] == ho[h] && (h == 0 || ho[0] != ho[1])) { o[k++] = ho[h]; t[i] = 0; } int f = k;
    for (;;) { int b = -1; for (int i = 0; i < n; i++) if (t[i] && (b < 0 || wcup_rank(t[i], m) < wcup_rank(t[b], m))) b = i; if (b < 0) break; o[k++] = t[b]; t[b] = 0; }
    for (int p = 0; p < gs; p++) { int at[8]; for (int g = 0; g < G; g++) at[g] = g; int from = p ? 0 : f; for (int g = G - 1; g > from; g--) { int j = from + j8_rnd(g - from + 1), q = at[g]; at[g] = at[j]; at[j] = q; } for (int g = 0; g < G; g++) x[at[g] * gs + p] = o[p * G + g]; }
    for (int i = 0; i < n; i++) t[i] = x[i]; }
static int wcup_put(unsigned char* r, unsigned char** t, int n) { unsigned char* c[32]; if (n > 32) return 0; for (int i = 0; i < n; i++) if (!(c[i] = in_club(t[i], 0))) return 0; return j8_setteams(r, c, n); }
/* the engine's record of the hosts: rules +0x30 is the first one's team, the second stands in the list of hosts */
static void wcup_hosts(unsigned char* comp, unsigned char* r, int year, unsigned char** ho) { unsigned char *m = VA(0xFDCCB0), **v = *(unsigned char***)(m + 0xC), **e = *(unsigned char***)(m + 0x10), *a = *(unsigned char**)(r + 0x30); int n; unsigned char** nv = j8_nats(&n); ho[0] = a && readable(a, 0x30) ? *(unsigned char**)(a + 0x28) : 0; ho[1] = 0;
    for (; v && v < e; v++) if (*(int*)*v == *(int*)(comp + 8) && *(unsigned short*)(*v + 6) == year) { int i = *(int*)(*v + 8), j = *(int*)(*v + 0xC); if (nv && i >= 0 && i < n) ho[0] = nv[i]; if (nv && j >= 0 && j < n) ho[1] = nv[j]; } if (ho[0] == ho[1]) ho[1] = 0; }
/* next hosts: 2028 Canada and Czechia, as announced; then two of the best eight, not the ones before */
static void wcup_newhosts(int edition, int m, unsigned char** old, unsigned char** ho) { ho[0] = ho[1] = 0; if (edition == 2028) { ho[0] = j8_nat(46); ho[1] = j8_nat(61); if (ho[0] && ho[1]) return; } int c[8], k = 0; for (int i = 0; i < m && i < 8; i++) if (!wcup_ishost(g_wcup_nat[i].nat, old)) c[k++] = i; if (k < 2) return; int a = j8_rnd(k), b = j8_rnd(k - 1); if (b >= a) b++; ho[0] = g_wcup_nat[c[a]].nat; ho[1] = g_wcup_nat[c[b]].nat; }
/* the winners of the qualification of the summer before: its groups are its list of teams, four by four */
static int wcup_winners(int year, int per, unsigned char** o, int m) { unsigned char *cl[16], *r = j8_rules(j8_comp(WCUP_QUID)); j8_row t[16]; int n = r ? j8_teams(r, cl, 16) : 0, k = 0; if (n != 16 || per < 1 || per > 2) return 0; if (j8_games(j8_comp(WCUP_QUID), cl, 16, year, 236, 246, t) < 24) return 0;
    for (int g = 0; g < 4; g++) { int took = -1; for (int w = 0; w < per; w++) { int b = -1; for (int i = 4 * g; i < 4 * g + 4; i++) if (i != took && (b < 0 || t[i].pts > t[b].pts || (t[i].pts == t[b].pts && (t[i].gd > t[b].gd || (t[i].gd == t[b].gd && wcup_rank(t[i].nat, m) < wcup_rank(t[b].nat, m)))))) b = i; took = b; o[k++] = t[b].nat; if (g_log) fprintf(g_log, "INTLWC qualified: nation %d, group %d, %d points %+d\n", in_nid(t[b].nat), g + 1, t[b].pts, t[b].gd); } }
    return k; }
/* the field of an edition; final: at the draw, with the winners of the qualification. Until then the ranking stands in */
static int wcup_field(unsigned char* comp, unsigned char* r, int year, int final) { unsigned char *t[40], *ho[2], *w[8]; int n = r[0x58], G = r[0x59], m = wcup_nations(), k, q = 0; if (n > 32 || G < 1 || m < n) return 0; wcup_hosts(comp, r, year, ho); int dir = wcup_direct(n); if (final && dir < n) q = wcup_winners(year, (n - dir) / 4, w, m); if (q != n - dir) q = 0;
    if (q) { k = wcup_first(t, dir, m, ho); for (int i = 0; i < q; i++) { int in = 0; for (int j = 0; j < k; j++) in |= t[j] == w[i]; if (!in) t[k++] = w[i]; } } else k = 0;
    if (k < n) { unsigned char* u[40]; int z = wcup_first(u, n, m, ho); for (int i = 0; i < z && k < n; i++) { int in = 0; for (int j = 0; j < k; j++) in |= t[j] == u[i]; if (!in) t[k++] = u[i]; } } for (int i = 0; i < m && k < n; i++) { int in = 0; for (int j = 0; j < k; j++) in |= t[j] == g_wcup_nat[i].nat; if (!in) t[k++] = g_wcup_nat[i].nat; }
    if (k != n) return 0; g_j8_seed = hash3((unsigned)in_day(), (unsigned)year, 2028 + final); wcup_draw(t, n, G, ho, m); int ok = wcup_put(r, t, n);
    if (g_log) { fprintf(g_log, "INTLWC %s %d, %d nations in %d groups, %d through qualifying, hosts %d %d:", final ? "draw" : "plan", year + 1, n, G, q, in_nid(ho[0]), in_nid(ho[1])); for (int i = 0; i < n; i++) fprintf(g_log, "%s%d", i % (n / G) ? " " : " | ", in_nid(t[i])); fprintf(g_log, " ok %d\n", ok); } return ok; }
/* the qualification: the sixteen best that are not in, four groups */
static int wcup_qfield(unsigned char* qc, unsigned char* qr, int year) { unsigned char *wcc = j8_comp(WCUP_UID), *r = j8_rules(wcc), *in[40], *t[16], *ho[2], *no[2] = { 0, 0 }; int m = wcup_nations(), k = 0; if (!r || !wcup_feb(r) || m < 16) return 0; wcup_hosts(wcc, r, year, ho); int d = wcup_first(in, wcup_direct(r[0x58]), m, ho);
    for (int pass = 0; pass < 3; pass++) for (int i = 0; i < m && k < 16; i++) { unsigned char* q = g_wcup_nat[i].nat; int u = !pass ? !wcup_real(&g_wcup_nat[i]) : pass == 1 && (g_wcup_nat[i].sk < 15 || !g_wcup_nat[i].g); for (int j = 0; j < d; j++) u |= in[j] == q; for (int j = 0; j < k; j++) u |= t[j] == q; if (!u) t[k++] = q; }
    if (k < 16) return 0; no[0] = t[0]; g_j8_seed = hash3((unsigned)in_day(), (unsigned)year, 4); wcup_draw(t, 16, 4, no, m); if (!wcup_put(qr, t, 16)) return 0; j8_host(qc, qr, year, no[0], 0); if (g_log) { fprintf(g_log, "INTLWC qualification %d:", year); for (int i = 0; i < 16; i++) fprintf(g_log, "%s%d", i % 4 ? " " : " | ", in_nid(t[i])); fprintf(g_log, "\n"); } return 1; }

/* ---- the qualification's record: from the first Olympic qualification (10020), a fourth group, no links to other competitions. August 28, 29, 31; drawn on July 1 ---- */
static int wcup_isq(unsigned char* r) { unsigned char** s; return r && r[0x58] == 16 && j8_stages(r, &s) == 4 && s[0][0x3B] == 4 && s[3][0x42] == 2 && (*(int*)(r + 0x4C) & 0x400); }
static int wcup_qbuild(unsigned char* comp, int year) { unsigned char *src = j8_rules(j8_comp(10020)), *r, *x, **s, **p, **d, *S; int n, k; if (!src || j8_stages(src, &s) != 3 || !j8_div(src)) return 0; for (int i = 0; i < 3; i++) { j8_dates(s[i], &n); if (n != 3 || s[i][0x42] != 2 || s[i][0x3B] != 4) return 0; }
    unsigned char** nv = wcup_array(4); if (!nv || !(x = j8_copy(src)) || !(r = j8_clone(src, comp))) return 0; k = j8_stages(r, &s); for (int i = 0; i < k; i++) nv[i] = s[i]; j8_stages(x, &p); nv[3] = p[1];
    static const short D[3] = { 239, 240, 242 }; for (int i = 0; i < 4; i++) { unsigned char* g = nv[i]; *(int*)(g + 0x2C) = 2; *(int*)(g + 0x34) = 0x12D + i; d = j8_dates(g, &n); for (int j = 0; j < 3; j++) j8_day(d[j], D[j], 0); }
    *(unsigned char***)(r + 0x10) = nv; *(unsigned char***)(r + 0x14) = *(unsigned char***)(r + 0x18) = nv + 4; r[0x58] = 16; r[0x59] = 4; r[0x5A] = 4; r[0x62] = 0; *(int*)(r + 0x4C) = 0x1400; S = *(unsigned char**)(r + 0x1C); *(short*)(S + 0x1C) = 181; *(short*)(S + 0x1E) = *(short*)(*(unsigned char**)(j8_rules(j8_comp(WCUP_UID)) + 0x1C) + 0x1E); *(short*)(S + 0x30) = 3;      /* the year of the draw counts from the one the database has for the World Cup */
   
    /* who really plays is settled on the day of the draw; until then the first sixteen nations of the upper levels stand there */
    unsigned char *t[16], **v = j8_nats(&n); int m = 0; for (int l = 1; l < 9; l++) for (int i = 0; i < n && m < 16; i++) if (v[i] && (signed char)v[i][0x7C] == l && in_club(v[i], 0)) t[m++] = v[i]; if (m < 16 || !wcup_put(r, t, 16)) return 0;
    j8_name(comp + 0x28, "WCupQ"); j8_name(comp + 0x2C, "World Cup Qualification"); j8_name(comp + 0x30, "World Cup Qualif."); j8_host(comp, r, year, t[0], 0); comp[0x42] = 1; comp[0x44] = 0; comp[0x45] = 0; *(short*)(comp + 0x3C) = 9; return 1; }

/* ---- time ---- */
static int wcup_edition(int y, int d) { int e = 2028; while (y * 366 + d < (e - 5) * 366 + 178) e -= 4; while (y * 366 + d >= (e - 1) * 366 + 178) e += 4; return e; }      /* the next February that can still be reached: in place before July 1, when the leagues' schedules are drawn */
static void wcup_now(int* y, int* d) { int l, sd = *(unsigned short*)VA(0xF818C0), sy = *(unsigned short*)VA(0xF818C2); cur_date(d, y, &l); if (sy > 1950 && sy < 2200 && sy * 366 + sd > *y * 366 + *d) { *y = sy; *d = sd; } }
/* before the engine makes its competitions, at a new game and at every load */
static void wcup_enter(void) { if (!g_wcup_ok || !j8_db()) return; unsigned char *c = j8_comp(WCUP_QUID), *r = c ? j8_rules(c) : 0; int y, d; wcup_now(&y, &d); if (!g_wcup_on || !g_wcup_grow || !g_wcup_qual || r || !j8_free(WCUP_QUID) || !wcup_known(j8_rules(j8_comp(WCUP_UID)))) return; int e = wcup_edition(y, d); if (e < WCUP_QFIRST) e = WCUP_QFIRST;
    if (!wcup_qbuild(c, e - 1)) { logf_("World Cup qualification: not possible with this database"); return; } g_j8_new[g_j8_nn].comp = c; g_j8_new[g_j8_nn].add = 1; g_j8_new[g_j8_nn++].year = e - 1; logf_("World Cup qualification added: competition %d, first in August %d", WCUP_QUID, e - 1); }
/* Take the unplayed games of the World Cup between two days off the calendar. The calendar holds two years in memory, this one and one other (0xBB49F0); a question about a third year throws the lists of the
   second away. Up to v1.61 all games were collected first and taken off afterwards, when the pointers of 2028 were no longer good: some stayed (Canada - Germany, September 1, 2028).
   Now each one goes at once, from the very list it was found in: 0xC75E10 thiscall(list, 0x54 bytes of the game) ret 4, 1 = done */
static int wcup_clear(unsigned char* comp, int y0, int y1, int d0, int d1) { void* fm = *(void**)VA(0xFD7E54); int nk = (int)(*(int**)VA(0xFD9F28) - *(int**)VA(0xFD9F24)), n = 0; typedef unsigned char* (__fastcall *gf_fn)(void*, void*, int, int, int, int); typedef char (__fastcall *rm_fn)(void*, void*, void*); if (!fm) return 0;
    for (int y = y0; y <= y1; y++) for (int d = d0; d <= d1; d++) for (int s = 0; s < 3; s++) for (int k = 0; k < nk; k++) for (int again = 1, tries = 0; again && tries < 200; tries++) { again = 0; unsigned char* L = ((gf_fn)VA(0xBB8990))(fm, 0, y, d, s, k); if (!L) break; int guard = 0;
        for (int* nd = *(int**)(L + 4); nd && nd[0] && guard++ < 4000; nd = (int*)nd[2]) { unsigned char* f = (unsigned char*)nd[0]; if (*(short*)f != *(int*)(comp + 8) || f[0x35] != 0xFF) continue; static unsigned char t[0x100]; if (nd[1] < 0x50 || nd[1] > (int)sizeof t) break; memcpy(t, f, nd[1]);      /* the list compares all bytes */
            if (((rm_fn)VA(0xC75E10))(L, 0, t)) { n++; again = 1; } break; } }
    return n; }
static int g_wcup_busy;
static int wcup_prepare(unsigned char* comp, unsigned char* r, int year, int before) { unsigned char *old[2], *ho[2]; int m = wcup_nations(), able = wcup_able(m), n = wcup_size(year + 1, before, able); if (m < 16) return 0; g_j8_seed = hash3((unsigned)in_day(), (unsigned)year, 32); { unsigned char* c[32]; int k = j8_teams(r, c, 32), G = r[0x59]; old[0] = old[1] = 0; if (before && G > 1 && k >= 2 * (k / G) && k / G > 0) { old[0] = *(unsigned char**)(c[0] + 0x28); old[1] = *(unsigned char**)(c[k / G] + 0x28); } }      /* they headed the first two groups */
     wcup_newhosts(year + 1, m, old, ho); if (!wcup_build(r, n)) return 0; if (ho[0]) j8_host(comp, r, year, ho[0], ho[1]);
    logf_("World Cup %d: %d nations (%d can play, planned %d)", year + 1, n, able, wcup_year2(year + 1)); iev_grow(year + 1, before, n, wcup_year2(year + 1), able); return wcup_field(comp, r, year, 0); }
/* every day: a World Cup that is still the September one becomes the February one, as soon as nothing stands in the way */
static void wcup_daily(void) { if (!g_wcup_ok || !g_wcup_on) return; unsigned char *c = j8_comp(WCUP_UID), *r = c ? j8_rules(c) : 0, *o = c ? j8_obj(c) : 0; if (!r || !o || !c[0x42]) return; static int no, swept; if (wcup_feb(r)) { if (swept == g_sf_gen + 1) return; swept = g_sf_gen + 1; int y0 = *(unsigned short*)(VA(0xFDA046) + 2), k = wcup_clear(c, y0, y0 + 2, 215, 300); if (k) logf_("World Cup: %d left-over games of the old September edition taken off the calendar", k); return; }      /* once after every load: careers from before v1.62 */
    if (no == g_sf_gen + 1) return; if (!wcup_known(r)) { no = g_sf_gen + 1; logf_("World Cup: this database has other rules, left as it is"); return; }
    int y, d, s = *(unsigned short*)(o + 0x44); wcup_now(&y, &d); int e = wcup_edition(y, d); if (s == y && d >= 220 && d <= 280) return;      /* a September edition of this very year (a career on the database of the game itself starts with one): it ends by October */
    if (e > 2028 && s == e - 4 && (y < s || (y == s && d < 271))) return;      /* it is being played, or February was missed and this September stands for it */
    if (!wcup_prepare(c, r, e - 1, 0)) { no = g_sf_gen + 1; logf_("World Cup: could not be moved to February"); return; } int k = wcup_clear(c, y, s > y ? s : y, 0, 365); *(unsigned short*)(o + 0x44) = (unsigned short)(e - 5); g_wcup_busy = 1; g_j8_roll(o, 0); g_wcup_busy = 0; iev_r16(); logf_("World Cup moved to February %d (%d games of September %d taken off the calendar)", *(unsigned short*)(o + 0x44) + 1, k, s); }
/* the end of an edition: the next one, four years later. For the qualification only its host */
static void wcup_roll(unsigned char* o) { unsigned char *c = *(unsigned char**)(o + 4), *r = j8_rules(c); int uid = in_uid(c), y = *(unsigned short*)(o + 0x44) + 4; if (!g_wcup_ok || g_wcup_busy || !r) return; if (uid == WCUP_UID && wcup_feb(r)) { unsigned char *cl[32], *h[2]; int k = j8_teams(r, cl, 32), G = r[0x59]; if (g_wcup_on && wcup_prepare(c, r, y, r[0x58])) { iev_r16(); return; } if (G > 1 && k >= 2 * G) { h[0] = *(unsigned char**)(cl[0] + 0x28); h[1] = *(unsigned char**)(cl[k / G] + 0x28); j8_host(c, r, y, h[0], h[1]); } }      /* switched off: the same field again, as the engine does it */ else if (uid == WCUP_QUID && wcup_isq(r)) { unsigned char* a = *(unsigned char**)(r + 0x30); j8_host(c, r, y, a ? *(unsigned char**)(a + 0x28) : 0, 0); } }
/* the draw: 0xB77FE0 thiscall(object) */
typedef int (__fastcall *wcup_drw_fn)(void*, void*); static wcup_drw_fn g_wcup_drw;
SEP_HOOK static int __fastcall wcup_drw(unsigned char* o, void* e) { unsigned char *c = o && readable(o, 0x100) ? *(unsigned char**)(o + 4) : 0, *r = c && readable(c, 0x48) ? j8_rules(c) : 0; int uid = r ? in_uid(c) : 0, y = r ? *(unsigned short*)(o + 0x44) : 0;
    if (uid == WCUP_UID && g_wcup_on && wcup_feb(r) && wcup_field(c, r, y, 1)) iev_draw(4, y, r);
    if (r && udv_on() && j8_is(uid) && j8_is(uid) != 2) udv_field(o, c, r, y, 1);      /* U18 Worlds and divisions: who goes up and down is settled by now */
    if (uid == WCUP_QUID && wcup_isq(r)) { unsigned char* w = j8_rules(j8_comp(WCUP_UID)); if (!w || !wcup_feb(w) || w[0x58] <= 8 || !wcup_qfield(c, r, y)) { *(unsigned short*)(o + 0x44) = (unsigned short)(y + 4); { unsigned char* a = *(unsigned char**)(r + 0x30); j8_host(c, r, y + 4, a ? *(unsigned char**)(a + 0x28) : 0, 0); } logf_("World Cup qualification: none in %d", y); return 0; } iev_draw(5, y, r); }
    return g_wcup_drw(o, e); }

/* ---- the leagues make room as they do for the Olympics: 0xB96FC0 fastcall(year) "is it an Olympic year", at the choice of the second schedule (0xB80548), the All-Star Game (0xBC9D4C) and the NHL's February (0x752DD8) ---- */
SEP_HOOK static int __fastcall wcup_break(int y) { typedef int (__fastcall *ol_fn)(int); int r = ((ol_fn)VA(0xB96FC0))(y) & 0xFF; if (r || !g_wcup_ok) return r; unsigned char *c = j8_comp(WCUP_UID), *u = c ? j8_rules(c) : 0, *o = c ? j8_obj(c) : 0; return u && o && c[0x42] && wcup_feb(u) && *(unsigned short*)(o + 0x44) + 1 == (y & 0xFFFF); }
/* a competition that is not held in Olympic years (rule bit 4: the All-Star Game) looks for its next year with the same question, 0xBCEDBC and 0xBCEE0D; EAX = its rules. Without this the All-Star Game was played two days before the World Cup.
   Rule 0x400 (the winter games of nations, "Euros" in some databases) is left as the database has it */
__attribute__((used)) static void *g_wcup_sk, *g_wcup_ol; __attribute__((naked)) static void wcup_skip_stub(void) { __asm__ volatile("testl $0x400,0x4c(%eax)\n\t jnz 1f\n\t jmp *_g_wcup_sk\n1:\n\t jmp *_g_wcup_ol"); }
static void intlwc_install(void) { g_wcup_on = GetPrivateProfileIntA("intl", "world_cup", 1, g_ini) != 0; g_wcup_grow = GetPrivateProfileIntA("intl", "world_cup_growth", 1, g_ini) != 0; g_wcup_qual = GetPrivateProfileIntA("intl", "world_cup_qualifying", 1, g_ini) != 0; if (!g_j8_ok) return;      /* the hooks stay in with world_cup=0: a save may already have the February one */
    static const unsigned char sd[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, sj[8] = { 0x75, 0x40, 0x8B, 0xCE, 0xE8, 0x06, 0xA6, 0xFD }; unsigned char* j = VA(0xBBCA21); if (memcmp(VA(0xB77FE0), sd, 6) || memcmp(j, sj, 8)) { logf_("World Cup: bytes differ, off"); return; }
    if (!patch_call(g_exe_base, 0x780548, 0x796FC0, (void*)wcup_break, "World Cup, second schedule") || !patch_call(g_exe_base, 0x7C9D4C, 0x796FC0, (void*)wcup_break, "World Cup, All-Star Game") || !patch_call(g_exe_base, 0x352DD8, 0x796FC0, (void*)wcup_break, "World Cup, NHL in February")) return;
    g_wcup_sk = (void*)wcup_break; g_wcup_ol = VA(0xB96FC0); patch_call(g_exe_base, 0x7CEDBC, 0x796FC0, (void*)wcup_skip_stub, "World Cup, no All-Star Game that year"); patch_call(g_exe_base, 0x7CEE0D, 0x796FC0, (void*)wcup_skip_stub, "World Cup, no All-Star Game that year");
    DWORD old; if (g_wcup_on && VirtualProtect(j, 2, PAGE_EXECUTE_READWRITE, &old)) { j[0] = j[1] = 0x90; VirtualProtect(j, 2, old, &old); FlushInstructionCache(GetCurrentProcess(), j, 2); }      /* schedules made by the engine look at the World Cup's days every year, not only when (year - 2004) % 4 is 0 */
    g_wcup_drw = (wcup_drw_fn)detour(0x777FE0, sd, 6, (void*)wcup_drw, "World Cup, draw"); g_wcup_ok = g_wcup_drw != 0; }

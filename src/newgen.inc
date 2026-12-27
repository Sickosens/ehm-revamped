/* ---- the next generation of the smaller hockey nations (out/NEWGEN_MAP.md) ----
   The engine never adds a player to a running career: a man retires, and a boy of 14 to 16 takes over his record, his potential and mostly his nation (0x93D130). So a nation that is small
   on the first day stays small for ever. What the engine does have is a place for children: a person under 14 is kept out of every list, search, squad, contract and retirement (0x4CAD10)
   until his birthday comes. The large Workshop databases use that for boys who are not even born yet.
   1. A new career: right after the engine's own extra players (0x976120, before any table is made) the engine's generator 0x9416F0 makes boys of 13 and younger, down to the ones born this
      year, for some thirty smaller nations. Nobody who is in the database is touched. How many comes from a table (real players in the NHL and at the draft, registered juniors), less what
      the database already has for these birth years. They turn 14 one year after the other and then live as everybody does: the engine finds them a club at home, or in North America.
   2. Every career, old saves too: once the last of them is through (an old save: from the boys who were 13 when the mod came), a few of the records that big nations free by retirement each
      year become boys of the smaller ones: before 0x93D130 runs, the nation in its list is changed. Nothing is added, the talent of the world stays the same.
   Results count: a nation that climbs in the world ranking or in the divisions gets a few more, one that falls gets fewer. Who becomes good is chance.
   HISTORICAL_DB_PA_LIMITATION of the database is read and kept: with it no player made here goes above that number unless limit=0. The database's own future stars are not under it.
   [newgen] enabled=1 pct=100 limit=1 log=1 */
typedef struct { short uid; float t0, t1, d0, d1; unsigned char mean; } ngn_t;   /* good enough for the NHL, per birth year: the oldest boys, those born 14 years later; ordinary players the same; how good these are (potential) */
static const ngn_t NG_T[] = {
    { 85, 1.00f, 4.20f, 10, 22, 88 }, { 52, 0.12f, 0.70f, 6, 14, 74 }, { 201, 1.40f, 1.80f, 4, 4, 90 }, { 185, 1.20f, 1.60f, 4, 4, 88 }, { 117, 0.80f, 1.00f, 4, 4, 84 }, { 28, 0.60f, 0.70f, 4, 4, 82 },    /* Germany, China, Switzerland, Slovakia, Latvia, Belarus */
    { 63, 0.55f, 0.80f, 4, 4, 84 }, { 22, 0.40f, 0.60f, 5, 5, 80 }, { 154, 0.35f, 0.60f, 5, 5, 80 }, { 80, 0.25f, 0.40f, 5, 5, 76 }, { 112, 0.15f, 0.30f, 5, 5, 76 }, { 186, 0.12f, 0.20f, 3, 3, 74 },     /* Denmark, Austria, Norway, France, Kazakhstan, Slovenia */
    { 87, 0.08f, 0.20f, 4, 4, 70 }, { 107, 0.07f, 0.15f, 4, 4, 70 }, { 99, 0.08f, 0.20f, 5, 5, 72 }, { 164, 0.06f, 0.15f, 5, 5, 68 }, { 110, 0.06f, 0.15f, 5, 5, 68 }, { 190, 0.04f, 0.10f, 3, 3, 62 },     /* Great Britain, Italy, Hungary, Poland, Japan, South Korea */
    { 220, 0.08f, 0.15f, 5, 5, 68 }, { 123, 0.05f, 0.10f, 3, 3, 64 }, { 74, 0.05f, 0.10f, 3, 3, 66 }, { 58, 0.04f, 0.08f, 2, 2, 64 }, { 170, 0.03f, 0.06f, 2.5f, 2.5f, 60 }, { 146, 0.04f, 0.08f, 2.5f, 2.5f, 62 },   /* Ukraine, Lithuania, Estonia, Croatia, Romania, Netherlands */
    { 192, 0.02f, 0.05f, 2, 2, 58 }, { 180, 0.02f, 0.05f, 1.5f, 1.5f, 58 }, { 21, 0.04f, 0.06f, 1.5f, 1.5f, 58 }, { 100, 0.01f, 0.03f, 0.7f, 0.7f, 56 }, { 40, 0.01f, 0.02f, 0.7f, 0.7f, 54 }, { 84, 0.01f, 0.03f, 1, 1, 56 },    /* Spain, Serbia, Australia, Iceland, Bulgaria, Georgia */
    { 106, 0.01f, 0.02f, 0.7f, 0.7f, 54 }, { 29, 0.01f, 0.02f, 0.7f, 0.7f, 56 }, { 212, 0.01f, 0.02f, 0.7f, 0.7f, 52 }, { 135, 0.01f, 0.02f, 0.5f, 0.5f, 52 }, { 149, 0.01f, 0.02f, 0.7f, 0.7f, 54 }, { 98, 0.01f, 0.02f, 0.5f, 0.5f, 52 }, { 53, 0.01f, 0.02f, 0.5f, 0.5f, 52 } };   /* Israel, Belgium, Turkey, Mexico, New Zealand, Hong Kong, Chinese Taipei */
#define NG_N ((int)(sizeof NG_T / sizeof NG_T[0]))
#define NG_YRS 14          /* birth years made at the start: 13 years old ... born this year */
#define NG_ALL 90          /* players a birth year gives the NHL (723 on the opening rosters, about eight years each) */
#define NG_LIMF 3          /* under a limit a "good enough for the NHL" place becomes three places just below it: one in ten of them outgrows it (develop.inc) */
#define NG_MAX 6000
typedef struct { float mom; short rank; signed char lev[2]; unsigned short top, reg, came, ctop; short qt, qd; } ngs_t;    /* mom: results; top, reg made at the start; ctop, came: records that changed nation */
typedef struct { int magic, size, base, year, seeded, T, debt; short cohort[NG_YRS]; ngs_t n[64]; } ngh_t;       /* cohort: NHL talents made at the start by birth year, to be taken off the big nations' new players */
#define NG_MAGIC 0x31474E4E
static ngh_t g_ngs; int ng_first(void) { return g_ngs.base > 1950 ? g_ngs.base : 2026; }
static int g_ng_on, g_ng_pct = 100, g_ng_limit = 1, g_ng_log = 1, g_ng_gen = -1, g_ng_day, g_ng_wire; static ngh_t g_ng_new; static int g_ng_pend;
static unsigned g_ng_r = 88172645u; static double ng_u(void) { g_ng_r ^= g_ng_r << 13; g_ng_r ^= g_ng_r >> 17; g_ng_r ^= g_ng_r << 5; return (g_ng_r & 0xFFFFFF) / 16777216.0; }
static int ng_poi(double m) { if (m <= 0) return 0; if (m > 30) m = 30; double L = exp(-m), p = 1; int k = 0; do { k++; p *= ng_u(); } while (p > L); return k - 1; }
static double ng_n01(void) { double s = 0; for (int i = 0; i < 6; i++) s += ng_u(); return (s - 3) * 1.41421356; }
/*NG_CORE*/
/* the number in a database: above 0 as it is, below 0 a range the engine draws from (0xA95833): lowest, how many. The chance that it comes out at t or more */
static const unsigned char NG_LO[21] = { 0, 1, 10, 30, 50, 70, 90, 110, 130, 150, 170, 20, 40, 60, 90, 110, 70, 90, 110, 130, 150 };
static double ng_atleast(int pa, int t) { if (pa > 0 || pa < -20) return pa >= t; if (!pa) return 0; int k = -pa, n = k == 1 ? 20 : k <= 10 ? 31 : k == 11 || k == 12 ? 61 : k == 13 || k == 14 ? 71 : k == 15 ? 81 : 51; double x = (NG_LO[k] + n - t) / (double)n; return x < 0 ? 0 : x > 1 ? 1 : x; }
/* a boy's birth year, counted from the oldest ones -> 0..1 on the way from t0 to t1 */
static double ng_way(int born, int base) { double x = (born - (base - 13)) / 14.0; return x < 0 ? 0 : x > 1 ? 1 : x; }
static double ng_top(int k, double w) { return (NG_T[k].t0 + (NG_T[k].t1 - NG_T[k].t0) * w) * g_ng_pct / 100.0; }
static double ng_reg(int k, double w) { return (NG_T[k].d0 + (NG_T[k].d1 - NG_T[k].d0) * w) * g_ng_pct / 100.0; }
/* potential of one who is good enough: most just so, a star now and then */
static int ng_star(int T) { double x = -16.0 * log(1 - ng_u()); int p = T + (int)x; return p > 196 ? 196 : p; }
static int ng_plain(int k, int T, int lim) { int p = (int)(NG_T[k].mean + 17 * ng_n01()), hi = lim && lim < T ? lim : T - 1; return p < 35 ? 35 + (int)(ng_u() * 10) : p > hi ? hi - (int)(ng_u() * 8) : p; }
/*NG_CORE_END*/
static unsigned char** ng_tab(int off, int* n) { *n = 0; unsigned char* db = *(unsigned char**)VA(0xF815B0); if (!db || !readable(db, 0x120)) return 0; unsigned char* t = *(unsigned char**)(db + off); if (!t || !readable(t, 12)) return 0; unsigned char*** v = *(unsigned char****)(t + 8); if (!v || !readable(v, 8) || !v[0] || v[1] <= v[0]) return 0; *n = (int)(v[1] - v[0]); return readable(v[0], 4u * *n) ? v[0] : 0; }
static int ng_people(void) { unsigned char* db = *(unsigned char**)VA(0xF815B0); return db[0xFC] ? 0x947 : 0; }    /* filler players at the end of the list */
static int ng_nats(unsigned char** o) { int n, m = 0; unsigned char** v = ng_tab(0x24, &n); for (int k = 0; k < NG_N; k++) { o[k] = 0; for (int i = 0; v && i < n; i++) if (v[i] && readable(v[i], 0x80) && *(int*)(v[i] + 0xC) == NG_T[k].uid && *(void**)(v[i] + 0x10)) { o[k] = v[i]; m++; break; } } return m; }
/* the database's limit for players the engine makes, while it is in force (0x4B4E20); 0 = none */
static int ng_lim(int Y) { unsigned char* db = *(unsigned char**)VA(0xF815B0); if (!db || !readable(db, 0x104)) return 0; int y = *(unsigned short*)(db + 0xFE), p = *(short*)(db + 0x100); return y >= 1 && y <= 9998 && Y <= y && p >= 1 && p <= 199 ? p : 0; }
static int ng_born(unsigned char* P) { int y = *(unsigned short*)(P + 0x52); return y > 1900 ? y : *(unsigned short*)(P + 0x6E); }
static unsigned char* ng_pd(unsigned char* P) { if (!P || !readable(P, 0x84)) return 0; unsigned char* d = *(unsigned char**)(P + 0x24); return d && readable(d, 0x54) ? d : 0; }
static short* ng_kept(int id) { unsigned char* t = *(unsigned char**)VA(0xFA2C18); return t && id >= 0 && readable(t + id * 28, 28) ? (short*)(t + id * 28 + 0x18) : 0; }   /* a potential the limit has cut is kept there */
static int ng_pa(unsigned char* pd) { int p = *(short*)(pd + 0xE); short* o = ng_kept(*(int*)(pd + 8)); return o && *o > p && *o <= 200 ? *o : p; }
/* H[p] = players of these birth years expected at p or better; T = where NG_ALL a year are left */
static int ng_level(const double* H, int years) { for (int p = 160; p > 110; p--) if (H[p] / years >= NG_ALL) return p; return 111; }

/* ---- 1. a new career ---- */
typedef unsigned char* (__stdcall *ng_make_fn)(int, void*, void*, int, int, int, int);    /* at a club, club, nation, age (0 = the engine's), and up to so many more years, potential, position (0 = by chance) */
static unsigned char* ng_child(unsigned char* nat, int age, int pa, int Y, int over) { unsigned char* P = ((ng_make_fn)VA(0x9416F0))(0, 0, nat, age < 1 ? 1 : age, 0, 60, 0), *pd = ng_pd(P); if (!pd) return 0; if (age < 1) { *(unsigned short*)(P + 0x52) = (unsigned short)Y; *(unsigned short*)(P + 0x6E) = (unsigned short)Y; }
    *(short*)(pd + 0xE) = (short)pa; if (over) *(int*)(P + 0x40) &= ~8; return P; }      /* 8: made by the engine, the limit is for these (0x4C1D6B) */
static void ng_seed(void) { int Y = *(unsigned short*)VA(0xFDA048), n, w = 0; g_ng_pend = 0; unsigned char *N[64], **v = ng_tab(0x44, &n); if (!v || Y < 1950 || Y > 2150 || !ng_nats(N)) { logf_("next generation: no nations or no year here, nothing made"); return; } n -= ng_people(); g_ng_r ^= (rnd(0x7FFFFFFF) << 1 | 1); if (!g_ng_r) g_ng_r = 1;
    static double H[2][202], B[2][64]; int kids = 0; memset(H, 0, sizeof H); memset(B, 0, sizeof B); unsigned char* last = 0; int lk = -1;
    for (int pass = 0, T[2] = { 0, 0 }; pass < 2; pass++) { for (int i = 0; i < n; i++) { unsigned char *P = v[i], *d = ng_pd(P); if (!d) continue; int a = Y - ng_born(P), g = a >= 0 && a <= 13 ? 0 : a >= 19 && a <= 31 ? 1 : -1; if (g < 0) continue; int pa = *(short*)(d + 0xE); if (!pass) { kids += !g; if (pa > -21) for (int p = 100; p <= 170; p++) H[g][p] += ng_atleast(pa, p); continue; }
            unsigned char* na = *(unsigned char**)(P + 0x1C); if (na != last) { last = na; lk = -1; for (int k = 0; k < NG_N; k++) if (N[k] && N[k] == na) lk = k; } if (lk >= 0) B[g][lk] += ng_atleast(pa, T[g]) / (g ? 13 : 14); }
        if (!pass) { w = kids > 2500; T[0] = ng_level(H[0], 14); T[1] = ng_level(H[1], 13); g_ng_new.T = 0; memset(&g_ng_new, 0, sizeof g_ng_new); g_ng_new.T = w ? T[0] : T[1]; if (g_ng_new.T < 118) g_ng_new.T = 118; } }
    int T = g_ng_new.T, L = ng_lim(Y), cut = g_ng_limit && L && L < T, made = 0, tops = 0; const double* b = B[w ? 0 : 1]; logf_("next generation: %d in the database are 13 or younger; the NHL starts at potential %d; limit for players the game makes: %d%s", kids, T, L, L && !g_ng_limit ? " (not used here, limit=0)" : "");
    for (int k = 0; k < NG_N; k++) { if (!N[k]) continue; ngs_t* s = &g_ng_new.n[k]; for (int c = 0; c < NG_YRS && made < NG_MAX; c++) { int born = Y - 13 + c; double x = ng_way(born, Y), need = ng_top(k, x) - b[k], floor_ = 0.15 * ng_top(k, x); if (need < floor_) need = floor_; int t = ng_poi(cut ? NG_LIMF * need : need), d = ng_poi(ng_reg(k, x));
            for (int j = 0; j < t + d; j++) { int pa = j >= t ? ng_plain(k, T, cut ? L : 0) : cut ? L - (int)(ng_u() * 7) : ng_star(T); if (g_ng_limit && L && pa > L) pa = L; if (!ng_child(N[k], 13 - c, pa, Y, L && pa > L)) continue; made++; if (j < t) { s->top++; tops++; if (!L) g_ng_new.cohort[c]++; } else s->reg++; } }
        if (g_ng_log) logf_("  nation %d: %d + %d boys, the database has %.2f a year good enough for the NHL", NG_T[k].uid, s->top, s->reg, b[k]); }
    g_ng_new.base = Y; g_ng_new.seeded = 1; g_ng_pend = 1; logf_("next generation: %d boys of 13 and younger in %d birth years, %d of them with a chance of the NHL", made, NG_YRS, tops); }
static __attribute__((force_align_arg_pointer)) int __fastcall ng_extra(void* db, void* edx, int quiet) { int r = ((int (__fastcall*)(void*, void*, int))VA(0x4B90D0))(db, edx, quiet); if (g_ng_on && !quiet) ng_seed(); return r; }

/* ---- 2. a record becomes free ---- */
static int ng_giver(int uid, int top) { switch (uid) { case 46: case 216: return 100; case 171: return 90; case 200: return top ? 55 : 80; case 79: case 61: return top ? 35 : 70; } return 0; }
static __attribute__((force_align_arg_pointer)) int __fastcall ng_create(void* m, void* edx, unsigned char* P) { typedef int (__fastcall *cr_fn)(void*, void*, unsigned char*); cr_fn f = (cr_fn)VA(0x93D130); if (!g_ng_on || g_load_pending || g_ng_gen != g_sf_gen || !P || !readable(P, 0x84) || !readable(m, 0x4C) || *(void**)(P + 0x34)) return f(m, edx, P);
    int* e = *(int**)((unsigned char*)m + 0x40); int nd, nn, hit = -1, pa = 0, top = 0, Y = *(unsigned short*)VA(0xFDA048), old = 0; unsigned char **dv = ng_tab(0x4C, &nd), **nv = ng_tab(0x24, &nn), *row = *(unsigned char**)VA(0xFA2C20), *to = 0, *from = 0, *d = 0;
    if (dv && nv && row && readable(row + *(int*)(P + 8) * 0x34, 0x34) && row[*(int*)(P + 8) * 0x34 + 0x16] && e && readable(e, 16) && e[0] >= 0 && e[0] < nd && e[1] >= 0 && e[1] < nn && (from = nv[e[1]]) != 0 && (d = dv[e[0]]) != 0 && readable(d, 0x20)) { short* kp = ng_kept(e[0]); pa = *kp > 0 ? *kp : *(short*)(d + 0xE); int uid = *(int*)(from + 0xC), T = g_ngs.T, L = ng_lim(Y), cut = g_ng_limit && L && L < T;
        if (kp && ng_giver(uid, 0) && Y >= g_ngs.base + 3) { top = pa >= (cut ? L - 6 : T); if (ng_u() * 100 < ng_giver(uid, top) * (top ? 0.40 : 0.25)) { int s = 0, x; for (int k = 0; k < NG_N; k++) { x = top ? g_ngs.n[k].qt : g_ngs.n[k].qd; if (x > 0 && (top || abs(pa - NG_T[k].mean) <= 30)) s += x; } x = s ? (int)(ng_u() * s) : -1;
                for (int k = 0; s && k < NG_N && hit < 0; k++) { int q = top ? g_ngs.n[k].qt : g_ngs.n[k].qd; if (q <= 0 || (!top && abs(pa - NG_T[k].mean) > 30)) continue; if (x < q) hit = k; x -= q; } if (hit >= 0) { unsigned char* N[64]; ng_nats(N); to = N[hit]; if (!to) hit = -1; } } }
        if (hit < 0 && kp && g_ngs.debt > 0 && !L && pa >= T && ng_giver(uid, 1) && ng_u() < 0.4) { g_ngs.debt--; *kp = 0; *(short*)(d + 0xE) = (short)(80 + (int)(ng_u() * 35)); }      /* the talent has moved to a smaller nation, it was not added */
        if (hit >= 0) { e[1] = *(int*)(to + 8); e[2] = -1; old = *(int*)(to + 0x60); if (old < 200) *(int*)(to + 0x60) = 1; } }    /* 1: the engine does not pass him on to a nation of the same size */
    int r = f(m, edx, P); if (hit < 0) return r; if (old < 200) *(int*)(to + 0x60) = old; if (*(unsigned char**)(P + 0x1C) == to) { ++*(int*)(to + 0x60); if (*(int*)(from + 0x60) > 1) --*(int*)(from + 0x60); }
    ngs_t* s = &g_ngs.n[hit]; if (top) { s->qt--; s->ctop++; } else s->qd--; s->came++; unsigned char* pd = ng_pd(P); if (top && pd && !g_ng_limit && ng_lim(Y) && pa > *(short*)(pd + 0xE)) { *(short*)(pd + 0xE) = (short)(pa > 196 ? 196 : pa); short* kp = ng_kept(*(int*)(pd + 8)); if (kp) *kp = 0; }
    if (g_ng_log && top && pd) logf_("next generation: nation %d has a new talent (%d), born %d, potential %d", NG_T[hit].uid, *(int*)(P + 8), *(unsigned short*)(P + 0x52), *(short*)(pd + 0xE)); return r; }

/* ---- once a year ---- */
static int ng_rank(unsigned char* nat) { unsigned char *t = *(unsigned char**)VA(0xFA25C8), *q = t && readable(t, 0x40) ? *(unsigned char**)(t + 0x1C) : 0, *a = q && readable(q, 4) ? *(unsigned char**)q : 0; int i = *(int*)(nat + 8); return a && i >= 0 && readable(a + i * 0x2C, 0x2C) ? *(short*)(a + i * 0x2C + 0x10) : 0; }
/* how the last year's Worlds, U20 Worlds and ranking change the inflow; it fades by a fifth a year */
static float ng_mood(float m, int r0, int r1, const signed char* l0, const signed char* l1) { double x = 1 + 0.8 * (m - 1); if (r0 > 0 && r1 > 0) x += 0.5 * (r0 - r1) / (r1 + 4.0); for (int i = 0; i < 2; i++) if (l0[i] > 0 && l1[i] > 0) x += 0.10 * (l0[i] - l1[i]); return (float)(x < 0.6 ? 0.6 : x > 1.6 ? 1.6 : x); }
static void ng_year(int Y) { int n; unsigned char *N[64], **v = ng_tab(0x44, &n); if (!v || !ng_nats(N)) return; n -= ng_people(); static double R[64]; memset(R, 0, sizeof R); static int A[64][3]; memset(A, 0, sizeof A); int all = 0, sum = 0;
    if (!g_ngs.T) { static double H[202]; memset(H, 0, sizeof H); for (int i = 0; i < n; i++) { unsigned char* d = ng_pd(v[i]); if (!d) continue; int a = Y - ng_born(v[i]); if (a < 17 || a > 30) continue; int pa = ng_pa(d); if (pa > 200) pa = 200; for (int p = 100; p <= pa; p++) H[p]++; } g_ngs.T = ng_level(H, 14); if (g_ngs.T < 118) g_ngs.T = 118; }
    unsigned char* last = 0; int lk = -1, T = g_ngs.T, L = ng_lim(Y), cut = g_ng_limit && L && L < T; for (int i = 0; i < n; i++) { unsigned char *P = v[i], *d = ng_pd(P); if (!d) continue; int a = Y - ng_born(P), pa = *(short*)(d + 0xE); if (a < 14 || a > 21) continue; all += pa >= T; unsigned char* na = *(unsigned char**)(P + 0x1C); if (na != last) { last = na; lk = -1; for (int k = 0; k < NG_N; k++) if (N[k] && N[k] == na) lk = k; } if (lk < 0) continue; A[lk][0]++; A[lk][1] += pa >= T; if (pa > A[lk][2]) A[lk][2] = pa; R[lk] += pa >= T ? 0.125 : cut && pa >= L - 6 ? 0.125 / NG_LIMF : 0; }
    int born = Y - 16, gap = born < g_ngs.base - 13, own = g_ngs.seeded && born <= g_ngs.base; double x = ng_way(born, g_ngs.base);
    for (int k = 0; k < NG_N; k++) { if (!N[k]) continue; ngs_t* s = &g_ngs.n[k]; int r = ng_rank(N[k]); signed char lv[2] = { (signed char)N[k][0x7C], (signed char)N[k][0x79] }; if (!s->mom) s->mom = 1; else s->mom = ng_mood(s->mom, s->rank, r, s->lev, lv); s->rank = (short)r; memcpy(s->lev, lv, 2); if (gap) continue;
        double want = ng_top(k, x), t = own ? want * (s->mom - 1) : want * s->mom - R[k], fl = 0.1 * want, reg = ng_reg(k, x); if (!own && t < fl) t = fl; int a = ng_poi(cut ? NG_LIMF * t : t), b = ng_poi(own ? reg * (s->mom - 1) : reg * s->mom); s->qt += a; s->qd += b; if (s->qt > a + 3) s->qt = (short)(a + 3); if (s->qd > 2 * b + 4) s->qd = (short)(2 * b + 4); sum += a + b;
        if (g_ng_log) logf_("NEWGEN %d nation %d: aged 14-21 %d, NHL level %d, best %d; ranked %d, results x%.2f; new places %d + %d", Y, NG_T[k].uid, A[k][0], A[k][1], A[k][2], r, s->mom, a, b); }
    if (g_ngs.seeded) { int c = Y - 15 - (g_ngs.base - 13); if (c >= 0 && c < NG_YRS) g_ngs.debt += g_ngs.cohort[c]; } logf_("NEWGEN %d: first year %d%s, NHL level %d, %d of that level aged 14-21 in the world, %d records may change nation, %d to give back", Y, g_ngs.base, g_ngs.seeded ? "" : " (older career)", T, all, sum, g_ngs.debt); }

/* ---- the file, one per save ---- */
static int ng_good(const ngh_t* h) { if (h->magic != NG_MAGIC || h->size != (int)sizeof *h || h->base < 1950 || h->base > 2200 || h->year < h->base || h->year > 2300 || h->T < 100 || h->T > 200 || h->debt < 0 || h->debt > 2000) return 0; for (int k = 0; k < 64; k++) if (!(h->n[k].mom >= 0 && h->n[k].mom <= 2) || h->n[k].qt < 0 || h->n[k].qd < 0) return 0; return 1; }
static void ng_load(int Y) { memset(&g_ngs, 0, sizeof g_ngs); FILE* f = sf_open("modern_newgen"); if (f) { ngh_t h; if (fread(&h, sizeof h, 1, f) == 1 && ng_good(&h)) g_ngs = h; fclose(f); g_ng_pend = 0; } else if (g_ng_pend && !sf_named()) { g_ngs = g_ng_new; g_ng_pend = 0; } else g_ng_pend = 0;
    if (!g_ngs.base || g_ngs.base > Y) { memset(&g_ngs, 0, sizeof g_ngs); g_ngs.base = Y; } if (g_ngs.year > Y) g_ngs.year = Y; if (g_log) fprintf(g_log, "NEWGENSAVE tag=%s first year %d seeded %d level %d\n", g_save_tag, g_ngs.base, g_ngs.seeded, g_ngs.T); }
static int ng_sync(void) { int day, Y = *(unsigned short*)VA(0xFDA048); if (!role_date(&day) || Y < 1950 || Y > 2300) return 0; if (g_ng_gen != g_sf_gen || day < g_ng_day) { g_ng_gen = g_sf_gen; ng_load(Y); } g_ng_day = day; return Y; }
void newgen_loaded(void) { if (g_ng_on) ng_sync(); }
void newgen_daily(void) { int Y; if (!g_ng_on || g_load_pending || !(Y = ng_sync()) || g_ngs.year == Y) return; g_ngs.year = Y; ng_year(Y); }
void newgen_saved(void) { if (!g_ng_on || g_ng_gen != g_sf_gen) return; FILE* f = sf_create("modern_newgen"); if (!f) return; g_ngs.magic = NG_MAGIC; g_ngs.size = sizeof g_ngs; sf_commit(f, fwrite(&g_ngs, sizeof g_ngs, 1, f) == 1); }
/* after relations_install: with births on, family.inc has the two calls of 0x93D130 already and goes through ng_create (FAM_CREATE) */
static int g_fam_on; static void newgen_install(void) { g_ng_on = 0; if (!g_ini[0] || !g_exe_base || !GetPrivateProfileIntA("newgen", "enabled", 1, g_ini)) { logf_("next generation: stock"); return; } g_ng_pct = GetPrivateProfileIntA("newgen", "pct", 100, g_ini); if (g_ng_pct < 0) g_ng_pct = 0; if (g_ng_pct > 300) g_ng_pct = 300; g_ng_limit = GetPrivateProfileIntA("newgen", "limit", 1, g_ini) != 0; g_ng_log = GetPrivateProfileIntA("newgen", "log", 1, g_ini) != 0;
    static const unsigned char S1[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, S2[6] = { 0x83, 0xEC, 0x40, 0x53, 0x55, 0x56 }; if (memcmp(VA(0x9416F0), S1, 6) || memcmp(VA(0x93D130), S2, 6)) { logf_("next generation: another program version, stock"); return; }
    unsigned char* b = (unsigned char*)g_exe_base; int k = g_fam_on ? 2 : patch_call(b, 0x534090, 0x53D130, (void*)ng_create, "a new player: from which nation (0x934090)") + patch_call(b, 0x5340A0, 0x53D130, (void*)ng_create, "a new player, no record given (0x9340A0)"); int s = patch_call(b, 0x576120, 0xB90D0, (void*)ng_extra, "new career: boys of the smaller nations (0x976120)");
    g_ng_on = k == 2 || s; logf_("next generation of the smaller nations: %s, %d%%, new career %d, later years %d, the database's limit %s", g_ng_on ? "on" : "off", g_ng_pct, s, k == 2, g_ng_limit ? "kept" : "not used"); }

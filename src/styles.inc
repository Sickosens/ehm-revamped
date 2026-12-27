/* Club styles that change over time (out/STYLES_MAP.md).
   Before this file a club had no style of its own: roles.inc read a system off the head coach, the GM and the roster, and the trade values followed the coach's
   attributes (ident_mult_x1000). A new coach changed everything overnight and nothing of the old club was left; the draft and free agency did not know a style at all.
   Here every club keeps one, saved with the career: four numbers against the other clubs of its league (heavy / skilled / fast / defensive). Once a month it moves a small
   step towards what the people in charge and the players stand for:
     - the head coach's own hockey, more so the longer he is there
     - the GM's idea of a team
     - the players the club is built around: its best ones, and the young stars with the highest ceiling
   A settled club that wins hardly moves. A new coach, a new GM and above all a rebuild open the door. Nobody looks at who won the Cup.
   Who reads it: the choice of the system (roles.inc, and so systems.inc), trade values, free agents, waivers, the draft and the search for a head coach: a few percent
   each, only between players and coaches who are close anyway. So the roster follows over some summers.
   A human club: the style is read from the system he plays and the players he has. It is shown, nothing is ever done with it.
   v2 (out/IDENTITY_MAP.md): the four numbers are the same, but the name comes from the combination: a club can be fast AND defensive. In a new career the 32 NHL clubs (and two college teams) start from how
   they really play in December 2026; after that only coach, GM, core players and rebuilds move them.
   Needs roles.inc, systems.inc, staff.inc, staffrole_ui.inc. [styles] enabled=1 pct=100 log=1 real=1 (researched start) names=1 (combined names) */
enum { CSA_GRIT, CSA_SKILL, CSA_SPEED, CSA_DEF, CSA_N }; enum { CSK_BAL, CSK_HEAVY, CSK_SKILL, CSK_FAST, CSK_DEF, CSK_OLD, CSK_FD = CSK_OLD, CSK_HD, CSK_SD, CSK_FS, CSK_HS, CSK_HF, CSK_N };   /* the first five are in old files */
static const char* const CS_NAME[CSK_N] = { "Balanced", "Heavy", "Skilled", "Fast", "Defensive", "Fast and defensive", "Heavy and defensive", "Skilled and defensive", "Fast and skilled", "Heavy and skilled", "Heavy and fast" };
static const unsigned char CS_MASK[CSK_N] = { 0, 1, 2, 4, 8, 12, 9, 10, 6, 3, 5 };   /* which of the four numbers are in the name: bit k = number k */
#define CSF_V2 1     /* flags: named by the combination */
#define CSF_REAL 2   /* started from the researched table */
typedef struct { int club, day, hc, gm; float x[CSA_N]; short hcy, gmy, turn, made, reb; unsigned char kind, was, human, flags; } cst_t;   /* club = id + 1; hcy, gmy = days / 30 with this coach, GM; turn = season of the last change, 0 none; reb = months of rebuilding */
#define CST_TAB 8192
static cst_t g_cst[CST_TAB]; static int g_cst_real = 1, g_cst_names = 1, cst_kind(const float* x, int cur); static int g_cst_on, g_cst_pct = 100, g_cst_log = 1, g_cst_sg = -1, g_cst_cnt; static unsigned g_cst_gen;
static double cst_c(double v, double a, double b) { return !(v > a) ? a : v > b ? b : v; }
static cst_t* cst_rec(int club, int make) { if (club < 0) return 0; unsigned h = ((unsigned)(club + 1) * 2654435761u) >> 19; for (int i = 0; i < 64; i++) { cst_t* e = &g_cst[(h + i) & (CST_TAB - 1)]; if (e->club == club + 1) return e; if (!e->club) { if (!make || g_cst_cnt > CST_TAB * 3 / 4) return 0; memset(e, 0, sizeof *e); e->club = club + 1; e->hc = e->gm = -2; g_cst_cnt++; return e; } } return 0; }
/* ---- file ---- */
#define CST_VER 0x31545343   /* "CST1" */
static void styles_saved(void) { if (!g_cst_on || g_cst_sg != g_sf_gen) return; FILE* f = sf_create("modern_styles"); if (!f) return; int h[3] = { CST_VER, sizeof(cst_t), 0 }; for (int i = 0; i < CST_TAB; i++) h[2] += g_cst[i].club > 0; int ok = fwrite(h, sizeof h, 1, f) == 1; for (int i = 0; i < CST_TAB && ok; i++) if (g_cst[i].club > 0) ok = fwrite(&g_cst[i], sizeof(cst_t), 1, f) == 1; sf_commit(f, ok); }
static int cst_ok(const cst_t* r) { if (r->club <= 0 || r->kind >= CSK_N || r->was >= CSK_N) return 0; for (int k = 0; k < CSA_N; k++) if (!(r->x[k] > -4 && r->x[k] < 4)) return 0; return 1; }
static void cst_load(int day) { memset(g_cst, 0, sizeof g_cst); g_cst_cnt = 0; g_cst_gen++; FILE* f = sf_open("modern_styles"); int n = 0; if (f) { int h[3]; cst_t r; if (fread(h, sizeof h, 1, f) == 1 && h[0] == CST_VER && h[1] == (int)sizeof r && h[2] >= 0 && h[2] <= CST_TAB) for (int i = 0; i < h[2] && fread(&r, sizeof r, 1, f) == 1; i++) if (cst_ok(&r)) { cst_t* e = cst_rec(r.club - 1, 1); if (e) { *e = r; if (e->day > day) e->day = day; n++; if (!(e->flags & CSF_V2) != !g_cst_names || e->kind >= (g_cst_names ? CSK_N : CSK_OLD)) { int k = cst_kind(e->x, e->kind); if (k != e->kind) { e->kind = e->was = (unsigned char)k; e->turn = 0; } if (e->was >= (g_cst_names ? CSK_N : CSK_OLD)) e->was = e->kind; e->flags = (unsigned char)((e->flags & ~CSF_V2) | (g_cst_names ? CSF_V2 : 0)); } } }   /* a file from before the combined names: the numbers stay, only the name is read again */ fclose(f); }
    if (g_log) fprintf(g_log, "STYLESAVE tag=%s clubs=%d\n", g_save_tag, n); }
static int cst_sync(int* day) { int s = role_date(day); if (!s) return 0; if (g_cst_sg != g_sf_gen) { g_cst_sg = g_sf_gen; cst_load(*day); } return s; }
void styles_loaded(void) { int d; if (g_cst_on) cst_sync(&d); }
/* ---- what people and players stand for ---- */
/* the hockey a coach or GM believes in, from his own attributes: attacking, physical, directness, discipline, free roles, tactics */
static int cst_man(unsigned char* P, double* o) { memset(o, 0, sizeof(double) * CSA_N); if (!P || !readable(P, 0x80) || npd_attr(P, 0) < 0 || npd_attr(P, 22) <= 0) return 0; double a = (rattr(P, 0, 60) - 60) / 22, ph = (rattr(P, 22, 60) - 60) / 22, di = (rattr(P, 3, 50) - 50) / 18, ds = (rattr(P, 4, 60) - 60) / 18, fr = (rattr(P, 5, 52) - 52) / 25, ta = (rattr(P, 14, 60) - 60) / 25;
    o[CSA_GRIT] = .75 * ph + .20 * ds + .12 * di; o[CSA_SKILL] = .65 * a + .25 * fr - .25 * ph; o[CSA_SPEED] = .55 * di + .35 * a; o[CSA_DEF] = -.60 * a + .30 * ds - .20 * fr + .15 * ta; if (g_cst_names) { o[CSA_SPEED] = .70 * di + .15 * a; o[CSA_DEF] = -.45 * a + .30 * ds - .15 * fr + .30 * ta; }   /* a coach who defends does not have to be slow: pace is directness more than attacking, and a good tactician defends with any style */ for (int k = 0; k < CSA_N; k++) o[k] = cst_c(o[k], -3, 3); return 1; }
/* the shape of one player against the usual one at his level: not how good he is */
static int cst_shape(unsigned char* pd, double* o) { if (!pd || !readable(pd, 0x60) || pd[0x1F] >= 15) return 0; rprof_t q, u; role_prof(pd, &q); role_usual((q.grit + q.skill + q.speed + q.def) / 4, &u); o[0] = cst_c((q.grit - u.grit) / 11, -1.6, 1.6); o[1] = cst_c((q.skill - u.skill) / 9, -1.6, 1.6); o[2] = cst_c((q.speed - u.speed) / 10, -1.6, 1.6); o[3] = cst_c((q.def - u.def) / 10, -1.6, 1.6); return 1; }
typedef struct { double core[CSA_N], team[CSA_N], hc[CSA_N], gm[CSA_N], conf; int ok, hhc, hgm; unsigned char* star; } cst_in;
/* the players a club is built around: the best of the big club and the young ones with the highest ceiling (all it has under contract), eight at most */
static void cst_club(unsigned char* club, const plan_t* p, int reb, cst_in* o) { memset(o, 0, sizeof *o); struct { double w; unsigned char* P; } B[8]; int nb = 0; if (!readable(club, 0xAC + 75 * 4)) return; double lv = p->lvl > 40 ? p->lvl : 130, W = 0;
    for (int r = 0; r < 75; r++) { unsigned char* P = *(unsigned char**)(club + 0xAC + r * 4); if (!P || !readable(P, 0x80)) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60) || pd[0x1F] >= 15) continue; int ca = *(short*)(pd + 12), pa = *(short*)(pd + 14), age = person_age(P) + (p->junior ? 6 : 0);
        double w = cst_c((ca - lv + 2) / 20.0, 0, 3) * (age >= 32 ? .35 : age >= 29 ? .75 : 1), f = age <= 24 ? cst_c((pa - lv - 16) / 18.0, 0, 3) * (age <= 21 ? .9 : 1) : 0; w += f * (reb ? 1.5 : .8); if (w <= .05) continue; int j = nb < 8 ? nb++ : B[7].w < w ? 7 : -1; if (j < 0) continue; while (j > 0 && B[j - 1].w < w) { B[j] = B[j - 1]; j--; } B[j].w = w; B[j].P = P; }
    for (int i = 0; i < nb; i++) { double d[CSA_N]; if (!cst_shape(*(unsigned char**)(B[i].P + 0x24), d)) continue; for (int k = 0; k < CSA_N; k++) o->core[k] += B[i].w * d[k]; W += B[i].w; } if (W > 0) for (int k = 0; k < CSA_N; k++) o->core[k] /= W; o->conf = cst_c(W / 4, 0, 1); o->star = nb ? B[0].P : 0;
    static rp_t men[18]; int m = sy_men(club, men); sysh_t h = sy_shape(men, m); if (!h.n) return; o->team[0] = h.g; o->team[1] = h.k; o->team[2] = h.s; o->team[3] = h.d; o->hhc = cst_man(*(unsigned char**)(club + 0xA4), o->hc); o->hgm = cst_man(*(unsigned char**)(club + 0x9C), o->gm); o->ok = 1; }
/* against the rest of the league: the average club is 0 on every line, one step = one standard deviation. So a league as a whole never drifts to one style */
static void cst_std(double (*v)[CSA_N], const int* have, int n) { for (int k = 0; k < CSA_N; k++) { double m = 0, s = 0; int c = 0; for (int i = 0; i < n; i++) if (have[i]) { m += v[i][k]; c++; } if (!c) continue; m /= c; for (int i = 0; i < n; i++) if (have[i]) s += (v[i][k] - m) * (v[i][k] - m); s = sqrt(s / c); if (s < .12) s = .12; for (int i = 0; i < n; i++) v[i][k] = have[i] ? cst_c((v[i][k] - m) / s, -2, 2) : 0; } }
/* in the database fast teams defend worse (-.6 between the two, NHL), because the numbers describe a mixture. A club is called defensive for how it defends at the pace it plays, or fast AND defensive could hardly happen */
static void cst_pace(double (*v)[CSA_N], const int* have, int n) { if (g_cst_names) for (int i = 0; i < n; i++) if (have[i]) v[i][CSA_DEF] = cst_c((v[i][CSA_DEF] + .35 * v[i][CSA_SPEED]) / .85, -2, 2); }
/* what the numbers add up to. The present one is kept until another is clearly ahead. Two sides make the name when the second is at least about 60% of the first; half is enough for defence with speed or skill, which players and coaches seldom have together */
static int cst_kind(const float* x, int cur) { double v[CSK_N] = { .50, x[0], .85 * x[1] + .15 * x[2] - .15 * x[0], .85 * x[2] + .15 * x[1], x[3] }; int n = g_cst_names ? CSK_N : CSK_OLD; if (g_cst_names) for (int k = 0; k < CSA_N; k++) v[k + 1] = x[k]; for (int i = CSK_OLD; i < n; i++) for (int k = 0; k < CSA_N; k++) if (CS_MASK[i] >> k & 1) v[i] += (i == CSK_FD || i == CSK_SD ? .67 : .62) * x[k]; if (cur >= 0 && cur < n) v[cur] += .14 + .02 * !g_cst_names; int b = 0; for (int i = 1; i < n; i++) if (v[i] > v[b]) b = i; return b; }
/* ---- how the clubs really play: grit, skill, speed (pace), defence against the league, and how sure that is. From numbers and reports read on Dec 24 2026 (bench/identity/nhl_styles.csv has the sources): hits; quality of
   chances and finishing; skating bursts and shot volume; expected goals and shot attempts against. A start value only: it is mixed with what coach, GM and roster of the career say, less of it when another man is head coach ---- */
typedef struct { const char *club, *coach; float x[CSA_N], conf; } csr_t;
static const csr_t CS_REAL[] = {
    { "NEW JERSEY DEVILS", "KEEFE", { -1.67f, 1.53f, 0.27f, 0.64f }, 0.75f },
    { "NEW YORK ISLANDERS", "DEBOER", { 0.48f, -0.34f, 0.54f, -0.69f }, 0.60f },
    { "NEW YORK RANGERS", "SULLIVAN", { 1.07f, -0.79f, -0.55f, 0.24f }, 0.70f },
    { "PHILADELPHIA FLYERS", "TOCCHET", { 0.41f, 0.22f, -1.75f, 0.06f }, 0.75f },
    { "PITTSBURGH PENGUINS", "MUSE", { -2.00f, 0.44f, 0.49f, 0.10f }, 0.70f },
    { "BOSTON BRUINS", "STURM", { -0.04f, 0.93f, -1.20f, -0.00f }, 0.70f },
    { "BUFFALO SABRES", "RUFF", { -0.87f, 1.34f, 1.01f, -0.32f }, 0.70f },
    { "MONTREAL CANADIENS", "ST. LOUIS", { 0.14f, -0.65f, 0.61f, 0.42f }, 0.70f },
    { "OTTAWA SENATORS", "GREEN", { 0.62f, 0.70f, -1.10f, 1.44f }, 0.80f },
    { "TORONTO MAPLE LEAFS", "HILLER", { -0.47f, -0.95f, 1.10f, -0.10f }, 0.55f },
    { "CAROLINA HURRICANES", "BRIND'AMOUR", { -0.15f, 0.59f, 1.56f, 1.98f }, 0.90f },
    { "FLORIDA PANTHERS", "MAURICE", { 2.00f, -1.15f, -1.71f, 1.76f }, 0.85f },
    { "TAMPA BAY LIGHTNING", "COOPER", { -0.03f, 0.27f, 0.65f, 0.67f }, 0.70f },
    { "WASHINGTON CAPITALS", "CARBERY", { -0.25f, 1.46f, -0.61f, 0.43f }, 0.70f },
    { "CHICAGO BLACKHAWKS", "BLASHILL", { -1.56f, -0.56f, -0.74f, -1.14f }, 0.70f },
    { "DETROIT RED WINGS", "MCLELLAN", { 0.41f, -1.41f, 0.97f, 0.20f }, 0.70f },
    { "NASHVILLE PREDATORS", "BRUNETTE", { 0.28f, 0.16f, 0.60f, -1.40f }, 0.70f },
    { "ST. LOUIS BLUES", "MONTGOMERY", { -0.91f, 1.63f, -1.05f, -1.19f }, 0.70f },
    { "CALGARY FLAMES", "HUSKA", { 0.15f, -1.65f, 0.87f, -1.58f }, 0.70f },
    { "COLORADO AVALANCHE", "BEDNAR", { -1.93f, 1.37f, 1.88f, -0.24f }, 0.85f },
    { "EDMONTON OILERS", "BABCOCK", { 1.15f, -1.25f, 1.00f, 0.85f }, 0.60f },
    { "VANCOUVER CANUCKS", "MALHOTRA", { 0.46f, -1.15f, -1.07f, -0.50f }, 0.55f },
    { "ANAHEIM DUCKS", "QUENNEVILLE", { 1.10f, -0.12f, 0.47f, -0.43f }, 0.70f },
    { "DALLAS STARS", "GULUTZAN", { -0.65f, 0.95f, -1.71f, 1.49f }, 0.70f },
    { "LOS ANGELES KINGS", "LAVIOLETTE", { -0.52f, -0.30f, 0.02f, -0.34f }, 0.45f },
    { "SAN JOSE SHARKS", "WARSOFSKY", { 0.65f, -1.32f, 0.29f, -0.89f }, 0.70f },
    { "COLUMBUS BLUE JACKETS", "BOWNESS", { 0.21f, -0.37f, -0.45f, -1.11f }, 0.55f },
    { "MINNESOTA WILD", "HYNES", { -0.00f, 0.16f, -1.04f, 1.26f }, 0.70f },
    { "WINNIPEG JETS", "ARNIEL", { 0.36f, 0.84f, -0.59f, -1.46f }, 0.70f },
    { "VEGAS GOLDEN KNIGHTS", "CRAIG", { -0.24f, -0.65f, 0.14f, 0.94f }, 0.50f },
    { "SEATTLE KRAKEN", "LAMBERT", { -0.03f, 1.40f, -0.36f, -1.78f }, 0.55f },
    { "UTAH MAMMOTH", "TOURIGNY", { 1.47f, -1.36f, 1.49f, 0.68f }, 0.70f },
};
static const csr_t CS_REAL2[] = {   /* college teams with evidence: a hard forecheck and pride in defending; the puck and few attempts against */
    { "UNIVERSITY OF DENVER PIONEERS", "CARLE", { .4f, 0, .4f, .8f }, .50f }, { "QUINNIPIAC UNIVERSITY BOBCATS", "PECKNOLD", { -.2f, .5f, 0, .8f }, .45f } };
/* letters only, so accents, dots and apostrophes do not matter. tail = the end of a is enough (a last name) */
static void cst_abc(const char* s, char* o, int n) { int k = 0; for (; *s && k < n - 1; s++) { char c = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s; if (c >= 'A' && c <= 'Z') o[k++] = c; } o[k] = 0; }
static int cst_same(const char* a, const char* b, int tail) { char x[64], y[64]; cst_abc(a, x, 64); cst_abc(b, y, 64); int n = (int)strlen(x), m = (int)strlen(y); return m > 2 && (tail ? n >= m && !strcmp(x + n - m, y) : !strcmp(x, y)); }
static const csr_t* cst_real(unsigned char* club, int season, double* w) { if (!g_cst_real || season < 2025 || season > 2027) return 0; int nhl = club_is_nhl(club); const csr_t* t = nhl ? CS_REAL : CS_REAL2; int n = nhl ? (int)(sizeof CS_REAL / sizeof *t) : (int)(sizeof CS_REAL2 / sizeof *t); char nm[4][64], hn[48] = "";
    for (int k = 0; k < 4; k++) text_ascii(*(unsigned char**)(club + 0x244 + 4 * k), nm[k], 64); for (int i = 0; i < n; i++) { int hit = 0; for (int k = 0; k < 4 && !hit; k++) hit = cst_same(nm[k], t[i].club, 0); if (!hit) continue; unsigned char* H = *(unsigned char**)(club + 0xA4); if (H && readable(H, 0x84)) name_ascii(H, hn, sizeof hn); *w = t[i].conf * (cst_same(hn, t[i].coach, 1) ? .90 : .40); return &t[i]; } return 0; }
/* the style a human GM plays, from systems.inc (his tactics screen) */
static const float CS_SYS[SY_N][CSA_N] = { { 0, 0, 0, 0 }, { -.1f, -.5f, -.3f, 1.4f }, { 1.4f, -.5f, .1f, .1f }, { -.3f, .8f, .8f, -.8f }, { -.5f, 1.4f, -.1f, .1f }, { -.2f, -.1f, 1.1f, .6f }, { .1f, -.3f, .9f, 1.0f } };
static const char* const CS_AX[CSA_N] = { "grit", "skill", "speed", "defence" };
static void cst_line(char* b, int n, const double* v) { snprintf(b, n, "%+.1f/%+.1f/%+.1f/%+.1f", v[0], v[1], v[2], v[3]); }
/* ---- one league, once a month ---- */
/* ---- enough of one kind (out/BALANCE_MAP.md). Five seasons of a career: the men who came resembled the club they joined, so clubs grew more and more one-sided, from 2.9 to 6.6 on a scale of skill against weight, and in this engine
   a team of one kind wins or loses points with it. A club still wants its own kind of man, but less so when it has a lot of them already: full wish up to 0.4 of the usual difference between clubs, none at 1.4, and beyond that a
   little for the other kind. The measure is fixed (sy_shape), not the league of the day, or the whole league could drift. Nothing is saved. [styles] balance=1 */
static int g_cst_bal = 1; static float g_cst_lm[LG_MAX][CSA_N];
static double cst_room(double x, double have) { double m = x > 0 ? have : -have; return x == 0 || m <= 0.4 ? 1 : cst_c(1.4 - m, -.25, 1); }
static void cst_mean(unsigned char* comp, double (*v)[CSA_N], const int* have, int n) { int id = *(int*)(comp + 8), c = 0; if (id < 0) return; double m[CSA_N] = { 0 }; for (int i = 0; i < n; i++) if (have[i]) { for (int k = 0; k < CSA_N; k++) m[k] += v[i][k]; c++; } if (c) for (int k = 0; k < CSA_N; k++) g_cst_lm[id % LG_MAX][k] = (float)(m[k] / c); }
/* what the club looks for today: its style, less of what it has enough of */
static const float* cst_want(unsigned char* club, const cst_t* s) { static struct { unsigned char* c; int day; unsigned gen; float x[CSA_N], had[CSA_N]; } M[512]; if (!g_cst_bal) return s->x; __typeof__(M[0])* m = &M[((unsigned)(uintptr_t)club * 2654435761u) >> 23];
    if (m->c != club || m->day != g_day_seq || m->gen != g_cst_gen) { static rp_t men[18]; int n = sy_men(club, men); sysh_t h = sy_shape(men, n); m->c = club; m->day = g_day_seq; m->gen = g_cst_gen; memset(m->had, 0, sizeof m->had); unsigned char* k = *(unsigned char**)(club + 0x30); int id = k && readable(k, 0x10) ? *(int*)(k + 8) : -1; if (h.n && id >= 0) { const float* a = g_cst_lm[id % LG_MAX]; m->had[0] = (float)(h.g - a[0]); m->had[1] = (float)(h.k - a[1]); m->had[2] = (float)(h.s - a[2]); m->had[3] = (float)(h.d - a[3]); } }
    for (int k = 0; k < CSA_N; k++) m->x[k] = (float)(s->x[k] * cst_room(s->x[k], m->had[k])); return m->x; }
static void cst_league(league_t* L, int day, int season) { static cst_in I[LG_CLUBS]; static double hc[LG_CLUBS][CSA_N], gm[LG_CLUBS][CSA_N], co[LG_CLUBS][CSA_N], te[LG_CLUBS][CSA_N]; cst_t* R[LG_CLUBS]; int hh[LG_CLUBS], hg[LG_CLUBS], ok[LG_CLUBS], n = L->n, nhl = 0, cnt = 0; if (n > LG_CLUBS) n = LG_CLUBS; if (n < 4) return; int due = 0;
    for (int i = 0; i < n; i++) { unsigned char* club = L->p[i].club; R[i] = 0; ok[i] = hh[i] = hg[i] = 0; if (!club || !readable(club, 0x258) || *(unsigned char**)(club + 0x30) != L->comp) continue; cst_t* s = R[i] = cst_rec(*(int*)(club + 8), 1); if (!s) continue; cst_club(club, &L->p[i], s->reb >= 6, &I[i]); ok[i] = I[i].ok; hh[i] = I[i].ok && I[i].hhc; hg[i] = I[i].ok && I[i].hgm; for (int k = 0; k < CSA_N; k++) { hc[i][k] = I[i].hc[k]; gm[i][k] = I[i].gm[k]; co[i][k] = I[i].core[k]; te[i][k] = I[i].team[k]; } nhl |= club_is_nhl(club); cnt += ok[i]; due |= !s->made || day - s->day >= 28; }
    if (cnt >= 4) cst_mean(L->comp, te, ok, n);
    if (cnt < 4 || !due) return; cst_std(hc, hh, n); cst_std(gm, hg, n); cst_std(co, ok, n); cst_std(te, ok, n); cst_pace(hc, hh, n); cst_pace(gm, hg, n); cst_pace(co, ok, n); cst_pace(te, ok, n); double mean[CSA_N] = { 0 };
    for (int i = 0; i < n; i++) { cst_t* s = R[i]; if (!s || !ok[i]) continue; unsigned char *club = L->p[i].club, *H = *(unsigned char**)(club + 0xA4), *G = *(unsigned char**)(club + 0x9C); plan_t* p = &L->p[i]; int hum = club_human(club), hid = H && readable(H, 0x80) ? *(int*)(H + 8) : -1, gid = G && readable(G, 0x80) ? *(int*)(G + 8) : -1; s->human = (unsigned char)hum;
        if (!s->made) {   /* the first look: what the club is today */
            for (int k = 0; k < CSA_N; k++) s->x[k] = (float)(hum ? te[i][k] : 1.05 * (.42 * (hh[i] ? hc[i][k] : te[i][k]) + .14 * gm[i][k] + .60 * te[i][k])); s->made = (short)season; s->day = day; s->hc = hid; s->gm = gid; s->hcy = H && hid >= 0 ? (short)(st_tenure(H) / 30) : 0; s->gmy = G && gid >= 0 ? (short)(st_tenure(G) / 30) : 0; s->reb = p->window < -.45 ? 6 : 0; { double w; const csr_t* q = cst_real(club, season, &w); if (q) { double m = 1 / sqrt(w * w + (1 - w) * (1 - w) + .6 * w * (1 - w)); for (int k = 0; k < CSA_N; k++) s->x[k] = (float)cst_c(m * ((1 - w) * s->x[k] + .85 * w * q->x[k]), -2, 2); s->flags |= CSF_REAL; } } if (g_cst_names) s->flags |= CSF_V2; s->kind = s->was = (unsigned char)cst_kind(s->x, -1); continue; }
        double mo = cst_c((day - s->day) / 30.4, 0, 3); s->day = day; if (hid >= 0 && hid != s->hc) { s->hc = hid; s->hcy = 0; } else if (s->hcy < 600) s->hcy = (short)(s->hcy + 1); if (gid >= 0 && gid != s->gm) { s->gm = gid; s->gmy = 0; } else if (s->gmy < 600) s->gmy = (short)(s->gmy + 1);
        if (p->window < -.45) { if (s->reb < 60) s->reb = (short)(s->reb + 1); } else if (p->window > -.20 && s->reb > 0) s->reb = (short)(s->reb > 3 ? s->reb - 3 : 0); int reb = s->reb >= 6; double T[CSA_N], rate, cf = I[i].conf;
        if (hum) { sy_t* y = g_sy_on ? sy_rec(*(int*)(club + 8), 0) : 0; double c = y && y->season && y->kind < SY_N && y->kind ? cst_c(sy_commit(y), .3, 1) : 0; for (int k = 0; k < CSA_N; k++) T[k] = .45 * c * CS_SYS[c > 0 ? y->kind : 0][k] + (1 - .45 * c) * (.65 * te[i][k] + .35 * co[i][k]); rate = .45; }
        else { double wh = hh[i] ? .56 * (.50 + .50 * cst_c(s->hcy / 24.0, 0, 1)) : 0, wg = hg[i] ? .28 * (.6 + .4 * cst_c(s->gmy / 24.0, 0, 1)) : 0, wc = .32 * cf * (reb ? 1.6 : 1), wt = .08, g = 1 / sqrt(wh * wh + wg * wg + (wc + wt) * (wc + wt));
            for (int k = 0; k < CSA_N; k++) T[k] = .84 * g * (wh * hc[i][k] + wg * gm[i][k] + wc * co[i][k] + wt * te[i][k]);
            rate = .22 + (s->hcy < 24 ? .14 : 0) + (s->gmy < 24 ? .10 : 0) + (reb ? .14 : 0); if (p->window > .30 && s->hcy >= 24) rate *= .55; else if (s->hcy >= 48 && s->gmy >= 48 && !reb) rate *= .75; }
        double st = 1 - pow(1 - rate, mo / 12); double old[CSA_N]; for (int k = 0; k < CSA_N; k++) { old[k] = s->x[k]; s->x[k] = (float)cst_c(s->x[k] + st * (T[k] - s->x[k]), -2.5, 2.5); mean[k] += s->x[k] / cnt; }
        int kd = cst_kind(s->x, s->kind); if (kd != s->kind) { double best = -9; const char* why = "his players"; { double dh = 0, dg = 0, dc = 0, qh = hum ? 0 : .55 * cst_c(s->hcy / 18.0, 0, 1), qg = hum ? 0 : .30 * cst_c(s->gmy / 18.0, 0, 1); for (int k = 0; k < CSA_N; k++) { double d = s->x[k] - (kd == s->was ? old[k] : 0); dh += qh * hc[i][k] * d; dg += qg * gm[i][k] * d; dc += (.32 * co[i][k] * (reb ? 1.6 : 1) + .08 * te[i][k]) * d; } best = dc; why = reb ? "young players to build around" : "the players it is built on"; if (dh > best) { best = dh; why = s->hcy < 36 ? "new head coach" : "head coach"; } if (dg > best) why = s->gmy < 36 ? "new GM" : "GM"; }
            if (g_log && g_cst_log && nhl) { char a[48]; double xd[CSA_N]; for (int k = 0; k < CSA_N; k++) xd[k] = s->x[k]; cst_line(a, sizeof a, xd); fprintf(g_log, "STYLETURN season=%d club=%d %s -> %s (%s) by %s, coach=%d for %d months, gm=%d for %d months, window=%.2f rebuild=%d\n", season, s->club - 1, CS_NAME[s->kind], CS_NAME[kd], a, why, s->hc, s->hcy, s->gm, s->gmy, p->window, s->reb); }
            if (s->turn != season || s->made == season) s->was = s->kind; s->kind = (unsigned char)kd; s->turn = (short)season; } }
    for (int i = 0; i < n; i++) if (R[i] && ok[i] && !R[i]->human) for (int k = 0; k < CSA_N; k++) R[i]->x[k] -= (float)(.15 * mean[k]);   /* the league has no style of its own */
    if (g_log && g_cst_log && nhl) { double sd[CSA_N] = { 0 }, m[CSA_N] = { 0 }; int K[CSK_N] = { 0 }; for (int i = 0; i < n; i++) if (R[i] && ok[i]) { K[R[i]->kind]++; for (int k = 0; k < CSA_N; k++) m[k] += R[i]->x[k] / cnt; } for (int i = 0; i < n; i++) if (R[i] && ok[i]) for (int k = 0; k < CSA_N; k++) sd[k] += (R[i]->x[k] - m[k]) * (R[i]->x[k] - m[k]) / cnt; double f = 0; for (int i = 0; i < n; i++) if (R[i] && ok[i]) for (int k = 0; k < CSA_N; k++) f += R[i]->x[k] * te[i][k];
        fprintf(g_log, "STYLELG season=%d clubs=%d balanced=%d heavy=%d skilled=%d fast=%d defensive=%d fast+def=%d heavy+def=%d skilled+def=%d fast+skilled=%d heavy+skilled=%d heavy+fast=%d spread=%.2f/%.2f/%.2f/%.2f roster_follows=%.2f\n", season, cnt, K[0], K[1], K[2], K[3], K[4], K[5], K[6], K[7], K[8], K[9], K[10], sqrt(sd[0]), sqrt(sd[1]), sqrt(sd[2]), sqrt(sd[3]), f / cnt / CSA_N);
        static int last = -1; static unsigned lg; if (last != season || lg != g_cst_gen) { last = season; lg = g_cst_gen; for (int i = 0; i < n; i++) if (R[i] && ok[i]) { cst_t* s = R[i]; char a[48], b[48], c[48], d[48], e[48]; double xd[CSA_N]; for (int k = 0; k < CSA_N; k++) xd[k] = s->x[k]; cst_line(a, sizeof a, xd); cst_line(b, sizeof b, te[i]); cst_line(c, sizeof c, hc[i]); cst_line(d, sizeof d, gm[i]); cst_line(e, sizeof e, co[i]);
            fprintf(g_log, "STYLE season=%d club=%d %s (was %s, since %d) style=%s roster=%s coach=%d %s gm=%d %s core=%s rebuild=%d%s\n", season, s->club - 1, CS_NAME[s->kind], CS_NAME[s->was], s->turn, a, b, s->hc, c, s->gm, d, e, s->reb, s->human ? " human" : ""); } } } }
/* daily: a league at a time, so no day has much to do. New leagues at once */
static int g_cst_try[LG_MAX];
void styles_daily(void) { int day, season; static unsigned gen; if (!g_cst_on || g_load_pending || !(season = cst_sync(&day))) return; if (gen != g_cst_gen) { gen = g_cst_gen; memset(g_cst_try, 0, sizeof g_cst_try); }
    for (int i = 0; i < g_lg_n; i++) { league_t* L = &g_lg[i]; if (!L->comp || L->n < 4 || !readable(L->comp, 0x10)) continue; int id = *(int*)(L->comp + 8), h = id >= 0 ? id % LG_MAX : 0; if (g_cst_try[h] == L->n + 1 && (day + id) % 30) continue; g_cst_try[h] = L->n + 1; unsigned char *c = L->p[0].club, *comp = L->comp; if (!c || !readable(c, 0x258) || *(unsigned char**)(c + 0x30) != comp) continue; club_plan(c); if (i < g_lg_n && g_lg[i].comp == comp) cst_league(&g_lg[i], day, season); } }
/* ---- what it is used for ---- */
/* the style of an AI club, 0 = none: switched off, not known yet, or a human runs it */
static cst_t* cst_ai(unsigned char* club) { if (!g_cst_on || g_cst_pct <= 0 || !club || g_cst_sg != g_sf_gen || !readable(club, 0x258)) return 0; cst_t* s = cst_rec(*(int*)(club + 8), 0); return s && s->made && !s->human && !club_human(club) ? s : 0; }
/* a club with two sides wants men who have both: what the weaker of the two gives counts once more (.36 = what the usual man lacks there, so the average player stays at 0) */
static double cst_both(const float* x, int kind, const double* d) { double lo = 9, b = 9; int n = 0; for (int k = 0; k < CSA_N; k++) if (CS_MASK[kind] >> k & 1) { n++; if (x[k] < lo) lo = x[k]; if (d[k] < b) b = d[k]; } return n == 2 && lo > 0 ? .5 * lo * (cst_c(b, -1.6, 1.6) + .36) : 0; }
static double cst_fit(const cst_t* s, const float* x, unsigned char* pd) { double d[CSA_N], v = 0; if (!cst_shape(pd, d)) return 0; for (int k = 0; k < CSA_N; k++) v += x[k] * d[k]; v += cst_both(x, s->kind, d); return cst_c(v / 2.3, -1, 1) * g_cst_pct / 100.0; }
/* does this player suit the club: -1..1, 0 for a human club. *known = the club has a style */
double style_player(unsigned char* club, unsigned char* P, int* known) { cst_t* s = cst_ai(club); if (known) *known = s != 0; return s && P && readable(P, 0x80) ? cst_fit(s, cst_want(club, s), *(unsigned char**)(P + 0x24)) : 0; }
/* AI draft: up to 5% on the score of a prospect */
int style_draft_x1000(unsigned char* club, unsigned char* P) { return (int)(1000 * (1 + .05 * style_player(club, P, 0))); }
/* roles.inc chooses the system of the season: what the club has always been counts beside coach and roster. rs = RS_HEAVY, RS_STRUCT, RS_SKILL */
/* the head coach who chooses for a manager (human.inc) chooses with the same eyes */
static cst_t* cst_bench(unsigned char* club) { cst_t* s = cst_ai(club); if (!s && g_cst_on && g_cst_pct > 0 && club && g_cst_sg == g_sf_gen && readable(club, 0x258) && hu_coach(club)) { s = cst_rec(*(int*)(club + 8), 0); if (s && !s->made) s = 0; } return s; }
double style_system(unsigned char* club, int rs) { cst_t* s = cst_bench(club); if (!s) return 0; double pr = s->x[2] < s->x[3] ? s->x[2] : s->x[3]; pr = g_cst_names && pr > 0 ? pr : 0;   /* speed that is used to defend: pressure, a structure and not a run-and-gun team */ double v = rs == RS_HEAVY ? .30 * s->x[0] : rs == RS_STRUCT ? .30 * s->x[3] + .16 * pr : rs == RS_SKILL ? .20 * s->x[1] + .13 * s->x[2] - .12 * pr : 0; return cst_c(v, -.45, .45) * g_cst_pct / 100.0; }
/* systems.inc splits structure and skill by what the club is: one of the four numbers, 0 for a human club or when it is not known */
static double style_axis(unsigned char* club, int k) { cst_t* s = g_cst_names ? cst_bench(club) : 0; return s ? s->x[k] * g_cst_pct / 100.0 : 0; }
/* staff.inc looks for a coach: k 0 attacking, 1 physical, 2 directness. A club in a rebuild is open to another kind of man */
double style_coach(unsigned char* club, int k) { cst_t* s = cst_ai(club); if (!s) return 0; double v = k == 0 ? .5 * s->x[1] - .5 * s->x[3] : k == 1 ? s->x[0] : s->x[2]; return cst_c(.07 * v, -.10, .10) * (s->reb >= 6 ? .3 : 1) * g_cst_pct / 100.0; }
/* ---- on screen: the page of a head coach or GM, table "Description" ---- */
static int cst_text(unsigned char* club, char* b, int n) { cst_t* s = g_cst_on && club && readable(club, 0x258) ? cst_rec(*(int*)(club + 8), 0) : 0; if (!s || !s->made) return 0; int lean = -1; double m = 0; for (int k = 0; k < CSA_N; k++) if (s->x[k] > m && !(CS_MASK[s->kind] >> k & 1)) { m = s->x[k]; lean = k; }
    static const char* const TO[CSA_N] = { "heavier", "more skilled", "faster", "more defensive" }; int k = snprintf(b, n, "%s", CS_NAME[s->kind]); if (s->turn && s->was != s->kind && g_season_year - s->turn <= 4) { char w[16]; snprintf(w, sizeof w, "%s", CS_NAME[s->was]); w[0] = (char)(w[0] | 32); if (k + strlen(w) <= 26) snprintf(b + k, n - k, ", was %s until %d", w, s->turn); }   /* two long names do not fit the column */ else if (lean >= 0 && m > (s->kind ? .75 : .40)) snprintf(b + k, n - k, ", getting %s", TO[lean]); return 1; }
int gmmind_profile(unsigned char* P, int row, int rows, int tab);   /* gmmind.inc: a GM's style, plan and trade relations */
static int ns_profile(unsigned char* P, int row, int rows, int tab);   /* natstyle.inc */
static int cst_profile1(unsigned char* P, int row, int rows, int tab) { unsigned char* c = su_club(P); int j = P[0x77]; char b[96]; if (!c || (j != 5 && j != 7 && j != 16) || row >= rows || !cst_text(c, b, sizeof b)) return c && j != 7 ? gmmind_profile(P, row, rows, tab) : row; su_text(tab, 0, row, "Club Style"); su_text(tab, 2, row, b); return j != 7 ? gmmind_profile(P, row + 1, rows, tab) : row + 1; }
static int cst_profile(unsigned char* P, int row, int rows, int tab) { return ns_profile(P, cst_profile1(P, row, rows, tab), rows, tab); }
static void styles_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("styles", "enabled", 1, g_ini)) { logf_("club styles: off"); return; } g_cst_pct = GetPrivateProfileIntA("styles", "pct", 100, g_ini); if (g_cst_pct < 0 || g_cst_pct > 200) g_cst_pct = 100; g_cst_log = GetPrivateProfileIntA("styles", "log", 1, g_ini) != 0; g_cst_bal = GetPrivateProfileIntA("styles", "balance", 1, g_ini) != 0; g_cst_real = GetPrivateProfileIntA("styles", "real", 1, g_ini) != 0; g_cst_names = GetPrivateProfileIntA("styles", "names", 1, g_ini) != 0; g_cst_on = 1; logf_("club styles: OK, %d%%", g_cst_pct); }

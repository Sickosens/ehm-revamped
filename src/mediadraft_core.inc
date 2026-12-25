/* ---- mediadraft_core.inc: how the invented outlets rank the prospects for the next NHL draft, and what they write about them. Numbers and text only (bench/media runs the same code).
   What goes in is what a man in the rink and at a desk can have: his season translated between leagues, his age, size and passport, and the scouts' picture of him, which is wrong by an amount that belongs to him and to the outlet.
   Real lists (2025): the same man first on nearly all, four players in the first five of most, thirteen of the first thirty-two on everybody's list; first goalie 25th to 28th, the next at about 48 and 59. ---- */
#define DL_O 5              /* outlets with a list: */
enum { DL_BARN, DL_LEDGER, DL_PANEL, DL_NORD, DL_BOARD };
static const unsigned char DL_OF[DL_O] = { MO_SCOUT, MO_LEDGER, MO_PANEL, MO_NORD, MO_BOARD };
#define DL_ED 5             /* editions: watch list, November, January, April, June */
#define DL_MAX 420          /* prospects kept */
static const unsigned char DL_LEN[DL_O] = { 160, 100, 64, 100, 100 };
/* day of the year each list comes out; 0 = this outlet has no such edition. The scouting service: October, January, April, as the league's own service does */
static const short DL_DAY[DL_O][DL_ED] = { { 293, 0, 12, 104, 0 }, { 274, 322, 19, 97, 160 }, { 281, 325, 21, 110, 166 }, { 285, 315, 8, 118, 157 }, { 268, 308, 4, 90, 152 } };
enum { MTR_SKATE, MTR_HANDS, MTR_PLAY, MTR_SHOT, MTR_SENSE, MTR_DEF, MTR_PHYS, MTR_MOTOR, MTR_SIZE, MTR_N };
typedef struct { int pid; unsigned char grp /* 0 goalie 1 defenseman 2 forward */, pos /* 0 G 1 LD 2 RD 3 LW 4 C 5 RW */, eu, gp; short h, w; float worth /* the shared picture of what he will be, engine's scale */, lm /* his season, size and tournaments: log of the factor */, ppg, age; float t[MTR_N] /* against the men of his position in the class, standard units */; int uid; } dl_p;
/* s: points of potential an outlet misses by; prod: how much the season counts (the clubs' rule = 1); sk, si, ph, se: skill, size, work and grit, hockey sense; eu: Europeans; ov: older than the class; gk: goalies; blind: how many it has not seen */
typedef struct { float s, prod, sk, si, ph, se, eu, ov, gk, blind; } dl_w;
static const dl_w DL_WT[DL_O] = {
    { 3.0f, .8f, .000f, .010f, .006f, .007f, .000f, .000f, .87f, .02f },          /* scouting service: size, sense, sees everybody */
    { 3.2f, 1.28f, .007f, -.003f, .000f, .000f, .000f, -.012f, .84f, .06f },       /* numbers: production, young for the class, no love for size */
    { 2.2f, 1.0f, .003f, .005f, .003f, .003f, -.004f, .000f, .86f, .04f },        /* panel: near the others */
    { 3.4f, .9f, .005f, -.002f, .000f, .008f, .014f, .000f, .88f, .08f },         /* European paper: closer to the leagues over there */
    { 5.0f, 1.1f, .012f, .003f, .003f, -.003f, .000f, .000f, .89f, .05f } };      /* the bold one */
static double dl_cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
/* how good he looks to outlet k in edition ed; -1 = has not seen him */
static double dl_score(int k, const dl_p* p, int ed, unsigned seed) { const dl_w* w = &DL_WT[k]; unsigned a = mr_h(seed, p->pid, k, 1); double s = w->s * (k == DL_NORD ? p->eu ? .75 : 1.25 : k == DL_BARN ? p->eu ? 1.1 : .9 : 1) * (1.25 - .11 * ed); double u = p->worth + 133 * s * mr_n(a) + 133 * .28 * s * mr_n(mr_h(seed, p->pid, k, 40 + ed));
    if (ed < 4 && mr_u(mr_h(seed, p->pid, k, 7)) < w->blind * (1.6 - .3 * ed) * (p->worth < 27000 ? 1.6 : p->worth < 29500 ? .5 : 0)) return -1; double skill = (p->t[MTR_SKATE] + p->t[MTR_HANDS] + p->t[MTR_PLAY] + p->t[MTR_SHOT] * .7) / 2.6, grit = (p->t[MTR_PHYS] + p->t[MTR_MOTOR]) / 1.6; if (p->grp == 0) skill = grit = 0;
    double x = (w->prod - 0) * p->lm + w->sk * dl_cl(skill, -2, 2) + w->si * dl_cl(p->t[MTR_SIZE], -2, 2) + w->ph * dl_cl(grit, -2, 2) + w->se * dl_cl(p->t[MTR_SENSE], -2, 2) + (p->eu ? w->eu : 0) + w->ov * dl_cl(p->age - 18.5, 0, 2); if (p->age >= 19.25) x -= .035; double v = u * exp(x); if (p->grp == 0) { double top = dl_cl((v - 30500) / 2500, 0, 1); v *= w->gk + (1.0 - w->gk) * .25 * top; }      /* goalies take longest and miss most: only an exceptional one goes high */ return v; }
/* places of one edition: rk 1.., 0 = not on the list */
static void dl_rank(int k, const dl_p* p, int n, int ed, unsigned seed, unsigned char* rk) { static double v[DL_MAX]; static short o[DL_MAX]; for (int i = 0; i < n; i++) { if (k == DL_PANEL) { double s = 0; int c = 0; for (int j = 0; j < DL_O; j++) if (j != DL_PANEL) { double q = dl_score(j, &p[i], ed, seed); if (q > 0) s += q, c++; } double own = dl_score(k, &p[i], ed, seed); v[i] = own < 0 || !c ? -1 : .55 * s / c + .45 * own; } else v[i] = dl_score(k, &p[i], ed, seed); o[i] = (short)i; rk[i] = 0; }
    for (int i = 1; i < n; i++) { short x = o[i]; int j = i; while (j > 0 && (v[o[j - 1]] < v[x])) o[j] = o[j - 1], j--; o[j] = x; } for (int i = 0; i < n && i < DL_LEN[k]; i++) if (v[o[i]] > 0) rk[o[i]] = (unsigned char)(i + 1); }
/* the scouting service ranks four groups apart: North American and international skaters and goalies */
static int dl_group(const dl_p* p) { return (p->grp == 0 ? 2 : 0) + (p->eu != 0); }
static const char* const DL_GRP[4] = { "NA", "INT", "NA G", "INT G" };

/* ================= words ================= */
enum { DW_OPEN, DW_GOOD, DW_BAD, DW_PROD, DW_UP, DW_DOWN, DW_LIKE, DW_COOL, DW_YOUNG, DW_OLD, DW_TOP };
typedef struct { unsigned char kind, grp /* 1 goalie 2 defenseman 4 forward */, tr, who; const char* s; } dl_line;
#define GG 1
#define GD 2
#define GF_ 4
#define GS 6
#include "mediadraft_lines.inc"
typedef struct { const dl_p* p; int k, ed, now, was, cons, n; unsigned seed; const char *name, *last, *league, *team, *height; } dl_ctx;
static const char* const DL_POSN[6] = { "goalie", "defenseman", "defenseman", "winger", "center", "winger" };
static int dl_slot(const dl_ctx* c, const char* k, char* o, int cap) { const dl_p* p = c->p; o[0] = 0;
#define IS(x) (!strcmp(k, x))
    if (IS("L")) return snprintf(o, cap, "%s", c->last) > 0; if (IS("F")) return snprintf(o, cap, "%s", c->name) > 0; if (IS("POS")) return snprintf(o, cap, "%s", DL_POSN[p->pos]) > 0; if (IS("H")) return c->height && c->height[0] && snprintf(o, cap, "%s", c->height) > 0; if (IS("LG")) return c->league && c->league[0] && snprintf(o, cap, "%s", c->league) > 0; if (IS("T")) return c->team && c->team[0] && snprintf(o, cap, "%s", c->team) > 0;
    if (IS("PPG")) { if (p->gp < 8 || p->grp == 0) return 0; return snprintf(o, cap, "%.2f", p->ppg) > 0; } if (IS("SV")) { if (p->gp < 8 || p->grp) return 0; return snprintf(o, cap, ".%03d", (int)(p->ppg * 10 + .5)) > 0; } if (IS("GP")) { if (p->gp < 8) return 0; return snprintf(o, cap, "%d", p->gp) > 0; } if (IS("R")) return snprintf(o, cap, "%s", mr_ord(c->now)) > 0; if (IS("W")) { if (!c->was) return 0; return snprintf(o, cap, "%s", mr_ord(c->was)) > 0; } if (IS("AV")) { if (!c->cons) return 0; return snprintf(o, cap, "%s", mr_ord(c->cons)) > 0; } return 0;
#undef IS
}
static int dl_fill(const dl_ctx* c, const char* s, unsigned pick, char* o, int cap) { int k = 0; char nm[8], v[80]; while (*s) { if (*s == '[') { const char* p = ++s; int n = 1; while (*p && *p != ']') { n += *p == '|'; p++; } int w = pick % n; pick = pick / n + 7; for (; w > 0 && *s && *s != ']'; s++) w -= *s == '|'; continue; } if (*s == '|') { while (*s && *s != ']') s++; continue; } if (*s == ']') { s++; continue; } if (*s == '{') { int j = 0; s++; while (*s && *s != '}') { if (j < 7) nm[j++] = *s; s++; } nm[j] = 0; if (*s) s++; if (!dl_slot(c, nm, v, sizeof v)) return 0; int l = (int)strlen(v); if (k + l >= cap) return 0; memcpy(o + k, v, l); k += l; continue; } if (k >= cap - 1) return 0; o[k++] = *s++; } o[k] = 0; return k; }
static int dl_pick(const dl_ctx* c, int kind, int tr, int salt, char* o, int cap) { int bit = 1 << DL_OF[c->k], g = c->p->grp == 0 ? GG : c->p->grp == 1 ? GD : GF_, best = -1; double z = 9; char t[200]; for (int i = 0; i < DL_LN; i++) { const dl_line* l = &DL_L[i]; if (l->kind != kind || !(l->grp & g) || (l->tr != 255 && tr >= 0 && l->tr != tr) || !(l->who & bit)) continue; double q = mr_u(mr_h(c->seed, c->p->pid, i * 8 + c->k, salt)) + (i % DL_O == (int)((c->p->pid + c->k) % DL_O) ? 0 : .8) + (l->who == VA_ ? .15 : 0); if (q < z && dl_fill(c, l->s, mr_h(c->seed, i, c->p->pid, salt + c->k), t, sizeof t)) { z = q; best = i; snprintf(o, cap, "%s", t); } } return best >= 0; }
/* the picture this outlet has of his strengths: the true ones blurred, the same all season */
static double dl_see(const dl_ctx* c, int tr) { return c->p->t[tr] + .55 * mr_n(mr_h(c->seed, c->p->pid, c->k, 200 + tr)); }
/* two or three sentences: what he is, one more thing (strength, season, movement), the doubt. part: 1 only the first two, for a short space */
static int dl_say(const dl_ctx* c, int part, char* o, int cap) { static const unsigned char TS[2][MTR_N] = { { 1, 1, 1, 1, 1, 1, 1, 1, 1 }, { 1, 1, 1, 1, 1, 1, 1, 1, 1 } }; (void)TS; const dl_p* p = c->p; double v[MTR_N]; int a = -1, b = -1, d = -1; for (int i = 0; i < MTR_N; i++) { v[i] = dl_see(c, i); if (p->grp == 1 && i == MTR_SHOT) v[i] *= .8; if (i == MTR_SIZE) v[i] *= .8; } for (int i = 0; i < MTR_N; i++) if (a < 0 || v[i] > v[a]) a = i; for (int i = 0; i < MTR_N; i++) if (i != a && (b < 0 || v[i] > v[b])) b = i; for (int i = 0; i < MTR_N; i++) if (i != a && i != b && (d < 0 || v[i] < v[d])) d = i;
    char s[4][220]; memset(s, 0, sizeof s); int k = 0; if (!dl_pick(c, c->now <= 3 && c->now ? DW_TOP : DW_OPEN, -1, 1, s[0], 220)) snprintf(s[0], 220, "%s.", c->last); char x[200] = ""; dl_pick(c, DW_GOOD, a, 2, x, sizeof x); snprintf(s[1], 220, "%s", x); int m = c->was && c->now ? c->was - c->now : 0, gap = c->cons && c->now ? c->cons - c->now : 0;
    if (m >= 8 + c->now / 6) dl_pick(c, DW_UP, -1, 3, s[2], 220); else if (m <= -(8 + c->now / 6)) dl_pick(c, DW_DOWN, -1, 3, s[2], 220); else if (gap >= 10 + c->now / 5) dl_pick(c, DW_LIKE, -1, 3, s[2], 220); else if (gap <= -(10 + c->now / 5)) dl_pick(c, DW_COOL, -1, 3, s[2], 220); else if (p->gp >= 8 && (mr_h(c->seed, p->pid, c->k, 9) & 3) < 2) dl_pick(c, DW_PROD, -1, 3, s[2], 220); else if (p->age < 18.12 && (mr_h(c->seed, p->pid, 4, 9) & 1)) dl_pick(c, DW_YOUNG, -1, 3, s[2], 220); else if (p->age >= 19.2) dl_pick(c, DW_OLD, -1, 3, s[2], 220); else if (v[b] > .3) dl_pick(c, DW_GOOD, b, 4, s[2], 220);
    if (!part && (v[d] < .1 || c->now > 5)) dl_pick(c, DW_BAD, d, 5, s[3], 220); o[0] = 0; for (int i = 0; i < 4; i++) if (s[i][0]) { int l = (int)strlen(s[i]); if (k + l + 2 >= cap) break; k += snprintf(o + k, cap - k, "%s%s", k ? " " : "", s[i]); } mr_caps(o); return k; }

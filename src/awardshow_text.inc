/* ---- the awards show: who says what (pure text, no game memory; tested by bench/awardshow/t) ----
   A sentence stands in a bank with what has to be true for it (AWF_..) and which subject it is about (AWG_..). A word in braces is filled from the numbers of the man; a number that is not known makes the
   whole sentence impossible, so nothing is ever said that the game does not know. Within a show no sentence comes twice; the place where a bank is opened moves with the year.
   Which sentence is taken depends on the league and the year only: the same show again has the same words, and no random number of the game is touched. All sentences are our own. */
#define ASW_NA (-32000)
#define ASW_CAN 3
#define ASW_AW 40
#define ASW_TXT 260
enum { AWX_F = 1, AWX_D = 2, AWX_G = 4, AWX_HC = 8, AWX_GM = 16, AWX_SK = 3, AWX_PL = 7, AWX_BOSS = 24, AWX_ALL = 31 };
enum { AWG_NONE, AWG_STAT, AWG_BEST, AWG_TEAM, AWG_HIST, AWG_BIO, AWG_FULL, AWG_BACK, AWG_TWO, AWG_MOVE, AWG_PO, AWG_SPEC, AWG_N };
#define ASB_(n) (1ull << (n))
typedef unsigned long long asw_u64;
#define AWF_LEAD ASB_(0)      /* most points of the league */
#define AWF_JUMP ASB_(1)      /* 20 points more than last year, both seasons long */
#define AWF_BEST ASB_(2)      /* the best season of his life in this league */
#define AWF_G40 ASB_(3)
#define AWF_G50 ASB_(4)
#define AWF_P100 ASB_(5)
#define AWF_YOUNG ASB_(6)     /* 21 or less */
#define AWF_VET ASB_(7)       /* 34 or more */
#define AWF_BACK ASB_(8)      /* missed most of last year */
#define AWF_AGAIN ASB_(9)     /* won it last year too */
#define AWF_BEFORE ASB_(10)   /* won it before, not last year */
#define AWF_FIRST ASB_(11)    /* never won it */
#define AWF_THIRD ASB_(12)    /* three or more with this one */
#define AWF_CHAMP ASB_(13)    /* his club is the champion */
#define AWF_TOP ASB_(14)      /* his club was first */
#define AWF_RISE ASB_(15)     /* his club gained eight places */
#define AWF_FULL ASB_(16)     /* missed no game */
#define AWF_LATE ASB_(17)     /* drafted after the third round */
#define AWF_HIGH ASB_(18)     /* drafted first or second */
#define AWF_TRADE ASB_(19)    /* came by trade within the year */
#define AWF_TWO ASB_(20)      /* has won something else tonight */
#define AWF_ROOK ASB_(21)
#define AWF_PLUS ASB_(22)     /* +25 */
#define AWF_CARRY ASB_(23)    /* a hand in 38 % of his club's goals */
#define AWF_NEWHC ASB_(24)    /* first season with the club */
#define AWF_OVER ASB_(25)     /* the club did 8 points better than it was expected to */
#define AWF_HURT ASB_(26)     /* the club's best men missed many games */
#define AWF_SV920 ASB_(27)
#define AWF_W35 ASB_(28)
#define AWF_SO5 ASB_(29)
#define AWF_PO ASB_(30)       /* the club won two playoff rounds */
#define AWF_NCH ASB_(31)      /* not the champion, and we know who is */
#define AWF_MANY ASB_(32)     /* 700 games in the league */
#define AWF_DPTS ASB_(33)     /* a defenseman with 65 points */
#define AWF_LONGAGO ASB_(34)  /* five years or more since the last one */
#define AWF_CLUTCH ASB_(35)   /* playoffs: a goal every second game */
#define AWF_PO1 ASB_(36)      /* playoffs: a point a game */
#define AWF_NOPIM ASB_(38)    /* not one penalty minute */
#define AWF_NOLAST ASB_(39)   /* did not play at all last year */
#define AWF_CLEAN ASB_(37)    /* ten penalty minutes or less */
/* votes */
#define AWN_UNAN ASB_(40)
#define AWN_LAND ASB_(41)
#define AWN_CLOSE ASB_(42)
#define AWN_TIE ASB_(43)      /* level on points */
#define AWN_ORD ASB_(44)      /* neither */
#define AWN_NOF ASB_(45)      /* won without the most first places */
/* the two at the desk */
#define AWH_RIGHT ASB_(50)    /* the analyst named the winner */
#define AWH_WRONG ASB_(51)
#define AWN_SWEEP ASB_(47)    /* the final was won without a loss */
#define AWF_PLAIN ASB_(48)    /* the name of the award does not say what it is for */
#define AWF_3 ASB_(46)        /* three finalists */
#define AWH_HOST ASB_(53)     /* the host had him */
#define AWH_AHEAD ASB_(54)     /* the desk's score at the end: the analyst had more, fewer, as many */
#define AWH_BEHIND ASB_(55)
#define AWH_EVEN ASB_(56)
#define AWH_BOTH ASB_(52)     /* both had named another man */

typedef struct { char n[48], l[32], C[56], N[56], c[40], from[56], prev[16], other[72]; int pid, club, cls, pos, born;
    int age, gp, g, a, p, pm, pim, toi, sh, xg, fo, blk, tk, w, sv, gaa, so, lgp, lp, best, cg, seas, tp, rk, lrk, ltp, exp, out, tgf, tga, pw, rnd, ov, dy, wins /* before */, lastwin, pgp, pg, pa, pts, first; asw_u64 f; } asw_man;       /* toi, sh, xg, fo in tenths; sv in thousandths, gaa in hundredths */
typedef struct { char name[72], A[88], S[72], who[120]; int kind, type, level, uid, nc, votes, worth, secret, voted, none, shared, team; asw_man m[ASW_CAN]; asw_man six[6]; int nsix, ord[3] /* the finalists by the alphabet */, fav[2] /* whom host and analyst name before the envelope, -1 */; } asw_aw;        /* m[0] the winner; a first place is worth `worth` points */
typedef struct { int uid, comp, year, eve, brief, nhl, intl, salt; char L[64], ab[32], season[16]; asw_aw a[ASW_AW]; int n;
    int champ, second, third, cw, cl; char champC[56], secondC[56], thirdC[56], champc[40]; int champ_n /* titles before, -1 unknown */, champ_last, champ_rk, champ_lrk; asw_man hof[6], bye[5], snub; int nhof, nbye; char snubA[72]; asw_man hot[4]; char hotA[4][72]; int nhot, npick, hitA, hitH /* the desk's own score */; } asw_show;       /* bye: great men who have left the game; snub: fourth in the biggest vote he was in; hot: men up for two awards or more */

/* ================= numbers and words ================= */
static const char* asw_num(int v, char* b, int cap) { static const char* const N[10] = { "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine" }; if (v >= 0 && v < 10) snprintf(b, cap, "%s", N[v]); else snprintf(b, cap, "%d", v); return b; }
static const char* asw_ord(int n, char* b, int cap) { static const char* const N[11] = { "", "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth" }; if (n > 0 && n < 11) snprintf(b, cap, "%s", N[n]); else { int m = n % 100, d = n % 10; snprintf(b, cap, "%d%s", n, m > 10 && m < 14 ? "th" : d == 1 ? "st" : d == 2 ? "nd" : d == 3 ? "rd" : "th"); } return b; }
static int asw_has(const char* s, const char* w) { int n = (int)strlen(w); for (; *s; s++) { int i = 0; while (i < n && s[i] && (s[i] | 32) == (w[i] | 32)) i++; if (i == n) return 1; } return 0; }
/* "the Hart Memorial Trophy", "the Rookie of the Year award" */
static void asw_title(const char* nm, char* o, int cap) { static const char* const W[] = { "trophy", "award", " cup", "prize", "medal", "plaque", "guldhj", "guldgal", "pokal", " helma", "riddare", "helmet", "stick" }; int noun = 0; for (unsigned i = 0; i < sizeof W / sizeof *W; i++) noun |= asw_has(nm, W[i]); snprintf(o, cap, "%s%s%s", !_strnicmp(nm, "the ", 4) ? "" : "the ", nm, noun ? "" : " award"); }
/* the name people say */
static void asw_said(const char* nm, char* o, int cap) { static const struct { const char *k, *s; } N[] = { { "Hart Memorial", "the Hart" }, { "Norris Memorial", "the Norris" }, { "Calder", "the Calder" }, { "Selke", "the Selke" }, { "Lady Byng", "the Lady Byng" }, { "Vezina", "the Vezina" }, { "Jack Adams", "the Jack Adams" }, { "General Manager of", "the General Manager of the Year award" }, { "GM of the Year", "the General Manager of the Year award" }, { "Ted Lindsay", "the Ted Lindsay" }, { "Masterton", "the Masterton" }, { "Conn Smythe", "the Conn Smythe" }, { "Art Ross", "the Art Ross" }, { "Rocket", "the Rocket Richard" }, { "Jennings", "the Jennings" }, { "Clancy", "the King Clancy" }, { "Messier", "the Mark Messier" }, { "Cunningham", "the Les Cunningham" }, { "Eddie Shore", "the Eddie Shore" }, { "Red Tilson", "the Red Tilson" } };
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) if (asw_has(nm, N[i].k)) { snprintf(o, cap, "%s", N[i].s); return; } asw_title(nm, o, cap); }
static int asw_sub(int a, int b) { return a == ASW_NA || b == ASW_NA ? ASW_NA : a - b; }
/* one word in braces. 0 = not known */
static int asw_tok(const char* t, int n, const asw_show* s, const asw_aw* w, const asw_man* m, char* o, int cap) { char k[24], unit[24] = "", b[24]; int i = 0, v = ASW_NA; while (i < n && t[i] != ' ' && i < 23) { k[i] = t[i]; i++; } k[i] = 0; if (i < n) { int j = 0; i++; while (i < n && j < 23) unit[j++] = t[i++]; unit[j] = 0; }
#define ASWST_(x, y) if (!strcmp(k, x)) { const char* q_ = (y); if (!q_[0]) return 0; snprintf(o, cap, "%s", q_); return 1; }
#define ASWNU_(x, y) if (!strcmp(k, x)) v = (y);
#define ASWOR_(x, y) if (!strcmp(k, x)) { int z_ = (y); if (z_ <= 0) return 0; asw_ord(z_, o, cap); return 1; }
    ASWST_("L", s->L) ASWST_("ab", s->ab) ASWST_("season", s->season) ASWST_("ch", s->champC) ASWST_("chc", s->champc) ASWST_("se", s->secondC) ASWST_("th", s->thirdC) ASWOR_("chn", s->champ_n >= 0 ? s->champ_n + 1 : 0) ASWOR_("chl", s->champ_lrk) ASWOR_("chr", s->champ_rk) ASWNU_("cw", s->cw > 0 ? s->cw : ASW_NA) ASWNU_("cl", s->cw > 0 && s->cl > 0 ? s->cl : ASW_NA) ASWNU_("chy", s->champ_last > 1800 ? s->champ_last : ASW_NA) ASWNU_("hn", s->nhof) ASWST_("sA", s->snubA)
    if (k[0] == 'p' && k[1] == 'k') { int z_ = k[2] == 'a' ? s->hitA : k[2] == 'h' ? s->hitH : s->npick; if (!z_) snprintf(o, cap, "none"); else asw_num(z_, o, cap); return 1; }
    if (w) { ASWST_("A", w->A) ASWST_("S", w->S) ASWST_("name", w->name) ASWST_("who", w->who) if (w->nc > 1) { ASWST_("n2", w->m[1].n) ASWST_("l2", w->m[1].l) ASWST_("C2", w->m[1].C) } if (w->nc > 2) { ASWST_("x1", w->m[w->ord[0]].n) ASWST_("x2", w->m[w->ord[1]].n) ASWST_("x3", w->m[w->ord[2]].n) ASWST_("n3", w->m[2].n) ASWST_("l3", w->m[2].l) } ASWNU_("vb", w->votes) ASWNU_("vm", w->nc > 1 ? w->m[0].pts - w->m[1].pts : ASW_NA) ASWNU_("v2", w->nc > 1 ? w->m[1].first : ASW_NA) }
    if (m) { ASWST_("n", m->n) ASWST_("l", m->l) ASWST_("C", m->C) ASWST_("N", m->N) ASWST_("c", m->c) ASWST_("from", m->from) ASWST_("other", m->other) ASWST_("prev", m->prev) ASWOR_("rk", m->rk) ASWOR_("lrk", m->lrk) ASWOR_("rnd", m->rnd) ASWOR_("ov", m->ov) ASWOR_("wk", m->wins >= 0 ? m->wins + 1 : 0) ASWOR_("seas", m->seas)
        if (!strcmp(k, "sv")) { if (m->sv <= 0) return 0; snprintf(o, cap, ".%03d", m->sv); return 1; } if (!strcmp(k, "gaa")) { if (m->gaa <= 0) return 0; snprintf(o, cap, "%d.%02d", m->gaa / 100, m->gaa % 100); return 1; }
        if (!strcmp(k, "toi") || !strcmp(k, "sh") || !strcmp(k, "xg") || !strcmp(k, "fo")) { int q = k[0] == 't' ? m->toi : k[0] == 's' ? m->sh : k[0] == 'x' ? m->xg : m->fo; if (q <= 0 || (k[0] == 'f' && q < 500)) return 0; if (k[0] == 's' && q % 10) snprintf(o, cap, "%d.%d", q / 10, q % 10); else snprintf(o, cap, "%d", (q + 5) / 10); return 1; }
        if (!strcmp(k, "pm")) { if (m->pm == ASW_NA) return 0; if (m->pm) snprintf(o, cap, "%s %d", m->pm > 0 ? "plus" : "minus", abs(m->pm)); else snprintf(o, cap, "even"); return 1; }
        ASWNU_("dy", m->dy > 1950 ? m->dy : ASW_NA) ASWNU_("age", m->age) ASWNU_("gp", m->gp) ASWNU_("g", m->g) ASWNU_("a", m->a) ASWNU_("p", m->p) ASWNU_("pim", m->pim) ASWNU_("blk", m->blk) ASWNU_("tk", m->tk) ASWNU_("w", m->w) ASWNU_("so", m->so) ASWNU_("lgp", m->lgp) ASWNU_("lp", m->lp) ASWNU_("best", m->best) ASWNU_("cg", m->cg) ASWNU_("tp", m->tp) ASWNU_("ltp", m->ltp) ASWNU_("out", m->out) ASWNU_("pw", m->pw) ASWNU_("pgp", m->pgp) ASWNU_("pg", m->pg) ASWNU_("pp", m->pg == ASW_NA || m->pa == ASW_NA ? ASW_NA : m->pg + m->pa) ASWNU_("wb", m->wins > 0 ? m->wins : ASW_NA) ASWNU_("vp", m->pts > 0 ? m->pts : ASW_NA) ASWNU_("v1", m->first)
        ASWNU_("up", asw_sub(m->p, m->lp)) ASWNU_("tup", asw_sub(m->tp, m->ltp)) ASWNU_("over", asw_sub(m->tp, m->exp)) ASWNU_("rup", asw_sub(m->lrk, m->rk)) ASWNU_("share", m->p == ASW_NA || m->tgf <= 0 ? ASW_NA : (m->p * 100 + m->tgf / 2) / m->tgf) }
    if (v == ASW_NA || v < 0 || !v) return 0;; if (!unit[0]) { snprintf(o, cap, "%s", v ? asw_num(v, b, sizeof b) : "none"); return 1; } snprintf(o, cap, "%s %s%s", asw_num(v, b, sizeof b), unit, v == 1 ? "" : "s"); return 1; }
/* full sentence, large letter at each beginning. "St. Louis", "J.T." are left as they are: only a small letter after a stop is made large, and only where a brace stood */
static int asw_fill(const char* t, const asw_show* s, const asw_aw* w, const asw_man* m, char* o, int cap) { int n = 0, big = 1, tk = 0; while (*t) { if (*t == '{') { const char* e = strchr(t, '}'); char b[160]; if (!e || !asw_tok(t + 1, (int)(e - t - 1), s, w, m, b, sizeof b)) return 0; int l = (int)strlen(b); if (n + l >= cap - 1) return 0; memcpy(o + n, b, l); if (big && o[n] >= 'a' && o[n] <= 'z') o[n] -= 32; big = 0; n += l; t = e + 1; tk = 1; continue; } if (n >= cap - 1) return 0; if (*t == '.' && tk && n && o[n - 1] == '.') { t++; big = 1; tk = 0; continue; } tk = 0; o[n] = *t; if (*t == '.' || *t == '!' || *t == '?') big = 1; else if (*t != ' ') { if (big && *t >= 'a' && *t <= 'z') o[n] -= 32; big = 0; } n++; t++; } o[n] = 0; return 1; }

/* ================= the banks ================= */
typedef struct { unsigned char g, cls; asw_u64 f; const char* t; } asw_t;
#include "awardshow_bank.inc"
#define ASWB_E(x) ASWB_##x,
#define ASWB_P(x) { T_##x, (int)(sizeof T_##x / sizeof *T_##x), #x },
enum { ASWB_LIST(ASWB_E) ASWB_N };
static const struct { const asw_t* t; int n; const char* nm; } ASW_B[ASWB_N] = { ASWB_LIST(ASWB_P) };
#define ASW_MAXT 160
static unsigned char g_asw_used[ASWB_N][ASW_MAXT]; static int g_asw_miss;
static unsigned asw_h(unsigned a, unsigned b) { unsigned h = a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u; h ^= h >> 15; h *= 3266489917u; h ^= h >> 13; h *= 2246822519u; return h ^ h >> 16; }
static void asw_fresh(void) { memset(g_asw_used, 0, sizeof g_asw_used); g_asw_miss = 0; }
/* one sentence of a bank: the most telling facts first, among equals the one whose turn it is this year. skip: subjects that have been spoken of (bits of AWG_). Returns the subject + 1, 0 = nothing fits */
static int asw_say(int b, const asw_show* s, const asw_aw* w, const asw_man* m, unsigned* skip, asw_u64 more, char* o, int cap) { static const unsigned char GW[AWG_N] = { 0, 0, 4, 4, 5, 3, 1, 9, 6, 3, 4, 2 }; const asw_t* T = ASW_B[b].t; int n = ASW_B[b].n, pick = -1; double bs = 0; asw_u64 f = (m ? m->f : 0) | more; int start = (int)((asw_h(b * 131 + 7, s->uid + s->salt) + (unsigned)s->year * (n > 24 ? 11 : n > 9 ? 5 : 3)) % (unsigned)n); static char best[ASW_TXT], x[ASW_TXT];
    int once = skip || b == ASWB_VOTE || b == ASWB_REACT || b == ASWB_THANK || b == ASWB_PICKSAME || b == ASWB_PICKH || b == ASWB_PICKA || b == ASWB_WHO; if (b >= ASWB_FINL && b <= ASWB_FIN_SMYTHE) once = 0;
    for (int pass = 0; pass < 2 - once && pick < 0; pass++) for (int k = 0; k < n; k++) { int i = (start + k) % n; const asw_t* t = &T[i]; if (!pass && g_asw_used[b][i]) continue; if ((t->f & f) != t->f || (m && !(t->cls & m->cls)) || (skip && t->g && *skip >> t->g & 1)) continue; if (!asw_fill(t->t, s, w, m, x, sizeof x)) continue; double v = t->f ? GW[t->g] + 1.5 * __builtin_popcountll(t->f) + 2.6 * (asw_h(i + b * 977, s->year * 31 + (m ? m->pid : 0)) % 1000) / 1000.0 : t->g ? 1 : 0; if (t->f == AWF_FIRST) v -= 5; v -= k * 1e-3; if (pass) v -= 100 * g_asw_used[b][i]; if (pick < 0 || v > bs) { pick = i; bs = v; memcpy(best, x, sizeof best); } }
    if (pick < 0) { o[0] = 0; return 0; } g_asw_miss += g_asw_used[b][pick] > 0; if (g_asw_used[b][pick] < 255) g_asw_used[b][pick]++; if (skip && T[pick].g) *skip |= 1u << T[pick].g; snprintf(o, cap, "%s", best); return T[pick].g + 1; }

/* two finalists of one name (brothers): the whole name each time */
static void asw_names(asw_aw* w) { char l[ASW_CAN][32]; int same[ASW_CAN] = { 0 }; for (int i = 0; i < w->nc; i++) { memcpy(l[i], w->m[i].l, 32); for (int j = 0; j < w->nc; j++) same[i] |= j != i && !strcmp(w->m[i].l, w->m[j].l); } for (int i = 0; i < w->nc; i++) if (same[i]) snprintf(w->m[i].l, 32, "%.31s", w->m[i].n); }

/* ================= what is true about a man ================= */
static void asw_facts(const asw_show* s, asw_man* m, int games, int leadp, int rook, int po) { asw_u64 f = 0; int K = m->p, sk = m->cls & AWX_SK; if (sk && K != ASW_NA) { if (leadp > 0 && K >= leadp) f |= AWF_LEAD; if (m->g >= 40) f |= AWF_G40; if (m->g >= 50) f |= AWF_G50; if (K >= 100) f |= AWF_P100; if (m->cls == AWX_D && K >= 65) f |= AWF_DPTS; if (m->lp != ASW_NA && m->lgp > games / 2 && m->gp > games / 2 && K - m->lp >= 20 && K >= 40) f |= AWF_JUMP; if (m->best > 0 && K > m->best && m->seas > 2 && K >= 30) f |= AWF_BEST; if (m->pm != ASW_NA && m->pm >= 25) f |= AWF_PLUS; if (m->tgf > 60 && K * 100 >= 38 * m->tgf) f |= AWF_CARRY; }
    if (m->age != ASW_NA && m->cls & AWX_PL) { if (m->age <= 21) f |= AWF_YOUNG; if (m->age >= 34) f |= AWF_VET; } if (m->cls & AWX_PL && m->lgp != ASW_NA && m->cg >= 120 && m->lgp * 100 < games * 45 && m->gp > m->lgp + 15) f |= AWF_BACK | (m->lgp ? 0 : AWF_NOLAST); if (m->cg >= 700) f |= AWF_MANY;
    if (m->wins > 0) { f |= m->lastwin == s->year - 1 ? AWF_AGAIN : AWF_BEFORE; if (m->wins >= 2) f |= AWF_THIRD; if (s->year - m->lastwin >= 5) f |= AWF_LONGAGO; } else if (!m->wins) f |= AWF_FIRST;
    if (s->champ >= 0 && m->club >= 0) f |= m->club == s->champ ? AWF_CHAMP : AWF_NCH; if (m->rk == 1) f |= AWF_TOP; if (m->rk > 0 && m->lrk > 0 && m->lrk - m->rk >= 8) f |= AWF_RISE;
    if (sk && games > 30 && m->gp >= games) f |= AWF_FULL; if (m->rnd >= 4) f |= AWF_LATE; if (m->ov == 1 || m->ov == 2) f |= AWF_HIGH; if (m->from[0]) f |= AWF_TRADE; if (m->other[0]) f |= AWF_TWO; if (rook) f |= AWF_ROOK; if (m->cls == AWX_G) { if (m->sv >= 920) f |= AWF_SV920; if (m->w >= 35) f |= AWF_W35; if (m->so >= 5) f |= AWF_SO5; }
    if (m->cls & AWX_BOSS) { if (m->tp > 0 && m->exp > 0 && m->tp - m->exp >= 8) f |= AWF_OVER; if (m->out >= 110) f |= AWF_HURT; if (m->pw >= 8) f |= AWF_PO; } if (sk && m->pim != ASW_NA && m->pim <= 10) f |= AWF_CLEAN; if (sk && !m->pim && m->gp > 20) f |= AWF_NOPIM; if (po && sk && m->pgp > 7 && m->pg != ASW_NA && m->pa != ASW_NA) { if (m->pg * 2 >= m->pgp) f |= AWF_CLUTCH; if (m->pg + m->pa >= m->pgp) f |= AWF_PO1; } m->f = (m->f & AWF_NEWHC) | f; }
static asw_u64 asw_votes(const asw_aw* w) { if (!w->voted || w->secret || w->nc < 2 || w->votes < 5 || w->m[0].pts <= 0) return 0; int most = w->votes * (w->worth > 0 ? w->worth : 1); const asw_man *a = &w->m[0], *b = &w->m[1]; if (a->first >= w->votes) return AWN_UNAN; if (a->pts == b->pts) return AWN_TIE; if (a->first < b->first) return AWN_NOF; if ((a->pts - b->pts) * 100 < most * 7) return AWN_CLOSE; if (a->first * 100 >= w->votes * 72) return AWN_LAND; return AWN_ORD; }

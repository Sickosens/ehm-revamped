/* Players nearer to real life (out/DBCHECK1_MAP.md): single attributes of real men from public figures (NHL Edge, hits, fights, faceoffs, goals against assists), dbfix_list.inc, 0..20 as in the
   database; and rules for whole leagues, dbfix_groups.inc. Both files are made by bench/dbcheck1/make.py, never by hand. In a new career, before the abilities are
   moved, so that 0x4C0FE0 fits both at once. [season] real_attr=1.
   The vote: does the loaded database hold our changes already (the owner's own copy)? Every man of a list says "old" or "new", whichever he stands nearer to; more "new" than "old" = that list is
   left out, and the league rules with the attributes. A copy made with mkcopy.py also carries a mark (below), which is asked first; the vote is for a copy that lost it or was made with an earlier list. */
typedef struct { const char* name; short born, day, ca; unsigned char off, o, n; const char* why; } dbf_t;
static const dbf_t DBF[] = {
#include "dbfix_list.inc"
};
#define DBF_N ((int)(sizeof DBF / sizeof *DBF))
typedef struct { int uid; char def; unsigned char off, lo, hi; short maxca; signed char d; } dbg_t;   /* league, 1 defence 0 forwards 2 both, attribute, from, to (0..20), ability at most, change */
static const dbg_t DBG[] = {
#include "dbfix_groups.inc"
    { 0 } };
static int g_dbf_on, g_dbf_n, g_dbf_g;
typedef struct { int o, n, far_; } dbf_vote_t;
static void dbf_vote(dbf_vote_t* v, int now, int old, int nw, int most) { if (old == nw || !old) return; int a = now - old, b = now - nw; a = a < 0 ? -a : a; b = b < 0 ? -b : b; if ((a < b ? a : b) > most) { v->far_++; return; } if (a < b) v->o++; else if (b < a) v->n++; }
/* the mark mkcopy.py leaves in a copy: a dozen NHL men of the list have 1 more of 20 in Adaptability than the original (a new career puts Blocker, Glove and the goaltender's place of a skater back to 1, so those cannot carry it). 9 of 12 are enough */
typedef struct { const char* name; short born, day; unsigned char n; } dbm_t;
static const dbm_t DBM[] = {
#include "dbfix_mark.inc"
};
#define DBM_N ((int)(sizeof DBM / sizeof *DBM))
static int dbf_marked(const unsigned char* P, int k) { return P[0x78] == DBM[k].n; }
static int dbf_has(const dbf_vote_t* v) { return v->n >= 20 && v->n > v->o; }
/* where a value stands: 39..80 = the player record, 0..100 in memory; 200..207 = the man himself (Adaptability .. Temperament, live_edit.inc), 1..20 */
static unsigned char* dbf_at(unsigned char* P, unsigned char* d, int off) { return off >= 200 ? P + 0x78 + off - 200 : d + off; }
static int dbf_u(int off) { return off >= 200 ? 1 : 5; }
/* one attribute, u = 5 or 1 as above. 1 = done, 0 = he is there already (up: at the new value or over it; down: under it) */
static int dbf_put(unsigned char* x, int old, int nw, int u) { if (!old) { *x = (unsigned char)(u * nw); return 1; }   /* empty in the database: the game has just made something up */ if (nw > old ? *x >= u * nw - u / 2 : *x <= u * nw) return 0; int n = *x + u * (nw - old); *x = (unsigned char)(n < 1 ? 1 : n > 20 * u ? 20 * u : n); return 1; }
static void dbf_fit(unsigned char* P) { ((void (__fastcall*)(void*, int))VA(0x4C0FE0))(P, 0); }
/* the league rules for one man, 1 = something moved */
static int dbf_rules(unsigned char* P, unsigned char* d) { unsigned char *c = *(unsigned char**)(P + 0x38), *k; if (!c) c = *(unsigned char**)(P + 0x34); if (!c || !readable(c, 0x40)) return 0; k = *(unsigned char**)(c + 0x30); if (!k || !readable(k, 0x10)) return 0; int u = *(int*)(k + 0xC), n = 0; if (d[0x1F] >= 15) return 0;
    int df = (d[0x20] > d[0x21] ? d[0x20] : d[0x21]) >= (d[0x22] > d[0x23] ? d[0x22] > d[0x24] ? d[0x22] : d[0x24] : d[0x23] > d[0x24] ? d[0x23] : d[0x24]);
    for (const dbg_t* g = DBG; g->uid; g++) { if (g->uid != u || (g->off == 55 && (d[41] >= 58 || (d[57] >= 58 && d[75] >= 68))) || (g->def != 2 && g->def != df) || *(short*)(d + 0xC) > g->maxca) continue; int x = d[g->off]; if (x < 5 * g->lo - 2 || x > 5 * g->hi + 2) continue; x += 5 * g->d; d[g->off] = (unsigned char)(x < 1 ? 1 : x > 100 ? 100 : x); n = 1; } return n; }

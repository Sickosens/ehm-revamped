/* ---- rivalries between clubs and between national teams: what other modules may ask (rivalry.inc, out/RIVALRY_MAP.md). Safe at any time, game thread; 0 or "" when the feature is off. Only append ---- */
#ifndef RIVALRY_API_H
#define RIVALRY_API_H
int rv_heat(int club, int other);                       /* 0 to 100. The present men's teams of the nations have club numbers too (in_club) */
const char* rv_name(int club, int other);               /* "Battle of Alberta", "" when it has no name */
const char* rv_word(int heat);                          /* "Bitter", "Fierce", "Heated", "Real", "Warm", "Quiet" */
int rv_top(int club, int* other, int cap);              /* its rivals, hottest first; returns how many were written (12 and more only) */
int rv_league(int comp, int (*pair)[2], int cap);       /* the hottest pairs of a league (competition index), hottest first; comp -1 = national teams */
typedef struct { int gp, w[2], ot, gf[2], po_w[2], ser[2], fights, last_year, last_w[2]; } rv_h2h_t;      /* [0] = club, [1] = other: in this career. last: their last playoff series, spring of last_year (0 none), known ones from before the career too */
int rv_h2h(int club, int other, rv_h2h_t* o);
enum { RVE_SHEET = 1, RVE_TRADE };
void rv_event(int kind, int doer, int hurt, int pid);   /* something the module cannot see by itself: an offer sheet, a trade that has turned out one-sided (doer = the club that did it or gained) */
/* the match code: none of these draws a random number */
double rv_fight_x(int home, int away, int comp);        /* how much readier for a fight than in the average game of this league: 0.75 to 1.6, 1 on average */
double rv_seed(int home, int away, int comp);           /* the same for the anger of the opening faceoff: -4 to +14 points of mem_team_heat, 0 on average */
#endif

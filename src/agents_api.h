/* Player agents (agents.inc). Every function is safe for staff, filler people and players without a record: they have no agent and nothing changes (0, 1.0 or the plain text). */
#ifndef AGENTS_API_H
#define AGENTS_API_H
enum { AG_MONEY = 0, AG_TERM, AG_FIT, AG_PAT, AG_TOUGH, AG_LEAK, AG_SHEET, AG_TN };
double ag_ask(unsigned char* P, unsigned char* club);              /* what he asks of this club against the plain price: 0.92 .. 1.08, 1.0 on average */
double ag_c(unsigned char* P, int trait);                          /* -1 .. +1 against the average agent of players of this level and part of the world */
double ag_rel(unsigned char* P, unsigned char* club);              /* his agent and this club (and its GM): -100 .. +100 against the usual */
void ag_judged(unsigned char* P, unsigned char* rec, double ratio);/* he looks at an offer; ratio = the engine's reading, the money against his demand */
void ag_filed(unsigned char* rec, int tid, int job);               /* an offer was handed in */
void ag_broken(int pid, int cid);                                  /* a club walked away from talks */
const char* ag_who(unsigned char* P);                              /* sender of a private message: "Name (Player Agent)" or "Player Agent" */
void ag_loaded(void); void ag_saved(void); void ag_daily(void);
#endif

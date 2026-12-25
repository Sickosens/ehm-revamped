/* odds_api.h - one strength number and one win chance for everybody (odds.inc). Names FIXED Dec 24 2026; only append.
   Game thread only. Read only: writes nothing to the game, never draws a random number of the game. Safe with club -1.
   Worked out on the first question of a day and kept, so 32 clubs cost the same as one.
   Works for every league and for national teams, before the first game too (last year and roster), also with [odds] enabled=0 (that switch only hides the pages).
   For information only: chances, never stakes. */
#ifndef ODDS_API_H
#define ODDS_API_H
/* 1 = something is known about this club today; ask this first if 0.0 and "unknown" must be told apart */
int odds_known(int club);
/* expected goal difference a game against an AVERAGE club of the SAME league, neutral ice, usual goalie, today's injuries counted (+0.60 = clearly good). Same meaning as mr_club_strength. 0.0 when unknown. club = index (club +8) */
double odds_strength(int club);
/* chance 0..1 that `home_club` wins, overtime and shootout counted; neutral 1 = no home ice. Only the clubs: no starting goalie, no rest. .5 when unknown. Both from the same league or tournament */
double odds_win(int home_club, int away_club, int neutral);
/* chance 0..1 that a wins a series that needs `need` wins (4 = best of seven), a has home ice (2-2-1-1-1), standing at wa - wb */
double odds_series(int a, int b, int need, int wa, int wb);
/* the club's chance (0..1) from the last season simulation, -1 = not known */
enum { ODDS_CHAMP, ODDS_PLAYOFFS, ODDS_FIRST };
double odds_season(int club, int what);
#endif

/* ---- the season in review: what other modules may ask (review.inc, out/RIVALRY_MAP.md). Safe at any time; only append ---- */
#ifndef REVIEW_API_H
#define REVIEW_API_H
int review_open(int comp, int year);                    /* the page; comp -1 = the manager's own league, year = first year of the season, -1 = the newest. Returns as a screen handler does */
int review_ready(int comp, int year);                   /* 1 = that season is over and has a page */
enum { REV_BACK, REV_ROUT, REV_LONG, REV_NIGHT, REV_WALL, REV_CATS };       /* comebacks, biggest wins, longest games, a skater's night, a goalie's night */
typedef struct { int day /* serial as role_date */, home, away, gh, ga, ot /* 1 overtime, 2 shoot-out */, playoff, v /* goals behind; goals apart; seconds played; points; saves */, pid; const char* name; int g, a; } rev_game_t;
int review_games(int comp, int year, int cat, rev_game_t* out, int cap);    /* best first */
#endif

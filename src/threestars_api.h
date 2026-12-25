/* ---- stars of the week and the month: what other modules may ask (out/THREESTARS_MAP.md). Safe at any time; 0 when the feature is off ---- */
#ifndef THREESTARS_API_H
#define THREESTARS_API_H
enum { TS_WEEK, TS_MONTH };
enum { TS_STAR, TS_PLAYER, TS_GOALIE, TS_D, TS_F, TS_ROOKIE, TS_OFF, TS_DEF, TS_ROLES };                  /* TS_STAR: the NHL's three stars, the others one man each */
typedef struct { int pid, comp /* competition index */, club, day /* day it was announced, serial as role_date */; short year /* first year of the season */, born; unsigned char span, role, place /* 1, 2, 3; 1 for a single award */, gp, g, a, gw, w, l, so; short sv, ga; const char* name; } ts_star_t;
typedef struct { int pid, club, n, first, second, third, months; const char* name; } ts_top_t;             /* months: how many of n were stars of the month */
int ts_count(int pid, int comp, int year, int span, int place);      /* how often. comp, year, span -1 = any; place 0 = any */
int ts_list(int comp, int year, int span, ts_star_t* out, int cap);  /* oldest first, by place; span -1 = both. returns how many */
int ts_top(int comp, int year, ts_top_t* out, int cap);              /* the men named most often in a season, rookies of the month left out */
const char* ts_role_name(int comp, int span, int role);              /* "Star of the Week", or the name of the award in the database */
#endif

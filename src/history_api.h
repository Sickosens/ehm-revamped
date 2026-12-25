/* ---- the archive of seasons and trophies: what other modules may ask (out/HISTORY_API.md). FIXED, do not change ---- */
#ifndef HISTORY_API_H
#define HISTORY_API_H
typedef struct { unsigned short year; unsigned char scope; /* 0 club trophy, 1 individual award, 2 international medal, 3 continental */ unsigned char place; /* 1 gold/winner, 2, 3 */ int trophy; /* engine id of the competition or award */ int who; /* person id, or club/nation id for team records */ int club; /* club or nation at the time */ } hist_troph_t;
enum { HIST_CLUB = 0, HIST_AWARD = 1, HIST_INTL = 2, HIST_CONT = 3 };
int hist_person(int pid, hist_troph_t* out, int cap);                    /* newest first; returns how many were written */
int hist_team(int club, int nation, hist_troph_t* out, int cap);         /* one of the two is -1 */
const char* hist_trophy_name(int trophy, int scope);                     /* never 0; "" when the database does not know it */
const char* hist_year_name(int trophy, int scope, int year);             /* "2026-27", or "2027" for a tournament */
#endif

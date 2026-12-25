/* media_api.h - the invented outlets: names, power rankings, draft lists, predictions, mock drafts (media.inc and its parts, out/MEDIARANK_MAP.md). Only append.
   Game thread only; reads what the module has kept, never draws a random number of the game. With [outlets] enabled=0 or without a career everything returns 0 (or ""). */
#ifndef MEDIA_API_H
#define MEDIA_API_H
/* outlets: 0 .. md_outlets() - 1 are the ones the player sees. Names, colours and lines can be edited in ehm_modern_media.cfg */
int md_outlets(void);                                   /* seven when all are shown */
const char* md_outlet_name(int o);                      /* never 0 */
const char* md_outlet_short(int o);                     /* two or three letters */
unsigned md_outlet_colour(int o);                       /* 0xRRGGBB */
const char* md_outlet_about(int o);                     /* one line */
/* power rankings of the NHL, the newest: place 1.., 0 = none yet. o -1 = the average of the outlets shown */
int md_power(int club, int o);
int md_power_last(int club, int o);                     /* a week before */
/* expected goals a game better than an average NHL club, from results, opponents, chances, names and injuries. 0 = no answer */
int mr_club_strength(int club, double* goals);
/* draft lists for the next NHL draft, the newest. 0 when there is none */
int md_draft_lists(int o);                              /* 1 = this outlet ranks prospects */
int md_consensus(int* pid, int cap);                    /* best first; returns how many */
int md_rank(int pid, int o);                            /* 1.., 0 = not on his list; o -1 = consensus */
int md_span(int pid, int* hi, int* lo);                 /* best and worst place */
int md_first(int kind);                                 /* person: 0 first forward, 1 first defenseman, 2 first goalie, 3 the one an outlet likes much more than the others, 4 first left wing, 5 center, 6 right wing, 7 left D, 8 right D; -1 none */
int md_fan(int pid);                                    /* the outlet that has him highest, -1 */
int md_quote(int pid, int o, char* t, int cap);         /* his style, his strength, the doubt. o -1: any outlet that ranks him */
/* mock drafts, first round. ed: 0 after the lottery, 1 a week before, 2 on the morning; -1 the newest */
typedef struct { int pick, club, orig, pid; } md_mock_t;      /* club picks now, orig: whose pick it was */
int md_mock(int o, int ed, md_mock_t* out, int cap);    /* returns the number of picks */
int md_mock_line(int o, int ed, int pick, char* t, int cap);  /* the sentence to the pick */
#endif

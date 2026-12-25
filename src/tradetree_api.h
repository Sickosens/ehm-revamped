/* The trade tree for other modules (tradetree.inc, out/TRADETREE_MAP.md). Game thread, any day. Only reads; every function answers 0 before a career is loaded or with [tradetree] enabled=0.
   A trade is named by a number from tree_find / tree_best; it is good until the next day, load or trade. Side 0 / 1 = club[0] / club[1]. Nothing here tells hidden ability: all of it comes from figures everybody can see. */
#ifndef TRADETREE_API_H
#define TRADETREE_API_H
typedef struct { int year, day;            /* the game's calendar: day 0 = January 1 */
    int club[2], gm[2];                    /* club index; person id of the GM of that day, -1 not known */
    int men[2], picks[2];                  /* what each side GOT */
    int best[2]; } tree_deal_t;            /* person id of the best known man each side got, -1 none */
int tree_count(void);                                                /* trades known, all leagues */
int tree_find(int year0, int day0, int club, int* out, int cap);     /* trades since that day, newest first; club -1 = the NHL */
int tree_deal(int trade, tree_deal_t* o);
int tree_grade(int trade, int years, int side, char* why, int n);    /* 0..100 (50 = even), years 0 = on the day, 1, 3, 5, 99 = today; -1 = too early or not known. why = one sentence, may be 0 */
const char* tree_letter(int grade);                                  /* "B+" */
int tree_best(int club, int gm, int year0, int worst, int* out, int cap);   /* best (worst) trades for a club or a GM (the other -1); both -1 = the NHL's most one-sided ones. Works through all of them: not for a daily run */
int tree_open_person(int pid);                                       /* the page; returns as a screen handler does */
int tree_open_club(int club);
#endif

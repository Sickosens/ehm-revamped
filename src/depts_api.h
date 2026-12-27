/* Departments of a club: amateur scouting, pro scouting, player development (depts.inc). A head is a man on the club's list of scouts (engine job 9, club+0x1EC) with our position on top.
   Only leagues that have such posts (NHL; some others a smaller set): everywhere else dept_has is 0, the head is 0 and every number is neutral.
   scouting2.inc and others use these with  #ifdef DEPTS_API_H  so that both parts also compile alone. Everything is cheap (a table per club, filled once a week) and safe with any pointer. */
#ifndef DEPTS_API_H
#define DEPTS_API_H
enum { DEPT_AMATEUR = 0, DEPT_PRO = 1, DEPT_DEV = 2, DEPT_N = 3 };
/* position of a man; 0 = none (plain scout) */
enum { DPO_NONE = 0, DPO_AMATEUR, DPO_PRO, DPO_DEVDIR, DPO_DEVCOACH, DPO_DEVGOAL, DPO_ADVISER /* special assistant to the GM: a retired player who learns the office (afterhockey.inc); no post that is filled by itself */, DPO_N };
/* direction of the amateur department */
enum { DD_BALANCED = 0, DD_UPSIDE, DD_SAFE, DD_SIZE, DD_SKILL, DD_SENSE, DD_EUROPE, DD_NAMERICA, DD_OVERAGE, DD_N };
int dept_on(void);
int dept_has(unsigned char* club, int dept);                    /* 1 = clubs of this league have such a department */
unsigned char* dept_head(unsigned char* club, int dept);        /* the director, 0 = the post is empty */
double dept_quality(unsigned char* club, int dept);             /* -1..1 against the average of the league (0), an empty post is below 0 */
int dept_direction(unsigned char* club);                        /* DD_: what the amateur scouts are told to look for */
const char* dept_dirname(int dd);                               /* "Upside", "Low risk" ... */
int dept_position(unsigned char* P);                            /* DPO_ of a man at his present club */
const char* dept_title(unsigned char* P);                       /* "Director of Amateur Scouting" ..., 0 = plain scout */
int dept_isdev(unsigned char* P);                               /* 1 = he works in player development: on the list of scouts, but no scout. Leave him out of coverage, reports and averages of scouts */
double dept_fit(unsigned char* P);                              /* -1..1 how well a scout suits the head of his department (0 = no head or no scout) */
/* scouting: relative correction of the error of a scout's judgement, about .88 (best department, right man) .. 1.12; 1 = neutral. pro = the player judged is a pro (trade, free agent, waivers), else a draft prospect */
double dept_error(unsigned char* club, unsigned char* scout, int pro);
/* the direction's lean on a draft prospect in points of the list, about -6..6, mean about 0 over a draft class: it moves attention and order, it is no gain in itself */
double dept_lean(unsigned char* club, unsigned char* prospect);
int dept_set_direction(unsigned char* club, int dd);            /* the human manager's choice; 1 = done. -1 = leave it to the director */
/* ---- hooks into the other files ---- */
double dept_develop(unsigned char* P); int dept_keep(unsigned char* P); void dept_ask(float* w, unsigned char* P, unsigned char* club, int job); int dept_maxpay(unsigned char* fin, int w);
int dept_text(unsigned char* P, char* o, int n, int brief); int dept_menu(int ret, unsigned char* P, int menu); int dept_click(int ev, int v, unsigned char* P); int dept_contract(int row, unsigned char* E, unsigned char* F); int dept_pick(int v); int dept_place(unsigned char* club, unsigned char* P); void dept_after(void);
void dept_task(unsigned char* P); double dept_rehab(unsigned char* P); void dept_returns(int day); double dept_calm(unsigned char* P); unsigned dept_deal(int club);
int dept_answer(unsigned char* P, unsigned char* club, unsigned char* o); int dept_profile(unsigned char* P, int row, int n, int tab, int* stop); int dept_draft_x1000(unsigned char* club, unsigned char* P); double dept_draft_error(unsigned char* club, unsigned char* P); double dept_room(unsigned char* S, unsigned char* P, double* l);
void depts_loaded(void); void depts_daily(void); void depts_saved(void);
#endif

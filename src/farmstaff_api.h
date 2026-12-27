/* The NHL club's say in the staff of its AHL farm team (farmstaff.inc, farmstaff_ui.inc; out/FARMSTAFF_MAP.md). Safe with any pointer; everything is neutral when [farmstaff] enabled=0 */
#ifndef FARMSTAFF_API_H
#define FARMSTAFF_API_H
static int g_afs_own;      /* > 0 while the NHL manager's own choice is looked at or signed: nothing here is in the way */
int afs_hands(unsigned char* club);                                                   /* 1 = a farm team whose NHL manager decides about its coaches himself or wants to be asked: no automatic hiring and firing there */
int afs_closed(unsigned char* club, unsigned char* P);                                /* 1 = this man is not signed by himself: see afs_hands. A man of the club and the one who is just being signed are free */
double afs_say(unsigned char* P, unsigned char* club, int job);                       /* factor on a candidate for head coach (7) or assistant (8) of a farm team: what the NHL club thinks of him. 1 at every other club */
int afs_fire(unsigned char* club, unsigned char* hc, const char* why);                /* 1 = the farm team may not let him go by itself (the NHL manager is told or asked) */
unsigned char* afs_target(unsigned char* P, unsigned char* club);                     /* the club this offer of the human is for: his own one, or the farm team ("Works For" in the offer) */
int afs_contract(int row, unsigned char* E, unsigned char* F, int room); int afs_pick(int v); int afs_wage(unsigned char* P, unsigned char* club, int r);  /* offer screen */
int afs_menu(int ret, unsigned char* P, int menu); int afs_click(int v, unsigned char* P);     /* person menu; farmstaff_ui.inc */
void farmstaff_loaded(void); void farmstaff_daily(void); void farmstaff_saved(void);
#endif

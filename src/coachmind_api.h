/* coachmind.inc: what a coach thinks of his players and how he runs a bench. Every call is safe with null pointers and gives the neutral value (0) when the
   module is off, the coach does not know the man, or the club has no head coach. Read only: nothing here changes the memory. */
#ifndef COACHMIND_API_H
#define COACHMIND_API_H
double cmi_trust(unsigned char* coach, unsigned char* P);          /* -4.5..4.5 on lineup.inc's scale (1 = two points of ability): what counts tonight, form included */
double cmi_opinion(unsigned char* coach, unsigned char* P);        /* -1..1: the lasting opinion of a man he has coached, also when they are at different clubs now */
int cmi_games(unsigned char* coach, unsigned char* P);             /* games P has played for this coach since the mod runs */
int cmi_state(unsigned char* club, unsigned char* P, int* left);   /* AI clubs: 0 nothing, 1 moved down, 2 scratched as a message, 3 moved up; left = games still to go */
int cmi_former(unsigned char* coach, int club, int* fired);        /* games he coached this club in an earlier job, 0 = never */
int cmi_habits(unsigned char* coach, char* b, int n);              /* "Short leash, trusts veterans, rides the hot goalie"; 0 = nothing to say */
enum { CMIT_LEASH, CMIT_YOUTH, CMIT_VET, CMIT_JUGGLE, CMIT_HOT, CMIT_WORK, CMIT_DETAIL, CMIT_ATT, CMIT_N };
double cmi_trait(unsigned char* coach, int t);                     /* about -1..1, 0 = the usual coach. LEASH + patient, JUGGLE + changes lines often, HOT + rides the hot goalie, WORK + his number one plays nearly every night */
#endif

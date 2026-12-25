/* What a general manager is like, what he plans and whom he trusts (gmmind.inc). For the trade screens and for other modules. Everything only reads; clubs and people are
   the game's records. All functions answer 0 / "" when [gmmind] is off, the club has no plan (league not played) or the GM is a human. Texts are plain ASCII, ready to draw. */
#ifndef GMMIND_API_H
#define GMMIND_API_H
enum { GMT_DRAFT = 0, GMT_HUNT, GMT_VALUE, GMT_LOYAL, GMT_GAMBLE, GMT_QUIET, GMT_N };
enum { GMP_NONE = 0, GMP_CONTEND, GMP_RETOOL, GMP_REBUILD, GMP_STAND, GMP_N };
enum { GMN_NONE = 0, GMN_GOALIE, GMN_D1, GMN_D2, GMN_CENTRE, GMN_WING, GMN_DEPTH, GMN_KIDS, GMN_N };
typedef struct { int gm;            /* person id */
    int type, second;               /* GMT_ */
    int plan, until;                /* GMP_, last season of the plan (2028 = 2028-29) */
    int need[3];                    /* GMN_, most important first, 0 = no more */
    int pressure;                   /* 0..100: how close he is to losing his job */
    int new_gm; } gmm_info_t;       /* 1 = in his first year */
int gmmind_info(unsigned char* club, gmm_info_t* o);                                /* 1 = filled in */
const char* gmmind_type_name(int type);                                             /* "Patient drafter" */
const char* gmmind_plan_name(int plan);                                             /* "Contending" */
const char* gmmind_need_name(int need);                                             /* "a number one goalie" */
int gmmind_trust(unsigned char* club, unsigned char* other);                        /* -100..100: what the GM of club thinks of the GM of other (a human too) */
int gmmind_trust_line(unsigned char* club, unsigned char* other, char* b, int n);   /* "Does not trust you: 3 poor offers", length, 0 = nothing special */
int gmmind_plan_line(unsigned char* club, char* b, int n);                          /* "Rebuilding until 2029. Looking for young talent and a top centre" */
int gmmind_why_not(unsigned char* club, unsigned char* other, unsigned char* P, int reason, double r, char* b, int n);  /* his own words when he says no. P = his player you asked for (may be 0), reason = the
                                                                                       engine's code from 0x7ADB10, r = value of the offer to him / best thing he gives, 0 = even */
int gmmind_why(unsigned char* club, unsigned char* other, unsigned char* P, char* b, int n);                            /* his own words on why he wants P (0 = picks) */
double gmmind_call(unsigned char* club, unsigned char* other);                      /* -4..4: how gladly he calls this GM. For lists that decide who is called first */
double gmmind_want(unsigned char* club, unsigned char* P, unsigned char* owner);    /* -6..6: how much this GM would like to have P (type, need, old acquaintance, trust in the owner's GM) */
double gmmind_keep(unsigned char* P, unsigned char* club);                           /* -0.07..0.07 on the scale of of_keep_math in office.inc: does he re-sign his own man? */
double gmmind_sell(unsigned char* club, unsigned char* P);                          /* -6..6: how gladly he would move P, his own player */
double gmmind_phone(unsigned char* club);                                           /* about 0.6..1.4, NHL average 1: how often he looks for a deal */
#endif

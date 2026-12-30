/* benchcalls_api.h - what a match screen can read and ask about both benches (benchcalls.inc). Only 2D matches. FINAL layout: only append from here on.
   Game thread only, between two steps of the match (a screen's draw or click code is fine). All functions are safe with a null or strange pointer and answer 0 / -1 then. */
#ifndef BENCHCALLS_API_H
#define BENCHCALLS_API_H
/* three choices that combine; 0 is the default of each */
enum { BM_PLAN, BM_TONE, BM_BENCH, BM_N };
enum { BP_OUR, BP_PACE, BP_DEEP, BP_PROTECT, BP_GOFORIT, BP_N };   /* Our Game, Push the Pace, Pucks Deep, Protect the Lead, Go For It */
enum { BT_STEADY, BT_CHECKS, BT_DISCIPLINE, BT_N };                /* Steady, Finish Checks, Stay Disciplined */
enum { BB_ROLL, BB_SHORT, BB_MATCH, BB_N };                        /* Roll Four Lines, Shorten the Bench, Match Top Line */
int bc_count(int menu);                     /* number of entries of a menu */
const char* bc_name(int menu, int k);       /* "Push the Pace" */
const char* bc_hint(int menu, int k);       /* a few words: "D joins the rush" */
const char* bc_title(int menu);             /* "Plan", "Tone", "Bench" */

/* eng = the match object (live game object +0x5C) */
#define BM_FIGHT 4                          /* "Send a Message": 1 = somebody drops the gloves at the next faceoff he gets */
int bc_seat(void* eng);                     /* as bc_side, but also the manager's club when his head coach runs the bench: then a call is what the coach is told, and it holds from the next period on */
int bc_coach(void* eng);                    /* 1 = the head coach runs that bench */
int bc_next(void* eng, int menu);           /* 1 = what he asked for waits for the next period */
int bc_said(void* eng, int menu);           /* 1 = the coach has just said no to this */
int bc_side(void* eng);                     /* side (0 home, 1 away) whose bench the manager in front of this screen runs himself; -1 = none, so no menus */
int bc_choice(void* eng, int menu);         /* what he has asked for; -1 = no bench of his. The team takes it up at its next faceoff or line change */
int bc_choose(void* eng, int menu, int k);  /* the manager's choice; 1 = changed (draw again), 0 = nothing to do or not his bench */

/* tags of a man, bits of bcv_man_t.kind */
enum { BVM_TIRED = 1, BVM_RATTLED = 2, BVM_HOT = 4, BVM_PEST = 8, BVM_RISK = 16 /* hurt easily tonight */, BVM_ANGRY = 32, BVM_HURT = 64 };
typedef struct { int pid; unsigned char side, ix /* 0-2 goalies, 3-22 skaters */, energy /* 0-100 */, level /* 1-3, how much */; int kind; char why[56]; } bcv_man_t;
typedef struct { int pid[3]; int sec; short cf, ca, gf, ga; float xf, xa; short hf, ha, hit; } bcv_line_t;   /* 5 on 5 tonight. CF% = 100 * cf / (cf + ca). pid 0 = empty place; a pair has two */
typedef struct {
    int size;                               /* sizeof(bcview_t) of the DLL, set by bc_view */
    int club[2], per, min, sec, over;
    struct {
        unsigned char now[BM_N];            /* what the team is playing right now */
        unsigned char asked[BM_N];          /* the manager's own bench: what he asked for, else the same as now */
        unsigned char who;                  /* 0 the AI coach, 1 the head coach of a manager's club, 2 the manager himself */
        unsigned char wear;                 /* 0-100: how much of the message has worn off (the same thing for too long) */
        unsigned char legs;                 /* 0-100: average energy of his top nine forwards and top four D */
        unsigned char pad;
        int since[BM_N];                    /* seconds of game clock since each choice was made; 0 for a default that was never changed */
        int changes;                        /* changes so far */
        char reason[64];                    /* one short line, "" when there is nothing to say: "Down one, six minutes left" */
    } bench[2];
    bcv_line_t line[2][4], pair[2][3];
    int sog[2], att[2]; float xg[2];        /* all situations; xg < 0 = not known */
    int blood;                              /* bad blood 0-10 */
    int nwhy; char why[3][80];              /* its main reasons, the biggest first */
    int nman; bcv_man_t man[24];            /* the most important first */
} bcview_t;
int bc_view(void* eng, bcview_t* out);      /* 1 = filled. About 0.1 ms: once or twice a second is fine. After the final buzzer it gives the last picture (over = 1) */
#endif

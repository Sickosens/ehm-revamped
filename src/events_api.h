/* What the trade deadline screen and the free agent frenzy screen can read, between two rounds or on any day (events_api.inc).
   Every call only reads the game, but evx_answer(), which presses the inbox's own button. Clubs and players are the game's ids: club_by_index(club), find_by_id(9, pid). Money is a year, in dollars. Lists return how many were filled in.
   Call from the game's own thread (drawing or an event), never while a round is being worked out: evx_busy(). */
#ifndef EVENTS_API_H
#define EVENTS_API_H
enum { EVX_NONE = 0, EVX_FRENZY = 1, EVX_DEADLINE = 2 };                                  /* kind, bits: both can fall on the same day */
enum { EVX_PLAYER = 'P', EVX_RIGHTS = 'R', EVX_PICK = 'K', EVX_CASH = 'C', EVX_KEPT = 'S' };
typedef struct { int kind, round, rounds, slot;      /* round 1..rounds (0: not started), slot 0 morning 1 afternoon 2 evening */
    int club;                                        /* the human's club, -1 none */
    int trades, per_round[13];                       /* trades today in his league; per_round[1..rounds] */
    int signed_today, signed_round[13];              /* July 1: signed by NHL clubs */
    int waiting;                                     /* trade offers he has to answer */
    int offers_out, offers_money;                    /* his own offers to free agents and what they cost together */
    int cap_room, has_cap;                           /* has_cap 0: his league has no salary cap (or he has no club), cap_room means nothing */
    int closed;                                      /* the deadline has passed: the last look at the day */
    int comp; } evx_day_t;                           /* the league the lists are about (competition number, 11000 = NHL) */
typedef struct { char what; int to;                  /* the club that gets it */
    int pid;                                         /* player, rights, salary kept; -1 for a pick */
    int round, year, orig;                           /* a pick: round, draft year, whose pick it was */
    int pct;                                         /* EVX_KEPT: percent of his salary the other club keeps */
    int amount; } evx_item_t;
typedef struct { int day, round, a, b, n, big; evx_item_t it[16]; } evx_trade_t;          /* a, b: the clubs. big: a star or a 1st-round pick moved. day: g_day_seq */
typedef struct { evx_trade_t t; int id, serial;      /* the game's offer, good while evx_offer_ok(id, serial) */
    int fair;                                        /* what he gets against what he gives, as his club values it: -100 .. +100, 0 = even */
    int clause_pid, clause;                          /* his player with a clause in force in the deal, -1 none; clause as in evx_block_t */
    int counter;                                     /* 1: their answer to an offer of his; t = what they want now */
    int open; } evx_offer_t;                         /* 1: they ask him to name his price, there is nothing to accept yet */
enum { EVX_WHY_RENTAL = 0, EVX_WHY_ASKED_OUT, EVX_WHY_SURPLUS, EVX_WHY_CAP, EVX_WHY_LISTEN };   /* LISTEN: a franchise man of a club that rebuilds, three in the league at most */
typedef struct { int pid, club, pos, age, hit, until, why, clause; } evx_block_t;         /* pos: 0 G 1 LD 2 RD 3 LW 4 C 5 RW; until: year his deal ends; clause 0 none 1 NTC 2 NMC 3 list */
typedef struct { int club, side, need, block, cap_room; } evx_club_t;                     /* side +1 buys, -1 sells, 0 neither; need: position group 0 G 1 D 2 F, -1 none; block: players on the block */
enum { EVX_R_TALKS = 0, EVX_R_SHOPPING, EVX_R_REFUSED };                                  /* two clubs talked about him, his club offers him around, he said no to club2 */
typedef struct { int kind, club, club2, pid, round; } evx_rumour_t;
enum { EVX_W_MONEY = 0, EVX_W_CONTENDER, EVX_W_TERM };
typedef struct { int pid, pos, age, ask, years, want, nclubs, clubs[8], best, best_club, mine, lead; } evx_fa_t;   /* best: the best money on the table; mine: his offer, 0 none; lead: 1 the human leads, -1 somebody else, 0 no offer of his */
typedef struct { int pid, pos, age, money, years, lead, best, best_club, interest; } evx_mine_t;                   /* interest 0..100: his offer against what the player settles for */
typedef struct { int pid, club, money, years, round; } evx_signed_t;
typedef struct { int club, room; } evx_cap_t;
int evx_busy(void);
int evx_ready(void);                                 /* before a page reads anything: 1 = go on. After a load it first takes over this career's memory, which otherwise waits for the first day (events_api.inc) */
int evx_day(evx_day_t* o);
int evx_trades(evx_trade_t* o, int max);             /* today, newest first, the human's league (the NHL without a human) */
int evx_desk(evx_offer_t* o, int max);               /* trade offers waiting for the human */
int evx_offer_ok(int id, int serial);                /* it still waits for his answer */
int evx_answer(const evx_offer_t* o, int yes);       /* the buttons Accept / Reject of the news item. 1 = done */
int evx_waives(int pid, int club);                   /* would he accept a trade to this club? the question the game asks when a trade goes through: 1 yes, 0 no, -1 cannot say */
int evx_block(evx_block_t* o, int max);              /* best first; his league (the NHL without a club) */
int evx_market(evx_club_t* o, int max);              /* buyers, then the rest, then sellers; the same league */
int evx_rumours(evx_rumour_t* o, int max);           /* newest first; only what was really considered */
int evx_free_agents(evx_fa_t* o, int max);           /* best first; NHL: July 1 to early October; other leagues: who has offers today */
int evx_my_offers(evx_mine_t* o, int max);
int evx_signed(evx_signed_t* o, int max);            /* newest first; the NHL and his own league */
int evx_caps(evx_cap_t* o, int max);                 /* most room first; none for a manager outside the NHL */
int evx_agent(int pid, int club, char* o, int cap);  /* one line about his agent, 0 = nothing to say */
int evx_kind(void);                                  /* EVX_FRENZY, EVX_DEADLINE: rounds are being played today */
void evx_closing(int on);
#endif

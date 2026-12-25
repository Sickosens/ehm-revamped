// EHM Modern - memory / heat core. Pure logic, no game access. Unit-tested offline.
#ifndef EHM_HEAT_H
#define EHM_HEAT_H
#include <stdint.h>
#include <stdio.h>
#define MEM_MAX 20000   /* a season in the user's logs keeps about 1000 */
enum { MT_CHIRP, MT_CLEAN_BIG_HIT, MT_SCRUM, MT_FIGHT, MT_HIT_ON_STAR, MT_DIRTY_PENALISED, MT_DIRTY_UNCALLED,
       MT_INJURY_CLEAN, MT_INJURY_DIRTY, MT_INJURY_SEVERE_DIRTY, MT_GOALIE_RUN, MT_BRAWL, MT_TYPE_COUNT };
enum { MF_ANSWERED = 1, MF_SUSPENDED = 2, MF_PLAYOFF = 4, MF_BLAME = 8 };
typedef struct {
    int32_t actor, victim;          // game person ids
    int32_t actor_club, victim_club;
    int32_t day;                    // absolute day number of the incident
    uint8_t type, flags;
    uint16_t pad;
    float base;                     // seriousness at creation (0-100)
    float strength;                 // current strength after fading
    float grudge;                   // victim-side personality factor on how long it lasts (0.6-1.6)
} mem_rec;
typedef struct { mem_rec* r; int n, cap; int32_t today; } mem_store;

void  mem_init(mem_store* s);
void  mem_free(mem_store* s);
void  mem_moved(void);                                    // records were taken away or moved by somebody else
extern int mem_index;                                     // [speed] heat_index
// victim_star: 0/1, rival: 0/1. grudge: from victim personality (see heat_grudge_factor). Returns record index.
int   mem_add(mem_store* s, int type, int actor, int victim, int actor_club, int victim_club, int day,
              int flags, int victim_star, int rival, float grudge);
void  mem_advance(mem_store* s, int day);                 // fade everything to this day, drop dead records
void  mem_answer(mem_store* s, int actor, int victim);    // victim (or his team) got his answer from actor
float mem_pair_heat(const mem_store* s, int a, int b);    // 0-100, both directions
float mem_team_vs_player(const mem_store* s, int club, int player); // how much this club wants this player
float mem_team_heat(const mem_store* s, int club_a, int club_b);    // 0-100 bad blood
int   mem_recent_fights(const mem_store* s, int player, int today, int window);
float mem_dirty_rep(const mem_store* s, int player);      // 0-100 league-wide dirty reputation
int   mem_save(const mem_store* s, const char* path);
int   mem_load(mem_store* s, const char* path);
int   mem_write(const mem_store* s, FILE* f);
int   mem_read(mem_store* s, FILE* f);

// attributes on the game's 1-20 scale
float heat_grudge_factor(int sportsmanship, int aggression, int professionalism, int temperament);
// starting heat of a game (0-100)
float heat_game_start(const mem_store* s, int club_a, int club_b, int playoff, int rival, float toughness_a, float toughness_b);
// multiplier on the engine's own fight chance for player a vs player b at this moment (>= 0)
float heat_fight_multiplier(float game_heat, float pair_heat, float league_fight_scale, int staged_window);
#endif

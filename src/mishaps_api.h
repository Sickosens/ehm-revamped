#ifndef MISHAPS_API_H
#define MISHAPS_API_H
/* mishaps_api.h: broken sticks, glass, nets, helmets and the like, for whoever draws or lists them (mishaps.inc, out/mishaps/MISHAPS_MAP.md). Read only.
   mishaps.inc already calls scene_push (view2d_api.h) for everything that can be drawn; this list is for other screens. */
enum { MS_SHOT, MS_SLASH, MS_BLOCK, MS_DRAW, MS_BATTLE, MS_DROP,      /* a skater's stick: on his own shot, slashed, blocking a shot, on a faceoff, along the boards; knocked out of his hands whole */
       MS_GSTICK, MS_GBLADE, MS_MASK, MS_GGEAR,                       /* goalie: stick, skate blade, mask, straps */
       MS_GLASS, MS_NET, MS_STUCK, MS_REFHURT, MS_HELMET, MS_EDGE, MS_BLADE, MS_REF, MS_BOUNCE,
       MS_ICE, MS_TECH, MS_OBJECTS, MS_HATS, MS_CUT, MS_MANY, MS_KEPT, MS_CHALL, MS_THROWN, MS_OWN, MS_N };
typedef struct { int kind, id, id2;        /* MS_*, the man it happens to and the other one (person ids, -1 = nobody) */
    void *pl, *pl2;                        /* the engine's players of this match */
    int x, y;                              /* where on the ice, engine units as pl+0x10 / +0x14 */
    int t0, t1;                            /* from, to: match time in ms (eng+0x172C, runs in stoppages too). t1 = 0: still going on (no stick yet, still in the dressing room) */
    int stop, give; } mishap_t;            /* stop = extra ms the whistle lasts; give = person id of the man who gave him his stick, 0 = none */
int mishaps_get(void* eng, mishap_t* out, int max);   /* the last mishaps of this match (up to 24), oldest first. Call between two steps through rp_look, or from the match itself */
int mishaps_nostick(void* eng, void* pl);              /* 0 has his stick, 1 none, 2 a goalie with nothing or a borrowed one, 3 skate trouble */
#endif

#include "heat.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
static const float BASE[MT_TYPE_COUNT] = { 8, 12, 18, 22, 35, 40, 58, 40, 75, 92, 45, 60 };
static const int   BLAME[MT_TYPE_COUNT] = { 0, 0, 0, 0, 1, 1, 1, 0, 1, 1, 1, 1 };
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
/* speed: who is in which record. After a season there are 8,000 and more records, and every question below walked all of them, 15 times for each look at a fight. For each man the numbers of his records, oldest first,
   so that the sums are added up in the same order as before; what a record says is read from the record itself. The lists belong to one array of records: new records at its end are added at the next question, everything
   that takes records away or moves them says so (mem_moved). mem_index = 0: as before */
#define MI_B 4096
int mem_index = 1; static unsigned mi_ver = 1; static const mem_rec* mi_r; static unsigned mi_of; static int mi_n, mi_head[2][MI_B], mi_tail[2][MI_B], mi_next[2][MEM_MAX + 64];   /* 0 by actor, 1 fights by victim */
void mem_moved(void) { mi_ver++; }
static unsigned mi_h(int id) { return ((unsigned)id * 2654435761u) >> 20; }
static void mi_put(int k, int id, int i) { unsigned h = mi_h(id); mi_next[k][i] = -1; if (mi_head[k][h] < 0) mi_head[k][h] = i; else mi_next[k][mi_tail[k][h]] = i; mi_tail[k][h] = i; }
/* 1 = the lists are right for this store */
static int mi_ok(const mem_store* s) { if (!mem_index || s->n < 48 || s->n > MEM_MAX) return 0; if (mi_r != s->r || mi_of != mi_ver || s->n < mi_n) { memset(mi_head, -1, sizeof mi_head); mi_n = 0; mi_r = s->r; mi_of = mi_ver; }
    for (; mi_n < s->n; mi_n++) { mi_put(0, s->r[mi_n].actor, mi_n); if (s->r[mi_n].type == MT_FIGHT) mi_put(1, s->r[mi_n].victim, mi_n); } return 1; }
#define MI_EACH(i, id) for (int i = mi_head[0][mi_h(id)]; i >= 0; i = mi_next[0][i])
void mem_init(mem_store* s) { mem_moved(); memset(s, 0, sizeof *s); }
void mem_free(mem_store* s) { mem_moved(); free(s->r); memset(s, 0, sizeof *s); }
// half-life in days by seriousness tier
static float half_life(float base) {
    if (base < 20) return 2.0f;
    if (base < 45) return 30.0f;
    if (base < 75) return 200.0f;
    return 900.0f;
}
int mem_add(mem_store* s, int type, int actor, int victim, int actor_club, int victim_club, int day,
            int flags, int victim_star, int rival, float grudge) {
    if (type < 0 || type >= MT_TYPE_COUNT) return -1;
    if (day > s->today) mem_advance(s, day);
    if (s->n >= MEM_MAX) { mem_moved(); memmove(s->r, s->r + MEM_MAX / 4, (s->n - MEM_MAX / 4) * sizeof *s->r); s->n -= MEM_MAX / 4; }   /* never without end: the oldest go */
    if (s->n == s->cap) { int nc = s->cap ? s->cap * 2 : 256; mem_rec* nr = realloc(s->r, nc * sizeof *nr); if (!nr) return -1; if (nr != s->r) mem_moved(); s->r = nr; s->cap = nc; }
    float b = BASE[type];
    if (victim_star) b *= 1.35f;
    if (flags & MF_PLAYOFF) b *= 1.5f;
    if (rival) b *= 1.2f;
    // repeat offender against the same victim or club
    float prior = 0; if (mi_ok(s)) { MI_EACH(i, actor) if (s->r[i].actor == actor && (s->r[i].victim == victim || s->r[i].victim_club == victim_club) && (s->r[i].flags & MF_BLAME)) prior += s->r[i].strength; }
    else for (int i = 0; i < s->n; i++) if (s->r[i].actor == actor && (s->r[i].victim == victim || s->r[i].victim_club == victim_club) && (s->r[i].flags & MF_BLAME)) prior += s->r[i].strength;
    if (prior > 30 && BLAME[type]) b *= 1.5f;
    b = clampf(b, 1, 100);
    mem_rec* r = &s->r[s->n]; memset(r, 0, sizeof *r);
    r->actor = actor; r->victim = victim; r->actor_club = actor_club; r->victim_club = victim_club; r->day = day;
    r->type = (uint8_t)type; r->flags = (uint8_t)(flags | (BLAME[type] ? MF_BLAME : 0));
    r->base = b; r->strength = b; r->grudge = clampf(grudge, 0.6f, 1.6f);
    if (type == MT_FIGHT) mem_answer(s, victim, actor), mem_answer(s, actor, victim); // a fight settles things both ways
    return s->n++;
}
void mem_advance(mem_store* s, int day) {
    if (day <= s->today) return;
    int dt = day - s->today, w = 0;
    for (int i = 0; i < s->n; i++) {
        mem_rec* r = &s->r[i];
        float hl = half_life(r->base) * r->grudge;
        if (r->flags & MF_ANSWERED) hl /= 3.0f;
        if (r->flags & MF_SUSPENDED) hl *= 0.8f;
        r->strength *= powf(0.5f, dt / hl);
        if (r->strength >= 1.0f) s->r[w++] = *r;
    }
    if (w != s->n) mem_moved(); s->n = w; s->today = day;
}
void mem_answer(mem_store* s, int actor, int victim) {
    if (mi_ok(s)) { MI_EACH(i, actor) if (s->r[i].actor == actor && s->r[i].victim == victim && !(s->r[i].flags & MF_ANSWERED)) { s->r[i].flags |= MF_ANSWERED; s->r[i].strength *= 0.6f; } return; }
    for (int i = 0; i < s->n; i++) if (s->r[i].actor == actor && s->r[i].victim == victim && !(s->r[i].flags & MF_ANSWERED)) { s->r[i].flags |= MF_ANSWERED; s->r[i].strength *= 0.6f; }
}
float mem_pair_heat(const mem_store* s, int a, int b) {
    if (mi_ok(s)) { float h = 0; int i = mi_head[0][mi_h(a)], j = mi_h(a) == mi_h(b) ? -1 : mi_head[0][mi_h(b)];   /* both men's records, in the order they were made */
        while (i >= 0 || j >= 0) { int k; if (j < 0 || (i >= 0 && i < j)) { k = i; i = mi_next[0][i]; } else { k = j; j = mi_next[0][j]; } const mem_rec* r = &s->r[k]; if ((r->actor == a && r->victim == b) || (r->actor == b && r->victim == a)) h += r->strength; }
        return clampf(h, 0, 100); }
    float h = 0; for (int i = 0; i < s->n; i++) { const mem_rec* r = &s->r[i]; if ((r->actor == a && r->victim == b) || (r->actor == b && r->victim == a)) h += r->strength; }
    return clampf(h, 0, 100);
}
float mem_team_vs_player(const mem_store* s, int club, int player) {
    if (mi_ok(s)) { float h = 0; MI_EACH(i, player) { const mem_rec* r = &s->r[i]; if (r->actor == player && r->victim_club == club && (r->flags & MF_BLAME)) h += r->strength * 0.6f; } return clampf(h, 0, 100); }
    float h = 0; for (int i = 0; i < s->n; i++) { const mem_rec* r = &s->r[i]; if (r->actor == player && r->victim_club == club && (r->flags & MF_BLAME)) h += r->strength * 0.6f; }
    return clampf(h, 0, 100);
}
/* between two clubs an old story fades even when the man himself has not forgotten: half after 150 days, on top of the record's own fading. The worst plays have a half-life of 900 days, so the clubs' bad blood piled up over the first years: 15% of
   the NHL's games started at 40 or more in 2027-28, 45% since 2031, and those games have four times the fights. What two men have with each other (mem_pair_heat) stays as it was */
float mem_team_heat(const mem_store* s, int a, int b) {
    float h = 0; for (int i = 0; i < s->n; i++) { const mem_rec* r = &s->r[i]; if ((r->actor_club == a && r->victim_club == b) || (r->actor_club == b && r->victim_club == a)) { int d = s->today - r->day; h += r->strength * 0.35f * (d > 0 ? powf(0.5f, d / 150.0f) : 1); } }
    return clampf(h, 0, 100);
}
float mem_dirty_rep(const mem_store* s, int player) {
    if (mi_ok(s)) { float h = 0; MI_EACH(i, player) { const mem_rec* r = &s->r[i]; if (r->actor == player && (r->flags & MF_BLAME)) h += r->strength * 0.25f; } return clampf(h, 0, 100); }
    float h = 0; for (int i = 0; i < s->n; i++) { const mem_rec* r = &s->r[i]; if (r->actor == player && (r->flags & MF_BLAME)) h += r->strength * 0.25f; }
    return clampf(h, 0, 100);
}
int mem_write(const mem_store* s, FILE* f) {
    uint32_t hdr[4] = { 0x4D4D4845u /*EHMM*/, 1, (uint32_t)s->n, (uint32_t)s->today };
    return fwrite(hdr, sizeof hdr, 1, f) == 1 && (s->n == 0 || fwrite(s->r, sizeof(mem_rec), s->n, f) == (size_t)s->n);
}
int mem_read(mem_store* s, FILE* f) {   /* 0 = no use, the store is empty then */
    uint32_t hdr[4]; mem_free(s); if (fread(hdr, sizeof hdr, 1, f) != 1 || hdr[0] != 0x4D4D4845u || hdr[1] != 1 || hdr[2] > 2000000) return 0;
    s->cap = (int)hdr[2] + 256; s->r = malloc(s->cap * sizeof(mem_rec)); if (!s->r) { mem_init(s); return 0; }
    s->n = (int)fread(s->r, sizeof(mem_rec), hdr[2], f); s->today = (int32_t)hdr[3]; if (s->n == (int)hdr[2]) return 1; mem_free(s); return 0;
}
int mem_save(const mem_store* s, const char* path) { FILE* f = fopen(path, "wb"); if (!f) return 0; int ok = mem_write(s, f); if (fclose(f)) ok = 0; return ok; }
int mem_load(mem_store* s, const char* path) { FILE* f = fopen(path, "rb"); if (!f) return 0; int ok = mem_read(s, f); fclose(f); return ok; }
float heat_grudge_factor(int sportsmanship, int aggression, int professionalism, int temperament) {
    // low sportsmanship / high aggression hold grudges; professionalism and temperament let go
    float f = 1.0f + (10 - sportsmanship) * 0.025f + (aggression - 10) * 0.02f - (professionalism - 10) * 0.015f - (temperament - 10) * 0.015f;
    return clampf(f, 0.6f, 1.6f);
}
float heat_game_start(const mem_store* s, int a, int b, int playoff, int rival, float tough_a, float tough_b) {
    // toughness: team average of (aggression + dirtiness + hitting)/3 on the 1-20 scale
    float h = 8.0f + mem_team_heat(s, a, b) * 0.8f + (tough_a + tough_b - 20.0f) * 1.2f;
    if (rival) h += 8;
    if (playoff) h += 15;
    return clampf(h, 0, 100);
}
float heat_fight_multiplier(float game_heat, float pair_heat, float league_scale, int staged_window) {
    // league_scale: tuning knob that moves the league toward its real fights-per-game target
    float m = league_scale * (1.0f + game_heat / 40.0f + pair_heat / 15.0f);
    if (staged_window) m *= 1.6f;   // first few minutes: staged enforcer fights
    return clampf(m, 0, 60);
}

/* how many fights this player has been in during the last `window` days (tonight included) */
int mem_recent_fights(const mem_store* s, int player, int today, int window) {
    int n = 0; if (player < 0) return 0;
    if (mi_ok(s)) { for (int k = 0; k < 2; k++) for (int i = mi_head[k][mi_h(player)]; i >= 0; i = mi_next[k][i]) { const mem_rec* r = &s->r[i]; if (r->type != MT_FIGHT || (k ? r->victim != player || r->actor == player : r->actor != player)) continue; int age = today - r->day; if (age >= 0 && age <= window) n++; } return n; }
    for (int i = 0; i < s->n; i++) { const mem_rec* r = &s->r[i]; if (r->type != MT_FIGHT) continue; int age = today - r->day; if (age < 0 || age > window) continue; if (r->actor == player || r->victim == player) n++; }
    return n; }

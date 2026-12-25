/* advstats_api.h - public API of advstats.inc (real advanced stats, every league, both match engines). FINAL layout: only append from here on. */
#ifndef ADVSTATS_API_H
#define ADVSTATS_API_H
typedef struct advrow {
    int pid, season, comp;          /* person id (+8); season = the engine's own number, 0x4C4E80(club); competition index (record +8, not the UID) */
    int gp;
    int toi_es, toi_pp, toi_sh;     /* seconds */
    int g, a1, a2, sog, att, blk, hit, tk, gv, pen_t, pen_d;
    float ixg, xgf, xga;            /* individual xG; on-ice xG for / against, all situations */
    int cf, ca, gf, ga;             /* on-ice shot attempts and goals, all situations */
    int sa, gals_ga;                /* goalie: shots faced, goals allowed */
    float gxga;                     /* goalie: expected goals against; GSAx = gxga - gals_ga */
    int sf, sa_on;                  /* on-ice shots on goal for / against, even strength */
    int hd_sa, hd_ga;               /* goalie: high-danger shots (xG 0.15+) faced / goals allowed on them */
    int stage;                      /* fixture +0x24 = COMP_STATS record +0xA: 0 regular season, other = playoffs and later stages; -1 = all together */
    int gf_es, ga_es;               /* on-ice goals at even strength. PDO = 100 * (gf_es / sf + 1 - ga_es / sa_on): do NOT mix gf / ga (all situations) with sf / sa_on */
} advrow_t;
typedef struct advx { float xgf_es, xga_es; int cf_es, ca_es; int hd_att; int fo_won, fo_taken; } advx_t;   /* even-strength on-ice numbers; high-danger chances he had himself; faceoffs */
/* comp = -1: all competitions of that season added together. Return 1 when found, else 0. */
int adv_get(int pid, int season, int comp, advrow_t *out);                      /* regular season (stage 0) */
int adv_get_stage(int pid, int season, int comp, int stage, advrow_t *out);     /* stage -1 = all stages */
int adv_get_ex(int pid, int season, int comp, int stage, advrow_t *out, advx_t *x);
int adv_count(int season, int comp);                                            /* players with a regular-season row */
int adv_row(int i, int season, int comp, advrow_t *out);
int adv_active(void);                                                           /* 1 when advanced stats feed the match rating */
void adv_rating(unsigned char *eng);
static void stat2_end(unsigned char *eng), stat2_goal(int comp, int stage, int per), stat2_pen(unsigned *a);   /* statlog.inc */
typedef struct { int pid; short season, comp, stage; unsigned short att[4], sog[4], goal[4], ty[6], zs[3], pad; } slrec_t;   /* zs: faceoffs on the ice, offensive / neutral / defensive zone */
int sl_get(int pid, int season, int comp, int stage, slrec_t* out);   /* shotloc.inc: shot map by zone, zone starts */
static void adv_install(void);
void adv_daily(void);
void adv_loaded(void);
#endif

/* v1.01 player roles and team systems (PLAYER_ROLE_MAP.md H-A, ROLES_DESIGN.md).
   Every AI club plays a system (heavy forecheck, defensive structure, rush/skill, balanced) that follows from its head coach, a little from its GM and
   from the players it has; it stays for the season and is worked out again when the coach changes. A player plays his natural type (pd+0x1C). Now and
   then a coach asks someone for another job: a depth scorer has to check because the bottom six has nobody who does, a defence without a stay-at-home
   man needs one, a structure coach wants a skill player to defend. A good coach picks a man it suits; a strict or poor one may force it.
   The job lasts at least 30 days and is reviewed on fit and results. Fit is the engine's own attribute/type score (0xA98A60).
   In a match (0xAED2C1, after the engine has set up the players, before the coach's orders): the in-game Offensive/Defensive Role get the numbers of the
   assigned job, the engine computes the technical skills again from them, and the fit moves those skills (-8% .. +3%). Natural type: only +-2% for how he
   suits the system. Human clubs: nothing but the GM's own choices (role_set). National teams and all-star teams: nothing. [roles] enabled=1 */
static int g_role_on = 1, g_role_fights = 0, g_role_fmin = 58; static unsigned char* g_role_back;
enum { RS_BAL, RS_HEAVY, RS_STRUCT, RS_SKILL }; static const char* RS_NAME[4] = { "balanced", "heavy", "structure", "skill" };
enum { RF_NONE, RF_GOALIE, RF_OFFD, RF_ALLD, RF_DEFD, RF_ENF, RF_DEFF, RF_SCORE, RF_ALLF, RF_FIN, RF_GRIND, RF_POWER };
enum { RR_NONE, RR_DEPTH, RR_CHECK, RR_HOME, RR_MOVER, RR_HUMAN }; static const char* RR_NAME[6] = { "-", "bottom-six-need", "skill-asked-to-check", "stay-home-need", "puck-mover-need", "human" };
typedef struct { int pid, club, coach, since, until, last, gp, base_gp, base_sum, mday; short fit; unsigned char type, nat, reason, human, drops, pad; } role_t;   /* until != 0: over (kept so that loading an older save brings it back) */
typedef struct { int club, coach, season, review; float str; unsigned char sys, pad[3]; } rsys_t;
#define ROLE_N 16384
#define RSYS_N 16384
static role_t g_role[ROLE_N]; static rsys_t g_rsys[RSYS_N]; static int g_role_dirty, g_role_day, g_role_gen = -1;
static unsigned g_role_games, g_role_pg, g_role_chg, g_role_new, g_role_over, g_role_nat, g_role_mor; static double g_role_fitsum, g_role_sysfit;
static double rclamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double rhash(int a, int b, int c) { return (hash3((unsigned)a, (unsigned)b, (unsigned)c) & 4095) / 4095.0; }
static int role_group(int t) { return t < 0 || t > 46 ? 0 : t <= 3 ? 4 : t <= 18 ? 1 : t <= 32 ? 2 : 3; }   /* 1 D, 2 wing, 3 centre, 4 goalie */
static int role_fam(int t) { int g = role_group(t); if (g == 4) return RF_GOALIE; if (g == 1) return t <= 12 ? RF_OFFD : t == 16 ? RF_ALLD : t == 18 ? RF_ENF : RF_DEFD; if (!g) return RF_NONE;
    int k = g == 2 ? t - 19 : t - 33; return k <= 2 ? RF_DEFF : k <= 8 ? RF_SCORE : k == 9 ? RF_ALLF : k == 10 ? RF_FIN : k == 11 ? RF_GRIND : k == 12 ? RF_POWER : RF_ENF; }
static const char* role_name(int t) { static const char* F[14] = { "Defensive", "Finesse Defensive", "Physical Defensive", "Goalscoring", "Finesse Goalscoring", "Physical Goalscoring", "Playmaking", "Finesse Playmaking", "Physical Playmaking", "All-Around", "Finesse", "Grinding", "Power", "Enforcer" };
    static const char* D[15] = { "Offensive D", "Finesse Offensive D", "Physical Offensive D", "Pointman", "Finesse Pointman", "Physical Pointman", "Playmaking D", "Finesse Playmaking D", "Physical Playmaking D", "Defensive D", "Finesse Defensive D", "Physical Defensive D", "All-Around D", "Rugged D", "Enforcer D" };
    int g = role_group(t); return g == 1 ? D[t - 4] : g == 2 ? F[t - 19] : g == 3 ? F[t - 33] : g == 4 ? "Goalie" : "?"; }
/* the engine's fit score: pure function, about 5000 +- 2000, higher = the shape of his attributes suits the type better; -99999 = no data */
static int role_fit(unsigned char* pd, int t) { typedef int (__thiscall *fit_fn)(void*, int, int); return ((fit_fn)VA(0xA98A60))(pd, t, 2); }
static double role_rel(int fa, int fn) { return fa < -50000 ? -1.0 : fn < -50000 ? 0.0 : rclamp((fa - fn) / 1500.0, -1.0, 1.0); }
static int role_date(int* serial) { career_poll(); int d, y, l; cur_date(&d, &y, &l); if (d < 0 || d > 366 || y < 1950 || y > 2200) return 0; *serial = (y - 1900) * 365 + (y - 1901) / 4 + d + 1; return d >= 181 + (l ? 1 : 0) ? y : y - 1; }   /* returns the season */
/* ---- store ---- */
static role_t* role_rec(int pid, int make) { if (pid <= 0) return 0; unsigned h = ((unsigned)pid * 2654435761u) >> 18; role_t* fr = 0;
    for (int i = 0; i < 64; i++) { role_t* e = &g_role[(h + i) & (ROLE_N - 1)]; if (e->pid == pid) return e; if (e->pid == -1) { if (!fr) fr = e; } else if (!e->pid) { if (!fr) fr = e; break; } }
    if (!make || !fr) return 0; memset(fr, 0, sizeof *fr); fr->pid = pid; return fr; }
static rsys_t* rsys_rec(int club, int make) { if (club < 0) return 0; unsigned h = ((unsigned)(club + 1) * 2654435761u) >> 18;   /* club ids start at 0: stored as id + 1 */
    for (int i = 0; i < 64; i++) { rsys_t* e = &g_rsys[(h + i) & (RSYS_N - 1)]; if (e->club == club + 1) return e; if (!e->club) { if (!make) return 0; memset(e, 0, sizeof *e); e->club = club + 1; return e; } } return 0; }
static void roles_save(void) { FILE* f = sf_create("modern_roles"); if (!f) return; int hd[4] = { 0x314C4F52, sizeof(role_t), 0, 0 };   /* "ROL1" */
    for (int i = 0; i < ROLE_N; i++) hd[2] += g_role[i].pid > 0; for (int i = 0; i < RSYS_N; i++) hd[3] += g_rsys[i].club > 0; int ok = fwrite(hd, sizeof hd, 1, f) == 1;
    for (int i = 0; i < ROLE_N && ok; i++) if (g_role[i].pid > 0) ok = fwrite(&g_role[i], sizeof(role_t), 1, f) == 1; for (int i = 0; i < RSYS_N && ok; i++) if (g_rsys[i].club > 0) ok = fwrite(&g_rsys[i], sizeof(rsys_t), 1, f) == 1; if (sf_commit(f, ok)) g_role_dirty = 0; }
static void roles_load(void) { memset(g_role, 0, sizeof g_role); memset(g_rsys, 0, sizeof g_rsys); g_role_dirty = 0; FILE* f = sf_open("modern_roles"); if (!f) return; int hd[4], got = 0;
    if (fread(hd, sizeof hd, 1, f) == 1 && hd[0] == 0x314C4F52 && hd[1] == (int)sizeof(role_t) && hd[2] >= 0 && hd[2] <= ROLE_N && hd[3] >= 0 && hd[3] <= RSYS_N) { role_t r; rsys_t s;
        for (int i = 0; i < hd[2] && fread(&r, sizeof r, 1, f) == 1; i++, got++) if (r.pid > 0 && role_group(r.type) >= 1 && role_group(r.type) <= 3) { role_t* e = role_rec(r.pid, 1); if (e) *e = r; }
        if (got == hd[2]) for (int i = 0; i < hd[3] && fread(&s, sizeof s, 1, f) == 1; i++) if (s.club > 0 && s.sys <= RS_SKILL && s.str >= 0 && s.str <= 1) { rsys_t* e = rsys_rec(s.club - 1, 1); if (e) *e = s; } }
    fclose(f); }
/* an older save: what happened after its date has not happened yet */
static void roles_rollback(int day) { for (int i = 0; i < ROLE_N; i++) { role_t* e = &g_role[i]; if (e->pid <= 0) continue; if (e->since > day) { e->pid = -1; g_role_dirty = 1; continue; } if (e->until > day) { e->until = 0; g_role_dirty = 1; } if (e->last > day) e->last = day; if (e->mday > day) e->mday = day; }
    int bad = 0; for (int i = 0; i < RSYS_N; i++) if (g_rsys[i].club && g_rsys[i].review > day) { g_rsys[i].coach = -2; g_rsys[i].review = 0; g_rsys[i].season = 0; bad++; } if (bad) g_role_dirty = 1; }
/* right save, right date; returns the season, 0 = no valid date. Read again when another career was loaded or started (g_sf_gen), or the date went back */
static int roles_sync(int* day) { int season = role_date(day); if (!season) return 0; if (g_role_gen != g_sf_gen || *day < g_role_day) { g_role_gen = g_sf_gen; roles_load(); roles_rollback(*day);
        if (g_log) { int n = 0; for (int i = 0; i < ROLE_N; i++) n += g_role[i].pid > 0 && !g_role[i].until; fprintf(g_log, "ROLESAVE tag=%s day=%d active=%d\n", g_save_tag, *day, n); } } g_role_day = *day; return season; }
void roles_loaded(void) { int day; if (g_role_on) roles_sync(&day); }
static void roles_saved(void) { if (g_role_on && g_role_gen == g_sf_gen) roles_save(); }   /* the game has written a save (savestate.inc) */
static unsigned char* role_person(unsigned char** pv, int n, int pid, unsigned char** pd) { if (!pv || pid <= 0 || pid >= n) return 0; unsigned char* P = pv[pid]; if (!P || !readable(P, 0x80) || *(int*)(P + 8) != pid) return 0;
    *pd = *(unsigned char**)(P + 0x24); return *pd && readable(*pd, 0x60) ? P : 0; }
static int role_plays_for(unsigned char* P, unsigned char* club) { return *(unsigned char**)(P + 0x34) == club || *(unsigned char**)(P + 0x38) == club; }
static int role_nat(unsigned char* pd) { int t = pd[0x1C], g = role_group(t); if (g < 1 || g > 3 || pd[0x1F] >= 15) return -1; int d = pd[0x20] > pd[0x21] ? pd[0x20] : pd[0x21], f = pd[0x22] > pd[0x23] ? pd[0x22] : pd[0x23]; if (pd[0x24] > f) f = pd[0x24]; return (g == 1) == (d > f) ? t : -1; }
/* the type he plays now for his club, natural if nothing else; -1 unknown */
int role_get(int pid) { int n = 0; unsigned char *pd, *P = role_person(tbl_vec(9, &n), n, pid, &pd); if (!P) return -1; role_t* r = g_role_on ? role_rec(pid, 0) : 0; if (r && !r->until) { unsigned char* c = *(unsigned char**)(P + 0x34); unsigned char* c2 = *(unsigned char**)(P + 0x38); if ((c && readable(c, 12) && *(int*)(c + 8) == r->club) || (c2 && readable(c2, 12) && *(int*)(c2 + 8) == r->club)) return r->type; } return pd[0x1C] <= 46 ? pd[0x1C] : -1; }
/* the human GM's choice; type -1 or his natural type = back to natural. Only for players of a human club, only types of his own position. 1 = done */
int role_set(int pid, int type) { int day; if (!g_role_on || !roles_sync(&day)) return 0; int n = 0; unsigned char *pd, *P = role_person(tbl_vec(9, &n), n, pid, &pd); if (!P) return 0;
    unsigned char* club = *(unsigned char**)(P + 0x38); if (!club || !readable(club, 0xA8) || !club_human(club)) club = *(unsigned char**)(P + 0x34); if (!club || !readable(club, 0xA8) || !club_human(club)) return 0;
    int nat = role_nat(pd); if (nat < 0) return 0; role_t* r = role_rec(pid, 0); if (type < 0 || type == nat) { if (r && !r->until) { r->until = day; g_role_dirty = 1; } return 1; }
    if (role_group(type) != role_group(nat)) return 0; if (r && !r->until && r->human && r->type == type) return 1; r = role_rec(pid, 1); if (!r) return 0; memset(r, 0, sizeof *r); r->pid = pid; r->club = *(int*)(club + 8); r->since = r->last = r->mday = day; r->type = (unsigned char)type; r->nat = (unsigned char)nat; r->reason = RR_HUMAN; r->human = 1;
    r->fit = (short)(role_rel(role_fit(pd, type), role_fit(pd, nat)) * 1000); unsigned char* s = season_rec(P); if (s) { r->base_gp = s[0xC]; r->base_sum = *(unsigned short*)(s + 0x1C); } g_role_dirty = 1; if (g_log) fprintf(g_log, "ROLE human pid=%d club=%d %s -> %s fit=%.2f\n", pid, r->club, role_name(nat), role_name(type), r->fit / 1000.0); return 1; }
/* ---- coach and system ---- */
typedef struct { double att, phys, dir, disc, freer, ja, force; int id; } rcoach_t;
static double rattr(unsigned char* P, int i, double d) { int v = npd_attr(P, i); return v < 0 ? d : v > 100 ? 100 : v; }
static void role_coach(unsigned char* hc, rcoach_t* c) { if (hc && !readable(hc, 0x80)) hc = 0; c->id = hc ? *(int*)(hc + 8) : -1; c->att = rattr(hc, 0, 60); c->phys = rattr(hc, 22, 60); c->dir = rattr(hc, 3, 50); c->disc = rattr(hc, 4, 62); c->freer = rattr(hc, 5, 52); c->ja = rattr(hc, 7, 65);
    double tac = rattr(hc, 14, 65), mm = rattr(hc, 9, 65), strict = 0.5 * rclamp((c->disc - 62) / 25, -1, 1) + 0.5 * rclamp((52 - c->freer) / 35, -1, 1), poor = rclamp((72 - (tac + mm + c->ja) / 3) / 25, -1, 1);
    c->force = rclamp(0.35 + 0.30 * strict + 0.35 * poor, 0, 1); }   /* how far he pushes a man into a job that does not suit him */
typedef struct { unsigned char *P, *pd, *pl; int pid, ca, nat, grp, rank, now; role_t* r; } rp_t;
typedef struct { double grit, skill, speed, def; } rprof_t;
static void role_prof(unsigned char* pd, rprof_t* o) { o->grit = (at_(pd, 0x39) + at_(pd, 0x4B) + at_(pd, 0x29) + at_(pd, 0x4F)) / 4; o->skill = (at_(pd, 0x41) + at_(pd, 0x4E) + at_(pd, 0x4A) + at_(pd, 0x50)) / 4; o->speed = (at_(pd, 0x40) + at_(pd, 0x27)) / 2; o->def = (at_(pd, 0x2F) + at_(pd, 0x44) + at_(pd, 0x43) + at_(pd, 0x2B)) / 4; }
/* the usual shape at this overall level m (better leagues: more skill, relatively less grit); lines through 17 NHL teams and 18 lower-league teams of the owner's save */
static void role_usual(double m, rprof_t* o) { double x = rclamp(m, 45, 80) - 68.1; o->grit = m - 5.7 - 0.48 * x; o->skill = m + 2.7 + 0.50 * x; o->speed = m + 3.5 - 0.29 * x; o->def = m - 0.5 + 0.26 * x; }
double style_system(unsigned char* club, int rs); static int sy_men(unsigned char* club, rp_t* p); static int g_cst_names;
/* what coach, GM and roster ask for, before the club's own style: RS_HEAVY, RS_STRUCT, RS_SKILL; z = the shape of the team */
static void role_want(unsigned char* club, const rcoach_t* c, rp_t* p, int n, double* v, double* z) { rprof_t t = {0}, q, u; for (int i = 0; i < n; i++) { role_prof(p[i].pd, &q); t.grit += q.grit; t.skill += q.skill; t.speed += q.speed; t.def += q.def; }
    role_usual((t.grit + t.skill + t.speed + t.def) / 4 / n, &u); double zg = z[0] = rclamp((t.grit / n - u.grit) / 2.6, -2, 2), zk = z[1] = rclamp((t.skill / n - u.skill) / 1.8, -2, 2), zs = z[2] = rclamp((t.speed / n - u.speed) / 2.3, -2, 2), zd = z[3] = rclamp((t.def / n - u.def) / 2.4, -2, 2);
    unsigned char* gm = club_human(club) ? 0 : *(unsigned char**)(club + 0x9C);   /* a person has no taste on file (zeros read as "hates to attack") */ double ga = (rattr(gm, 0, 60) - 60) / 22, gp = (rattr(gm, 22, club_human(club) ? 65 : 60) - 65) / 18, a = (c->att - 65) / 21, ph = (c->phys - 63) / 21, di = (c->dir - 48) / 16, ds = (c->disc - 64) / 15, fr = (c->freer - 52) / 25;
    v[RS_BAL] = 0.75; v[RS_HEAVY] = 0.70 * ph + 0.20 * di + 0.20 * ds + 0.60 * zg + 0.20 * gp; v[RS_STRUCT] = -0.60 * a + 0.30 * ds - 0.25 * fr + 0.65 * zd - 0.20 * ga; v[RS_SKILL] = 0.60 * a - 0.35 * ph + 0.25 * fr + 0.45 * zk + 0.35 * zs + 0.20 * ga; }
/* below the NHL the coaches rate lower and everybody skates slower, each league in its own way: a club is measured against its own league, or half of all clubs read as "balanced". The usual club then stands where the
   usual NHL club stands. Worked out once a season and league. 0 = not known, the old constants do */
#define RLG_N (2 * LG_MAX)      /* room for every league that has plans */
static struct { unsigned char* comp; int season, gen, n; float m[4], k[4]; } g_rlg[RLG_N]; static const float RS_NHL[4] = { 0, -.035f, .131f, .124f }, RS_NHLS[4] = { 0, 1.30f, .97f, 1.05f };   /* NHL of the October 2026 database: mean and spread */
static const float* role_league(unsigned char* club, int season) {   /* m[0..3] and right behind it k[0..3] */ unsigned char* comp = *(unsigned char**)(club + 0x30); if (!g_cst_names || !comp) return 0; static int gen = -1; if (gen != g_sf_gen) { gen = g_sf_gen; memset(g_rlg, 0, sizeof g_rlg); }   /* after a load the competitions lie elsewhere: the old ones would fill the table, and then every league gets the old constants */ int k = (int)(((unsigned)comp >> 4) * 2654435761u >> 16) % RLG_N, i; for (i = 0; i < RLG_N && g_rlg[(k + i) % RLG_N].comp && g_rlg[(k + i) % RLG_N].comp != comp; i++) { } if (i == RLG_N) return 0; k = (k + i) % RLG_N;
    if (g_rlg[k].comp == comp && g_rlg[k].season == season && g_rlg[k].gen == g_sf_gen) return g_rlg[k].n >= 6 ? g_rlg[k].m : 0; if (!club_plan(club)) return 0; g_rlg[k].comp = comp; g_rlg[k].season = season; g_rlg[k].gen = g_sf_gen; g_rlg[k].n = 0; double s[4] = { 0 }, s2[4] = { 0 }; static rp_t men[18];
    for (int j = 0; j < g_lg_n; j++) if (g_lg[j].comp == comp) { for (int x = 0; x < g_lg[j].n; x++) { unsigned char* o = g_lg[j].p[x].club; if (!o || !readable(o, 0x258)) continue; int m = sy_men(o, men); if (m < 12) continue; rcoach_t c; role_coach(*(unsigned char**)(o + 0xA4), &c); double v[4], z[4]; role_want(o, &c, men, m, v, z); for (int q = 1; q < 4; q++) s[q] += v[q], s2[q] += v[q] * v[q]; g_rlg[k].n++; } break; }
    for (int q = 1; q < 4; q++) { double N = g_rlg[k].n, a = N ? s[q] / N : 0, d = N ? sqrt(rclamp(s2[q] / N - a * a, .01, 9)) : 1; g_rlg[k].m[q] = (float)a; g_rlg[k].k[q] = (float)rclamp(RS_NHLS[q] / d, 1, 1.6); } return g_rlg[k].n >= 6 ? g_rlg[k].m : 0; }
/* what the dressed team is made of, against a typical team of its level */
static void role_system(rsys_t* s, unsigned char* club, const rcoach_t* c, rp_t* p, int n, int season) { double v[4], z[4]; role_want(club, c, p, n, v, z); double zg = z[0], zk = z[1], zs = z[2], zd = z[3];
    const float* lm = club_is_nhl(club) ? 0 : role_league(club, season); if (lm) for (int i = 1; i < 4; i++) v[i] = RS_NHL[i] + (v[i] - lm[i]) * lm[4 + i];
    else if (!club_is_nhl(club)) { v[RS_HEAVY] += 0.55; v[RS_STRUCT] -= 0.95; v[RS_SKILL] += 0.35; }   /* below the NHL everybody skates slower and coaches rate lower: take the average of 40 clubs out, or nearly every team reads as "structure" */
    for (int i = 1; i < 4; i++) v[i] += style_system(club, i);   /* styles.inc: the club's own style */
    if (s->season && s->coach == c->id) v[s->sys] += 0.5;   /* same coach, new season: he changes his system only for a good reason */
    int b = 0, b2 = -1; for (int i = 1; i < 4; i++) if (v[i] > v[b]) b = i; for (int i = 0; i < 4; i++) if (i != b && (b2 < 0 || v[i] > v[b2])) b2 = i; int old = s->season ? s->sys : -1;
    s->sys = (unsigned char)b; s->str = (float)(b ? rclamp(0.35 + (v[b] - v[b2]) * 0.45, 0.35, 1.0) : 0); s->coach = c->id; s->season = season; g_role_dirty = 1;
    { static unsigned nl; if (g_log && ((club_is_nhl(club) && nl < 2000) || nl < 60)) { nl++; fprintf(g_log, "ROLESYS club=%d coach=%d season=%d system=%s strength=%.2f was=%s heavy=%.2f structure=%.2f skill=%.2f force=%.2f roster=%.1f/%.1f/%.1f/%.1f\n", *(int*)(club + 8), c->id, season, RS_NAME[b], s->str, old < 0 ? "-" : RS_NAME[old], v[1], v[2], v[3], c->force, zg, zk, zs, zd); } } }
/* how one player suits the system, -1..1, from the shape of his attributes (not from how good he is) */
static double role_sysfit(unsigned char* pd, const rsys_t* s) { if (!s->sys) return 0; rprof_t q, u; role_prof(pd, &q); role_usual((q.grit + q.skill + q.speed + q.def) / 4, &u); double v = s->sys == RS_HEAVY ? q.grit - u.grit : s->sys == RS_STRUCT ? q.def - u.def : 0.6 * (q.skill - u.skill) + 0.4 * (q.speed - u.speed); return rclamp(v / 14, -1, 1) * s->str; }
/* ---- the review: who is asked to do another job ---- */
static double role_checker(int t) { int f = role_fam(t); return f == RF_DEFF || f == RF_GRIND ? 1.0 : f == RF_ALLF || f == RF_POWER ? 0.6 : f == RF_ENF ? 0.4 : 0; }
static double role_home(int t) { int f = role_fam(t); return f == RF_DEFD || f == RF_ENF ? 1.0 : f == RF_ALLD ? 0.6 : 0; }
static double role_mover(int t) { int f = role_fam(t); return f == RF_OFFD ? 1.0 : f == RF_ALLD ? 0.4 : 0; }
static void role_end(role_t* r, int day, const char* why) { r->until = day; g_role_over++; g_role_dirty = 1; static unsigned nl; if (g_log && nl < 4000) { nl++; fprintf(g_log, "ROLE end pid=%d club=%d back to %s from %s after %d days gp=%d fit=%.2f: %s\n", r->pid, r->club, role_name(r->nat), role_name(r->type), day - r->since, r->gp, r->fit / 1000.0, why); } }
static void role_review(rsys_t* s, const rcoach_t* c, unsigned char* club, rp_t* p, int n, int day, int season, int newcoach) { int cid = *(int*)(club + 8), nchg = 0;
    /* 1) the jobs already given: at least 30 days (a new coach starts clean), then fit and results decide; a stubborn coach waits longer */
    for (int i = 0; i < n; i++) { role_t* r = p[i].r; if (!r || r->until || r->human) continue; int fa = role_fit(p[i].pd, r->type), fn = role_fit(p[i].pd, p[i].nat); double rel = role_rel(fa, fn); r->fit = (short)(rel * 1000); int age = day - r->since; const char* why = 0;
        if (newcoach) { if (rel < 0.10) why = "new coach"; else r->coach = c->id; }
        else if (age >= 30) { unsigned char* q = season_rec(p[i].P); double d = 0; if (q) { int gp = q[0xC], sum = *(unsigned short*)(q + 0x1C); if (gp < r->base_gp || sum < r->base_sum) { r->base_gp = 0; r->base_sum = 0; } if (r->base_gp >= 8 && gp - r->base_gp >= 8) d = (sum - r->base_sum) / (double)(gp - r->base_gp) - r->base_sum / (double)r->base_gp; }
            int wait = 30 + (int)(100 * c->force); if ((r->reason == RR_DEPTH && p[i].rank < 5) || (r->reason == RR_HOME && p[i].rank == 0)) why = "needed in his natural role";
            else if (d < -0.30 && age >= wait) why = "results"; else if (rel < -0.20 && age >= wait) why = "poor fit"; else if (rel < -0.05 && d < -0.10 && age >= wait) why = "fit and results"; }
        if (why) { role_end(r, day, why); p[i].now = p[i].nat; } else nchg++; }
    /* 2) at most one new job per review (two for a pushy coach), three per team */
    int room = 1 + (c->force > 0.65); static const double WC[4] = { 2.3, 3.0, 3.2, 1.5 }, WH[4] = { 1.9, 2.4, 2.7, 1.5 }, WM[4] = { 1.3, 1.0, 1.0, 2.2 };
    for (; room > 0 && nchg < 3; room--) { double chk = 0, home = 0, mov = 0; int nb = 0, nd = 0; for (int i = 0; i < n; i++) { if (p[i].grp == 1) { home += role_home(p[i].now); mov += role_mover(p[i].now); nd++; } else if (p[i].rank >= 6) { chk += role_checker(p[i].now); nb++; } }
        double nc = nb < 4 ? 0 : rclamp((WC[s->sys] - chk) / 2, 0, 1), nh = nd < 5 ? 0 : rclamp((WH[s->sys] - home) / 2, 0, 1), nm = nd < 5 ? 0 : rclamp((WM[s->sys] - mov) / 2, 0, 1), best = 0; int bi = -1, bt = 0, bwhy = 0, bfa = 0, bfn = 0; double brel = 0;
        for (int i = 0; i < n; i++) { rp_t* q = &p[i]; if (q->nat < 0 || q->now != q->nat || (q->r && (q->r->human && !q->r->until)) || (q->r && q->r->until && day - q->r->until < (q->r->coach == c->id ? 300 : 75))) continue; int fam = role_fam(q->nat), d = q->grp == 1; if (q->rank < (d ? 1 : 3)) continue;   /* the best players play their own game */
            double need = 0; int why = 0; if (!d) { if (q->rank >= 6 && (fam == RF_SCORE || fam == RF_FIN) && nc > 0) { need = nc; why = RR_DEPTH; } else if (q->rank < 6 && fam == RF_SCORE && s->sys == RS_STRUCT && s->str > 0.55 && c->force > 0.45) { need = 0.35 * s->str + 0.35 * c->force; why = RR_CHECK; } }
            else if (fam == RF_OFFD && q->rank >= 2 && nh > nm) { need = nh; why = RR_HOME; } else if ((fam == RF_ALLD || fam == RF_DEFD) && q->rank <= 3 && nm > 0) { need = nm; why = RR_MOVER; }
            if (!why) continue; int fn = role_fit(q->pd, q->nat), lo = q->grp == 1 ? 4 : q->grp == 2 ? 19 : 33, hi = q->grp == 1 ? 18 : q->grp == 2 ? 32 : 46; double err = eye_err(c->id, q->pid, season) * (100 - c->ja) / 100 * 0.8;
            for (int t = lo; t <= hi; t++) { int ft = role_fam(t), ok; double b = 0; if (ft == RF_ENF || t == q->nat) continue;
                if (why == RR_DEPTH) { ok = ft == RF_DEFF || ft == RF_GRIND || ft == RF_ALLF || (ft == RF_POWER && s->sys == RS_HEAVY); b = s->sys == RS_HEAVY && (ft == RF_GRIND || ft == RF_POWER) ? 0.12 : s->sys == RS_STRUCT && ft == RF_DEFF ? 0.12 : 0; }
                else if (why == RR_CHECK) ok = ft == RF_DEFF || ft == RF_ALLF; else if (why == RR_HOME) ok = ft == RF_DEFD || ft == RF_ALLD; else ok = ft == RF_OFFD; if (!ok) continue;
                int fa = role_fit(q->pd, t); double rel = role_rel(fa, fn), seen = rel + err; if (seen < -0.12 - 0.75 * c->force * c->force) continue;   /* a sensible coach only asks a man who can nearly do it */
                double v = 0.85 * need + 0.70 * seen + b + 0.25 * (rhash(c->id, q->pid, season) - 0.5) - (0.58 - 0.25 * c->force); if (v > best) { best = v; bi = i; bt = t; bwhy = why; brel = rel; bfa = fa; bfn = fn; } } }
        if (bi < 0) break; role_t* r = role_rec(p[bi].pid, 1); if (!r) break; memset(r, 0, sizeof *r); r->pid = p[bi].pid; r->club = cid; r->coach = c->id; r->since = r->last = r->mday = day; r->type = (unsigned char)bt; r->nat = (unsigned char)p[bi].nat; r->reason = (unsigned char)bwhy; r->fit = (short)(brel * 1000);
        unsigned char* q = season_rec(p[bi].P); if (q) { r->base_gp = q[0xC]; r->base_sum = *(unsigned short*)(q + 0x1C); } p[bi].r = r; p[bi].now = bt; nchg++; g_role_new++; g_role_dirty = 1;
        { static unsigned nl, no; int nhl = club_is_nhl(club); if (g_log && (nhl ? nl < 4000 : no < 400)) { if (nhl) nl++; else no++; fprintf(g_log, "ROLE new pid=%d club=%d coach=%d %s -> %s fit %d vs %d rel=%.2f ca=%d rank=%d system=%s force=%.2f ja=%.0f: %s\n", p[bi].pid, cid, c->id, role_name(p[bi].nat), role_name(bt), bfa, bfn, brel, p[bi].ca, p[bi].rank + 1, RS_NAME[s->sys], c->force, c->ja, RR_NAME[bwhy]); } } } }
/* ---- in the match ---- */
static void role_target(int t, int* o, int* d) { switch (role_fam(t)) { case RF_OFFD: *o = 16; *d = 9; break; case RF_ALLD: *o = 12; *d = 14; break; case RF_DEFD: *o = t == 17 ? 5 : 7; *d = 16; break; case RF_DEFF: *o = 7; *d = 16; break; case RF_SCORE: *o = 16; *d = 7; break;
    case RF_ALLF: *o = 13; *d = 13; break; case RF_FIN: *o = 15; *d = 9; break; case RF_GRIND: *o = 8; *d = 14; break; case RF_POWER: *o = 14; *d = 11; break; default: *o = 6; *d = 11; } }
static int role_blend(int own, int target, double b) { if (own < 1) own = 1; if (own > 20) own = 20; if ((target >= 15 && own >= target) || (target <= 9 && own <= target)) return own;   /* already more so than the job asks */ int v = (int)(own + (target - own) * b + 0.5); return v < 1 ? 1 : v > 20 ? 20 : v; }
static void role_scale(unsigned char* pl, double m) { short* k = (short*)(pl + 0x7F0); for (int i = 1; i <= 26; i++) { int v = (int)(k[i] * m + 0.5); k[i] = (short)(v < 50 ? 50 : v > 700 ? 700 : v); } }   /* technical skills 1..26 (not faceoffs) */
/* the fit's effect on his skills: up to +3% when the job suits him better than his own, down to -8% when it does not; versatile and professional players cope and learn */
static double role_mult(role_t* r, unsigned char* P, unsigned char* pd, double rel, double force, int day) { if (rel >= 0) return 1.0 + 0.03 * rel; double ver = rclamp((at_(pd, 0x4D) - 40) / 50, 0, 1), ada = rclamp((P[0x78] + P[0x7D] - 16) / 20.0, 0, 1), learn = rclamp((day - r->since) / 120.0, 0, 1);
    double k = 0.085 * -rel * (1 - 0.35 * ver) * (1 - 0.35 * learn * ada) * (r->human ? 1.0 : 0.9 + 0.3 * force); return 1.0 - (k > 0.08 ? 0.08 : k); }
__attribute__((used)) void __cdecl roles_assign(unsigned char* coach, unsigned char* formation, unsigned char* club, unsigned char* boss) { (void)formation; (void)boss;
    if (!g_role_on || !coach || !club || !readable(coach, 0x670) || !readable(club, 0x1EC)) return; unsigned char* T = *(unsigned char**)(coach + 0x664); if (!T || !readable(T, 0x24)) return; unsigned char* sk = *(unsigned char**)(T + 0x20); if (!sk || !readable(sk, 20 * 0x828)) return;
    int day, season = roles_sync(&day); if (!season) return; int n = 0; unsigned char** pv = tbl_vec(9, &n); if (!pv) return; rp_t p[20]; int np = 0, own = 0, cid = *(int*)(club + 8);
    for (int k = 0; k < 20; k++) { unsigned char* pl = sk + k * 0x828; if (pl[0x665] == 0xFF) continue; unsigned char *pd, *P = role_person(pv, n, *(int*)(pl + 0x50), &pd); if (!P || pd[0x1F] >= 15) continue; rp_t* q = &p[np++]; memset(q, 0, sizeof *q); q->P = P; q->pd = pd; q->pl = pl; q->pid = *(int*)(P + 8); q->ca = *(short*)(pd + 12);
        q->nat = role_nat(pd); q->now = q->nat; int d = pd[0x20] > pd[0x21] ? pd[0x20] : pd[0x21], f = pd[0x22] > pd[0x23] ? pd[0x22] : pd[0x23]; if (pd[0x24] > f) f = pd[0x24]; q->grp = q->nat >= 0 ? role_group(q->nat) : d > f ? 1 : 2; own += role_plays_for(P, club); }
    if (np < 12 || own * 4 < np * 3) return;   /* national team, all-stars, odd data: everybody plays his own game */
    for (int i = 0; i < np; i++) for (int j = 0; j < np; j++) if (j != i && (p[j].grp == 1) == (p[i].grp == 1) && (p[j].ca > p[i].ca || (p[j].ca == p[i].ca && j < i))) p[i].rank++;
    int human = coach[0x66B] || hu_self(club); for (int i = 0; i < np; i++) { role_t* r = role_rec(p[i].pid, 0); p[i].r = r; if (!r || r->until) continue; if (r->club != cid || !role_plays_for(p[i].P, club)) { if (r->club != cid && role_plays_for(p[i].P, club)) role_end(r, day, "changed clubs"); p[i].r = r->until ? r : 0; continue; }
        if (p[i].nat < 0 || p[i].nat == r->type || role_group(p[i].nat) != role_group(r->type)) { role_end(r, day, "natural type changed"); continue; } if (human != r->human) { role_end(r, day, human ? "human GM took over" : "AI coach took over"); continue; } p[i].now = r->type; }
    rcoach_t c; role_coach(*(unsigned char**)(club + 0xA4), &c); rsys_t none = {0}, *s = human ? 0 : rsys_rec(cid, 1);
    if (s) { int nc = c.id >= 0 && s->season && s->coach != c.id; if (!s->season || (c.id >= 0 && (nc || s->season != season))) { role_system(s, club, &c, p, np, season); if (nc) s->review = 0; }   /* no head coach for the moment: the old system stays */
        int fresh = !s->review; if (c.id >= 0 && (fresh || day - s->review >= 30 + (int)(hash3(cid, s->review, 7) % 7))) { role_review(s, &c, club, p, np, day, season, nc); s->review = day; g_role_dirty = 1; } } else s = &none;
    g_role_games++; for (int i = 0; i < np; i++) { rp_t* q = &p[i]; if (q->nat < 0) continue; g_role_pg++; role_t* r = q->r; if (!r || r->until || q->now == q->nat) { if (human) continue; double f = role_sysfit(q->pd, s); g_role_sysfit += f; if (f > 0.05 || f < -0.05) role_scale(q->pl, 1.0 + 0.02 * f); continue; }
        void** vt = *(void***)q->pl; if (!vt || !readable(vt, 12) || vt[2] != (void*)VA(0xAF6FA0)) continue; double rel = role_rel(role_fit(q->pd, r->type), role_fit(q->pd, q->nat)); r->fit = (short)(rel * 1000); r->last = day; r->gp++; g_role_chg++; g_role_fitsum += rel; g_role_dirty = 1;
        int to, td; role_target(r->type, &to, &td); double b = 0.5 + 0.5 * rclamp(0.5 * at_(q->pd, 0x4D) / 100 + 0.25 * (rel + 1), 0, 1); q->pl[0x726] = (unsigned char)role_blend(q->pl[0x726], to, b); q->pl[0x727] = (unsigned char)role_blend(q->pl[0x727], td, b);
        typedef char (__thiscall *skill_fn)(void*, void*, int); for (int k = 0; k <= 26; k++) ((skill_fn)vt[2])(q->pl, q->P, k); role_scale(q->pl, role_mult(r, q->P, q->pd, rel, c.force, day)); }
    if (g_log && g_role_games % 500 == 0) { int cl[4] = {0}, act = 0, hum = 0, tot = 0; for (int i = 0; i < RSYS_N; i++) if (g_rsys[i].club && g_rsys[i].season) { cl[g_rsys[i].sys]++; tot++; } for (int i = 0; i < ROLE_N; i++) if (g_role[i].pid > 0 && !g_role[i].until) { act++; hum += g_role[i].human; }
        fprintf(g_log, "ROLESTAT teamgames=%u clubs=%d systems=%d/%d/%d/%d active=%d human=%d new=%u ended=%u changed per team-game=%.2f mean fit=%.2f mean system fit=%.3f natural changes=%u morale=%u\n", g_role_games, tot, cl[0], cl[1], cl[2], cl[3], act, hum, g_role_new, g_role_over, (double)g_role_chg / g_role_games, g_role_chg ? g_role_fitsum / g_role_chg : 0.0, g_role_pg ? g_role_sysfit / g_role_pg : 0.0, g_role_nat, g_role_mor); } }
/* ---- orders per lineup slot (formation = the coach's copy, after prepare_tactics and after the final lines). The engine wrote each slot's orders for the
   player it had put there; when the coach's own lines moved him, his orders move with him. Then the type's own way of playing on top. AI clubs only.
   Sliders -2..2: 0 mentality 1 aggressiveness 2 backchecking 4 puck pressure 5 hitting 7 passing 9 dumping. The 2D engine reads a dressed AI player's
   own slider (0xB1B9F0), the quick sim does not read them. ---- */
static void ro_add(signed char* s, unsigned* fl, int k, int d) { int v = s[k] + d; if (s[k] < -2 || s[k] > 2) return; s[k] = (signed char)(v < -2 ? -2 : v > 2 ? 2 : v); *fl &= ~(1u << k); }
void roles_orders(void* coach_, void* formation, unsigned char* club) { unsigned char *coach = coach_, *F = formation; if (!g_role_on || !coach || !F || !club || !readable(coach, 0x670) || !readable(club, 0xA8) || coach[0x66B] || hu_self(club) || !readable(F + 0x7C60, 0x4C0)) return;
    unsigned char* T = *(unsigned char**)(coach + 0x664); if (!T || !readable(T, 0x24) || !readable(T + 0x4C20A, 64)) return; unsigned char* sk = *(unsigned char**)(T + 0x20); if (!sk || !readable(sk, 20 * 0x828)) return; unsigned char* ct = *(unsigned char**)VA(0xFA2598); if (!ct || !readable(ct + 0x1354, 4)) return;
    int cid = *(int*)(club + 8), n = 0; if (cid < 0 || cid > 60000) return; unsigned char* rec = *(unsigned char**)(ct + 0x1354); if (!rec) return; rec += cid * 0xAD8; if (!readable(rec, 0xAD8)) return; unsigned char** pv = tbl_vec(9, &n); if (!pv) return; unsigned char* E = *(unsigned char**)(coach + 0x24); int ot = E && readable(E + 0x1806, 1) && E[0x1806];
    unsigned* fl = (unsigned*)(F + 0x7C60); signed char* sl = (signed char*)(F + 0x7E60); unsigned char* use = F + 0x80E0; unsigned of[128]; signed char os[640]; int was[64]; memcpy(of, fl, sizeof of); memcpy(os, sl, sizeof os);
    for (int s = 0; s < 64; s++) { int k = (signed char)T[0x4C20A + s]; was[s] = k >= 3 && k < 23 && sk[(k - 3) * 0x828 + 0x665] != 0xFF ? *(int*)(sk + (k - 3) * 0x828 + 0x50) : -1; }
    static const signed char GR[7][2] = { {2,21},{22,31},{32,41},{42,49},{50,55},{56,63},{-1,-1} };
    for (int g = 0; GR[g][0] >= 0; g++) for (int s = GR[g][0]; s <= GR[g][1]; s++) { int i = rec[0x9C0 + s]; if (i >= 23) continue; int pid = *(int*)(rec + 4 + 4 * i); unsigned char *pd, *P = role_person(pv, n, pid, &pd); if (!P || pd[0x1F] >= 15) continue;
        int from = -1; if (was[s] == pid) from = s; else for (int q = GR[g][0]; q <= GR[g][1] && from < 0; q++) if (was[q] == pid) from = q; for (int q = 2; q < 64 && from < 0; q++) if (was[q] == pid) from = q;
        if (from >= 0 && from != s) { fl[2 * s] = of[2 * from]; fl[2 * s + 1] = of[2 * from + 1]; memcpy(sl + 10 * s, os + 10 * from, 10); } use[s] = 1;
        int t = role_nat(pd); if (t < 0) continue; if (role_plays_for(P, club)) { role_t* r = role_rec(pid, 0); if (r && !r->until && r->club == cid && role_group(r->type) == role_group(t)) t = r->type; }
        int fam = role_fam(t), pp = g == 1 || g == 2, pk = g == 3 || g == 4, phy = t == 15 || t == 17 || t == 18 || t == 21 || t == 35; unsigned* f = &fl[2 * s]; signed char* v = sl + 10 * s;
        if (fam == RF_DEFD || fam == RF_DEFF || t == 18) { *f = (*f & ~0xF000u) | 0xA000u; }                                   /* stays home: no rush, no carrying */
        else if (fam == RF_GRIND || fam == RF_ENF) *f = (*f & ~0x3000u) | 0x2000u;                                             /* gets it deep, does not carry */
        if (g != 3 && g != 4 && !pp && (t == 17 || fam == RF_ENF || fam == RF_GRIND || fam == RF_POWER) && at_(pd, 0x37) >= (t == 17 || fam == RF_ENF ? 45 : g_role_fmin) && (*f & 0x10000u)) *f = (*f & ~0x70000u) | (g_role_fights && fam == RF_ENF ? 0x40000u : 0x20000u);
        if (ot || pp) continue;                                                                                                /* overtime and power play: the engine's own orders */
        if (fam == RF_DEFD || t == 18) { if (!pk) { if (v[0] > -1) ro_add(v, f, 0, -1); if (t != 14) ro_add(v, f, 7, -1); } if (v[2] < 1) ro_add(v, f, 2, 1); }
        else if (fam == RF_DEFF) { if (!pk) ro_add(v, f, 0, -1); ro_add(v, f, 2, 1); }
        else if (fam == RF_GRIND) { ro_add(v, f, 4, 1); ro_add(v, f, 5, 1); ro_add(v, f, 9, 1); }
        else if (fam == RF_POWER) { ro_add(v, f, 4, 1); ro_add(v, f, 5, 1); }
        if (phy || (fam == RF_ENF && g == 0)) ro_add(v, f, 5, 1); if (t == 17 || fam == RF_ENF) ro_add(v, f, 1, 1); } }
/* ---- once per game day: leavers, morale, a rare change of natural type, saving ---- */
void roles_daily(void) { int day, season; if (!g_role_on || !(season = roles_sync(&day))) return; int n = 0; unsigned char** pv = tbl_vec(9, &n); if (!pv) return;
    for (int i = 0; i < ROLE_N; i++) { role_t* r = &g_role[i]; if (r->pid <= 0) continue; if (r->until) { if (day - r->until > 200) { r->pid = -1; g_role_dirty = 1; } continue; }
        unsigned char *pd, *P = role_person(pv, n, r->pid, &pd); if (!P) { role_end(r, day, "gone"); continue; } unsigned char *c1 = *(unsigned char**)(P + 0x34), *c2 = *(unsigned char**)(P + 0x38); int here = (c1 && readable(c1, 12) && *(int*)(c1 + 8) == r->club) || (c2 && readable(c2, 12) && *(int*)(c2 + 8) == r->club); if (!here) { role_end(r, day, "left the club"); continue; }
        int age = day - r->since, played = day - r->last <= 10; double rel = r->fit / 1000.0; int nf = role_fam(r->nat), prof = P[0x7D], pride = P[0x79] + (20 - (P[0x7F] > 20 ? 20 : P[0x7F]));
        /* a proud skill player in a job that does not suit him: a little morale every three weeks, at most 3 times; a professional gets on with it */
        if (played && rel < -0.25 && age >= 21 && day - r->mday >= 21 && r->drops < 3 && (nf == RF_SCORE || nf == RF_FIN || nf == RF_OFFD)) { r->mday = day; g_role_dirty = 1; if (prof < 15 && pride - prof >= 5 && pd[0x1B] > 6 && pd[0x1B] <= 20) { pd[0x1B]--; r->drops++; g_role_mor++; static unsigned nl; if (g_log && nl < 500) { nl++; fprintf(g_log, "ROLE morale pid=%d club=%d %s as %s day %d fit=%.2f prof=%d pride=%d morale=%d\n", r->pid, r->club, role_name(r->nat), role_name(r->type), age, rel, prof, pride, pd[0x1B]); } } }
        /* 200 days and 60 games in the job, and his attributes now say it is what he is */
        if (age >= 200 && r->gp >= 60 && played && age % 30 == 0) { int nat = role_nat(pd); if (nat < 0 || nat != r->nat) continue; int fa = role_fit(pd, r->type), fn = role_fit(pd, nat), lo = role_group(nat) == 1 ? 4 : role_group(nat) == 2 ? 19 : 33, hi = role_group(nat) == 1 ? 18 : role_group(nat) == 2 ? 32 : 46, bs = -100000; for (int t = lo; t <= hi; t++) { int f = role_fam(t) == RF_ENF ? -100000 : role_fit(pd, t); if (f > bs) bs = f; }
            typedef char (__thiscall *ok_fn)(void*, int); if (fa > fn + 200 && fa >= bs - 150 && rhash(r->pid, day, 3) < 0.35 && ((ok_fn)VA(0xA988A0))(pd, r->type)) { pd[0x1C] = r->type; g_role_nat++; if (g_log) fprintf(g_log, "ROLE natural type pid=%d club=%d %s -> %s after %d days gp=%d fit %d vs %d\n", r->pid, r->club, role_name(nat), role_name(r->type), age, r->gp, fa, fn); role_end(r, day, "this is his game now"); } } } }
/* 0xAED2C1: EDI = INGAME_COACH, [esp+0x18] formation copy, [esp+0x28] bench boss, [esp+0x34] club; BH is the function's result, everything is kept */
__attribute__((naked)) static void roles_stub(void) { __asm__ volatile(
    "pushal\n\t pushfl\n\t cld\n\t movl %%esp,%%ebp\n\t subl $144,%%esp\n\t andl $-16,%%esp\n\t"
    "movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
    "pushl 0x4c(%%ebp)\n\t pushl 0x58(%%ebp)\n\t pushl 0x3c(%%ebp)\n\t pushl %%edi\n\t call _roles_assign\n\t addl $16,%%esp\n\t"
    "movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t"
    "movl %%ebp,%%esp\n\t popfl\n\t popal\n\t pushl $0\n\t pushl 0x2c(%%esp)\n\t jmp *%0\n\t" :: "m"(g_role_back)); }
/* a man whose job it is: he may start a fight without a reason */
static int fight_starter(void* pl) { unsigned* st = staff_of(pl); unsigned char* pd = st && readable(st, 0x84) ? (unsigned char*)st[9] : 0; if (!pd || !readable(pd, 0x68)) return 1; int t = role_nat(pd); return t < 0 || t == 17 || role_fam(t) == RF_ENF; }
static void roles_install(void) { if (!g_ini[0] || !(g_role_on = GetPrivateProfileIntA("roles", "enabled", 1, g_ini))) { g_role_on = 0; logf_("player roles: stock"); return; }
    g_role_fmin = GetPrivateProfileIntA("roles", "fight_min", 58, g_ini); if (g_role_fmin < 20 || g_role_fmin > 101) g_role_fmin = 58;   /* grinders and power forwards below this are not allowed to fight */
    g_role_fights = GetPrivateProfileIntA("roles", "enforcers_encouraged", 0, g_ini) != 0;
    unsigned char* a = VA(0xAED2C1); static const unsigned char s[6] = {0x6A,0x00,0xFF,0x74,0x24,0x2C}, f[8] = {0x83,0xEC,0x24,0x8A,0x54,0x24,0x2C,0x89}; DWORD old; if (memcmp(a, s, 6) || memcmp(VA(0xA98A60), f, 8) || !VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &old)) { g_role_on = 0; logf_("player roles: bytes differ, skipped"); return; }
    g_role_back = VA(0xAED2C7); a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)roles_stub - (a + 5)); a[5] = 0x90; VirtualProtect(a, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 6); logf_("player roles and team systems (0xAED2C1): OK"); }

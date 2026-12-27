/* ================= research build (v0.57) =================
   Purpose: stop tuning by trial and error. One season is played with several scoring configurations side by side - every fully simulated game draws
   one variant ([var0], [var1], ... in the ini; any key missing there falls back to [tune]) - and everything needed to see WHERE points come from is
   logged: per player per game by game state (ice time, shot attempts, shots on goal, goals, first / second assists, on-ice goals for and against),
   every shot release (shooter, type, distance, the engine's own accuracy value, its roll, the value the goalie has to beat), every goalie control
   roll (skill, difficulty, passers behind the shot), every goal of every kind (even strength, power play, shorthanded, empty net), and the engine's
   basic skill roll by call site and ability tier (how often good players are already at the ceiling).
   Nothing in this file changes play; the only thing that does is var_apply(), which sets the same settings the ini already has. */
#define RSMAX 96
#define RXH 4096
typedef struct { void* pl; unsigned* st; int id, club; short ca, pa, k; signed char pos, tier; unsigned short toi[6], att[6], sog[6], touch, lt[4]; unsigned char g[6], a1[6], a2[6], gf[6], ga[6]; } rs_t;   /* lt = 5v5 seconds by the forward line (forwards) or pair (defensemen) that was on */
static rs_t g_rs[RSMAX]; static int g_rs_n; static void* g_rxh_pl[RXH]; static unsigned char g_rxh_ix[RXH];
static unsigned char* g_rx_eng; static unsigned g_rx_gidx, g_rx_ck, g_rx_games, g_rx_seq, g_rx_coll; static int g_rx_active, g_rx_per, g_rx_t, g_rx_state[2];
static unsigned g_rx_tsec[2][6], g_rx_ppopp[2], g_rx_tg[2][6], g_rx_pen[2][6];
static int g_rx_on, g_rx_det = 1, g_var, g_nvar = 1, g_star_apply, g_roll_apply, g_star_dflt, g_roll_dflt;
static void* g_sx_pl; static int g_sx_res = -1, g_sx_raw = -1, g_sx_mod = -1, g_sx_lvl = -1; static void* g_sx_val_pl;
static void* g_sx_last_pl; static unsigned g_sx_last_seq; static int g_sx_last_type, g_sx_last_dist, g_sx_last_val;
static unsigned char g_pl_seen[1 << 14];   /* one bit per person id (ids below 131072): his database record is written to the log once */

static int rs_find(void* pl) { unsigned h = (((unsigned)pl >> 4) * 2654435761u) >> 20;
    for (int i = 0; i < 32; i++) { unsigned q = (h + (unsigned)i) & (RXH - 1); if (g_rxh_pl[q] == pl) return (int)g_rxh_ix[q] - 1; if (!g_rxh_pl[q]) return -1; }
    return -1; }
/* this game's players: everybody set up recently whose engine pointer (+0x24) is this game's engine. The set-up ring can hold other games' players too
   (the next game is often set up before this one ends), so membership is decided by the engine pointer, newest record first. */
/* is this one of the match's own men (three goalies +0x1C, twenty skaters +0x20 of both teams)? The ring below also holds men of finished matches, whose memory is gone: the address alone decides, nothing of a stranger is read */
static int rs_mine(unsigned char* eng, void* pl) { for (int s = 0; s < 2; s++) { unsigned char* t = *(unsigned char**)(eng + 0x24F8 + 4 * s); if (!t || !readable(t + 0x1C, 8)) continue; unsigned g = (unsigned)pl - *(unsigned*)(t + 0x1C), k = (unsigned)pl - *(unsigned*)(t + 0x20); if ((g < 3 * 0x810 && g % 0x810 == 0) || (k < 20 * 0x828 && k % 0x828 == 0)) return 1; } return 0; }
static void rs_build(unsigned char* eng) { rc_flush();   /* the ring holds players of games that are gone: their memory may just have been given back (crash of v1.21) */
    memset(g_rxh_pl, 0, sizeof g_rxh_pl); memset(g_rxh_ix, 0, sizeof g_rxh_ix); memset(g_rs, 0, sizeof g_rs); g_rs_n = 0;
    int n = g_pm_n < MAXPM ? g_pm_n : MAXPM; if (n > 3000) n = 3000;
    for (int k = 1; k <= n && g_rs_n < RSMAX; k++) { int i = (g_pm_n - k) & (MAXPM - 1); void* pl = g_pm_pl[i]; unsigned* st = g_pm_st[i];
        if (!pl || !rs_mine(eng, pl) || !readable(pl, 0x810) || *(unsigned char**)((char*)pl + 0x24) != eng) continue;
        if (rs_find(pl) >= 0) continue;
        if (!readable(st, 0x90)) continue;
        unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) continue;
        rs_t* r = &g_rs[g_rs_n]; r->pl = pl; r->st = st; r->id = (int)st[2];
        { unsigned* cl = (unsigned*)st[13]; r->club = readable(cl, 16) ? (int)cl[2] : -1; }
        r->ca = *(short*)(pd + 12); r->pa = *(short*)(pd + 14);
        { int d = pd[32] > pd[33] ? pd[32] : pd[33], f = pd[34]; if (pd[35] > f) f = pd[35]; if (pd[36] > f) f = pd[36]; r->pos = (signed char)(pd[31] >= 15 ? 2 : d > f ? 1 : 0); }
        r->tier = r->pos == 2 ? 0 : (signed char)((r->ca >= 182 ? 4 : r->ca >= 170 ? 3 : r->ca >= 148 ? 2 : 1) + (r->pos == 1 ? 4 : 0));
        { int pv = (r->pos == 1 && g_star_pivot_d > 0) ? g_star_pivot_d : g_star_pivot;   /* defencemen can have their own pivot: their points start climbing at a lower CA than forwards' */
          r->k = 0; if (r->pos != 2 && r->ca > pv && pv < 200) { int c = r->ca > 200 ? 200 : r->ca; r->k = (short)gen_k(g_star_max * 1000 * (c - pv) / (100 * (200 - pv)), pd, r->pos == 1); } }
        unsigned h = (((unsigned)pl >> 4) * 2654435761u) >> 20; int done = 0;
        for (int j = 0; j < 32; j++) { unsigned q = (h + (unsigned)j) & (RXH - 1); if (!g_rxh_pl[q]) { g_rxh_pl[q] = pl; g_rxh_ix[q] = (unsigned char)(g_rs_n + 1); done = 1; break; } }
        if (done) g_rs_n++; else g_rx_coll++; } }

/* ---- variants: the settings a variant may override. Anything not named in [varN] comes from [tune]. ---- */
/* speed: about 90 lookups before every detailed game. What the file says (or that it says nothing: VG_NO) is kept per variant and key until the file changes. */
#define VG_NO (-2147483647)
static struct { const char* name; unsigned gen; int tune, sec; } g_vg[4][64];
static int vget(const char* sec, const char* name, int cur, int lo, int hi) { int v = sec[3] - '0', i = 64, t = VG_NO, s = VG_NO;
    if (v >= 0 && v < 4 && !sec[4]) for (i = 0; i < 64 && g_vg[v][i].name && g_vg[v][i].name != name; i++) {}
    if (i < 64 && g_vg[v][i].name && g_vg[v][i].gen == g_ini_gen) { t = g_vg[v][i].tune; s = g_vg[v][i].sec; }
    else { t = GetPrivateProfileIntA("tune", name, VG_NO, g_ini); s = GetPrivateProfileIntA(sec, name, VG_NO, g_ini); if (i < 64) { g_vg[v][i].name = name; g_vg[v][i].gen = g_ini_gen; g_vg[v][i].tune = t; g_vg[v][i].sec = s; } }
    int x = s != VG_NO ? s : t != VG_NO ? t : cur; if (x < lo || x > hi) x = cur; return x; }
static void var_apply(int v) { if (!g_ini[0]) return; ini_poll(); char sec[12]; snprintf(sec, sizeof sec, "var%d", v);
    g_miss_pct = vget(sec, "shot_miss_pct", g_miss_pct, 0, 60); g_miss_skew = vget(sec, "shot_miss_skew", g_miss_skew, 0, 90);
    g_shot_center = vget(sec, "shot_skill_center", g_shot_center, 100, 1000); g_shot_spread = vget(sec, "shot_skill_spread_pct", g_shot_spread, 30, 150);
    g_soft_cap = vget(sec, "shot_soft_cap", g_soft_cap, 0, 2000); g_soft_pct = vget(sec, "shot_soft_pct", g_soft_pct, 0, 100);
    g_far_cap = vget(sec, "goalie_far_cap", g_far_cap, 0, 20000); g_diff_cap = vget(sec, "goalie_diff_cap", g_diff_cap, 0, 20000); g_diff_pct = vget(sec, "goalie_diff_pct", g_diff_pct, 0, 100);
    g_diff_scale = vget(sec, "goalie_diff_scale_pct", 100, 50, 200);
    g_miss_far = vget(sec, "shot_miss_far_pct", 0, 0, 80); g_far_dist = vget(sec, "far_shot_dist", 396, 100, 2000); g_far_scale = vget(sec, "far_diff_scale_pct", 100, 50, 300); g_pp_scale = vget(sec, "pp_diff_scale_pct", 100, 50, 200);
    g_screen_pct = vget(sec, "screen_pct", g_screen_pct, 0, 40); g_defl_diff = vget(sec, "deflect_diff", g_defl_diff, 0, 20000); g_defl_skill = vget(sec, "deflect_goalie_max", g_defl_skill, 0, 20000);
    g_star_max = vget(sec, "star_max_pct", g_star_max, 0, 150); g_star_pivot = vget(sec, "star_pivot", g_star_pivot, 100, 198); g_star_pivot_d = vget(sec, "star_pivot_d", 0, 0, 198); g_star_base = vget(sec, "star_base", g_star_base, 200, 900);
    g_setup_release = vget(sec, "star_setup_release", 1, 0, 1);
    g_star_rolls_on = vget(sec, "star_rolls", 1, 0, 1); g_star_fin = vget(sec, "star_finish_pct", 0, 0, 300); g_star_setup2 = vget(sec, "star_setup2_pct", 0, 0, 400); g_abil_pct = vget(sec, "ability_finish_pct", g_abil_pct, 0, 400); g_abil_rel = vget(sec, "ability_release_pct", g_abil_rel, 0, 400);
    g_star_shot = vget(sec, "star_shot_pct", g_star_shot, 0, 300); g_star_setup = vget(sec, "star_setup_pct", g_star_setup, 0, 400);
    g_star_curve = vget(sec, "star_setup_curve", g_star_curve, 0, 100); g_setup_dist = vget(sec, "star_setup_dist", g_setup_dist, 100, 2000);
    if (g_pscore_orig) g_star_pass = vget(sec, "star_pass_pct", g_star_pass, 0, 400);
    g_l1_extra = vget(sec, "top_line_extra_pct", g_l1_extra, 0, 60); g_pp1_stay = vget(sec, "pp1_stay_pct", g_pp1_stay, 0, 80); g_d1_extra = vget(sec, "top_pair_extra_pct", g_d1_extra, 0, 60);
    g_shift_pct[0] = vget(sec, "shift_l1_pct", 100, 50, 200); g_shift_pct[1] = vget(sec, "shift_l2_pct", 100, 50, 200); g_shift_pct[2] = vget(sec, "shift_l3_pct", 100, 50, 200); g_shift_pct[3] = vget(sec, "shift_l4_pct", 100, 30, 200);
    g_shift_star_ca = vget(sec, "shift_star_ca", 0, 0, 200); g_shift_star_pct = vget(sec, "shift_star_pct", 100, 50, 200); g_shift_star_lo = vget(sec, "shift_star_from_ca", 170, 100, 199);
    g_star_apply = vget(sec, "star_on", g_star_dflt, 0, 1); g_roll_apply = vget(sec, "roll_extend", g_roll_dflt, 0, 1) || (g_star_apply && g_star_rolls_on); }

/* ---- game state: who is on the ice, and what that makes the situation for each side ---- */
static int rx_bucket(int sk_s, int sk_o, int gl_s, int gl_o) { if (!gl_s && gl_o) return 4; if (gl_s && !gl_o) return 5; if (sk_s == sk_o) return sk_s == 5 ? 0 : 1; return sk_s > sk_o ? 2 : 3; }   /* 0 = 5v5, 1 = other even (4v4, 3v3), 2 = power play, 3 = shorthanded, 4 = own net empty, 5 = their net empty */
static void rx_onice(unsigned char* e, int* sk, int* gl, signed char ix[2][6], int* n) {
    for (int s = 0; s < 2; s++) { sk[s] = 0; gl[s] = 0; n[s] = 0;
        for (int i = 0; i < 6; i++) { void* p = *(void**)(e + 0x24c8 + 0x18 * s + 4 * i); int r = p ? rs_find(p) : -1; if (r < 0) continue;
            if (PB(p, 0x66a) & 1) gl[s] = 1; else sk[s]++; ix[s][n[s]++] = (signed char)r; } } }
static void rx_tick(unsigned char* e, unsigned ck) { int per = (int)(ck >> 16), t = (int)(ck & 0xff) * 60 + (int)((ck >> 8) & 0xff), dt = 1;
    if (per == g_rx_per) { dt = t - g_rx_t; if (dt < 0) dt = 0; if (dt > 20) dt = 1; }
    g_rx_per = per; g_rx_t = t; g_rx_ck = ck; if (dt <= 0) return;
    int sk[2], gl[2], n[2]; signed char ix[2][6]; rx_onice(e, sk, gl, ix, n);
    for (int s = 0; s < 2; s++) { int b = rx_bucket(sk[s], sk[s ^ 1], gl[s], gl[s ^ 1]); if (b == 2 && g_rx_state[s] != 2) g_rx_ppopp[s]++; g_rx_state[s] = b; g_rx_tsec[s][b] += (unsigned)dt;
        unsigned char* t = *(unsigned char**)(e + 0x24f8 + 4 * s); int fl = readable(t, 0x6b0) ? (signed char)t[0x6a0] : -1, pr = readable(t, 0x6b0) ? (signed char)t[0x6a1] : -1;   /* the forward line and pair the team has on (team record +0x6A0 / +0x6A1) */
        for (int i = 0; i < n[s]; i++) { rs_t* r = &g_rs[(int)ix[s][i]]; r->toi[b] = (unsigned short)(r->toi[b] + dt);
            if (b == 0) { int l = r->pos == 1 ? pr : fl; if (l >= 0 && l < 4) r->lt[l] = (unsigned short)(r->lt[l] + dt); } } } }

static void rx_begin(unsigned char* eng) {
    if (!g_rx_on || !readable(eng, 0x2600)) return;
    g_rx_eng = eng; g_rx_active = 1; g_rx_gidx = g_games; g_rx_games++;
    if (g_skv_n > 1) { int q = skv_slot(eng); g_var = q >= 0 ? g_skv[q].v : 0; if (q >= 0) g_skv[q].used = 1; }   /* skills and engine settings use the same variant */
    else g_var = g_nvar > 1 ? (int)rnd((unsigned)g_nvar) : 0;
    var_apply(g_var);
    rs_build(eng);
    g_rx_ck = 0xffffffffu; g_rx_per = -1; g_rx_t = 0; memset(g_rx_tsec, 0, sizeof g_rx_tsec); memset(g_rx_tg, 0, sizeof g_rx_tg); memset(g_rx_pen, 0, sizeof g_rx_pen);
    g_rx_ppopp[0] = g_rx_ppopp[1] = 0; g_rx_state[0] = g_rx_state[1] = 0; g_sx_pl = 0; g_sx_val_pl = 0; g_sx_last_pl = 0; g_sx_last_seq = 0;
    if (g_log && g_res) { short* comp = *(short**)(eng + 0x17bc); fprintf(g_log, "GB n=%u var=%d comp=%d day=%d y=%d players=%d coll=%u star=%d roll=%d\n", g_rx_games, g_var, readable(comp, 0x80) ? comp[0] : -1,
        *(unsigned short*)(eng + 0x17d0), *(unsigned short*)(eng + 0x17d2), g_rs_n, g_rx_coll, g_star_apply, g_roll_apply); }
    { int d = *(unsigned short*)(eng + 0x17d0), y = *(unsigned short*)(eng + 0x17d2); if (d >= 0 && d < 367 && y > 1900 && y < 2200) { g_doy = d; g_season_year = d >= 181 + ((y % 4) == 0) ? y : y - 1; } } }

/* ---- shots ---- */
static void rx_shotval(void* pl, int lvl, int raw, int mod) { if (!g_rx_active) return; g_sx_pl = pl; g_sx_val_pl = pl; g_sx_res = -1; g_sx_raw = raw; g_sx_mod = mod; g_sx_lvl = (signed char)lvl; }
static void rx_release(unsigned char* eng, void* sh, int type) { if (!g_rx_active || eng != g_rx_eng) return; int ri = rs_find(sh); if (ri < 0) return;
    int side = eng[0x173a] ? (PB(sh, 0x664) != 0) : !PB(sh, 0x664); int gx = *(int*)(eng + 0x1838 + 4 * side), gy = *(int*)(eng + 0x181c);
    double dx = (double)(gx - PI(sh, 0x10)), dy = (double)(gy - PI(sh, 0x14)); int dist = (int)sqrt(dx * dx + dy * dy);
    int b = g_rx_state[PB(sh, 0x664) & 1]; g_rs[ri].att[b]++;
    int own = (g_sx_val_pl == sh); g_sx_last_pl = sh; g_sx_last_seq = ++g_rx_seq; g_sx_last_type = type; g_sx_last_dist = dist; g_sx_last_val = *(short*)(eng + 0xae4);
    if (g_log && g_verbose) fprintf(g_log, "REL q=%u v=%d p=%d m=%d s=%d id=%d t=%d d=%d x=%d y=%d lv=%d raw=%d mod=%d res=%d val=%d err=%d spd=%d b=%d f=%d\n", g_rx_seq, g_var, eng[0x1739], eng[0x1735], eng[0x1736], g_rs[ri].id, type, dist,
        PI(sh, 0x10), PI(sh, 0x14), own ? g_sx_lvl : -1, own ? g_sx_raw : -1, own ? g_sx_mod : -1, own ? g_sx_res : -1, g_sx_last_val, *(short*)(eng + 0xada), *(int*)(eng + 0x1fdc), b, PS(sh, 0x66a));
    g_sx_val_pl = 0; }
static void rx_missed(void) { if (g_rx_active && g_log && g_verbose) fprintf(g_log, "MISS q=%u\n", g_rx_seq); }
static void rx_save(void* gk, unsigned char* eng, int site, int type, int dist, int scr, int k0, int d0, int k1, int d1, unsigned r) {
    if (!g_rx_active || eng != g_rx_eng || !g_log) return; void* sh = *(void**)(eng + 0xae0); int gi = rs_find(gk), si = sh ? rs_find(sh) : -1;
    int b = si >= 0 ? g_rx_state[PB(sh, 0x664) & 1] : -1; if (si >= 0 && site == 0) g_rs[si].sog[b]++;
    void* p1 = *(void**)(eng + 0xaa8); void* p2 = *(void**)(eng + 0xaac); int i1 = p1 ? rs_find(p1) : -1, i2 = p2 ? rs_find(p2) : -1;
    void* p3 = *(void**)(eng + 0xab0); void* p4 = *(void**)(eng + 0xab4); void* p0 = *(void**)(eng + 0xaa4); int i3 = p3 ? rs_find(p3) : -1, i4 = p4 ? rs_find(p4) : -1, i0 = p0 ? rs_find(p0) : -1;
    if (g_verbose) fprintf(g_log, "SV q=%u v=%d site=%d g=%d s=%d t=%d d=%d scr=%d val=%d k0=%d d0=%d k1=%d d1=%d r=%u b=%d p1=%d f1=%d p2=%d f2=%d sf=%d p0=%d p3=%d p4=%d\n", (sh && sh == g_sx_last_pl) ? g_sx_last_seq : 0, g_var, site,
        gi >= 0 ? g_rs[gi].id : -1, si >= 0 ? g_rs[si].id : -1, type, dist, scr, *(short*)(eng + 0xae4), k0, d0, k1, d1, r & 0xff, b,
        i1 >= 0 ? g_rs[i1].id : -1, i1 >= 0 ? PS(p1, 0x66a) : -1, i2 >= 0 ? g_rs[i2].id : -1, i2 >= 0 ? PS(p2, 0x66a) : -1, si >= 0 ? PS(sh, 0x66a) : -1, i0 >= 0 ? g_rs[i0].id : -1, i3 >= 0 ? g_rs[i3].id : -1, i4 >= 0 ? g_rs[i4].id : -1); }
static void rx_touch(void* pl) { if (!g_rx_active) return; int ri = rs_find(pl); if (ri >= 0) g_rs[ri].touch++; }

/* ---- events: goals of every kind, penalties ---- */
static int rs_by_slot(int side, int idx) { for (int i = 0; i < g_rs_n; i++) { void* p = g_rs[i].pl; if ((PB(p, 0x664) & 1) == side && PB(p, 0x665) == idx) return i; } return -1; }
/* ---- names: the person record points at a first-name and a second-name record (+0x48, +0x4C); the text object is at +0x10 of each ---- */
static void log_name(unsigned* st) { if (!g_log || !g_res) return;
    for (int k = 0; k < 2; k++) { unsigned char* rec = (unsigned char*)st[18 + k]; fprintf(g_log, k ? " n2=" : " n1=");
        if (!readable(rec, 0x18)) { fputc('-', g_log); continue; } unsigned char* t = *(unsigned char**)(rec + 0x10);
        if (!readable(t, 40)) { fputc('-', g_log); continue; } for (int i = 0; i < 40; i++) fprintf(g_log, "%02x", t[i]); } }

/* ---- quick-simulated games (every league that is not played in full detail): who scores, so each league's scoring can be measured ---- */
static unsigned char g_qp_seen[1 << 14]; static int g_qg_on = 1; static unsigned g_qg_games, g_qg_goals;
static unsigned g_qs_ev[4], g_qs_d;
static void qg_goal(unsigned char* eng, int ev, unsigned* a) { if (!g_log || !g_qg_on || !readable(eng, 0x2600)) return;
    int sd = (int)a[3] & 1, ix[3] = { (int)a[2] & 0xff, (int)a[4] & 0xff, (int)a[6] & 0xff }, id[3] = { -1, -1, -1 };
    short* cp = *(short**)(eng + 0x17bc); int comp = readable(cp, 0x80) ? cp[0] : -1;
    for (int k = 0; k < 3; k++) { void* q = ix[k] < 64 ? player_at(eng, sd, ix[k]) : 0; unsigned* st = q ? staff_of(q) : 0; if (!readable(st, 0x90)) continue; id[k] = (int)st[2];
        if (id[k] >= 0 && id[k] < (1 << 17) && !(g_qp_seen[id[k] >> 3] & (1 << (id[k] & 7)))) { unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) continue; g_qp_seen[id[k] >> 3] |= (unsigned char)(1 << (id[k] & 7));
            if (g_verbose) fprintf(g_log, "QP id=%d ca=%d pa=%d pos=%d by=%d cl=%d", id[k], *(short*)(pd + 12), *(short*)(pd + 14), pl_pos(q), *(unsigned short*)((char*)st + 0x52), club_id(q)), log_name(st), fputc('\n', g_log); } }
    g_qs_ev[ev == 8157 ? 1 : ev == 8158 ? 2 : ev == 8159 ? 3 : 0]++; { void* q0 = ix[0] < 64 ? player_at(eng, sd, ix[0]) : 0; if (q0 && pl_pos(q0) == 1) g_qs_d++; }
    g_qg_goals++; if (g_verbose) fprintf(g_log, "QG c=%d e=%d s=%d a=%d b=%d\n", comp, ev - 8000, id[0], id[1], id[2]); }
static void qg_game_end(unsigned char* eng) { if (!g_log || !g_qg_on || !readable(eng, 0x2600)) return;
    short* cp = *(short**)(eng + 0x17bc); int comp = readable(cp, 0x80) ? cp[0] : -1, cl[2] = { -1, -1 }, sc[2] = { -99, -99 };
    for (int s = 0; s < 2; s++) { unsigned char* t = *(unsigned char**)(eng + 0x24f8 + 4 * s); if (readable(t, 0x4c200)) sc[s] = (signed char)t[0x4c154];
        for (int i = 0; i < 30 && cl[s] < 0; i++) { void* q = player_at(eng, s, i); if (q) cl[s] = club_id(q); } }
    if (g_qg_games % 1000 == 999) { unsigned t = g_qs_ev[0] + g_qs_ev[1] + g_qs_ev[2] + g_qs_ev[3]; fprintf(g_log, "QS games=1000 goals=%u es=%u pp=%u sh=%u en=%u dgoals=%u penbase=%d dbase=%d\n", t, g_qs_ev[0], g_qs_ev[1], g_qs_ev[2], g_qs_ev[3], g_qs_d, g_qpen_base, g_qd_base); fflush(g_log); memset(g_qs_ev, 0, sizeof g_qs_ev); g_qs_d = 0; }
    g_qg_games++; if (g_verbose) fprintf(g_log, "QE c=%d cl=%d,%d sc=%d,%d d=%d y=%d\n", comp, cl[0], cl[1], sc[0], sc[1], *(unsigned short*)(eng + 0x17d0), *(unsigned short*)(eng + 0x17d2)); }

static void rx_event(int ev, unsigned* a) { unsigned char* e = (unsigned char*)a[1]; if (!g_rx_active || e != g_rx_eng) return;
    if (ev >= 8062 && ev <= 8096) { int sd = (int)a[3] & 1; int k = ev == 8074 ? 1 : ev == 8093 ? 2 : ev == 8094 ? 3 : ev == 8095 ? 4 : ev == 8096 ? 5 : 0; g_rx_pen[sd][k]++; return; }
    if (ev != 8157 && ev != 8158 && ev != 8159 && ev != 8164 && ev != 8161 && ev != 8162 && ev != 8163 && ev != 8165 && ev != 8166) return;
    int sd = (int)a[3] & 1; int sk[2], gl[2], n[2]; signed char ix[2][6]; rx_onice(e, sk, gl, ix, n);
    int b = rx_bucket(sk[sd], sk[sd ^ 1], gl[sd], gl[sd ^ 1]), bo = rx_bucket(sk[sd ^ 1], sk[sd], gl[sd ^ 1], gl[sd]);
    int raw[3] = { (int)a[2] & 0xff, (int)a[4] & 0xff, (int)a[6] & 0xff }, who[3];
    for (int k = 0; k < 3; k++) who[k] = raw[k] < 64 ? rs_by_slot(sd, raw[k]) : -1;
    int counted = (ev == 8157 || ev == 8158 || ev == 8159 || ev == 8164);
    if (counted) { if (who[0] >= 0) g_rs[who[0]].g[b]++; if (who[1] >= 0) g_rs[who[1]].a1[b]++; if (who[2] >= 0) g_rs[who[2]].a2[b]++;
        for (int i = 0; i < n[sd]; i++) g_rs[(int)ix[sd][i]].gf[b]++; for (int i = 0; i < n[sd ^ 1]; i++) g_rs[(int)ix[sd ^ 1][i]].ga[bo]++; g_rx_tg[sd][b]++; }
    if (g_log && g_verbose) { char on[2][80]; for (int s = 0; s < 2; s++) { int m = 0; on[s][0] = 0; for (int i = 0; i < n[s] && m < 70; i++) m += sprintf(on[s] + m, "%s%d", i ? "," : "", g_rs[(int)ix[s][i]].id); }
        if (g_verbose) fprintf(g_log, "GX ev=%d v=%d p=%d m=%d s=%d sd=%d b=%d sk=%d/%d gl=%d/%d sc=%d a1=%d a2=%d raw=%d,%d,%d,%d,%d,%d,%d on=%s opp=%s q=%u ls=%d lt=%d ld=%d lv=%d\n", ev - 8000, g_var, e[0x1739], e[0x1735], e[0x1736], sd, b,
            sk[sd], sk[sd ^ 1], gl[sd], gl[sd ^ 1], who[0] >= 0 ? g_rs[who[0]].id : -1, who[1] >= 0 ? g_rs[who[1]].id : -1, who[2] >= 0 ? g_rs[who[2]].id : -1,
            (int)a[2], (int)a[3], (int)a[4], (int)a[5], (int)a[6], (int)a[7], (int)a[8], on[sd], on[sd ^ 1], g_sx_last_seq,
            (g_sx_last_pl && rs_find(g_sx_last_pl) >= 0) ? g_rs[rs_find(g_sx_last_pl)].id : -1, g_sx_last_type, g_sx_last_dist, g_sx_last_val); } }

/* ---- the basic skill roll, by call site and ability tier ---- */
#define RSITE 256
static void* g_rst_addr[RSITE]; static unsigned g_rst[4][RSITE][9][6]; static unsigned long long g_rst_sum[4][RSITE][9];
static void rst_note(void* ret, int tier, int v, int r) { unsigned h = ((unsigned)ret >> 1) & (RSITE - 1); int s = -1;
    for (int i = 0; i < 48; i++) { unsigned q = (h + (unsigned)i) & (RSITE - 1); if (g_rst_addr[q] == ret) { s = (int)q; break; } if (!g_rst_addr[q]) { g_rst_addr[q] = ret; s = (int)q; break; } }
    if (s < 0 || g_var < 0 || g_var > 3 || tier < 0 || tier > 8) return;
    unsigned* c = g_rst[g_var][s][tier]; c[0]++; if (v >= 1000) c[1]++; c[r == 8 ? 5 : r == 4 ? 4 : r == 2 ? 3 : 2]++; if (v > 0) g_rst_sum[g_var][s][tier] += (unsigned)v; }
static void rst_dump(void) { if (!g_log || !g_rx_on) return;
    for (int v = 0; v < 4; v++) for (int s = 0; s < RSITE; s++) { if (!g_rst_addr[s]) continue; for (int t = 0; t < 9; t++) { unsigned* c = g_rst[v][s][t]; if (!c[0]) continue;
        fprintf(g_log, "RST v=%d site=%x tier=%d n=%u sat=%u r1=%u r2=%u r4=%u r8=%u sum=%llu\n", v, (unsigned)g_rst_addr[s] - (unsigned)g_exe_base + 0x400000u, t, c[0], c[1], c[2], c[3], c[4], c[5], g_rst_sum[v][s][t]); } } }

/* ---- end of game: one line per player, one per team, and each new player's database record ---- */
static void rx_game_end(unsigned char* eng) { if (!g_rx_active) return; if (eng != g_rx_eng) return;
    if (g_log && g_res) {
        for (int s = 0; s < 2; s++) { unsigned char* t = *(unsigned char**)(eng + 0x24f8 + 4 * s); int sc = readable(t, 0x4c200) ? (signed char)t[0x4c154] : -99;
            fprintf(g_log, "TG n=%u v=%d sd=%d score=%d sec=%u/%u/%u/%u/%u/%u ppo=%u g=%u/%u/%u/%u/%u/%u pen=%u/%u/%u/%u/%u/%u per=%d\n", g_rx_games, g_var, s, sc, g_rx_tsec[s][0], g_rx_tsec[s][1], g_rx_tsec[s][2], g_rx_tsec[s][3], g_rx_tsec[s][4], g_rx_tsec[s][5],
                g_rx_ppopp[s], g_rx_tg[s][0], g_rx_tg[s][1], g_rx_tg[s][2], g_rx_tg[s][3], g_rx_tg[s][4], g_rx_tg[s][5], g_rx_pen[s][0], g_rx_pen[s][1], g_rx_pen[s][2], g_rx_pen[s][3], g_rx_pen[s][4], g_rx_pen[s][5], eng[0x1739]); }
        for (int i = 0; i < g_rs_n; i++) { rs_t* r = &g_rs[i]; if (!readable(r->pl, 0x830)) continue;
            unsigned tot = 0; for (int b = 0; b < 6; b++) tot += r->toi[b]; if (!tot && !r->touch) continue;
            fprintf(g_log, "PG n=%u v=%d sd=%d ix=%d id=%d cl=%d ca=%d pa=%d pos=%d toi=%u/%u/%u/%u/%u/%u att=%u/%u/%u/%u/%u/%u sog=%u/%u/%u/%u/%u/%u g=%u/%u/%u/%u/%u/%u a1=%u/%u/%u/%u/%u/%u a2=%u/%u/%u/%u/%u/%u gf=%u/%u/%u/%u/%u/%u ga=%u/%u/%u/%u/%u/%u tch=%u ln=%u/%u/%u/%u raw=",
                g_rx_games, g_var, PB(r->pl, 0x664), PB(r->pl, 0x665), r->id, r->club, r->ca, r->pa, r->pos, r->toi[0], r->toi[1], r->toi[2], r->toi[3], r->toi[4], r->toi[5], r->att[0], r->att[1], r->att[2], r->att[3], r->att[4], r->att[5],
                r->sog[0], r->sog[1], r->sog[2], r->sog[3], r->sog[4], r->sog[5], r->g[0], r->g[1], r->g[2], r->g[3], r->g[4], r->g[5], r->a1[0], r->a1[1], r->a1[2], r->a1[3], r->a1[4], r->a1[5],
                r->a2[0], r->a2[1], r->a2[2], r->a2[3], r->a2[4], r->a2[5], r->gf[0], r->gf[1], r->gf[2], r->gf[3], r->gf[4], r->gf[5], r->ga[0], r->ga[1], r->ga[2], r->ga[3], r->ga[4], r->ga[5], r->touch, r->lt[0], r->lt[1], r->lt[2], r->lt[3]);
            for (int o = 0x760; o < 0x798; o++) fprintf(g_log, "%02x", PB(r->pl, o)); fputc('\n', g_log);
            if (r->id >= 0 && r->id < (1 << 17) && !(g_pl_seen[r->id >> 3] & (1 << (r->id & 7))) && readable(r->st, 0x90)) { unsigned char* pd = (unsigned char*)r->st[9];
                if (readable(pd, 0x68)) { g_pl_seen[r->id >> 3] |= (unsigned char)(1 << (r->id & 7)); fprintf(g_log, "PL id=%d ca=%d pa=%d pos=%d cl=%d by=%d", r->id, r->ca, r->pa, r->pos, r->club, *(unsigned short*)((char*)r->st + 0x52)); log_name(r->st); fprintf(g_log, " pd=");
                    for (int o = 0; o < 0x68; o++) fprintf(g_log, "%02x", pd[o]); fprintf(g_log, " st="); for (int o = 0; o < 0x90; o++) fprintf(g_log, "%02x", ((unsigned char*)r->st)[o]);
                    fprintf(g_log, " sk="); for (int o = 0x6f0; o < 0x830; o += 2) fprintf(g_log, "%d,", *(short*)((char*)r->pl + o)); fputc('\n', g_log); } } }
        if (g_rx_games % 50 == 0) fprintf(g_log, "PKU seen=%u with_star=%u swaps=%u\n", g_pk_seen, g_pk_star, g_pk_swaps); fprintf(g_log, "PICK"); for (int i = 0; i < 16; i++) fprintf(g_log, " %d:%u", i, g_pick_hist[i]); fputc('\n', g_log); fprintf(g_log, "SHF star_hit=%u star_app=%u games=%u l1=%u/%u l2=%u/%u l3=%u/%u l4=%u/%u\n", g_shift_star_hit, g_shift_star_app, g_rx_games, g_shift_n[0], g_shift_n[0] ? g_shift_sum[0] / g_shift_n[0] : 0, g_shift_n[1], g_shift_n[1] ? g_shift_sum[1] / g_shift_n[1] : 0, g_shift_n[2], g_shift_n[2] ? g_shift_sum[2] / g_shift_n[2] : 0, g_shift_n[3], g_shift_n[3] ? g_shift_sum[3] / g_shift_n[3] : 0);
        if (g_rx_games % 400 == 0) rst_dump(); }
    g_rx_active = 0; g_rx_eng = 0; g_star_apply = g_star_dflt; g_roll_apply = g_roll_dflt; memset(g_rxh_pl, 0, sizeof g_rxh_pl); g_rs_n = 0; }
static int rx_star_k(void* pl) { if (!g_rx_active) return -1; int i = rs_find(pl); return i >= 0 ? g_rs[i].k : -1; }

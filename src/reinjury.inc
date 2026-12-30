/* ---- the same place again (out/REINJURY_MAP.md) ----
   The stock game has injuries from the match and from a daily roll, a length that depends on the physio, age and Injury Proneness, one "recurring injury" for a few players,
   and small losses of attributes. What it lacks: a man who plays before he is fit, or has just come back, runs no higher risk with THAT injury.
     weak spot     every injury of 5 days and more leaves one. The risk of the same body part again falls over weeks (groin and thigh about 30 days, head 40, others 22)
     before he is ready   "able to practice" players may play in the stock game; that more than doubles the risk, and every such game keeps it up for longer
     fitness, age, Injury Proneness, the club's best physio   change it a little
     long injuries of 30 days and more add a small lasting proneness (at most six steps of 4%), one step goes every two years
   After each game (0x8E73FB, right after the engine's own 0x4D83E0) the risk is rolled for the men who played. The new injury is made by the engine (0x4DA1D0 kind,
   0x4DA530 injury): its own length, news, injured reserve.
   Nothing on top: a league keeps a balance of games and days. Every injury made here is paid for by one the daily generator (0x4D6810) wanted to give somebody in the same
   league and does not. No balance to pay it back: no new injury.
   AI clubs leave a risky man out when he does not have to play (condition in the engine's rating 0x8F1300). A human club decides alone; its profile and news lines say so.
   [reinjury] enabled=1 log=1 pct=100 (0..200) rest=1 (AI coaches hold risky players out) text=1 */
static int g_ic_dpid, g_ic_ours; static unsigned char* g_ic_fx; static void ic_load(void), ic_save(void);      /* injcause.inc: practice, the same place again, the game */
static int g_ri_play, g_ri_on, g_ri_log, g_ri_pct = 100, g_ri_rest = 1, g_ri_text = 1, g_ri_hub;
#define RI_N 16384
#define RI_BIT 262144
#define RI_LG 1024
#define RI_MAGIC 0x31314952   /* "RI11" */
enum { RIF_AWAY = 1, RIF_OURS = 2 };          /* has not played since; made here */
typedef struct { int pid; short born, type; unsigned char part, wear, hurt, flags; short days, pad; int inj, ret, wday; } ri_t;   /* inj, ret, wday: day numbers as in role_date. ret = the day he is fit again */
typedef struct { float dn, dd, mean; int n, d, re, red, skip, hurt; } ril_t;                                                     /* debt in injuries and days; this season's counts */
static ri_t g_ri[RI_N]; static ril_t g_ril[RI_LG]; static int g_ri_gen = -1, g_ri_day, g_ri_season; static unsigned char g_ri_bit[RI_BIT / 8]; static unsigned g_ri_seen, g_ri_held; static unsigned short g_ri_last[RI_BIT];   /* last: first day of the injury counted for him */
/*                                 internal foot  shin  knee  thigh hip   groin upper hand  arm   shldr neck  head  rehab */
static const float RI_BASE[14] = { 0,       .04f, .04f, .10f, .13f, .10f, .15f, .08f, .03f, .04f, .08f, .07f, .11f, 0 };   /* the same part again within the window, played fit, average man */
static const unsigned char RI_TAU[14] = { 1, 22,  22,   26,   30,   30,   30,   24,   20,   20,   26,   24,   40,   1 };
static double ri_c(double v, double a, double b) { return !(v > a) ? a : v > b ? b : v; }

/* ================= the engine's records ================= */
static unsigned char* ri_mgr(void) { unsigned char* m = *(unsigned char**)VA(0xF8CA34); return m && readable(m, 0x3C) ? m : 0; }
static int ri_people(void) { int n = 0; return tbl_vec(9, &n) ? n - 2375 : 0; }                          /* the engine's own limit for its rows of 0x2C bytes */
static unsigned char* ri_row(int pid) { unsigned char* m = ri_mgr(); if (!m || pid < 0 || pid >= ri_people()) return 0; unsigned char* r = *(unsigned char**)m; return r && readable(r + pid * 0x2C, 0x2C) ? r + pid * 0x2C : 0; }
/* the injury he has now: +0 type, +0x24 day of year, +0x26 year, +0x2A days until fit, +0x2C days until he can practice */
static unsigned char* ri_cur(const unsigned char* row) { unsigned char* m = ri_mgr(); if (!m || !row) return 0; int i = *(const int*)(row + 0xC), n = *(int*)(m + 8); unsigned char* a = *(unsigned char**)(m + 4); if (i < 0 || i >= n || !a || !readable(a + i * 52, 52)) return 0; a += i * 52; return *(int*)a >= 0 ? a : 0; }
static int ri_begun(const unsigned char* e) { int y = *(const unsigned short*)(e + 0x26), d = *(const unsigned short*)(e + 0x24); return y < 1990 || y > 2200 || d > 366 ? 0 : cp_ser(y, d); }
static int ri_part(int type) { unsigned char* t = av_db(0x74, type); int p = t ? t[0x24] : 0; return p > 0 && p < 13 ? p : t && p == 13 ? 13 : 0; }
static int ri_attr(unsigned char* P, int off) { unsigned char* pd = *(unsigned char**)(P + 0x24); return pd && readable(pd, 0x60) ? pd[off] > 100 ? 20 : (pd[off] + 2) / 5 : 10; }   /* 0..20 */
static int ri_lgidx(unsigned char* club) { unsigned char* c = club && readable(club, 0x34) ? *(unsigned char**)(club + 0x30) : 0; int i = c && readable(c, 0x10) ? *(int*)(c + 8) : -1; return i >= 0 && i < RI_LG ? i : -1; }
static unsigned char* ri_club(unsigned char* P) { unsigned char* c = *(unsigned char**)(P + 0x38); if (!c || !readable(c, 0x258)) c = *(unsigned char**)(P + 0x34); return c && readable(c, 0x258) ? c : 0; }
/* the club's best physio, 0..20 (npd attribute 12, club +0x228: three physios) */
static int ri_physio(unsigned char* club) { int b = 0; for (int i = 0; i < 3; i++) { unsigned char* h = *(unsigned char**)(club + 0x228 + 4 * i); if (!h || !readable(h, 0x80)) continue; int v = (npd_attr(h, 12) + 2) / 5; if (v > b) b = v; } return b > 20 ? 20 : b; }

/* injuryvol.inc: how many and how long */
static void dyl_match(unsigned char* fx, int day); static void iv_match(unsigned char* fx, unsigned char* st, int day); static void iv_seen(int li, int day, int days, int part); static void iv_daily(int day, int season); static void iv_loaded(int day); static void iv_saved(void);

/* ================= memory ================= */
static ri_t* ri_rec(int pid, int make) { if (pid <= 0) return 0; unsigned h = ((unsigned)pid * 2654435761u) >> 18; ri_t *fr = 0, *old = 0;
    for (int i = 0; i < 48; i++) { ri_t* e = &g_ri[(h + i) & (RI_N - 1)]; if (e->pid == pid) return e; if (!e->pid) { fr = e; break; } if (!old || e->ret + e->wear * 200 < old->ret + old->wear * 200) old = e; }
    if (!make) return 0; if (!fr) fr = old; memset(fr, 0, sizeof *fr); fr->pid = pid; return fr; }
static ri_t* ri_of(unsigned char* P) { ri_t* r = ri_rec(*(int*)(P + 8), 0); return r && r->born == *(short*)(P + 0x52) ? r : 0; }   /* numbers of retired players are used again */
static void ri_bits(int day) { memset(g_ri_bit, 0, sizeof g_ri_bit); for (int i = 0; i < RI_N; i++) { ri_t* r = &g_ri[i]; if (r->pid > 0 && r->pid < RI_BIT && (day - r->ret <= 90 || r->wear > 1)) g_ri_bit[r->pid >> 3] |= 1 << (r->pid & 7); } }
static int ri_marked(int pid) { return pid > 0 && pid < RI_BIT && g_ri_bit[pid >> 3] >> (pid & 7) & 1; }
static void ri_load(void) { memset(g_ri, 0, sizeof g_ri); memset(g_ri_last, 0, sizeof g_ri_last); memset(g_ril, 0, sizeof g_ril); g_ri_season = 0; FILE* f = sf_open("modern_reinjury"); if (!f) return; int h[4]; ri_t r;
    if (fread(h, sizeof h, 1, f) == 1 && h[0] == RI_MAGIC && h[1] == (int)sizeof(ri_t) && h[2] >= 0 && h[2] <= RI_N) { g_ri_season = h[3]; if (fread(g_ril, sizeof g_ril, 1, f) != 1) { memset(g_ril, 0, sizeof g_ril); h[2] = 0; }
        for (int i = 0; i < RI_LG; i++) { ril_t* l = &g_ril[i]; if (!(l->dn >= -50 && l->dn <= 50) || !(l->dd >= -2000 && l->dd <= 2000) || !(l->mean >= 0 && l->mean <= 200)) memset(l, 0, sizeof *l); }
        for (int i = 0; i < h[2] && fread(&r, sizeof r, 1, f) == 1; i++) { if (r.pid <= 0 || r.part > 13 || r.wear > 6 || r.days < 0 || r.inj > g_ri_day) continue; ri_t* e = ri_rec(r.pid, 1); if (e) *e = r; } } fclose(f); }
static int ri_sync(int* day) { int s = role_date(day); if (!s) return 0; if (g_ri_gen != g_sf_gen) { g_ri_gen = g_sf_gen; g_ri_day = *day; ri_load(); ri_bits(*day); if (g_log) { int n = 0; for (int i = 0; i < RI_N; i++) n += g_ri[i].pid > 0; fprintf(g_log, "REINJ save tag=%s day=%d players=%d\n", g_save_tag, *day, n); } } g_ri_day = *day; return s; }
void reinjury_loaded(void) { int d; if (g_ri_hub && ri_sync(&d)) iv_loaded(d); ic_load(); }
void reinjury_saved(void) { ic_save(); iv_saved(); if (!g_ri_hub || g_ri_gen != g_sf_gen) return; FILE* f = sf_create("modern_reinjury"); if (!f) return; int h[4] = { RI_MAGIC, sizeof(ri_t), 0, g_ri_season }; for (int i = 0; i < RI_N; i++) h[2] += g_ri[i].pid > 0;
    int ok = fwrite(h, sizeof h, 1, f) == 1 && fwrite(g_ril, sizeof g_ril, 1, f) == 1; for (int i = 0; i < RI_N && ok; i++) if (g_ri[i].pid > 0) ok = fwrite(&g_ri[i], sizeof(ri_t), 1, f) == 1; sf_commit(f, ok); }

/* ================= the risk ================= */
/* an injury the engine has made: remember it once */
static ri_t* ri_note(unsigned char* P, unsigned char* e, int ours) { int beg = ri_begun(e), days = *(short*)(e + 0x2A), type = *(int*)e, part = ri_part(type), pid = *(int*)(P + 8); if (!beg || days < 1 || pid <= 0 || pid >= RI_BIT) return 0; ri_t* r = ri_of(P);
    if (r && r->inj == beg && r->type == type) return r; if (g_ri_last[pid] == (unsigned short)beg) return 0; unsigned char* club = ri_club(P); if (!club || !club_plan(club)) return 0; g_ri_last[pid] = (unsigned short)beg; int li = ri_lgidx(club); ril_t* L = li >= 0 ? &g_ril[li] : 0; iv_seen(li, beg, days, part); if (L) { L->n++; L->d += days; L->mean = L->mean > 0 ? L->mean * .98f + days * .02f : 14; }
    if (part == 13) { if (r && beg - r->ret <= 10) r->ret = beg + days; return 0; } if (!part || days < 5) return 0;   /* an illness leaves nothing; an operation belongs to the injury before it */
    int keep = r ? r->wear : 0, wd = r ? r->wday : beg; while (keep && beg - wd >= 730) { keep--; wd += 730; } if (days >= 30) { keep += days >= 90 ? 2 : 1; if (keep > 6) keep = 6; wd = beg; }
    if (r && r->part == part && r->days > days * 2 && beg - r->ret < 0 && !ours) { r->wear = (unsigned char)keep; return r; }   /* a small one on top of the big one that is still healing */
    r = ri_rec(pid, 1); if (!r) return 0; memset(r, 0, sizeof *r); r->pid = pid; r->born = *(short*)(P + 0x52); r->type = (short)type; r->part = (unsigned char)part; r->wear = (unsigned char)keep; r->wday = wd; r->days = (short)days; r->inj = beg; r->ret = beg + days; r->flags = RIF_AWAY | (ours ? RIF_OURS : 0); g_ri_bit[pid >> 3] |= 1 << (pid & 7); return r; }
/* chance that the same place goes in one game. About RI_BASE over the games of the window */
static double ri_same(ri_t* r, unsigned char* P, unsigned char* club, int day) { if (!r || r->part < 1 || r->part > 12) return 0; int t = day - r->ret; if (t > 90) return 0; double tau = RI_TAU[r->part], h = RI_BASE[r->part] / (tau / 2.2) * (t > 0 ? exp(-t / tau) : 1);   /* a game every 2.2 days */
    if (t < 0) h *= 1.7 + .5 * ri_c(-t / 7.0, 0, 1.6); if (r->hurt) h *= 1 + .12 * (r->hurt > 6 ? 6 : r->hurt); if (r->days < 14) h *= .75; else if (r->days >= 60) h *= 1.15;
    unsigned char* row = ri_row(r->pid); int c = row ? *(short*)(row + 8) : 10000; if (c > 0 && c < 9000) h *= 1 + (9000 - ri_c(c, 6000, 9000)) / 6000.0;
    h *= 1.25 - .025 * ri_physio(club); h *= .75 + .025 * ri_attr(P, 0x3B); if (person_age(P) >= 32) h *= 1.12; h *= 1 + .04 * r->wear; if (r->days >= 30) h *= dept_rehab(P); return ri_c(h * g_ri_pct / 100.0, 0, .07); }
/* depts.inc: the day a man is fit again after a month or more, his match fitness (+8, 0..10000) starts a little higher or lower, up to 600, by the development staff of his organisation */
void dept_returns(int day) { if (!g_ri_on || g_ri_gen != g_sf_gen) return; for (int i = 0; i < RI_N; i++) { ri_t* r = &g_ri[i]; if (r->pid <= 0 || r->ret != day || r->days < 30) continue; unsigned char* P = find_by_id(9, r->pid); if (!P || !readable(P, 0x84) || ri_of(P) != r) continue; double f = 1 - dept_rehab(P); unsigned char* row = ri_row(r->pid); if (!row || f == 0) continue; short* c = (short*)(row + 8); if (*c >= 3000 && *c <= 9500) { int v = *c + (int)(4000 * f); *c = (short)(v > 9500 ? 9500 : v < 3000 ? 3000 : v); } } }
static double ri_risk(unsigned char* P, int day) { if (!g_ri_on || !P || !readable(P, 0x84) || !ri_marked(*(int*)(P + 8))) return 0; ri_t* r = ri_of(P); unsigned char* c = r ? ri_club(P) : 0; return c ? ri_same(r, P, c, day) : 0; }
/* 0x4DA1D0(manager; body part, how bad -1 any, person, 0, 0) -> kind; 0x4DD130(manager; person, 0) heals; 0x4DA530(manager; kind, 0, person, fixture, 1, -1, 0, 0, 0) */
static int ri_give(unsigned char* P, ri_t* r, unsigned char* fx, unsigned char* club, int day, double h) { unsigned char* m = ri_mgr(); int li = ri_lgidx(club), pid = *(int*)(P + 8); ril_t* L = li >= 0 ? &g_ril[li] : 0; if (!m || !L || L->dn >= 10 || L->dd >= 250) return 0;
    typedef int (__fastcall *kind_fn)(void*, void*, int, int, void*, int, int); typedef void (__fastcall *heal_fn)(void*, void*, void*, int); typedef int (__fastcall *add_fn)(void*, void*, int, int, void*, void*, int, int, int, int, int);
    int part = r->part, was = r->type, hurt = r->hurt, since = day - r->ret, wear = r->wear, type = rnd(100) < 65 ? was : ((kind_fn)VA(0x4DA1D0))(m, 0, part, -1, P, 0, 0); if (ri_part(type) != part) type = was; if (ri_part(type) != part) return 0; unsigned char* row = ri_row(pid); if (!row) return 0;
    unsigned char* e = ri_cur(row); int left = 0; if (e) { if (ri_part(*(int*)e) != part) return 0; left = ri_begun(e) + *(short*)(e + 0x2A) - day; ((heal_fn)VA(0x4DD130))(m, 0, P, 0); }
    g_ic_ours = 1; ((add_fn)VA(0x4DA530))(m, 0, type, 0, P, fx && *(short*)fx != -2 ? fx : 0, 1, -1, 0, 0, 0); g_ic_ours = 0; e = ri_cur(ri_row(pid)); if (!e || ri_begun(e) != day) { if (g_log) fprintf(g_log, "REINJ pid=%d type=%d: the engine refused\n", pid, type); return 0; }
    int days = *(short*)(e + 0x2A); ri_note(P, e, 1); L->dn += 1; L->dd += days - (left > 0 ? left : 0); L->re++; L->red += days;
    if (g_log && g_ri_log && g_ri_seen++ < 1500) { char a[48], c[48]; name_ascii(P, a, sizeof a); club_short(club, c, sizeof c); fprintf(g_log, "REINJ day=%d %s (%d, %s) part=%d type=%d->%d out=%d since=%d hurt=%d wear=%d risk=%.3f debt=%.1f/%.0f\n", day, a, pid, c, part, was, type, days, since, hurt, wear, h, L->dn, L->dd); } return 1; }

/* ================= a game has been played ================= */
#define RI_ST(st, s, i) ((st) + 0x614 + (s) * 0xA50 + (i) * 0x54)
void stories_match(unsigned char* fx, unsigned char* st); void ts_match(unsigned char* fx, unsigned char* st);      /* threestars.inc */ void intl_match(unsigned char* fx, unsigned char* st);      /* intlev.inc */
typedef void (__fastcall *ri_match_fn)(void*, void*, unsigned char*, unsigned char*);
static void ri_before(unsigned char* st, int day) { for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* q = RI_ST(st, s, i); int pid = *(int*)q; if (!ri_marked(pid) || (!q[0x2F] && !q[0x30])) continue; ri_t* r = ri_rec(pid, 0); unsigned char* e = r ? ri_cur(ri_row(pid)) : 0;
        if (e && ri_part(*(int*)e) == r->part && ri_begun(e) < day) { if (r->hurt < 250) r->hurt++; static unsigned nh; if (g_ri_play && g_log && g_ri_log && r->hurt == 1 && nh < 300) { unsigned char* Q = find_by_id(9, pid); unsigned char* k = Q && readable(Q, 0x84) ? ri_club(Q) : 0; if (k && club_is_nhl(k)) { char a[48]; nh++; name_ascii(Q, a, sizeof a); fprintf(g_log, "REINJ plays hurt day=%d %s (%d) club=%d part=%d healed in %d days risk=%.3f\n", day, a, pid, *(int*)(k + 8), r->part, r->ret - day, ri_risk(Q, day)); } } unsigned char* P = find_by_id(9, pid); int li = P && readable(P, 0x84) ? ri_lgidx(ri_club(P)) : -1; if (li >= 0) g_ril[li].hurt++; } } }
static void ri_after(unsigned char* fx, unsigned char* st, int day) { for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* q = RI_ST(st, s, i); int pid = *(int*)q; if (!ri_marked(pid) || q[0x2F] < 3) continue; unsigned char* P = find_by_id(9, pid); if (!P || !readable(P, 0x84) || !*(void**)(P + 0x24)) continue;
        unsigned char *e = ri_cur(ri_row(pid)), *club = ri_club(P); if (!club || !club_plan(club)) continue; if (e && ri_begun(e) >= day) { ri_note(P, e, 0); continue; }   /* hurt tonight already */
        ri_t* r = ri_of(P); if (!r) continue; double h = ri_same(r, P, club, day); if (r->wear > 1 && day - r->ret > 14) h += .00035 * (r->wear - 1) * g_ri_pct / 100.0;   /* what often broke breaks a little sooner */
        if (h > 0 && rnd(100000) < (unsigned)(h * 100000)) ri_give(P, r, fx, club, day, h); } }
static void __fastcall ri_match(void* mgr, void* edx, unsigned char* fx, unsigned char* st) { int day = 0, ok = fx && st && readable(fx, 0x54) && readable(st, 0x17F0) && !g_load_pending && ri_sync(&day); if (ok) ri_before(st, day);
    g_ic_dpid = 0; g_ic_fx = ok ? fx : 0; ((ri_match_fn)VA(0x4D83E0))(mgr, edx, fx, st); if (!ok) return; iv_match(fx, st, day); dyl_match(fx, day); if (g_ri_on) ri_after(fx, st, day); g_ic_fx = 0; stories_match(fx, st); ts_match(fx, st); intl_match(fx, st); { void rivalry_match(unsigned char* fx, unsigned char* st); rivalry_match(fx, st); } { void review_match(unsigned char* fx, unsigned char* st); review_match(fx, st); } { void cup_match(unsigned char* fx, unsigned char* st); cup_match(fx, st); } }
/* 0x4D9B30(person): "no injury for him" in the daily generator, asked when everything else has said yes. Here the balance is paid back */
typedef char (__fastcall *ri_no_fn)(void*, void*, void*);
static char __fastcall ri_daily_no(void* c, void* edx, unsigned char* P) { char r = ((ri_no_fn)VA(0x4D9B30))(c, edx, P); if (!r && P && readable(P, 0x84)) g_ic_dpid = *(int*)(P + 8); if (r || !g_ri_on || !P || !readable(P, 0x84) || g_load_pending) return r; unsigned char* club = ri_club(P); int li = club && club_plan(club) ? ri_lgidx(club) : -1; if (li < 0) return r;
    ril_t* L = &g_ril[li]; double mean = L->mean > 3 ? L->mean : 14, owe = .5 * L->dn + .5 * L->dd / mean; if (owe < .5 || rnd(100) >= (unsigned)ri_c(25 + 15 * owe, 0, 70)) return r; L->dn -= 1; L->dd -= (float)mean; L->skip++; g_ic_dpid = 0; return 1; }

/* ================= who plays ================= */
/* able to practice but not healed (engine status 1), or back for a day or two: does he play? The coach and the physio weigh the risk of tonight against what the game is worth. Never a man with a head injury before he is
   healed (part 12: a seventh of the usual limit). A sore hand or foot is played with, a groin or a knee mostly not. In the playoffs nearly everybody who can stand plays; from March on, and with several men out, more than in
   November; the determined ask for it, a boy is not risked. Limit against the risk ri_same gives (.001 to .02 a game). [reinjury] play_hurt=1; 0 = the old limit, which never held anybody out */
/* begin ri_lim */
static double ri_lim(int part, int left, int doy, int det, int age, int out, unsigned seed) { double l = .0110 + .0120 * (seed % 100) / 100; l *= .80 + .02 * det; if (age <= 21) l *= .8; if (left <= 0) l *= 1.7; else if (part == 12) l *= .15; if (doy > 104 && doy < 175) l *= 2.6; else if (doy >= 59 && doy <= 104) l *= 1.35; if (out >= 4) l *= 1 + .12 * (out > 8 ? 5 : out - 3); return l; }
/* end ri_lim */
static int ri_out(unsigned char* club) { static struct { int club, day, n; } M[64]; int id = *(int*)(club + 8), h = id & 63; if (M[h].club == id + 1 && M[h].day == g_ri_day) return M[h].n; int n = 0; for (int j = 0; j < 75; j++) { unsigned char* P = *(unsigned char**)(club + 0xAC + 4 * j); if (!P || (unsigned)P < 0x10000 || !readable(P, 0x84) || *(unsigned char**)(P + 0x38) != club) continue; unsigned char* e = ri_cur(ri_row(*(int*)(P + 8))); n += e && ri_begun(e) + *(short*)(e + 0x2C) > g_ri_day; } M[h].club = id + 1; M[h].day = g_ri_day; M[h].n = n; return n; }
/* 0x8F137F: condition in the rating of a player for tonight's lineup; under 5750 he is only dressed when nobody else is left */
typedef int (__fastcall *ri_cond_fn)(void*, void*, unsigned char*, int);
static int __fastcall ri_cond(void* m, void* edx, unsigned char* P, int pct) { int v = ((ri_cond_fn)VA(0x4D8EC0))(m, edx, P, pct); if (!g_ri_rest || !g_ri_on || pct & 0xFF || !P || !ri_marked(*(int*)(P + 8)) || g_ri_gen != g_sf_gen) return v; ri_t* r = ri_of(P); int day = g_ri_day; if (!r || day - r->ret > 2) return v;
    unsigned char* club = ri_club(P); if (!club || club_human(club) || !club_plan(club)) return v; double h = ri_same(r, P, club, day), lim = .016 + .016 * (hash3((unsigned)r->pid, (unsigned)r->ret, 5) % 100) / 100; if (g_doy > 104 && g_doy < 175) lim *= 2.2;   /* in spring everybody plays */
    if (g_ri_play) lim = ri_lim(r->part, r->ret - day, g_doy, P[0x7A] >= 1 && P[0x7A] <= 20 ? P[0x7A] : 10, person_age(P), ri_out(club), hash3((unsigned)r->pid, (unsigned)r->ret, 5));
    if (h < lim) return v; if (g_ri_log && g_log && g_ri_held++ < 200) { char a[48]; name_ascii(P, a, sizeof a); fprintf(g_log, "REINJ rested day=%d %s (%d) club=%d risk=%.3f limit=%.3f ready in %d\n", day, a, r->pid, *(int*)(club + 8), h, lim, r->ret - day); } return v > 5000 ? 5000 : v; }

/* ================= what the manager reads ================= */
/* 0x63A844: "Injury Concerns" on the profile. The stock line "May be susceptible to ..." when the game itself has no recurring injury for him */
typedef int (__fastcall *ri_rec_fn)(void*, void*, unsigned char*);
static int __fastcall ri_concern(void* m, void* edx, unsigned char* P) { int t = ((ri_rec_fn)VA(0x4DDB30))(m, edx, P); if (t >= 0 || !g_ri_text) return t; int day; if (!role_date(&day) || ri_risk(P, day) < .0035) return t; ri_t* r = ri_of(P); return r && ri_part(r->type) == r->part ? r->type : t; }
/* 0x642DD2: "Listed day-to-day with groin strain" on the profile, own players. The buffer holds at least 300 bytes */
static void* g_ri_fmt; __attribute__((used)) void __cdecl ri_status(char* b, unsigned char* P) { if (!g_ri_on || !g_ri_text || !b || !P || !readable(P, 0x84)) return; unsigned char* me = su_mine(); if (!me || (*(void**)(P + 0x34) != me && *(void**)(P + 0x38) != me)) return; int day; if (!role_date(&day)) return; double h = ri_risk(P, day); size_t n = strlen(b); if (h <= 0 || n > 180) return;
    strcpy(b + n, h < .008 ? ". He could play, the risk is small" : h < .022 ? ". He could play, but there is a risk" : ". He could play, but the risk is high"); }
__attribute__((naked)) static void ri_status_stub(void) { __asm__ volatile("pushl 12(%%esp)\n\t pushl 12(%%esp)\n\t pushl 12(%%esp)\n\t call *%0\n\t addl $12,%%esp\n\t pushl %%edi\n\t pushl 8(%%esp)\n\t call _ri_status\n\t addl $8,%%esp\n\t ret\n\t" :: "m"(g_ri_fmt)); }
/* 0x4DF784: the news "has resumed light practice following his ... He is expected to be back in full practice in ...": one more sentence. item +0xC = kind of injury, +0x28 = days until he is fit */
static void* g_ri_app; __attribute__((used)) const char* __cdecl ri_newsline(unsigned char* item) { if (!g_ri_on || !g_ri_text || !item || !readable(item, 0x40)) return ""; int part = ri_part(*(short*)(item + 0xC)), left = *(short*)(item + 0x28); if (part < 1 || part > 12 || left < 2) return "";
    return RI_BASE[part] >= .095f ? "\n\nThe physio says that he could play before that, but there is a risk that the injury comes back. " : "\n\nThe physio says that he could play before that if he is needed. "; }
__attribute__((naked)) static void ri_news_stub(void) { __asm__ volatile("pushl 4(%%esp)\n\t call *%0\n\t pushl 8(%%ebp)\n\t call _ri_newsline\n\t addl $4,%%esp\n\t cmpb $0,(%%eax)\n\t je 1f\n\t movl %%esi,%%ecx\n\t pushl %%eax\n\t call *%0\n1:\n\t ret $4\n\t" :: "m"(g_ri_app)); }

/* ================= every day ================= */
void reinjury_daily(void) { int day, s; if (!g_ri_hub || g_load_pending || !(s = ri_sync(&day))) return; unsigned char* m = ri_mgr(); int n = ri_people(), np = 0; unsigned char** pv = tbl_vec(9, &np); if (!m || !pv || n <= 0) return; unsigned char* row = *(unsigned char**)m; if (!row || !readable(row, (unsigned)n * 0x2C)) return;
    if (s != g_ri_season) { for (int i = 0; i < RI_LG; i++) { ril_t* l = &g_ril[i]; if (g_log && l->n) fprintf(g_log, "REINJ season=%d league=%d injuries=%d days=%d again=%d/%d paid back=%d games played hurt=%d debt=%.1f/%.0f\n", g_ri_season, comp_uid_by_index(i), l->n, l->d, l->re, l->red, l->skip, l->hurt, l->dn, l->dd); l->n = l->d = l->re = l->red = l->skip = l->hurt = 0; } g_ri_season = s; }
    for (int i = 0; i < n; i++, row += 0x2C) { if (*(int*)(row + 0xC) == -1) continue; unsigned char* e = ri_cur(row); if (!e || day - ri_begun(e) > 3) continue; unsigned char* P = pv[i]; if (!P || !readable(P, 0x84) || !*(void**)(P + 0x24) || *(int*)(P + 8) != i) continue; ri_note(P, e, 0); }
    iv_daily(day, s); ri_bits(day); static int mon; if (g_log && g_ri_log && (day - mon >= 30 || day < mon)) { mon = day; for (int i = 0; i < RI_LG; i++) { ril_t* l = &g_ril[i]; if (l->n && comp_uid_by_index(i) == 11000) fprintf(g_log, "REINJ day=%d NHL so far: injuries=%d days=%d again=%d/%d paid back=%d played hurt=%d debt=%.1f/%.0f mean=%.1f\n", day, l->n, l->d, l->re, l->red, l->skip, l->hurt, l->dn, l->dd, l->mean); } } }
static int ri_call_ok(unsigned va, unsigned to) { return av_call_ok(va, to); }
static void reinjury_install(void) { if (!g_ini[0]) return; unsigned char* e = (unsigned char*)g_exe_base; g_ri_on = GetPrivateProfileIntA("reinjury", "enabled", 1, g_ini); g_ri_log = GetPrivateProfileIntA("reinjury", "log", 1, g_ini); g_ri_pct = (int)ri_c(GetPrivateProfileIntA("reinjury", "pct", 100, g_ini), 0, 200); g_ri_rest = GetPrivateProfileIntA("reinjury", "rest", 1, g_ini); g_ri_text = GetPrivateProfileIntA("reinjury", "text", 1, g_ini); g_ri_play = GetPrivateProfileIntA("reinjury", "play_hurt", 1, g_ini) != 0; if (!g_ri_pct) g_ri_on = 0;
    if (!g_ri_on && !GetPrivateProfileIntA("stories", "enabled", 1, g_ini) && !GetPrivateProfileIntA("injuryvol", "enabled", 1, g_ini)) { logf_("reinjuries: off"); return; }
    if (!ri_call_ok(0x8E73FB, 0x4D83E0) || !patch_call(e, 0x4E73FB, 0xD83E0, (void*)ri_match, "after a game: injuries and stories (0x8E73FB)")) { g_ri_on = 0; logf_("reinjuries: engine differs, off"); return; } g_ri_hub = 1; if (!g_ri_on) { logf_("reinjuries: off (injuries are only noted)"); return; }
    if (!patch_call(e, 0xD7237, 0xD9B30, (void*)ri_daily_no, "daily injuries: league balance (0x4D7237)")) { g_ri_on = 0; return; }   /* without it there would be more injuries than in the stock game */
    int a = 1, b = 1; if (g_ri_rest) a = patch_call(e, 0x4F137F, 0xD8EC0, (void*)ri_cond, "lineups: risky players rest (0x8F137F)");
    if (g_ri_text) { g_ri_fmt = VA(0xC5E210); g_ri_app = VA(0xC76250); b = patch_call(e, 0x23A844, 0xDDB30, (void*)ri_concern, "profile: injury concerns (0x63A844)") & patch_call(e, 0x242DD2, 0x85E210, (void*)ri_status_stub, "profile: day-to-day (0x642DD2)") & patch_call(e, 0xDF784, 0x876250, (void*)ri_news_stub, "news: light practice (0x4DF784)"); }
    logf_("reinjuries: on, pct=%d, lineups %s, texts %s", g_ri_pct, !g_ri_rest ? "off" : a ? "OK" : "FAILED", !g_ri_text ? "off" : b ? "OK" : "FAILED"); }

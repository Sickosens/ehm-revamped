/* v0.95 GM brain: one shared picture of every NHL club that all the mod's AI decisions read (free-agent bids, player choices, clauses), so each club acts
   from its real situation instead of one number. Rebuilt once per game day for the NHL:
   - strength: average current ability of its best 20 players, ranked against the league (0 = weakest, 1 = strongest)
   - results: last season's finish
   - window (-1 .. +1): contender > bubble > retool > rebuild, from strength now (60%) and results (40%); an old core lowers it (the window is closing)
   - core age: average age of the best 12
   - GM: risk (ambition) and patience (loyalty + determination) from the GM's personality; a patient GM rebuilds through youth, a risk-taker pushes
   - clauses already on the roster (NTC family / NMC). */
static int npd_attr(unsigned char* person, int i); static double scouts_best3(unsigned char* club, int i);
typedef struct { unsigned char* club; double str, window, core_age, risk, patience, eye_a, eye_p, lvl; int fin, ncl, nnmc, junior; } plan_t;
static double eye_ability(unsigned char* club); static double eye_potential(unsigned char* club, unsigned char* judge);
/* v1.00: every league, not only the NHL. A club is ranked inside its own competition (club+0x30), so an AHL, SHL, KHL, DEL or CHL GM is bold, patient,
   contending or rebuilding compared with the GMs he really faces. The NHL is worked out daily, the others weekly and only when the game asks. */
#define LG_MAX 512
/* the mean ability of the twenty best men of every NHL club: 148.8 / 149.6 in the real game (MKTCAL, autumn 2026 / spring 2027). It started at 131 until the first club plan was made, and the trade, price and
   free agent choice rules were written and tested against 131. out/LEVEL_MAP.md lists every use. */
static double g_nhl_lvl = 149.5; static int g_lvl_ok;
/* the level those rules mean: about the 17th man of a club, an ordinary regular (131 in the real game) */
#define g_reg_lvl (g_nhl_lvl - 18)
#define LG_CLUBS 40
typedef struct { unsigned char* comp; int day, n; double lvl; plan_t p[LG_CLUBS]; } league_t; static league_t g_lg[LG_MAX]; static int g_lg_n;
static void rank01(double* raw, double* out, int n) { for (int i = 0; i < n; i++) { int b = 0, e = 0; for (int j = 0; j < n; j++) { if (raw[j] < raw[i]) b++; else if (raw[j] == raw[i]) e++; } out[i] = (b + 0.5 * e) / (n > 1 ? n : 2); } }
static void league_build(league_t* L, int nhl) { L->day = g_day_seq; L->n = 0; int nc = 0; unsigned char** v = nhl ? g_nhl : tbl_vec(6, &nc); if (nhl) nc = nhl_clubs(); double s[LG_CLUBS], rr[LG_CLUBS], pp[LG_CLUBS], ea[LG_CLUBS], eb[LG_CLUBS], o[LG_CLUBS], lv = 0, age = 0;
    for (int i = 0; v && i < nc && L->n < LG_CLUBS; i++) { unsigned char* club = v[i]; if (!club || !readable(club, 0x258) || (!nhl && *(unsigned char**)(club + 0x30) != L->comp)) continue;
        int ca[75], ag[75], n = 0, ncl = 0, nnmc = 0;
        for (int r = 0; r < 75; r++) { unsigned char* P = *(unsigned char**)(club + 0xAC + r * 4); if (!P || !readable(P, 0x80)) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x14)) continue;
            ca[n] = *(short*)(pd + 12); ag[n] = person_age(P); n++; if (nhl) { unsigned char* c = main_contract(P); if (c && readable(c, 0xF4) && c[0xCB] == 1) { ncl++; if (clause_kind(P, c) == 2) nnmc++; } } }
        if (!nhl && n < 12) continue;   /* a league that is not being played has empty rosters */
        for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (ca[b] > ca[a]) { int t = ca[a]; ca[a] = ca[b]; ca[b] = t; t = ag[a]; ag[a] = ag[b]; ag[b] = t; }
        double sum = 0, asum = 0; int k = n < 20 ? n : 20, k12 = n < 12 ? n : 12; for (int a = 0; a < k; a++) sum += ca[a]; for (int a = 0; a < k12; a++) asum += ag[a];
        int q = L->n++; plan_t* p = &L->p[q]; p->club = club; s[q] = k ? sum / k : 0; p->core_age = k12 ? asum / k12 : 27; p->ncl = ncl; p->nnmc = nnmc; p->fin = club[0x256]; lv += s[q]; age += p->core_age;
        unsigned char* gm = *(unsigned char**)(club + 0x9C); int gamb = 10, gloy = 10, gdet = 10; if (gm && readable(gm, 0x80)) { gamb = gm[0x79]; gloy = gm[0x7B]; gdet = gm[0x7A]; }
        rr[q] = gamb; pp[q] = gloy + gdet; ea[q] = eye_ability(club); eb[q] = eye_potential(club, 0); }
    int n = L->n; if (!n) return; L->lvl = lv / n; if (nhl) { g_nhl_lvl = L->lvl; g_lvl_ok = 1; } age /= n; int junior = age < 21.5;
    /* personality and front-office eye are ranked inside the league (raw values bunch up), so the boldest / most patient / sharpest really stand out */
    rank01(rr, o, n); for (int i = 0; i < n; i++) L->p[i].risk = o[i]; rank01(pp, o, n); for (int i = 0; i < n; i++) L->p[i].patience = o[i]; rank01(ea, o, n); for (int i = 0; i < n; i++) L->p[i].eye_a = o[i]; rank01(eb, o, n); for (int i = 0; i < n; i++) L->p[i].eye_p = o[i];
    for (int i = 0; i < n; i++) { int below = 0; for (int j = 0; j < n; j++) if (s[j] < s[i]) below++; plan_t* p = &L->p[i]; p->lvl = L->lvl; p->junior = junior; if (p->fin < 1 || p->fin > 40) p->fin = n / 2 > 0 ? n / 2 : 1;
        p->str = n > 1 ? below / (double)(n - 1) : 0.5; double res = 1.0 - (p->fin - 1) / (double)(n > 1 ? n - 1 : 1); if (res < 0) res = 0;
        double w = (0.6 * p->str + 0.4 * res) * 2 - 1, old = junior ? 99 : nhl ? 29.5 : 30.5; if (p->core_age > old) w -= (p->core_age - old) * 0.12; if (w > 1) w = 1; if (w < -1) w = -1; { double gs_window(unsigned char* club, double w); w = gs_window(p->club, w); }   /* a person's team status (gmstatus.inc) */ p->window = w; }
    if (g_log) { if (nhl) { static int last = -1; if (last != g_season_year) { last = g_season_year; for (int i = 0; i < n; i++) { unsigned char* c = L->p[i].club; unsigned char* gm = *(unsigned char**)(c + 0x9C); plan_t* p = &L->p[i];
        fprintf(g_log, "PLAN club=%d str=%.2f fin=%d window=%.2f core_age=%.1f risk=%.2f patience=%.2f clauses=%d/%d gmJA=%d gmJP=%d scoutsJA=%.0f scoutsJP=%.0f\n", *(int*)(c + 8), p->str, p->fin, p->window, p->core_age, p->risk, p->patience, p->ncl, p->nnmc, npd_attr(gm, 7), npd_attr(gm, 8), scouts_best3(c, 7), scouts_best3(c, 8)); } } }
        else { static unsigned nl; if (nl < 300) { nl++; double lo = 2, hi = -2; for (int i = 0; i < n; i++) { if (L->p[i].window < lo) lo = L->p[i].window; if (L->p[i].window > hi) hi = L->p[i].window; } fprintf(g_log, "PLANLG comp=%d clubs=%d level=%.0f age=%.1f junior=%d window=%.2f..%.2f\n", readable(L->comp, 0x10) ? *(int*)(L->comp + 0xC) : -1, n, L->lvl, age, junior, lo, hi); } } } }
/* speed: where a competition and a club were found last time. A remembered place counts only if it still holds this competition / club, otherwise the search below runs. */
static struct { unsigned char *club, *comp; short l, p; } g_cpm[2048];
static plan_t* club_plan(unsigned char* club) { if (!club) return 0; cache_reset_now(); if (g_plan_cache_reset) { g_plan_cache_reset = 0; g_lvl_ok = 0; memset(g_lg, 0, sizeof g_lg); g_lg_n = 0; memset(g_cpm, 0, sizeof g_cpm); }
    if (!readable(club, 0x258)) return 0; unsigned char* comp = *(unsigned char**)(club + 0x30); if (!comp || !readable(comp, 0x10)) return 0; int nhl = club_is_nhl(club); league_t* L = 0; unsigned mh = (((unsigned)club >> 2) * 2654435761u) >> 21; int mok = g_cpm[mh].club == club && g_cpm[mh].comp == comp && g_cpm[mh].l < g_lg_n && g_lg[g_cpm[mh].l].comp == comp; if (mok) L = &g_lg[g_cpm[mh].l];
    if (!L) for (int i = 0; i < g_lg_n; i++) if (g_lg[i].comp == comp) { L = &g_lg[i]; break; } if (!L) { if (g_lg_n >= LG_MAX) { if (!nhl) return 0; L = &g_lg[LG_MAX - 1]; } else L = &g_lg[g_lg_n++]; L->comp = comp; L->day = -1000; }
    if (L->day < 0 || (nhl ? L->day != g_day_seq || !L->n : g_day_seq - L->day >= 7)) league_build(L, nhl);
    if (!nhl && L->n < 4) return 0; if (mok && g_cpm[mh].p < L->n && L->p[g_cpm[mh].p].club == club) return &L->p[g_cpm[mh].p];
    for (int i = 0; i < L->n; i++) if (L->p[i].club == club) { g_cpm[mh].club = club; g_cpm[mh].comp = comp; g_cpm[mh].l = (short)(L - g_lg); g_cpm[mh].p = (short)i; return &L->p[i]; } return 0; }
/* CA offset that puts a club's league on the NHL scale (0 for the NHL): used where a rule is written in NHL ability numbers */
double brain_level_shift(unsigned char* club) { if (!club || club_is_nhl(club)) return 0; plan_t* p = club_plan(club); if (!p) return 0; if (!g_lvl_ok && nhl_clubs() > 0) { club_plan(g_nhl[0]); p = club_plan(club); if (!p) return 0; }   /* another save, or the first question of the session */ double d = g_nhl_lvl - p->lvl; return d < 0 ? 0 : d > 90 ? 90 : d; }
/* trade value by the club's window: a contender values proven veterans for the run and gives up futures more easily; a rebuilding club values
   youth and sells veterans (the more patient the GM, the harder); a retooling club with an old core leans younger. [gm] window_pct */
static int g_win_pct = 100; int cmi_value_x1000(unsigned char* club, unsigned char* P);   /* coachmind.inc */
int brain_tv_mult_x1000(unsigned char* club, unsigned char* pl) {
    if (g_win_pct <= 0 || !pl || !readable(pl, 0x80)) return 1000; plan_t* p = club_plan(club); if (!p) return 1000;
    unsigned char* pd = *(unsigned char**)(pl + 0x24); int ca = (pd && readable(pd, 0x14)) ? *(short*)(pd + 12) : 100; int age = person_age(pl); ca += (int)brain_level_shift(club); if (p->junior) age += age >= 19 ? 10 : age <= 17 ? 0 : 6;   /* junior hockey: the 19 and 20 year-olds are the veterans a contender buys, the 16-17s are the future */ double w = p->window, m = 1.0;
    if (w > 0.25) { if (age >= 29 && ca >= 125) m += 0.10 * w; if (age <= 22) m -= 0.07 * w; }
    else if (w < -0.25) { double a = -w; if (age >= 30) m -= 0.14 * a * (0.5 + p->patience); else if (age >= 28) m -= 0.05 * a; if (age <= 23) m += 0.09 * a; }
    else if (p->core_age > 29.5 && !p->junior && age <= 24) m += 0.04;
    m = 1.0 + (m - 1.0) * g_win_pct / 100.0; return (int)(m * cmi_value_x1000(club, pl)); }
/* ---- the front office's eye: how well a club judges players depends on its people ----
   ability (trades, signings): GM Judging Ability 50%, best 3 scouts 30%, assistant GM / head coach 20%
   potential (draft): the judge (GM or assistant) Judging Potential 40%, best 3 scouts 60%
   A club's read of a player is off by a fixed amount for that club, player and season (it does not flicker day to day): up to about +-22% for a weak
   front office, a few % for an elite one. Good staff find value, poor staff overpay and draft busts. Human clubs are never touched. */
static int npd_attr(unsigned char* person, int i) { if (!person || !readable(person, 0x30)) return -1; unsigned char* npd = *(unsigned char**)(person + 0x2C); if (!npd || !readable(npd, 0x40)) return -1; return npd[0x17 + i]; }
static double scouts_best3(unsigned char* club, int i) { int v[15], n = 0; if (!readable(club, 0x1EC + 15 * 4)) return -1;
    for (int k = 0; k < 15; k++) { unsigned char* s = *(unsigned char**)(club + 0x1EC + k * 4); int a = npd_attr(s, i); if (a >= 0) v[n++] = a; }
    if (!n) return -1; for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (v[b] > v[a]) { int t = v[a]; v[a] = v[b]; v[b] = t; } int m = n < 3 ? n : 3; double sum = 0; for (int a = 0; a < m; a++) sum += v[a]; return sum / m; }
static double eye_ability(unsigned char* club) { unsigned char* gm = *(unsigned char**)(club + 0x9C); int g = npd_attr(gm, 7); double sc = scouts_best3(club, 7); int ag = npd_attr(*(unsigned char**)(club + 0xA0), 7), hc = npd_attr(*(unsigned char**)(club + 0xA4), 7);
    double a2 = ag >= 0 ? ag : hc >= 0 ? hc : 50; double q = (g >= 0 ? g : 50) * 0.5 + (sc >= 0 ? sc : 45) * 0.3 + a2 * 0.2; return q / 100.0; }
static double eye_potential(unsigned char* club, unsigned char* judge) { int j = npd_attr(judge ? judge : *(unsigned char**)(club + 0x9C), 8); double sc = scouts_best3(club, 8); double q = (j >= 0 ? j : 50) * 0.4 + (sc >= 0 ? sc : 45) * 0.6; return q / 100.0; }
static double eye_err(int a, int b, int c) { unsigned h = (unsigned)a * 2654435761u ^ (unsigned)b * 40503u ^ (unsigned)c * 97u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    double u1 = (h & 0xFFFF) / 65535.0, u2 = (h >> 16) / 65535.0; return u1 + u2 - 1.0; }      /* triangular -1..1: most reads near right, a few well off */
static int g_eye_pct = 100;
int brain_eval_err_x1000(unsigned char* club, unsigned char* pl) { if (g_eye_pct <= 0 || !club || !pl || club_run_by_human(club, 1) || !readable(pl, 0x10)) return 1000;
    plan_t* pq = club_plan(club); double q = pq ? pq->eye_a : eye_ability(club); double w = (0.03 + 0.17 * pow(1.0 - q, 1.3)) * g_eye_pct / 100.0;   /* best front office ~3%, worst ~20% */ w *= dept_error(club, 0, 1); return (int)(1000 * (1.0 + eye_err(*(int*)(club + 8), *(int*)(pl + 8), g_season_year) * w)); }
int brain_draft_err_x1000(unsigned char* club, unsigned char* judge, unsigned char* P) { if (g_eye_pct <= 0 || !club || !P || !readable(club, 0x260) || club_human(club) || !readable(P, 0x10)) return 1000;
    plan_t* pl = club_plan(club); double q = pl ? pl->eye_p : eye_potential(club, judge); double w = (0.05 + 0.23 * pow(1.0 - q, 1.2)) * g_eye_pct / 100.0 * dept_draft_error(club, P);   /* drafting is harder: best ~5%, worst ~28% */ int m = (int)(1000 * (1.0 + eye_err(*(int*)(club + 8), *(int*)(P + 8), 7 + g_season_year) * w));
    { static int n; if (g_log && n < 200) { n++; fprintf(g_log, "EYE draft club=%d pid=%d q=%.2f m=%d\n", *(int*)(club + 8), *(int*)(P + 8), q, m); } } return m; }
/* draft picks by window: a contender spends futures to win now, a rebuilding club (more so with a patient GM) prices picks up. Wraps the pick value
   0x9ACE60 (thiscall offer; pick*, club*, int) at its 5 call sites. */
typedef int (__fastcall *pickv_fn)(void*, void*, void*, void*, int);
int protect_value(void* offer, unsigned char* pick, unsigned char* club, int v);
static double g_td_pm; static unsigned char* g_td_ps;   /* deadline.inc, td_price. While the desk prices a good man in the season a pick has one price, what the seller sees in it: the engine lets the giver count his own first four times as high as the taker does */
static double rvl_pick(unsigned char* o, unsigned char* k, unsigned char* C, int a3, int v);   /* youngprice.inc */
static int __fastcall pickv_wrap(void* offer, void* edx, void* pick, unsigned char* club, int a3) { if (g_td_pm > 0 && g_td_ps) club = g_td_ps; int v = ((pickv_fn)VA(0x9ACE60))(offer, edx, pick, club, a3); v = (int)rvl_pick((unsigned char*)offer, (unsigned char*)pick, club, a3, v); v = protect_value(offer, pick, club, v);
    if (g_win_pct <= 0 || v <= 0 || club_run_by_human(club, 1)) return v; plan_t* p = club_plan(club); if (!p) return v; double m = 1.0;
    if (p->window > 0.25) m -= 0.14 * p->window * (0.5 + p->risk); else if (p->window < -0.25) m += 0.16 * -p->window * (0.5 + p->patience);
    m = 1.0 + (m - 1.0) * g_win_pct / 100.0; int gmmind_pick(void*, unsigned char*, unsigned char*, int); double td_dear(void*, unsigned char*, unsigned char*); return (int)(gmmind_pick(offer, pick, club, (int)(v * m)) * td_dear(offer, pick, club)); }
static void brain_install(void) { if (!g_ini[0]) return; g_win_pct = GetPrivateProfileIntA("gm", "window_pct", 100, g_ini); g_eye_pct = GetPrivateProfileIntA("gm", "staff_eye_pct", 100, g_ini);
    if (g_win_pct > 0) { static const unsigned S[] = { 0x5A92E9, 0x5B0430, 0x5B043E, 0x5B1775, 0x5B194B }; int ok = 0; for (unsigned i = 0; i < 5; i++) ok += patch_call((unsigned char*)g_exe_base, S[i], 0x5ACE60, (void*)pickv_wrap, "draft pick value by club window");
        logf_("GM brain: window %d%%, staff eye %d%%, pick value wrapped at %d/5 sites", g_win_pct, g_eye_pct, ok); } }
/* trade mode (0 balanced, 1 win now, 2 rebuild young, 3 rebuild + shed salary) from the engine's live standings, refined by the GM brain:
   a strong young roster that started slow stays balanced instead of selling; a team the engine calls "win now" on standings but whose roster is weak
   and old does not buy at the deadline; a bold GM in a playoff race pushes (win now), a patient GM with a bad, old roster starts the rebuild. */
typedef char (__fastcall *tmode_fn)(void*, void*, void*);
static unsigned g_tmode_n;
static char __fastcall tmode_wrap(void* sm, void* edx, unsigned char* club) { char m = ((tmode_fn)VA(0x78BC30))(sm, edx, club);
    if (g_win_pct <= 0 || club_run_by_human(club, 1)) return m; plan_t* p = club_plan(club); if (!p) return m; char m0 = m; double w = p->window;
    if (m == 1 && w < -0.35 && p->str < 0.35) m = 0;                                         /* hot start, weak roster: don't mortgage the future */
    else if (m == 0 && w > 0.35 && p->risk > 0.6) m = 1;                                      /* contender-quality roster, bold GM: go for it */
    else if (m == 0 && w < -0.55 && p->core_age > (p->junior ? 19.0 : 28.5) && p->patience > 0.5) m = 2;            /* bad and old: a patient GM starts the rebuild */
    else if ((m == 2 || m == 3) && w > 0.2 && p->core_age < (p->junior ? 18.0 : 26.5)) m = 0;                     /* young and good: no fire sale after a bad stretch */
    { int gmmind_mode(unsigned char*, int); m = (char)gmmind_mode(club, m); }   /* gmmind.inc: his plan */
    if (m != m0 && g_log && g_tmode_n++ < 400) fprintf(g_log, "TMODE club=%d engine=%d brain=%d window=%.2f str=%.2f age=%.1f risk=%.2f patience=%.2f\n", *(int*)(club + 8), m0, m, w, p->str, p->core_age, p->risk, p->patience);
    return m; }
static void brain_install2(void) { if (g_win_pct <= 0) return; int ok = patch_call((unsigned char*)g_exe_base, 0x3700FA, 0x38BC30, (void*)tmode_wrap, "trade mode by GM brain (0x7700FA)");
    ok += patch_call((unsigned char*)g_exe_base, 0x49FABF, 0x38BC30, (void*)tmode_wrap, "trade mode by GM brain (0x89FABF)"); logf_("GM brain: trade mode refined at %d/2 sites", ok); }
/* draft philosophy by window: a rebuilding club swings for the ceiling (potential), a contender takes the player closest to helping (current ability,
   older prospects); both still start from production (draft.inc) and the scouts' eye above. */
int draft_seen_pa(unsigned char* P, double eye);   /* draft.inc */
int brain_draft_style_x1000(unsigned char* club, unsigned char* P) { if (g_win_pct <= 0 || !club || !P || club_human(club) || !readable(P, 0x30)) return 1000;
    plan_t* p = club_plan(club); if (!p) return 1000; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x10)) return 1000; int ca = *(short*)(pd + 12), pa = *(short*)(pd + 14); if (pa <= 0) return 1000; pa = draft_seen_pa(P, p->eye_p);
    double gap = (pa - ca) / 60.0; if (gap < 0) gap = 0; if (gap > 1.5) gap = 1.5; int age = person_age(P); double m = 1.0;
    if (p->window < -0.25) m += 0.06 * -p->window * (gap - 0.5) * (0.5 + p->patience);       /* rebuild: ceiling */
    else if (p->window > 0.25) m += 0.05 * p->window * ((ca + (p->junior ? 25 : 0) - 90) / 40.0 + (age >= 19 ? 0.3 : 0) - 0.5);   /* contender: ready sooner */
    if (m < 0.9) m = 0.9; if (m > 1.1) m = 1.1; return (int)(m * 1000); }

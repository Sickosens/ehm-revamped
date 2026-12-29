/* v1.01 waiver claims like the NHL (WAIVER_MAP.md). Stock: when a player is put on waivers (0x6CB500) the engine asks every club of the league at once
   (0x6CC0F0, called at 0x6CB6C7): it compares him with 0.65 x the player filling each of the club's 26 squad-need slots, so nearly any NHL body looks like an
   upgrade, and it never looks at the length of the contract. About a day later 0x6CC730 gives him to the claiming club with the worst win percentage
   (last season's place before anyone has played). That priority order is the real NHL rule and is not touched.
   The mod: NHL AI clubs are skipped in the engine's loop (its "already has a claim in" test at 0x6CC296 answers yes) and decide here instead; human clubs
   and every other league keep the engine's code. A club puts in a claim (engine routine 0x6CBE40) only when, as ITS staff see him:
     - he beats its 13th forward / 7th defenceman / backup goalie (a rebuild wants a veteran to beat the 12th / 6th), or he is a young player with real
       upside on a cheap deal who is close enough to stay up (a claimed player has to stay on the NHL roster): a rebuild waits longer for him
     - his cap hit fits, the club is under 50 contracts, and there is a roster spot (a full roster needs a clearer upgrade)
     - the contract is worth it: hit against market value and years left; nobody takes an overpaid player with term
   The bar moves a little with the share of placements claimed so far this season (target claim_pct, default 9%), so most players clear.
   [waivers] smart=1 margin=3 (ability points he must be better by) claim_pct=9 contract_limit=50 */
static int g_wv_on = 1, g_wv_margin = 3, g_wv_pct = 9, g_wv_climit = 50, g_wv_active;
static int g_wv_season = -1, g_wv_day, g_wv_placed, g_wv_taken, g_wv_claims, g_wv_nlog, g_wv_plog;
typedef struct { int pid, n; } wv_hist_t; static wv_hist_t g_wv_hist[256]; static int g_wv_nh;   /* players somebody already put a claim on this season */
typedef void (__fastcall *wv_check_fn)(void*, void*, unsigned char*);
typedef signed char (__fastcall *wv_count_fn)(void*, void*, unsigned char*);
typedef void (__fastcall *wv_add_fn)(void*, void*, unsigned char*, unsigned char*);
/* 0x6CCDE0 "how many claims has this club in": 1 or more = the engine loop skips the club */
static signed char __fastcall wv_count_wrap(void* dm, void* edx, unsigned char* club) {
    if (g_wv_active && club && club_is_nhl(club) && !club_human(club)) return 1; return ((wv_count_fn)VA(0x6CCDE0))(dm, edx, club); }
static int wv_on_ir(int pid) { unsigned char* m = *(unsigned char**)VA(0xFA258C); if (!m || !readable(m, 12)) return 0; unsigned char* a = *(unsigned char**)m; int n = *(int*)(m + 8);   /* read-only look at the list 0x7578F0 uses */
    if (!a || n <= 0 || n > 20000 || !readable(a, n * 12)) return 0; for (int i = 0; i < n; i++) if (*(int*)(a + i * 12) == pid) return 1; return 0; }
/* contracts per NHL club, counted once per game day: normal deals (kind 2) of players owned by the club; an 18-19 year-old back in junior slides */
static int g_wv_cday = -1, g_wv_cn; static struct { unsigned char* club; int n; float farm[3][2]; } g_wv_cc[40];   /* farm: his best two healthy men per position in the minors. The roster list at club+0xAC holds only the men who are up, so until v1.46 a club never saw that it had somebody as good at home */
static double wv_val(unsigned char* P, unsigned char* pd);
/* a deal with a month or less to go does not count, as in the engine's own counter (0x743530): on June 30 clubs looked full with 45 deals of which 20 ended that night */
static int wv_ending(const unsigned char* c) { unsigned char* t = VA(0xFDA046); return (*(unsigned short*)(c + 0xD7) - *(unsigned short*)(t + 2)) * 365 + *(unsigned short*)(c + 0xD5) - *(unsigned short*)t <= 31; }
static int wv_contracts(unsigned char* club) {
    if (g_wv_cday != g_day_seq) { g_wv_cday = g_day_seq; g_wv_cn = 0; int m = nhl_clubs(); for (int i = 0; i < m && i < 40; i++) { memset(&g_wv_cc[i], 0, sizeof g_wv_cc[i]); g_wv_cc[i].club = g_nhl[i]; g_wv_cn++; }
        int cap_, flo_, mn = 0, elc_; if (g_season_year > 1900) fin_schedule(g_season_year < 2026 ? 2026 : g_season_year, &cap_, &flo_, &mn, &elc_); int n = 0; unsigned char** v = tbl_vec(9, &n); if (v) for (int i = 0; i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x80) || P[0x77] != 0xB) continue; unsigned char* o = *(unsigned char**)(P + 0x34); if (!o) continue;
            int k = 0, lent; while (k < g_wv_cn && g_wv_cc[k].club != o) k++; lent = k == g_wv_cn; unsigned char* c = main_contract(P); if (lent) { if (!c || *(int*)(c + 4) == *(int*)(o + 8)) continue; for (k = 0; k < g_wv_cn && *(int*)(g_wv_cc[k].club + 8) != *(int*)(c + 4); ) k++; if (k == g_wv_cn) continue; }   /* lent out: he belongs to the other club for the time, the contract is still ours and counts (Dallas, October 2034: 51, and 52 when its goalie came back) */ if (!c || (c[0xDA] & 0x3F) != 2 || wv_ending(c) || (mn > 0 && ((int (__fastcall*)(void*))VA(0x982FC0))(c) < mn * 0.6)) continue;   /* an unsigned pick at camp keeps the small deal of his junior club: about nine a club in September, as in market.inc */
            if (person_age(P) <= 19 && (lent || *(unsigned char**)(P + 0x38) != o)) continue; g_wv_cc[k].n++; if (lent) continue;
            unsigned char* pd = *(unsigned char**)(P + 0x24); if (*(unsigned char**)(P + 0x38) == o || person_age(P) < 20 || !pd || !readable(pd, 0x60) || wv_on_ir(*(int*)(P + 8))) continue; int g = ro_group(pd); float x = (float)wv_val(P, pd), *q = g_wv_cc[k].farm[g]; if (x > q[0]) { q[1] = q[0]; q[0] = x; } else if (x > q[1]) q[1] = x; } }
    for (int k = 0; k < g_wv_cn; k++) if (g_wv_cc[k].club == club) return g_wv_cc[k].n; return 0; }
/* cap room left after his hit; same sum as the engine's claim test (0x6CC5EC..0x6CC620): cap - payroll - one minimum salary */
static int wv_room(unsigned char* club, int mn, int cap_fb) {
    typedef void* (__fastcall *rules_fn)(void*, void*, void*, int); typedef int (__fastcall *cap_fn)(void*, void*, int, int, int); typedef int (__fastcall *pay_fn)(void*);
    void* fm = *(void**)VA(0xFA2538); void* tm = *(void**)VA(0xFA25A4); if (!fm || !tm) return -1;
    typedef unsigned char* (__fastcall *gf_fn)(void*, void*, void*); unsigned char* fin = ((gf_fn)VA(0x6E4500))(fm, 0, club); if (!fin || !readable(fin, 0x40)) return -1;
    void* ru = ((rules_fn)VA(0x7B83F0))(tm, 0, club, 1); int cap = ru ? ((cap_fn)VA(0xB47490))(ru, 0, 0, 1, 0) : 0; if (cap < 20000000) cap = cap_fb;
    return cap - ((pay_fn)VA(0x427070))(fin) - mn; }
/* what a club can see of a player, in ability points: ability + this season's production; age catches up with veterans */
static double wv_val(unsigned char* P, unsigned char* pd) { double v = *(short*)(pd + 12) + (prod_mult_x1000(P) / 1000.0 - 1.0) * 20.0; int a = person_age(P); if (a >= 34) v -= (a - 33) * 1.0; return v; }
static void wv_sort(double* v, int n) { for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) if (v[b] > v[a]) { double t = v[a]; v[a] = v[b]; v[b] = t; } }
enum { WV_NEED, WV_WORTH, WV_CAP, WV_CONTR, WV_ROOM, WV_OUT, WV_PASS, WV_CLAIM, WV_N };
/* Would this GM really spend a roster spot on him? Beating the thirteenth forward is not enough: of 75 players on waivers in autumn 2026 twelve were taken, nearly all by one club.
   A better player, a hole in the lineup, an open spot and youth make it likely; age makes it unlikely; a cautious GM passes more often. The answer stays the same for a month. */
static double wv_appetite(double v, double over, int g, int age, int room_up, int shrt, int bodies, double risk) {
    double q = (v - (g_nhl_lvl - 32)) / 25.0, o = over * 0.012; if (q < 0) q = 0; if (o < 0) o = 0; if (o > 0.10) o = 0.10; double p = 0.03 + 0.7 * q * q + 1.4 * o + (shrt ? 0.14 : 0) + (bodies <= 21 ? 0.055 : 0) + (age <= 24 && room_up >= 10 ? 0.085 : 0);
    p *= age >= 34 ? 0.25 : age >= 31 ? 0.5 : age >= 29 ? 0.8 : 1; if (g == 0 && !shrt) p *= 0.7; p *= 0.6 + 0.8 * risk; return p > 0.9 ? 0.9 : p; }
double fr_wire(unsigned char* P, unsigned char* club);   /* friends.inc: a close friend there puts in a word */
static double g_wv_p; static int g_wv_look = 40;   /* [waivers] look: chance in 1000 of one club, 0 = off */ static int g_wv_app = 100;   /* the last answer; [waivers] appetite_pct */
static int g_wv_dry;   /* waivercut.inc: only ask, file nothing */
static int wv_decide(void* dm, unsigned char* P, unsigned char* pd, unsigned char* c, unsigned char* club, double bar) {
    static const int LAST[3] = { 2, 7, 13 }, CORE[3] = { 1, 4, 9 };   /* goalie, defence, forward: last man carried; a top-9 / top-4 / starter job */
    if (!readable(club, 0x258) || !readable(club, 0xAC + 75 * 4) || ((wv_count_fn)VA(0x6CCDE0))(dm, 0, club) >= 1) return WV_OUT;
    plan_t* pl = club_plan(club); if (!pl) return WV_OUT; double win = pl->window; int pid = *(int*)(P + 8), cid = *(int*)(club + 8), g = ro_group(pd), age = person_age(P);
    /* his club's staff know their own players; an outsider is judged through the eye of the front office (same fixed misread as in trades) */
    double ea = eye_err(cid, pid, g_season_year) * (1.5 + 7.5 * pow(1.0 - pl->eye_a, 1.3)) * g_eye_pct / 100.0, ep = eye_err(cid, pid, 7 + g_season_year) * (3.0 + 13.0 * pow(1.0 - pl->eye_p, 1.2)) * g_eye_pct / 100.0;
    double v = wv_val(P, pd) + ea + sns_w(1.0, 2.5) * style_player(club, P, 0), own[75]; int n = 0, slots = 0, bodies = 0;
    for (int r = 0; r < 75; r++) { unsigned char* Q = *(unsigned char**)(club + 0xAC + r * 4); if (!Q || !readable(Q, 0x80)) continue; slots++; if (Q == P || Q[0x77] != 0xB) continue; int farm = *(unsigned char**)(Q + 0x38) != club;
        if (farm && (*(unsigned char**)(Q + 0x34) != club || person_age(Q) < 20)) continue;
        unsigned char* qd = *(unsigned char**)(Q + 0x24); if (!qd || !readable(qd, 0x60) || wv_on_ir(*(int*)(Q + 8))) continue; if (!farm) bodies++; if (ro_group(qd) == g) own[n++] = wv_val(Q, qd) - (farm ? 1.5 : 0); }   /* a club calls up its own man before it claims a stranger who is no better */
    int nc = wv_contracts(club); for (int z = 0; z < g_wv_cn; z++) if (g_wv_cc[z].club == club) for (int h = 0; h < 2; h++) if (g_wv_cc[z].farm[g][h] > 0 && n < 73) own[n++] = g_wv_cc[z].farm[g][h] - 1.5;
    if (slots >= 72 || bodies < 10) return WV_ROOM; wv_sort(own, n); if (!n) return WV_OUT;
    int vet = win < -0.25 && age >= 27 && g, k = LAST[g] - (vet ? 1 : 0); double worst = n >= k ? own[k - 1] : own[n - 1] - 3.0;       /* short of healthy bodies there: a stopgap will do */
    double core = own[(n > CORE[g] ? CORE[g] : n) - 1], need = bar - (pl->risk - 0.5) * 1.5 + ((hash3(pid, cid, g_day_seq) & 255) / 255.0 - 0.5) * 2.0;
    int camp = g_doy >= 250 && g_doy < 281, full = !camp && bodies >= 23; if (full) need += 1.5; if (need < 0.5) need = 0.5;
    int S = g_season_year < 2026 ? 2026 : g_season_year, cap, flo, mn, elc; fin_schedule(S, &cap, &flo, &mn, &elc);
    typedef int (__fastcall *hit_fn)(void*); int hit = ((hit_fn)VA(0x982FC0))(c) - 52 * ret_weekly_off(pid, cid); if (hit < 0) hit = 0; double yl = season_left_x100(c) / 100.0;
    int cheap = hit <= mn * 1.35 || hit <= elc * 1.1, ca = *(short*)(pd + 12), pa = *(short*)(pd + 14), up = 0, look = g_wv_look > 0 && !camp && g && age <= 28 && cheap && win < 0.5 && v >= worst - 3;   /* from October on a man who is as good as the last on the roster, young and cheap finds a taker now and then: 51 men on waivers in five weeks of a test, not one taken; in the NHL about one in ten */
    if (v < worst + need) {   /* not an upgrade now: is he a young player worth waiting for? */
        double wait = win < 0 ? 4.0 + 9.0 * -win * (0.5 + pl->patience) : 4.0 - 3.0 * win; if (!look && (age > (win < -0.25 ? 24 : 23) || !cheap || pa <= ca)) return WV_NEED;
        double paj = pa + ep; if (age > (win < -0.25 ? 24 : 23) || pa <= ca || paj < core + 2.0 + (bar - g_wv_margin) || paj - ca < 12 || v < worst - wait) { if (!look) return WV_NEED; } else look = 0, up = 1; } else look = 0;
    /* the contract: a little over market is fine for one year, not with term; term for a 31+ player only at depth money */
    double worth = market_value(P, cap) * exp(ea / 36.0); if (worth < mn) worth = mn; double tol = yl <= 1.05 ? 1.30 + (win > 0.25 ? 0.15 * win : 0) : yl <= 2.05 ? 1.12 : 0.95; double lim = worth * tol; if (lim < mn * 1.3) lim = mn * 1.3;
    if (hit > lim || (age >= 31 && yl > 2.05 && hit > mn * 1.35)) return WV_WORTH;
    if (win < -0.25 && !up && age >= 30 && yl > 1.05) return WV_WORTH;             /* a rebuild takes no veteran with term */
    int room = wv_room(club, mn, cap); if (hit >= room) return WV_CAP; if (nc >= g_wv_climit) return WV_CONTR;
    g_wv_p = wv_appetite(v, up ? 0 : v - worst - need, g, age, pa - ca, n < k, bodies, pl->risk) * g_wv_app / 100.0 * fr_wire(P, club) * (1 + sns_fit(club, P, 0.35)) * (camp ? 0.6 : 1);   /* September 2026: about 250 on waivers, six taken; 22 of 250 in a test */ if (look) g_wv_p = g_wv_look / 1000.0 * (0.6 + 0.8 * pl->risk) * g_wv_app / 100.0; if (g_wv_p > 0.95) g_wv_p = 0.95;
    if (g_wv_dry) return WV_CLAIM;
    if ((hash3((unsigned)pid, (unsigned)cid, 400 + (unsigned)(g_day_seq / 30)) % 10000) >= (unsigned)(g_wv_p * 10000)) return WV_PASS;
    ((wv_add_fn)VA(0x6CBE40))(dm, 0, P, club); g_wv_claims++; sns_note("claims", club, P);
    if (g_log && g_wv_nlog++ < 600) fprintf(g_log, "WCLAIM pid=%d club=%d why=%s%s grp=%c age=%d value=%.1f worst=%.1f need=%.1f ca=%d pa=%d hit=%.2fM worth=%.2fM years=%.1f room=%.2fM contracts=%d roster=%d window=%.2f y=%d d=%d\n",
        pid, cid, look ? "a look" : up ? "upside" : win > 0.25 ? "contender-depth" : "upgrade", n < k ? "+short" : full ? "+full" : "", "GDF"[g], age, v, worst, need, ca, pa, hit / 1e6, worth / 1e6, yl, room / 1e6, nc, bodies, win, *(unsigned short*)(VA(0xFDA046) + 2), *(unsigned short*)VA(0xFDA046));
    return WV_CLAIM; }
/* a claimed player gets a real look: his new club does not waive or demote him for three weeks (used by the keep test, clauses.inc) */
static struct { int pid, day; } g_wv_hold[64]; static unsigned g_wv_holdn;
static double wv_bar(int pid) { double bar = g_wv_margin; if (g_wv_pct > 0 && g_wv_placed > 30) { double a = (100.0 * g_wv_taken / g_wv_placed - g_wv_pct) * 0.25; bar += a > 6 ? 6 : a < -1.5 ? -1.5 : a; } for (int h = 0; h < g_wv_nh; h++) if (g_wv_hist[h].pid == pid) bar += 3.0 * g_wv_hist[h].n; return bar; }
int wv_held(int pid);
#include "waivercut.inc"
void wv_reset(void) { memset(g_wv_hold, 0, sizeof g_wv_hold); g_wv_nh = 0; wc_reset(); }
int wv_held(int pid) { if (wc_held(pid)) return 1; for (int i = 0; i < 64; i++) if (g_wv_hold[i].pid == pid && pid > 0 && g_day_seq >= g_wv_hold[i].day && g_day_seq - g_wv_hold[i].day < 21) return 1; return 0; }
/* call at 0x6CB6C7 inside add_waived_player: thiscall(DRAFT_MANAGER; person) ret 4, result unused */
static void __fastcall wv_check_wrap(void* dm, void* edx, unsigned char* P) {
    wv_check_fn orig = (wv_check_fn)VA(0x6CC0F0); unsigned char *own, *pd, *c = 0;
    if (!g_wv_on || !dm || !P || g_season_year < 1900 || !readable(P, 0x80) || P[0x77] != 0xB || !(own = *(unsigned char**)(P + 0x34)) || !club_is_nhl(own) || !(pd = *(unsigned char**)(P + 0x24)) || !readable(pd, 0x60) || !(c = main_contract(P))) { orig(dm, edx, P); return; }
    { void wire_front(unsigned char*, unsigned char*); wire_front(P, own); } g_wv_active = 1; orig(dm, edx, P); g_wv_active = 0;              /* human clubs (auto-claim settings) and whatever else the engine does */
    if (g_wv_season != g_season_year || g_day_seq < g_wv_day) { g_wv_season = g_season_year; g_wv_placed = g_wv_taken = g_wv_claims = g_wv_nlog = g_wv_plog = g_wv_nh = 0; } g_wv_day = g_day_seq;
    int pid = *(int*)(P + 8), why[WV_N] = {0}; g_wv_placed++; wc_placed(); if (wv_on_ir(pid) && !club_run_by_human(own, 1)) return;   /* a person's injured man is offered like any other (BUGS 48): he cleared for certain. The clubs' own never get here */
    double bar = g_wv_margin; if (g_wv_pct > 0 && g_wv_placed > 30) { double a = (100.0 * g_wv_taken / g_wv_placed - g_wv_pct) * 0.25; bar += a > 6 ? 6 : a < -1.5 ? -1.5 : a; }
    int h = 0; while (h < g_wv_nh && g_wv_hist[h].pid != pid) h++; if (h < g_wv_nh) bar += 3.0 * g_wv_hist[h].n;      /* claimed and waived again: the league has seen enough */
    int m = nhl_clubs(); unsigned char* L[40]; if (m > 40) m = 40; memcpy(L, g_nhl, sizeof L);
    for (int i = 0; i < m; i++) { if (!L[i] || L[i] == own || club_human(L[i])) continue; why[wv_decide(dm, P, pd, c, L[i], bar)]++; }
    if (why[WV_CLAIM]) { g_wv_taken++; g_wv_hold[g_wv_holdn & 63].pid = pid; g_wv_hold[g_wv_holdn++ & 63].day = g_day_seq; if (h < g_wv_nh) g_wv_hist[h].n++; else if (g_wv_nh < 256) { g_wv_hist[g_wv_nh].pid = pid; g_wv_hist[g_wv_nh++].n = 1; } }
    if (g_log && g_wv_plog++ < 1200) fprintf(g_log, "WPLACE pid=%d from=%d age=%d ca=%d bar=%.1f claims=%d | no: need=%d contract=%d cap=%d limit50=%d space=%d other=%d pass=%d y=%d d=%d\n", pid, *(int*)(own + 8), person_age(P), *(short*)(pd + 12), bar, why[WV_CLAIM], why[WV_NEED], why[WV_WORTH], why[WV_CAP], why[WV_CONTR], why[WV_ROOM], why[WV_OUT], why[WV_PASS], *(unsigned short*)(VA(0xFDA046) + 2), *(unsigned short*)VA(0xFDA046));
    if (g_log && g_wv_placed % 50 == 0) fprintf(g_log, "WCLAIMSTAT season=%d placed=%d claimed=%d claims=%d\n", g_wv_season, g_wv_placed, g_wv_taken, g_wv_claims); }
/* the two buttons with which a person puts a man on waivers (0x5BCC87, 0x633799): not from injured reserve, as in the NHL; he is told why. In front of the no-move test of realclauses.inc. [waivers] ir_refuse=1 */
static void* g_wv_btn[2];
static int wv_ir_stop(unsigned char* P) { unsigned char* own; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || !(own = *(unsigned char**)(P + 0x34)) || !readable(own, 0x258) || !club_is_nhl(own) || !wv_on_ir(*(int*)(P + 8))) return 0;
    char nm[48], b[240]; name_ascii(P, nm, sizeof nm); snprintf(b, sizeof b, "%s is on injured reserve and cannot be put on waivers. He has to come off the list first.", nm); send_insider("League Office", b); if (g_log) fprintf(g_log, "WVIRSTOP pid=%d\n", *(int*)(P + 8)); return 1; }
typedef char (__stdcall *wv_put_fn)(void*, int, int);
__attribute__((force_align_arg_pointer)) static char __stdcall wv_put0(unsigned char* P, int a, int b) { return wv_ir_stop(P) ? 0 : ((wv_put_fn)g_wv_btn[0])(P, a, b); }
__attribute__((force_align_arg_pointer)) static char __stdcall wv_put1(unsigned char* P, int a, int b) { return wv_ir_stop(P) ? 0 : ((wv_put_fn)g_wv_btn[1])(P, a, b); }
static int qo_callfront(unsigned va, void* to, void** was, const char* what);   /* qol.inc */
static void waivers_install(void) {
    if (!g_ini[0] || !(g_wv_on = GetPrivateProfileIntA("waivers", "smart", 1, g_ini))) { g_wv_on = 0; logf_("waiver claims: stock"); return; }
    g_wv_app = GetPrivateProfileIntA("waivers", "appetite_pct", 100, g_ini); if (g_wv_app < 0 || g_wv_app > 500) g_wv_app = 100; waivercut_install(); g_wv_look = GetPrivateProfileIntA("waivers", "look", 40, g_ini); g_wv_margin = GetPrivateProfileIntA("waivers", "margin", 5, g_ini); g_wv_pct = GetPrivateProfileIntA("waivers", "claim_pct", 0, g_ini); g_wv_climit = GetPrivateProfileIntA("waivers", "contract_limit", 50, g_ini);
    if (g_wv_margin < 0 || g_wv_margin > 30) g_wv_margin = 5; if (g_wv_pct < 0 || g_wv_pct > 100) g_wv_pct = 0;   /* 0 = no steering: only the clubs' own judgement */ if (g_wv_climit < 30) g_wv_climit = 50;
    /* the skip goes in first: without it the wrapper must not run, or clubs would claim by both rules */
    if (!patch_call((unsigned char*)g_exe_base, 0x2CC296, 0x2CCDE0, (void*)wv_count_wrap, "waiver claims: NHL AI clubs leave the engine loop (0x6CC296)")) { g_wv_on = 0; return; }
    if (!patch_call((unsigned char*)g_exe_base, 0x2CB6C7, 0x2CC0F0, (void*)wv_check_wrap, "waiver claims by club need, contract, cap and window (0x6CB6C7)")) g_wv_on = 0;
    if (GetPrivateProfileIntA("waivers", "ir_refuse", 1, g_ini)) { int k = qo_callfront(0x5BCC87, (void*)wv_put0, &g_wv_btn[0], "waivers: button 0x5BCC87") + qo_callfront(0x633799, (void*)wv_put1, &g_wv_btn[1], "waivers: button 0x633799"); logf_("no waivers from injured reserve: %d of 2 buttons", k); } }

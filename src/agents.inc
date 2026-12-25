/* Player agents with personalities (out/AGENTS_MAP.md). The stock game only knows "his agent" as a word in news texts; there is no such person and nothing depends on him.
   Here every player has one of 63 invented agents of 28 invented agencies. Who that is follows from the player's id, nation and level (stars gather at a few big agencies) and is kept
   in the save's side file; about three players in a hundred change agent in a year, more of them when they are still without a club after the summer.
   An agent has seven traits, 0..9: money, term, fit, patience, toughness, talks to the media, open to offer sheets. A trait is always read against the average of the agents of comparable
   players, so on the whole nobody asks for more, signs less or gets more clauses than without this file.
   Relations live between an agent and a club, and between him and its GM (they go along when the GM changes clubs). They move when a contract is signed, when an offer is far below
   his price and when a club walks away from talks, and fade by half in about two years. How strongly depends on the GM's man management.
   Effects: the ask (engine's demand 0x984030 for every league, and both sides of the NHL contract model), at most +-8%; everything else through ag_c / ag_rel at the places listed in the map.
   [agents] enabled=1 ui=1 news=1 messages=1 log=1 */
static int g_ag_on, g_ag_ui = 1, g_ag_news = 1, g_ag_msg = 1, g_ag_log = 1;
/* begin ag_math (no game memory below, tested by bench/agents) */
#define AG_AN 28
#define AG_N 63
#define AG_RN 7      /* 0 North America, 1 Sweden, 2 Finland, 3 Russia and neighbours, 4 Czechia / Slovakia, 5 Germany / Switzerland / Austria, 6 rest */
#define AG_BN 16
typedef struct { const char* name; unsigned char region, size, star; } ag_agency_t;
typedef struct { const char* name; unsigned char agency; char t[8]; } ag_agent_t;
static const ag_agency_t AG_A[AG_AN] = {
    { "Lockridge Hockey Group", 0, 10, 9 }, { "Ashdown & Vickery", 0, 9, 8 }, { "Pemberwick Sports", 0, 8, 8 }, { "Harrowgate Athletes", 0, 7, 6 }, { "Talbourne Hockey", 0, 6, 5 }, { "Vermeuil Saint-Lys", 0, 5, 5 },
    { "Redfern Creek Sports", 0, 5, 3 }, { "Wexcombe Management", 0, 5, 3 }, { "Dunmarrow Hockey", 0, 4, 2 }, { "Kettlewell Player Services", 0, 4, 1 }, { "Prairie Crossing Sports", 0, 4, 2 }, { "Stonehurst Hockey", 0, 4, 1 },
    { "Norrvik Hockey", 1, 8, 6 }, { "Hagdala Sport", 1, 5, 3 }, { "Almviken Agency", 1, 4, 1 }, { "Koskenlahti Sports", 2, 7, 5 }, { "Harjuvaara Hockey", 2, 4, 2 },
    { "Zarechny Sport", 3, 7, 6 }, { "Belogorsk Hockey", 3, 5, 3 }, { "Severny Bereg", 3, 4, 1 }, { "Vltavan Hockey", 4, 6, 5 }, { "Havrankov Sport", 4, 4, 2 }, { "Tatrin Players", 4, 3, 2 },
    { "Rheintal Hockey", 5, 6, 4 }, { "Berghofen Sport", 5, 4, 2 }, { "Baltivia Players", 6, 5, 3 }, { "Nordsund Sport", 6, 4, 2 }, { "Continental Ice Agency", 6, 3, 1 } };
/* money, term, fit, patience, toughness, media, offer sheets */
static const ag_agent_t AG_G[AG_N] = {
    { "Graham Tolliver", 0, "7538634" }, { "Miles Brannigan", 0, "5673422" }, { "Russell Thackeray", 0, "8429857" }, { "Corwin Bexley", 0, "4764313" },
    { "Anton Ashdown", 1, "6646545" }, { "Leland Vickery", 1, "8317766" }, { "Dorian Halsted", 1, "3582231" }, { "Preston Garrity", 1, "5754353" },
    { "Everett Pemberwick", 2, "7628743" }, { "Nolan Strickland", 2, "4485312" }, { "Quentin Marlowe", 2, "6555686" },
    { "Desmond Harrowgate", 3, "5474434" }, { "Clayton Rusk", 3, "7336865" }, { "Trevor Winslade", 3, "3662322" },
    { "Alistair Talbourne", 4, "4655443" }, { "Wendell Arkwright", 4, "6447554" },
    { "Etienne Vermeuil", 5, "6365676" }, { "Luc Saint-Lys", 5, "3573242" },
    { "Garrett Redfern", 6, "5553434" }, { "Hollis Ferncastle", 6, "3742221" }, { "Simon Wexcombe", 7, "4456343" }, { "Byron Tillard", 7, "6533565" },
    { "Angus Dunmarrow", 8, "3664232" }, { "Curtis Applegarth", 8, "5344455" }, { "Reuben Kettlewell", 9, "2752112" }, { "Morris Eddington", 9, "4473333" },
    { "Dale Stubblefield", 10, "4634324" }, { "Kelvin Roake", 10, "5445543" }, { "Warren Stonehurst", 11, "3562322" }, { "Barnaby Locksley", 11, "5445464" },
    { "Lennart Norrvik", 12, "4474322" }, { "Gustaf Ekelid", 12, "6547644" }, { "Torbjorn Almqvist-Rask", 12, "5655433" }, { "Henrik Hagdal", 13, "4563322" }, { "Rikard Stenlund", 13, "6436554" }, { "Mats Almviken", 14, "3653221" }, { "Pontus Hedelin", 14, "4445443" },
    { "Jarmo Koskenlahti", 15, "4576322" }, { "Teppo Vuorenkari", 15, "6457655" }, { "Ilkka Harjuvaara", 16, "3663211" }, { "Petri Salomaki", 16, "5444444" },
    { "Arkady Zarechny", 17, "8247856" }, { "Leonid Vetoshkin", 17, "5565533" }, { "Rodion Belogorsky", 18, "6436664" }, { "Gennady Sotnik", 18, "4554423" }, { "Fyodor Lukashin", 19, "4663322" }, { "Matvei Orlenko", 19, "6335555" },
    { "Zbynek Vltavsky", 20, "5556443" }, { "Radovan Kostelnik", 20, "7427655" }, { "Milos Havrankov", 21, "4464322" }, { "Bohdan Trnovec", 21, "5445544" }, { "Lubos Tatrin", 22, "4553333" }, { "Kamil Hrabusa", 22, "5444443" },
    { "Dieter Rheintaler", 23, "5565322" }, { "Beat Oberwyler", 23, "6456444" }, { "Klaus Berghofen", 24, "4654322" }, { "Reto Zurmatten", 24, "4463332" },
    { "Janis Baltivs", 25, "5545443" }, { "Aigars Vimbens", 25, "6436554" }, { "Torstein Nordsund", 26, "4564322" }, { "Kasper Vestergren", 26, "5445433" }, { "Marcel Duvernay", 27, "4553343" }, { "Stefano Brughetti", 27, "5444454" } };
static float g_ag_cum[AG_RN][AG_BN][AG_N], g_ag_mean[AG_RN][AG_BN][AG_TN];
static double ag_trait(int a, int t) { return (AG_G[a].t[t] - '0' - 4.5) / 4.5; }
static int ag_bin(double lvl) { int b = (int)((lvl - 56.0) / 8.0); return b < 0 ? 0 : b >= AG_BN ? AG_BN - 1 : b; }
/* how likely a player from region r and of this level is with agency k */
static double ag_weight(int k, int r, double lvl) { const ag_agency_t* A = &AG_A[k]; double w = A->size * exp((A->star - 4.5) / 4.5 * (lvl - 122.0) / 29.0);
    return A->region == r ? w : A->region == 0 ? w * 0.03 * A->star : r == 0 ? w * 0.01 : w * (r == 6 ? 0.25 : 0.05); }
static void ag_tables(void) { int per[AG_AN] = { 0 }; for (int a = 0; a < AG_N; a++) per[AG_G[a].agency]++;
    for (int r = 0; r < AG_RN; r++) for (int b = 0; b < AG_BN; b++) { double s = 0, m[AG_TN] = { 0 }; for (int a = 0; a < AG_N; a++) { double w = ag_weight(AG_G[a].agency, r, 60.0 + 8.0 * b) / per[AG_G[a].agency]; s += w; for (int t = 0; t < AG_TN; t++) m[t] += w * ag_trait(a, t); g_ag_cum[r][b][a] = (float)s; }
        for (int a = 0; a < AG_N; a++) g_ag_cum[r][b][a] = (float)(g_ag_cum[r][b][a] / s); for (int t = 0; t < AG_TN; t++) g_ag_mean[r][b][t] = (float)(m[t] / s); } }
static int ag_pick(int r, int b, double u) { const float* c = g_ag_cum[r][b]; int a = 0; while (a < AG_N - 1 && u >= c[a]) a++; return a; }
/* relations count against the usual level (mean), so good dealings of the whole league are no discount for everybody */
static double ag_ask_math(double money, double tough, double rel) { double x = 0.045 * money + 0.015 * tough - 0.035 * (rel > 60 ? 60 : rel < -60 ? -60 : rel) / 60.0; return 1.0 + (x > 0.08 ? 0.08 : x < -0.08 ? -0.08 : x); }
/* a step on the -100..100 scale: the further out, the smaller the same step. touch = the GM's way with people, -1..1 */
static double ag_step(double v, double d, double touch) { d *= d > 0 ? 1 + 0.35 * touch : 1 - 0.35 * touch; if ((v > 0) == (d > 0)) d *= 1 - fabs(v) / 100.0; v += d; return v > 100 ? 100 : v < -100 ? -100 : v; }
/* end ag_math */
/* ---- who represents whom ---- */
#define AG_PID 262144
#define AG_REL 131072
typedef struct { int key; short val; unsigned char agent, used; } ag_rel_t;      /* key: club id, or 0x40000000 | person id of a GM; val in hundredths */
typedef struct { int pid, cid, day, aav, years, seen; double ratio; unsigned char leak, pad[3]; } ag_hum_t;   /* offers of human clubs that are on the table */
static unsigned char g_ag_of[AG_PID], g_ag_by[AG_PID];                          /* agent + 1; the client's year of birth, so that a new person with an old number gets his own agent */
static ag_rel_t g_ag_rel[AG_REL]; static int g_ag_rn; static double g_ag_usual[2]; static ag_hum_t g_ag_h[64]; static int g_ag_hn, g_ag_msgday = -1000, g_ag_month = -1;
static int g_ag_gen = -1; static struct { unsigned judged, low, rich, sign, broken, moved, calm, msg; double ask, askn; } g_ag_s;
static void ag_load(void);
static void ag_sync(void) { if (g_ag_gen != g_sf_gen) { g_ag_gen = g_sf_gen; ag_load(); } }
static int ag_region(unsigned char* P) { switch (nation_uid(*(void**)(P + 0x1C))) { case 46: case 216: return 0; case 200: return 1; case 79: return 2; case 171: case 28: case 112: case 220: return 3; case 61: case 185: return 4; case 85: case 201: case 22: return 5; } return 6; }
static int ag_level(unsigned char* P) { unsigned char* pd = *(unsigned char**)(P + 0x24); int ca = *(short*)(pd + 12), pa = *(short*)(pd + 14); return ag_bin((ca + (pa > ca ? pa : ca)) / 2.0); }
static int ag_client(unsigned char* P) { if (!P || (unsigned)(uintptr_t)P < 0x10000 || !readable(P, 0x80) || P[0x77] != 0xB) return -1; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x20)) return -1; int pid = *(int*)(P + 8); return pid >= 0 && pid < AG_PID ? pid : -1; }
/* his agent, 0 .. AG_N - 1, or -1 */
static int ag_of(unsigned char* P) { if (!g_ag_on) return -1; int pid = ag_client(P); if (pid < 0) return -1; ag_sync(); unsigned char by = (unsigned char)(*(unsigned short*)(P + 0x52) - 1900);
    if (g_ag_of[pid] && g_ag_of[pid] <= AG_N && g_ag_by[pid] == by) return g_ag_of[pid] - 1;
    int a = ag_pick(ag_region(P), ag_level(P), (hash3((unsigned)pid, by, 9103) & 0xFFFF) / 65536.0); g_ag_of[pid] = (unsigned char)(a + 1); g_ag_by[pid] = by; return a; }
double ag_c(unsigned char* P, int t) { int a = ag_of(P); if (a < 0 || t < 0 || t >= AG_TN) return 0; double x = ag_trait(a, t) - g_ag_mean[ag_region(P)][ag_level(P)][t]; return x > 1 ? 1 : x < -1 ? -1 : x; }
const char* ag_who(unsigned char* P) { static char b[64]; int a = ag_of(P); if (a < 0) return "Player Agent"; snprintf(b, sizeof b, "%s (Player Agent)", AG_G[a].name); return b; }
/* ---- relations ---- */
static ag_rel_t* ag_slot(int agent, int key, int make) { unsigned h = hash3((unsigned)key, (unsigned)agent, 411) & (AG_REL - 1); ag_rel_t* w = 0; for (int i = 0; i < 64; i++, h = (h + 1) & (AG_REL - 1)) { ag_rel_t* r = &g_ag_rel[h]; if (r->used && r->key == key && r->agent == agent) return r; if (r->used) { if (!w || abs(r->val) < abs(w->val)) w = r; continue; }
        if (!make) return 0; if (w && g_ag_rn > AG_REL * 3 / 4) break; r->used = 1; r->key = key; r->agent = (unsigned char)agent; r->val = 0; g_ag_rn++; return r; }
    if (!make || !w) return 0; w->key = key; w->agent = (unsigned char)agent; w->val = 0; return w; }   /* full: the relation that means the least makes room */
static int ag_gm(unsigned char* club) { unsigned char* g = club && readable(club, 0xA0) ? *(unsigned char**)(club + 0x9C) : 0; return g && readable(g, 0x80) ? 0x40000000 | *(int*)(g + 8) : 0; }
/* -1 .. 1: how a GM deals with people (man management and patience, both 0..100 in his record) */
static double ag_touch(unsigned char* club) { unsigned char* g = club && readable(club, 0xA0) ? *(unsigned char**)(club + 0x9C) : 0; int m = npd_attr(g, 9), p = npd_attr(g, 11); if (m < 0 || p < 0) return 0; double x = (0.7 * m + 0.3 * p - 60.0) / 35.0; return x > 1 ? 1 : x < -1 ? -1 : x; }
static double ag_raw(int agent, unsigned char* club) { int gk = ag_gm(club); ag_rel_t *c = ag_slot(agent, *(int*)(club + 8), 0), *g = gk ? ag_slot(agent, gk, 0) : 0; return ((c ? c->val : 0) + (g ? g->val : 0)) / 200.0; }
double ag_rel(unsigned char* P, unsigned char* club) { int a = ag_of(P); if (a < 0 || !club || !readable(club, 0x258)) return 0; double v = ag_raw(a, club) - g_ag_usual[club_is_nhl(club) != 0]; return v > 100 ? 100 : v < -100 ? -100 : v; }
static void ag_move(int agent, unsigned char* club, double d) { double t = ag_touch(club); int k[2] = { *(int*)(club + 8), ag_gm(club) }; for (int i = 0; i < 2; i++) { ag_rel_t* r = k[i] || !i ? ag_slot(agent, k[i], 1) : 0; if (r) r->val = (short)(ag_step(r->val / 100.0, d, t) * 100.0); } }
double ag_ask(unsigned char* P, unsigned char* club) { int a = ag_of(P); if (a < 0) return 1.0; double x = ag_ask_math(ag_c(P, AG_MONEY), ag_c(P, AG_TOUGH), ag_rel(P, club)); { double eg_ask(unsigned char*); x *= eg_ask(club); } g_ag_s.ask += x; g_ag_s.askn++; return x; }
/* ---- the engine's demand, 0x984030(contract; person, club, ..., job, ...): what he asks of this club, for people and computer clubs, every league. Only the money of a normal
   contract moves; entry-level pay keeps its scale, and the league's own minimum and maximum hold (the same two calls the engine makes at the end of this function). ---- */
typedef int (__fastcall *ag_dem_fn)(unsigned char*, void*, unsigned char*, unsigned char*, int, int, int, int, int, int, int); static ag_dem_fn g_ag_dem;
/* a human NHL club: the engine's demand came out at 1.2 to 1.5 times what the model says for good players (13.6M for a man worth 10.7M) and far under it for others, while the answer to an offer already counts the market price (fm_lift).
   Now he names that price for the years he wants. [free_agency] human_ask=1. Not for entry-level deals, and not when he says he will not sign (30M and more) */
static int g_ag_hask = 1; static double fm_ask_math(double share, int age, int years, int own, int days, int role, double u, double mnp);
static double ag_market(unsigned char* P, unsigned char* club, unsigned char* c, int i0) { if (!g_ag_hask || !g_cm_on || !club_is_nhl(club) || !club_run_by_human(club, *(unsigned char**)(P + 0x34) == club ? 0 : 1) || !*(void**)(P + 0x24)) return 1; int own = *(unsigned char**)(P + 0x34) == club, S = g_season_year + (i0 > 1), cap, flo, mn, elc, y = *(unsigned short*)(c + 0xD7) - S; fin_schedule(S < 2026 ? 2026 : S, &cap, &flo, &mn, &elc); if (y < 1) y = 1; if (y > 7) y = 7;
    double a = office_offer_aav(P, club, c); if (a <= 0 || a > cap * 0.25) return 1; int d = cm_days(); double w = fm_ask_math(cm_value_share(P), person_age(P), y, own, own ? 330 : d, c[0xFB], cm_u(*(int*)(P + 8), lk(), 733), 100.0 * mn / cap), e = 0.20 * eye_err(*(int*)(P + 8), lk(), 211); w *= exp(e > 0.16 ? 0.16 : e < -0.16 ? -0.16 : e); if (!own) w *= cm_scarce(P, d); double m = w / 100 * cap; if (m < mn) m = mn; m /= a; m = m < 0.5 ? 0.5 : m > 2 ? 2 : m;
    static int nl; if (g_log && nl++ < 300) fprintf(g_log, "HUMASK pid=%d club=%d age=%d years=%d engine=%.2fM market=%.2fM\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), y, a / 1e6, a * m / 1e6); return m; }
int rt_fair(unsigned char* P, unsigned char* club, unsigned char* c, int r);
static int __fastcall ag_demand(unsigned char* c, void* edx, unsigned char* P, unsigned char* club, int tid, int status, int job, int a6, int a7, int a8, int a9) {
    int r = g_ag_dem(c, edx, P, club, tid, status, job, a6, a7, a8, a9); kc_demand(r); { int h_ = rt_fair(P, club, c, r); if (h_ > 0) { kc_demand(h_); return h_; } }   /* roots.inc */ if (!g_ag_on || (job & 0xFF) != 0xB || !c || (c[0xDA] & 0x3F) != 2 || ag_client(P) < 0) return r; if (!club) club = *(unsigned char**)(P + 0x34); if (!club || !readable(club, 0x258)) return r;
    int i0 = office_new_from(P, club, c), w = *(int*)(c + 0x10 + 4 * (i0 > 1 ? i0 : 0)); if (w <= 400 || w > 576000) return r;   /* 20,000 a year: junior and pocket-money deals */
    int age = person_age(P); if (club_is_nhl(club) && age <= 24) { int cap, flo, mn, elc; fin_schedule(g_season_year < 2026 ? 2026 : g_season_year, &cap, &flo, &mn, &elc); if (w * 52.0 <= elc * 1.08 + 100000 && hf_demand(P, club, c, office_offer_aav(P, club, c)) <= 0) return r; }
    if (r >= (g_season_year >= 2031 ? 100000000 : 30000000)) return r; double hk = hf_demand(P, club, c, office_offer_aav(P, club, c)), k = hk > 0 ? hk : ag_ask(P, club) * ag_market(P, club, c, i0), lo = 0, hi = 0; typedef unsigned* (__fastcall *win_fn)(void*, void*, void*, int); typedef int (__fastcall *mn_fn)(void*, void*, void*, void*); typedef int (__fastcall *mx_fn)(void*, void*, void*, void*, int);
    void* tm = *(void**)VA(0xFA25A4); void* q = tm ? ((win_fn)VA(0x7B83F0))(tm, 0, club, 1) : 0; if (q) { lo = ((mn_fn)VA(0xB48580))(q, 0, P, club) / 52.0; hi = ((mx_fn)VA(0xB48530))(q, 0, P, club, 1) / 52.0; }
    for (int i = i0 > 1 ? i0 : 0; i <= (i0 > 1 ? 10 : 11); i++) { int* x = (int*)(c + 0x10) + i; if (*x <= 0) continue; double y = *x * k; if (k < 1 && y < lo) y = *x < lo ? *x : lo; if (k > 1 && hi > 0 && y > hi) y = *x > hi ? *x : hi; *x = (int)y; }
    static int nl; if (g_log && g_ag_log && nl < 60) { nl++; fprintf(g_log, "AGASK pid=%d club=%d agent=%d x%.3f rel=%.0f %d -> %d a year\n", *(int*)(P + 8), *(int*)(club + 8), ag_of(P), k, ag_rel(P, club), w * 52, *(int*)(c + 0x10 + 4 * (i0 > 1 ? i0 : 0)) * 52); }
    if (hk > 0 && r > 0) { double y = r * k; if (hi > 0 && y > hi * 52) y = hi * 52 > r ? hi * 52 : r; if (y > 29900000 && g_season_year < 2031) y = 29900000; return (int)y; }   /* 30M and more means "he names no price" */
    return r > 0 ? (int)(r * k) : r; }
/* ---- dealings ---- */
static void ht_judged(unsigned char* P, unsigned char* club, double ratio); static int ht_hurt(unsigned char* P, unsigned char* club); static void ht_signed(unsigned char* P, unsigned char* club); static void ht_daily(void); static void ht_save(void); static void ht_load(void); static int g_ht_on;   /* honest.inc */
static ag_hum_t* ag_hum(int pid, int cid) { for (int i = 0; i < g_ag_hn; i++) if (g_ag_h[i].pid == pid && g_ag_h[i].cid == cid) return &g_ag_h[i]; return 0; }
void tk_offer(unsigned char* P, unsigned char* club, double ratio);   /* talks.inc */
void ag_judged(unsigned char* P, unsigned char* rec, double ratio) { int a = ag_of(P); if (a < 0 || !rec || !readable(rec, 0xFC) || !(ratio > 0.01 && ratio < 50)) return; unsigned char* club = club_by_index(*(int*)(rec + 4)); if (!club || !readable(club, 0x258)) return; g_ag_s.judged++; { double m = fm_ask_ratio(P, rec, club), hf = hf_ratio(P, rec, club); if (hf > 0) { int fo = hf < 0.97 && hf_formal(P, rec, club); ratio = fo ? 0.97 : hf; ag_hum_t* q = ag_hum(*(int*)(P + 8), *(int*)(club + 8)); if (q && !q->seen && !fo) { ht_judged(P, club, ratio); tk_offer(P, club, ratio); } } else { if (m > ratio) ratio = m; ag_hum_t* q = ag_hum(*(int*)(P + 8), *(int*)(club + 8)); if (q && !q->seen) tk_offer(P, club, ratio); } }   /* the NHL market price counts as well, as in fm_lift */
    int k = club_is_nhl(club) != 0; g_ag_usual[k] += 0.004 * (ag_raw(a, club) - g_ag_usual[k]); ag_hum_t* h = ag_hum(*(int*)(P + 8), *(int*)(club + 8)); if (h) { h->seen = 1; h->ratio = ratio; }
    if (ratio < 0.70) { g_ag_s.low++; ag_move(a, club, -(6.0 + 24.0 * (0.70 - ratio)) * (1 + 0.3 * ag_trait(a, AG_TOUGH))); } else if (ratio >= 1.10) { g_ag_s.rich++; ag_move(a, club, 1.5); } }
static void ag_signed(unsigned char* rec) { if (!g_ag_on || !rec || !readable(rec, 0x11C) || rec[0x10C] != 0xB) return; unsigned char *P = find_by_id(9, *(int*)rec), *club = club_by_index(*(int*)(rec + 4)); int a = ag_of(P); if (a < 0 || !club || !readable(club, 0x258)) return;
    g_ag_s.sign++; ag_move(a, club, *(unsigned char**)(P + 0x34) == club ? 10.0 : 8.0); ag_hum_t* h = ag_hum(*(int*)rec, *(int*)(club + 8)); if (h) h->pid = -1; ht_signed(P, club); }
void ag_broken(int pid, int cid) { unsigned char *P = find_by_id(9, pid), *club = club_by_index(cid); int a = ag_of(P); if (a < 0 || !club || !readable(club, 0x258)) return; g_ag_s.broken++; ag_move(a, club, -7.0); }
/* he accepts one of the offers: 0x6B9B2F copies the winning record */
static void* __fastcall ag_win(unsigned char* d, void* edx, unsigned char* rec) { ag_signed(rec); return ((void* (__fastcall *)(unsigned char*, void*, unsigned char*))VA(0x5A2160))(d, edx, rec); }
/* offers of human clubs are remembered until they are answered or taken back */
void ag_filed(unsigned char* rec, int tid, int job) { if (!g_ag_on || (job & 0xFF) != 0xB || !rec || !readable(rec, 0xFC) || !plain_offer(tid)) return; unsigned char* club = club_by_index(*(int*)(rec + 4)); if (!club || !readable(club, 0x258) || !club_human(club)) return; unsigned char* P = find_by_id(9, *(int*)rec); if (ag_of(P) < 0) return;
    int pid = *(int*)rec, cid = *(int*)(club + 8); ag_hum_t* h = ag_hum(pid, cid); int leak = h ? h->leak : 0; if (!h) { if (g_ag_hn >= 64) return; h = &g_ag_h[g_ag_hn++]; } memset(h, 0, sizeof *h); h->leak = (unsigned char)leak; h->pid = pid; h->cid = cid; h->day = g_day_seq; h->aav = (int)office_offer_aav(P, club, rec); h->years = *(unsigned short*)(rec + 0xD7) - g_season_year - (office_new_from(P, club, rec) > 1); if (h->years < 1) h->years = 1; }
/* ---- a request to be traded (0x98C44C): a calm agent talks his player out of it now and then; the engine asks again when the next grievance comes ---- */
int mi_allows(unsigned char* P, unsigned char* c);   /* playermind.inc: 0 = he is not that far yet, 2 = he is, 1 = no opinion */
static int __fastcall ag_request(void* ecx, void* edx, unsigned char* c) { unsigned char* P = g_ag_on && c && readable(c, 0xFC) ? find_by_id(9, *(int*)c) : 0; double t = P ? ag_c(P, AG_TOUGH) : 0; int go = P ? mi_allows(P, c) : 1; if (!go) return 0;
    if (go == 1 && t < -0.15 && rnd(100) < (unsigned)(12 - 50 * t)) { g_ag_s.calm++; if (g_log && g_ag_log && g_ag_s.calm < 60) fprintf(g_log, "AGCALM pid=%d no trade request today\n", *(int*)c); return 0; } return ((int (__fastcall *)(void*, void*, unsigned char*))VA(0x6C29A0))(ecx, edx, c); }
/* ---- messages to a human GM: only about his own offers and players, never two on the same day ---- */
static int ag_tell(unsigned char* club, const char* who, const char* body) { unsigned char* gm = *(unsigned char**)(club + 0x9C); if (!g_ag_msg || g_ag_msgday == g_day_seq || !club_human(club) || !gm || !readable(gm, 0x84) || gm[0x80] != 1) return 0; g_ag_msgday = g_day_seq; g_ag_s.msg++; ev_send(gm, who, body); if (g_log) fprintf(g_log, "AGMSG club=%d %s: %s\n", *(int*)(club + 8), who, body); return 1; }
static double ag_round(double m) { return m >= 2e6 ? floor(m / 5e4 + 0.5) * 5e4 : floor(m / 5e3 + 0.5) * 5e3; }
static void ag_money(double m, char* b, int n) { if (m >= 1e6) snprintf(b, n, "$%.2fM", m / 1e6); else snprintf(b, n, "$%d,%03d", (int)m / 1000, (int)m % 1000); }
static void ag_talks(void) { void* cm = ev_cm(); if (!cm) return; int w = 0;
    for (int i = 0; i < g_ag_hn; i++) { ag_hum_t h = g_ag_h[i]; if (h.pid < 0) continue; unsigned char *P = find_by_id(9, h.pid), *club = club_by_index(h.cid); int a = ag_of(P); if (a < 0 || !club || !readable(club, 0x258) || !club_human(club) || g_day_seq - h.day > 60) continue;
        char nm[48], cn[48], m1[32], m2[32], b[420]; name_ascii(P, nm, sizeof nm); club_short(club, cn, sizeof cn); int open = ((ev_find_fn)VA(0x6B6390))(cm, 0, h.pid, h.cid) != 0;
        if (open) { if (!h.leak && g_day_seq > h.day) { h.leak = 1; int n = fa_bids(P); if (n >= 2 && AG_G[a].t[AG_LEAK] >= '6' && (hash3((unsigned)h.pid, (unsigned)h.day, 57) % 100) < 55) { ag_money(ag_round(h.aav), m1, sizeof m1); snprintf(b, sizeof b, "%s, the agent of %s, is telling other teams that %s have offered about %s a year for %d season%s.", AG_G[a].name, nm, cn, m1, h.years, h.years == 1 ? "" : "s"); ag_tell(club, "Hockey Insider", b); } }
            g_ag_h[w++] = h; continue; }
        unsigned char* own = *(unsigned char**)(P + 0x34);
        if (!h.seen) { if (!own || own == club) ag_broken(h.pid, h.cid); continue; }       /* taken back before he answered; gone to another club: not our doing */
        if (own && own != club) continue; double t = ag_trait(a, AG_TOUGH);
        if (h.ratio < 0.70) { snprintf(b, sizeof b, "Your offer to %s was far below his value.%s %s", nm, ht_hurt(P, club) ? " He took it personally." : "", t > 0.2 ? "Do not call again unless you are serious." : "We are willing to talk, but not at that price."); ag_tell(club, ag_who(P), b); }
        else if (h.ratio < 0.96 && ag_rel(P, club) > -35 && (hash3((unsigned)h.pid, (unsigned)h.day, 58) % 100) < 70 - 25 * t) { double want = ag_round(h.aav / h.ratio); if (want <= h.aav * 1.01) continue; ag_money(h.aav, m1, sizeof m1); ag_money(want, m2, sizeof m2); snprintf(b, sizeof b, "%s will not sign for %s a year. Around %s would get it done.", nm, m1, m2); ag_tell(club, ag_who(P), b); } }
    g_ag_hn = w; }
/* a new agent for a player now and then */
static void ag_changes(int doy) { int n = 0; unsigned char** v = tbl_vec(9, &n); if (!v) return; if (n > AG_PID) n = AG_PID; int late = doy >= 240 && doy < 330; for (int i = doy % 365; i < n; i += 365) { unsigned char* P = g_ag_of[i] ? v[i] : 0; if (!P || ag_client(P) != i) continue; unsigned char* club = *(unsigned char**)(P + 0x34); if (person_age(P) < 18) continue;
        if (hash3((unsigned)i, (unsigned)g_season_year, 77) % 1000 >= (!club && late ? 120u : 30u)) continue; int busy = 0; for (int j = 0; j < g_ag_hn; j++) busy |= g_ag_h[j].pid == i; if (busy) continue; int old = ag_of(P), a = old; for (int k = 0; k < 8 && a == old; k++) a = ag_pick(ag_region(P), ag_level(P), (hash3((unsigned)i, (unsigned)g_season_year, 9200u + (unsigned)k) & 0xFFFF) / 65536.0);
        if (a == old) continue; g_ag_of[i] = (unsigned char)(a + 1); g_ag_s.moved++; if (g_log && g_ag_log && g_ag_s.moved < 200) fprintf(g_log, "AGMOVE pid=%d %s -> %s\n", i, AG_G[old].name, AG_G[a].name);
        if (club && readable(club, 0x258) && club_human(club) && main_contract(P)) { char nm[48], b[300]; name_ascii(P, nm, sizeof nm); snprintf(b, sizeof b, "I now represent %s, who has left %s. Please contact me about any future contract.", nm, AG_G[old].name); ag_tell(club, ag_who(P), b); } } }
static void ag_fade(void) { static ag_rel_t t[AG_REL]; memcpy(t, g_ag_rel, sizeof t); memset(g_ag_rel, 0, sizeof g_ag_rel); g_ag_rn = 0; for (int i = 0; i < AG_REL; i++) { if (!t[i].used) continue; int v = (int)(t[i].val * 0.971); if (v < 100 && v > -100) continue; ag_rel_t* r = ag_slot(t[i].agent, t[i].key, 1); if (r) r->val = (short)v; } }
void ag_daily(void) { if (!g_ag_on) return; ag_sync(); unsigned char* d = VA(0xFDA046); int doy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2); if (doy > 366 || yr < 1901 || yr > 2199 || g_season_year < 1901) return; ag_talks(); ht_daily(); ag_changes(doy); int m = yr * 12 + doy / 31; if (m == g_ag_month) return; int first = g_ag_month < 0; g_ag_month = m; if (first) return; ag_fade();
    if (g_log && g_ag_log) { int hi = 0, lo = 0; double s = 0; for (int i = 0; i < AG_REL; i++) if (g_ag_rel[i].used) { s += g_ag_rel[i].val; if (g_ag_rel[i].val > 2500) hi++; if (g_ag_rel[i].val < -2500) lo++; }
        fprintf(g_log, "AGSUM y=%d doy=%d ask=%.4f (%.0f) judged=%u low=%u rich=%u signed=%u broken=%u moved=%u calmed=%u messages=%u | relations=%d mean=%.1f good=%d bad=%d usual=%.1f/%.1f human offers=%d\n", yr, doy, g_ag_s.askn ? g_ag_s.ask / g_ag_s.askn : 1.0, g_ag_s.askn, g_ag_s.judged, g_ag_s.low, g_ag_s.rich, g_ag_s.sign, g_ag_s.broken, g_ag_s.moved, g_ag_s.calm, g_ag_s.msg, g_ag_rn, g_ag_rn ? s / g_ag_rn / 100 : 0, hi, lo, g_ag_usual[1], g_ag_usual[0], g_ag_hn); } memset(&g_ag_s, 0, sizeof g_ag_s); }
/* ---- side file ehm_modern_agents_<save>.dat ---- */
#define AG_VER 0x31544741   /* "AGT1" */
typedef struct { int day, seq, month, msgday; double usual[2]; } agh_t;
static void ag_reset(void) { memset(g_ag_of, 0, sizeof g_ag_of); memset(g_ag_by, 0, sizeof g_ag_by); memset(g_ag_rel, 0, sizeof g_ag_rel); g_ag_rn = g_ag_hn = 0; g_ag_usual[0] = g_ag_usual[1] = 0; g_ag_msgday = -1000; g_ag_month = -1; memset(&g_ag_s, 0, sizeof g_ag_s); }
void ag_saved(void) { if (!g_ag_on) return; ag_sync(); ht_save(); int day; if (!role_date(&day)) return; FILE* f = sf_create("modern_agents"); if (!f) return; agh_t h; memset(&h, 0, sizeof h); h.day = day; h.seq = g_day_seq; h.month = g_ag_month; h.msgday = g_ag_msgday; h.usual[0] = g_ag_usual[0]; h.usual[1] = g_ag_usual[1]; int v = AG_VER, n = AG_PID, m = 0; while (n > 0 && !g_ag_of[n - 1]) n--;
    static ag_rel_t t[AG_REL]; for (int i = 0; i < AG_REL; i++) if (g_ag_rel[i].used) t[m++] = g_ag_rel[i]; int ok = fwrite(&v, 4, 1, f) == 1 && fwrite(&h, sizeof h, 1, f) == 1; ok = ok && ss_put(f, n, 1, g_ag_of) && ss_put(f, n, 1, g_ag_by) && ss_put(f, m, sizeof *t, t) && ss_put(f, g_ag_hn, sizeof *g_ag_h, g_ag_h); sf_commit(f, ok); }
static void ag_load(void) { ag_reset(); ht_load(); int day; if (!role_date(&day)) return; FILE* f = sf_open("modern_agents"); if (!f) return; int v = 0, n = -1, m = -1, k = -1, bad = 1; agh_t h; static ag_rel_t t[AG_REL];
    if (fread(&v, 4, 1, f) == 1 && v == AG_VER && fread(&h, sizeof h, 1, f) == 1 && h.day <= day && (n = ss_get(f, AG_PID, 1, g_ag_of)) >= 0 && ss_get(f, AG_PID, 1, g_ag_by) == n && (m = ss_get(f, AG_REL, sizeof *t, t)) >= 0 && (k = ss_get(f, 64, sizeof *g_ag_h, g_ag_h)) >= 0) bad = 0; fclose(f); if (bad) { ag_reset(); return; }
    int dq = g_day_seq - h.seq; g_ag_month = h.month; g_ag_msgday = h.msgday + dq; if (h.usual[0] > -100 && h.usual[0] < 100 && h.usual[1] > -100 && h.usual[1] < 100) { g_ag_usual[0] = h.usual[0]; g_ag_usual[1] = h.usual[1]; } g_ag_hn = k; for (int i = 0; i < k; i++) g_ag_h[i].day += dq;
    for (int i = 0; i < m; i++) if (t[i].agent < AG_N && t[i].val >= -10000 && t[i].val <= 10000) { ag_rel_t* r = ag_slot(t[i].agent, t[i].key, 1); if (r) r->val = t[i].val; } if (g_log) fprintf(g_log, "AGLOAD tag=%s clients up to pid %d, relations=%d, open offers=%d\n", g_save_tag, n, g_ag_rn, k); }
void ag_loaded(void) { if (g_ag_on) ag_sync(); }
/* ---- on screen ---- */
static int ag_add(char* b, int n, int cap, const char* s) { if (n) n = rui_cat(b, n, cap, ". "); return rui_cat(b, n, cap, s); }
/* his manner in a few words, the most marked traits first, and how he stands with the club of the person at the screen */
static void ag_manner(int a, unsigned char* P, unsigned char* club, char* b, int cap) { static const char *HI[6] = { "Money comes first", "Looks for long contracts", "Wants the right team for his clients", "In no hurry to sign", "Hard bargainer", "Talks to the media" }, *LO[6] = { 0, 0, 0, "Likes to sign early", "Easy to deal with", 0 };
    int n = 0, used = 0; b[0] = 0; for (int k = 0; k < 3; k++) { int bt = -1; double bs = 0.30; for (int t = 0; t < 6; t++) { double x = ag_trait(a, t); if (used >> t & 1 || (x < 0 && !LO[t])) continue; if (fabs(x) > bs) { bs = fabs(x); bt = t; } } if (bt < 0) break; used |= 1 << bt; n = ag_add(b, n, cap, ag_trait(a, bt) > 0 ? HI[bt] : LO[bt]); } if (!n) n = ag_add(b, n, cap, "Fair and businesslike");
    if (club && P) { double r = ag_rel(P, club); const char* s = r >= 40 ? "Very good relations with your team" : r >= 15 ? "Good relations with your team" : r <= -40 ? "Very poor relations with your team" : r <= -15 ? "Poor relations with your team" : 0; if (s) ag_add(b, n, cap, s); } }
static void ag_text(int tab, int col, int row, unsigned color, const char* s) { int a[10] = { tab, col, row, 2, 0, 1, 3, su_color(color), (int)s, 0 }; su_call(VA(0xC70030), SU_SM, 0, 10, a); }
/* contract page 0x4EAA40, before its last line "Notes": E = its esp ([+0xC] row), F = its ebp ([+8] person, [+0x14] / [+0x1C] top / bottom), tab = esi */
__attribute__((used)) void __cdecl ag_page(unsigned char* E, unsigned char* F, int tab) { unsigned char* P = *(unsigned char**)(F + 8); int a = g_ag_ui ? ag_of(P) : -1; if (a < 0 || !su_person(P)) return; int* row = (int*)(E + 0xC); int rows = (*(int*)(F + 0x1C) - *(int*)(F + 0x14) - 0x23) / 23; char b[220]; if (*row < 0 || *row + 2 > rows) return;
    snprintf(b, sizeof b, "  %s (%s)", AG_G[a].name, AG_A[AG_G[a].agency].name); ag_text(tab & 0xFFFF, 0, *row, 0xFD8CC8, "  Agent"); ag_text(tab & 0xFFFF, 1, (*row)++, 0xFD8CC0, b); if (*row + 2 > rows) return; b[0] = b[1] = ' '; ag_manner(a, P, su_mine(), b + 2, sizeof b - 2); ag_text(tab & 0xFFFF, 1, (*row)++, 0xFD8CC0, b); }
__attribute__((used)) static unsigned char *g_ag_pg_back, *g_ag_pg_txt, *g_ag_of_go;
__attribute__((naked)) static void ag_page_stub(void) { __asm__ volatile("movl %%esp,%%eax\n\t pushal\n\t pushl %%esi\n\t pushl %%ebp\n\t pushl %%eax\n\t call _ag_page\n\t addl $12,%%esp\n\t popal\n\t pushl %0\n\t jmp *%1\n\t" :: "m"(g_ag_pg_txt), "m"(g_ag_pg_back)); }
/* offer screen, page "Basic" 0x5A2830, after the contract dates (and after the coaching rows, which are for coaches): the call at 0x5A4E1A. E[+0xC] = next row, one line has been left free above it */
__attribute__((used)) void __cdecl ag_offer(unsigned char* E, unsigned char* F) { if (!g_ag_ui || E[0xA0] != 0xB) return; unsigned char* P = *(unsigned char**)(F + 8); int a = ag_of(P); if (a < 0 || !su_person(P) || su_data(0x30)) return; int tab = *(int*)(E + 0x24) & 0xFFFF, *row = (int*)(E + 0xC), r = *row - 1; if (r < 1) return;
    int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return; unsigned char* scr = *(unsigned char**)(VA(0xFDD934) + u * 0x690); int h = scr ? *(int*)(scr + 0x391948) : 0x300, room = (h - 1 - 0xCD) / 23 - r - ((signed char)E[0x12] + 6); if (room < 1) return; char b[220];
    snprintf(b, sizeof b, "%s (%s)", AG_G[a].name, AG_A[AG_G[a].agency].name); ag_text(tab, 0, r, 0xFD8CC8, "Agent"); ag_text(tab, 1, r++, 0xFD8CC8, b); if (room >= 2) { ag_manner(a, P, su_mine(), b, sizeof b); int k = (int)strlen(b); if (k < (int)sizeof b - 1) { b[k] = '.'; b[k + 1] = 0; } su_para(tab, &r, b); } *row = r + 1; }
__attribute__((naked)) static void ag_offer_stub(void) { __asm__ volatile("pushal\n\t leal 36(%%esp),%%eax\n\t pushl %%ebp\n\t pushl %%eax\n\t call _ag_offer\n\t addl $8,%%esp\n\t popal\n\t jmp *%0\n\t" :: "m"(g_ag_of_go)); }
/* ---- his name in the game's own news. Each text is a format of the exe, named by one "push text" / "mov reg, text"; that operand is pointed at a copy, and the copy is written afresh
   before the game builds an item (0x913A40): with the name if the item is about a player who has an agent, else word for word the stock text. English texts only. ---- */
static const struct { unsigned at, text; } AG_T[] = { { 0x7D3D29, 0xDF4A30 }, { 0x7D3DDF, 0xDF4AF8 }, { 0x7D3E98, 0xDF4BC0 }, { 0x7D3F46, 0xDF4CA0 }, { 0x7D42AC, 0xDF4EA8 }, { 0x7D407F, 0xDF5178 }, { 0x7D413D, 0xDF5210 }, { 0x7D41FE, 0xDF52C8 },
    { 0x7D481E, 0xDF53C0 }, { 0x7D4817, 0xDF5470 }, { 0x7D4810, 0xDF5520 }, { 0x7D4825, 0xDF56C8 }, { 0x7C864D, 0xDECD88 }, { 0x7C86C5, 0xDECE68 }, { 0x7C8701, 0xDECF40 }, { 0x7C88F4, 0xDED2E0 }, { 0x7C87B6, 0xDED4D0 }, { 0x7C882A, 0xDED5C8 }, { 0x7C8839, 0xDED6A0 }, { 0x7C88B8, 0xDED750 },
    { 0x7E6B4C, 0xDFC2E8 }, { 0x7E6B84, 0xDFBD58 }, { 0x807D8A, 0xE2FB30 }, { 0x807DAA, 0xE2FBF0 }, { 0x807DCE, 0xE2FCC0 }, { 0x807D44, 0xE2FF68 }, { 0x807D0E, 0xE2FE88 }, { 0x807D09, 0xE2FDD0 } };
#define AG_TX ((int)(sizeof AG_T / sizeof AG_T[0]))
static char g_ag_txt[sizeof AG_T / sizeof AG_T[0]][800]; static int g_ag_txn, g_ag_txlast = -1;
/* "'s agent has" -> "'s agent, Name, has"; "A player agent known by X is" -> "Name, a player agent known by X, is" */
static void ag_format(char* o, int cap, const char* s, const char* name) { static const char st[] = "<%s - staff name>{}"; const char *p = strncmp(s, "A player agent", 14) && strncmp(s, "An agent", 8) ? 0 : strstr(s, st), *q = p ? 0 : strstr(s, " agent "); int l = (int)strlen(s), nl = name ? (int)strlen(name) : 0; if (!name || l + nl + 6 > cap || (!p && !q)) { snprintf(o, cap, "%s", s); return; }
    if (p) snprintf(o, cap, "%s, a%.*s,%s", name, (int)(p + sizeof st - 1 - s) - 1, s + 1, p + sizeof st - 1); else snprintf(o, cap, "%.*s, %s,%s", (int)(q + 6 - s), s, name, q + 6); }
static void ag_texts(int agent) { if (agent == g_ag_txlast) return; g_ag_txlast = agent; for (int i = 0; i < AG_TX; i++) ag_format(g_ag_txt[i], sizeof g_ag_txt[i], (const char*)VA(AG_T[i].text), agent < 0 ? 0 : AG_G[agent].name); }
/* the player of an item: his id at d[k], checked by the two name numbers next to it */
static int ag_item(unsigned char* it) { int t = *(int*)it, *d = (int*)(it + 8), k; if (t == 0x30 || t == 0x33) k = 2; else if (t == 0x36 || t == 0x40 || t == 0x73) k = 0; else return -2; unsigned char* P = find_by_id(9, d[k]); if (!P || !readable(P, 0x80)) return -1; for (int i = 0; i < 2; i++) { unsigned char* n = *(unsigned char**)(P + 0x48 + 4 * i); if (!n || !readable(n, 0xC) || *(int*)(n + 8) != d[k + 1 + i]) return -1; } return ag_of(P); }
typedef int (__fastcall *ag_str_fn)(unsigned char*, void*, int, int, int, int); static ag_str_fn g_ag_str;
static int __fastcall ag_string(unsigned char* it, void* edx, int a, int b, int c, int e) { if (it && readable(it, 0x278)) { int x = ag_item(it); if (x != -2) ag_texts(*(int*)VA(0xFD7ECC) ? -1 : x); } return g_ag_str(it, edx, a, b, c, e); }
static void ag_news_install(void) { ag_texts(-1); static const unsigned char s[6] = { 0x81, 0xEC, 0x44, 0x0B, 0x00, 0x00 }; g_ag_str = (ag_str_fn)detour(0x513A40, s, 6, (void*)ag_string, "news text 0x913A40 (the agent's name)"); if (!g_ag_str) return; DWORD old;
    for (int i = 0; i < AG_TX; i++) { unsigned char* t = VA(AG_T[i].at); if ((t[0] != 0x68 && (t[0] < 0xB8 || t[0] > 0xBF)) || *(unsigned char**)(t + 1) != VA(AG_T[i].text) || !VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) continue; *(const char**)(t + 1) = g_ag_txt[i]; VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5); g_ag_txn++; } logf_("agent's name in the game's news: %d of %d texts", g_ag_txn, AG_TX); }
static void agents_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("agents", "enabled", 1, g_ini)) { logf_("player agents: off"); return; } g_ag_ui = GetPrivateProfileIntA("agents", "ui", 1, g_ini); g_ag_news = GetPrivateProfileIntA("agents", "news", 1, g_ini); g_ag_msg = GetPrivateProfileIntA("agents", "messages", 1, g_ini); g_ag_log = GetPrivateProfileIntA("agents", "log", 1, g_ini); ag_tables();
    unsigned char* e = (unsigned char*)g_exe_base; static const unsigned char s[6] = { 0x81, 0xEC, 0xF8, 0x00, 0x00, 0x00 }; g_ag_on = 1; g_ag_hask = GetPrivateProfileIntA("free_agency", "human_ask", 1, g_ini); g_ht_on = g_hf_on && GetPrivateProfileIntA("free_agency", "honest", 1, g_ini); g_ag_dem = (ag_dem_fn)detour(0x584030, s, 6, (void*)ag_demand, "a player's demand 0x984030 (his agent)");
    patch_call(e, 0x2B9B2F, 0x1A2160, (void*)ag_win, "an offer is accepted (0x6B9B2F): agent relations"); patch_call(e, 0x58C44C, 0x2C29A0, (void*)ag_request, "trade request (0x98C44C): his agent");
    if (g_ag_ui) { unsigned char* t = VA(0x4EC74B); DWORD old; g_ag_pg_txt = VA(0xD5D018); g_ag_pg_back = VA(0x4EC750); g_ag_of_go = VA(0x4C4E80); if (t[0] == 0x68 && *(unsigned char**)(t + 1) == g_ag_pg_txt && VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) { t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)ag_page_stub - (t + 5)); VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5); logf_("contract page: agent lines (0x4EC74B): OK"); } else logf_("contract page: agent lines: bytes differ, skipped");
        patch_call(e, 0x1A4E1A, 0x0C4E80, (void*)ag_offer_stub, "contract offer: agent lines (0x5A4E1A)"); }
    if (g_ag_news) ag_news_install(); logf_("player agents: on, %d agents of %d agencies", AG_N, AG_AN); }
#include "gmmind.inc"   /* GM minds: here so that it stands after savestate.inc and agents.inc */

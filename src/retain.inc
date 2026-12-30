/* v0.87 retained salary in trades (engine-based). See EHM Claude Notes: RETENTION_DESIGN.md, CAP_RETENTION_MAP.md, RETENTION_TRADE_MAP.md.
   Storage: the game's own saved dead-cap list ([0xFA2538]: +8 array of 16-byte entries {byte type, 3 free bytes, int club id, int weekly, word last year}, +0xC count).
   A retention = a type-1 entry (the engine's own "old club keeps part of the hit" kind) written by the engine's adder 0x6E4540, with the player id in the
   3 free bytes. The engine then charges the retaining club's cap, pays the money, saves it and drops it after the last year. The mod subtracts the same
   weekly amount from the player's cap hit (0xB46540) and pay (0x42596A) for every other club.
   AI: when the AI trade builder 0x9A6E00 fails on the buyer's cap (reason 0x35), the seller may retain 25%/50% (NHL rules: <= 50%, <= 3 retained contracts,
   <= 15% of the cap, a contract retained at most twice). The seller prices what it keeps (RetCost, added to its own deal value 0x9A8C00), so the buyer has to
   add picks (engine sweetener routine 0x9AFAB0). The buyer values the player at his reduced cost (0x9AB490 sees the scaled contract). */
static unsigned long long g_cyc_pv, g_cyc_dv, g_cyc_ob, g_cyc_b465; static unsigned g_cnt_pv, g_cnt_dv, g_cnt_ob, g_cnt_b465;
#define VA(x) ((unsigned char*)g_exe_base + ((x) - 0x400000))
static int g_ret_on = 1, g_ret_ai = 1, g_ret_k = 17000, g_ret_cap_fallback = 95500000, g_ret_cap;
/* the cap of this season. g_ret_cap is only read when the engine asks for a cap hit through b465_wrap, which hardly happens any more, so everything here was measured with 95.5M: under a cap of 163M the fair deals of
   Pinto, Cootes, Wallinder and Lundell looked like burdens of 90 to 150 thousand, and they were given away (log DUMP, 2034) */
static int g_fin_on; static void fin_schedule(int S, int* cap, int* floor_, int* mn, int* elc);
static int ret_capnow(void) { static int S = -1, c; if (!g_fin_on || g_season_year < 2026 || g_season_year > 2150) return g_ret_cap ? g_ret_cap : g_ret_cap_fallback; if (S != g_season_year) { int f, m, e; S = g_season_year; fin_schedule(S, &c, &f, &m, &e); } return c; }
static int td_even(unsigned char* o, unsigned char* from, unsigned char* to, unsigned char* P);   /* deadline.inc */
static unsigned g_ret_made, g_ret_tried, g_ret_rej;
void cache_reset_now(void);
static void* detour(unsigned rva, const unsigned char* sig, int n, void* to, const char* what) {
    unsigned char* t = VA(rva + 0x400000); if (memcmp(t, sig, n) != 0) { logf_("detour %s: bytes differ, skipped", what); return 0; }
    unsigned char* m = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!m) return 0;
    memcpy(m, t, n); m[n] = 0xE9; *(int*)(m + n + 1) = (int)((t + n) - (m + n + 5));
    DWORD old; if (!VirtualProtect(t, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)to - (t + 5)); for (int i = 5; i < n; i++) t[i] = 0x90;
    VirtualProtect(t, n, old, &old); FlushInstructionCache(GetCurrentProcess(), t, n); logf_("detour %s: OK", what); return m; }
/* ---- database lookup by id (tables via the DB object at [exe+0xB815B0]; 6 clubs, 9 people) ---- */
static unsigned char* g_dbobj;
static unsigned char* g_tbl_db; static signed char g_tbl_ix[128];   /* speed: place + 1 of each table in the list of 99, for g_tbl_db; checked before use */
static unsigned char** tbl_vec(int table, int* n) {
    { unsigned char* p = *(unsigned char**)VA(0xF815B0); if (p && readable(p, 8 + 99 * 4)) g_dbobj = p; else g_dbobj = VA(0xFD9718); }
    if (g_tbl_db != g_dbobj) { g_tbl_db = g_dbobj; memset(g_tbl_ix, 0, sizeof g_tbl_ix); } int known = table >= 0 && table < 128 ? g_tbl_ix[table] - 1 : -1;
    if (known >= 0) { unsigned char* e = *(unsigned char**)(g_dbobj + 8 + known * 4); if (!e || !readable(e, 16) || *(int*)e <= 0 || *(short*)(e + 4) != table) known = -1; }
    for (int i = known >= 0 ? known : 0; i < 99; i++) { unsigned char* e = *(unsigned char**)(g_dbobj + 8 + i * 4); if (!e || !readable(e, 16)) continue;
        /* v0.94 fix: e+8 points to a std::vector {begin, end} (as the engine reads it, e.g. 0x6B8E9D); it is not the array itself */
        if (*(int*)e > 0 && *(short*)(e + 4) == table) { if (table >= 0 && table < 128) g_tbl_ix[table] = (signed char)(i + 1); unsigned char* vec = *(unsigned char**)(e + 8); if (!vec || !readable(vec, 8)) return 0;
            unsigned char** b = *(unsigned char***)vec; unsigned char** en = *(unsigned char***)(vec + 4); if (!b || en < b || en - b > 2000000 || !readable(b, (unsigned)((en - b) * 4))) return 0; *n = (int)(en - b); return b; } }
    return 0; }
static unsigned char* find_by_id(int table, int id) { int n = 0; unsigned char** v = tbl_vec(table, &n); if (!v || id < 0) return 0;
    if (id < n && v[id] && readable(v[id], 12) && *(int*)(v[id] + 8) == id) return v[id];
    for (int i = 0; i < n; i++) if (v[i] && *(int*)(v[i] + 8) == id) return v[i]; return 0; }
/* ---- dead-cap list ---- */
static unsigned char* dc_list(int* n) { unsigned char* m = *(unsigned char**)VA(0xFA2538); if (!m || !readable(m, 0x14)) return 0; unsigned char* a = *(unsigned char**)(m + 8); int c = *(int*)(m + 0xC); if (!a || c <= 0 || c > 100000 || !readable(a, c * 16)) return 0; *n = c; return a; }
static int dc_pid(const unsigned char* e) { return e[1] | (e[2] << 8) | (e[3] << 16); }
static int ret_weekly_off(int pid, int club_id) { int n = 0, s = 0; unsigned char* a = dc_list(&n); if (!a) return 0;   /* retained weekly amounts on this player. Also the share of the club itself, when it has got him back: that share stands on its dead cap already, and he cost it 150% of his pay */
    for (int i = 0; i < n; i++) { unsigned char* e = a + i * 16; if (pid > 0 && e[0] == 1 && dc_pid(e) == pid) s += *(int*)(e + 8); } return s; }
static int ret_count(int club_id, int* weekly_total) { int n = 0, c = 0, s = 0; unsigned char* a = dc_list(&n); if (a) for (int i = 0; i < n; i++) { unsigned char* e = a + i * 16; if (e[0] == 1 && dc_pid(e) && *(int*)(e + 4) == club_id) { c++; s += *(int*)(e + 8); } } if (weekly_total) *weekly_total = s; return c; }
/* Research (December 2026): PuckPedia, The Hockey News, Pro Hockey Rumors, NHL.com. Agreement of September 16, 2026: half at most, three contracts a club, 15% of the cap, a contract twice at most and by two clubs, the second time not before 75 days of regular
   season. Who does it: nearly always a contract in its last season (Panarin, Andersson, Murphy, Dickinson, Perry; in summer Gallagher, Coleman, Hathaway), nearly always half; two seasons now and then (Myers); longer ones once in years with a
   small share of a big contract (Karlsson 13%, Hertl 17%, Jones 26%). No contract was kept twice in 2025-26. */
static int ret_times(int pid) { int n = 0, c = 0; unsigned char* a = dc_list(&n); if (a) for (int i = 0; i < n; i++) { unsigned char* e = a + i * 16; if (e[0] == 1 && dc_pid(e) == pid) c++; } return c; }
/* ---- cap hit: 0xB46540 thiscall(rules, person, club, buried, contract, short* why) ret 0x14 ---- */
/* days of regular season (October 7 to April 15) since he came to his club; a kept contract is always one that was traded that day */
static int ret_days(unsigned char* P) { int d0 = *(unsigned short*)(P + 0x5F), y0 = *(unsigned short*)(P + 0x61), d1 = *(unsigned short*)VA(0xFDA046), y1 = *(unsigned short*)(VA(0xFDA046) + 2), n = 0; if (y0 < 1950 || y1 < y0 || y1 - y0 > 3) return 999; for (int y = y0, d = d0; y < y1 || (y == y1 && d < d1); d++) { if (d >= 365) { d = -1; y++; continue; } n += d >= 279 || d < 105; } return n; }
/* the rules, for everybody: 0 = allowed */
enum { RR_OK, RR_NHL, RR_HALF, RR_SLOTS, RR_CAP, RR_TWICE, RR_DAYS };
static const char* const RR_TEXT[] = { "", "only NHL clubs can keep a part of a salary", "a club can keep half of a salary at most", "that club already keeps a part of three contracts", "that club would keep more than 15% of the cap", "a contract can be kept by two clubs at most, and only once by each", "a contract can be kept a second time only after 75 days of regular season" };
static int ret_base(int pid, unsigned char* c) { int w = *(int*)(c + 0x3C) - ret_weekly_off(pid, -1); return w > 0 ? w : 0; }   /* a second club keeps a part of what is left */
static int ret_rule(unsigned char* P, unsigned char* c, unsigned char* club, int pct) { int pid = *(int*)(P + 8), sid = *(int*)(club + 8), tot = 0, cap = ret_capnow(); if (!club_is_nhl(club)) return RR_NHL; if (pct > 50) return RR_HALF; if (ret_count(sid, &tot) >= 3) return RR_SLOTS;
    if ((tot + (double)ret_base(pid, c) * pct / 100) * 52 > cap * 0.15) return RR_CAP; int t = ret_times(pid); if (t >= 2) return RR_TWICE; if (t) { int n = 0; unsigned char* a = dc_list(&n); for (int i = 0; a && i < n; i++) if (a[i * 16] == 1 && dc_pid(a + i * 16) == pid && *(int*)(a + i * 16 + 4) == sid) return RR_TWICE; if (ret_days(P) < 75) return RR_DAYS; } return RR_OK; }
typedef int (__fastcall *b465_fn)(void*, void*, void*, void*, int, void*, void*);
static int rule_get(unsigned char* rec, int id); /* finance.inc */ static b465_fn g_b465; static int g_bury2 = 1;
static int __fastcall b465_wrap(void* rules, void* edx, void* person, void* club, int buried, void* contract, void* why) {
    unsigned long long t0 = __rdtsc(); int r = g_b465(rules, edx, person, club, buried, contract, why); g_cyc_b465 += __rdtsc() - t0; g_cnt_b465++;
    if (rules && readable(rules, 0x34)) { int cap = *(int*)((char*)rules + 0x30); if (cap > 20000000 && cap < 400000000) g_ret_cap = cap; }
    /* 2.78: a two-way deal in the minors cost nothing at all, whatever its cap hit. In the CBA (50.5(d)(i)(B)(6)) every contract above the minimum + 375,000 counts for the rest, one-way or two-way */
    if (r <= 0 && buried && g_bury2 && person && club && readable(person, 0x84) && *(void**)((char*)person + 0x38) && *(void**)((char*)person + 0x38) != club && readable(club, 0x258) && club_is_nhl((unsigned char*)club)) { int full = g_b465(rules, edx, person, club, 0, contract, 0), al = rules && readable(rules, 4) && readable(*(void**)rules, 0x2C) ? rule_get(*(unsigned char**)rules, 121) : 0; if (al > 0 && full > al / 52) r = full - al / 52; }
    if (g_ret_on && r > 0 && person && club && readable(person, 12) && readable(club, 12)) { int off = ret_weekly_off(*(int*)((char*)person + 8), *(int*)((char*)club + 8)); if (off) { r -= off; if (r < 0) r = 0; } }
    return r; }
/* ---- pay: at 0x42596A ESI = weekly salary charged, EBP = person ---- */
__attribute__((used)) int __cdecl wage_adj(unsigned char* person, int esi) { if (!g_ret_on || esi <= 0 || !person || !readable(person, 0x38)) return esi; unsigned char* club = *(unsigned char**)(person + 0x34);
    int cid = (club && readable(club, 12)) ? *(int*)(club + 8) : -1; int off = ret_weekly_off(*(int*)(person + 8), cid); if (!off) return esi; esi -= off; return esi < 0 ? 0 : esi; }
static unsigned char* g_wage_back;
__attribute__((naked)) static void wage_stub(void) { __asm__ volatile(
    "pushl %%eax\n\t pushl %%ecx\n\t pushl %%edx\n\t pushl %%esi\n\t pushl %%ebp\n\t call _wage_adj\n\t addl $8,%%esp\n\t movl %%eax,%%esi\n\t"
    "popl %%edx\n\t popl %%ecx\n\t popl %%eax\n\t addl %%esi,0xc(%%edi)\n\t addl %%esi,0x10(%%edi)\n\t jmp *%0\n\t" :: "m"(g_wage_back)); }
/* ---- pending retentions, keyed by offer pointer ---- */
typedef struct { void* offer; int pid, retainer, pct, weekly, cost, kind, absorber, gain, py, pd, pr, po; } pend_t;   /* kind 0 retention, 1 cap dump (retainer = dumper) */
#define MAXPEND 512   /* an offer to all clubs with three kept salaries is 93 of them */
static int g_ks_val, g_ks_on, g_ks_box, g_ks_sent; static int ks_share(unsigned char* P); static void ks_done(unsigned char* club, unsigned char* P, unsigned char* c, int annual), ks_refused(unsigned char* o, unsigned char* C, unsigned char* D); static int ks_talk_id(unsigned char* tm, unsigned char* o); static unsigned char* ks_talk(unsigned char* tm, int i);   /* keepsalary.inc */
static pend_t g_pend[MAXPEND]; static int g_npend;
static pend_t* pend_find(void* offer, int pid) { for (int i = 0; i < g_npend; i++) if (g_pend[i].offer == offer && !g_pend[i].kind && (pid < 0 || g_pend[i].pid == pid)) return &g_pend[i]; return 0; }
static void pend_drop(void* offer) { int w = 0; for (int i = 0; i < g_npend; i++) if (g_pend[i].offer != offer) g_pend[w++] = g_pend[i]; g_npend = w; }
static unsigned char* main_contract(unsigned char* person) { typedef unsigned char* (__fastcall *gc_fn)(void*, void*, void*); unsigned char* cm = *(unsigned char**)VA(0xFA252C); if (!cm) return 0;
    unsigned char* c = ((gc_fn)VA(0x6BA3A0))(cm, 0, person); return (c && readable(c, 0xFC)) ? c : 0; }
static int person_age_r(unsigned char* p) { int y = *(unsigned short*)(p + 0x52); return (g_season_year > 1900 && y > 1900) ? g_season_year - y : 27; }
static int season_left_x100(unsigned char* c) {   /* remaining seasons x100 incl. the rest of this one (contract+0xD7 = last calendar year) */
    int end = *(unsigned short*)(c + 0xD7);
    int frac = (g_doy >= 280) ? (365 - g_doy + 106) * 100 / 191 : (g_doy < 106 ? (106 - g_doy) * 100 / 191 : 100);
    int extra = (g_season_year > 1900) ? end - (g_season_year + 1) : 0; if (extra < 0) extra = 0; if (extra > 8) extra = 8; return frac + extra * 100; }
static int ret_cost(int weekly_ret, unsigned char* c) {   /* value units the retaining club gives up */
    int cap = ret_capnow(); double U = (double)weekly_ret * 52.0 * (season_left_x100(c) / 100.0) * 80.0 / cap; if (U <= 0) return 0;
    return (int)(g_ret_k * pow(U, 0.75)); }
/* ---- 0x9AB490 per-player value: the buyer sees the retained (lower) contract ---- */
typedef int (__fastcall *pv_fn)(void*, void*, void*, void*, void*, void*, int, int);
static pv_fn g_pv;
static int hv_price(unsigned char* P, unsigned char* C, int v); static int rt_price(unsigned char* P, unsigned char* C, int v); static int onet_price(unsigned char* o, unsigned char* P, unsigned char* C, int v), onet_set(unsigned char* C, unsigned char* P, unsigned char* o);   /* nets.inc */
static int __fastcall pv_wrap0(void* offer, void* edx, unsigned char* P, unsigned char* C, void* why, void* cat, int a5, int a6) {
    pend_t* pr; unsigned char* c;
    if (!g_ret_on || !g_npend || !P || !C || !(pr = pend_find(offer, *(int*)(P + 8))) || *(int*)(C + 8) == pr->retainer || !(c = main_contract(P))) return g_pv(offer, edx, P, C, why, cat, a5, a6);
    int save[12]; memcpy(save, c + 0x10, 48); int k = 100 - pr->pct; for (int i = 0; i < 12; i++) ((int*)(c + 0x10))[i] = (int)((long long)save[i] * k / 100);
    int r = g_pv(offer, edx, P, C, why, cat, a5, a6); memcpy(c + 0x10, save, 48); return r; }
static int rvl_price(unsigned char* o, void* edx, unsigned char* P, unsigned char* C, int r);   /* youngprice.inc */
static int __fastcall pv_wrap(void* offer, void* edx, unsigned char* P, unsigned char* C, void* why, void* cat, int a5, int a6) { unsigned long long t0 = __rdtsc(); int r = pv_wrap0(offer, edx, P, C, why, cat, a5, a6); if (r > 0) r = rvl_price(offer, edx, P, C, r); if (r > 1500) r = onet_price(offer, P, C, r); if (r > 0) r = rt_price(P, C, r); if (r > 0) r = hv_price(P, C, r); g_cyc_pv += __rdtsc() - t0; g_cnt_pv++; return r; }
/* ---- 0x9A8C00 deal value for club C: the retaining club counts what it keeps ---- */
typedef int (__fastcall *dv_fn)(void*, void*, void*, void*, void*, int, int);
static dv_fn g_dv;
/* is there anything in this deal? The builder strips one failed offer in ten and calls it new again (0x9A7621 .. 0x9A765F); from the cap trim such an empty sheet was filed, and the relief of the
   player who was no longer in it made his club say yes (New Jersey to Boston and to the Islanders, Nov 11 2026) */
static int offer_assets(unsigned char* o) { static const int LO[4] = { 8, 0xC, 0x10, 0x14 }; int n = 0; for (int i = 0; i < 4; i++) { unsigned char* l = *(unsigned char**)(o + LO[i]); if (l && readable(l, 8) && *(unsigned char**)(l + 4)) n++; } return n; }
static int offer_has(unsigned char* o, int pid) { unsigned char* l = *(unsigned char**)(o + 8); unsigned char* nd = l && readable(l, 8) ? *(unsigned char**)(l + 4) : 0; for (int g = 0; nd && g < 24 && readable(nd, 12); g++, nd = *(unsigned char**)(nd + 8)) { unsigned char* b = *(unsigned char**)nd; if (b && readable(b, 0x14) && *(int*)(b + 0x10) == pid) return 1; } return 0; }
static int g_fd_on; static int fd_person(unsigned char* o, unsigned char* C, int r); static void fd_tell(unsigned char* o);   /* fairdeal.inc */
static int ks_gain(unsigned char* o, unsigned char* C, pend_t* p);   /* keepsalary.inc: what pay kept by a person is worth to the club that gets the man */
/* P221: a deal between two computer clubs may be answered inside the call that files it (0x79F241 -> 0x7A7540 -> 0x7AB0B0). The engine judges its own copy then, and what belongs to the offer (pay kept, the price of a bad contract) was still tied to the sheet of the desk: "filed, state 2", every one of them.
   So the first question about the copy takes it over. [retain] at_once=1 */
static unsigned char* g_ps_src; static int g_ps_done, g_ps_on = 1, g_ps_n;
static void pend_sync(void* offer) { unsigned char *o = offer, *s = g_ps_src; if (!s || g_ps_done || !o || o == s || !readable(o, 0x54) || !readable(s, 0x54) || o[0x34] != s[0x34] || memcmp(o + 0x1C, s + 0x1C, 12)) return; int n = 0; for (int i = 0; i < g_npend; i++) n += g_pend[i].offer == (void*)s; g_ps_done = 1; if (!n) return; pend_drop(o); for (int i = 0; i < g_npend; i++) if (g_pend[i].offer == (void*)s) g_pend[i].offer = offer; if (g_log && g_ps_n++ < 60) fprintf(g_log, "PENDSYNC %d -> %d for %d: %d records\n", *(int*)(o + 0x20), *(int*)(o + 0x1C), *(int*)(o + 0x24), n); }
static int __fastcall dv_wrap(void* offer, void* edx, unsigned char* C, void* why, void* person, int a4, int a5) { if (cs_refuses(offer)) return -1000000; if (g_ps_src) pend_sync(offer);
    unsigned long long t0 = __rdtsc(); int r = g_dv(offer, edx, C, why, person, a4, a5); g_cyc_dv += __rdtsc() - t0; g_cnt_dv++; if (g_fd_on && C && r != -1000000) r = fd_person(offer, C, r); { int stx_value(void*, int); r = stx_value(offer, r); } if (!g_ret_on || !g_npend || r == -1000000 || !C) return r;
    if (!offer_assets(offer)) return r > 0 ? 0 : r;   /* nothing in it: no relief, no yes */
    int cid = *(int*)(C + 8); for (int i = 0; i < g_npend; i++) if (g_pend[i].offer == offer) { if (!g_pend[i].kind) { if (!offer_has(offer, g_pend[i].pid)) continue; if (g_pend[i].retainer == cid) r -= g_pend[i].cost; else { if (g_pend[i].absorber == cid) r += g_pend[i].gain; if (g_ks_val) r += ks_gain(offer, C, &g_pend[i]); } } else if (g_pend[i].kind == 2) { if (g_pend[i].absorber == cid) r += g_pend[i].gain; } else if (g_pend[i].absorber == cid) r -= g_pend[i].cost; else if (g_pend[i].retainer == cid) r += g_pend[i].weekly; } return r; }
/* ---- 0x9B1990 annual salary change for C from an offer ---- */
typedef int (__fastcall *sd_fn)(void*, void*, void*, int);
static sd_fn g_sd;
static int __fastcall sd_wrap(void* offer, void* edx, unsigned char* C, int u) {
    if (g_ps_src) pend_sync(offer); int r = g_sd(offer, edx, C, u); if (!g_ret_on || !g_npend || !C) return r; int cid = *(int*)(C + 8);
    for (int i = 0; i < g_npend; i++) if (g_pend[i].offer == offer && (g_pend[i].kind || offer_has(offer, g_pend[i].pid)) && (!g_pend[i].kind || (g_pend[i].kind == 2 && g_pend[i].absorber == cid))) { int a = (int)((long long)g_pend[i].weekly * 52 * g_pend[i].pct / 100); r += (g_pend[i].retainer == cid) ? a : -a; } return r; }
/* ---- 0x9A6E00 AI offer builder: retry a cap failure with retention ---- */
typedef void (__fastcall *ob_fn)(void*, void*, void*, void*, void*, int, int);
typedef char (__stdcall *capok_fn)(void**, void*, int*, void*);
typedef void (__fastcall *addpk_fn)(void*, void*, void*, void*, int);
typedef int (__fastcall *b15_fn)(void*, void*, void*, int, int);
static ob_fn g_ob; static int g_in_dump; static int g_ntc_ask = 1; static unsigned g_ntc_ask_yes, g_ntc_ask_no; static char (__fastcall *g_waive_hook)(void*, void*, void*, void*);
static int club_human(unsigned char* club) { if (!club || !readable(club, 0xA0)) return 1; unsigned char* gm = *(unsigned char**)(club + 0x9C); return gm && readable(gm, 0x44) && (*(unsigned*)(gm + 0x40) & 0x20); }
/* does a person run this part of the club today? what: 0 = contracts of his own players, 1 = offers to others and trades. A manager on vacation (record +0x97971, not the short absence
   +0x97B62 the game uses while it works) leaves it to his staff when his vacation options say so: +0x97B68 "renew contracts" 0 = all expiring, +0x97B67 "make offers for" 0 = reasonable players */
static int g_vac_on = 1;
static int club_run_by_human(unsigned char* club, int what) { if (!club_human(club)) return 0; if (!g_vac_on || !club || !readable(club, 0xA0)) return 1; unsigned char* gm = *(unsigned char**)(club + 0x9C); if (!gm || !readable(gm, 0x84) || gm[0x80] != 1) return 1;
    unsigned char* H = *(unsigned char**)VA(0xFA2554); if (!H || !readable(H, 0x18)) return 1; int slot = ((int (__fastcall *)(void*, void*))VA(0x6EEA40))(gm, 0); unsigned char** a = *(unsigned char***)H; if (slot < 0 || slot >= 30 || slot >= *(int*)(H + 4) || !a || !readable(a + slot, 4)) return 1;
    unsigned char* r = a[slot]; return !r || !readable(r + 0x97970, 0x100) || !r[0x97971] || r[0x97B62] || r[what ? 0x97B67 : 0x97B68] != 0; }
/* who picks the team of a person's club today (out/VACLINE1_MAP.md)? On vacation, or with "team selection" (+0x97B66) left to the staff, it is the head coach, and he does it like every other coach. On vacation the GM's staff looks after
   the roster too (the engine's own daily look 0x751760 does so already). A line place he has filled himself is his: then the club stays a person's, on vacation too. [coach] staff_when_away=1 */
static int g_vl_on = 1; static unsigned char* vl_rec(unsigned char* club) { unsigned char* gm = *(unsigned char**)(club + 0x9C); if (!gm || !readable(gm, 0x84) || gm[0x80] != 1) return 0; unsigned char* H = *(unsigned char**)VA(0xFA2554); if (!H || !readable(H, 0x18)) return 0; int slot = ((int (__fastcall *)(void*, void*))VA(0x6EEA40))(gm, 0); unsigned char** a = *(unsigned char***)H; if (slot < 0 || slot >= 30 || slot >= *(int*)(H + 4) || !a || !readable(a + slot, 4)) return 0; unsigned char* r = a[slot]; return r && readable(r + 0x97970, 0x200) ? r : 0; }
/* a person on vacation whose option for offers is "Reject all" (+0x97B63 = 1): nobody sells his men, whatever the option for making offers says. [trades] away_keep=1 */
static int g_vl_keep = 1; static int club_keeps_men(unsigned char* club) { if (!g_vl_keep || !club_human(club) || !readable(club, 0x260)) return 0; unsigned char* r = vl_rec(club); return r && r[0x97971] && !r[0x97B62] && r[0x97B63] == 1; }
static int club_roster_human(unsigned char* club) { if (!club_human(club)) return 0; unsigned char* r = g_vl_on && club && readable(club, 0x260) ? vl_rec(club) : 0; return !r || !r[0x97971] || r[0x97B62]; }
int* su_lines(unsigned char* me, unsigned char* club, int* own);   /* qol.inc */
/* whose lines are they? A manager who is there and coaches the games himself has made them himself, whatever "use current team selection" says. [lines] self_keeps=1 */
static int g_vl_self = 1; static int vl_self(unsigned char* club) { unsigned char* r = g_vl_self && g_vl_on && club && readable(club, 0x260) && club_human(club) ? vl_rec(club) : 0; return r && !r[0x97971] && !r[0x97972] && !r[0x97B61]; }
static int club_lines_human(unsigned char* club) { if (!club_human(club)) return 0; unsigned char* r = g_vl_on && club && readable(club, 0x260) ? vl_rec(club) : 0; if (!r) return 1; if (vl_self(club)) return 1; int own = 1; const int* L = su_lines(*(unsigned char**)(club + 0x9C), club, &own); if (!own) return 0; if (!r[0x97971] || r[0x97B62] || !L) return 1; for (int s = 0; s < 64; s++) if (L[s] > 0) return 1; return 0; }
static void __fastcall ob_wrap0(unsigned char* offer, void* edx, unsigned char* bidder, unsigned char* seller, unsigned char* target, int a4, int a5);
static int hu_coach(unsigned char* club), hu_self(unsigned char* club);   /* human.inc: his head coach chooses / the manager does */
static int wv_room(unsigned char* club, int mn, int cap); static int club_is_nhl(unsigned char* club);
/* a third club keeps a quarter for a draft pick when half is not enough (kind 2). It needs the room, a free slot and no race of its own to run; the pick changes hands in ret_commit */
static int pick_in_offer(unsigned char* of, int yr, int rd, int orig) { unsigned char* l = *(unsigned char**)(of + 0x10); if (!l || !readable(l, 8)) return 0; unsigned char* nd = *(unsigned char**)(l + 4); int g = 0; while (nd && readable(nd, 12) && g++ < 24) { unsigned char* o = *(unsigned char**)nd; if (o && readable(o, 0x20) && *(unsigned short*)(o + 0x1C) == yr && o[0x14] == rd && *(int*)(o + 0x10) == orig) return 1; nd = *(unsigned char**)(nd + 8); } return 0; }
static unsigned char* pick_find(int owner, int yr, int rd, int orig) { unsigned char* dm = *(unsigned char**)VA(0xFA2534); if (!dm || !readable(dm, 0x58)) return 0; unsigned char* a = *(unsigned char**)(dm + 0x4C); int n = *(int*)(dm + 0x54), id = *(int*)VA(0xF814B4); if (!a || n <= 0 || n > 20000 || !readable(a, n * 20)) return 0;
    for (int i = 0; i < n; i++, a += 20) if (*(short*)(a + 6) == owner && *(unsigned short*)(a + 8) == yr && a[0x10] == rd && *(int*)(a + 0xC) == id && !a[0x12] && (orig < 0 || *(short*)(a + 4) == orig)) return a; return 0; }
static int g_ret_third;   /* [retain] third_club=0. The agreement of 2025 ended these deals: a contract cannot be retained again within 75 regular season days of the first time */
static int ret_broker(unsigned char* offer, unsigned char* bidder, unsigned char* seller, unsigned char* c, int pid, int weekly, int cap) { if (!g_ret_third || g_npend >= MAXPEND || ret_times(pid) >= 1) return 0; int wr = weekly / 4, n = 0, yr = g_season_year + 1; unsigned char** v = tbl_vec(6, &n); if (!v) return 0; double owed = wr * 52.0 * season_left_x100(c) / 100.0; int rd = owed < 700000 ? 5 : owed < 1500000 ? 4 : 3; unsigned char* k = 0;
    for (int t = 0; t < 3 && !k; t++) { int r = t == 0 ? rd : t == 1 ? rd - 1 : rd + 1; if (r < 2) continue; k = pick_find(*(int*)(bidder + 8), yr, r, -1); if (k && pick_in_offer(offer, yr, r, *(short*)(k + 4))) k = 0; } if (!k) return 0;
    unsigned char* best = 0; int bs = 0; for (int i = 0; i < n; i++) { unsigned char* b = v[i]; if (!b || b == bidder || b == seller || !readable(b, 0x258) || !club_is_nhl(b) || club_human(b)) continue; int tot = 0; if (ret_count(*(int*)(b + 8), &tot) >= 3 || (tot + wr) * 52.0 > cap * 0.15) continue; int room = wv_room(b, 850000, cap); if (room > wr * 52 * 3 && room > bs) { bs = room; best = b; } } if (!best) return 0;
    pend_t* p = &g_pend[g_npend++]; memset(p, 0, sizeof *p); p->offer = offer; p->kind = 2; p->pid = pid; p->retainer = *(int*)(best + 8); p->absorber = *(int*)(bidder + 8); p->pct = 25; p->weekly = weekly; p->gain = ret_cost(wr, c) / 2; p->py = yr; p->pd = *(int*)(k + 0xC); p->pr = k[0x10]; p->po = *(short*)(k + 4); return 1; }
static void __fastcall ob_wrap(unsigned char* offer, void* edx, unsigned char* bidder, unsigned char* seller, unsigned char* target, int a4, int a5) { unsigned long long t0 = __rdtsc(); ob_wrap0(offer, edx, bidder, seller, target, a4, a5); g_cyc_ob += __rdtsc() - t0; g_cnt_ob++; }
/* v1.47, October to January: 436 builds came as far as a price with a retained share and the seller said no to every one, although in 78 the buyer had enough left to pay him: the engine's own routine (0x9AFAB0) adds nothing to a
   deal of this size. deadline.inc finds the picks now, as it does for June. How many: ret_ready */
static int ret_ready(unsigned char* target, unsigned char* seller); static int ret_left(unsigned char* c); static int ret_ai(unsigned char* P, unsigned char* c, unsigned char* S, unsigned char* B, double room); static int td_pay(unsigned char* o, unsigned char* from, unsigned char* to, double need, int first); static unsigned g_ret_paid; static int g_ret_done, g_ret_dy = -1; static void ret_phase(void); static void ret_say(unsigned char* P, unsigned char* club, int seasons, const char* why);
static int ic_man(unsigned char* P);   /* icons.inc: asked too, clause or not */
static void __fastcall ob_wrap0(unsigned char* offer, void* edx, unsigned char* bidder, unsigned char* seller, unsigned char* target, int a4, int a5) {
    cache_reset_now(); if (!g_in_dump && g_npend) pend_drop(offer);   /* a fresh build on this object: forget anything left from an older offer at the same address */
    g_ob(offer, edx, bidder, seller, target, a4, a5);
    if (g_ntc_ask && offer && target && bidder && offer[0x44] != 3 && offer[0x44] != 4 && !club_run_by_human(seller, 1) && readable(target, 0x80)) {   /* the seller's GM asks a clause player first */
        unsigned char* c0 = main_contract(target); if (c0 && (c0[0xCB] == 1 || ic_man(target)) && g_waive_hook) { void* tm = *(void**)VA(0xFA25A4); if (!g_waive_hook(tm, 0, target, bidder)) { offer[0x44] = 3; g_ntc_ask_no++; if (g_log) fprintf(g_log, "NTCASK pid=%d seller=%d buyer=%d -> refused\n", *(int*)(target + 8), *(int*)(seller + 8), *(int*)(bidder + 8)); return; } g_ntc_ask_yes++; } }
    if (!g_ret_on || !g_ret_ai || !offer || !target || !bidder || !seller || offer[0x44] != 3 || club_run_by_human(bidder, 1) || club_run_by_human(seller, 1)) return;
    if (!club_is_nhl(bidder) || !club_is_nhl(seller)) return;
    capok_fn capok = (capok_fn)VA(0x7AE090); int why = 0; void* who = 0; void* op = offer;
    if (capok(&op, bidder, &why, &who) || why != 0x35) return;
    unsigned char* c = main_contract(target); if (!c) return; int weekly = *(int*)(c + 0x3C); if (weekly <= 0) return;
    int pid = *(int*)(target + 8), sid = *(int*)(seller + 8), tot = 0, cnt = ret_count(sid, &tot), cap = ret_capnow();
    g_ret_tried++; int want = ret_ai(target, c, seller, bidder, wv_room(bidder, 0, cap)); if (!want) { g_ret_rej++; return; }
    if (cnt >= 3 || ret_times(pid) >= (g_ret_third ? 2 : 1)) { g_ret_rej++; if (g_log) fprintf(g_log, "RETX pid=%d seller=%d slots=%d times=%d\n", pid, sid, cnt, ret_times(pid)); return; }
    for (int step = 0; step < (g_ret_third ? 3 : 2); step++) { if (step == 1 && (want == 50 || ret_left(c) > 1)) break; int pct = step ? 50 : want, n0 = g_npend;   /* 25%, 50%, and 50% with a third club keeping another quarter */
        int wr = (int)((long long)weekly * pct / 100); if ((long long)(tot + wr) * 52 > (long long)cap * 15 / 100) { if (g_log) fprintf(g_log, "RETX pid=%d seller=%d pct=%d over 15%% of cap (cap=%d retained=%d new=%d)\n", pid, sid, pct, cap, tot * 52, wr * 52); break; }
        if (g_npend >= MAXPEND) return; pend_t* pr = &g_pend[g_npend++]; memset(pr, 0, sizeof *pr); pr->offer = offer; pr->pid = pid; pr->retainer = sid; pr->pct = pct; pr->weekly = weekly; pr->cost = ret_cost(wr, c); pr->absorber = *(int*)(bidder + 8); pr->gain = pr->cost * 9 / 10; if (wv_room(seller, 850000, cap) > 8000000) pr->cost = pr->cost * 7 / 10;   /* room it does not need is cheap to give; to the buyer it is what makes the deal possible */
        if (step == 2 && !ret_broker(offer, bidder, seller, c, pid, weekly, cap)) { g_npend = n0; break; }
        why = 0; op = offer; int ok_b = capok(&op, bidder, &why, &who); why = 0; op = offer; int ok_s = ok_b && capok(&op, seller, &why, &who); int gain = pr->gain + (step == 2 ? g_pend[g_npend - 1].gain : 0);
        if (ok_b && ok_s) {
            offer[0x44] = 0; ((addpk_fn)VA(0x9AFAB0))(offer, 0, seller, bidder, 0);           /* the buyer adds picks until the seller is paid */
            int vs = g_dv(offer, 0, seller, &why, &who, 0, 0); vs -= pr->cost; int vb = g_dv(offer, 0, bidder, &why, &who, 0, 0); if (vb != -1000000) vb += gain;
            int mb = ((b15_fn)VA(0x9B15F0))(offer, 0, bidder, 0, 0), paid = 0;
            if (vs <= 0 && step < 2 && vb != -1000000 && (double)vs + vb > -0.10 * mb && ret_ready(target, seller) && td_pay(offer, bidder, seller, -(double)vs + 500, 0)) { paid = 1; g_ret_paid++; vs = g_dv(offer, 0, seller, &why, &who, 0, 0) - pr->cost; vb = g_dv(offer, 0, bidder, &why, &who, 0, 0); if (vb != -1000000) vb += gain; }
            pend_t* tp = &g_pend[g_npend - 1]; if (vs > 0 && vb != -1000000 && vb >= -(mb * 15 / 100) && !(step == 2 && pick_in_offer(offer, tp->py, tp->pr, tp->po))) {   /* the third club's pick must not have gone into the deal itself */ g_ret_made++; if (g_log) fprintf(g_log, "RETP%s offer=%p pid=%d seller=%d buyer=%d pct=%d weekly=%d cost=%d vs=%d vb=%d\n", step == 2 ? " (third club)" : "", (void*)offer, pid, sid, *(int*)(bidder + 8), pct, weekly, pr->cost, vs, vb); return; }
            if (g_log) fprintf(g_log, "RETX pid=%d seller=%d buyer=%d pct=%d cost=%d vs=%d vb=%d mb=%d%s\n", pid, sid, *(int*)(bidder + 8), pct, pr->cost, vs, vb, mb, paid ? " paid" : "");
            offer[0x44] = 3; if (paid) { g_npend = n0; break; } }   /* the picks are in it: no second try on this sheet */
        else if (g_log) fprintf(g_log, "RETX pid=%d seller=%d buyer=%d pct=%d cap ok buyer=%d seller=%d why=%d\n", pid, sid, *(int*)(bidder + 8), pct, ok_b, ok_s, why);
        g_npend = n0; if (step == 1 && ok_b) break; }   /* half was enough for the cap: a third club would only cost more */
    g_ret_rej++; }

/* ---- v0.87 cap dumps: ROSTER_MANAGER::trim_roster_for_salary_cap 0x755C00 offers a player to every club that would use him. Stock, the taker must
   pay for him and the dumping club never adds a sweetener. Now an overpaid contract costs the taker (overpay x seasons left), the dumper values the
   relief, the dumper adds picks (engine routine 0x9AFAB0) when the taker needs paying, and a taker may give nothing back (NOP 0x756B2E). ---- */
static unsigned g_dump_n, g_dump_sw;
static int td_need(unsigned char* club); static double dump_window(unsigned char* club);   /* deadline.inc */
static double market_annual(unsigned char* P) {   /* rough market salary from current ability and age (annual $) */
    unsigned char* pd = *(unsigned char**)(P + 0x24); int ca = (pd && readable(pd, 0x10)) ? *(short*)(pd + 0xC) : 130; double m = 1.0e6 * exp((ca - 120) / 31.5);
    int age = person_age_r(P); if (age >= 35) m *= 0.65; else if (age >= 32) m *= 0.8; return m; }
static double market_value(unsigned char* P, int cap); static int g_dump_over;   /* what he is paid too much, a year */
static int dump_cost(unsigned char* P, unsigned char* c) { double aav = *(int*)(c + 0x3C) * 52.0, w = market_annual(P); { double m = market_value(P, ret_capnow()); if (m > w) w = m; } double over = aav - w; g_dump_over = 0; if (over <= aav * 0.1) return 0; g_dump_over = (int)over;
    int cap = ret_capnow(); double U = over * (season_left_x100(c) / 100.0) * 80.0 / cap; return U > 0 ? (int)(28000 * pow(U, 0.75)) : 0; }   /* a bad contract weighs what it did */
/* what getting rid of him is worth to his club. It was 1.2 x the taker's burden for all the years left: 248k for Marchand, four times his value, so Florida said yes to nothing. Now only the money
   it has to shed (its room below zero), for one season; in summer, and for a seller, also up to 2.5M it would like to have; a contender never counts more than nine tenths of what the player is worth to it, so it wants something back */
static int dump_relief(unsigned char* offer, unsigned char* P, unsigned char* seller, int burden) { int cap = ret_capnow(); double shed = -(double)wv_room(seller, 0, cap), v = 0, win = dump_window(seller), yrs = 1; int summer = g_doy >= 152 && g_doy < 258; if (summer || win < -0.35) { double w = g_dump_over < 2500000 ? g_dump_over : 2500000; if (shed < w) shed = w; if (summer) yrs = 2; } if (shed > g_dump_over) shed = g_dump_over; int need = td_need(seller); if (need > 0) { unsigned char* c = main_contract(P); double hit = c ? *(int*)(c + 0x3C) * 52.0 : 0, w = hit < need ? hit : need; if (shed < w) shed = w; }   /* before July 1 the whole pay counts, not only what he is paid too much: the room is for somebody else */ if (shed <= 0) return 0; double r = 28000 * pow((shed + 250000) * yrs * 80.0 / cap, 0.75); if (!need && r > burden * 1.2) r = burden * 1.2;
    if (win > 0.25 && !need) { int why = 0, cat = 0; v = ((pv_fn)VA(0x9AB490))(offer, 0, P, seller, &why, &cat, 0, 0); if (v > 0 && r > v * 0.9) r = v * 0.9; } return (int)r; }
/* stock asked "does the taker give anything?" (0x756B2C) before it filed the offer. That test is gone (a taker may give nothing), and with it the only check that the offer was built at all:
   a failed build (status 3) was filed as a gift. Florida gave Marchand to Boston for nothing in October that way. */
static char __stdcall dump_capok(void** of, void* club, int* why, void* who) { unsigned char* o = of ? *(unsigned char**)of : 0; if (o && (o[0x44] == 3 || o[0x44] == 4 || !offer_assets(o))) { if (g_npend) pend_drop(o); return 0; } return ((capok_fn)VA(0x7AE090))(of, club, why, who); }
static void __fastcall dumpob_wrap(unsigned char* offer, void* edx, unsigned char* bidder, unsigned char* seller, unsigned char* target, int a4, int a5) {
    if (g_npend) pend_drop(offer); pend_t* pr = 0; unsigned char* c = (g_ret_on && target) ? main_contract(target) : 0; int cost = c ? dump_cost(target, c) : 0;
    if (cost > 0 && g_npend < MAXPEND && bidder && seller) { pr = &g_pend[g_npend++]; memset(pr, 0, sizeof *pr); pr->offer = offer; pr->kind = 1; pr->pid = *(int*)(target + 8); pr->retainer = *(int*)(seller + 8); pr->absorber = *(int*)(bidder + 8); pr->cost = cost; pr->weekly = dump_relief(offer, target, seller, cost); }
    g_in_dump = 1; ob_wrap(offer, edx, bidder, seller, target, a4, a5); g_in_dump = 0;
    if (offer[0x44] == 3 || offer[0x44] == 4 || !target || !offer_has(offer, *(int*)(target + 8))) { offer[0x44] = 4; if (g_npend) pend_drop(offer); return; }   /* 4 = the engine leaves it alone (0x756B22) */ if (!pr) return; g_dump_n++;
    int why = 0; void* who = 0; int vb = g_dv(offer, 0, bidder, &why, &who, 0, 0);
    if (vb != -1000000) { vb -= cost; if (vb <= 0) { ((addpk_fn)VA(0x9AFAB0))(offer, 0, bidder, seller, 0); g_dump_sw++; } }
    if (!td_even(offer, bidder, seller, target)) { if (g_log) fprintf(g_log, "DUMP refused pid=%d from=%d to=%d cost=%d: too good to be given away\n", pr->pid, pr->retainer, pr->absorber, cost); offer[0x44] = 4; pend_drop(offer); return; }
    if (g_log) fprintf(g_log, "DUMP offer=%p pid=%d from=%d to=%d cost=%d relief=%d taker_v=%d\n", (void*)offer, pr->pid, pr->retainer, pr->absorber, cost, pr->weekly, vb); }

/* human GM retention (until there is an on-screen control): set in ehm_modern.ini before pressing Offer, and back to 0 after.
   [retain] human_retain_pct = 25/50: your club keeps that share of the first player you send (the AI values him cheaper, your offer is worth more).
   [retain] human_ask_pct = 25/50: you ask the AI club to keep that share of the first player you get (it charges for it: your offer is worth less). */
/* a place counts from the moment it is offered: five offers on one evening, each with half kept, used to make five kept contracts. The same man offered to several clubs is one place */
static int ret_open(int club, int pid, unsigned char* of, int* weekly) { int seen[MAXPEND], n = 0; *weekly = 0; for (int i = 0; i < g_npend; i++) { pend_t* p = &g_pend[i]; if (p->kind || p->retainer != club || p->pid == pid || p->offer == of) continue; int k = 0; while (k < n && seen[k] != p->pid) k++; if (k < n) continue; seen[n++] = p->pid; *weekly += (int)((long long)p->weekly * p->pct / 100); } return n; }
static void human_retention(unsigned char* of) { if (g_ks_sent) return;   /* the page has the shares */
    int prop = *(int*)(of + 0x20), recv = *(int*)(of + 0x1C); unsigned char* pc = find_by_id(6, prop); if (!pc || !club_human(pc)) return;
    int keep = GetPrivateProfileIntA("retain", "human_retain_pct", 0, g_ini), ask = GetPrivateProfileIntA("retain", "human_ask_pct", 0, g_ini); if (keep <= 0 && ask <= 0) return;
    unsigned char* lst = *(unsigned char**)(of + 8); if (!lst || !readable(lst, 8)) return; unsigned char* nd = *(unsigned char**)(lst + 4); int g = 0, done_k = 0, done_a = 0;
    while (nd && readable(nd, 12) && g++ < 24) { unsigned char* ob = *(unsigned char**)nd; if (ob && readable(ob, 0x14)) { int fr = *(int*)(ob + 4), pid = *(int*)(ob + 0x10);
            int pct = 0, ret = 0; if (fr == prop && keep > 0 && !done_k) { pct = keep; ret = prop; done_k = 1; } else if (fr == recv && ask > 0 && !done_a) { pct = ask; ret = recv; done_a = 1; }
            if (pct && pend_find(of, pid)) pct = 0; if (pct) { if (pct > 50) pct = 50; unsigned char* P = find_by_id(9, pid); unsigned char* c = P ? main_contract(P) : 0;
                unsigned char* rc_ = find_by_id(6, ret); int no = !c || !rc_ ? RR_NHL : ret_rule(P, c, rc_, pct), open_ = 0; if (!no) { int wo, wt; open_ = ret_open(ret, pid, of, &wo); int have = ret_count(ret, &wt); if (open_ && have + open_ >= 3) no = RR_SLOTS; else if (open_ && (wo + wt + (double)ret_base(pid, c) * pct / 100) * 52 > ret_capnow() * 0.15) no = RR_CAP; else open_ = 0; } int longer = c && ret != prop && ret_left(c) > 2;   /* a computer club does not block a place for three seasons and more */
                if (c && !no && !longer && g_npend < MAXPEND) {
                    pend_t* pr = &g_pend[g_npend++]; memset(pr, 0, sizeof *pr); pr->offer = of; pr->pid = pid; pr->retainer = ret; pr->pct = pct; pr->weekly = ret_base(pid, c); pr->cost = ret == prop ? 0 : ret_cost(pr->weekly * pct / 100, c);
                    if (g_log) fprintf(g_log, "RETH offer=%p pid=%d retainer=%d pct=%d cost=%d (human %s)\n", (void*)of, pid, ret, pct, pr->cost, ret == prop ? "keeps" : "asks"); }
                else { if (g_log) fprintf(g_log, "RETH pid=%d retainer=%d pct=%d refused: %s%s\n", pid, ret, pct, longer ? "too many seasons left" : RR_TEXT[no], open_ ? " (open offers count)" : ""); char why_[160]; snprintf(why_, sizeof why_, "%s%s", RR_TEXT[no], open_ ? ", counting the offers that are still open" : ""); ret_say(P, rc_, longer && !no ? ret_left(c) : 0, why_); } } }
        nd = *(unsigned char**)(nd + 8); } }
/* ---- offer bookkeeping: 0x79E7D0 copies the offer into the trade manager (re-key), 0x7BD750 removes one ---- */
/* on the day of a load the shares of open offers are read back only when the next day begins. An offer sent before that lost its share, and a deal he said yes to before that went through without anybody keeping a dollar */
static void career_begin(void);   /* savestate.inc */
static void ret_begin(void) { if (g_load_pending && g_ret_on) career_begin(); }
typedef int (__fastcall *add_fn)(void*, void*, void*, int);
static add_fn g_addof;
static int __fastcall addof_wrap(unsigned char* tm, void* edx, unsigned char* offer, int x) {
    { void ve_offer(unsigned char*); ve_offer(offer); } ret_begin(); cache_reset_now(); unsigned char* s0 = g_ps_src; int d0 = g_ps_done; g_ps_src = g_ps_on && g_npend ? offer : 0; g_ps_done = 0; int r = g_addof(tm, edx, offer, x), moved = g_ps_src && g_ps_done; g_ps_src = s0; g_ps_done = d0; if (!offer || !tm) return r;   /* also with no other share open: a person's request was only read when there was one */
    int id = *(int*)(offer + 0x38); unsigned char** arr = *(unsigned char***)tm; unsigned char* nw = (arr && id >= 0 && id < 100000 && readable(arr + id, 4)) ? arr[id] : 0;
    if (nw && nw != offer && !moved) pend_drop(nw);   /* the engine's new copy may stand where an older offer was freed */
    for (int i = 0; i < g_npend; i++) if (g_pend[i].offer == offer) { if (nw) g_pend[i].offer = nw; else g_pend[i] = g_pend[--g_npend], i--; }
    if (nw && g_ret_on && g_ini[0] && readable(nw, 0x54)) human_retention(nw);
    if (nw) fd_tell(nw); return r; }
typedef int (__fastcall *rm_fn)(void*, void*, void*);
static rm_fn g_rmof;
static int __fastcall rmof_wrap(void* tm, void* edx, void* offer) { if (g_npend) pend_drop(offer); return g_rmof(tm, edx, offer); }
/* ---- trade carried out (called from the H_TRADEDONE observer, before the engine moves players) ---- */
static void ret_commit(unsigned char* offer) {
    if (!offer) return; ret_begin(); if (g_ps_src) pend_sync(offer); if (!g_npend) return;
    for (int i = 0; i < g_npend; i++) { pend_t* pr = &g_pend[i]; if (pr->offer != offer || pr->kind == 1 || (!pr->kind && !offer_has(offer, pr->pid))) continue;
        if (pr->kind == 2) { unsigned char *k = pick_find(pr->absorber, pr->py, pr->pr, pr->po), *b = find_by_id(6, pr->retainer); if (!k || !b) { if (g_log) fprintf(g_log, "RETAIN third club: pick gone pid=%d\n", pr->pid); continue; } ((void (__stdcall*)(void*, void*))VA(0x6D1D30))(k, b); if (g_log) fprintf(g_log, "RETAIN third club=%d gets pick rd=%d yr=%d orig=%d from=%d\n", pr->retainer, pr->pr, pr->py, pr->po, pr->absorber); }
        unsigned char* club = find_by_id(6, pr->retainer); unsigned char* P = find_by_id(9, pr->pid); unsigned char* c = P ? main_contract(P) : 0;
        if (club && c) { int annual = (int)((long long)ret_base(pr->pid, c) * 52 * pr->pct / 100); int end = *(unsigned short*)(c + 0xD7);
            typedef void (__stdcall *dcadd_fn)(void*, int, int, int); ((dcadd_fn)VA(0x6E4540))(club, 1, end, annual);
            int n = 0; unsigned char* a = dc_list(&n); if (a && n > 0) { unsigned char* e = a + (n - 1) * 16; if (e[0] == 1 && *(int*)(e + 4) == pr->retainer) { e[1] = pr->pid & 255; e[2] = (pr->pid >> 8) & 255; e[3] = (pr->pid >> 16) & 255; } }
            ret_phase(); g_ret_done++; if (!pr->kind) ks_done(club, P, c, annual); if (g_log) fprintf(g_log, "RETAIN pid=%d club=%d pct=%d annual=%d end=%d seasons=%d buyer=%d\n", pr->pid, pr->retainer, pr->pct, annual, end, ret_left(c), *(int*)(offer + 0x1C) == pr->retainer ? *(int*)(offer + 0x20) : *(int*)(offer + 0x1C)); }
        else if (g_log) fprintf(g_log, "RETAIN failed pid=%d club=%d (lookup)\n", pr->pid, pr->retainer); }
    pend_drop(offer); }
/* log only: what a deal was last worth to a club, found again by the two clubs and the main player (auditlog.inc) */
static struct { int a, b, t, club, v; } g_au_dv[512]; static unsigned au_dv_h(unsigned char* o, int club) { return ((unsigned)*(int*)(o + 0x1C) * 31u + (unsigned)*(int*)(o + 0x20) * 17u + (unsigned)*(int*)(o + 0x24) * 2654435761u + (unsigned)club) % 512u; }
static int au_dv_get(unsigned char* o, int club, int* v) { unsigned h = au_dv_h(o, club); if (g_au_dv[h].a != *(int*)(o + 0x1C) || g_au_dv[h].b != *(int*)(o + 0x20) || g_au_dv[h].t != *(int*)(o + 0x24) || g_au_dv[h].club != club) return 0; *v = g_au_dv[h].v; return 1; }
static int ntdp_notrade(void* offer);      /* ntdp.inc */
int jt_says(void* offer, unsigned char* C);   /* juniortrades.inc */
static int __fastcall dv_audit(void* offer, void* edx, unsigned char* C, void* why, void* person, int a4, int a5) { if (ntdp_notrade(offer)) { if (why) *(int*)why = 0x3A; if (person) *(int*)person = *(int*)((unsigned char*)offer + 0x24); return -1000000; } { int j = jt_says(offer, C); if (j) { if (why) *(int*)why = 0; return j; } } int r = dv_wrap(offer, edx, C, why, person, a4, a5); if (g_log && r != -1000000 && C && offer) { unsigned char* o = (unsigned char*)offer; int club = *(int*)(C + 8); unsigned h = au_dv_h(o, club);
    g_au_dv[h].a = *(int*)(o + 0x1C); g_au_dv[h].b = *(int*)(o + 0x20); g_au_dv[h].t = *(int*)(o + 0x24); g_au_dv[h].club = club; g_au_dv[h].v = r; } return r; }
static void retain_install(void) {
    if (!g_ini[0]) return; g_ret_on = GetPrivateProfileIntA("retain", "enabled", 1, g_ini); g_ret_ai = GetPrivateProfileIntA("retain", "ai_offers", 1, g_ini); g_ret_third = GetPrivateProfileIntA("retain", "third_club", 0, g_ini) != 0;
    g_ret_k = GetPrivateProfileIntA("retain", "cost_k", 17000, g_ini); g_ks_val = GetPrivateProfileIntA("retain", "value", 1, g_ini) != 0; if (!g_ret_on) { logf_("retained salary: off"); return; }
    static const unsigned char s_b465[8] = {0x83,0xEC,0x08,0x53,0x8B,0x5C,0x24,0x14}, s_pv[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}, s_dv[7] = {0x83,0xEC,0x70,0x33,0xC0,0x53,0x55},
        s_sd[8] = {0x51,0x53,0x55,0x56,0x8B,0x74,0x24,0x14}, s_ob[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}, s_add[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}, s_rm[7] = {0x53,0x55,0x56,0x8B,0x74,0x24,0x10},
        s_wage[6] = {0x01,0x77,0x0C,0x01,0x77,0x10};
    g_b465 = (b465_fn)detour(0x746540, s_b465, 8, (void*)b465_wrap, "cap hit 0xB46540 (retained share)");
    { unsigned char* t = VA(0x42596A); DWORD old; if (memcmp(t, s_wage, 6) == 0 && VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) { g_wage_back = VA(0x425970); t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)wage_stub - (t + 5)); t[5] = 0x90; VirtualProtect(t, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 6); logf_("patch weekly pay 0x42596A (retained share): OK"); } else logf_("patch weekly pay: bytes differ, skipped"); }
    if (!g_b465) { g_ret_ai = 0; return; }
    g_pv = (pv_fn)detour(0x5AB490, s_pv, 6, (void*)pv_wrap, "player trade value 0x9AB490 (retained contract)");
    g_ps_on = GetPrivateProfileIntA("retain", "at_once", 1, g_ini) != 0; g_dv = (dv_fn)detour(0x5A8C00, s_dv, 7, (void*)dv_audit, "deal value 0x9A8C00 (retention cost)");
    g_sd = (sd_fn)detour(0x5B1990, s_sd, 8, (void*)sd_wrap, "trade salary change 0x9B1990");
    g_addof = (add_fn)detour(0x39E7D0, s_add, 6, (void*)addof_wrap, "add trade offer 0x79E7D0");
    g_rmof = (rm_fn)detour(0x3BD750, s_rm, 7, (void*)rmof_wrap, "remove trade offer 0x7BD750");
    if (g_pv && g_dv && g_sd && g_addof && g_rmof) g_ob = (ob_fn)detour(0x5A6E00, s_ob, 6, (void*)ob_wrap, "AI trade builder 0x9A6E00 (retention retry)");
    if (!g_ob) { g_ret_ai = 0; return; }
    if (GetPrivateProfileIntA("retain", "fix_contract_sum", 1, g_ini)) {   /* engine bug in 0x9A8C00: each side's contract money is overwritten per player (mov) instead of summed (add) */
        static const unsigned RV[2] = { 0x9A908D, 0x9A9093 }, OFF[2] = { 0x20, 0x34 }; int ok = 0;
        for (int i = 0; i < 2; i++) { unsigned char* t = VA(RV[i]); DWORD old; if (t[0] == 0x89 && t[1] == 0x44 && t[2] == 0x24 && t[3] == OFF[i] && VirtualProtect(t, 1, PAGE_EXECUTE_READWRITE, &old)) { t[0] = 0x01; VirtualProtect(t, 1, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 1); ok++; } }
        logf_("patch trade value: sum every player's contract money per side (0x9A908D, 0x9A9093): %d of 2", ok); }
    if (GetPrivateProfileIntA("retain", "cap_dumps", 1, g_ini)) { patch_call((unsigned char*)g_exe_base, 0x356B0C, 0x5A6E00, (void*)dumpob_wrap, "cap dump offer builder (0x756B0C)"); int gate_ = patch_call((unsigned char*)g_exe_base, 0x356B47, 0x3AE090, (void*)dump_capok, "cap dump: only offers that were built (0x756B47)");
        unsigned char* t = VA(0x756B2C); DWORD old; static const unsigned char w[4] = { 0x85, 0xC0, 0x74, 0x35 }; if (gate_ && memcmp(t, w, 4) == 0 && VirtualProtect(t, 4, PAGE_EXECUTE_READWRITE, &old)) { t[2] = 0x90; t[3] = 0x90; VirtualProtect(t, 4, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 4); logf_("patch cap dump: taker may give nothing back (0x756B2E): OK"); } }
}

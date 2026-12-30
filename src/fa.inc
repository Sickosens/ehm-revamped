/* v0.90 free agency (FREE_AGENCY_MAP.md).
   1) July 1: offers made June 20-30 are all decided on July 1, offers on July 1-3 the next day (stock: each new offer restarts a 1..7 day wait, so top
      UFAs trickle out over weeks). Hook at 0x6B7126 inside schedule_decision 0x6B6920 (ESI = decision date {word day, word year, byte leap}).
   2) European (non-North-American) clubs only make realistic offers to NHL-calibre free agents: never to a prime-age regular (CA 150+, under 30) unless he
      is going home; not before July 6 unless he is going home; veterans 32+, fringe players (CA < 125) and players returning home are fine; other
      NHL-level players only now and then (25%). Call site 0x9A82A3 (AI offer to a free agent -> 0x6B7440). [free_agency] july1 / euro_realism */
static int g_fa_july1 = 1, g_fa_euro = 1; static unsigned g_fa_veto, g_fa_allow, g_fa_dates;
static void cur_date(int* doy, int* year, int* leap) { unsigned char* d = VA(0xFDA046); *doy = *(unsigned short*)d; *year = *(unsigned short*)(d + 2); *leap = d[4]; }
static int fa_top(unsigned char* P), fa_free(unsigned char* P);   /* market.inc */
__attribute__((used)) void __cdecl fa_date_adj(unsigned char* dt, int pidx) {
    if (!g_fa_july1 || !dt) return; { unsigned char* P = find_by_id(9, pidx); if (!P || !readable(P, 0x80) || P[0x77] != 0xB) return; }   /* players only */ int doy, yr, lp; cur_date(&doy, &yr, &lp); if (yr < 1900 || yr > 2200) return; int j1 = 181 + (lp ? 1 : 0); { int tp_due(int); if (doy < 364 && tp_due(pidx)) { *(unsigned short*)dt = (unsigned short)(doy == j1 - 1 ? doy : doy + 1); *(unsigned short*)(dt + 2) = (unsigned short)yr; dt[4] = (unsigned char)(lp != 0); g_fa_dates++; return; } }   /* talkprice.inc: he got the price he had named */
    /* v0.94 before July 1 only his own club can offer (no_early_signing), and the NHL re-signing window ends June 30: a decision on a June offer that
       would fall on or after July 1 is brought forward to June 30, so he re-signs or walks to free agency, like real pending UFAs */
    if (doy >= j1 - 11 && doy < j1 - 1) { int d = *(unsigned short*)dt, y = *(unsigned short*)(dt + 2); if (y > yr || (y == yr && d >= j1)) { *(unsigned short*)dt = (unsigned short)(j1 - 1); *(unsigned short*)(dt + 2) = (unsigned short)yr; g_fa_dates++; } }
    else if (doy >= j1 && doy <= j1 + 2) { int d = *(unsigned short*)dt, y = *(unsigned short*)(dt + 2); if (y == yr && d > doy + 1) { *(unsigned short*)dt = (unsigned short)(doy + 1); g_fa_dates++; } }
    else if (doy > j1 + 2 && doy <= j1 + 91 && *(unsigned short*)(dt + 2) == yr && *(unsigned short*)dt > doy + 2 && fa_top(find_by_id(9, pidx))) { *(unsigned short*)dt = (unsigned short)(doy + 2); g_fa_dates++; }   /* a good free agent answers within two days; every new offer started the engine's week again */
    else if (doy > j1 + 2 && doy <= j1 + 13 && *(unsigned short*)(dt + 2) == yr && *(unsigned short*)dt > doy + 3 && fa_free(find_by_id(9, pidx))) { *(unsigned short*)dt = (unsigned short)(doy + 2 + (pidx * 7 + doy) % 3); g_fa_dates++; }   /* the first two weeks: 2 to 4 days. Nobody signed on July 5 and 6, all men with offers of July 3 and later waited the engine's week */
    else { int d = *(unsigned short*)dt, y = *(unsigned short*)(dt + 2); if (y == yr && d > doy + 2 && d < doy + 6) { double c = ag_c(find_by_id(9, pidx), AG_PAT); if (c > 0.25) (*(unsigned short*)dt)++; else if (c < -0.25) (*(unsigned short*)dt)--; } } }   /* 3 to 5 days away: a patient agent takes a day more, a quick one a day less */
static unsigned char* g_fa_back;
__attribute__((naked)) static void fa_date_stub(void) { __asm__ volatile(
    "pushal\n\t pushl 8(%%ebp)\n\t pushl %%esi\n\t call _fa_date_adj\n\t addl $8,%%esp\n\t popal\n\t movzwl 2(%%esi),%%eax\n\t cmpw %%ax,%%bx\n\t jmp *%0\n\t" :: "m"(g_fa_back)); }
int mo_arb_wait(unsigned char* P, unsigned char* club);   /* money.inc */
static int fa_entry(unsigned char* P, unsigned char* club); /* firstdeal.inc */ int f1d_stop(unsigned char* P, unsigned char* club); int f1d_want(unsigned char* P); /* reput.inc */ int repu_stop(unsigned char* P, unsigned char* club); /* limit50.inc */ int l50_stop(unsigned char* P, unsigned char* club); /* lastdeal.inc */ int ld_done(unsigned char* P, unsigned char* club);
/* staffneed.inc */ int vs_stop(unsigned char* P, unsigned char* club, const char* w); /* youngkeep.inc */ int yk_stop(unsigned char* P, unsigned char* club, void* from); int yk_hold(unsigned char* P, unsigned char* rec); int yk_paths(void); double yk_raise(unsigned char* P, unsigned char* club); extern int g_yk_site;
/* roots.inc */ int rt_stop(unsigned char* P, unsigned char* club); double rt_hold(unsigned char* P, unsigned char* rec); int rt_homeward(unsigned char* P, unsigned char* club); int rt_going(unsigned char* P); int rt_interest(unsigned char* P, unsigned char* club, double* x, unsigned* why); double rt_draft(unsigned char* P, unsigned char* club);
static int nation_uid(void* nat) { return (nat && readable(nat, 0x10)) ? *(int*)((char*)nat + 0xC) : -1; }
typedef char (__fastcall *faoffer_fn)(void*, void*, void*, void*, void*, int, int, int, int);
static char __fastcall fa_offer_wrap(void* cm, void* edx, unsigned char* P, unsigned char* club, void* out, int tid, int mode, int dlo, int dhi) {
    faoffer_fn orig = (faoffer_fn)VA(0x6B7440);
    if (yk_paths()) { g_yk_site = 0x9A82A3; char r = orig(cm, edx, P, club, out, tid, mode, dlo, dhi); g_yk_site = 0; return r; }   /* asked in mkoff_wrap, for every caller */
    if (!g_fa_euro || !P || !club || !readable(P, 0x80) || !readable(club, 0x34)) return orig(cm, edx, P, club, out, tid, mode, dlo, dhi);
    unsigned char* comp = *(unsigned char**)(club + 0x30); int uid = (comp && readable(comp, 0x10)) ? *(int*)(comp + 0xC) : 0; int cn = nation_uid(*(void**)(club + 0x28));
    if (uid == 11000 || cn == 46 || cn == 216) return orig(cm, edx, P, club, out, tid, mode, dlo, dhi);
    unsigned char* pd = *(unsigned char**)(P + 0x24); int ca = (pd && readable(pd, 0x10)) ? *(short*)(pd + 12) : 0; if (ca < 125) return orig(cm, edx, P, club, out, tid, mode, dlo, dhi);
    int home = nation_uid(*(void**)(P + 0x1C)) == cn || nation_uid(*(void**)(P + 0x20)) == cn; int doy, yr, lp; cur_date(&doy, &yr, &lp);
    int by = *(unsigned short*)(P + 0x52), age = (yr > 1900 && by > 1900) ? yr - by : 27; int j1 = 181 + (lp ? 1 : 0), early = doy >= j1 - 30 && doy < j1 + 5;
    int veto = 0; if (!home) { if (ca >= 150 && age < 30) veto = 1; else if (early) veto = 1; else if (age < 32 && rnd(100) >= 25) veto = 1; }
    if (veto) { g_fa_veto++; if (g_log && g_fa_veto < 300) fprintf(g_log, "FAEURO veto pid=%d club=%d uid=%d ca=%d age=%d doy=%d\n", *(int*)(P + 8), *(int*)(club + 8), uid, ca, age, doy); return 0; }
    g_fa_allow++; return orig(cm, edx, P, club, out, tid, mode, dlo, dhi); }
static void fa_install(void) {
    if (!g_ini[0]) return; g_fa_july1 = GetPrivateProfileIntA("free_agency", "july1", 1, g_ini); g_fa_euro = GetPrivateProfileIntA("free_agency", "euro_realism", 1, g_ini);
    if (g_fa_july1) { unsigned char* t = VA(0x6B7126); static const unsigned char s[7] = {0x0F,0xB7,0x46,0x02,0x66,0x3B,0xD8}; DWORD old;
        if (memcmp(t, s, 7) == 0 && VirtualProtect(t, 7, PAGE_EXECUTE_READWRITE, &old)) { g_fa_back = VA(0x6B712D); t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)fa_date_stub - (t + 5)); t[5] = 0x90; t[6] = 0x90; VirtualProtect(t, 7, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 7); logf_("patch free agency: UFAs decide on July 1 (0x6B7126): OK"); }
        else logf_("patch free agency July 1: bytes differ, skipped"); }
    if (g_fa_euro) patch_call((unsigned char*)g_exe_base, 0x5A82A3, 0x2B7440, (void*)fa_offer_wrap, "free agency: realistic European offers (0x9A82A3)"); }
/* v0.92 no free-agent signings with other clubs before July 1 (NHL rule): an AI offer from a club that is NOT the player's current club to a
   player whose contract ends this summer is refused until July 1 (his own club can still re-sign him; trade contracts unaffected).
   Detour at the entry of 0x6B7440 make_offer(ECX=CM; person, club, out_contract, transfer_offer_idx, mode, double). [free_agency] no_early_signing */
static int g_fa_noearly = 1, g_fa_desire = 1, g_fa_rfa = 1; static unsigned g_fa_early_veto, g_fa_rfa_veto;
typedef char (__fastcall *mkoff_fn)(void*, void*, void*, void*, void*, int, int, int, int);
static mkoff_fn g_mkoff; static int g_ash_building;   /* offersheet.inc is building an offer sheet: the only way to another club's restricted player */
/* a plain contract offer: no transfer offer behind it, or one that is neither a trade (7) nor an offer sheet (8) */
double style_player(unsigned char* club, unsigned char* P, int* known);
int pc_no_offer(unsigned char* P, unsigned char* club);   /* fachoice.inc */ int star_no(unsigned char* P, unsigned char* club); double star_limit(unsigned char* P, unsigned char* club); double star_soft(double share); int star_years(unsigned char* P, unsigned char* club, double share, int age, int y, double worth);   /* stars.inc */
static int plain_offer(int tid) { if (tid < 0) return 1; unsigned char** tm = *(unsigned char***)VA(0xFA25A4); if (!tm || !readable(tm, 4)) return 0; unsigned char** arr = *(unsigned char***)tm; if (!arr || !readable(tm, 8) || tid >= *(int*)((char*)tm + 4) || !readable(arr + tid, 4)) return 0; unsigned char* o = arr[tid]; return o && readable(o, 0x40) && o[0x34] != 7 && o[0x34] != 8; }
static int offer_type(int tid) { unsigned char* tm = *(unsigned char**)VA(0xFA25A4); if (tid < 0 || !tm || !readable(tm, 8) || tid >= *(int*)(tm + 4)) return -1; unsigned char** arr = *(unsigned char***)tm; if (!arr || !readable(arr + tid, 4)) return -1; unsigned char* o = arr[tid]; return o && readable(o, 0x40) ? o[0x34] : -1; }
static unsigned char* rights_club(unsigned char* P, unsigned char* comp) { typedef unsigned char* (__fastcall *r_fn)(void*, void*, void*, void*); return (int)comp >= 0 ? ((r_fn)VA(0x743730))(VA(0xFD9F00), 0, P, comp) : 0; }   /* comp is the competition INDEX (the NHL's is 0 in this database: a test for non-zero switched the RFA rules off until v1.20) */
/* an NHL club does not give his first contract to a man of 20 who could not play in the ECHL yet, whatever he may become: 30 of 149 first deals of July 2027 went to men of ability 38 to 64 (the ECHL is at 80 to 84). His rights run on, or out */
static int kid_early(unsigned char* P, unsigned char* club) { if (!readable(P, 0x84) || !readable(club, 0x258) || P[0x77] != 0xB || *(unsigned short*)(P + 0x6B) > 0x780 || *(unsigned char**)(P + 0x34) == club || !club_is_nhl(club) || club_run_by_human(club, 1)) return 0; unsigned char* pd = *(unsigned char**)(P + 0x24); int a = person_age(P); return pd && readable(pd, 0x60) && a >= 16 && a <= 23 && *(short*)(pd + 12) < g_nhl_lvl - (a <= 19 ? 92 : 84); }
static char __fastcall mkoff_wrap(void* cm, void* edx, unsigned char* P, unsigned char* club, void* out, int tid, int mode, int dlo, int dhi) {
    if (P && club && plain_offer(tid) && vs_stop(P, club, "offer")) return 0;   /* staffneed.inc: what the staff of a person on vacation signs */
    if (P && club && plain_offer(tid) && kid_early(P, club)) return 0;
    if (P && club && plain_offer(tid) && rt_stop(P, club)) return 0;   /* roots.inc: he does not leave home, or he is going home */
    if (P && club && plain_offer(tid) && mo_arb_wait(P, club)) return 0;   /* money.inc */
    if (P && club && plain_offer(tid) && ld_done(P, club)) return 0;   /* lastdeal.inc: he stops after the season */
    if (P && club && plain_offer(tid) && l50_stop(P, club)) return 0;   /* limit50.inc: 50 contracts */
    if (P && club && plain_offer(tid) && f1d_stop(P, club)) return 0;   /* firstdeal.inc: an AHL or ECHL club does not renew a man the NHL wants before July is half over */
    if (P && club && plain_offer(tid) && repu_stop(P, club)) return 0;   /* reput.inc: far too good for this league, he waits */
    if (P && club && plain_offer(tid) && yk_stop(P, club, __builtin_return_address(0))) return 0;   /* youngkeep.inc: a club overseas and a man it does not get */
    if (P && club && readable(P, 0x80) && P[0x77] == 0xB && readable(club, 0x258) && club_is_nhl(club) && *(unsigned char**)(P + 0x34) != club && plain_offer(tid)) {
        unsigned char* c = main_contract(P); unsigned char* cur = *(unsigned char**)(P + 0x34); unsigned char* rc = rights_club(P, *(unsigned char**)VA(0xF7FA1C));
        if (rc != club) {   /* a club may always sign a player whose NHL rights it holds (its own draft picks and RFAs) */
            if (g_fa_noearly && c && cur && club_is_nhl(cur)) { int doy, yr, lp; cur_date(&doy, &yr, &lp); int j1 = 181 + (lp ? 1 : 0), end = *(unsigned short*)(c + 0xD7);
                if (end == yr && doy < j1) { g_fa_early_veto++; if (g_log && g_fa_early_veto < 200) fprintf(g_log, "FAEARLY veto pid=%d club=%d doy=%d\n", *(int*)(P + 8), *(int*)(club + 8), doy); return 0; } }
            if (g_fa_rfa && rc && !g_ash_building && !club_run_by_human(club, 1)) {   /* RFA / unsigned pick of another NHL club: offer sheet only. 0x6B4460 returns a byte. */
                typedef signed char (__fastcall *st_fn)(void*, void*, void*, void*); void* cm2 = *(void**)VA(0xFA252C); int st = cm2 ? ((st_fn)VA(0x6B4460))(cm2, 0, P, club) : -1;
                if (st >= 2 && st <= 4) { g_fa_rfa_veto++; if (g_log && g_fa_rfa_veto < 300) fprintf(g_log, "RFAVETO pid=%d club=%d rights=%d status=%d\n", *(int*)(P + 8), *(int*)(club + 8), *(int*)(rc + 8), st); return 0; } } } }
    if (P && club && plain_offer(tid) && readable(club, 0x258) && !club_run_by_human(club, 1) && (pc_no_offer(P, club) || star_no(P, club)) && !(club_is_nhl(club) && fa_entry(P, club))) return 0;   /* an old or rebuilding club does not chase an expensive veteran; nobody calls a star without the money for him */
    if (g_fa_desire && P && club && tid == -1 && readable(P, 0x80) && P[0x77] == 0xB && readable(club, 0x258) && *(unsigned char**)(P + 0x34) != club && club_plan(club) && !club_run_by_human(club, 1)) {
        /* v0.93 AI desire (every league): contenders and clubs chasing a star pay a little more than his ask; bottom clubs do not outbid with money alone */
        union { double d; int i[2]; } u; u.i[0] = dlo; u.i[1] = dhi; double m = u.d; if (!(m > 0.5 && m < 2.0)) m = 1.0;
        int fin = club[0x256]; if (fin < 1 || fin > 40) fin = 16; unsigned char* pd = *(unsigned char**)(P + 0x24); int rep = (pd && readable(pd, 0x14)) ? *(short*)(pd + 0x12) : 3000;
        plan_t* pl = club_plan(club); double win = pl ? pl->window : (16 - fin) / 15.0, risk = pl ? pl->risk : 0.5, pat = pl ? pl->patience : 0.5;
        /* contenders and risk-taking GMs pay up for a piece; a patient GM in a rebuild pays veterans less and young players a bit more */
        double k = 1.0 + win * 0.05 + (risk - 0.5) * 0.06 + (win < -0.3 ? (person_age(P) <= 25 ? 0.02 : -0.03 * (0.5 + pat)) : 0); if (rep >= 7000 && win > 0.2 && club_is_nhl(club)) k += 0.05; k += sns_w(0.03, 0.05) * style_player(club, P, 0); k += ((hash3(*(int*)(P + 8), *(int*)(club + 8), 7) & 255) / 255.0 - 0.5) * 0.06;
        if (k < 0.95) k = 0.95; if (k > 1.18) k = 1.18; u.d = m * k; dlo = u.i[0]; dhi = u.i[1]; }
    return g_mkoff(cm, edx, P, club, out, tid, mode, dlo, dhi); }
static void fa_noearly_install(void) { if (!g_ini[0]) return; g_fa_noearly = GetPrivateProfileIntA("free_agency", "no_early_signing", 1, g_ini); g_fa_desire = GetPrivateProfileIntA("free_agency", "ai_desire", 1, g_ini); g_fa_rfa = GetPrivateProfileIntA("free_agency", "rfa_rights", 1, g_ini); if (!g_fa_noearly && !g_fa_desire && !g_fa_rfa) return;
    static const unsigned char s[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}; g_mkoff = (mkoff_fn)detour(0x2B7440, s, 6, (void*)mkoff_wrap, "contract offer 0x6B7440 (no FA signings before July 1)"); if (!g_mkoff) g_fa_noearly = 0; }
/* v0.93 how a free agent chooses (FA_DECISION_MAP.md). Stock: money decides almost everything (AAV term ~50,000 points per $1M vs at most ~3,150 for
   interest); contender, home and former club are never read. The mod gives each offer a preference p (-0.35..+0.30) from the offering club:
   contender (last finish, x Ambition, x older players), a star will not go to a bottom club for money alone, promised role (+0xFB), home (birth city
   distance, same province/state, home country), favourite / disliked clubs, his own club (loyalty). p is applied twice:
   A) 0x6B921E: the money ratio x (1+p) -> a club he wants passes his gate with less money (hometown / contender discount);
   B) 0x6B9924: the money term of the score x (1+p) -> among good offers he picks the club he prefers unless another pays clearly more. */
static int g_fa_pref = 1; static unsigned g_fa_pref_n; static double g_fa_mulA = 1.0, g_fa_mulB = 1.0;
static unsigned char* club_by_index(int idx) { int n = 0; unsigned char** v = tbl_vec(6, &n); return (v && idx >= 0 && idx < n && readable(v + idx, 4)) ? v[idx] : 0; }
double mi_pref(unsigned char* P, unsigned char* club, double cont, double home, double p);   /* playermind.inc */
double rl_sign(unsigned char* P, unsigned char* club);   /* relations.inc */
int kc_say(unsigned char* P, unsigned char* club);   /* keepcore.inc */
int pc_active(void); double pc_offer(unsigned char* P, unsigned char* club, unsigned char* rec); double pc_gate(unsigned char* P, unsigned char* club, double p);   /* fachoice.inc */
double eg_fa(unsigned char* P, unsigned char* club);   /* existinggm.inc */
static double fa_pref(unsigned char* P, unsigned char* rec) {
    if (!P || !rec || !readable(P, 0x80) || P[0x77] != 0xB || !readable(rec, 0xFC)) return 0; unsigned char* club = club_by_index(*(int*)(rec + 4)); if (!club || !readable(club, 0x258)) return 0;
    if (pc_active() && club_is_nhl(club)) { double v = pc_offer(P, club, rec); if (readable(rec, 0x11C) && offer_type(*(int*)(rec + 0x104)) == 8) v += 0.08 * ag_c(P, AG_SHEET); v += eg_fa(P, club); return v < 0 && kc_say(P, club) > 0 ? 0 : v; }   /* one place decides */
    double p = 0; unsigned char* pd = *(unsigned char**)(P + 0x24); int rep = (pd && readable(pd, 0x14)) ? *(short*)(pd + 0x12) : 3000;
    int age = person_age(P), amb = P[0x79], loy = P[0x7B]; int fin = club[0x256]; if (fin < 1 || fin > 40) fin = 16;
    plan_t* pl = club_plan(club); double cont = pl ? pl->window : (16.5 - fin) / 15.5; double pcont = 0.08 * cont * (amb / 10.0) * (age >= 30 ? 1.6 : 1.0), phome = 0; p += pcont;
    if (rep >= 7000 && cont < -0.55) p -= 0.15;                                  /* a star does not join a rebuild just for money */                                     /* a star does not join a bottom team just for money */
    switch (rec[0xFB]) { case 1: p += 0.08; break; case 2: p += 0.05; break; case 3: p += 0.02; break; case 4: p -= 0.05; break; default: if (rec[0xFB] >= 5) p -= 0.12; }
    unsigned char* home = *(unsigned char**)(P + 0x44); unsigned char* city = *(unsigned char**)(club + 0x2C); double km = city_km(home, city);
    phome = -p; if (km >= 0) { if (km < 150) p += 0.08 * (age >= 32 ? 1.5 : 1.0); else if (km < 500) p += 0.04; }
    if (home && readable(home, 0x20) && city && readable(city, 0x20)) { if (*(void**)(home + 0x18) && *(void**)(home + 0x18) == *(void**)(city + 0x18)) p += 0.03; if (*(void**)(home + 0x1C) && *(void**)(home + 0x1C) == *(void**)(city + 0x1C)) p += 0.02; }
    phome += p;
    typedef char (__fastcall *pref_fn)(void*, void*); if (((pref_fn)VA(0x9F1BC0))(P, club)) p += 0.08; if (((pref_fn)VA(0x9F1B90))(P, club)) p -= 0.25;
    if (*(unsigned char**)(P + 0x34) == club) p += (loy - 10) * 0.006;
    p *= 1 + 0.25 * ag_c(P, AG_FIT); p += 0.0006 * ag_rel(P, club);              /* how much his agent lets him look at more than money; clubs his agent likes to deal with */
    if (readable(rec, 0x11C) && offer_type(*(int*)(rec + 0x104)) == 8) p += 0.08 * ag_c(P, AG_SHEET);   /* an offer sheet */
    p += mi_pref(P, club, pcont, phome, p);   /* what he himself looks at: winning, home or money; a grudge against his own club */
    p += eg_fa(P, club);   /* what a human GM is known for (existinggm.inc) */
    p += rl_sign(P, club);   /* brothers, friends, a mentor, somebody he does not get along with */
    if (p < 0 && kc_say(P, club) > 0) p = 0;   /* he has decided to stay: from here it is the money */ if (p > 0.30) p = 0.30; if (p < -0.35) p = -0.35; return p; }
double su_lift(void* rec, double ratio, double mul);   /* staffrole_ui.inc */ static unsigned g_fa_prefA_calls; double g_fa_ratio; double fm_lift(unsigned char* P, unsigned char* rec, double ratio);   /* market.inc */ static double hf_answer(unsigned char* P, unsigned char* rec, double ratio, double p); static void hf_final(unsigned char* P, unsigned char* rec, double r);   /* lowball.inc */ static double mo_gate(unsigned char* P, unsigned char* rec, double ratio); static int g_mo_on;   /* money.inc */
double ep_answer(unsigned char* P, unsigned char* rec, double ratio); static double g_fa_addA;
__attribute__((used)) void __cdecl fa_prefA(unsigned char* P, unsigned char* rec) { g_fa_addA = 0; double p = g_fa_pref ? fa_pref(P, rec) : 0; if (pc_active() && P && rec && readable(P, 0x80) && P[0x77] == 0xB) p = pc_gate(P, 0, p); double l_ = fm_lift(P, rec, g_fa_ratio); g_fa_mulA = (1.0 + p) * l_; { double hf_ = hf_answer(P, rec, g_fa_ratio, p); if (hf_ >= 0) g_fa_mulA = hf_ / g_fa_ratio; }   /* a person's club: the market price for these years, nothing else */ if (P && readable(P, 0x80) && P[0x77] != 0xB) g_fa_mulA = su_lift(rec, g_fa_ratio, g_fa_mulA); if (yk_hold(P, rec)) g_fa_mulA = 0;   /* youngkeep.inc: not overseas, not now; has the last word */ ag_judged(P, rec, g_fa_ratio); g_fa_pref_n++;
    { double rt_ = rt_hold(P, rec); if (rt_ < 0) { if (g_fa_ratio >= 0.75 && g_fa_ratio * g_fa_mulA < 1) g_fa_mulA = 1 / g_fa_ratio; } else if (rt_ < 1) g_fa_mulA *= rt_; }   /* roots.inc: home is worth a fair pay cut to him */
    if (g_mo_on && g_fa_ratio > 0) { double mo_ = mo_gate(P, rec, g_fa_ratio); if (mo_ >= 0) g_fa_mulA = mo_ / g_fa_ratio; } if (P && rec && readable(P, 0x80) && P[0x77] == 0xB && g_fa_mulA > 0) { double ep_ = ep_answer(P, rec, g_fa_ratio); if (ep_ >= 0) { g_fa_mulA = 0; g_fa_addA = ep_; } }   /* eurodeal.inc: a person's club outside the NHL. The number itself, not a factor: the engine's own value of a cheap offer can be 0 or less */ if (P && rec && readable(P, 0x80) && P[0x77] == 0xB) hf_final(P, rec, g_fa_ratio * g_fa_mulA);
    if (g_log && ++g_fa_prefA_calls <= 5) { unsigned char* cl = (rec && readable(rec, 8)) ? club_by_index(*(int*)(rec + 4)) : 0; fprintf(g_log, "FAPREFDBG P=%p rec=%p idx=%d club=%p clubid=%d p=%.3f\n", (void*)P, (void*)rec, rec ? *(int*)(rec + 4) : -1, (void*)cl, (cl && readable(cl, 0xC)) ? *(int*)(cl + 8) : -1, p); }
    if (g_log && g_fa_pref_n < 800 && p != 0) fprintf(g_log, "FAPREF pid=%d club_idx=%d status=%d p=%.3f\n", *(int*)(P + 8), *(int*)(rec + 4), rec[0xFB], p); }
/* players want term: the stock score ignores length (FA_DECISION_MAP 1.4), so the money term also gets a security bonus per year (prime-age players
   up to +17.5% for 7 years; veterans 34+ want 2-3 years and value each one more). */
__attribute__((used)) void __cdecl fa_prefB(unsigned char* P, unsigned char* rec) { double m = 1.0 + (g_fa_pref ? fa_pref(P, rec) : 0);
    if (g_fa_pref && P && rec && readable(P, 0x80) && P[0x77] == 0xB && readable(rec, 0xDA)) { int yr = *(unsigned short*)(VA(0xFDA046) + 2), y = *(unsigned short*)(rec + 0xD7) - yr, age = person_age(P);
        if (y > 0 && y < 12) { if (y > 7) y = 7; m *= age >= 34 ? 1.0 + 0.04 * (y > 3 ? 3 : y) : age >= 26 ? 1.0 + 0.025 * y : 1.0 + 0.01 * y; } }
    g_fa_mulB = m; }
static unsigned char *g_faA_back, *g_faB_back, *g_ftol;
#define XSAVE "subl $128,%%esp\n\t movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
#define XLOAD "movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t addl $128,%%esp\n\t"
/* A: at 0x6B921E: xmm0 = ratio, EBX = person, EDI = pending record; flags live (je at 0x6B922A). frame after pushfl+pushal+128: +164 */
__attribute__((naked)) static void faA_stub(void) { __asm__ volatile(
    "pushfl\n\t pushal\n\t" XSAVE "movsd %%xmm0,%2\n\t pushl %%edi\n\t pushl %%ebx\n\t call _fa_prefA\n\t addl $8,%%esp\n\t" XLOAD "popal\n\t"
    "mulsd %0,%%xmm0\n\t addsd %3,%%xmm0\n\t movsd %%xmm0,0x5c(%%esp)\n\t movsd %%xmm0,0x44(%%esp)\n\t popfl\n\t jmp *%1\n\t" :: "m"(g_fa_mulA), "m"(g_faA_back), "m"(g_fa_ratio), "m"(g_fa_addA)); }
/* B: at 0x6B9924: xmm0 = AAV/D (money term), xmm1 = interest term, [esp+0x50] = record, EBX = person; then addsd + call ftol */
__attribute__((naked)) static void faB_stub(void) { __asm__ volatile(
    "pushal\n\t" XSAVE "pushl 0xf0(%%esp)\n\t pushl %%ebx\n\t call _fa_prefB\n\t addl $8,%%esp\n\t" XLOAD "popal\n\t"
    "mulsd %0,%%xmm0\n\t addsd %%xmm1,%%xmm0\n\t call *%1\n\t jmp *%2\n\t" :: "m"(g_fa_mulB), "m"(g_ftol), "m"(g_faB_back)); }
static void fa_pref_install(void) {
    if (!g_ini[0] || !(g_fa_pref = GetPrivateProfileIntA("free_agency", "preferences", 1, g_ini))) return;
    unsigned char* a = VA(0x6B921E); unsigned char* b = VA(0x6B9924); static const unsigned char sa[12] = {0xF2,0x0F,0x11,0x44,0x24,0x58,0xF2,0x0F,0x11,0x44,0x24,0x40}; DWORD old;
    if (memcmp(a, sa, 12) == 0 && b[0] == 0xF2 && b[1] == 0x0F && b[2] == 0x58 && b[3] == 0xC1 && b[4] == 0xE8) {
        g_ftol = b + 9 + *(int*)(b + 5); g_faA_back = VA(0x6B922A); g_faB_back = VA(0x6B992D);
        if (VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &old)) { a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)faA_stub - (a + 5)); a[5] = 0x90; VirtualProtect(a, 6, old, &old); }
        if (VirtualProtect(b, 9, PAGE_EXECUTE_READWRITE, &old)) { b[0] = 0xE9; *(int*)(b + 1) = (int)((unsigned char*)faB_stub - (b + 5)); for (int i = 5; i < 9; i++) b[i] = 0x90; VirtualProtect(b, 9, old, &old); }
        FlushInstructionCache(GetCurrentProcess(), NULL, 0); logf_("patch free-agent choice: preferences (contender, role, home, favourite, loyalty) at 0x6B921E / 0x6B9924: OK"); }
    else logf_("patch free-agent choice: bytes differ, skipped"); }
/* v0.93 an NTC the player did not ask for made a young player's offer worth 25% less (0x98B749 mulss xmm1,xmm5 = x0.75). Real players never mind
   having an NTC: the multiply is removed so the clause is neutral for them (still worth +25% to a veteran who asks for it). */
static void ntc_neutral_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("clauses", "ntc_neutral", 1, g_ini)) return; unsigned char* a = VA(0x98B749); DWORD old;
    if (a[0] == 0xF3 && a[1] == 0x0F && a[2] == 0x59 && a[3] == 0xCD && VirtualProtect(a, 4, PAGE_EXECUTE_READWRITE, &old)) { memset(a, 0x90, 4); VirtualProtect(a, 4, old, &old); logf_("patch unwanted NTC no longer lowers an offer (0x98B749): OK"); }
    else logf_("patch unwanted NTC: bytes differ, skipped"); }
/* v0.93 AI clubs offer clauses like NHL teams do: the stock AI only ever adds a team option (FA_DECISION_MAP step 9). At 0x6B8679 (after the
   option, contract under construction at [esp+0x80], EBX = person, EDI = offering club, [esp+0x34] = role) a UFA-age (27+) core player
   (current rep 6000+, role 1-2) on 3+ years gets: NMC if rep 8500+ and 5+ years; full NTC if rep 7500+; else a modified NTC (10-16 team list).
   Uses the same clause fields as the rest of the mod (+0xCB NTC flag, +0xE1 kind, +0xE9 list size). */
static void fin_schedule(int S, int* cap, int* floor_, int* mn, int* elc);
static int g_ai_clause = 1; static unsigned g_ai_clause_n; static unsigned char* g_aicl_back;
/* v0.97 market value: an AI club never pays far above what a player is worth on the open market. Worth = share of the cap from current ability
   (CA 130 ~ 1.9%, 150 ~ 4.5%, 160 ~ 6.8%, 170 ~ 10%, 180 ~ 15.7%, max 20%), adjusted by this season's production (the mod's production read) and
   age (31+ falls: .95 .88 .80 .70, 35+ .60). Competition lifts the ceiling (+4% per rival bid, up to +20%) and a contender adds a little; it is a
   ceiling only, cheaper deals stay as they are. All salary lines of the offer (+0x10..+0x3C) are scaled together. [free_agency] market_clamp=1 */
static int g_aicl_pid, g_aicl_club, g_aicl_day; static int g_mkt_on = 1; static unsigned g_mkt_n;
static int fa_bids(unsigned char* P) { int bids = 0; void* cm = *(void**)VA(0xFA252C); unsigned char* lst = (cm && readable((char*)cm + 0x44, 4)) ? *(unsigned char**)((char*)cm + 0x44) : 0; if (lst && readable(lst, 12)) { unsigned char* nd = *(unsigned char**)(lst + 4);
    for (int g = 0; nd && g < 20000 && readable(nd, 0x10); g++, nd = *(unsigned char**)(nd + 8)) { unsigned char* r = *(unsigned char**)nd; if (r && readable(r, 8) && *(int*)r == *(int*)(P + 8)) bids++; } } return bids; }
#include "contract_model.inc"
static double market_value(unsigned char* P, int cap) { if (g_cm_on) return cm_value_share(P) / 100.0 * cap; unsigned char* pd = *(unsigned char**)(P + 0x24); int ca = (pd && readable(pd, 0x14)) ? *(short*)(pd + 0xC) : 120;
    /* what the league thinks of him (current reputation tracks recent seasons) counts as much as raw ability */
    if (pd && readable(pd, 0x14)) { int rep = *(short*)(pd + 0x12); if (rep > 0) ca = (2 * ca + 90 + rep / 100) / 3; }
    int age = person_age(P); double sh = 0.0085 * exp((ca - 110) / 24.0); if (sh > 0.20) sh = 0.20; double pm = prod_mult_x1000(P) / 1000.0; if (pm < 0.6) pm = 0.6; if (pm > (age >= 32 ? 1.15 : 1.5)) pm = age >= 32 ? 1.15 : 1.5; sh *= pow(pm, 0.8); if (sh > 0.10) sh = 0.10 + 0.065 * (1 - exp(-(sh - 0.10) / 0.065));   /* the very top deals flatten out near 16.5% of the cap */
    sh *= age >= 35 ? 0.55 : age == 34 ? 0.64 : age == 33 ? 0.74 : age == 32 ? 0.84 : age == 31 ? 0.92 : 1.0; return sh * cap; }   /* teams pay for what a player will do, not what he did: the decline after 30 is priced in */
static unsigned g_mkt_up;
/* does the engine give him an entry-level deal here (0xB47F80)? It keeps its own length then */
static int fa_entry(unsigned char* P, unsigned char* club) { typedef void* (__fastcall *ru_fn)(void*, void*, void*, int); typedef char (__fastcall *en_fn)(void*, void*, void*, void*); void *tm = *(void**)VA(0xFA25A4), *ru = tm ? ((ru_fn)VA(0x7B83F0))(tm, 0, club, 1) : 0; return ru && ((en_fn)VA(0xB47F80))(ru, 0, P, club); }
/* another club's offer: at most so many seasons, the running one counted, and never more than the six of the pay agreement. Only ever shorter */
static void fa_shorten(unsigned char* P, unsigned char* club, unsigned char* c, int S, int i0, int most) { if (!club_is_nhl(club)) return; if (most > 6) most = 6; if (most < 1) most = 1; int n = *(unsigned short*)(c + 0xD7) - (S + i0 - 1); if (i0 != 1 || n <= most) return; cm_shape(c, S, i0, most); static int nl; if (g_log && nl++ < 200) fprintf(g_log, "FATERM pid=%d club=%d age=%d: %d seasons -> %d\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), n, *(unsigned short*)(c + 0xD7) - S); }
int office_new_from(unsigned char* P, unsigned char* club, unsigned char* c); double office_offer_aav(unsigned char* P, unsigned char* club, unsigned char* c); double office_lift_cap(unsigned char* P, unsigned char* club); double office_limit(unsigned char* P, unsigned char* club);
int mo_restricted(unsigned char* P, unsigned char* club);   /* money.inc: a restricted man of this club, past his entry-level deal */
static void ai_market_clamp(unsigned char* P, unsigned char* club, unsigned char* c, int lift) {
    if (!g_mkt_on || P[0x77] != 0xB) return;   /* players only */ int yr = *(unsigned short*)(VA(0xFDA046) + 2), doy = *(unsigned short*)VA(0xFDA046), j1 = 181 + (*(VA(0xFDA04A)) ? 1 : 0), S = doy >= j1 ? yr : yr - 1, cap, flo, mn, elc, i0 = office_new_from(P, club, c), Sd = S + (i0 > 1); fin_schedule(Sd < 2026 ? 2026 : Sd, &cap, &flo, &mn, &elc);   /* an extension is paid under next season's cap and minimum */
    { static int dn; if (g_log && dn < 12) { dn++; fprintf(g_log, "CONTRACTDUMP pid=%d age=%d exp=%d/%d lines=", *(int*)(P + 8), person_age(P), *(unsigned short*)(c + 0xD5), *(unsigned short*)(c + 0xD7)); for (int i = 0; i < 12; i++) fprintf(g_log, "%d ", ((int*)(c + 0x10))[i]); fprintf(g_log, "b8=%d\n", *(int*)(c + 8)); } }
    int own = *(unsigned char**)(P + 0x34) == club, age = person_age(P); unsigned char* oc_ = main_contract(P); int second = oc_ && oc_ != c && *(int*)(oc_ + 0x10) > 0; double share = market_value(P, cap) / cap * 100.0, dm = 1.0;
    if (g_cm_on) { plan_t* pt = club_plan(club); double a0 = office_offer_aav(P, club, c); int e0 = *(unsigned short*)(c + 0xD7);
        if (age <= 24 && a0 <= elc * 1.08 + 100000 && !(second && own && share > 2.0) && !(g_mo_on && !own && share >= 1.2 && !fa_entry(P, club) && mo_restricted(P, club))) { if (!own && !fa_entry(P, club)) fa_shorten(P, club, c, S, i0, cm_years(P, club, pt, share, age, own) + (doy < j1)); return; }   /* entry-level deals keep their own scale and length */
        int y = cm_years(P, club, pt, share, age, own); if (g_mo_on) { y = mo_years(P, club, share, age, y, own); if (g_mo_plan) y = mo_bridge(P, club, share / 100.0 * cap, own, y); if (g_mo_ahead && age >= 27) y = of_ahead_years(P, club, share, share / 100.0 * cap, y, i0 > 1 || doy < j1); } if (!own && doy >= j1) y = star_years(P, club, share, age, y, share / 100.0 * cap); { int most = age >= 35 ? (share >= 3.5 ? 4 : 2) : age >= 33 ? (share >= 3.5 ? 5 : 3) : 9; if (y > most) y = most; }      /* 2.78: Josh Anderson, 33, a depth forward, got four years at 4.7M. Good men of that age do get their years (Marchand, Tanev, Marchessault, Stamkos) */ if (!own && g_cm_vet && g_cm_age && age >= 36 && share < 4.5 && y > 1 && ro_group(*(unsigned char**)(P + 0x24)) > 0) y = 1; if (doy >= j1 || i0 > 1) cm_shape(c, S, i0, y); else { fa_shorten(P, club, c, S, i0, y + 1); y = 1; }   /* signed before July by another club: this season and what it would give him in summer. The engine's own length stayed until v1.98: six new seasons on top of the running one, seven in all, for a fringe man (Bryson Roberts, Charlie Sullivan, May and June 2032) */
        dm = cm_deal(P, club, pt, share, age, y, own); if (!own) dm *= star_soft(share); static int tl; if (g_log && e0 != *(unsigned short*)(c + 0xD7) && tl++ < 400) fprintf(g_log, "FATERM pid=%d club=%d age=%d share=%.1f end %d -> %d\n", *(int*)(P + 8), *(int*)(club + 8), age, share, e0, *(unsigned short*)(c + 0xD7)); }
    else /* term by age when the deal starts: nobody gives a 32-year-old six more years; a real star gets one extra. Lines +0x14.. are the seasons after the current wage */
    { int st = S + (doy < j1 ? 1 : 0), e = *(unsigned short*)(c + 0xD7), ag = person_age(P) + st - g_season_year, n = e - st, mx = ag >= 38 ? 1 : ag >= 36 ? 2 : ag >= 35 ? 2 : ag >= 34 ? 3 : ag >= 33 ? 4 : ag >= 32 ? 5 : ag >= 31 ? 6 : 8; if (ag >= 32 && ag < 38 && market_value(P, cap) > 0.075 * cap) mx++;
        if (n > mx && n < 12) { int ne = st + mx; for (int i = 1 + (ne - S); i < 11; i++) *(int*)(c + 0x10 + 4 * i) = 0; *(unsigned short*)(c + 0xD7) = (unsigned short)ne; static int tl; if (g_log && tl++ < 200) fprintf(g_log, "FATERM pid=%d age=%d years %d -> %d\n", *(int*)(P + 8), ag, n, mx); } }
    double aav = office_offer_aav(P, club, c);   /* an extension: only the new years are on the table, this season's pay and cap hit stay */
    if (g_mo_on && mo_clamp(P, club, c, lift, own, share, age, cap, mn, dm, i0, aav)) return;   /* money.inc */
    /* his own club knows what he is worth: it does not insult a player it wants to keep (engine offers of $1M drew $10M elsewhere) */
    if (lift && own && (person_age(P) >= 25 || (g_cm_on && second && person_age(P) >= 20 && share > 2.0)) && aav > 0) { int rl = c[0xFB]; int rf_ = g_cm_on && age < 27 && second; double lo = (g_cm_on ? (rf_ ? 0.95 : 0.90) * dm : person_age(P) < 27 ? 0.70 : 0.85) * (rl >= 1 && rl <= 2 ? 1.0 : rl == 3 ? (rf_ ? 0.97 : 0.9) : rl == 4 ? 0.75 : g_cm_on && (person_age(P) <= 24 || (rl == 0 && share > 2.0)) ? 0.85 : 0) * market_value(P, cap);   /* v1.61: the bridge discount is in dm already; short deals of real RFAs pay 0.80 to 0.92 of the value, ours 0.70. A regular whose job the engine has not set (0: Shabanov, 45 points, signed for 0.47) counts too */ { plan_t* p0 = club_plan(club); if (p0 && p0->window < -0.3 && person_age(P) >= 31) lo *= 0.75; } { double oc = office_lift_cap(P, club); if (oc > 0 && lo > oc) { if (rf_ && oc < 0.72 * market_value(P, cap)) { if (doy >= j1 || i0 > 1) cm_shape(c, S, i0, 1); static int ol; if (g_log && ol++ < 100) fprintf(g_log, "FASHORT pid=%d club=%d no cap room for his price (%.2fM of %.2fM): one year\n", *(int*)(P + 8), *(int*)(club + 8), oc / 1e6, lo / 1e6); } lo = oc; } } if (lo > mn && aav < lo) { double u = lo / aav; for (int i = i0 > 1 ? i0 : 0; i < (i0 > 1 ? 11 : 12); i++) { int* w = (int*)(c + 0x10) + i; if (*w > 0) *w = (int)(*w * u); }
        if (g_log && g_mkt_up++ < 200) fprintf(g_log, "FAOWN pid=%d club=%d age=%d %.2fM -> %.2fM\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), aav / 1e6, lo / 1e6); aav = lo; } }
    if (aav < mn * 1.2) return; if (person_age(P) <= 24 && aav <= elc * 1.08 + 100000) return;   /* entry-level deals keep their own scale */
    int bids = fa_bids(P); plan_t* pl = club_plan(club); if (bids > 1) dm *= 1 + 0.02 * ag_c(P, AG_LEAK);   /* an agent who talks makes sure the others know the price */
    double ceil_ = market_value(P, cap) * (g_cm_on ? dm * (1.0 + 0.03 * (bids > 5 ? 5 : bids) + (pl && pl->window > 0.3 ? 0.04 : 0)) : 1.03 + 0.04 * (bids > 5 ? 5 : bids) + (pl && pl->window > 0.3 ? 0.05 : 0)); if (g_cm_on && age >= 27) { double top_ = market_value(P, cap) * (age >= 34 || (age >= 32 && share > 8) ? 1.06 : age >= 31 ? 1.09 : 1.12); if (ceil_ > top_) ceil_ = top_; }   /* the price is full already: a bidding war adds a little, not a sixth */ if (g_cm_on && c[0xFB] >= 4 && share < 3.2 && ceil_ > mn) ceil_ = mn + (ceil_ - mn) * (g_pv_on ? 0.7 : 0.5);   /* a job on the fourth line or the farm pays that */
    if (pl && pl->window < -0.3 && person_age(P) >= 31 && *(unsigned char**)(P + 0x34) != club) ceil_ *= 0.80; if (g_cm_on && !own && share >= 5.5 && !(pl && pl->window < -0.3 && age >= 31)) { double fl_ = 0.88 * cm_late(share, cm_days()) * star_soft(share) * market_value(P, cap); if (ceil_ < fl_) ceil_ = fl_; }   /* a club that calls a star pays at least 88% of his worth */ if (ceil_ < mn) ceil_ = mn;   /* a rebuild does not win the bidding for a 31+ player */
    ceil_ *= yk_raise(P, club);   /* a good young man who has said no: a little more each time (youngkeep.inc) */
    { double li_ = office_limit(P, club); if (li_ > mn && ceil_ > li_) ceil_ = li_; }   /* the front office's own limit: an offer above it was thrown away whole */
    { double sl_ = own ? 0 : star_limit(P, club); if (sl_ > 0 && ceil_ > sl_) ceil_ = sl_ > mn ? sl_ : mn; }   /* a star: the money the club has, or the whole offer is lost */
    if (aav <= ceil_) return; double f = ceil_ / aav; for (int i = i0 > 1 ? i0 : 0; i < (i0 > 1 ? 11 : 12); i++) { int* w = (int*)(c + 0x10) + i; if (*w > 0) { int nw = (int)(*w * f); if (nw * 52 < mn) nw = mn / 52 + 1; *w = nw; } }
    g_mkt_n++; if (g_log && g_mkt_n < 400) fprintf(g_log, "FAVAL pid=%d club=%d age=%d bids=%d ask=%.2fM -> %.2fM (worth %.2fM)\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), bids, aav / 1e6, office_offer_aav(P, club, c) / 1e6, market_value(P, cap) / 1e6); }
static int ic_star(unsigned char* P, unsigned char* club);   /* icons.inc */
__attribute__((used)) void __cdecl ai_clause(unsigned char* P, unsigned char* club, unsigned char* c, int role) {
    if (!P || !club || !c || !readable(P, 0x80) || !readable(club, 0x258) || !readable(c, 0xF0) || !club_is_nhl(club) || club_run_by_human(club, *(unsigned char**)(P + 0x34) == club ? 0 : 1)) return;
    if (P[0x77] != 0xB) return; ai_market_clamp(P, club, c, 1); g_aicl_pid = *(int*)(P + 8); g_aicl_club = *(int*)(club + 8); g_aicl_day = g_day_seq;
    if (!g_ai_clause) return; (void)role;
    role &= 0xFF; if (c[0xCB]) return;
    /* NHL practice (CBA 11.8: a clause can only be in a deal that starts when he is UFA-eligible, 27+): clauses follow the player's standing and pay.
       Stars get a full NMC, core players a full NTC or NMC (veterans 30+ lean NMC), solid middle-six / top-4 players a modified list,
       depth and short deals usually nothing; his own club gives one a little more readily; NMC on deals of 2+ years only. */
    int age = person_age(P); unsigned char* pd = *(unsigned char**)(P + 0x24); int rep = (pd && readable(pd, 0x14)) ? *(short*)(pd + 0x12) : 0;
    int yr = *(unsigned short*)(VA(0xFDA046) + 2), y = *(unsigned short*)(c + 0xD7) - yr; if (y < 1 || y > 9) return;
    typedef char (__fastcall *ok_fn)(void*, int); if (!((ok_fn)VA(0x98CA00))(club, 3)) return;
    int doy = *(unsigned short*)VA(0xFDA046), S = doy >= 181 ? yr : yr - 1, cap, flo, mn, elc; fin_schedule(S < 2026 ? 2026 : S, &cap, &flo, &mn, &elc);
    double aav = office_offer_aav(P, club, c), sh = (aav > 300000 && aav < 60000000) ? aav / cap : (rep >= 8500 ? 0.11 : rep >= 7500 ? 0.07 : rep >= 6500 ? 0.04 : 0.01);
    int own = *(unsigned char**)(P + 0x34) == club; unsigned h = hash3(*(int*)(P + 8), yr, 13) % 100; int kind = 0;
    /* CBA: a clause only takes effect from the season he would be UFA-eligible (27). A younger player signing long (an RFA extension) can have one that
       starts later, as real stars do (the first years carry none). Contract seasons are S+1 .. S+y (offers in the summer/season count from next season). */
    int first = (doy >= 273) ? yr + 1 : yr, lastS = *(unsigned short*)(c + 0xD7) - 1, af = age + (first - g_season_year), on = first + (af < 27 ? 27 - af : 0), yon = lastS - on + 1; y = lastS - first + 1; if (y < 1) return;
    if (yon < 1 || (af < 27 && yon < 2)) return;
    /* ---- the clause is negotiated: what the player wants x his leverage, against what this GM / club is willing to give ---- */
    int loy = P[0x7B], amb = P[0x79], fin = club[0x256]; if (fin < 1 || fin > 40) fin = 16;
    plan_t* pl0 = club_plan(club);
    double aff = club_affinity(P, club);                                   /* home, family, favourite club, contender for his age, this year's reasons */
    /* 1. how much protection he wants (0..1): grows with age and family roots, with how settled he is here, with loyalty when re-signing;
          a player chasing a ring keeps flexibility if this club is not a contender */
    double want = 0.10 + (age - 26) * 0.07; if (want < 0.05) want = 0.05;
    want += aff * 0.03 + (own ? (loy - 10) * 0.025 : 0) + (rep >= 8000 ? 0.15 : rep >= 7000 ? 0.08 : 0) + (sh >= 0.095 ? 0.2 : sh >= 0.06 ? 0.08 : 0) - (amb >= 15 && (pl0 ? pl0->window < 0.2 : fin > 16) ? 0.08 : 0);
    want += 0.05 * ag_c(P, AG_TERM) + 0.04 * ag_c(P, AG_TOUGH); if (want > 1) want = 1; if (want < 0) want = 0;
    /* 2. his leverage (0..1.4): pay and standing, how many clubs are bidding for him right now, and how much the club needs him (role) */
    int bids = fa_bids(P); 
    double lev = sh * 7.0 + (rep - 5000) / 10000.0 + (bids > 1 ? 0.06 * (bids - 1) : 0) + (role == 1 ? 0.15 : role == 2 ? 0.08 : role >= 5 ? -0.1 : 0); if (lev < 0) lev = 0; if (lev > 1.4) lev = 1.4;
    /* 3. what the club will give (0..1): contenders give protection to land / keep players, rebuilding clubs keep flexibility with veterans, a GM
          already carrying several clauses (expansion protection, trade flexibility) is careful, and deals running into his mid-30s are a risk */
    int ncl = 0, nnmc = 0; if (readable(club, 0xAC + 75 * 4)) for (int r = 0; r < 75; r++) { unsigned char* Q = *(unsigned char**)(club + 0xAC + r * 4); unsigned char* qc;
        if (!Q || Q == P || !readable(Q, 0x40) || !(qc = main_contract(Q)) || qc[0xCB] != 1) continue; ncl++; if (qc[0xE1] == 2) nnmc++; }
    plan_t* pl = club_plan(club); double win = pl ? pl->window : (16 - fin) / 15.0, risk = pl ? pl->risk : 0.5, pat = pl ? pl->patience : 0.5;
    double will = 0.55 + win * 0.22 + (risk - 0.5) * 0.2 - (ncl > 4 ? (ncl - 4) * 0.05 : 0) - (age + y > 34 ? (age + y - 34) * 0.04 * (0.5 + pat) : 0) + (own ? 0.08 : 0);
    if (win < -0.3 && age >= 31 && !(own && loy >= 13)) will -= 0.15 + pat * 0.1;   /* rebuilding: no long protection for a 31+ outsider; a loyal career player re-signing is the exception */        /* rebuild: no long protection for a 31+ outsider; a loyal career player re-signing is the exception */
    if (will < 0.05) will = 0.05; if (will > 1) will = 1;
    double pr = want * (0.35 + 0.65 * lev) * (0.3 + 0.7 * will) * 1.6; pr += ((int)(h % 21) - 10) * 0.004;      /* a little give and take at the table */
    int nmc_full = nnmc >= 4 + (fin <= 8 ? 1 : 0);                                                         /* expansion protection: NMCs stay few */
    /* the face of the franchise (one of the two biggest names here, one of the 25 of the league, paid like it) who stays gets the full no-move clause, however many the club has already. Connor McDavid had to do with a no-trade clause in
       2027 because his club had four no-move clauses, and it had shrunk to 12 clubs when he was sold in 2033. Only a man who does not care for protection signs without */
    int icon = own && kind == 0 && yon >= 2 && sh >= 0.095 && want >= 0.35 && ic_star(P, club); if (icon) kind = 2;
    else if (pr >= 0.80 && yon >= 2 && (sh >= 0.06 || (rep >= 8000 && sh >= 0.045)) && !nmc_full && !(af < 27 && sh < 0.095)) kind = 2;
    else if (pr >= 0.62 && sh >= 0.035 && yon >= 2) kind = 1; else if (pr >= 0.22 && sh >= (own ? 0.02 : 0.025) && (yon >= 2 || sh >= 0.03)) kind = 3; else kind = 0;
    if (kind == 2 && yon < 2) kind = 1;
    if (!kind) { if (g_log && g_ai_clause_n < 400 && pr > 0.12) fprintf(g_log, "AICLAUSE none pid=%d club=%d age=%d want=%.2f lev=%.2f will=%.2f pr=%.2f\n", *(int*)(P + 8), *(int*)(club + 8), age, want, lev, will, pr); return; }
    c[0xCB] = 1; c[0xE1] = (unsigned char)kind;
    { int n = (int)(3 + (pr - 0.22) / 0.40 * 21 + 0.5); if (n < 3) n = 3; if (n > 24) n = 24; c[0xE9] = kind == 3 ? (unsigned char)n : 0; }   /* list size from the same bargain: 3..24 teams */
    c[0xF1] = (unsigned char)(on - 2000); c[0xF2] = 0; c[0xF3] = 0;
    /* long deals that run past 33 step down in the last years (NMC -> modified NTC, full NTC -> shorter list), like Kopitar / Doughty / Karlsson deals */
    /* the step-down is negotiated too: the club trades protection now for flexibility in his mid-30s */
    if (kind <= 2 && yon >= 4 && age + y > 33) { int yrs = (age + y) - 33; int sd = lastS - (yrs >= 3 ? 2 : 1) + 1; if (will < 0.35) sd--; if (icon) sd = lastS;   /* and it holds until the last year */ if (sd > on && sd <= lastS) {
        c[0xF2] = (unsigned char)(sd - 2000); int n = (int)(kind == 2 ? 10 + pr * 10 : 6 + pr * 8); if (n > 20) n = 20; c[0xF3] = (unsigned char)n; } }
    g_ai_clause_n++; if (g_log && g_ai_clause_n < 400) fprintf(g_log, "AICLAUSE pid=%d club=%d age=%d rep=%d years=%d aav=%.0f share=%.3f own=%d bids=%d want=%.2f lev=%.2f will=%.2f pr=%.2f list=%d from=%d stepdown=%d/%d kind=%s\n", *(int*)(P + 8), *(int*)(club + 8), age, rep, y, aav, sh, own, bids, want, lev, will, pr, c[0xE9], on, c[0xF2] ? 2000 + c[0xF2] : 0, c[0xF3], kind == 2 ? "NMC" : kind == 1 ? "NTC" : "M-NTC"); }
__attribute__((naked)) static void aicl_stub(void) { __asm__ volatile(
    "pushal\n\t" XSAVE "movzbl 0xd4(%%esp),%%eax\n\t pushl %%eax\n\t leal 0x124(%%esp),%%eax\n\t pushl %%eax\n\t pushl %%edi\n\t pushl %%ebx\n\t call _ai_clause\n\t addl $16,%%esp\n\t" XLOAD "popal\n\t"
    "movl 0x3c(%%esp),%%esi\n\t testl %%esi,%%esi\n\t jmp *%0\n\t" :: "m"(g_aicl_back)); }
static void ai_clause_install(void) { if (!g_ini[0]) return; g_ai_clause = GetPrivateProfileIntA("clauses", "ai_offers_clauses", 1, g_ini); g_mkt_on = GetPrivateProfileIntA("free_agency", "market_clamp", 1, g_ini); g_cm_on = GetPrivateProfileIntA("free_agency", "contract_model", 1, g_ini); if (!g_ai_clause && !g_mkt_on) return;
    unsigned char* a = VA(0x6B8679); static const unsigned char s[6] = {0x8B,0x74,0x24,0x3C,0x85,0xF6}; DWORD old;
    if (memcmp(a, s, 6) || !VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &old)) { logf_("patch AI offers clauses: bytes differ, skipped"); return; }
    g_aicl_back = VA(0x6B867F); a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)aicl_stub - (a + 5)); a[5] = 0x90; VirtualProtect(a, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    logf_("patch AI free-agent offers include NTC / NMC / modified NTC for core UFAs (0x6B8679): OK"); }
/* v0.95 offer-sheet match (rights club is AI). Stock: match only if he is a role 1/2/5 player AND current wage room > AAV, so most sheets walk.
   Real NHL clubs match almost every sheet for a young player they value and create the room later (trades, LTIR); they let a sheet go when the
   price is far above his value to them or they simply cannot fit it. Cave at 0x7A66E2: EAX = raw wage room, [esp+0x34] role, [esp+0x18] person,
   [esp+0x1C] rights club, [esp+0x24] contract. Match -> 0x7A670F, let go (take the picks) -> 0x7A6729. */
static int g_os_on = 1; static unsigned char *g_os_match, *g_os_let;
__attribute__((used)) int __cdecl os_decide(unsigned char* P, unsigned char* club, unsigned char* c, int role, int room) {
    role &= 0xFF; typedef int (__fastcall *aav_fn)(void*, void*); int aav = c ? ((aav_fn)VA(0x9892A0))(c, 0) : 0;
    int age = P && readable(P, 0x80) ? person_age(P) : 25; int yr = *(unsigned short*)(VA(0xFDA046) + 2), cap, flo, mn, elc; fin_schedule(yr < 2026 ? 2026 : yr, &cap, &flo, &mn, &elc);
    int stock = (role == 1 || role == 2 || role == 5) && room > aav, m;
    if (role >= 1 && role <= 3) m = room + cap / 10 > aav;              /* a core player: match if the club can clear up to ~10% of the cap */
    else if (role == 4 || role == 5) m = age <= 24 ? room + cap / 25 > aav : room > aav;
    else m = 0;                                                           /* not in their plans: take the picks */
    if (m && aav > market_value(P, cap) * ((role == 1 ? 1.60 : role == 2 ? 1.40 : 1.25) + (age <= 23 ? 0.05 : 0))) m = 0;   /* not at any price: far above what he is worth, the picks are the better deal */
    if (g_log) fprintf(g_log, "OFFERSHEET pid=%d rights=%d role=%d age=%d aav=%d room=%d stock=%d -> %s\n", P ? *(int*)(P + 8) : -1, club ? *(int*)(club + 8) : -1, role, age, aav, room, stock, m ? "match" : "let go");
    return m; }
__attribute__((naked)) static void os_stub(void) { __asm__ volatile(
    "movl %%eax,0x20(%%esp)\n\t pushal\n\t movzbl 0x54(%%esp),%%ecx\n\t pushl %%eax\n\t pushl %%ecx\n\t pushl 0x4c(%%esp)\n\t pushl 0x48(%%esp)\n\t pushl 0x48(%%esp)\n\t call _os_decide\n\t addl $20,%%esp\n\t"
    "testl %%eax,%%eax\n\t popal\n\t jz 1f\n\t jmp *%0\n 1:\n\t jmp *%1\n\t" :: "m"(g_os_match), "m"(g_os_let)); }
static void os_install(void) { if (!g_ini[0] || !(g_os_on = GetPrivateProfileIntA("free_agency", "offer_sheet_match", 1, g_ini))) return;
    unsigned char* a = VA(0x7A66E2); static const unsigned char s[8] = {0x8A,0x4C,0x24,0x34,0x89,0x44,0x24,0x20}; DWORD old;
    if (memcmp(a, s, 8) || !VirtualProtect(a, 8, PAGE_EXECUTE_READWRITE, &old)) { logf_("patch offer-sheet match: bytes differ, skipped"); return; }
    g_os_match = VA(0x7A670F); g_os_let = VA(0x7A6729); a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)os_stub - (a + 5)); a[5] = a[6] = a[7] = 0x90; VirtualProtect(a, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    logf_("patch AI offer-sheet match by value / cap room (0x7A66E2): OK"); }

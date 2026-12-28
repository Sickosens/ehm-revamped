/* v0.88 no-trade / no-movement / modified no-trade clauses (engine-based). See CLAUSES_DESIGN.md, CLAUSES_MAP.md.
   The engine already has a no-trade clause (contract +0xCB) and asks the player through 0x7A98B0 will_player_waive_ntc(person, dest) before a trade
   goes through (veto + "trade collapsed" news at 0x7AB354, and the "(NTC) willing to waive" label). The mod keeps +0xCB and adds the clause kind in a
   free contract byte that the game saves (+0xE1: 1 full NTC, 2 NMC, 3 modified NTC; +0xE9 = list size), and replaces the waive decision with one that
   weighs home (birth city distance), favourite / disliked clubs, contention for older players, happiness and loyalty. A modified NTC blocks only the
   N clubs he likes least, rebuilt each season (affinity + a small per-season shuffle). */
static int g_cl_on = 1, g_media_ai = 0;
static unsigned g_cl_asked, g_cl_waived;
typedef char (__fastcall *waive_fn)(void*, void*, void*, void*);
static waive_fn g_waive;
/* the luck of this career. Everything a player or a club decides by a draw used the player, the club and the season only, so the same save gave the same contract to the same man on the same day in three versions
   (Kucherov 3 x 15.67M on October 18). Drawn once from the clock, kept with the save (savestate.inc): another run from the same start is another story, a loaded save is the same one. g_lk_day = days since July 1 when it was drawn */
static unsigned g_luck; static int g_lk_season = -1, g_lk_day, g_lk_gen = -1; static void ss_luck(void);   /* savestate.inc */
static int cm_days(void);
static int lk(void) { if (g_load_pending && g_lk_gen != g_sf_gen) { g_lk_gen = g_sf_gen; g_luck = 0; ss_luck(); }   /* asked between a load and the first day (talks with a player): the number of this save, not the one of the career before or a new one */ if (!g_luck) { LARGE_INTEGER t; QueryPerformanceCounter(&t); g_luck = ((unsigned)t.LowPart ^ GetTickCount() * 40503u) * 2654435761u | 1; g_lk_season = g_season_year; g_lk_day = cm_days(); if (g_log) fprintf(g_log, "LUCK new %08x season=%d day=%d\n", g_luck, g_lk_season, g_lk_day); } return (int)((g_luck >> 3) ^ (unsigned)g_season_year * 7919u); }
static unsigned hash3(unsigned a, unsigned b, unsigned c) { unsigned h = a * 2654435761u ^ (b + 0x9E3779B9u) * 40503u ^ c * 2246822519u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h; }
static double city_km(unsigned char* a, unsigned char* b) { if (!a || !b || !readable(a, 0x18) || !readable(b, 0x18)) return -1;
    double la1 = *(float*)(a + 0x10) * 3.14159265 / 180, lo1 = *(float*)(a + 0x14) * 3.14159265 / 180, la2 = *(float*)(b + 0x10) * 3.14159265 / 180, lo2 = *(float*)(b + 0x14) * 3.14159265 / 180;
    if (la1 == 0 && lo1 == 0) return -1; double x = sin((la2 - la1) / 2), y = sin((lo2 - lo1) / 2); double h = x * x + cos(la1) * cos(la2) * y * y; return 2 * 6371 * asin(sqrt(h < 1 ? h : 1)); }
/* before the first day of a session the season is not known yet ("Existing GM" showed everybody as 27): then it is read from the date of the game, as events_day.inc does */
static int season_now(void) { if (g_season_year > 1900 || !g_exe_base) return g_season_year; const unsigned char* d = (const unsigned char*)g_exe_base + 0xBDA046; int dy = *(const unsigned short*)d, yr = *(const unsigned short*)(d + 2); return yr < 1901 || yr > 2199 || dy > 366 ? 0 : dy >= 181 + (d[4] ? 1 : 0) ? yr : yr - 1; }
static int person_age(unsigned char* p) { int y = *(unsigned short*)(p + 0x52), s = season_now(); return s > 1900 && y > 1900 ? s - y : 27; }
/* the age on this day, for every text a person reads (P196). person_age is the age he reaches in the year the season began: rules and prices count with it */
static int real_age(unsigned char* p) { int y = *(unsigned short*)(p + 0x52), d = *(unsigned short*)(p + 0x50), Y, D; if (!g_exe_base) return person_age(p); const unsigned char* q = (const unsigned char*)g_exe_base + 0xBDA046; D = *(const unsigned short*)q; Y = *(const unsigned short*)(q + 2); return y > 1900 && Y > y && Y < 2300 && d < 367 ? Y - y - (D < d) : person_age(p); }
/* how much he would like playing for this club (higher = more willing) */
static double club_affinity(unsigned char* P, unsigned char* club) {
    double a = 0; int pid = *(int*)(P + 8), cid = *(int*)(club + 8);
    unsigned char* home = *(unsigned char**)(P + 0x44); unsigned char* city = readable(club, 0x30) ? *(unsigned char**)(club + 0x2C) : 0; double km = city_km(home, city);
    if (km >= 0) { if (km < 150) a += 3.0; else if (km < 500) a += 1.5; else if (km < 1500) a += 0.3; else a -= 0.5; }
    if (home && city && readable(home, 0x20) && readable(city, 0x20) && *(void**)(home + 0x18) && *(void**)(home + 0x18) == *(void**)(city + 0x18)) a += 1.0;   /* same state / province */
    typedef char (__fastcall *pref_fn)(void*, void*); if (((pref_fn)VA(0x9F1BC0))(P, club)) a += 3.0; if (((pref_fn)VA(0x9F1B90))(P, club)) a -= 5.0;
    int fin = readable(club, 0x258) ? club[0x256] : 16; if (fin < 1 || fin > 40) fin = 16;                 /* last season's league finish, 1 = best */
    int age = person_age(P); a += (16 - fin) / 8.0 * (age >= 30 ? 2.0 : age >= 27 ? 1.0 : 0.5);
    a += ((hash3(pid, cid, g_season_year) & 1023) / 1023.0 - 0.5) * 2.0;                                  /* this season's reasons (family, friends, coach) */
    return a; }
static int clause_kind(unsigned char* P, unsigned char* c) {   /* assign once per contract: stars get full protection, good regulars a modified list */
    if (c[0xF1] && (c[0xF1] < 20 || c[0xF1] > 80)) c[0xF1] = 0; if (c[0xF2] && (c[0xF2] < 20 || c[0xF2] > 80)) c[0xF2] = 0; if (c[0xF3] > 31) c[0xF3] = 10; if (c[0xE9] > 31) c[0xE9] = 10;   /* bytes left by older builds */
    if (c[0xE1] >= 1 && c[0xE1] <= 3) return c[0xE1];
    unsigned char* pd = *(unsigned char**)(P + 0x24); int rep = (pd && readable(pd, 0x14)) ? *(short*)(pd + 0x12) : 5000; unsigned h = hash3(*(int*)(P + 8), 77, 0);
    int k, n = 0; if (rep >= 9000) k = (h & 1) ? 2 : 1; else if (rep >= 7500) k = (h % 3 == 0) ? 1 : 3; else k = 3;
    if (k == 3) { static const unsigned char N[6] = { 8, 10, 12, 15, 16, 20 }; n = N[h % 6]; if (rep < 6000 && n > 12) n -= 4; }
    c[0xE1] = (unsigned char)k; c[0xE9] = (unsigned char)n; return k; }
/* v0.95 exact no-trade lists. A modified NTC names exact teams, as in real contracts: each summer (July 1) the player submits his list of the N clubs
   he will not go to, from his real reasons that year (home and family, favourite / disliked clubs, a contender or not for his age, the season's own
   reasons). The list is the same all season and changes only at the next submission, and the human is told the exact teams of his own players. */
static int g_day_seq, g_plan_cache_reset; static unsigned char* g_nhl[40]; static int g_nhl_n, g_nhl_day = -1;
/* the list holds for a day of one career. The screen asks too, also after the career has been closed or another save has been opened, when these men and clubs are gone: the first club must still stand where it stood */
static int g_nhl_at; static int nhl_clubs(void) { if (g_nhl_day == g_day_seq && g_nhl_n) { int m = 0; unsigned char** w = tbl_vec(6, &m); if (w && g_nhl_at < m && w[g_nhl_at] == g_nhl[0]) return g_nhl_n; } g_nhl_day = g_day_seq; g_nhl_n = 0; int n = 0; unsigned char** v = tbl_vec(6, &n);
    for (int i = 0; v && i < n && g_nhl_n < 40; i++) if (v[i] && club_is_nhl(v[i])) { if (!g_nhl_n) g_nhl_at = i; g_nhl[g_nhl_n++] = v[i]; } return g_nhl_n; }
/* a no-trade list is not only taste: the clubs next door that he plays against all the time, and the towns few players choose (the city's appeal in the database, ranked in the league) */
double rl_lists(unsigned char* P, unsigned char* club);   /* friends.inc: his brother plays there, a close friend, a coach he likes or cannot stand */
static double list_affinity(unsigned char* P, unsigned char* own, unsigned char* club, int m) { double a = club_affinity(P, club) + 30 * rl_lists(P, club); unsigned char *t = readable(club, 0x30) ? *(unsigned char**)(club + 0x2C) : 0, *o = own && readable(own, 0x30) ? *(unsigned char**)(own + 0x2C) : 0; if (!t || !readable(t, 0x28)) return a;
    double km = city_km(o, t); if (km >= 0 && km < 450) a -= 1.2; int lo = 0, eq = 0; for (int i = 0; i < m; i++) { unsigned char* u = readable(g_nhl[i], 0x30) ? *(unsigned char**)(g_nhl[i] + 0x2C) : 0; if (u && readable(u, 0x28)) { if (u[0x25] < t[0x25]) lo++; else if (u[0x25] == t[0x25]) eq++; } } return a + 2.0 * ((lo + 0.5 * eq) / (m > 0 ? m : 1) - 0.5); }
static int ntc_list(unsigned char* P, int n, unsigned char** out) {   /* the n clubs he likes least this season, his own club excluded; returns count */
    int m = nhl_clubs(); unsigned char* own = *(unsigned char**)(P + 0x34); double a[40]; unsigned char* c[40]; int k = 0;
    for (int i = 0; i < m; i++) { if (g_nhl[i] == own || !readable(g_nhl[i], 0x258)) continue; c[k] = g_nhl[i]; a[k] = list_affinity(P, own, g_nhl[i], m); k++; }
    for (int i = 0; i < k; i++) for (int j = i + 1; j < k; j++) if (a[j] < a[i] || (a[j] == a[i] && *(int*)(c[j] + 8) < *(int*)(c[i] + 8))) { double t = a[i]; a[i] = a[j]; a[j] = t; unsigned char* u = c[i]; c[i] = c[j]; c[j] = u; }
    if (n > k) n = k; for (int i = 0; i < n; i++) out[i] = c[i]; return n; }
static int ntc_blocked(unsigned char* P, unsigned char* dest, int n, double* aff) {   /* is dest on his submitted list? */
    if (aff) *aff = club_affinity(P, dest); unsigned char* L[40]; int k = ntc_list(P, n, L); for (int i = 0; i < k; i++) if (L[i] == dest) return 1; return 0; }
static int ic_man(unsigned char* P); static int g_rcl_dec; static int rcl_waive(unsigned char* P, unsigned char* dest, unsigned char* c, void* from);   /* realclauses.inc */
static char __fastcall waive_wrap(void* tm, void* edx, unsigned char* P, unsigned char* dest) { void* from = __builtin_return_address(0); { int stx_says(void*, void*); if (stx_says(P, dest)) return 1; }   /* startrade.inc: on his list */
    cache_reset_now(); char orig = g_waive(tm, edx, P, dest); unsigned char* c;
    if (!g_cl_on || !P || !dest || !readable(P, 0x80) || !readable(dest, 0x258) || !(c = main_contract(P)) || (c[0xCB] != 1 && !ic_man(P))) return orig;
    if (g_rcl_dec) return (char)rcl_waive(P, dest, c, from);
    /* v0.94 clause timing: not in force before its first season (young player's long deal); NMC / NTC step down to a modified list in its last years */
    if (c[0xF1] && g_season_year > 1900 && g_season_year < 2000 + c[0xF1]) { if (g_log) fprintf(g_log, "NTCW pid=%d dest=%d clause starts %d -> not in force\n", *(int*)(P + 8), *(int*)(dest + 8), 2000 + c[0xF1]); return 1; }
    if (!c[0xF1] && person_age(P) < 27) { if (g_log) fprintf(g_log, "NTCW pid=%d dest=%d age %d: clause not in force before UFA age -> 1\n", *(int*)(P + 8), *(int*)(dest + 8), person_age(P)); return 1; }   /* CBA: only in force once UFA-eligible (any deal, incl. the human's) */
    int k = clause_kind(P, c), n = c[0xE9]; double aff = 0; g_cl_asked++;
    if (k <= 2 && c[0xF2] && g_season_year >= 2000 + c[0xF2]) { k = 3; n = c[0xF3] ? c[0xF3] : 10; }
    if ((c[0xF9] & 0x08) || (signed char)c[0xF0] <= -40) {   /* he wants out: he names where he will go (his 5 favourite destinations) */
        int above = 0; double ad = club_affinity(P, dest); nhl_clubs(); for (int i = 0; i < g_nhl_n; i++) { unsigned char* cl = g_nhl[i]; if (!cl || cl == dest || !readable(cl, 0x258) || cl == *(unsigned char**)(P + 0x34)) continue; if (club_affinity(P, cl) > ad) above++; }
        int r = above < 5; if (r) g_cl_waived++; if (g_log) fprintf(g_log, "NTCW pid=%d dest=%d kind=%d wants-out list rank=%d -> %d\n", *(int*)(P + 8), *(int*)(dest + 8), k, above + 1, r); return (char)r; }
    if (k == 3 && !ntc_blocked(P, dest, n ? n : 10, &aff)) { if (g_log) fprintf(g_log, "NTCW pid=%d dest=%d kind=3 n=%d open aff=%.1f -> 1\n", *(int*)(P + 8), *(int*)(dest + 8), n, aff); g_cl_waived++; return 1; }
    if (k != 3) aff = club_affinity(P, dest);
    int h = (signed char)c[0xF0], loy = P[0x7B]; double w = aff + (h < 0 ? -h / 20.0 : -h / 50.0) - (loy - 10) / 4.0 + (orig ? 1.5 : 0) - (k == 2 ? 0.5 : 0);
    int r = w > 1.0; if (r) g_cl_waived++;
    if (g_log) fprintf(g_log, "NTCW pid=%d dest=%d kind=%d n=%d aff=%.1f happy=%d loy=%d orig=%d w=%.1f -> %d\n", *(int*)(P + 8), *(int*)(dest + 8), k, n, aff, h, loy, orig, w, r);
    return (char)r; }
static void clauses_install(void) {
    if (!g_ini[0]) return; g_cl_on = GetPrivateProfileIntA("clauses", "enabled", 1, g_ini); if (!g_cl_on) { logf_("contract clauses: off"); return; }
    static const unsigned char s_w[8] = {0x51,0x53,0x55,0x56,0x8B,0x74,0x24,0x14};
    g_waive = (waive_fn)detour(0x3A98B0, s_w, 8, (void*)waive_wrap, "will player waive NTC 0x7A98B0 (NTC/NMC/modified NTC)"); if (!g_waive) g_cl_on = 0; else { g_waive_hook = (char (__fastcall *)(void*, void*, void*, void*))waive_wrap; g_ntc_ask = GetPrivateProfileIntA("clauses", "ai_asks_first", 1, g_ini); } }

/* v0.88 media replies while the human GM is on vacation: NEWS_ITEM::default_action 0x91C880 picked "play down / criticise" (reply 2) unless the
   player's stat score was 5x the league average. Now it always gives the positive reply (build up praise / defend player / confirm in plans).
   Sites 0x91DAD0 (story 0x46) and 0x91DBAA (story 0x41): "test esi,esi; je" -> "mov al,1; jmp <apply reply>". [media] vacation_praise=1 */
static void media_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("media", "vacation_praise", 1, g_ini)) { logf_("media vacation replies: stock"); return; }
    static const unsigned char want[4] = { 0x85, 0xF6, 0x74, 0x2D }, put[4] = { 0xB0, 0x01, 0xEB, 0x4D }; static const unsigned RV[2] = { 0x91DACF, 0x91DBAA }; int ok = 0;
    for (int i = 0; i < 2; i++) { unsigned char* t = VA(RV[i]); DWORD old; if (memcmp(t, want, 4) == 0 && t[0x2D] == 0xB0 && t[0x2E] == 0x01 && VirtualProtect(t, 4, PAGE_EXECUTE_READWRITE, &old)) { memcpy(t, put, 4); VirtualProtect(t, 4, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 4); ok++; } }
    logf_("patch media replies on vacation -> praise/defend (0x91DACF, 0x91DBAA): %d of 2", ok); }
/* v0.88 AI managers answer media questions by their own man-management style (before: the engine passed the question number as the "reply", so AI
   GMs never really answered). Reply 1 = positive (praise / defend / confirm), 2 = negative (play down / criticise / admit), 3 = no comment.
   The engine's own effect function 0x72EB10 then applies the same morale / happiness effects a human reply would have. Human clubs: unchanged. */
static unsigned g_mai_n[4];
__attribute__((used)) int __cdecl media_ai(unsigned char* pl, unsigned char* club, int sub, int orig) {
    sub &= 0xFFFF; if (!g_media_ai || !club || !readable(club, 0xA0)) return orig; unsigned char* gm = *(unsigned char**)(club + 0x9C);
    if (!gm || !readable(gm, 0x80) || (*(unsigned*)(gm + 0x40) & 0x20)) return orig; unsigned char* npd = *(unsigned char**)(gm + 0x2C); if (!npd || !readable(npd, 0x30)) return orig;
    int A = 0; (void)A; int dis = npd[0x17 + 4] / 5, mm = npd[0x17 + 9] / 5, mot = npd[0x17 + 10] / 5, pat = npd[0x17 + 11] / 5, tem = gm[0x7F];
    if (tem > 20) tem /= 5; int tone = 2 * mm + mot + tem + pat - dis;
    int good = 0, fav = 0, bad = 0; if (pl && readable(pl, 0x80)) { unsigned char* r = season_rec(pl); if (r && r[0xC] >= 5) { int avg = *(unsigned short*)(r + 0x1C) * 10 / r[0xC]; good = avg >= 70 ? 1 : (avg < 63 ? -1 : 0); }
        typedef char (__fastcall *pref_fn)(void*, void*); fav = ((pref_fn)VA(0x9F1760))(pl, gm) != 0; bad = ((pref_fn)VA(0x9F1790))(pl, gm) != 0; }
    int ps = tone + (good > 0 ? 15 : 0) + (fav ? 10 : 0) - (bad ? 15 : 0) - (good < 0 ? 10 : 0) + (int)rnd(15); int rep;
    if (sub >= 0x1D && sub <= 0x29) rep = (dis >= 15 && pl && readable(pl, 0x80) && pl[0x7D] < 8) ? 2 : 1;
    else if (sub == 0x35) rep = 3; else if (sub == 0x42) rep = dis >= 13 ? 2 : 1; else if (sub == 0x1B) rep = mm >= 12 ? 1 : 3;
    else if (sub == 0x2A || sub == 0x2B) rep = (tone >= 45 || good > 0) ? 1 : (tem <= 7 ? 2 : 3);
    else rep = ps >= 55 ? 1 : (ps >= 35 ? 3 : 2);
    g_mai_n[rep]++; if (g_log && g_verbose) fprintf(g_log, "MEDIA club=%d sub=%d tone=%d ps=%d -> %d\n", *(int*)(club + 8), sub, tone, ps, rep); return rep; }
static int g_mai_reply; static unsigned char* g_fa2560; static unsigned char *g_mai_backA, *g_mai_backB, *g_mai_backC;
__attribute__((naked)) static void mai_caveA(void) { __asm__ volatile(   /* 0x7F9641: player edi, club [esp+0x10], subtype ebx, orig [esp+0x14] */
    "pushl %%eax\n\t pushl %%ecx\n\t pushl %%edx\n\t pushl 0x20(%%esp)\n\t pushl %%ebx\n\t pushl 0x24(%%esp)\n\t pushl %%edi\n\t call _media_ai\n\t addl $16,%%esp\n\t movl %%eax,%0\n\t"
    "popl %%edx\n\t popl %%ecx\n\t popl %%eax\n\t pushl %0\n\t movl %1,%%ecx\n\t movl (%%ecx),%%ecx\n\t jmp *%2\n\t" :: "m"(g_mai_reply), "m"(g_fa2560), "m"(g_mai_backA)); }
__attribute__((naked)) static void mai_caveB(void) { __asm__ volatile(   /* 0x80A3FC: player esi, club ebx, subtype [esp+0xC], orig [esp+0x1C] */
    "pushl %%eax\n\t pushl %%ecx\n\t pushl %%edx\n\t pushl 0x28(%%esp)\n\t pushl 0x1C(%%esp)\n\t pushl %%ebx\n\t pushl %%esi\n\t call _media_ai\n\t addl $16,%%esp\n\t movl %%eax,%0\n\t"
    "popl %%edx\n\t popl %%ecx\n\t popl %%eax\n\t pushl %0\n\t movl %1,%%ecx\n\t movl (%%ecx),%%ecx\n\t jmp *%2\n\t" :: "m"(g_mai_reply), "m"(g_fa2560), "m"(g_mai_backB)); }
__attribute__((naked)) static void mai_caveC(void) { __asm__ volatile(   /* 0x800A40: player ebx, club esi, subtype eax, orig 0; must keep eax */
    "pushl %%eax\n\t pushl %%ecx\n\t pushl %%edx\n\t pushl $0\n\t pushl %%eax\n\t pushl %%esi\n\t pushl %%ebx\n\t call _media_ai\n\t addl $16,%%esp\n\t movl %%eax,%0\n\t"
    "popl %%edx\n\t popl %%ecx\n\t popl %%eax\n\t movl %1,%%ecx\n\t movl (%%ecx),%%ecx\n\t pushl %0\n\t jmp *%2\n\t" :: "m"(g_mai_reply), "m"(g_fa2560), "m"(g_mai_backC)); }
static void media_ai_install(void) {
    if (!g_ini[0] || !(g_media_ai = GetPrivateProfileIntA("media", "ai_replies", 1, g_ini))) { logf_("media AI replies: stock"); return; }
    g_fa2560 = VA(0xFA2560);
    static const unsigned char sA[10] = {0xFF,0x74,0x24,0x14,0x8B,0x0D,0x60,0x25,0xFA,0x00}, sB[10] = {0xFF,0x74,0x24,0x1C,0x8B,0x0D,0x60,0x25,0xFA,0x00}, sC[8] = {0x8B,0x0D,0x60,0x25,0xFA,0x00,0x6A,0x00};
    struct { unsigned va; const unsigned char* s; int n; void* cave; unsigned char** back; } P[3] = { {0x7F9641, sA, 10, (void*)mai_caveA, &g_mai_backA}, {0x80A3FC, sB, 10, (void*)mai_caveB, &g_mai_backB}, {0x800A40, sC, 8, (void*)mai_caveC, &g_mai_backC} };
    int ok = 0; for (int i = 0; i < 3; i++) { unsigned char* t = VA(P[i].va); unsigned char sig[10]; memcpy(sig, P[i].s, P[i].n);
        /* the absolute operand 0xFA2560 is relocated in memory: compare it relocated */
        unsigned rel = (unsigned)(uintptr_t)VA(0xFA2560); int off = (i == 2) ? 2 : 6; memcpy(sig + off, &rel, 4);
        DWORD old; if (memcmp(t, sig, P[i].n) != 0 || !VirtualProtect(t, P[i].n, PAGE_EXECUTE_READWRITE, &old)) continue;
        *P[i].back = t + P[i].n; t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)P[i].cave - (t + 5)); for (int k = 5; k < P[i].n; k++) t[k] = 0x90; VirtualProtect(t, P[i].n, old, &old); FlushInstructionCache(GetCurrentProcess(), t, P[i].n); ok++; }
    logf_("patch AI media replies by GM style (0x7F9641, 0x80A3FC, 0x800A40): %d of 3", ok); }
/* v0.89 a player who wants out and is not traded: every 14 days his happiness drops (complaints, effort), his morale slips; logged as HOLDOUT.
   Runs once per game day from the daily contract pass 0x6AEB40 (entry stub, arguments untouched). [clauses] holdout=1 */
static int g_hold_on = 1, g_hold_end = 60; static unsigned g_holdout_n; static int le_unhappy(unsigned char* P, unsigned char* club, int st, int why, float g);   /* live_edit.inc */
#define HOLD_MAX 2048
static int g_hold_pid[HOLD_MAX], g_hold_day[HOLD_MAX], g_hold_last[HOLD_MAX], g_hold_cnt;
static int g_day_seq;   /* game days seen */
void pc_daily(void); void reinjury_daily(void); void stories_daily(void); void intlev_daily(void); void dirty_daily(void); void minds_daily(void); void recap_daily(void); void photos_daily(void); void coachmind_daily(void);
static int g_day_last = -1; void ld_daily(void); void frenzy_reset(void); void roles_loaded(void); void roles_daily(void); void adv_loaded(void); void adv_daily(void); void pf_day_tick(void); void camp_loaded(void); void systems_loaded(void); void systems_daily(void); static void protect_daily(void); void camp_daily(void); void staffrole_ui_daily(void); void junior_daily(void); void develop_loaded(void); void develop_daily(void); void devpath_daily(void); void relations_daily(void); void newgen_daily(void); void office_daily(void); void ash_daily(void); void yk_daily(void); void f1d_daily(void); void l50_daily(void); void fm_daily(void); void td_daily(void); void staffadvice_daily(void); void styles_daily(void); void scouts_daily(void); void depts_daily(void); void clause_seed(void); void signed_scan(void);
void fin_daily(void); void wp_daily(void); void fin_reset(void); void frenzy_daily(void);
void wv_reset(void);
void cache_reset_now(void) { if (!g_cache_reset) return; wv_reset(); g_cache_reset = 0; rc_forget(); g_day_last = -1; fin_reset(); g_tl_n = 0; g_npend = 0; g_hold_cnt = 0; g_dbobj = 0; g_tbl_db = 0; g_nhl_n = 0; g_nhl_day = -1; g_plan_cache_reset = 1; if (g_log) fprintf(g_log, "CACHERESET\n"); }
static void career_begin(void); void crashlog_daily(void); void top_daily(void); void statlog_daily(void); void usage_daily(void); void fightstat_daily(void);
#include "speed_daily.inc"
__attribute__((used)) void __cdecl daily_tick(void) { rc_forget();
    career_poll();   /* a new career in the same session: known before the letters of yesterday go out, or the old career's waivers and offers would be told in the new one */
    { void wire_tick(void); wire_tick(); }   /* wire.inc: yesterday's waivers in one message */
    career_begin(); { void wa_tick(void); wa_tick(); }   /* awayhelp.inc */   /* a load, or a new career in the same session: savestate.inc */
    { unsigned char* d = VA(0xFDA046); int key = *(unsigned short*)(d + 2) * 400 + *(unsigned short*)d; if (key == g_day_last) return; g_day_last = key; }   /* the pass runs once per time slot (3 a day): act once per day */
    pf_day_tick(); crashlog_daily(); g_day_seq++; { void sit_daily(void); sit_daily(); } if (g_log) fflush(g_log); { unsigned char* d = VA(0xFDA046); int dy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2); if (dy >= 0 && dy < 367 && yr > 1900 && yr < 2200) { g_doy = dy; g_season_year = dy >= 181 + (d[4] ? 1 : 0) ? yr : yr - 1; } }
    fin_daily(); wp_daily(); { void repu_daily(void); repu_daily(); } clause_seed(); signed_scan(); frenzy_daily(); roles_daily(); adv_daily(); camp_daily(); systems_daily(); junior_daily(); develop_daily(); devpath_daily(); newgen_daily(); relations_daily(); staffrole_ui_daily(); staffrole_daily(); protect_daily(); office_daily(); fm_daily(); pc_daily(); td_daily(); ag_daily(); ash_daily(); yk_daily(); f1d_daily(); l50_daily(); ld_daily(); staffadvice_daily(); styles_daily(); scouts_daily(); depts_daily(); { void scouts_first(void); scouts_first(); } farmstaff_daily(); { void managers_daily(void); managers_daily(); } top_daily(); statlog_daily(); usage_daily(); fightstat_daily();
    reinjury_daily(); stories_daily(); intlev_daily(); dirty_daily(); minds_daily(); recap_daily(); coachmind_daily(); photos_daily();
    { void bodygrow_daily(void); bodygrow_daily(); } { void roots_daily(void); roots_daily(); } { void hist_daily(void); hist_daily(); } { void drafthist_daily(void); drafthist_daily(); } { void rivalry_daily(void); rivalry_daily(); } { void review_daily(void); review_daily(); } { void leaguerec_daily(void); leaguerec_daily(); } { void ts_daily(void); ts_daily(); }   /* threestars.inc */ { void tree_daily(void); tree_daily(); }   /* roots.inc */
    { void faces_daily(void); faces_daily(); }   /* faces.inc */ { void awards_daily(void); awards_daily(); }   /* awards.inc */ { void awardshow_daily(void); awardshow_daily(); }   /* awardshow.inc, after awards_daily */ { void cupday_daily(void); cupday_daily(); } { void afterhockey_daily(void); afterhockey_daily(); }   /* cupday.inc, after awards_daily and hist_daily */ { void talks_daily(void); talks_daily(); }   /* talks.inc */ { void hof_daily(void); hof_daily(); } { void outdoor_daily(void); outdoor_daily(); } { void milestones_daily(void); milestones_daily(); } { void allstar_daily(void); allstar_daily(); } { void media_daily(void); media_daily(); }   /* hof.inc */
    { void captains_daily(void); captains_daily(); } { void staff2_daily(void); staff2_daily(); } { void glue_daily(void); glue_daily(); } { void ce_daily(void); ce_daily(); } { void postage_daily(void); postage_daily(); } { void census_daily(void); census_daily(); } { void natstaff_daily(void); natstaff_daily(); } { void gmnews_daily(void); gmnews_daily(); } { void qol10_daily(void); qol10_daily(); } { void staffend_daily(void); staffend_daily(); } { void officemail_daily(void); officemail_daily(); } { void sitout_daily(void); sitout_daily(); } { void reset_daily(void); reset_daily(); } { void draftmen_daily(void); draftmen_daily(); { void draftage_daily(void); draftage_daily(); } }   /* captains.inc */
    if (!g_hold_on || !g_tl_vt) return;
    for (int i = g_hold_cnt - 1; i >= 0; i--) if (g_day_seq - g_hold_last[i] > 30) { g_hold_pid[i] = g_hold_pid[--g_hold_cnt]; g_hold_day[i] = g_hold_day[g_hold_cnt]; g_hold_last[i] = g_hold_last[g_hold_cnt]; }   /* everybody still here is looked at every two weeks: he has retired, has no club or plays for a human now. They filled the list for good */
    static unsigned char on[1 << 15]; memset(on, 0, sizeof on); for (int i = 0; i < g_hold_cnt; i++) on[g_hold_pid[i] >> 3 & 0x7FFF] |= 1 << (g_hold_pid[i] & 7);   /* who may be on the list */
    int nclb = 0; unsigned char** clb = tbl_vec(6, &nclb);   /* every league */
    for (int c = 0; clb && c < nclb; c++) { unsigned char* club = clb[c]; if (!club || !readable(club, 0xac + 90 * 4) || !*(unsigned char**)(club + 0x30) || club_human(club)) continue;
        for (int k = 0; k < 90; k++) { unsigned char* p = *(unsigned char**)(club + 0xac + k * 4); if (!p || (unsigned)p < 0x10000 || !readable(p, 0x80) || *(unsigned*)p != g_tl_vt) continue;
            unsigned char* ct = main_contract(p); if (!ct || (!(ct[0xF9] & 0x08) && !g_hold_cnt)) continue; int pid = *(int*)(p + 8), i;
            i = g_hold_cnt; if (on[pid >> 3 & 0x7FFF] >> (pid & 7) & 1) for (i = 0; i < g_hold_cnt && g_hold_pid[i] != pid; i++) ;
            if (!(ct[0xF9] & 0x08)) { if (i < g_hold_cnt) { g_hold_pid[i] = g_hold_pid[--g_hold_cnt]; g_hold_day[i] = g_hold_day[g_hold_cnt]; g_hold_last[i] = g_hold_last[g_hold_cnt]; } continue; }
            if (i == g_hold_cnt) { if (g_hold_cnt >= HOLD_MAX) continue; g_hold_pid[i] = pid; g_hold_day[i] = g_day_seq; g_hold_last[i] = g_day_seq; g_hold_cnt++; on[pid >> 3 & 0x7FFF] |= 1 << (pid & 7); continue; }
            if (g_day_seq - g_hold_last[i] < 14) continue; g_hold_last[i] = g_day_seq;
            if (g_hold_end > 0 && g_day_seq - g_hold_day[i] >= g_hold_end + pid % 30 && !club_is_nhl(club)) { le_unhappy(p, club, 0, 0, 0);
                /* le_unhappy clears a request of playermind.inc only. One made by the game itself, or with [minds] off, stayed: 12 of the first 38 were back on the list. The bit of the request goes, and he is no longer so unhappy that the game asks again at once (0x98BA50: under -70 - loyalty) */
                if (ct[0xF9] & 0x08) { ct[0xF9] &= ~0x08; if ((signed char)ct[0xF0] < -40) ct[0xF0] = (unsigned char)(signed char)-40; }
                if (g_log) fprintf(g_log, "HOLDEND pid=%d club=%d days=%d: he takes the request back\n", pid, *(int*)(club + 8), g_day_seq - g_hold_day[i]); g_hold_pid[i] = g_hold_pid[--g_hold_cnt]; g_hold_day[i] = g_hold_day[g_hold_cnt]; g_hold_last[i] = g_hold_last[g_hold_cnt]; continue; }   /* below the NHL hardly anybody can trade him: nobody sits at -100 for two years */
            int prof = p[0x7D], tem = p[0x7F], drop = 3 + (prof < 8 ? 3 : 0) + (tem < 8 ? 2 : 0) + (int)(5.5 + 2.0 * ag_c(p, AG_TOUGH)) - 5; int h = (signed char)ct[0xF0] - drop; if (h < -100) h = -100; ct[0xF0] = (unsigned char)(signed char)h;
            unsigned char* pd = *(unsigned char**)(p + 0x24); if (pd && readable(pd, 0x20) && pd[0x1B] > 5) pd[0x1B] -= (prof < 8 ? 2 : 1);
            g_holdout_n++; if (g_log) fprintf(g_log, "HOLDOUT pid=%d club=%d days=%d happy=%d prof=%d temp=%d\n", pid, *(int*)(club + 8), g_day_seq - g_hold_day[i], h, prof, tem); } } }
/* end of the timed names */
#include "speed_daily_end.inc"
static unsigned char* g_daily_tramp;
__attribute__((naked)) static void daily_stub(void) { __asm__ volatile("pushal\n\t pushfl\n\t call _daily_timed\n\t popfl\n\t popal\n\t jmp *%0\n\t" :: "m"(g_daily_tramp)); }
static void holdout_install(void) { if (!g_ini[0]) return; g_hold_on = GetPrivateProfileIntA("clauses", "holdout", 1, g_ini); g_hold_end = GetPrivateProfileIntA("clauses", "holdout_end", 60, g_ini);   /* the daily pass is always installed: finance, news, plans and memory use it */
    static const unsigned char s[6] = {0x81,0xEC,0x10,0x06,0x00,0x00}; g_daily_tramp = detour(0x2AEB40, s, 6, (void*)daily_stub, "daily contract pass 0x6AEB40 (unhappy players)"); if (!g_daily_tramp) g_hold_on = 0; }
/* v0.99 an NMC in force also means no waivers without consent: the AI roster routines cannot remove
   an NMC player from the roster; the club has to trade him (with his consent), keep him or buy him out. Human waivers are unchanged. */
static unsigned g_nmc_waive_block; static int nmc_in_force(unsigned char* P);
static unsigned char *g_keep_yes, *g_keep_no, *g_keep_over;
int wv_held(int pid); int wc_stays(int pid); int __cdecl wc_go(unsigned char* P);   /* waivercut.inc: he goes down whatever the count says */
__attribute__((used)) int __cdecl nmc_keep(unsigned char* P) { if (P && readable(P, 0x80) && wv_held(*(int*)(P + 8))) return 1; if (!g_cl_on || !P || !readable(P, 0x80) || !nmc_in_force(P)) return 0; g_nmc_waive_block++; if (g_log && g_nmc_waive_block < 200) fprintf(g_log, "NMCKEEP pid=%d\n", *(int*)(P + 8)); return 1; }
/* keep / remove test 0x7548C4 "test bl,bl; jne keep": EDI = person. An NMC in force = keep, before any roster count is changed. */
/* the roster pass only (0x7548C4): the cap dump and the import trim ask nmc_keep, a picked man is not safe from those */
int wc_rest(unsigned char* P); int wc_keeps(unsigned char* P);   /* waivercut.inc */ int rk_keep(unsigned char* P);   /* rosterkeep.inc */
__attribute__((used)) int __cdecl keep_ask(unsigned char* P) { return nmc_keep(P) || rk_keep(P) || wc_rest(P) || (P && readable(P, 0x80) && wc_stays(*(int*)(P + 8))) || wc_keeps(P); }
__attribute__((naked)) static void keep_stub(void) { __asm__ volatile("pushal\n\t pushl %%edi\n\t call _wc_go\n\t addl $4,%%esp\n\t cmpl $1,%%eax\n\t popal\n\t je 2f\n\t jg 3f\n\t testb %%bl,%%bl\n\t jne 1f\n\t pushal\n\t pushl %%edi\n\t call _keep_ask\n\t addl $4,%%esp\n\t testl %%eax,%%eax\n\t popal\n\t jne 1f\n 2:\n\t jmp *%1\n 1:\n\t jmp *%0\n 3:\n\t movl 0x10(%%esp),%%ecx\n\t movb 0x36(%%esp),%%bh\n\t movb 0x26(%%esp),%%bl\n\t jmp *%2\n\t" :: "m"(g_keep_yes), "m"(g_keep_no), "m"(g_keep_over));   /* 3: a cut of the camp (wc_go = 2). While a camp is open 0x7548DB passes over everybody who needs waivers: straight to 0x7549E2, with what the code there expects (club, men here, needs waivers) */ }
/* the cap dump (0x7561F2) and the import trim (0x7570F4) pick candidates to waive, release or send down: an NMC player is not a candidate */
static unsigned char *g_cd_go, *g_cd_no, *g_tr_go, *g_tr_no;
__attribute__((naked)) static void capdump_stub(void) { __asm__ volatile("pushal\n\t pushl %%ebp\n\t call _nmc_keep\n\t addl $4,%%esp\n\t testl %%eax,%%eax\n\t popal\n\t jne 1f\n\t movb 0xda(%%ebx),%%al\n\t jmp *%0\n 1:\n\t jmp *%1\n\t" :: "m"(g_cd_go), "m"(g_cd_no)); }
__attribute__((naked)) static void trim_stub(void) { __asm__ volatile("testl %%edi,%%edi\n\t je 1f\n\t pushal\n\t pushl %%esi\n\t call _nmc_keep\n\t addl $4,%%esp\n\t testl %%eax,%%eax\n\t popal\n\t jne 1f\n\t jmp *%0\n 1:\n\t jmp *%1\n\t" :: "m"(g_tr_go), "m"(g_tr_no)); }
static void nmc_skip_install(void) { static const unsigned char s1[6] = {0x8A,0x83,0xDA,0,0,0}, s2[8] = {0x85,0xFF,0x0F,0x84,0x9C,0x01,0,0}; DWORD old; int ok = 0; g_cd_go = VA(0x7561F8); g_cd_no = VA(0x7567FD); g_tr_go = VA(0x7570FC); g_tr_no = VA(0x757298);
    unsigned char* a = VA(0x7561F2); if (!memcmp(a, s1, 6) && VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &old)) { a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)capdump_stub - (a + 5)); a[5] = 0x90; VirtualProtect(a, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 6); ok++; }
    a = VA(0x7570F4); if (!memcmp(a, s2, 8) && VirtualProtect(a, 8, PAGE_EXECUTE_READWRITE, &old)) { a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)trim_stub - (a + 5)); a[5] = a[6] = a[7] = 0x90; VirtualProtect(a, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 8); ok++; }
    logf_("NMC players are not cap-dump / trim candidates: %d of 2", ok); }
static void nmc_waive_install(void) { if (!g_cl_on || !g_ini[0] || !GetPrivateProfileIntA("clauses", "nmc_blocks_waivers", 1, g_ini)) return;
    nmc_skip_install(); unsigned char* a = VA(0x7548C4); static const unsigned char k[8] = {0x84,0xDB,0x0F,0x85,0xD3,0x07,0x00,0x00}; DWORD old; if (memcmp(a, k, 8) || !VirtualProtect(a, 8, PAGE_EXECUTE_READWRITE, &old)) { logf_("NMC keeps roster spot: bytes differ, skipped"); return; }
    g_keep_yes = VA(0x75509F); g_keep_no = VA(0x7548CC); g_keep_over = VA(0x7549E2); a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)keep_stub - (a + 5)); a[5] = a[6] = a[7] = 0x90; VirtualProtect(a, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 8); logf_("a no-move clause in force keeps an AI club's player off waivers and out of the minors (0x7548C4): OK"); }
/* the engine copies a contract field by field and skips the padding bytes the mod uses for clause kind, list size, start and step-down (0x5A2160);
   its constructor (0x980330) leaves them as garbage. Carry them and clear them, otherwise a clause does not survive the signing. */
typedef void* (__fastcall *ccopy_fn)(unsigned char*, void*, unsigned char*); static ccopy_fn g_ccopy; typedef unsigned char* (__fastcall *cctor_fn)(unsigned char*, void*); static cctor_fn g_cctor;
static void* __fastcall ccopy_wrap(unsigned char* d, void* edx, unsigned char* s) { unsigned char a = s[0xE1], b = s[0xE9], c = s[0xF1], e = s[0xF2], f = s[0xF3]; void* r = g_ccopy(d, edx, s); d[0xE1] = a; d[0xE9] = b; d[0xF1] = c; d[0xF2] = e; d[0xF3] = f; return r; }
static unsigned char* __fastcall cctor_wrap(unsigned char* o, void* edx) { unsigned char* r = g_cctor(o, edx); o[0xE1] = o[0xE9] = o[0xF1] = o[0xF2] = o[0xF3] = 0; return r; }
static void clause_carry_install(void) { static const unsigned char s1[5] = {0x53,0x55,0x56,0x8B,0xF1}, s2[7] = {0x8B,0xD1,0x33,0xC0,0x0F,0x57,0xC0};
    g_cctor = (cctor_fn)detour(0x580330, s2, 7, (void*)cctor_wrap, "contract constructor 0x980330 (clear clause bytes)"); if (g_cctor) g_ccopy = (ccopy_fn)detour(0x1A2160, s1, 5, (void*)ccopy_wrap, "contract copy 0x5A2160 (clauses survive signing)"); }

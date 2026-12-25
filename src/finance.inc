/* v0.93 yearly league money (FINANCE_RULES_MAP.md, FINANCE_FA_DESIGN.md). The engine never changes the cap, floor or wage limits after a new game.
   Each day (daily pass) the mod checks the NHL rules against the schedule for the current league year (July 1 - June 30) and, when they differ,
   writes: cap, floor (engine setters), max salary (20% of cap: rules 13/14), minimum salary (rule 9) and ELC minimum (52), ELC maximum (11),
   max term (15 = 6; the engine adds 1 for the player's own club = 7), buried allowance (121), offer-sheet brackets (115-120) and qualifying-offer
   bands (129/131/133) scaled with the cap, the NHL finance-info wage curve (+0x14/+0x18/+0x1C x growth, +0x38 = minimum) and NHL club budgets
   (club+0x24 x growth). Real numbers: 2026-27 $104.0M/$76.9M/$850k, 2027-28 $113.5M/$83.9M/$900k, 2028-29 $127.5M (NHL estimate)/$950k,
   2029-30 min $1.0M; after that cap +[finance] growth_pct per year (default 5), floor 73.9% of cap, min and ELC follow. Idempotent: compares with the save. */
static int g_fin_on = 1, g_fin_growth = 5, g_fin_applied = -1;
static void fin_schedule(int S, int* cap, int* floor_, int* mn, int* elc) {
    static const int C[4] = { 104000000, 113500000, 127500000, 133900000 }, F[4] = { 76900000, 83900000, 94200000, 98900000 }, M[4] = { 850000, 900000, 950000, 1000000 };
    if (S <= 2029) { int i = S - 2026; if (i < 0) i = 0; *cap = C[i]; *floor_ = F[i]; *mn = M[i]; }
    else { double c = C[3]; for (int y = 2030; y <= S; y++) c *= 1.0 + g_fin_growth / 100.0; if (c > 490e6) c = 490e6;   /* a fifth of it is the maximum salary, and 100M means "will not sign" (fin_sentinel_up). Reached in 2056 with 5% a year, in 2037 with 20% */ *cap = (int)(c / 100000.0 + 0.5) * 100000; *floor_ = (int)(*cap * 0.739 / 100000.0 + 0.5) * 100000; *mn = (int)(M[3] * pow(*cap / (double)C[3], 0.9) / 25000.0 + 0.5) * 25000; }   /* the agreement ends in 2030: from then on the minimum follows the cap, a little slower (it was 0.82% of it in 2026, 0.75% in 2029) */
    *elc = S <= 2026 ? 1000000 : S <= 2029 ? *mn + 175000 : (int)(*mn * 1.175); }
/* a dollar mark written for the cap of 2026-27 (104M), in the money of this season: 2.5M there are 5.5M under a cap of 229M */
static double fin_d(double x) { static int S = -1; static double k = 1; if (S != g_season_year) { int c, f, m, e; S = g_season_year; fin_schedule(S < 2026 ? 2026 : S, &c, &f, &m, &e); k = g_fin_on ? c / 104e6 : 1; } return x * k; }
static unsigned char* fin_nhl(unsigned char** obj_out, unsigned char** fi_out) {
    unsigned char* tm = *(unsigned char**)VA(0xFA25A4); if (!tm || !readable(tm, 0x9C0)) return 0;
    unsigned char** b = *(unsigned char***)(tm + 0x9B4); unsigned char** e = *(unsigned char***)(tm + 0x9B8); if (!b || e < b || e - b > 2000) return 0;
    for (unsigned char** o = b; o < e; o++) { unsigned char* obj = *o; if (!obj || !readable(obj, 4)) continue; unsigned char* rec = *(unsigned char**)obj; if (!rec || !readable(rec, 0x44)) continue;
        unsigned char* comp = *(unsigned char**)(rec + 0x20); if (!comp || !readable(comp, 0x10) || *(int*)(comp + 0xC) != 11000) continue;
        *obj_out = obj; *fi_out = 0;
        /* finance-info record of the NHL: a DB table whose records have +0x10 == comp and plausible max wages at +0x14 */
        if (!g_dbobj) { int nn; tbl_vec(6, &nn); }
        if (g_dbobj) for (int i = 0; i < 99 && !*fi_out; i++) { unsigned char* e2 = *(unsigned char**)(g_dbobj + 8 + i * 4); if (!e2 || !readable(e2, 16)) continue;
            unsigned char* vec = *(unsigned char**)(e2 + 8); if (!vec || !readable(vec, 8)) continue; unsigned char** fb = *(unsigned char***)vec; unsigned char** fe = *(unsigned char***)(vec + 4); if (!fb || fe <= fb || fe - fb > 20000 || !readable(fb, (unsigned)((fe - fb) * 4))) continue;
            for (unsigned char** f = fb; f < fe; f++) if (*f && readable(*f, 0x50) && *(unsigned char**)(*f + 0x10) == comp) { int w = *(int*)(*f + 0x14); if (w >= 1000000 && w <= 100000000) { *fi_out = *f; if (g_log) fprintf(g_log, "FINFI table=%d id=%d maxF=%d maxD=%d maxG=%d min=%d\n", *(short*)(e2 + 4), i, w, *(int*)(*f + 0x18), *(int*)(*f + 0x1C), *(int*)(*f + 0x38)); } break; } }
        return rec; }
    return 0; }
static int rule_get(unsigned char* rec, int id) { int* b = *(int**)(rec + 0x24); int* e = *(int**)(rec + 0x28); if (!b || e < b || e - b > 1000) return -1; for (int* p = b; p < e; p += 2) if (p[0] == id) return p[1]; return -1; }
static void rule_set(unsigned char* rec, int id, int v) { int* b = *(int**)(rec + 0x24); int* e = *(int**)(rec + 0x28); if (!b || e < b || e - b > 1000) return; for (int* p = b; p < e; p += 2) if (p[0] == id) { p[1] = v; return; }
    typedef void (__fastcall *add_fn)(void*, void*, int, int, int); ((add_fn)VA(0xAC5B30))(rec + 0x24, 0, id, v, 0); }
void fin_reset(void) { g_fin_applied = -1; }
/* the engine writes 35,000,000 for "he will not sign" and tests >= 30,000,000. When the maximum salary reaches that (cap over 150M, about 2032) both move up to
   110M / 100M: 9 compare immediates, one shared float, the 35M writers (int and float). All or nothing, bytes checked first. */
static int fin_sentinel_up(void) { static int done; if (done) return done > 0; static const unsigned C[] = { 0x5A2E16, 0x5A361F, 0x6819A2, 0x682D76, 0x682F0A, 0x6B2B7D, 0x6B2BF1, 0x983A7E }, W[] = { 0x6B4380, 0x983898, 0x9853C4, 0x989590 }, WF[] = { 0x986BFD, 0x986E2C, 0xF6ADD8 };
    int fix[16]; unsigned at[16]; int n = 0; float hi = 110000000.0f; for (unsigned i = 0; i < 8; i++) { unsigned a = 0; for (int d = -2; d <= 2; d++) if (*(int*)VA(C[i] + d) == 30000000) a = C[i] + d; if (!a) { done = -1; return 0; } at[n] = a; fix[n++] = 100000000; }
    for (unsigned i = 0; i < 4; i++) { if (*(int*)VA(W[i]) != 35000000) { done = -1; return 0; } at[n] = W[i]; fix[n++] = 110000000; } for (unsigned i = 0; i < 3; i++) { if (*(float*)VA(WF[i]) != 35000000.0f) { done = -1; return 0; } at[n] = WF[i]; memcpy(&fix[n++], &hi, 4); } float* f = (float*)VA(0xF6ADD4); if (*f != 30000000.0f) { done = -1; return 0; } DWORD o;
    for (int i = 0; i < n; i++) if (VirtualProtect(VA(at[i]), 4, PAGE_EXECUTE_READWRITE, &o)) { *(int*)VA(at[i]) = fix[i]; VirtualProtect(VA(at[i]), 4, o, &o); FlushInstructionCache(GetCurrentProcess(), VA(at[i]), 4); }
    if (VirtualProtect(f, 4, PAGE_READWRITE, &o)) { *f = 100000000.0f; VirtualProtect(f, 4, o, &o); } done = 1; logf_("max salary over 30M: the engine's \"will not sign\" mark moved to 110M"); return 1; }
/* a player's ask above 10M (defence) / 11.5M (forwards, goalies) counts only 20% in the engine: numbers from an 80M cap. They follow the cap: 13% and 14.5% of it,
   so a superstar asks for the 13-16% he gets in real life. Own floats; the shared constants are not touched. */
static float g_fin_soft[2] = { 10000000.0f, 11500000.0f };
static void fin_soft_cap(int cap) { static int st; if (!cap) return; float a = cap * 0.13f, b = cap * 0.145f; g_fin_soft[0] = a < 1.0e7f ? 1.0e7f : a; g_fin_soft[1] = b < 1.15e7f ? 1.15e7f : b; if (st) return; st = -1;
    unsigned char *p = VA(0x98A606), *q = VA(0x98A610); static const unsigned char s[4] = { 0xF3, 0x0F, 0x10, 0x15 }; DWORD o; if (memcmp(p, s, 4) || memcmp(q, s, 4) || *(float**)(p + 4) != (float*)VA(0xF6ADC8) || *(float**)(q + 4) != (float*)VA(0xF6ADCC) || !VirtualProtect(p, 18, PAGE_EXECUTE_READWRITE, &o)) { logf_("salary ask threshold: bytes differ, stock"); return; }
    *(float**)(p + 4) = &g_fin_soft[0]; *(float**)(q + 4) = &g_fin_soft[1]; VirtualProtect(p, 18, o, &o); FlushInstructionCache(GetCurrentProcess(), p, 18); st = 1; logf_("salary ask threshold follows the cap: %.1fM / %.1fM", g_fin_soft[0] / 1e6, g_fin_soft[1] / 1e6); }
/* The engine's last check when a contract is signed (0x6BA7B9 in 0x6BA6C0): a first year above 20,000,000 counts as an error, and the whole deal is written again with 160 dollars a year for each point of the club's reputation, about 1.3M.
   Luke Hughes agreed to 22.55M x 6 (23.6M in the first year) and got 1.29M x 6 (July 1 2032, club of 8,083 points). 20M was far above every salary of a cap of 80M; since 2026 it is under the maximum. An extension of a man who earns
   20M already went the same way. The mark is now the maximum salary and 15% more: still under the 35M / 110M of "will not sign", so real errors are caught as before. For every club, a person's too */
static void fin_big_deal(int cap) { static int st; unsigned char* p = VA(0x6BA7B9); DWORD o; if (!st) { static const unsigned char s[5] = { 0x3D, 0x00, 0x2D, 0x31, 0x01 }; st = memcmp(p, s, 5) ? -1 : 1; if (st < 0) logf_("deals above 20M a year: bytes differ, stock"); } if (st < 0) return;
    int v = (int)(cap / 5 * 1.15); if (v < 20000000) v = 20000000; if (*(int*)(p + 1) == v || !VirtualProtect(p + 1, 4, PAGE_EXECUTE_READWRITE, &o)) return; *(int*)(p + 1) = v; VirtualProtect(p + 1, 4, o, &o); FlushInstructionCache(GetCurrentProcess(), p + 1, 4); logf_("deals above 20M a year stay as agreed, up to %.1fM", v / 1e6); }
void fin_daily(void) {
    if (!g_fin_on) return; unsigned char* d = VA(0xFDA046); int doy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2), lp = d[4]; if (yr < 1900 || yr > 2300) return;
    int S = doy >= 181 + (lp ? 1 : 0) ? yr : yr - 1; if (S < 2026 || S == g_fin_applied) return;
    unsigned char *obj = 0, *fi = 0; unsigned char* rec = fin_nhl(&obj, &fi); if (!rec) return;
    int cap, flo, mn, elc; fin_schedule(S, &cap, &flo, &mn, &elc);
    int old = *(int*)(rec + 0x30); if (rec[0x3D] == 2) old = (int)((long long)old * 30); if (old <= 0) old = cap;
    g_fin_applied = S; fin_soft_cap(cap); fin_big_deal(cap); if (rule_get(rec, 13) > 29900000 && !fin_sentinel_up()) { rule_set(rec, 13, 29900000); if (rule_get(rec, 14) >= 0) rule_set(rec, 14, 29900000 / 52); } if (old == cap && rule_get(rec, 9) == mn) { if (g_log) fprintf(g_log, "FIN season=%d already set: cap=%d min=%d max=%d term=%d\n", S, cap, mn, rule_get(rec, 13), rule_get(rec, 15)); return; }
    if (g_log) fprintf(g_log, "FIN season=%d before: cap=%d floor=%d min=%d max=%d elc=%d term=%d\n", S, old, *(int*)(rec + 0x34), rule_get(rec, 9), rule_get(rec, 13), rule_get(rec, 11), rule_get(rec, 15));
    double g = (double)cap / old; if (g < 0.5 || g > 2.0) g = 1.0;
    typedef void (__fastcall *set_fn)(void*, void*, int); ((set_fn)VA(0xB48250))(obj, 0, cap); ((set_fn)VA(0xB482B0))(obj, 0, flo);
    int mx = cap / 5; if (mx > 29900000 && !fin_sentinel_up()) mx = 29900000; /* engine treats 30M as "will not sign" (FINANCE_RULES_MAP 3.6); raise those sites before the cap passes 150M (about 2032) */ rule_set(rec, 13, mx); if (rule_get(rec, 14) >= 0) rule_set(rec, 14, mx / 52); rule_set(rec, 9, mn); if (rule_get(rec, 10) >= 0) rule_set(rec, 10, mn / 52);
    rule_set(rec, 52, mn); { int e0 = rule_get(rec, 11); if (e0 > elc) elc = e0; } rule_set(rec, 11, elc); if (rule_get(rec, 12) >= 0) rule_set(rec, 12, elc / 52); rule_set(rec, 15, 6); rule_set(rec, 121, mn + 375000);
    static const int SC[] = { 115, 116, 117, 118, 119, 120, 129, 131, 133, 76 };
    for (unsigned i = 0; i < sizeof SC / sizeof SC[0]; i++) { int v = rule_get(rec, SC[i]); if (v > 0 && v < 1000000000) rule_set(rec, SC[i], (int)(v * g)); }
    if (fi) { for (int o = 0x14; o <= 0x1C; o += 4) { int v = *(int*)(fi + o); if (v > 0) *(int*)(fi + o) = (int)(v * g); } for (int o = 0x24; o <= 0x4C; o += o == 0x30 ? 0x18 : 4) { int v = *(int*)(fi + o); if (v > 0 && v < 800000000) *(int*)(fi + o) = (int)(v * g); }   /* +0x24 to +0x30 the most for coaches, scouts and other staff, +0x48 and +0x4C the budget by the club's name: 0x6DEE90 measures the board's yearly budget with it */ { int v38 = *(int*)(fi + 0x38); if (v38 > 0) *(int*)(fi + 0x38) = (int)(v38 * g); } }
    int n = 0, nb = 0, nn = 0; unsigned char** v = tbl_vec(6, &n); if (v && g != 1.0) for (int i = 0; i < n; i++) { unsigned char* c = v[i]; if (!c || !readable(c, 0x40)) continue; unsigned char* comp = *(unsigned char**)(c + 0x30);
        if (comp && readable(comp, 0x10) && *(int*)(comp + 0xC) == 11000) { nn++; int b = *(int*)(c + 0x24); if (b > 0) { *(int*)(c + 0x24) = (int)(b * g); nb++; } } }
    if (g_log) fprintf(g_log, "FIN season=%d cap=%d (was %d, x%.3f) floor=%d max=%d min=%d elc=%d term=6/7 fi=%p budgets=%d/%d clubs=%d\n", S, cap, old, g, flo, mx, mn, elc, (void*)fi, nb, nn, n); }
static void fin_install(void) { fin_big_deal(104000000); if (!g_ini[0]) return; g_fin_on = GetPrivateProfileIntA("finance", "yearly", 1, g_ini); g_fin_growth = GetPrivateProfileIntA("finance", "growth_pct", 5, g_ini); if (g_fin_growth < 0 || g_fin_growth > 20) g_fin_growth = 5; }

/* Sim speed, part "needs": the target search 0x775DC0 of the college clubs (NCAA D1 and US minor college, 0x4CABA0). See out/SPEED_NEEDS.md.
   On November 1 every college club lists all its needs again (0x89FF5B: day 1, month November) and in November and December it makes offers every day. Each need walks
   every person of the position in the world. A college club can only take somebody of 16 to 19 (0x77733E: age test; junior.inc makes it 20, so both limits are read from the code) who is not at a college already (0x776D9B), but the
   engine finds that out late, after some thirty tests, a rules lookup and the transfer flags of the person.
   Here both tests are made in the walk of speed_hot.inc, right after its own. Everything the engine does between that place and its own two tests only reads, with two
   exceptions, and such people are handed to the engine as before: rights that have run out (sh_rights) and people whose transfer flag "has a signed move" is set
   (0x7B56D0 may clear the flag, 0x6B63E0 moves the position of the contract list). Whoever passes goes to the engine too: order, random numbers and choice stay the same.
   Needs speed_hot.inc (hot_scan). ini [speed] needs=1, needs_log=1 (one line per day), verify=0 (1: the engine tests everybody; whoever gets past its age test although
   this part would have skipped him is logged). */
static int g_sn_on, g_sn_log; static unsigned char** g_sn_tm; static const unsigned char *g_sn_dvt, *g_sn_dsw; static unsigned g_sn_c[6]; SH_USED void* g_sn_back;   /* seen, too old / young, at a college, to the engine; checked, differences */
typedef char (__fastcall *sn_age_fn)(const void*); typedef char (__fastcall *sn_col_fn)(const void*); static sn_age_fn g_sn_age; static sn_col_fn g_sn_col; static const signed char *g_sn_hi, *g_sn_lo;
/* may this search be shortened? f = the function's frame: +0x1C kind of need, +0x1F college club, +0x57 club led by a human */
static int sn_fits(const unsigned char* f) { return f[0x1C] == 0xB && f[0x1F] && !f[0x57]; }
/* 1 = age, 2 = at a college, 0 = the engine decides. plain = today's date counts (not the draft year), then two years are enough for most */
static int sn_skip(const unsigned char* p, const unsigned char* fl, int plain) { signed char y = (signed char)((unsigned char)g_sh_today[1] - p[0x52]); int hi = *g_sn_hi, lo = *g_sn_lo, out = plain && (y < lo || y > hi + 1); if (!out) { signed char a = (signed char)g_sn_age(p); out = a < lo || a > hi; }
    if (out && !(fl[SH_I(p, 8) * 10] & 2)) return 1; const unsigned char* c = SH_P(p, 0x34); return c && g_sn_col(c) ? 2 : 0; }
static int sn_plain(void) { return *(const unsigned char* const*)g_sn_dvt == VA(0xD56114) && !*g_sn_dsw; }
/* sh_scan (players only) with the two tests added */
static int __cdecl sn_scan(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) { unsigned char* tm = *g_sn_tm; if (!sn_fits(f) || !tm) return sh_scan(list, i, n, need, club, f);
    unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt); unsigned char *fl = *g_sh_flag, *tf = SH_P(tm, 0x998); const unsigned char* self = SH_P(f, 0x284);
    int lo = SH_I(f, 0xD0), hi = SH_I(f, 0xD4), t = need[0x23] & 0x1E, lof = club[0x257] == 3 ? 0 : (t == 0xA || t == 0xC) ? 0xE : 0xC, plain = sn_plain();
    unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); int rn = (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt), lim = (int)cnt - 0x947; unsigned day = g_sh_today[0], year = g_sh_today[1];
    for (; i < n; i++) { unsigned id; g_sn_c[0]++;
        if (i + 24 < n) { id = (unsigned)list[3 * (i + 24)]; if (id < cnt) SH_PF(v + id); }
        if (i + 16 < n) { id = (unsigned)list[3 * (i + 16)]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x40); SH_PF(q + 0x77); SH_PF(fl + id * 0x34 + 0x16); SH_PF(tf + id * 10); } }
        if (i + 8 < n) { id = (unsigned)list[3 * (i + 8)]; if (id < cnt) { unsigned char* q = v[id]; if (q) { q = SH_P(q, 0x24); SH_PF(q + 0xC); SH_PF(q + 0x14); int x = SH_I(v[id], 0x3C); if (x >= 0 && x < rn) SH_PF(rt + x); } } }
        if (i + 4 < n) { id = (unsigned)list[3 * (i + 4)]; if (id < cnt && v[id]) { int x = SH_I(v[id], 0x3C); if (x >= 0 && x < rn) SH_PF(rt[x] + 4); } }
        id = (unsigned)list[3 * i]; unsigned char* p = id < cnt ? v[id] : 0;
        if (p == self) continue;
        if (!p) return i;
        if ((p[0x40] & 0x20) || fl[SH_I(p, 8) * 0x34 + 0x16] || p[0x77] == 5 || p[0x77] == 0x10 || p[0x76] == 0x10 || p[0x76] == 5) continue;
        unsigned char* d = SH_P(p, 0x24);
        if (d && !(lof && SH_S(d, lof) < lo) && !(SH_S(d, 0x14) > hi)) { int s = sn_skip(p, tf, plain); if (!s) { g_sn_c[3]++; return i; } g_sn_c[s]++; }
        int x = SH_I(p, 0x3C); if (x >= 0 && x < rn && SH_I(p, 8) < lim && sh_rights(rt[x], day, year)) return i;
        }
    return n; }
/* verify: 0x777382 is the first place behind the engine's two tests (other clubs come here too) */
static void ix_check(unsigned char* f);   /* speed_index.inc */
SH_USED void __cdecl sn_seen(unsigned char* f) { if (!sn_fits(f) || !*g_sn_tm) return; ix_check(f); g_sn_c[4]++; const unsigned char* p = SH_P(f, 0x84); if (sn_skip(p, SH_P(*g_sn_tm, 0x998), sn_plain())) { g_sn_c[5]++; sh_note("college search", SH_I(p, 8), 0); } }
__attribute__((naked)) static void sn_v_stub(void) { __asm__ volatile("pushl %esp\n\t call _sn_seen\n\t addl $4,%esp\n\t movl %ebx,%ecx\n\t movl 0x30(%ecx),%eax\n\t jmp *_g_sn_back"); }   /* 0x777382: mov ecx,ebx; call 0x421A30 */
/* time and number of searches, for the log */
typedef int (__fastcall *sn_srch_fn)(void*, void*, unsigned char*, unsigned char*, void*); static sn_srch_fn g_sn_srch; static unsigned g_sn_n[2]; static unsigned long long g_sn_t[2]; static int g_sn_depth; static unsigned long long g_sn_all;
static void sx_daily(void);   /* speed_walk.inc */
static int g_sn_staff; static unsigned g_sn_sn, g_sn_sp; static unsigned long long g_sn_st;   /* searches for staff: set by the walk of speed_index.inc */
static int __fastcall sn_search(void* m, void* edx, unsigned char* need, unsigned char* club, void* who) { static unsigned short day = 0xffff; int col = club && g_sn_col(club), top = !g_sn_depth++; g_sn_n[col]++; LARGE_INTEGER a, b; if (top) { QueryPerformanceCounter(&a); g_sn_staff = 0; } int r = g_sn_srch(m, edx, need, club, who); g_sn_depth--;
    if (top) { QueryPerformanceCounter(&b); g_sn_t[col] += (unsigned long long)(b.QuadPart - a.QuadPart); g_sn_all += (unsigned long long)(b.QuadPart - a.QuadPart); if (g_sn_staff) { g_sn_sn++; g_sn_st += (unsigned long long)(b.QuadPart - a.QuadPart); } if (*g_sh_today != day) { if (day != 0xffff) { QueryPerformanceFrequency(&a); double k = 1000.0 / (double)a.QuadPart;
                logf_("speed needs: until day %d: college clubs %u searches %.0f ms, others %u searches %.0f ms (for staff %u searches %.0f ms, %u looked at) | college candidates %u, wrong age %u, at a college %u, left to the engine %u | checked %u, differences %u", *g_sh_today, g_sn_n[1], (double)g_sn_t[1] * k, g_sn_n[0], (double)g_sn_t[0] * k, g_sn_sn, (double)g_sn_st * k, g_sn_sp, g_sn_c[0], g_sn_c[1], g_sn_c[2], g_sn_c[3], g_sn_c[4], g_sn_c[5]); sx_daily(); }
            day = *g_sh_today; g_sn_n[0] = g_sn_n[1] = 0; g_sn_t[0] = g_sn_t[1] = 0; g_sn_sn = g_sn_sp = 0; g_sn_st = 0; memset(g_sn_c, 0, 5 * sizeof g_sn_c[0]); } } return r; }
static void speed_needs_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "needs", 1, g_ini)) { logf_("speed needs: off"); return; }
    if (!g_sh_a_in) { logf_("speed needs: off (hot_scan is off)"); return; }
    g_sn_log = GetPrivateProfileIntA("speed", "needs_log", 1, g_ini) != 0; g_sn_tm = (unsigned char**)VA(0xFA25A4); g_sn_dvt = VA(0xFD9690); g_sn_dsw = VA(0xFD96F9); g_sn_age = (sn_age_fn)VA(0x4C0B60); g_sn_col = (sn_col_fn)VA(0x4CABA0); g_sn_hi = (const signed char*)VA(0x777343); g_sn_lo = (const signed char*)VA(0x77734B);
    /* the engine's own two tests must be where they were read: age 0x77733E, college 0x776D79, flag 0x7B56E3 */
    static const unsigned char k1[5] = { 0x8A,0x44,0x24,0x1E,0x3C }, k5[7] = { 0x0F,0x8F,0xDE,0x08,0,0,0x3C }, k6[6] = { 0x0F,0x8C,0xD6,0x08,0,0 }, k2[7] = { 0x80,0x7C,0x24,0x1F,0x00,0x74,0x71 }, k3[13] = { 0x8B,0x41,0x08,0x8D,0x14,0x80,0x8B,0x86,0x98,0x09,0,0,0xF6 }, k4[3] = { 0x8B,0xCB,0xE8 }, s1[6] = { 0x81,0xEC,0x68,0x02,0,0 };
    int ok = !memcmp(VA(0x77733E), k1, 5) && !memcmp(VA(0x777344), k5, 7) && !memcmp(VA(0x77734C), k6, 6) && *g_sn_hi >= 0x13 && *g_sn_hi <= 0x18 && *g_sn_lo >= 0xE && *g_sn_lo <= 0x12 && !memcmp(VA(0x776D79), k2, 7) && !memcmp(VA(0x7B56E3), k3, 13);
    if (ok && g_sh_verify) { unsigned char* t = VA(0x777382); int rel; memcpy(&rel, t + 3, 4); ok = !memcmp(t, k4, 3) && t + 7 + rel == VA(0x421A30); if (ok) { g_sn_back = t + 7; ok = sh_jmp(t, (void*)sn_v_stub, 7); } }
    else if (ok) g_sh_scan_fn = sn_scan;
    g_sn_on = ok; if (ok && g_sn_log) g_sn_srch = (sn_srch_fn)detour(0x375DC0, s1, 6, (void*)sn_search, "speed: target search timed (0x775DC0)");
    logf_("speed needs: college search %s%s", ok ? "on" : "off, bytes differ", ok && g_sh_verify ? ", VERIFY (the engine walks everybody)" : ""); }

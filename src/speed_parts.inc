/* Sim speed, part "parts": where a game day's time goes, one log line per day (log only, about ten clock readings a day). ini [speed] parts=1
   games = from the start of a slot to the transfer decisions (0x89E475..0x89F143): this slot's games and what follows them; background games = 0x97F740, the games of leagues that are not
   loaded, played on the same match engine at the end of the day (October to March); clubs = every club's own work once a day (0x89F8B5..0x8A0107). "search" = the share of that part spent in the target search. */
enum { SP_GAMES, SP_TRANS, SP_PASS, SP_CLUBS, SP_BACK, SP_LAST, SP_N };
static const char* const SP_NAME[SP_N] = { "games", "transfer decisions", "contract pass", "clubs", "background games", "after the clubs" };
static unsigned long long g_sp_t[SP_N], g_sp_s[SP_N], g_sp_t0, g_sp_s0, g_sp_day0; static int g_sp_on; static void spl_line(void);   /* speed_files.inc */
static unsigned long long sp_srch(void) { return g_sn_all; }
static void sp_add(int i, unsigned long long t, unsigned long long s) { unsigned long long n = sln_q(), e = sp_srch(); g_sp_t[i] += n - t; if (e > s) g_sp_s[i] += e - s; }
static void sp_line(void) { unsigned long long n = sln_q(); LARGE_INTEGER f; QueryPerformanceFrequency(&f); double k = 1000.0 / (double)f.QuadPart; char b[900]; int l = 0; unsigned long long sum = 0;
    g_sp_t[SP_PASS] = g_sp_pass; g_sp_pass = 0;
    if (g_sp_day0) { for (int i = 0; i < SP_N; i++) { sum += g_sp_t[i]; l += snprintf(b + l, sizeof b - l, " | %s %.0f", SP_NAME[i], g_sp_t[i] * k); if (g_sp_s[i] * k >= 1) l += snprintf(b + l, sizeof b - l, " (search %.0f)", g_sp_s[i] * k); }
        double all = (n - g_sp_day0) * k; logf_("speed parts: until day %d: %.0f ms%s | everything else %.0f", *g_sh_today, all, b, all - sum * k); logf_("speed parts: memory checks: Windows asked %u times, old regions touched %u times, %d regions known", g_rc_asked, g_rc_touched, g_rc_n); g_rc_asked = g_rc_touched = 0;
        l = 0; b[0] = 0; for (int r = 0; r < 10; r++) { int x = 0; for (int i = 1; i < DPT_N; i++) if (g_dp_t[i] > g_dp_t[x]) x = i; if (g_dp_t[x] * k < 2) break; l += snprintf(b + l, sizeof b - l, " | %s %.0f", g_dp_name[x], g_dp_t[x] * k); g_dp_t[x] = 0; }
        logf_("speed parts: the mod's own daily work (inside the contract pass) %.0f ms%s", g_dp_all * k, b); }
    g_sp_day0 = n; memset(g_sp_t, 0, sizeof g_sp_t); memset(g_sp_s, 0, sizeof g_sp_s); memset(g_dp_t, 0, sizeof g_dp_t); g_dp_all = 0; }
/* the call sites: same arguments, same result */
static int __stdcall sp_back(void* flag) { unsigned long long t = sln_q(), s = sp_srch(); int r = ((int (__stdcall*)(void*))VA(0x97F740))(flag); sp_add(SP_BACK, t, s); return r; }
static int __fastcall sp_trans(void* c, void* d, void* date, int slot) { if (g_sp_slot0) { sp_add(SP_GAMES, g_sp_slot0, g_sp_sg); g_sp_slot0 = 0; } unsigned long long t = sln_q(), s = sp_srch(); int r = ((int (__fastcall*)(void*, void*, void*, int))VA(0x7A9BC0))(c, d, date, slot); sp_add(SP_TRANS, t, s); return r; }
static int __fastcall sp_clubs0(void* c, void* d) { g_sp_t0 = sln_q(); g_sp_s0 = sp_srch(); return ((int (__fastcall*)(void*, void*))VA(0x9CD4A0))(c, d); }
static int __fastcall sp_clubs1(void* c, void* d) { static unsigned short day = 0xffff; if (g_sp_t0) { sp_add(SP_CLUBS, g_sp_t0, g_sp_s0); g_sp_t0 = 0; } unsigned long long t = sln_q(), s = sp_srch(); int r = ((int (__fastcall*)(void*, void*))VA(0x730B90))(c, d); sp_add(SP_LAST, t, s); if (*g_sh_today != day) { day = *g_sh_today; sp_line(); spl_line(); } return r; }
static void speed_parts_install(void) {
    if (!g_ini[0] || !g_sn_on || !g_sh_today || !GetPrivateProfileIntA("speed", "parts", 1, g_ini)) { logf_("speed parts: off"); return; }
    unsigned char* e = (unsigned char*)g_exe_base; int n = patch_call(e, 0x49F602, 0x57F740, (void*)sp_back, "speed: timer") + patch_call(e, 0x49F143, 0x3A9BC0, (void*)sp_trans, "speed: timer") + patch_call(e, 0x49F8B5, 0x5CD4A0, (void*)sp_clubs0, "speed: timer") + patch_call(e, 0x4A0107, 0x330B90, (void*)sp_clubs1, "speed: timer");
    g_sp_on = 1; g_dp_on = 1; logf_("speed parts: %d of 4 timers", n); }

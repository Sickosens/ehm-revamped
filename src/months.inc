/* ---- months.inc: awards of the month and of the week for a real month and a real week (out/MONTHS_MAP.md) ----
   Stock: every award object of a league keeps a list of match ratings, one for the month (+0x10) and one for the week (+0x14); 0x68DE00 (object, date) looks once a day whether the month or the week is over, calls the choice
   (virtual +0xC / +0x10) and empties the list. The choice asks for three games in a month and two in a week and takes less when it finds nobody: a season that starts on September 29 gave four awards for two evenings.
   Here, before the engine looks:
     month   nobody of the league played [awards] month_games games (6): no award. In August to October, when seasons start, the list is kept and counts for the next month; later in the season it is thrown away
             else only men with at least month_share percent (40) of the busiest man's games can win
     week    only men with week_games games (3) can win; the colleges, who play on two days of a week, two
   Nothing is written into the awards themselves: a month without a winner stays empty like July, so histories, trophy counts and the pages stay as they are.
   List: +0 rows, +4 how many, +8 room, +0xC month or week, +0xE year. Row 0x14 bytes: +0 person, +4 club, +8 sum of ratings, +0xA games.
   [awards] months=1 month_games=6 month_share=40 week_games=3 ---- */
static struct { int on, month, share, week; } g_mo = { 1, 6, 40, 3 }; static void* g_mo_next; typedef int (__fastcall *mo_fn)(unsigned char*, void*, unsigned short*);
int months_on(void) { return g_mo.on && g_mo_next; }
int months_least(int span, int uid) { if (!months_on()) return 0; return span ? g_mo.month : uid == 11029 || uid == 11012 || (uid >= 11021 && uid <= 11023) || uid == 11131 ? (g_mo.week < 2 ? g_mo.week : 2) : g_mo.week; }
/* a season begins in these months (0 = January): what was played counts for the next month */
int months_start(int m) { return m >= 7 && m <= 9; }
static int mo_list(unsigned char* S) { return S && readable(S, 0x10) && *(int*)(S + 4) > 0 && *(int*)(S + 4) < 200000 && *(void**)S && readable(*(void**)S, *(int*)(S + 4) * 0x14); }
static int mo_most(unsigned char* S) { int n = *(int*)(S + 4), mx = 0; unsigned char* r = *(unsigned char**)S; for (int i = 0; i < n; i++, r += 0x14) if (r[0xA] > mx) mx = r[0xA]; return mx; }
/* P332: the engine's goaltender of the week had stopped .871. A goalie on the list needs a save percentage of the league's average and .015 more (a month: the average). threestars.inc has the week's saves; a man it does not know stays. [awards] goalie_floor=1 */
int ts_gk_fine(int pid, int uid, int span, int no);
static int g_mo_gk = 1; static int mo_goalies(unsigned char* S, int uid, int span) { if (!g_mo_gk) return 0; int n = *(int*)(S + 4), k = 0; unsigned char* r = *(unsigned char**)S; for (int i = 0; i < n; i++) if (ts_gk_fine(*(int*)(r + i * 0x14), uid, span, S[0xC])) { if (k != i) memcpy(r + k * 0x14, r + i * 0x14, 0x14); k++; } *(int*)(S + 4) = k; return n - k; }
static int mo_keep(unsigned char* S, int least) { int n = *(int*)(S + 4), k = 0; unsigned char* r = *(unsigned char**)S; for (int i = 0; i < n; i++) if (r[i * 0x14 + 0xA] >= least) { if (k != i) memcpy(r + k * 0x14, r + i * 0x14, 0x14); k++; } *(int*)(S + 4) = k; return k; }
static int __fastcall __attribute__((force_align_arg_pointer)) mo_close(unsigned char* T, void* edx, unsigned short* date) {
    if (g_mo.on && T && date && readable(T, 0x20) && readable(date, 6)) { unsigned short nd[4] = { 0 }; int one = 1, a[2] = { (int)nd, (int)&one }; su_call(VA(0xC606A0), (int)date, 0, 2, a);
        int m = 0, w = (short)nd[0] / 7; const short* E = (const short*)VA(((unsigned char*)nd)[4] ? 0xF8190C : 0xF818F4); for (int i = 0; i < 12; i++) if (E[i] < (short)nd[0]) m = i; unsigned char *M = *(unsigned char**)(T + 0x10), *W = *(unsigned char**)(T + 0x14), *c = *(unsigned char**)(T + 0x1C); int uid = c && readable(c, 0x10) ? *(int*)(c + 0xC) : -1;
        if (mo_list(M) && (M[0xC] != m || *(short*)(M + 0xE) != (short)nd[1])) { int was = M[0xC], mx = mo_most(M), n = *(int*)(M + 4), k = 0; const char* t; if (mx < g_mo.month) { if (months_start(was) && m == was + 1) { M[0xC] = (unsigned char)m; *(unsigned short*)(M + 0xE) = nd[1]; t = "counts for the next month"; } else { *(int*)(M + 4) = 0; t = "no award"; } } else { int least = (mx * g_mo.share + 99) / 100; k = mo_keep(M, least < 3 ? 3 : least); k -= mo_goalies(M, uid, 1); t = "award"; }
            if (g_log) fprintf(g_log, "MONTHS league=%d month=%d men=%d most games=%d left=%d: %s\n", uid, was + 1, n, mx, k, t); }
        if (mo_list(W) && (W[0xC] != (unsigned char)w || *(short*)(W + 0xE) != (short)nd[1])) { int mx = mo_most(W), n = *(int*)(W + 4), was = W[0xC], need = months_least(0, uid), k = mo_keep(W, mx == 2 && need == 3 && !months_start(m) ? 2 : need), gn = mo_goalies(W, uid, 0); k -= gn; if (g_log) fprintf(g_log, "MONTHS league=%d week=%d men=%d most games=%d left=%d goalies out=%d\n", uid, was, n, mx, k, gn); } }
    return ((mo_fn)g_mo_next)(T, edx, date); }
static void months_install(void) { if (!g_ini[0]) { g_mo.on = 0; return; } static const struct { const char* k; int *v, d, lo, hi; } I[4] = { { "months", &g_mo.on, 1, 0, 1 }, { "month_games", &g_mo.month, 6, 1, 15 }, { "month_share", &g_mo.share, 40, 0, 90 }, { "week_games", &g_mo.week, 3, 1, 4 } }; for (int i = 0; i < 4; i++) { int x = GetPrivateProfileIntA("awards", I[i].k, I[i].d, g_ini); *I[i].v = x < I[i].lo ? I[i].lo : x > I[i].hi ? I[i].hi : x; }
    g_mo_gk = GetPrivateProfileIntA("awards", "goalie_floor", 1, g_ini) != 0; if (g_mo.on) { static const unsigned char s[5] = { 0x83, 0xEC, 0x0C, 0x53, 0x55 }; g_mo_next = detour(0x28DE00, s, 5, (void*)mo_close, "awards: is the month or the week over (0x68DE00)"); } logf_("awards of the month: %s, from %d games, share %d%%, week from %d games", months_on() ? "on" : "off", g_mo.month, g_mo.share, g_mo.week); }

/* ---- the news page opens at the newest unread message ----
   Stock (0x603309 .. 0x603580): when no message is chosen it goes through the list from the newest to the oldest, gives each a rank (read -1, unread the rank of its kind, one that waits for an answer 1) and takes the
   last one that is not below the best so far: the oldest unread message, far down. Here an unread one ranks above all and the first of them stays: the newest. Nothing unread: as before, the message that waits for an answer, now the newest of them, else the top.
   At 0x603514 edi = rank, [esp+0x44] = best so far, [esp+0x24] = the message, +0x26C = read. The button Next Unread uses the same loop.  [ui] news_newest=1 ---- */
static void *g_nw_take, *g_nw_skip;
__attribute__((naked)) static void nw_stub(void) { __asm__ volatile("movl 0x24(%%esp),%%eax\n\t cmpb $0,0x26c(%%eax)\n\t jne 1f\n\t movl $100,%%edi\n\t 1: cmpl 0x44(%%esp),%%edi\n\t jle 2f\n\t jmp *%0\n\t 2: jmp *%1\n\t" :: "m"(g_nw_take), "m"(g_nw_skip)); }
static void newsopen_install(void) { if (!g_ini[0] || !g_exe_base || !GetPrivateProfileIntA("ui", "news_newest", 1, g_ini)) { logf_("news: opens where the game wants"); return; } unsigned char* t = VA(0x603514); static const unsigned char s[10] = { 0x3B, 0x7C, 0x24, 0x44, 0x7C, 0x2B, 0x8B, 0x44, 0x24, 0x24 }; DWORD o; if (memcmp(t, s, 10) || !VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &o)) { logf_("news: engine differs, opens where the game wants"); return; }
    g_nw_take = VA(0x60351A); g_nw_skip = VA(0x603545); int rel = (int)((unsigned char*)nw_stub - (t + 5)); t[0] = 0xE9; memcpy(t + 1, &rel, 4); t[5] = 0x90; VirtualProtect(t, 6, o, &o); FlushInstructionCache(GetCurrentProcess(), t, 6); logf_("news: opens at the newest unread message"); }

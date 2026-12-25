/* Sim speed, part "week": once a week (0x6F4219, days of the year that 7 divides) the board of every club looks at its manager, 0x7052E0. For each club the engine asks 0x7B46C0 for ALL transfers of the last 180 days:
   it opens transfers_<year>.tmp, reads it line by line, puts every line into an array that grows by 100 lines at a time, and then uses only the lines of this one club. One Friday in July took 9 to 13 s longer than the
   days around it, the other weeks 2 to 3 s (log174). Here the engine's function answers once for each span of months; every club gets its own lines out of that answer, in the same order, in memory from the engine's
   own allocator, which frees it as before. The loop that uses them (0x7060B1) does nothing at all with the lines of other clubs, and draws its random numbers only for its own.
   Kept for one weekly look only; the transfer list (place, length) and the date are compared at each question. ini [speed] week=1, verify=1: the engine answers every time and is compared */
typedef void* (__fastcall *wk_new_fn)(unsigned, void*); typedef void (__cdecl *wk_del_fn)(void*);
#define WK_SETS 12
#define WK_LINE 48
static struct wk_set { int key[8], n, nc; unsigned char* line; int *head, *next, *who; } g_wk_s[WK_SETS]; static int g_wk_on, g_wk_in, g_wk_nc, g_wk_at; static unsigned g_wk_n[5]; static unsigned long long g_wk_t; SH_USED void *g_wk_club, *g_wk_fn;
static void wk_drop(void) { for (int i = 0; i < WK_SETS; i++) { free(g_wk_s[i].line); free(g_wk_s[i].head); memset(&g_wk_s[i], 0, sizeof g_wk_s[i]); } g_wk_at = 0; }
static void wk_ask(void* tm, const int* a, unsigned char** list, int* n) { ((void (__fastcall*)(void*, void*, int, int, int, int, unsigned char**, int*))VA(0x7B46C0))(tm, 0, a[0], a[1], a[2], a[3], list, n); }
/* the lines of one club, first to last: next[2 i] goes on for its sales, next[2 i + 1] for its purchases */
static int wk_mine(const struct wk_set* s, int club, unsigned char* to) { int m = 0; if ((unsigned)club >= (unsigned)s->nc) return 0; for (int k = s->head[club]; k >= 0; k = s->next[k], m++) if (to) memcpy(to + m * WK_LINE, s->line + (k >> 1) * WK_LINE, WK_LINE); return m; }
static struct wk_set* wk_set(void* tm, const int* a) { int key[8] = { a[0], a[1], a[2], a[3], *(int*)((char*)tm + 0x98C), *(int*)((char*)tm + 0x994), *(int*)VA(0xFDA046), 1 }; for (int i = 0; i < WK_SETS; i++) if (!memcmp(g_wk_s[i].key, key, sizeof key)) return &g_wk_s[i];
    struct wk_set* s = &g_wk_s[g_wk_at]; g_wk_at = (g_wk_at + 1) % WK_SETS; free(s->line); free(s->head); memset(s, 0, sizeof *s); unsigned char* l = 0; int n = 0; wk_ask(tm, a, &l, &n); g_wk_n[1]++; if (n < 0 || (n && !l)) n = 0;
    int nc = (int)g_wk_nc; s->line = malloc((size_t)n * WK_LINE + 1); s->head = malloc((size_t)(nc + 2 * n) * 4); if (s->line && s->head) { s->n = n; s->nc = nc; s->next = s->head + nc; memcpy(s->line, l, (size_t)n * WK_LINE); for (int i = 0; i < nc; i++) s->head[i] = -1;
        for (int i = n - 1; i >= 0; i--) { int c = *(int*)(s->line + i * WK_LINE + 0xC), b = *(int*)(s->line + i * WK_LINE + 0x10); if ((unsigned)c < (unsigned)nc) { s->next[2 * i] = s->head[c]; s->head[c] = 2 * i; } if (b != c && (unsigned)b < (unsigned)nc) { s->next[2 * i + 1] = s->head[b]; s->head[b] = 2 * i + 1; } }
        memcpy(s->key, key, sizeof key); g_wk_n[2] += (unsigned)n; } else { free(s->line); free(s->head); memset(s, 0, sizeof *s); s = 0; }
    if (l) ((wk_del_fn)VA(0xCF1268))(l); return s; }
/* verify: the engine's full list, only the lines of this club, against ours */
static void wk_check(void* tm, const int* a, int club, const unsigned char* mine, int m) { unsigned char* l = 0; int n = 0, k = 0, bad = 0; wk_ask(tm, a, &l, &n); for (int i = 0; i < n; i++) { const unsigned char* e = l + i * WK_LINE; if (*(const int*)(e + 0xC) != club && *(const int*)(e + 0x10) != club) continue; if (k >= m || memcmp(e, mine + k * WK_LINE, 0x18)) bad = 1; k++; } if (l) ((wk_del_fn)VA(0xCF1268))(l); g_wk_n[3]++; if (bad || k != m) { g_wk_n[4]++; sh_note("transfers of a club", club, m); } }
static void __fastcall wk_moves(void* tm, void* edx, int m1, int y1, int m2, int y2, unsigned char** list, int* n) { (void)edx; int a[4] = { m1, y1, m2, y2 }, club = *(int*)((char*)g_wk_club + 8); struct wk_set* s; g_wk_n[0]++;
    if (!g_wk_in || *list || *n || !(s = wk_set(tm, a))) { wk_ask(tm, a, list, n); return; }
    int m = wk_mine(s, club, 0); unsigned char* o = m ? ((wk_new_fn)VA(0xBE7770))((unsigned)m * WK_LINE, 0) : 0; if (m && !o) { wk_ask(tm, a, list, n); return; }
    wk_mine(s, club, o); if (g_sh_verify) wk_check(tm, a, club, o, m); *list = o; *n = m; }
__attribute__((naked)) static void wk_moves_stub(void) { __asm__ volatile("movl %ebp,_g_wk_club\n\t jmp *_g_wk_fn"); }   /* 0x70608D: EBP = club */
static int __fastcall wk_week(void* mm, void* d) { unsigned long long t = sln_q(); unsigned nc; sh_vec(0x38, &nc); g_wk_nc = (int)nc; memset(g_wk_n, 0, sizeof g_wk_n); g_wk_in = nc > 0 && nc < 200000; int r = ((int (__fastcall*)(void*, void*))VA(0x7052E0))(mm, d); g_wk_in = 0; wk_drop();
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); logf_("speed week: the boards look at their managers: %.0f ms, %u clubs, %u spans of months, %u transfers | checked %u, differences %u", (sln_q() - t) * 1000.0 / (double)f.QuadPart, g_wk_n[0], g_wk_n[1], g_wk_n[2], g_wk_n[3], g_wk_n[4]); return r; }
static void speed_week_install(void) { if (!g_ini[0] || !g_sh_db || !GetPrivateProfileIntA("speed", "week", 1, g_ini)) { logf_("speed week: off"); return; }
    static const unsigned char s1[10] = { 0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x81,0xEC,0x5C,0x02 }, s2[14] = { 0x8B,0x45,0x08,0x39,0x46,0xF8,0x75,0x4D,0x03,0x3E,0xB9,0x40,0x4B,0x4C }, s3[5] = { 0x39,0x46,0xFC,0x75,0x02 };
    unsigned char* b = (unsigned char*)g_exe_base; g_wk_fn = (void*)wk_moves; if (memcmp(VA(0x7B46C0), s1, 10) || memcmp(VA(0x7060B1), s2, 14) || memcmp(VA(0x706106), s3, 5)) { logf_("speed week: bytes differ, off"); return; }
    g_wk_on = patch_call(b, 0x2F4219, 0x3052E0, (void*)wk_week, "speed: weekly look") && patch_call(b, 0x30608D, 0x3B46C0, (void*)wk_moves_stub, "speed: transfers of a club"); logf_("speed week: %s%s", g_wk_on ? "on" : "off", g_sh_verify ? ", VERIFY" : ""); }

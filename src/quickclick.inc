/* ---- quickclick.inc (2.76): a quick tap is a click ----
   The message pump (0xC62A60) takes all waiting messages in one go. The button down sets 0xFD80F6 and the button up clears it: when both are waiting, as after a tap on a touchpad or while the game is busy,
   the screen never sees the button down and the click is lost. Here an "up" that comes in the same round as its "down" counts from the next round on. [ui] quick_click=1 */
static unsigned g_qk_round, g_qk_down, g_qk_t, g_qk_seen, g_qk_tick; static int g_qk_up, g_qk_x, g_qk_y;   /* g_qk_tick: how often a screen has looked at the mouse. During a match several rounds of messages go by between two looks */
static int qk_match(void);      /* below playercard.inc: a match is on */
static int qk_kept(void) { return g_qk_down == g_qk_round || (g_qk_seen == g_qk_tick && g_qk_round - g_qk_down < (qk_match() ? 40u : 3u) && GetTickCount() - g_qk_t < (qk_match() ? 300u : 60u)); }      /* until now a whole second everywhere: the game's own message boxes, which do not count their looks, waited that long after every tap */
__attribute__((used)) static void __cdecl qk_round(void) { bl_round(); g_qk_round++; if (g_qk_up && !qk_kept()) { g_qk_up = 0; *VA(0xFD80F6) = 0; } }
__attribute__((used)) static void __cdecl qk_press(void) { *VA(0xFD80F6) = 1; g_qk_x = *(int*)VA(0xFD8ACC); g_qk_y = *(int*)VA(0xFD8AC4); g_qk_down = g_qk_round; g_qk_t = GetTickCount(); g_qk_seen = g_qk_tick; g_qk_up = 0; }
__attribute__((used)) static void __cdecl qk_release(void) { if (*VA(0xFD80F6) && qk_kept() && g_qk_round) g_qk_up = 1; else { *VA(0xFD80F6) = 0; g_qk_up = 0; } }
/* our pop-up pages have a loop of their own and look at the mouse here. Without the count the button stayed down for a second after every click, and each new click began the second again (the player card "froze") */
static int ui_press(void) { g_qk_tick++; return *VA(0xFD80F6); }
static int* g_qk_eat;      /* 0xFD8AC8, what the first instruction of the pump reads */
__attribute__((naked)) static void qk_round_stub(void) { __asm__ volatile("pushl %%ecx\n\t pushl %%edx\n\t call _qk_round\n\t popl %%edx\n\t popl %%ecx\n\t movl %0, %%eax\n\t movl (%%eax), %%eax\n\t ret" :: "m"(g_qk_eat)); }
__attribute__((naked)) static void qk_press_stub(void) { __asm__ volatile("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t call _qk_press\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t ret"); }
__attribute__((naked)) static void qk_release_stub(void) { __asm__ volatile("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t call _qk_release\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t ret"); }
static void qk_put(unsigned va, int n, void* to) { unsigned char* q = VA(va); DWORD old; if (!VirtualProtect(q, n, PAGE_EXECUTE_READWRITE, &old)) return; q[0] = 0xE8; *(int*)(q + 1) = (int)((unsigned char*)to - (q + 5)); for (int i = 5; i < n; i++) q[i] = 0x90; VirtualProtect(q, n, old, &old); FlushInstructionCache(GetCurrentProcess(), q, n); }
static void quickclick_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("ui", "quick_click", 1, g_ini)) return; unsigned char *a = VA(0xC62A60), *b = VA(0xC630F4), *c = VA(0xC63146); unsigned t = (unsigned)(uintptr_t)VA(0xFD80F6);
    if (a[0] != 0xA1 || *(unsigned*)(a + 1) != (unsigned)(uintptr_t)VA(0xFD8AC8) || b[0] != 0xC6 || b[1] != 5 || *(unsigned*)(b + 2) != t || b[6] != 1 || c[0] != 0xC6 || c[1] != 5 || *(unsigned*)(c + 2) != t || c[6]) { logf_("quick clicks: the game's code differs, off"); return; }
    g_qk_eat = (int*)VA(0xFD8AC8); qk_put(0xC630F4, 7, (void*)qk_press_stub); qk_put(0xC63146, 7, (void*)qk_release_stub); qk_put(0xC62A60, 5, (void*)qk_round_stub); logf_("quick clicks: on"); }

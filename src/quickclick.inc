/* ---- quickclick.inc (2.76): a quick tap is a click ----
   The message pump (0xC62A60) takes all waiting messages in one go. The button down sets 0xFD80F6 and the button up clears it: when both are waiting, as after a tap on a touchpad or while the game is busy,
   the screen never sees the button down and the click is lost. Here an "up" that comes in the same round as its "down" counts from the next round on. [ui] quick_click=1 */
static unsigned g_qk_round, g_qk_down, g_qk_t, g_qk_seen, g_qk_tick; static int g_qk_up, g_qk_x, g_qk_y;   /* g_qk_tick: how often a screen has looked at the mouse. During a match several rounds of messages go by between two looks */
/* the full screen game hides the mouse from the engine's own page under it while that page has its turn, and in a match the messages come in during that very turn: a move was forgotten afterwards, a click went to the page below (Exit Full Screen
   paused the game) or to the place of the click before. While g_qk_in is on a click is only noted: 1 down, 2 down and up, 3 up; fs_tick hands it on */
static int g_qk_in, g_qk_note, g_qk_rx, g_qk_ry;
static int qk_match(void);      /* below playercard.inc: a match is on */
static int qk_kept(void) { return g_qk_down == g_qk_round || (g_qk_seen == g_qk_tick && g_qk_round - g_qk_down < (qk_match() ? 40u : 3u) && GetTickCount() - g_qk_t < (qk_match() ? 300u : 60u)); }      /* until now a whole second everywhere: the game's own message boxes, which do not count their looks, waited that long after every tap */
/* One press is one click. A tab opens its page anew as soon as the button goes down, and the new page saw the same button still down: it opened again with every picture until the finger came up, eight to fifteen times.
   As long as opening a page took a third of a second nobody noticed. Once a press has done something it is over for the engine's pages. g_qk_press counts the presses */
static unsigned g_qk_press, g_qk_did; static int g_qk_spent;
static void qk_once(void) { if (g_qk_spent && *VA(0xFD80F6) && g_qk_did == g_qk_press) { *VA(0xFD80F6) = 0; g_qk_up = 0; } g_qk_spent = 0; }
static unsigned qk_acted(unsigned r) { if ((r & 0xFFFF) != 0xFFFF && *VA(0xFD80F6)) { g_qk_spent = 1; g_qk_did = g_qk_press; } return r; }
__attribute__((used)) static void __cdecl qk_round(void) { bl_round(); g_qk_round++; if (g_qk_up && !qk_kept()) { g_qk_up = 0; *VA(0xFD80F6) = 0; } }
__attribute__((used)) /* at = where the button went down, as the message itself says it: the game went by the last move it had heard of, and that can be an old place */
static void __cdecl qk_press(int at) { *VA(0xFD80F6) = 1; g_qk_press++; g_qk_x = at & 0xFFFF; g_qk_y = (unsigned)at >> 16; if (g_qk_x > 20000 || g_qk_y > 20000) g_qk_x = *(int*)VA(0xFD8ACC), g_qk_y = *(int*)VA(0xFD8AC4); if (g_qk_x == -1 && g_qk_y == -1) g_qk_x = g_qk_rx, g_qk_y = g_qk_ry; *(int*)VA(0xFD8ACC) = g_qk_x; *(int*)VA(0xFD8AC4) = g_qk_y; if (g_qk_in) { g_qk_note = 1; *VA(0xFD80F6) = 0; } g_qk_down = g_qk_round; g_qk_t = GetTickCount(); g_qk_seen = g_qk_tick; g_qk_up = 0; }
__attribute__((used)) static void __cdecl qk_release(void) { if (g_qk_in) { g_qk_note = g_qk_note == 1 ? 2 : g_qk_note == 2 ? 2 : 3; *VA(0xFD80F6) = 0; g_qk_up = 0; return; } if (*VA(0xFD80F6) && qk_kept() && g_qk_round) g_qk_up = 1; else { *VA(0xFD80F6) = 0; g_qk_up = 0; } }
/* our pop-up pages have a loop of their own and look at the mouse here. Without the count the button stayed down for a second after every click, and each new click began the second again (the player card "froze") */
static int ui_press(void) { g_qk_tick++; return *VA(0xFD80F6); }
static int* g_qk_eat;      /* 0xFD8AC8, what the first instruction of the pump reads */
__attribute__((naked)) static void qk_round_stub(void) { __asm__ volatile("pushl %%ecx\n\t pushl %%edx\n\t call _qk_round\n\t popl %%edx\n\t popl %%ecx\n\t movl %0, %%eax\n\t movl (%%eax), %%eax\n\t ret" :: "m"(g_qk_eat)); }
__attribute__((naked)) static void qk_press_stub(void) { __asm__ volatile("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t pushl 0x14(%ebp)\n\t call _qk_press\n\t addl $4, %esp\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t ret"); }
__attribute__((naked)) static void qk_release_stub(void) { __asm__ volatile("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t call _qk_release\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t ret"); }
static void qk_put(unsigned va, int n, void* to) { unsigned char* q = VA(va); DWORD old; if (!VirtualProtect(q, n, PAGE_EXECUTE_READWRITE, &old)) return; q[0] = 0xE8; *(int*)(q + 1) = (int)((unsigned char*)to - (q + 5)); for (int i = 5; i < n; i++) q[i] = 0x90; VirtualProtect(q, n, old, &old); FlushInstructionCache(GetCurrentProcess(), q, n); }
/* The pump ends with a wait of up to 100 ms for the next message whenever nothing is "being processed" (0xFA2C01). With a mouse that rests, our own windows and the television shows got ten pictures a second.
   ui_pump() takes what is there and comes back at once: every loop that uses it sleeps by itself. The game's idle screen loop (0xC69348) keeps its wait, shorter only while something on the page moves by itself (g_idle_ms, the draft clock). */
static void ui_pump0(void) { volatile unsigned char* w = (volatile unsigned char*)VA(0xFD8AC1); unsigned char o = *w; *w = 1; ((void (__cdecl*)(void))VA(0xC62A60))(); *w = o; }
/* back from another program (Alt+Tab): the engine draws its own page while it comes up, and a page of ours that stood still lay under it, unseen but still taking the clicks. It is drawn again, at once and twice more within a second:
   the change of the screen's resolution can come late. 0xFD8B16 is what all our loops look at */
static void ui_pump(void) { static int was = 1, n; static unsigned t; ui_pump0(); int on = GetForegroundWindow() == *(HWND*)VA(0xFD82EC); if (on && !was) { t = GetTickCount(); n = 3; } was = on; if (n > 0) { unsigned a = GetTickCount() - t; if (n == 3 || (n == 2 && a > 350) || (n == 1 && a > 1100)) { n--; *VA(0xFD8B16) = 1; } } }
static int g_idle_ms;
typedef DWORD (WINAPI *qk_wait_fn)(DWORD, const HANDLE*, DWORD, DWORD, DWORD);
static void __cdecl __attribute__((force_align_arg_pointer)) qk_idle(void) { if (g_ui_stale) { g_ui_stale = 0; if (*VA(0xF7F9D2)) su_call(VA(0xC646F0), 0, 0, 0, 0); } int ms = g_idle_ms; g_idle_ms = 0; if (ms > 0 && ms < 100 && !*VA(0xFA2C01) && !*VA(0xFA2C03) && !*(int*)VA(0xFEA278)) { ui_pump0(); (*(qk_wait_fn*)VA(0xD132B8))(0, 0, ms, 0x4FF, 0); } else ((void (__cdecl*)(void))VA(0xC62A60))(); }
/* Windows rounds every Sleep up to 15.6 ms unless a program asks for the fine timer: the pictures of a show or a match would come in twos */
static void qk_finetimer(void) { HMODULE m = LoadLibraryA("winmm.dll"); typedef unsigned (WINAPI *tb_fn)(unsigned); tb_fn f = m ? (tb_fn)(void*)GetProcAddress(m, "timeBeginPeriod") : 0; logf_("fine timer: %s", f && !f(1) ? "on" : "not available"); }
static void quickclick_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("ui", "quick_click", 1, g_ini)) return; unsigned char *a = VA(0xC62A60), *b = VA(0xC630F4), *c = VA(0xC63146); unsigned t = (unsigned)(uintptr_t)VA(0xFD80F6);
    if (a[0] != 0xA1 || *(unsigned*)(a + 1) != (unsigned)(uintptr_t)VA(0xFD8AC8) || b[0] != 0xC6 || b[1] != 5 || *(unsigned*)(b + 2) != t || b[6] != 1 || c[0] != 0xC6 || c[1] != 5 || *(unsigned*)(c + 2) != t || c[6]) { logf_("quick clicks: the game's code differs, off"); return; }
    g_qk_eat = (int*)VA(0xFD8AC8); qk_put(0xC630F4, 7, (void*)qk_press_stub); qk_put(0xC63146, 7, (void*)qk_release_stub); qk_put(0xC62A60, 5, (void*)qk_round_stub); logf_("quick clicks: on"); }
static void idle_install(void) { if (!g_ini[0]) return; if (GetPrivateProfileIntA("ui", "fine_timer", 1, g_ini)) qk_finetimer(); patch_call((unsigned char*)g_exe_base, 0x869348, 0x862A60, (void*)qk_idle, "idle wait of the screens (0xC69348)"); }

/* ---- borderless.inc: Alt+Tab ----
   The game as it comes from Steam stands still for good on many computers when somebody switches to another window in Full Screen and comes back (seen on Windows 11, with and without the mod): Direct3D takes the screen for itself,
   loses it with the switch, and the game never gets its picture back. Here Full Screen is the game's own "Borderless Windowed" over the whole screen, with the screen in the resolution the player has set: it looks the same, and
   there is nothing to lose. The game's own code for a switch (0xC62E60: the desktop's resolution back and the window down; its own resolution and the window up) stays in use. The setting in the Preferences stays what it is.
   0xC64A30(&width, &height, ?, &mode, title), mode 0 window, 1 borderless, 2 full screen. [ui] safe_full_screen=1 */
static int g_bl_todo, g_bl_on; static void* g_bl_show;
static char bl_call(int* w, int* h, int a, int* mode, const char* t) { int x[3] = { a, (int)mode, (int)t }; return (char)su_call(VA(0xC64A30), (int)w, (int)h, 3, x); }
static HWND bl_win(void) { return *(HWND*)VA(0xFD82EC); }
/* CDS_FULLSCREEN: Windows puts the desktop's own resolution back by itself when the game ends, however it ends */
static void bl_screen(int w, int h) { DEVMODEA d; memset(&d, 0, sizeof d); d.dmSize = sizeof d; if (EnumDisplaySettingsA(0, ENUM_CURRENT_SETTINGS, &d) && (int)d.dmPelsWidth == w && (int)d.dmPelsHeight == h) return; memset(&d, 0, sizeof d); d.dmSize = sizeof d; d.dmPelsWidth = w; d.dmPelsHeight = h; d.dmBitsPerPel = 32; d.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL; LONG r = ChangeDisplaySettingsA(&d, CDS_FULLSCREEN); if (r) logf_("full screen: the screen does not take %d x %d (%ld)", w, h, r); }
static void bl_place(void) { HWND q = bl_win(); int w = *(int*)VA(0xFD8ADC), h = *(int*)VA(0xFD8AE0); RECT r; if (q && !IsIconic(q) && GetWindowRect(q, &r) && (r.left || r.top || r.right != w || r.bottom != h)) MoveWindow(q, 0, 0, w, h, TRUE); }
/* 1 = done */
static int bl_open(int* w, int* h, int a, const char* t) { int m = 1, w0 = *w, h0 = *h; g_bl_on = 0; char r = bl_call(w, h, a, &m, t); if (!r || *w != w0 || *h != h0 || m != 1) { *w = w0; *h = h0; return 0; } bl_screen(*w, *h); bl_place(); *(int*)VA(0x1714078) = 2; g_bl_on = 1; return 1; }
/* at the start the window exists before the mod does: noted at the end of that call, done with the next round of messages */
__attribute__((used)) static void __cdecl bl_first(void) { if (!g_bl_todo && *(int*)(*(unsigned char**)VA(0x1722548) + 0x68) == 0) g_bl_todo = 1; }
__attribute__((naked)) static void bl_show_stub(void) { __asm__ volatile("pushal\n\t call _bl_first\n\t popal\n\t jmp *%0\n\t" :: "m"(g_bl_show)); }
static void bl_round(void) { if (g_bl_todo == 1) { g_bl_todo = 2; if (*(int*)VA(0x1714078) != 2 || *VA(0xFD8B4B)) return; int w = *(int*)VA(0xFD8ADC), h = *(int*)VA(0xFD8AE0); int r = bl_open(&w, &h, 0, ""); logf_("full screen: opened without a border, %d x %d: %s", w, h, r ? "OK" : "failed"); if (!r) { int mode = 2; bl_call(&w, &h, 0, &mode, ""); } return; }
    static unsigned t; if (g_bl_on && *(int*)VA(0x1714078) == 2 && GetTickCount() - t > 300) { t = GetTickCount(); if (GetForegroundWindow() == bl_win()) bl_place(); } }
__attribute__((used, force_align_arg_pointer)) static int __cdecl bl_set(int* w, int* h, int a, int* mode, const char* t) { g_bl_on = 0; if (*mode == 2 && bl_open(w, h, a, t)) return 1; return bl_call(w, h, a, mode, t); }
__attribute__((naked)) static void bl_set_stub(void) { __asm__ volatile("pushl %ebp\n\t movl %esp,%ebp\n\t pushl 16(%ebp)\n\t pushl 12(%ebp)\n\t pushl 8(%ebp)\n\t pushl %edx\n\t pushl %ecx\n\t call _bl_set\n\t movl %ebp,%esp\n\t popl %ebp\n\t ret"); }
static void borderless_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("ui", "safe_full_screen", 1, g_ini)) return; unsigned char *b = (unsigned char*)g_exe_base, *p = VA(0xC64A30); static const unsigned char S[8] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC }, F[4] = { 0x44, 0x24, 0x10, 0x6A }; if (memcmp(p, S, 8)) { logf_("full screen: the game's code differs, left as it is"); return; }
    g_bl_show = VA(0xC646F0); if (!patch_call(b, 0x865350, 0x8646F0, (void*)bl_show_stub, "full screen without a border (0xC65350)")) return; patch_call(b, 0x4B1FCB, 0x864A30, (void*)bl_set_stub, "Preferences: full screen (0x8B1FCB)"); patch_call(b, 0x4B2098, 0x864A30, (void*)bl_set_stub, "Preferences: full screen back (0x8B2098)");
    patch_imm8(b, 0x862F4C, F, 4, 0, CDS_FULLSCREEN, "back in the game: its resolution (0xC62F4C)"); }

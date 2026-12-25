/* Sim speed, part "waits": time the game spends not computing. Nothing here touches a result, a random number or a rule. See out/SPEED_WAIT.md.
   1. The message pump 0xC62A60 ends with MsgWaitForMultipleObjectsEx(100 ms) whenever "processing" (0xFA2C01) is 0. That is right for the idle screen loop (0xC69348,
      untouched) but it is also reached once per day slot (0x8A017C) and, after a match the user played, twice per AI game (0x8E47C7, 0xC8FB79). Those sites still pump
      every message, they only no longer wait. 0xFD8AC1 is the pump's own "do not wait" byte: the exe reads it there and never writes it.
   2. The progress box is redrawn (full screen texture upload + Present) after every AI game and every 250 people of the contract pass. Now at most once per redraw_ms.
      Messages are still pumped on every skipped redraw, and the last game's line is always shown at the end of the round.
   3. The process asks Windows for full speed when its window is not in front (no EcoQoS / efficiency throttling) and runs one step above normal priority.
   ini [speed] waits=1, redraw_ms=100, priority=1 */
typedef void (__cdecl *sw_pump_fn)(void); typedef void (__stdcall *sw_status_fn)(const char*, int, int, int, const char*); typedef void (__fastcall *sw_reg_fn)(void*);
static sw_pump_fn g_sw_pump; static sw_status_fn g_sw_status; static sw_reg_fn g_sw_cursor, g_sw_step;
static unsigned g_sw_ms = 100, g_sw_last, g_sw_slots, g_sw_drawn, g_sw_skip; static int g_sw_have, g_sw_pend, g_sw_thr; static unsigned long long g_sw_qdraw, g_sw_qpump; static char g_sw_txt[2048];
static unsigned long long sw_q(void) { LARGE_INTEGER q; QueryPerformanceCounter(&q); return (unsigned long long)q.QuadPart; }
/* class 4 = ProcessPowerThrottling, 3 = ThreadPowerThrottling; control EXECUTION_SPEED with state 0 = "always full speed" (Windows 10 1709+, ignored before) */
typedef BOOL (WINAPI *sw_info_fn)(HANDLE, int, void*, DWORD);
static int sw_fullspeed(const char* fn, HANDLE h, int cls) { ULONG s[3] = { 1, 1, 0 }; HMODULE k = GetModuleHandleA("kernel32.dll"); sw_info_fn f = k ? (sw_info_fn)(void*)GetProcAddress(k, fn) : 0; return f && f(h, cls, s, sizeof s); }
static void sw_pump_now(void) { volatile unsigned char* nowait = (volatile unsigned char*)VA(0xFD8AC1); unsigned char o = *nowait; *nowait = 1; g_sw_pump(); *nowait = o; }
static void __cdecl sw_pump_game(void) { sw_pump_now(); }
static void __cdecl sw_pump_slot(void) { if (!g_sw_thr) { g_sw_thr = 1; sw_fullspeed("SetThreadInformation", GetCurrentThread(), 3); }
    unsigned long long t = sw_q(); sw_pump_now(); g_sw_qpump += sw_q() - t;
    if (++g_sw_slots % 90 == 0) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); double k = 1000.0 / (double)f.QuadPart;   /* once a game month */
        logf_("speed waits: %u day slots, progress box drawn %u times (%.1f ms each), %u redraws skipped, slot pump %.2f ms each", g_sw_slots, g_sw_drawn, g_sw_drawn ? g_sw_qdraw * k / g_sw_drawn : 0.0, g_sw_skip, g_sw_qpump * k / g_sw_slots); } }
static int sw_due(void) { return !g_sw_have || GetTickCount() - g_sw_last >= g_sw_ms; }
static void sw_mark(unsigned long long t) { g_sw_qdraw += sw_q() - t; g_sw_drawn++; g_sw_have = 1; g_sw_last = GetTickCount(); }
/* one finished AI game (0x8E5561): text is the shared buffer 0xFD82F0, so a skipped line is copied */
static void __stdcall sw_game(const char* txt, int val, int max, int row, const char* sub) {
    if (sw_due() || sub || !txt || strlen(txt) >= sizeof g_sw_txt) { g_sw_pend = 0; unsigned long long t = sw_q(); g_sw_status(txt, val, max, row, sub); sw_mark(t); return; }
    strcpy(g_sw_txt, txt); g_sw_pend = 1; g_sw_skip++; sw_pump_now(); }
/* end of the round (0x8E5596, restores the mouse cursor): show the last game if its redraw was skipped */
static void __fastcall sw_round_end(void* cur) { if (g_sw_pend) { g_sw_pend = 0; if (!*(volatile unsigned char*)VA(0xFA2C0E)) { unsigned long long t = sw_q(); g_sw_status(g_sw_txt, -1, 0, -1, 0); sw_mark(t); } } g_sw_cursor(cur); }
/* contract pass progress (0x6AF064): object +0x320 = maximum, +0x324 = value. The last step is always drawn. */
static void __fastcall sw_step(void* o) { if (sw_due() || *(int*)((char*)o + 0x324) >= *(int*)((char*)o + 0x320)) { unsigned long long t = sw_q(); g_sw_step(o); sw_mark(t); return; } g_sw_skip++; sw_pump_now(); }
static void speed_wait_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "waits", 1, g_ini)) { logf_("speed waits: off"); return; }
    int x = GetPrivateProfileIntA("speed", "redraw_ms", 100, g_ini); g_sw_ms = (x >= 0 && x <= 1000) ? (unsigned)x : 100;
    unsigned char* b = (unsigned char*)g_exe_base; int ok = 0; g_sw_pump = (sw_pump_fn)VA(0xC62A60); g_sw_status = (sw_status_fn)VA(0xC6F3F0); g_sw_cursor = (sw_reg_fn)VA(0xC67C50); g_sw_step = (sw_reg_fn)VA(0xC68A40);
    static const unsigned char s_p[14] = { 0x83,0x3D,0,0,0,0,0,0x75,0x13,0x6A,0x00,0x68,0xFF,0x04 };   /* 0xC62AEF: cmp [..],0; jne; push 0; push 4FF: the wait is where it should be */
    unsigned char* w = VA(0xC62AEF); if (w[0] != s_p[0] || w[1] != s_p[1] || memcmp(w + 6, s_p + 6, 8) || VA(0xC62AE6)[0] != 0x80 || *(unsigned char**)VA(0xC62AE8) != VA(0xFD8AC1)) { logf_("speed waits: pump differs, off"); return; }
    ok += patch_call(b, 0x4A017C, 0x862A60, (void*)sw_pump_slot, "no 100 ms wait per day slot (0x8A017C)");
    ok += patch_call(b, 0x4E47C7, 0x862A60, (void*)sw_pump_game, "no 100 ms wait per AI game (0x8E47C7)");
    ok += patch_call(b, 0x88FB79, 0x862A60, (void*)sw_pump_game, "no 100 ms wait per progress line (0xC8FB79)");
    if (g_sw_ms) { if (patch_call(b, 0x4E5596, 0x867C50, (void*)sw_round_end, "progress box: last game of the round (0x8E5596)")) ok += 1 + patch_call(b, 0x4E5561, 0x86F3F0, (void*)sw_game, "progress box: AI games (0x8E5561)");
        ok += patch_call(b, 0x2AF064, 0x868A40, (void*)sw_step, "progress box: contract pass (0x6AF064)"); }
    int q = 0, p = 0; if (GetPrivateProfileIntA("speed", "priority", 1, g_ini)) { q = sw_fullspeed("SetProcessInformation", GetCurrentProcess(), 4); p = SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS); }
    logf_("speed waits: %d/6 sites, redraw at most every %u ms, full-speed request %s, priority %s", ok, g_sw_ms, q ? "OK" : "not available", p ? "above normal" : "unchanged"); }

/* ---- leavefix.inc: "Quit to Start Screen" or another career loaded on a day with a game, after Continue and before the game begins.
   The engine's match manager 0x8E3AA0 opens the screens (0xC68F70) at 0x8E438E and, back from a vacation, at 0x8E4828. Leaving a career sets 0xFA2C0E and closes the database, and the manager has
   its own way out for that (0x8E5592 frees the games of the day, answers 0). It asks for the flag only at the head of its loop, so after these two calls it went on with 0x4BAAD0 and no database:
   C0000005 at 0x4BAAE7 (seen on 27 Dec 2026). Ours: ask right after the call and take the engine's way out. Nothing changes while the flag is 0.
   The other games of the day are played one step at a time by the main loop (0xC6A098 -> 0x8AA0F0 -> 0x8E63A0). The loop makes that call once more after the career is closed, before it looks at the flag
   (C0000005 at 0xB0578D): no step then. */
static int lvf_one(unsigned va, unsigned out) { unsigned char* t = VA(va); int rel; memcpy(&rel, t + 1, 4); if (t[0] != 0xE8 || t + 5 + rel != VA(0xC68F70)) return 0;
    unsigned char *m = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE), *p = m; DWORD o; if (!m) return 0; unsigned flag = (unsigned)(uintptr_t)VA(0xFA2C0E);
    *p++ = 0xE8; rel = (int)(VA(0xC68F70) - (p + 4)); memcpy(p, &rel, 4); p += 4;                       /* call the screens */
    *p++ = 0x80; *p++ = 0x3D; memcpy(p, &flag, 4); p += 4; *p++ = 0;                                    /* cmp byte [0xFA2C0E], 0 */
    *p++ = 0x0F; *p++ = 0x85; rel = (int)(VA(out) - (p + 4)); memcpy(p, &rel, 4); p += 4;               /* jne: the way out */
    *p++ = 0xE9; rel = (int)(t + 5 - (p + 4)); memcpy(p, &rel, 4);                                      /* jmp: on as always */
    if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &o)) return 0; rel = (int)(m - (t + 5)); t[0] = 0xE9; memcpy(t + 1, &rel, 4); VirtualProtect(t, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), t, 5); return 1; }
static int lvf_step(void) { unsigned char* t = VA(0x8AA0FC); int rel; memcpy(&rel, t + 1, 4); if (t[0] != 0xE8 || t + 5 + rel != VA(0x8E63A0)) return 0;
    unsigned char *m = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE), *p = m; DWORD o; if (!m) return 0; unsigned flag = (unsigned)(uintptr_t)VA(0xFA2C0E);
    *p++ = 0x80; *p++ = 0x3D; memcpy(p, &flag, 4); p += 4; *p++ = 0; *p++ = 0x75; *p++ = 5;            /* cmp byte [0xFA2C0E], 0; jne over the jump */
    *p++ = 0xE9; rel = (int)(VA(0x8E63A0) - (p + 4)); memcpy(p, &rel, 4); p += 4; *p++ = 0xC2; *p++ = 4; *p = 0;      /* its one argument goes with the ret */
    if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &o)) return 0; rel = (int)(m - (t + 5)); memcpy(t + 1, &rel, 4); VirtualProtect(t, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), t, 5); return 1; }
static void leavefix_install(void) {
    static const unsigned char w1[10] = { 0x8B, 0x7C, 0x24, 0x20, 0xEB, 0x02, 0x8B, 0xFE, 0x32, 0xC0 }, w2[4] = { 0x8B, 0x4C, 0x24, 0x70 };      /* 0x8E474A: edi = the manager, al = 0; 0x8E5592: the cursor back, then the flag */
    if (memcmp(VA(0x8E474A), w1, 10) || memcmp(VA(0x8E5592), w2, 4)) { logf_("leaving before a game: other code here, off"); return; }
    int a = lvf_one(0x8E438E, 0x8E474A), b = lvf_one(0x8E4828, 0x8E5592), c = lvf_step(); logf_("leaving a career before a game: %d of 3", a + b + c); }

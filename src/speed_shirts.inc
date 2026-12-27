/* Sim speed, part "shirts": before a game 0x8F5F40 gives every man a shirt number and asks for each try whether the club has retired it (0x7508C0): a walk through the whole list of retired numbers of all clubs, for some 40 men and more tries.
   Nothing changes that list while the numbers of one game are given out. So inside one such call the first question about a club notes all its retired numbers (one walk), the others are answered from the note, and the note ends with the call.
   ini [speed] shirts=1; verify=1 asks the list as well */
SH_USED int g_rtn_in; SH_USED void *g_rtn_go, *g_rtn_ret; static struct { int club, on; unsigned bit[4]; } g_rtn[4]; static int g_rtn_k;
/* -1 = ask the list; g_rtn_in: 1 = a new call, 2 = the notes belong to this call */
static int rtn_ask(const unsigned char* club, int num, unsigned char** v, unsigned n) { if (!g_rtn_in || num > 127) return -1; int id = SH_I(club, 8); if (g_rtn_in == 1) { g_rtn_in = 2; g_rtn_k = 0; memset(g_rtn, 0, sizeof g_rtn); }
    for (int i = 0; i < 4; i++) if (g_rtn[i].on && g_rtn[i].club == id) return g_rtn[i].bit[num >> 5] >> (num & 31) & 1; int k = g_rtn_k++ & 3; g_rtn[k].club = id; g_rtn[k].on = 1; memset(g_rtn[k].bit, 0, sizeof g_rtn[k].bit);
    for (unsigned i = 0; i < n; i++) { if (i + 12 < n) SH_PF(v[i + 12] + 0xC); if (i + 6 < n && v[i + 6]) SH_PF(SH_P(v[i + 6], 0xC) + 8); const unsigned char *e = v[i], *c; if (!e || (signed char)e[0x14] < 0 || !(c = SH_P(e, 0xC)) || SH_I(c, 8) != id) continue; g_rtn[k].bit[e[0x14] >> 5] |= 1u << (e[0x14] & 31); }
    return g_rtn[k].bit[num >> 5] >> (num & 31) & 1; }
/* the call goes on in the engine with another way back, so that its end is seen; registers and stack are as without */
__attribute__((naked)) static void rtn_end(void) { __asm__ volatile("movl $0,_g_rtn_in\n\t jmp *_g_rtn_ret"); }
SH_USED void* g_rtn_endp = (void*)rtn_end;
__attribute__((naked)) static void rtn_stub(void) { __asm__ volatile("cmpl $0,_g_rtn_in\n\t jne 1f\n\t movl $1,_g_rtn_in\n\t popl _g_rtn_ret\n\t pushl _g_rtn_endp\n1:\n\t jmp *_g_rtn_go"); }
static void speed_shirts_install(void) { static const unsigned char s[6] = { 0x81,0xEC,0xA8,0,0,0 }; if (!g_ini[0] || !g_sh_num_vt || !GetPrivateProfileIntA("speed", "shirts", 1, g_ini)) { logf_("speed shirts: off"); return; }
    g_rtn_go = detour(0x4F5F40, s, 6, (void*)rtn_stub, "speed: shirt numbers of a game (0x8F5F40)"); logf_("speed shirts: %s", g_rtn_go ? "on" : "off"); }

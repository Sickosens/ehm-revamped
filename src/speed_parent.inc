/* Sim speed, part "parent": which club is this one the farm club of (0x696A20, kind 3)? The engine reads the list of affiliations from the start. The daily look at the young players (0x8A1F20, "development")
   asks it for every club and every player in question: 62% of that step in the test harness. While that step runs, the row of each club is taken from a table made at its start; the row itself is read again each time.
   Outside that step, for other kinds and for anything odd the engine's own way is used. Net: every 64th answer is also looked up in the old way; a difference is logged and switches this part off.
   ini [speed] parent=1, verify=1: every answer is checked */
#define AF_N 32768
static unsigned short g_af_row[AF_N]; SH_USED int g_af_in; static int g_af_on, g_af_n; static unsigned g_af_c, g_af_v; static const unsigned char* g_af_t; SH_USED void* g_af_orig; static ix_any_fn g_af_dev;
/* no SSE in here: the engine's callers are not told that one of their registers changes */
#define AF_INT __attribute__((used, target("general-regs-only")))
AF_INT static void* af_club(const unsigned char* row) { int i = SH_I(row, 0); unsigned char** v = (unsigned char**)SH_P(SH_P(*g_sh_db, 0x38), 8); unsigned char **b = (unsigned char**)v[0], **e = (unsigned char**)v[1]; return i == -1 || (unsigned)i >= (unsigned)(e - b) ? 0 : b[i]; }
AF_INT static void* af_slow(const unsigned char* t, int n, int id) { for (int r = 0; r < n; r++) if (SH_I(t, r * 60 + 28) == id) return af_club(t + r * 60); return 0; }
AF_INT void* __cdecl af_find(const unsigned char* club, int kind) { const unsigned char* m = *(unsigned char**)VA(0xF8CE58); const unsigned char* t = SH_P(m, 0xC); int n = SH_I(m, 0x14), id; if (!club || n <= 0 || (kind & 255) != 3) return (void*)-1; id = SH_I(club, 8); if ((unsigned)id >= AF_N || n >= 0xFFFF) return (void*)-1;
    if (t != g_af_t || n != g_af_n) { for (int i = 0; i < AF_N; i++) g_af_row[i] = 0; for (int r = n - 1; r >= 0; r--) { int c = SH_I(t, r * 60 + 28); if ((unsigned)c < AF_N) g_af_row[c] = (unsigned short)(r + 1); } g_af_t = t; g_af_n = n; }
    int r = g_af_row[id]; void* a = 0; if (r) { if (SH_I(t, (r - 1) * 60 + 28) != id) { g_af_t = 0; return af_slow(t, n, id); } a = af_club(t + (r - 1) * 60); }
    if (g_sh_verify || !(++g_af_c & 63)) { g_af_v++; void* o = af_slow(t, n, id); if (o != a) { g_af_on = 0; g_af_in = 0; g_sh_bad++; return o; } }
    return a; }
__attribute__((naked)) static void af_stub(void) { __asm__ volatile("cmpl $0,_g_af_in\n\t je 1f\n\t pushl %ecx\n\t pushl 12(%esp)\n\t pushl 12(%esp)\n\t call _af_find\n\t addl $8,%esp\n\t popl %ecx\n\t cmpl $-1,%eax\n\t je 1f\n\t ret $8\n1:\n\t jmp *_g_af_orig"); }
static int __fastcall af_dev(void* m, void* edx) { static int told; if (!g_af_on) { if (g_af_v && !told) { told = 1; logf_("speed parent: DIFFERENT, switched off"); } return g_af_dev(m, edx); } g_af_t = 0; g_af_in = 1; int r = g_af_dev(m, edx); g_af_in = 0; return r; }
static void speed_parent_install(void) { static const unsigned char s[5] = { 0x51,0x8A,0x44,0x24,0x0C }; if (!g_ini[0] || !g_sh_db || !GetPrivateProfileIntA("speed", "parent", 1, g_ini)) { logf_("speed parent: off"); return; }
    unsigned char* t = VA(0x89F3AC); int rel; if (t[0] != 0xE8 || !(g_af_orig = detour(0x296A20, s, 5, (void*)af_stub, "speed: parent club (0x696A20)"))) { logf_("speed parent: off, bytes differ"); return; }
    memcpy(&rel, t + 1, 4); g_af_dev = (ix_any_fn)(t + 5 + rel); rel = (int)((unsigned char*)af_dev - (t + 5)); g_af_on = sh_write(t + 1, (unsigned char*)&rel, 4); logf_("speed parent: %s", g_af_on ? "on" : "off"); }

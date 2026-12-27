/* Names with accents in the files read at the start of a career: record_config.cfg, extra_config.cfg, transfer_rules_config.cfg.
   The engine looks for a club (0x8CC690), a competition (0x8CC850) or a person (0x8CC9E0) without minding capitals and accents: every letter goes through 0xC70FD0, which knows them as one letter each (0xE9 = e). But
   - a file saved as UTF-8 has two bytes for such a letter ("Montr\xC3\xA9al" is read as Montr__al): no team with an accent was ever found, 326 lines of Pivot's records;
   - in a file in the old Windows encoding a byte above 0x7F arrives with the wrong sign, and the engine makes up for it for 14 letters only. The others (E with an accent, A with a ring, sharp s, c with a cedilla, S with a hook ...) are not found.
   Here the text is made ready before the engine looks: letters above 0x7F are read as UTF-8 if the text is valid UTF-8, else as the old encoding, and go through the engine's own table once. A text without such letters is handed on as it is, so files without
   accents give what they gave before. Only the readers of these files call the three functions. Changes results (more lines are found): ini [leaguerecords] accents=1 */
static int g_cfn_on; SH_USED void *g_cfn_club, *g_cfn_comp, *g_cfn_man; static unsigned g_cfn_n;
/* the old Windows encoding, 0x80 to 0x9F */
static const unsigned short CFN_W[32] = { 0x20AC,0,0x201A,0x192,0x201E,0x2026,0x2020,0x2021,0x2C6,0x2030,0x160,0x2039,0x152,0,0x17D,0,0,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x2DC,0x2122,0x161,0x203A,0x153,0,0x17E,0x178 };
/* one letter as the database has it (0x9A for an s with a hook ...); *l = bytes read, 0 = no valid UTF-8 here */
static int cfn_utf8(const unsigned char* s, int* l) { int c = s[0], n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : 0, v = n == 1 ? c : n == 2 ? c & 31 : c & 15; *l = n; for (int i = 1; i < n; i++) { if ((s[i] & 0xC0) != 0x80) { *l = 0; return 0; } v = v << 6 | (s[i] & 63); }
    if (v > 0xFF) for (int i = 0; i < 32; i++) if (CFN_W[i] == v) return 0x80 + i; return v; }
static int cfn_isutf8(const char* s) { const unsigned char* p = (const unsigned char*)s; int l, m = 0; for (; *p; p += l) { cfn_utf8(p, &l); if (!l) return 0; m |= l > 1; } return m; }
/* the text to look for: s itself, or a copy in base letters. Four copies are enough, a search never needs more than three names */
SH_USED const char* __cdecl cfn_text(const char* s) { if (!g_cfn_on || !s || s[0] == 1) return s; int hi = 0, n = 0; for (; s[n]; n++) hi |= (unsigned char)s[n] > 0x7F; if (!hi || n > 500) return s; static char B[4][512]; static int k; char* o = B[k = (k + 1) & 3]; int u = cfn_isutf8(s), l, q = 0; const unsigned char* p = (const unsigned char*)s; g_cfn_n++;
    for (; *p; p += l) { int c = *p; l = 1; if (u) c = cfn_utf8(p, &l); if (c > 0x7F) { if (c == 0x99) continue; c = ((int (__fastcall*)(int))VA(0xC70FD0))(c) & 255; if (c > 0x7F) c = '_'; } o[q++] = (char)c; } o[q] = 0; return o; }
__attribute__((naked)) static void cfn_club_stub(void) { __asm__ volatile("pushl %edx\n\t pushl %ecx\n\t call _cfn_text\n\t addl $4,%esp\n\t movl %eax,%ecx\n\t popl %edx\n\t jmp *_g_cfn_club"); }
__attribute__((naked)) static void cfn_comp_stub(void) { __asm__ volatile("pushl %edx\n\t pushl %ecx\n\t call _cfn_text\n\t addl $4,%esp\n\t movl %eax,%ecx\n\t popl %edx\n\t jmp *_g_cfn_comp"); }
__attribute__((naked)) static void cfn_man_stub(void) { __asm__ volatile("pushl %ecx\n\t pushl %edx\n\t call _cfn_text\n\t addl $4,%esp\n\t popl %ecx\n\t pushl %eax\n\t pushl %ecx\n\t call _cfn_text\n\t addl $4,%esp\n\t movl %eax,%ecx\n\t popl %edx\n\t jmp *_g_cfn_man"); }
static void cfgnames_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("leaguerecords", "accents", 1, g_ini)) { logf_("names with accents in the start files: as the engine reads them"); return; } static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    g_cfn_club = detour(0x4CC690, s, 6, (void*)cfn_club_stub, "a club by its name (0x8CC690)"); g_cfn_comp = detour(0x4CC850, s, 6, (void*)cfn_comp_stub, "a competition by its name (0x8CC850)"); g_cfn_man = detour(0x4CC9E0, s, 6, (void*)cfn_man_stub, "a person by his name (0x8CC9E0)"); g_cfn_on = g_cfn_club && g_cfn_comp && g_cfn_man;
    logf_("names with accents in the start files: %s", g_cfn_on ? "found" : "a place could not be written"); }

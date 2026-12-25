/* v1.02 player roles on the player screens (ROLES_UI_MAP.md). Needs roles.inc.
   Attributes tab, the game's own "Highlight Key Attributes:" dropdown (built at 0x51E6EE, 64 item slots on the stack, shown by 0xC7A240):
   - its first line "<type> (preferred)" reads "<type> (used as <other type>)" while the player's club uses him in another job, whoever runs the club;
   - for a player of the club the person at the screen manages, "Use as <type>" lines follow the vanilla ones, and "Use in natural role" when he has a job.
   Picking a vanilla line highlights attributes as before. Picking one of ours goes to role_set() (0x642300, the dropdown's own handler).
   Scout report: "Career role / Preferred role" gets the same "(used as ...)". Nothing is stored here. [roles] ui=1 */
typedef struct { void* str; int ev, val, x; unsigned char flag, pad[3]; } rui_item_t;   /* the engine's dropdown item, 0x14 bytes */
#define RUI_TAG 0x5200u      /* item value: tag | type; the vanilla values are the plain type (or -1) */
#define RUI_NATURAL 0xFFu
#define RUI_SLOTS 64         /* the array at [esp+0x1C8] of 0x51DFE0; its destructor 0x4EFE00 frees all 64 strings */
#define RUI_PAGE 30          /* above this the engine splits the list and adds "More..." (0xC7A79E) */
static int g_rui_on; static void *g_rui_dd, *g_rui_fmt, *g_rui_back;
/* the game's own text for a type: the cases of 0xA9A0E0 are "mov eax, text" */
static const char* rui_name(int t) { if (t < 0 || t > 46) return 0; unsigned char* p = ((unsigned char**)VA(0xA9A2E0))[t]; if (!p || !readable(p, 5) || p[0] != 0xB8) return 0; const char* s = *(const char**)(p + 1); return s && readable(s, 40) ? s : 0; }
static int rui_cat(char* b, int n, int cap, const char* s) { while (s && *s && n < cap - 1) b[n++] = *s++; b[n] = 0; return n; }
/* set an engine string: 0xBD6D70(text, length) makes the shared buffer, 0xBD6CE0 drops the old text and takes a reference */
static void rui_str(void** str, const char* s, int len) { typedef void* (__stdcall *mk_fn)(const char*, int); typedef void (__thiscall *set_fn)(void**, void*); if (len > 0) ((set_fn)VA(0xBD6CE0))(str, ((mk_fn)VA(0xBD6D70))(s, len)); }
/* the job he is used in now when it is not his natural type, else -1 */
static int rui_used(unsigned char* P, int* nat) { *nat = -1; if (!P || !readable(P, 0x80)) return -1; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x68)) return -1;
    int day; if ((*nat = role_nat(pd)) < 0 || !roles_sync(&day)) return -1; int t = role_get(*(int*)(P + 8)); return t >= 0 && t != *nat && role_group(t) == role_group(*nat) ? t : -1; }
/* is he on the club that the person at this screen manages? (club+0x9C = GM; a man lent or sent to another club is not) */
static int rui_mine(unsigned char* P) { int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return 0; unsigned char* me = *(unsigned char**)(VA(0xFDD90C) + u * 0x690); if (!me) return 0;
    unsigned char *c = *(unsigned char**)(P + 0x38), *own = *(unsigned char**)(P + 0x34); if (!c) c = own; return c && readable(c, 0xA8) && *(unsigned char**)(c + 0x9C) == me && club_human(c); }
/* a = the stack arguments of 0xC7A240: row, count, items, selected, flag. The slots belong to the caller, who drops them right after the call. */
__attribute__((used)) void __cdecl rui_items(int* a, unsigned char* P) {
    int n = (short)a[1], nat; rui_item_t* it = (rui_item_t*)a[2]; if (!g_rui_on || !it || n < 1 || n > RUI_SLOTS) return;
    int used = rui_used(P, &nat); if (nat < 0) return; char b[160]; const char *nn = rui_name(nat), *un = rui_name(used);
    if (used >= 0 && nn && un) { int k = rui_cat(b, 0, sizeof b, nn); k = rui_cat(b, k, sizeof b, " (used as "); k = rui_cat(b, k, sizeof b, un); k = rui_cat(b, k, sizeof b, ")"); rui_str(&it[0].str, b, k); }
    if (!rui_mine(P)) return; int lo = 0, hi = -1, add = used >= 0; for (int t = 4; t <= 46; t++) if (role_group(t) == role_group(nat)) { if (hi < 0) lo = t; hi = t; }
    for (int t = lo; t <= hi; t++) add += t != nat && t != used; if (n + add > RUI_SLOTS) return;
    if (n + add + 1 <= RUI_PAGE || (n + add > RUI_PAGE && n + add + 1 <= RUI_SLOTS)) it[n++].ev = -14;   /* separator line, as the vanilla one after the first item; left out when it alone would cause a second page */
    if (used >= 0) { static const char s[] = "Use in natural role"; rui_str(&it[n].str, s, sizeof s - 1); it[n].ev = 0x1D; it[n].val = (int)(RUI_TAG | RUI_NATURAL); n++; }
    for (int t = lo; t <= hi && n < RUI_SLOTS; t++) { const char* s = t == nat || t == used ? 0 : rui_name(t); if (!s) continue; int k = rui_cat(b, 0, sizeof b, "Use as "); k = rui_cat(b, k, sizeof b, s); rui_str(&it[n].str, b, k); it[n].ev = 0x1D; it[n].val = (int)(RUI_TAG | (unsigned)t); n++; }
    a[1] = n; }
/* 0x51E993: ECX, EDX and the arguments go on to 0xC7A240 unchanged except for the count; EBP = frame of 0x51DFE0, [ebp+0xC] = the player */
__attribute__((naked)) static void rui_dd_stub(void) { __asm__ volatile(
    "pushl %%ecx\n\t pushl %%edx\n\t leal 12(%%esp),%%eax\n\t pushl 0xc(%%ebp)\n\t pushl %%eax\n\t call _rui_items\n\t addl $8,%%esp\n\t popl %%edx\n\t popl %%ecx\n\t jmp *%0\n\t" :: "m"(g_rui_dd)); }
/* a line of the dropdown was picked; val = the item's value. Vanilla: the byte at 0xF7F9C6 = the highlighted type. The screen is drawn again after this. */
__attribute__((used)) void __cdecl rui_pick(int pid, unsigned val) { unsigned char* hl = VA(0xF7F9C6); if ((val & 0xFFFFFF00u) != RUI_TAG) { *hl = (unsigned char)val; return; }
    unsigned char* P = find_by_id(9, pid); int nat; if (!P) return; rui_used(P, &nat); if (nat < 0 || !rui_mine(P)) return; int t = (int)(val & 0xFF); role_set(pid, t == (int)RUI_NATURAL ? -1 : t);
    *hl = (unsigned char)nat; }   /* the closed box then shows the first line, with his new job */
__attribute__((naked)) static void rui_pick_stub(void) { __asm__ volatile("pushl %%ebx\n\t pushl %%eax\n\t call _rui_pick\n\t addl $8,%%esp\n\t jmp *%0\n\t" :: "m"(g_rui_back)); }
/* scout report 0x63A554: sprintf(text, "%s / %s", career role, preferred role); EBP = the player */
__attribute__((used)) int __cdecl rui_scout(char* out, const char* fmt, const char* career, const char* pref, unsigned char* P) { typedef int (__cdecl *fmt_fn)(char*, const char*, ...); int nat, used = g_rui_on ? rui_used(P, &nat) : -1; const char* un = rui_name(used);
    return un ? ((fmt_fn)g_rui_fmt)(out, "%s / %s (used as %s)", career, pref, un) : ((fmt_fn)g_rui_fmt)(out, fmt, career, pref); }
__attribute__((naked)) static void rui_scout_stub(void) { __asm__ volatile("pushl %ebp\n\t pushl 0x14(%esp)\n\t pushl 0x14(%esp)\n\t pushl 0x14(%esp)\n\t pushl 0x14(%esp)\n\t call _rui_scout\n\t addl $20,%esp\n\t ret\n\t"); }
static void roles_ui_install(void) {
    if (!g_ini[0] || !g_role_on || !GetPrivateProfileIntA("roles", "ui", 1, g_ini)) { logf_("player roles on screen: stock"); return; }
    static const unsigned char s_mk[8] = {0x53,0x57,0x8B,0x7C,0x24,0x10,0x8B,0xD7}, s_set[8] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x51,0x56}, s_nm[4] = {0x0F,0xBE,0xC1,0x56}, s_aft[5] = {0xB8,0xF5,0xFF,0xFF,0xFF}, s_arr[7] = {0x8D,0x84,0x24,0xD0,0x01,0x00,0x00};
    unsigned char* a = VA(0x642300); DWORD old;
    if (memcmp(VA(0xBD6D70), s_mk, 8) || memcmp(VA(0xBD6CE0), s_set, 8) || memcmp(VA(0xA9A0E0), s_nm, 4) || memcmp(VA(0x51E97F), s_arr, 7) || a[0] != 0x88 || a[1] != 0x1D || *(unsigned char**)(a + 2) != VA(0xF7F9C6) || memcmp(a + 6, s_aft, 5)) { logf_("player roles on screen: bytes differ, skipped"); return; }
    g_rui_dd = VA(0xC7A240); g_rui_fmt = VA(0x421060); g_rui_back = VA(0x642306);
    /* the handler first: without it our lines must not be shown */
    if (!VirtualProtect(a, 6, PAGE_EXECUTE_READWRITE, &old)) return; a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)rui_pick_stub - (a + 5)); a[5] = 0x90; VirtualProtect(a, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 6);
    g_rui_on = 1; logf_("player roles on screen (0x642300): OK");
    patch_call((unsigned char*)g_exe_base, 0x11E993, 0x87A240, (void*)rui_dd_stub, "attributes tab: natural / used-as type and the GM's choice (0x51E993)");
    patch_call((unsigned char*)g_exe_base, 0x23A554, 0x021060, (void*)rui_scout_stub, "scout report: used-as type (0x63A554)"); }

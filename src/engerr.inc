/* ---- the game's own error boxes (0xC67CB0: ECX title, EDX text, stack: yes/no box or not) while every manager is on holiday ----
   The box waits for a click and a sim of many days stops there for good. After OK the game goes on exactly as if nothing was said (the callers only look at the answer of a yes/no box), so on holiday the text goes to the log
   with the places it came from; with a manager at his desk the box comes as always. Yes/no boxes are left alone.
   [feature] quiet_errors=1 */
void* g_ee_next; static int g_ee_n; static struct { unsigned at; int n; } g_ee_t[64];
__attribute__((used)) static int ee_ask(const unsigned* r)   /* pushal frame: edi esi ebp esp ebx edx ecx eax, then return address, yes/no */
{ if ((r[9] & 255) || !g_ini[0]) return 0; static int on = -1; if (on < 0) on = GetPrivateProfileIntA("feature", "quiet_errors", 1, g_ini) != 0; if (!on) return 0; int men = 0;
  for (int i = 0; i < 30; i++) { unsigned char* m = ev_human(i); if (!m) continue; men++; if (!sep_away(m)) return 0; } if (!men) return 0;
  int k = 0; while (k < g_ee_n && g_ee_t[k].at != r[8]) k++; if (k == g_ee_n) { if (g_ee_n < 64) { g_ee_t[g_ee_n].at = r[8]; g_ee_t[g_ee_n++].n = 0; } else k = 63; } int c = ++g_ee_t[k].n;
  if (g_log && (c <= 12 || c % 500 == 0)) { const char *ti = (const char*)r[6], *tx = (const char*)r[5]; unsigned char* P = (unsigned char*)r[1]; fprintf(g_log, "ENGERR n=%d %.60s: %.300s | at %08X esi=%d chain", c, ti && readable((void*)ti, 4) ? ti : "?", tx && readable((void*)tx, 4) ? tx : "?", r[8] - (unsigned)VA(0x400000) + 0x400000, P && readable(P, 0x3C) ? *(int*)(P + 8) : -1);
    int m = 0; for (const unsigned* q = r + 10; q < r + 700 && m < 10; q++) { if (((unsigned)q & 0xFFF) == 0 && !readable((void*)q, 4)) break; unsigned a = *q - (unsigned)VA(0x400000) + 0x400000; if (a < 0x401005 || a >= 0xD10000 || *(unsigned char*)(*q - 5) != 0xE8) continue; fprintf(g_log, " %06X", a); m++; } fprintf(g_log, "\n"); fflush(g_log); }
  return 1; }
__attribute__((naked)) static void ee_stub(void) { __asm__ volatile("pushal\n\t pushl %esp\n\t call _ee_ask\n\t addl $4,%esp\n\t testl %eax,%eax\n\t popal\n\t jz 1f\n\t movl $1,%eax\n\t ret\n1:\n\t jmp *_g_ee_next"); }   /* popal leaves the flags */
/* August 1, 0x8A2573: a boy without a professional contract who leaves his school or junior club is set free, but nobody asks whether he is there on loan (the other callers do). The engine then says "staff has loan contract" and does
   nothing. Not asked at all for a man on loan (0x6BA570), on trial or without a contract (0x6BA3A0; without one the engine would read address 0xDA) */
static int __fastcall ee_free(void* tm, void* edx, unsigned char* P, int a, int b, int c) { typedef unsigned char* (__fastcall *con_fn)(void*, void*, void*); void* cm = *(void**)VA(0xFA252C); if (cm && P) { unsigned char* k = ((con_fn)VA(0x6BA570))(cm, 0, P) ? 0 : ((con_fn)VA(0x6BA3A0))(cm, 0, P); if (!k || (k[0xDA] & 0x3F) == 5) return 0; }
  return ((int (__fastcall*)(void*, void*, void*, int, int, int))VA(0x7A36A0))(tm, edx, P, a, b, c); }
/* 0x505EFF, the page of a league that teams from many regions feed ("18U AAA", the prep schools): the names of all teams of a region are strung together in the game's shared text buffer 0xFD82F0. It holds 2,000 letters, behind it lie the mouse, the
   window and the six fonts (0xFD8AC0 to 0xFD8B64). With a big database the list is longer and the next letter that is drawn crashes the game (0xC90823), also without the mod. Now the list ends with "..." before the buffer does.
   [feature] long_lists=1 */
unsigned char *g_ll_buf; void *g_ll_go, *g_ll_skip;
__attribute__((used)) int __cdecl ll_full(void) { char* b = (char*)g_ll_buf; int n = (int)strlen(b); if (n < 1700) return 0; if (n < 1900 && strcmp(b + n - 3, "...")) strcpy(b + n, ", ..."); return 1; }
__attribute__((naked)) static void ll_stub(void) { __asm__ volatile("pushal\n\t call _ll_full\n\t testl %eax,%eax\n\t popal\n\t jnz 1f\n\t movl _g_ll_buf,%ecx\n\t jmp *_g_ll_go\n1:\n\t jmp *_g_ll_skip"); }
static void ll_install(void) { if (g_ini[0] && !GetPrivateProfileIntA("feature", "long_lists", 1, g_ini)) return; unsigned char* t = VA(0x505EFF); g_ll_buf = VA(0xFD82F0); g_ll_go = VA(0x505F04); g_ll_skip = VA(0x506004); int ok = t[0] == 0xB9 && *(unsigned char**)(t + 1) == g_ll_buf && t[5] == 0x49 && VA(0x506004)[0] == 0x8B && VA(0x506000)[0] == 0x8B && av_jump(0x505EFF, 5, (void*)ll_stub); logf_("long team lists end in time (0x505EFF): %s", ok ? "OK" : "engine differs, off"); }
static void engerr_install(void) { ll_install(); static const unsigned char s[] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; g_ee_next = detour(0x867CB0, s, 6, (void*)ee_stub, "the game's error boxes on holiday"); patch_call((unsigned char*)g_exe_base, 0x4A2573, 0x3A36A0, (void*)ee_free, "August 1, school and junior players on loan stay (0x8A2573)"); }

/* gamewords.inc: the words of a game report by its margin (P117). "Vintage display ... taught Germany a lesson ... breathtaking display" after a 4-3 game. The report of one game (0x7EFF00, called at 0x919E0C for news 0xD3) picks its text by three marks in the item:
   data 4 = 1 heavy defeat .. 4 tie .. 8 heavy win, data 5 = who had the game, 1 all of it to 5 none of it, data 6 = how strong the other side is; data 2 and 3 are the goals. The second comes from the shots and the puck only. Now a game decided by one goal never gets the two ends (1 and 5): "battled to a deserved victory".
   [news] game_words=1. Include after qol.inc */
static void* g_gw_was;
/* begin gw_math */
static int gw_mark(int have, int ga, int gb) { int d = ga > gb ? ga - gb : gb - ga; return d > 1 ? have : have <= 1 ? 2 : have >= 5 ? 4 : have; }
/* end gw_math */
__attribute__((used, force_align_arg_pointer)) void __cdecl gw_look(unsigned char* it) { if (!it || !readable(it, 0x30)) return; int* s = (int*)(it + 8); if (s[5] < 1 || s[5] > 5 || s[2] < 0 || s[2] > 40 || s[3] < 0 || s[3] > 40) return; int v = gw_mark(s[5], s[2], s[3]); if (v == s[5]) return; if (g_log) fprintf(g_log, "GAMEWORDS %d-%d result %d: mark %d -> %d\n", s[2], s[3], s[4], s[5], v); s[5] = v; }
__attribute__((naked)) static void gw_stub(void) { __asm__ volatile("pushal\n\t pushl %%ecx\n\t call _gw_look\n\t addl $4,%%esp\n\t popal\n\t jmp *%0\n\t" :: "m"(g_gw_was)); }
static void gamewords_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("news", "game_words", 1, g_ini) || !av_call_ok(0x919E0C, 0x7EFF00)) return; int n = qo_callfront(0x919E0C, (void*)gw_stub, &g_gw_was, "words of a game report 0x919E0C"); logf_("game reports, words by the margin: %d", n); }

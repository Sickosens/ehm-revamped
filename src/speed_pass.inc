/* Sim speed, part "pass": the contract pass 0x6AEB40 (2.8 s a day in summer with 20 Enhanced leagues, log164). ini [speed] pass=1, verify=0
   "Who could bid for this player" (0x77C010) asks every club of the world, 17,000 of them, about each player it is called for (0x77C260). A club led by the computer can only say yes if its own
   transfer record (manager +0x70, 12 bytes a club) says so: 0x77C72D, state byte +4 must be 1, and 0x77C738, the byte at +9 must be below 200. The engine looks at that last, after nationality, age rules, rights
   and offers. Here the walk 0x77C1D0 looks at it first and hands only the other clubs, and every club with a human on its staff desk (+0x9C), to the engine. What comes before these tests in 0x77C260 only reads and draws no
   random number, with one exception: a negotiation right that has run out is marked. A player who has one is asked about at every club as before. The first club of each walk always goes to the engine, so that
   the positions of the engine's own lists of offers are set as before. */
static int g_ps_on; static unsigned g_ps_skip, g_ps_eng, g_ps_seen, g_ps_bad, g_ps_gen; static int g_ps_h[64], g_ps_hn = -1; SH_USED void *g_ps_in, *g_ps_end, *g_ps_vback;
static unsigned g_ix_gen;   /* speed_index.inc: goes up at each slot, date, ... */
/* clubs with a human: looked up again at each slot. More than 64: every club goes to the engine */
static void ps_humans(void) { static unsigned today; unsigned t = *(const unsigned*)g_sh_today; if (g_ps_hn >= 0 && g_ps_gen == g_ix_gen && today == t) return; g_ps_gen = g_ix_gen; today = t; g_ps_hn = 0; unsigned cnt; unsigned char** v = sh_vec(0x38, &cnt);
    for (unsigned i = 0; i < cnt; i++) { if (i + 16 < cnt && v[i + 16]) SH_PF(v[i + 16] + 0x9C); if (i + 8 < cnt && v[i + 8]) SH_PF(SH_P(v[i + 8], 0x9C) + 0x40); const unsigned char* h = v[i] ? SH_P(v[i], 0x9C) : 0; if (h && (h[0x40] & 0x20)) { if (g_ps_hn < 64) g_ps_h[g_ps_hn] = (int)i; g_ps_hn++; } } }
static int ps_out(int id, const unsigned char* rec) { const unsigned char* r = rec + id * 12; if (r[4] == 1 && r[9] < 0xC8) return 0; for (int k = 0; k < g_ps_hn; k++) if (g_ps_h[k] == id) return 0; return 1; }
static int ps_old(const unsigned char* p) { unsigned cnt; sh_vec(0x44, &cnt); unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); int rn = (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt), r = SH_I(p, 0x3C); return r >= 0 && r < rn && SH_I(p, 8) < (int)cnt - 0x947 && sh_rights(rt[r], g_sh_today[0], g_sh_today[1]); }
/* the next place in the list of clubs that the engine has to look at; -1 = nobody */
SH_USED int __cdecl ps_next(int i, const unsigned char* p, const unsigned char* m) { int n = g_sh_cnt(*g_sh_db); if (i <= 0 || i >= n) return i; ps_humans(); if (g_ps_hn > 64 || ps_old(p)) return i;
    const int* ord = (const int*)SH_P(g_sh_game, 0x138); const unsigned char* rec = SH_P(m, 0x70); int i0 = i; unsigned cnt; sh_vec(0x38, &cnt);
    for (; i < n; i++) if ((unsigned)ord[i] >= cnt || !ps_out(ord[i], rec)) break;
    g_ps_skip += (unsigned)(i - i0); g_ps_eng++; return i < n ? i : -1; }
__attribute__((naked)) static void ps_stub(void) { __asm__ volatile(   /* 0x77C1D0: push ebx; mov ecx,0xFD9F40. EBX = place, EDI = person, [esp+0x1C] = manager */
    "movl 0x1c(%esp),%eax\n\t pushl %eax\n\t pushl %edi\n\t pushl %ebx\n\t call _ps_next\n\t addl $12,%esp\n\t testl %eax,%eax\n\t js 1f\n\t movl %eax,%ebx\n\t pushl %ebx\n\t movl _g_sh_game,%ecx\n\t jmp *_g_ps_in\n1:\n\t jmp *_g_ps_end"); }
/* verify: 0x77C743, the clubs led by the computer that got past the engine's own two tests. EDI = club */
SH_USED void __cdecl ps_seen(const unsigned char* club, const unsigned char* m) { ps_humans(); g_ps_seen++; if (g_ps_hn <= 64 && ps_out(SH_I(club, 8), SH_P(m, 0x70))) { g_ps_bad++; sh_note("who could bid", SH_I(club, 8), 0); } }
__attribute__((naked)) static void ps_v_stub(void) { __asm__ volatile("pushl 0x28(%esp)\n\t pushl %edi\n\t call _ps_seen\n\t addl $8,%esp\n\t movl 0x28(%esp),%ecx\n\t pushl %edi\n\t jmp *_g_ps_vback"); }   /* mov ecx,[esp+0x28]; push edi */
/* "is he on the list of agreed moves" (0x7A3940, 56 callers): walks a linked list of the transfer manager (+0x9CC) from the front, up to once per club that is asked about him. The answer is kept per person until that
   list changes: all changes go through the engine's five list functions, which speed_days.inc has hooked, and number, first and last node are compared at each question. The list's position (+0x9D8) is set as the
   engine does. ini [speed] agreed=1 */
/* A question about somebody new walked the whole list, 200,000 times a day (425 on it in July, each in another place of the memory). At the first such question after a change the list is walked once and every man's first
   entry is noted. More than PS_LIM on it, or an entry without a man: as before. ini [speed] agreed_index=1
   The limit was 6000. With seven leagues on, a new career has 5,100 men on the list in July and 90 more every day (men set free at a later date), so from the end of September every such question walked the whole list again. [speed] agreed_long=0: 6000 as before */
#define PS_IX 65536
#define PS_SH 16
#define PS_LIM 40000
static int g_ps_lim = PS_LIM; static unsigned g_ps_ixn;
static struct { unsigned gen; int id; int* node; } g_ps_ix[PS_IX]; static unsigned g_ps_ixgen, g_ps_ixbad; static int g_ps_ixon;
static int ps_ix_make(int* L) { if (g_ps_ixgen == g_ps_lgen) return 1; if (g_ps_ixbad == g_ps_lgen || L[0] > g_ps_lim) return 0; int n = 0; for (int* nd = (int*)L[1]; nd; nd = (int*)nd[2]) { int* d = (int*)nd[0]; if (!d || ++n > g_ps_lim) { g_ps_ixbad = g_ps_lgen; return 0; }
        unsigned h = ((unsigned)d[0] * 2654435761u) >> PS_SH; while (g_ps_ix[h].gen == g_ps_lgen && g_ps_ix[h].id != d[0]) h = (h + 1) & (PS_IX - 1); if (g_ps_ix[h].gen == g_ps_lgen) continue; g_ps_ix[h].gen = g_ps_lgen; g_ps_ix[h].id = d[0]; g_ps_ix[h].node = nd; }
    g_ps_ixgen = g_ps_lgen; g_ps_ixn++; return 1; }
static int* ps_ix_find(int id) { for (unsigned h = ((unsigned)id * 2654435761u) >> PS_SH; g_ps_ix[h].gen == g_ps_lgen; h = (h + 1) & (PS_IX - 1)) if (g_ps_ix[h].id == id) return g_ps_ix[h].node; return 0; }
typedef char (__fastcall *ps_agr_fn)(void*, void*, void*, void*); static ps_agr_fn g_ps_agr; static struct { int id; unsigned gen; int* node; } g_ps_am[8192]; static int g_ps_ak[4]; static unsigned g_ps_ahit, g_ps_awalk;
static char __fastcall ps_agreed(unsigned char* tm, void* edx, unsigned char* p, unsigned char* out) { if (!p) return g_ps_agr(tm, edx, p, out); int* L = (int*)(tm + 0x9CC);
    if (g_ps_L != L || g_ps_ak[0] != L[0] || g_ps_ak[1] != L[1] || g_ps_ak[2] != L[2]) { g_ps_L = L; g_ps_lgen++; memcpy(g_ps_ak, L, 12); }
    if (!g_ps_lgen) { memset(g_ps_am, 0, sizeof g_ps_am); memset(g_ps_ix, 0, sizeof g_ps_ix); g_ps_ixgen = g_ps_ixbad = 0; g_ps_lgen = 1; }
    int id = SH_I(p, 8); unsigned h = ((unsigned)id * 2654435761u) >> 19; int* nd;
    if (g_ps_am[h].gen == g_ps_lgen && g_ps_am[h].id == id) { nd = g_ps_am[h].node; g_ps_ahit++;
        if (g_sh_verify) { char r = g_ps_agr(tm, edx, p, 0); sh_count(); if (!r != !nd || L[3] != (nd ? nd[2] : 0)) sh_note("agreed move", id, r); } }
    else { g_ps_awalk++; if (g_ps_ixon && ps_ix_make(L)) { nd = ps_ix_find(id); if (g_sh_verify) { int* o; for (o = (int*)L[1]; o && *(int*)o[0] != id; o = (int*)o[2]) { } sh_count(); if (o != nd) sh_note("agreed move, index", id, 0); } } else for (nd = (int*)L[1]; nd; nd = (int*)nd[2]) { int* d = (int*)nd[0]; if (!d) return g_ps_agr(tm, edx, p, out); if (d[0] == id) break; } g_ps_am[h].id = id; g_ps_am[h].gen = g_ps_lgen; g_ps_am[h].node = nd; }
    if (!nd) { L[3] = 0; return 0; }
    if (out) return g_ps_agr(tm, edx, p, out);
    L[3] = nd[2]; return 1; }
/* once a week, when the list is long: what is on it (only read) */
static void ps_kinds(void) { int* L = g_ps_L; if (!L || L[0] < 1000 || *g_sh_today % 7 || L[0] > PS_LIM) return; int n[4] = { 0 }, t[3] = { 0 }, k = 0, y = *(short*)(VA(0xFDA046) + 2), d = *(short*)VA(0xFDA046), pid[3] = { -1, -1, -1 }; for (int* nd = (int*)L[1]; nd && k <= PS_LIM; nd = (int*)nd[2]) { const unsigned char* e = (const unsigned char*)nd[0]; if (!e) return; int ed = *(const short*)(e + 0x10), ey = *(const short*)(e + 0x12); n[ed < 0 ? 0 : ey < y || (ey == y && ed < d) ? 1 : ey == y ? 2 : 3]++; t[e[8] < 2 ? e[8] : 2]++; if (k < 3) pid[k] = *(const int*)e; k++; }
    logf_("speed pass: agreed moves, %d on the list: no date %d, date gone by %d, later this year %d, next year or later %d | kind 0: %d, 1: %d, other: %d | the first three men %d %d %d", k, n[0], n[1], n[2], n[3], t[0], t[1], t[2], pid[0], pid[1], pid[2]); }
static void ps_daily(void) { if (g_ps_agr) { ps_kinds(); logf_("speed pass: agreed moves: %u answers kept, %u walks, %d on the list, index made %u times", g_ps_ahit, g_ps_awalk, g_ps_ak[0], g_ps_ixn); g_ps_ahit = g_ps_awalk = g_ps_ixn = 0; } if (!g_ps_on) return; logf_("speed pass: who could bid: %u clubs left out, %u asked, %d with a human | %u checked, differences %u", g_ps_skip, g_ps_eng, g_ps_hn, g_ps_seen, g_ps_bad); g_ps_skip = g_ps_eng = g_ps_seen = 0; }
static void speed_pass_install(void) {
    if (!g_ini[0] || !g_sh_db || !GetPrivateProfileIntA("speed", "pass", 1, g_ini)) { logf_("speed pass: off"); return; }
    static const unsigned char s1[6] = { 0x53,0xB9,0x40,0x9F,0xFD,0 }, s2[7] = { 0x80,0x7C,0x9E,0x04,0x01,0x0F,0x85 }, s3[7] = { 0x80,0x7C,0x9E,0x09,0xC8,0x0F,0x83 }, s4[5] = { 0x8B,0x4C,0x24,0x28,0x57 }, s5[9] = { 0x8B,0x40,0x40,0xC1,0xE8,0x05,0x24,0x01,0x74 }, s6[7] = { 0x5F,0x5E,0x5B,0x8B,0xE5,0x5D,0xC2 };
    g_ps_ixon = sh_on("agreed_index"); g_ps_lim = sh_on("agreed_long") ? PS_LIM : 6000; static const unsigned char s7[8] = { 0x83,0xEC,0x10,0xA1,0x46,0xA0,0xFD,0 }; if (sh_on("agreed") && g_sd_oadd && g_sd_orem && g_sd_oremn && g_sd_oclr && g_sd_oclr2 && sh_is(VA(0x7A3940), s7, 8, 4, 0xFDA046)) g_ps_agr = (ps_agr_fn)detour(0x3A3940, VA(0x7A3940), 8, (void*)ps_agreed, "speed: agreed moves (0x7A3940)");
    unsigned char* t = VA(0x77C1D0); if (!sh_is(t, s1, 6, 2, 0xFD9F40) || memcmp(VA(0x77C72D), s2, 7) || memcmp(VA(0x77C738), s3, 7) || memcmp(VA(0x77C743), s4, 5) || memcmp(VA(0x77C645), s5, 9) || memcmp(VA(0x77C24C), s6, 7)) { logf_("speed pass: off, bytes differ"); return; }
    g_ps_in = t + 6; g_ps_end = VA(0x77C24C); if (g_sh_verify) { g_ps_vback = VA(0x77C748); g_ps_on = sh_jmp(VA(0x77C743), (void*)ps_v_stub, 5); } else g_ps_on = sh_jmp(t, (void*)ps_stub, 6);
    logf_("speed pass: %s%s", g_ps_on ? "on" : "off", g_ps_on && g_sh_verify ? ", VERIFY" : ""); }

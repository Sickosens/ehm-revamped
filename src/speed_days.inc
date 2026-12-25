/* Sim speed, part "days": the days that take 3-6 times longer (Oct 31, Nov 5-7, Nov 10-14, Dec 30 ...). See out/SPEED_DAYS.md.
   Two searches grow with (people looked at) x (offers on the table):
   1. 0x7AA0E0 (44 callers): first transfer offer for a person. Walks TM's whole offer array and reads every offer (a cache miss each).
      Now: a list of slots per person. A slot found is checked in the offer itself (person, kind 7) before use, so removed or reused slots cannot be returned.
      New offers: every store of a new offer in the array is followed by the copy function 0x53F6E0 on it; that is hooked. Load, a new or regrown array: built again.
      From the first match on, the engine's own code runs (0x7AA146).
   2. 0x6B63E0 / 0x6B6390 (52 callers): pending contract of a person. Walks a linked list. Now: a chain per person in list order. The list is only changed by the engine's
      list functions (add 0xC75D30, remove 0xC75E10 / 0xC75EF0, clear 0xC75C90 / 0xC75CD0): all hooked. Length, first and last node are compared at every question; any doubt
      builds the chains again. If a hook is missing: the walk over the real list, with prefetch. The list's own position field (+0xC) is left as the engine leaves it.
   And, for every match day:
   3. 0xAFDCA0 / 0xB04860 (tables of ice positions for 64 roles, filled again before every match and on tactic changes) and 0x8E27B0 (one position): pure functions of
      role, tactic setting, zone and spot, and of the rink size. Results are kept by their complete input.
   No random number is drawn in any of this and no game data changes.
   ini [speed] days=1, days_log=1 (one log line per day), days_pos=1 (part 3), verify=0 (1: the engine's version runs too, differences are logged, its result counts). */
#define SD_NOFP __attribute__((target("no-sse,no-sse2,no-mmx"), noinline))      /* the engine's versions leave the xmm registers alone */
#define SD_PF(p) __asm__ volatile("prefetcht0 %0" :: "m"(*(const char*)(p)))
#define SD_I(p, o) (*(int*)((unsigned char*)(p) + (o)))
#define SD_MAXP 262144
#define SD_MAXS 131072
#define SD_NPEND 64
static int g_sd_verify, g_sd_log, g_sd_off, g_sd_loading, g_sd_on; static unsigned g_sd_bad;
/* ---- 1: offers by person ---- */
static int g_sd_head[SD_MAXP], g_sd_next[SD_MAXS], g_sd_own[SD_MAXS]; static unsigned char* g_sd_tm; static unsigned char** g_sd_arr; static int g_sd_n; static void* g_sd_vt; static unsigned char** g_sd_db;
volatile int g_sd_dirty = 1, g_sd_np; void* g_sd_pend[SD_NPEND]; void *g_sd_o1, *g_sd_o1hit, *g_sd_cp;
static unsigned g_sd_q, g_sd_hit, g_sd_reb, g_sd_newo, g_sd_audit, g_sd_w, g_sd_auditp; static unsigned long long g_sd_steps;
static SD_NOFP void sd_unlink(int s) { int p = g_sd_own[s]; if (p < 0) return; int* k = &g_sd_head[p]; while (*k >= 0 && *k != s) k = &g_sd_next[*k]; if (*k == s) *k = g_sd_next[s]; g_sd_own[s] = -1; }
static SD_NOFP int sd_link(int s, int pid) { if (g_sd_own[s] == pid) return 1; sd_unlink(s); if (pid < 0) return 1; if (pid >= SD_MAXP) return 0;
    int* k = &g_sd_head[pid]; while (*k >= 0 && *k < s) k = &g_sd_next[*k]; g_sd_next[s] = *k; *k = s; g_sd_own[s] = pid; return 1; }
static SD_NOFP int sd_build(unsigned char* tm) { unsigned char** a = *(unsigned char***)tm; int n = SD_I(tm, 4); g_sd_tm = 0; g_sd_reb++; g_sd_np = 0; g_sd_dirty = 0; if (n < 0 || n > SD_MAXS) return 0;
    for (int i = 0; i < SD_MAXP; i++) { g_sd_head[i] = -1; __asm__ volatile("" ::: "memory"); }
    for (int i = n - 1; i >= 0; i--) { if (i >= 16 && a[i - 16]) SD_PF(a[i - 16] + 0x24); int p = a[i] ? SD_I(a[i], 0x24) : -1; if (p < 0) { g_sd_own[i] = -1; continue; } if (p >= SD_MAXP) return 0; g_sd_own[i] = p; g_sd_next[i] = g_sd_head[p]; g_sd_head[p] = i; }
    g_sd_tm = tm; g_sd_arr = a; g_sd_n = n; return 1; }
/* offers written since the last question. An offer that is not in the array was a copy on the stack or for a screen */
static SD_NOFP int sd_new(void) { int m = g_sd_np; g_sd_np = 0; for (int j = 0; j < m; j++) { void* o = g_sd_pend[j]; for (int i = 0; i < g_sd_n; i++) if (g_sd_arr[i] == (unsigned char*)o) { g_sd_newo++; if (!sd_link(i, SD_I(o, 0x24))) return 0; break; } } return 1; }
static void sd_daily(void); static void sd_stack(void);
/* the search is called where the engine may still hold floating-point values: the log code (compiled with SSE, prints a double) must not touch them */
static SD_NOFP void sd_log_safe(int daily) { static unsigned char fx[512] __attribute__((aligned(16))); __asm__ volatile("fxsave %0\n\t fninit" : "=m"(fx)); if (daily) sd_daily(); else sd_stack(); __asm__ volatile("fxrstor %0" :: "m"(fx)); }
/* first offer of this person that is not of kind 7; 0 = none, -1 = let the engine search */
/* who asks: every 512th question the return addresses on the stack are counted (log only) */
static struct { unsigned at, n; } g_sd_who[256]; static unsigned g_sd_whon;
static void sd_stack(void) { unsigned* sp = (unsigned*)__builtin_frame_address(0); unsigned eb = (unsigned)g_exe_base, top = *(unsigned*)((unsigned char*)NtCurrentTeb() + 4), seen[40]; int ns = 0; g_sd_whon++;
    for (int i = 0; i < 3000 && (unsigned)(sp + i + 1) < top && ns < 40; i++) { unsigned v = sp[i]; if (v - eb - 0x1000 >= 0x910000u || !pf_isret(v)) continue; v = v - eb + 0x400000; int d = 0; for (int j = 0; j < ns; j++) if (seen[j] == v) d = 1; if (d) continue; seen[ns++] = v;
        unsigned h = (v * 2654435761u) >> 24; for (int j = 0; j < 256; j++) { unsigned k = (h + j) & 255; if (!g_sd_who[k].n || g_sd_who[k].at == v) { g_sd_who[k].at = v; g_sd_who[k].n++; break; } } } }
SD_NOFP int __cdecl sd_find(unsigned char* tm, unsigned char* person) { static unsigned short day = 0xffff; if (*(unsigned short*)VA(0xFDA046) != day) { day = *(unsigned short*)VA(0xFDA046); sd_log_safe(1); }
    g_sd_q++; if (g_sd_log && !(g_sd_q & 511)) sd_log_safe(0); if (g_sd_off || g_sd_loading || !person) return -1; int pid = SD_I(person, 8); unsigned char* t = *(unsigned char**)(*g_sd_db + 0x44); if (*(void**)t != g_sd_vt || pid < 0) return -1;
    { int* v = *(int**)(t + 8); if (pid >= ((v[1] - v[0]) >> 2) - 0x947) return 0; }
    if (g_sd_dirty || tm != g_sd_tm || *(unsigned char***)tm != g_sd_arr || SD_I(tm, 4) != g_sd_n) { if (!sd_build(tm)) { g_sd_off = 1; return -1; } }
    else if (g_sd_np && !sd_new()) { g_sd_off = 1; return -1; }
    if (!(g_sd_q & 15) && g_sd_n > 0) { if (g_sd_auditp >= (unsigned)g_sd_n) g_sd_auditp = 0; int s = (int)g_sd_auditp++; unsigned char* o = g_sd_arr[s]; g_sd_audit++;   /* a slot now and then: must be known under its person */
        if (o && SD_I(o, 0x24) >= 0 && SD_I(o, 0x24) != g_sd_own[s]) { g_sd_bad++; g_sd_off = 1; logf_("speed days: OFFER LIST OUT OF STEP at %d (%d / %d): engine search from now on, please report", s, SD_I(o, 0x24), g_sd_own[s]); return -1; } }
    unsigned char* r = 0; for (int s = pid < SD_MAXP ? g_sd_head[pid] : -1; s >= 0; s = g_sd_next[s]) { unsigned char* o = g_sd_arr[s]; if (o && SD_I(o, 0x24) == pid && o[0x34] != 7) { r = o; break; } }
    if (g_sd_verify) { unsigned char* w = 0; for (int i = 0; i < g_sd_n; i++) { unsigned char* o = g_sd_arr[i]; if (o && SD_I(o, 0x24) == pid && o[0x34] != 7) { w = o; break; } } if (w != r && g_sd_bad++ < 40) logf_("SPEED VERIFY MISMATCH days offer: person %d", pid); r = w; }
    if (r) g_sd_hit++; return (int)r; }
/* 0x7AA0E0, thiscall, 4 arguments. A hit goes on at 0x7AA146 with ESI = offer, EBP = person id and the engine's stack frame */
__attribute__((naked)) static void sd_find_stub(void) { __asm__ volatile(
    "movl 4(%%esp), %%eax\n pushl %%ecx\n pushl %%eax\n pushl %%ecx\n call _sd_find\n addl $8, %%esp\n popl %%ecx\n cmpl $-1, %%eax\n je 1f\n testl %%eax, %%eax\n je 2f\n"
    "pushl %%ecx\n pushl %%ebp\n pushl %%esi\n movl %%ecx, 8(%%esp)\n movl %%eax, %%esi\n movl 0x10(%%esp), %%eax\n movl 8(%%eax), %%ebp\n jmp *_g_sd_o1hit\n"
    "1: jmp *_g_sd_o1\n 2: ret $0x10\n" :::); }
/* 0x53F6E0, offer = offer: remember the target, then the engine's copy */
__attribute__((naked)) static void sd_copy_stub(void) { __asm__ volatile(
    "pushl %%eax\n movl _g_sd_np, %%eax\n cmpl $64, %%eax\n jae 1f\n movl %%ecx, _g_sd_pend(,%%eax,4)\n incl _g_sd_np\n popl %%eax\n jmp *_g_sd_cp\n"
    "1: movl $1, _g_sd_dirty\n popl %%eax\n jmp *_g_sd_cp\n" :::); }
typedef int (__fastcall *sd_load_fn)(void*, void*, void*);
static int __fastcall sd_load(void* tm, void* edx, void* f) { g_sd_loading++; int r = ((sd_load_fn)VA(0x79C910))(tm, edx, f); g_sd_loading--; g_sd_dirty = 1; return r; }
/* ---- 2: pending contracts ---- */
#define SD_NH 65536
#define SD_AHEAD 12
static struct { int* node; int* data; } g_sd_h[SD_NH]; static int g_sd_hn;
typedef int* (__fastcall *sd_p2_fn)(void*, void*, int); typedef int* (__fastcall *sd_p1_fn)(unsigned char*, void*, int, int); static sd_p2_fn g_sd_p2; static sd_p1_fn g_sd_p1; static unsigned char** g_sd_cm;
/* mode 0: club must match; mode 1: state (+0xFC) must be 2 */
static SD_NOFP int* sd_walk(int* L, int pid, int club, int mode) { int k = 0; int* cur = (int*)L[1]; g_sd_w++;
    for (; cur; k++) { if (k + SD_AHEAD < g_sd_hn) { SD_PF(g_sd_h[k + SD_AHEAD].node); SD_PF(g_sd_h[k + SD_AHEAD].data); }
        int *d = (int*)cur[0], *nx = (int*)cur[2]; if (k < SD_NH) { if (k >= g_sd_hn) { g_sd_h[k].node = cur; g_sd_h[k].data = d; g_sd_hn = k + 1; } else if (g_sd_h[k].node != cur || g_sd_h[k].data != d) { g_sd_h[k].node = cur; g_sd_h[k].data = d; } }
        if (!d || (d[0] == pid && (mode ? *((unsigned char*)d + 0xFC) == 2 : d[1] == club))) { L[3] = (int)nx; g_sd_steps += (unsigned)k + 1; return d; }
        cur = nx; }
    L[3] = 0; g_sd_hn = k < SD_NH ? k : SD_NH; g_sd_steps += (unsigned)k; return 0; }
#define SD_NE 65536
static struct { int* node; int* data; int next, pid; } g_sd_e[SD_NE]; static int g_sd_ch[SD_MAXP]; static int g_sd_efree, g_sd_etop, g_sd_cn, g_sd_cidx, g_sd_coff; static int *g_sd_c1, *g_sd_c2; static unsigned g_sd_creb, g_sd_cadd, g_sd_cdel, g_sd_caud;
int* g_sd_cL; volatile int g_sd_cdirty = 1; void *g_sd_oadd, *g_sd_orem, *g_sd_oremn, *g_sd_oclr, *g_sd_oclr2;
static SD_NOFP void sd_cmark(int* L) { g_sd_cn = L[0]; g_sd_c1 = (int*)L[1]; g_sd_c2 = (int*)L[2]; }
static SD_NOFP int sd_cput(int* node) { int* d = (int*)node[0]; if (!d || d[0] < 0 || d[0] >= SD_MAXP) return 0; int e; if (g_sd_efree >= 0) { e = g_sd_efree; g_sd_efree = g_sd_e[e].next; } else { if (g_sd_etop >= SD_NE) return 0; e = g_sd_etop++; }
    g_sd_e[e].node = node; g_sd_e[e].data = d; g_sd_e[e].next = -1; g_sd_e[e].pid = d[0]; int* k = &g_sd_ch[d[0]]; while (*k >= 0) k = &g_sd_e[*k].next; *k = e; return 1; }
static SD_NOFP int sd_cbuild(int* L) { g_sd_creb++; g_sd_cL = 0; g_sd_cdirty = 0; g_sd_efree = -1; g_sd_etop = 0; for (int i = 0; i < SD_MAXP; i++) { g_sd_ch[i] = -1; __asm__ volatile("" ::: "memory"); }
    int n = 0; int* last = 0; for (int* c = (int*)L[1]; c; c = (int*)c[2]) { if (!sd_cput(c)) return 0; last = c; n++; } if (n != L[0] || (n && last != (int*)L[2])) return 0; sd_cmark(L); g_sd_cL = L; return 1; }
static SD_NOFP int sd_csync(int* L) { return !g_sd_cdirty && L == g_sd_cL && L[0] == g_sd_cn && (int*)L[1] == g_sd_c1 && (!L[0] || (int*)L[2] == g_sd_c2); }
/* the engine's add at the end of a list, for the list of pending contracts */
typedef int (__fastcall *sd_add_fn)(int*, void*, void*, int); typedef int (__fastcall *sd_rem_fn)(int*, void*, int*);
int __fastcall sd_ladd(int* L, void* edx, void* data, int size) { int ok = sd_csync(L), n = L[0]; int r = ((sd_add_fn)g_sd_oadd)(L, edx, data, size); if (!ok || L[0] != n + 1 || size < 0xFD || !sd_cput((int*)L[2])) { g_sd_cdirty = 1; return r; } sd_cmark(L); g_sd_cadd++; return r; }
/* the engine's removal: the first node with the same content. Which one it was is worked out before and checked after */
int __fastcall sd_lrem(int* L, void* edx, int* what) { int ok = sd_csync(L) && what && what[0] >= 0 && what[0] < SD_MAXP, n = L[0], *k = 0; int *prev = 0, *nx = 0;
    if (ok) { for (k = &g_sd_ch[what[0]]; *k >= 0; k = &g_sd_e[*k].next) { int* c = g_sd_e[*k].node; if (c[1] >= 4 && !memcmp((void*)c[0], what, (unsigned)c[1])) { prev = (int*)c[3]; nx = (int*)c[2]; break; } } if (*k < 0) ok = 0; }
    int r = ((sd_rem_fn)g_sd_orem)(L, edx, what); if (!ok || L[0] != n - 1 || (prev ? (int*)prev[2] : (int*)L[1]) != nx) { g_sd_cdirty = 1; return r; }
    int e = *k; *k = g_sd_e[e].next; g_sd_e[e].pid = -1; g_sd_e[e].next = g_sd_efree; g_sd_efree = e; sd_cmark(L); g_sd_cdel++; return r; }
int* g_ps_L; volatile unsigned g_ps_lgen;   /* speed_pass.inc: its list and how often it has changed */
#define SD_LSTUB(fn, to, old) __attribute__((naked)) static void fn(void) { __asm__ volatile("cmpl _g_ps_L, %%ecx\n jne 2f\n incl _g_ps_lgen\n 2: cmpl _g_sd_cL, %%ecx\n jne 1f\n jmp " to "\n 1: jmp *" old "\n" :::); }
SD_LSTUB(sd_add_stub, "@sd_ladd@16", "_g_sd_oadd") SD_LSTUB(sd_rem_stub, "@sd_lrem@12", "_g_sd_orem")
#define SD_DSTUB(fn, old) __attribute__((naked)) static void fn(void) { __asm__ volatile("cmpl _g_ps_L, %%ecx\n jne 2f\n incl _g_ps_lgen\n 2: cmpl _g_sd_cL, %%ecx\n jne 1f\n movl $1, _g_sd_cdirty\n 1: jmp *" old "\n" :::); }
SD_DSTUB(sd_remn_stub, "_g_sd_oremn") SD_DSTUB(sd_clr_stub, "_g_sd_oclr") SD_DSTUB(sd_clr2_stub, "_g_sd_oclr2")
static SD_NOFP int* sd_pend(int* L, int pid, int club, int mode) { if (!g_sd_cidx || g_sd_coff || pid < 0 || pid >= SD_MAXP) return sd_walk(L, pid, club, mode); g_sd_w++;
    if (!sd_csync(L) && !sd_cbuild(L)) { g_sd_cdirty = 1; return sd_walk(L, pid, club, mode); }
    if (!(g_sd_w & 15) && g_sd_etop) { static int at; if (at >= g_sd_etop) at = 0; int e = at++; g_sd_caud++; if (g_sd_e[e].pid >= 0 && ((int*)g_sd_e[e].node[0] != g_sd_e[e].data || g_sd_e[e].data[0] != g_sd_e[e].pid)) { g_sd_coff = 1; g_sd_bad++; logf_("speed days: CONTRACT LIST OUT OF STEP: walk from now on, please report"); return sd_walk(L, pid, club, mode); } }
    for (int e = g_sd_ch[pid]; e >= 0; e = g_sd_e[e].next) { int* d = g_sd_e[e].data; if (mode ? *((unsigned char*)d + 0xFC) == 2 : d[1] == club) { L[3] = g_sd_e[e].node[2]; return d; } }
    L[3] = 0; return 0; }
static SD_NOFP void sd_note(int pid, int mode) { if (g_sd_bad++ < 40) logf_("SPEED VERIFY MISMATCH days contract: person %d, search %d", pid, mode); }
static SD_NOFP int* __fastcall sd_pend2(void* c, void* edx, int pid) { int* L = *(int**)(*g_sd_cm + 0x44); if (!L) return 0; int* r = sd_pend(L, pid, 0, 1); if (g_sd_verify) { int it = L[3]; int* o = g_sd_p2(c, edx, pid); if (o != r || it != L[3]) sd_note(pid, 2); return o; } return r; }
static SD_NOFP int* __fastcall sd_pend1(unsigned char* cm, void* edx, int pid, int club) { int* L = *(int**)(cm + 0x44); if (!L) return 0; int* r = sd_pend(L, pid, club, 0); if (g_sd_verify) { int it = L[3]; int* o = g_sd_p1(cm, edx, pid, club); if (o != r || it != L[3]) sd_note(pid, 1); return o; } return r; }
/* ---- 3: ice positions ---- */
static int g_sd_pos; static unsigned g_sd_t[3][2];                                   /* asked / worked out: role tables, coordinates, single positions */
static unsigned char* g_sd_err;                                                                 /* 0xFD80F6: the engine clears it when it shows an error; such a result is not kept */
typedef struct { unsigned k0, k1; int ok; unsigned char a[120], b[120]; } sd_role; static sd_role* g_sd_r;      /* 2048 sets of 4, by content */
typedef int (__fastcall *sd_tab_fn)(unsigned char*); typedef int (__fastcall *sd_xy_fn)(unsigned char*, void*, int*); static sd_tab_fn g_sd_otab; static sd_xy_fn g_sd_oxy; void* g_sd_opos;
static int sd_group(int i) { static const signed char e[14] = { 0,1,6,11,16,21,26,31,36,41,45,49,52,55 }; if (i == 0 || (i >= 2 && i <= 6)) return 0; if (i == 1 || i <= 11) return 1; for (int g = 4; g < 14; g++) if (i <= e[g]) return g - 2; return i <= 59 ? 12 : 13; }
/* one role worked out with the engine's own six position functions, as the loop in 0xAFDCA0 does: without the puck, then with it; 12 zones; 5 spots. Zone and spot are always in range, so no error can be shown */
static void sd_gen(sd_role* r, int role, const unsigned char* t) { static const unsigned F[2][3] = { { 0xB03330, 0xB02A20, 0xB017F0 }, { 0xAFDE30, 0xAFF030, 0xAFFC20 } }; int w = ((int (__fastcall *)(int))VA(0x8E2440))(role) & 0xFFFF, n = 0;
    for (int p = 0; p < 2; p++) for (int z = 0; z < 12; z++) { int k = z <= 3 ? 0 : z <= 7 ? 1 : 2; void* f = VA(F[p][k]); int tac = t[p ? k : 5 - k]; for (int y = 0; y < 5; y++, n++) { int o[2], A[5] = { tac, (int)o, z, y, (int)f }, cx = w, dx = 0, ax;
                __asm__ volatile("pushl 12(%%esi)\n pushl 8(%%esi)\n pushl 4(%%esi)\n pushl (%%esi)\n call *16(%%esi)\n addl $16, %%esp" : "=a"(ax), "+c"(cx), "+d"(dx) : "S"(A) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); (void)ax; r->a[n] = (unsigned char)o[0]; r->b[n] = (unsigned char)o[1]; } } }
static int __fastcall sd_tab(unsigned char* o) { static signed char grp[64]; static int have; static unsigned turn; if (!have) { for (int j = 0; j < 64; j++) grp[j] = (signed char)sd_group(j); have = 1; } g_sd_t[0][0] += 64; if (g_sd_verify) g_sd_otab(o);
    for (int i = 0; i < 64; i++) { const unsigned char* t = o + 0x5CA + grp[i] * 32; int role = *(const unsigned short*)(o + 2 + 2 * i); unsigned k0 = (unsigned)role | (unsigned)t[0] << 16 | (unsigned)t[1] << 24, k1 = t[2] | (unsigned)t[3] << 8 | (unsigned)t[4] << 16 | (unsigned)t[5] << 24, h = (k0 * 2654435761u) ^ (k1 * 2246822519u);
        sd_role *S = &g_sd_r[((h ^ (h >> 15)) & 2047) * 4], *r = 0; for (int w = 0; w < 4; w++) if (S[w].ok && S[w].k0 == k0 && S[w].k1 == k1) { r = &S[w]; break; }
        if (!r) { r = 0; for (int w = 0; w < 4 && !r; w++) if (!S[w].ok) r = &S[w]; if (!r) r = &S[turn++ & 3]; g_sd_t[0][1]++; r->ok = 0; sd_gen(r, role, t); r->k0 = k0; r->k1 = k1; r->ok = 1; }
        unsigned char *a = o + 0x778 + 120 * i, *b = o + 0x2578 + 120 * i; if (g_sd_verify) { if ((memcmp(r->a, a, 120) || memcmp(r->b, b, 120)) && g_sd_bad++ < 40) logf_("SPEED VERIFY MISMATCH days positions: slot %d role %x", i, role); } else { memcpy(a, r->a, 120); memcpy(b, r->b, 120); } }
    return 0; }
/* 0xB04860: rink coordinates of the 7680 table entries. Each depends on one byte and the rink's six numbers: 256 values each, then only looked up */
static SD_NOFP int sd_mulsh(int a, int b, int sh) { int h = (int)(((long long)a * b) >> 32) >> sh; return h + (int)((unsigned)h >> 31); }
static SD_NOFP int sd_clamp(int v, int a, int b) { if (a > b) { int t = a; a = b; b = t; } return v < a ? a : v > b ? b : v; }
static SD_NOFP int __fastcall sd_xy(unsigned char* o, void* edx, int* rink) { static int key[6], have, fx[256], fy[256]; const int* q = (const int*)((unsigned char*)rink + 0x10); g_sd_t[1][0]++;
    if (!have || key[0] != q[0] || key[1] != q[1] || key[2] != q[2] || key[3] != q[3] || key[4] != q[4] || key[5] != q[5]) { g_sd_t[1][1]++; have = 1; for (int i = 0; i < 6; i++) key[i] = q[i];
        for (int b = 0; b < 256; b++) { fx[b] = sd_clamp((int)((unsigned)sd_mulsh((int)((unsigned)(b - 0x66) * ((unsigned)q[5] - (unsigned)q[4]) * 10u), 0x7FE007FF, 10) + (unsigned)q[0]), q[4], q[5]); fy[b] = sd_clamp((int)((unsigned)sd_mulsh((int)((unsigned)(b - 0x34) * ((unsigned)q[3] - (unsigned)q[2]) * 10u), 0x7CD49A17, 9) + (unsigned)q[1]), q[2], q[3]); } }
    if (g_sd_verify) { int r = g_sd_oxy(o, edx, rink); const int *p = (const int*)(o + 0x4378), *s = (const int*)(o + 0x13378); for (int i = 0; i < 7680; i++) { int x = fx[o[0x778 + i]], y = fy[o[0x2578 + i]]; if (p[2 * i] != x || p[2 * i + 1] != y || s[2 * i] != 0x801 - x || s[2 * i + 1] != 0x419 - y) { if (g_sd_bad++ < 40) logf_("SPEED VERIFY MISMATCH days coordinates: %d", i); break; } } return r; }
    int *p = (int*)(o + 0x4378), *s = (int*)(o + 0x13378); const unsigned char *a = o + 0x778, *b = o + 0x2578; for (int i = 0; i < 7680; i++) { int x = fx[a[i]], y = fy[b[i]]; p[2 * i] = x; p[2 * i + 1] = y; s[2 * i] = 0x801 - x; s[2 * i + 1] = 0x419 - y; } return 1; }
/* 0x8E27B0: role word (CX), slot (DL), with the puck, zone and spot, result, tactic settings; the caller cleans the stack */
static struct { unsigned key, val; int ok; } g_sd_p[65536];
static int sd_opos(int cx, int dx, int* A) { int r; __asm__ volatile("pushl 12(%%esi)\n pushl 8(%%esi)\n pushl 4(%%esi)\n pushl (%%esi)\n call *_g_sd_opos\n addl $16, %%esp" : "=a"(r), "+c"(cx), "+d"(dx) : "S"(A) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); return r; }
int __cdecl sd_pos(int cx, int dx, int a1, int a2, unsigned* out, unsigned char* tac) { int A[4] = { a1, a2, (int)out, (int)tac }; unsigned flag = a1 & 255, zone = a2 & 0xFFFF, y = (unsigned)a2 >> 16; g_sd_t[2][0]++; if (flag > 1 || zone > 11 || y > 4 || (dx & 255) > 63) return sd_opos(cx, dx, A);
    unsigned t = tac[flag ? (zone <= 3 ? 0x12 : zone <= 7 ? 0x13 : 0x14) : (zone <= 3 ? 0x17 : zone <= 7 ? 0x16 : 0x15)], key = (unsigned)(cx & 0xFFFF) << 16 | t << 8 | flag << 7 | zone << 3 | y, h = key * 2654435761u >> 16; int hit = g_sd_p[h].ok && g_sd_p[h].key == key;
    if (hit && !g_sd_verify) { *out = g_sd_p[h].val; return 1; }
    g_sd_t[2][1]++; unsigned char was = *g_sd_err; *g_sd_err = 1; int r = sd_opos(cx, dx, A); if (!*g_sd_err) return r; *g_sd_err = was; if (hit && g_sd_p[h].val != *out && g_sd_bad++ < 40) logf_("SPEED VERIFY MISMATCH days position: %08x", key); g_sd_p[h].key = key; g_sd_p[h].val = *out; g_sd_p[h].ok = 1; return r; }
__attribute__((naked)) static void sd_pos_stub(void) { __asm__ volatile("pushl 16(%%esp)\n pushl 16(%%esp)\n pushl 16(%%esp)\n pushl 16(%%esp)\n pushl %%edx\n pushl %%ecx\n call _sd_pos\n addl $24, %%esp\n ret\n" :::); }
/* ---- one line per day: how much was asked; with [research] profile=1 also where this day's samples fell (exe, 256-byte pieces) ---- */
static void sd_daily(void) { static DWORD t0; static unsigned* old; static unsigned oldt; DWORD t = GetTickCount(); if (!g_sd_log) return; unsigned char* cm = *g_sd_cm; int* L = cm ? *(int**)(cm + 0x44) : 0; int live = g_sd_tm ? SD_I(g_sd_tm, 8) : 0;
    if (t0) logf_("speed days: until day %d: %lu ms | offers %d in %d places, %u questions, %u found, %u new, %u rebuilt, %u checked | pending contracts %d, %u searches, %u added, %u removed, %u rebuilt, %u checked, %.1f M steps walked | role slots %u (%u worked out), rink %u (%u), positions %u (%u) | differences %u%s%s", *(unsigned short*)VA(0xFDA046), (unsigned long)(t - t0), live, g_sd_n, g_sd_q, g_sd_hit, g_sd_newo, g_sd_reb, g_sd_audit, L ? L[0] : 0, g_sd_w, g_sd_cadd, g_sd_cdel, g_sd_creb, g_sd_caud, (double)g_sd_steps / 1e6, g_sd_t[0][0], g_sd_t[0][1], g_sd_t[1][0], g_sd_t[1][1], g_sd_t[2][0], g_sd_t[2][1], g_sd_bad, g_sd_off ? ", OFFERS OFF" : "", g_sd_coff ? ", CONTRACTS OFF" : "");
    if (t0 && g_sd_whon > 20) { char b[640]; int l = 0; for (int k = 0; k < 24; k++) { int x = 0; for (int i = 1; i < 256; i++) if (g_sd_who[i].n > g_sd_who[x].n) x = i; if (!g_sd_who[x].n) break; l += snprintf(b + l, sizeof b - l, " %x:%u%%", g_sd_who[x].at, 100 * g_sd_who[x].n / g_sd_whon); g_sd_who[x].n = 0; } logf_("speed days asked from (return address, share of %u stacks, inclusive):%s", g_sd_whon, b); } memset(g_sd_who, 0, sizeof g_sd_who); g_sd_whon = 0;
    if (g_pf_on) { const unsigned m = PF_N / 16; if (!old) old = calloc(m, 4); else if (g_pf_total > oldt) { char b[640]; int l = 0; static unsigned cur[PF_N / 16]; unsigned tot = g_pf_total - oldt;
                for (unsigned i = 0; i < m; i++) { unsigned s = 0; for (int j = 0; j < 16; j++) s += g_pf_exe[i * 16 + j]; cur[i] = s - old[i]; old[i] = s; }
                for (int k = 0; k < 16; k++) { unsigned x = 0; for (unsigned i = 1; i < m; i++) if (cur[i] > cur[x]) x = i; if (!cur[x]) break; l += snprintf(b + l, sizeof b - l, " %x:%.1f%%", PF_BASE + x * 256, 100.0 * cur[x] / tot); cur[x] = 0; }
                b[l < 639 ? l : 639] = 0; if (l) logf_("speed days profile: %u samples, %lu ms:%s", tot, (unsigned long)(t - t0), b); } oldt = g_pf_total; }
    t0 = t; g_sd_q = g_sd_hit = g_sd_newo = g_sd_reb = g_sd_audit = g_sd_w = g_sd_cadd = g_sd_cdel = g_sd_creb = g_sd_caud = 0; memset(g_sd_t, 0, sizeof g_sd_t); g_sd_steps = 0; }
static void speed_days_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "days", 1, g_ini)) { logf_("speed days: off"); return; }
    g_sd_verify = GetPrivateProfileIntA("speed", "verify", 0, g_ini) != 0; g_sd_log = GetPrivateProfileIntA("speed", "days_log", 1, g_ini) != 0;
    g_sd_db = (unsigned char**)VA(0xF815B0); g_sd_cm = (unsigned char**)VA(0xFA252C); g_sd_vt = VA(0xEEB58C); g_sd_o1hit = VA(0x7AA146); int a = 0, b = 0, c = 0;
    static const unsigned char s1[5] = { 0x51,0x8B,0x44,0x24,0x08 }, h1[8] = { 0x8B,0x0E,0x85,0xC9,0x0F,0x84,0x97,0x00 }, sc[5] = { 0x56,0x8B,0x74,0x24,0x08 }, p1[5] = { 0x53,0x56,0x8B,0xF1,0x57 }; unsigned char s2[9] = { 0x51,0x56,0x57,0x8B,0x3D };
    /* the order matters: the search is taken over only when both places that announce new offers are hooked */
    if (!memcmp(VA(0x7AA0E0), s1, 5) && !memcmp(VA(0x7AA146), h1, 8) && !memcmp(VA(0x53F6E0), sc, 5) && patch_call((unsigned char*)g_exe_base, 0x39C46E, 0x39C910, (void*)sd_load, "speed: offers loaded (0x79C46E)")
        && (g_sd_cp = detour(0x13F6E0, sc, 5, (void*)sd_copy_stub, "speed: offer copied (0x53F6E0)"))) { g_sd_o1 = detour(0x3AA0E0, s1, 5, (void*)sd_find_stub, "speed: offers of a person (0x7AA0E0)"); a = g_sd_o1 != 0; }
    memcpy(s2 + 5, &g_sd_cm, 4); g_sd_p2 = (sd_p2_fn)detour(0x2B63E0, s2, 9, (void*)sd_pend2, "speed: accepted contract of a person (0x6B63E0)"); b = g_sd_p2 != 0;
    g_sd_p1 = (sd_p1_fn)detour(0x2B6390, p1, 5, (void*)sd_pend1, "speed: pending contract (0x6B6390)"); c = g_sd_p1 != 0; g_sd_on = a + b + c;
    static const unsigned char q1[5] = { 0x53,0x56,0x57,0x8B,0xF9 }, q2[5] = { 0x53,0x55,0x8B,0xD9,0x56 }, q4[7] = { 0x53,0x8B,0xD9,0x56,0x8B,0x73,0x04 }, w1[5] = { 0x83,0xEC,0x1C,0x53,0x55 }, w2[7] = { 0x83,0xEC,0x2C,0x8B,0x44,0x24,0x30 }, w3[5] = { 0x83,0xEC,0x10,0x53,0x56 };
    if (b && c) { g_sd_oadd = detour(0x875D30, q1, 5, (void*)sd_add_stub, "speed: list add (0xC75D30)"); g_sd_orem = detour(0x875E10, q2, 5, (void*)sd_rem_stub, "speed: list remove (0xC75E10)"); g_sd_oremn = detour(0x875EF0, sc, 5, (void*)sd_remn_stub, "speed: list remove node (0xC75EF0)"); g_sd_oclr = detour(0x875C90, q4, 7, (void*)sd_clr_stub, "speed: list free (0xC75C90)"); g_sd_oclr2 = detour(0x875CD0, q4, 7, (void*)sd_clr2_stub, "speed: list clear (0xC75CD0)");
        g_sd_cidx = g_sd_oadd && g_sd_orem && g_sd_oremn && g_sd_oclr && g_sd_oclr2; }
    if (GetPrivateProfileIntA("speed", "days_pos", 1, g_ini)) { g_sd_err = VA(0xFD80F6); g_sd_r = calloc(8192, sizeof *g_sd_r); if (g_sd_r) { g_sd_otab = (sd_tab_fn)detour(0x6FDCA0, w1, 5, (void*)sd_tab, "speed: role position tables (0xAFDCA0)"); g_sd_oxy = (sd_xy_fn)detour(0x704860, w2, 7, (void*)sd_xy, "speed: rink coordinates (0xB04860)"); g_sd_opos = detour(0x4E27B0, w3, 5, (void*)sd_pos_stub, "speed: one position (0x8E27B0)"); g_sd_pos = !!g_sd_otab + !!g_sd_oxy + !!g_sd_opos; } }
    logf_("speed days: offers %d, accepted contracts %d, pending contracts %d, list index %d, positions %d/3%s", a, b, c, g_sd_cidx, g_sd_pos, g_sd_verify ? ", VERIFY on (slow)" : ""); }

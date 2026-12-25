/* Sim speed, part "walk": the target search 0x775DC0 of every club that is not a college (NHL, AHL, Europe, juniors ...).
   log150: 247,000 such searches in one season, 6.7 ms each = 27 of 70 minutes, the largest cost of all. Each walks up to 16,000 people of one position. speed_hot.inc throws out
   those who fail the first cheap tests; about a third still went through the engine's long list of tests (0x776AA5..0x7777B0) and nearly all of them failed there.
   Here those of the engine's tests that depend only on facts that cannot change during the walk (age, nationality, position, rights, contract date, the club, the kind of need) are
   made in the walk itself. Whoever fails one of them would fail in the engine too: the engine's code up to that point only reads, draws no random number, and the order of
   the tests does not matter, because each of them only says "no". Two exceptions, handled as in speed_hot.inc: people with a right that has run out go to the engine (it marks
   the right), and nothing behind the first call with a side effect (0x7B85F0 at 0x7777C2, 0x7BC9B0 at 0x776F8E, 0x6BA4D0 at 0x7774D7) is used.
   Whoever passes goes to the engine's untouched code, from the start: order, random numbers and choice stay the same. Staff searches, college clubs and clubs led by a human: as before.
   "Counts as a foreigner" (0x4BFE20) depends on the club and on the person's nations; asked once per nation pair and walk, then remembered for that walk.
   ini [speed] walk=1, verify=0 (1: the engine walks everybody; at 0x77783A, behind all these tests, everybody who got through although this part would have thrown him out is logged). */
#define SX_NF 1024
#define SX_NB 256
typedef struct { const unsigned char *f, *club, *need, *c30, *c28; int k, n, chl, ja, na, f29, f59, f73, team, r78, r25, lvl, rep, cmax, n21, plain; } sx_ctx;
static struct { const void *n1, *n2; unsigned ep; unsigned char c, v; } g_sx_f[SX_NF]; static struct { unsigned key, ep; int v; } g_sx_b[SX_NB];
static unsigned g_sx_ep = 1; static const void *g_sx_kf, *g_sx_kc; static int g_sx_ki, g_sx_on; static unsigned g_sx_n[32], g_sx_walked, g_sx_passed, g_sx_seen, g_sx_bad, g_sx_asked;
static void *g_sx_foreign, *g_sx_older, *g_sx_y16; SH_USED void* g_sx_back; typedef unsigned char (__fastcall *sx_term_fn)(const void*); static sx_term_fn g_sx_term;
static unsigned char** g_sx_cm; static int *g_sx_right_nhl, *g_sx_right_jr, *g_sx_jr1, *g_sx_jr2, *g_sx_jr3, *g_sx_nat1, *g_sx_nat2; static int (__cdecl *g_sx_prev)(const int*, int, int, const unsigned char*, const unsigned char*, unsigned char*);
/* the engine's functions with ECX, EDX and two stack arguments that the caller removes */
static int sx_ask(void* fn, const void* cx, const void* dx, int a, int b) { int A[3] = { a, b, (int)fn }, r, c = (int)cx, d = (int)dx;
    __asm__ volatile("pushl 4(%%esi)\n\t pushl (%%esi)\n\t call *8(%%esi)\n\t addl $8,%%esp" : "=a"(r), "+c"(c), "+d"(d) : "S"(A) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); g_sx_asked++; return r & 255; }
static int sx_fits(const unsigned char* f) { return f[0x1C] == 0xB && !f[0x1F] && !f[0x57]; }
static void sx_make(sx_ctx* x, const unsigned char* f, const unsigned char* need, const unsigned char* club, int i) {
    if (i == 0 || i < g_sx_ki || f != g_sx_kf || club != g_sx_kc) { g_sx_ep++; g_sx_kf = f; g_sx_kc = club; } g_sx_ki = i;
    x->f = f; x->club = club; x->need = need; x->c30 = SH_P(club, 0x30); x->c28 = SH_P(club, 0x28); x->k = need[0x23] & 0x1E; x->n21 = (signed char)need[0x21];
    x->n = f[0x13] != 0; x->chl = f[0x1D] != 0; x->ja = f[0x2B] != 0; x->na = f[0x26] != 0; x->f29 = f[0x29] != 0; x->f59 = f[0x59] != 0; x->f73 = f[0x73] != 0; x->team = f[0x78]; x->lvl = club[0x257]; x->rep = SH_S(club, 0x240);
    x->cmax = x->c30 ? (signed char)x->c30[0x43] : 0; x->plain = sn_plain(); int k = x->k, st = x->c28 ? SH_I(x->c28, 8) : 0;
    int r7 = k != 2 && k != 4 && x->c30 && x->c28 && f[0x68], r8 = x->c30 && !SH_I(f, 0xB0) && (f[0xB8] || (k != 2 && !(k == 4 && x->c28 && (st == *g_sx_nat1 || st == *g_sx_nat2)))); x->r78 = r7 || r8;   /* 0x776E23, 0x776E58 */
    const unsigned char* cn = x->c30 ? SH_P(x->c30, 0x14) : 0; x->r25 = x->c30 && !SH_I(f, 0xB0) && cn && cn[0x77] && !x->na; }                                                                            /* 0x77754C */
/* a person who does not count as home-grown for this club: 0x4BFE20. It reads his two nations, the goalie rating (is it 20?) and two bytes at +0x80 */
static int ix_for(const unsigned char* club, const unsigned char* p);   /* speed_index.inc: known from an earlier search? */
static int sx_for(const sx_ctx* x, const unsigned char* p, const unsigned char* d) { int kn = ix_for(x->club, p); if (kn >= 0) return kn; const void *n1 = SH_P(p, 0x1C), *n2 = SH_P(p, 0x20); int c = d[0x1F] >= 0x14 && d[0x1F] < 0x80; if (p[0x80] == 2 || p[0x80] == 3) c |= 2 + 2 * (p[0x81] < 3 ? p[0x81] : 3) + 8;
    unsigned h = (((unsigned)n1 * 2654435761u) ^ ((unsigned)n2 * 2246822519u) ^ (unsigned)c * 0x9E3779B9u) >> 22; if (g_sx_f[h].ep == g_sx_ep && g_sx_f[h].n1 == n1 && g_sx_f[h].n2 == n2 && g_sx_f[h].c == c) return g_sx_f[h].v;
    int v = sx_ask(g_sx_foreign, p, x->club, 1, 0) != 0; g_sx_f[h].n1 = n1; g_sx_f[h].n2 = n2; g_sx_f[h].c = (unsigned char)c; g_sx_f[h].v = (unsigned char)v; g_sx_f[h].ep = g_sx_ep; return v; }
/* over the age limit of the club's league: 0x4BFB00. It reads his year of birth and his age */
static int sx_old(const sx_ctx* x, const unsigned char* p, int age, int mode, int limit) { unsigned by = *(const unsigned short*)(p + 0x52), key = by << 16 | (unsigned)(age & 255) << 8 | (unsigned)(limit & 127) << 1 | (unsigned)mode, h = (key * 2654435761u) >> 24;
    if (g_sx_b[h].ep == g_sx_ep && g_sx_b[h].key == key) return g_sx_b[h].v; int v = sx_ask(g_sx_older, p, x->club, mode, limit) != 0; g_sx_b[h].ep = g_sx_ep; g_sx_b[h].key = key; g_sx_b[h].v = v; return v; }
/* the club that holds a right on him: 0x743730. Only used when none of his rights has run out */
static const unsigned char* sx_right(const unsigned char* p, int lim, int kind, int jr) { int r = SH_I(p, 0x3C); if (r < 0 || SH_I(p, 8) >= lim) return 0; unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); if (r >= (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt) || !rt[r]) return 0;
    const unsigned char* e = rt[r] + 8; for (int j = rt[r][4]; j > 0; j--, e += 16) { int c = SH_I(e, 4), t = SH_I(e, 0); if (c <= -1) continue; if (t == kind || (jr && (t == *g_sx_jr1 || t == *g_sx_jr2 || t == *g_sx_jr3))) { unsigned n; unsigned char** v = sh_vec(0x38, &n); return (unsigned)c < n ? v[c] : 0; } } return 0; }
static const unsigned char* sx_contract(const unsigned char* p, const unsigned char* fl, int lim) { int id = SH_I(p, 8); if (id >= lim) return 0; int c = SH_I(fl, id * 0x34); return c < 0 ? 0 : SH_P(*g_sx_cm, 4) + c * 0xFC; }
static int sx_na(const unsigned char* p) { const unsigned char* n = SH_P(p, 0x1C); return n && (SH_I(n, 0xC) == 0xD8 || SH_I(n, 0xC) == 0x2E); }
/* his age as the engine has it (0x4C0B60) */
static int sx_age(const sx_ctx* x, const unsigned char* p) { if (!x->plain) return (signed char)g_sn_age(p); unsigned by = *(const unsigned short*)(p + 0x52), bd = *(const unsigned short*)(p + 0x50); if (by == 0x76C && bd == 0x1F) return 0; int a = (signed char)((unsigned char)g_sh_today[1] - (unsigned char)by); return (short)bd > (short)g_sh_today[0] ? (signed char)(a - 1) : a; }
/* 0 = the engine decides; else the number of the test he fails. d = his player data (never 0 here) */
static int sx_out(const sx_ctx* x, const unsigned char* p, const unsigned char* d, const unsigned char* fl, int lim) { int a = sx_age(x, p), k = x->k, F = -1, id = SH_I(p, 8);
#define SX_F (F < 0 ? (F = sx_for(x, p, d)) : F)
    if (a < 14 && !(a == 13 && id < lim && sx_na(p) && fl[id * 0x34 + 0x17])) return 1;                                         /* 0x776A5C */
    int nhlk = x->n && k == 0xA; if (p[0x77] != 0xB && !(nhlk && p[0x77] == 0xC)) return 2;                                      /* 0x776CC5, 0x777261 */
    if (x->n) { if (nhlk) { if (a > (x->n21 <= 0x22 ? 0x19 : 0x16)) return 3; }                                                /* 0x776F01 */
        else { if (a < 0x11) return 4; if ((k == 6 || k == 8) && a < 0x14 && sx_na(p)) return 5; if (k == 8 && a > 0x1B && sx_na(p)) return 6; }      /* 0x7770B6, 0x77718C, 0x7771B4 */
        if (k == 0xA || k == 8 || k == 2 || k == 4 || k == 6) { const unsigned char* r = sx_right(p, lim, *g_sx_right_nhl, 0); if (r && r != x->club && (k == 0xA || k == 8 || r != SH_P(p, 0x34))) return 7; } }   /* 0x776EF5, 0x7770A2, 0x77771B */
    else { if ((k == 0xA || k == 0xC) && (a > 0x14 || (!x->na && SX_F))) return 8;                                               /* 0x7770FD, 0x777165 */
        if (a < 0x14 && x->na && x->c30 && !x->cmax) return 9;                                                                  /* 0x77713F */
        if (x->na && x->lvl == 1 && !x->chl && a < 0x15) return 10;                                                             /* 0x7774AC */
        if (((!x->chl && a < 0x15) || k == 8) && SX_F) return 11; }                                                             /* 0x7771EF, 0x776D43 */
    if (x->r78 && SX_F) return 12;
    if (x->f73 && ((unsigned char)(a - 0x14) > 5 || sx_contract(p, fl, lim) || SX_F)) return 13;                                /* 0x776D58 */
    if (x->chl) { if ((k != 0xA || x->n21 > 0x1B) && !sx_old(x, p, a, 0, 0x10)) return 14;                                       /* 0x776DF8 */
        if (SX_F && sx_right(p, lim, *g_sx_right_jr, 1) != x->club) return 15; }                                              /* 0x7770D3 */
    if (nhlk) return 0;
    if (x->lvl != 3 && SH_S(d, 0xC) < 0xA && SH_S(d, 0xE) < 0xA) return 16;                                                    /* 0x777443 */
    if (x->lvl == 1 && x->rep > 0x7D0 && x->c30 && !x->cmax && a < 0x12 && k != 0xA && k != 0xC && SH_S(d, 0x14) < 0x7D0) return 17;   /* 0x7773DA */
    if (x->cmax > 0 && sx_old(x, p, a, 0, -1)) return 18;                                                                      /* 0x7773A7 */
    if (x->f29 && k != 0xA) { const unsigned char* c = sx_contract(p, fl, lim); if (c && (signed char)g_sx_term(c) < 9) return 19; }   /* 0x7772D3 */
    if (x->chl || x->ja) return 0;
    if (x->cmax > 0 && sx_old(x, p, a, 1, -1)) return 20;                                                                      /* 0x7774EC */
    if (x->r25 && SX_F) return 21;
    if (x->na && x->f59 && sx_ask(g_sx_y16, p, x->club, 0x10, 0)) return 22;                                                    /* 0x77753C */
    if (x->na && (k == 2 || k == 4 || k == 6)) { int t = x->team; if (t == 1 && a < 0x19) return 23; if (!x->f29 && ((t == 2 && a > 0x22 && (a >= 0x24 || k != 2)) || ((t == 3 || t == 4) && a > 0x20 && (a >= 0x22 || k != 2)))) return 24; }   /* 0x7775D6 */
    return 0; }
/* the walk of speed_hot.inc (players) with these tests */
static int __cdecl sx_scan(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) { if (!sx_fits(f)) return g_sx_prev(list, i, n, need, club, f);
    unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt); unsigned char* fl = *g_sh_flag; const unsigned char* self = SH_P(f, 0x284); sx_ctx x; sx_make(&x, f, need, club, i);
    int lo = SH_I(f, 0xD0), hi = SH_I(f, 0xD4), lof = x.lvl == 3 ? 0 : (x.k == 0xA || x.k == 0xC) ? 0xE : 0xC; unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); int rn = (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt), lim = (int)cnt - 0x947; unsigned day = g_sh_today[0], year = g_sh_today[1];
    for (; i < n; i++) { unsigned id; g_sx_walked++;
        if (i + 24 < n) { id = (unsigned)list[3 * (i + 24)]; if (id < cnt) SH_PF(v + id); }
        if (i + 16 < n) { id = (unsigned)list[3 * (i + 16)]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x40); SH_PF(q + 0x77); SH_PF(fl + id * 0x34 + 0x16); } }
        if (i + 8 < n) { id = (unsigned)list[3 * (i + 8)]; if (id < cnt) { unsigned char* q = v[id]; if (q) { q = SH_P(q, 0x24); SH_PF(q + 0xC); SH_PF(q + 0x14); int r = SH_I(v[id], 0x3C); if (r >= 0 && r < rn) SH_PF(rt + r); } } }
        if (i + 4 < n) { id = (unsigned)list[3 * (i + 4)]; if (id < cnt && v[id]) { int r = SH_I(v[id], 0x3C); if (r >= 0 && r < rn) SH_PF(rt[r] + 4); } }
        id = (unsigned)list[3 * i]; unsigned char* p = id < cnt ? v[id] : 0;
        if (p == self) continue;
        if (!p) goto out;
        if ((p[0x40] & 0x20) || fl[SH_I(p, 8) * 0x34 + 0x16] || p[0x77] == 5 || p[0x77] == 0x10 || p[0x76] == 0x10 || p[0x76] == 5) continue;
        unsigned char* d = SH_P(p, 0x24); int r = SH_I(p, 0x3C); if (r >= 0 && r < rn && SH_I(p, 8) < lim && sh_rights(rt[r], day, year)) goto out;      /* a right that has run out: the engine marks it */
        if (!d || (lof && SH_S(d, lof) < lo) || SH_S(d, 0x14) > hi) continue;
        int t = sx_out(&x, p, d, fl, lim); if (!t) goto out; g_sx_n[t]++; }
    g_sx_ki = i; return n;
out: g_sx_passed++; g_sx_ki = i; return i; }
/* verify: 0x77783A, everybody who got through all the engine's tests above */
static void ix_check(unsigned char* f);   /* speed_index.inc */
SH_USED void __cdecl sx_seen(unsigned char* f) { if (!sx_fits(f)) return; ix_check(f); const unsigned char *p = SH_P(f, 0x84), *d = SH_P(p, 0x24); if (!d) return; unsigned cnt; sh_vec(0x44, &cnt); sx_ctx x; sx_make(&x, f, SH_P(f, 0x27C), SH_P(f, 0x280), SH_I(f, 0x5C)); g_sx_seen++;
    int t = sx_out(&x, p, d, *g_sh_flag, (int)cnt - 0x947); if (t) { g_sx_bad++; sh_note("walk", SH_I(p, 8), t); } }
__attribute__((naked)) static void sx_v_stub(void) { __asm__ volatile("pushl %esp\n\t call _sx_seen\n\t addl $4,%esp\n\t movl 0x60(%esp),%eax\n\t testb %al,%al\n\t jmp *_g_sx_back"); }   /* 0x77783A: mov eax,[esp+0x60]; test al,al */
/* one line per game day (from speed_needs.inc's day line) */
static void ix_daily(void);
static void sx_daily(void) { if (!g_sx_on) return; ix_daily(); char b[400]; int l = 0; for (int i = 1; i < 25 && l < 370; i++) if (g_sx_n[i]) l += snprintf(b + l, sizeof b - l, " %d:%u", i, g_sx_n[i]); b[l < 399 ? l : 399] = 0;
    logf_("speed walk: %u people walked, %u to the engine, asked %u | thrown out by test%s | checked %u, differences %u", g_sx_walked, g_sx_passed, g_sx_asked, l ? b : " -", g_sx_seen, g_sx_bad); memset(g_sx_n, 0, sizeof g_sx_n); g_sx_walked = g_sx_passed = g_sx_asked = g_sx_seen = 0; }
static void speed_walk_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "walk", 1, g_ini)) { logf_("speed walk: off"); return; }
    if (!g_sh_a_in || !g_sn_on) { logf_("speed walk: off (needs hot_scan and needs)"); return; }
    g_sx_foreign = VA(0x4BFE20); g_sx_older = VA(0x4BFB00); g_sx_y16 = VA(0x4BFC10); g_sx_term = (sx_term_fn)VA(0x98D320); g_sx_cm = (unsigned char**)VA(0xFA252C); g_sx_right_nhl = (int*)VA(0xF7FA1C); g_sx_right_jr = (int*)VA(0xF8148C); g_sx_jr1 = (int*)VA(0xF81028); g_sx_jr2 = (int*)VA(0xF80FD0); g_sx_jr3 = (int*)VA(0xF810D0); g_sx_nat1 = (int*)VA(0xF7FA2C); g_sx_nat2 = (int*)VA(0xF7FA00);
    /* the tests must be where they were read */
    static const struct { unsigned va; unsigned char n, b[8]; } S[] = { { 0x776CCC, 4, { 0x3C,0x0B,0x74,0x0F } }, { 0x776D6B, 8, { 0x8A,0x44,0x24,0x1E,0x2C,0x14,0x3C,0x05 } }, { 0x776F01, 6, { 0x80,0x7E,0x21,0x22,0x7E,0x12 } }, { 0x776F0B, 3, { 0x80,0xFA,0x16 } }, { 0x776F1D, 2, { 0x3C,0x19 } }, { 0x7770B6, 3, { 0x80,0xFA,0x11 } }, { 0x7770FD, 3, { 0x80,0xFA,0x14 } }, { 0x777106, 3, { 0x80,0xFA,0x14 } }, { 0x7771B4, 3, { 0x80,0xFA,0x1B } }, { 0x7771EF, 5, { 0x80,0x7C,0x24,0x1E,0x15 } }, { 0x77725F, 2, { 0x3C,0x0B } }, { 0x7772D8, 2, { 0x3C,0x09 } }, { 0x7774AC, 5, { 0x80,0x7C,0x24,0x1E,0x15 } }, { 0x7775DF, 5, { 0x80,0x7C,0x24,0x1E,0x19 } }, { 0x7775F5, 3, { 0x80,0xF9,0x22 } }, { 0x777621, 3, { 0x80,0xF9,0x20 } }, { 0x77783A, 6, { 0x8B,0x44,0x24,0x60,0x84,0xC0 } }, { 0x4BFE20, 5, { 0x83,0xEC,0x18,0x53,0x55 } }, { 0x4BFB00, 6, { 0x83,0xEC,0x10,0x53,0x56,0x57 } }, { 0x4BFC10, 5, { 0x51,0x56,0x8B,0xF1,0x85 } }, { 0x98D320, 3, { 0x83,0xEC,0x08 } }, { 0x743730, 5, { 0x51,0x8B,0x44,0x24,0x08 } } };
    int bad = 0; for (unsigned i = 0; i < sizeof S / sizeof S[0]; i++) if (memcmp(VA(S[i].va), S[i].b, S[i].n)) bad = (int)S[i].va; if (bad) { logf_("speed walk: off, bytes differ at 0x%X", bad); return; }
    if (g_sh_verify) { unsigned char* t = VA(0x77783A); g_sx_back = t + 6; g_sx_on = sh_jmp(t, (void*)sx_v_stub, 6); } else { g_sx_prev = g_sh_scan_fn; g_sh_scan_fn = sx_scan; g_sx_on = 1; }
    logf_("speed walk: %s%s", g_sx_on ? "on" : "off", g_sx_on && g_sh_verify ? ", VERIFY (the engine walks everybody)" : ""); }

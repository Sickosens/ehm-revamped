/* Sim speed, part "eval": the target search 0x775DC0 once more (players, clubs that are no college). log186, 20 Enhanced leagues: 3.4 s of a 28 s day in season, 10 to 20 s of a June or July day.
   speed_walk.inc and speed_index.inc throw out whoever fails a cheap test. 2.4 million people a day still went to the engine in June; 6 of 7 of those were then valued, wait-or-not was worked out,
   and at 0x778AD7 they were dropped because their value (0x779EE0) is below what the club asks for this need, or 10,000 below the best man found so far.
   Here the rest of the engine's way for one person, 0x776AA5..0x778AEA, is followed in C: same tests, same factors, the engine's own functions for the big questions. Only a person who is certain to be dropped there
   is left out. Everybody else goes to the engine's untouched code from the start, and so does whoever is not the plain case (a deal of his is on, a player-coach, a date the engine would correct, a random number that
   cannot be placed for certain ...). So order, random numbers, best man and choice stay the engine's. Clubs led by a human are not touched at all (their searches do not come here, see sx_fits).
   - Two things on the way change the game: a random number decides whether a foreigner is good enough (0x7781A8, 0x77828A), and the first look of a day at a man works out how fit he is, writes it down and may draw
     random numbers (0x4D8FD0, inside the value). For such a man all the engine's tests before that point are made (vq_gate); only if he passes every one are the number and the value worked out here, in the engine's order,
     with the engine's functions, and both are handed on when he goes to the engine after all. For everybody else a net: if a random number was drawn all the same, the generator is set back and the engine does it.
   - Wait for the end of his contract (0x78D900) only changes the value by the factor 1.1: it is asked only when he would fail in one case and not in the other.
   - The answers of "may he sign", of the value and of the wait are handed to the engine when it comes to the same man a moment later.
   ini [speed] eval=1; verify=1: the engine does everybody, and whoever gets past 0x778AEA although he would have been left out is logged (not the men for whom a number is drawn or whose fitness is worked out first: a second time would change the game). */
typedef int (__fastcall *vq_val_fn)(void*, void*, const void*, const void*, const void*, int*, int, int); typedef int (__fastcall *vq_1_fn)(const void*, int); typedef int (__fastcall *vq_2_fn)(void*, void*, const void*, const void*);
static vq_val_fn g_vq_val; static vq_1_fn g_vq_days, g_vq_month, g_vq_pro; static vq_2_fn g_vq_con2, g_vq_near; static void* g_vq_squad; static unsigned *g_vq_ri; static unsigned char** g_vq_fit; static const void *g_vq_p, *g_vq_club, *g_vq_need; static int g_vq_S, g_vq_r, g_vq_best;
static unsigned g_vq_h[24], g_vq_n[24], g_vq_in, g_vq_hand, g_vq_hit, g_vq_rnd, g_vq_bad, g_vq_seen;
static int __fastcall vq_value(void* m, void* edx, const void* club, const void* p, const void* need, int* out, int best, int one) {
    if (g_vq_p == p && g_vq_club == club && g_vq_need == need && g_vq_best == best && one == 1) { g_vq_p = 0; g_vq_hit++; *out = g_vq_S; return g_vq_r; } g_vq_p = 0; return g_vq_val(m, edx, club, p, need, out, best, one); }
typedef char (__fastcall *vq_wait_fn)(void*, void*, const void*, const void*, const void*, const void*, int*); static vq_wait_fn g_vq_wait; static const void *g_vq_wp, *g_vq_wc, *g_vq_wn, *g_vq_wk; static char g_vq_wr; static int g_vq_wo;
static char __fastcall vq_wait(void* m, void* edx, const void* p, const void* need, const void* con, const void* club, int* out) { if (g_vq_wp == p && g_vq_wc == club && g_vq_wn == need && g_vq_wk == con) { g_vq_wp = 0; *out = g_vq_wo; return g_vq_wr; } g_vq_wp = 0; return g_vq_wait(m, edx, p, need, con, club, out); }
static const unsigned char* vq_club(int i) { unsigned n; unsigned char** v = sh_vec(0x38, &n); return i > -1 && (unsigned)i < n ? v[i] : 0; }
/* sx_ask (speed_walk.inc) with the whole answer */
static int vq_long(void* fn, const void* cx, const void* dx, int a, int b) { int A[3] = { a, b, (int)fn }, r, c = (int)cx, d = (int)dx;
    __asm__ volatile("pushl 4(%%esi)\n\t pushl (%%esi)\n\t call *8(%%esi)\n\t addl $8,%%esp" : "=a"(r), "+c"(c), "+d"(d) : "S"(A) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); return r; }
/* the engine's random numbers for this man that were already drawn here (0x7781A8, 0x77828A) */
typedef int (__fastcall *vq_rnd_fn)(int, int); static vq_rnd_fn g_vq_rand; static int g_vq_rv, g_vq_rset; static unsigned g_vq_ex;
static int __fastcall vq_rand(int n, int edx) { if (g_vq_rset == n + 1) { g_vq_rset = 0; return g_vq_rv; } g_vq_rset = 0; return g_vq_rand(n, edx); }
typedef const void* (__fastcall *vq_dadd_fn)(const void*, void*, void*, const int*); typedef int (__fastcall *vq_dlt_fn)(const void*, void*, const void*); typedef const unsigned char* (__fastcall *vq_rts_fn)(void*, void*, const void*, const void*); typedef int (__fastcall *vq_info_fn)(void*, void*, const void*, const void*, int);
/* the engine's other tests on the way (0x7772E0, 0x7774E4..0x777AC0, 0x777D58, 0x777E16..0x7780EE) for a club that is neither of the NHL nor a junior club: 1 = he is dropped. Asked only when the next thing the engine does with him would draw a random number or write something, so that it must be certain that he gets there */
static int vq_gate(const sx_ctx* x, const unsigned char* p, const unsigned char* d, const unsigned char* fl, unsigned char* f, const unsigned char* con, int a, int F, int same) { int k = x->k, id = SH_I(p, 8), n14 = SH_I(x->need, 0x14), rep = SH_S(x->club, 0x240); const unsigned char *club = x->club, *own = SH_P(p, 0x34), *cn = x->c28, *pn = SH_P(p, 0x1C); void *rm = VA(0xFD9F00), *gm = *(void**)VA(0xF8CE58);
    if (k == 0xA && !(SH_I(cn, 0xC) == 0xD8 || SH_I(cn, 0xC) == 0x2E)) { int m = (signed char)g_vq_month(f + 0x40, 0); if ((m < 4 || m > 6) && own && !(((vq_info_fn)VA(0x696B40))(gm, 0, club, own, 0) & 255)) return 1; }
    if (sx_ask(g_sx_older, p, club, 1, -1) || sx_ask(g_sx_older, p, club, 0, -1) || (x->r25 && F)) return 1;
    { int e = fl[id * 0x34 + 0x14]; if (e && a <= e + 1) { const unsigned char* r = ((vq_rts_fn)VA(0x743700))(rm, 0, p, x->c30); if (r && r != club) return 1; } }                                                    /* 0x777970 */
    if (own) { unsigned char o[8]; int n = 0x2D; const void* q = ((vq_dadd_fn)VA(0xC60990))(f + 0x40, 0, o, &n); if ((((vq_dlt_fn)VA(0x4B4630))(p + 0x5F, 0, q) & 255) && con && con[0xFB] != 7 && !SH_I(con, 0xF4)
            && !((int)((vq_rts_fn)VA(0x743890))(rm, 0, club, p) & 255) && !(((vq_info_fn)VA(0x696B40))(gm, 0, club, own, 0) & 255) && !(((vq_1_fn)VA(0x4C5480))(p, 0) & 255)) return 1; }              /* 0x7779B4 */
    if (fl[id * 0x34 + 0x15] && (((vq_2_fn)VA(0x77AFC0))(SH_P(f, 0x14), 0, p, club) & 255)) return 1;                                                                                                /* 0x777AAE */
    if (same) return 0;
    if (n14 > -1 && SH_S(d, 0x14) < 0x6D6 && SH_S(d, 0x10) < 0xBB8 && !f[0x58]) return 1;                                                                                                            /* 0x777E32 */
    const unsigned char* on = own ? SH_P(own, 0x28) : 0; signed char cr = (signed char)cn[0x75];
    if (cr == 1 && on && !(SH_I(on, 0xC) == 0xD8 || SH_I(on, 0xC) == 0x2E) && (signed char)on[0x75] > cr && SH_S(d, 0x12) < 0xBB8) return 1;                                                           /* 0x777E90 */
    if (SH_S(d, 0x14) < 0xBB8 && pn && (signed char)pn[0x75] > 2) return 1;                                                                                                                          /* 0x777F39 */
    if (pn && SH_I(cn, 8) != *g_sx_nat1 && SH_I(cn, 8) != *(int*)VA(0xF7FA14) && SH_I(cn, 8) != *g_sx_nat2 && !f[0x72] && pn[0x6F] != cn[0x6F]) {                                                       /* 0x777F84 */
        if ((rep < 0x9C4 || cn[0x6F] == 6) && x->lvl != 1) return 1;
        if ((!own || (on && on[0x6E] != cn[0x6E])) && rep < 0xDAC && (signed char)cn[0x76] <= 5) return 1; }
    return 0; }
static int vq_nhl(const unsigned char* c) { const unsigned char* k = c ? SH_P(c, 0x30) : 0; return k && SH_I(k, 0xC) == 0x2AF8; }      /* 0x9ED270 */
static int vq_mul(int s, double k) { return (int)((double)s * k); }
/* the value against the need: 0x778777..0x778AEA. 1 = dropped, 0 = the engine */
static int vq_low(const sx_ctx* x, const unsigned char* f, int S, int n14) { int mn = SH_I(f, 0x2C), k = x->k;
    if ((x->f59 || x->ja) && S > 0 && n14 == -1 && S < mn) { if (SH_I(f, 0x9C) != 0xC350) return 0; S = vq_mul(S, 1.25); if (S < mn && k <= 6 && (signed char)sx_ask(g_vq_squad, x->club, 0, 0, 0) < 0xF) S = vq_mul(S, 1.25); }
    if (n14 == -1 && !SH_P(f, 0xA8) && (k == 2 || k == 4 || k == 6 || k == 8 || *(const unsigned short*)(x->need + 2) == 1) && S < mn) { if (k == 8 ? (double)S > (double)mn * .5 : (double)S > (double)mn * .7 && f[0xD8]) return 0; }
    if (n14 == -1 && !SH_P(f, 0xA8) && k == 0xA && S < mn && (double)S > (double)mn * .35) return 0;                             /* 0x77895E */
    return S < mn || S < SH_I(f, 0x64) - 10000; }
#define VQ_HAND(i) return -(i)
/* can 0x78D900 say yes at all? Without what it asks about the man's standing (0x6B4460), which can only turn a yes into a no: a contract, how long it still runs (0x98D320), and money against money */
static int vq_may_wait(const sx_ctx* x, const unsigned char* own, const unsigned char* need, const unsigned char* con) { if (!con) return 0; int t = (signed char)g_sx_term(con), same = own && SH_P(own, 0x30) == x->c30; if (t < 0 || t > 6) return 1; if (same) return 0; if (t > 4) return 1;
    return (double)SH_I(need, 4) * (t == 0 ? .35 : t < 3 ? .5 : .6) > (double)SH_I(need, 0xC); }
static int vq_out(const sx_ctx* x, const unsigned char* p, const unsigned char* d, const unsigned char* fl, int lim, unsigned char* f, const int* ent) { int k = x->k, n = x->n, id = SH_I(p, 8), a; const unsigned char *club = x->club, *need = x->need; g_vq_in++;
    g_vq_p = g_vq_wp = 0; g_vq_rset = 0; if (id >= lim || f[0x4B] || SH_P(p, 0x2C)) VQ_HAND(1);
    if (SH_P(*g_sn_tm, 0x998)[id * 10] & 2) VQ_HAND(4);                                                                         /* a deal of his is on: 0x7B56D0 could write */
    if (vq_nhl(club)) { if (*(const unsigned*)(p + 0x69) != 0x076C001F) { if (sx_right(p, lim, *g_sx_right_nhl, 0)) VQ_HAND(2); } else { const unsigned char* c = sx_contract(p, fl, lim); if (c && (c[0xDA] & 0x3F) == 2 && *(const unsigned*)(p + 0x5F) != 0x076C001F && vq_nhl(SH_P(p, 0x34))) VQ_HAND(2); } }      /* 0x6B4460 corrects this date (free agent since) when an NHL club asks */
    a = sx_age(x, p);
    if (n && k == 0xA) { if (a < 0x11) return 1; if (a < 0x14 && sx_na(p)) return 2; }                                                       /* 0x7770B6, 0x77718C: whatever the calls before say, he is out here */
    if (k == 0xC) VQ_HAND(7);
    const unsigned char *own = SH_P(p, 0x34), *jr = x->chl ? sx_right(p, lim, *g_sx_right_jr, 1) : 0, *rt; int up = k == 2 || k == 4 || k == 6, n14 = SH_I(need, 0x14), b23 = need[0x23], b2 = need[2];
    if (k == 0xA && jr && jr != club) return 3;                                                                                 /* 0x7773B7 */
    if (n && k == 0xA && x->lvl != 3 && SH_S(d, 0xC) < 0xA && SH_S(d, 0xE) < 0xA) return 18;                                       /* 0x777443; the others had it in speed_walk.inc */
    if (jr && jr != club && jr != own && (up || k == 8)) return 4;                                                              /* 0x777738 */
    if (n && k == 8) { if (a > 0x19 && SH_S(d, 0x12) < 0x1676 && !vq_nhl(vq_club(SH_I(fl, id * 0x34 + 0xC)))) return 5; if (vq_nhl(SH_P(p, 0x38))) return 6; }      /* 0x777690, 0x7776DE */
    if (x->team == 1 && n && n14 > -1 && own && up && !vq_nhl(own)) return 7;                                                    /* 0x777762 */
    rt = f[0x3D] || x->chl || x->ja ? sx_right(p, lim, *g_sx_right_nhl, 0) : 0;
    if ((x->chl || x->ja) && rt && g_vq_con2(*g_sx_cm, 0, p, rt)) return 9;                                                      /* 0x7774C7 */
    if (((x->chl && k != 0xA) || x->ja) && sx_ask(g_sx_y16, p, club, 0x10, 0)) return 10;                                                      /* 0x77750B, 0x777536 */
    const unsigned char *cn = x->c28, *pn = SH_P(p, 0x1C); if (!cn) VQ_HAND(3);
    /* "may he sign" (0x7B85F0) matters in three places only: to an American or Canadian club outside March to July, to a club of one nation, and when he is too dear for the need */
    int m28 = 0, dear = !(b23 & 1) && !f[0x60] && (double)ent[2] * 1.3 > (double)SH_I(need, 8), sea = 0; void* tm = *g_sn_tm; if (n14 == -1 && x->na && k != 0xA) { int m = (signed char)g_vq_month(f + 0x40, 0); sea = m <= 2 || m >= 8; }
    if (dear || (n14 == -1 && (sea || (SH_I(cn, 8) == *g_sx_nat1 && !(b2 & 1) && k != 0xA)))) { if (!ix_may1(tm, 0, (void*)club, (void*)p)) {
        if (n14 == -1 && SH_I(cn, 8) == *g_sx_nat1 && !(b2 & 1) && k != 0xA && (g_vq_near(tm, 0, p, club) & 255)) m28 = 1;        /* 0x7777CB */
        if (sea && !m28) return 11;                                                                                             /* 0x77780C */
        if (dear && !m28) return 12; } }                                                                                       /* 0x777874 */
    const unsigned char* con = sx_contract(p, fl, lim); *g_ix_mcon = (unsigned)con;                                              /* 0x7778E0 */
    if (own == club || (con && vq_club(SH_I(con, 4)) == club)) return 13;
    if (fl[id * 0x34 + 0x15] >= 9) return 14;
    int F = sx_for(x, p, d), same = cn == pn || !F || (own && SH_P(own, 0x28) == cn), dv = SH_S(f, 0x128); if (!dv || (!same && (id + SH_I(club, 8)) % dv == 0)) VQ_HAND(5);      /* 0x777B55: random numbers */
    int fresh = *(const unsigned*)(SH_P(*g_vq_fit, 0) + id * 0x2C) != *(const unsigned*)g_sh_today, dr = !same && !n && !x->chl && (k == 0xA || (n14 > -1 && !f[0x58])), sure = 0;      /* fresh: 0x4D8FD0, the first look of the day works out how fit he is, writes it down and may draw random numbers; dr: the engine draws a number to decide whether he is good enough (0x778210, 0x778136) */
    if (same && n14 > -1 && !x->chl && SH_S(d, 0x10) < 0x4E2 && a < 0x12 && !(own && SH_S(own, 0x240) >= 0x4E2)) VQ_HAND(6);      /* 0x7782E2 */
    if (dr && SH_S(d, 0x14) < SH_S(club, 0x240) / (k == 0xA ? 10 : 5)) return 19;                                               /* 0x777C21 without a number */
    if (dr || fresh) { if (n || x->chl || (b23 & 1) || g_vq_on == 2) VQ_HAND(8); if (vq_gate(x, p, d, fl, f, con, a, F, same)) return 21; if (f[0x3D] && (a < 0x14 || rt || a > 0x22)) return 8; sure = 1; g_vq_ex++; }
    if (n && k == 8) { int c = g_vq_pro(p, 0) & 255; *g_ix_mcon = (unsigned)con; if (c > 1) return 15; }                          /* 0x777D77 */
    if (f[0x3D] && (a < 0x14 || rt || a > 0x22)) return 8;                                                                      /* 0x777DA3 */
    const unsigned char* st = SH_P(club, 0x9C); if (st && !SH_P(st, 0x2C)) VQ_HAND(7);                                             /* 0x779F1E: a random one is picked */
    if (dr) { int m = SH_S(club, 0x240) / (k == 0xA ? 10 : 5), v = (short)vq_long(VA(0x4BE010), p, st, 0, 0); g_vq_rv = g_vq_rand(m, 0); if (v < g_vq_rv + (k == 0xA ? 0x32 : 0xFA)) return 22; g_vq_rset = m + 1; }      /* 0x77816D, 0x77824E: drawn here instead of there */
    unsigned ri = *g_vq_ri, rm = g_rng; int S = 0, best = SH_I(f, 0x64); if (!sure && ri < 8) VQ_HAND(9);
    g_vq_p = 0; g_vq_r = g_vq_val(SH_P(f, 0x14), 0, club, p, need, &S, best, 1); if (!sure && (*g_vq_ri != ri || g_rng != rm)) { *g_vq_ri = ri; g_rng = rm; g_vq_rnd++; VQ_HAND(10); }
    g_vq_S = S; g_vq_p = p; g_vq_club = club; g_vq_need = need; g_vq_best = best;
    if (S == -10000) return 16;
    if (k == 0xA && con && vq_nhl(vq_club(SH_I(con, 4)))) return 20;                                                              /* 0x77840B */
    if (F && !n && f[0x68]) S = vq_mul(S, k == 2 ? .9 : .75);                                                                     /* 0x77842B */
    if (!x->chl && !x->ja) { int t = x->team;                                                                                      /* 0x77848C: what kind of team */
        if (t == 1) { if (con) { if (a > 0x1B) S = vq_mul(S, 1.1); else if (a > 0x18) S = vq_mul(S, 1.05); int e = g_vq_days(con, 0); if (e < 0x16D) S = vq_mul(S, 1.15); else if (e > 0x2D0) S = vq_mul(S, .95); else if (e > 0x16D) S = vq_mul(S, .975); } }
        else if (t == 2) { if (x->f29 && (k == 2 || k == 4)) { if (a > 0x23) S = vq_mul(S, .95); else if (a < 0x1E) S = vq_mul(S, 1.01); } else S = vq_mul(S, a > 0x22 ? .85 : a > 0x20 ? .95 : 1.01); }
        else if (t == 3 || t == 4) { if (a > 0x23) S = vq_mul(S, .85); else if (a > 0x1F) S = vq_mul(S, .95); else if (a < 0x1D) S = vq_mul(S, 1.01); } }
    if (S > 0 && (b2 & 1) && n14 == -1 && k <= 6 && !SH_P(f, 0xA8)) { int mn = SH_I(f, 0x2C), c9 = SH_I(f, 0x9C); if (S < mn && (double)S > (double)mn * .65) VQ_HAND(11);      /* 0x778660: a random number */
        if (S > c9 && (double)c9 > (double)S * .8) S = vq_mul(S, .8); }
    if (S > 0 && n14 == -1) { int up1 = vq_mul(S, 1.1); if (!own || m28) S = up1; else if (!vq_low(x, f, up1, n14)) {              /* 0x778746: if the answer matters, ask whether they would wait for the end of his contract */
        if (!vq_may_wait(x, own, need, con)) return vq_low(x, f, S, n14) ? 17 : -13;
        g_vq_wp = 0; g_vq_wo = 0; g_vq_wr = g_vq_wait(SH_P(f, 0x14), 0, p, need, con, club, &g_vq_wo); g_vq_wp = p; g_vq_wc = club; g_vq_wn = need; g_vq_wk = con; if (g_vq_wr) S = up1; } }
    return vq_low(x, f, S, n14) ? 17 : -22; }
/* called by the walk of speed_index.inc for everybody whom the tests so far let through */
static int vq_ask(const sx_ctx* x, const unsigned char* p, const unsigned char* d, const unsigned char* fl, int lim, unsigned char* f, const int* ent) { int q = vq_out(x, p, d, fl, lim, f, ent); if (q > 0) { g_vq_n[q]++; return 1; } g_vq_h[-q]++; g_vq_hand++; return 0; }
/* college clubs: does the boy want to come (the call at 0x777354, junior.inc's answer when that part is on)? 99 of 100 do not, and everything the engine does before it asks only says no as well */
static unsigned g_vq_sch; static void* g_vq_scf; static int vq_school(const unsigned char* p, const unsigned char* club) { unsigned char* t = VA(0x777354); if (t[0] != 0xE8) return 1; int rel, r, c = (int)p; memcpy(&rel, t + 1, 4); g_vq_scf = t + 5 + rel;
    __asm__ volatile("pushl %%ebx\n\t movl %%edx,%%ebx\n\t call *%%eax\n\t popl %%ebx" : "=a"(r), "+c"(c), "+d"(club) : "a"(g_vq_scf) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); if (!(r & 255)) g_vq_sch++; return r & 255; }
/* verify: what this part says about the man the engine is about to look at, checked behind 0x778AEA */
static const void* g_vq_claim; SH_USED void* g_vq_back;
SH_USED void __cdecl vq_seen(const unsigned char* f) { g_vq_seen++; if (g_vq_claim && g_vq_claim == SH_P(f, 0x84)) { g_vq_bad++; sh_note("eval", SH_I(SH_P(f, 0x84), 8), 0); } g_vq_claim = 0; }
__attribute__((naked)) static void vq_v_stub(void) { __asm__ volatile("pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t leal 12(%esp),%eax\n\t pushl %eax\n\t call _vq_seen\n\t addl $4,%esp\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n\t movl 0x27c(%esp),%esi\n\t jmp *_g_vq_back"); }      /* 0x778AF0: mov esi,[esp+0x27C] */
static void vq_check(unsigned char* f, int i) { g_vq_claim = 0; if (!sx_fits(f) || ix_kind(f) != 0) return; const int* list = *(const int**)(f + 0x18); int n = SH_I(f, 0x114); if (!list || i < 0 || i >= n) return; IX_ENV; unsigned id = (unsigned)list[3 * i]; const unsigned char *p = id < cnt ? v[id] : 0, *d; if (!p || p == SH_P(f, 0x284) || !(d = SH_P(p, 0x24))) return;
    int z = SH_I(p, 0x3C); if (z >= 0 && z < rn && SH_I(p, 8) < lim && sh_rights(rt[z], day, year)) return; sx_ctx x; sx_make(&x, f, SH_P(f, 0x27C), SH_P(f, 0x280), i); if (sx_out(&x, p, d, *g_sh_flag, lim)) return;
    if (vq_ask(&x, p, d, *g_sh_flag, lim, f, list + 3 * i)) g_vq_claim = p; g_vq_p = g_vq_wp = 0; g_vq_rset = 0; g_ix_mp = 0; }
static void vq_daily(void) { if (!g_vq_on) return; char b[480]; int l = 0; for (int i = 1; i < 23 && l < 300; i++) if (g_vq_n[i]) l += snprintf(b + l, sizeof b - l, " %d:%u", i, g_vq_n[i]);
    l += snprintf(b + l, sizeof b - l, " | to the engine for reason"); for (int i = 1; i < 23 && l < 440; i++) if (g_vq_h[i]) l += snprintf(b + l, sizeof b - l, " %d:%u", i, g_vq_h[i]); memset(g_vq_h, 0, sizeof g_vq_h);
    logf_("speed eval: %u players looked at, %u to the engine | left out by test%s | values handed on %u, certain to be valued %u, with a random number %u | schools: %u boys do not want to | checked %u, differences %u", g_vq_in, g_vq_hand, b, g_vq_hit, g_vq_ex, g_vq_rnd, g_vq_sch, g_vq_seen, g_vq_bad); memset(g_vq_n, 0, sizeof g_vq_n); g_vq_in = g_vq_sch = g_vq_hand = g_vq_hit = g_vq_ex = g_vq_rnd = g_vq_seen = 0; }
static void speed_eval_install(void) {
    if (!g_ini[0] || !g_ix_on || !GetPrivateProfileIntA("speed", "eval", 1, g_ini)) { logf_("speed eval: off"); return; }
    /* the tests and factors must be where they were read */
    static const struct { unsigned va; unsigned char n, b[8]; } S[] = { { 0x7770B6, 3, { 0x80,0xFA,0x11 } }, { 0x777187, 3, { 0x80,0xFA,0x14 } }, { 0x777690, 5, { 0x80,0x7C,0x24,0x1E,0x19 } }, { 0x7776A5, 5, { 0xB9,0x76,0x16,0,0 } }, { 0x777770, 4, { 0x83,0x7E,0x14,0xFF } }, { 0x77781C, 2, { 0x3C,0x02 } }, { 0x777829, 2, { 0x3C,0x08 } },
        { 0x77786E, 4, { 0xF6,0x46,0x23,0x01 } }, { 0x77794B, 5, { 0x80,0x7C,0x01,0x15,0x09 } }, { 0x777DAE, 2, { 0x3C,0x14 } }, { 0x7782FF, 5, { 0xBF,0xE2,0x04,0,0 } }, { 0x7781F2, 6, { 0x81,0xF9,0xF0,0xD8,0xFF,0xFF } }, { 0x7784E1, 5, { 0x3D,0x6D,0x01,0,0 } }, { 0x778507, 5, { 0x3D,0xD0,0x02,0,0 } },
        { 0x7785D2, 2, { 0x3C,0x22 } }, { 0x77860E, 2, { 0x3C,0x23 } }, { 0x7787B6, 8, { 0xC7,0x84,0x24,0x9C,0,0,0,0x50 } }, { 0x778AE3, 5, { 0x05,0xF0,0xD8,0xFF,0xFF } }, { 0x778AF0, 7, { 0x8B,0xB4,0x24,0x7C,0x02,0,0 } }, { 0x779EE0, 6, { 0x55,0x8B,0xEC,0x83,0xE4,0xF8 } }, { 0x6D7410, 3, { 0x83,0xEC,0x34 } }, { 0x78DA60, 8, { 0,1,1,2,2,4,4,3 } }, { 0x78D9DA, 3, { 0x83,0xF8,0x0E } }, { 0x7B8C50, 1, { 0 } } };
    static const struct { unsigned va; double v; } K[] = { { 0xF6A428, 1.3 }, { 0xF6A2A8, .9 }, { 0xF6A210, .75 }, { 0xF6A390, 1.1 }, { 0xF6A360, 1.05 }, { 0xF6A3C8, 1.15 }, { 0xF6A2E8, .95 }, { 0xF6A300, .975 }, { 0xF6A338, 1.01 }, { 0xF6A270, .85 }, { 0xF6A1C0, .65 }, { 0xF6A240, .8 }, { 0xF6A410, 1.25 }, { 0xF6A140, .5 }, { 0xF6A1E8, .7 }, { 0xF6A0D8, .35 }, { 0xF6A198, .6 } };
    unsigned bad = 0; for (unsigned i = 0; i < sizeof S / sizeof S[0] - 1; i++) if (memcmp(VA(S[i].va), S[i].b, S[i].n)) bad = S[i].va; for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) if (memcmp(VA(K[i].va), &K[i].v, 8)) bad = K[i].va;
    if (bad) { logf_("speed eval: off, bytes differ at 0x%X", bad); return; }
    g_vq_days = (vq_1_fn)VA(0x9831B0); g_vq_month = (vq_1_fn)VA(0xC60F80); g_vq_pro = (vq_1_fn)VA(0x6D7410); g_vq_con2 = (vq_2_fn)VA(0x6BA4D0); g_vq_near = (vq_2_fn)VA(0x7B8C50); g_vq_squad = VA(0x4C9940); g_vq_ri = (unsigned*)VA(0x170E330); g_vq_fit = (unsigned char**)VA(0xF8CA34); g_vq_val = (vq_val_fn)VA(0x779EE0); g_vq_wait = (vq_wait_fn)VA(0x78D900); g_vq_rand = (vq_rnd_fn)VA(0xC62100);
    if (g_sh_verify) { unsigned char* t = VA(0x778AF0); g_vq_back = t + 7; g_vq_on = sh_jmp(t, (void*)vq_v_stub, 7) ? 2 : 0; }
    else g_vq_on = patch_call(VA(0x400000), 0x3781E5, 0x379EE0, (void*)vq_value, "speed: value of a player") + patch_call(VA(0x400000), 0x3786FF, 0x38D900, (void*)vq_wait, "speed: wait for his contract") + patch_call(VA(0x400000), 0x3781A8, 0x862100, (void*)vq_rand, "speed: good enough") + patch_call(VA(0x400000), 0x37828A, 0x862100, (void*)vq_rand, "speed: good enough") == 4;
    logf_("speed eval: %s%s", g_vq_on ? "on" : "off", g_vq_on == 2 ? ", VERIFY (the engine does everybody)" : ""); }

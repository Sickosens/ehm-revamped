/* Sim speed, part "hot": the functions that cost most in a sampling profile of 12 game days. No result, random number or rule changes. See out/SPEED_HOT.md.
   Most of that time was not computing but waiting for memory: the AI's target search 0x775DC0 walks every person of a type for every open need of every club and touches
   3 to 6 cold cache lines for each before he is thrown out. The loops below take the same early "no" decisions from the same bytes, but ask for the memory of the
   next entries in advance (prefetch: a hint that cannot fault or change anything). Whoever passes is handed to the untouched game code.
   ini [speed] hot=1; hot_scan, hot_clubs, hot_affil, hot_attr, hot_sort, hot_number, hot_injured = 1; verify=0 (1 = also do it the old way and log differences) */
#define SH_USED __attribute__((used)) static   /* only named inside the asm stubs */
static int g_sh_verify; static unsigned g_sh_bad, g_sh_checked;
SH_USED void *g_sh_a_in, *g_sh_a_end, *g_sh_b_in, *g_sh_b_end, *g_sh_c_in, *g_sh_c_end, *g_sh_v1, *g_sh_v2, *g_sh_game; SH_USED unsigned char **g_sh_db; static unsigned char **g_sh_flag, *g_sh_rights; static const unsigned short* g_sh_today;
#define SH_PF(p) __asm__ volatile("prefetcht0 (%0)" :: "r"((const char*)(p)))
#define SH_P(p, o) (*(unsigned char**)((unsigned char*)(p) + (o)))
#define SH_I(p, o) (*(int*)((unsigned char*)(p) + (o)))
#define SH_S(p, o) (*(short*)((unsigned char*)(p) + (o)))
static void sh_note(const char* what, int a, int b) { if (g_sh_bad++ < 40) logf_("SPEED VERIFY MISMATCH %s %d %d", what, a, b); }
static void sh_count(void) { if (++g_sh_checked % 200000 == 0) logf_("speed verify: %u checks, %u mismatches", g_sh_checked, g_sh_bad); }
/* pointer table of the database: object at db+off, its vector at +8 */
static unsigned char** sh_vec(unsigned off, unsigned* n) { unsigned char** v = (unsigned char**)SH_P(SH_P(*g_sh_db, off), 8); *n = (unsigned)((int)(v[1] - v[0]) >> 2); return (unsigned char**)v[0]; }

/* ---- 1. target search, loop head 0x776A00. list = 12-byte entries (id first), f = the function's frame. Returns the next entry the game has to look at itself.
   Same tests and same order as 0x776A24..0x776CA2 (player) / 0x776B7E (staff), without the ones that need calls. Those only throw out more people, with ONE side effect: 0x776ADE / 0x776AED (negotiation rights, 0x743590) mark a right that has run
   out as gone. So whoever would be skipped but holds such a right goes to the game as before (sh_rights). ---- */
/* would 0x743590 do more than answer for one of this person's rights? 0x743900: record = table[person+0x3C]; 16-byte entries at +8: club at +4, last day and year at +9 / +0xB */
static int sh_rights(const unsigned char* rec, unsigned day, unsigned year) { if (!rec) return 0;
    const unsigned char* e = rec + 8; for (int k = rec[4]; k > 0; k--, e += 16) { unsigned d = *(const unsigned short*)(e + 9), y = *(const unsigned short*)(e + 11);
        if (SH_I(e, 4) == -1 || (d == 0x1F && y == 0x76C) || year < y || (year == y && (short)day <= (short)d)) continue; return 1; }
    return 0; }
static int g_sh_exp; static int* g_sh_exp_f;
static int __cdecl sh_scan(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) {
    unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt); unsigned char* fl = *g_sh_flag; const unsigned char* self = SH_P(f, 0x284);
    int player = f[0x1C] == 0xB, off = player ? 0x24 : 0x2C, lo = player ? SH_I(f, 0xD0) : SH_I(f, 0x118), hi = SH_I(f, 0xD4), t = need[0x23] & 0x1E, ac = t == 0xA || t == 0xC, c3 = club[0x257] == 3;
    unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); int rn = (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt), lim = (int)cnt - 0x947; unsigned day = g_sh_today[0], year = g_sh_today[1];
    int lof = !player ? 0xC : c3 ? 0 : ac ? 0xE : 0xC;   /* which rating must reach the minimum; 0 = none */
    for (; i < n; i++) { unsigned id;
        if (i + 24 < n) { id = (unsigned)list[3 * (i + 24)]; if (id < cnt) SH_PF(v + id); }
        if (i + 16 < n) { id = (unsigned)list[3 * (i + 16)]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x40); SH_PF(q + 0x77); SH_PF(fl + id * 0x34 + 0x16); } }
        if (i + 8 < n) { id = (unsigned)list[3 * (i + 8)]; if (id < cnt) { unsigned char* q = v[id]; if (q) { q = SH_P(q, off); SH_PF(q + 0xC); SH_PF(q + 0x14); int x = SH_I(v[id], 0x3C); if (x >= 0 && x < rn) SH_PF(rt + x); } } }
        if (i + 4 < n) { id = (unsigned)list[3 * (i + 4)]; if (id < cnt && v[id]) { int x = SH_I(v[id], 0x3C); if (x >= 0 && x < rn) SH_PF(rt[x] + 4); } }
        id = (unsigned)list[3 * i]; unsigned char* p = id < cnt ? v[id] : 0;
        if (p == self) continue;
        if (!p) return i;
        if (p[0x40] & 0x20) continue;                                   /* a human manager */
        if (fl[SH_I(p, 8) * 0x34 + 0x16]) continue;                     /* retired */
        if (p[0x77] == 5 || p[0x77] == 0x10 || p[0x76] == 0x10 || p[0x76] == 5) continue;   /* a general manager */
        unsigned char* d = SH_P(p, off);
        if (d && !(lof && SH_S(d, lof) < lo) && !(SH_S(d, 0x14) > hi) && (player || SH_P(p, 0x34) != club)) return i;
        int x = SH_I(p, 0x3C); if (x >= 0 && x < rn && SH_I(p, 8) < lim && sh_rights(rt[x], day, year)) return i;
        }
    return n; }
static int g_vq_on; static void vq_check(unsigned char* f, int i);   /* speed_eval.inc */
static int __cdecl sh_scan_v(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) {   /* verify: the game walks every entry, sh_seen checks who gets through */
    if (g_sh_exp_f != (int*)f || i == 0 || i >= g_sh_exp) g_sh_exp = sh_scan(list, i, n, need, club, f);
    g_sh_exp_f = (int*)f; if (g_vq_on == 2) vq_check(f, i); sh_count(); return i; }
SH_USED void __cdecl sh_seen(unsigned char* f) { int i = SH_I(f, 0x5C); if (g_sh_exp_f == (int*)f && i < g_sh_exp) sh_note("target search", i, g_sh_exp); }
SH_USED int (__cdecl *g_sh_scan_fn)(const int*, int, int, const unsigned char*, const unsigned char*, unsigned char*) = sh_scan;
__attribute__((naked)) static void sh_a_stub(void) { __asm__ volatile(   /* EAX = index, EDX = list, ESI = need, EBX = club */
    "pushl %edx\n\t leal 4(%esp),%ecx\n\t pushl %ecx\n\t pushl %ebx\n\t pushl %esi\n\t pushl 0x114(%ecx)\n\t pushl %eax\n\t pushl %edx\n\t call *_g_sh_scan_fn\n\t addl $24,%esp\n\t popl %edx\n\t"
    "movl %eax,0x5c(%esp)\n\t cmpl 0x114(%esp),%eax\n\t jge 1f\n\t movl _g_sh_db,%ecx\n\t movl (%ecx),%ecx\n\t jmp *_g_sh_a_in\n1:\n\t movl 0x14(%esp),%edi\n\t movl 0x18(%esp),%edx\n\t jmp *_g_sh_a_end"); }
/* verify only: the two places where somebody has passed all the tests above */
__attribute__((naked)) static void sh_v1_stub(void) { __asm__ volatile("pushl %esp\n\t call _sh_seen\n\t addl $4,%esp\n\t pushl $1\n\t movl %ebx,%edx\n\t movl %ebp,%ecx\n\t jmp *_g_sh_v1"); }        /* 0x776CA8: push 1; mov edx,ebx; mov ecx,ebp */
__attribute__((naked)) static void sh_v2_stub(void) { __asm__ volatile("pushl %esp\n\t call _sh_seen\n\t addl $4,%esp\n\t movl %ebp,%ecx\n\t movl 0x34(%ecx),%eax\n\t jmp *_g_sh_v2"); }            /* 0x776B7C: mov ecx,ebp; call 0x421AD0 */

/* ---- 2. who could take this player (0x77ED60), loop head 0x77EEC0: all clubs by reputation. Same tests as 0x77EECD..0x77EF0F and the start of 0x77E550. Returns -1 at the end. ---- */
typedef int (__fastcall *sh_cnt_fn)(void*); typedef char (__fastcall *sh_can_fn)(void*, void*, void*, void*); static sh_cnt_fn g_sh_cnt; static sh_can_fn g_sh_can;
SH_USED int __cdecl sh_clubs(int i, unsigned char* p, unsigned char* own, void* sm) {
    int n = g_sh_cnt(*g_sh_db), nat = (*g_sh_db)[0xFB] != 0; unsigned cnt; unsigned char** v = sh_vec(0x38, &cnt); const unsigned* ord = (const unsigned*)SH_P(g_sh_game, 0x138); unsigned char *x = SH_P(p, 0x34), *w = SH_P(p, 0x38), *xn = x ? SH_P(x, 0x28) : 0;
    if (!xn || i < 0) return i;
    for (; i < n; i++) {
        if (i + 16 < n && ord[i + 16] < cnt) SH_PF(v + ord[i + 16]);
        if (i + 8 < n && ord[i + 8] < cnt) { unsigned char* q = v[ord[i + 8]]; SH_PF(q + 8); SH_PF(q + 0x30); }
        unsigned id = ord[i]; if ((int)id <= -1) continue;
        unsigned char* c = id < cnt ? v[id] : 0; if (!c) return i;
        if (c == own || c == x || c == w) continue;
        unsigned char *comp = SH_P(c, 0x30), *na = SH_P(c, 0x28);
        if (!comp || !na || comp[0x45] == 8 || (nat && SH_I(c, 8) >= n) || na[0x6F] != xn[0x6F]) { if (g_sh_verify) { sh_count(); if (g_sh_can(sm, 0, c, p)) sh_note("club for player", SH_I(p, 8), SH_I(c, 8)); } continue; }
        return i; }
    return -1; }
__attribute__((naked)) static void sh_b_stub(void) { __asm__ volatile(   /* ESI = index, EBP = person, EBX = his club */
    "movl 0x20(%esp),%eax\n\t pushl %eax\n\t pushl %ebx\n\t pushl %ebp\n\t pushl %esi\n\t call _sh_clubs\n\t addl $16,%esp\n\t testl %eax,%eax\n\t js 1f\n\t movl %eax,%esi\n\t movl %esi,0x1c(%esp)\n\t pushl %esi\n\t movl _g_sh_game,%ecx\n\t jmp *_g_sh_b_in\n"
    "1:\n\t movl 0x18(%esp),%edi\n\t jmp *_g_sh_b_end"); }

/* ---- 3. affiliates of a club (0x696750), row loop head 0x696790: rows of 60 bytes, seven ids at +4, +12 .. +52. Jumps to the next row that holds the club. ---- */
#include <emmintrin.h>
SH_USED int __cdecl sh_affil(const unsigned char* mgr, const unsigned char* club, int r) { int n = SH_I(mgr, 0x14), id = SH_I(club, 8); const unsigned char* t = SH_P(mgr, 0xC) + r * 60; __m128i k = _mm_set1_epi32(id);
    for (; r < n; r++, t += 60) { __m128i a = _mm_cmpeq_epi32(_mm_loadu_si128((const __m128i*)t), k), b = _mm_cmpeq_epi32(_mm_loadu_si128((const __m128i*)(t + 16)), k), c = _mm_cmpeq_epi32(_mm_loadu_si128((const __m128i*)(t + 32)), k);
        int hit = (_mm_movemask_epi8(_mm_or_si128(_mm_or_si128(a, b), c)) & 0xF0F0) != 0 || SH_I(t, 52) == id;
        if (g_sh_verify) { int h = 0; for (int j = 0; j < 7; j++) h |= SH_I(t, 4 + 8 * j) == id; sh_count(); if (h != hit) sh_note("affiliates", id, r); }
        if (hit) return r; }
    return n; }
__attribute__((naked)) static void sh_c_stub(void) { __asm__ volatile(   /* ECX = manager, EDX = club, row at +0x14, byte offset at +0x18 */
    "pushl %ecx\n\t pushl %edx\n\t pushl 0x1c(%esp)\n\t pushl %edx\n\t pushl %ecx\n\t call _sh_affil\n\t addl $12,%esp\n\t popl %edx\n\t popl %ecx\n\t"
    "movl %eax,0x14(%esp)\n\t cmpl 0x14(%ecx),%eax\n\t jge 1f\n\t imull $60,%eax,%eax\n\t movl %eax,0x18(%esp)\n\t movl 0xc(%ecx),%ecx\n\t addl %eax,%ecx\n\t jmp *_g_sh_c_in\n1:\n\t jmp *_g_sh_c_end"); }

/* ---- 4. attribute getter 0x9F20B0(attribute, mode): float conversion and clamps replaced by tables which the game's own function fills in at start-up. ---- */
typedef unsigned char (__fastcall *sh_attr_fn)(void*, void*, int, int); static unsigned char g_sh_t[3][256];

/* ---- 5. sorting: lists that get one entry added at the end and are then fully sorted with qsort. If the keys are strictly ascending there is only one possible result,
   so a sorted list is left alone and one new entry is slid into place. Equal keys, odd values or anything else go to the original qsort. ---- */
typedef void (__cdecl *sh_qsort_fn)(void*, unsigned, unsigned, void*); static sh_qsort_fn g_sh_qsort; static void *g_sh_k1, *g_sh_k2, *g_sh_k3; static unsigned g_sh_s_fast, g_sh_s_slow;
static int sh_key(const unsigned char* e, int m, unsigned long long* k) { unsigned a = *(const unsigned*)(e + (m == 2 ? 4 : 0)), b = m == 3 ? (unsigned)((signed char)e[4] + 128) : *(const unsigned*)(e + (m == 2 ? 0 : 4)); *k = (unsigned long long)a << 32 | b; return ((a | b) & 0xC0000000u) == 0; }
/* 0 = needs the original; 1 = in order; 2 = the last entry belongs at *at */
static int sh_order(const unsigned char* b, unsigned n, unsigned sz, int m, unsigned* at) { unsigned long long p, k; if (!sh_key(b, m, &p)) return 0;
    for (unsigned i = 1; i < n; i++, p = k) { if (!sh_key(b + i * sz, m, &k)) return 0; if (k > p) continue; if (i != n - 1) return 0;
        unsigned lo = 0, hi = n - 1; while (lo < hi) { unsigned mid = (lo + hi) / 2; sh_key(b + mid * sz, m, &p); if (p == k) { if (m == 3 || sz != 8) return 0; lo = mid; break; } if (p < k) lo = mid + 1; else hi = mid; }
        *at = lo; return 2; }
    return 1; }
/* The languages list (0xFA2558) holds a man's language twice from the second career year on. Then the order of the two depends on every step of the C library's qsort, and with it which of the two levels the
   game finds; so those lists went to the original, 50,000 entries for one new line, some 5 ms, several times for each new player. sh_exact makes the very same steps as the library (0xCEAEB0: middle of three, two
   walks, up to 8 entries by selection), with the comparison built in, and leaves out every part that is in order already without equal keys: there the steps cannot change anything. [speed] hot_exact=1 */
#define SH_CAT2(a, b) a##b
#define SH_CAT(a, b) SH_CAT2(a, b)
typedef unsigned long long sh_u8; static unsigned g_sh_s_exact; static int g_sh_exact_on;
static inline sh_u8 sh_k_1(sh_u8 e) { return e << 32 | e >> 32; } static inline sh_u8 sh_k_2(sh_u8 e) { return e; } static inline sh_u8 sh_k_3(sh_u8 e) { return (e & 0xFFFFFFFFu) << 32 | (unsigned)((signed char)(e >> 32) + 128); }
/* the first place whose key is not above the one before; n = none. *bad: a number outside 0..2^30 */
#define SH_ASC(m, hi) static unsigned SH_CAT(sh_asc_, m)(const sh_u8* b, unsigned n, unsigned* bad) { unsigned i = 1, r = n; __m128i top = _mm_setzero_si128(); \
    while (i + 4 <= n) { __m128i p0 = _mm_loadu_si128((const __m128i*)(b + i - 1)), p1 = _mm_loadu_si128((const __m128i*)(b + i + 1)), q0 = _mm_loadu_si128((const __m128i*)(b + i)), q1 = _mm_loadu_si128((const __m128i*)(b + i + 2)); \
        __m128i p = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(p0), _mm_castsi128_ps(p1), hi)), q = _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(q0), _mm_castsi128_ps(q1), hi)); \
        if (_mm_movemask_epi8(_mm_cmpgt_epi32(q, p)) != 0xFFFF) for (unsigned j = i; j < i + 4; j++) if (SH_CAT(sh_k_, m)(b[j]) <= SH_CAT(sh_k_, m)(b[j - 1])) { r = j; goto out; } \
        top = _mm_or_si128(top, _mm_or_si128(p0, p1)); i += 4; } \
    for (; i < n; i++) if (SH_CAT(sh_k_, m)(b[i]) <= SH_CAT(sh_k_, m)(b[i - 1])) { r = i; break; } \
out: if (bad) { unsigned t[4]; _mm_storeu_si128((__m128i*)t, top); for (unsigned j = n < 8 ? 0 : n - 8; j < n; j++) { t[0] |= (unsigned)b[j]; t[1] |= (unsigned)(b[j] >> 32); } *bad = (t[0] | t[2] | (m == 3 ? 0 : t[1] | t[3])) & 0xC0000000u; } return r; }
SH_ASC(1, 0x88) SH_ASC(2, 0xDD) SH_ASC(3, 0x88)
/* the first numbers of four entries, all below / all above that of the pivot */
#define SH_HI4(p, hi) _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(_mm_loadu_si128((const __m128i*)(p))), _mm_castsi128_ps(_mm_loadu_si128((const __m128i*)((p) + 2))), hi))
#define SH_ALLGT(x, y) (_mm_movemask_epi8(_mm_cmpgt_epi32(x, y)) == 0xFFFF)
#define SH_EXACT(m, w) static void SH_CAT(sh_exact_, m)(sh_u8* lo, sh_u8* hi) { \
    sh_u8 *L[40], *H[40], t; int sp = 0; for (;;) { unsigned size = (unsigned)(hi - lo) + 1; if (SH_CAT(sh_asc_, m)(lo, size, 0) == size) goto pop; \
        if (size <= 8) { while (hi > lo) { sh_u8* x = lo; for (sh_u8* p = lo + 1; p <= hi; p++) if (SH_CAT(sh_k_, m)(*p) > SH_CAT(sh_k_, m)(*x)) x = p; t = *x; *x = *hi; *hi = t; hi--; } goto pop; } \
        { sh_u8 *mid = lo + size / 2, *a = lo, *z = hi, K; \
        if (SH_CAT(sh_k_, m)(*lo) > SH_CAT(sh_k_, m)(*mid)) { t = *lo; *lo = *mid; *mid = t; } if (SH_CAT(sh_k_, m)(*lo) > SH_CAT(sh_k_, m)(*hi)) { t = *lo; *lo = *hi; *hi = t; } if (SH_CAT(sh_k_, m)(*mid) > SH_CAT(sh_k_, m)(*hi)) { t = *mid; *mid = *hi; *hi = t; } \
        K = SH_CAT(sh_k_, m)(*mid); __m128i KV = _mm_set1_epi32((int)(K >> 32));   /* the pivot stays the same entry; only its place moves */ \
        for (;;) { if (mid > a) { while (a + 4 < mid && SH_ALLGT(KV, SH_HI4(a + 1, w))) a += 4; do a++; while (a < mid && SH_CAT(sh_k_, m)(*a) <= K); } if (mid <= a) { while (a + 4 <= hi && SH_ALLGT(KV, SH_HI4(a + 1, w))) a += 4; do a++; while (a <= hi && SH_CAT(sh_k_, m)(*a) <= K); } while (z - 4 > mid && SH_ALLGT(SH_HI4(z - 4, w), KV)) z -= 4; do z--; while (z > mid && SH_CAT(sh_k_, m)(*z) > K); \
            if (z < a) break; t = *a; *a = *z; *z = t; if (mid == z) mid = a; } \
        z++; if (mid < z) { do z--; while (z > mid && SH_CAT(sh_k_, m)(*z) == K); } if (mid >= z) { do z--; while (z > lo && SH_CAT(sh_k_, m)(*z) == K); } \
        if (z - lo >= hi - a) { if (lo < z) { L[sp] = lo; H[sp++] = z; } if (a < hi) { lo = a; continue; } } else { if (a < hi) { L[sp] = a; H[sp++] = hi; } if (lo < z) { hi = z; continue; } } } \
    pop: if (--sp < 0) return; lo = L[sp]; hi = H[sp]; } }
SH_EXACT(1, 0x88) SH_EXACT(2, 0xDD) SH_EXACT(3, 0x88)
/* 1 = sorted as the library would have */
static int sh_exact(unsigned char* base, unsigned n, int m) { sh_u8* b = (sh_u8*)base; unsigned bad = 0; for (unsigned i = 0; i < n; i++) bad |= (unsigned)b[i] | (m == 3 ? 0 : (unsigned)(b[i] >> 32)); if (bad & 0xC0000000u) return 0; if (m == 1) sh_exact_1(b, b + n - 1); else if (m == 2) sh_exact_2(b, b + n - 1); else sh_exact_3(b, b + n - 1); return 1; }
/* sh_order for entries of 8 bytes, four at a time. *bad is known for all of them when only the last one is out of place */
static int sh_order8(const unsigned char* base, unsigned n, int m, unsigned* at) { const sh_u8* b = (const sh_u8*)base; unsigned bad = 0, i = m == 1 ? sh_asc_1(b, n, &bad) : m == 2 ? sh_asc_2(b, n, &bad) : sh_asc_3(b, n, &bad); if (i < n - 1 || bad) return 0; if (i == n) return 1;
    unsigned long long p, k; sh_key(base + 8 * i, m, &k); unsigned lo = 0, hi = i; while (lo < hi) { unsigned mid = (lo + hi) / 2; sh_key(base + 8 * mid, m, &p); if (p == k) { if (m == 3) return 0; lo = mid; break; } if (p < k) lo = mid + 1; else hi = mid; }
    *at = lo; return 2; }
static void __cdecl sh_qsort(void* base, unsigned n, unsigned sz, void* cmp) { int m = cmp == g_sh_k1 ? 1 : cmp == g_sh_k2 ? 2 : cmp == g_sh_k3 ? 3 : 0; unsigned at = 0; unsigned char *b = (unsigned char*)base, t[32], *cp = 0;
    if (n < 2) return;
    int r = !m || !b || sz < 8 || sz > sizeof t ? 0 : sz == 8 && g_sh_exact_on ? sh_order8(b, n, m, &at) : sh_order(b, n, sz, m, &at); if (!r && !(m && b && sz == 8 && g_sh_exact_on)) { g_sh_s_slow++; g_sh_qsort(base, n, sz, cmp); return; }
    if (g_sh_verify && (cp = (unsigned char*)malloc(n * sz)) != 0) { memcpy(cp, b, n * sz); g_sh_qsort(cp, n, sz, cmp); }
    if (r) g_sh_s_fast++; else if (sh_exact(b, n, m)) g_sh_s_exact++; else { g_sh_s_slow++; g_sh_qsort(base, n, sz, cmp); }
    if (r == 2) { memcpy(t, b + (n - 1) * sz, sz); memmove(b + (at + 1) * sz, b + at * sz, (n - 1 - at) * sz); memcpy(b + at * sz, t, sz); }
    if (cp) { sh_count(); if (memcmp(cp, b, n * sz)) sh_note("sort", (int)n, m); free(cp); } }

/* ---- 6. 0x7508C0(club, number): is there an entry with this club and number? The number is in the entry itself, the club id two pointers away: number first. ---- */
typedef char (__fastcall *sh_num_fn)(void*, void*, void*, int); static sh_num_fn g_sh_num; static void* g_sh_num_vt;
static int rtn_ask(const unsigned char* club, int num, unsigned char** v, unsigned n);   /* speed_shirts.inc */
static char __fastcall sh_number(void* t, void* edx, unsigned char* club, int num) { unsigned char* o = SH_P(*g_sh_db, 0x40); if (*(void**)o != g_sh_num_vt) return g_sh_num(t, edx, club, num);
    char r = 0; if (club) { unsigned n; unsigned char** v = sh_vec(0x40, &n); int want = (unsigned char)num, id = SH_I(club, 8), q = rtn_ask(club, want, v, n); if (q >= 0) r = (char)q; else
        for (unsigned i = 0; i < n; i++) { if (i + 12 < n) SH_PF(v[i + 12] + 0xC); unsigned char* e = v[i]; if (!e || (signed char)e[0x14] != want) continue; unsigned char* c = SH_P(e, 0xC); if (c && SH_I(c, 8) == id) { r = 1; break; } } }
    if (g_sh_verify) { sh_count(); if ((g_sh_num(t, edx, club, num) != 0) != r) sh_note("number", num & 255, r); }
    return r; }

/* ---- 7. 0x7578F0(person): is he on an injured list? Entries of 12 bytes. As in the original the first person without a club that is met is taken off the list when the answer is no. ---- */
typedef char (__fastcall *sh_inj_fn)(void*, void*, void*); static sh_inj_fn g_sh_inj, g_sh_inj_del;
/* Two places ask this for man after man of a club: "is the line-up all right" (0x759320, at 0x759851 and 0x7598A5) and "make a new line-up" (0x752A50, at 0x753609 and, for the same man right after it, 0x753642). Each time the whole list was gone through
   to look for somebody without a club. In the loop of 0x759320 nothing but questions is asked from its start (the call at 0x75968B, sji_new_stub) to its end, so once nobody without a club was found there is none until the next loop starts, and the ids seen
   then (g_sji_bit; men can only be taken off meanwhile) say no at once for nearly everybody. In the other place "no" for a man means that the very next question about him is the same. [speed] squad_injured=1; squad_verify=1 = looked through all the same */
SH_USED unsigned g_sji_clean; SH_USED void* g_sji_go; static int g_sji_on, g_sji_ver; static const void *g_sji_t, *g_sji_p; static unsigned g_sji_ra[4], g_sji_bit[256], g_sji_n, g_sji_bad;
/* integer registers only, no call of memset: the engine's function leaves the xmm registers alone */
static __attribute__((target("no-sse,no-sse2,no-mmx"), noinline)) void sji_note(const int* e, int n) { void* d = g_sji_bit; int c = 256; __asm__ volatile("rep stosl" : "+D"(d), "+c"(c) : "a"(0) : "memory", "cc"); for (int i = 0; i < n; i++) g_sji_bit[((unsigned)e[3 * i] >> 5) & 255] |= 1u << (e[3 * i] & 31); }
__attribute__((naked)) static void sji_new_stub(void) { __asm__ volatile("movl $0,_g_sji_clean\n\t jmp *_g_sji_go"); }
static char __fastcall sh_injured(void* t, void* edx, unsigned char* p) { if (!p) return g_sh_inj(t, edx, p);
    int n = SH_I(t, 8), id = SH_I(p, 8); const int* e = *(const int**)t; char r = 0; int in = 0, sure = 0; if (g_sji_on) { unsigned ra = (unsigned)(size_t)__builtin_return_address(0); if (ra == g_sji_ra[0] || ra == g_sji_ra[1]) { in = 1; sure = g_sji_clean && g_sji_t == t && !(g_sji_bit[((unsigned)id >> 5) & 255] >> (id & 31) & 1); } else if (ra == g_sji_ra[2]) in = 2; else if (ra == g_sji_ra[3]) sure = g_sji_p == p && g_sji_t == t; g_sji_p = 0; }
    if (sure) { g_sji_n++; if (!g_sji_ver) return 0; }
    for (int i = 0; i < n; i++) if (e[3 * i] == id) { r = 1; break; } if (sure && r && g_sji_bad++ < 20) sh_note("on the injured list after all", id, n);
    if (g_sh_verify) { char o = g_sh_inj(t, edx, p); sh_count(); if ((o != 0) != r) sh_note("injured", id, r); return o; }
    if (r) return 1; if (in == 1 && g_sji_clean && g_sji_t == t && !g_sji_ver) return 0;
    unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt);
    for (int i = 0; i < n; i++) { if (i + 8 < n && (unsigned)e[3 * (i + 8)] < cnt) SH_PF(v[e[3 * (i + 8)]] + 0x34); unsigned q = (unsigned)e[3 * i]; unsigned char* o = q < cnt ? v[q] : 0; if (o && !SH_P(o, 0x34)) { if ((sure || (in == 1 && g_sji_clean && g_sji_t == t)) && g_sji_bad++ < 20) sh_note("on the injured list without a club after all", (int)q, n); g_sh_inj_del(t, 0, o); g_sji_clean = 0; return 0; } }
    if (in == 1 && !(g_sji_clean && g_sji_t == t)) { sji_note(e, n); g_sji_t = t; g_sji_clean = 1; } else if (in == 2) { g_sji_t = t; g_sji_clean = 0; g_sji_p = p; }
    return 0; }

/* ---- installation: every place is compared with the bytes of the known exe first ---- */
static int sh_write(unsigned char* t, const unsigned char* code, int n) { DWORD old; if (!VirtualProtect(t, n, PAGE_EXECUTE_READWRITE, &old)) return 0; memcpy(t, code, n); VirtualProtect(t, n, old, &old); FlushInstructionCache(GetCurrentProcess(), t, n); return 1; }
static int sh_jmp(unsigned char* t, void* to, int len) { unsigned char c[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 }; int rel = (int)((unsigned char*)to - (t + 5)); memcpy(c + 1, &rel, 4); return sh_write(t, c, len); }
/* known bytes with one address in them: Windows loads the game somewhere else than at 0x400000 and has changed those four */
static int sh_is(const unsigned char* t, const unsigned char* s, int n, int at, unsigned va) { return !memcmp(t, s, at) && *(const unsigned*)(t + at) == (unsigned)VA(va) && !memcmp(t + at + 4, s + at + 4, n - at - 4); }
static int sh_on(const char* k) { return GetPrivateProfileIntA("speed", k, 1, g_ini) != 0; }
static void* sh_tramp(unsigned char* t, int len) { unsigned char* m = (unsigned char*)VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!m) return 0; memcpy(m, t, len); m[len] = 0xE9; int rel = (int)((t + len) - (m + len + 5)); memcpy(m + len + 1, &rel, 4); return m; }
static void speed_hot_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "hot", 1, g_ini)) { logf_("speed hot: off"); return; }
    g_sh_verify = GetPrivateProfileIntA("speed", "verify", 0, g_ini) != 0; g_sh_db = (unsigned char**)VA(0xF815B0); g_sh_flag = (unsigned char**)VA(0xFA2C20); g_sh_game = VA(0xFD9F40); g_sh_rights = VA(0xFD9F00); g_sh_today = (const unsigned short*)VA(0xFDA046); g_sh_cnt = (sh_cnt_fn)VA(0x9CD4A0);
    int a = 0, b = 0, c = 0, d = 0, e = 0, f = 0, g = 0; unsigned char* t;
    /* 1 */ t = VA(0x776A00); { static const unsigned char s1[12] = { 0x8D,0x3C,0x40,0xFF,0x34,0xBA,0xC6,0x44,0x24,0x2C,0x00,0xC6 }, s2[6] = { 0x6A,0x01,0x8B,0xD3,0x8B,0xCD }, s3[3] = { 0x8B,0xCD,0xE8 }, s4[4] = { 0x8A,0x44,0x24,0x2A };
        if (sh_on("hot_scan") && t[0] == 0x8B && t[1] == 0x0D && *(unsigned char***)(t + 2) == g_sh_db && !memcmp(t + 6, s1, 12) && !memcmp(VA(0x777C46), s4, 4)) { g_sh_a_in = t + 6; g_sh_a_end = VA(0x777C46); int ok = 1;
            if (g_sh_verify) { unsigned char *p1 = VA(0x776CA8), *p2 = VA(0x776B7C); ok = !memcmp(p1, s2, 6) && !memcmp(p2, s3, 3); if (ok) { g_sh_v1 = p1 + 6; g_sh_v2 = p2 + 7; g_sh_scan_fn = sh_scan_v; ok = sh_jmp(p1, (void*)sh_v1_stub, 6) && sh_jmp(p2, (void*)sh_v2_stub, 7); } }
            if (ok) a = sh_jmp(t, (void*)sh_a_stub, 6); } }
    /* 2 */ t = VA(0x77EEC0); { static const unsigned char s1[4] = { 0x83,0xFF,0xFF,0x0F }, s2[4] = { 0x55,0x8B,0xEC,0x83 };
        if (sh_on("hot_clubs") && t[0] == 0x56 && t[1] == 0xB9 && *(void**)(t + 2) == g_sh_game && t[6] == 0xE8 && !memcmp(VA(0x77F195), s1, 4) && !memcmp(VA(0x77E550), s2, 4)) { g_sh_can = (sh_can_fn)VA(0x77E550); g_sh_b_in = t + 6; g_sh_b_end = VA(0x77F195); b = sh_jmp(t, (void*)sh_b_stub, 6); } }
    /* 3 */ t = VA(0x696790); { static const unsigned char s1[11] = { 0x8B,0x49,0x0C,0x03,0xC8,0x32,0xC0,0x89,0x4C,0x24,0x10 }, s2[6] = { 0x8B,0x46,0x08,0x2B,0x46,0x04 };
        if (sh_on("hot_affil") && !memcmp(t, s1, 11) && !memcmp(VA(0x6968FF), s2, 6)) { g_sh_c_in = t + 5; g_sh_c_end = VA(0x6968FF); c = sh_jmp(t, (void*)sh_c_stub, 5); } }
    /* 4 */ t = VA(0x9F20B0); { static const unsigned char s1[16] = { 0x8A,0x54,0x24,0x04,0x0F,0xBE,0xC2,0x8A,0x04,0x08,0x8A,0x4C,0x24,0x08,0x84,0xC9 }, s2[5] = { 0x0F,0x4F,0xC2,0xC2,0x08 };
        if (sh_on("hot_attr") && !memcmp(t, s1, 16) && !memcmp(VA(0x9F2114), s2, 5)) { unsigned char v[16]; sh_attr_fn o = (sh_attr_fn)t;
            for (int i = 0; i < 256; i++) { memset(v, i, sizeof v); g_sh_t[0][i] = o(v, 0, 0, 0); g_sh_t[1][i] = o(v, 0, 0, 1); g_sh_t[2][i] = o(v, 0, 8, 2); }
            unsigned char n[] = { 0x8A,0x54,0x24,0x04, 0x0F,0xBE,0xC2, 0x0F,0xB6,0x04,0x08, 0x8A,0x4C,0x24,0x08, 0x84,0xC9, 0x74,0x13, 0x80,0xFA,0x07, 0x76,0x17, 0x80,0xF9,0x02, 0x75,0x06,   /* dl = attribute; eax = raw; cl = mode; 0 -> A; attribute <= 7 -> B; mode != 2 -> raw */
                0x8A,0x80,0,0,0,0, 0xC2,0x08,0x00, 0x8A,0x80,0,0,0,0, 0xC2,0x08,0x00, 0x8A,0x80,0,0,0,0, 0xC2,0x08,0x00 };                                                    /* mode 2; A: mode 0; B: others */
            unsigned char *p2 = g_sh_t[2], *p0 = g_sh_t[0], *p1 = g_sh_t[1]; memcpy(n + 31, &p2, 4); memcpy(n + 40, &p0, 4); memcpy(n + 49, &p1, 4); d = sh_write(t, n, sizeof n); } }
    /* 5 */ g_sh_exact_on = sh_on("hot_exact"); if (sh_on("hot_sort")) { static const unsigned S[9] = { 0x326573, 0x330B7A, 0x331D73, 0x37B7E8, 0x36E022, 0x37B816, 0x2F19A5, 0x2F225A, 0x2F2441 }; static const unsigned char s1[4] = { 0x8B,0x44,0x24,0x04 }, s3[4] = { 0x8B,0x4C,0x24,0x04 };
        g_sh_k1 = VA(0x733210); g_sh_k2 = VA(0x77F260); g_sh_k3 = VA(0x6F2400); g_sh_qsort = (sh_qsort_fn)VA(0xCEAEB0);
        if (!memcmp(g_sh_k1, s1, 4) && !memcmp(g_sh_k2, s1, 4) && !memcmp(g_sh_k3, s3, 4)) for (int i = 0; i < 9; i++) e += patch_call((unsigned char*)g_exe_base, S[i], 0x8EAEB0, (void*)sh_qsort, "speed: sorted lists"); }
    /* 6 */ t = VA(0x7508C0); if (sh_on("hot_number") && t[0] == 0x8B && t[1] == 0x15 && *(unsigned char***)(t + 2) == g_sh_db && t[6] == 0x53) { g_sh_num_vt = VA(0xEEB4AC); g_sh_num = (sh_num_fn)sh_tramp(t, 6); if (g_sh_num) f = sh_jmp(t, (void*)sh_number, 6); }
    /* 7 */ t = VA(0x7578F0); { static const unsigned char s1[9] = { 0x83,0xEC,0x08,0x53,0x55,0x8B,0xC1,0x33,0xD2 }; if (sh_on("hot_injured") && !memcmp(t, s1, 9)) { g_sh_inj_del = (sh_inj_fn)VA(0x757830); g_sh_inj = (sh_inj_fn)sh_tramp(t, 5); if (g_sh_inj) g = sh_jmp(t, (void*)sh_injured, 5); } }
    logf_("speed hot: target search %d, clubs %d, affiliates %d, attributes %d, sorts %d/9, numbers %d, injured %d%s", a, b, c, d, e, f, g, g_sh_verify ? ", VERIFY on (slow)" : ""); }

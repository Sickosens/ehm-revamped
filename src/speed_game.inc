/* Sim speed, part "game": what was left in a fully simulated game after "match" and "plan" (out/SPEED_MATCH174.md). The engine's own answers, reached with less work; no random number is drawn or left out.
   [speed] match_lines=1    0xB0FF10, where do two pieces of line cross: a comparison instead of two divisions when the answer is no; 0xB0F610, a piece of line and a round thing (post, net, man): four such questions,
                            none of them needed when the two boxes are apart
           match_near=1     0xAE2090, is somebody in my way: ten others are asked for at every step of every skater, and nearly always the answer is no
           match_copy=1     0xB28877 and 0xB2895A, a step is written into the list: 20 bytes written in small pieces and read back in one make the processor wait 13 cycles each time; here they go straight into the list
           match_orders=1   0xB1B9B0, a man's instruction: read here when it is set for the man himself (benchcalls.inc, systems.inc)
           match_dir=1      0xAE0BD0, the direction from one place to another, without jumps
           match_notes=1    the mod's own table of skill rolls (log only, printed only with [log] research=1)
   match_verify=1: the engine's own code answers as well and is compared. */
SH_USED void *g_mq_line_o, *g_mq_circ_o, *g_mq_near_o, *g_mq_step_go, *g_mq_end_go; static unsigned char* g_mq_who; static unsigned g_mq_n[8]; static const unsigned short* g_mq_tab; static int g_mq_plain, g_mq_sl; static signed char (__fastcall *g_sy_sl)(void*, void*, int);   /* systems.inc: the engine's 0xB1B9B0 */ static int g_mq_ver, g_mq_notes;
#define MQ_PURE __attribute__((target("no-sse,no-sse2,no-mmx"), always_inline)) static inline
typedef char (__thiscall *mq_geo_fn)(void*, int, int, int); typedef char (__thiscall *mq_ask_fn)(void*, int); static mq_geo_fn g_mq_geo; static mq_ask_fn g_mq_ask;
/* p = first piece (x, y, x, y), q = second. Products wrap at 32 bits as the engine's do */
MQ_PURE int mq_cross(const int* p, const int* q, int* out) { int x0 = p[0], y0 = p[1], x1 = p[2], y1 = p[3], u0 = q[0], v0 = q[1], u1 = q[2], v1 = q[3];
    unsigned dx = (unsigned)x1 - x0, dy = (unsigned)y1 - y0, ex = (unsigned)u1 - u0, ey = (unsigned)v1 - v0, ax = (unsigned)x0 - u0, ay = (unsigned)y0 - v0;
    int d = (int)(dx * ey - dy * ex), n = (int)((ay * ex - ax * ey) * 1000u);
    if (!d) { if (n) return 0; if (y1 < v0) { if (y1 < v1) return 0; } else if (y1 > v0) { if (y1 > v1) return 0; } else if (y1 == v1) { if (x1 < u0) { if (x1 < u1) return 0; } else if (x1 > u0 && x1 > u1) return 0; } out[0] = x1; out[1] = y1; return 1; }
    /* n / d below 0 or above 1000, without dividing */
    unsigned ad = d < 0 ? 0u - (unsigned)d : (unsigned)d, an = n < 0 ? 0u - (unsigned)n : (unsigned)n; if ((n ^ d) < 0 ? an >= ad : an >= 1001ull * ad) return 0;
    int m = (int)((dx * ay - dy * ax) * 1000u); unsigned am = m < 0 ? 0u - (unsigned)m : (unsigned)m; if ((m ^ d) < 0 ? am >= ad : am >= 1001ull * ad) return 0;
    int t = n / d; out[0] = (int)((unsigned)t * dx) / 1000 + x0; out[1] = (int)((unsigned)t * dy) / 1000 + y0; return 1; }
typedef int (__cdecl *mq_l_fn)(const int*, const int*, int*);
__attribute__((naked, used)) static void mq_line_old(void) { __asm__ volatile("movl 4(%esp),%ecx\n\t movl 8(%esp),%edx\n\t pushl 12(%esp)\n\t call *_g_mq_line_o\n\t addl $4,%esp\n\t movzbl %al,%eax\n\t ret"); }
SH_USED SD_NOFP int __fastcall mq_line(const int* p, const int* q, int* out) { if (g_mq_ver) { int a[2] = { 0x7E57, 0x7E57 }, b[2] = { 0x7E57, 0x7E57 }; int r = mq_cross(p, q, a), o = ((mq_l_fn)(void*)mq_line_old)(p, q, b); g_mq_n[0]++; if (r != o || a[0] != b[0] || a[1] != b[1]) { g_mq_n[1]++; sh_note("two lines", p[0], q[0]); } if (o) { out[0] = b[0]; out[1] = b[1]; } return o; }
    return mq_cross(p, q, out); }
__attribute__((naked)) static void mq_line_stub(void) { __asm__ volatile("pushl 4(%esp)\n\t call @mq_line@12\n\t ret"); }   /* 0xB0FF10: ECX, EDX and one word that the caller takes back */
/* a = x0, y0, x1, y1, cx, cy, r, where to. 1 = too far apart for any of the four lines through the round thing (they end r or r/2 from its middle). A crossing may lie a thousandth outside of either piece (the engine rounds towards 0); nothing may wrap */
SH_USED SD_NOFP int __cdecl mq_apart(const int* a) { int r = a[6]; if ((unsigned)r > 400) return 0; int x0 = a[0] - a[4], x1 = a[2] - a[4], y0 = a[1] - a[5], y1 = a[3] - a[5]; if ((unsigned)(x0 + 16000) > 32000 || (unsigned)(x1 + 16000) > 32000 || (unsigned)(y0 + 16000) > 32000 || (unsigned)(y1 + 16000) > 32000) return 0;
    int lx = x1 > x0 ? x1 - x0 : x0 - x1, ly = y1 > y0 ? y1 - y0 : y0 - y1, l = lx > ly ? lx : ly, m = r + 4 + (l >> 9);
    int ax = x0 < 0 ? -x0 : x0, ay = y0 < 0 ? -y0 : y0, d = (ax > ay ? ax : ay) + r; if (d * (l > 2 * r ? l : 2 * r) >= 1000000) return 0;
    if ((x0 > m && x1 > m) || (x0 < -m && x1 < -m) || (y0 > m && y1 > m) || (y0 < -m && y1 < -m)) return 1;
    int dx = x1 - x0, dy = y1 - y0, c = x0 * dy - y0 * dx; return (long long)c * c > (long long)(m * m) * (dx * dx + dy * dy); }   /* the whole line passes it */
__attribute__((naked, used)) static void mq_circ_old(void) { __asm__ volatile("jmp *_g_mq_circ_o"); }
SH_USED SD_NOFP int __cdecl mq_circ(const int* a) { if (!mq_apart(a)) return 0; g_mq_n[2]++; if (g_mq_ver) { int o[2]; typedef char (__stdcall *fn)(int, int, int, int, int, int, int, int*); g_mq_n[0]++; if (((fn)g_mq_circ_o)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], o)) { g_mq_n[1]++; sh_note("a line and a round thing", a[0], a[4]); return 0; } } return 1; }
__attribute__((naked)) static void mq_circ_stub(void) { __asm__ volatile("pushl %ecx\n\t leal 8(%esp),%eax\n\t pushl %eax\n\t call _mq_circ\n\t addl $4,%esp\n\t popl %ecx\n\t testl %eax,%eax\n\t je 1f\n\t xorl %eax,%eax\n\t ret $0x20\n1:\n\t jmp *_g_mq_circ_o"); }
/* 0xB0D800, a step against the five sides of the net (within 30 and 35 of its middle). a = side, x0, y0, x1*, y1*, ... */
SH_USED void* g_mq_net_o; typedef char (__thiscall *mq_net_fn)(void*, int, int, int, int, int, int, int, int, int, int);
SH_USED SD_NOFP int __cdecl mq_net(const int* g, const int* a) { int side = (unsigned char)a[0]; if (side > 1) return 0; int b[7] = { a[1], a[2], *(const int*)a[3], *(const int*)a[4], g[12 + side], g[5], 47 }; if (!mq_apart(b)) return 0; g_mq_n[4]++;
    if (g_mq_ver) { int w[4] = { b[2], b[3], *(int*)a[5], *(unsigned short*)a[7] }; g_mq_n[0]++; char r = ((mq_net_fn)g_mq_net_o)((void*)g, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]); if (r || w[0] != *(int*)a[3] || w[1] != *(int*)a[4] || w[2] != *(int*)a[5]) { g_mq_n[1]++; sh_note("a step at the net", a[1], a[2]); } }
    return 1; }
__attribute__((naked)) static void mq_net_stub(void) { __asm__ volatile("pushl %ecx\n\t leal 8(%esp),%eax\n\t pushl %eax\n\t pushl %ecx\n\t call _mq_net\n\t addl $8,%esp\n\t popl %ecx\n\t testl %eax,%eax\n\t je 1f\n\t xorl %eax,%eax\n\t ret $0x28\n1:\n\t jmp *_g_mq_net_o"); }
/* 0xAE0BD0, the direction from one place to another: a table of 220 by 220 tenths, small distances five times as fine */
MQ_PURE int mq_r10(int v) { return (v < 0 ? v - 5 : v > 0 ? v + 5 : 0) / 10; }
MQ_PURE unsigned short mq_dir(int x0, int y0, int x1, int y1) { if (x0 == x1 && y0 == y1) return 0; int dx = x1 - x0, dy = y1 - y0, a = mq_r10(dx), b = mq_r10(dy);
    if (a ? !b && dy && (unsigned)(a + 19) <= 38 : b && dx && (unsigned)(b + 19) <= 38) { a = mq_r10(5 * dx); b = mq_r10(5 * dy); } else if (!a && !b) { int s = 0, t = 0; do { s += 5 * dx; t += 5 * dy; a = mq_r10(s); b = mq_r10(t); } while (!a && !b); }
    return g_mq_tab[a * 220 + b]; }
/* the same as a function of its own, without the jumps on the signs of the two distances, which the processor guesses wrong half of the time. The answer is the 16 bits of AX, as the engine's; what it leaves above them is not part of it. [speed] match_dir=1 */
MQ_PURE int mq_t10(int v) { int s = v >> 31, n = v + ((5 ^ s) - s), q = (int)(((long long)n * 0x66666667) >> 34); return q - (q >> 31); }
SH_USED const unsigned short* g_mq_dtab; SH_USED void* g_mq_dir_o; static unsigned g_mq_dn, g_mq_dbad;
__attribute__((target("no-sse,no-sse2,no-mmx"), noinline)) static int mq_dir_near(int dx, int dy, int a, int b) { if (a ? !b && dy && (unsigned)(a + 19) <= 38 : b && dx && (unsigned)(b + 19) <= 38) return mq_t10(5 * dx) * 220 + mq_t10(5 * dy); if (a || b) return a * 220 + b; unsigned s = 0, t = 0; do { s += 5u * dx; t += 5u * dy; a = mq_t10((int)s); b = mq_t10((int)t); } while (!a && !b); return a * 220 + b; }
SH_USED __attribute__((target("no-sse,no-sse2,no-mmx"))) int __cdecl mq_dir_f(int x0, int y0, int x1, int y1) { int dx = x1 - x0, dy = y1 - y0; if (!(dx | dy)) return 0; int a = mq_t10(dx), b = mq_t10(dy), i = a && b ? a * 220 + b : mq_dir_near(dx, dy, a, b); return g_mq_dtab[i]; }
SH_USED __attribute__((target("no-sse,no-sse2,no-mmx"))) void __cdecl mq_dir_v(int x0, int y0, int x1, int y1, int r) { g_mq_dn++; if ((unsigned short)mq_dir_f(x0, y0, x1, y1) != (unsigned short)r) { g_mq_dbad++; sh_note("direction", x1 - x0, y1 - y0); } }
__attribute__((naked)) static void mq_dir_stub(void) { __asm__ volatile("pushl 8(%esp)\n\t pushl 8(%esp)\n\t pushl %edx\n\t pushl %ecx\n\t call _mq_dir_f\n\t addl $16,%esp\n\t ret"); }   /* ECX, EDX = from, stack = to, the caller takes it back */
__attribute__((naked)) static void mq_dir_vstub(void) { __asm__ volatile("pushl %edx\n\t pushl %ecx\n\t pushl 16(%esp)\n\t pushl 16(%esp)\n\t call *_g_mq_dir_o\n\t addl $8,%esp\n\t popl %ecx\n\t popl %edx\n\t pushl %eax\n\t pushl 12(%esp)\n\t pushl 12(%esp)\n\t pushl %edx\n\t pushl %ecx\n\t call _mq_dir_v\n\t addl $16,%esp\n\t popl %eax\n\t ret"); }
/* is somebody in the way of this step. a = the engine's nine arguments: me, two numbers, x*, y*, speed*, direction*, ... 1 = nobody. The engine looks at each of the ten others within 165 of me; he is in the way only if he is
   within 12 (22 at a stoppage) of me, or his place within 12 of where I want to go, or within a fifth of my speed of it and less than 15 degrees off my direction. The engine asks 0xB226C0 about an opponent on the way there, and the mod's answers inside draw from its own numbers:
   that question is asked as before. Anybody nearer than that: the engine does it all */
/* the engine's 0xB0FCE0 (not on the ice) without the call where the corners are far */
MQ_PURE int mq_off(const unsigned char* g, int x, int y) { int top = WY_I(g, 0x18), bot = WY_I(g, 0x1C), left = WY_I(g, 0x20), right = WY_I(g, 0x24); if (x <= left || y <= top || x >= right || y >= bot) return 1; if ((y > top + 260 && y < bot - 260) || (x > left + 260 && x < right - 260)) return 0; return g_mq_geo((void*)g, x, y, 0) & 255; }
static inline int mq_slider(const unsigned char* pi, int k, signed char* v); static int g_mq_quick; static short g_mq_cs[360][2];
/* certainly 15 degrees or more off the direction dir? The engine's table of directions is coarse for near places (up to 25.4 degrees off), so only what lies more than 45 degrees off is decided here. Every place within the box (165 each way, 13 or more
   away) with every direction was compared with the table: 39 million questions, none decided wrongly, three of four decided */
MQ_PURE int mq_aside(int dx, int dy, int dir) { int c = g_mq_cs[dir][0], s = g_mq_cs[dir][1], dot = dx * c + dy * s, cr = dx * s - dy * c; return dot <= 0 || cr > dot || -cr > dot; }
static int g_mq_pairs;
SH_USED SD_NOFP int __cdecl mq_near(unsigned char* e, const int* a) { const unsigned char* me = (const unsigned char*)a[0]; int mx = WY_I(me, 0x10), my = WY_I(me, 0x14), n = 0, side = me[0x664], live = e[0x1734]; void* ask[12];
    if ((unsigned)(mx + 100000) > 200000 || (unsigned)(my + 100000) > 200000) return 0;
    unsigned lim = 0; int dir = 0, px = 0, py = 0;
    unsigned char* box[13]; int nb = 0; const unsigned bx = (unsigned)mx - 165, by = (unsigned)my - 165;
    if (g_mq_pairs) { static int away[8] = { 0, 0, 0, 0, 0x40000000, 0x40000000 }; static const int lim4[4] __attribute__((aligned(16))) = { (int)0x8000014A, (int)0x8000014A, (int)0x8000014A, (int)0x8000014A };   /* two men at a time: his place less the corner of the box, beyond 330 either way = out. xmm0 and xmm1 are put back. [speed] match_pairs=1 */
        unsigned char** v = (unsigned char**)(e + 0x24C8) + (side ? 6 : 0); unsigned char x01[32]; __asm__ volatile("movups %%xmm0,(%0)\n\t movups %%xmm1,16(%0)\n\t movd %1,%%xmm0\n\t movd %2,%%xmm1\n\t punpckldq %%xmm1,%%xmm0\n\t punpcklqdq %%xmm0,%%xmm0" : : "r"(x01), "r"(bx + 0x80000000u), "r"(by + 0x80000000u) : "memory");
        for (int k = 0; k < 2; k++, v += side ? -6 : 6) for (int i = 0; i < 6; i += 2) { unsigned char *q = v[i], *w = v[i + 1]; if (!q) q = (unsigned char*)away; if (!w) w = (unsigned char*)away; int m; __asm__("movq 0x10(%1),%%xmm1\n\t movhps 0x10(%2),%%xmm1\n\t psubd %%xmm0,%%xmm1\n\t pcmpgtd %3,%%xmm1\n\t movmskps %%xmm1,%0" : "=r"(m) : "r"(q), "r"(w), "m"(*(const int(*)[4])lim4), "m"(*(const int(*)[6])q), "m"(*(const int(*)[6])w));
            box[nb] = q; nb += !(m & 3); box[nb] = w; nb += !(m & 12); }
        __asm__ volatile("movups (%0),%%xmm0\n\t movups 16(%0),%%xmm1" : : "r"(x01), "m"(x01)); }
    else if (g_wy_q) { unsigned ax = (unsigned)mx - 256, ay = (unsigned)my - 256; unsigned char** v = (unsigned char**)(e + 0x24C8) + (side ? 6 : 0); __asm__ volatile("" : "+m"(ax), "+m"(ay));   /* a wider box (256) with one comparison instead of two; the right one is asked below. [speed] match_quick=1 */
        for (int k = 0; k < 2; k++, v += side ? -6 : 6) for (int i = 0; i < 6; i++) { unsigned char* he = v[i]; if (!he) continue; box[nb] = he; nb += (((unsigned)WY_I(he, 0x10) - ax) | ((unsigned)WY_I(he, 0x14) - ay)) < 512; } }
    else for (int k = 0; k < 2; k++) { unsigned char** v = (unsigned char**)(e + 0x24C8) + 6 * (k ? side == 0 : side); for (int i = 0; i < 6; i++) { unsigned char* he = v[i]; if (!he) continue; box[nb] = he; nb += ((unsigned)WY_I(he, 0x10) - bx <= 330) & ((unsigned)WY_I(he, 0x14) - by <= 330); } }
    for (int k = 0; k < nb; k++) { unsigned char* he = box[k]; if (he == me) continue; { int hx = WY_I(he, 0x10), dx = hx - mx, hy = WY_I(he, 0x14), dy = hy - my; if ((unsigned)(dx + 165) > 330 || (unsigned)(dy + 165) > 330) continue;
        if (!lim) { px = *(const int*)a[3]; py = *(const int*)a[4]; int s = *(const int*)a[5] / 10; if (s < 1) s = 1; if (s > 1000) return 0; s *= 2; if (s < 12) s = 12; lim = (unsigned)(s + 1) * (unsigned)(s + 1); dir = *(const unsigned short*)a[6]; }
        unsigned gx = (unsigned)hx - px, gy = (unsigned)hy - py; unsigned gap = gx * gx + gy * gy; int quick = (unsigned)(dx * dx + dy * dy) >= 13 * 13 && gap >= 13 * 13, opp = side != he[0x664];
        if (quick && gap < lim && !(g_mq_quick && dir < 360 && mq_aside(dx, dy, dir))) { short v = (short)(mq_dir(mx, my, hx, hy) - dir); if (v > 180) v -= 360; else if (v < -180) v += 360; if (v < 15 && v > -15) quick = 0; }
        if (quick && live && (!opp || *(unsigned char**)(*(unsigned char**)(he + 0x24) + 0x9F4) == he)) continue;
        if (quick && !live && (*(unsigned char* const*)(me + 0x694) == he || WY_I(he, 0x1C))) continue;
        if (g_mq_quick && quick && live && g_mq_plain) { signed char v; if (!mq_slider(he + 0x798, 0, &v)) v = g_sy_sl(he + 0x798, 0, 0); if (!v) continue; }   /* no instruction for Mentality: he is not asked, wherever he is */
        if (g_mq_quick ? mq_off(e + 0x1808, hx, hy) : g_mq_geo(e + 0x1808, hx, hy, 0)) continue;   /* behind the boards */
        if (!quick || !live) return 0; if (!g_mq_plain || g_sy_sl(he + 0x798, 0, 0)) ask[n++] = he; } }   /* no instruction for Mentality: nothing is drawn in there */
    g_mq_n[3]++; if (g_mq_ver) { g_mq_who = (unsigned char*)1; return 0; }
    for (int i = 0; i < n; i++) g_mq_ask(ask[i], WY_I(e, 0x1FD0)); return 1; }
SH_USED SD_NOFP void __cdecl mq_near_v(int r, const int* a, const int* was) { g_mq_n[0]++; if ((r & 255) || *(int*)a[3] != was[0] || *(int*)a[4] != was[1] || *(int*)a[5] != was[2]) { g_mq_n[1]++; sh_note("somebody in the way", WY_I(a[0], 0x50), r); } }
typedef int (__thiscall *mq_near_fn)(void*, int, int, int, int, int, int, int, int, int);
/* verify: the engine answers, and has to say no whenever it would not have been asked */
SH_USED SD_NOFP int __cdecl mq_near_c(unsigned char* e, const int* a) { if (!g_mq_ver) return mq_near(e, a); g_mq_who = 0; mq_near(e, a); int no = g_mq_who != 0, was[3] = { *(int*)a[3], *(int*)a[4], *(int*)a[5] }; int r = ((mq_near_fn)g_mq_near_o)(e, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]); if (no) mq_near_v(r, a, was); return r & 255 ? 3 : 2; }
__attribute__((naked)) static void mq_near_stub(void) { __asm__ volatile("pushl %ecx\n\t leal 8(%esp),%eax\n\t pushl %eax\n\t pushl %ecx\n\t call _mq_near_c\n\t addl $8,%esp\n\t popl %ecx\n\t testl %eax,%eax\n\t je 1f\n\t andl $1,%eax\n\t cmpb $0,_g_mq_v1\n\t jne 2f\n\t xorl %eax,%eax\n2:\n\t ret $0x24\n1:\n\t jmp *_g_mq_near_o"); }
/* 0xB28877 .. 0xB288E7: the step that is ready (x EDI, y ESI, stop byte, speed ECX, two directions) */
SH_USED unsigned char g_mq_v1;
SH_USED SD_NOFP void __cdecl mq_step_v(const int* s, const int* l) { g_mq_n[0]++; for (int i = 0; i < 5; i++) if (s[i] != l[i]) { g_mq_n[1]++; sh_note("a step", i, s[i]); return; } }
__attribute__((naked)) static void mq_step_stub(void) { __asm__ volatile(
    "movw 0x34(%esp),%ax\n\t movl 0x88(%esp),%ebx\n\t movzwl %ax,%edx\n\t movl %eax,0x84(%esp)\n\t movw %bp,%ax\n\t shll $16,%ebp\n\t orl %ebp,%edx\n\t movl 0x1c(%esp),%ebp\n\t movw %ax,0x32(%esp)\n\t movl %edx,0xa8(%esp)\n\t"
    "movswl %bx,%eax\n\t incl %ebx\n\t leal (%eax,%eax,4),%eax\n\t movl %edi,0x98(%esp)\n\t movl %esi,0x9c(%esp)\n\t movl %ecx,0xa4(%esp)\n\t movl %edi,0x20(%esp)\n\t movl %esi,0x24(%esp)\n\t"
    "movl %edi,0x88(%ebp,%eax,4)\n\t movl %esi,0x8c(%ebp,%eax,4)\n\t movl %ecx,0x94(%ebp,%eax,4)\n\t movl %edx,0x98(%ebp,%eax,4)\n\t movl 0xa0(%esp),%edx\n\t movl %edx,0x90(%ebp,%eax,4)\n\t movl 0xa8(%esp),%edx\n\t"
    "cmpb $0,_g_mq_v1\n\t je 1f\n\t pushl %eax\n\t pushl %ecx\n\t pushl %edx\n\t leal 0x88(%ebp,%eax,4),%eax\n\t pushl %eax\n\t leal 0xa8(%esp),%eax\n\t pushl %eax\n\t call _mq_step_v\n\t addl $8,%esp\n\t popl %edx\n\t popl %ecx\n\t popl %eax\n1:\n\t jmp *_g_mq_step_go"); }
/* 0xB2895A .. 0xB28989: the end of the list. EAX = its place */
__attribute__((naked)) static void mq_end_stub(void) { __asm__ volatile(
    "movl $-1,0x98(%esp)\n\t movl $-1,0x9c(%esp)\n\t leal (%eax,%eax,4),%eax\n\t movl %edx,0x98(%ebp,%eax,4)\n\t movl $-1,0x88(%ebp,%eax,4)\n\t movl $-1,0x8c(%ebp,%eax,4)\n\t movl 0xa0(%esp),%ecx\n\t movl %ecx,0x90(%ebp,%eax,4)\n\t movl 0xa4(%esp),%ecx\n\t movl %ecx,0x94(%ebp,%eax,4)\n\t"
    "jmp *_g_mq_end_go"); }
/* a man's instruction: the engine's 0xB1B9B0 when it has been set for the man himself, which is nearly always. benchcalls.inc asks here first; 0 = ask the engine */
static inline int mq_slider(const unsigned char* pi, int k, signed char* v) { const unsigned char* p = *(unsigned char* const*)pi; int ix = (signed char)p[0x667]; const unsigned char* T = *(unsigned char* const*)(*(unsigned char* const*)(p + 0x24) + 4 * p[0x664] + 0x24F8); if (!T[ix + 0x4C24A]) return 0; *v = (signed char)T[ix * 10 + (signed char)k + 0x4C490]; return 1; }
/* after the hooks of systems.inc and benchcalls.inc are in: is what they call the engine's own? */
static signed char __fastcall bc_slider(unsigned char* pi, void* edx, int k); static signed char __fastcall sy_slider(unsigned char* pi, void* edx, int k);
/* specialteams.inc put its own function in front of the other two (v1.87 and later), and since then this test said no and both short cuts were off ("instructions asked as before" in the log). Its function passes everything on and only adds to
   three of the instructions (8, 4, 3) of a man on a special team: no random number, nothing on Mentality. So what is behind it is looked at. [speed] match_plain=1 */
static signed char (__fastcall *g_sq_sl)(void*, void*, int); static signed char __fastcall sq_slider(unsigned char* pi, void* edx, int k);
static int mq_is_plain(void) { static const unsigned char t[7] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0xE9 }; const unsigned char* q = (const unsigned char*)g_sy_sl; const unsigned char *h = VA(0xB1B9B0), *to = h[0] == 0xE9 ? h + 5 + *(const int*)(h + 1) : 0; if (to == (const unsigned char*)sq_slider && sh_on("match_plain")) to = (const unsigned char*)g_sq_sl; return g_ini[0] && q && (to == (const unsigned char*)bc_slider || to == (const unsigned char*)sy_slider) && !memcmp(q, t, 7) && q + 11 + *(const int*)(q + 7) == VA(0xB1B9B6); }
static signed char __fastcall gs_slider(unsigned char* pi, void* edx, int k);
/* the three functions in front of a man's instruction in one (specialteams.inc) */
static signed char (__fastcall *g_tg_sl)(void*, void*, int);
static int mq_one(void) { unsigned char* h = VA(0xB1B9B0); if (!g_mq_sl || !sh_on("match_sliders") || h[0] != 0xE9 || h + 5 + *(int*)(h + 1) != (unsigned char*)sq_slider || (void*)g_sq_sl != (void*)bc_slider || (void*)g_tg_sl != (void*)sy_slider) return 0; int rel = (int)((unsigned char*)gs_slider - (h + 5)); return sh_write(h + 1, (unsigned char*)&rel, 4); }
static void speed_game_late(void) { if (!mq_is_plain()) { logf_("speed game: instructions asked as before"); return; } g_mq_plain = sh_on("match_near"); g_mq_quick = sh_on("match_spot"); for (int i = 0; i < 360; i++) { double a = i * 3.14159265358979323846 / 180, x = 1024 * cos(a), y = 1024 * sin(a); g_mq_cs[i][0] = (short)(x < 0 ? x - .5 : x + .5); g_mq_cs[i][1] = (short)(y < 0 ? y - .5 : y + .5); } g_mq_sl = sh_on("match_orders"); int one = mq_one(); logf_("speed game: instructions read directly %d, nobody asked for nothing %d, in one step %d", g_mq_sl, g_mq_plain, one); }
static void speed_game_install(void) { g_mq_notes = g_ini[0] ? GetPrivateProfileIntA("speed", "match_notes", 1, g_ini) != 0 : 1; if (!g_ini[0]) return; g_mq_ver = g_wy_ver; g_mq_v1 = (unsigned char)(g_mq_ver != 0); int on[7] = { 0 };
    static const unsigned char l[5] = { 0x83,0xEC,0x2C,0x8B,0x01 }, c[7] = { 0x83,0xEC,0x4C,0x8B,0x44,0x24,0x50 }, n[7] = { 0x83,0xEC,0x30,0x8B,0x44,0x24,0x54 },
        s[12] = { 0x66,0x8B,0x44,0x24,0x34,0x8B,0x9C,0x24,0x88,0,0,0 }, s1[8] = { 0x0F,0x11,0x84,0x85,0x88,0,0,0 }, s2[14] = { 0x89,0x94,0x85,0x98,0,0,0,0x8B,0x84,0x24,0x90,0,0,0 }, z[11] = { 0xC7,0x84,0x24,0x98,0,0,0,0xFF,0xFF,0xFF,0xFF }, z1[11] = { 0x89,0x94,0x85,0x98,0,0,0,0x5F,0x5E,0x5D,0xB0 };
    if (sh_on("match_lines")) { on[0] = (g_mq_line_o = detour(0x70FF10, l, 5, (void*)mq_line_stub, "speed: two lines (0xB0FF10)")) != 0; { static const unsigned char t[7] = { 0x83,0xEC,0x64,0x8B,0x44,0x24,0x7C }; on[6] = (g_mq_net_o = detour(0x70D800, t, 7, (void*)mq_net_stub, "speed: a step at the net (0xB0D800)")) != 0; }
        on[1] = (g_mq_circ_o = detour(0x70F610, c, 7, (void*)mq_circ_stub, "speed: a line and a round thing (0xB0F610)")) != 0; }
    if (sh_on("match_near")) { g_mq_tab = (const unsigned short*)VA(0xFBD3DC); g_mq_geo = (mq_geo_fn)VA(0xB0FCE0); g_mq_ask = (mq_ask_fn)VA(0xB226C0); on[2] = (g_mq_near_o = detour(0x6E2090, n, 7, (void*)mq_near_stub, "speed: somebody in the way (0xAE2090)")) != 0; }
    g_mq_pairs = sh_on("match_pairs") && sh_on("match_quick");
    int dirs = 0; if (sh_on("match_dir")) { static const unsigned char t[7] = { 0x83,0xEC,0x08,0x8B,0x44,0x24,0x0C }; g_mq_dtab = (const unsigned short*)VA(0xFBD3DC); dirs = (g_mq_dir_o = detour(0x6E0BD0, t, 7, g_mq_ver ? (void*)mq_dir_vstub : (void*)mq_dir_stub, "speed: direction (0xAE0BD0)")) != 0; }
    if (sh_on("match_copy") && !memcmp(VA(0xB28877), s, 12) && !memcmp(VA(0xB288D9), s1, 8) && !memcmp(VA(0xB288E1), s2, 14) && !memcmp(VA(0xB2895A), z, 11) && !memcmp(VA(0xB28983), z1, 11)) { g_mq_step_go = VA(0xB288E8); g_mq_end_go = VA(0xB2898A); on[4] = sh_jmp(VA(0xB28877), (void*)mq_step_stub, 5); on[5] = sh_jmp(VA(0xB2895A), (void*)mq_end_stub, 8); }
    logf_("speed game: lines %d, net %d, round things %d, in the way %d, direction %d, steps %d/2, notes %s, verify %d", on[0], on[6], on[1], on[2], dirs, on[4] + on[5], g_mq_notes ? "only for research" : "always", g_mq_ver); speed_game_late(); }

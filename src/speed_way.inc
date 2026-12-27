/* Sim speed, part "way" (out/SPEED13_MAP.md): 0xB26AE0, the way of a skater to where he wants to be, the whole function in C. It was the largest single piece of a detailed game (13%). Step by step the engine's own arithmetic (whole numbers only),
   same questions to the rink in the same order; the list at player+0x88, its end time and the few things it writes into him are the same. Called through speed_plan.inc only (g_wy_plan), with its limit of steps (g_wy_lim). No xmm register but xmm0 is used, the engine's own version uses xmm0 and xmm1.
   [speed] match_way=1 (needs match_plan=1); match_verify=1: the engine works every way out as well and its own is kept */
typedef void (__thiscall *wz_spot_fn)(void*, int, int*, int*); typedef void (__thiscall *wz_in_fn)(void*, int*, int*, int); typedef char (__thiscall *wz_beh_fn)(void*, int, int); typedef char (__thiscall *wz_end_fn)(void*, int);
typedef char (__thiscall *wz_net_fn)(void*, int, int, int, int, int, void*); typedef void (__thiscall *wz_rnd_fn)(void*, int, int, int, int, int*, int*, int); typedef char (__thiscall *wz_at_fn)(void*, int, int, int); typedef char (__thiscall *wz_cut_fn)(void*, int, int, int, int, int, int, int);
typedef int (__thiscall *wz_side_fn)(void*, int);
static struct { wz_spot_fn spot; wz_in_fn in; wz_beh_fn beh; wz_end_fn end; wz_net_fn net; wz_rnd_fn rnd; wz_at_fn at; wz_cut_fn cut; wz_side_fn side; void* pol; wy_seg_fn seg; const int *tx, *ty; const unsigned short* dir; } g_wz; static unsigned g_wz_n[2];
#define WC_NONE (-666)
MQ_PURE int wz_wrap(int v) { v = (short)v; return v > 180 ? (short)(v - 360) : v < -180 ? (short)(v + 360) : v; }       /* the shorter way round */
MQ_PURE int wz_norm(int v) { v = (short)v; if ((unsigned)v < 360) return v; v %= 360; return v < 0 ? v + 360 : v; }       /* 0..359 */
MQ_PURE int wz_max(int a, int b) { return a > b ? a : b; }
MQ_PURE int wz_dist(int dx, int dy) { int r = dx * dx + dy * dy; if ((unsigned)r >= 0x1000000) return 4095; __asm__ volatile("xorps %%xmm0,%%xmm0\n\t cvtsi2ss %1,%%xmm0\n\t sqrtss %%xmm0,%%xmm0\n\t cvttss2si %%xmm0,%0" : "=r"(r) : "r"(r)); return r; }
MQ_PURE int wz_dir(int x0, int y0, int x1, int y1) { int dx = x1 - x0, dy = y1 - y0; if (!(dx | dy)) return 0; int a = mq_t10(dx), b = mq_t10(dy); return g_wz.dir[a && b ? a * 220 + b : mq_dir_near(dx, dy, a, b)]; }
MQ_PURE int wz_slow(int s, int t) { if (s <= 0x14A) return s; return t > 90 ? s / 10 : t > 60 ? s / 3 : t > 45 ? s / 2 : t > 30 ? s * 3 / 4 : t > 15 ? s * 9 / 10 : s; }      /* 0xB289A0: slower in a turn */
/* where he should look when he is there. 0 = the flags say nothing */
static SD_NOFP int wz_look(unsigned char* p, unsigned char* e, int* g, int fl, int h, int h2, int x, int y, int look) { int X, Y; if (fl & 0x8000) return wz_dir(x, y, g[12 + h2], g[5]); if (fl & 0x4000) return wz_dir(x, y, g[12 + h], g[5]);
    if (fl & 0x800) { X = Y = -1; g_wz.spot(g, e[0x174C], &X, &Y); return wz_dir(x, y, X, Y); } if (fl & 0x1000) return wz_dir(x, y, g[12 + (p[0x664] == 0)], g[5]); if (fl & 0x2000) return wz_norm(wz_dir(x, y, g[4], g[5]) + 180); return look; }
MQ_PURE void wz_pol(int* out, int dir, int x, int y) { void* f = g_wz.pol; __asm__ volatile("pushl $0\n\t pushl %5\n\t pushl %4\n\t pushl %3\n\t call *%2\n\t addl $16,%%esp" : "+c"(out), "+d"(dir), "+a"(f) : "S"(x), "D"(y), "i"(82) : "memory", "cc"); }      /* 0xAE0D50: the place 82 away in that direction; the caller takes the four values back */
/* one step against boards, corners and nets */
static SD_NOFP int wz_seg(int* g, int x, int y, int z, int* nx, int* ny, int* z0, int* d2, int* z1, int* z2, unsigned char* me) { int a[12] = { x, y, z, (int)nx, (int)ny, (int)z0, (int)d2, (int)z1, (int)z1, (int)z2, 1, (int)me }; return g_wy_seg_on && wy_seg(g, a) ? 0 : g_wz.seg(g, 0, x, y, z, nx, ny, z0, (unsigned short*)d2, z1, z1, z2, 1, me) & 255; }
/* what the rest of a way depends on. For a short way it stays in the unused end of his list (steps 58 to 62; 70 to 74 hold wy_t, the place and the times of the start), so the next step is worked out from the last one and not all of them again */
typedef struct { int fl, fast, unit, tx, ty, ox, oy, look, turn_to, look0; signed char n, w, still, count, end, on, slide, coast, snap, brake, h, h2, glide; int wx[4], wy[4]; } wz_t;
#define WZ_S(p) ((wz_t*)((p) + 0x500))
#define WZ_MAX 56      /* with the end mark at step 56 the list ends at +0x4FC */
/* the steps from number i on, up to g_wy_lim of them. x .. face = how he stands after the step before */
static SD_NOFP void wz_go(unsigned char* p, wz_t* S, int i, int x, int y, int spd, int dir, int face, int now) { unsigned char *e = *(unsigned char**)(p + 0x24), *me = p[4] == 1 ? p : 0; int* g = (int*)(e + 0x1808); const int fl = S->fl, fast = S->fast, p1c = WY_I(p, 0x1C), pdir = WY_W(p, 0x20), acc0 = (short)WY_W(p, 0x44), stop0 = p[0x2B];
    signed char hits = 0; int bounce = 0, i_ok = 1, D; const int st7 = e[0x1745] == 7, lim = g_wy_lim, *TX = g_wz.tx, *TY = g_wz.ty; int* L = (int*)(p + 0x88);
    /* out in the middle nothing can be in the way (wy_mid) */
    const int px0 = WY_I(p, 0x10), lo = g[12] + 60, hi = g[13] - 60, lo2 = wz_max(lo, g[8] + 260), hi2 = hi < g[9] - 260 ? hi : g[9] - 260, mid = g_wy_seg_on && g_wy_q && !g_wy_ver && me && !(p[0x66A] & 1) && px0 > lo && px0 < hi;
    for (;;) { int sp = spd, nigh = 0, reach, ok1 = 1, ok2 = 1, slow = 0, now_dir = dir, want; if (S->n && S->w != S->n) { S->tx = S->wx[S->w]; S->ty = S->wy[S->w]; }
        if (st7 && i >= 15) break; if (i >= lim) { g_wy_hit = 1; break; } if (S->still > 25) break;
        int b2 = (signed char)p[0x2B]; if (b2 < -1 && spd > 0) { want = dir; slow = 1; } else { want = S->tx == -1 && S->ty == -1 ? pdir : wz_dir(x, y, S->tx, S->ty); if (b2 <= -1) S->coast = 1; }
        D = S->tx != -1 && S->ty != -1 ? wz_dist(S->tx - x, S->ty - y) : 0; if (!spd && !D) { want = dir; S->on = 1; }
        int off = wz_wrap(dir - want); if (off < 0) off = -off;
        if ((fl & 0x80000) && i_ok && off < 15 && D > S->unit * 5) { nigh = 1; want = wz_norm(wz_wrap(want - dir) >= 0 ? want + 45 : want - 45); }
        if (hits > 10) { want = wz_dir(x, y, g[4], g[5]); bounce = 0; }
        int move;       /* now_dir = where he heads after this step, move = the direction of the step itself */
        if (!bounce && (dir == want || ((fl & 1) && spd < fast))) move = dir;
        else { int m = 18;
            if (spd < 990 && (fl & 0x300000)) m = 360; else if (spd < 1650 && D <= S->unit * 3) m = 90; else if (spd <= 52) m = 90; else if (spd < 990) m = 45; else if (nigh || spd < 1650) m = 24; else if (spd >= 2310) m = 12;
            if ((fl & 0x1000000) && spd >= 1650 && !nigh && m > 18) { m = 18; slow = 1; }
            if (fast < spd && !hits) { if (fast < 990) m = 6; else if (fast < 1650) m = 12; }
            int t = wz_wrap(want - dir); if (t > 0) { if (m > t) m = t; now_dir = (dir + m) & 65535; } else if (t < 0) { if (m > -t) m = -t; now_dir = (dir - m) & 65535; }
            if (bounce) now_dir = wz_norm(bounce + dir);
            move = spd > 1650 && !bounce ? wz_norm(wz_wrap(now_dir - dir) / 2 + dir) : wz_norm(now_dir); now_dir = wz_norm(now_dir); ok1 = 0; }
        int turn = wz_wrap(now_dir - dir); if (turn < 0) turn = -turn;
        if ((fl & 4) && off >= 90) { sp = wz_max(spd - 0xCE4, 0); S->brake = 1; }
        if (sp < fast && D > S->unit && off < 90 && !S->on && !slow && !S->brake) { int a = acc0; if (S->coast) a = sp >= 990 ? 0 : a / 3; if (sp <= 990 || turn < 45) { if (sp <= 52) a /= 2; sp += a; if (fast < sp) sp = fast; } }
        if (turn) sp = wz_slow(sp, turn); if ((fl & 4) && sp <= 0) S->brake = 0;
        if (sp >= fast && p1c < fast) sp = fast; else if (sp < 0) sp = 0;
        int u = wz_max(sp / 50, 1), last = S->w == S->n;
        reach = 0; if (D <= wz_max(u, 10) || ((fl & 0x800000) && D < 99)) { if (last) S->on = S->end = 1; reach = !last; if (!turn && D && D < 33) { sp = D * 50; if (sp > fast) sp = fast; } }
        if ((fl & 0x400000) && last) { if (D < u * 2 && sp) { S->on = 1; sp = D / 2 * 50; } if (S->end && sp > 0) sp = D * 50; }
        if ((fl & 0x4000000) && (S->end || (sp > 990 && turn < 180))) { p[0x2B] = 0xFE; if (S->end && sp > 0) sp = D * 50; }
        int s2 = wz_max(sp / 50, 1); S->unit = s2;
        if (last) { if (fl & 0x10000) { if (D <= s2 * 3) S->on = 1; if (D <= s2) { S->on = S->slide = 1; S->unit = D; } } else if (fl & 0x20000) { if (D < s2 * 3 / 2) S->on = 1; else if (D < s2) S->on = S->slide = 1; } else if (fl & 0x40000) { if (D < s2 * 3 / 2) S->on = 1; } }
        if (sp < 0) sp = 0;
        /* where he looks */
        int f = face; if (fl & 0x100000) { f = now_dir; if ((me && (me[0x66A] & 1)) || sp > 330 || fast <= 990 || ((S->h ? px0 >= g[15] : px0 <= g[14]) && e[0xA9D])) f = wz_norm(move + 180); }
        if (S->end) { S->look = wz_look(p, e, g, fl, S->h, S->h2, x, y, S->look); if (S->look != WC_NONE) f = S->look; else if (S->look0 > -1) f = S->look0; }
        else if (S->turn_to != WC_NONE) f = S->turn_to; else if (fl & 0x7F0) f = fl & 0x10 ? 270 : fl & 0x40 ? 90 : fl & 0x20 ? 180 : fl & 0x80 ? 0 : f; else if (fl & 0x200000) f = face; else if ((short)f == face) f = now_dir;
        f = (short)f; int nf = face;
        if (f == face) { if (fl & 8) S->end = ok1 = 1; }
        else { int t = wz_wrap(f - face), m = 90; if (t > 0) { if (m > t) m = t; nf = face + m; } else if (t < 0) { if (m > -t) m = -t; nf = face - m; } nf = wz_norm(nf); if (nf != f) ok2 = S->end && (fl & 0x810000) == 0x800000 ? wz_wrap(now_dir - nf) <= 15 : 0; }
        int ang = wz_norm(move), nx = x + (int)((unsigned)TX[ang] * (unsigned)sp) / 5000, ny = y + (int)((unsigned)TY[ang] * (unsigned)sp) / 5000;
        if (((fl & 0x4400000) || sp <= 330) && S->unit == D) { nx = S->tx; ny = S->ty; S->snap = 1; }
        if (!(mid && x > lo && x < hi && nx > lo2 && nx < hi2 && ny > g[6] && ny < g[7])) {
            int z0 = 0, z1 = 0, z2 = 0, d2 = move & 65535;
            int r = wz_seg(g, x, y, 0, &nx, &ny, &z0, &d2, &z1, &z2, me), soft = r >= 1 && r <= 8; if (S->count >= 10 && !soft) r = S->count = 0;
            if (r) { if (soft) hits++; else S->count++;       /* he is against the boards (1..8) or a net: turned by 30 more, tried again from the same place */
                if (S->end && (fl & 0x10000) && D <= S->unit) { nx = S->tx; ny = S->ty; sp = 0; }
                else { short b = (short)bounce; bounce = b > 0 ? b + 30 : b < 0 ? b - 30 : wz_wrap(d2 - move) < 0 ? -30 : 30; bounce = (short)bounce;
                    if (!soft) { if (S->count >= 5) { if (y < g[5]) y--; if (x > g[5]) y++; int q = g[x > g[4] ? 13 : 12]; if (x >= q || --x >= q) x++; } }       /* x against the middle of y: the engine's own */
                    else if (hits >= 5) { x += (x < g[4]) - (x > g[4]); y += (y < g[5]) - (y > g[5]); }
                    if (!S->end) i_ok = 0; continue; } } }
        bounce = 0; hits = 0; sp -= p[0x2B] ? 214 : 11; sp -= sp * 250 / 10000; if (sp < 0) sp = 0;
        if (S->slide) sp = !S->snap && sp > 52 ? wz_max(sp - 3300, 52) : wz_max(sp - 3300, 0);
        if (reach && ++S->w == S->n) { S->n = S->w = 0; S->tx = S->ox; S->ty = S->oy; }
        spd = sp; if (nx == x && ny == y) S->still++; else S->still = 0; dir = now_dir & 65535; face = (short)nf; x = nx; y = ny; int* s = L + 5 * i; s[0] = x; s[1] = y; s[2] = stop0; s[3] = spd; s[4] = dir | face << 16; i++; now += 200; i_ok = 1;
        if (S->end && ok2 && (ok1 || !(fl & 0x400000))) break; }
    WY_I(p, 0x80) = now; if (i < 74) { int* s = L + 5 * i; s[0] = s[1] = -1; s[2] = stop0; s[3] = spd; s[4] = dir | face << 16; } }
static SD_NOFP char __fastcall wz_plan(unsigned char* p, int edx, int fast, int ax, int ay, int look0, int fl, int unused) { (void)edx; (void)unused; wz_t st, *S = g_wy_lim <= WZ_MAX ? WZ_S(p) : &st;
    unsigned char *e = *(unsigned char**)(p + 0x24), *me = p[4] == 1 ? p : 0; int* g = (int*)(e + 0x1808); const int ox = ax, oy = ay; int h = me ? (e[0x173A] ? p[0x664] != 0 : p[0x664] == 0) : 0, h2 = me ? !h : 0;
    p[0x78] = 1; if (ax != -1 && ay != -1) g_wz.in(g, &ax, &ay, 15);
    int tx = ax, ty = ay, now = WY_I(e, 0x172C); WY_I(p, 0x7C) = now; WY_W(p, 0x84) = 0; const int spd = WY_I(p, 0x1C), x = WY_I(p, 0x10), y = WY_I(p, 0x14), dir = WY_W(p, 0x20), face = (short)WY_W(p, 0x2C);
    int unit = wz_max(spd / 50, 1), D = ax != -1 && ay != -1 ? wz_dist(ax - x, ay - y) : 0, look = WC_NONE, turn_to = WC_NONE; look0 = (short)look0;       /* look = when he is there, turn_to = on the way */
    if (fl & 0x100) { int qx = WY_I(e, 0x1FD0); turn_to = wz_dir(x, y, qx, WY_I(e, 0x1FD4)); if (me && (p[0x66A] & 1) && WY_I(e, 0x9F4) && g_wz.beh(g, h2, qx)) turn_to = ay > g[5] ? 90 : 270; }
    else if (fl & 0x200) turn_to = wz_dir(x, y, g[12 + h], g[5]); else if (fl & 0x400) turn_to = wz_dir(x, y, g[12 + !h], g[5]);
    if (fl & 0x800) { int X = -1, Y = -1; g_wz.spot(g, e[0x174C], &X, &Y); look = ax == X && ay == Y && me ? (g_wz.end(e, p[0x664]) & 255) == 1 ? 0 : 180 : wz_dir(ax, ay, X, Y); turn_to = WC_NONE; }
    if (fl & 8) look = turn_to = wz_dir(x, y, ax, ay);
    const int there = x == ax && y == ay; if (there) { fast = 0; look = wz_look(p, e, g, fl, h, h2, x, y, look); }
    if (look0 != WC_NONE) { if (fl & 0x200000) turn_to = look0; look = look0; }
    int looks = (turn_to == WC_NONE || face == (short)turn_to) && (look == WC_NONE || face == (short)look);
    if (there && looks) { if (fl & 0x30000) WY_I(p, 0x1C) = wz_max(spd - 0xCE4, 0); if (fl & 0x4000000) p[0x2B] = 0xFE; WY_I(p, 0x80) = WY_I(p, 0x7C); return 1; }
    if ((fl & 0xC00000) == 0xC00000) fl &= ~0x800000;
    if ((fl & 0x800000) && looks && D <= 99 && spd <= 990) { if (fl & 0x4000000) p[0x2B] = 0xFE; WY_I(p, 0x80) = WY_I(p, 0x7C); if (fl & 0x30000) WY_I(p, 0x1C) = spd / 2; return 1; }
    if (D < 33) fl |= 0x200000; if ((fl & 0x200000) && fast > 1650) fast = 1650;
    if (D <= 99 && spd > 1650 && (fl & 0x1000000) && ax != -1 && ay != -1) { int t = wz_wrap(wz_dir(x, y, ax, ay) - dir); if (t >= 90 || t <= -90) fl |= 4; }
    S->brake = (fl & 4) && spd > 52; int n = 0, *wx = S->wx, *wy = S->wy;       /* places on the way (round the net, a circle) */
    if (x <= g[14] || x >= g[15]) { int mid = g[4], big = x >= mid, go = 0;
        if (g_wz.net(g, big, x, y, tx, ay, g)) go = 1; else if (me && !(p[0x66A] & 1) && *(unsigned char**)(e + 0x9F4) != p && g_wz.cut(g, big, WY_I(p, 0x10), WY_I(p, 0x14), ax, ay, 1, 0)) go = 2;
        if (go) { int X = ax, Y = ay, px = WY_I(p, 0x10), py = WY_I(p, 0x14); g_wz.rnd(g, big, WY_W(p, 0x20), px, py, &X, &Y, me && (p[0x66A] & 1)); if (g_wz.at(g, big, px, py)) { wx[0] = go == 1 ? x < mid ? g[8] + 260 : g[9] - 260 : g_wz.side(g, big); wy[0] = g[5]; n = 1; } wx[n] = X; wy[n++] = Y; } }
    if (fl & 0x800) { int X[2], Y; g_wz.spot(g, e[0x174C], &Y, &X[0]); if (D >= 164 && !(me && (p[0x66A] & 1))) { wz_pol(X, wz_norm(look + 180), ax, ay); g_wz.in(g, &X[0], &X[1], 13); wx[n] = X[0]; wy[n++] = X[1]; } }
    S->fl = fl; S->fast = fast; S->unit = unit; S->tx = tx; S->ty = ty; S->ox = ox; S->oy = oy; S->look = look; S->turn_to = turn_to; S->look0 = look0; S->n = n; S->w = S->still = S->count = S->end = S->on = S->slide = S->coast = S->snap = S->glide = 0; S->h = h; S->h2 = h2;
    wz_go(p, S, 0, x, y, spd, dir, face, now); return 1; }
/* 0xB26140, he glides on until he stands (at most 15 steps): the same in C, and as with the ways only the first step at once. [speed] match_glide=1 */
static SD_NOFP void wz_slide(unsigned char* p, wz_t* S, int i, int x, int y, int spd, int dir, int face, int now) {
    unsigned char *e = *(unsigned char**)(p + 0x24), *me = p[4] == 1 ? p : 0; int* g = (int*)(e + 0x1808); int bounce = 0, seen = S->on, direct = S->end; const int lim = g_wy_lim, px0 = WY_I(p, 0x10), stop0 = p[0x2B], *TX = g_wz.tx, *TY = g_wz.ty; signed char still = S->still, hits = 0, count = S->count; int* L = (int*)(p + 0x88);
    const int lo = g[12] + 60, hi = g[13] - 60, lo2 = wz_max(lo, g[8] + 260), hi2 = hi < g[9] - 260 ? hi : g[9] - 260, mid = g_wy_seg_on && g_wy_q && !g_wy_ver && me && !(p[0x66A] & 1) && px0 > lo && px0 < hi;
    while (spd && i < 15 && still <= 25) { if (i >= lim) { g_wy_hit = 1; S->still = still; S->count = count; S->on = seen; S->end = direct; break; } int d = bounce ? wz_norm(bounce + dir) : dir, sp = spd, r = 0;
        if (hits > 10) { sp = wz_max(spd - 3300, 0); bounce = 0; d = wz_dir(x, y, g[4], g[5]); direct = 1; }
        sp -= stop0 ? 214 : 11; { int k = sp * -250 / 10000; sp += k < -1 ? k : -1; }
        int a = wz_norm(d), nx, ny, z0 = 0, z1 = 0, z2 = 0, d2 = d;
#define WZ_TRY(fx, fy) (mid && !z0 && x > lo && x < hi && fx > lo2 && fx < hi2 && fy > g[6] && fy < g[7] ? 0 : wz_seg(g, x, y, z0, &fx, &fy, &z0, &d2, &z1, &z2, me))
        if (!direct) { nx = x + TX[a] * 33 / 50; ny = y + TY[a] * 33 / 50; r = WZ_TRY(nx, ny); if (count >= 10 && !(r >= 1 && r <= 8)) r = count = 0; if (r) seen = 1; }      /* first a short step: is there anything at once */
        if (!r) { nx = x + (int)((unsigned)TX[a] * (unsigned)sp) / 5000; ny = y + (int)((unsigned)TY[a] * (unsigned)sp) / 5000; r = WZ_TRY(nx, ny); if (count >= 10 && !(r >= 1 && r <= 8)) r = count = 0; if (r) { if (seen) count = hits = bounce = 0; seen = 0; direct = 1; } }
        if (r) { int soft = r >= 1 && r <= 8; if (soft) hits++; else count++; bounce = (short)bounce; bounce = (short)(bounce > 0 ? bounce + 30 : bounce < 0 ? bounce - 30 : wz_wrap(d2 - d) < 0 ? -30 : 30);
            if (!soft) { if (count >= 5) { if (y < g[5]) y--; if (x > g[5]) y++; int q = g[x > g[4] ? 13 : 12]; if (x >= q || --x >= q) x++; } }
            else if (hits >= 5) { x += (x < g[4]) - (x > g[4]); if (y < g[5]) y++; if (x > g[5]) y--; } continue; }        /* x against the middle of y: the engine's own */
        if (nx == x && ny == y) still++; else still = 0;
        if ((short)dir != (short)d) { int t = wz_wrap(d - dir); if (t < 0) t = -t; if (t) sp = wz_slow(sp, t); }
        if (face != (short)d) { int t = wz_wrap(d - face), m = 90, f = d; if (t > 0) { if (m > t) m = t; f = face + m; } else if (t < 0) { if (m > -t) m = -t; f = face - m; } face = wz_norm(f); }
        x = nx; y = ny; dir = d & 65535; spd = sp < 0 ? 0 : sp; int* s = L + 5 * i; s[0] = x; s[1] = y; s[2] = stop0; s[3] = spd; s[4] = dir | face << 16; i++; now += 200; bounce = 0; hits = 0; }
    WY_I(p, 0x80) = now; { int* s = L + 5 * i; s[0] = s[1] = -1; s[2] = stop0; s[3] = spd; s[4] = dir | face << 16; } }
static SD_NOFP int __fastcall wz_glide(unsigned char* p) { int now = WY_I(*(unsigned char**)(p + 0x24), 0x172C), one = p[4] == 1; if (one && WY_S(p)->magic == WY_MAGIC) WY_S(p)->magic = 0; WY_W(p, 0x84) = 0; p[0x78] = 0; WY_I(p, 0x7C) = now;
    wz_t* S = WZ_S(p); S->still = S->count = S->on = S->end = 0; S->glide = 1; g_wy_hit = 0; g_wy_lim = one ? g_wy_k : 75; wz_slide(p, S, 0, WY_I(p, 0x10), WY_I(p, 0x14), WY_I(p, 0x1C), WY_W(p, 0x20), (short)WY_W(p, 0x2C), now); g_wy_lim = 75;
    if (g_wy_hit) { wy_t* q = WY_S(p); wy_take(p, q); q->k = g_wy_k; q->magic = WY_MAGIC; g_wy_hit = 0; } return 1; }
/* the list longer, up to step lim (75: all of it), after wy_plan. The question comes from places where the engine makes no list, so xmm0 stays as it is */
static SD_NOFP void wz_rest(unsigned char* p, int lim) { unsigned char x0[16]; __asm__ volatile("movups %%xmm0,(%0)" : : "r"(x0) : "memory"); wy_t s = *WY_S(p), c; wy_take(p, &c); int t = WY_I(p, 0x7C), end = WY_I(p, 0x80); WY_S(p)->magic = 0; g_wy_n[lim == 75 ? 1 : 3]++; if (lim > WZ_MAX) lim = 75; wz_t st, *S = WZ_S(p); if (lim == 75) { st = *S; S = &st; }
    wy_put(p, &s); const int* l = (const int*)(p + 0x88) + 5 * (s.k - 1); g_wy_lim = lim; g_wy_hit = 0; (S->glide ? wz_slide : wz_go)(p, S, s.k, l[0], l[1], l[3], l[4] & 65535, l[4] >> 16, s.t + 200 * s.k); g_wy_lim = 75; int more = lim < 75 && g_wy_hit, full = WY_I(p, 0x80); wy_put(p, &c); WY_I(p, 0x80) = s.t == t && end != t ? full : end;
    if (more) { WY_S(p)->k = lim; WY_S(p)->magic = WY_MAGIC; }
    if (g_wy_ver) { struct wy_full* f = wy_full(p); if (f->p == p && f->t == s.t) { g_wy_n[4]++; if ((!more && f->end != full) || !wy_same(f->v, (int*)(p + 0x88), 0, more ? lim : 75)) { g_wy_n[5]++; sh_note("way of a skater, the rest", s.k, s.t); } } }
    __asm__ volatile("movups (%0),%%xmm0" : : "r"(x0), "m"(x0)); }
/* match_verify=1: the engine's own, then this one from the same start */
static SD_NOFP char __fastcall wz_plan_v(unsigned char* p, int edx, int a, int b, int c, int d, int e, int f) { static unsigned char was[0x664], his[0x664]; (void)edx; memcpy(was, p, sizeof was); char r = g_wz_o(p, 0, a, b, c, d, e, f); int hit = g_wy_hit; memcpy(his, p, sizeof his); memcpy(p, was, sizeof was); g_wy_hit = 0; char o = wz_plan(p, 0, a, b, c, d, e, f);
    g_wz_n[0]++; if (o != r || hit != g_wy_hit || memcmp(p, his, 0x88) || (WY_I(p, 0x80) != WY_I(p, 0x7C) && !wy_same((int*)(p + 0x88), (int*)(his + 0x88), 0, 75))) { g_wz_n[1]++; sh_note("way of a skater", e, WY_I(p, 0x7C)); } if (!(g_wz_n[0] & 0xFFFFF)) logf_("speed way: %u checked, differences %u", g_wz_n[0], g_wz_n[1]);
    if (hit && g_wy_lim <= WZ_MAX) memcpy(his + 0x500, p + 0x500, sizeof(wz_t)); memcpy(p, his, sizeof his); g_wy_hit = hit; return r; }
/* match_verify=1: the engine's whole list is kept and compared with the first step here, with the later ones when they are worked out (wz_rest) */
static SD_NOFP int __fastcall wz_glide_v(unsigned char* p) { static unsigned char was[0x664]; int (__fastcall* volatile his)(unsigned char*) = (int (__fastcall*)(unsigned char*))(void*)wy_coast_stub; struct wy_full* f = wy_full(p); memcpy(was, p, sizeof was); his(p); f->p = p; f->t = WY_I(p, 0x7C); f->end = WY_I(p, 0x80); memcpy(f->v, p + 0x88, 1500); unsigned char h78 = p[0x78]; memcpy(p, was, sizeof was); wz_glide(p);
    g_wz_n[0]++; int part = p[4] == 1 && WY_S(p)->magic == WY_MAGIC; if (f->t != WY_I(p, 0x7C) || h78 != p[0x78] || WY_W(p, 0x84) || (!part && f->end != WY_I(p, 0x80)) || !wy_same(f->v, (int*)(p + 0x88), 0, part ? g_wy_k : 75)) { g_wz_n[1]++; sh_note("gliding on", WY_I(p, 0x1C), WY_I(p, 0x7C)); } return 1; }
static void speed_way_install(void) { static const unsigned char a[8] = { 0x81, 0xEC, 0xA4, 1, 0, 0, 0x53, 0x55 }, c[4] = { 0x89, 0x4C, 0x24, 0x14 }; int on = 0, gl = 0;
    if (g_ini[0] && sh_on("match_way") && g_wy_on && !memcmp(VA(0xB26AE0), a, 8) && wy_is(0xB26CBE, 0xAD9560) && wy_is(0xB26BFF, 0xB105F0) && wy_is(0xB26D34, 0xB10360) && wy_is(0xB26DD2, 0xB0C880) && wy_is(0xB26E06, 0xAE0910) && wy_is(0xB272AB, 0xB0E270) && wy_is(0xB27318, 0xB0DEC0) && wy_is(0xB27322, 0xB0FEC0)
        && wy_is(0xB27404, 0xB0EBC0) && wy_is(0xB27483, 0xB107A0) && wy_is(0xB275D0, 0xAE0D50) && wy_is(0xB27D40, 0xB289A0) && (wy_is(0xB28540, 0xB0CBA0) || g_wy_seg_on)) {
        g_wz.spot = (wz_spot_fn)VA(0xB0C880); g_wz.in = (wz_in_fn)VA(0xB105F0); g_wz.beh = (wz_beh_fn)VA(0xB10360); g_wz.end = (wz_end_fn)VA(0xAE0910); g_wz.net = (wz_net_fn)VA(0xB0E270); g_wz.rnd = (wz_rnd_fn)VA(0xB0DEC0); g_wz.at = (wz_at_fn)VA(0xB0FEC0); g_wz.cut = (wz_cut_fn)VA(0xB0EBC0);
        g_wz.side = (wz_side_fn)VA(0xB107A0); g_wz.pol = VA(0xAE0D50); g_wz.seg = (wy_seg_fn)VA(0xB0CBA0); g_wz.tx = (const int*)VA(0xFA6470); g_wz.ty = (const int*)VA(0xFD7430); g_wz.dir = (const unsigned short*)VA(0xFBD3DC); g_wz_o = g_wy_plan; g_wy_plan = g_wy_ver ? wz_plan_v : wz_plan; g_wz_on = on = 1; g_wy_k = GetPrivateProfileIntA("speed", "match_way_steps", 1, g_ini); if (g_wy_k < 1 || g_wy_k > 14) g_wy_k = 1;
        if (sh_on("match_glide") && !memcmp(VA(0xB26145), c, 4) && wy_is(0xB262D1, 0xAE0BD0) && wy_is(0xB2693C, 0xB289A0)) gl = sh_jmp(VA(0xB26140), g_wy_ver ? (void*)wz_glide_v : (void*)wz_glide, 5); }
    logf_("speed way: the way of a skater in C %d (first %d steps, then one more at a time), gliding on %d, verify %d", on, g_wy_k, gl, g_wy_ver); }

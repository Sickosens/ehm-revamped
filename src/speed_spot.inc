/* Sim speed, part "spot": 0xB14670, where on the puck's way should this man meet it? For each of up to 50 steps of the puck's way the engine asks whether the place is on the ice, how far he has to go and how far he has to turn, adds
   that up and keeps the place with the smallest sum: 20,000 times a game, about 24 places each, 5% of a detailed game (exact instruction counts, SPEED7_MAP.md). Everything that is added after the distance is 0 or more (without the flag 0x40).
   So a place whose distance alone is not below the best sum cannot win: it is left out before the square root, the ice and the turn are worked out. Same places in the same order, same sums, same answer; nothing is written but the answer.
   [speed] match_spot=1; match_verify=1: the engine answers as well */
#define SP_NOFP SD_NOFP
SH_USED void* g_sp_o; static int g_sp_ver; static unsigned g_sp_n, g_sp_bad;
MQ_PURE int sp_dist(int dx, int dy) { int r; __asm__ volatile("call _sm_dist" : "=a"(r), "+c"(dx), "+d"(dy) :: "cc", "memory"); return r; }
typedef char (__thiscall *sp_1_fn)(const void*, int); typedef char (__thiscall *sp_2_fn)(const void*, int, int); typedef char (__thiscall *sp_3_fn)(const void*, int, int, int);
static SP_NOFP int sp_find(const unsigned char* p, int* ox, int* oy, unsigned fl) { const unsigned char *e = SH_P(p, 0x24), *g = e + 0x1808; int al = e[0x173A] ? p[0x664] != 0 : p[0x664] == 0, X = SH_I(e, 0x1FD0), hx = SH_I(p, 0x10), hy = SH_I(p, 0x14);
    if (!SH_I(e, 0x1FDC)) { *ox = X; *oy = SH_I(e, 0x1FD4); return SH_I(e, 0x172C); }
    int mine = al ? X >= SH_I(e, 0x1844) : X <= SH_I(e, 0x1840), t = SH_I(e, 0x1FE8) + (fl & 1 ? 0 : 200), n = (short)(*(const unsigned short*)(e + 0x1FF0) + (fl & 1 ? 0 : 1)), i0 = n > 0x31 ? 0x31 : n < 0 ? 0 : n; const int *s = (const int*)(e + 0x1FF4) + i0 * 6, *b = 0; int bs = 0, bt = 0, base = 0, v = SH_I(p, 0x1C), goalie = p[0x66A] & 1, cut = !(fl & 0x40);
    for (; n < 0x32; n++, t += 200, s += 6, base += 200) { int x = s[0], y = s[1], w = s[2]; if (x == -1 || (b && s[3] <= 0x14A)) break;
        int far_ = fl & 4 ? 0xE : 0x3C; if (w > far_) continue; if (!mine && (al ? x >= SH_I(e, 0x1844) : x <= SH_I(e, 0x1840))) continue;
        int add = (fl & 4 && w > 0xA ? w * w : 0) + (fl & 0x20 ? base : 0); unsigned dx = (unsigned)x - hx, dy = (unsigned)y - hy, q = dx * dx + dy * dy;
        if (b && cut) { int r = bs - add; if (r <= 0 || (r < 4096 && q >= (unsigned)r * (unsigned)r)) continue; }
        if (mq_off(g, x, y)) continue; int d = sp_dist((int)dx, (int)dy) + add;
        if (goalie) { if (w > 0x1E || ((sp_2_fn)VA(0xB0CB10))(g, x, y)) continue; if (e[0x17B4] && ((sp_1_fn)VA(0xB14C10))(p, x) && ((sp_2_fn)VA(0xB0CA80))(g, al, y) != 2) continue; }
        if ((fl & 0x80) && !((sp_3_fn)VA(0xB14C90))(p, x, y, 0x1E)) d += 200;
        if ((fl & 0x10) && !((sp_1_fn)VA(0xB14AF0))(p, x)) { int m = d + 50; d *= 3; if (d < m) d = m; }
        if ((fl & 0x40) && !((sp_1_fn)VA(0xB14B30))(p, x)) d += ((al ? hx - x : x - hx) + 0xA5) / 2;
        if (b && cut && d >= bs) continue;
        if (v > 0) { short a = (short)(mq_dir(hx, hy, x, y) - *(const unsigned short*)(p + 0x20)); if (a > 180) a = (short)(a - 360); else if (a < -180) a = (short)(a + 360); if (a < 0) a = (short)-a; int k = v / 330; d += a > 0x5A ? k * 40 : a > 0x2D ? k * 15 : a > 0x1E ? k * 5 : 0; }
        if (!b || bs > d) { b = s; bt = t; bs = d; } }
    if (b) { *ox = b[0]; *oy = b[1]; return bt; } *ox = X; *oy = SH_I(e, 0x1FD4); return SH_I(e, 0x172C); }
SH_USED SP_NOFP int __cdecl sp_c(const unsigned char* p, int* ox, int* oy, unsigned fl) { if (!g_sp_ver) return sp_find(p, ox, oy, fl); int a[2] = { *ox, *oy }, b[2] = { *ox, *oy }; int r = sp_find(p, a, a + 1, fl), o = ((int (__thiscall*)(const void*, int*, int*, unsigned))g_sp_o)(p, b, b + 1, fl); g_sp_n++;
    if (r != o || a[0] != b[0] || a[1] != b[1]) { g_sp_bad++; sh_note("where to meet the puck", SH_I(p, 0x50), (int)fl); } *ox = b[0]; *oy = b[1]; return o; }
__attribute__((naked)) static void sp_stub(void) { __asm__ volatile("pushl %ecx\n\t pushl %edx\n\t pushl 20(%esp)\n\t pushl 20(%esp)\n\t pushl 20(%esp)\n\t pushl %ecx\n\t call _sp_c\n\t addl $16,%esp\n\t popl %edx\n\t popl %ecx\n\t ret $12"); }
static void speed_spot_install(void) { static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, k[6] = { 0xB8, 0x35, 0x06, 0x4C, 0x63, 0xF7 }; if (!g_ini[0] || !g_mq_geo || !g_mq_tab || !sh_on("match_spot") || !sh_on("match") || memcmp(VA(0xB149B6), k, 6)) { logf_("speed spot: off"); return; }
    g_sp_ver = g_mq_ver; g_sp_o = detour(0x714670, s, 6, (void*)sp_stub, "speed: where to meet the puck (0xB14670)"); logf_("speed spot: %s", g_sp_o ? "on" : "off"); }

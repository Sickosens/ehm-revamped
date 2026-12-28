/* ---- Choose Stats: the team stats under the rink show what the manager wants to see (out/LIVESTATS_MAP.md) ----
   Game View and Shot Chart (live and in a finished game) have the game's panel of twelve fixed team stats under the rink (0x5F1030, kept up to date by 0x5F2410). On these tabs the panel
   is ours: the same place, the same table, but only the stats that were chosen, the advanced ones too. The tab "Boxscore" keeps the game's panel with all twelve, so nothing is lost.
   "Choose Stats" in the panel's head opens a window with boxes to tick. The choice is kept in the ini and holds for every game.
   "Large Rink" / "Normal Rink" in the menu bar is the game's own setting Zoom (event 0x24), one click instead of three.
   Data slot 9 holds the number of the panel's first cell. Ours is stored as -(cell + 2), so the update knows whose panel it is, also after going back to a screen.
   Only reads the match. Needs uiskin.inc, playercard.inc (drawing, window loop), advbox.inc (bx_view, cells), shotloc.inc, staffrole_ui.inc. Install after tougher_install and playercard_install.
   [livestats] enabled=1 log=1 zoom_button=1 stats=shots,fow,hits,att,xg,hdc */
#define LS_EV 0x5D23           /* "Choose Stats"; the match screens and the common handler do not know it */
#define LS_MAX 12              /* rows of the panel x 2 */
enum { LS_G, LS_SOG, LS_HIT, LS_FOW, LS_BLK, LS_GV, LS_TK, LS_PP, LS_PK, LS_PIM, LS_BRD, LS_PAS, LS_ATT, LS_CF, LS_XG, LS_GF, LS_PDO, LS_OZ, LS_HDC, LS_GAX, LS_SV, LS_GSAX, LS_SVX, LS_SA60, LS_N };
static const struct { const char *key, *name; int grp; } LSC[LS_N] = {
    { "goals", "Goals", 0 }, { "shots", "Shots", 0 }, { "hits", "Hits", 0 }, { "fow", "Faceoffs won", 0 }, { "blk", "Blocked shots", 0 }, { "gv", "Giveaways", 0 }, { "tk", "Takeaways", 0 }, { "pp", "Power play", 0 }, { "pk", "Penalty kill", 0 }, { "pim", "Penalty minutes", 0 }, { "boards", "Board plays won", 0 }, { "pass", "Passes completed", 0 },
    { "att", "Shot attempts", 1 }, { "cf", "CF%", 1 }, { "xg", "Expected goals", 1 }, { "gf", "GF%", 1 }, { "pdo", "PDO", 1 }, { "oz", "Offensive zone starts", 1 }, { "hdc", "High-danger chances", 1 }, { "gax", "Goals above expected", 1 },
    { "sv", "Save %", 2 }, { "gsax", "Goals saved above expected", 2 }, { "svx", "Save % above expected", 2 }, { "sa60", "Shots against per 60", 2 } };
#define LS_DEF (1u << LS_SOG | 1u << LS_HIT | 1u << LS_FOW | 1u << LS_ATT | 1u << LS_XG | 1u << LS_HDC)
static unsigned g_ls_sel = LS_DEF; static int g_ls_on, g_ls_log, g_ls_nl, g_ls_zoom, g_ls_parent = -1; static void *g_ls_click_t, *g_ls_b1, *g_ls_b2;
static int ls_count(unsigned m) { int n = 0; for (; m; m &= m - 1) n++; return n; }
static unsigned ls_parse(const char* s) { unsigned m = 0; while (*s) { while (*s == ',' || *s == ' ') s++; int n = 0; while (s[n] && s[n] != ',' && s[n] != ' ') n++; for (int i = 0; n && i < LS_N; i++) if ((int)strlen(LSC[i].key) == n && !strncmp(LSC[i].key, s, n) && ls_count(m) < LS_MAX) m |= 1u << i; s += n; } return m; }
static void ls_list(unsigned m, char* o, int cap) { o[0] = 0; int n = 0; for (int i = 0; i < LS_N; i++) if (m >> i & 1) n += snprintf(o + n, n < cap ? cap - n : 0, "%s%s", n ? "," : "", LSC[i].key); }

/* ---- the numbers ---- */
typedef struct { const unsigned char* st; bxv_t v; int have; int zs[2][2]; int oz; } lsd_t;
/* the match of this screen: its record, the advanced numbers, zone starts while it is running */
static int ls_read(lsd_t* d) { rc_age(); memset(d, 0, sizeof *d); unsigned char *obj = (unsigned char*)bx_get(0), *st, *eng = 0; if (obj) { if (!readable(obj, 0x68)) return 0; st = *(unsigned char**)(obj + 0x64); eng = *(unsigned char**)(obj + 0x5C); } else st = (unsigned char*)bx_get(0x20); if (!st || !readable(st, 0x17F0)) return 0;
    d->st = st; d->have = bx_view(st, eng, obj != 0, &d->v);
    if (eng && g_sl_ready && g_sl_zone) { int sh = rx_show(eng); slgame_t* sg = rx_view(eng, g_sl_g); EnterCriticalSection(&g_sl_cs); for (int i = 0; i < 8; i++) if (sg[i].eng == eng && readable(eng, 0x2610) && sg[i].day == AI32(eng, 0x17D0) && sg[i].t <= (unsigned)AI32(eng, 0x1730) + 2000u) { for (int s = 0; s < 2; s++) for (int k = 0; k < 24; k++) { d->zs[s][0] += sg[i].zs[s][k][0]; d->zs[s][1] += sg[i].zs[s][k][2]; } d->oz = 1; } LeaveCriticalSection(&g_sl_cs); rx_hide(sh); }
    return 1; }
static void ls_pct(char* o, double a, double b) { if (b > 0) bx_f(o, "%.1f%%", 100 * a / b); else strcpy(o, "-"); }
static void ls_val(char* o, const lsd_t* d, int s, int k) { const unsigned char *t = d->st + 0x350 + s * 0xA50, *u = d->st + 0x350 + !s * 0xA50; const bxv_t* v = &d->v; strcpy(o, "-");
#define LS16(p, x) (*(const short*)((p) + (x)))
    int g = (signed char)t[0], h = (signed char)u[0]; if (g < 0) g = 0; if (h < 0) h = 0; double xa = 0, ga = 0, sa = 0, sec = 0; int gk = 0;
    if (k >= LS_SV) for (int i = 0; i < 3; i++) { const unsigned char* r = BXREC(d->st, s, i); if (*(const int*)r < 0 || r[0x15] >= 24 || (!r[0x2F] && !r[0x30])) continue; ga += r[0x1A]; sa += r[0x1A] + r[0x40]; sec += r[0x2F] * 60 + r[0x30]; if (v->ok[s][i]) { xa += v->xga[s][i]; gk = 1; } }
    switch (k) {
    case LS_G: snprintf(o, 16, "%d", g); break; case LS_SOG: snprintf(o, 16, "%d", t[6]); break; case LS_HIT: snprintf(o, 16, "%d", t[0x14]); break; case LS_FOW: snprintf(o, 16, "%d", LS16(t, 0x18)); break; case LS_BLK: snprintf(o, 16, "%d", t[0x15]); break;
    case LS_GV: snprintf(o, 16, "%d", t[0x13]); break; case LS_TK: snprintf(o, 16, "%d", t[0x12]); break; case LS_PIM: snprintf(o, 16, "%d", LS16(t, 0x1E)); break;
    case LS_PP: snprintf(o, 16, "%d/%d", t[0x10], t[0xF]); break; case LS_PK: snprintf(o, 16, "%d/%d", u[0xF] > u[0x10] ? u[0xF] - u[0x10] : 0, u[0xF]); break;      /* as the game's panel: his power play goals, the other side's failures */
    case LS_BRD: ls_pct(o, LS16(t, 0x1C), LS16(t, 0x1A)); break; case LS_PAS: ls_pct(o, LS16(t, 0xA), LS16(t, 8)); break;
    case LS_ATT: if (d->have) snprintf(o, 16, "%d", v->tatt[s]); break; case LS_CF: if (d->have) ls_pct(o, v->tatt[s], v->tatt[0] + v->tatt[1]); break; case LS_XG: if (d->have) bx_f(o, "%.2f", v->tx[s]); break; case LS_HDC: if (d->have) snprintf(o, 16, "%d", v->thd[s]); break;
    case LS_GAX: if (d->have) bx_f(o, "%+.2f", g - v->tx[s]); break; case LS_GF: ls_pct(o, g, g + h); break; case LS_PDO: if (t[6] && u[6]) bx_f(o, "%.1f", 100.0 * g / t[6] + 100 - 100.0 * h / u[6]); break;
    case LS_OZ: if (d->oz) ls_pct(o, d->zs[s][0], d->zs[s][0] + d->zs[s][1]); break;
    case LS_SV: if (sa > 0) { double q = 1 - ga / sa; if (q >= 0.9995) strcpy(o, "1.000"); else { char b[16]; bx_f(b, "%.3f", q); strcpy(o, b[0] == '0' ? b + 1 : b); } } break;
    case LS_GSAX: if (gk) bx_f(o, "%+.2f", xa - ga); break; case LS_SVX: if (gk && sa > 0) bx_f(o, "%+.1f%%", 100 * (xa - ga) / sa); break; case LS_SA60: if (sec >= 60) bx_f(o, "%.1f", sa * 3600 / sec); break; } }

/* ---- the panel ---- */
/* the game compares with a copy of the record (slot 0x1D) to see what is new, the list of goals too: 0x5F2410 makes it, so ours has to */
static void ls_prev(const unsigned char* st) { unsigned char* p = (unsigned char*)bx_get(0x1D); if (!p) { p = ((unsigned char* (__cdecl*)(unsigned))VA(0xCDD56C))(0x17F0); if (!p) return; bx_put(0x1D, (int)p); } if (p != st && readable(p, 0x17F0)) memcpy(p, st, 0x17F0); }
static int ls_left(void) { unsigned char* o = *(unsigned char**)VA(0xFA25A8); return o && readable(o, 12) ? !(AI32(o, 8) >> 7 & 1) : 1; }       /* the side that stands left (0x5F1164) */
static int ls_make(int* top, int* bot) { static lsd_t d; if (!g_ls_on || !bx_scr() || !ls_read(&d)) return 0; int n = ls_count(g_ls_sel); if (n < 1 || n > LS_MAX) return 0;
    static const unsigned char W[10] = { 1, 5, 2, 2, 1, 1, 5, 2, 2, 1 }; unsigned char lay[0x100] __attribute__((aligned(16))); memset(lay, 0, sizeof lay); ((void (__thiscall*)(void*))VA(0xC7C5B0))(lay); int rows = (n + 1) / 2, y0 = *bot - 35 - 23 * rows; if (y0 < *top || rows == 6) y0 = *top;        /* as high as the rows need, at the same lower edge */
    ((void (__thiscall*)(void*, int, int, int, int, int, const void*, int, int, int, const void*, int, int, int, int))VA(0xC7C6C0))(lay, 0x6A, y0, bx_width() - 0x6B, *bot, 10, W, rows, 0, 10, W, 0, 0, 1, 0); ((void (__thiscall*)(void*))VA(0xC7CE30))(lay);
    int hd = *(short*)(lay + 0x7A), menu = *(short*)(lay + 0x7C), lab = bx_col(0xFD8CC8), val = bx_col(0xFD8C5C), A = ls_left(), first = -1, i = 0; char nm[2][48]; for (int k = 0; k < 2; k++) { unsigned char* c = find_by_id(6, AI32(d.st, 4 * (k ? !A : A))); nm[k][0] = 0; if (c) club_short(c, nm[k], sizeof nm[k]); if (!nm[k][0]) strcpy(nm[k], " "); }
    for (int c = 0; c < 10; c++) bx_head(c == 1 ? 2 : 1, c, 3, c == 1 ? "Choose Stats" : c == 2 || c == 7 ? nm[0] : c == 3 || c == 8 ? nm[1] : " ", c == 1 ? LS_EV : 0, hd, c == 0 ? 6 : c == 9 ? 8 : 7, c == 1 ? "Choose which stats are shown here" : 0);
    for (int k = 0; k < LS_N; k++) if (g_ls_sel >> k & 1) { char t[24]; int col = i % 2 ? 6 : 1, row = i / 2, id = bx_new(menu, col, row, lab, LSC[k].name); if (first < 0) first = id; for (int q = 0; q < 2; q++) { ls_val(t, &d, q ? !A : A, k); bx_new(menu, col + 1 + q, row, val, t); } i++; }
    ((void (__thiscall*)(void*))VA(0x4E58F0))(lay); if (first >= 0) bx_put(9, -(first + 2)); ls_prev(d.st);
    if (g_log && g_ls_log && g_ls_nl++ < 40) { char l[200]; ls_list(g_ls_sel, l, sizeof l); int s = A; char x[3][16]; ls_val(x[0], &d, s, LS_SOG); ls_val(x[1], &d, s, LS_XG); ls_val(x[2], &d, !s, LS_XG); fprintf(g_log, "LIVESTATS panel %s first=%d y=%d..%d stats=%s shots=%s xg=%s-%s advanced=%d zones=%d\n", bx_get(0) ? "live" : "finished", first, y0, *bot, l, x[0], x[1], x[2], d.have, d.oz); }
    return 1; }
typedef int (__fastcall *ls_team_fn)(int*, int*); typedef int (__fastcall *ls_upd_fn)(int, int);
static int __fastcall ls_team(int* top, int* bot) { return ls_make(top, bot) ? 0 : ((ls_team_fn)VA(0x5F1030))(top, bot); }
/* 0x5F67CB, many times a second: the numbers of a running game, twice a second. cl = all of them. The copy of the record is made every time, as the game does */
static int __fastcall ls_update(int all, int edx) { static unsigned t0; static lsd_t d; int f = (short)bx_get(9); if (f > -2) return ((ls_upd_fn)VA(0x5F2410))(all, edx); unsigned char *obj = (unsigned char*)bx_get(0), *st = obj && readable(obj, 0x68) ? *(unsigned char**)(obj + 0x64) : obj ? 0 : (unsigned char*)bx_get(0x20); if (!bx_scr() || !st || !readable(st, 0x17F0)) return 0; ls_prev(st);
    unsigned now = GetTickCount(); if (hq_spoils() && !(all & 255)) return 0; if (!obj || (!(all & 255) && now - t0 < 500)) return 0; t0 = now; int id = -f - 2, A = ls_left(), last = *(short*)((unsigned char*)bx_scr() + 0x3905B2); if (id + 3 * ls_count(g_ls_sel) > last || !ls_read(&d)) return 0;
    for (int k = 0; k < LS_N; k++) if (g_ls_sel >> k & 1) { char t[24]; id++; for (int q = 0; q < 2; q++) { ls_val(t, &d, q ? !A : A, k); bx_text(0, &id, 0, 0, 0, 0, t); if (id < 0) return 0; } } return 0; }

/* ---- the window ---- */
typedef struct { int x, y, w, h; int reset[4], done[4]; } lsl_t;
static void ls_layout(lsl_t* l, int sw, int sh) { l->w = 980; l->h = 620; l->x = (sw - l->w) / 2; l->y = (sh - l->h) / 2; int y1 = l->y + l->h - 20, y0 = y1 - 41, x1 = l->x + l->w - 25; l->done[0] = x1 - 105; l->done[1] = y0; l->done[2] = x1; l->done[3] = y1; l->reset[0] = x1 - 202; l->reset[1] = y0; l->reset[2] = x1 - 116; l->reset[3] = y1; }
static void ls_row(const lsl_t* l, int k, int* b) { int r = 0; for (int i = 0; i < k; i++) r += LSC[i].grp == LSC[k].grp; b[0] = l->x + 16 + 311 * LSC[k].grp; b[1] = l->y + 106 + 36 * r; b[2] = b[0] + 302; b[3] = b[1] + 34; }
static void ls_line(const lsl_t* l, int k, unsigned sel, int hot) { int b[4]; ls_row(l, k, b); int on = sel >> k & 1, full = !on && ls_count(sel) >= LS_MAX; ui_fill(b[0], b[1], b[2], b[3], hot && !full ? 0x222C37 : 0x18202A); int x = b[0] + 8, y = b[1] + 6; ui_fill(x, y, x + 21, y + 21, on ? 0x1E9E57 : full ? 0x1E2731 : 0x26313D);
    if (on) for (int q = 0; q < 2; q++) { pcd_line(x + 5, y + 10 + q, x + 9, y + 14 + q, 0xFFFFFF); pcd_line(x + 9, y + 14 + q, x + 17, y + 6 + q, 0xFFFFFF); } pcd_ta(on ? PF_BOLD : PF_REG, 16, x + 34, y + 17, on ? PC_WHITE : full ? 0x66727E : 0xC6D0D9, LSC[k].name, 0, b[2] - x - 40); }
static void ls_foot(const lsl_t* l, unsigned sel, int hot) { int n = ls_count(sel); char t[100]; const int *d = l->done, *r = l->reset; ui_fill(l->x + 1, d[1], r[0] - 12, d[3], 0x18202A); if (n) snprintf(t, sizeof t, "%d of %d chosen. Remembered for every game.", n, LS_MAX); else strcpy(t, "Choose at least one."); pcd_ta(PF_REG, 15, l->x + 24, d[1] + 26, 0xAEBAC5, t, 0, 620);
    ui_fill(r[0], r[1], r[2], r[3], hot == 101 ? 0x344353 : 0x26313D); pcd_ta(PF_BOLD, 16, (r[0] + r[2]) / 2, r[1] + 27, PC_WHITE, "Reset", 1, 80); ui_fill(d[0], d[1], d[2], d[3], !n ? 0x26313D : hot == 102 ? 0x27B868 : 0x1E9E57); pcd_ta(PF_BOLD, 16, (d[0] + d[2]) / 2, d[1] + 27, n ? 0xFFFFFF : 0x66727E, "Done", 1, 100); }
static void ls_draw(const lsl_t* l, unsigned sel, int hot) { static const char* G[3] = { "Basic", "Advanced", "Goalies" }; ui_fill(l->x, l->y, l->x + l->w - 1, l->y + l->h - 1, 0x18202A); ui_fill(l->x, l->y, l->x + 5, l->y + 61, 0xC8102E); pcd_ta(PF_HEAD, 28, l->x + 24, l->y + 41, PC_WHITE, "Choose Stats", 0, 400); ui_fill(l->x, l->y + 62, l->x + l->w - 1, l->y + 62, 0x2B3642);
    for (int g = 0; g < 3; g++) pcd_ta(PF_REG, 15, l->x + 24 + 311 * g, l->y + 94, PC_DIM, G[g], 0, 280); for (int k = 0; k < LS_N; k++) ls_line(l, k, sel, k == hot); ls_foot(l, sel, hot); pcd_frame(l->x, l->y, l->x + l->w - 1, l->y + l->h - 1, 0x3A4653); }
static int ls_at(const lsl_t* l, int mx, int my) { if (pcd_in(l->reset, mx, my)) return 101; if (pcd_in(l->done, mx, my)) return 102; for (int k = 0; k < LS_N; k++) { int b[4]; ls_row(l, k, b); if (pcd_in(b, mx, my)) return k; } return -1; }
/* 1 = Done (*sel is the new choice), 0 = closed with Esc. The same loop as the player card's: the match waits */
static int ls_run(unsigned* sel) { int p, sw, sh; unsigned* sf = ui_surface(&p, &sw, &sh); if (!sf || sw < 1000 || sh < 640) return 0; lsl_t l; ls_layout(&l, sw, sh); unsigned* keep = malloc(sw * sh * 4); if (!keep) return 0; ui_unhover(); for (int y = 0; y < sh; y++) memcpy(keep + y * sw, sf + y * p, sw * 4);
    void** slot = (void**)VA(0xFD8B60); void* was = *slot; if (!g_ui_f_state && g_ui_ok) ui_font_make(); if (g_ui_f_state == 1) *slot = g_ui_f_new; g_pcd_head = g_ui_f_state == 1; unsigned m = *sel; int out = 0, hot = -1, down = 0, press = -1, draw = 1; *VA(0xFD80F6) = 0; *VA(0xFD8AC0) = 0;
    for (;;) { int p2, w2, h2; unsigned* s2 = ui_surface(&p2, &w2, &h2); if (s2 && (w2 != sw || h2 != sh)) break; if (*VA(0xFD8B16)) { *VA(0xFD8B16) = 0; draw = 1; }
        if (draw && s2) { draw = 0; for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) { unsigned v = keep[y * sw + x]; s2[y * p2 + x] = 0xFF000000u | (((v & 0xFF00FF) * 97 >> 8) & 0xFF00FF) | (((v & 0xFF00) * 97 >> 8) & 0xFF00); } ls_draw(&l, m, hot); *VA(0xF7F9D2) = 1; su_call(VA(0xC646F0), 0, 0, 0, 0); }
        su_call(VA(0xC62A60), 0, 0, 0, 0); if (win_closing()) break; int mx = *(int*)VA(0xFD8ACC), my = *(int*)VA(0xFD8AC4), now = ls_at(&l, mx, my), re = 0;
        if (*VA(0xFD8AC0)) { int c = *VA(0xFD8AC0); *VA(0xFD8AC0) = 0; if (c == 0x1B) break; }
        if (*VA(0xFD80F6)) { if (!down) press = now; down = 1; } else if (down) { down = 0; if (now == press && now >= 0) { if (now == 102) { if (m) { out = 1; break; } } else if (now == 101) m = LS_DEF; else if (m >> now & 1) m &= ~(1u << now); else if (ls_count(m) < LS_MAX) m |= 1u << now; re = 1; } }
        if ((re || now != hot) && s2) { hot = now; ls_draw(&l, m, hot); *VA(0xF7F9D2) = 1; su_call(VA(0xC646F0), 0, 0, 0, 0); }
        Sleep(5); }
    *VA(0xFD80F6) = 0; *slot = was; { int w, h; unsigned* s = ui_surface(&p, &w, &h); if (s && w == sw && h == sh) { for (int y = 0; y < h; y++) memcpy(s + y * p, keep + y * w, w * 4); *VA(0xF7F9D2) = 1; } } free(keep); if (out) *sel = m; return out; }
static int ls_choose(void) { if (!pcd_alone()) return 0; unsigned m = g_ls_sel; int r = ls_run(&m); char l[200]; ls_list(m, l, sizeof l); if (g_log && g_ls_log) fprintf(g_log, "LIVESTATS window: %s %s\n", r ? "chosen" : "closed", l); if (!r || m == g_ls_sel) return 0; g_ls_sel = m; if (g_ini[0] && !WritePrivateProfileStringA("livestats", "stats", l, g_ini)) logf_("choose stats: the ini could not be written, the choice holds until the game is closed"); return 1; }

/* ---- the button in the menu bar: the game's own Zoom ---- */
/* the picture of the rink: match +0x60; +0xAD = large. The menu bar's number is the 17th argument at 0x5EB611 (as benchcalls_ui.inc, which may sit there too) */
__attribute__((used)) void __cdecl ls_menu(void) __asm__("ls_menu");
__attribute__((used, force_align_arg_pointer)) void __cdecl ls_menu(void) { int parent = g_ls_parent; g_ls_parent = -1; if (parent < 0 || !g_ls_zoom || !bx_scr()) return; int tab = (signed char)bx_get(2); if (tab != 3 && tab != 9) return; unsigned char* o = (unsigned char*)bx_get(0); if (!o || !readable(o, 0x68)) return; unsigned char* v = *(unsigned char**)(o + 0x60); if (!v || !readable(v, 0xB0)) return;
    int scr = (int)bx_scr(), x2 = bc_bar_left(), x1 = x2 - 100; if (x1 < 0x120) return; int a[24] = { 2, x1, 0, x2, 0x1E, 0, 0, 2, 0, 0xC, 2, bx_col(0xFD8B78), (int)(v[0xAD] ? "Normal Rink" : "Large Rink"), 0, 0x24, 0, parent, 0x3E, 0, 0, 0, 0, 0, 0 }; su_call(VA(0xC7FED0), scr, 0, 24, a); }
__attribute__((naked)) static void ls_gear_stub(void) { __asm__ volatile("movl 68(%%esp),%%eax\n\t movzwl %%ax,%%eax\n\t movl %%eax,%0\n\t jmp *%1\n\t" : "=m"(g_ls_parent) : "m"(g_ls_b1)); }
__attribute__((naked)) static void ls_menu_stub(void) { __asm__ volatile("pushal\n\t call ls_menu\n\t popal\n\t jmp *%0\n\t" :: "m"(g_ls_b2)); }

/* ---- the click: common handler 0x8FDCA0, which both match screens ask last. -11 = draw the screen again ---- */
static int __fastcall __attribute__((force_align_arg_pointer)) ls_click(int item, void* edx) { if (g_ls_on && (short)item != -1) { int it = (short)item; if ((su_call(VA(0xC6D720), SU_SM, 0, 1, &it) & 0xFFFF) == LS_EV) return ls_choose() ? -11 : 0; } return ((su_click_fn)g_ls_click_t)(item, edx); }
/* a call another part of the mod may hold already: ours goes in front, *old is what stood there */
static int ls_chain(unsigned va, void* to, void** old, unsigned stock) { unsigned char* t = VA(va); int rel; if (t[0] != 0xE8) return 0; memcpy(&rel, t + 1, 4); unsigned char* w = t + 5 + rel; MEMORY_BASIC_INFORMATION mi, me; if (w != VA(stock) && (!VirtualQuery(w, &mi, sizeof mi) || !VirtualQuery((void*)ls_chain, &me, sizeof me) || mi.AllocationBase != me.AllocationBase)) return 0;
    DWORD o; *old = w; if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &o)) return 0; rel = (int)((unsigned char*)to - (t + 5)); memcpy(t + 1, &rel, 4); VirtualProtect(t, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), t, 5); return 1; }
static void livestats_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("livestats", "enabled", 1, g_ini)) { logf_("choose stats: off"); return; } if (!g_pcd_on) { logf_("choose stats: needs the player card's drawing ([ui] player_card), off"); return; }
    g_ls_log = GetPrivateProfileIntA("livestats", "log", 1, g_ini); g_ls_zoom = GetPrivateProfileIntA("livestats", "zoom_button", 1, g_ini); char b[300]; GetPrivateProfileStringA("livestats", "stats", "", b, sizeof b, g_ini); unsigned m = ls_parse(b); g_ls_sel = m ? m : LS_DEF;
    static const unsigned char s_up[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xC0 }, s_tm[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; unsigned char* e = (unsigned char*)g_exe_base;
    if (memcmp(VA(0x5F2410), s_up, 6) || memcmp(VA(0x5F1030), s_tm, 6) || VA(0xCDD56C)[0] == 0 || !av_call_ok(0x5EC43E, 0x5F1030) || !av_call_ok(0x5EC491, 0x5F1030) || !av_call_ok(0x5EE1AF, 0x5F1030) || !av_call_ok(0x5F67CB, 0x5F2410)) { logf_("choose stats: engine differs, off"); return; }
    unsigned char* t = VA(0x8FDCA0); if (t[0] == 0xE9) { DWORD o; int rel; memcpy(&rel, t + 1, 4); g_ls_click_t = t + 5 + rel; if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &o)) return; rel = (int)((unsigned char*)ls_click - (t + 5)); memcpy(t + 1, &rel, 4); VirtualProtect(t, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), t, 5); } else g_ls_click_t = detour(0x4FDCA0, s_tm, 6, (void*)ls_click, "common screen handler 0x8FDCA0 (choose stats)");
    if (!g_ls_click_t || !patch_call(e, 0x1F67CB, 0x1F2410, (void*)ls_update, "choose stats: numbers")) return;        /* the update first: it knows both panels */
    int ok = patch_call(e, 0x1EC43E, 0x1F1030, (void*)ls_team, "choose stats: Game View") && patch_call(e, 0x1EC491, 0x1F1030, (void*)ls_team, "choose stats: Shot Chart") && patch_call(e, 0x1EE1AF, 0x1F1030, (void*)ls_team, "choose stats: finished game"); g_ls_on = 1;
    int z = g_ls_zoom && ls_chain(0x5EB611, (void*)ls_gear_stub, &g_ls_b1, 0xC7FED0) && ls_chain(0x5EBE98, (void*)ls_menu_stub, &g_ls_b2, 0x6EF430); ls_list(g_ls_sel, b, sizeof b); logf_("choose stats: %s, rink button %s, %s", ok ? "on" : "partly", z ? "on" : "off", b); }

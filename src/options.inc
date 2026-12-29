/* ---- "EHM Revamped Options": the settings of the mod inside the game (out/OPTIONS_MAP.md) ----
   A line in the gear menu of the menu bar, right under "Preferences" (0x903540 builds it; the separator behind Preferences, call 0x905299, is the only place touched), and an entry in the foot of the mod's start screen.
   The click comes to the common handler 0x8FDCA0, which every screen with the menu bar and the start screen ask last. Window, mouse and keys as "Choose Stats" (livestats.inc): the game waits while it is open.
   The list is optlist.inc: one line for each setting, with what it is called, its steps, the value the mod is delivered with, and when it counts:
     FO_NOW   the variable is asked each time it is needed, so it counts at once. Only while its part of the mod is running (gate); if that was off when the game started it counts after a restart, and the window says so
     FO_GAME  parts that look at the date of the ini themselves (g_ini_gen, ini_changed): from the next games
     FO_BOOT  read once when the game starts
     FO_NEW   the same, and only new careers are made with it
   Every change is written to the ini at once, one key, and nothing else in the file. A setting nobody touches is never written, and opening the window changes nothing.
   Needs livestats.inc's helpers of playercard.inc and qol.inc. Install after intlhub_install.  [options] enabled=1 */
/* FO_EV, the number of our lines: mainmenu.inc */
enum { FO_NOW, FO_GAME, FO_BOOT, FO_NEW };
#define FO_D (-9999)           /* in the preset columns: as delivered */
typedef struct { unsigned char page, when; const char *sec, *key; int def, relaxed, classic; int *live; const int *gate; const char *name, *help; int n; int v[5]; const char* s[5]; } fo_t;      /* n = 0: a switch */
static int g_fo_daily, g_fo_edtick, g_fo_vstep;      /* gates: the daily pass, the event page by itself, the match that may wait */
static int g_lnp_men, g_dr_full; /* linespage.inc */
static int g_vsw_on; /* tactics_ui.inc */
#include "optlist.inc"
#define FO_N ((int)(sizeof FOL / sizeof *FOL))
#define FO_ROWS 8
static int g_fo_on, g_fo_cur[FO_N], g_fo_boot[FO_N], g_fo_bad, g_fo_page, g_fo_sheet, g_fo_ask = -1, g_fo_nl; static void *g_fo_click0, *g_fo_sep0, *g_fo_start0;
#define FO_LOG(...) do { if (g_log && g_fo_nl++ < 300) { fprintf(g_log, "OPTIONS " __VA_ARGS__); fflush(g_log); } } while (0)
static int fo_isface(int i) { return !strcmp(FOL[i].sec, "faces"); }
/* does a change count at once, now? */
static int fo_live(int i) { return FOL[i].when == FO_NOW && FOL[i].live && (!FOL[i].gate || *FOL[i].gate); }
static int fo_waits(int i) { return !(fo_isface(i) && !g_mf_up) && FOL[i].when != FO_GAME && !fo_live(i) && g_fo_cur[i] != g_fo_boot[i]; }
static void fo_read(int* o) { for (int i = 0; i < FO_N; i++) o[i] = g_ini[0] ? GetPrivateProfileIntA(FOL[i].sec, FOL[i].key, FOL[i].def, g_ini) : FOL[i].def; }
/* the live game's own screen: what happens on the ice stays as it is until the game is over, so that a replay of it is the same game */
static int fo_match(void) { int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return 0; unsigned char* d = *(unsigned char**)(VA(0xFDD91C) + u * 0x690); return d && readable(d, 12) && *(void**)(d + 8) == *(void**)(VA(0x5EAA43) + 1); }
static int qk_match(void) { return fo_match(); }      /* quickclick.inc */
static int fo_can(int i) { if (fo_isface(i)) return g_mf_up && (!strcmp(FOL[i].key, "enabled") || g_mf_want); if (FOL[i].page != FOP_DISPLAY && FOL[i].page != FOP_HISTORY && FOL[i].when <= FO_GAME && fo_match()) return 0; return 1; }
static int fo_set(int i, int v) { if (g_fo_cur[i] == v) return 0; char b[16]; snprintf(b, sizeof b, "%d", v); int ok = g_ini[0] && WritePrivateProfileStringA(FOL[i].sec, FOL[i].key, b, g_ini); if (!ok) { g_fo_bad = 1; if (!fo_live(i)) return 0; }
    FO_LOG("%s.%s %d -> %d (%s)%s\n", FOL[i].sec, FOL[i].key, g_fo_cur[i], v, fo_live(i) ? "at once" : FOL[i].when == FO_GAME ? "next games" : "after a restart", ok ? "" : " the ini could not be written"); g_fo_cur[i] = v; if (fo_live(i)) *FOL[i].live = v; if (fo_isface(i)) faces_set(); return 1; }
/* 0 as delivered, 1 relaxed, 2 classic. The pages about looks and speed keep what he has chosen */
static int fo_preset(int k) { int c = 0; for (int i = 0; i < FO_N; i++) { if (FOL[i].page == FOP_DISPLAY || FOL[i].page == FOP_SPEED || !strcmp(FOL[i].sec, "trophies")) continue; int v = k == 1 ? FOL[i].relaxed : k == 2 ? FOL[i].classic : FO_D; c += fo_set(i, v == FO_D ? FOL[i].def : v); } FO_LOG("preset %d: %d settings changed\n", k, c); return c; }
static int fo_reset(int page) { int c = 0; for (int i = 0; i < FO_N; i++) if (FOL[i].page == page && fo_can(i)) c += fo_set(i, FOL[i].def); return c; }

/* ---- the window ---- */
enum { FOH_TAB = 8000, FOH_DONE = 9000, FOH_RESET, FOH_PRE, FOH_TURN = 9100 };
typedef struct { int x, y, w, h; } fol_t;
static void fo_layout(fol_t* l, int sw, int sh) { l->w = 1000; l->h = 620; l->x = (sw - l->w) / 2; l->y = (sh - l->h) / 2; }
static int fo_tab(const fol_t* l, int p, int* b) { b[0] = l->x + 14; b[1] = l->y + 76 + 44 * p; b[2] = b[0] + 154; b[3] = b[1] + 39; return 1; }
/* sixteen settings fit a page. More: the page gets sheets, "1 of 2" beside its title with an arrow on each side. Nothing is ever drawn outside the window */
static int fo_count(int page) { int n = 0; for (int k = 0; k < FO_N; k++) n += FOL[k].page == page; return n; }
static int fo_sheets(int page) { int n = fo_count(page); return n > 2 * FO_ROWS ? (n + 2 * FO_ROWS - 1) / (2 * FO_ROWS) : 1; }
static int fo_turn(int by) { int n = fo_sheets(g_fo_page), was = g_fo_sheet; g_fo_sheet = (g_fo_sheet + by + n) % n; return g_fo_sheet != was; }
static int fo_arrow(const fol_t* l, int k, int* b) { b[0] = l->x + l->w - (k ? 58 : 170); b[1] = l->y + 16; b[2] = b[0] + 33; b[3] = b[1] + 31; return fo_sheets(g_fo_page) > 1; }
static int fo_row(const fol_t* l, int i, int* b) { int r = 0; for (int k = 0; k < i; k++) r += FOL[k].page == FOL[i].page; int sheet = r / (2 * FO_ROWS); r %= 2 * FO_ROWS; b[0] = l->x + (FOP_N > 1 ? 184 : 24) + (FOP_N > 1 ? 404 : 480) * (r / FO_ROWS); b[1] = l->y + 74 + 54 * (r % FO_ROWS); b[2] = b[0] + 395; b[3] = b[1] + 49; return FOL[i].page == g_fo_page && sheet == g_fo_sheet; }
static void fo_seg(const int* b, int n, int k, int* q) { int w = (b[2] - b[0] - 16) / n; q[0] = b[0] + 10 + w * k; q[2] = q[0] + w - 4; q[1] = b[1] + 25; q[3] = b[1] + 45; }
static void fo_btn(const fol_t* l, int id, int* b) { static const int X[5][2] = { { 875, 976 }, { 700, 864 }, { 184, 344 }, { 352, 440 }, { 448, 568 } }; int k = id - FOH_DONE; b[0] = l->x + X[k][0]; b[2] = l->x + X[k][1]; b[1] = l->y + 562; b[3] = l->y + 601; }
static int fo_buttons(void) { return FOP_N > 1 ? 5 : 2; }
/* row * 8 + step, a tab, a button, or -1 */
static int fo_at(const fol_t* l, int mx, int my) { int b[4]; for (int k = 0; k < 2; k++) if (fo_arrow(l, k, b) && pcd_in(b, mx, my)) return FOH_TURN + k; for (int k = 0; k < fo_buttons(); k++) { fo_btn(l, FOH_DONE + k, b); if (pcd_in(b, mx, my)) return FOH_DONE + k; } if (FOP_N > 1) for (int p = 0; p < FOP_N; p++) { fo_tab(l, p, b); if (pcd_in(b, mx, my)) return FOH_TAB + p; }
    for (int i = 0; i < FO_N; i++) { if (!fo_row(l, i, b) || !pcd_in(b, mx, my)) continue; for (int k = 0; k < FOL[i].n; k++) { int q[4]; fo_seg(b, FOL[i].n, k, q); if (pcd_in(q, mx, my)) return i * 8 + k; } return i * 8 + 7; } return -1; }
static void fo_when(int i, char* o, int cap, unsigned* c) { static const char* const T[4] = { "At once", "From the next games", "After a restart", "New careers, after a restart" }; *c = 0x94A2B0; if (fo_waits(i)) { *c = PC_GOLD; snprintf(o, cap, FOL[i].when == FO_NEW ? "Changed: new careers, after a restart" : "Changed: counts after a restart"); return; }
    snprintf(o, cap, "%s", T[fo_live(i) ? FO_NOW : FOL[i].when == FO_NOW ? FO_BOOT : FOL[i].when]); }
static void fo_line(const fol_t* l, int i, int hot) { int b[4]; if (!fo_row(l, i, b)) return; const fo_t* f = &FOL[i]; int can = fo_can(i), v = g_fo_cur[i], h = hot >= 0 && hot < FOH_TAB && hot / 8 == i, sub = fo_isface(i) && strcmp(f->key, "enabled"); char t[90]; unsigned c; ui_fill(b[0], b[1], b[2], b[3], h && can ? 0x222C37 : 0x18202A); fo_when(i, t, sizeof t, &c);
    if (fo_isface(i) && !g_mf_up && !sub) { char* d = strrchr(g_mf_dir, '\\'); snprintf(t, sizeof t, "No faces here: the folder %.40s is missing", d ? d + 1 : g_mf_dir); c = PC_GOLD; } else if (fo_isface(i) && !g_mf_up) t[0] = 0; else if (!can && FOL[i].when <= FO_GAME && !fo_isface(i)) snprintf(t, sizeof t, "Not during a game");
    if (!f->n) { int x = b[0] + 8 + (sub ? 24 : 0), y = b[1] + 6, on = v != 0; ui_fill(x, y, x + 21, y + 21, !can ? 0x1E2731 : on ? 0x1E9E57 : 0x26313D); if (on) for (int q = 0; q < 2; q++) { unsigned w = can ? 0xFFFFFF : 0x66727E; pcd_line(x + 5, y + 10 + q, x + 9, y + 14 + q, w); pcd_line(x + 9, y + 14 + q, x + 17, y + 6 + q, w); }
        pcd_ta(on && can ? PF_BOLD : PF_REG, 16, x + 32, b[1] + 22, !can ? 0x66727E : on ? PC_WHITE : 0xC6D0D9, f->name, 0, b[2] - x - 36); pcd_ta(PF_REG, 12, x + 32, b[1] + 41, can || !g_mf_up ? c : 0x66727E, t, 0, b[2] - x - 36); return; }
    int at = -1; for (int k = 0; k < f->n; k++) if (f->v[k] == v) at = k; if (at < 0) { char u[90]; snprintf(u, sizeof u, "Yours: %d. %s", v, t); memcpy(t, u, sizeof u); } int w = pcd_ta(PF_REG, 12, b[2] - 6, b[1] + 17, c, t, 2, 210); pcd_ta(PF_BOLD, 15, b[0] + 10, b[1] + 18, can ? PC_WHITE : 0x66727E, f->name, 0, b[2] - b[0] - w - 28);
    for (int k = 0; k < f->n; k++) { int q[4]; fo_seg(b, f->n, k, q); int hh = can && hot == i * 8 + k; ui_fill(q[0], q[1], q[2], q[3], k == at ? can ? 0x1E9E57 : 0x26313D : hh ? 0x344353 : 0x26313D); pcd_ta(k == at ? PF_BOLD : PF_REG, 13, (q[0] + q[2]) / 2, q[1] + 15, !can ? 0x66727E : k == at ? 0xFFFFFF : 0xC6D0D9, f->s[k], 1, q[2] - q[0] - 4); } }
static void fo_strip(const fol_t* l, int hot) { ui_fill(l->x + 1, l->y + 512, l->x + l->w - 2, l->y + 556, 0x141A21); char t[200] = ""; unsigned c = 0xAEBAC5; static const char* const P[3] = { "Everything about the hockey as the mod is delivered.", "Fewer injuries, dirty plays, complaints and offers you did not ask for.", "As close to the stock game as these settings go." }; int w = 0; for (int i = 0; i < FO_N; i++) w += fo_waits(i);
    if (g_fo_ask >= 0) { snprintf(t, sizeof t, "Sets Realism, Games, League, Front Office and History. Click \"%s\" again to do it.", FO_PRESET[g_fo_ask]); c = PC_GOLD; } else if (hot >= FOH_TURN) snprintf(t, sizeof t, "More settings of this page."); else if (hot >= FOH_PRE) snprintf(t, sizeof t, "%s", P[hot - FOH_PRE]); else if (hot == FOH_RESET) snprintf(t, sizeof t, fo_sheets(g_fo_page) > 1 ? "Puts all settings of this page back to how the mod is delivered." : "Puts this page back to how the mod is delivered."); else if (hot >= 0 && hot < FOH_TAB) snprintf(t, sizeof t, "%s", FOL[hot / 8].help);
    else if (g_fo_bad) { snprintf(t, sizeof t, "The settings file could not be written. Changes hold until you close the game."); c = PC_GOLD; } else if (w) { snprintf(t, sizeof t, "%d change%s will count after you start the game again.", w, w == 1 ? "" : "s"); c = PC_GOLD; } else snprintf(t, sizeof t, "Saved as you click. Point at a setting to see what it does.");
    pcd_ta(PF_REG, 15, l->x + (FOP_N > 1 ? 194 : 34), l->y + 540, c, t, 0, l->w - (FOP_N > 1 ? 214 : 60)); }
static void fo_button(const fol_t* l, int id, int hot) { int b[4]; static const char* const T[2] = { "Done", "Reset This Page" }; fo_btn(l, id, b); int on = hot == id; ui_fill(b[0], b[1], b[2], b[3], id == FOH_DONE ? on ? 0x27B868 : 0x1E9E57 : id >= FOH_PRE && g_fo_ask == id - FOH_PRE ? 0x5A4A14 : on ? 0x344353 : 0x26313D); pcd_ta(PF_BOLD, id >= FOH_PRE ? 14 : 16, (b[0] + b[2]) / 2, b[1] + 26, 0xFFFFFF, id >= FOH_PRE ? FO_PRESET[id - FOH_PRE] : T[id - FOH_DONE], 1, b[2] - b[0] - 8); }
static void fo_draw(const fol_t* l, int hot) { ui_fill(l->x, l->y, l->x + l->w - 1, l->y + l->h - 1, 0x18202A); ui_fill(l->x, l->y, l->x + 5, l->y + 61, 0xC8102E); pcd_ta(PF_HEAD, 28, l->x + 24, l->y + 41, PC_WHITE, MOD_NAME " Options", 0, 400); ui_fill(l->x, l->y + 62, l->x + l->w - 1, l->y + 62, 0x2B3642);
    if (FOP_N > 1) for (int p = 0; p < FOP_N; p++) { int b[4]; fo_tab(l, p, b); int on = p == g_fo_page; ui_fill(b[0], b[1], b[2], b[3], on ? 0x2A3643 : hot == FOH_TAB + p ? 0x222C37 : 0x18202A); if (on) ui_fill(b[0], b[1], b[0] + 3, b[3], 0xF4C430); pcd_ta(on ? PF_BOLD : PF_REG, 16, b[0] + 16, b[1] + 26, on ? PC_WHITE : 0xC6D0D9, FO_PAGE[p], 0, 134); }
    if (FOP_N > 1) { ui_fill(l->x + 175, l->y + 63, l->x + 175, l->y + 511, 0x2B3642); pcd_ta(PF_REG, 13, l->x + 24, l->y + 586, 0x94A2B0, "Ready-made sets", 0, 150); } { int b[4], n = fo_sheets(g_fo_page); for (int k = 0; k < 2; k++) if (fo_arrow(l, k, b)) { ui_fill(b[0], b[1], b[2], b[3], hot == FOH_TURN + k ? 0x344353 : 0x26313D); int x = (b[0] + b[2]) / 2 + (k ? 3 : -3), y = (b[1] + b[3]) / 2; for (int q = 0; q < 2; q++) { if (k) { pcd_line(x - 6, y - 6 + q, x, y + q, 0xFFFFFF); pcd_line(x - 6, y + 6 + q, x, y + q, 0xFFFFFF); } else { pcd_line(x, y + q, x + 6, y - 6 + q, 0xFFFFFF); pcd_line(x, y + q, x + 6, y + 6 + q, 0xFFFFFF); } } } if (n > 1) { char t[24]; snprintf(t, sizeof t, "%d of %d", g_fo_sheet + 1, n); pcd_ta(PF_REG, 15, l->x + l->w - 97, l->y + 37, 0xC6D0D9, t, 1, 74); } }
    for (int i = 0; i < FO_N; i++) fo_line(l, i, hot); fo_strip(l, hot); for (int k = 0; k < fo_buttons(); k++) fo_button(l, FOH_DONE + k, hot); pcd_frame(l->x, l->y, l->x + l->w - 1, l->y + l->h - 1, 0x3A4653); }
/* what a click does. 1 = close */
static int fo_do(int at, int* look) { int ask = g_fo_ask; g_fo_ask = -1; if (at >= FOH_TURN) { fo_turn(at == FOH_TURN ? -1 : 1); return 0; } if (at == FOH_DONE) return 1; if (at == FOH_RESET) { if (fo_reset(g_fo_page) && g_fo_page == FOP_DISPLAY) *look = 1; return 0; } if (at >= FOH_PRE) { if (fo_match()) return 0; if (ask == at - FOH_PRE) fo_preset(ask); else g_fo_ask = at - FOH_PRE; return 0; }
    if (at >= FOH_TAB) { g_fo_page = at - FOH_TAB; g_fo_sheet = 0; return 0; } int i = at / 8, k = at % 8; if (i < 0 || i >= FO_N || !fo_can(i)) return 0; int c = !FOL[i].n ? fo_set(i, !g_fo_cur[i]) : k < FOL[i].n ? fo_set(i, FOL[i].v[k]) : 0; if (c && FOL[i].page == FOP_DISPLAY) *look = 1; return 0; }
/* 1 = something about the looks has changed: the screen under it has to be made again */
#define FO_FITS(w, h) ((w) >= 1000 && (h) >= 640)
static int fo_run(void) { int p, sw, sh, look = 0; unsigned* sf = ui_surface(&p, &sw, &sh); if (!sf || !FO_FITS(sw, sh)) return 0; fol_t l; fo_layout(&l, sw, sh); unsigned* keep = malloc(sw * sh * 4); if (!keep) return 0; ui_unhover(); for (int y = 0; y < sh; y++) memcpy(keep + y * sw, sf + y * p, sw * 4); fo_read(g_fo_cur); g_fo_ask = -1; g_fo_bad = 0; g_fo_sheet = 0;
    void** slot = (void**)VA(0xFD8B60); void* was = *slot; int head = g_pcd_head; if (!g_ui_f_state && g_ui_ok) ui_font_make(); if (g_ui_f_state == 1) *slot = g_ui_f_new; g_pcd_head = g_ui_f_state == 1; int hot = -1, down = 0, press = -1, draw = 1; *VA(0xFD80F6) = 0; *VA(0xFD8AC0) = 0;
    for (;;) { int p2, w2, h2; unsigned* s2 = ui_surface(&p2, &w2, &h2); if (s2 && (w2 != sw || h2 != sh)) break; if (*VA(0xFD8B16)) { *VA(0xFD8B16) = 0; draw = 1; }
        if (draw && s2) { draw = 0; for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) { unsigned v = keep[y * sw + x]; s2[y * p2 + x] = 0xFF000000u | (((v & 0xFF00FF) * 97 >> 8) & 0xFF00FF) | (((v & 0xFF00) * 97 >> 8) & 0xFF00); } fo_draw(&l, hot); *VA(0xF7F9D2) = 1; su_call(VA(0xC646F0), 0, 0, 0, 0); }
        su_call(VA(0xC62A60), 0, 0, 0, 0); if (win_closing()) break; int mx = *(int*)VA(0xFD8ACC), my = *(int*)VA(0xFD8AC4), now = fo_at(&l, mx, my), re = 0;
        if (*VA(0xFD8AC0)) { int c = *VA(0xFD8AC0); *VA(0xFD8AC0) = 0; if (c == 0x1B) break; }
        if (ui_press()) { if (!down) press = now; down = 1; } else if (down) { down = 0; if (now == press && now >= 0) { if (fo_do(now, &look)) break; re = 1; } }
        if ((re || now != hot) && s2) { hot = now; fo_draw(&l, hot); *VA(0xF7F9D2) = 1; su_call(VA(0xC646F0), 0, 0, 0, 0); }
        Sleep(5); }
    *VA(0xFD80F6) = 0; *slot = was; g_pcd_head = head; { int w, h; unsigned* s = ui_surface(&p, &w, &h); if (s && w == sw && h == sh) { for (int y = 0; y < h; y++) memcpy(s + y * p, keep + y * w, w * 4); *VA(0xF7F9D2) = 1; } } free(keep); return look; }

/* ---- the line in the gear menu ---- */
/* 0x905299: ecx = the menu, the separator behind Preferences. 0x9031A0(menu, text; event, value, 0, 0) makes the game's own lines, the caller cleans */
static int __fastcall __attribute__((force_align_arg_pointer)) fo_menu(int menu, void* edx) { (void)edx; if (g_fo_on && (menu & 0xFFFF) != 0xFFFF && pcd_alone() && FO_FITS(*(int*)VA(0xFD8ADC), *(int*)VA(0xFD8AE0))) { int a[4] = { FO_EV, 0, 0, 0 }; su_call(VA(0x9031A0), menu, (int)MOD_NAME " Options", 4, a); } return ((int (__fastcall*)(int, void*))g_fo_sep0)(menu, 0); }
/* -11 = the screen is made again, so new pictures and tables are there; 0 = it stays */
static int __fastcall __attribute__((force_align_arg_pointer)) fo_click(int item, void* edx) { if (g_fo_on && (short)item != -1) { int it = (short)item; if ((su_call(VA(0xC6D720), SU_SM, 0, 1, &it) & 0xFFFF) == FO_EV) { if (!pcd_alone()) return 0; int r = fo_run(); FO_LOG("window closed, looks changed %d\n", r); return r ? -11 : 0; } } return ((su_click_fn)g_fo_click0)(item, edx); }
/* ---- the start screen: one more button of the game's own kind, made after its own ones; mainmenu.inc gives it its place in the foot and paints it. Only while that screen is ours, for the stock one has no room for it ---- */
typedef void (__cdecl *fo_start_fn)(void);
/* a fresh install stands on the game's old look, and nobody would know where ours is. Once, on the first start screen: choose Rinkside the way Preferences does (0x8B1CC0 puts the settings to work and writes game.cfg). Whoever picks another look afterwards keeps it. [ui] first_look=1, 0 afterwards */
static void fo_first_look(void) { static int done; if (done) return; done = 1; if (!g_ui_ok || !g_ini[0] || !GetPrivateProfileIntA("ui", "first_look", 1, g_ini)) return; unsigned char* set = *(unsigned char**)VA(0xFA25A8); if (!set || *(void**)set) return; int was = *(int*)VA(0xFD8D0C), ix = -1; char nm[2008];
    if (was == 0 && *(int*)(set + 0x12C) == 0) { int size = 2000; nm[0] = 0; su_call(VA(0xC7E340), 0, (int)nm, 1, &size); for (int i = 1, n = *(int*)VA(0xFD8D10); i < n && i < 200; i++) { nm[0] = 0; su_call(VA(0xC7E340), i, (int)nm, 1, &size); nm[2000] = 0; if (!lstrcmpiA(nm, "rinkside")) { ix = i; break; } }
        if (ix < 0) { logf_("first look: Rinkside is not among the %d skins, nothing changed", *(int*)VA(0xFD8D10)); return; } *(int*)(set + 0x12C) = ix; lstrcpynA((char*)set + 0x130, nm, 0x100);        /* game.cfg holds the number and the name, and the next start goes by the name */ su_call(VA(0x8B1CC0), (int)set, 0, 0, 0); logf_("first look: Rinkside chosen (number %d), %s", ix, ui_is_rinkside() ? "in place" : "not in place"); if (!ui_is_rinkside()) return; }
    WritePrivateProfileStringA("ui", "first_look", "0", g_ini); }
static void __cdecl __attribute__((force_align_arg_pointer)) fo_start(void) { fo_first_look(); ((fo_start_fn)g_fo_start0)(); if (!g_fo_on || !g_mm_on || !g_ui_ok || !ui_is_rinkside() || !pcd_alone()) return; unsigned char* s = *(unsigned char**)(VA(0xFDD934) + (*(short*)VA(0xFEA26C) < 0 ? 0 : *(short*)VA(0xFEA26C)) * 0x690); if (!s || !FO_FITS(*(int*)(s + 0x391944), *(int*)(s + 0x391948))) return;   /* no button that does nothing */
    int H = *(int*)(s + 0x391948), a[24] = { 2, 0, H - 0x33, 1, H - 0x32, 0, 0, 0x40, 0, 0xC, 3, *(unsigned short*)VA(0xFD8C5C), (int)"EHM Revamped Options", 0, FO_EV, 0, -1, 0, 0, 0, 0, 0, 0, 0 }; su_call(VA(0xC7FED0), (int)s, 0, 24, a); }
static void options_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("options", "enabled", 1, g_ini)) { logf_("options window: off"); return; } if (!g_pcd_on) { logf_("options window: needs the player card's drawing ([ui] player_card), off"); return; } fo_read(g_fo_boot); fo_read(g_fo_cur); g_fo_daily = g_daily_tramp != 0; g_fo_edtick = g_ed_on && g_ed_tick0; g_fo_vstep = g_v2_on && !av_call_ok(0x5ECACC, 0x8E63A0);
    static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, m[4] = { 0x51, 0x56, 0x57, 0x6A }; if (memcmp(VA(0x9031A0), m, 4) || VA(0x905297)[0] != 0x8B || VA(0x905297)[1] != 0xCE || *(int*)VA(0x905268) != 0x418) { logf_("options window: engine differs, off"); return; }
    if (!(g_fo_click0 = ed_front(0x8FDCA0, s, 6, (void*)fo_click, "common screen handler 0x8FDCA0 (options)"))) return; if (!qo_callfront(0x905299, (void*)fo_menu, &g_fo_sep0, "gear menu 0x905299 (options)")) return; g_fo_on = 1;
    if (g_mm_on && !(g_fo_start0 = detour(0x2431F0, s, 6, (void*)fo_start, "start screen 0x6431F0 (options)"))) logf_("options window: not on the start screen"); logf_("options window: on, %d settings", FO_N); }

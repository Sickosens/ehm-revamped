/* Advanced stats in the box score, live and for finished games. Notes: out/BOXSCORE_MAP.md. Nothing of the game's own is moved, replaced or hidden.
   1. Match screen and finished game, tabs "Home Stats" / "Away Stats": the player table has three pages behind its < > arrows. This adds a fourth one after them.
      Below the players: the team's totals and expected goals by period.
   2. Tab "Boxscore": a small extra panel above the game's team stats, only when the window is high enough to have empty space there (about 900 lines).
   A finished game's numbers are kept in ehm_modern_box_id<career number>.dat, one file for all saves of a career: a ring of BX_N games, 512 bytes each. A game is found by date + clubs + a check sum over ice time
   and shots of its players, so a game played again after loading an older save never shows the numbers of the other version, and no rollback is needed.
   Call order: adv_box_end(eng) inside adv_rating, after adv_store. adv_box_install() after adv_install(). [stats] boxscore=1, boxscore_team=1 */
#define BX_N 46000
#define BX_RAM 2048
#define BX_FLUSH 512
#define BX_MAGIC 0x31584245
#pragma pack(push, 1)
typedef struct { unsigned short pid; unsigned x; unsigned char cf, ca, att, hd; } bxp_t;   /* x: ixG 10 bits, xGF 11, xGA 11 (1/100). Goalie: xGA = expected goals against, cf / ca = high-danger shots / goals */
typedef struct { unsigned seq; short day, year; int club[2]; unsigned sig; unsigned short px[2][5]; unsigned char att[2], hd[2]; unsigned short tx[2]; short comp; unsigned char per, ver; bxp_t p[2][23]; } bxg_t;
#pragma pack(pop)
typedef struct { unsigned key, sig, seq; } bxi_t;
typedef struct { int magic, n, rec, idx, pad[12]; } bxh_t;
typedef char bx_size_check[sizeof(bxg_t) == 512 && sizeof(bxi_t) == 12 && sizeof(bxh_t) == 64 ? 1 : -1];
/* what the screens draw */
typedef struct { int ok[2][23]; float ixg[2][23], xgf[2][23], xga[2][23]; int cf[2][23], ca[2][23], att[2][23], hd[2][23]; float px[2][5], tx[2]; int tatt[2], thd[2], per; } bxv_t;
static bxg_t* g_bx_ram; static bxi_t* g_bx_ix; static unsigned g_bx_seq, g_bx_done; static unsigned g_bx_id; static int g_bx_named, g_bx_gen = -1; static int g_bx_on, g_bx_file, g_bx_team /* the switch, options.inc */, g_bx_teamok; static unsigned g_bx_try;   /* g_bx_file: 0 no file yet, 1 its index is in memory, 2 it is there but could not be read: never written before it has been */ static unsigned g_bx_miss, g_bx_ioerr;
#define BXREC(st, s, i) ((unsigned char*)(st) + 0x614 + (s) * 0xA50 + (i) * 0x54)

/* ================= store ================= */
static unsigned bx_key(int d, int y, int c0, int c1) { unsigned h = (unsigned)(d & 0xFFFF) | (unsigned)y << 16; h = (h ^ (h >> 15)) * 2654435761u; h = (h ^ (unsigned)c0 ^ (h >> 13)) * 2246822519u; h = (h ^ (unsigned)c1 ^ (h >> 16)) * 3266489917u; return h ^ (h >> 14); }
/* one player's part of the check sum: shots on goal, power-play and shorthanded time, shifts. 0x8F5F40 copies these bytes from the engine to the record unchanged */
static unsigned bx_mix(int s, int i, int pid, unsigned sog, const unsigned char* t4, unsigned sh) { unsigned h = ((unsigned)pid * 2654435761u) ^ (sog << 24 | sh << 16 | (unsigned)(s * 23 + i)); h = (h ^ (h >> 15)) * 2246822519u; h ^= (unsigned)t4[0] | (unsigned)t4[1] << 8 | (unsigned)t4[2] << 16 | (unsigned)t4[3] << 24; h = (h ^ (h >> 13)) * 3266489917u; return h ^ (h >> 16); }
static unsigned bx_sig_stats(const unsigned char* st) { unsigned h = 1; for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { const unsigned char* r = BXREC(st, s, i); int pid = *(const int*)r; if (pid >= 0 && r[0x15] < 24) h += bx_mix(s, i, pid, r[0x1E], r + 0x31, r[0x35]); } return h; }
static void bx_path(char* b, int n) { snprintf(b, n, "%sehm_modern_box_id%08x.dat", g_dir, g_bx_id); }
static int bx_disk(void) { return g_bx_id && g_bx_named; }   /* nothing on disk for a career that was never saved */
#define BX_IXAT(k) ((long)(sizeof(bxh_t) + (unsigned)(k) * sizeof(bxi_t)))
#define BX_AT(k) ((long)(sizeof(bxh_t) + BX_N * sizeof(bxi_t) + (unsigned)(k) * sizeof(bxg_t)))
static int bx_again(int now);
static void bx_flush(void) { if (!bx_disk() || g_bx_done == g_bx_seq) return; { char x[600]; bx_path(x, sizeof x); if (!g_bx_file && GetFileAttributesA(x) != INVALID_FILE_ATTRIBUTES) g_bx_file = 2; }   /* there, and nobody has read it yet */ if (g_bx_file == 2 && !bx_again(1)) { g_bx_ioerr++; return; } char p[600]; bx_path(p, sizeof p); FILE* f = g_bx_file ? fopen(p, "r+b") : 0; int ok = 1; if (!f && g_bx_file && GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES) { g_bx_ioerr++; return; }   /* there, but another program holds it: try again later, never overwrite it */
    if (g_bx_seq - g_bx_done > BX_RAM) g_bx_done = g_bx_seq - BX_RAM;
    if (!f) { f = fopen(p, "w+b"); if (!f) { g_bx_ioerr++; return; } bxh_t h; memset(&h, 0, sizeof h); h.magic = BX_MAGIC; h.n = BX_N; h.rec = sizeof(bxg_t); h.idx = sizeof(bxi_t); ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(g_bx_ix, sizeof(bxi_t), BX_N, f) == BX_N; }
    /* first the games, then the index that points at them */
    for (unsigned q = g_bx_done + 1, first = 1; ok && q <= g_bx_seq; q++, first = 0) { if (first || q % BX_N == 0) ok = !fseek(f, BX_AT(q % BX_N), SEEK_SET); if (ok) ok = fwrite(&g_bx_ram[q % BX_RAM], sizeof(bxg_t), 1, f) == 1; } if (fflush(f)) ok = 0;
    for (unsigned q = g_bx_done + 1, first = 1; ok && q <= g_bx_seq; q++, first = 0) { if (first || q % BX_N == 0) ok = !fseek(f, BX_IXAT(q % BX_N), SEEK_SET); if (ok) ok = fwrite(&g_bx_ix[q % BX_N], sizeof(bxi_t), 1, f) == 1; }
    if (fclose(f)) ok = 0; if (ok) { g_bx_done = g_bx_seq; g_bx_file = 1; } else g_bx_ioerr++; }
/* the index of the career's file into ix, broken entries out. 1 = there, 0 = no file (or not one of ours), 2 = there, but another program holds it. *top = the newest game, *n = how many */
static int bx_index(bxi_t* ix, unsigned* top, int* n) { *top = 0; *n = 0; memset(ix, 0, BX_N * sizeof(bxi_t)); char p[600]; bx_path(p, sizeof p);
    if (g_save_old[0] && g_bx_id == sf_id() && GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { char o[600]; snprintf(o, sizeof o, "%sehm_modern_box_%s.dat", g_dir, g_save_old); if (!CopyFileA(o, p, TRUE) && GetFileAttributesA(o) != INVALID_FILE_ATTRIBUTES && GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) return 2; }   /* once, from v1.17 or older */
    FILE* f = fopen(p, "rb"); if (!f) return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES ? 2 : 0; bxh_t h; memset(&h, 0, sizeof h); int hd = fread(&h, sizeof h, 1, f) == 1, r = hd && h.magic == BX_MAGIC && h.n == BX_N && h.rec == sizeof(bxg_t) && h.idx == sizeof(bxi_t), all = r && fread(ix, sizeof(bxi_t), BX_N, f) == BX_N;
    if (!all) { memset(ix, 0, BX_N * sizeof(bxi_t)); r = (r || !hd) && (fseek(f, 0, SEEK_END) || ftell(f) >= BX_AT(0)) ? 2 : 0; fclose(f); return r; }   /* long enough and still not readable: a lock; too short: broken off when it was made */
    fclose(f); for (unsigned k = 0; k < BX_N; k++) { unsigned q = ix[k].seq; if (!q) continue; if (q % BX_N != k || q > 0x7FFFFFFF) { memset(&ix[k], 0, sizeof(bxi_t)); continue; } ++*n; if (q > *top) *top = q; } return 1; }
static void bx_open(void) { g_bx_id = sf_id(); g_bx_named = sf_named(); memset(g_bx_ix, 0, BX_N * sizeof(bxi_t)); memset(g_bx_ram, 0, BX_RAM * sizeof(bxg_t)); g_bx_seq = g_bx_done = 0; g_bx_file = 0; if (!bx_disk()) return;
    int n; g_bx_file = bx_index(g_bx_ix, &g_bx_seq, &n); g_bx_done = g_bx_seq; g_bx_try = GetTickCount();
    if (g_log) fprintf(g_log, "BOXLOAD id=%08x games=%d last=%u%s\n", g_bx_id, n, g_bx_seq, g_bx_file == 2 ? ", the file is held by another program: tried again later" : ""); }
/* the file could not be read when the career was loaded: once more. The games played since then are numbered on from its last one. 1 = the file may be written now */
static int bx_again(int now) { if (g_bx_file != 2) return 1; if (!now && GetTickCount() - g_bx_try < 3000) return 0; g_bx_try = GetTickCount(); bxi_t* ix = malloc(BX_N * sizeof(bxi_t)); bxg_t* ram = calloc(BX_RAM, sizeof(bxg_t)); unsigned top = 0, m = g_bx_seq < BX_RAM ? g_bx_seq : BX_RAM; int n = 0, r = ix && ram ? bx_index(ix, &top, &n) : 2;
    if (r != 2) { for (unsigned j = 1; j <= m; j++) { unsigned o = g_bx_seq - m + j, q = top + j; bxg_t* g = &ram[q % BX_RAM]; *g = g_bx_ram[o % BX_RAM]; g->seq = q; bxi_t* x = &ix[q % BX_N]; *x = g_bx_ix[o % BX_N]; x->seq = q; } memcpy(g_bx_ix, ix, BX_N * sizeof(bxi_t)); memcpy(g_bx_ram, ram, BX_RAM * sizeof(bxg_t)); g_bx_done = top; g_bx_seq = top + m; g_bx_file = r; if (g_log) fprintf(g_log, "BOXLOAD id=%08x games=%d last=%u, read later, %u new ones behind them\n", g_bx_id, n, top, m); }
    free(ix); free(ram); return r != 2; }
/* another career was loaded or started */
static void bx_sync(void) { if (g_bx_gen != g_sf_gen) { bx_flush(); bx_open(); g_bx_gen = g_sf_gen; } else if (g_bx_file == 2) bx_again(0); }
/* the game was saved: only the games since the last time are added */
static void bx_saved(void) { if (!g_bx_on || !g_adv_ready) return; ALOCK(); bx_sync(); g_bx_named = sf_named(); bx_flush(); AUNLOCK(); }
static unsigned bx_q(double v, unsigned hi) { v = v * 100 + 0.5; return !(v > 0) ? 0 : v >= hi ? hi : (unsigned)v; }
static unsigned char bx_b(int v) { return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* one player of the running game -> view */
static void bx_take(bxv_t* v, const agame_t* g, int s, int i, int ix, int sog) { const float* f = g->f[s][ix]; const unsigned short* c = g->c[s][ix]; int gk = i < 3; v->ok[s][i] = 1; v->ixg[s][i] = f[AF_IXG]; v->xgf[s][i] = f[AF_XGF]; v->xga[s][i] = gk ? f[AF_GXGA] : f[AF_XGA];
    v->cf[s][i] = gk ? c[AC_HD] : c[AC_CF]; v->ca[s][i] = gk ? c[AC_HDG] : c[AC_CA]; v->att[s][i] = c[AC_ATT] > sog ? c[AC_ATT] : sog; v->hd[s][i] = c[AC_IHD]; v->tx[s] += f[AF_IXG]; v->tatt[s] += v->att[s][i]; v->thd[s] += c[AC_IHD]; }
static void bx_periods(bxv_t* v, const agame_t* g) {
#ifdef ADV_PERIODS
    v->per = 1; for (int s = 0; s < 2; s++) for (int k = 0; k < 5; k++) v->px[s][k] = g->px[s][k];
#else
    (void)v; (void)g;
#endif
}
/* end of a game, both engines, every competition: called by adv_rating while the counters are still there */
void adv_box_end(unsigned char* eng) { if (!g_bx_on || !g_adv_ready || !eng || !readable(eng, 0x2610)) return; ALOCK(); agame_t* g = adv_game(eng, 0); if (g && g->shots) { bx_sync(); static bxv_t v; memset(&v, 0, sizeof v);
        unsigned q = g_bx_seq + 1; bxg_t* r = &g_bx_ram[q % BX_RAM]; memset(r, 0, sizeof *r); r->seq = q; r->day = AI16(eng, 0x17D0); r->year = AI16(eng, 0x17D2); r->club[0] = AI32(eng, 0x17C8); r->club[1] = AI32(eng, 0x17CC); r->comp = (short)g->comp; r->ver = 1; r->sig = 1;
        for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* p = adv_player(eng, s, i); int pid = p ? AI32(p, 0x50) : -1; if (pid < 0) continue; const unsigned char* S = p + 0x764; r->sig += bx_mix(s, i, pid, S[0x15], S + 0x10, S[0xD]);
            bx_take(&v, g, s, i, p[0x665], S[0x15]); bxp_t* o = &r->p[s][i]; o->pid = (unsigned short)(pid % 65535 + 1); o->x = bx_q(v.ixg[s][i], 1023) | bx_q(v.xgf[s][i], 2047) << 10 | bx_q(v.xga[s][i], 2047) << 21; o->cf = bx_b(v.cf[s][i]); o->ca = bx_b(v.ca[s][i]); o->att = bx_b(v.att[s][i]); o->hd = bx_b(v.hd[s][i]); }
        bx_periods(&v, g); r->per = (unsigned char)v.per; for (int s = 0; s < 2; s++) { for (int k = 0; k < 5; k++) r->px[s][k] = (unsigned short)bx_q(v.px[s][k], 65535); r->tx[s] = (unsigned short)bx_q(v.tx[s], 65535); r->att[s] = bx_b(v.tatt[s]); r->hd[s] = bx_b(v.thd[s]); }
        bxi_t* x = &g_bx_ix[q % BX_N]; x->key = bx_key(r->day, r->year, r->club[0], r->club[1]); x->sig = r->sig; x->seq = q; g_bx_seq = q; if ((q - g_bx_done) % BX_FLUSH == 0) bx_flush(); }
    AUNLOCK(); }
static int bx_fetch(unsigned q, bxg_t* o) { if (g_bx_ram[q % BX_RAM].seq == q) { *o = g_bx_ram[q % BX_RAM]; return 1; } if (!bx_disk() || g_bx_file != 1 || q > g_bx_done) return 0; char p[600]; bx_path(p, sizeof p); FILE* f = fopen(p, "rb"); if (!f) return 0; int ok = !fseek(f, BX_AT(q % BX_N), SEEK_SET) && fread(o, sizeof *o, 1, f) == 1 && o->seq == q; fclose(f); return ok; }
/* the game behind a match record. st = the 0x17F0-byte record, eng = its engine while it is being played (else 0). Returns 0 when nothing is known about it */
/* P324: while other games of the evening are computed the counters of the career are in place, not those of the match on the screen (replay.inc keeps them apart). For the length of a look they are brought back: in a break,
   when the match makes no step, the strip said 0 */
int rx_show(unsigned char* eng); void rx_hide(int k); void* rx_view(unsigned char* eng, void* var); static int bx_view1(unsigned char* st, unsigned char* eng, int live, bxv_t* v);
static int bx_view(unsigned char* st, unsigned char* eng, int live, bxv_t* v) { int k = rx_show(eng), r = bx_view1(st, eng, live, v); rx_hide(k); return r; }
static int bx_view1(unsigned char* st, unsigned char* eng, int live, bxv_t* v) { memset(v, 0, sizeof *v); if (!g_bx_on || !g_adv_ready || !st || !readable(st, 0x17F0)) return 0; int found = 0; ALOCK();
    if (eng && readable(eng, 0x2610)) for (int k = 0; k < 8 && !found; k++) { agame_t* g = (agame_t*)rx_view(eng, g_adv_gm) + k; if (g->eng != eng || g->day != AI32(eng, 0x17D0) || g->id0 != adv_first_id(eng, 0) || g->id1 != adv_first_id(eng, 1)) continue; found = 1; if ((unsigned)AI32(eng, 0x1730) + 2000u < g->last_t) { v->per = 1; break; }   /* these counts are from the run ahead to the end that looks for the highlights: the game on the screen has not got there. It showed the end of the game before the first face-off */
            bx_periods(v, g);
            for (int s = 0; s < 2; s++) for (int i = 0; i < 23; i++) { unsigned char* r = BXREC(st, s, i); if (AI32(r, 0) >= 0 && r[0x15] < 24) bx_take(v, g, s, i, r[0x15], r[0x1E]); } }
    if (!found && live && eng && readable(eng, 0x2610) && !eng[0x2600] && eng[0x1745] < 0x14) { v->per = 1; found = 1; }   /* not over and nothing has happened yet: nothing, and not the same game as it went before a save was loaded */
    if (!found && adv_sync()) { bx_sync(); unsigned key = bx_key(AI16(st, 8), AI16(st, 0xA), AI32(st, 0), AI32(st, 4)), sig = bx_sig_stats(st), best = 0, any = 0; for (unsigned k = 0; k < BX_N; k++) if (g_bx_ix[k].seq && g_bx_ix[k].key == key) { if (g_bx_ix[k].seq > any) any = g_bx_ix[k].seq; if (g_bx_ix[k].sig == sig && g_bx_ix[k].seq > best) best = g_bx_ix[k].seq; }
        if (!best && any) { if (live) best = any; else if (g_bx_miss++ < 20 && g_log) fprintf(g_log, "BOXMISS day=%d/%d clubs=%d-%d sig=%08x stored=%08x\n", AI16(st, 8), AI16(st, 0xA), AI32(st, 0), AI32(st, 4), sig, g_bx_ix[any % BX_N].sig); }   /* the screen of the game that has just ended: its newest version is the right one */
        static bxg_t b; if (best && bx_fetch(best, &b) && b.day == AI16(st, 8) && b.year == AI16(st, 0xA) && b.club[0] == AI32(st, 0) && b.club[1] == AI32(st, 4)) { found = 1; v->per = b.per;
            for (int s = 0; s < 2; s++) { for (int k = 0; k < 5; k++) v->px[s][k] = b.px[s][k] / 100.0f; v->tx[s] = b.tx[s] / 100.0f; v->tatt[s] = b.att[s]; v->thd[s] = b.hd[s];
                for (int i = 0; i < 23; i++) { bxp_t* o = &b.p[s][i]; int pid = AI32(BXREC(st, s, i), 0); if (pid < 0 || !o->pid || o->pid != (unsigned short)(pid % 65535 + 1)) continue; v->ok[s][i] = 1; v->ixg[s][i] = (o->x & 1023) / 100.0f; v->xgf[s][i] = (o->x >> 10 & 2047) / 100.0f; v->xga[s][i] = (o->x >> 21) / 100.0f; v->cf[s][i] = o->cf; v->ca[s][i] = o->ca; v->att[s][i] = o->att; v->hd[s][i] = o->hd; } } } }
    AUNLOCK(); return found; }

/* ================= screen ================= */
static void* bx_scr(void) { int u = *(short*)VA(0xFEA26C); return u < 0 || u >= 30 ? 0 : *(void**)(VA(0xFDD934) + u * 0x690); }
static int bx_height(void) { unsigned char* s = bx_scr(); return s ? *(int*)(s + 0x391948) : 0x300; }
static int bx_width(void) { unsigned char* s = bx_scr(); return s ? *(int*)(s + 0x391944) : 0x400; }
static int bx_get(int slot) { return ((int (__thiscall*)(void*, int))VA(0xC6BEE0))(VA(0xFDD130), slot); }
static void bx_put(int slot, int val) { ((void (__thiscall*)(void*, int, int, int))VA(0xC6C140))(VA(0xFDD130), slot, val, 0); }
static int bx_col(unsigned va) { return *(unsigned short*)VA(va); }
/* a plain text cell, the call the box score makes for its own (0x646693) */
static int bx_new(int menu, int col, int row, int color, const char* t) { return (short)((int (__stdcall*)(int, int, int, int, int, int, int, int, const char*, int))VA(0xC70030))(menu, col, row, 2, 0, 0xC, 3, color, t, 0); }
/* create: a new cell; update: the text of cell *id when it changed. Cells are numbered in the order they are made, as the vanilla table relies on too */
static void bx_text(int make, int* id, int menu, int col, int row, int color, const char* t) { if (make) { int n = bx_new(menu, col, row, color, t); if (*id < 0) *id = n; return; }
    unsigned char* s = bx_scr(); if (*id < 0 || !s || *id >= *(short*)(s + 0x3905B2)) { *id = -1; return; } const char* old = ((const char* (__stdcall*)(int))VA(0xC70720))(*id); if (old && strcmp(old, t)) { ((void (__stdcall*)(int, const char*))VA(0xC6E7C0))(*id, t); ((void (__stdcall*)(int, int))VA(0xC6DD20))(*id, 2); } ++*id; }
/* our page: columns 6..16 of the 17, the ones the three vanilla pages use for their numbers */
static const struct { const char *shrt, *full; } g_bxc[11] = { { "ixG", "Individual Expected Goals" }, { "SAT", "Shot Attempts (On Goal, Missed And Blocked)" }, { "HDC", "High-Danger Chances" }, { "xGF", "Expected Goals For While On Ice" }, { "xGA", "Expected Goals Against (Skaters: While On Ice)" }, { "xG%", "Share Of Expected Goals While On Ice" },
    { "CF%", "Share Of Shot Attempts While On Ice (Corsi)" }, { "PnD", "Penalties Drawn" }, { "GSAx", "Goals Saved Above Expected" }, { "HDS", "High-Danger Shots Faced" }, { "HDG", "High-Danger Goals Allowed" } };
static void bx_f(char* o, const char* f, double v) { if (v < 0 && v > -0.005) v = 0; if (!(v > -9999)) v = -9999; if (v > 9999) v = 9999; snprintf(o, 16, f, v); }
static void bx_share(char* o, double a, double b) { if (a + b > 0) bx_f(o, "%.1f", 100 * a / (a + b)); else strcpy(o, "-"); }
/* one player's cell; r = his match record */
static void bx_value(char* o, const bxv_t* v, int s, int i, const unsigned char* r, int k) { strcpy(o, "-"); if (!r[0x2F] && !r[0x30]) { o[0] = 0; return; } if (k == 7) { bx_f(o, "%.0f", r[0x46]); return; } if (!v->ok[s][i]) return;   /* no ice time: empty, as in the vanilla columns */
    if (i < 3) { switch (k) { case 4: bx_f(o, "%.2f", v->xga[s][i]); break; case 8: bx_f(o, "%+.2f", v->xga[s][i] - r[0x1A]); break; case 9: bx_f(o, "%.0f", v->cf[s][i]); break; case 10: bx_f(o, "%.0f", v->ca[s][i]); break; } return; }
    switch (k) { case 0: bx_f(o, "%.2f", v->ixg[s][i]); break; case 1: bx_f(o, "%.0f", v->att[s][i]); break; case 2: bx_f(o, "%.0f", v->hd[s][i]); break; case 3: bx_f(o, "%.2f", v->xgf[s][i]); break; case 4: bx_f(o, "%.2f", v->xga[s][i]); break; case 5: bx_share(o, v->xgf[s][i], v->xga[s][i]); break; case 6: bx_share(o, v->cf[s][i], v->ca[s][i]); break; } }
static void bx_total(char* o, const bxv_t* v, int s, const unsigned char* st, int k) { double t = 0; int any = 0; for (int i = 0; i < 23; i++) { const unsigned char* r = BXREC(st, s, i); if (*(const int*)r < 0 || r[0x15] >= 24) continue; if (k == 7) { t += r[0x46]; continue; } if (i >= 3 || !v->ok[s][i] || (!r[0x2F] && !r[0x30])) continue; any = 1; t += k == 8 ? v->xga[s][i] - r[0x1A] : k == 9 ? v->cf[s][i] : v->ca[s][i]; }
    switch (k) { case 0: case 3: bx_f(o, "%.2f", v->tx[s]); break; case 1: bx_f(o, "%.0f", v->tatt[s]); break; case 2: bx_f(o, "%.0f", v->thd[s]); break; case 4: bx_f(o, "%.2f", v->tx[!s]); break; case 5: bx_share(o, v->tx[s], v->tx[!s]); break; case 6: bx_share(o, v->tatt[s], v->tatt[!s]); break;
        case 7: bx_f(o, "%.0f", t); break; default: if (any) bx_f(o, k == 8 ? "%+.2f" : "%.0f", t); else strcpy(o, "-"); } }
/* the vanilla cells (number, position, name): 0x645A20, ecx = table, dl = type, 11 arguments removed by the caller */
typedef int (__attribute__((regparm(3))) *bx_cell_fn)(int eax, int type, int menu, int make, int id, int row, int row2, int col, const unsigned char* rec, const unsigned char* prev, const unsigned char* st, int side, const signed char* order, int m1);
static void bx_page(int make, int menu) { rc_age(); int side = (signed char)bx_get(0x1B), id = make ? -1 : (short)bx_get(0x1A); if (side != 0 && side != 1) return; unsigned char *obj = (unsigned char*)bx_get(0), *st, *prev = (unsigned char*)bx_get(0x1D), *eng = 0; if (!make && id < 0) return;
    if (obj) { if (!readable(obj, 0x68)) return; st = *(unsigned char**)(obj + 0x64); eng = *(unsigned char**)(obj + 0x5C); } else st = (unsigned char*)bx_get(0x20); if (!st || !readable(st, 0x17F0)) return;
    static bxv_t v; int have = bx_view(st, eng, obj != 0, &v), row = 0; signed char ord[32]; memset(ord, -1, sizeof ord); ((void (__attribute__((regparm(3))) *)(int, int, const void*, signed char*, int))VA(0x5E9240))(0, side, st, ord, 0);   /* the order of the vanilla table */
    char t[24]; int c1 = bx_col(0xFD8C74), c2 = bx_col(0xFD8CC8); static const signed char VC[3][2] = { { 1, 0 }, { 3, 1 }, { 5, 3 } };
    for (int n = 0; n < 23; n++) { int i = ord[n]; if (i < 0 || i > 22) continue; unsigned char* r = BXREC(st, side, i); if (r[0x15] == 0xF8) continue; row = n + 1;
        for (int k = 0; k < 3; k++) { int x = ((bx_cell_fn)VA(0x645A20))(0, VC[k][1], menu, make, id, n, n, VC[k][0], r, prev ? BXREC(prev, side, i) : 0, st, side, ord, -1); if (!make || id < 0) id = (short)x; if (id < 0) return; }
        for (int k = 0; k < 11; k++) { bx_value(t, &v, side, i, r, k); bx_text(make, &id, menu, 6 + k, n, k == 0 || k == 5 || k == 8 ? c1 : c2, t); } }
    /* the table has (height - top - 0x23) / 23 rows (0x5F6C2E); the players come first, our lines take what is left */
    int rows = (bx_height() - (obj ? 0x25 : 1) - 0x86 - 0x23) / 23; static const char* PN[4] = { "1st Period", "2nd Period", "3rd Period", "Overtime" };
    if (row > 0 && row < rows) { bx_text(make, &id, menu, 5, row, c1, have ? "Team" : ""); for (int k = 0; k < 11; k++) { if (have) bx_total(t, &v, side, st, k); else t[0] = 0; bx_text(make, &id, menu, 6 + k, row, c1, t); } row++;
        for (int p = 0; p < 4 && row < rows; p++, row++) { double a = v.px[side][p] + (p == 3 ? v.px[side][4] : 0), b = v.px[!side][p] + (p == 3 ? v.px[!side][4] : 0); int on = have && v.per && (p < 3 || a + b > 0); bx_text(make, &id, menu, 5, row, c2, on ? PN[p] : ""); for (int k = 3; k < 6; k++) { t[0] = 0; if (on) { if (k == 5) bx_share(t, a, b); else bx_f(t, "%.2f", k == 3 ? a : b); } bx_text(make, &id, menu, 6 + k, row, c2, t); } } } }
/* bodies: 0x5F6D30, ecx = 1 create / 0 update, edx = table. Vanilla draws nothing for a page above 2 */
typedef int (__fastcall *bx_body_fn)(int, int);
static int __fastcall bx_body(int make, int menu) { if ((signed char)bx_get(0x1C) != 3 || !bx_scr()) return ((bx_body_fn)VA(0x5F6D30))(make, menu); if ((make & 0xFF) != 0) { int first = *(short*)((unsigned char*)bx_scr() + 0x3905B2); bx_page(1, (short)menu); bx_put(0x1A, *(short*)((unsigned char*)bx_scr() + 0x3905B2) > first ? first : -1); } else bx_page(0, (short)menu); return 0; }
static int bx_head(int kind, int col, int style, const char* t, int ev, int menu, int al, const char* tip) { typedef int (__thiscall *cell_fn)(void*, int, int, int, int, int, int, int, int, int, int, int, int, const char*, int, int, int, int, int, int, int, int, const char*, int, int);
    return (short)((cell_fn)VA(0xC7FED0))(bx_scr(), kind, 0, 0, 0, 0, col, 0, 0x40, 0, 0xC, style, bx_col(0xFD8CC8), t, 0, ev, 0, menu, al, 0, 0, 0, tip, 0, 0); }
/* header: 0x6452D0, ecx = header row, dl = page */
static int __fastcall bx_header(int menu, int page) { if ((signed char)page != 3 || (short)menu == -1 || !bx_scr()) return ((bx_body_fn)VA(0x6452D0))(menu, page); menu = (short)menu; bx_head(2, 4, 6, (const char*)VA(0xF63F9C), 9, menu, 6, 0); int r = bx_head(2, 5, 6, (const char*)VA(0xF63FA8), 10, menu, 7, 0);
    for (int k = 0; k < 11; k++) bx_head(1, 6 + k, 3, g_bxc[k].shrt, 0, menu, k == 10 ? 8 : 7, g_bxc[k].full); if (r >= 0) ((void (__stdcall*)(int, int))VA(0xC6D770))(r, 1); return 0; }   /* > is greyed out on the last page, as vanilla does */
/* "Boxscore" tab: 0x5F1030 draws the team stats between *top and *bottom. Ours: the same column layout, three lines above it, only if that space is free */
static void bx_panel(int top, int free_from) { rc_age(); int y1 = top - 4, y0 = y1 - 88; if (y0 < free_from + 4 || !bx_scr()) return; unsigned char *obj = (unsigned char*)bx_get(0), *st, *eng = 0; if (obj) { if (!readable(obj, 0x68)) return; st = *(unsigned char**)(obj + 0x64); eng = *(unsigned char**)(obj + 0x5C); } else st = (unsigned char*)bx_get(0x20);
    static bxv_t v; if (!bx_view(st, eng, obj != 0, &v)) return; static const unsigned char W[10] = { 1, 5, 2, 2, 1, 1, 5, 2, 2, 1 }; unsigned char lay[0x100] __attribute__((aligned(16))); memset(lay, 0, sizeof lay);
    ((void (__thiscall*)(void*))VA(0xC7C5B0))(lay); ((void (__thiscall*)(void*, int, int, int, int, int, const void*, int, int, int, const void*, int, int, int, int))VA(0xC7C6C0))(lay, 0x6A, y0, bx_width() - 0x6B, y1, 10, W, 3, 0, 10, W, 0, 0, 1, 0); ((void (__thiscall*)(void*))VA(0xC7CE30))(lay);
    int menu = *(short*)(lay + 0x7C), lab = bx_col(0xFD8CC8), val = bx_col(0xFD8C5C); unsigned char* o = *(unsigned char**)VA(0xFA25A8); int A = o && readable(o, 12) ? !(AI32(o, 8) >> 7 & 1) : 1; static const char *L[3] = { "Expected Goals", "Shot Attempts", "High-Danger Chances" }, *P[3] = { "Expected Goals, 1st Period", "Expected Goals, 2nd Period", "Expected Goals, 3rd Period" };   /* which side stands left: the test at 0x5F1164 */
    for (int r = 0; r < 3; r++) { bx_new(menu, 1, r, lab, L[r]); for (int k = 0; k < 2; k++) { int s = k ? !A : A; char t[24]; if (r == 0) bx_f(t, "%.2f", v.tx[s]); else bx_f(t, "%.0f", r == 1 ? v.tatt[s] : v.thd[s]); bx_new(menu, 2 + k, r, val, t); }
        if (v.per) { bx_new(menu, 6, r, lab, P[r]); for (int k = 0; k < 2; k++) { char t[24]; bx_f(t, "%.2f", v.px[k ? !A : A][r]); bx_new(menu, 7 + k, r, val, t); } } }
    ((void (__thiscall*)(void*))VA(0x4E58F0))(lay); }
typedef int (__fastcall *bx_team_fn)(int*, int*);
static int __fastcall bx_team_live(int* top, int* bot) { int y = *top, r = ((bx_team_fn)VA(0x5F1030))(top, bot); if (g_bx_team) bx_panel(y, 0x247); return r; }
static int __fastcall bx_team_done(int* top, int* bot) { int y = *top, r = ((bx_team_fn)VA(0x5F1030))(top, bot); if (g_bx_team) bx_panel(y, 0x25E); return r; }

/* ---- the head of a finished game: "2  0:00  2" after a shoot-out looked like a tie. The winner of the shoot-out gets his goal as in every league's scores, and the clock says Final. [stats] so_score=1 ---- */
static void* g_bxh0; static int bxh_get(int n) { int a = n; return ((int (__thiscall*)(void*, int))VA(0xC6BEE0))(VA(0xFDD130), a); }
static void __cdecl __attribute__((force_align_arg_pointer)) bxh_draw(void) { ((void (__cdecl*)(void))g_bxh0)(); unsigned char *s = bx_scr(), *f = (unsigned char*)bxh_get(0x1F), *r = (unsigned char*)bxh_get(0x20); if (!s || !f || !readable(f, 0x40) || !r || !readable(r, 0x20) || f[0x35] == 0xFF || f[0x36] == 0xFF) return;
    int W = *(int*)(s + 0x391944), n = *(short*)(s + 0x3905B2), ot = f[0x37] != 0xFF && f[0x38] != 0xFF, so = f[0x39] != 0xFF && f[0x3A] != 0xFF && f[0x39] != f[0x3A], a = ot ? f[0x37] : f[0x35], b = ot ? f[0x38] : f[0x36], same = f[0x35] == f[0x36]; if (a > 40 || b > 40) return;
    for (int i = 0; i < n && i < 60; i++) { unsigned char* q = s + 0x169930 + i * 0x468; const int* c = (const int*)(q + 0x10); char *t = (char*)q + 0x2E4, w[8]; if (c[1] < 25 || c[3] > 100 || c[0] < W / 4 || c[2] > W * 3 / 4) continue;
        if (!strcmp(t, "0:00") && c[0] < W / 2 && c[2] > W / 2) { strcpy(t, so ? "F/SO" : same ? "F/OT" : "Final"); continue; }
        if (!so || a != b || c[3] - c[1] < 30) continue; snprintf(w, sizeof w, "%d", a); if (!strcmp(t, w)) { int left = c[2] < W / 2; if (left ? f[0x3A] > f[0x39] : f[0x39] > f[0x3A]) snprintf(t, 8, "%d", a + 1); } } }      /* the home team, first in the fixture, stands on the right */
static void adv_box_install(void) { if (GetPrivateProfileIntA("stats", "so_score", 1, g_ini) && *(unsigned char**)VA(0x5ED771) == VA(0x5ED9C0)) { void* f = (void*)bxh_draw; g_bxh0 = VA(0x5ED9C0); av_poke(0x5ED771, &f, 4); }
    if (!g_adv_ready) { logf_("box score: needs advanced stats, off"); return; } if (g_ini[0] && !GetPrivateProfileIntA("stats", "boxscore", 1, g_ini)) { logf_("box score: off"); return; } g_bx_team = !g_ini[0] || GetPrivateProfileIntA("stats", "boxscore_team", 1, g_ini);
    static const unsigned char s_ar[6] = { 0x84, 0xC0, 0x0F, 0x85, 0x0C, 0x01 }, s_pg[6] = { 0x3C, 0x02, 0x75, 0x0B, 0x6A, 0x01 }, s_cell[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xC0 }; unsigned char* e = (unsigned char*)g_exe_base;
    if (memcmp(VA(0x6453CD), s_ar, 6) || memcmp(VA(0x6454E1), s_pg, 6) || memcmp(VA(0x645A20), s_cell, 6) || !av_call_ok(0x5F6CE1, 0x6452D0) || !av_call_ok(0x5F6D13, 0x5F6D30) || !av_call_ok(0x5F6F26, 0x5F6D30)) { logf_("box score: bytes differ, off"); return; }
    g_bx_ram = VirtualAlloc(0, BX_RAM * sizeof(bxg_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); g_bx_ix = VirtualAlloc(0, BX_N * sizeof(bxi_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!g_bx_ram || !g_bx_ix) { logf_("box score: no memory, off"); return; }
    g_bx_on = 1;
    int ok = patch_call(e, 0x1F6CE1, 0x2452D0, (void*)bx_header, "box score: header") && patch_call(e, 0x1F6D13, 0x1F6D30, (void*)bx_body, "box score: rows") && patch_call(e, 0x1F6F26, 0x1F6D30, (void*)bx_body, "box score: live rows");
    if (ok) { unsigned char three = 3; ok = av_poke(0x6454E2, &three, 1); }   /* last: the > arrow of the third page works only now */
    int tm = av_call_ok(0x5EC38D, 0x5F1030) && av_call_ok(0x5EE095, 0x5F1030) && patch_call(e, 0x1EC38D, 0x1F1030, (void*)bx_team_live, "box score: team panel, live") && patch_call(e, 0x1EE095, 0x1F1030, (void*)bx_team_done, "box score: team panel, finished game");
    g_bx_teamok = tm; logf_("box score: advanced page %s, team panel %s", ok ? "OK" : "FAILED", tm ? g_bx_team ? "OK" : "switched off" : "off"); }

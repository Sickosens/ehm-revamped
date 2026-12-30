#include <math.h>
// EHM Modern v0.3 - research build: observes engine functions and dumps raw data for analysis. Changes no game behaviour.
#include <windows.h>
#include <x86intrin.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#define EHM_TIMESTAMP 1651087084u
static int readable(const void* p, unsigned n); static int g_verbose = 0;
static int g_res = 0;   /* [log] research=1: the per-event, per-shot and per-player research lines (PG PL GB TG SHOTRAW GROLL CACHG SSC TVL TVP ...). 0 = only decisions and season statistics are logged */
enum { H_ADD_EVENT, H_PLAYER_UPDATE, H_SETUP_FROM_STAFF, H_ADD_INJURY, H_FIGHT_DECIDE, H_DAMAGE, H_CONTACT, H_FIZZLE, H_VARIANT, H_ENGSETUP, H_SHOT, H_ASSESS, H_PULL, H_SHIFT, H_SKILL, H_TRADEVAL, H_TRADEDONE, H_COUNT };
typedef struct { unsigned rva; int stolen; unsigned char sig[8]; const char* name; } hookdef;
static const hookdef HOOKS[H_COUNT] = {
  {0x7051A0, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC}, "INGAME_EVENT_HANDLER::add_event"},
  {0x713250, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC}, "INGAME_PLAYER update (0xB13250)"},
  {0x6F3EF0, 5, {0x83,0xEC,0x1C,0x53,0x55,0x8B,0x6C,0x24}, "INGAME_PLAYER::setup_from_staff"},
  {0x0DA530, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC}, "INJURY_MANAGER::add_injury_data"},
  {0x732310, 5, {0x83,0xEC,0x20,0x53,0x55,0x56,0x57,0x8B}, "fight decision (0xB32310)"},
  {0x6E7AF0, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC}, "in-match damage (0xAE7AF0)"},
  {0x6E7470, 6, {0x83,0xEC,0x10,0x53,0x8B,0xC1,0x55,0x56}, "contact action (0xAE7470)"},
  {0x71380E, 6, {0x8B,0x86,0x94,0x06,0x00,0x00,0x85,0xC0}, "fight fizzles / backs down (0xB1380E)"},
  {0x7057BE, 7, {0x0F,0xBF,0x86,0x8E,0xBB,0x00,0x00,0x8A}, "add_event after variant pick (0xB057BE)"},
  {0x6EB8FB, 6, {0x8B,0x86,0xBC,0x17,0x00,0x00,0x8A,0x40}, "engine setup, league levels (0xAEB8FB)"},
  {0x715AB1, 6, {0x89,0x88,0xDC,0x1F,0x00,0x00,0x8B,0x46}, "shot released (0xB15AB1)"},
  {0x721590, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC}, "assess penalty (0xB21590)"},
  {0x71C213, 5, {0x80,0x7C,0x24,0x1C,0x02,0x89,0x4C,0x24}, "late-game goalie pull timing (0xB1C213)"},
  {0x71C67E, 7, {0x80,0xBF,0x68,0x06,0x00,0x00,0x00,0x8B}, "shift length by line (0xB1C67E)"},
  {0x6F79A0, 6, {0x8B,0x45,0x0C,0x0F,0xBE,0xC0,0x66,0x89}, "in-match skill value set (0xAF79A0)"},
  {0x5AB490, 6, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x81,0xEC}, "AI trade value of one player (0x9AB490)"},
  {0x3AF8B0, 6, {0x81,0xEC,0x98,0x03,0x00,0x00,0xA1,0xB0}, "trade completed (0x7AF8B0)"},
};
static FILE *g_log, *g_dump; static unsigned g_shift_star_hit, g_shift_star_app; static int g_role_spread = 0; static unsigned* staff_of(void* pl); static int g_skill_spread_fd = -1; static void skv_ini(void);
/* skill settings are fixed when a player is set up, before the game (and its [varN]) starts: one draw per engine, kept until that engine's game begins */
static struct { void* eng; unsigned t; signed char v, used; } g_skv[256]; static unsigned g_skv_t; static int g_skv_n = 1, g_skv_sp[4], g_skv_fd[4];
static int skv_slot(void* e) { unsigned h = (((unsigned)e >> 4) * 2654435761u) >> 24, b = h; for (unsigned i = 0; i < 16; i++) { unsigned q = (h + i) & 255; if (g_skv[q].eng == e) { g_skv[q].t = ++g_skv_t; return (int)q; } if (!g_skv[q].eng) { b = q; break; } if ((int)(g_skv[q].t - g_skv[b].t) < 0) b = q; }
    g_skv[b].eng = e; g_skv[b].used = 1; g_skv[b].v = 0; g_skv[b].t = ++g_skv_t; return (int)b; }   /* full: the engine not seen for the longest time makes room */
static int g_skill_spread = 100, g_skill_center = 400; static unsigned g_skill_n;
/* ---- quiet mode ([research] quiet=1): the long per-shot and per-goal research lines are dropped, so a season runs at full speed and the log stays small.
   A line is dropped from its tag up to its newline, whichever calls print the pieces. ---- */
static int g_q_on, g_q_skip, g_q_bol = 1;
static int q_noisy(const char* fmt) { static const char* T[] = { "SHOTRAW", "GROLL", "GOALXY", "GOALPATH", "SKL ", "PTS ", "STAFFID", "TEAMID", "TACTIC", "VARIANT", "DMG ", "CACHG", "REL ", "SV ", "GX ", "MISS", "SHOTVAL", "VALOUT", "GOALDN", "GOALSHOT", "TEAM13", "CLUBREC", "FDX", "FDT", "JUMPCHK", "HOLD", 0 };
    for (int i = 0; T[i]; i++) if (!strncmp(fmt, T[i], strlen(T[i]))) return 1; return 0; }
static int q_fprintf(FILE* f, const char* fmt, ...) {
    if (f == g_log && g_q_on) { size_t n = strlen(fmt); int ends = n && fmt[n - 1] == '\n';
        if (!g_q_skip && g_q_bol && q_noisy(fmt)) g_q_skip = 1;
        if (g_q_skip) { if (ends) { g_q_skip = 0; g_q_bol = 1; } return 0; }
        g_q_bol = ends; }
    va_list ap; va_start(ap, fmt); int r = vfprintf(f, fmt, ap); va_end(ap); return r; }
static int q_fputc(int c, FILE* f) { if (f == g_log && g_q_on) { if (g_q_skip) { if (c == '\n') { g_q_skip = 0; g_q_bol = 1; } return c; } g_q_bol = (c == '\n'); } return fputc(c, f); }
#define fprintf q_fprintf
#define fputc q_fputc
/* ---- ice time: the engine gives a line change a shift length (20/30/40/60/90 s from the game state and the line's tactic) and rolls four lines almost evenly.
   Real coaches lean on the top line. shift_lN_pct scales the even-strength shift length of line N; a first line built round a star (best forward at or above shift_star_ca) uses shift_star_pct. ---- */
static int g_shift_pct[4] = { 100, 100, 100, 100 }, g_shift_star_ca = 0, g_shift_star_pct = 100, g_shift_star_lo = 170; static unsigned g_shift_n[4], g_shift_sum[4];
static char g_ini[MAX_PATH];
static void shift_load(void) { static const char* K[4] = { "shift_l1_pct", "shift_l2_pct", "shift_l3_pct", "shift_l4_pct" };
    for (int i = 0; i < 4; i++) { int x = GetPrivateProfileIntA("tune", K[i], 100, g_ini); g_shift_pct[i] = (x >= 30 && x <= 200) ? x : 100; }
    { int x = GetPrivateProfileIntA("tune", "shift_star_ca", 0, g_ini); g_shift_star_ca = (x >= 0 && x <= 200) ? x : 0; x = GetPrivateProfileIntA("tune", "shift_star_pct", 100, g_ini); g_shift_star_pct = (x >= 50 && x <= 200) ? x : 100;
      x = GetPrivateProfileIntA("tune", "shift_star_from_ca", 170, g_ini); g_shift_star_lo = (x >= 100 && x <= 199) ? x : 170; } }
static int g_pull_on = 0, g_pull_base = 36, g_pull_goal = 2, g_pull_maxdown = 1, g_pull_coach = 100, g_pull_maxdown_po = 3, g_pull_po = 2; static unsigned g_pull_set, g_pulls, g_en_goals, g_pull_poset;
static char g_dir[MAX_PATH];
static char g_buf[1 << 16], g_dbuf[1 << 18];
static int g_log_events = 1, g_dump_on = 0;
static unsigned g_fd_calls, g_fd_target, g_games, g_contact[1200];
static int g_doy = 280, g_season_year;   /* last game date seen (day of year), season start year */
/* v0.86 speed: settings were re-read (~120 ini lookups) and the heat memory file rewritten after EVERY game (~650 games a day
   across all leagues). Now the ini is re-read only when the file changes, and heat memory is written with the save (savefile.inc). */
static volatile int g_cache_reset;
static FILETIME g_ini_ft;
/* speed: the file date is looked at once a second at most; g_ini_gen goes up when the file changed, and everything that keeps ini values compares it */
static unsigned g_ini_gen;
static void ini_poll(void) { static DWORD last; static int any; DWORD t = GetTickCount(); if (any && t - last < 1000) return; any = 1; last = t; WIN32_FILE_ATTRIBUTE_DATA fa; if (!GetFileAttributesExA(g_ini, GetFileExInfoStandard, &fa)) { g_ini_gen++; return; }
    if (g_ini_gen && CompareFileTime(&fa.ftLastWriteTime, &g_ini_ft) == 0) return; g_ini_ft = fa.ftLastWriteTime; g_ini_gen++; }
static int ini_changed(void) { static unsigned seen; ini_poll(); if (seen == g_ini_gen) return 0; seen = g_ini_gen; return 1; }

static int g_aggr_boost = 0, g_aggr_cap = 45;
static int g_scrums = 0, g_brawl_text = 0; static unsigned g_scrum_fired, g_brawl_fired, g_goalie_fired;
static void* g_exe_base;
static int g_qpen_base = 2250;   /* quick sim: the engine calls a penalty when a per-tick value beats rand(4500) + team value + this base (stock 2250). Higher = fewer penalties in background leagues. */
static int g_qd_base = 35;   /* quick sim: a defenceman's weight when the scorer is picked (forwards 100, centres 95; stock 35, +30 or +45 for an offensive defenceman). Stock gives defencemen 30% of background-league goals. */
static int g_qd_bonus = 30;
static void quick_d_apply(const char* ini) { if (!g_exe_base || !ini || !ini[0]) return; int v = GetPrivateProfileIntA("tune", "quick_d_goal_base", 35, ini); if (v < 5 || v > 100) v = 35; int b = GetPrivateProfileIntA("tune", "quick_d_goal_bonus", 30, ini); if (b < 0 || b > 80) b = 30; if (v == g_qd_base && b == g_qd_bonus) return;
    unsigned char* t = (unsigned char*)g_exe_base + 0x72EDF7; DWORD old; if (t[0] != 0xB8 || t[0x2a] != 0x6B || t[0x2b] != 0xC1 || t[0x2d] != 0x83 || t[0x2e] != 0xC0) return;   /* b2edf7 mov eax,base | b2ee21 imul eax,ecx,45 | b2ee24 add eax,base | b2ee2c..b2ee39 eax = ecx*30 + base */
    if (!VirtualProtect(t, 0x48, PAGE_EXECUTE_READWRITE, &old)) return; memcpy(t + 1, &v, 4); t[0x2c] = (unsigned char)(b * 3 / 2); t[0x2f] = (unsigned char)v;
    { unsigned char* e = t + 0x35; e[0] = 0x6B; e[1] = 0xC1; e[2] = (unsigned char)b; e[3] = 0x83; e[4] = 0xC0; e[5] = (unsigned char)v; memset(e + 6, 0x90, 8); }
    VirtualProtect(t, 0x48, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 0x48); g_qd_base = v; g_qd_bonus = b; }
static void quick_pen_apply(const char* ini) { if (!g_exe_base || !ini || !ini[0]) return; int v = GetPrivateProfileIntA("tune", "quick_pen_base", 2250, ini); if (v < 1000 || v > 20000) v = 2250; if (v == g_qpen_base) return;
    unsigned char* t = (unsigned char*)g_exe_base + 0x72AD7B; DWORD old; if (t[0] == 0xE8) { g_qpen_base = v; return; }   /* leagues.inc stands there and reads the variable */ if (t[0] != 0x81 || t[1] != 0xC1) return; if (!VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) return; memcpy(t + 2, &v, 4); VirtualProtect(t, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 6); g_qpen_base = v; }

typedef void (__attribute__((thiscall)) *add_event_t)(void* self, int id, void* eng, int p1, int t1, int p2, int t2, int p3, int t3, int extra);
/* fire one of the game's OWN commentary events (same call the engine makes) */
static void fire_event(void* eng, int id, void* p1, void* p2) {
    if (!readable(eng, 0x2600) || !readable(p1, 0x800)) return;
    void* h = *(void**)((char*)eng + 0x2500); if (!readable(h, 64)) return;
    int t1 = *(unsigned char*)((char*)p1 + 0x664), i1 = *(unsigned char*)((char*)p1 + 0x665);
    int t2 = !t1, i2 = -1; if (readable(p2, 0x800)) { t2 = *(unsigned char*)((char*)p2 + 0x664); i2 = *(unsigned char*)((char*)p2 + 0x665); }
    ((add_event_t)((char*)g_exe_base + 0x7051A0))(h, id, eng, i1, t1, i2, t2, -1, t1, 0);
}
static unsigned char g_comp_seen[8192], g_lg_loaded[8192]; static short g_lg_fight[8192], g_lg_rough[8192], g_lg_will[8192], g_lg_cool[8192], g_lg_chal[8192]; static int g_base_cool = 100, g_base_chal = 100; static char g_ini[MAX_PATH]; static int g_cur_comp = -1, g_base_will_pct = 100;
static int g_scan_n, g_flush;
#include "heat.h"
void camp_pick(void* pl);
/* ---- memory: who did what to whom, carried between games (heat.c). Feeds the engine's own anger byte. ---- */
static mem_store g_mem; static int g_heat_on, g_mem_dirty, g_mem_gen = -1;
#define MAXPM 4096
static void* g_pm_pl[MAXPM]; static unsigned* g_pm_st[MAXPM]; static int g_pm_n;       /* this game's players -> their database person record */
static int readable(const void* p, unsigned n);
static unsigned* rp_staff(void* pl);   /* replay.inc: the men of the match in progress; the ring below forgets after some 100 games */
static unsigned* staff_of(void* pl) { unsigned* own = rp_staff(pl); if (own) return own; int n = g_pm_n < MAXPM ? g_pm_n : MAXPM; for (int k = 1; k <= n; k++) { int i = (g_pm_n - k) & (MAXPM - 1); if (g_pm_pl[i] == pl) return g_pm_st[i]; } return 0; }   /* newest first; the list is a ring and is never wiped, because several games are set up before the first one ends */
static int person_id(void* pl) { unsigned* st = staff_of(pl); return readable(st, 0x84) ? (int)st[2] : -1; }
static int club_id(void* pl) { unsigned* st = staff_of(pl); if (!readable(st, 0x84)) return -1; unsigned* cl = (unsigned*)st[13]; return readable(cl, 16) ? (int)cl[2] : -1; }
static int game_day(void* eng) { if (!readable(eng, 0x2600)) return 0; unsigned short d = *(unsigned short*)((char*)eng + 0x17d0), y = *(unsigned short*)((char*)eng + 0x17d2); return (y >= 1990 && y < 2200 && d < 367) ? y * 365 + d : 0; }
static float grudge_of(void* pl) { unsigned char* st = (unsigned char*)staff_of(pl); if (!readable(st, 0x84)) return 1.0f;   /* personality bytes 1-20, aggression from the in-game skill */
    int aggr = *(short*)((char*)pl + 0x710) / 20 - 5; return heat_grudge_factor(st[0x7E], aggr, st[0x7D], st[0x7F]); }
static void anger_add(void* eng, int team, int d) { if (team < 0 || team > 1 || !readable(eng, 0x2600)) return; signed char* rec = *(signed char**)((char*)eng + 0x24f8 + 4 * team); if (!readable(rec, 32)) return;
    int v = rec[13] + d; if (v > 22) v = 22; if (v < -20) v = -20; rec[13] = (signed char)v; }
static unsigned g_heat_seed, g_heat_recs, g_heat_steer, g_uncalled, g_chirped, g_injctx;
static void* g_wide_sh; static void* g_wide_eng; static unsigned g_wide_at, g_wide_shown;
static int g_chirps_on, g_injctx_on, g_miss_pct, g_relabel; static unsigned g_relabeled; static unsigned g_miss_n, g_shot_n;
typedef struct { unsigned short ev; unsigned char t1, i1, t2, i2; unsigned at; } evrec;      /* short history of this game's events, for context */
static evrec g_ring[256]; static unsigned g_ring_n;
static int g_accept_pct = 100; static void* g_acc_pl; static unsigned short g_acc_orig;
static void* g_step_pl; static void* g_step_c; static void* g_jump_pl; static void* g_jump_tg; static int g_stepup_pct, g_jump_k, g_jump_anger = 12; static unsigned g_step_try, g_step_ok, g_jumps, g_step_at, g_jump_at; static void jump_started(void* eng, void* pl, void* tg);
static int fight_starter(void* pl), g_start_others = 100;   /* roles.inc */ static int g_fight_go = 100; static int fg_go(unsigned char* fx), fg_drop(void);   /* fightstat.inc: of 100 times a man thinks of starting one, how often he goes on with it (with a score to settle from tonight: the root of it, 25 -> 50) */
static int g_chal_pct = 100; static unsigned g_ret_answers; static int g_cool_pct = 100; static void* g_cool_pl; static unsigned short g_cool_orig; static unsigned g_chal_veto;
static void* g_ret_pl; static unsigned short g_ret_orig, g_ret_set; static int g_ret_now = 100, g_ret_later = 100; static unsigned g_ret_lifts;   /* a player with a same-game score to settle: one-decision lift of his willingness, the way the engine itself doubles it for an angry team */   /* challenged player: temporary lift of his aggression roll */
static void* g_pd_att; static void* g_pd_vic; static void* g_pd_eng; static unsigned g_pd_at; static int g_pd_code;   /* a dirty contact waiting to see if the referee calls it */
/* v1.01 fights in every league, by the league's real rules and habits (EHM_LEAGUE_TARGETS.md), when the ini has no line for it:
   WHL / OHL about 0.4 a game, AHL alike, ECHL and LNAH more, USHL / NAHL / tier-II junior in between, QMJHL almost none (ejection since 2023),
   EIHL some, the bigger European leagues few (game misconduct), college next to none. */
static int comp_uid_by_index(int i) { unsigned char* db = *(unsigned char**)((unsigned char*)g_exe_base + 0xB815B0); if (i < 0 || !db || !readable(db, 0x5C)) return 0;
    unsigned char* t = *(unsigned char**)(db + 0x58); if (!t || !readable(t, 12)) return 0; unsigned char*** v = *(unsigned char****)(t + 8); if (!v || !readable(v, 8)) return 0;
    unsigned char **b = v[0], **e = v[1]; if (!b || e < b || i >= e - b || !readable(b + i, 4)) return 0; unsigned char* c = b[i]; return c && readable(c, 0x10) ? *(int*)(c + 0xC) : 0; }
static void league_fight_defaults(int uid, short* will, short* cool, short* chal) { int w = 0, c = 0, h = 0; switch (uid) {
    case 11004: w = 500; c = 55; h = 230; break; case 11005: w = 900; c = 35; h = 340; break; case 11129: w = 1100; c = 32; h = 390; break;
    case 11007: w = 500; c = 55; h = 230; break; case 11006: w = 900; c = 35; h = 340; break; case 11008: w = 340; c = 62; h = 190; break;   /* WHL and QMJHL: with the OHL's numbers and with 130 / 88 / 115 the factor of fightstat.inc stood at its floor and the leagues at .40 and .03 (real .63 and .12) */ case 11119: case 11123: w = 380; c = 62; h = 190; break;
    case 11120: case 11121: case 11124: case 11126: case 11283: case 11284: case 11285: case 11302: case 11311: w = 260; c = 72; h = 160; break; case 11065: w = 340; c = 65; h = 180; break;
    case 11001: case 11003: case 11014: case 11009: case 11010: case 11011: case 11015: case 11019: case 11027: w = 125; c = 90; h = 112; break; case 11029: case 11131: case 11012: case 11021: case 11022: case 11023: case 11132: case 11133: w = 25; c = 100; h = 100; break; default: return; }
    if (*will < 0) *will = (short)w; if (*cool < 0) *cool = (short)c; if (*chal < 0) *chal = (short)h; }
/* ---- which save is loaded: watch the game opening *.sav files, keep one set of files per save ---- */
#define EHM_VER "2.79"          /* the one place for the version: log and start screen */
#define MOD_NAME "EHM Revamped"  /* the one place for the name the player sees: start screen, options, menus, messages. The files keep their names (ehm_modern...), careers are tied to them */
#include "genuine.h"
#define MOD_LOG MOD_NAME " v"
#include "savefile.inc"
typedef HANDLE (WINAPI *cfw_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI *cfa_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static cfw_t g_real_cfw; static cfa_t g_real_cfa; static HANDLE fc_create(LPCWSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f);   /* filecache.inc */
static HANDLE WINAPI my_cfw(LPCWSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f) { save_seen_w(n, (a & GENERIC_WRITE) && (!(a & GENERIC_READ) || d == CREATE_ALWAYS || d == CREATE_NEW || d == TRUNCATE_EXISTING || d == OPEN_ALWAYS)); return fc_create(n, a, b, c, d, e, f); }
static HANDLE WINAPI my_cfa(LPCSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f) { if (n) { wchar_t w[600]; int i = 0; for (; n[i] && i < 599; i++) w[i] = (unsigned char)n[i]; w[i] = 0; save_seen_w(w, (a & GENERIC_WRITE) && (!(a & GENERIC_READ) || d == CREATE_ALWAYS || d == CREATE_NEW || d == TRUNCATE_EXISTING || d == OPEN_ALWAYS)); } return g_real_cfa(n, a, b, c, d, e, f); }
static int iat_hook(unsigned char* base) {
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); int done = 0;
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!dir.VirtualAddress) return 0;
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((char*)(base + d->Name), "KERNEL32.dll")) continue;
        IMAGE_THUNK_DATA* nm = (IMAGE_THUNK_DATA*)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk)); IMAGE_THUNK_DATA* fn = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; nm->u1.AddressOfData; nm++, fn++) { if (nm->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue; const char* name = (const char*)((IMAGE_IMPORT_BY_NAME*)(base + nm->u1.AddressOfData))->Name;
            int w = !strcmp(name, "CreateFileW"), a = !strcmp(name, "CreateFileA"); if (!w && !a) continue; DWORD old;
            if (!VirtualProtect(&fn->u1.Function, 4, PAGE_READWRITE, &old)) continue;
            if (w) { g_real_cfw = (cfw_t)fn->u1.Function; fn->u1.Function = (DWORD)my_cfw; } else { g_real_cfa = (cfa_t)fn->u1.Function; fn->u1.Function = (DWORD)my_cfa; }
            VirtualProtect(&fn->u1.Function, 4, old, &old); done++; } }
    return done;
}
static void mem_switch_save(void) {   /* called from the game thread at a safe moment: another career, another memory */
    career_poll(); if (g_mem_gen == g_sf_gen) return; g_mem_gen = g_sf_gen; mem_free(&g_mem); g_mem_dirty = 0;
    FILE* f = sf_open("modern_memory"); if (f) { mem_read(&g_mem, f); fclose(f); }
}
static void mem_saved(void) { if (!g_heat_on || g_mem_gen != g_sf_gen) return; FILE* f = sf_create("modern_memory"); if (f && sf_commit(f, mem_write(&g_mem, f))) g_mem_dirty = 0; }
/* loading an older save: anything "remembered" from after the current game date has not happened yet */
static void mem_rollback(int day) { if (g_mem.today <= day + 1) return; mem_moved(); int w = 0; for (int i = 0; i < g_mem.n; i++) if (g_mem.r[i].day <= day) g_mem.r[w++] = g_mem.r[i]; g_mem.n = w; g_mem.today = day; g_mem_dirty = 1; }
/* ---- extra commentary lines: pools of variants appended to existing events (see ehm_modern_lines.idx) ---- */
typedef struct { char name[40]; int ev, first, count; } pool_t;
static pool_t g_pools[320]; static int g_npools; static short g_ev_orig[445];   /* original variant count of each carrier event, 0 = untouched */
static unsigned g_rng = 0x2545F491u;
static unsigned rnd(unsigned n) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return n ? g_rng % n : 0; }
static void pools_load(const char* dir) {
    char path[MAX_PATH], line[160]; snprintf(path, sizeof path, "%sehm_modern_lines.idx", dir);
    FILE* f = fopen(path, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) { pool_t q; if (line[0] == '#' || !strncmp(line, "MOD_FL_", 7)) continue;   /* MOD_FL_: fightstory.inc */
        if (sscanf(line, "%39[^,],%d,%d,%d", q.name, &q.ev, &q.first, &q.count) != 4 || q.ev < 0 || q.ev >= 445 || q.count <= 0) continue;
        if (g_npools < 320) g_pools[g_npools++] = q; if (!g_ev_orig[q.ev] || q.first < g_ev_orig[q.ev]) g_ev_orig[q.ev] = (short)q.first; }
    fclose(f);
}
static const pool_t* pool_find(const char* name) { for (int i = 0; i < g_npools; i++) if (!strcmp(g_pools[i].name, name)) return &g_pools[i]; return 0; }
/* the lines only exist if the patched events_eng.cfg is installed: check the game really loaded that many variants */
static int pool_ready(const pool_t* q);
static int g_ovr_id = -1, g_ovr_variant = -1, g_ovr_engine_owned; static unsigned g_ovr_done;
static int g_test_event = -1, g_test_variant = -1, g_demo_scrum = 0, g_demo_done;
static const char* g_dfr_pool; static void *g_dfr_p1, *g_dfr_p2, *g_dfr_eng; static int g_dfr_busy, g_demo_last; static int g_netfront; static unsigned g_netscrums; static unsigned g_dfr_at;
static void fire_event_variant(void* eng, int id, void* p1, void* p2, int variant) { g_ovr_id = id; g_ovr_variant = variant; fire_event(eng, id, p1, p2); g_ovr_id = g_ovr_variant = -1; }
static int pool_ready(const pool_t* q) { if (!q) return 0; unsigned short cnt = *(unsigned short*)((char*)g_exe_base + 0x131198C + q->ev * 20); return cnt >= q->first + q->count; }
/* ---- line hold: the live view takes ONE queued line per frame, so a line followed in the same engine step by another one is on screen for a single frame.
   A mod line (scrum, chirp, wide shot, grudge...) is kept on the bar for g_hold_ms before the view moves on to the next queued line. Engine lines are not touched. ---- */
static int g_hold_ms; static unsigned char g_held[24]; static DWORD g_held_until; static unsigned g_hold_n; static void* g_held_h;
typedef void* (__thiscall *deq_fn)(void* handler); static deq_fn g_deq_orig;
static int g_hq_fast;   /* clips.inc: the match runs on unseen. A held line would stop the queue there, and after the clip the lines of a minute ago came first */
static void* __fastcall deq_wrap(void* handler, void* edx_unused) { (void)edx_unused; if (g_hq_fast) { g_held_until = 0; return g_deq_orig(handler); }
    DWORD now = GetTickCount();
    if (g_held_until && handler == g_held_h && (int)(g_held_until - now) > 0) return g_held;
    g_held_until = 0;
    void* e = g_deq_orig(handler);
    if (e && g_hold_ms > 0) { unsigned id = (*(unsigned short*)e & 0x7fff) - 8000u; int var = *(short*)((char*)e + 2);
        int rare = id == 147 || id == 150 || id == 153 || id == 412 || id == 413 || id == 402;   /* stock lines that only appear because the mod asked for them (shot wide, scrum, brawl, goalie fight) */
        if (id < 445 && (rare || (g_ev_orig[id] > 0 && var >= g_ev_orig[id]))) { g_held_h = handler; memcpy(g_held, e, 24); g_held_until = now + (DWORD)g_hold_ms; if (!g_held_until) g_held_until = 1; g_hold_n++; if (g_log && g_log_events) fprintf(g_log, "HOLD ev=%u var=%d\n", id, var); return g_held; } }
    return e; }
static int patch_call(unsigned char* base, unsigned rva, unsigned expect_target_rva, void* to, const char* what);
/* ---- hits: the engine credits a hit for every body-check contact, and 61 of its 63 a game are open-ice "bumps". A real scorer does not count most of those.
   Only the statistic is thinned; the contact, its damage and everything the heat system sees are unchanged. ---- */
typedef char (__fastcall *hitq_fn)(int action); static hitq_fn g_hitq_orig; static int g_hit_credit = 100;
static void* g_hit_att;   /* attacker of the contact being resolved (set by the contact hook just before the engine asks "does this count as a hit?") */
static unsigned* staff_of(void* pl);
static int g_hit_floor = 35, g_hit_full = 75; static unsigned g_hit_hist[21], g_hit_kept[21];
/* own dice for the two scorers below: no other part of the mod sees different numbers because of them */
static unsigned g_sc_rng = 0x2545F491; static int sc_dice(void) { g_sc_rng ^= g_sc_rng << 13; g_sc_rng ^= g_sc_rng >> 17; g_sc_rng ^= g_sc_rng << 5; return (int)((g_sc_rng >> 7) % 1000); }
static int g_hit_all = 82;   /* [tune] hit_count_pct: of these, what the scorer writes down. 26.8 a team and game with all of them, the NHL of 2025-26 had 21 to 22 */ static int g_hit_stick = 250, g_blk_on, g_blk_lo = 20, g_blk_hi = 80, g_blk_min = 40; static int pl_pos(void* pl);
static unsigned char* sc_man(void* pl) { unsigned* st = pl ? staff_of(pl) : 0; if (!readable(st, 0x84)) return 0; unsigned char* pd = (unsigned char*)st[9]; return readable(pd, 0x68) ? pd : 0; }
/* a poke check in which the bodies meet (action 500) is never a hit for the engine. For a man who plays the body it often is one: from 50 on, 45% at 70, 90% at most. The career of v1.98 had 18.4 hits a team and game, falling with the
   years; the NHL has 22 to 23.5 */
static int hit_stick(int action) { if (action != 500 || g_hit_stick <= 0) return 0; unsigned char* pd = sc_man(g_hit_att); if (!pd) return 0; int s = (pd[57] * 60 + pd[41] * 25 + pd[75] * 15) / 100, p = g_hit_stick * (s - 50) / 20; return p > 0 && sc_dice() < (p > 2 * g_hit_stick ? 2 * g_hit_stick : p); }
/* ---- blocked shots: the engine writes one down for every puck that touches a man in the lane (three places in the 2D match, 20 a team and game; NHL about 16). Only the statistic is thinned: the puck is stopped as before. A man who
   blocks for a living (bravery, positioning, checking; defencemen a little more) keeps all of his, one who was only in the way about half ---- */
typedef void (__fastcall *blk_fn)(unsigned char*); static blk_fn g_blk_orig;
static int blk_low(int ca) { return ca >= 135 || ca < 1 ? 0 : (135 - ca) * 30 / 100; }   /* the same job among weaker men: without it the AHL fell to 13 blocks a team and the juniors to 11 */
static void __cdecl __attribute__((used)) blk_c(unsigned char* S) { unsigned char* pd = sc_man(S - 0x764); if (pd) { int q = (pd[46] * 40 + pd[68] * 30 + pd[47] * 30) / 100 + (pl_pos(S - 0x764) == 1 ? 6 : 0) + blk_low(*(short*)(pd + 12)), k = (q - g_blk_lo) * 1000 / (g_blk_hi - g_blk_lo); if (k < g_blk_min * 10) k = g_blk_min * 10; if (k < 1000 && sc_dice() >= k) return; } g_blk_orig(S); }
__attribute__((naked)) static void blk_wrap(void) { __asm__ volatile("pushal\n\t pushl %ecx\n\t call _blk_c\n\t addl $4,%esp\n\t popal\n\t ret\n\t"); }   /* 0xAD8920 changes no register */
static char __cdecl __attribute__((used)) hitq_c(int action) { char r = g_hitq_orig(action); if (g_hit_credit >= 100) return r; if (!r) return (char)hit_stick(action);
    /* how physical is he? Hitting, Aggression and Strength from his database record (0-100 each). A banger's contact is a hit; a finesse player's bump usually is not.
       Below hit_floor almost nothing counts, at hit_full and above everything does, with a curve in between (NHL regulars sit around 55-70, so a straight line thins nobody). */
    int s = 50; unsigned* st = g_hit_att ? staff_of(g_hit_att) : 0; if (readable(st, 0x84)) { unsigned char* pd = (unsigned char*)st[9]; if (readable(pd, 0x68)) s = (pd[57] * 60 + pd[41] * 25 + pd[75] * 15) / 100; }
    if (s > 100) s = 100; g_hit_hist[s / 5]++;
    int p = 100;
    if (s < g_hit_full) { int span = g_hit_full - g_hit_floor; int x = s - g_hit_floor; if (x < 0) x = 0; int lin = x * 1000 / (span > 0 ? span : 1);   /* 0..1000 */
        int sq = 0; while ((sq + 1) * (sq + 1) <= lin * 1000) sq++;   /* sqrt(lin/1000) * 1000 */
        p = (int)((long long)lin * sq / 10000); if (p < 4) p = 4; }   /* (x/span)^1.5 in percent */
    if (p >= 100 || sc_dice() < p * 10) { if (g_hit_all < 100 && sc_dice() >= g_hit_all * 10) return 0; g_hit_kept[s / 5]++; return r; }
    return 0; }
/* 0xAD96F0 touches AL only and the code behind the call at 0xAE3487 relies on it: DL, set before the call, is tested at 0xAE34D8. ECX and EDX must survive */
__attribute__((naked)) static void hitq_wrap(void) { __asm__ volatile("pushl %ecx\n\t pushl %edx\n\t pushl %ecx\n\t call _hitq_c\n\t addl $4,%esp\n\t popl %edx\n\t popl %ecx\n\t ret\n\t"); }
/* ---- a fight that can never start (stock engine): two men who drop the gloves behind a goal can end up on opposite sides of the net. Each walks at the other, the net is in the way,
   play stays stopped (state 12) and the game hangs for good. 0xB36B90 = next step of a man in a fight, two call sites. When two men have wanted each other for 3000000 ticks
   (slow approaches took up to about 1 million in 250 rough test games) without once coming within reach (0x21, 0xB36EBF), one is put beside the other on his side of the net; the fight then goes on as always. */
typedef char (__fastcall *fstep_fn)(unsigned char*); static fstep_fn g_fstep_orig; static struct { unsigned char *eng, *pl, *op; unsigned t0, last; } g_fstep[16]; static unsigned g_fstep_n;
static char __fastcall fstep_wrap(unsigned char* pl) { unsigned char *op = *(unsigned char**)(pl + 0x694), *e = *(unsigned char**)(pl + 0x24);
    if (op && e && op > pl && e[0x1745] == 12 && *(unsigned char**)(op + 0x694) == pl) { int dx = *(int*)(op + 0x10) - *(int*)(pl + 0x10), dy = *(int*)(op + 0x14) - *(int*)(pl + 0x14); unsigned t = *(unsigned*)(e + 0x172C); int k = 0;
        for (int i = 0; i < 16; i++) { if (g_fstep[i].eng == e && g_fstep[i].pl == pl && g_fstep[i].op == op) { k = i; break; } if ((int)(g_fstep[i].last - g_fstep[k].last) < 0) k = i; }
        int near_ = dx > -2000 && dx < 2000 && dy > -2000 && dy < 2000 && dx * dx + dy * dy < 0x21 * 0x21;
        if (near_ || g_fstep[k].eng != e || g_fstep[k].pl != pl || g_fstep[k].op != op || t - g_fstep[k].last > 5000) { g_fstep[k].eng = e; g_fstep[k].pl = pl; g_fstep[k].op = op; g_fstep[k].t0 = t; }   /* new, within reach, or another fight of the same two */
        g_fstep[k].last = t;
        if (t - g_fstep[k].t0 > 3000000) { int y = *(int*)(op + 0x14); *(int*)(pl + 0x10) = *(int*)(op + 0x10); *(int*)(pl + 0x14) = y + (y < *(int*)(e + 0x181C) ? -24 : 24); g_fstep[k].t0 = t; g_fstep_n++; if (g_log) fprintf(g_log, "FIGHTSTUCK freed n=%u x=%d y=%d\n", g_fstep_n, *(int*)(op + 0x10), y); } }
    return g_fstep_orig(pl); }
/* ---- power play units: the engine's line picker (0xB1D070) strictly alternates unit 4 (PP1) and unit 5 (PP2), so both get half of every power play.
   Real first units take about 65-70%. Here PP1 sometimes stays out for the next PP shift; fatigue, tactics and who is in the unit are all still the engine's. ---- */
typedef char (__thiscall *pick_fn)(void* team, char forced, char* flag); static pick_fn g_pick_orig; static int g_pp1_stay; static unsigned g_pp1_stays;
/* ---- even strength ice time. The picker rolls lines 0,1,2,3 and pairs 0,1,2 in order unless the coach's tactic word (tactics+0x4C710: bits 1, 4, 8, 16 = the
   engine's own "use fewer lines" settings) says otherwise. With the default word every line gets the same number of shifts, so top forwards end near 19 minutes
   (real: 21-22) and top pairs near 24 (real: 25-26). Mild version of what real benches do: some of the 4th line's / 3rd pair's shifts go to the top unit.
   Teams whose coach already uses one of the engine's shorten-the-bench settings are left alone. ---- */
static int g_miss_skew = 60;
/* ---- shot accuracy roll. sub_B10FA0(pl; action, difficulty) gives the value the shooter must roll under (0-1000) for the shot he is taking; the roll at 0xB1563B then sets how far off target the puck goes.
   Elite shooters sit near the top of that scale and almost never fail, which is why the top of the goal table shoots 18-22%. The spread around the centre can be narrowed (100 = stock). Attributes still decide it. ---- */
static int shot_detailed(void);
/* v0.80 generational players: the star lift is by CA alone. A player at gen_ca or more in both CA and PA whose key attributes average near 20
   gets his lift multiplied (up to 1 + gen_boost_pct/100 at a perfect average). Forwards: Passing, Creativity, Wristshot, Positioning. Defencemen: Passing, Creativity, Positioning, Checking. */
static int g_gen_pct = 0, g_gen_pct_d = 0, g_gen_ca = 198, g_gen_from = 85;
static int gen_k(int k, const unsigned char* pd, int is_d) { int gp = is_d ? g_gen_pct_d : g_gen_pct; if (gp <= 0 || k <= 0 || !pd) return k; if (*(short*)(pd + 12) < g_gen_ca || *(short*)(pd + 14) < g_gen_ca) return k;
    int m = ((signed char)pd[65] + (signed char)pd[78] + (signed char)pd[68] + (signed char)(is_d ? pd[47] : pd[80])) / 4; if (m <= g_gen_from) return k; if (m > 100) m = 100;
    int nk = k + k * gp / 100 * (m - g_gen_from) / (100 - g_gen_from); return nk > 3000 ? 3000 : nk; }
static int star_k(void* pl); static int g_star_on, g_star_shot = 0, g_soft_cap = 0, g_soft_pct = 100;
/* research build: declared here, defined in research.inc */
static int g_star_apply, g_roll_apply, g_rx_active, g_rx_on, g_rx_det; static int rx_star_k(void* pl); static void rx_shotval(void* pl, int lvl, int raw, int mod); static void rx_release(unsigned char* eng, void* sh, int type); static void rx_missed(void);
static void rx_save(void* gk, unsigned char* eng, int site, int type, int dist, int scr, int k0, int d0, int k1, int d1, unsigned r); static void rx_touch(void* pl); static void rx_event(int ev, unsigned* a); static void rx_begin(unsigned char* eng); static void rx_game_end(unsigned char* eng); static void rst_dump(void);
static int g_star_setup = 0; static unsigned g_setup_n, g_setup_g; static int g_star_curve = 0, g_setup_dist = 400; extern int g_star_max;
static int star_kd(void* pl);   /* defencemen: a straight ramp under the steep curve, for assists only */
static int star_ks(void* pl) { int k = star_k(pl), km = g_star_max * 10; if (k <= 0 || km <= 0 || g_star_curve <= 0) return k; return k * (100 - g_star_curve) / 100 + (k * k / km) * g_star_curve / 100; }   /* playmaking lift: star_setup_curve bends it so it climbs steeply near 200 CA (0 = straight line, 100 = squared) */ static void* player_at(void* eng, int team, int idx); static void* roster_at(void* eng, int team, int idx); static void* g_touch_eng; static unsigned char g_touch_seq[24]; static unsigned g_touch_n;
typedef unsigned (__thiscall *skillval_fn)(void* pl, int action, int diff); static skillval_fn g_skillval_orig; static int g_shot_center = 600, g_shot_spread = 100; static unsigned g_sv_hist[11], g_sv_n; static unsigned long long g_sv_sum;
static int g_setup_release = 1;   /* star_setup_release=0: a star's pass only makes the shot harder to stop (goalie roll), it does not also clean up the release */
static int g_abil_pct, g_abil_base, g_abil_slope, g_abil_rel; static int g_abil_cap = 505;
/* the Wristshot a forward of this CA has on average in the database (it flattens out near 500 from CA 170 up), on the same scale the engine holds after skill_spread */
static int abil_expect(int ca) { int ex = g_abil_base + (ca - 140) * g_abil_slope / 10; if (ex > g_abil_cap) ex = g_abil_cap; if (ex < 250) ex = 250; if (g_skill_spread != 100) ex = g_skill_center + (ex - g_skill_center) * g_skill_spread / 100; return ex; } static int pl_pos(void* pl); static int pl_ca(void* pl, int* pa);
static int g_abil_shot = 0; static unsigned g_act_n;
/* every other call of the engine's action-score routine (58 of them: the puck carrier's decisions and the executions). For a forward's SHOT actions the score follows his overall ability as well as his shooting skill,
   so a mid-rated winger with a star's Wristshot no longer out-scores his own passing options every time he has the puck (that is what makes Quinn-type players take 7-8 attempts a game). */
typedef int (__thiscall *tv_fn)(void*, void*, void*, void*, int, int, int); static tv_fn g_tv_orig; static unsigned g_tvw_n; static unsigned g_tv_clubs[40]; static int g_tv_nclub;
/* v0.75, log only: the value the AI puts on one player in a trade (TRANSFER_OFFER 0x9AB490). Nothing is changed. */
/* v0.79 trade log (log only): remember NHL club records seen by the trade-value code and, after games, compare every roster with the last snapshot. A player who turns up on another NHL roster is logged as MOVE. */
#define TL_CLUBS 40
#define TL_HASH 8192
static void* g_tl_club[TL_CLUBS]; static int g_tl_cid[TL_CLUBS], g_tl_init[TL_CLUBS], g_tl_n; static int g_tl_pid[TL_HASH]; static short g_tl_at[TL_HASH]; static unsigned g_tl_vt, g_tl_ev; static int g_tl_day;   /* speed: the roster comparison (MOVE lines, log only) runs once a game day, every 8th game only with research=1 */
static int club_is_nhl(unsigned char* club) { if (!club || !readable(club, 0x34)) return 0; unsigned char* comp = *(unsigned char**)(club + 0x30); return comp && readable(comp, 0x10) && *(int*)(comp + 0xc) == 11000; }
void cache_reset_now(void);
static void tl_see(void* club, void* pl) { cache_reset_now(); if (!club || !readable(club, 0x220)) return; int cid = *(int*)((char*)club + 8); if (!club_is_nhl((unsigned char*)club)) return; if (!g_tl_vt && pl && readable(pl, 4)) g_tl_vt = *(unsigned*)pl;
    for (int i = 0; i < g_tl_n; i++) if (g_tl_cid[i] == cid) { g_tl_club[i] = club; return; } if (g_tl_n < TL_CLUBS) { g_tl_club[g_tl_n] = club; g_tl_cid[g_tl_n] = cid; g_tl_init[g_tl_n] = 0; g_tl_n++; if (g_log) fprintf(g_log, "TLCLUB n=%d id=%d\n", g_tl_n, cid); } }
/* v0.84 front-office research log (log only): for every NHL club seen, the GM and head coach (staff attributes + personality), and each rostered player's
   key attributes and season stats from the game's own COMP_STATS record (GP +0xC, G +0xD, A +0x12, +/- = +0x14 - +0x16, rating sum +0x1C, hits +0x40, blocks +0x3E). */
static unsigned char* season_rec(unsigned char* person);
static void fo_staff_line(int cid, const char* tag, unsigned char* p) { if (!p || (unsigned)p < 0x10000 || !readable(p, 0x80)) { fprintf(g_log, "FOST club=%d %s none\n", cid, tag); return; }
    unsigned char* sd = *(unsigned char**)(p + 0x2c); fprintf(g_log, "FOST club=%d %s id=%d job=%d pers=", cid, tag, *(int*)(p + 8), p[0x77]); int i; for (i = 0; i < 8; i++) fprintf(g_log, "%d%s", p[0x78 + i], i < 7 ? "/" : "");
    if (sd && readable(sd, 0x30)) { fprintf(g_log, " ca=%d pa=%d attr=", *(short*)(sd + 12), *(short*)(sd + 14)); for (i = 0; i < 23; i++) fprintf(g_log, "%d%s", sd[0x17 + i], i < 22 ? "/" : ""); }
    fprintf(g_log, "\n"); }
static void fo_scan(unsigned short day) { if (!g_log || !g_tl_vt) return; static const unsigned char AT[] = { 75, 57, 41, 46, 64, 39, 74, 78, 68, 47, 67, 43, 65, 76, 61, 40, 52, 55, 79, 80, 72, 51 };
    for (int c = 0; c < g_tl_n; c++) { unsigned char* club = (unsigned char*)g_tl_club[c]; if (!readable(club, 0xac + 90 * 4)) continue; int cid = g_tl_cid[c];
        fo_staff_line(cid, "gm", *(unsigned char**)(club + 0x9c)); fo_staff_line(cid, "agm", *(unsigned char**)(club + 0xa0)); fo_staff_line(cid, "hc", *(unsigned char**)(club + 0xa4)); fo_staff_line(cid, "own", *(unsigned char**)(club + 0x8c));
        for (int k = 0; k < 90; k++) { unsigned char* p = *(unsigned char**)(club + 0xac + k * 4); if (!p || (unsigned)p < 0x10000 || !readable(p, 0x80) || *(unsigned*)p != g_tl_vt) continue; unsigned char* pd = *(unsigned char**)(p + 0x24); if (!pd || !readable(pd, 0x60)) continue;
            int age = -1; if (readable(p + 0x50, 4)) age = *(unsigned short*)(p + 0x52);
            fprintf(g_log, "FOPL d=%u club=%d pid=%d ca=%d pa=%d pos=%d/%d/%d/%d/%d/%d by=%d pers=%d/%d at=", day, cid, *(int*)(p + 8), *(short*)(pd + 12), *(short*)(pd + 14), pd[31], pd[32], pd[33], pd[34], pd[35], pd[36], age, p[0x7e], p[0x7f]);
            for (unsigned i = 0; i < sizeof AT; i++) fprintf(g_log, "%d%s", pd[AT[i]], i + 1 < sizeof AT ? "/" : "");
            unsigned char* r = season_rec(p); if (r) fprintf(g_log, " gp=%d g=%d a=%d pm=%d rs=%d hits=%d blk=%d", r[0xc], r[0xd], r[0x12], (int)*(short*)(r + 0x14) - (int)*(short*)(r + 0x16), (int)*(unsigned short*)(r + 0x1c), (int)*(unsigned short*)(r + 0x40), (int)*(unsigned short*)(r + 0x3e));
            fprintf(g_log, "\n"); } }
    fflush(g_log); }
static void tl_diff(void) { if (!g_log || !g_tl_vt) return;
    for (int c = 0; c < g_tl_n; c++) { unsigned char* club = (unsigned char*)g_tl_club[c]; if (!readable(club, 0xac + 90 * 4)) continue;
        for (int k = 0; k < 90; k++) { unsigned char* p = *(unsigned char**)(club + 0xac + k * 4); if (!p || (unsigned)p < 0x10000 || !readable(p, 0x28) || *(unsigned*)p != g_tl_vt) continue; unsigned char* pd = *(unsigned char**)(p + 0x24); if (!pd || !readable(pd, 16)) continue;
            int pid = *(int*)(p + 8); if (pid <= 0) continue; unsigned h = ((unsigned)pid * 2654435761u) >> 19; int tries = 0;
            while (g_tl_pid[h] && g_tl_pid[h] != pid && tries < TL_HASH) { h = (h + 1) & (TL_HASH - 1); tries++; }
            if (tries >= TL_HASH) continue;
            if (!g_tl_pid[h]) { g_tl_pid[h] = pid; g_tl_at[h] = (short)g_tl_cid[c]; if (g_tl_init[c]) fprintf(g_log, "MOVE pid=%d ca=%d pa=%d from=0 to=%d\n", pid, *(short*)(pd + 12), *(short*)(pd + 14), g_tl_cid[c]); }
            else if (g_tl_at[h] != (short)g_tl_cid[c]) { fprintf(g_log, "MOVE pid=%d ca=%d pa=%d from=%d to=%d\n", pid, *(short*)(pd + 12), *(short*)(pd + 14), g_tl_at[h], g_tl_cid[c]); g_tl_at[h] = (short)g_tl_cid[c]; } }
        g_tl_init[c] = 1; }
    fflush(g_log); }
/* v0.82: the game's own season stats. person +0x34 club, club +0x30 competition (+8 index, +0xC UID), COMP_STATS = (*(0xFDCC90))[index] +8,
   COMP_STATS::get_player_stats 0xB600C0 (thiscall: player data, 0) -> 88-byte record (+0xC games played). Log only for now: dump the record to match fields. */
typedef unsigned char* (__thiscall *gps_fn)(void*, void*, int);
static unsigned char* season_rec(unsigned char* person) { if (!g_exe_base || !person || !readable(person, 0x38)) return 0; unsigned char* pd = *(unsigned char**)(person + 0x24); unsigned char* club = *(unsigned char**)(person + 0x34);
    if (!pd || !club || !readable(club, 0x34)) return 0; unsigned char* comp = *(unsigned char**)(club + 0x30); if (!comp || !readable(comp, 0x10)) return 0; int idx = *(int*)(comp + 8);
    unsigned* tab = *(unsigned**)((unsigned char*)g_exe_base + 0xBDCC90); unsigned* end = *(unsigned**)((unsigned char*)g_exe_base + 0xBDCC94); if (!tab || !end || idx < 0 || idx >= (int)(end - tab)) return 0;
    unsigned char* o = (unsigned char*)tab[idx]; if (!o || !readable(o, 12)) return 0; void* cs = *(void**)(o + 8); if (!cs || !readable(cs, 4)) return 0;
    unsigned char* r = ((gps_fn)((unsigned char*)g_exe_base + 0x7600C0))(cs, pd, 0); return (r && readable(r, 0x58)) ? r : 0; }
/* v0.85 staff hiring research log (log only): the game's staff scorer 0x70D000(candidate, club, boss, job) -> int, callee pops 16 bytes.
   Wrapped at its 11 call sites; logs who is scored for which job at which club, with the candidate's current job and league. */
typedef int (__fastcall *ssc_fn)(void*, void*, void*, void*, void*, int);
static ssc_fn g_ssc_orig; static unsigned g_ssc_n;
static int comp_uid_of_club(unsigned char* club) { if (!club || (unsigned)club < 0x10000 || !readable(club, 0x34)) return -1; unsigned char* comp = *(unsigned char**)(club + 0x30); if (!comp || !readable(comp, 0x10)) return -1; return *(int*)(comp + 0xc); }
static int g_nat_on = 0; static unsigned g_nat_n;
static int __fastcall ssc_wrap(void* ecx, void* edx, void* cand, void* club, void* boss, int job) { int v = g_ssc_orig(ecx, edx, cand, club, boss, job);
    if (g_nat_on && v > 0 && cand && club && readable(cand, 0x80) && readable(club, 0x40)) {   /* v0.90 national teams prefer their own nationals and NHL-level staff */
        typedef char (__fastcall *isnat_fn)(void*); if (((isnat_fn)((char*)g_exe_base + 0x0C9610))(club)) { unsigned char* c = (unsigned char*)cand; void* nat = *(void**)((char*)club + 0x28);
            double m = (*(void**)(c + 0x1C) == nat || *(void**)(c + 0x20) == nat) ? 1.5 : 0.3; unsigned char* cc = *(unsigned char**)(c + 0x34);
            int uid = (cc && (unsigned)cc > 0x10000) ? comp_uid_of_club(cc) : -1; if (uid == 11000) m *= 1.6; int j = c[0x77]; if (j == 5 || j == 16) m *= 1.2; else if (j == 7) m *= 1.15;
            v = (int)(v * m); g_nat_n++; if (g_log && g_nat_n < 200) fprintf(g_log, "NATSC team=%d job=%d cand=%d cjob=%d uid=%d m=%.2f v=%d\n", *(int*)((char*)club + 8), job, *(int*)(c + 8), j, uid, m, v); } }
    if (g_log && g_res && g_ssc_n < 60000 && cand && club && readable(cand, 0x80) && readable(club, 0x40) && job >= 1 && job <= 16) { int tu = comp_uid_of_club((unsigned char*)club);
        if (tu == 11000 || g_ssc_n < 3000) { g_ssc_n++; unsigned char* c = (unsigned char*)cand; unsigned char* sd = *(unsigned char**)(c + 0x2c); unsigned char* cc = *(unsigned char**)(c + 0x34);
            fprintf(g_log, "SSC club=%d uid=%d job=%d cand=%d ca=%d cjob=%d cclub=%d cuid=%d by=%d v=%d\n", *(int*)((char*)club + 8), tu, job, *(int*)(c + 8), (sd && readable(sd, 16)) ? *(short*)(sd + 12) : -1, c[0x77],
                (cc && (unsigned)cc > 0x10000 && readable(cc, 12)) ? *(int*)(cc + 8) : -1, comp_uid_of_club(cc), readable(c + 0x52, 2) ? *(unsigned short*)(c + 0x52) : -1, v); } }
    return v; }
static int g_gm_err, g_gm_full = 190; static unsigned g_tve_n;
/* v0.78 smart GMs: the value an AI general manager puts on a player in a trade (TRANSFER_OFFER 0x9AB490, true attributes = perfect knowledge) gets a judgement error.
   The error is fixed per (GM, player), widest for a weak GM and zero from [gm] ca_full upward. [gm] error_pct=0 leaves the game untouched. */

/* v0.89 production-first player value (trade AI). The engine's trade value is built mostly from ability, potential and reputation; real GMs pay for
   production. Each AI club's value of a skater is multiplied by how his production this season (points per game, average rating) compares with what
   his ability would predict, weighted by games played (needs 10+). Clamped 0.70..1.45. Goalies unchanged. [gm] production_pct (100 = full, 0 = off). */
static int g_prod_pct = 100; static unsigned g_prod_n;
/* v0.99 production memory: the game keeps only the current season's stats, so in the summer (free agency, re-signing) nobody's last season is
   visible. Each player's production read is remembered (season, value) whenever it is computed with 25+ games, and saved to
   ehm_modern_prod_<save>.dat next to the DLL; in the off-season the remembered value from the season just played is used. */
#define PRODMEM_N 65536
typedef struct { int pid; short season; short m; } prodmem_t; static prodmem_t g_pm[PRODMEM_N]; static int g_pm_gen = -1;
static int pm_slot(int pid) { unsigned h = ((unsigned)pid * 2654435761u) & (PRODMEM_N - 1); for (int t = 0; t < 64; t++) { prodmem_t* e = &g_pm[(h + t) & (PRODMEM_N - 1)]; if (e->pid == pid || e->pid == 0) return (h + t) & (PRODMEM_N - 1); } return -1; }
static int pm_now(void) { unsigned char* d = (unsigned char*)g_exe_base + 0xBDA046; return *(unsigned short*)(d + 2) - (*(unsigned short*)d < 181); }   /* the season that is on */
/* one file per save. The running season's numbers are worked out again unless the file was written with this very save: in an older file they may come from later */
static void pm_switch(void) { if (g_pm_gen == g_sf_gen) return; g_pm_gen = g_sf_gen; memset(g_pm, 0, sizeof g_pm); FILE* f = sf_open("modern_prod"); if (!f) return; int s = pm_now(); prodmem_t e;
    while (fread(&e, sizeof e, 1, f) == 1) { if (e.pid <= 0 || e.season < s - 2 || e.season > s || (e.season == s && !g_sf_exact)) continue; int k = pm_slot(e.pid); if (k >= 0) g_pm[k] = e; } fclose(f); }
static void pm_saved(void) { if (g_pm_gen != g_sf_gen) return; FILE* f = sf_create("modern_prod"); if (!f) return; int ok = 1, s = pm_now(); for (int i = 0; i < PRODMEM_N && ok; i++) if (g_pm[i].pid > 0 && g_pm[i].season >= s - 2) ok = fwrite(&g_pm[i], sizeof g_pm[i], 1, f) == 1; sf_commit(f, ok); }
static void pm_put(int pid, int season, int m) { if (g_load_pending) return; pm_switch(); int k = pm_slot(pid); if (k < 0) { unsigned h = ((unsigned)pid * 2654435761u) & (PRODMEM_N - 1); for (int t = 0; t < 64 && k < 0; t++) if (g_pm[(h + t) & (PRODMEM_N - 1)].season < season - 1) k = (h + t) & (PRODMEM_N - 1); if (k < 0) return; }   /* full here: take the place of somebody who has not played for two seasons */
    g_pm[k].pid = pid; g_pm[k].season = (short)season; g_pm[k].m = (short)m; }
static int pm_get(int pid, int season) { if (g_load_pending) return 0; pm_switch(); int k = pm_slot(pid); if (k < 0 || g_pm[k].pid != pid || g_pm[k].season != season) return 0; return g_pm[k].m; }
static int prod_mult_live(unsigned char* P);
static int g_mn_on; static int mn_mult(unsigned char* P, int* games, double* sv);   /* minors.inc: his season on the farm */
static int prod_nhl_x1000(unsigned char* P) { int m = prod_mult_live(P); if (m != 1000 || !P || !readable(P, 0x10)) return m;
    unsigned char* d = (unsigned char*)g_exe_base + 0xBDA046; int doy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2);   /* 0xFDA046 */
    if (doy >= 165 && doy < 290) { int season = yr - 1; int r = pm_get(*(int*)(P + 8), season); if (r > 0) return r; } return m; }
static int prod_mult_x1000(unsigned char* P) { int m = prod_nhl_x1000(P), ga = 0; if (!g_mn_on || !P || !readable(P, 0x38)) return m; int k = mn_mult(P, &ga, 0); if (!ga || k == 1000) return m; unsigned char* r = season_rec(P); int gn = r ? r[0xC] : 0; double w = gn / (gn + .5 * ga); k = (int)(w * m + (1 - w) * k); if (gn < 25 && gn + ga >= 25) pm_put(*(int*)(P + 8), g_season_year, k); return k; }   /* the mix of both leagues, as in roster.inc ro_season */
double brain_level_shift(unsigned char* club);
static int prod_mult_live(unsigned char* P) {
    unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) return 1000; unsigned char* r = season_rec(P); if (!r) return 1000;
    int gp = r[0xC]; if (gp < 10) return 1000; int pts = r[0xD] + *(unsigned short*)(r + 0x12); if (pts > 400) return 1000;
    int ca = *(short*)(pd + 12) + (int)(0.8 * brain_level_shift(*(unsigned char**)(P + 0x34))); if (ca < 80 || ca > 200) return 1000;   /* scoring is judged against his own league's level */
    int g = pd[31], ld = pd[32], rd = pd[33], lw = pd[34], c = pd[35], rw = pd[36]; if (g >= 15) return 1000;
    int dman = (ld > rd ? ld : rd) > (lw > c ? (lw > rw ? lw : rw) : (c > rw ? c : rw));
    double ppg = (double)pts / gp, exp_ = dman ? 0.12 + (ca - 120) * 0.0065 : 0.22 + (ca - 120) * 0.0105; if (exp_ < 0.08) exp_ = 0.08;
    double m = sqrt((ppg + 0.05) / (exp_ + 0.05));
    double rat = *(unsigned short*)(r + 0x1C) / (double)gp; if (rat > 3 && rat < 10) m *= 1.0 + (rat - 6.8) * (dman ? 0.30 : 0.15);
    double w = gp >= 40 ? 1.0 : gp / 40.0; m = 1.0 + (m - 1.0) * w * g_prod_pct / 100.0; if (m < 0.70) m = 0.70; if (m > 1.45) m = 1.45;
    if (gp >= 25) { unsigned char* d = (unsigned char*)g_exe_base + 0xBDA046; int doy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2); int season = doy >= 181 ? yr : yr - 1; if (doy < 165 || doy >= 290) pm_put(*(int*)(P + 8), season, (int)(m * 1000)); }
    return (int)(m * 1000); }

/* v0.89 team identity in trade value: an AI club values players who fit how its head coach wants to play (Physical -> hitting/strength/aggression/
   checking; Attacking -> creativity/passing/hands/shot; Directness -> speed and work rate; low Discipline tolerance -> agitators) and its GM's taste
   for youth (Youngsters attribute). x0.85..1.15. [gm] identity_pct (100 = full, 0 = off). */
static int g_ident_pct = 100, g_depth_disc = 1;
double style_player(unsigned char* club, unsigned char* P, int* known);
static int ident_mult_x1000(unsigned char* club, unsigned char* P) {
    unsigned char* hc = *(unsigned char**)(club + 0xa4); unsigned char* gm = *(unsigned char**)(club + 0x9c); unsigned char* pd = *(unsigned char**)(P + 0x24);
    if (!pd || !readable(pd, 0x60) || pd[31] >= 75) return 1000; double d = 0;
    if (hc && (unsigned)hc >= 0x10000 && readable(hc, 0x30)) { unsigned char* sd = *(unsigned char**)(hc + 0x2c); if (sd && readable(sd, 0x30)) {
        int phy = sd[0x17 + 22] - 50, att = sd[0x17 + 0] - 50, dir = sd[0x17 + 3] - 50, dis = sd[0x17 + 4] - 50;
        double phys = (pd[57] + pd[75] + pd[41] + pd[47]) / 4.0 - 50, skill = (pd[78] + pd[65] + pd[74] + pd[80]) / 4.0 - 50, pace = (pd[64] + pd[39] + pd[79]) / 3.0 - 50, pest = (pd[40] + pd[52]) / 2.0 - 50;
        d += 0.00008 * (phy * phys + att * skill * 0.7 + dir * pace * 0.6 + (phy - dis) * 0.5 * pest * 0.5); } }
    { int known; double f = style_player(club, P, &known); if (known) d = 0.5 * d + 0.07 * f; }   /* styles.inc: half the coach of today, half what the club has become */
    if (gm && (unsigned)gm >= 0x10000 && readable(gm, 0x60)) { unsigned char* sd = *(unsigned char**)(gm + 0x2c); if (sd && readable(sd, 0x30)) { int yth = sd[0x17 + 15] - 50; int y = *(unsigned short*)(P + 0x52); int age = (g_season_year > 1900 && y > 1900) ? g_season_year - y : 27;
        if (age <= 23) d += yth * 0.002; else if (age >= 31) d -= yth * 0.0015; } }
    d = d * g_ident_pct / 100.0; if (d > 0.15) d = 0.15; if (d < -0.15) d = -0.15; return (int)((1.0 + d) * 1000); }
void td_done(unsigned char* of); int office_tv(void* offer, unsigned char* club, unsigned char* P, int v); int brain_tv_mult_x1000(unsigned char* club, unsigned char* pl); int brain_eval_err_x1000(unsigned char* club, unsigned char* pl);
static int __fastcall tval_wrap(void* offer, void* edx_unused, void* pl, void* club, void* out, int a4, int a5, int a6) { (void)edx_unused; int v = g_tv_orig(offer, pl, club, out, a4, a5, a6);
    tl_see(club, pl);
    /* v0.81 log: each NHL club's value of each player, when first seen or when it moves by more than 10% (to explain trades afterwards) */
    if (g_log && g_res && v != 0 && club && pl && readable(club, 12) && readable(pl, 0x28)) { int cid = *(int*)((char*)club + 8); if (cid >= 470 && cid <= 520) { static int tvk[16384]; static int tvv[16384]; static unsigned tvl_n;
        int pid = *(int*)((char*)pl + 8); unsigned key = (unsigned)pid * 64u + (unsigned)(cid - 470); unsigned h = (key * 2654435761u) >> 18; int t = 0;
        while (tvk[h] && tvk[h] != (int)key + 1 && t < 64) { h = (h + 1) & 16383; t++; }
        if (t < 64 && tvl_n < 200000) { int old = tvv[h], hit = tvk[h] == (int)key + 1; int big = !hit || (old == 0) || (v > old ? v - old : old - v) * 10 > (old < 0 ? -old : old);
            if (big) { tvk[h] = (int)key + 1; tvv[h] = v; tvl_n++; unsigned char* pd = *(unsigned char**)((char*)pl + 0x24); int ca = -1, pa = -1; if (pd && readable(pd, 16)) { ca = *(short*)(pd + 12); pa = *(short*)(pd + 14); }
                fprintf(g_log, "TVL club=%d pid=%d ca=%d pa=%d v=%d a4=%d a5=%d a6=%d", cid, pid, ca, pa, v, a4, a5, a6); { unsigned char* r = season_rec((unsigned char*)pl); if (r) { int j; fprintf(g_log, " rec="); for (j = 0; j < 0x58; j++) fprintf(g_log, "%02x", r[j]); } } fprintf(g_log, "\n"); } } } }
    if ((g_tvw_n++ & 255) == 0 && g_ini[0]) ini_poll(); static unsigned tv_ini; if (g_ini[0] && tv_ini != g_ini_gen) { tv_ini = g_ini_gen; int x = GetPrivateProfileIntA("gm", "production_pct", 100, g_ini); g_prod_pct = (x >= 0 && x <= 150) ? x : 100; x = GetPrivateProfileIntA("gm", "identity_pct", 100, g_ini); g_ident_pct = (x >= 0 && x <= 150) ? x : 100; g_depth_disc = GetPrivateProfileIntA("gm", "depth_discount", 1, g_ini); x = GetPrivateProfileIntA("gm", "error_pct", 0, g_ini); g_gm_err = (x >= 0 && x <= 60) ? x : 0; x = GetPrivateProfileIntA("gm", "ca_full", 190, g_ini); g_gm_full = (x >= 120 && x <= 200) ? x : 190; }
    if ((g_prod_pct > 0 || g_ident_pct > 0 || g_depth_disc) && v > 0 && v < 1000000 && pl && club && readable(club, 0xa0) && readable(pl, 0x80)) { unsigned char* gm0 = *(unsigned char**)((char*)club + 0x9c);
        if (gm0 && (unsigned)gm0 >= 0x10000 && readable(gm0, 0x44) && !(*(unsigned*)(gm0 + 0x40) & 0x20)) { int m = prod_mult_x1000((unsigned char*)pl); if (g_ident_pct > 0) m = m * ident_mult_x1000((unsigned char*)club, (unsigned char*)pl) / 1000; m = m * brain_tv_mult_x1000((unsigned char*)club, (unsigned char*)pl) / 1000; m = m * brain_eval_err_x1000((unsigned char*)club, (unsigned char*)pl) / 1000; if (g_depth_disc) { unsigned char* pdd = *(unsigned char**)((char*)pl + 0x24); int by = *(unsigned short*)((char*)pl + 0x52); int age = (g_season_year > 1900 && by > 1900) ? g_season_year - by : 27;
                if (pdd && readable(pdd, 0x30) && pdd[31] < 15 && age >= 25) { int ca = *(short*)(pdd + 12) + (int)brain_level_shift((unsigned char*)club); if (ca > 0 && ca < 140) { int f = (ca - 105) * 1000 / 35; if (f < 350) f = 350; m = m * f / 1000; } } } if (m != 1000) { int v2 = (int)((long long)v * m / 1000); if (v2 < 1) v2 = 1;
            { static unsigned seen[4096]; unsigned key = (unsigned)*(int*)((char*)pl + 8) * 131u + (unsigned)*(int*)((char*)club + 8); unsigned h = (key * 2654435761u) >> 20; if (g_log && g_res && g_prod_n < 3000 && seen[h] != key) { seen[h] = key; g_prod_n++; fprintf(g_log, "TVP club=%d pid=%d v0=%d v1=%d m=%d\n", *(int*)((char*)club + 8), *(int*)((char*)pl + 8), v, v2, m); } } v = v2; } } }
    { int gmmind_tv(void*, unsigned char*, unsigned char*, int); v = office_tv(offer, (unsigned char*)club, (unsigned char*)pl, gmmind_tv(offer, (unsigned char*)club, (unsigned char*)pl, v)); }
    if (g_gm_err <= 0 || v <= 0 || v >= 1000000 || !pl || !club || !readable(club, 0xa0) || !readable(pl, 0x28)) return v;
    unsigned char* gm = *(unsigned char**)((char*)club + 0x9c); if (!gm || (unsigned)gm < 0x10000 || !readable(gm, 0x44)) return v;
    if (*(unsigned*)(gm + 0x40) & 0x20) return v;   /* human general manager: never touch his club's valuations */
    unsigned char* sd = *(unsigned char**)(gm + 0x2c); if (!sd || (unsigned)sd < 0x10000 || !readable(sd, 24) || sd[22] != 5) return v;
    int gmca = *(short*)(sd + 12); if (gmca <= 0 || gmca >= g_gm_full) return v;
    int gid = *(int*)(gm + 8), pid = *(int*)((char*)pl + 8);
    unsigned h = (unsigned)gid * 2654435761u ^ (unsigned)pid * 40503u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    int e = (int)(h % 2001u) - 1000;
    int width = g_gm_err * (g_gm_full - gmca) / (g_gm_full - 100); if (width > g_gm_err) width = g_gm_err;
    int v1 = v + (int)((long long)v * e / 1000 * width / 100); if (v1 < 1) v1 = 1;
    if (g_log && g_tve_n < 300) { g_tve_n++; int ca = -1; unsigned char* pd = *(unsigned char**)((char*)pl + 0x24); if (pd && readable(pd, 16)) ca = *(short*)(pd + 12);
        fprintf(g_log, "TVE club=%d gmid=%d gmca=%d pid=%d ca=%d v0=%d v1=%d width=%d\n", *(int*)((char*)club + 8), gid, gmca, pid, ca, v, v1, width); fflush(g_log); }
    return v1; }
static unsigned __fastcall act_wrap(void* pl, void* edx_unused, int action, int diff) { (void)edx_unused; unsigned v = g_skillval_orig(pl, action, diff);
    if (g_abil_shot > 0 && action >= 400 && action <= 414 && pl && readable(pl, 0x830) && !(*((unsigned char*)pl + 0x66a) & 1)) { int sv = (short)(v & 0xffff);
        if (sv > 0 && sv <= 2000 && pl_pos(pl) == 0) { int ca = pl_ca(pl, 0), w = *(short*)((char*)pl + 0x7f8);
            if (ca >= 100 && w >= 200) { int ex = abil_expect(ca); int r = 1000 + (ex * 1000 / w - 1000) * g_abil_shot / 100; if (r < 700) r = 700; if (r > 1300) r = 1300; int nv = sv * r / 1000; if (nv < 1) nv = 1; v = (v & 0xffff0000u) | (unsigned)nv; g_act_n++; } } }
    return v; }
static const unsigned ACT_SITES[] = { 0x6DFBB1,0x6E5B30,0x712DDE,0x7151AE,0x7191D4,0x719202,0x719243,0x7192AD,0x72A870,0x72A93E,0x72A9EC,0x72AA60,0x72AB1D,0x72ABA6,0x72ABB4,0x72B788,0x72BBA9,0x72BCC2,0x72BD15,0x72BDBC,0x72C638,0x72C646,0x735DB3,0x735E3F,0x735F89,0x736037,0x7362FA,0x736672,0x736780,0x736A36,0x736AC4,0x7381EF,0x7382E3,0x738556,0x738A45,0x738AEB,0x738B7D,0x738C52,0x738CE6,0x739052,0x7392D7,0x739364,0x739588,0x7395A4,0x739B57,0x739C67,0x739E12,0x739ED7,0x739FA9,0x73A036,0x73A12D,0x73A373,0x73A480,0x73A66E,0x73A800,0x73B244,0x73B591,0x73BADD };
static unsigned __fastcall shotval_wrap(void* pl, void* edx_unused, int action, int diff) { (void)edx_unused;
    unsigned v = g_skillval_orig(pl, action, diff) & 0xffff; if (!shot_detailed()) return v;
    int sv = (short)v; const int rx_raw = sv; if (sv >= 0 && sv <= 2000) { g_sv_hist[sv >= 1000 ? 10 : sv / 100]++; g_sv_n++; g_sv_sum += (unsigned)sv; }
    if (g_shot_spread != 100 && sv > 0 && sv <= 2000) { int nv = g_shot_center + (sv - g_shot_center) * g_shot_spread / 100; if (nv < 1) nv = 1; if (nv > 2000) nv = 2000; v = (unsigned)nv; sv = nv; }
    if (g_soft_cap > 0 && sv > g_soft_cap && sv <= 2000) { int nv = g_soft_cap + (sv - g_soft_cap) * g_soft_pct / 100; v = (unsigned)nv; sv = nv; }   /* only the very cleanest releases are trimmed: keeps average shooters where they are, stops good shooters from converting at 20%+ */
    if (g_abil_rel > 0 && sv > 0 && sv <= 2000 && pl && pl_pos(pl) == 0) { int ca = pl_ca(pl, 0), w = *(short*)((char*)pl + 0x7f8);   /* ability-weighted release: same idea as ability-weighted finishing, on how clean the shot comes off the stick */
        if (ca >= 100 && w >= 200) { int ex = abil_expect(ca); int r = 1000 + (ex * 1000 / w - 1000) * g_abil_rel / 100; if (r < 700) r = 700; if (r > 1300) r = 1300; int nv = sv * r / 1000; if (nv < 1) nv = 1; if (nv > 2000) nv = 2000; v = (unsigned)nv; sv = nv; } }
    if (g_star_apply && g_star_shot > 0 && sv > 0 && sv <= 2000) { int k = star_k(pl); if (k > 0) { int nv = sv + sv * k / 1000 * g_star_shot / 100; if (nv > 2000) nv = 2000; v = (unsigned)nv; sv = nv; } }   /* the better the player (by CA) the cleaner his release */
    if (g_star_apply && g_star_setup > 0 && g_setup_release && sv > 0 && sv <= 2000 && g_touch_n >= 2 && g_touch_eng && pl && readable(pl, 0x670)) {   /* a pass from a star playmaker puts the puck where the shooter wants it: the shot after it is cleaner (that pass is the one credited as the first assist) */
        unsigned char me = (unsigned char)((*((unsigned char*)pl + 0x664) ? 64 : 0) + (*((unsigned char*)pl + 0x665) & 63)), prev = g_touch_seq[1];
        if (g_touch_seq[0] == me && prev != me && (prev >> 6) == (me >> 6)) { void* ps = player_at(g_touch_eng, prev >> 6, prev & 63); int k = ps ? star_ks(ps) : 0;
            if (k > 0) { int nv = sv + sv * k / 1000 * g_star_setup / 100; if (nv > 2000) nv = 2000; v = (unsigned)nv; g_setup_n++; } } }
    rx_shotval(pl, diff, rx_raw, (int)(short)v);
    return v; }
static int g_l1_extra, g_d1_extra; static unsigned g_l1_extras, g_d1_extras; static unsigned g_es_hist[2][4], g_d_hist[2][4], g_tac_seen[2];
static unsigned tac_word(void* team) { unsigned char side = *((unsigned char*)team + 0x668); void* eng = *(void**)((char*)team + 0x24); if (side > 1 || !readable(eng, 0x2600)) return 0xffffffffu;
    char* tac = *(char**)((char*)eng + 0x24f8 + 4 * side); if (!readable(tac + 0x4c700, 0x20)) return 0xffffffffu; return *(unsigned*)(tac + 0x4c710); }
static unsigned g_pick_hist[16]; static int g_pk_rest = 0, g_pk_ca = 185, g_pk_gap = 15; static unsigned g_pk_seen, g_pk_star, g_pk_swaps; static int pl_ca(void* pl, int* pa); static int pl_pos(void* pl); static unsigned* staff_of(void* pl);
/* is this forward an offensive star a coach keeps off the penalty kill? High CA, and far better with the puck than without it (database attributes, 0-100). */
static int pk_off_star(void* q) { if (!q || pl_pos(q) != 0) return 0; unsigned* st = staff_of(q); if (!readable(st, 0x84)) return 0; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) return 0;
    if (*(short*)(pd + 12) < g_pk_ca) return 0; int off = ((signed char)pd[65] + (signed char)pd[78] + (signed char)pd[80]) / 3, def = ((signed char)pd[68] + (signed char)pd[47]) / 2; return off - def >= g_pk_gap; }
static int pk_unit_star(void* eng, int side, int unit) { static const unsigned char F[2][4] = { { 42, 43, 44, 45 }, { 46, 47, 48, 49 } }; unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * side); if (!readable(rec + 0x4c200, 0x60)) return -1;
    int n = 0; for (int k = 0; k < 4; k++) { int idx = (signed char)rec[0x4c206 + F[unit][k]]; if (idx < 0 || idx > 63) continue; if (pk_off_star(roster_at(eng, side, idx))) n++; } return n; }
static int rp_active(void); static unsigned char* rp_fixture(unsigned char* eng); static int rp_rash(unsigned char* pl);   /* replay.inc */
static void* g_pk_eng[2]; static unsigned g_pk_done[2];   /* once a game for each side (replay.inc empties them when a match starts) */
/* a manager who coaches this match himself: his own lines and matchups stay as he set them. co = the coach object of the match, team+0x28 (0xAECBA3: +0x66A = 0 only when a human stands behind the bench) */
static int human_bench(const void* co) { const unsigned char* c = co; if (c[0x66A]) return 0; const unsigned char* T = *(unsigned char* const*)(c + 0x664); return T && readable(T + 0x4C152, 1) && T[0x4C152] == 1; }
static char __fastcall pick_wrap_es(void* team, void* edx_unused, char forced, char* flag) { (void)edx_unused;
    unsigned char prev = *((unsigned char*)team + 0x66d), side = *((unsigned char*)team + 0x668) & 1;
    char r = g_pick_orig(team, forced, flag);
    if (r >= 0 && r < 16) g_pick_hist[(int)r]++;
    if ((r == 8 || r == 9) && g_pk_rest > 0) { void* eng = *(void**)((char*)team + 0x24);
        if (readable(eng, 0x2600) && (g_pk_eng[side] != eng || (g_pk_done[side] != g_games && !rp_active()))) { unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * side);
            if (readable(rec + 0x4c200, 0x60) && roster_at(eng, side, 3 + (int)rnd(1) ) == roster_at(eng, side, 3)) {   /* once a game for each side: the coach takes his offensive stars off the penalty-kill units and sends out the best forward from his bottom two lines who is not already killing penalties */
                g_pk_eng[side] = eng; g_pk_done[side] = g_games; g_pk_seen++;
                if (rec[0x4c152] != 1)   /* not for a team run by a human manager (flag set by INGAME_TEAM::setup_from_db) */ for (int sl = 42; sl <= 49; sl++) { int idx = (signed char)rec[0x4c206 + sl]; void* q = roster_at(eng, side, idx); if (!pk_off_star(q)) continue; g_pk_star++; if (rnd(100) >= (unsigned)g_pk_rest) continue;
                    int best = -1, bca = 0; for (int es = 12; es <= 21; es++) { int k = (signed char)rec[0x4c206 + es]; void* c = roster_at(eng, side, k); if (!c || pl_pos(c) != 0 || pk_off_star(c)) continue; int used = 0; for (int t = 42; t <= 49; t++) if ((signed char)rec[0x4c206 + t] == k) used = 1; if (used) continue; int ca = pl_ca(c, 0); if (ca > bca) { bca = ca; best = k; } }
                    if (best >= 3) { rec[0x4c206 + sl] = (unsigned char)best; g_pk_swaps++; } } } } }
    if (human_bench(team)) return r;
    if (r == 5 && prev == 4 && g_pp1_stay > 0 && rnd(100) < (unsigned)g_pp1_stay) { g_pp1_stays++; return 4; }
    if (r >= 0 && r <= 3) g_tac_seen[side] = tac_word(team);
    if (r == 3 && prev != 0 && prev <= 3 && g_l1_extra > 0) { unsigned tw = g_tac_seen[side];
        if (tw != 0xffffffffu && !(tw & 0x1c) && rnd(100) < (unsigned)g_l1_extra) { g_l1_extras++; r = 0; } }
    if (r >= 0 && r <= 3) g_es_hist[side][(int)r]++;
    return r; }
typedef char (__thiscall *pickd_fn)(void* team, char forced); static pickd_fn g_pickd_orig;
static char __fastcall pickd_wrap(void* team, void* edx_unused, char forced) { (void)edx_unused;
    unsigned char prev = *((unsigned char*)team + 0x679), side = *((unsigned char*)team + 0x668) & 1, fl = *((unsigned char*)team + 0x678);
    char r = g_pickd_orig(team, forced);
    if (r == 2 && prev != 0 && fl <= 3 && g_d1_extra > 0 && !human_bench(team)) { unsigned tw = tac_word(team); if (tw != 0xffffffffu && !(tw & 0x1c) && rnd(100) < (unsigned)g_d1_extra) { g_d1_extras++; r = 0; } }
    if (r >= 0 && r <= 3 && fl <= 3) g_d_hist[side][(int)r]++;
    return r; }
/* ---- instigator: the engine gives the extra 2+10 whenever the starter fails a Temperament roll (about 4 fights in 10). Keep that rule but only let it stand some of the time. ---- */
typedef void (__thiscall *fstart_fn)(void* eng, void* pl, void* tg, int instig); static fstart_fn g_fstart_orig; static int g_instig_keep = 100; static unsigned g_instig_seen, g_instig_kept;
static void __fastcall fstart_wrap(void* eng, void* edx_unused, void* pl, void* tg, int instig) { (void)edx_unused;
    int jumped = (pl && g_jump_pl == pl && g_jump_tg == tg);
    if (jumped) instig = 1;   /* he did not wait for an answer: that is an instigator every time */
    else if (instig & 0xff) { g_instig_seen++; if (g_instig_keep < 100 && rnd(100) >= (unsigned)g_instig_keep) instig = 0; else g_instig_kept++; }
    g_fstart_orig(eng, pl, tg, instig);
    if (jumped) { g_jump_pl = g_jump_tg = 0; jump_started(eng, pl, tg); } }

/* things done in THIS game that somebody may want to answer for (who did it, to which club, when) */
typedef void (__thiscall *touch_fn)(void* eng, void* pl); static touch_fn g_touch_orig;   /* who gained the puck, in order (side*64 + roster slot), wiped when the engine wipes its own list */
static void __fastcall touch_wrap(void* eng, void* edx_unused, void* pl) { (void)edx_unused;
    if (eng != g_touch_eng) { g_touch_eng = eng; g_touch_n = 0; }
    if (pl && !IsBadReadPtr(pl, 0x670)) { unsigned char c = (unsigned char)((*((unsigned char*)pl + 0x664) ? 64 : 0) + (*((unsigned char*)pl + 0x665) & 63)); memmove(g_touch_seq + 1, g_touch_seq, 23); g_touch_seq[0] = c; if (g_touch_n < 24) g_touch_n++; }
    rx_touch(pl);
    g_touch_orig(eng, pl); }
typedef struct { int ms; unsigned char per, mn, sc; } fe_t;   /* a moment of the match (fightlead.inc) */ static fe_t fe_now(void* eng) { fe_t t = { -1, 0, 0, 0 }; unsigned char* e = (unsigned char*)eng; if (e && readable(e, 0x2600)) { t.ms = *(int*)(e + 0x1730); t.mn = e[0x1735]; t.sc = e[0x1736]; t.per = e[0x1739]; } return t; }
typedef struct { void* eng; int actor, aclub, vclub; unsigned at; int kind; int looked[12]; int nlook; fe_t t; int vic; } inc_t;   /* kind 0 = a big clean hit, 1 = dirty play / injury / jump */ static inc_t g_inc[32]; static unsigned g_inc_n;
static int inc_find_club(void* eng, int aclub, int vclub, unsigned* age);
static void inc_add(void* eng, int actor, int aclub, int vclub);
static int inc_find(void* eng, int actor, int vclub, unsigned* age);
/* the words of a line are drawn from dice of their own. With the match's dice (until 2.76) a line more on the screen than in the match that is played ahead for the highlights made two different games of it, and the clips showed moments that never came */
static unsigned g_say_rng = 0x5EED1E55; static unsigned say_rnd(unsigned n) { unsigned x = g_say_rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; g_say_rng = x ? x : 1; return n ? (x >> 4) % n : 0; }
static int pool_pick(const pool_t* q) {   /* a random line of the pool; lines written for a third player are left out because only two are known */
    int v = q->first + (int)say_rnd(q->count);
    if (!strcmp(q->name, "MOD_SCRUM_AFTER_DIRTY_PLAY") && v == q->first + 4) v = q->first + (int)say_rnd(4);
    return v; }
static int fire_pool(void* eng, const char* name, void* p1, void* p2) { const pool_t* q = pool_find(name); if (!pool_ready(q)) return 0;
    fire_event_variant(eng, 8000 + q->ev, p1, p2, pool_pick(q)); return 1; }
static void* g_hit_by; static void* g_hit_on; static unsigned g_hit_at; static void* g_hit_eng;
static void* player_at(void* eng, int team, int idx);
/* any dressed skater of a team by his roster index (3-22), on the ice or on the bench: the engine keeps a team's skaters in one array of 0x828-byte records (sub_AFD220), so the array is found from any skater who is on the ice */
static void* roster_at(void* eng, int team, int idx) { if (team < 0 || team > 1 || idx < 3 || idx > 22 || !readable(eng, 0x2600)) return 0;
    for (int i = 0; i < 6; i++) { unsigned char* p = *(unsigned char**)((char*)eng + 0x24c8 + 0x18 * team + 4 * i); if (!readable(p, 0x828) || p[0x664] != (unsigned char)team) continue; int i0 = p[0x665]; if (i0 < 3 || i0 > 22) continue;
        unsigned char* q = p + (idx - i0) * 0x828; if (readable(q, 0x828) && q[0x665] == (unsigned char)idx && q[0x664] == (unsigned char)team) return q; return 0; }
    return 0; }
static void* player_at(void* eng, int team, int idx) { if (team < 0 || team > 1 || !readable(eng, 0x2600)) return 0;
    for (int i = 0; i < 6; i++) { void* p = *(void**)((char*)eng + 0x24c8 + 0x18 * team + 4 * i); if (readable(p, 0x800) && *((unsigned char*)p + 0x665) == (unsigned char)idx && *((unsigned char*)p + 0x664) == (unsigned char)team) return p; }
    return 0; }
static void* g_scrum_a[8]; static void* g_scrum_b[8]; static unsigned g_scrum_at[8]; static int g_scrum_n;
static unsigned g_fight_at[8]; static int g_fight_n; static unsigned g_brawl_at;
static int g_will_pct = 100, g_will_cap = 900; static unsigned g_will_scaled;
#define MAXW 128
static void* g_w_ptr[MAXW]; static unsigned short g_w_val[MAXW], g_w_orig[MAXW]; static int g_w_n, g_w_susp;
static int readable(const void* p, unsigned n);
/* A player who has fought recently is less keen to go again: each fight in the last g_recent_days days shrinks the boost (not his own rating) to g_recent_damp %.
   Without this the same few heavyweights fight every other game (32 fights in 57 games in the first full-season test). */
static int g_recent_days = 14, g_recent_damp = 100; static unsigned g_will_damped;
static int person_id(void* pl); static int game_day(void* eng);
static unsigned will_target(void* p, unsigned orig) {
    unsigned v = orig * (unsigned)g_will_pct / 100u; if (v > (unsigned)g_will_cap) v = g_will_cap; if (v < orig && g_will_pct > 100) v = orig;
    if (g_recent_damp < 100 && g_heat_on) { void* eng = *(void**)((char*)p + 0x24); int day = game_day(eng); int n = day ? mem_recent_fights(&g_mem, person_id(p), day, g_recent_days) : 0;
        if (n > 0) { for (int i = 0; i < n && i < 8; i++) v = v * (unsigned)g_recent_damp / 100u; if (v < 30) v = 30; g_will_damped++; } }   /* in-match value only; his database rating is never touched */
    return v; }
/* scale the existing fight-willingness skill (INGAME_PLAYER+0x716) once per player per game */
static void will_scale_player(void* p) {
    if (g_will_pct == 100 || g_w_susp || !readable(p, 0x800)) return;
    unsigned short* w = (unsigned short*)((char*)p + 0x716); int k;
    for (k = 0; k < g_w_n; k++) if (g_w_ptr[k] == p) break;
    if (k < g_w_n && g_w_val[k] == *w) return;           /* already scaled and untouched since */
    if (k == g_w_n) { if (g_w_n >= MAXW) return; g_w_ptr[g_w_n++] = p; }
    unsigned v = will_target(p, *w);
    g_w_orig[k] = *w; *w = (unsigned short)v; g_w_val[k] = (unsigned short)v; g_will_scaled++;
}
/* after a fight starts: the two who dropped the gloves get their (now lower) scaling for the rest of the night */
static void will_rescale(void* p) {
    for (int k = 0; k < g_w_n; k++) if (g_w_ptr[k] == p && readable(p, 0x800)) { unsigned short* w = (unsigned short*)((char*)p + 0x716); unsigned v = will_target(p, g_w_orig[k]);
        if (*w == g_w_val[k]) *w = (unsigned short)v; g_w_val[k] = (unsigned short)v; return; } }
/* while a fight is going on, players get their original rating back so the scaling does not make brawls spread */
static void will_suspend(int on) {
    if (on == g_w_susp) return; g_w_susp = on;
    for (int k = 0; k < g_w_n; k++) { unsigned short* w = (unsigned short*)((char*)g_w_ptr[k] + 0x716); if (!readable(g_w_ptr[k], 0x800)) continue;
        if (on && *w == g_w_val[k]) *w = g_w_orig[k]; else if (!on && *w == g_w_orig[k]) *w = g_w_val[k]; }
}
static void will_scale_onice(void* eng) {
    if (g_will_pct == 100 || !readable(eng, 0x2600)) return;
    for (int i = 0; i < 12; i++) will_scale_player(*(void**)((char*)eng + 0x24c8 + 4 * i));
}
static unsigned char* g_boost_rec[16]; static unsigned char g_boost_orig[16]; static int g_boost_n; static int g_game_detailed;
static void boost_apply(void* eng) {
    if (!readable(eng, 0x2600)) return;
    for (int t = 0; t < 2; t++) { unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * t); if (!readable(rec, 32)) continue;
        int k; for (k = 0; k < g_boost_n; k++) if (g_boost_rec[k] == rec) break;
        if (k < g_boost_n || g_boost_n >= 16) continue;
        g_boost_rec[g_boost_n] = rec; g_boost_orig[g_boost_n] = rec[13]; g_boost_n++;
        if (g_aggr_boost) { int v = rec[13] + g_aggr_boost; if (v > g_aggr_cap) v = g_aggr_cap; if (v < 1) v = 1; if (v > rec[13] || g_aggr_boost < 0) rec[13] = (unsigned char)v; } }
}
static void boost_restore(void) { for (int k = 0; k < g_boost_n; k++) if (readable(g_boost_rec[k], 32)) g_boost_rec[k][13] = g_boost_orig[k]; g_boost_n = 0; }
#define MAXST 8192
static unsigned g_st_ptr[MAXST]; static int g_st_game[MAXST]; static unsigned char g_st_det[MAXST];
static unsigned g_cur_roster[160]; static int g_cur_n; static unsigned g_game_events; static int g_gidx, g_detidx;
static int st_find(unsigned p){ unsigned h=(p>>4)%MAXST; for(int i=0;i<MAXST;i++){ unsigned k=(h+i)%MAXST; if(g_st_ptr[k]==p||!g_st_ptr[k]) return (int)k; } return -1; }
#define PB(p,o) (*(unsigned char*)((char*)(p)+(o)))
#define PS(p,o) (*(short*)((char*)(p)+(o)))
#define PI(p,o) (*(int*)((char*)(p)+(o)))
static unsigned g_count;
static CRITICAL_SECTION g_cs;
#define MAXSEEN 256
static void* g_seen[MAXSEEN]; static int g_nseen; static void* g_engine_seen; static int g_updates_since_setup;

static void inc_add_k(void* eng, int actor, int aclub, int vclub, int kind) { if (actor < 0 || vclub < 0) return; inc_t* r = &g_inc[g_inc_n++ & 31]; r->eng = eng; r->actor = actor; r->aclub = aclub; r->vclub = vclub; r->at = g_game_events; r->kind = kind; r->nlook = 0; r->t = fe_now(eng); r->vic = -1; }
static void inc_add(void* eng, int actor, int aclub, int vclub) { inc_add_k(eng, actor, aclub, vclub, 1); }
static inc_t* inc_rec(void* eng, int actor, int vclub) { int n = g_inc_n < 32 ? (int)g_inc_n : 32; inc_t* b = 0; if (actor < 0 || vclub < 0) return 0;
    for (int i = 0; i < n; i++) { inc_t* r = &g_inc[i]; if (r->eng == eng && r->actor == actor && r->vclub == vclub && (!b || r->at > b->at)) b = r; } return b; }
static int g_ret_hit = 170, g_big_hit = 100, g_ret_hit_look = 40; static unsigned g_big_hits, g_ret_fresh;
/* how much an incident asks for an answer. level 0 = big clean hit on an ordinary player, 1 = big clean hit on a star or a young prospect, 2 = dirty play / injury caused, 3 = dirty play on a star or prospect */
static volatile unsigned char* g_drop_byte; static int g_fresh_drop = 70; static unsigned g_drop_used;   /* the engine drops 35% of would-be fight starts at random (rand(200) < 70 at 0xB3275D); a player answering an incident is not that easily put off */
static void* g_offf_pl; static short g_offf_orig, g_offf_set; static unsigned g_offf_n;
static int g_star_ca = 160, g_answer_bell = 60, g_resp_scrum = 100; static unsigned g_bell_ok, g_resp_scrums; static void *g_bell_tg, *g_bell_pl; static unsigned g_bell_at; static void* g_inc_act_pl; static void* g_inc_vic_pl;
static int pl_ca(void* pl, int* pa) { unsigned* st = staff_of(pl); if (pa) *pa = 0; if (!readable(st, 0x84)) return 0; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) return 0; if (pa) *pa = *(short*)(pd + 14); return *(short*)(pd + 12); }
static int pl_protected(void* pl) { int pa, ca = pl_ca(pl, &pa); return ca >= g_star_ca || (pa >= 140 && pa - ca >= 20); }   /* a star, or a young player with a lot still to come */
static unsigned level_lift(const inc_t* r, unsigned age) { if (!r) return (unsigned)(age < 300 ? g_ret_now : g_ret_later);
    switch (r->kind) { case 0: return (unsigned)g_ret_hit; case 1: return (unsigned)(g_ret_hit * 3 / 2); case 3: return (unsigned)((age < 300 ? g_ret_now : g_ret_later) * 5 / 3); default: return (unsigned)(age < 300 ? g_ret_now : g_ret_later); } }
#include "hotgame_api.h"
static void respond_scrum(void* eng, void* actor, void* victim, int level); static float dy_scrum_k(void* eng);   /* dirty.inc: league, playoffs, a lost game */
/* research: where shots and goals come from, by position (forward / defenceman) and distance (engine units, same scale as the shot-choice code at 0xB18730: 66 = in close, 330 = around the point) */
static int pl_pos(void* q) { unsigned* st = q ? staff_of(q) : 0; if (!readable(st, 0x84)) return -1; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) return -1;
    int d = pd[32] > pd[33] ? pd[32] : pd[33], f = pd[34]; if (pd[35] > f) f = pd[35]; if (pd[36] > f) f = pd[36]; return pd[31] >= 15 ? 2 : d > f ? 1 : 0; }
static unsigned g_ss_shots[2][8], g_ss_goals[2][8], g_ss_type[2][16], g_ss_gtype[2][16], g_ss_tip[2], g_ss_games, g_ss_gx_logged; static void* g_ss_last; static int g_ss_dist = -1, g_ss_type_last, g_ss_pos = -1;
static int g_raw_pend, g_raw_x, g_raw_y, g_raw_h, g_raw_d, g_raw_e, g_raw_t, g_raw_gx, g_raw_pos, g_raw_spd; static unsigned g_raw_n;   /* research: raw shot geometry with its outcome */
static unsigned g_vo[3][6][4]; static int g_vo_pending = -1, g_vo_bucket, g_vo_type;   /* research: outcome (goal, save, miss/block) of slap shots / one-timers / deflections by the value the goalie had to beat */
static unsigned long long g_ss_vsum[16]; static unsigned g_ss_vn[16]; static int g_val_slap = 100, g_val_onetimer = 100, g_val_deflect = 100, g_val_wrist = 100;
static int dist_bucket(int d) { static const int lim[7] = { 66, 132, 198, 264, 330, 495, 660 }; for (int i = 0; i < 7; i++) if (d <= lim[i]) return i; return 7; }
static int inc_find_club(void* eng, int aclub, int vclub, unsigned* age) { int n = g_inc_n < 32 ? (int)g_inc_n : 32; unsigned best = 0xffffffffu; if (aclub < 0 || vclub < 0) return 0;
    for (int i = 0; i < n; i++) { inc_t* r = &g_inc[i]; if (r->eng == eng && r->aclub == aclub && r->vclub == vclub && g_game_events - r->at < best) best = g_game_events - r->at; }
    if (best == 0xffffffffu) return 0; if (age) *age = best; return 1; }
static int inc_find(void* eng, int actor, int vclub, unsigned* age) { int n = g_inc_n < 32 ? (int)g_inc_n : 32; unsigned best = 0xffffffffu;
    for (int i = 0; i < n; i++) { inc_t* r = &g_inc[i]; if (r->eng == eng && r->actor == actor && r->vclub == vclub && g_game_events - r->at < best) best = g_game_events - r->at; }
    if (best == 0xffffffffu) return 0; if (age) *age = best; return 1; }
static int mem_add_g(void* eng, int type, int actor, int victim, int actor_club, int victim_club, int day, int flags, int victim_star, int rival, float grudge) {
    if (type != MT_CHIRP && type != MT_SCRUM && type != MT_FIGHT && type != MT_BRAWL) { int lvl = 2 + (g_inc_vic_pl && pl_protected(g_inc_vic_pl) ? 1 : 0); inc_add_k(eng, actor, actor_club, victim_club, lvl);
        if (g_inc_vic_pl && g_inc_act_pl) respond_scrum(eng, g_inc_act_pl, g_inc_vic_pl, lvl); g_inc_act_pl = g_inc_vic_pl = 0; }
    return mem_add(&g_mem, type, actor, victim, actor_club, victim_club, day, flags, victim_star, rival, grudge); }
static void logf_(const char* fmt, ...) {
    if (!g_log) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log);
}
/* is this memory safe to read? Asking Windows every time is slow, so remember the last few regions that were fine. */
/* speed: one table entry per 4 KB page (key = page address | generation, hi = end of the readable region the page is in), behind it the regions found so far, sorted by address.
   VirtualQuery gives a region only from the asked page upwards, so a later answer that reaches into known regions replaces them.
   Nothing is believed for longer than RC_AGE ms; rc_flush() (end of a game, a loaded save, the daily pass) forgets everything at once. */
/* v1.60: asking Windows (VirtualQuery) about the same regions again after every flush was 3.4% of a season (prof_season). A flush now only makes the known regions "old". A question that falls into an
   old region is answered by touching those bytes (IsBadReadPtr, system library: it catches the fault itself). That is newer than any memory of ours, and costs nanoseconds. Only if the touch fails, or the region is unknown, is
   Windows asked as before. Memory that was never seen to be ordinary readable memory is never touched. rc_forget() (load, new career, once a game day) drops the regions as well. [speed] touch=1 */
#define RC_N 4096
#define RC_AGE 100
static struct { unsigned lo, hi, ep; } g_rc[RC_N]; static int g_rc_n, g_rc_touch = 1; static unsigned g_rc_gen = 1, g_rc_ep = 1, g_rc_hits, g_rc_asked, g_rc_touched; static DWORD g_rc_t; static volatile int g_rc_probe;
static struct { unsigned key, hi; } g_rp[4096];
static void rc_flush(void) { g_rc_ep++; if (!g_rc_touch) g_rc_n = 0; if (++g_rc_gen > 4095) { memset(g_rp, 0, sizeof g_rp); g_rc_gen = 1; } g_rc_t = GetTickCount(); }
static void rc_forget(void) { g_rc_n = 0; rc_flush(); }
static __attribute__((noinline)) void rc_age(void) { if (GetTickCount() - g_rc_t > RC_AGE) rc_flush(); }
static __attribute__((noinline)) int readable_slow(unsigned a, unsigned n) {
    rc_age(); unsigned hi = 0;
    int k = 0, z = g_rc_n; while (k < z) { int m = (k + z) / 2; if (g_rc[m].hi > a) z = m; else k = m + 1; }   /* k = first region that ends above a */
    if (k < g_rc_n && a >= g_rc[k].lo && a + n <= g_rc[k].hi && a + n >= a) { if (g_rc[k].ep == g_rc_ep) hi = g_rc[k].hi;
        else { g_rc_probe = 1; int bad = IsBadReadPtr((void*)a, n ? n : 1); g_rc_probe = 0; g_rc_touched++; if (!bad) { hi = ((a + (n ? n : 1) - 1) | 0xFFF) + 1; if (hi > g_rc[k].hi || !hi) hi = g_rc[k].hi; }   /* good for the pages touched, not for the region */
            else { memmove(&g_rc[k], &g_rc[k + 1], (g_rc_n - k - 1) * sizeof g_rc[0]); g_rc_n--; } } }
    if (!hi) { MEMORY_BASIC_INFORMATION m;
        g_rc_asked++; if (!VirtualQuery((void*)a, &m, sizeof m)) return 0;
        if (m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
        unsigned lo = (unsigned)m.BaseAddress; hi = lo + (unsigned)m.RegionSize;
        if (hi - a < n) return 0;
        while (k > 0 && g_rc[k - 1].hi > lo) k--; int e = k; while (e < g_rc_n && g_rc[e].lo < hi) e++;   /* k..e-1 = known regions it covers or cuts into: the new answer counts */
        if (e == k) { if (g_rc_n == RC_N) { g_rc_n = 0; k = 0; } memmove(&g_rc[k + 1], &g_rc[k], (g_rc_n - k) * sizeof g_rc[0]); g_rc_n++; } else if (e > k + 1) { memmove(&g_rc[k + 1], &g_rc[e], (g_rc_n - e) * sizeof g_rc[0]); g_rc_n -= e - k - 1; }
        g_rc[k].lo = lo; g_rc[k].hi = hi; g_rc[k].ep = g_rc_ep; }
    unsigned s = (a >> 12) & 4095; g_rp[s].key = 0; g_rp[s].hi = hi; g_rp[s].key = (a & 0xFFFFF000u) | g_rc_gen;
    return 1;
}
static int readable(const void* p, unsigned n) {
    unsigned a = (unsigned)p, s = (a >> 12) & 4095; if (a < 0x10000) return 0;
    if (g_rp[s].key == ((a & 0xFFFFF000u) | g_rc_gen) && a + n <= g_rp[s].hi && a + n >= a) { if (!(++g_rc_hits & 63)) rc_age(); return 1; }
    return readable_slow(a, n);
}
// dump record: 'EHMD' tag(4 chars) addr len data
static void dump(const char* tag, const void* p, unsigned n) {
    if (!g_dump || !g_dump_on || !readable(p, n)) return;
    unsigned hdr[2] = {(unsigned)p, n};
    fwrite("EHMD", 1, 4, g_dump); fwrite(tag, 1, 4, g_dump); fwrite(hdr, 4, 2, g_dump); fwrite(p, 1, n, g_dump);
}
/* ---- the challenge was turned down (engine: 0xB136C5 asks the target; he accepts by setting his +0x694 to the challenger).
   1. A tougher teammate on the ice may take the fight for him. The engine's own acceptance check decides it for that teammate (size gate, Temperament, Aggression, willingness).
   2. Rarely the challenger does not take no for an answer. The engine already has that fight (event 400 "jumps", instigator, no acceptance) but never uses it;
      here it is reached by marking the challenge as accepted. Needs a reason: what the target did tonight, history between them, his reputation, how hot the game is - and a hot-headed challenger. ---- */
#include "fightfear.inc"   /* who is left alone: the better the fighter */
#include "fightlead.inc"   /* what led to a fight, and who answers. After fightfear.inc */
typedef void* (__thiscall *decide_fn)(void* pl, void* challenger); static decide_fn g_decide_orig;
static void* __fastcall ask_wrap(void* tg, void* edx_unused, void* pl) { (void)edx_unused;
    void* r = g_decide_orig(tg, pl);
    if (!g_heat_on || !g_game_detailed || !readable(pl, 0x800) || !readable(tg, 0x800)) return r;
    if (*(void**)((char*)pl + 0x694) == tg) ff_answer(pl, tg, inc_rec(*(void**)((char*)pl + 0x24), person_id(tg), club_id(pl)) != 0);
    if (*(void**)((char*)pl + 0x694) != tg || *(void**)((char*)tg + 0x694) != 0) return r;
    void* eng = *(void**)((char*)pl + 0x24); if (!readable(eng, 0x2600)) return r;
    int tt = PB(tg, 0x664) ? 1 : 0; signed char* trec = *(signed char**)((char*)eng + 0x24f8 + 4 * tt); signed char* prec = *(signed char**)((char*)eng + 0x24f8 + 4 * (tt ? 0 : 1));
    int tanger = readable(trec, 32) ? trec[13] : 0, panger = readable(prec, 32) ? prec[13] : 0;
    /* the unwritten rule: lay somebody out or do something dirty, and you answer for it when asked - even if you are no fighter. Stars much less often (somebody goes for them instead). */
    inc_t* own = inc_rec(eng, person_id(tg), club_id(pl)); int tstar = pl_ca(tg, 0) >= g_star_ca;
    if (g_bell_tg == tg && g_bell_pl == pl && g_game_events - g_bell_at < 60) return r;   /* he has just said yes to this man and the engine did not let them go: not again and again (one game had 25 "fights" that way) */
    if (own && g_answer_bell > 0 && !tstar && !(PB(tg, 0x66a) & 1)) { int brav = PS(tg, 0x708); if (brav < 100) brav = 100; if (brav > 500) brav = 500;
        unsigned p = (unsigned)g_answer_bell * (own->kind >= 2 ? 120u : 80u) / 100u * (unsigned)(300 + brav) / 600u; if (p > 95) p = 95; p = (unsigned)(p * (1 - 0.5f * ff_fear(tg, pl)));
        if (rnd(100) < p) { *(void**)((char*)tg + 0x694) = pl; g_bell_ok++; g_bell_tg = tg; g_bell_pl = pl; g_bell_at = g_game_events; if (g_log) fprintf(g_log, "BELL answers=%d to=%d level=%d p=%u\n", person_id(tg), person_id(pl), own->kind, p); return r; } }
    if (g_stepup_pct > 0) { void* best = 0; int bs = 0;
        for (int i = 1; i < 6; i++) { void* c = *(void**)((char*)eng + 0x24c8 + 0x18 * tt + 4 * i); if (!readable(c, 0x800) || c == tg || (PB(c, 0x66a) & 1) || *(void**)((char*)c + 0x694)) continue;
            int f = PS(c, 0x6fe); if (f <= PS(tg, 0x6fe) || f * 2 < PS(pl, 0x6fe)) continue; int sc = f + PS(c, 0x710); if (sc > bs) { bs = sc; best = c; } }
        if (best) { int gap = PS(best, 0x6fe) - PS(tg, 0x6fe); if (gap > 150) gap = 150; int ag = PS(best, 0x710); if (ag < 100) ag = 100; if (ag > 450) ag = 450;
            unsigned p = (unsigned)g_stepup_pct * (unsigned)gap / 150u * (unsigned)ag / 350u; if (tanger > 10) p = p * 3 / 2; if (own && tstar) p = p * 2 + 20; if (p > 90) p = 90;
            if (rnd(100) < p) { g_step_try++; g_step_c = best; g_decide_orig(best, pl); g_step_c = 0;
                if (readable(best, 0x800) && *(void**)((char*)best + 0x694) == pl) { *(void**)((char*)pl + 0x694) = best; g_step_ok++; g_step_pl = pl; g_step_at = g_game_events;
                    if (g_log) fprintf(g_log, "STEPUP chal=%d for=%d by=%d F=%d/%d/%d p=%u\n", person_id(pl), person_id(tg), person_id(best), PS(pl,0x6fe), PS(tg,0x6fe), PS(best,0x6fe), p);
                    return r; } } } }
    if (own && g_answer_bell > 0 && tstar && !(PB(tg, 0x66a) & 1)) { unsigned p = (unsigned)g_answer_bell * (own->kind >= 2 ? 120u : 80u) / 300u;
        if (rnd(100) < p) { *(void**)((char*)tg + 0x694) = pl; g_bell_ok++; g_bell_tg = tg; g_bell_pl = pl; g_bell_at = g_game_events; if (g_log) fprintf(g_log, "BELL star answers=%d to=%d level=%d p=%u\n", person_id(tg), person_id(pl), own->kind, p); return r; } }
    if (g_jump_k > 0 && !(PB(pl, 0x66a) & 1) && !(PB(tg, 0x66a) & 1)) { int sc = 0; unsigned age = 0; int me = person_id(pl), him = person_id(tg), myc = club_id(pl);
        int did = inc_find(eng, him, myc, &age); if (did) sc += age < 300 ? 5 : 3;
        float ph = mem_pair_heat(&g_mem, me, him) + mem_team_vs_player(&g_mem, myc, him); if (ph >= 50.0f) sc += 4; else if (ph >= 25.0f) sc += 2;
        float rep = mem_dirty_rep(&g_mem, him); sc += rep >= 30.0f ? 3 : rep >= 15.0f ? 2 : rep >= 6.0f ? 1 : 0;
        if (panger > 25) sc += 4; else if (panger > 10) sc += 2;
        if (sc >= 5) { int hot = 500 - PS(pl, 0x714); if (hot < 0) hot = 0; int ag = PS(pl, 0x710); if (ag < 0) ag = 0;
            unsigned p = (unsigned)(sc * g_jump_k) * (unsigned)hot / 250u * (unsigned)ag / 300u; { float k_ = ff_shy(pl, tg); if (k_ < 0.5f) g_ff_c[5]++; p = (unsigned)(p * k_); } unsigned roll = rnd(1000);
            if (g_log) fprintf(g_log, "JUMPCHK p=%d t=%d score=%d did=%d heat=%.0f rep=%.0f anger=%d temper=%d aggr=%d per1000=%u %s\n", me, him, sc, did, ph, rep, panger, PS(pl,0x714), ag, p, roll < p ? "JUMP" : "-");
            if (roll < p) { *(void**)((char*)tg + 0x694) = pl; g_jump_pl = pl; g_jump_tg = tg; g_jump_at = g_game_events; g_jumps++; } } }
    return r; }
/* right after it happens somebody usually gets in the offender's face. Shown with the scrum lines; held back so it lands after the hit itself. */
static void respond_scrum(void* eng, void* actor, void* victim, int level) { static const unsigned char chance[4] = { 17, 52, 62, 90 };
    if (!g_scrums || !g_resp_scrum || g_dfr_pool || !readable(eng, 0x2600) || !readable(actor, 0x800) || !readable(victim, 0x800) || level < 0 || level > 3) return;
    if (rnd(1000) >= (unsigned)(chance[level] * 10.0f * dy_scrum_k(eng) * (1 + hg_of(eng)->hot / 160.0f) * g_resp_scrum / 100)) return;
    int vt = PB(victim, 0x664) ? 1 : 0; void* best = 0; int bs = -1;
    for (int i = 1; i < 6; i++) { void* c = *(void**)((char*)eng + 0x24c8 + 0x18 * vt + 4 * i); if (!readable(c, 0x800) || (PB(c, 0x66a) & 1)) continue; int sc = PS(c, 0x710) + PS(c, 0x6fe) / 2 + (c == victim ? -80 : 0); if (sc > bs) { bs = sc; best = c; } }
    if (!best) return;
    g_dfr_p1 = actor; g_dfr_p2 = best; g_dfr_eng = eng; g_dfr_at = g_game_events; g_dfr_pool = level >= 2 ? "MOD_SCRUM_AFTER_DIRTY_PLAY" : "MOD_SCRUM_AFTER_BIG_HIT"; g_resp_scrums++; hg_note(eng, 0);
    signed char* r0 = *(signed char**)((char*)eng + 0x24f8); signed char* r1 = *(signed char**)((char*)eng + 0x24fc);
    if (readable(r0, 32) && r0[13] < 12) anger_add(eng, 0, 1); if (readable(r1, 32) && r1[13] < 12) anger_add(eng, 1, 1);
    if (g_log) fprintf(g_log, "RESPSCRUM level=%d by=%d at=%d\n", level, person_id(best), person_id(actor)); }
static void jump_started(void* eng, void* pl, void* tg) { if (!readable(eng, 0x2600) || !readable(pl, 0x800) || !readable(tg, 0x800)) return;
    int day = game_day(eng); anger_add(eng, 0, g_jump_anger); anger_add(eng, 1, g_jump_anger);
    inc_add(eng, person_id(pl), club_id(pl), club_id(tg));
    if (day) { mem_add_g(eng, MT_DIRTY_PENALISED, person_id(pl), person_id(tg), club_id(pl), club_id(tg), day, 0, 0, PB(eng, 0x1807), 2.0f * grudge_of(tg)); g_mem_dirty = 1; }
    fire_pool(eng, "MOD_JUMP_AFTERMATH", pl, tg); }

static int shot_detailed(void) { return g_game_detailed; }
/* ---- the goalie's control roll (sub_B12170: skill vs difficulty) at the two contact sites. Research + screens:
   a shot from distance through bodies in front of the net is harder to track. Players between the shooter and the net, close to the goalie's line of sight, cut the goalie's skill for that roll. ---- */
static int s2_finish(void* sh); static int s2_short(void* eng, void* sh, int diff), s2_night(void* eng, void* gk, int diff), grd_shot(unsigned char* e, unsigned char* sh, int diff);
static int gs_add(unsigned char* e, void* sh, void* a1, void* a2, int add), gs_shift(unsigned char* e, int side), gs_short(unsigned char* e, int side, int line);   /* genseason.inc */
static int g_star_rolls_on, g_star_fin, g_star_setup2; static int g_d_setup, g_d_setup2, g_d_fin = 100;   /* [stats2] d_setup_pct / d_setup2_pct: the same two levers for a defenceman's pass; 0 = as for forwards. d_finish_pct: how hard a defenceman's own shot is to stop, 100 = as it was */ static unsigned g_fin_n; static unsigned g_abil_n; static int pl_pos(void* pl);
typedef unsigned (__thiscall *roll2_fn)(void* pl, int skill, int diff); static roll2_fn g_roll2_orig; static int g_diff_scale = 100; static int g_miss_far = 0, g_far_dist = 396, g_far_scale = 100; static unsigned g_far_missed, g_far_scaled;   /* long shots (40 ft and out): the engine puts 60% of point shots on net (real: about 43%), so defencemen had 11 shots on goal a team instead of 8. shot_miss_far_pct sends that share wide; far_diff_scale_pct keeps the goals from distance where they were */ static int g_diff_cap = 0, g_diff_pct = 100; static unsigned g_diff_capped; static int g_screen_pct = 0, g_screen_far = 300, g_far_cap = 0, g_defl_diff = 0, g_defl_skill = 0; static unsigned g_defl_fix, g_defl_log; static unsigned g_capped; static unsigned g_groll_n[2][4], g_groll_ok[2][4], g_groll_log, g_screened;
static int count_screens(unsigned char* eng, void* shooter, int gx, int gy) { int n = 0; int sx = PI(shooter, 0x10), sy = PI(shooter, 0x14); double vx = gx - sx, vy = gy - sy, L2 = vx * vx + vy * vy; if (L2 < 1) return 0;
    for (int side = 0; side < 2; side++) for (int i = 1; i < 6; i++) { void* q = *(void**)(eng + 0x24c8 + 0x18 * side + 4 * i); if (!readable(q, 0x800) || q == shooter) continue;
        double px = PI(q, 0x10) - sx, py = PI(q, 0x14) - sy, t = (px * vx + py * vy) / L2; if (t < 0.55 || t > 0.97) continue;
        double cx = px - t * vx, cy = py - t * vy; if (cx * cx + cy * cy < 45.0 * 45.0) n++; }
    return n; }
static int g_pp_scale = 100; static unsigned g_pp_scaled;   /* pp_diff_scale_pct: how hard power-play shots are to stop, on its own lever, so the power play can be set to the real 21% without touching even strength */
static int goalie_on(unsigned char* eng, int side) { for (int i = 0; i < 6; i++) { void* p = *(void**)(eng + 0x24c8 + 0x18 * side + 4 * i); if (readable(p, 0x670) && (PB(p, 0x66a) & 1)) return 1; } return 0; }
static int skaters_on(unsigned char* eng, int side) { int n = 0; for (int i = 0; i < 6; i++) { void* p = *(void**)(eng + 0x24c8 + 0x18 * side + 4 * i); if (readable(p, 0x670) && !(PB(p, 0x66a) & 1)) n++; } return n; }
static void far_load(void) { int x = GetPrivateProfileIntA("tune", "shot_miss_far_pct", 0, g_ini); g_miss_far = (x >= 0 && x <= 80) ? x : 0; x = GetPrivateProfileIntA("tune", "far_shot_dist", 396, g_ini); g_far_dist = (x >= 100 && x <= 2000) ? x : 396;
    x = GetPrivateProfileIntA("tune", "far_diff_scale_pct", 100, g_ini); g_far_scale = (x >= 50 && x <= 300) ? x : 100;
    x = GetPrivateProfileIntA("tune", "pp_diff_scale_pct", 100, g_ini); g_pp_scale = (x >= 50 && x <= 200) ? x : 100; }
static unsigned __fastcall roll2_wrap(void* pl, void* edx_unused, int skill, int diff, int site) { (void)edx_unused; const int rx_k0 = skill, rx_d0 = diff;
    int goalie = readable(pl, 0x800) && (PB(pl, 0x66a) & 1), scr = 0, dist = 0, type = -1; unsigned char* eng = goalie ? *(unsigned char**)((char*)pl + 0x24) : 0;
    if (goalie && g_game_detailed && readable(eng, 0x2600)) { type = *(int*)(eng + 0xae8); void* sh = *(void**)(eng + 0xae0);
        if (type >= 405 && type <= 414 && readable(sh, 0x800)) { int side = eng[0x173a] ? (PB(sh, 0x664) != 0) : !PB(sh, 0x664); int gx = *(int*)(eng + 0x1838 + 4 * side), gy = *(int*)(eng + 0x181c);
            double dx = gx - PI(sh, 0x10), dy = gy - PI(sh, 0x14); dist = (int)sqrt(dx * dx + dy * dy); scr = count_screens(eng, sh, gx, gy);
            if (g_far_cap > 0 && dist > g_screen_far && skill > g_far_cap) { skill = g_far_cap + (skill - g_far_cap) / 8; g_capped++; }   /* the engine gives the goalie more and more time the farther out the shot is, to the point where shots from the point were stopped 99.8% of the time */
            if (type == 412 && g_defl_diff > 0 && dist <= 330 && diff < 500) {   /* a tip in front: the engine hands the goalie a near-zero difficulty, so 29,000 deflections a season produced about a dozen goals. Give the redirect a real difficulty, driven by the tipper's Deflections attribute. */
                int a = 50; unsigned* st = staff_of(sh); if (readable(st, 0x84)) { unsigned char* pd = (unsigned char*)st[9]; if (readable(pd, 0x68)) { a = pd[50]; if (a <= 20) a *= 5; } }
                diff = g_defl_diff * (50 + a) / 100 * (int)(60 + rnd(81)) / 100;
                if (g_defl_skill > 600 && skill >= 5000) skill = 600 + (int)rnd((unsigned)(g_defl_skill - 600));
                g_defl_fix++; }
            if (g_diff_scale != 100 && type != 412 && diff > 0) diff = diff * g_diff_scale / 100;
            if (g_far_scale != 100 && type != 412 && diff > 0 && dist >= g_far_dist) { diff = diff * g_far_scale / 100; g_far_scaled++; }
            if (g_abil_pct > 0 && type != 412 && diff > 0 && pl_pos(sh) == 0) { int ca = pl_ca(sh, 0), w = *(short*)((char*)sh + 0x7f8);   /* ability-weighted finishing: the database gives mid-rated wingers the same Wristshot as the stars, so how hard a forward's shot is to stop also follows his overall ability */
                if (ca >= 100 && w >= 200) { int ex = abil_expect(ca); int r = 1000 + (ex * 1000 / w - 1000) * g_abil_pct / 100; if (r < 750) r = 750; if (r > 1300) r = 1300; diff = (int)((long long)diff * r / 1000); g_abil_n++; } }
            if (type != 412 && diff > 0) { int f2 = s2_finish(sh); if (f2 != 100) diff = (int)((long long)diff * f2 / 100); }   /* statlog.inc: defencemen by their attacking skill, forwards by ability */
            if (g_pp_scale != 100 && type != 412 && diff > 0) { int ss = PB(sh, 0x664) & 1; if (skaters_on(eng, ss) > skaters_on(eng, ss ^ 1)) { diff = diff * g_pp_scale / 100; g_pp_scaled++; } }   /* one league-wide lever for how hard shots are to stop: the goalie controls a shot with chance skill / (2 x difficulty) */
            if (type != 412 && diff > 0) { diff = s2_short(eng, sh, diff); diff = s2_night(eng, pl, diff); }   /* statlog.inc */ if (diff > 0) diff = grd_shot(eng, sh, diff);   /* grind.inc, playoffs only */
            if (g_diff_cap > 0 && type != 412 && diff > g_diff_cap) { diff = g_diff_cap + (diff - g_diff_cap) * g_diff_pct / 100; g_diff_capped++; }   /* the very best chances (high difficulty for the goalie) are trimmed: the engine lets good shooters bury 20%+ of their shots */
            if (g_star_apply && (g_star_fin > 0 || g_star_setup > 0 || g_star_setup2 > 0) && type != 412 && diff > 0) {
                /* The narrow ability lever (v0.59). The stock engine tops out at attribute 20 and caps its own playmaker bonus, so a 198 and a 182 produce alike.
                   For players above star_pivot (defence star_pivot_d) the shot gets harder to stop when HE would get the assist on it - found exactly as the engine
                   finds assists: walk the list of the last players to gain the puck (eng+0xAA4), skip opponents and the shooter; first hit = first assist, next = second.
                   star_finish_pct does the same for his own shot. Fitted on 26,000 logged shots: generational players are playmakers first. */
                int kf = g_star_fin > 0 ? star_ks(sh) : 0, k1 = 0, k2 = 0; void *a1 = 0, *a2 = 0; unsigned char sside = PB(sh, 0x664);
                for (int i = 0; i < 5; i++) { void* q = *(void**)(eng + 0xaa4 + 4 * i); if (!q || !readable(q, 0x670)) break; if (q == sh || PB(q, 0x664) != sside || (PB(q, 0x66a) & 1)) continue;
                    if (!a1) { a1 = q; k1 = star_ks(q); int d1 = star_kd(q); if (d1 > k1) k1 = d1; } else if (q != a1) { a2 = q; k2 = star_ks(q); int d2 = star_kd(q); if (d2 > k2) k2 = d2; break; } }
                int s1 = g_d_setup > 0 && a1 && pl_pos(a1) == 1 ? g_d_setup : g_star_setup, s2 = g_d_setup2 > 0 && a2 && pl_pos(a2) == 1 ? g_d_setup2 : g_star_setup2; int add = (kf * g_star_fin + k1 * s1 + k2 * s2) / 100;   /* per mille */ add = gs_add(eng, sh, a1, a2, add);
                if (add > 0) { if (add > 5000) add = 5000; diff += (int)((long long)diff * add / 1000); if (diff > 30000) diff = 30000; g_setup_g++; } }
            if (g_screen_pct > 0 && scr > 0 && dist > g_screen_far) { int cut = g_screen_pct * (scr > 2 ? 2 : scr); if (cut > 80) cut = 80; skill = skill * (100 - cut) / 100; g_screened++; } } }
    unsigned r = g_roll2_orig(pl, skill, diff);
    if (goalie && g_game_detailed && type >= 405 && type <= 414) { int b = dist <= 200 ? 0 : dist <= 330 ? 1 : dist <= 495 ? 2 : 3; g_groll_n[site][b]++; if (r & 12) g_groll_ok[site][b]++;
        rx_save(pl, eng, site, type, dist, scr, rx_k0, rx_d0, skill, diff, r);
        if (g_log && g_res && (g_groll_log < 3000 || (type == 412 && g_defl_log < 3000))) { if (type == 412) g_defl_log++; else g_groll_log++; fprintf(g_log, "GROLL site=%d skill=%d diff=%d res=%u type=%d dist=%d screens=%d\n", site, skill, diff, r & 0xff, type, dist, scr); } }
    return r; }
/* ---- the engine's basic skill roll (sub_B11F90): roll 0-999 against value (= skill x 2). Above value 995 nothing more can be gained, so any skill above
   an attribute of 20 is wasted. With roll_extend=1, values above 1000 keep the engine's own formula but the ceiling moves up with them, so ratings above
   the old cap (stretched stars, attributes up to 25) still count. Values up to 1000 go to the original untouched. ---- */
/* star factor: CA above the pivot makes a player's good skills count for more on every basic skill roll (attributes stop at 20, CA does not stop at
   the same place). Table keyed by the in-game player, filled when the engine builds him from his database record. Goalies are left out. */
#define STARN 16384
static void* g_star_pl[STARN]; static short g_star_k[STARN], g_star_d[STARN]; static int g_dramp_from = 164, g_dramp_to = 190, g_dramp_max = 0; static int g_star_pivot = 150, g_star_pivot_d = 0, g_star_base = 500; int g_star_max = 35; static unsigned g_star_rolls;
#define CAN 8192
static unsigned char* g_ca_pd[CAN]; static short g_ca_v[CAN], g_ca_pa[CAN]; static unsigned g_ca_logged;
static void ca_watch(unsigned char* pd) {   /* research for raising the ability limit: log every change of a player's current / potential ability between two of his games, to find what moves them and where the bounds are */
    unsigned h = ((unsigned)pd >> 3) & (CAN - 1); short ca = *(short*)(pd + 12), pa = *(short*)(pd + 14);
    if (g_ca_pd[h] == pd) { if ((g_ca_v[h] != ca || g_ca_pa[h] != pa) && g_log && g_res && g_ca_logged < 20000) { g_ca_logged++; fprintf(g_log, "CACHG pd=%p ca=%d->%d pa=%d->%d\n", (void*)pd, g_ca_v[h], ca, g_ca_pa[h], pa); } }
    g_ca_pd[h] = pd; g_ca_v[h] = ca; g_ca_pa[h] = pa; }
static void star_note(void* pl, unsigned* st) { if (!g_star_on || !readable(st, 0x84)) return; unsigned char* pd = (unsigned char*)st[9]; if (!readable(pd, 0x68)) return; ca_watch(pd);
    int ca = *(short*)(pd + 12), k = 0; int dd = pd[32] > pd[33] ? pd[32] : pd[33], ff = pd[34]; if (pd[35] > ff) ff = pd[35]; if (pd[36] > ff) ff = pd[36]; int pv = (dd > ff && g_star_pivot_d > 0) ? g_star_pivot_d : g_star_pivot;
    if (pd[31] >= 15) k = 0; else if (ca > pv && pv < 200) { int c = ca > 200 ? 200 : ca; k = g_star_max * 1000 * (c - pv) / (100 * (200 - pv)); k = gen_k(k, pd, dd > ff); }
    unsigned h = ((unsigned)pl >> 4) & (STARN - 1); int kd = 0; if (g_dramp_max > 0 && dd > ff && pd[31] < 15 && ca > g_dramp_from) { int c = ca > g_dramp_to ? g_dramp_to : ca; kd = g_dramp_max * 10 * (c - g_dramp_from) / (g_dramp_to - g_dramp_from); }
    g_star_pl[h] = pl; g_star_k[h] = (short)k; g_star_d[h] = (short)kd; }
static int star_kd(void* pl) { unsigned h = ((unsigned)pl >> 4) & (STARN - 1); return g_star_pl[h] == pl ? g_star_d[h] : 0; }
static int star_k(void* pl) { int rk = rx_star_k(pl); if (rk >= 0) return rk; unsigned h = ((unsigned)pl >> 4) & (STARN - 1); return g_star_pl[h] == pl ? g_star_k[h] : 0; }
/* pass target choice (sub_B32980 scores every teammate with sub_B3BD00 and passes to the best): players look for their best player more often.
   The receiver's star factor raises his score; nobody else changes. */
typedef unsigned (__thiscall *pscore_fn)(void* passer, void* mate, int a2); static pscore_fn g_pscore_orig; static int g_star_pass = 0; static unsigned g_pass_lift;
static void skv_ini(void) { if (!g_ini[0]) return; int x = GetPrivateProfileIntA("tune", "skill_spread_fwd_def_pct", -1, g_ini); g_skill_spread_fd = (x >= 0 && x <= 150) ? x : -1;
    g_skv_n = GetPrivateProfileIntA("research", "skill_variants", 1, g_ini); if (g_skv_n < 1 || g_skv_n > 4) g_skv_n = 1;
    for (int k = 0; k < 4; k++) { char sc[8]; snprintf(sc, sizeof sc, "var%d", k); g_skv_sp[k] = GetPrivateProfileIntA(sc, "skill_spread_pct", g_skill_spread, g_ini); g_skv_fd[k] = GetPrivateProfileIntA(sc, "skill_spread_fwd_def_pct", g_skill_spread_fd, g_ini);
        if (g_skv_sp[k] < 30 || g_skv_sp[k] > 150) g_skv_sp[k] = g_skill_spread;
        if (g_skv_fd[k] < 0 || g_skv_fd[k] > 150) g_skv_fd[k] = -1; } }
#include "staffrole_api.h"
#include "depts_api.h"
#include "farmstaff_api.h"
#include "agents_api.h"
#include "gmmind_api.h"
#include "rivalry_api.h"
#include "research.inc"
static int cs_refuses(void* offer);   /* careerstart.inc */
#include "retain.inc"
#include "clauses.inc"
#include "brain.inc"
#include "speed_draft.inc"
#include "draft.inc"
#include "gmsense.inc"
#include "fa.inc"
#include "finance.inc"
#include "newsfit.inc"   /* whole sentences in every message: before frenzy.inc */
#include "frenzy.inc"
#include "realclauses.inc"
#include "icons.inc"
#include "ui.inc"
#include "lineup.inc"
#include "roster.inc"
#include "roles.inc"
#include "roles_ui.inc"
#include "waivers.inc"

#include "advstats_api.h"
int adv_active(void); void adv_rating(unsigned char* eng);
#include "rating.inc"
#include "advstats.inc"
#include "advstats_ui.inc"
#include "advbox.inc"
#include "shotloc.inc"
#include "pest.inc"
#include "staff.inc"
#include "events_day.inc"
#include "careerstart.inc"
#include "profile.inc"
#include "stuck.inc"
#include "crashlog.inc"
#include "speed_wait.inc"
#include "speed_season.inc"
#include "speed_hot.inc"
#include "speed_days.inc"
#include "speed_needs.inc"
#include "speed_walk.inc"
#include "speed_index.inc"
#include "speed_eval.inc"
#include "speed_staff.inc"
#include "speed_parent.inc"
#include "speed_july.inc"
#include "speed_fixt.inc"
#include "speed_squad.inc"
#include "cfgnames.inc"
#include "speed_newgame.inc"
#include "speed_shirts.inc"
#include "speed_pass.inc"
#include "transdate.inc"   /* the transfer manager's date after a "run to date" */
#include "speed_parts.inc"
#include "speed_small.inc"
#include "speed_match.inc"
#include "speed_week.inc"
#include "filecache.inc"
#include "speed_files.inc"
#include "speed_inline.inc"
#include "camp.inc"
#include "fightstat.inc"
#include "systems.inc"
#include "matchup.inc"
#include "protect.inc"
#include "junior.inc"
#include "tables.inc"
#include "develop.inc"
#include "staffgrow.inc"   /* after staff.inc and develop.inc */
#include "office.inc"
#include "market.inc"
#include "rfaask.inc"   /* before lowball.inc, after contract_model.inc */
#include "lowball.inc"   /* after office.inc and market.inc */
#include "keepcore.inc"
#include "staffrole.inc"
#include "staffrole_ui.inc"
#include "coachmind_api.h"
#include "benchcalls_api.h"
#include "benchcalls.inc"
#include "relations.inc"
#include "styles.inc"
#include "scouts.inc"
#include "depts.inc"
#include "asstroom.inc"      /* a full list of assistants: who makes room */
#include "farmstaff.inc"   /* after depts.inc and staffrole_ui.inc */
#include "savestate.inc"
#include "agents.inc"
#include "offersheet.inc"
#include "draftrec.inc"
#include "staffadvice.inc"
#include "seasontop.inc"
#include "leadmin.inc"
#include "statlog.inc"
#include "leagues.inc"
#include "deadline.inc"
#include "juniortrades.inc"   /* after deadline.inc */
#include "events_api.inc"
#include "reinjury.inc"
#include "stories.inc"
#include "devpath.inc"
#include "minors.inc"
#include "newgen.inc"     /* before family.inc: it goes through ng_create */
#include "family.inc"
#include "playermind.inc"
#include "honest.inc"   /* after agents.inc and keepcore.inc */
#include "askmail.inc"   /* after honest.inc */
#include "genseason.inc"
#include "overpay.inc"
#include "worldpay.inc"
#include "fachoice.inc"
#include "stars.inc"
#include "money.inc"
#include "floorfix.inc"
#include "eurogo.inc"
#include "youngkeep.inc"
#include "firstdeal.inc"
#include "limit50.inc"
#include "farmfa.inc"   /* after worldpay.inc, firstdeal.inc and limit50.inc */
#include "lastdeal.inc"
#include "situations.inc"
#include "recap.inc"
#include "coachmind_api.h"
#include "coachmind.inc"
#include "friends.inc"
#include "usage.inc"
#include "preseason.inc"
#include "roots.inc"   /* after worldpay, fachoice, honest and preseason.inc (sep_offer) */
#include "engerr.inc"   /* after preseason.inc (sep_away) */
#include "benchboss.inc"
#include "injcause.inc"      /* how, by whom and when a man was hurt */
#include "injuryvol.inc"
#include "photos.inc"
#include "newslink.inc"   /* names in messages are links */
#include "faces.inc"
#include "editfix.inc"
#include "uiskin.inc"
#include "skinpak.inc"
/* our own pop-ups run their own loop: is the game's window being closed (WM_CLOSE writes command 0x402 into the present screen, 0xC62DCF)? 0xFA2C0F, which they asked before, is set by EVERY left
   click (WM_LBUTTONDOWN, 0xC630E7), so any click closed the player card, the event pages, the choice of statistics and the box before Continue. The click is ours here: the note of it is taken back */
static int win_closing(void) { *VA(0xFA2C0F) = 0; unsigned char* s = *(unsigned char**)VA(0xFDD934 + *(short*)VA(0xFEA26C) * 0x690); return s && readable(s, 0x391AC4) && *(short*)(s + 0x391AC2) == 0x402; }
#include "borderless.inc"
#include "quickclick.inc"
#include "playercard.inc"
#include "junior3.inc"   /* after photos.inc, events_api.inc, advstats_ui.inc; before uihead.inc, eventday.inc, deskmail.inc */
#include "uihead.inc"
#include "uibody.inc"
#include "uidialog.inc"
#include "livestats.inc"
#include "eventday.inc"
#include "view2d.inc"
#include "livegame.inc"
#include "mainmenu.inc"
#include "tips.inc"
#include "leavefix.inc"
#include "uiprofile.inc"
#include "uioffer.inc"
#include "uinews.inc"
#include "uicap.inc"
#include "qol.inc"
#include "waiverpage.inc"
#include "awards_math.inc"
#include "awards.inc"
#include "awards_lg.inc"
#include "months.inc"
#include "threestars.inc"   /* after awards_lg.inc and recap.inc */
#include "awards_ui.inc"
#include "history.inc"   /* after awards_ui.inc and recap.inc */
#include "glue.inc"   /* after history.inc, relations.inc and waivercut.inc */
#include "talks.inc"   /* after qol.inc and awards_ui.inc */
#include "farmstaff_ui.inc"   /* after qol.inc */
#include "fairplay.inc"   /* after talks.inc */
#include "fairdeal.inc"
#include "keepsalary.inc"
#include "nets.inc"
#include "deskmail.inc"
#include "staffbudget.inc"   /* after worldpay.inc, office.inc, uicap.inc: what the staff of a man on vacation may sign */
#include "uifinance.inc"
#include "uitables.inc"
#include "uicomp.inc"   /* after uitables.inc */
#include "uilines.inc"
#include "uidraft.inc"
#include "draftclub.inc"
#include "hof.inc"   /* after awards.inc, stories.inc and savestate.inc */
#define MD_PARTS
#define MPG_PARTS
#include "media.inc"   /* after history.inc (its coder), recap.inc (trades), stories.inc, camp.inc */
#include "mediadraft.inc"   /* after media.inc, draft.inc and draftrec.inc */
#include "mediapred.inc"   /* after history.inc (bracket) and awards.inc */
#include "mediamock.inc"
#include "media_parts.inc"
#include "captains.inc"   /* after hof.inc, playermind.inc and stories.inc */
static void fc_daily(void); void pf_day_tick(void) { fc_daily(); pf_day(); }
static unsigned __fastcall pscore_wrap(void* passer, void* edx_unused, void* mate, int a2) { (void)edx_unused; unsigned r = g_pscore_orig(passer, mate, a2);
    if (g_star_apply && g_star_pass > 0) { short v = (short)(r & 0xffff); int k = v > 0 ? star_k(mate) : 0; if (k > 0) { int nv = v + v * k / 1000 * g_star_pass / 100; if (nv > 30000) nv = 30000; r = (r & 0xffff0000u) | (unsigned)(nv & 0xffff); g_pass_lift++; } }
    return r; }
/* deflections: the engine's "deflection" shot (412) almost never scores - the tipped puck does not get to the net (151 goals from 343,000 a season).
   The engine's own tip-in (409) works (about 15% per attempt). With deflect_tip_pct, that share of deflections is played through the tip-in path,
   at the moment the player chooses it, so the whole shot (value, physics, commentary) is the engine's own tip. */
typedef char (__thiscall *stype_fn)(void* pl, int type); static stype_fn g_stype_orig; static int g_defl_tip = 0; static unsigned g_defl_tipped;
static char __fastcall stype_wrap(void* pl, void* edx_unused, int type) { (void)edx_unused;
    if (g_defl_tip > 0 && type == 412 && readable(pl, 0x800) && (int)rnd(100) < g_defl_tip) { *(int*)((char*)pl + 0x740) = 409; type = 409; g_defl_tipped++; }
    return g_stype_orig(pl, type); }

/* v0.89 match highlights: fights and big hits switch the match view on like goals do (engine add_highlight 0xAE8500; type 2 = shown in Key Only
   and Extended, type 1 = Extended only). Fights at the start (before the punches), big hits for ~3 s of live play. [highlights] fights / big_hits */
static int g_hl_fight = 1, g_hl_hit = 1; static unsigned g_hl_n;
static void mark_highlight(void* eng, int type, int extra_ms) { if (hq_live(eng)) { hq_want(eng, type, extra_ms, 0); return; }
    if (!eng || !readable(eng, 0x2A00) || *(int*)((char*)eng + 0x2998) < 0 || *((unsigned char*)eng + 0x2600)) return;
    int n = *(int*)((char*)eng + 0x2994); int* L = *(int**)((char*)eng + 0x2990); int now = *(int*)((char*)eng + 0x1730);
    if (n > 0 && L && readable(L + 3 * (n - 1), 12) && L[3 * (n - 1) + 1] >= now - 10000) { char t = (char)L[3 * (n - 1) + 2]; if ((t == 0 || t == 2 || t == 4) && !(type == 0 || type == 2 || type == 4)) type = 2; }
    typedef void (__fastcall *addhl_t)(void*, void*, int); ((addhl_t)((char*)g_exe_base + 0x6E8500))(eng, 0, type); g_hl_n++;
    n = *(int*)((char*)eng + 0x2994); L = *(int**)((char*)eng + 0x2990); if (extra_ms > 0 && n > 0 && L && readable(L + 3 * (n - 1), 12)) L[3 * (n - 1) + 1] = now + extra_ms; }
/* frustration: low-temperament players who keep getting scored on, or whose team is getting blown out, lose their heads - their in-game aggression
   climbs and their temperament drops, so the engine's own dirty-play, penalty and fight logic picks them more. High aggression makes it worse. */
#define FRN 4096
static void* g_fr_pl[FRN]; static short g_fr_v[FRN]; static int g_frust_pct = 0, g_frust_down = 4, g_frust_d5 = 3, g_frust_d15 = 4, g_frust_d3 = 5; static unsigned g_frust_n;
#include "fightstory.inc"
#include "dirty.inc"
#include "benchslot.inc"
#include "grind.inc"
#include "mishaps.inc"   /* after dirty.inc, before replay.inc */
#include "toughdress.inc"   /* fighters and hard men dress when a hard night is expected */
#include "tonefight.inc"    /* Send a Message */
#include "minutes.inc"      /* minutes targets */
#include "intl.inc"
#include "intl18.inc"
#include "intlwc.inc"
#include "xmasbreak.inc"   /* after eventday.inc */
#include "intlev.inc"
#include "u18team.inc"
#include "intldiv.inc"
#include "intlhub.inc"   /* after intlwc.inc and qol.inc */
#include "natstyle.inc"   /* after styles, systems and the intl files */
#include "natteam.inc"
#include "natstaff.inc"   /* after staff.inc, junior.inc, friends.inc and the intl files */
#include "gap.inc"   /* after systems, natstyle, advstats */
#include "odds.inc"   /* after intlhub.inc, awards.inc and history.inc; read by others through odds_api.h */
#include "draftmen.inc"
#include "draftage.inc"   /* who is too old for the draft, after draftmen.inc */
#include "contractend.inc"   /* after odds.inc: reads its calendar */
#include "juniorkeep.inc"   /* after junior.inc, contractend.inc */
#include "postage.inc"
#include "gmnews.inc"
#include "campinv.inc"
#include "tradeview.inc"
#include "tradepage.inc"   /* after tradeview.inc, retain.inc, deskmail.inc */
#include "reset.inc"
#include "census.inc"
#include "odds_ui.inc"
#include "trophies.inc"   /* after intlhub.inc; reads history_api.h when it is there */
#include "intlstats.inc"   /* after trophies.inc, statlog.inc, photos.inc */
#include "broadcast.inc"   /* the show player; after trophies.inc */
#include "showdata.inc"   /* after broadcast.inc and draftrec.inc */
#include "showlot.inc"   /* the draft lottery and its show */
#include "showtext.inc"
#include "showprev.inc"   /* the draft preview */
#include "showlive.inc"   /* the first picks, live */
#include "draftclock.inc"   /* the clock on the draft page; after eventday.inc, qol.inc and draftrec.inc */
#include "awardshow.inc"   /* after broadcast.inc, trophies.inc, history.inc and hof.inc */
#include "media_ui.inc"   /* after media.inc, intlhub.inc and trophies.inc */
#include "tradetree.inc"   /* after trophies.inc and history.inc; note of a trade: H_TRADEDONE */
#include "drafthist.inc"   /* after history.inc, stories.inc, tradetree.inc */
#include "askpaid.inc"
#include "farmsend.inc"
#include "outdoor.inc"   /* outdoor games and games overseas: after intlhub.inc, stories.inc and trophies.inc */
#include "outdoor_ui.inc"
#include "allstar.inc"   /* the All-Star weekend: after outdoor.inc */
#include "allstar_ui.inc"
#include "clubrec.inc"   /* club records: the real book of the NHL and AHL clubs */
#include "realform.inc"  /* after newgen.inc and qol.inc: the form of 2026-27, new careers only */
#include "dbstaff.inc"  /* after realform.inc: real coaches, new careers only */
#include "leaguerec.inc"   /* after clubrec.inc and history.inc: the records of a league */
#include "rivalry.inc"   /* after history.inc, clubrec.inc and stories.inc */
#include "hotgame.inc"   /* after rivalry.inc */
#include "review.inc"
#include "tacboard.inc"
#include "tactext.inc"
#include "tactics.inc"   /* even-strength systems, after systems.inc */
#include "tactics2.inc"
#include "tactics_live.inc"   /* what both teams play, in the view of the match */
#include "human.inc"
#include "specialteams.inc"
#include "units3.inc"   /* third units, 4 on 4, 3 on 3, quick games */
#include "specialteams2.inc"
#include "cupday.inc"   /* the Cup celebration: after awardshow.inc, captains.inc, friends.inc and review.inc */
#include "cupday_ui.inc"
#include "afterhockey.inc"   /* life after hockey: after talks.inc, farmstaff_ui.inc, reinjury.inc, roots.inc, family.inc */
#include "afterhockey_ui.inc"
#include "existinggm.inc"   /* start as a GM of one's own making or as one who is there: after everything whose books it moves */
#include "milestones.inc"   /* after hof.inc, stories.inc and clubrec.inc */
#include "msui.inc"   /* after trophies.inc */
#include "rvpage.inc"   /* after trophies.inc and intlhub.inc */
#include "aftergame.inc"
#include "rivalry_ui.inc"
#include "staffpage.inc"     /* coaching staff on one page, coaches by job */
#include "review_ui.inc"
#include "scouting2.inc"   /* after rvpage.inc, history.inc and awards_ui.inc */
#include "scouting2_ui.inc"
#include "reput.inc"   /* names of staff, players, clubs and leagues; before options.inc */
#include "psguard.inc"
#include "options.inc"   /* the settings window: after everything whose switches it holds */
#define TACTICS_UI 1
void tactics_open(void);
#include "tactics_ui.inc"   /* the page "Tactics", before "Special Teams" */
#include "specialteams_ui.inc"
#include "dress.inc"   /* who is dressed: after qol.inc, before linespage.inc */
#include "linespage.inc"   /* the page "Set Lines" */
#include "viewswitch.inc"   /* "Classic View" and "Modern View", after linespage.inc */
#include "replay.inc"   /* after the last variable of a match */
#include "live_edit.inc"   /* after everything it reads and changes */
#include "headline.inc"   /* after stories.inc */
#include "playui.inc"   /* chosen team, extensions and interest in the lists: after playercard.inc, qol.inc, staffadvice.inc */
#include "payoffer.inc"   /* after playui.inc, agents.inc, honest.inc, linespage.inc */
#include "staff2.inc"   /* after staffrole.inc, payoffer.inc */
#include "wire.inc"   /* after waivers.inc and stories.inc */
#include "goodmen.inc"   /* after feeder.inc, waivercut.inc, draftrec.inc */
#include "juniortalk.inc"   /* after juniorkeep.inc, talks.inc, goodmen.inc */
#include "eurodeal.inc"
#include "eurorenew.inc"   /* after worldpay.inc, staffbudget.inc, lastdeal.inc, eurodeal.inc; before awayhelp.inc */
#include "euromoney.inc"
#include "talkprice.inc"   /* after payoffer.inc, playui.inc, staffbudget.inc, gmnews.inc: a person's club outside the NHL */
#include "boardgoal.inc"   /* what the board asks: after staff.inc, staffrole.inc, cupday.inc, captains.inc and speed_week.inc */
#include "scoutweek.inc"
#include "tank.inc"
#include "gamewords.inc"
#include "handtest3.inc"   /* after newsfit.inc, preseason.inc */
#include "ohlfix.inc"   /* after junior.inc, feeder.inc, preseason.inc */
#include "officemail.inc"   /* after gmnews.inc, askmail.inc, draftclock.inc */
#include "handtest4.inc"   /* after deskmail.inc, deadline.inc, payoffer.inc, uidialog.inc */
#include "handtest2.inc"   /* after boardgoal.inc, payoffer.inc, deadline.inc, draft.inc */
#include "tradefeel.inc"
#include "rfatrade.inc"
#include "hurtval.inc"
#include "startrade.inc"
#include "wheretogo.inc"   /* after startrade.inc, rivalry.inc, stars.inc */
#include "rental.inc"
#include "youngprice.inc"   /* after rental.inc, hurtval.inc, nets.inc, fairdeal.inc */
#include "awayhelp.inc"   /* after payoffer.inc, talks.inc, startrade.inc: vacation, dates to choose and what happened */
#include "sitout.inc"   /* after awayhelp.inc, officemail.inc */
#include "qol5.inc"   /* after sitout.inc, broadcast.inc, askmail.inc, talkprice.inc */
#include "rosterkeep.inc"   /* after awayhelp.inc, uicap.inc, roster.inc */
#include "bodygrow.inc"   /* after rosterkeep.inc, captains.inc, tank.inc */
#include "juniorcut.inc"   /* after rosterkeep.inc, goodmen.inc */
#include "staffneed.inc"   /* after awayhelp.inc, nets.inc, youngkeep.inc, deskmail.inc */
#include "staffend.inc"   /* after awayhelp.inc, farmstaff.inc, talks.inc, payoffer.inc, limit50.inc: staff contracts that end */
#include "qol10.inc"   /* after intl18.inc: arenas of the lower divisions, why Continue is grey */
#include "capcrunch.inc"   /* after deskmail.inc, fairdeal.inc, retain.inc */
static void fr_reset(void* pl) { unsigned h = ((unsigned)pl >> 4) & (FRN - 1); g_fr_pl[h] = pl; g_fr_v[h] = 0; }
static int fr_add(void* pl, int d) { unsigned h = ((unsigned)pl >> 4) & (FRN - 1); if (g_fr_pl[h] != pl) { g_fr_pl[h] = pl; g_fr_v[h] = 0; } g_fr_v[h] = (short)(g_fr_v[h] + d); return g_fr_v[h]; }
typedef char (__thiscall *roll1_fn)(void* pl, int value); static roll1_fn g_roll1_orig; static int g_roll_ext = 0; static unsigned g_roll_hi;
static int g_star_rolls_on = 1, g_star_fin = 0; static unsigned g_fin_n;
static char roll1_core(void* pl, int value) { short v = (short)value;
    if (g_star_apply && g_star_rolls_on && v > g_star_base) { int k = star_k(pl); if (k > 0) { int nv = v + (v - g_star_base) * k / 1000; if (nv > 1600) nv = 1600; v = (short)nv; value = nv; g_star_rolls++; } }
    if (!g_roll_apply || v <= 1000 || !readable(pl, 0x800)) return g_roll1_orig(pl, value);
    unsigned char* e = *(unsigned char**)((char*)pl + 0x24); if (!readable(e, 0x2600)) return g_roll1_orig(pl, value);
    if (!e[0x2600]) { unsigned char st = e[0x1745]; if (st == 3 || st == 4 || st == 2 || st == 6 || st == 0x11 || st == 19 || st == 18 || st == 1 || st == 14 || st == 0) return 4; }
    int crit = v / 20, cap = v / 20 + 950 + (v - 1000); if (crit < 5) crit = 5;
    if (*(short*)((char*)pl + 0x6ec) < 5000) { cap -= cap / 10; crit -= crit / 10; v -= v / 10; }
    g_roll_hi++; int r = (int)rnd(1000);
    if (r >= cap) return 1; if (r <= crit) return 8; if (r <= v) return 4; return 2; }
#include "matchask.inc"   /* sim speed: small questions of a full game: [speed] match_ask, match_roll, match_space, match_puck */
#include "speed_way.inc"   /* sim speed: the way of a skater and gliding in C: [speed] match_way, match_glide */
/* research: every basic skill roll of a fully simulated game passes here. Ice time is counted off the game clock, the accuracy roll of a shot being
   released is picked up, and the roll is filed by call site and by the roller's ability tier. Players not in this game's list go straight through. */
static char __fastcall roll1_wrap(void* pl, void* edx_unused, int value) { (void)edx_unused;
    if (!g_rx_active) return roll1_core(pl, value);
    { unsigned char* e = *(unsigned char**)((char*)pl + 0x24); if (g_mq_notes && !g_res && pl != g_sx_pl && e == g_rx_eng && ((unsigned)e[0x1735] | ((unsigned)e[0x1736] << 8) | ((unsigned)e[0x1739] << 16)) == g_rx_ck) return ma_roll_q(pl, value); }   /* the clock has not moved and nothing is written down: whoever he is, only the roll is left */
    int ri = rs_find(pl); if (ri < 0) return roll1_core(pl, value);
    unsigned char* e = *(unsigned char**)((char*)pl + 0x24); if (e != g_rx_eng) return roll1_core(pl, value);
    { unsigned ck = (unsigned)e[0x1735] | ((unsigned)e[0x1736] << 8) | ((unsigned)e[0x1739] << 16); if (ck != g_rx_ck) rx_tick(e, ck); }
    char r = roll1_core(pl, value);
    if (pl == g_sx_pl) { g_sx_res = r; g_sx_pl = 0; }
    if (!g_mq_notes || g_res) rst_note(__builtin_return_address(0), g_rs[ri].tier, (short)value, r);
    return r; }
static unsigned __fastcall roll2_wrap_a(void* pl, void* edx_unused, int skill, int diff) { return roll2_wrap(pl, edx_unused, skill, diff, 0); }
static unsigned __fastcall roll2_wrap_b(void* pl, void* edx_unused, int skill, int diff) { return roll2_wrap(pl, edx_unused, skill, diff, 1); }

static void dump_pointees(const char* tag, const unsigned* p, unsigned words, unsigned n) {
    for (unsigned i = 0; i < words; i++) { const void* q = (const void*)p[i]; if (readable(q, n)) dump(tag, q, n); }
}

static unsigned long long g_obs_cyc[16]; static unsigned g_obs_cnt[16];
__attribute__((force_align_arg_pointer)) static void __cdecl observer(int id, unsigned* ctx) {
    unsigned long long obs_t0 = __rdtsc();
    unsigned ecx = ctx[7]; unsigned* a = ctx + 10; // a[0] = first stack arg
    EnterCriticalSection(&g_cs);
    if (g_acc_pl) { if (readable(g_acc_pl, 0x800)) *(unsigned short*)((char*)g_acc_pl + 0x710) = g_acc_orig; g_acc_pl = 0; }
    ff_restore();
    if (g_cool_pl) { if (readable(g_cool_pl, 0x800)) *(unsigned short*)((char*)g_cool_pl + 0x714) = g_cool_orig; g_cool_pl = 0; }
    if (g_offf_pl) { if (readable(g_offf_pl, 0x800) && *(short*)((char*)g_offf_pl + 0x6fe) == g_offf_set) *(short*)((char*)g_offf_pl + 0x6fe) = g_offf_orig; g_offf_pl = 0; }
    if (g_ret_pl) { if (readable(g_ret_pl, 0x800) && *(unsigned short*)((char*)g_ret_pl + 0x716) == g_ret_set) *(unsigned short*)((char*)g_ret_pl + 0x716) = g_ret_orig; g_ret_pl = 0; }
    switch (id) {
    case H_ADD_EVENT: {
        if (g_fl_busy) break;   /* a line of fightstory.inc: nothing that happened in the match */
        int ev = (int)a[0]; const unsigned fl_ask[4] = { a[2], a[3], a[4], a[5] };
        if (g_game_detailed) s2_credit((unsigned char*)a[1]);
        if (g_rx_active) rx_event(ev, a);
        if (!g_game_detailed && !g_rx_active && (ev == 8164 || ev == 8157 || ev == 8158 || ev == 8159)) qg_goal((unsigned char*)a[1], ev, a);   /* a goal in a quick-simulated game */
        if (ev == 8343 && !g_game_detailed && !g_rx_active) qg_game_end((unsigned char*)a[1]);
        if (ev == 8164 && g_log && g_res && g_touch_orig && (void*)a[1] == g_touch_eng && g_game_detailed) { char buf[160]; int n = 0; unsigned sc = ((int)a[3] & 1) * 64 + ((int)a[2] & 63);   /* research: the puck's path before a goal, to see why second assists are short */
            for (unsigned i = 0; i < g_touch_n && n < 150; i++) { char pos = '?'; if (i < 6) { void* q = player_at((void*)a[1], g_touch_seq[i] >> 6, g_touch_seq[i] & 63); unsigned* st = q ? staff_of(q) : 0; if (readable(st, 0x84)) { unsigned char* pd = (unsigned char*)st[9]; if (readable(pd, 0x68)) { int d = pd[32] > pd[33] ? pd[32] : pd[33], f = pd[34]; if (pd[35] > f) f = pd[35]; if (pd[36] > f) f = pd[36]; pos = pd[31] >= 15 ? 'g' : d > f ? 'd' : 'f'; } } } 
                n += sprintf(buf + n, "%c%c%u ", (g_touch_seq[i] >> 6) == (sc >> 6) ? 't' : 'o', pos, g_touch_seq[i] & 63); }
            fprintf(g_log, "GOALPATH scorer=%u a1=%d a2=%d seq=%s\n", sc & 63, (int)a[4] & 0xff, (int)a[6] & 0xff, buf); }
        if ((ev == 8109 || ev == 8159) && g_game_detailed && readable((void*)a[1], 0x2600)) { unsigned char* e = (unsigned char*)a[1]; if (ev == 8159) g_en_goals++; else g_pulls++;
            if (g_log && ev == 8109) { int sd = (int)a[3] & 1; unsigned char* t0 = *(unsigned char**)(e + 0x24f8 + 4 * sd); unsigned char* t1 = *(unsigned char**)(e + 0x24f8 + 4 * (sd ^ 1)); int my = readable(t0, 0x4c200) ? (signed char)t0[0x4c154] : -99, op = readable(t1, 0x4c200) ? (signed char)t1[0x4c154] : -99;
                fprintf(g_log, "PULL comp=%d per=%d min=%d sec=%d down=%d po=%d\n", g_cur_comp, e[0x1739], e[0x1735], e[0x1736], op - my, e[0x17b2] >= 10 || !(e[0x17b8] & 0x40)); } }
        if (ev == 8164 && g_frust_pct > 0 && g_game_detailed && readable((void*)a[1], 0x2600)) { unsigned char* e = (unsigned char*)a[1]; int sd = (int)a[3] & 1, cs = sd ^ 1;
            unsigned char* t0 = *(unsigned char**)(e + 0x24f8 + 4 * sd); unsigned char* t1 = *(unsigned char**)(e + 0x24f8 + 4 * cs);
            int dn = (readable(t0, 0x4c200) && readable(t1, 0x4c200)) ? (signed char)t0[0x4c154] - (signed char)t1[0x4c154] + 1 : 0;   /* +1: the engine adds this goal to the score after the event */   /* how far the conceding team is now behind */
            { static unsigned dbg; if (g_log && g_res && dbg < 150 && readable(t0, 0x4c200) && readable(t1, 0x4c200)) { dbg++; fprintf(g_log, "GOALDN scorer=%d conceder=%d\n", (signed char)t0[0x4c154], (signed char)t1[0x4c154]); } }   /* check: is the score already counted when the goal event arrives? */
            for (int i = 0; i < 6; i++) { void* c = *(void**)(e + 0x24c8 + 0x18 * cs + 4 * i); if (!readable(c, 0x800) || (PB(c, 0x66a) & 1)) continue;
                int tmp = PS(c, 0x714), ag = PS(c, 0x710), dirt = PS(c, 0x706), spo = PS(c, 0x71a);   /* in-match Temperament, Aggression, Dirtiness, Sportsmanship: 25 per attribute point, 500 = 20 */
                int td = tmp < 300 ? (300 - tmp) / 3 : 0, sd2 = spo < 250 ? (250 - spo) * 2 / 5 : 0, ae = ag > 250 ? (ag - 250) * 2 / 5 : 0, de = dirt > 250 ? (dirt - 250) * 2 / 5 : 0;
                int prone = td * 2 + sd2 + ae + de;   /* sliding scale 0-500: only Temperament under 12 can lose it, and it counts double; poor sportsmanship, aggression and dirtiness add to it */
                int fr = fr_add(c, 1);   /* goals against he has been on the ice for tonight */
                if (td == 0 || prone < 80) continue;   /* a level-headed player does not lose it, whatever the score */
                int per = e[0x1739], mn = e[0x1735], need = per < 3 ? 99 : mn >= 15 ? g_frust_d5 : mn >= 5 ? g_frust_d15 : g_frust_d3;   /* third period on: down 5+ any time, 4+ in the last 15 minutes, 3+ in the last 5 */
                if (dn < need) continue;
                { int sit = 1 + (dn - need) + (fr >= 3) + (fr >= 5); if (sit > 4) sit = 4;   /* how bad it is: further behind than the trigger, and a bad night of his own */
                    int add = prone * sit * g_frust_pct / 800; if (add < 5) continue;
                    int na = ag + add, nt = tmp - add / 2, nd = dirt + add * (dirt + (500 - spo)) / 1000, ns = spo - add / 2;   /* angrier and shorter-fused; how dirty he gets depends on how dirty and unsporting he already is */
                    if (na > 500) na = 500; if (nt < 25) nt = 25; if (nd > 500) nd = 500; if (ns < 25) ns = 25;
                    *(short*)((char*)c + 0x710) = (short)na; *(short*)((char*)c + 0x714) = (short)nt; *(short*)((char*)c + 0x706) = (short)nd; *(short*)((char*)c + 0x71a) = (short)ns; g_frust_n++;
                    if (g_log) fprintf(g_log, "FRUST id=%d per=%d min=%d down=%d onfor=%d prone=%d aggr=%d->%d temper=%d->%d dirt=%d->%d sport=%d->%d\n", person_id(c), per, mn, dn, fr, prone, ag, na, tmp, nt, dirt, nd, spo, ns); } } }
        if (ev == 8164 && g_log && g_res && g_game_detailed && readable((void*)a[1], 0x2600)) { int sd = (int)a[3] & 1; int ix[3] = { (int)a[2] & 0xff, (int)a[4] & 0xff, (int)a[6] & 0xff }; char buf[96]; int n = 0;   /* who scored and who assisted, with their CA, so points can be checked against the database's ability tiers */
            for (int k = 0; k < 3; k++) { void* q = ix[k] < 64 ? player_at((void*)a[1], sd, ix[k]) : 0; int ca = q ? pl_ca(q, 0) : 0, pid = q ? person_id(q) : -1, ps = q ? pl_pos(q) : -1; n += sprintf(buf + n, " %d:%d:%d", pid, ca, ps); }
            fprintf(g_log, "PTS comp=%d%s\n", g_cur_comp, buf);
            { static int skl_n; void* q = ix[0] < 64 ? player_at((void*)a[1], sd, ix[0]) : 0; if (q && skl_n < 400 && readable((char*)q + 0x6f0, 0x140)) { skl_n++; fprintf(g_log, "SKL id=%d ca=%d pos=%d", person_id(q), pl_ca(q, 0), pl_pos(q)); for (int o = 0x6f0; o < 0x830; o += 2) fprintf(g_log, " %d", *(short*)((char*)q + o)); fputc('\n', g_log); } } }
        if (ev == 8164 && g_log && g_game_detailed && g_ss_last && g_ss_dist >= 0 && (void*)a[1] == g_touch_eng) { void* sc = player_at((void*)a[1], (int)a[3] & 1, (int)a[2] & 63); int pos = pl_pos(sc);
            if (pos == 0 || pos == 1) { if (sc == g_ss_last) { g_ss_goals[pos][dist_bucket(g_ss_dist)]++; if (g_ss_type_last >= 400 && g_ss_type_last < 416) g_ss_gtype[pos][g_ss_type_last - 400]++; } else g_ss_tip[pos]++; }
            if (g_res) fprintf(g_log, "GOALSHOT pos=%d dist=%d type=%d own=%d shooterpos=%d\n", pos, g_ss_dist, g_ss_type_last, sc == g_ss_last, g_ss_pos); }
        if (g_vo_pending >= 0 && g_game_detailed) { int o = -1;
            if (ev == 8164 || ev == 8157 || ev == 8158) o = 0; else if (ev >= 8176 && ev <= 8193) o = 1; else if ((ev >= 8147 && ev <= 8156) || ev == 8047 || ev == 8166) o = 2;
            else if (ev >= 8139 && ev <= 8146) o = 3;   /* another shot came first: no outcome recorded */
            if (o >= 0) { if (o < 3) g_vo[g_vo_pending][g_vo_bucket][o]++; g_vo_pending = -1; } }
        if (g_raw_pend && g_game_detailed) { int o = -1;
            if (ev == 8164 || ev == 8157 || ev == 8158) o = 0; else if (ev >= 8176 && ev <= 8193) o = 1; else if (ev >= 8147 && ev <= 8156) o = 2; else if (ev == 8047) o = 3; else if (ev == 8166) o = 4; else if (ev >= 8139 && ev <= 8146) o = 9;
            if (o >= 0) { if (o < 9 && g_log) { fprintf(g_log, "SHOTRAW t=%d pos=%d x=%d y=%d gx=%d head=%d dir=%d err=%d spd=%d out=%d\n", g_raw_t, g_raw_pos, g_raw_x, g_raw_y, g_raw_gx, g_raw_h, g_raw_d, g_raw_e, g_raw_spd, o); g_raw_n++; } g_raw_pend = 0; } }
        if (ev == 8164 || ev == 8430) g_touch_n = 0;
        if (ev == 8401 && g_jump_pl) { if (g_game_events - g_jump_at < 8) { a[0] = 8400; ev = 8400; } else g_jump_pl = g_jump_tg = 0; }   /* the engine's own "jumps him" line instead of "drop the gloves" */
        if (g_log && g_log_events)
            fprintf(g_log, "EV %d eng=%08x %d %d %d %d %d %d %d\n", ev - 8000, a[1], (int)a[2], (int)a[3], (int)a[4], (int)a[5], (int)a[6], (int)a[7], (int)a[8]);
        ++g_count; ++g_game_events;
        void* eng = (void*)a[1];
        if (ev == 8385 || ev == 8115 || ev == 8120) { rc_flush(); g_game_detailed = 1; boost_apply(eng); if (g_rx_on && (!g_rx_active || (unsigned char*)eng != g_rx_eng || (g_games != g_rx_gidx && !rp_active()))) rx_begin((unsigned char*)eng); }
        if (ev == 8115 && g_log && g_res && readable(eng, 0x2600)) { static unsigned hdr_n; short* comp = *(short**)((char*)eng + 0x17bc);   /* research: which engine / competition bytes mark playoff games */
            if (hdr_n < 6000 && readable(comp, 0x80) && comp[0] == 0) { hdr_n++; unsigned char* e = (unsigned char*)eng; fprintf(g_log, "ENGHDR d=%d y=%d e1730=", *(unsigned short*)(e + 0x17d0), *(unsigned short*)(e + 0x17d2));
                for (int o = 0x1730; o < 0x1830; o++) fprintf(g_log, "%02x", e[o]); fprintf(g_log, " comp="); for (int o = 0; o < 0x80; o++) fprintf(g_log, "%02x", ((unsigned char*)comp)[o]); fputc('\n', g_log); } }
        if (ev == 8115 && g_heat_on && readable(eng, 0x2600)) {   /* opening faceoff: bad blood between these two clubs warms the engine's own anger value */
            void* p0 = *(void**)((char*)eng + 0x24c8 + 4); void* p1 = *(void**)((char*)eng + 0x24e0 + 4); int c0 = club_id(p0), c1 = club_id(p1), day = game_day(eng);
            mem_switch_save();
            if (c0 >= 0 && c1 >= 0 && day) { mem_rollback(day); mem_advance(&g_mem, day); short* fx0 = *(short**)((char*)eng + 0x17bc); float h = mem_team_heat(&g_mem, c0, c1) + (float)rv_seed(c0, c1, readable(fx0, 2) ? *fx0 : -1); hg_begin(eng); int seed = (int)(h / 7.0f); if (seed < 0) seed = 0; seed += hg_opening(eng); if (seed > 14) seed = 14;
                if (seed > 0) { anger_add(eng, 0, seed); anger_add(eng, 1, seed); g_heat_seed++; }
                if (g_log) fprintf(g_log, "HEAT start clubs=%d,%d day=%d teamheat=%.1f hot=%d seed=%d records=%d save=%s\n", c0, c1, day, h, hg_of(eng)->hot, seed, g_mem.n, g_save_tag); } }
        if (ev == 8115 && g_log && g_res && readable(eng, 0x2600)) {   /* opening faceoff: log identity candidates for the memory keys */
            for (int t = 0; t < 2; t++) { unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * t); if (!readable(rec, 32)) continue;
                unsigned* cl = *(unsigned**)(rec + 28); fprintf(g_log, "TEAMID t=%d club=%08x", t, (unsigned)cl);
                if (readable(cl, 64)) for (int i = 0; i < 12; i++) fprintf(g_log, " %08x", cl[i]);
                fputc('\n', g_log); }
            if (g_scan_n < 4) { g_scan_n++;    /* research: look for (day-of-year, year) pairs = the fixture / current date */
                unsigned char* e8 = (unsigned char*)eng; fprintf(g_log, "DATESCAN eng");
                for (int o = 0; o + 4 <= 0x2600; o += 2) { unsigned short d = *(unsigned short*)(e8 + o), y = *(unsigned short*)(e8 + o + 2); if (y >= 2020 && y <= 2100 && d < 367) fprintf(g_log, " +%x=%u/%u", o, d, y); if (d >= 2020 && d <= 2100 && y < 367) fprintf(g_log, " +%x=y%u/d%u", o, d, y); }
                fputc('\n', g_log);
                unsigned* st0 = (unsigned*)g_cur_roster[0]; if (g_cur_n && readable(st0, 0x84)) { unsigned* cl = (unsigned*)st0[13]; if (readable(cl, 0x80)) { fprintf(g_log, "CLUBREC %08x", (unsigned)cl); for (int i = 0; i < 32; i++) fprintf(g_log, " %08x", cl[i]); fputc('\n', g_log); } } }
            for (int i = 0; i < g_cur_n && i < 160; i += 13) { unsigned* st = (unsigned*)g_cur_roster[i]; if (!readable(st, 0x84)) continue;
                fprintf(g_log, "STAFFID i=%d st=%08x id=%u", i, (unsigned)st, st[2]); for (int k = 7; k < 20; k++) fprintf(g_log, " %08x", st[k]); fputc('\n', g_log); }
        }
        if (g_wide_sh && g_wide_eng == eng) { int e = ev - 8000;
            if ((e >= 47 && e <= 49) || e == 155 || e == 156 || (e >= 157 && e <= 166) || (e >= 175 && e <= 193) || (e >= 361 && e <= 382)) g_wide_sh = 0;      /* it found a body, the post, the goalie or the net after all */
            else if (!((e >= 136 && e <= 146) || e == 441 || e == 442)) { void* sh = g_wide_sh; g_wide_sh = 0;
                if (g_game_events - g_wide_at < 12 && readable(sh, 0x800)) { unsigned r = rnd(100); g_wide_shown++; fire_event(eng, r < 60 ? 8150 : r < 85 ? 8153 : 8147, sh, 0); } } }
        { evrec* r = &g_ring[g_ring_n++ & 255]; r->ev = (unsigned short)(ev - 8000); r->i1 = (unsigned char)a[2]; r->t1 = (unsigned char)a[3]; r->i2 = (unsigned char)a[4]; r->t2 = (unsigned char)a[5]; r->at = g_game_events; }
        if ((ev == 8098 || ev == 8099) && g_game_detailed && readable(eng, 0x2600)) { int vi = a[2] & 255, vt = a[3] & 255, cs = 0, bt = 9, bi = 0, ft = 0; for (unsigned k = 1; k <= 220 && k <= g_ring_n && !cs && !ft; k++) { evrec* r = &g_ring[(g_ring_n - k) & 255]; if (g_game_events - r->at > 220) break; if (r->ev >= 400 && r->ev <= 410 && ((r->i1 == vi && r->t1 == vt) || (r->i2 == vi && r->t2 == vt))) { ft = 1; int me1 = r->i1 == vi && r->t1 == vt; bt = me1 ? r->t2 : r->t1; bi = me1 ? r->i2 : r->i1; } else if ((r->ev == 47 || r->ev == 48 || r->ev == 49) && r->i1 == vi && r->t1 == vt) cs = 1; else if ((r->ev == 43 || r->ev == 44) && r->i2 == vi && r->t2 == vt) cs = 2, bt = r->t1, bi = r->i1; } ic_match((unsigned char*)eng, vt, vi, cs, bt, bi, ft); }
        if (g_injctx_on && (ev == 8098 || ev == 8099) && g_ovr_variant < 0 && g_game_detailed) {   /* a player is hurt: say why, from what really happened to him in the last couple of shifts */
            unsigned char vi = (unsigned char)a[2], vt = (unsigned char)a[3]; int cause = 0;     /* 1 blocked a shot, 2 took a hit */
            for (unsigned k = 2; k <= 220 && k <= g_ring_n && !cause; k++) { evrec* r = &g_ring[(g_ring_n - k) & 255];
                if (g_game_events - r->at > 220) break;
                if ((r->ev == 47 || r->ev == 48 || r->ev == 49) && r->i1 == vi && r->t1 == vt) cause = 1;
                else if ((r->ev == 43 || r->ev == 44) && r->i2 == vi && r->t2 == vt) cause = 2; }
            { void bc_hurt_note(void*, int, int, int); bc_hurt_note(eng, vt, vi, cause); }
            const char* nm = ev == 8098 ? (cause == 1 ? "MOD_INJ_ROOM_BLOCK" : cause == 2 ? "MOD_INJ_ROOM_HIT" : "MOD_INJ_ROOM_NOCONTACT") : (cause == 1 ? "MOD_INJ_ON_BLOCK" : cause == 2 ? "MOD_INJ_ON_HIT" : "MOD_INJ_ON_NOCONTACT");
            const pool_t* q = pool_find(nm);
            if (pool_ready(q) && (cause || say_rnd(100) < 60)) { g_ovr_id = ev; g_ovr_variant = q->first + (int)say_rnd(q->count); g_ovr_engine_owned = 1; g_injctx++; if (g_log) fprintf(g_log, "INJCTX ev=%d cause=%d\n", ev - 8000, cause); } }
        if (g_chirps_on && ev == 8385 && g_game_detailed && readable(eng, 0x2600)) hg_lines(eng);
        if (g_chirps_on && g_heat_on && ev == 8385 && g_game_detailed && readable(eng, 0x2600)) {   /* stoppage: a pest may have something to say (Agitation rating, hotter games = more talk) */
            int t = (int)rnd(2); void* c = *(void**)((char*)eng + 0x24c8 + 0x18 * t + 4 * (1 + (int)rnd(5)));
            signed char* rec = *(signed char**)((char*)eng + 0x24f8 + 4 * t);
            if (readable(c, 0x800) && readable(rec, 32) && !(PB(c, 0x66a) & 1)) { int agit = PS(c, 0x712), ang = rec[13] > 0 ? rec[13] : 0;
                if (rnd(100000) < (unsigned)(agit * (12 + 4 * ang) / 5 * (1 + hg_of(eng)->hot / 60.0f))) { void* best = 0; float bh = -1; int my = club_id(c);
                    for (int i = 1; i < 6; i++) { void* o = *(void**)((char*)eng + 0x24c8 + 0x18 * (t ? 0 : 1) + 4 * i); if (!readable(o, 0x800)) continue; float h = mem_pair_heat(&g_mem, person_id(c), person_id(o)) + mem_team_vs_player(&g_mem, my, person_id(o)) + (float)rnd(10) + 25 * ((float)hg_nudge(eng, c, o) - 1); if (h > bh) { bh = h; best = o; } }
                    if (best && fire_pool(eng, "MOD_CHIRP", c, best)) { g_chirped++; hg_note(eng, 2); int day = game_day(eng);
                        if (rnd(1000) >= (unsigned)PS(best, 0x714) * 2) { anger_add(eng, t ? 0 : 1, 1); if (day) { mem_add(&g_mem, MT_CHIRP, person_id(c), person_id(best), my, club_id(best), day, 0, 0, PB(eng, 0x1807), grudge_of(best)); g_mem_dirty = 1; } } } } } }
        if (g_scrums && g_heat_on && g_netfront && ev == 8176 && g_game_detailed && !g_dfr_pool && readable(eng, 0x2600) && PB(eng, 0x259c) == 0) {   /* goalie freezes it: the crowd in front may not break up politely */
            int gt = (int)a[3] & 0xff; if (gt == 0 || gt == 1) { int at = gt ? 0 : 1; void* fw = 0; void* df = 0; int bf = -1, bd = -1;
                for (int i = 1; i < 6; i++) { void* o = *(void**)((char*)eng + 0x24c8 + 0x18 * at + 4 * i); if (readable(o, 0x800) && !(PB(o, 0x66a) & 1)) { int v = PS(o, 0x710) + PS(o, 0x712) + (int)rnd(250); if (v > bf) { bf = v; fw = o; } }
                                              o = *(void**)((char*)eng + 0x24c8 + 0x18 * gt + 4 * i); if (readable(o, 0x800) && !(PB(o, 0x66a) & 1)) { int v = PS(o, 0x710) * 2 + (int)rnd(250); if (v > bd) { bd = v; df = o; } } }
                signed char* r0 = *(signed char**)((char*)eng + 0x24f8); signed char* r1 = *(signed char**)((char*)eng + 0x24fc);
                if (fw && df && readable(r0, 32) && readable(r1, 32)) { int ang = (r0[13] > 0 ? r0[13] : 0) + (r1[13] > 0 ? r1[13] : 0);
                    unsigned chance = (unsigned)g_netfront * (unsigned)(PS(fw, 0x710) + PS(fw, 0x712) + PS(df, 0x710) * 2) / 1200u * (unsigned)(6 + (ang > 12 ? 12 : ang)) / 6u;   /* per 10,000 freezes; average players, calm game = the ini value */
                    if (PB(eng, 0x1807)) chance = chance * 3 / 2;                                                                                              /* rivalry game */
                    chance = (unsigned)(chance * dy_scrum_k(eng) * hg_scrum(eng)); if (chance > 1500) chance = 1500; if (rnd(10000) < chance) { g_dfr_p1 = fw; g_dfr_p2 = df; g_dfr_eng = eng; g_dfr_at = g_game_events; g_dfr_pool = "MOD_SCRUM_NET_FRONT"; g_netscrums++; hg_note(eng, 0);
                        if (r0[13] < 3) anger_add(eng, 0, 1); if (r1[13] < 3) anger_add(eng, 1, 1);   /* warms a calm game a little; never feeds on itself (first test: 2.3 a game and a brawl) */
                        if (g_log) fprintf(g_log, "NETSCRUM chance=%u ang=%d\n", chance, ang); } } } }
        if ((ev == 8043 || ev == 8044) && g_big_hit > 0 && g_heat_on && g_game_detailed && readable(eng, 0x2600)) {   /* some hits are big ones: decided by the hitter (Hitting, Aggression, Strength) against the man he hits (Strength). The game has "crunching bodycheck" lines (events 41 / 42) it never uses; they are used for these. */
            void* hb = player_at(eng, (int)a[3] & 0xff, (int)a[2]); void* ho = player_at(eng, (int)a[5] & 0xff, (int)a[4]);
            if (hb && ho && PB(hb, 0x664) != PB(ho, 0x664)) { int sc = 50, vs = 50; unsigned* st = staff_of(hb); unsigned* sv = staff_of(ho);
                if (readable(st, 0x84)) { unsigned char* pd = (unsigned char*)st[9]; if (readable(pd, 0x68)) sc = (pd[57] * 60 + pd[41] * 25 + pd[75] * 15) / 100; }
                if (readable(sv, 0x84)) { unsigned char* pd = (unsigned char*)sv[9]; if (readable(pd, 0x68)) vs = pd[75]; }
                int edge = sc + (sc - vs) / 4; int per1000 = ev == 8043 ? (edge - 45) * 12 : (edge - 55) / 2; if (per1000 < (ev == 8043 ? 30 : 0)) per1000 = ev == 8043 ? 30 : 0; if (per1000 > 400) per1000 = 400; per1000 = per1000 * g_big_hit / 100;
                if ((int)rnd(1000) < per1000) { a[0] = ev == 8043 ? 8041 : 8042; g_big_hits++; if (g_hl_hit) mark_highlight(eng, 1, 3000);
                    int prot = pl_protected(ho), day = game_day(eng); inc_add_k(eng, person_id(hb), club_id(hb), club_id(ho), prot ? 1 : 0); { inc_t* fr = inc_rec(eng, person_id(hb), club_id(ho)); if (fr) fr->vic = person_id(ho); }
                    if (g_fe_log && g_log) fprintf(g_log, "FEHIT by=%d on=%d star=%d age=%d F=%d str=%d/%d hF=%d ms=%d\n", person_id(hb), person_id(ho), prot, fe_age(ho), PS(ho, 0x6fe), PS(ho, 0x6f2), PS(hb, 0x6f2), PS(hb, 0x6fe), *(int*)((char*)eng + 0x1730));
                    if (prot && day) { mem_add(&g_mem, MT_HIT_ON_STAR, person_id(hb), person_id(ho), club_id(hb), club_id(ho), day, 0, 1, PB(eng, 0x1807), grudge_of(ho)); g_mem_dirty = 1; g_heat_recs++; }   /* remembered beyond tonight */
                    respond_scrum(eng, hb, ho, prot ? 1 : 0);
                    signed char* vr = *(signed char**)((char*)eng + 0x24f8 + 4 * (PB(ho, 0x664) ? 1 : 0)); if (readable(vr, 32) && vr[13] < 12) anger_add(eng, PB(ho, 0x664) ? 1 : 0, 1);
                    g_hit_by = hb; g_hit_on = ho; g_hit_at = g_game_events; g_hit_eng = eng;
                    if (g_log) fprintf(g_log, "BIGHIT by=%d on=%d score=%d vs=%d per1000=%d ev=%d prot=%d ca=%d\n", person_id(hb), person_id(ho), sc, vs, per1000, ev - 8000, prot, pl_ca(ho, 0)); } } }
        if ((ev == 8043 || ev == 8044) && readable(eng, 0x2600)) { g_hit_by = player_at(eng, (int)a[3] & 0xff, (int)a[2]); g_hit_on = player_at(eng, (int)a[5] & 0xff, (int)a[4]); g_hit_at = g_game_events; g_hit_eng = eng; }
        ev = ms_event(ev, a); pest_event(ev, a); tg_event(ev, a); dy_event(ev, a); grd_event(ev, a);
        int hold = 0; { int after = g_dfr_pool && !strncmp(g_dfr_pool, "MOD_SCRUM_AFTER", 15); if (g_dfr_pool && (g_game_events - g_dfr_at > (after ? 70u : 40u) || (g_dfr_eng == eng && ev == 8343))) g_dfr_pool = 0;   /* stale: too late, or game over */
        if (after && g_dfr_pool && g_dfr_eng == eng) { int w = hg_begins(eng, g_dfr_p1, &g_dfr_p2); if (w < 0) g_dfr_pool = 0; } if (!hold && g_dfr_pool && !g_dfr_busy && g_dfr_eng == eng && !strncmp(g_dfr_pool, "MOD_SCRUM_", 10) && strncmp(g_dfr_pool, "MOD_SCRUM_OUT", 13)) { hq_show(eng, 6); hq_who(eng, 6, person_id(g_dfr_p1), person_id(g_dfr_p2)); } }
        if (!hold && g_dfr_pool && g_dfr_eng == eng && !g_dfr_busy) { const char* nm = g_dfr_pool; g_dfr_pool = 0; g_dfr_busy = 1;   /* a line held back so it lands after the event that caused it */
            if (readable(g_dfr_p1, 0x800) && readable(g_dfr_p2, 0x800)) { int ok = fire_pool(eng, nm, g_dfr_p1, g_dfr_p2); if (g_log && g_demo_scrum) fprintf(g_log, "DEMO %s fired=%d (deferred)\n", nm, ok); } g_dfr_busy = 0; }
        dy_foul_line(a);
        if (g_demo_scrum == 5 && !g_dfr_busy && ev == 8010 && readable(eng, 0x2600)) { static unsigned d5; void* p1 = *(void**)((char*)eng + 0x24c8 + 4); void* p2 = *(void**)((char*)eng + 0x24e0 + 4);   /* test only: control line / chirp / scrum in turn */
            if (readable(p1, 0x800) && readable(p2, 0x800)) { g_dfr_busy = 1; unsigned k = d5++ % 3; if (k == 0) fire_event(eng, 8039, p1, p2); else fire_pool(eng, k == 1 ? "MOD_CHIRP" : "MOD_SCRUM_NET_FRONT", p1, p2); g_dfr_busy = 0; if (g_log) fprintf(g_log, "DEMO5 kind=%u\n", k); } }
        if (g_demo_scrum >= 3 && g_demo_scrum <= 4 && !g_dfr_busy && readable(eng, 0x2600) && ((g_demo_scrum == 3 && ev == 8010 && g_game_events - g_demo_last > 30) || (g_demo_scrum == 4 && (ev == 8176 || ev == 8124 || ev == 8390)))) {   /* test only */
            static const char* demo[] = { "MOD_SCRUM_AFTER_BIG_HIT", "MOD_CHIRP", "MOD_FIGHT_DECLINED", "MOD_UNCALLED_DIRTY_PLAY", "MOD_SCRUM_AFTER_DIRTY_PLAY", "MOD_SCRUM_NET_FRONT" }; static unsigned dn;
            g_dfr_p1 = *(void**)((char*)eng + 0x24c8 + 4); g_dfr_p2 = *(void**)((char*)eng + 0x24e0 + 4); g_dfr_eng = eng; g_dfr_at = g_game_events; g_dfr_pool = demo[dn++ % 6]; g_demo_last = g_game_events; }
        if (g_demo_scrum == 2 && ev == 8385 && g_game_events > 60 && readable(eng, 0x2600)) {   /* test only: show one mod line at every faceoff, cycling through the pools */
            static const char* demo[] = { "MOD_SCRUM_AFTER_BIG_HIT", "MOD_CHIRP", "MOD_FIGHT_DECLINED", "MOD_UNCALLED_DIRTY_PLAY", "MOD_SCRUM_AFTER_DIRTY_PLAY", "MOD_SCRUM_NET_FRONT" }; static unsigned dn;
            void* p1 = *(void**)((char*)eng + 0x24c8 + 4); void* p2 = *(void**)((char*)eng + 0x24e0 + 4);
            if (readable(p1, 0x800) && readable(p2, 0x800)) { int ok = fire_pool(eng, demo[dn % 6], p1, p2); if (g_log) fprintf(g_log, "DEMO %s fired=%d\n", demo[dn % 6], ok); dn++; } }
        if (g_demo_scrum && ev == 8385 && g_game_events > 300 && !g_demo_done && readable(eng, 0x2600)) {   /* test only: one scrum line per game */
            void* p1 = *(void**)((char*)eng + 0x24c8 + 4); void* p2 = *(void**)((char*)eng + 0x24e0 + 4);
            if (readable(p1, 0x800) && readable(p2, 0x800)) { g_demo_done = 1; fire_event(eng, 8412, p1, p2); } }
        if (g_heat_on && g_pd_att && g_pd_eng == eng) { int e = ev - 8000;
            if (((e >= 63 && e <= 96) || e == 444) && readable(g_pd_att, 0x800) && ((int)a[3] & 0xff) == PB(g_pd_att, 0x664) && ((int)a[2] & 0xff) == PB(g_pd_att, 0x665)) g_pd_att = 0;      /* it was called */
            else if (g_game_events - g_pd_at > 25) { void* at = g_pd_att; void* vi = g_pd_vic; g_pd_att = 0;                                                             /* play went on: nobody called it */
                if (readable(at, 0x800) && readable(vi, 0x800) && PI(at, 0x24) == (int)eng) { int day = game_day(eng); g_uncalled++;
                    g_inc_act_pl = at; g_inc_vic_pl = vi;
                    if (day) { mem_add_g(eng, MT_DIRTY_UNCALLED, person_id(at), person_id(vi), club_id(at), club_id(vi), day, 0, 0, PB(eng, 0x1807), grudge_of(vi)); g_mem_dirty = 1; }
                    anger_add(eng, PB(vi, 0x664), 3);
                    if (g_log) fprintf(g_log, "HEAT uncalled act=%d by=%d on=%d\n", g_pd_code, person_id(at), person_id(vi));
                    if (rnd(100) < 60) fire_pool(eng, "MOD_UNCALLED_DIRTY_PLAY", at, vi); } } }
        if (g_heat_on && g_game_detailed && readable(eng, 0x2600)) { int e = ev - 8000, day = game_day(eng);
            if (e == 401 || e == 400 || e == 412) { void* q1 = player_at(eng, (int)a[3] & 0xff, (int)a[2]); void* q2 = player_at(eng, (int)a[5] & 0xff, (int)a[4]);
                if (q1 && q2 && e == 401 && g_ovr_variant < 0) {   /* pick the lead-up line from what is actually true about these two */
                    int i1 = person_id(q1), i2 = person_id(q2); float ph = mem_pair_heat(&g_mem, i1, i2) + mem_team_vs_player(&g_mem, club_id(q2), i1) + mem_team_vs_player(&g_mem, club_id(q1), i2);
                    const pool_t* q = 0; int swap = 0; unsigned a1 = 0, a2 = 0;
                    int d1 = inc_find(eng, i1, club_id(q2), &a1), d2 = inc_find(eng, i2, club_id(q1), &a2);   /* did one of them do something to the other side earlier tonight? */
                    unsigned c1 = 0, c2 = 0; int e1 = inc_find_club(eng, club_id(q1), club_id(q2), &c1), e2 = inc_find_club(eng, club_id(q2), club_id(q1), &c2);   /* or one of his teammates? */
                    int su = g_step_pl && (q1 == g_step_pl || q2 == g_step_pl) && g_game_events - g_step_at < 8;
                    if (su) { q = pool_find("MOD_FIGHT_LEADUP_STEPUP"); swap = (q1 != g_step_pl); g_step_pl = 0; if (pool_ready(q)) { a[0] = 8400; ev = 8400; }   /* these lines ride on the engine's event 400, same arguments as 401 */ if (g_log) fprintf(g_log, "LEADUP stepup\n"); }
                    else if (d1 || d2) { int first = d1 && (!d2 || a1 <= a2); unsigned age = first ? a1 : a2; swap = !first;   /* p1 = the one who has to answer */
                        q = pool_find(age < 300 ? "MOD_FIGHT_LEADUP_RETALIATION_NOW" : "MOD_FIGHT_LEADUP_RETALIATION_LATER");
                        if (g_log) { inc_t* rr = first ? inc_rec(eng, i1, club_id(q2)) : inc_rec(eng, i2, club_id(q1)); fprintf(g_log, "LEADUP answer_for age=%u kind=%d pool=%s\n", age, rr ? rr->kind : -1, q ? q->name : "-"); } }
                    else if ((e1 || e2) && rnd(100) < 70) { int first = e1 && (!e2 || c1 <= c2); swap = !first;   /* p1 = from the club that did it, p2 = from the club it was done to */
                        q = pool_find("MOD_FIGHT_LEADUP_RESPONSE"); if (g_log) fprintf(g_log, "LEADUP response age=%u\n", first ? c1 : c2); }
                    else if (ph >= 25.0f) { q = pool_find("MOD_FIGHT_LEADUP_GRUDGE"); swap = mem_team_vs_player(&g_mem, club_id(q1), i2) > mem_team_vs_player(&g_mem, club_id(q2), i1); }   /* p1 = the one with something to answer for */
                    else if (PB(eng, 0x1739) == 1 && PS(q1, 0x716) >= g_will_cap * 9 / 10 && PS(q2, 0x716) >= g_will_cap * 9 / 10 && rnd(100) < 40) q = pool_find("MOD_FIGHT_LEADUP_ENFORCERS");
                    if (pool_ready(q)) { g_ovr_id = ev; g_ovr_variant = pool_pick(q); g_ovr_engine_owned = 1;
                        if (swap) { unsigned t2 = a[2], t3 = a[3]; a[2] = a[4]; a[3] = a[5]; a[4] = t2; a[5] = t3; } } }
                if (q1 && q2 && day) { mem_add(&g_mem, e == 412 ? MT_SCRUM : MT_FIGHT, person_id(q1), person_id(q2), club_id(q1), club_id(q2), day, 0, 0, PB(eng, 0x1807), grudge_of(q2)); g_mem_dirty = 1; g_heat_recs++;
                    if (e != 412) { anger_add(eng, 0, -3); anger_add(eng, 1, -3); will_rescale(q1); will_rescale(q2);
                        if (g_log) fprintf(g_log, "FIGHTERS %d %d recent=%d,%d\n", person_id(q1), person_id(q2), mem_recent_fights(&g_mem, person_id(q1), day, g_recent_days), mem_recent_fights(&g_mem, person_id(q2), day, g_recent_days)); } } }
            else if (e == 63 || e == 64 || e == 67 || e == 68 || e == 69 || e == 73 || e == 84 || e == 444) {   /* dirty fouls that were called */
                int t = (int)a[3] & 0xff; void* q1 = player_at(eng, t, (int)a[2]); void* opp = *(void**)((char*)eng + 0x24c8 + 0x18 * (t ? 0 : 1) + 4);
                if (q1 && readable(opp, 0x800) && day) { mem_add_g(eng, MT_DIRTY_PENALISED, person_id(q1), -1, club_id(q1), club_id(opp), day, 0, 0, PB(eng, 0x1807), 1.0f); g_mem_dirty = 1; g_heat_recs++; anger_add(eng, t ? 0 : 1, 2); } }
        }
        if (!g_fl_busy && fl_never(ev, a)) fl_drop(a); else { fl_event(ev, a, fl_ask); if (!g_fl_busy) v2_event(ev, a); }
        if (ev == 8401 || ev == 8400) will_suspend(1); else if (ev == 8385 || ev == 8115) will_suspend(0);
        if (ev == 8343 && g_game_detailed && readable(eng, 0x2600)) hg_end(eng);
        { int hk = hq_kind(ev); if (hk >= 3) hq_show(eng, hk); if (hk >= 2 && hq_live(eng)) { void *x = player_at(eng, (int)a[3] & 255, (int)a[2] & 255), *z = player_at(eng, (int)a[5] & 255, (int)a[4] & 255); hq_who(eng, ev == 8412 || ev == 8413 ? 6 : hk, x ? person_id(x) : 0, z && z != x ? person_id(z) : 0); } }
        if (ev == 8401 || ev == 8400) hg_note(eng, 1);
        if (ev == 8401 || ev == 8400) {   /* a fight starts: count fights that start close together */
            if (g_hl_fight) mark_highlight(eng, 2, 0);
            int n = 0; for (int k = 0; k < g_fight_n; k++) if (g_game_events - g_fight_at[k] < 120) g_fight_at[n++] = g_fight_at[k];
            g_fight_n = n; if (g_fight_n < 8) g_fight_at[g_fight_n++] = g_game_events;
            if (g_brawl_text && readable(eng, 0x2600)) {
                int i1 = (int)a[2], t1 = (int)a[3] & 0xff, i2 = (int)a[4], t2 = (int)a[5] & 0xff;
                void* p1 = (t1 < 2 && i1 >= 0 && i1 < 40) ? *(void**)((char*)eng + 0x24c8 + 0x18 * t1) : 0;   /* slot 0 of each team = goalie on ice */
                void* q1 = (t2 < 2) ? *(void**)((char*)eng + 0x24c8 + 0x18 * t2) : 0;
                if (readable(p1, 0x800) && readable(q1, 0x800) && PB(p1,0x665) == i1 && PB(q1,0x665) == i2 && (PB(p1,0x66a) & 1) && (PB(q1,0x66a) & 1)) { g_goalie_fired++; fire_event(eng, 8402, p1, q1); }
                else if (g_fight_n >= 3 && (g_brawl_at == 0 || g_game_events - g_brawl_at > 400)) { g_brawl_at = g_game_events; g_brawl_fired++; void* any = *(void**)((char*)eng + 0x24c8 + 4); fire_event(eng, 8413, any, 0); }
            }
        }
        if ((ev == 8341 || ev == 8342 || ev == 8115 || ev == 8401 || ev == 8400) && g_log && g_res && readable(eng, 0x2600)) { unsigned char* t0 = *(unsigned char**)((char*)eng + 0x24f8); unsigned char* t1 = *(unsigned char**)((char*)eng + 0x24fc); if (readable(t0, 32) && readable(t1, 32)) fprintf(g_log, "TEAM13 ev=%d t0=%d,%d t1=%d,%d\n", ev - 8000, (signed char)t0[13], t0[14], (signed char)t1[13], t1[14]); }
        if (eng != g_engine_seen && readable(eng, 0x3000)) { g_engine_seen = eng; dump("ENG0", eng, 0x3000); dump("EVH0", (void*)ecx, 0x200); }
        if (ev == 8343 && g_game_detailed && g_log && g_res && readable(eng, 0x2600)) {
            for (int t = 0; t < 2; t++) { unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * t); if (readable(rec, 32)) { fprintf(g_log, "TACTIC t=%d", t); for (int i = 0; i < 32; i++) fprintf(g_log, " %d", rec[i]); int k; for (k = 0; k < g_boost_n; k++) if (g_boost_rec[k] == rec) break; fprintf(g_log, " orig13=%d\n", k < g_boost_n ? g_boost_orig[k] : -1); } }
            fprintf(g_log, "ENGSTATE f259c=%d f2987=%d boosted=%d\n", PB(eng,0x259c), PB(eng,0x2987), g_boost_n); }
        if (ev == 8343 && g_log && readable(eng, 0x2600)) { short* cp = *(short**)((char*)eng + 0x17bc); int id = readable(cp, 0x80) ? cp[0] : -1;
            if (id >= 0 && id < 8192 && !(g_comp_seen[id] & 2)) { g_comp_seen[id] |= 2; fprintf(g_log, "COMPEND id=%d rough=%d fightlvl=%d quick=%d detailed=%d events=%u\n", id, PB(eng, 0x17f9), PB(eng, 0x17fa), PB(eng, 0x2600), g_game_detailed, g_game_events); } }
        if (ev == 8343 && g_game_detailed && g_log && g_res) { short* w1 = (short*)((char*)g_exe_base + 0xBEA260); short* w2 = (short*)((char*)g_exe_base + 0xBD8CB0);
            if (readable(w1, 32) && readable(w2, 32)) { fprintf(g_log, "DATECAND a="); for (int i = 0; i < 12; i++) fprintf(g_log, "%d ", w1[i]); fprintf(g_log, "b="); for (int i = 0; i < 12; i++) fprintf(g_log, "%d ", w2[i]); fputc('\n', g_log); } }
        if (ev == 8343) rc_flush();
        if (ev == 8343) rp_buzzer((unsigned char*)a[1]);
        if (ev == 8343) { { static unsigned short lastd = 0xffff; static DWORD t0; unsigned char* e2 = (unsigned char*)a[1]; if (g_log && e2 && readable(e2 + 0x17d0, 4)) { unsigned short d = *(unsigned short*)(e2 + 0x17d0); if (d != lastd) { DWORD t = GetTickCount(); g_tl_day = 1; if (lastd != 0xffff) { fprintf(g_log, "DAYT d=%u ms=%lu games=%u hooks", lastd, (unsigned long)(t - t0), g_games); for (int hk = 0; hk < 16; hk++) if (g_obs_cnt[hk]) fprintf(g_log, " %d:%u/%llu", hk, g_obs_cnt[hk], g_obs_cyc[hk] / 1000000ull); fprintf(g_log, " det pv=%u/%llu dv=%u/%llu ob=%u/%llu cap=%u/%llu", g_cnt_pv, g_cyc_pv / 1000000ull, g_cnt_dv, g_cyc_dv / 1000000ull, g_cnt_ob, g_cyc_ob / 1000000ull, g_cnt_b465, g_cyc_b465 / 1000000ull); g_cnt_pv = g_cnt_dv = g_cnt_ob = g_cnt_b465 = 0; g_cyc_pv = g_cyc_dv = g_cyc_ob = g_cyc_b465 = 0; fprintf(g_log, " ret=%u/%u/%u dump=%u/%u ntc=%u/%u ask=%u/%u media=%u/%u/%u", g_ret_tried, g_ret_made, g_ret_rej, g_dump_n, g_dump_sw, g_cl_asked, g_cl_waived, g_ntc_ask_yes, g_ntc_ask_no, g_mai_n[1], g_mai_n[2], g_mai_n[3]); fprintf(g_log, "\n"); memset(g_obs_cyc, 0, sizeof g_obs_cyc); memset(g_obs_cnt, 0, sizeof g_obs_cnt); } { static unsigned short lastscan = 0xffff; if (lastscan == 0xffff || (unsigned short)(d - lastscan) >= 30) { lastscan = d; fo_scan(d); } } lastd = d; t0 = t; } } }
            if (g_res ? (g_tl_ev++ & 7) == 0 : g_tl_day) { g_tl_day = 0; tl_diff(); } rx_game_end((unsigned char*)a[1]); boost_restore(); g_game_detailed = 0; g_w_n = 0; g_w_susp = 0; g_inc_n = 0; g_pd_att = 0; g_ring_n = 0; g_wide_sh = 0; g_scrum_n = 0; g_fight_n = 0; g_brawl_at = 0; g_bell_tg = g_bell_pl = 0; g_demo_done = 0; if (g_ini[0] && ini_changed()) { g_demo_scrum = GetPrivateProfileIntA("test", "demo_scrum", 0, g_ini); g_verbose = GetPrivateProfileIntA("log", "research_lines", 0, g_ini); g_res = GetPrivateProfileIntA("log", "research", 0, g_ini) || g_verbose; g_hl_fight = GetPrivateProfileIntA("highlights", "fights", 1, g_ini); g_hl_hit = GetPrivateProfileIntA("highlights", "big_hits", 1, g_ini); shift_load(); quick_pen_apply(g_ini); quick_d_apply(g_ini); { int x = GetPrivateProfileIntA("tune", "gen_boost_pct", 0, g_ini); g_gen_pct = (x >= 0 && x <= 150) ? x : 0; x = GetPrivateProfileIntA("tune", "gen_boost_d_pct", 0, g_ini); g_gen_pct_d = (x >= 0 && x <= 150) ? x : 0; x = GetPrivateProfileIntA("tune", "gen_ca", 198, g_ini); g_gen_ca = (x >= 190 && x <= 200) ? x : 198; x = GetPrivateProfileIntA("tune", "gen_attr_from", 85, g_ini); g_gen_from = (x >= 60 && x <= 95) ? x : 85; } { int x = GetPrivateProfileIntA("tune", "role_spread_pct", 0, g_ini); g_role_spread = (x >= 0 && x <= 100) ? x : 0; x = GetPrivateProfileIntA("tune", "skill_spread_pct", 100, g_ini); g_skill_spread = (x >= 30 && x <= 150) ? x : 100; skv_ini(); x = GetPrivateProfileIntA("tune", "skill_spread_center", 400, g_ini); g_skill_center = (x >= 200 && x <= 500) ? x : 400; } { int x = GetPrivateProfileIntA("tune", "goalie_diff_scale_pct", 100, g_ini); g_diff_scale = (x >= 50 && x <= 200) ? x : 100; } far_load(); g_star_rolls_on = GetPrivateProfileIntA("tune", "star_rolls", 1, g_ini) != 0; { int x = GetPrivateProfileIntA("tune", "star_finish_pct", 0, g_ini); g_star_fin = (x >= 0 && x <= 300) ? x : 0; } g_miss_pct = GetPrivateProfileIntA("tune", "shot_miss_pct", g_miss_pct, g_ini); g_accept_pct = GetPrivateProfileIntA("tune", "fight_accept_pct", g_accept_pct, g_ini); g_will_cap = GetPrivateProfileIntA("tune", "fight_will_cap", g_will_cap, g_ini); g_base_will_pct = GetPrivateProfileIntA("tune", "fight_will_pct", g_base_will_pct, g_ini); g_chirps_on = GetPrivateProfileIntA("feature", "chirps", g_chirps_on, g_ini); g_scrums = GetPrivateProfileIntA("feature", "scrums", g_scrums, g_ini); g_relabel = GetPrivateProfileIntA("penalty_mix", "relabel", g_relabel, g_ini); g_netfront = GetPrivateProfileIntA("feature", "netfront_scrum_per10k", g_netfront, g_ini); { int f = GetPrivateProfileIntA("tune", "hit_floor", g_hit_floor, g_ini), u = GetPrivateProfileIntA("tune", "hit_full", g_hit_full, g_ini); if (u == 68) u = 63; if (f >= 0 && u <= 100 && u > f) { g_hit_floor = f; g_hit_full = u; } } { int c = GetPrivateProfileIntA("tune", "shot_skill_center", g_shot_center, g_ini), sp = GetPrivateProfileIntA("tune", "shot_skill_spread_pct", g_shot_spread, g_ini); if (c >= 100 && c <= 1000) g_shot_center = c; if (sp >= 30 && sp <= 150) g_shot_spread = sp; } if (g_log && g_sv_n >= 20000) { fprintf(g_log, "SHOTVAL n=%u mean=%u hist=%u/%u/%u/%u/%u/%u/%u/%u/%u/%u/%u\n", g_sv_n, (unsigned)(g_sv_sum / g_sv_n), g_sv_hist[0], g_sv_hist[1], g_sv_hist[2], g_sv_hist[3], g_sv_hist[4], g_sv_hist[5], g_sv_hist[6], g_sv_hist[7], g_sv_hist[8], g_sv_hist[9], g_sv_hist[10]); memset(g_sv_hist, 0, sizeof g_sv_hist); g_sv_n = 0; g_sv_sum = 0; } { int k = GetPrivateProfileIntA("tune", "shot_miss_skew", g_miss_skew, g_ini); if (k >= 0 && k <= 90) g_miss_skew = k; } { int ab = GetPrivateProfileIntA("tune", "answer_bell_pct", g_answer_bell, g_ini), rs = GetPrivateProfileIntA("feature", "response_scrum_pct", g_resp_scrum, g_ini); if (ab >= 0 && ab <= 100) g_answer_bell = ab; if (rs >= 0 && rs <= 200) g_resp_scrum = rs; } { int a1 = GetPrivateProfileIntA("tune", "shot_value_slap_pct", g_val_slap, g_ini), a2 = GetPrivateProfileIntA("tune", "shot_value_onetimer_pct", g_val_onetimer, g_ini), a3 = GetPrivateProfileIntA("tune", "shot_value_deflect_pct", g_val_deflect, g_ini), a4 = GetPrivateProfileIntA("tune", "shot_value_wrist_pct", g_val_wrist, g_ini); if (a1 >= 50 && a1 <= 400) g_val_slap = a1; if (a2 >= 50 && a2 <= 400) g_val_onetimer = a2; if (a3 >= 50 && a3 <= 400) g_val_deflect = a3; if (a4 >= 50 && a4 <= 400) g_val_wrist = a4; } { int sp = GetPrivateProfileIntA("tune", "screen_pct", g_screen_pct, g_ini); if (sp >= 0 && sp <= 40) g_screen_pct = sp; sp = GetPrivateProfileIntA("tune", "goalie_far_cap", g_far_cap, g_ini); if (sp >= 0 && sp <= 20000) g_far_cap = sp; sp = GetPrivateProfileIntA("tune", "deflect_diff", g_defl_diff, g_ini); if (sp >= 0 && sp <= 20000) g_defl_diff = sp; sp = GetPrivateProfileIntA("tune", "deflect_goalie_max", g_defl_skill, g_ini); if (sp >= 0 && sp <= 20000) g_defl_skill = sp; } { int a = GetPrivateProfileIntA("tune", "star_pass_pct", g_star_pass, g_ini), b = GetPrivateProfileIntA("tune", "star_shot_pct", g_star_shot, g_ini), c = GetPrivateProfileIntA("tune", "star_max_pct", g_star_max, g_ini), d = GetPrivateProfileIntA("tune", "star_pivot", g_star_pivot, g_ini); if (g_pscore_orig && a >= 0 && a <= 400) g_star_pass = a; if (b >= 0 && b <= 400) g_star_shot = b; if (c >= 0 && c <= 150) g_star_max = c; if (d >= 100 && d <= 190) g_star_pivot = d; } { int a = GetPrivateProfileIntA("tune", "goalie_diff_cap", g_diff_cap, g_ini), b = GetPrivateProfileIntA("tune", "goalie_diff_pct", g_diff_pct, g_ini); if (a >= 0 && a <= 20000) g_diff_cap = a; if (b >= 0 && b <= 100) g_diff_pct = b; } { int a = GetPrivateProfileIntA("tune", "shot_soft_cap", g_soft_cap, g_ini), b = GetPrivateProfileIntA("tune", "shot_soft_pct", g_soft_pct, g_ini); if (a >= 0 && a <= 2000) g_soft_cap = a; if (b >= 0 && b <= 100) g_soft_pct = b; } { int f = GetPrivateProfileIntA("tune", "frustration_pct", g_frust_pct, g_ini); if (f >= 0 && f <= 300) g_frust_pct = f; } { int f = GetPrivateProfileIntA("tune", "frustration_down_last5", g_frust_d5, g_ini); if (f >= 1 && f <= 10) g_frust_d5 = f; f = GetPrivateProfileIntA("tune", "frustration_down_last15", g_frust_d15, g_ini); if (f >= 1 && f <= 10) g_frust_d15 = f; f = GetPrivateProfileIntA("tune", "frustration_down_third", g_frust_d3, g_ini); if (f >= 1 && f <= 10) g_frust_d3 = f; } { int su = GetPrivateProfileIntA("tune", "star_setup_pct", g_star_setup, g_ini); if (g_touch_orig && su >= 0 && su <= 300) g_star_setup = su; } { int cu = GetPrivateProfileIntA("tune", "star_setup_curve", g_star_curve, g_ini); if (cu >= 0 && cu <= 100) g_star_curve = cu; } { int sd = GetPrivateProfileIntA("tune", "star_setup_dist", g_setup_dist, g_ini); if (sd >= 100 && sd <= 2000) g_setup_dist = sd; } { int t = GetPrivateProfileIntA("tune", "deflect_tip_pct", g_defl_tip, g_ini); if (g_stype_orig && t >= 0 && t <= 100) g_defl_tip = t; } { int fd = GetPrivateProfileIntA("tune", "fresh_look_drop", g_fresh_drop, g_ini); if (fd >= 0 && fd <= 70) g_fresh_drop = fd; } { int h = GetPrivateProfileIntA("tune", "retaliation_hit_pct", g_ret_hit, g_ini), b = GetPrivateProfileIntA("tune", "big_hit_pct", g_big_hit, g_ini), l = GetPrivateProfileIntA("tune", "retaliation_hit_look_pct", g_ret_hit_look, g_ini); if (h >= 100 && h <= 600) g_ret_hit = h; if (b >= 0 && b <= 400) g_big_hit = b; if (l >= 0 && l <= 100) g_ret_hit_look = l; } { int su = GetPrivateProfileIntA("tune", "stepup_pct", g_stepup_pct, g_ini), jk = GetPrivateProfileIntA("tune", "jump_per1000", g_jump_k, g_ini); if (g_decide_orig && su >= 0 && su <= 100) g_stepup_pct = su; if (g_decide_orig && g_fstart_orig && jk >= 0 && jk <= 50) g_jump_k = jk; } { int x = GetPrivateProfileIntA("tune", "top_line_extra_pct", g_l1_extra, g_ini), y = GetPrivateProfileIntA("tune", "top_pair_extra_pct", g_d1_extra, g_ini), z = GetPrivateProfileIntA("tune", "pp1_stay_pct", g_pp1_stay, g_ini); if (g_pick_orig && x >= 0 && x <= 60) g_l1_extra = x; if (g_pickd_orig && y >= 0 && y <= 60) g_d1_extra = y; if (g_pick_orig && z >= 0 && z <= 80) g_pp1_stay = z; } { int c = GetPrivateProfileIntA("tune", "fight_cool_pct", g_base_cool, g_ini); if (c >= 30 && c <= 100) g_base_cool = c; c = GetPrivateProfileIntA("tune", "fight_challenge_pct", g_base_chal, g_ini); if (c >= 100 && c <= 400) g_base_chal = c; } { int c = GetPrivateProfileIntA("tune", "fight_challenge_pct", g_chal_pct, g_ini); if (c >= 100 && c <= 400) g_chal_pct = c; } { int r = GetPrivateProfileIntA("tune", "retaliation_now_pct", g_ret_now, g_ini); if (r >= 100 && r <= 600) g_ret_now = r; r = GetPrivateProfileIntA("tune", "retaliation_later_pct", g_ret_later, g_ini); if (r >= 100 && r <= 600) g_ret_later = r; } { int d = GetPrivateProfileIntA("tune", "fight_recent_damp_pct", g_recent_damp, g_ini); if (d >= 0 && d <= 100) g_recent_damp = d; d = GetPrivateProfileIntA("tune", "fight_recent_days", g_recent_days, g_ini); if (d >= 1 && d <= 120) g_recent_days = d; } if (g_fstart_orig) { int k = GetPrivateProfileIntA("tune", "instigator_keep_pct", g_instig_keep, g_ini); if (k >= 0 && k <= 100) g_instig_keep = k; } if (g_deq_orig) { g_hold_ms = GetPrivateProfileIntA("feature", "line_hold_ms", g_hold_ms, g_ini); if (g_hold_ms > 4000) g_hold_ms = 4000; } }   /* settings are re-read after every game, so the ini can be edited while the game runs */
        }
        if (ev == 8343) { // final buzzer: snapshot engine + all seen players again, then reset
            if (readable(eng, 0x3000)) dump("ENG1", eng, 0x3000);
            for (int i = 0; i < g_nseen; i++) dump("PLY1", g_seen[i], 0x800);
            g_nseen = 0; g_engine_seen = NULL; g_games++;
            { int det = g_game_events >= 600; g_gidx++; if (det) g_detidx++; g_rx_det = det || !g_rx_on;
              if (det) for (int i = 0; i < g_cur_n; i++) { int k = st_find(g_cur_roster[i]); if (k >= 0) { g_st_ptr[k] = g_cur_roster[i]; g_st_game[k] = g_detidx; g_st_det[k] = (unsigned char)det; } }
              if (g_log && g_rx_det) fprintf(g_log, "ROSTER n=%d det=%d events=%u\n", g_cur_n, det, g_game_events);
              g_cur_n = 0; g_game_events = 0; }
            if (g_log) { if (g_rx_det) fprintf(g_log, "GAMEEND n=%u fightdecide=%u withtarget=%u willscaled=%u scrums=%u brawltext=%u goalietext=%u heatseed=%u heatrecs=%u steer=%u uncalled=%u chirps=%u injctx=%u shots=%u missed=%u wideshown=%u mem=%d netscrum=%u instig=%u/%u held=%u damped=%u retlift=%u pp1stay=%u veto=%u retans=%u l1x=%u d1x=%u steptry=%u stepup=%u jumps=%u bighits=%u retfresh=%u bell=%u respscrum=%u fairmatch=%u dropcut=%u screened=%u groll=%u/%u,%u/%u,%u/%u,%u/%u|%u/%u,%u/%u,%u/%u,%u/%u\n", g_games, g_fd_calls, g_fd_target, g_will_scaled, g_scrum_fired, g_brawl_fired, g_goalie_fired, g_heat_seed, g_heat_recs, g_heat_steer, g_uncalled, g_chirped, g_injctx, g_shot_n, g_miss_n, g_wide_shown, g_mem.n, g_netscrums, g_instig_kept, g_instig_seen, g_hold_n, g_will_damped, g_ret_lifts, g_pp1_stays, g_chal_veto, g_ret_answers, g_l1_extras, g_d1_extras, g_step_try, g_step_ok, g_jumps, g_big_hits, g_ret_fresh, g_bell_ok, g_resp_scrums, g_offf_n, g_drop_used, g_screened, g_groll_ok[0][0], g_groll_n[0][0], g_groll_ok[0][1], g_groll_n[0][1], g_groll_ok[0][2], g_groll_n[0][2], g_groll_ok[0][3], g_groll_n[0][3], g_groll_ok[1][0], g_groll_n[1][0], g_groll_ok[1][1], g_groll_n[1][1], g_groll_ok[1][2], g_groll_n[1][2], g_groll_ok[1][3], g_groll_n[1][3]); g_screened = 0; memset(g_groll_n, 0, sizeof g_groll_n); memset(g_groll_ok, 0, sizeof g_groll_ok); g_offf_n = 0; g_drop_used = 0; g_big_hits = g_ret_fresh = 0; g_bell_ok = g_resp_scrums = 0; if (g_log && g_ss_last && ++g_ss_games % 100 == 0) { for (int q = 0; q < 2; q++) { fprintf(g_log, "SHOTSTAT pos=%c shots=", q ? 'd' : 'f'); for (int b = 0; b < 8; b++) fprintf(g_log, "%u/", g_ss_shots[q][b]); fprintf(g_log, " goals="); for (int b = 0; b < 8; b++) fprintf(g_log, "%u/", g_ss_goals[q][b]); fprintf(g_log, " tipgoals=%u types=", g_ss_tip[q]); if (q == 1) { fprintf(g_log, "VALOUT"); for (int t = 0; t < 3; t++) for (int b = 0; b < 6; b++) fprintf(g_log, " %d.%d:%u/%u/%u", t, b, g_vo[t][b][0], g_vo[t][b][1], g_vo[t][b][2]); fprintf(g_log, " VALMEAN"); for (int t = 0; t < 16; t++) if (g_ss_vn[t]) fprintf(g_log, " %d:%u", 400 + t, (unsigned)(g_ss_vsum[t] / g_ss_vn[t])); fputc(' ', g_log); } for (int t = 0; t < 16; t++) fprintf(g_log, "%u:%u/", g_ss_type[q][t], g_ss_gtype[q][t]); fputc('\n', g_log); } } if (g_log && g_rx_det) fprintf(g_log, "GAMECOMP comp=%d detailed=%d pulls=%u engoals=%u pullset=%u starrolls=%u hirolls=%u passlift=%u tipped=%u frust=%u setup=%u/%u\n", g_cur_comp, g_ss_last != 0, g_pulls, g_en_goals, g_pull_set, g_star_rolls, g_roll_hi, g_pass_lift, g_defl_tipped, g_frust_n, g_setup_n, g_setup_g); g_setup_n = g_setup_g = 0; g_star_rolls = g_roll_hi = g_pass_lift = g_defl_tipped = g_frust_n = 0; g_pulls = g_en_goals = g_pull_set = 0; g_ss_last = 0; g_ss_dist = -1; if (g_log && g_rx_det && (g_es_hist[0][0] + g_es_hist[1][0])) fprintf(g_log, "LINES tac=%08x/%08x es0=%u/%u/%u/%u es1=%u/%u/%u/%u d0=%u/%u/%u d1=%u/%u/%u\n", g_tac_seen[0], g_tac_seen[1], g_es_hist[0][0], g_es_hist[0][1], g_es_hist[0][2], g_es_hist[0][3], g_es_hist[1][0], g_es_hist[1][1], g_es_hist[1][2], g_es_hist[1][3], g_d_hist[0][0], g_d_hist[0][1], g_d_hist[0][2], g_d_hist[1][0], g_d_hist[1][1], g_d_hist[1][2]); memset(g_es_hist, 0, sizeof g_es_hist); memset(g_d_hist, 0, sizeof g_d_hist); g_l1_extras = g_d1_extras = 0; g_step_try = g_step_ok = g_jumps = 0; g_step_pl = g_jump_pl = g_jump_tg = 0; g_ret_answers = 0; g_chal_veto = 0; g_pp1_stays = 0; g_ret_lifts = 0; g_netscrums = g_instig_kept = g_instig_seen = g_hold_n = 0; g_will_damped = 0; g_shot_n = g_miss_n = g_wide_shown = 0; g_heat_seed = g_heat_recs = g_heat_steer = g_uncalled = g_chirped = g_injctx = 0; g_fd_calls = g_fd_target = 0; g_will_scaled = 0; g_scrum_fired = g_brawl_fired = g_goalie_fired = 0;
                if (g_games % (g_rx_on ? 5000 : 25) == 0) { fprintf(g_log, "HITHIST"); for (int i = 0; i < 21; i++) fprintf(g_log, " %d:%u/%u", i * 5, g_hit_kept[i], g_hit_hist[i]); fputc('\n', g_log); fprintf(g_log, "CONTACTHIST"); for (int i = 0; i < 1200; i++) if (g_contact[i]) fprintf(g_log, " %d:%u", i, g_contact[i]); fputc('\n', g_log); } }
            if (g_log) { static DWORD lf; DWORD t = GetTickCount(); if (t - lf > 2000) { lf = t; fflush(g_log); } }   /* speed: not after each of ~600 games a day */
            if (g_dump) fflush(g_dump);
        }
        break; }
    case H_FIGHT_DECIDE: {
        void* pl = (void*)ecx; void* tg = (void*)a[0]; g_fd_calls++; int ret_fresh = 0;
        if (g_heat_on && !tg && g_ret_now > 100 && g_game_detailed && readable(pl, 0x800) && !(PB(pl, 0x66a) & 1) && PB(pl, 0x699) == 0xff) {   /* somebody who did something to my team tonight is on the ice: that earns a fresh look at him (once right away, once later), whatever this player already decided this shift */
            void* eng = *(void**)((char*)pl + 0x24); int my = club_id(pl), t = PB(pl, 0x664), me = person_id(pl);
            if (my >= 0 && me >= 0 && readable(eng, 0x2600)) for (int i = 1; i < 6 && !ret_fresh; i++) { void* o = *(void**)((char*)eng + 0x24c8 + 0x18 * (t ? 0 : 1) + 4 * i); if (!readable(o, 0x800)) continue;
                inc_t* r = inc_rec(eng, person_id(o), my); if (!r) continue; int key = me * 2 + ((g_game_events - r->at) < 300 ? 0 : 1), seen = 0;
                for (int k = 0; k < r->nlook; k++) if (r->looked[k] == key) seen = 1;
                if (seen || r->nlook >= 12 || !fe_may(pl, o, r->vic, key & 1)) continue; r->looked[r->nlook++] = key;
                if (r->kind <= 1 && rnd(100) >= (unsigned)(r->kind ? g_ret_hit_look + (100 - g_ret_hit_look) * 2 / 3 : g_ret_hit_look)) continue;   /* a clean hit does not get the whole bench looking for him */
                *((unsigned char*)pl + 0x698) = 0; ret_fresh = 1; g_ret_fresh++; } }
        if (g_drop_byte) { unsigned char want = (ret_fresh && g_fresh_drop < 70) ? (unsigned char)g_fresh_drop : (unsigned char)fg_drop(); if (*g_drop_byte != want) *g_drop_byte = want; if (ret_fresh && g_fresh_drop < 70) g_drop_used++; }
        if (g_heat_on && !tg && !ret_fresh && g_recent_damp < 100 && readable(pl, 0x800) && !PB(pl, 0x698) && !(PB(pl, 0x66a) & 1)) {   /* thinking about starting one: has he been in one lately? */
            void* eng = *(void**)((char*)pl + 0x24); int day = game_day(eng); int n = day ? mem_recent_fights(&g_mem, person_id(pl), day, g_recent_days) : 0;
            if (n > 0) { unsigned keep = 100; for (int i = 0; i < n && i < 8; i++) keep = keep * (unsigned)g_recent_damp / 100u;
                if (rnd(100) >= keep) { *((unsigned char*)pl + 0x698) = 1; g_chal_veto++; } } }   /* the engine's own "already had his look this shift" flag; needed because players in the enforcer role skip the willingness roll entirely */
        if (g_fight_go < 100 && !tg && readable(pl, 0x800) && !PB(pl, 0x698) && !(PB(pl, 0x66a) & 1) && rnd(100) >= (unsigned)(ret_fresh ? 10 * sqrt((double)g_fight_go) : g_fight_go)) *((unsigned char*)pl + 0x698) = 1;
        if (g_start_others < 100 && !tg && !ret_fresh && readable(pl, 0x800) && !PB(pl, 0x698) && !(PB(pl, 0x66a) & 1) && !fight_starter(pl) && rnd(100) >= (unsigned)(g_fight_go > 100 ? g_start_others * g_fight_go / 100 : g_start_others)) *((unsigned char*)pl + 0x698) = 1;   /* grinders and power forwards answer, they seldom go looking for one; after something dirty tonight (ret_fresh) anybody may */
        if (!tg && readable(pl, 0x800) && !PB(pl, 0x698) && (ff_stop(pl) || ff_look(pl, ret_fresh))) *((unsigned char*)pl + 0x698) = 1;
        if (g_chal_pct > 100 && !tg && !g_acc_pl && readable(pl, 0x800) && !g_w_susp && !(PB(pl, 0x66a) & 1)) { unsigned short* ag = (unsigned short*)((char*)pl + 0x710); unsigned v = (unsigned)*ag * (unsigned)g_chal_pct / 100u; if (v > 900) v = 900;   /* the one thinking about starting something: the engine asks for an Aggression roll; lift it a little so it is not only the 18+ Aggression players who ever start one */
            if (v > *ag) { g_acc_pl = pl; g_acc_orig = *ag; *ag = (unsigned short)v; } }
        if (g_cool_pct < 100 && tg && !g_cool_pl && readable(pl, 0x800) && !g_w_susp) {   /* challenged: the engine lets him keep his cool on a Temperament roll (about 4 in 5 do). Shade that roll; hot-heads still accept most, calm players least */
            unsigned short* tp = (unsigned short*)((char*)pl + 0x714); unsigned pct = (unsigned)g_cool_pct;
            if (g_heat_on && g_ret_now > 100) { void* eng = *(void**)((char*)pl + 0x24); unsigned age;   /* he did something to the challenger's club tonight: walking away from that is much harder */
                if (inc_find(eng, person_id(pl), club_id(tg), &age)) { inc_t* rr = inc_rec(eng, person_id(pl), club_id(tg)); pct = pct * 100u / level_lift(rr, age); g_ret_answers++; }
                else if (pl == g_step_c) pct = pct * 100u / (unsigned)g_ret_now; }   /* stepping in for a teammate is not a moment for keeping cool */
            g_cool_pl = pl; g_cool_orig = *tp; *tp = (unsigned short)((unsigned)*tp * pct / 100u); }
        if (g_accept_pct != 100 && tg && readable(pl, 0x800) && !g_w_susp) { unsigned short* ag = (unsigned short*)((char*)pl + 0x710); unsigned v = (unsigned)*ag * (unsigned)g_accept_pct / 100u; if (v > 900) v = 900;
            if (v > *ag) { g_acc_pl = pl; g_acc_orig = *ag; *ag = (unsigned short)v; } }
        if (g_heat_on && !tg && readable(pl, 0x800)) { void* eng = *(void**)((char*)pl + 0x24); int my = club_id(pl), t = PB(pl, 0x664);
            if (my >= 0 && readable(eng, 0x2600)) { void* best = 0; float bh = 18.0f;
                for (int i = 1; i < 6; i++) { void* o = *(void**)((char*)eng + 0x24c8 + 0x18 * (t ? 0 : 1) + 4 * i); if (!readable(o, 0x800)) continue; int pest = PS(o, 0x712) + PS(o, 0x706) - 560; if (pest < 0) pest = 0;   /* agitators and dirty players get under people's skin: they are picked out sooner */
                    float h = mem_team_vs_player(&g_mem, my, person_id(o)) + mem_pair_heat(&g_mem, person_id(pl), person_id(o)) * 0.5f + mem_dirty_rep(&g_mem, person_id(o)) * 0.3f + (float)pest * 0.04f; if (h > bh) { bh = h; best = o; } }
                if (best) { *(void**)((char*)pl + 0x68c) = best; g_heat_steer++; } } }
        if (!tg) camp_pick(pl);
        if (g_will_pct != 100 && readable(pl, 0x800)) { will_scale_onice(*(void**)((char*)pl + 0x24)); will_scale_player(pl); will_scale_player(tg); }
        if (g_heat_on && !tg && g_ret_now > 100 && !g_ret_pl && !g_w_susp && readable(pl, 0x800) && !(PB(pl, 0x66a) & 1)) { void* eng = *(void**)((char*)pl + 0x24); int my = club_id(pl), t = PB(pl, 0x664);
            if (my >= 0 && readable(eng, 0x2600)) { void* off = 0; unsigned best = 0xffffffffu;   /* is somebody out there who did something to my team tonight? */
                for (int i = 1; i < 6; i++) { void* o = *(void**)((char*)eng + 0x24c8 + 0x18 * (t ? 0 : 1) + 4 * i); unsigned age; if (readable(o, 0x800) && inc_find(eng, person_id(o), my, &age) && age < best) { best = age; off = o; } }
                if (off && !ret_fresh) { inc_t* ro = inc_rec(eng, person_id(off), my); if (!fe_may(pl, off, ro ? ro->vic : -1, best >= 300)) off = 0; }   /* somebody else on the ice sees to him */
                if (off) { inc_t* rr = inc_rec(eng, person_id(off), my); unsigned lp = level_lift(rr, best); if (g_fe_ans) lp = best < 300 ? lp * 2 : lp * 4 / 5;   /* the right man rather goes now than two periods later (fightlead.inc) */
                    if (!g_offf_pl && ret_fresh) { short mine = PS(pl, 0x6fe), his = PS(off, 0x6fe);   /* the engine will not let a tough player pick out somebody far below (or above) his own Fighting. After what this one did that courtesy is off: for this one look he counts as a fair match. Whether he then goes is still his decision. */
                        if (his * 2 < mine || his > mine * 3 / 2) { g_offf_pl = off; g_offf_orig = his; g_offf_set = mine; *(short*)((char*)off + 0x6fe) = mine; g_offf_n++; } }
                    *(void**)((char*)pl + 0x68c) = off; unsigned short* w = (unsigned short*)((char*)pl + 0x716); unsigned v = (unsigned)*w * lp / 100u; if (v > 2700) v = 2700;
                    if (v > *w) { g_ret_pl = pl; g_ret_orig = *w; *w = (unsigned short)v; g_ret_set = (unsigned short)v; g_ret_lifts++; }
                    unsigned short* ag = (unsigned short*)((char*)pl + 0x710); unsigned base = (g_acc_pl == pl) ? g_acc_orig : *ag; unsigned av = base * lp / 100u; if (av > 900) av = 900;   /* and the Aggression roll that goes with it */
                    if (av > *ag && (g_acc_pl == pl || !g_acc_pl)) { if (!g_acc_pl) { g_acc_pl = pl; g_acc_orig = *ag; } *ag = (unsigned short)av; } } } }
        if (tg && readable(pl, 0x800) && readable(tg, 0x800)) { g_fd_target++;
            if (g_log && g_res) fprintf(g_log, "FDT p=%d/%d st=%d dirt=%d brav=%d aggr=%d agit=%d temp=%d fight=%d sport=%d | t=%d/%d fight=%d ret=%08x\n",
                PB(pl,0x664), PB(pl,0x665), PI(pl,0x740), PS(pl,0x706), PS(pl,0x708), PS(pl,0x710), PS(pl,0x712), PS(pl,0x714), PS(pl,0x716), PS(pl,0x71a),
                PB(tg,0x664), PB(tg,0x665), PS(tg,0x716), ctx[9]);
            if (g_log && g_res) { void* eng = *(void**)((char*)pl + 0x24); signed char* tr = readable(eng, 0x2600) ? *(signed char**)((char*)eng + 0x24f8 + 4 * (PB(pl,0x664) ? 1 : 0)) : 0;
                fprintf(g_log, "FDX pid=%d tid=%d F=%d tF=%d fought=%d tfought=%d team0e=%d anger=%d\n", person_id(pl), person_id(tg), PS(pl,0x6fe), PS(tg,0x6fe), PB(pl,0x78e), PB(tg,0x78e), readable(tr, 32) ? tr[14] : -99, readable(tr, 32) ? tr[13] : -99); } }
        break; }
    case H_FIZZLE: {
        void* pl = (void*)ctx[2]; if (!readable(pl, 0x800)) break;
        void* tg = *(void**)((char*)pl + 0x694); if (!readable(tg, 0x800)) break;
        void* eng = *(void**)((char*)pl + 0x24);
        int dup = 0; for (int k = 0; k < g_scrum_n; k++) { if (((g_scrum_a[k] == pl && g_scrum_b[k] == tg) || (g_scrum_a[k] == tg && g_scrum_b[k] == pl)) && g_game_events - g_scrum_at[k] < 150) dup = 1;
            if (g_scrum_a[k] == pl) dup = 1; }   /* the same player squaring off and being turned down again is not shown a second time in a game (one heavyweight was producing five scrum lines a night) */
        if (g_log) fprintf(g_log, "FIZZLE p=%d/%d t=%d/%d st=%d tst=%d dup=%d\n", PB(pl,0x664), PB(pl,0x665), PB(tg,0x664), PB(tg,0x665), PI(pl,0x740), PI(tg,0x740), dup);
        if (dup) break;
        int k = g_scrum_n < 8 ? g_scrum_n++ : (int)(g_game_events % 8); g_scrum_a[k] = pl; g_scrum_b[k] = tg; g_scrum_at[k] = g_game_events;
        if (g_scrums) { g_scrum_fired++; int done = 0;
            int recent_hit = g_hit_eng == eng && g_game_events - g_hit_at < 60 && g_hit_by && (g_hit_by == pl || g_hit_by == tg);
            unsigned ia = 0, ib = 0; int dp = inc_find(eng, person_id(pl), club_id(tg), &ia), dt = inc_find(eng, person_id(tg), club_id(pl), &ib);
            if ((dp && ia < 150) || (dt && ib < 150)) { int off_pl = dp && ia < 150 && (!(dt && ib < 150) || ia <= ib); done = fire_pool(eng, "MOD_SCRUM_AFTER_DIRTY_PLAY", off_pl ? pl : tg, off_pl ? tg : pl); }   /* p1 = the one who did it */
            else if (recent_hit && rnd(100) < 70) done = fire_pool(eng, "MOD_SCRUM_AFTER_BIG_HIT", g_hit_by, g_hit_by == pl ? tg : pl);   /* p1 = the hitter */
            else if (rnd(100) < 35) done = fl_declined(eng, tg, pl) || fire_pool(eng, "MOD_FIGHT_DECLINED", tg, pl);                                  /* p1 = the one who would not go */
            if (!done) fire_event(eng, 8412, pl, tg); dy_declined(eng, pl, tg); }
        break; }
    case H_VARIANT: {
        unsigned char* h = (unsigned char*)ctx[2]; unsigned ebp = ctx[3];
        if (!readable(h, 0xbbe0 + 30 * 24) || !readable((void*)ebp, 16)) break;
        int id = *(int*)(ebp + 8) & 0xffff; int want = -1;
        if (g_ovr_variant >= 0 && id == (g_ovr_id & 0xffff)) want = g_ovr_variant;
        else if (g_test_variant >= 0 && id == 8000 + g_test_event) want = g_test_variant;
        int idx = *(short*)(h + 0xbb8e); if (idx < 0 || idx >= 30) break;
        if (want < 0) { int e = id - 8000; if (e < 0 || e >= 445 || g_ev_orig[e] <= 0) break;
            short* v = (short*)(h + idx * 24 + 0xbbd2); if (*v >= 0 && *v < g_ev_orig[e]) break;
            *v = (short)say_rnd(g_ev_orig[e]); break; }
        unsigned short cnt = *(unsigned short*)((char*)g_exe_base + 0x131198C + (id - 8000) * 20);   /* variants loaded for this event */
        if (want >= cnt) { if (g_log) fprintf(g_log, "VARIANT skip ev=%d want=%d have=%d\n", id - 8000, want, cnt); break; }
        *(short*)(h + idx * 24 + 0xbbd2) = (short)want; g_ovr_done++;
        if (g_ovr_engine_owned) { g_ovr_engine_owned = 0; g_ovr_id = g_ovr_variant = -1; }
        if (g_log && g_res) fprintf(g_log, "VARIANT ev=%d set=%d of %d\n", id - 8000, want, cnt);
        break; }
    case H_ENGSETUP: {   /* the engine has just set its own league roughness (+0x17F9) and fight level (+0x17FA) */
        unsigned char* eng = (unsigned char*)ctx[2]; if (!readable(eng, 0x2600)) break;
        short* comp = *(short**)(eng + 0x17bc); int id = readable(comp, 0x80) ? comp[0] : -1; g_cur_comp = id;
        if (g_log && id >= 0 && id < 8192 && !(g_comp_seen[id] & 1)) { g_comp_seen[id] |= 1;
            fprintf(g_log, "COMP id=%d rough=%d fightlvl=%d quick=%d raw=", id, eng[0x17f9], eng[0x17fa], eng[0x2600]);
            for (int i = 0; i < 0x60; i++) fprintf(g_log, "%02x", ((unsigned char*)comp)[i]); fputc('\n', g_log); }
        if (id >= 0 && id < 8192 && g_ini[0]) { char key[32];
            if (!g_lg_loaded[id]) { g_lg_loaded[id] = 1;
                snprintf(key, sizeof key, "%d_fight_level", id); g_lg_fight[id] = (short)GetPrivateProfileIntA("league", key, -1, g_ini);
                snprintf(key, sizeof key, "%d_roughness", id);   g_lg_rough[id] = (short)GetPrivateProfileIntA("league", key, -1, g_ini);
                snprintf(key, sizeof key, "%d_fight_will_pct", id); g_lg_will[id] = (short)GetPrivateProfileIntA("league", key, -1, g_ini);
                snprintf(key, sizeof key, "%d_cool_pct", id); g_lg_cool[id] = (short)GetPrivateProfileIntA("league", key, -1, g_ini);
                snprintf(key, sizeof key, "%d_challenge_pct", id); g_lg_chal[id] = (short)GetPrivateProfileIntA("league", key, -1, g_ini);
                league_fight_defaults(comp_uid_by_index(id), &g_lg_will[id], &g_lg_cool[id], &g_lg_chal[id]); }
            g_cool_pct = (g_lg_cool[id] >= 30 && g_lg_cool[id] <= 100) ? g_lg_cool[id] : g_base_cool;   /* lower leagues: players keep their cool less often and pick fights more readily */
            g_chal_pct = (g_lg_chal[id] >= 100 && g_lg_chal[id] <= 400) ? g_lg_chal[id] : g_base_chal;
            if (g_lg_fight[id] >= 0 && g_lg_fight[id] <= 127) eng[0x17fa] = (unsigned char)g_lg_fight[id];
            if (g_lg_rough[id] >= 0 && g_lg_rough[id] <= 127) eng[0x17f9] = (unsigned char)g_lg_rough[id];
            g_will_pct = (g_lg_will[id] > 0) ? g_lg_will[id] : g_base_will_pct; }
        if (!eng[0x2600]) { unsigned char* fx = *(unsigned char**)(eng + 0x17BC); g_fight_go = fx && readable(fx, 0x60) ? fg_go(fx) : 100; }
        break; }
    case H_ASSESS: {   /* a minor is being written up: the engine's stick-foul names are from another era, so some are re-named to today's mix */
        if (dg_assess(a)) break;   /* a goalie who stays in the game after a fight */
        tg_assess(a); if (pest_assess(a)) { stat2_pen(a); break; }
        if (g_log && g_game_detailed && (a[2] & 0xff) != 2) fprintf(g_log, "ASSESS type=%u min=%u ret=%08x\n", a[1] & 0xff, a[2] & 0xff, ctx[9] - (unsigned)g_exe_base + 0x400000);
        if (dy_assess(a)) { stat2_pen(a); break; }
        if (!g_relabel || !g_game_detailed || (a[2] & 0xff) != 2) { stat2_pen(a); break; }
        unsigned t = a[1] & 0xff, r = rnd(100), n = t;
        if (t == 8) n = r < 30 ? 16 : r < 65 ? 27 : 8;          /* cross-checking -> high-sticking 30%, tripping 35% */
        else if (t == 19) n = r < 15 ? 27 : r < 30 ? 21 : 19;   /* hooking -> tripping 15%, interference 15% */
        else if (t == 17) n = r < 45 ? 21 : 17;                 /* holding -> interference 45% */
        if (n != t) { a[1] = (a[1] & ~0xffu) | n; g_relabeled++; } stat2_pen(a);
        break; }
    case H_SKILL: {   /* a skater's in-match skill value is about to be stored (ecx = value, edi = the player). The engine turns attribute gaps into results too strongly:
                         first lines outscore third lines 2 to 1 at 5v5 (real about 1.4 to 1). skill_spread_pct pulls every skater skill toward skill_spread_center. */
        if (g_skill_spread != 100 || g_role_spread > 0 || g_skill_spread_fd >= 0 || g_skv_n > 1) { void* pl = (void*)ctx[1]; if (pl && readable(pl, 0x830) && !(*((unsigned char*)pl + 0x66a) & 1) && pl_pos(pl) != 2) { int v = (int)(ctx[7] & 0xffff);
            if (v >= 50 && v <= 700) { int sp = g_skill_spread, fd = g_skill_spread_fd; if (g_skv_n > 1) { void* e = *(void**)((char*)pl + 0x24); int q = e ? skv_slot(e) : -1; if (q >= 0) { if (g_skv[q].used) { g_skv[q].used = 0; g_skv[q].v = (signed char)rnd((unsigned)g_skv_n); } int k = g_skv[q].v; sp = g_skv_sp[k]; fd = g_skv_fd[k]; } }
                if (fd >= 0 && pl_pos(pl) == 0 && readable((void*)(ctx[3] + 0xc), 1)) { int di = *(signed char*)(ctx[3] + 0xc);   /* a forward's own-end skills (anticipation, positioning, checking, stick checks): first lines gave up far less than real ones do */
                    if (di == 13 || di == 15 || di == 17 || di == 19 || di == 21 || di == 22 || di == 24) sp = fd; }
                int nv = g_skill_center + (v - g_skill_center) * sp / 100;
                if (g_role_spread > 0 && readable((void*)(ctx[3] + 0xc), 1)) { int idx = *(signed char*)(ctx[3] + 0xc);   /* shooter-or-passer balance: a forward's shooting skills are pulled part of the way toward his own passing skill, so the choice to shoot or pass depends less on which of the two the database rated higher */
                    if ((idx == 3 || idx == 4 || idx == 5 || idx == 8) && pl_pos(pl) == 0) { unsigned* st = staff_of(pl); unsigned char* pd = readable(st, 0x84) ? (unsigned char*)st[9] : 0;
                        if (readable(pd, 0x68)) { int ps = (signed char)pd[65]; if (ps >= 20 && ps <= 100) { int P = ps * 4 + 100; P = g_skill_center + (P - g_skill_center) * g_skill_spread / 100; nv += (P - nv) * g_role_spread / 100; } } } }
                if (nv < 50) nv = 50; ctx[7] = (ctx[7] & 0xffff0000u) | (unsigned)nv; g_skill_n++; } } }
        break; }
    case H_SHIFT: {   /* the shift length for this line change has just been set (edi = the team) */
        unsigned char* tm = (unsigned char*)ctx[1]; if (!readable(tm, 0x680)) break;
        int line = (signed char)tm[0x678]; if (line < 0 || line > 3) break;
        short* len = (short*)(tm + 0x672); if (*len <= 0 || *len > 120) break;
        int f = g_shift_pct[line];
        if (line == 0 && g_shift_star_ca > g_shift_star_lo && g_shift_star_pct != f && !human_bench(tm)) {   /* how good is the best forward this team dressed tonight? worked out once a game for each side */
            static void* c_eng[2]; static unsigned c_game[2]; static int c_ca[2]; void* eng = *(void**)(tm + 0x24); int side = -1; if (readable(eng, 0x2600)) for (int t = 0; t < 2; t++) { unsigned char* rec = *(unsigned char**)((char*)eng + 0x24f8 + 4 * t); if (rec && (rec + 0x28 == tm || rec == tm)) side = t; }
            if (side >= 0) { g_shift_star_hit++; if (1) { int best = 0; for (int i = 3; i <= 22; i++) { void* q = roster_at(eng, side, i); if (!q || pl_pos(q) != 0) continue; int ca = pl_ca(q, 0); if (ca > best) best = ca; }
                    if (best > 0) { c_eng[side] = eng; c_game[side] = g_games; } c_ca[side] = best; }
                int ca = c_ca[side]; if (ca > g_shift_star_lo) g_shift_star_app++; if (ca >= g_shift_star_ca) f = g_shift_star_pct; else if (ca > g_shift_star_lo) f = f + (g_shift_star_pct - f) * (ca - g_shift_star_lo) / (g_shift_star_ca - g_shift_star_lo); f += gs_shift(eng, side); } }
        if (line && !human_bench(tm)) { unsigned char* e = *(unsigned char**)(tm + 0x24); if (readable(e, 0x2600)) for (int s = 0; s < 2; s++) { unsigned char* rec = *(unsigned char**)(e + 0x24f8 + 4 * s); if (rec && (rec + 0x28 == tm || rec == tm)) { f -= gs_short(e, s, line); if (f < 45) f = 45; } } }
        if (f != 100) { int nl = (*len * f + 50) / 100; if (nl < 10) nl = 10; if (nl > 150) nl = 150; *len = (short)nl; }
        g_shift_n[line]++; g_shift_sum[line] += (unsigned)*len;
        break; }
    case H_PULL: {   /* trailing in the third: the engine works out when this coach pulls his goalie (in half-minutes played, 36 = 18:00 played, give or take the coach) and only does it when down by one, two for a few aggressive coaches. Real coaches pull earlier now, earlier still the more goals they are down. The coach's own spread is kept. */
        if (!g_pull_on) break; unsigned char* st = (unsigned char*)(ctx + 9); int mine = (signed char)st[0x17], opp = (signed char)st[0x18], d = opp - mine;
        unsigned char* pe = (unsigned char*)ctx[1]; int po = readable(pe, 0x2600) && (pe[0x17b2] >= 10 || !(pe[0x17b8] & 0x40));   /* playoff game: 20-minute overtime (+0x17B2) and no shootout flag (+0x17B8 bit 0x40) - every playoff game is must-win, so coaches go earlier and even three down */
        if (d < 1 || d > (po ? g_pull_maxdown_po : g_pull_maxdown)) break;
        int T = (signed char)(ctx[7] & 0xff), coach = T - 36, nt = g_pull_base + coach * g_pull_coach / 100 - g_pull_goal * (d - 1) - (po ? g_pull_po : 0); if (nt < 20) nt = 20; if (nt > 39) nt = 39; if (po) g_pull_poset++;
        ctx[7] = (ctx[7] & ~0xffu) | (unsigned)(nt & 0xff); if ((signed char)st[0x1c] < d) st[0x1c] = (unsigned char)d; g_pull_set++; break; }
    case H_SHOT: {   /* the puck has just been given its direction. Some shots now miss the net, more often for poor shooters. */
        if (!g_game_detailed) break;
        unsigned char* eng = (unsigned char*)ctx[8]; void* sh = (void*)ctx[2]; if (!readable(eng, 0x2600) || !readable(sh, 0x800)) break;
        int type = *(int*)(eng + 0xae8);
        rx_release(eng, sh, type);
        if (g_log) { int side = eng[0x173a] ? (PB(sh, 0x664) != 0) : !PB(sh, 0x664); int gx = *(int*)(eng + 0x1838 + 4 * side), gy = *(int*)(eng + 0x181c);
            double dx = (double)(gx - PI(sh, 0x10)), dy = (double)(gy - PI(sh, 0x14)); int dist = (int)sqrt(dx * dx + dy * dy); int pos = pl_pos(sh);
            if (!g_ss_gx_logged) { g_ss_gx_logged = 1; fprintf(g_log, "GOALXY x0=%d x1=%d y=%d shooter=%d,%d dist=%d\n", *(int*)(eng + 0x1838), *(int*)(eng + 0x183c), gy, PI(sh, 0x10), PI(sh, 0x14), dist); }
            if (pos == 0 || pos == 1) { g_ss_shots[pos][dist_bucket(dist)]++; if (type >= 400 && type < 416) g_ss_type[pos][type - 400]++; }
            g_ss_last = sh; g_ss_dist = dist; g_ss_type_last = type; g_ss_pos = pos; }
        if (type >= 400 && type < 416) {   /* the value the goalie has to beat (eng+0xAE4, from the shooter's skill for this shot). Point shots and one-timers were saved far too often (98-99% of those on target). */
            short* gv = (short*)(eng + 0xae4); int pct = (type == 405) ? g_val_slap : (type == 413 || type == 414) ? g_val_onetimer : (type == 412) ? g_val_deflect : (type == 406) ? g_val_wrist : 100;
            if (pct != 100 && *gv > 0) { int nv = *gv * pct / 100; if (nv > 30000) nv = 30000; *gv = (short)nv; }
            if (*gv > 0) { g_ss_vsum[type - 400] += (unsigned)*gv; g_ss_vn[type - 400]++; }
            if (g_log && g_res && g_raw_n < 6000) { int side = eng[0x173a] ? (PB(sh, 0x664) != 0) : !PB(sh, 0x664); g_raw_pend = 1; g_raw_x = PI(sh, 0x10); g_raw_y = PI(sh, 0x14); g_raw_h = *(short*)(eng + 0x1fe0); g_raw_d = *(short*)(eng + 0xad8); g_raw_e = *(short*)(eng + 0xada); g_raw_t = type; g_raw_gx = *(int*)(eng + 0x1838 + 4 * side); g_raw_pos = pl_pos(sh); g_raw_spd = *(int*)(eng + 0x1fdc); }
            g_vo_type = type == 405 ? 0 : (type == 413 || type == 414) ? 1 : type == 412 ? 2 : -1; g_vo_bucket = *gv <= 0 ? 0 : *gv < 400 ? 0 : *gv < 700 ? 1 : *gv < 1000 ? 2 : *gv < 1400 ? 3 : *gv < 2000 ? 4 : 5; g_vo_pending = g_vo_type; }
        int miss_far = 0; if (g_miss_far > 0 && goalie_on(eng, (PB(sh, 0x664) & 1) ^ 1)) { int side = eng[0x173a] ? (PB(sh, 0x664) != 0) : !PB(sh, 0x664);   /* never at an empty net */ double dx = (double)(*(int*)(eng + 0x1838 + 4 * side) - PI(sh, 0x10)), dy = (double)(*(int*)(eng + 0x181c) - PI(sh, 0x14)); if (dx * dx + dy * dy >= (double)g_far_dist * g_far_dist) miss_far = g_miss_far; }
        if (!g_miss_pct && !miss_far) break; if (!(type >= 405 && type <= 408) && type != 413 && type != 414) break;
        g_shot_n++; int attr = 50; unsigned* st = staff_of(sh);
        if (readable(st, 0x84)) { unsigned char* pd = (unsigned char*)st[9]; if (readable(pd, 0x68)) attr = pd[(type == 405 || type == 413 || type == 414) ? 72 : 80]; }
        if (attr > 100) attr = 100;
        unsigned chance = (unsigned)((g_miss_pct + miss_far) * (100 + g_miss_skew - attr * 2 * g_miss_skew / 100)); if (miss_far) g_far_missed++; chance = chance * lgx_miss(eng) / 100;        /* in 1/10000: base% x (1+skew .. 1-skew); skew 60 made stars shoot 18-22% */
        if (rnd(10000) >= chance) break;
        int delta = (25 + (int)rnd(16)) * (rnd(2) ? 1 : -1);
        short* h1 = (short*)(eng + 0x1fe0); short* h2 = (short*)(eng + 0xad8); int h = *h1 + delta; while (h < 0) h += 360; while (h >= 360) h -= 360;
        *h1 = (short)h; *h2 = (short)h; g_miss_n++; rx_missed();
        g_wide_sh = sh; g_wide_eng = eng; g_wide_at = g_game_events;      /* the line is shown only once we see the puck was not blocked, saved or scored */
        break; }
    case H_DAMAGE: {
        void* v = (void*)a[2]; void* at = (void*)a[3];
        if (g_heat_on && g_game_detailed && readable(v, 0x800) && readable(at, 0x800) && (int)a[1] > 50) { void* eng = *(void**)((char*)v + 0x24); int act = PI(at, 0x740), day = game_day(eng);
            if (act < 1000 && day && PB(v, 0x664) != PB(at, 0x664)) { int dirty = (act >= 500 && act <= 509) || (act >= 603 && act <= 607); int imp = (int)a[1];
                int type = dirty ? (imp > 80 ? MT_INJURY_SEVERE_DIRTY : MT_INJURY_DIRTY) : MT_INJURY_CLEAN;
                if (dirty) { g_inc_act_pl = at; g_inc_vic_pl = v; }
                mem_add_g(eng, type, person_id(at), person_id(v), club_id(at), club_id(v), day, 0, 0, PB(eng, 0x1807), grudge_of(v)); g_mem_dirty = 1; g_heat_recs++; g_inc_act_pl = g_inc_vic_pl = 0;
                if (dirty) anger_add(eng, PB(v, 0x664), imp > 80 ? 6 : 3);
                if (g_log) fprintf(g_log, "HEAT hurt victim=%d by=%d act=%d impact=%d dirty=%d\n", person_id(v), person_id(at), act, imp, dirty); } }
        if (g_log && g_res && readable(v, 0x800)) {
            fprintf(g_log, "DMG part=%d impact=%d victim=%d/%d health=%d hurt=%d state=%d", (signed char)a[0], (signed char)a[1], PB(v,0x664), PB(v,0x665), PS(v,0x6e8), PB(v,0x6ee), PI(v,0x740));
            if (readable(at, 0x800)) fprintf(g_log, " attacker=%d/%d astate=%d adirt=%d", PB(at,0x664), PB(at,0x665), PI(at,0x740), PS(at,0x706));
            fprintf(g_log, " ret=%08x\n", ctx[9]); }
        break; }
    case H_CONTACT: {
        unsigned code = a[0]; if (code < 1200) g_contact[code]++; g_hit_att = (void*)a[2];
        if (g_heat_on && g_game_detailed && code >= 603 && code <= 607 && readable((void*)a[1], 0x800) && readable((void*)a[2], 0x800) && PB(a[1], 0x664) != PB(a[2], 0x664)) {
            g_pd_att = (void*)a[2]; g_pd_vic = (void*)a[1]; g_pd_eng = (void*)ecx; g_pd_at = g_game_events; g_pd_code = (int)code; }
        break; }
    case H_TRADEVAL: {   /* log only: the AI is valuing one player in a trade (TRANSFER_OFFER, 0x9AB490). Nothing is changed. */
        static unsigned tv_n; tv_n++;
        if (g_log && (tv_n <= 3)) { unsigned id[4] = {0,0,0,0}; int i; for (i = 0; i < 4; i++) if (a[i] > 0x10000 && readable((void*)a[i], 12)) id[i] = *(unsigned*)(a[i] + 8);
            fprintf(g_log, "TV n=%u this=%08x a=%08x/%08x/%08x/%08x/%08x/%08x id8=%u/%u/%u/%u\n", tv_n, ecx, a[0], a[1], a[2], a[3], a[4], a[5], id[0], id[1], id[2], id[3]); fflush(g_log); }
        break; }
    case H_TRADEDONE: {   /* log only: a trade is being carried out. a[0] = the offer (0x54 bytes): clubs at +0x1C / +0x20, type +0x34, lists of players +0x08, cash +0x0C, picks +0x10, rights +0x14 ({count, head@+4}; node {obj@+0, next@+8}) */
        unsigned char* of = (unsigned char*)a[0]; if (of && readable(of, 0x54)) { td_done(of); ret_commit(of); protect_trade(of); recap_trade(of); { void tree_trade(unsigned char*); tree_trade(of); } } if (!g_log || !of || !readable(of, 0x54)) break;
        fprintf(g_log, "TRADE id=%u type=%d recv=%d prop=%d", *(unsigned*)(of + 0x38), of[0x34], *(int*)(of + 0x1c), *(int*)(of + 0x20));
        { static const int LO[4] = {0x08, 0x10, 0x14, 0x0c}; static const char* LN[4] = {"P", "K", "R", "C"}; int li;
          for (li = 0; li < 4; li++) { unsigned char* lst = *(unsigned char**)(of + LO[li]); if (!lst || !readable(lst, 8)) continue; unsigned char* nd = *(unsigned char**)(lst + 4); int guard = 0;
            while (nd && readable(nd, 12) && guard++ < 24) { unsigned char* ob = *(unsigned char**)nd; if (ob && readable(ob, 0x20)) {
                    if (li == 1) fprintf(g_log, " K[%d>%d orig=%d rd=%d yr=%d]", *(int*)(ob + 4), *(int*)(ob + 8), *(int*)(ob + 0x10), ob[0x14], *(unsigned short*)(ob + 0x1c));
                    else fprintf(g_log, " %s[%d>%d id=%d x=%d]", LN[li], *(int*)(ob + 4), *(int*)(ob + 8), *(int*)(ob + 0x10), *(int*)(ob + 0xc)); }
                nd = *(unsigned char**)(nd + 8); } } }
        fprintf(g_log, "\n"); { void audit_trade(unsigned char*); audit_trade(of); } fflush(g_log);
        break; }
    case H_PLAYER_UPDATE: {
        if (!g_dump_on) break;
        void* pl = (void*)ecx; int i; g_updates_since_setup = 1;
        for (i = 0; i < g_nseen; i++) if (g_seen[i] == pl) break;
        if (i == g_nseen && g_nseen < MAXSEEN) {
            g_seen[g_nseen++] = pl;
            dump("PLY0", pl, 0x800);
            if (readable(pl, 0x800)) dump_pointees("PPTR", (unsigned*)pl, 0x40 / 4, 0x100);
        }
        break; }
    case H_SETUP_FROM_STAFF: {
        if (g_cur_n < 160 && a[0] > 0x10000) g_cur_roster[g_cur_n++] = a[0];
        if (a[0] > 0x10000 && ecx > 0x10000) { int i = g_pm_n & (MAXPM - 1); g_pm_pl[i] = (void*)ecx; g_pm_st[i] = (unsigned*)a[0]; g_pm_n++; star_note((void*)ecx, (unsigned*)a[0]); fr_reset((void*)ecx); if (g_pm_n >= 2 * MAXPM) g_pm_n -= MAXPM; }
        if (g_updates_since_setup) { g_updates_since_setup = 0; g_nseen = 0; g_engine_seen = NULL; if (g_log) fprintf(g_log, "NEWGAME\n"); }
        if (!g_dump_on) break;
        if (g_log) fprintf(g_log, "SETUP this=%08x a=%08x %08x %08x %08x\n", ecx, a[0], a[1], a[2], a[3]);
        for (int k = 0; k < 2; k++) {
            const unsigned* st = (const unsigned*)a[k];
            if (readable(st, 0x140)) { dump(k ? "STF1" : "STF0", st, 0x140); dump_pointees("SPTR", st, 0x140 / 4, 0x100); }
        }
        break; }
    case H_ADD_INJURY: {
        if (g_log) { int k = st_find(a[2]); int known = (k >= 0 && g_st_ptr[k] == a[2]);
            fprintf(g_log, "INJURY type=%d staff=%08x known=%d det=%d gamesago=%d ret=%08x\n", (int)a[0], a[2], known, known ? g_st_det[k] : -1, known ? g_detidx - g_st_game[k] : -1, ctx[9]); }
        for (int k = 0; k < 4; k++) if (readable((void*)a[k], 0x140)) dump("INJA", (void*)a[k], 0x140);
        break; }
    }
    if (g_flush && g_log) fflush(g_log);
    if (id >= 0 && id < 16) { g_obs_cyc[id] += __rdtsc() - obs_t0; g_obs_cnt[id]++; }
    LeaveCriticalSection(&g_cs);
}

/* change one 32-bit constant inside the game's code, only if the bytes around it are exactly what v1.5.0 has */
static int patch_imm32(unsigned char* base, unsigned rva, unsigned char opcode, unsigned expect, unsigned value, const char* what) {
    unsigned char* t = base + rva; unsigned cur; DWORD old;
    if (t[0] != opcode) { logf_("patch %s: opcode mismatch, skipped", what); return 0; }
    memcpy(&cur, t + 1, 4); if (cur != expect) { logf_("patch %s: found %u, expected %u, skipped", what, cur, expect); return 0; }
    if (value == expect) return 1;
    if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(t + 1, &value, 4); VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5);
    logf_("patch %s: %u -> %u", what, expect, value); return 1;
}

/* v0.86 coach style -> tactics (engine fix). INGAME_COACH::select_tactic 0xAF1590 scores each formation by how well its 10
   line sliders match the head coach's preferences, but the switch at 0xAF1E2E (jump table 0xAF2494) has no breaks, so sliders 1-9
   all read Directness. These stubs restore the designer's map: k1 Physical, k2 10-FreeRoles, k3 Physical, k4 Attacking,
   k5 Physical, k6 Directness, k7 Attacking, k8 Attacking, k9 Directness. Entry: esi=k, edx=coach staff data (0 = none), bl=0.
   Each stub sets bl = clamp(attr/5,1,20)-10 (or 10-clamp for k2) and jumps to the shared tail 0xAF2092. [tactics] coach_style_fix=1 */

static void* g_tac_tail;
#define TAC_STUB(name, off, inv) __attribute__((naked)) static void name(void) { __asm__ volatile( \
    "testl %%edx,%%edx\n\t jz 1f\n\t movsbl " #off "(%%edx),%%eax\n\t movl $5,%%ecx\n\t cltd\n\t idivl %%ecx\n\t" \
    "cmpl $1,%%eax\n\t jge 2f\n\t movl $1,%%eax\n" "2:\n\t cmpl $20,%%eax\n\t jle 3f\n\t movl $20,%%eax\n" "3:\n\t" \
    inv "1:\n\t jmp *%0\n\t" :: "m"(g_tac_tail)); }
#define TAC_NORM "subl $10,%%eax\n\t movb %%al,%%bl\n\t"
#define TAC_INV  "movl $10,%%ecx\n\t subl %%eax,%%ecx\n\t movb %%cl,%%bl\n\t"
TAC_STUB(tac_phys, 0x2d, TAC_NORM)
TAC_STUB(tac_free_inv, 0x1c, TAC_INV)
TAC_STUB(tac_att, 0x17, TAC_NORM)
TAC_STUB(tac_dir, 0x1a, TAC_NORM)
static void tactic_fix_install(unsigned char* base) {
    if (!g_ini[0] || !GetPrivateProfileIntA("tactics", "coach_style_fix", 1, g_ini)) { logf_("tactics coach style fix: off"); return; }
    unsigned char* jt = base + 0x6F2494; unsigned char* sw = base + 0x6F1E2E; static const unsigned char want[3] = { 0xFF, 0x24, 0xB5 };
    DWORD* e = (DWORD*)jt; DWORD exp[10] = { 0xAF1E35, 0xAF1EA5, 0xAF1ED9, 0xAF1F4A, 0xAF1FF2, 0xAF1F82, 0xAF205E, 0xAF1FBA, 0xAF202A, 0xAF1F12 };
    DWORD reloc = (DWORD)(base - 0x400000); int ok = memcmp(sw, want, 3) == 0;
    for (int i = 0; i < 10 && ok; i++) if (e[i] != exp[i] + reloc) ok = 0;
    if (!ok) { logf_("tactics coach style fix: table differs, skipped"); return; }
    g_tac_tail = base + 0x6F2092;
    void* nw[10] = { (void*)e[0], (void*)tac_phys, (void*)tac_free_inv, (void*)tac_phys, (void*)tac_att, (void*)tac_phys, (void*)tac_dir, (void*)tac_att, (void*)tac_att, (void*)tac_dir };
    DWORD old; if (!VirtualProtect(jt, 40, PAGE_EXECUTE_READWRITE, &old)) { logf_("tactics coach style fix: protect failed"); return; }
    for (int i = 1; i < 10; i++) e[i] = (DWORD)nw[i];
    VirtualProtect(jt, 40, old, &old); FlushInstructionCache(GetCurrentProcess(), jt, 40);
    logf_("patch coach style -> tactics (select_tactic switch 0xAF1E2E): OK");
}

/* v0.90 national teams (NATIONAL_STAFF_MAP.md): every nation appoints its GM per tournament and releases him after (patch A), employed NHL GMs and
   head coaches can be picked and accept their own senior national team (patch B) - a dual role, free again for the NHL season. [national] enabled */
static void national_install(unsigned char* base) {
    if (!g_ini[0] || !(g_nat_on = GetPrivateProfileIntA("national", "enabled", 1, g_ini))) { logf_("national team staff: stock"); return; }
    struct { unsigned va; int n; const char* o; const char* w; } P[6] = {
        {0x70B529, 2, "\x75\x0a", "\x90\x90"}, {0x907723, 6, "\x0f\x85\xf5\x01\x00\x00", "\x90\x90\x90\x90\x90\x90"}, {0x90AEDA, 2, "\x75\x06", "\x90\x90"},
        {0x90A38B, 6, "\x0f\x8c\xea\x05\x00\x00", "\xe9\xeb\x05\x00\x00\x90"}, {0x70AF49, 2, "\x74\x2b", "\x90\x90"}, {0x7102D2, 8, "\x8b\x47\x2c\xb9\x5e\x1a\x00\x00", "\xe9\x65\x00\x00\x00\x90\x90\x90"} };
    int stay = GetPrivateProfileIntA("national", "quick", 1, g_ini) != 0 && GetPrivateProfileIntA("intl", "selection", 1, g_ini) != 0;      /* natstaff.inc: he stays after the tournament (the USA and Canada: as in the game, a new one within three weeks) */
    int ok = 0; for (int i = 0; i < 6; i++) { unsigned char* t = base + (P[i].va - 0x400000); DWORD old; if (i == 2 && stay && memcmp(t, P[i].o, P[i].n) == 0) { ok++; continue; } if (memcmp(t, P[i].o, P[i].n) == 0 && VirtualProtect(t, P[i].n, PAGE_EXECUTE_READWRITE, &old)) { memcpy(t, P[i].w, P[i].n); VirtualProtect(t, P[i].n, old, &old); FlushInstructionCache(GetCurrentProcess(), t, P[i].n); ok++; } }
    if (ok != 6) g_nat_on = 0; logf_("patch national team staff (per-tournament GMs, NHL staff dual role): %d of 6", ok); }
static int patch_call(unsigned char* base, unsigned rva, unsigned expect_target_rva, void* to, const char* what) {
    unsigned char* t = base + rva; if (t[0] != 0xE8) { logf_("patch %s: not a call - skipped", what); return 0; }
    int rel; memcpy(&rel, t + 1, 4); if ((unsigned)((t + 5 + rel) - base) != expect_target_rva) { logf_("patch %s: unexpected target - skipped", what); return 0; }
    DWORD old; if (!VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    rel = (int)((unsigned char*)to - (t + 5)); memcpy(t + 1, &rel, 4); VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5);
    logf_("patch %s: OK", what); return 1; }
static int patch_imm8(unsigned char* base, unsigned rva, const unsigned char* pre, int npre, unsigned char expect, unsigned char value, const char* what) {
    unsigned char* t = base + rva; DWORD old;
    if (memcmp(t - npre, pre, npre) != 0 || *t != expect) { logf_("patch %s: bytes differ, skipped", what); return 0; }
    if (value == expect) return 1;
    if (!VirtualProtect(t, 1, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *t = value; VirtualProtect(t, 1, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 1);
    logf_("patch %s: %u -> %u", what, expect, value); return 1;
}
static int install(unsigned char* base, int id) {
    const hookdef* h = &HOOKS[id]; unsigned char* t = base + h->rva;
    if (memcmp(t, h->sig, 8) != 0) return 0;
    unsigned char* m = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!m) return 0;
    unsigned char* p = m;
    *p++ = 0x60; *p++ = 0x9C; *p++ = 0x54;                 // pushad; pushfd; push esp
    *p++ = 0x68; *(int*)p = id; p += 4;                    // push id
    *p++ = 0xE8; *(int*)p = (int)((unsigned char*)observer - (p + 4)); p += 4; // call observer
    *p++ = 0x83; *p++ = 0xC4; *p++ = 0x08;                 // add esp, 8
    *p++ = 0x9D; *p++ = 0x61;                              // popfd; popad
    memcpy(p, t, h->stolen); p += h->stolen;               // original prologue bytes
    *p++ = 0xE9; *(int*)p = (int)((t + h->stolen) - (p + 4)); p += 4; // jmp back
    DWORD old; if (!VirtualProtect(t, h->stolen, PAGE_EXECUTE_READWRITE, &old)) return 0;
    t[0] = 0xE9; *(int*)(t + 1) = (int)(m - (t + 5));
    for (int i = 5; i < h->stolen; i++) t[i] = 0x90;
    VirtualProtect(t, h->stolen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), t, h->stolen);
    return 1;
}

__declspec(dllexport) int EhmModernInit(void) { return 1; }

/* GAME::load has one call site: the certain sign that a career was really loaded */
void sln_reset(void);
static char __fastcall gload_wrap(void* game, void* edx, void* f) { typedef char (__fastcall *gl_fn)(void*, void*, void*); rc_forget(); char r = ((gl_fn)((char*)g_exe_base + 0x4AFCB0))(game, edx, f); rc_forget(); sln_reset(); dr_reset();
    career_new(g_seen_tag[0] ? g_seen_tag : "nosave", g_seen_old); if (g_log) fprintf(g_log, "GAMELOAD tag=%s id=%08x save=%u\n", g_save_tag, sf_id(), sf_count()); return r; }
/* save_game_data 0x979FD0(path in ecx; al = done). Both call sites: 0x8AEFED autosave and save, 0x8FC34E "Save As". The mod's files are written after it has succeeded */
static char __fastcall gsave_wrap(unsigned char** path, void* edx) { typedef char (__fastcall *gs_fn)(void*, void*); wchar_t w[600]; int n = 0; unsigned char* p = path && readable(path, 4) ? *path : 0;   /* the game's string: first byte 1 = length << 8 here and 16-bit text behind it, else plain text */
    if (p && readable(p, 4) && *p == 1) { int l = *(int*)p >> 8; if (l > 0 && l < 599 && readable(p + 4, 2 * l)) { memcpy(w, p + 4, 2 * l); n = l; } } else if (p) while (n < 599 && readable(p + n, 1) && p[n]) { w[n] = p[n]; n++; } w[n] = 0;
    { void tof_save(void); tof_save(); }   /* deskmail.inc: offers that wait for the morning */
    LARGE_INTEGER sv0, sv1, svf; QueryPerformanceCounter(&sv0); g_sf_wr[0] = 0; g_sf_in = 1; char r = ((gs_fn)((char*)g_exe_base + 0x579FD0))(path, edx); g_sf_in = 0; if (g_log && r) { WIN32_FILE_ATTRIBUTE_DATA fa; double mb = GetFileAttributesExW(w, GetFileExInfoStandard, &fa) ? (fa.nFileSizeHigh * 4294967296.0 + fa.nFileSizeLow) / 1e6 : 0; QueryPerformanceCounter(&sv1); QueryPerformanceFrequency(&svf); fprintf(g_log, "SAVEGAME the game's own part: %.0f ms, %.0f MB\n", (double)(sv1.QuadPart - sv0.QuadPart) * 1000.0 / svf.QuadPart, mb); }   /* ours comes after it: SAVED ms */ if (!g_sf_wr[0]) sf_name(w, g_sf_wr, g_sf_wro);   /* no .sav was seen being written: the name the game was given */
    if (r && g_sf_wr[0]) { rc_flush(); saves_written(g_sf_wr, g_sf_wro); } else if (g_log) fprintf(g_log, "GAMESAVE done=%d name=%s: nothing written\n", r, g_sf_wr); return r; }
BOOL WINAPI DllMain(HINSTANCE hi, DWORD reason, LPVOID r) {
    if (reason == DLL_PROCESS_DETACH) {
        if (g_log) { fprintf(g_log, "CONTACTHIST"); for (int i = 0; i < 1200; i++) if (g_contact[i]) fprintf(g_log, " %d:%u", i, g_contact[i]); fputc('\n', g_log);
            rst_dump(); logf_("shutdown, %u events seen, %u games", g_count, g_games); fclose(g_log); g_log = NULL; }
        if (g_dump) { fclose(g_dump); g_dump = NULL; }
        return TRUE;
    }
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(hi);
    if (gn_check() != GN_OK) return TRUE;      /* the loader has said why; here for anybody who loads this file by another way */
    InitializeCriticalSection(&g_cs);
    GetModuleFileNameA(NULL, g_dir, MAX_PATH);
    char* s = strrchr(g_dir, '\\'); if (s) s[1] = 0;
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%sehm_modern.ini", g_dir);
    g_log_events = GetPrivateProfileIntA("debug", "log_events", 1, path);
    g_aggr_boost = GetPrivateProfileIntA("tune", "aggr_boost", 0, path);
    g_aggr_cap = GetPrivateProfileIntA("tune", "aggr_cap", 45, path);
    g_will_pct = GetPrivateProfileIntA("tune", "fight_will_pct", 100, path); g_base_will_pct = g_will_pct; snprintf(g_ini, sizeof g_ini, "%s", path); g_res = GetPrivateProfileIntA("log", "research", 0, path) || GetPrivateProfileIntA("log", "research_lines", 0, path);
    g_scrums = GetPrivateProfileIntA("feature", "scrums", 0, path);
    g_flush = GetPrivateProfileIntA("debug", "flush", 0, path); pools_load(g_dir); fightstory_pools(g_dir);
    g_heat_on = GetPrivateProfileIntA("feature", "heat", 0, path);
    if (g_heat_on) mem_init(&g_mem); mem_index = g_ini[0] ? GetPrivateProfileIntA("speed", "heat_index", 1, g_ini) != 0 : 1;
    g_test_event = GetPrivateProfileIntA("test", "force_event", -1, path);
    g_test_variant = GetPrivateProfileIntA("test", "force_variant", -1, path);
    g_demo_scrum = GetPrivateProfileIntA("test", "demo_scrum", 0, path);
    g_brawl_text = GetPrivateProfileIntA("feature", "brawl_text", 0, path);
    g_will_cap = GetPrivateProfileIntA("tune", "fight_will_cap", 900, path);
    g_accept_pct = GetPrivateProfileIntA("tune", "fight_accept_pct", 100, path);
    g_chirps_on = GetPrivateProfileIntA("feature", "chirps", 0, path);
    g_miss_pct = GetPrivateProfileIntA("tune", "shot_miss_pct", 0, path);
    g_relabel = GetPrivateProfileIntA("penalty_mix", "relabel", 0, path);
    g_injctx_on = GetPrivateProfileIntA("feature", "injury_context", 0, path);
    g_cool_pct = GetPrivateProfileIntA("tune", "fight_cool_pct", 100, path); if (g_cool_pct < 30 || g_cool_pct > 100) g_cool_pct = 100; g_base_cool = g_cool_pct;
    g_start_others = GetPrivateProfileIntA("tune", "fight_start_others_pct", 35, path); if (g_start_others < 0 || g_start_others > 100) g_start_others = 100;
    g_chal_pct = GetPrivateProfileIntA("tune", "fight_challenge_pct", 100, path); if (g_chal_pct < 100 || g_chal_pct > 400) g_chal_pct = 100; g_base_chal = g_chal_pct;
    g_ret_now = GetPrivateProfileIntA("tune", "retaliation_now_pct", 100, path); g_ret_later = GetPrivateProfileIntA("tune", "retaliation_later_pct", 100, path); if (g_ret_now < 100 || g_ret_now > 600) g_ret_now = 100; if (g_ret_later < 100 || g_ret_later > 600) g_ret_later = 100;
    g_recent_damp = GetPrivateProfileIntA("tune", "fight_recent_damp_pct", 100, path); if (g_recent_damp < 0 || g_recent_damp > 100) g_recent_damp = 100;
    g_recent_days = GetPrivateProfileIntA("tune", "fight_recent_days", 14, path); if (g_recent_days < 1 || g_recent_days > 120) g_recent_days = 14;
    g_netfront = GetPrivateProfileIntA("feature", "netfront_scrum_per10k", 0, path); if (g_netfront < 0 || g_netfront > 3000) g_netfront = 0;
    snprintf(path, sizeof path, "%sehm_modern.log", g_dir);
    /* the log of the last run is kept once; a second copy of the game that only says "already running" must not empty the log of the first */
    { char old[MAX_PATH + 40]; snprintf(old, sizeof old, "%sehm_modern_prev.log", g_dir); if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES && !MoveFileExA(path, old, MOVEFILE_REPLACE_EXISTING)) snprintf(path, sizeof path, "%sehm_modern_second.log", g_dir); }
    g_log = fopen(path, "w"); if (g_log) setvbuf(g_log, g_buf, _IOFBF, sizeof g_buf);
    unsigned char* base = (unsigned char*)GetModuleHandleA(NULL); g_exe_base = base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != EHM_TIMESTAMP) { logf_("unknown EHM build (stamp %u) - mod inactive", (unsigned)nt->FileHeader.TimeDateStamp); if (g_log) fflush(g_log); return TRUE; }
    
    logf_(MOD_LOG EHM_VER " loaded. exe base %p", base);
    { int r1 = GetPrivateProfileIntA("light", "fight_roll1", 470, g_ini), r2 = GetPrivateProfileIntA("light", "fight_roll2", 330, g_ini);
      if (r1 >= 20 && r1 <= 5000) patch_imm32(base, 0x72A0FD, 0xB9, 470, (unsigned)r1, "quick-sim fight roll 1 (0xB2A0FD)");
      if (r2 >= 20 && r2 <= 5000) patch_imm32(base, 0x72A14B, 0xBA, 330, (unsigned)r2, "quick-sim fight roll 2 (0xB2A14B)"); }
    { int gp = GetPrivateProfileIntA("tune", "fight_score_gate_period", 1, g_ini);
      static const unsigned char preg[6] = {0x80, 0xB8, 0x39, 0x17, 0x00, 0x00};   /* cmp byte ptr [eax+0x1739], imm8 */
      if (gp >= 1 && gp <= 4) patch_imm8(base, 0x7324DB, preg, 6, 1, (unsigned char)gp, "fight decision: close-score gate starts after period (0xB324D5)"); }
    { static const unsigned char pre[3] = { 0x57, 0x8D, 0x4D }; patch_imm8(base, 0x177325, pre, 3, 0x28, 0x1C, "photo of a former player: look in the player packs too (0x577323)"); }   /* stock searched the staff packs twice */
    { int th = GetPrivateProfileIntA("penalty_mix", "elbow_threshold", 65, g_ini), ca = GetPrivateProfileIntA("penalty_mix", "charge_action", 604, g_ini);
      static const unsigned char pre[2] = {0x80, 0xFA};   /* cmp dl, imm8 */
      if (th >= 21 && th <= 127) patch_imm8(base, 0x72434B, pre, 2, 0x41, (unsigned char)th, "dirty hit: elbow threshold (0xB24349)");
      if (ca == 604 || ca == 600 || ca == 601) patch_imm32(base, 0x724358, 0xB8, 604, (unsigned)ca, "dirty hit: charge action (0xB24358)"); }
    g_hold_ms = GetPrivateProfileIntA("feature", "line_hold_ms", 0, g_ini); if (g_hold_ms > 4000) g_hold_ms = 4000;
    if (g_hold_ms > 0) { g_deq_orig = (deq_fn)(base + 0x705D90); patch_call(base, 0x6DD821, 0x705D90, (void*)deq_wrap, "live view: hold mod lines on screen (0xADD821)"); }
    g_instig_keep = GetPrivateProfileIntA("tune", "instigator_keep_pct", 100, g_ini); if (g_instig_keep < 0 || g_instig_keep > 100) g_instig_keep = 100;
    g_shot_center = GetPrivateProfileIntA("tune", "shot_skill_center", 600, g_ini); g_shot_spread = GetPrivateProfileIntA("tune", "shot_skill_spread_pct", 100, g_ini); if (g_shot_spread < 30 || g_shot_spread > 150) g_shot_spread = 100; if (g_shot_center < 100 || g_shot_center > 1000) g_shot_center = 600;
    g_skillval_orig = (skillval_fn)(base + 0x710FA0); patch_call(base, 0x715630, 0x710FA0, (void*)shotval_wrap, "shot accuracy value (0xB15630)"); { int ok = 0; for (unsigned i = 0; i < sizeof ACT_SITES / sizeof ACT_SITES[0]; i++) ok += patch_call(base, ACT_SITES[i], 0x710FA0, (void*)act_wrap, "action score"); logf_("action score wrapper on %d call sites", ok); } { static const unsigned TV_SITES[] = { 0x155EBF,0x156485,0x17464F,0x17466C,0x26CCDB,0x26D10C,0x3AF19A,0x5A9012,0x5A91BF,0x5AD294,0x5AF686,0x5AF6A7,0x5B1690,0x5B1710,0x5B1835,0x5B18C4 }; int ok2 = 0; g_tv_orig = (tv_fn)(base + 0x5AB490); for (unsigned i = 0; i < sizeof TV_SITES / sizeof TV_SITES[0]; i++) ok2 += patch_call(base, TV_SITES[i], 0x5AB490, (void*)tval_wrap, "AI trade value"); logf_("AI trade value wrapper on %d call sites", ok2); } { static const unsigned SS_SITES[] = { 0x30AF55,0x30B256,0x3098C6,0x309A1C,0x30C11C,0x37506D,0x3751EB,0x375368,0x3754DC,0x37565B,0x3783E5 }; int ok3 = 0; g_ssc_orig = (ssc_fn)(base + 0x30D000); for (unsigned i = 0; i < sizeof SS_SITES / sizeof SS_SITES[0]; i++) ok3 += patch_call(base, SS_SITES[i], 0x30D000, (void*)ssc_wrap, "staff scorer"); logf_("staff scorer wrapper on %d call sites", ok3); }
    g_miss_skew = GetPrivateProfileIntA("tune", "shot_miss_skew", 60, g_ini); if (g_miss_skew < 0 || g_miss_skew > 90) g_miss_skew = 60;
    g_star_ca = GetPrivateProfileIntA("tune", "star_ability", 160, g_ini); if (g_star_ca < 100 || g_star_ca > 200) g_star_ca = 160;
    g_answer_bell = GetPrivateProfileIntA("tune", "answer_bell_pct", 60, g_ini); if (g_answer_bell < 0 || g_answer_bell > 100) g_answer_bell = 60;
    g_resp_scrum = GetPrivateProfileIntA("feature", "response_scrum_pct", 100, g_ini); if (g_resp_scrum < 0 || g_resp_scrum > 200) g_resp_scrum = 100;
    g_val_slap = GetPrivateProfileIntA("tune", "shot_value_slap_pct", 100, g_ini); g_val_onetimer = GetPrivateProfileIntA("tune", "shot_value_onetimer_pct", 100, g_ini); g_val_deflect = GetPrivateProfileIntA("tune", "shot_value_deflect_pct", 100, g_ini); g_val_wrist = GetPrivateProfileIntA("tune", "shot_value_wrist_pct", 100, g_ini);
    g_fresh_drop = GetPrivateProfileIntA("tune", "fresh_look_drop", 70, g_ini); if (g_fresh_drop < 0 || g_fresh_drop > 70) g_fresh_drop = 70;
    tactic_fix_install(base);
    retain_install();
    clauses_install();
    media_install();
    media_ai_install();
    draft_install();
    worth_install();
    holdout_install();
    clause_carry_install();
    national_install(base);
    fa_install();
    fa_noearly_install();
    fa_pref_install();
    ntc_neutral_install();
    ai_clause_install();
    os_install();
    frenzy_install(); realclauses_install(); icons_install(); clubrec_install(); realform_install(); dbstaff_install(); rivalry_install(); review_install(); leaguerec_install();
    ui_install();
    brain_install();
    brain_install2(); gmmind_install();
    nmc_waive_install();
    lineup_install();
    roster_install();
    roles_install();
    roles_ui_install();
    waivers_install();
    tables_install(); camp_install(); preseason_install(); engerr_install(); benchboss_install(); human_install(); sit_install(); systems_install(); intlstats_install(); gap_install(); protect_install(); junior_install(); develop_install(); staffgrow_install(); devpath_install(); relations_install(); newgen_install(); office_install(); market_install(); yk_install(); f1d_install(); l50_install(); ld_install(); roots_install(); keepcore_install(); glue_install(); draftrec_install();
    rating_install();
    staff_install(); staffrole_install(); staffrole_ui_install(); agents_install(); staffadvice_install(); styles_install(); gmsense_install(); scouts_install(); depts_install(); asstroom_install();
    reinjury_install(); injuryvol_install(); stories_install(); minds_install(); fachoice_install(); stars_install(); money_install(); floorfix_install(); recap_install(); coachmind_install(); genseason_install(); intl_install(); intl18_install(); intlwc_install(); intlev_install(); u18team_install();   /* in this order */
    photos_install(); newslink_install(); faces_install(); skinpak_install(); editfix_install(); uiskin_install(); playercard_install(); uihead_install(); uibody_install(); uidialog_install(); eventday_install();
    events_day_install();
    fin_install(); wp_install(); eurorenew_install();
    { unsigned char* t = base + 0x73275F; DWORD old; static const unsigned char pre[2] = { 0x80, 0xFA }; if (memcmp(t - 2, pre, 2) == 0 && *t == 0x46 && VirtualProtect(t, 1, PAGE_EXECUTE_READWRITE, &old)) { g_drop_byte = t; logf_("patch fight start random drop (0xB3275D): writable"); } else logf_("patch fight start random drop: bytes differ, skipped"); }
    g_ret_hit = GetPrivateProfileIntA("tune", "retaliation_hit_pct", 170, g_ini); if (g_ret_hit < 100 || g_ret_hit > 600) g_ret_hit = 170;
    g_big_hit = GetPrivateProfileIntA("tune", "big_hit_pct", 100, g_ini); if (g_big_hit < 0 || g_big_hit > 400) g_big_hit = 100;
    g_ret_hit_look = GetPrivateProfileIntA("tune", "retaliation_hit_look_pct", 40, g_ini); if (g_ret_hit_look < 0 || g_ret_hit_look > 100) g_ret_hit_look = 40;
    g_touch_orig = (touch_fn)(base + 0x6E6EF0); patch_call(base, 0x6E55AC, 0x6E6EF0, (void*)touch_wrap, "puck gained A"); patch_call(base, 0x6E6085, 0x6E6EF0, (void*)touch_wrap, "puck gained B"); patch_call(base, 0x6E60D9, 0x6E6EF0, (void*)touch_wrap, "puck gained C"); patch_call(base, 0x714EE9, 0x6E6EF0, (void*)touch_wrap, "puck gained D");
    g_dramp_from = GetPrivateProfileIntA("tune", "star_d_ramp_from", 164, g_ini); g_dramp_to = GetPrivateProfileIntA("tune", "star_d_ramp_to", 190, g_ini); g_dramp_max = GetPrivateProfileIntA("tune", "star_d_ramp_pct", 0, g_ini); if (g_dramp_from < 100 || g_dramp_to > 200 || g_dramp_to <= g_dramp_from) { g_dramp_from = 164; g_dramp_to = 190; } if (g_dramp_max < 0 || g_dramp_max > 200) g_dramp_max = 0;
    g_star_on = GetPrivateProfileIntA("tune", "star_on", 0, g_ini); g_star_pivot = GetPrivateProfileIntA("tune", "star_pivot", 150, g_ini); if (g_star_pivot < 100 || g_star_pivot > 198) g_star_pivot = 150; g_star_pivot_d = GetPrivateProfileIntA("tune", "star_pivot_d", 0, g_ini); if (g_star_pivot_d < 0 || g_star_pivot_d > 198) g_star_pivot_d = 0;
    g_star_shot = GetPrivateProfileIntA("tune", "star_shot_pct", 0, g_ini); if (g_star_shot < 0 || g_star_shot > 300) g_star_shot = 0; g_star_max = GetPrivateProfileIntA("tune", "star_max_pct", 35, g_ini); if (g_star_max < 0 || g_star_max > 150) g_star_max = 35; g_star_base = GetPrivateProfileIntA("tune", "star_base", 500, g_ini); if (g_star_base < 200 || g_star_base > 900) g_star_base = 500;
    g_roll_ext = GetPrivateProfileIntA("tune", "roll_extend", 0, g_ini) || g_star_on;
    g_rx_on = GetPrivateProfileIntA("research", "on", 0, g_ini); g_q_on = GetPrivateProfileIntA("research", "quiet", 0, g_ini); g_qg_on = GetPrivateProfileIntA("research", "quick_goals", 1, g_ini); g_nvar = GetPrivateProfileIntA("research", "variants", 1, g_ini); if (g_nvar < 1 || g_nvar > 4) g_nvar = 1; g_rx_det = 1;
    { int want_ext = g_roll_ext; if (g_rx_on) g_roll_ext = 1;   /* the research build always routes the skill roll through the mod, whatever the setting */
    if (g_roll_ext) { unsigned char* t = base + 0x711F90; static const unsigned char sig[6] = { 0x83, 0xEC, 0x0C, 0x55, 0x8B, 0xE9 };
        if (memcmp(t, sig, 6) == 0) { unsigned char* m = VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); DWORD old;
            if (m && VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) { memcpy(m, t, 6); m[6] = 0xE9; *(int*)(m + 7) = (int)((t + 6) - (m + 11)); g_roll1_orig = (roll1_fn)m;
                t[0] = 0xE9; *(int*)(t + 1) = (int)((unsigned char*)roll1_wrap - (t + 5)); t[5] = 0x90; VirtualProtect(t, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 6); logf_("patch skill roll ceiling (0xB11F90): OK"); }
            else { g_roll_ext = 0; logf_("patch skill roll ceiling: failed"); } }
        else { g_roll_ext = 0; logf_("patch skill roll ceiling: bytes differ, skipped"); } }
    if (!g_roll_ext) g_rx_on = 0; else g_roll_ext = want_ext; }
    g_star_dflt = g_star_on; g_roll_dflt = g_roll_ext; g_star_apply = g_star_dflt; g_roll_apply = g_roll_dflt;
    g_star_pass = GetPrivateProfileIntA("tune", "star_pass_pct", 0, g_ini); if (g_star_pass < 0 || g_star_pass > 400) g_star_pass = 0;
    g_star_curve = GetPrivateProfileIntA("tune", "star_setup_curve", 0, g_ini); if (g_star_curve < 0 || g_star_curve > 100) g_star_curve = 0;
    g_star_rolls_on = GetPrivateProfileIntA("tune", "star_rolls", 1, g_ini) != 0; g_star_fin = GetPrivateProfileIntA("tune", "star_finish_pct", 0, g_ini); if (g_star_fin < 0 || g_star_fin > 300) g_star_fin = 0;
    { int x = GetPrivateProfileIntA("tune", "gen_boost_pct", 0, g_ini); g_gen_pct = (x >= 0 && x <= 150) ? x : 0; x = GetPrivateProfileIntA("tune", "gen_ca", 198, g_ini); g_gen_ca = (x >= 190 && x <= 200) ? x : 198; x = GetPrivateProfileIntA("tune", "gen_attr_from", 85, g_ini); g_gen_from = (x >= 60 && x <= 95) ? x : 85; } { int x = GetPrivateProfileIntA("tune", "role_spread_pct", 0, g_ini); g_role_spread = (x >= 0 && x <= 100) ? x : 0; x = GetPrivateProfileIntA("tune", "skill_spread_pct", 100, g_ini); g_skill_spread = (x >= 30 && x <= 150) ? x : 100; skv_ini(); x = GetPrivateProfileIntA("tune", "skill_spread_center", 400, g_ini); g_skill_center = (x >= 200 && x <= 500) ? x : 400; logf_("skill spread %d%% around %d", g_skill_spread, g_skill_center); }
    g_pk_rest = GetPrivateProfileIntA("tune", "pk_star_rest_pct", 0, g_ini); if (g_pk_rest < 0 || g_pk_rest > 100) g_pk_rest = 0; g_pk_ca = GetPrivateProfileIntA("tune", "pk_star_ca", 185, g_ini); g_pk_gap = GetPrivateProfileIntA("tune", "pk_star_gap", 15, g_ini);
    g_abil_shot = GetPrivateProfileIntA("tune", "ability_shot_pct", 0, g_ini); if (g_abil_shot < 0 || g_abil_shot > 400) g_abil_shot = 0;
    g_abil_base = 400; g_abil_slope = 32; g_abil_rel = GetPrivateProfileIntA("tune", "ability_release_pct", 0, g_ini); if (g_abil_rel < 0 || g_abil_rel > 400) g_abil_rel = 0;
    g_abil_pct = GetPrivateProfileIntA("tune", "ability_finish_pct", 0, g_ini); if (g_abil_pct < 0 || g_abil_pct > 400) g_abil_pct = 0; g_abil_base = GetPrivateProfileIntA("tune", "ability_finish_base", 400, g_ini); g_abil_slope = GetPrivateProfileIntA("tune", "ability_finish_slope", 33, g_ini);
    g_d_setup = GetPrivateProfileIntA("stats2", "d_setup_pct", 0, g_ini); if (g_d_setup < 0 || g_d_setup > 400) g_d_setup = 0; g_d_setup2 = GetPrivateProfileIntA("stats2", "d_setup2_pct", 0, g_ini); if (g_d_setup2 < 0 || g_d_setup2 > 400) g_d_setup2 = 0; g_d_fin = GetPrivateProfileIntA("stats2", "d_finish_pct", 230, g_ini); if (g_d_fin < 60 || g_d_fin > 300) g_d_fin = 100;
    g_star_setup2 = GetPrivateProfileIntA("tune", "star_setup2_pct", 0, g_ini); if (g_star_setup2 < 0 || g_star_setup2 > 400) g_star_setup2 = 0;
    g_setup_release = GetPrivateProfileIntA("tune", "star_setup_release", 1, g_ini) != 0;
    g_star_setup = g_touch_orig ? GetPrivateProfileIntA("tune", "star_setup_pct", 0, g_ini) : 0; if (g_star_setup < 0 || g_star_setup > 400) g_star_setup = 0;
    if ((g_star_on && g_star_pass > 0) || g_rx_on) { g_pscore_orig = (pscore_fn)(base + 0x73BD00); if (!patch_call(base, 0x733052, 0x73BD00, (void*)pscore_wrap, "pass target score (0xB33052)")) g_star_pass = 0; }
    g_diff_scale = GetPrivateProfileIntA("tune", "goalie_diff_scale_pct", 100, g_ini); if (g_diff_scale < 50 || g_diff_scale > 200) g_diff_scale = 100;
    far_load();
    g_diff_cap = GetPrivateProfileIntA("tune", "goalie_diff_cap", 0, g_ini); if (g_diff_cap < 0 || g_diff_cap > 20000) g_diff_cap = 0; g_diff_pct = GetPrivateProfileIntA("tune", "goalie_diff_pct", 100, g_ini); if (g_diff_pct < 0 || g_diff_pct > 100) g_diff_pct = 100;
    g_soft_cap = GetPrivateProfileIntA("tune", "shot_soft_cap", 0, g_ini); if (g_soft_cap < 0 || g_soft_cap > 2000) g_soft_cap = 0; g_soft_pct = GetPrivateProfileIntA("tune", "shot_soft_pct", 100, g_ini); if (g_soft_pct < 0 || g_soft_pct > 100) g_soft_pct = 100;
    g_frust_pct = GetPrivateProfileIntA("tune", "frustration_pct", 0, g_ini); if (g_frust_pct < 0 || g_frust_pct > 300) g_frust_pct = 0;
    g_frust_down = GetPrivateProfileIntA("tune", "frustration_min_down", 4, g_ini); if (g_frust_down < 1 || g_frust_down > 10) g_frust_down = 4;
    g_defl_tip = GetPrivateProfileIntA("tune", "deflect_tip_pct", 0, g_ini); if (g_defl_tip < 0 || g_defl_tip > 100) g_defl_tip = 0;
    { g_stype_orig = (stype_fn)(base + 0x711AC0); patch_call(base, 0x738A1A, 0x711AC0, (void*)stype_wrap, "deflection choice (0xB38A1A)"); }
    g_roll2_orig = (roll2_fn)(base + 0x712170); patch_call(base, 0x6E4E70, 0x712170, (void*)roll2_wrap_a, "goalie control roll A (0xAE4E70)"); patch_call(base, 0x6E5954, 0x712170, (void*)roll2_wrap_b, "goalie control roll B (0xAE5954)");
    g_far_cap = GetPrivateProfileIntA("tune", "goalie_far_cap", 0, g_ini); if (g_far_cap < 0 || g_far_cap > 20000) g_far_cap = 0; g_defl_diff = GetPrivateProfileIntA("tune", "deflect_diff", 0, g_ini); if (g_defl_diff < 0 || g_defl_diff > 20000) g_defl_diff = 0; g_defl_skill = GetPrivateProfileIntA("tune", "deflect_goalie_max", 0, g_ini); if (g_defl_skill < 0 || g_defl_skill > 20000) g_defl_skill = 0; g_pull_on = GetPrivateProfileIntA("feature", "goalie_pull", 0, g_ini); g_pull_base = GetPrivateProfileIntA("tune", "pull_base", 36, g_ini); if (g_pull_base < 28 || g_pull_base > 39) g_pull_base = 36; g_pull_goal = GetPrivateProfileIntA("tune", "pull_per_goal", 2, g_ini); if (g_pull_goal < 0 || g_pull_goal > 6) g_pull_goal = 2; g_pull_maxdown = GetPrivateProfileIntA("tune", "pull_max_down", 3, g_ini); if (g_pull_maxdown < 1 || g_pull_maxdown > 4) g_pull_maxdown = 3; g_pull_coach = GetPrivateProfileIntA("tune", "pull_coach_pct", 100, g_ini); if (g_pull_coach < 0 || g_pull_coach > 300) g_pull_coach = 100; g_pull_maxdown_po = GetPrivateProfileIntA("tune", "pull_max_down_playoffs", 3, g_ini); if (g_pull_maxdown_po < 1 || g_pull_maxdown_po > 4) g_pull_maxdown_po = 3; g_pull_po = GetPrivateProfileIntA("tune", "pull_playoff_earlier", 2, g_ini); if (g_pull_po < 0 || g_pull_po > 6) g_pull_po = 2;
    g_screen_pct = GetPrivateProfileIntA("tune", "screen_pct", 0, g_ini); if (g_screen_pct < 0 || g_screen_pct > 40) g_screen_pct = 0;
    g_stepup_pct = GetPrivateProfileIntA("tune", "stepup_pct", 0, g_ini); if (g_stepup_pct < 0 || g_stepup_pct > 100) g_stepup_pct = 0;
    g_jump_k = GetPrivateProfileIntA("tune", "jump_per1000", 0, g_ini); if (g_jump_k < 0 || g_jump_k > 50) g_jump_k = 0;
    g_jump_anger = GetPrivateProfileIntA("tune", "jump_anger", 12, g_ini); if (g_jump_anger < 0 || g_jump_anger > 30) g_jump_anger = 12;
    if (g_stepup_pct > 0 || g_jump_k > 0) { g_decide_orig = (decide_fn)(base + 0x732310); patch_call(base, 0x7136C5, 0x732310, (void*)ask_wrap, "challenge turned down: step-up / jump (0xB136C5)"); }
    if (g_instig_keep < 100 || g_jump_k > 0) { g_fstart_orig = (fstart_fn)(base + 0x6E0560); patch_call(base, 0x713781, 0x6E0560, (void*)fstart_wrap, "fight start: instigator share (0xB13781)"); }
    g_hit_credit = GetPrivateProfileIntA("tune", "hit_credit", 0, g_ini) ? 50 : 100;   /* 1 = credit hits by how physical the hitter is */
    g_hit_floor = GetPrivateProfileIntA("tune", "hit_floor", 35, g_ini); g_hit_full = GetPrivateProfileIntA("tune", "hit_full", 75, g_ini); if (g_hit_full == 68) g_hit_full = 63;   /* 68 was the delivered value until v2.00; files on the players' computers still have it */ if (g_hit_floor < 0 || g_hit_full > 100 || g_hit_full <= g_hit_floor) { g_hit_floor = 35; g_hit_full = 75; }
    g_fstep_orig = (fstep_fn)(base + 0x736B90); patch_call(base, 0x7312AB, 0x736B90, (void*)fstep_wrap, "fight that cannot start, A (0xB312AB)"); patch_call(base, 0x73CDAD, 0x736B90, (void*)fstep_wrap, "fight that cannot start, B (0xB3CDAD)");
    g_hit_all = GetPrivateProfileIntA("tune", "hit_count_pct", 82, g_ini); if (g_hit_all < 10 || g_hit_all > 100) g_hit_all = 82; g_hit_stick = GetPrivateProfileIntA("tune", "hit_stick", 250, g_ini); if (g_hit_stick < 0 || g_hit_stick > 500) g_hit_stick = 250; g_blk_on = GetPrivateProfileIntA("tune", "block_credit", 1, g_ini) != 0;
    if (g_blk_on) { g_blk_orig = (blk_fn)(base + 0x6D8920); patch_call(base, 0x6E5181, 0x6D8920, (void*)blk_wrap, "blocked shots A (0xAE5181)"); patch_call(base, 0x6E53B6, 0x6D8920, (void*)blk_wrap, "blocked shots B (0xAE53B6)"); patch_call(base, 0x6E5E6A, 0x6D8920, (void*)blk_wrap, "blocked shots C (0xAE5E6A)"); }
    if (g_hit_credit < 100) { g_hitq_orig = (hitq_fn)(base + 0x6D96F0); patch_call(base, 0x6E32F2, 0x6D96F0, (void*)hitq_wrap, "hit credit A (0xAE32F2)"); patch_call(base, 0x6E3487, 0x6D96F0, (void*)hitq_wrap, "hit credit B (0xAE3487)"); }
    shift_load(); g_pp1_stay = GetPrivateProfileIntA("tune", "pp1_stay_pct", 0, g_ini); if (g_pp1_stay < 0 || g_pp1_stay > 80) g_pp1_stay = 0;
    g_l1_extra = GetPrivateProfileIntA("tune", "top_line_extra_pct", 0, g_ini); g_d1_extra = GetPrivateProfileIntA("tune", "top_pair_extra_pct", 0, g_ini); if (g_l1_extra < 0 || g_l1_extra > 60) g_l1_extra = 0; if (g_d1_extra < 0 || g_d1_extra > 60) g_d1_extra = 0;
    { g_pick_orig = (pick_fn)(base + 0x71D070); patch_call(base, 0x71C537, 0x71D070, (void*)pick_wrap_es, "line picker, even strength (0xB1C537)"); patch_call(base, 0x71C565, 0x71D070, (void*)pick_wrap_es, "line picker, special teams (0xB1C565)"); }
    { g_pickd_orig = (pickd_fn)(base + 0x71D760); patch_call(base, 0x71C552, 0x71D760, (void*)pickd_wrap, "pair picker, even strength (0xB1C552)"); }
    matchup_install(); hof_install(); milestones_install(); mediarank_install();
    xmasbreak_install();
    captains_install(); contractend_install(); juniorkeep_install(); juniortalk_install(); postage_install(); census_install(); gmnews_install(); farmstaff_install();
    logf_("save-file watch: %d import(s) hooked", iat_hook(base)); filecache_install(base);
    patch_call(base, 0x578130, 0x4AFCB0, (void*)gload_wrap, "GAME::load, the real load (0x978130)");
    g_sf_hook = patch_call(base, 0x4AEFED, 0x579FD0, (void*)gsave_wrap, "save_game_data: save and autosave (0x8AEFED)") & patch_call(base, 0x4FC34E, 0x579FD0, (void*)gsave_wrap, "save_game_data: Save As (0x8FC34E)");
    for (int i = 0; i < H_COUNT; i++) {
        if (i == H_PULL && !g_pull_on) { logf_("hook %s off (feature goalie_pull=0)", HOOKS[i].name); continue; }
        if (i == H_PULL) { static const unsigned char pre[4] = { 0x89, 0x4C, 0x24, 0x20 }; if (!patch_imm8(base, 0x71C21C, pre, 4, 0x72, 0xEB, "goalie pull: no fixed cap for two down (0xB1C21C)")) { logf_("hook %s skipped", HOOKS[i].name); continue; } }
        if (i == H_TRADEVAL && g_pv) { logf_("hook %s not needed (retain.inc has this place; this one only wrote three lines for research)", HOOKS[i].name); continue; }
        if (i == H_PLAYER_UPDATE && !g_dump_on) { logf_("hook %s skipped (research only)", HOOKS[i].name); continue; }
        if (i == H_ADD_INJURY && !g_log_events) { logf_("hook %s skipped (research only)", HOOKS[i].name); continue; }
        logf_("hook %s %s", HOOKS[i].name, install(base, i) ? "OK" : "FAILED"); }
    adv_install(); shotloc_install(); statlog_install(); statlog2_install(); leagues_install(); leadmin_install(); staffrole_match_install(); pest_install(); fightstory_install(base); fightlead_install(); psguard_install(); fightfear_install(); tougher_install(); grind_install(); dirty_install(); benchslot_install(); benchexit_install(); mishaps_install(); tactics_install(); specialteams_install(); replay_install(); adv_ui_install(); adv_box_install(); livestats_install(); view2d_install(); livegame_install(); mainmenu_install(); uiprofile_install(); uioffer_install(); uinews_install(); uicap_install(); qol_install(); talks_install(); fairplay_install(); fairdeal_install(); keepsalary_install(); nets_install(); deskmail_install(); staffbudget_install(); awards_install(); months_install(); newsopen_install(); threestars_install(); history_install(); intlhub_install(); odds_ui_install(); campinv_install(); tradeview_install(); tradepage_install(); natstyle_install(); natteam_install(); natstaff_install(); trophies_install(); outdoor_install(); outdoor_ui_install(); broadcast_install(); showlot_install(); tv_today(shows_lottery); tv_today(shows_preview); lvshow_install(); awardshow_install(); allstar_install(); allstar_ui_install(); cupday_install(); cupday_ui_install(); afterhockey_install(); media_ui_install(); tradetree_install(); drafthist_install(); msui_install();   /* its tab after history_install, which needs the untouched call */ existinggm_install(); draftclock_install(); options_install(); tactics_ui_install(); specialteams_ui_install(); scouting2_ui_install(); rivalry_ui_install(); staffpage_install(); aftergame_install(); review_ui_install(); uifinance_install(); uitables_install(); uicomp_install(); uilines_install(); dress_install(); linespage_install(); uidraft_install(); draftclub_install(); live_install(); stuck_install(hi); pf_install(hi); crashlog_install(hi); speed_wait_install(); speed_season_install(); speed_hot_install(); speed_days_install(); speed_needs_install(); speed_walk_install(); speed_index_install(); speed_eval_install(); speed_staff_install(); speed_parent_install(); speed_fixt_install(); speed_squad_install(); { void waivercamp_install(void); waivercamp_install(); } waiverpage_install(); speed_smm_install(); speed_sji_install(); speed_rgl_install(); cfgnames_install(); speed_newgame_install(); speed_start_install(); speed_shirts_install(); speed_pass_install(); transdate_install(); speed_parts_install(); speed_small_install(); speed_match_install(); matchask_install(); speed_way_install(); speed_week_install(); borderless_install(); quickclick_install(); idle_install();
    if (g_log) fflush(g_log);
    qol10_install();
    reset_install();   /* after roster_install and speed_squad_install */
    draftmen_install(); draftage_install();   /* after draftrec_install */
    headline_install(); playui_install(); boardgoal_install(); tank_install(); gamewords_install(); askpaid_install(); farmsend_install(); juniorcut_install(); bodygrow_install(); payoffer_install(); staff2_install(); repu_install(); wtg_install(); wire_install(); eurodeal_install(); goodmen_install(); euromoney_install(); talkprice_install(); future_install(); handtest2_install(); handtest3_install(); ohlfix_install(); tradefeel_install(); rfatrade_install(); hurtval_install(); startrade_install(); junior3_install(); awayhelp_install(); rosterkeep_install();
    handtest4_install(); officemail_install(); { void sitout_install(void); sitout_install(); } { void qol5_install(void); qol5_install(); } { staffend_install(); } { void staffneed_install(void); staffneed_install(); } cc_install(); g_uo_lt = GetPrivateProfileIntA("ui", "ltir_text", 1, g_ini) != 0; g_qm_on = GetPrivateProfileIntA("qol", "roster_notes", 1, g_ini) != 0;
    speed_july_install(); tips_install(); leavefix_install();
    speed_files_install();   /* last of all: it goes in front of whatever stands at these calls by now */
    speed_inline_install();   /* and this one looks at what is left of the engine's own small calls */
    return TRUE;
}

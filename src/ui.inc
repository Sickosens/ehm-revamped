static int g_ui_stale;      /* a page of ours has gone and the picture below it is back, but the game sends it to the window only when something on it changes: qk_idle (quickclick.inc) sends it */
/* v0.95 contract screen: NMC and modified NTC as real checkboxes, vanilla look. The offer screen draws a checkbox for each clause 0..6 the club is
   allowed (0x98CA00) with the name from 0xA9FF30. Two clauses never apply to NHL clubs: 0 "Foreign Offer Release" (+0xC8) and 5 "Relegation Clause"
   (+0xCD). For NHL clubs they are shown as "No-Movement Clause" and "Modified No-Trade Clause" and the human ticks them like any clause.
   The choice is turned into the mod's clause (NTC flag +0xCB = 1, kind +0xE1 = 2 NMC / 3 modified, list +0xE9) when the offer is filed (0x6B5CF0),
   and while the game values a contract on screen (0x98B500) the two boxes read as an NTC, so the player's reaction is the NTC one and the
   foreign / relegation rules never see them. Works for re-signing and free agents; AI clubs use the same clause fields (fa.inc ai_clause).
   [clauses] ui_clauses=1 */
static int g_ui_on = 1, g_ui_nhl, g_ui6; static unsigned g_ui_conv; static unsigned char g_ui_ce;
typedef char (__fastcall *elig_fn)(void*, int); typedef void* (__fastcall *cname_fn)(void*, int);
/* only boxes the NHL never shows are taken: 0 foreign release and 5 relegation are never allowed for an NHL club; 6 "professional offer" only if the
   game does not allow it for this NHL club. European and other clubs keep every box exactly as before. */
static char __fastcall ui_elig(void* club, int i) { char r = ((elig_fn)VA(0x98CA00))(club, i); i &= 0xFF; g_ui_nhl = club_is_nhl((unsigned char*)club);
    if (!g_ui_nhl) return r; if ((i == 0 || i == 5) && !r) return 1; if (i == 6 && !r) { g_ui6 = 1; return 1; } return r; }
static void* __fastcall ui_cname(void* out, int i) { i &= 0xFF;
    if (g_ui_nhl && (i == 0 || i == 5 || (i == 6 && g_ui6))) { unsigned char* imm = VA(0xA9FF74); DWORD old; static const char nmc[] = "No-Movement Clause", mshort[] = "Modified No-Trade Clause (10 teams)", mlong[] = "Modified No-Trade Clause (16 teams)";
        if (VirtualProtect(imm, 4, PAGE_EXECUTE_READWRITE, &old)) { unsigned keep = *(unsigned*)imm; *(const char**)imm = i == 0 ? nmc : i == 5 ? mshort : mlong; void* r = ((cname_fn)VA(0xA9FF30))(out, 7); *(unsigned*)imm = keep; VirtualProtect(imm, 4, old, &old); return r; } }
    return ((cname_fn)VA(0xA9FF30))(out, i); }
static int ui_is_nhl_contract(unsigned char* c) { return c && readable(c, 0xF4) && club_is_nhl(club_by_index(*(int*)(c + 4))); }
/* exact list sizes as written in the contract: 10 or 16 teams he names each summer */
static int ui_has(unsigned char* c) { return c[0xC8] > 0 || c[0xCD] > 0 || (g_ui6 && c[0xCE] > 0); }
static void ui_convert(unsigned char* c, int keep_state) { (void)keep_state; int nmc = c[0xC8] > 0, lng = g_ui6 && c[0xCE] > 0; unsigned h = hash3(*(int*)c, *(int*)(c + 4), 29);
    c[0xCB] = 1; c[0xE1] = nmc ? 2 : 3; c[0xE9] = nmc ? 0 : lng ? 16 : 10; (void)h; c[0xF1] = c[0xF2] = c[0xF3] = 0; c[0xC8] = 0; c[0xCD] = 0; if (g_ui6) c[0xCE] = 0; }
/* offer filed (human or AI): make the clause permanent */
typedef void* (__fastcall *file_fn)(void*, void*, unsigned char*, int, int, int, int, int, int); static file_fn g_ui_file;
/* the arbitrator's award (0x6B2F1C, filed in the name of the club on the day of the hearing) is no offer of the club: what the club has left must not cut it. July 2033: Jayden Dean, CA 171, worth 17M: award 7.78M, the club had no room, he got two years at 1.26M; twelve men like that in the hearing weeks of two summers */
static int ui_award(unsigned char* rec, void* from) { if (from != (void*)VA(0x6B2F21)) return 0; static int nl; if (g_log && nl++ < 200) fprintf(g_log, "ARBAWARD pid=%d club_idx=%d %.2fM a year to %d\n", *(int*)rec, *(int*)(rec + 4), 52.0 * *(int*)(rec + 0x10) / 1e6, *(unsigned short*)(rec + 0xD7)); return 1; }
static void* __fastcall ui_file(void* cm, void* edx, unsigned char* rec, int a2, int a3, int a4, int a5, int a6, int a7) {
    if (g_ui_on && rec && readable(rec, 0xF4) && ui_has(rec) && ui_is_nhl_contract(rec)) { ui_convert(rec, 0); g_ui_conv++;
        if (g_log) fprintf(g_log, "UICLAUSE pid=%d club_idx=%d kind=%s list=%d\n", *(int*)rec, *(int*)(rec + 4), rec[0xE1] == 2 ? "NMC" : "M-NTC", rec[0xE9]); }
    /* v0.97: most free-agent offers are filed straight from the clubs' shortlists (0x789F98), not through 0x6B7440, so the market ceiling and the
       negotiated clauses are applied here too, for every NHL AI offer (each is applied once: the clause checks the NTC flag, the ceiling is idempotent) */
    if (rec && readable(rec, 0xF4) && plain_offer(a2) && (a4 & 0xFF) == 0xB && !ui_award(rec, __builtin_return_address(0))) {   /* players only (job 0xB); staff contracts are never touched */ unsigned char* club = club_by_index(*(int*)(rec + 4)); unsigned char* P = club ? find_by_id(9, *(int*)rec) : 0;
        if (P && club_is_nhl(club) && !club_human(club)) { if (g_aicl_pid == *(int*)(P + 8) && g_aicl_club == *(int*)(club + 8) && g_aicl_day == g_day_seq) ai_market_clamp(P, club, rec, 0); else ai_clause(P, club, rec, rec[0xFB]); }   /* the clause talk happens once per offer */
        else if (P && club_is_nhl(club) && rec[0xCB] == 1 && !(rec[0xE1] >= 1 && rec[0xE1] <= 3)) { rec[0xE1] = 1; rec[0xE9] = rec[0xF1] = rec[0xF2] = rec[0xF3] = 0; } }   /* the human ticked the plain No-Trade box: a full NTC */
    ag_filed(rec, a2, a4); return g_ui_file(cm, edx, rec, a2, a3, a4, a5, a6, a7); }
/* valuing a contract on screen: read the two boxes as an NTC for the duration of the call */
__attribute__((used)) unsigned __cdecl ui_pre(unsigned char* c) {
    if (!g_ui_on || !c || !readable(c, 0xF4) || !ui_has(c) || !ui_is_nhl_contract(c)) return 0;
    g_ui_ce = g_ui6 ? c[0xCE] : 0; if (g_ui6) c[0xCE] = 0;
    unsigned st = c[0xC8] | (c[0xCD] << 8) | (c[0xCB] << 16) | (c[0xE1] << 24) | 0x40000000u; c[0xCB] = 1; c[0xE1] = c[0xC8] > 0 ? 2 : 3; c[0xC8] = 0; c[0xCD] = 0; return st; }
__attribute__((used)) void __cdecl ui_post(unsigned char* c) { if (g_ui6 && c) c[0xCE] = g_ui_ce; }
static unsigned char* g_ui_val_tramp;
__attribute__((naked)) static void ui_val_stub(void) { __asm__ volatile(
    "pushl %%ecx\n\t pushl %%ecx\n\t call _ui_pre\n\t addl $4,%%esp\n\t popl %%ecx\n\t"
    "pushl %%eax\n\t pushl %%ecx\n\t pushl 0x10(%%esp)\n\t pushl 0x10(%%esp)\n\t call *%0\n\t"
    "pushl %%eax\n\t pushl %%edx\n\t movl 8(%%esp),%%ecx\n\t movl 12(%%esp),%%edx\n\t testl %%edx,%%edx\n\t jz 1f\n\t"
    "movb %%dl,0xc8(%%ecx)\n\t movb %%dh,0xcd(%%ecx)\n\t shrl $16,%%edx\n\t movb %%dl,0xcb(%%ecx)\n\t andb $0x3f,%%dh\n\t movb %%dh,0xe1(%%ecx)\n\t pushl %%ecx\n\t call _ui_post\n\t addl $4,%%esp\n"
    "1:\n\t popl %%edx\n\t popl %%eax\n\t addl $8,%%esp\n\t ret $8\n\t" :: "m"(g_ui_val_tramp)); }
static void ui_install(void) {
    if (!g_ini[0] || !(g_ui_on = GetPrivateProfileIntA("clauses", "ui_clauses", 1, g_ini))) return;
    unsigned char* imm = VA(0xA9FF73); if (imm[0] != 0xB8) { logf_("contract screen clauses: name code differs, skipped"); g_ui_on = 0; return; }
    static const unsigned char s_file[6] = {0x81,0xEC,0x50,0x01,0x00,0x00}, s_val[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8};
    g_ui_file = (file_fn)detour(0x2B5CF0, s_file, 6, (void*)ui_file, "offer filed 0x6B5CF0 (NMC / modified NTC from the contract screen)"); if (!g_ui_file) { g_ui_on = 0; return; }
    g_ui_val_tramp = detour(0x58B500, s_val, 6, (void*)ui_val_stub, "contract value 0x98B500 (NMC / modified NTC boxes count as an NTC)");
    patch_call((unsigned char*)g_exe_base, 0x1A8150, 0x58CA00, (void*)ui_elig, "contract screen: NMC / modified NTC boxes for NHL clubs (0x5A8150)");
    patch_call((unsigned char*)g_exe_base, 0x1A818D, 0x69FF30, (void*)ui_cname, "contract screen: clause names (0x5A818D)"); }

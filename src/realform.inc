/* Real form (out/REALFORM_MAP.md). The strength of the clubs of 2026-27 is brought closer to the real table by small changes of single players: realform_list.inc, our own list from
   public statistics. No club gets anything, results are not touched, nothing happens after the start.
   When: once, while the engine makes a NEW career: in front of 0x743CA0 at 0x976EFE, after the database is read and all attributes exist (0x4C1A10), before contracts, statistics and the
   first day. A loaded career never comes here. Only a career that begins in 2026.
   Who: name AND date of birth must be the same, he must be a player, and his ability must still be the one the list was made for (a newer database that already holds his form is left alone).
   How: as the game does it at 0x900ED5: the ability is written, then 0x4C0FE0 fits the attributes to it. Ability 1..200, never above the potential: for a man at his ceiling the ceiling
   moves with him. [season] real_form=1, real_form_pct=100. A database that holds the list already is known by a vote, see dbfix.inc */
typedef struct { const char* name; short born, day, ca, d; const char* why; } rfm_t;
static const rfm_t RFM[] = {
#include "realform_list.inc"
};
#define RFM_N ((int)(sizeof RFM / sizeof *RFM))
#include "dbfix.inc"
static int g_rfm_on, g_rfm_pct = 100, g_rfm_n, g_rfm_ca; static void* g_rfm_next;
static int rfm_ch(const char** s) { static const char F[33] = "aaaaaaaceeeeiiiidnooooo ouuuuyty"; for (;;) { int c = (unsigned char)**s; if (!c) return 0; (*s)++; if (c >= 'A' && c <= 'Z') c |= 32; if (c >= 0xC0 && c != 0xD7 && c != 0xF7) c = F[c & 31]; if (c >= 'a' && c <= 'z') return c; } }   /* letters only, Latin-1 accents taken off */
static int rfm_same(const char* a, const char* b) { for (;;) { int x = rfm_ch(&a), y = rfm_ch(&b); if (x != y) return 0; if (!x) return 1; } }
/* 0 done, 1 another ability than the list knows, 2 nothing to do */
static int rfm_move(unsigned char* P, unsigned char* d, const rfm_t* r) { short *ca = (short*)(d + 0xC), *pa = (short*)(d + 0xE); if (*ca - r->ca > 3 || r->ca - *ca > 3) return 1; int c0 = *ca, p0 = *pa, n = r->d * g_rfm_pct; n = c0 + (n >= 0 ? n + 50 : n - 50) / 100;
    if (n > 200) n = 200; if (n < 1) n = 1; if (n == c0) return 2; if (p0 > 0 && p0 < n) *pa = (short)n; *ca = (short)n; ((void (__fastcall*)(void*, int))VA(0x4C0FE0))(P, 0); if (g_log) fprintf(g_log, "REALFORM pid=%d ca=%d>%d pa=%d>%d %s, %s\n", *(int*)(P + 8), c0, n, p0, *pa, r->name, r->why); return 0; }
/* first everybody is found and the vote is held, then the attributes, then the abilities */
static __attribute__((used)) void rfm_apply(void) { g_rfm_n = g_dbf_n = g_dbf_g = 0; int Y = *(unsigned short*)VA(0xFDA048), n; if (!g_rfm_on) return; if (Y != 2026) { logf_("real form: this career begins in %d, the list is of 2026-27: not used", Y); return; }
    unsigned char** v = ng_tab(0x44, &n); if (!v) return; n -= ng_people(); static unsigned char *who[RFM_N], *att[DBF_N], hit[DBF_N]; memset(hit, 0, sizeof hit); memset(who, 0, sizeof who); memset(att, 0, sizeof att); static unsigned char yr[256]; memset(yr, 0, sizeof yr); for (int k = 0; k < RFM_N; k++) yr[(RFM[k].born - 1900) & 255] = 1; for (int k = 0; k < DBF_N; k++) yr[(DBF[k].born - 1900) & 255] = 1; for (int k = 0; k < DBM_N; k++) yr[(DBM[k].born - 1900) & 255] = 1; int mk = 0;
    for (int i = 0; i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x84) || P[0x77] != 0xB) continue; int b = *(unsigned short*)(P + 0x52); if (b < 1900 || b > 2155 || !yr[b - 1900]) continue; int day = *(unsigned short*)(P + 0x50); char nm[64]; nm[0] = 0; unsigned char* d = *(unsigned char**)(P + 0x24); if (!d || !readable(d, 0x60)) continue;
#define RFM_IS(r) ((r).born == b && (r).day == day && (nm[0] || (name_ascii(P, nm, sizeof nm), nm[0])) && rfm_same(nm, (r).name))
        for (int k = 0; k < RFM_N; k++) if (!who[k] && RFM_IS(RFM[k])) { who[k] = P; break; }
        for (int k = 0; k < DBF_N; k++) if (!att[k] && RFM_IS(DBF[k])) att[k] = P;
        for (int k = 0; k < DBM_N; k++) if (RFM_IS(DBM[k])) { mk += dbf_marked(P, k); break; } }
#define RFM_D(P) (*(unsigned char**)((P) + 0x24))
    dbf_vote_t vc = { 0 }, va = { 0 }; int c[4] = { 0 }, q[4] = { 0 }; for (int k = 0; k < RFM_N; k++) if (who[k]) { int w = RFM[k].ca + RFM[k].d; dbf_vote(&vc, *(short*)(RFM_D(who[k]) + 0xC), RFM[k].ca, w < 1 ? 1 : w > 200 ? 200 : w, 3); }
    for (int k = 0; k < DBF_N; k++) if (att[k]) { int u = dbf_u(DBF[k].off); dbf_vote(&va, *dbf_at(att[k], RFM_D(att[k]), DBF[k].off) * 5 / u, 5 * DBF[k].o, 5 * DBF[k].n, 20); }
    int mark = mk >= 9, hc = mark || dbf_has(&vc), ha = mark || dbf_has(&va); logf_("real form: mark %d of %d, vote on the abilities old %d new %d other %d%s; on the attributes old %d new %d other %d%s", mk, DBM_N, vc.o, vc.n, vc.far_, hc ? ", this database holds them already" : "", va.o, va.n, va.far_, ha ? ", this database holds them already" : "");
    if (g_dbf_on && !ha) {
        for (int k = 0; k < DBF_N; k++) { unsigned char* P = att[k]; if (!P) { q[3]++; if (g_log) fprintf(g_log, "DBFIX not found: %s, %d\n", DBF[k].name, DBF[k].born); continue; } unsigned char* d = RFM_D(P); int a = *(short*)(d + 0xC) - DBF[k].ca, x; unsigned char* at = dbf_at(P, d, DBF[k].off); x = *at; if (!hc && (a > 3 || a < -3)) { q[1]++; continue; } if (!dbf_put(at, DBF[k].o, DBF[k].n, dbf_u(DBF[k].off))) { q[2]++; continue; } q[0]++; hit[k] = DBF[k].off < 200; if (g_log) fprintf(g_log, "DBFIX pid=%d at=%d %d>%d %s, %s\n", *(int*)(P + 8), DBF[k].off, x, *at, DBF[k].name, DBF[k].why); }
        for (int k = 0; k < DBF_N; k++) if (hit[k]) { int j = 0; while (j < k && !(hit[j] && att[j] == att[k])) j++; if (j == k) dbf_fit(att[k]); }
        if (DBG[0].uid) for (int i = 0; i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x84) || P[0x77] != 0xB) continue; unsigned char* d = RFM_D(P); if (!d || !readable(d, 0x60)) continue; int j = 0; while (j < DBF_N && att[j] != P) j++; if (j == DBF_N && dbf_rules(P, d)) { dbf_fit(P); g_dbf_g++; } } }
    g_dbf_n = q[0]; logf_("real attributes: %s, %d of %d values changed, %d have another ability, %d were there already, %d not found; league rules: %d men", !g_dbf_on ? "off" : ha ? "in the database" : "on", q[0], DBF_N, q[1], q[2], q[3], g_dbf_g);
    if (g_rfm_ca && !hc) for (int k = 0; k < RFM_N; k++) { if (!who[k]) { c[3]++; if (g_log) fprintf(g_log, "REALFORM not found: %s, %d\n", RFM[k].name, RFM[k].born); continue; } c[rfm_move(who[k], RFM_D(who[k]), &RFM[k])]++; }
    g_rfm_n = c[0]; logf_("real form: %d of %d players moved to the form of 2026-27, %d have another ability in this database, %d not found", c[0], RFM_N, c[1], c[3]); if (g_log) fflush(g_log); }
static __attribute__((used, force_align_arg_pointer)) void __cdecl rfm_go(void) { rfm_apply(); }
/* every register, the flags of the float unit and xmm0-7 as they were: the engine's call goes on untouched */
__attribute__((naked)) static void rfm_stub(void) { __asm__ volatile("pushal\n\t subl $128,%%esp\n\t movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
    "call %P1\n\t movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t addl $128,%%esp\n\t popal\n\t jmp *%0\n\t" :: "m"(g_rfm_next), "i"(rfm_go)); }
static void realform_install(void) { g_rfm_on = g_rfm_ca = g_dbf_on = 0; if (g_ini[0]) { g_rfm_ca = GetPrivateProfileIntA("season", "real_form", 1, g_ini) != 0; g_dbf_on = GetPrivateProfileIntA("season", "real_attr", 1, g_ini) != 0; } if (!g_ini[0] || !g_exe_base || (!g_rfm_ca && !g_dbf_on)) { logf_("real form: off"); return; } g_rfm_pct = GetPrivateProfileIntA("season", "real_form_pct", 100, g_ini); if (g_rfm_pct < 0) g_rfm_pct = 0; if (g_rfm_pct > 150) g_rfm_pct = 150;
    static const unsigned char s1[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; if (memcmp(VA(0x4C0FE0), s1, 6)) { logf_("real form: engine code differs, off"); return; }
    unsigned char* t = VA(0x976EFE); int rel; memcpy(&rel, t + 1, 4); if (t[0] != 0xE8 || t + 5 + rel != (unsigned char*)VA(0x743CA0)) { logf_("real form: the call at 0x976EFE is not the engine's, off"); return; }
    g_rfm_on = qo_callfront(0x976EFE, (void*)rfm_stub, &g_rfm_next, "real form, new career (0x976EFE)"); logf_("real form: %s, abilities %d (%d players, %d%%), attributes %d (%d values)", g_rfm_on ? "on for new careers" : "off", g_rfm_ca, RFM_N, g_rfm_pct, g_dbf_on, DBF_N); }

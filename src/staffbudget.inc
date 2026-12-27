/* ---- staffbudget.inc: what the staff of a manager on vacation may sign (P158, out/EURO1_MAP.md) ----
   Two weeks of vacation at Djurgarden ("make offers for: reasonable players"): ten boys of the club's own junior team signed at 25,000 each, one of them 15, and the club was over its player budget (5.07M of 4.99M). The engine judges every offer by the wage of one man (0x6B880D) and
   never by the sum. Asked at that very place, where the yearly wage of the finished offer is known (of_room_stub, office.inc; every caller of 0x6B7440 comes by):
   - the pay of all contracts, of the offers that are out and of this one may not be more than the player budget (club +0x24); in a league with a cap the cap hits against the lower of the two. A new deal for a man of his own, or in spring for one who is under contract elsewhere, begins later and is held against the contracts that still run then;
   - outside the NHL no contract for a boy under 17, and in one summer at most three first contracts for boys up to 20, only for those who can become better than a regular of this league;
   - computer clubs overseas: the same sum, but a club with fewer than 20 men may always fill its team: at a low wage, or at an average one up to 115% (the old limit); and no contracts under 17.
   Nothing is kept between days: the boys are counted from their contracts.   [office] staff_budget=1 staff_juniors=3 ai_budget=1. Log STAFFNO */
static int g_vb_on = 1, g_vb_jun = 3, g_vb_ai = 1; static unsigned g_vb_no[4];
/* begin vb_math */
/* pot = what he may become, m and s = the regulars of the league */
static int vb_talent_math(double pot, double m, double s) { return pot >= m + 0.5 * s; }
static int vb_money_math(double budget, double used, double annual, int ai, int men, double low) { if (budget <= 0 || used + annual <= budget) return 0; return !(ai && men < 20 && (annual <= low * 1.3 || (annual <= budget / 22 && used + annual <= budget * 1.15))); }
/* end vb_math */
#define VB_BOY 20
static int vb_age(unsigned char* P) { return su_call(VA(0x4C0B60), (int)P, 0, 0, 0) & 255; }
/* a real contract with anybody; the boys of the junior teams have none (their team is a club of its own, or he stands in the club's own list without pay) */
static int vb_paid(unsigned char* c) { return c && readable(c, 0xFC) && (c[0xDA] & 0x3F) == 2 && *(int*)(c + 0x10) > 0; }
static int vb_pro(unsigned char* c, int cid) { return vb_paid(c) && *(int*)(c + 4) == cid; }
/* 1 = this offer is not made */
__attribute__((used, force_align_arg_pointer)) int __cdecl vb_room(unsigned char* P, unsigned char* club, int annual) {
    if (!g_vb_on || g_load_pending || annual <= 0 || !P || !club || !readable(P, 0x84) || P[0x77] != 0xB || !readable(club, 0xAC + 300) || !readable(club, 0x258)) return 0; int hum = club_human(club); wp_t* w = wp_of(club);
    if (hum) { unsigned char* r = vl_rec(club); if (!r || !r[0x97971] || r[0x97B62]) return 0; } else if (!g_vb_ai || !w || w->uid == 11004 || w->uid == 11005) return 0;
    int cd, cy, cl; cur_date(&cd, &cy, &cl); int cid = *(int*)(club + 8), nhl = club_is_nhl(club), own = *(unsigned char**)(P + 0x34) == club, age = vb_age(P), yr = g_season_year + 1, first = !vb_paid(main_contract(P)), next = own ? !first : !first && cm_days() > 250, n = 0, boys = 0, no = 0; double used = 0, B = *(int*)(club + 0x24);
    if (!nhl && age < 17) no = 1;
    unsigned char* fin = 0; void* ru = 0; double cap = 0; if (hum && uc_fin(club, &fin, &ru) && ru) { int f[3] = { 0, 1, 0 }; cap = su_call(VA(0xB47490), (int)ru, 0, 3, f); if (cap < 1) cap = 0; }
    for (int j = 0; j < 75 && !no; j++) { unsigned char *q = *(unsigned char**)(club + 0xAC + 4 * j), *c; if (!q || q == P || !readable(q, 0x84) || q[0x77] != 0xB || !vb_pro(c = main_contract(q), cid)) continue; if (hum && !nhl && cp_ser(cy, cd) - cp_ser(*(unsigned short*)(c + 0xD2), *(unsigned short*)(c + 0xD0)) < 330 && vb_age(q) <= VB_BOY) boys++; if (next && *(unsigned short*)(c + 0xD7) <= yr) continue; n++;
        if (cap > 0) { int a[5] = { (int)q, (int)club, 1, 0, 0 }, h = su_call(VA(0xB46540), (int)ru, 0, 5, a); used += h > 0 ? h * 52.0 : 0; } else used += avg_wage(c) * 52.0; }
    unsigned char *cm = ev_cm(), *l = cm ? *(unsigned char**)(cm + 0x44) : 0, *nd = l && readable(l, 12) ? *(unsigned char**)(l + 4) : 0; for (int z = 0; !no && nd && z < 20000 && readable(nd, 0x10); z++, nd = *(unsigned char**)(nd + 8)) { unsigned char* r = *(unsigned char**)nd; if (!r || !readable(r, 0x11C) || *(int*)(r + 4) != cid || *(int*)r == *(int*)(P + 8) || r[0xFC] == 1 || r[0x10C] != 0xB) continue; n++; used += *(int*)(r + 0x10) * 52.0;
        unsigned char* q = hum && !nhl ? find_by_id(9, *(int*)r) : 0; if (q && readable(q, 0x84) && vb_age(q) <= VB_BOY && !vb_paid(main_contract(q))) boys++; }
    if (cap > 0) { int d = 0; unsigned char* a = dc_list(&d); for (int i = 0; a && i < d; i++) if (*(int*)(a + i * 16 + 4) == cid) used += *(int*)(a + i * 16 + 8) * 52.0; if (B <= 0 || cap < B) B = cap; }
    if (!no && hum && !nhl && first && age <= VB_BOY) { unsigned char* pd = *(unsigned char**)(P + 0x24); double m = g_nhl_lvl - 60, s = 12; if (w) { wp_level(w); if (w->n >= 60) { m = w->m; s = w->s; } } double pot = pd && readable(pd, 0x60) ? *(short*)(pd + 14) + 16 * (cm_u(*(int*)(P + 8), (unsigned)cid, 158) - 0.5) : 0; if (boys >= g_vb_jun) no = 2; else if (!vb_talent_math(pot, m, s)) no = 3; }
    if (!no && vb_money_math(B, used, annual, !hum, n, w ? w->min * 1000.0 * wp_grow(w) : 0)) no = 4; if (!no) return 0; g_vb_no[no - 1]++;
    static const char* const W[5] = { "", "under 17", "enough boys this summer", "not talented enough", "over the budget" }; if (g_log && (hum || g_vb_no[no - 1] < 300 || g_vb_no[no - 1] % 100 == 0)) fprintf(g_log, "STAFFNO club=%d%s pid=%d age %d, %d a year%s: %s (%.0f of %.0f, %d men, %d boys)\n", cid, hum ? " (vacation)" : "", *(int*)(P + 8), age, annual, next ? " from next season" : "", W[no], used, B, n, boys); return 1; }
static void staffbudget_install(void) { if (!g_ini[0]) return; g_vb_on = GetPrivateProfileIntA("office", "staff_budget", 1, g_ini) != 0; g_vb_jun = GetPrivateProfileIntA("office", "staff_juniors", 3, g_ini); g_vb_ai = GetPrivateProfileIntA("office", "ai_budget", 1, g_ini) != 0; if (g_vb_jun < 0) g_vb_jun = 0; logf_("staff on vacation keeps to the budget %d, boys a summer %d, computer clubs overseas %d", g_vb_on, g_vb_jun, g_vb_ai); }

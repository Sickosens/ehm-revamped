/* International hockey, part 1: who is picked (out/INTL_MAP.md, chapters 2 and 5). For every nation, senior and U20, all divisions.
   The engine still does the whole job: its shortlist (0x9069D0, up to 85 men a nation), its checks (injured, released by his club, willing) and its line-up solver
   (0x8ECE70: three goalies, eight or nine defencemen, the rest forwards, by the staff's own judgement). It ranks the men by "home reputation" (player data +0x10), so a name goes before a better
   player. While those two routines run, and only then, that field holds a value made of ability, this season's production, the level of his league, caps and age; it is put back right after.
   Nothing is stored in the save; every answer follows from the player, the season and the competition. The file ehm_modern_intl_<save>.dat only says which squad was named last and when.
   [intl] selection=1, decline_pct=100 (chance that a man says no to the World Championships), clubless=1 (small nations may use players without a club), nhl_release=0, selection_log=0,
   refusals=1 (1.98: who says no as at the real World Championships of 2023 to 2025; 0 = as before) */
static int g_in_on, g_in_decl = 100, g_in_free = 1, g_in_rel, g_in_log;
#define IN_NAT 512
#define IN_VIRT 0x947          /* the last people of the list are stand-ins and managers */
static unsigned short g_in_cnt[IN_NAT][2];      /* players with a club: seniors, U20 */
static unsigned char g_in_cut[IN_NAT];          /* production is only looked up for the best 200 of a nation */
static short* g_in_old; static int g_in_cap;
static struct { int nat, jr, uid, nprev, prev[75], again; unsigned char* club; } g_in_c;   /* the pick that is running */
static struct { int uid, day; } g_in_last[IN_NAT][2];
static struct { unsigned lists, picks, no, asked, freemen; } g_ins;

static int in_day(void) { int d, y, l; cur_date(&d, &y, &l); return y * 366 + d; }
static int in_nid(unsigned char* n) { int i = n && readable(n, 0x14) ? *(int*)(n + 8) : -1; return i >= 0 && i < IN_NAT ? i : -1; }
static int in_jr(unsigned char* P) { typedef char (__stdcall *u20_fn)(void*); return ((u20_fn)VA(0x909CF0))(P) != 0; }
static unsigned char* in_pd(unsigned char* P) { if (!P || !readable(P, 0x84) || (P[0x77] != 0xB && P[0x77] != 0xC)) return 0; unsigned char* pd = *(unsigned char**)(P + 0x24); return pd && readable(pd, 0x60) ? pd : 0; }
static int in_uid(unsigned char* comp) { return comp && readable(comp, 0x48) ? *(int*)(comp + 0xC) : 0; }
static unsigned char** in_comps(int* n) { unsigned char *db = *(unsigned char**)VA(0xF815B0), *t = db && readable(db, 0x5C) ? *(unsigned char**)(db + 0x58) : 0, **v = t && readable(t, 12) ? *(unsigned char***)(t + 8) : 0; if (!v || !readable(v, 8) || !v[0] || v[1] < v[0]) return 0; *n = (int)((v[1] - v[0]) / 4); return (unsigned char**)v[0]; }
static int in_worlds(int uid) { return uid == 10000 ? 1 : uid == 10010 || uid == 49008 || uid == 10011 || uid == 49009 || uid == 49010 ? 2 : 0; }
static double in_age(unsigned char* P) { int d, y, l; cur_date(&d, &y, &l); return y - *(unsigned short*)(P + 0x52) + (d - *(unsigned short*)(P + 0x50)) / 365.0; }

/* What a national staff sees in him, in ability points (0..200) */
static double in_score(unsigned char* P, unsigned char* pd, int jr) {
    int ca = *(short*)(pd + 0xC), pa = *(short*)(pd + 0xE), nat = in_nid(*(unsigned char**)(P + 0x1C)); double age = in_age(P), name = *(short*)(pd + 0x10) / 50.0, s, x; unsigned char* club = *(unsigned char**)(P + 0x34);
    if (name > ca + 15) name = ca + 15; if (name < ca - 15) name = ca - 15; s = 0.8 * ca + 0.2 * name;                      /* a name still counts a little */
    if (club && (nat < 0 || ca >= g_in_cut[nat])) { x = (prod_mult_x1000(P) - 1000) * 0.03; x *= 1 - brain_level_shift(club) / 120.0; s += x > 9 ? 9 : x < -9 ? -9 : x; }   /* a big season in a weak league says less */
    if (!club) s -= 6; x = *(short*)(P + 0x70) / 12.0; s += x > 3 ? 3 : x < 0 ? 0 : x;
    if (jr) { x = pa - ca; s += (x > 60 ? 60 : x < 0 ? 0 : x) * 0.08; s += age >= 19 ? 2 : age >= 18 ? 0 : age >= 17 ? -2 : -7; }
    else s += age < 17 ? -14 : age < 18 ? -9 : age < 19 ? -4 : age > 36 ? (36 - age) * 1.5 : 0;
    int y = *(unsigned short*)(VA(0xFDA046) + 2) + (*(unsigned short*)VA(0xFDA046) >= 212); s += ((hash3((unsigned)*(int*)(P + 8), (unsigned)(y * 2 + jr), 611) & 1023) / 1023.0 - 0.5) * 6;   /* no two staffs see the same */
    return s < 1 ? 1 : s > 199 ? 199 : s; }

/* how many players each nation has. Counted before every shortlist, and once after a save is opened (the engine's lists come from the save then) */
static void in_census(int now) { static int day = -1, gen = -1; int d = in_day(); if (!now && gen == g_sf_gen && d >= day && d - day < 100) return; int n = 0; unsigned char** v = tbl_vec(9, &n); if (!v || n <= IN_VIRT) return; n -= IN_VIRT; day = d; gen = g_sf_gen;
    static unsigned short H[IN_NAT][201]; memset(H, 0, sizeof H); memset(g_in_cnt, 0, sizeof g_in_cnt); int yy = *(unsigned short*)(VA(0xFDA046) + 2);
    for (int i = 0; i < n; i++) { unsigned char *P = v[i], *pd = in_pd(P); int k = pd ? in_nid(*(unsigned char**)(P + 0x1C)) : -1, by = pd ? *(unsigned short*)(P + 0x52) : 0; if (k < 0 || yy - by < 15 || yy - by > 48) continue;
        int ca = *(short*)(pd + 0xC); H[k][ca < 0 ? 0 : ca > 200 ? 200 : ca]++; if (*(void**)(P + 0x34) && yy - by >= 17) { int j = yy - by < 21 && in_jr(P); if (j) g_in_cnt[k][1]++; if (yy - by >= 18) g_in_cnt[k][0]++; } }
    for (int k = 0; k < IN_NAT; k++) { int s = 0, c = 200; while (c > 0 && s < 200) s += H[k][c--]; g_in_cut[k] = (unsigned char)c; } }

/* ---- shortlist: 0x9069D0 thiscall(nations, ?, competition index) ret 8 ---- */
static int u8_picks(void), u8_inlist(unsigned char* P); static double u8_listed(unsigned char* P, unsigned char* pd); static int u8_solver(unsigned char** v, int n); static void u8_picked(unsigned char* club, int kind); static int j8_is(int uid);      /* u18team.inc: the U18 teams choose for themselves */
typedef int (__fastcall *in_list_fn)(void*, void*, int, int); static in_list_fn g_in_list;
static int intl_junior_list(unsigned char* t, int comp); static void intl_junior_done(void); static int intl_junior_release(unsigned char* P, int uid);      /* intl18.inc */
static int g_in_age, g_j8_ctx; static int in_list1(void* t, void* edx, int a, int comp);
SEP_HOOK static int __fastcall in_list(void* t, void* edx, int a, int comp) { int jr = intl_junior_list(t, comp); if (g_in_age) *VA(0x906C09) = jr ? 15 : 16; int r = in_list1(t, edx, a, comp); if (g_in_age) *VA(0x906C09) = 16; intl_junior_done(); return r; }      /* 80 F9 10: the engine wants men who turn 16 in the year; the U18 tournaments take those who turn 15 */
static int in_list1(void* t, void* edx, int a, int comp) {
    int n = 0, r; unsigned char** v = g_in_on ? tbl_vec(9, &n) : 0; if (!v || n <= IN_VIRT) return g_in_list(t, edx, a, comp); n -= IN_VIRT; unsigned long long t0 = __rdtsc();
    if (n > g_in_cap) { short* m = realloc(g_in_old, (n + 4096) * sizeof(short)); if (!m) return g_in_list(t, edx, a, comp); g_in_old = m; g_in_cap = n + 4096; }
    int yy = *(unsigned short*)(VA(0xFDA046) + 2); in_census(1);
    for (int i = 0; i < n; i++) { g_in_old[i] = -1; unsigned char *P = v[i], *pd = in_pd(P); int k = pd ? in_nid(*(unsigned char**)(P + 0x1C)) : -1, by = pd ? *(unsigned short*)(P + 0x52) : 0; if (k >= 0 && yy - by >= 15 && yy - by <= 48) g_in_old[i] = *(short*)(pd + 0x10); }
    static short* sc; static int scn; if (scn < g_in_cap) { short* m = realloc(sc, g_in_cap * sizeof(short)); if (!m) return g_in_list(t, edx, a, comp); sc = m; scn = g_in_cap; }
    for (int i = 0; i < n; i++) if (g_in_old[i] != -1) { unsigned char* P = v[i]; int by = *(unsigned short*)(P + 0x52); sc[i] = (short)((u8_inlist(P) ? u8_listed(P, *(unsigned char**)(P + 0x24)) : in_score(P, *(unsigned char**)(P + 0x24), yy - by < 21 && in_jr(P))) * 50); }
    for (int i = 0; i < n; i++) if (g_in_old[i] != -1) *(short*)(*(unsigned char**)(v[i] + 0x24) + 0x10) = sc[i];
    r = g_in_list(t, edx, a, comp);
    for (int i = 0; i < n; i++) if (g_in_old[i] != -1) *(short*)(*(unsigned char**)(v[i] + 0x24) + 0x10) = g_in_old[i];
    g_ins.lists++; if (g_log) fprintf(g_log, "INTL shortlist comp=%d n=%d %.0f Mcycles\n", comp, n, (__rdtsc() - t0) / 1e6);
    return r; }

/* ---- players without a club, for nations that have fewer than 40 with one. The engine lets such men go only to the World Cup and the Olympics, and for 120 days ---- */
static int __cdecl in_free(unsigned char* P) __asm__("_in_free_c");
SEP_HOOK __attribute__((used)) static int __cdecl in_free(unsigned char* P) {
    if (!g_in_on || !g_in_free || !in_pd(P)) return 0; double age = in_age(P); if (age < (g_j8_ctx ? 14 : 17) || age > 38) return 0; in_census(0); int j = age < 21 && in_jr(P), a = in_nid(*(unsigned char**)(P + 0x1C)), b = in_nid(*(unsigned char**)(P + 0x20));
    int ok = (a >= 0 && g_in_cnt[a][j] < 40) || (b >= 0 && g_in_cnt[b][j] < 40); g_ins.freemen += ok; return ok; }
/* both places read "has he a club? then on, else the 120 days": 83 7B 34 00 75 xx, ebx = the player */
static int in_site(unsigned va, int skip, const char* what) { unsigned char* t = VA(va); if (t[0] != 0x83 || t[1] != 0x7B || t[2] != 0x34 || t[3] || t[4] != 0x75 || t[5] != skip) { logf_("patch %s: bytes differ, skipped", what); return 0; }
    unsigned char *m = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE), *p = m; DWORD old; if (!m || !VirtualProtect(t, 6, PAGE_EXECUTE_READWRITE, &old)) return 0; unsigned char* yes = t + 6 + skip;
    *p++ = 0x83; *p++ = 0x7B; *p++ = 0x34; *p++ = 0; *p++ = 0x0F; *p++ = 0x85; *(int*)p = (int)(yes - (p + 4)); p += 4;                              /* he has one: as before */
    *p++ = 0x60; *p++ = 0x53; *p++ = 0xE8; *(int*)p = (int)((unsigned char*)in_free - (p + 4)); p += 4; *p++ = 0x83; *p++ = 0xC4; *p++ = 4; *p++ = 0x85; *p++ = 0xC0; *p++ = 0x61;   /* pushad; in_free(ebx); popad keeps the flags */
    *p++ = 0x0F; *p++ = 0x85; *(int*)p = (int)(yes - (p + 4)); p += 4; *p++ = 0xE9; *(int*)p = (int)(t + 6 - (p + 4));
    t[0] = 0xE9; *(int*)(t + 1) = (int)(m - (t + 5)); t[5] = 0x90; VirtualProtect(t, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 6); logf_("patch %s: OK", what); return 1; }

#define IN_MAGIC 0x4C544E49
static int g_in_gen = -1;
static void in_sync(void) { career_poll(); if (g_in_gen == g_sf_gen) return; g_in_gen = g_sf_gen; memset(g_in_last, 0, sizeof g_in_last); FILE* f = sf_open("modern_intl"); if (!f) return; int h[3], d = in_day(); if (fread(h, sizeof h, 1, f) != 1 || h[0] != IN_MAGIC || h[1] != 1 || h[2] != (int)sizeof g_in_last || fread(g_in_last, sizeof g_in_last, 1, f) != 1) memset(g_in_last, 0, sizeof g_in_last); fclose(f);
    for (int i = 0; i < IN_NAT; i++) for (int j = 0; j < 2; j++) if (g_in_last[i][j].day > d) g_in_last[i][j].uid = g_in_last[i][j].day = 0; }   /* a file from later than this save */
void intl_loaded(void) { if (g_in_on) in_sync(); }        /* savestate.inc: before the first save under another name */
void intl_saved(void) { if (!g_in_on || g_in_gen != g_sf_gen) return; FILE* f = sf_create("modern_intl"); if (!f) return; int h[3] = { IN_MAGIC, 1, sizeof g_in_last }; sf_commit(f, fwrite(h, sizeof h, 1, f) == 1 && fwrite(g_in_last, sizeof g_in_last, 1, f) == 1); }

/* ---- the pick: 0x908AD0 thiscall(nations, nation, u20, date, fixture, ?) ret 0x14, and the solver call inside it at 0x9099DE ---- */
typedef int (__fastcall *in_pick_fn)(void*, void*, unsigned char*, int, void*, unsigned char*, int); static in_pick_fn g_in_pick;
static void nq_tell(unsigned char* club, unsigned char* nat);      /* natteam.inc */
static unsigned char* in_club(unsigned char* nat, int jr) { typedef unsigned char* (__fastcall *nc_fn)(void*, void*, void*); unsigned char* db = *(unsigned char**)VA(0xF815B0); if (!db || !readable(db, 4)) return 0; unsigned char* c = ((nc_fn)(*(void***)db)[jr ? 10 : 9])(db, 0, nat); return c && readable(c, 0x258) ? c : 0; }
static void in_note(unsigned char* nat, int jr, int uid) { unsigned char* c = g_in_c.club; int n = 0, g = 0, nhl = 0, fr = 0; double ca = 0, age = 0; static char b[1600]; int w = 0; b[0] = 0;
    for (int i = 0; i < 75; i++) { unsigned char *P = *(unsigned char**)(c + 0xAC + 4 * i), *pd = in_pd(P); if (!pd) continue; n++; g += pd[0x1F] >= 15 && pd[0x1F] <= 20; ca += *(short*)(pd + 0xC); age += in_age(P); unsigned char* k = *(unsigned char**)(P + 0x34); if (!k) fr++; else nhl += comp_uid_of_club(k) == 11000;
        if (g_in_log && w < 1500) { char nm[48]; name_ascii(P, nm, sizeof nm); w += snprintf(b + w, sizeof b - w, "%s%s %d/%.0f", w ? ", " : ": ", nm, *(short*)(pd + 0xC), in_age(P)); } }
    if (g_log) fprintf(g_log, "INTL squad nation=%d u20=%d comp=%d again=%d n=%d g=%d ability=%.0f age=%.1f nhl=%d noclub=%d pool=%d%s\n", in_nid(nat), jr, uid, g_in_c.again, n, g, n ? ca / n : 0, n ? age / n : 0, nhl, fr, g_in_cnt[in_nid(nat)][jr], b); }
SEP_HOOK static int __fastcall in_pick(void* t, void* edx, unsigned char* nat, int u20, void* date, unsigned char* fx, int x) {
    int k = in_nid(nat), jr = (u20 & 0xFF) != 0; g_in_c.club = g_in_on && k >= 0 ? in_club(nat, jr) : 0; g_in_c.nprev = g_in_c.again = 0; g_in_c.jr = jr; g_in_c.nat = k; g_in_c.uid = 0;
    if (g_in_c.club) { in_sync(); in_census(0); int n = 0, ci = fx && readable(fx, 0x20) ? *(short*)fx : -1; unsigned char** cv = in_comps(&n); g_in_c.uid = cv && ci >= 0 && ci < n ? in_uid(cv[ci]) : 0;
        for (int i = 0; i < 75; i++) { unsigned char* P = *(unsigned char**)(g_in_c.club + 0xAC + 4 * i); if (P && readable(P, 0x84)) g_in_c.prev[g_in_c.nprev++] = *(int*)(P + 8); }
        int d = in_day(); g_in_c.again = g_in_c.uid && g_in_last[k][jr].uid == g_in_c.uid && d - g_in_last[k][jr].day >= 0 && d - g_in_last[k][jr].day < 24; if (!g_in_c.again) g_in_last[k][jr].uid = g_in_c.uid; g_in_last[k][jr].day = d; }
    int r = g_in_pick(t, edx, nat, u20, date, fx, x); if (g_in_c.club) { g_ins.picks++; in_note(nat, jr, g_in_c.uid); if (!g_in_c.again) nq_tell(g_in_c.club, nat); if (jr) u8_picked(g_in_c.club, j8_is(g_in_c.uid)); } g_in_c.club = 0; return r; }

#define IN_CAND 128
static struct { unsigned char* pd; short old; } g_in_sw[IN_CAND]; static int g_in_nsw;
static int in_before(unsigned char*** vec, int n) __asm__("_in_before_c"); static void in_after(void) __asm__("_in_after_c");
static int in_before1(unsigned char*** vec, int n); static double ns_pick(unsigned char* club, unsigned char* pd);   /* natstyle.inc */
static int nq_live(void), nq_choose(unsigned char** v, unsigned char** pd, const double* s, const double* add, int n, unsigned char* club, int jr, const int* want, char* in);   /* natteam.inc: a squad that fits together */
SEP_HOOK __attribute__((used)) static int in_before(unsigned char*** vec, int n) { int k = in_before1(vec, n); return k > 0 ? (n & ~0xFFFF) | k : n; }      /* how many men the solver looks at */
static int in_before1(unsigned char*** vec, int n) { g_in_nsw = 0; if (!g_in_c.club || !vec || !readable(vec, 8)) return 0; n = (short)n; unsigned char** v = vec[0]; if (n < 1 || n > IN_CAND || n > (int)(vec[1] - vec[0]) || !readable(v, n * 4)) return 0; { int k = u8_solver(v, n); if (k) return k; }
    static double s[IN_CAND]; unsigned char* pd[IN_CAND]; int top[6], nt = 0, i; unsigned char *hc = *(unsigned char**)(g_in_c.club + 0xA4), *own = hc && readable(hc, 0x40) ? *(unsigned char**)(hc + 0x34) : 0;
    for (i = 0; i < n; i++) { pd[i] = in_pd(v[i]); s[i] = pd[i] ? in_score(v[i], pd[i], g_in_c.jr) : -1; }
    for (int k = 0; k < 6; k++) { int b = -1; for (i = 0; i < n; i++) { int seen = 0; for (int q = 0; q < nt; q++) seen |= top[q] == i; if (!seen && pd[i] && pd[i][0x1F] < 15 && (b < 0 || s[i] > s[b])) b = i; } if (b >= 0) top[nt++] = b; }
    double add[IN_CAND]; double f12 = 0, d6 = 0; { double F[IN_CAND], D[IN_CAND]; int nf = 0, nd = 0; for (i = 0; i < n; i++) if (pd[i] && pd[i][0x1F] < 15) { int d = pd[i][0x20] >= 15 || pd[i][0x21] >= 15; double* A = d ? D : F; int* m = d ? &nd : &nf; int j = (*m)++; while (j > 0 && A[j - 1] < s[i]) { A[j] = A[j - 1]; j--; } A[j] = s[i]; } f12 = nf > 12 ? F[12] : 0; d6 = nd > 6 ? D[6] : 0; }
    int bf[3] = { -1, -1, -1 }, bd[2] = { -1, -1 };        /* men for the hard minutes, from the group around the last places */
    for (i = 0; i < n; i++) { add[i] = 0; if (!pd[i]) continue; int g = pd[i][0x1F] >= 15, d = !g && (pd[i][0x20] >= 15 || pd[i][0x21] >= 15); unsigned char* c = *(unsigned char**)(v[i] + 0x34); int m = 0;
        for (int k = 0; k < nt; k++) if (top[k] != i && c && *(unsigned char**)(v[top[k]] + 0x34) == c) m++; add[i] += m > 2 ? 3 : m * 1.5; if (c && c == own) add[i] += 2;   /* club mates of the best, and the coach's own men */
        for (int k = 0; k < g_in_c.nprev; k++) if (g_in_c.prev[k] == *(int*)(v[i] + 8)) { add[i] += g_in_c.again ? 25 : 4; break; }                                       /* a team stays together during a tournament */
        if (g) continue; add[i] += ns_pick(g_in_c.club, pd[i]);   /* a tie-break, .6 at most */ double lim = d ? d6 : f12; if (s[i] > lim + 8 || s[i] < lim - 10) continue; int def = pd[i][0x1F + 7]; if (def < 13) continue; int *B = d ? bd : bf, nb = d ? 2 : 3, w = 0; for (int k = 1; k < nb; k++) if (B[k] < 0 || (B[w] >= 0 && pd[B[k]][0x1F + 7] < pd[B[w]][0x1F + 7])) w = k; if (B[w] < 0 || def > pd[B[w]][0x1F + 7]) B[w] = i; }
    if (nq_live()) { static char in[IN_CAND]; static const int want[2] = { 15, 8 }; if (nq_choose(v, pd, s, add, n, g_in_c.club, g_in_c.jr, want, in)) { for (int k = 0; k < 3; k++) { int b = -1; for (i = 0; i < n; i++) if (pd[i] && pd[i][0x1F] >= 15 && !in[i] && (b < 0 || s[i] + add[i] > s[b] + add[b])) b = i; if (b >= 0) in[b] = 1; }
        for (i = 0; i < n; i++) if (pd[i]) { double x = s[i] + add[i]; x = x < 0 ? 0 : x > 230 ? 230 : x; g_in_sw[g_in_nsw].pd = pd[i]; g_in_sw[g_in_nsw++].old = *(short*)(pd[i] + 0x10); *(short*)(pd[i] + 0x10) = (short)(in[i] ? 10200 + 5 * x : 10 + 8 * x); } return 0; } }      /* the men of the squad stand above all others, in their own order */
    for (i = 0; i < 3; i++) if (bf[i] >= 0) add[bf[i]] += 4; for (i = 0; i < 2; i++) if (bd[i] >= 0) add[bd[i]] += 4;
    for (i = 0; i < n; i++) if (pd[i]) { double x = (s[i] + add[i]) * 50; g_in_sw[g_in_nsw].pd = pd[i]; g_in_sw[g_in_nsw++].old = *(short*)(pd[i] + 0x10); *(short*)(pd[i] + 0x10) = (short)(x > 11500 ? 11500 : x); }  return 0; }
SEP_HOOK __attribute__((used)) static void in_after(void) { while (g_in_nsw > 0) { g_in_nsw--; *(short*)(g_in_sw[g_in_nsw].pd + 0x10) = g_in_sw[g_in_nsw].old; } }
static void* g_in_solve __asm__("_in_solve") __attribute__((used)); void in_solver(void) __asm__("_in_solver");   /* ecx, dx and 14 arguments on the stack; the caller clears them */
__asm__(".text\n_in_solver: pushl %ebp\n movl %esp,%ebp\n pushl %ebx\n pushl %esi\n pushl %edi\n pushl %ecx\n pushl %edx\n pushl %edx\n pushl %ecx\n call _in_before_c\n addl $8,%esp\n movl %eax,-20(%ebp)\n subl $56,%esp\n movl %esp,%edi\n leal 8(%ebp),%esi\n movl $14,%ecx\n cld\n rep movsl\n"
        " movl -16(%ebp),%ecx\n movl -20(%ebp),%edx\n call *_in_solve\n movl %eax,%ebx\n call _in_after_c\n movl %ebx,%eax\n leal -12(%ebp),%esp\n popl %edi\n popl %esi\n popl %ebx\n popl %ebp\n ret\n");

/* ---- does he say yes? 0x90A9D0 stdcall-like(person, competition) ret 8. The engine's own refusals stay; this adds some for the World Championships only ---- */
typedef char (__fastcall *in_ask_fn)(void*, void*, unsigned char*, unsigned char*); static in_ask_fn g_in_will, g_in_let; static int g_in_ref;      /* the game itself: a known man (world reputation 6000) whose NHL contract ends this summer never goes, a Canadian or American star of 26 or more never goes. Real: some of both do, and more of the ordinary NHL men of those two countries stay at home. g_in_ref: the first rule is taken out of the game (0x90AB15) and is a chance here */
static int in_ends(unsigned char* P, int y) { unsigned char* c = main_contract(P); return c && readable(c, 0xFC) && *(unsigned short*)(c + 0xD7) == y; }
static int in_declines(unsigned char* P, int uid) { int w = in_worlds(uid); unsigned char *pd = in_pd(P), *club = pd ? *(unsigned char**)(P + 0x34) : 0; if (!w || !pd || !club || g_in_decl <= 0 || *(void**)(P + 0x30)) return 0;   /* once he is with the team he stays */
    int k = in_nid(*(unsigned char**)(P + 0x1C)), nhl = comp_uid_of_club(club) == 11000, p = w == 2 ? 5 : nhl ? 28 : 6, y = *(unsigned short*)(VA(0xFDA046) + 2); double age = in_age(P); int known = *(short*)(pd + 0x12) >= 6000; in_census(0); if (k >= 0 && g_in_cnt[k][0] < 60) p = 2;
    else if (nhl && w == 1) { int nu = *(int*)(*(unsigned char**)(P + 0x1C) + 0xC); if (nu == 216 || nu == 46) p += !g_in_ref ? 14 : nu == 216 ? 42 : 38; if (age >= 33) p += 18; else if (age >= 30) p += 8; else if (age < 24) p -= 14; if (*(short*)(pd + 0x14) >= 8000) p += 8;   /* a long season behind them; Canadians and Americans go least */
        unsigned char* r = season_rec(P); if (r && r[0xC] >= 76) p += 6; else if (r && r[0xC] < 45) p += 8; if (in_ends(P, y)) p += g_in_ref && known ? 30 : 10; }
    if (w == 2 && g_in_ref && nhl && known && in_ends(P, y)) p += 30;
    p = p * g_in_decl / 100; int no = (int)(hash3((unsigned)*(int*)(P + 8), (unsigned)y, (unsigned)uid) % 100) < p; g_ins.asked++; g_ins.no += no; return no; }
SEP_HOOK static char __fastcall in_will(void* t, void* edx, unsigned char* P, unsigned char* comp) { char r = g_in_will(t, edx, P, comp); if (!g_in_on) return r; int uid = in_uid(comp);
    if (g_in_ref && P && comp && readable(P, 0x84) && in_pd(P)) { int w = in_worlds(uid), d = *(unsigned short*)VA(0xFDA046), y = *(unsigned short*)(VA(0xFDA046) + 2); unsigned char* club = *(unsigned char**)(P + 0x34); if (club && comp_uid_of_club(club) == 11000) {
        if (!r && w == 1) { int no = g_in_decl > 0 && (int)(hash3((unsigned)*(int*)(P + 8) ^ 0x5A17u, (unsigned)y, (unsigned)uid) % 100) < 80 * g_in_decl / 100; g_ins.asked++; g_ins.no += no; return !no; }      /* a star the game would never send: one in five goes */
        if (r && !w && !*(void**)(P + 0x30) && uid != 10003 && uid != 10004 && d >= 75 && d < 200 && *(short*)(in_pd(P) + 0x12) >= 6000 && in_ends(P, y)) return 0; } }      /* the small tournaments of the spring: the game's rule as it was */
    return r && in_declines(P, uid) ? 0 : r; }
/* ---- does his club let him go? 0x90A280 thiscall(nations, person, competition) ret 8. [intl] nhl_release=1: NHL clubs also for the senior tournaments between November and February (the engine: only World Cup, Olympics, and the Worlds when their season is over) ---- */
SEP_HOOK static char __fastcall in_let(void* t, void* edx, unsigned char* P, unsigned char* comp) { int jr = comp && P && readable(comp, 0x48) && in_pd(P) ? intl_junior_release(P, in_uid(comp)) : -1; if (jr >= 0) return (char)jr; char r = g_in_let(t, edx, P, comp); if (r || !g_in_on || !g_in_rel || !comp || !readable(comp, 0x48) || comp[0x45] != 0 || in_worlds(in_uid(comp)) || !in_pd(P)) return r;
    int d = *(unsigned short*)VA(0xFDA046); return (d >= 304 || d < 60) && comp_uid_of_club(*(unsigned char**)(P + 0x34)) == 11000 ? 1 : 0; }

static int patch_imm32(unsigned char* base, unsigned rva, unsigned char opcode, unsigned expect, unsigned value, const char* what);
static void intl_install(void) { g_in_on = GetPrivateProfileIntA("intl", "selection", 1, g_ini) != 0; g_in_decl = GetPrivateProfileIntA("intl", "decline_pct", 100, g_ini); if (g_in_decl < 0 || g_in_decl > 300) g_in_decl = 100;
    g_in_free = GetPrivateProfileIntA("intl", "clubless", 1, g_ini) != 0; g_in_rel = GetPrivateProfileIntA("intl", "nhl_release", 0, g_ini) != 0; g_in_log = GetPrivateProfileIntA("intl", "selection_log", 0, g_ini) != 0; g_in_ref = GetPrivateProfileIntA("intl", "refusals", 1, g_ini) != 0;
    if (!g_in_on) { logf_("national team selection: stock"); return; }
    static const unsigned char sl[7] = { 0x83, 0xEC, 0x3C, 0x8B, 0x54, 0x24, 0x44 }, sp[6] = { 0x81, 0xEC, 0x10, 0x01, 0, 0 }, sw[6] = { 0x83, 0xEC, 0x14, 0x53, 0x55, 0x56 }, sr[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 };
    g_in_list = (in_list_fn)detour(0x5069D0, sl, 7, (void*)in_list, "national shortlist"); g_in_pick = (in_pick_fn)detour(0x508AD0, sp, 6, (void*)in_pick, "national squad");
    g_in_will = (in_ask_fn)detour(0x50A9D0, sw, 6, (void*)in_will, "national call declined"); if (g_in_ref && (!g_in_will || !patch_imm32(g_exe_base, 0x50AB15, 0xB9, 0x1770, 0x7FFF, "national call, contract that ends"))) g_in_ref = 0; if (g_in_rel) g_in_let = (in_ask_fn)detour(0x50A280, sr, 6, (void*)in_let, "NHL release");
    g_in_solve = VA(0x8ECE70); if (g_in_pick) patch_call(g_exe_base, 0x5099DE, 0x4ECE70, (void*)in_solver, "national squad order"); if (g_in_free && g_in_list && g_in_pick) { in_site(0x906C2F, 0x39, "national shortlist, no club"); in_site(0x9093A8, 0x3D, "national squad, no club"); } }

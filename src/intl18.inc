/* International hockey, part 2: the U18 World Championship and the Hlinka Gretzky Cup (out/INTL_MAP.md, chapters 4a and 6).
   Both are played by the engine's own competition class from a rules record, like every tournament. The database has the competitions already, but dead: 10002 "World Juniors U-18" and
   10017 (an extinct four nations tournament, renamed). At a new game and at every load, right before the engine makes its tournaments (0x97D930), a record that has no rules gets a copy of the
   U20 Worlds' rules, made by the engine's own save and load code, with other dates, groups and teams. The save carries the database, so from then on the record is there and nothing is added again.
   A nation has no third team: its U20 record plays, with players of 18 and under. What the U20 record held before is put back when the tournament is over.
   The divisions below the ten best (kinds 3, 4, 5) are in intldiv.inc.
   [intl] u18_worlds=1, hlinka=1, u18_divisions=1 */
static int g_j8_on, g_j8_u18, g_j8_hl, g_j8_ok, g_udv_on; static int g_u8_kind; static void u8_wear(int nat, int on); static void u8_daily(void);      /* u18team.inc */
typedef unsigned char* (__fastcall *j8_rul_fn)(void*, void*, void*);
static unsigned char* j8_db(void) { unsigned char* db = *(unsigned char**)VA(0xF815B0); return db && readable(db, 0x120) ? db : 0; }
static unsigned char* j8_rules(unsigned char* comp) { return comp ? ((j8_rul_fn)VA(0x9CABC0))(j8_db(), 0, comp) : 0; }
static unsigned char* j8_comp(int uid) { int n; unsigned char** v = in_comps(&n); for (int i = 0; v && i < n; i++) if (v[i] && *(int*)(v[i] + 0xC) == uid) return v[i]; return 0; }
static unsigned char* j8_obj(unsigned char* comp) { unsigned char **b = *(unsigned char***)VA(0xFDCC90), **e = *(unsigned char***)VA(0xFDCC94); int i = comp ? *(int*)(comp + 8) : -1; return b && i >= 0 && i < e - b ? b[i] : 0; }

/* a stream in memory, as the engine's records want it: vtable +4 read, +8 write (thiscall: data, size, count) */
typedef struct { void** vt; unsigned char* b; int n, cap, pos, bad; } j8_mem;
SEP_HOOK static int __fastcall j8_read(j8_mem* s, void* e, void* d, int sz, int k) { int n = sz * k; if (n < 0 || s->pos + n > s->n) { s->bad = 1; return 0; } memcpy(d, s->b + s->pos, n); s->pos += n; return 1; }
SEP_HOOK static int __fastcall j8_write(j8_mem* s, void* e, const void* d, int sz, int k) { int n = sz * k; if (n < 0 || s->n + n > s->cap) { s->bad = 1; return 0; } memcpy(s->b + s->n, d, n); s->n += n; return 1; }
static int __fastcall j8_none(j8_mem* s) { s->bad = 1; return 0; }
static void* j8_new(int n) { void* p = ((void* (__cdecl*)(int))VA(0xCDD56C))(n); if (p) memset(p, 0, n); return p; }

/* a copy of a rules record, joined to the database's list */
static unsigned char* j8_copy(unsigned char* from) { static unsigned char buf[65536]; static void* vt[12]; for (int i = 0; i < 12; i++) vt[i] = (void*)j8_none; vt[1] = (void*)j8_read; vt[2] = (void*)j8_write; j8_mem s = { vt, buf, 0, sizeof buf, 0, 0 };
    unsigned char* db = j8_db(); if (!db || !from || *(void**)from != (void*)VA(0xD5DF3C)) return 0; unsigned char* t = *(unsigned char**)(db + 0x9C); if (!t || !readable(t, 12) || *(short*)(t + 4) != 0x1F) return 0;
    typedef char (__fastcall *sv_fn)(void*, void*, void*); typedef char (__fastcall *ld_fn)(void*, void*, void*, void*); typedef void (__fastcall *lk_fn)(void*, void*, void*); void** rv = *(void***)from;
    if (!((sv_fn)rv[5])(from, 0, &s) || s.bad || s.n < 64) return 0; unsigned char* r = j8_new(0x64); if (!r) return 0; ((void (__fastcall*)(void*, void*))VA(0xA75A10))(r, 0);
    if (!((ld_fn)rv[6])(r, 0, &s, db) || s.bad || s.pos != s.n) return 0; ((lk_fn)rv[7])(r, 0, db); return r; }      /* the numbers in the record become pointers */
static unsigned char* j8_clone(unsigned char* from, unsigned char* comp) { unsigned char* r = j8_copy(from); if (!r) return 0; unsigned char*** vec = *(unsigned char****)(*(unsigned char**)(j8_db() + 0x9C) + 8);
    *(int*)(r + 8) = (int)(vec[1] - vec[0]); *(unsigned char**)(r + 0x20) = comp; *(int*)(r + 0x24) = *(int*)(r + 0x28) = 0; ((void (__fastcall*)(void*, void*, void*))VA(0x43CEC0))(vec, 0, &r); return r; }
static int j8_stages(unsigned char* r, unsigned char*** v) { *v = *(unsigned char***)(r + 0x10); return (int)(*(unsigned char***)(r + 0x14) - *v); }
static unsigned char** j8_dates(unsigned char* st, int* n) { unsigned char** b = *(unsigned char***)(st + 0xC); *n = (int)(*(unsigned char***)(st + 0x10) - b); return b; }
static void j8_day(unsigned char* d, int day, int next) { *(short*)(d + 4) = (short)day; d[8] = (unsigned char)next; }
static void j8_cup(unsigned char* d, int round, int day, int next) { j8_day(d, day, next); *(short*)(d + 0x60) = (short)(day - 1); d[0x64] = (unsigned char)round; d[0x6A] = (unsigned char)next; }      /* a play-off round has its own drawing day, the day before */
/* the list of teams: one division, cut into the groups in this order */
static unsigned char* j8_div(unsigned char* r) { unsigned char* s = *(unsigned char**)(r + 0x1C); unsigned char** c = s ? *(unsigned char***)(s + 8) : 0; if (!c || c == *(unsigned char***)(s + 0xC)) return 0; unsigned char** d = *(unsigned char***)(c[0] + 0x10); return d && d != *(unsigned char***)(c[0] + 0x14) ? d[0] : 0; }
static int j8_teams(unsigned char* r, unsigned char** out, int cap) { unsigned char* d = j8_div(r); int n = 0; if (!d) return 0; for (unsigned char** p = *(unsigned char***)(d + 0x10); p < *(unsigned char***)(d + 0x14) && n < cap; p++) out[n++] = *p; return n; }
static int j8_setteams(unsigned char* r, unsigned char** t, int n) { unsigned char* d = j8_div(r); if (!d) return 0; for (int i = 0; i < n; i++) if (!t[i]) return 0; *(unsigned char***)(d + 0x14) = *(unsigned char***)(d + 0x10); for (int i = 0; i < n; i++) ((void (__fastcall*)(void*, void*, void*))VA(0x43CEC0))(d + 0x10, 0, &t[i]); return 1; }
static void j8_name(unsigned char* slot, const char* t) { unsigned short w[64]; int n = 0; for (; t[n] && n < 63; n++) w[n] = (unsigned char)t[n]; w[n] = 0; ((void* (__fastcall*)(void*, void*, const unsigned short*, int))VA(0xBD4CF0))(slot, 0, w, n); }      /* the engine's own text assignment */

/* ---- who plays ---- */
#define J8_U18 10002
#define J8_KIND 6      /* 1 U18 Worlds, 2 Hlinka Gretzky Cup, 3 to 5 Division I, II, III of the U18 Worlds */
static int udv_uid(int kind); static int udv_first(int kind); static int udv_build(unsigned char* comp, int kind); static int udv_toplist(unsigned char** t); static int udv_freeuid(void); static void udv_daily(void); static int udv_span(int kind, int d); static void udv_roll(unsigned char* o, int kind); static int udv_field(unsigned char* o, unsigned char* comp, unsigned char* r, int year, int late); static int udv_on(void);
#define J8_N 512
static short g_j8_pow[J8_N]; static int g_j8_powday = -1, g_j8_powgen = -1, g_j8_powy;
/* the season year of national teams, as the engine has it: it turns over on August 1. U20 is year - born < 20; U18 is < 18, which fits April (2027: season 2026, born 2009 or later) and
   August (2027: season 2027, born 2010 or later) */
static int j8_year(void) { unsigned char* d = VA(0xFDA046); return *(unsigned short*)(d + 2) - (*(unsigned short*)d < 212); }
/* strength of each nation's under 18 team: mean ability of its best twenty skaters and two goalies, less when it has not enough */
static void j8_power(int y) { int day = in_day(); if (g_j8_powgen == g_sf_gen && g_j8_powday == day && g_j8_powy == y) return; g_j8_powday = day; g_j8_powy = y; g_j8_powgen = g_sf_gen; int n = 0; unsigned char** v = tbl_vec(9, &n); static unsigned char S[J8_N][20], G[J8_N][2]; memset(S, 0, sizeof S); memset(G, 0, sizeof G); memset(g_j8_pow, 0, sizeof g_j8_pow); if (!v) return;
    for (int i = 0; i < n - IN_VIRT; i++) { unsigned char *P = v[i], *pd = in_pd(P); int by = pd ? *(unsigned short*)(P + 0x52) : 0, k = pd ? in_nid(*(unsigned char**)(P + 0x1C)) : -1; if (k < 0 || !*(void**)(P + 0x34) || y - by > 17 || y - by < 14) continue; int ca = *(short*)(pd + 0xC), g = pd[0x1F] >= 15, m = g ? 2 : 20; unsigned char* A = g ? G[k] : S[k]; if (ca < 1) ca = 1; if (ca > 200) ca = 200;
        for (int j = 0; j < m; j++) if (ca > A[j]) { int t = A[j]; A[j] = (unsigned char)ca; ca = t; } }
    for (int k = 0; k < J8_N; k++) { int s = 0; for (int j = 0; j < 20; j++) s += S[k][j]; s += 2 * (G[k][0] + G[k][1]); g_j8_pow[k] = (short)(s * 10 / 24); } }
static unsigned char* j8_nat(int uid) { int n; unsigned char **v, *db = j8_db(), *t = db ? *(unsigned char**)(db + 0x24) : 0; v = t ? *(unsigned char***)(t + 8) : 0; if (!v) return 0; unsigned char** b = ((unsigned char***)v)[0]; n = (int)(((unsigned char***)v)[1] - b); for (int i = 0; i < n; i++) if (b[i] && *(int*)(b[i] + 0xC) == uid) return b[i]; return 0; }
static unsigned char** j8_nats(int* n) { unsigned char *db = j8_db(), *t = db ? *(unsigned char**)(db + 0x24) : 0; unsigned char*** v = t ? *(unsigned char****)(t + 8) : 0; if (!v) { *n = 0; return 0; } *n = (int)(v[1] - v[0]); return v[0]; }
/* the best nations that are not in the list yet, among those the database has in the three upper junior levels */
static int j8_fill(unsigned char** o, int n, int want, int maxlev) { int m; unsigned char** v = j8_nats(&m); while (n < want) { int b = -1; for (int i = 0; v && i < m && i < J8_N; i++) { int l = (signed char)v[i][0x79], in = 0; for (int k = 0; k < n; k++) in |= o[k] == v[i]; if (in || l < 1 || l > maxlev || g_j8_pow[i] <= 0) continue; if (b < 0 || g_j8_pow[i] > g_j8_pow[b]) b = i; } if (b < 0) break; o[n++] = v[b]; } return n; }
static unsigned g_j8_seed;
static int j8_rnd(int n) { g_j8_seed = hash3(g_j8_seed + 0x9E37u, (unsigned)n, 77); return n > 0 ? (int)(g_j8_seed % (unsigned)n) : 0; }
/* a draw: seeds by strength in pairs, one of each pair in each group. The host of a two-group tournament heads the first group, a second host the other */
static void j8_draw(unsigned char** t, int n, int hosts) { for (int i = hosts; i < n; i++) for (int j = i + 1; j < n; j++) if (g_j8_pow[in_nid(t[j])] > g_j8_pow[in_nid(t[i])]) { unsigned char* x = t[i]; t[i] = t[j]; t[j] = x; }
    unsigned char *A[8], *B[8]; int a = 0, b = 0; if (hosts > 0) A[a++] = t[0]; if (hosts > 1) B[b++] = t[1]; int i = hosts; if (hosts == 1 && i < n) B[b++] = t[i++]; for (; i + 1 < n; i += 2) { int s = j8_rnd(2); A[a++] = t[i + s]; B[b++] = t[i + 1 - s]; } if (i < n) { if (a <= b) A[a++] = t[i]; else B[b++] = t[i]; } for (i = 0; i < a; i++) t[i] = A[i]; for (i = 0; i < b; i++) t[a + i] = B[i]; }

/* ---- the rules ---- */
static const char J8_LONG[] = "Hlinka Gretzky Cup", J8_CODE[] = "HGCup";
static int j8_free(int uid) { unsigned char* c = j8_comp(uid); return c && !j8_rules(c) && (c[0x45] == 0xFE || (uid == J8_U18 && c[0x45] == 1)); }      /* extinct and without rules; the database of the game itself has the U18 Worlds as a name without rules */
/* Hlinka Gretzky's competition: the first dead one of these. In a save it is known by its rules: eight teams, two groups, straight to the semi-finals, as only this module makes them */
static const int J8_HL[3] = { 10017, 10019, 10012 }; static int g_j8_hlu, g_j8_hlgen = -1, g_udv_gen = -1;
static int udv_ours(unsigned char* r, int kind);
static int j8_ours(unsigned char* r, int k) { if (k > 2) return udv_ours(r, k); unsigned char** s; return r && r[0x58] == (k == 1 ? 10 : 8) && j8_stages(r, &s) == 3 && r[0x60] == (k == 1 ? 11 : 10) && s[0][0x3B] == (k == 1 ? 5 : 4) && s[2][0x3B] == (k == 1 ? 8 : 4) && *(int*)(s[0] + 0x2C) == 2; }
static int j8_hluid(void) { if (g_j8_hlgen == g_sf_gen) return g_j8_hlu; g_j8_hlgen = g_sf_gen; g_j8_hlu = 0; for (int i = 0; i < 3 && !g_j8_hlu; i++) if (j8_ours(j8_rules(j8_comp(J8_HL[i])), 2)) g_j8_hlu = J8_HL[i]; return g_j8_hlu; }
static int j8_is(int uid) { if (uid == J8_U18) return 1; if (!uid) return 0; if (uid == j8_hluid()) return 2; for (int k = 3; k < J8_KIND; k++) if (uid == udv_uid(k)) return k; return 0; }
static int j8_first(int kind); static void j8_host(unsigned char* comp, unsigned char* r, int year, unsigned char* a, unsigned char* b);
static int j8_build(unsigned char* comp, int kind) { unsigned char *src = j8_rules(j8_comp(10001)), *r, **s, **d; int n, k; if (!src || (n = j8_stages(src, &s)) != 4 || s[0][0x42] != 2 || s[1][0x42] != 2 || s[3][0x42] != 1) { logf_("%s: the U20 Worlds have other rules here, not added", kind == 1 ? "U18 Worlds" : "Hlinka Gretzky Cup"); return 0; }
    for (int i = 0; i < 2; i++) { j8_dates(s[i], &k); if (k < 3 || k > 5) { logf_("U18 tournaments: the U20 groups have %d days here, not added", k); return 0; } }
    j8_dates(s[3], &k); if (k != 4 || !j8_div(src)) { logf_("U18 tournaments: the U20 play-off has other dates here, not added"); return 0; }
    unsigned char *t[10], *ho[2] = { 0, 0 }; int nt = 0; j8_power(j8_first(kind)); if (kind == 2) { t[nt] = j8_nat(61); if (t[nt]) nt++; t[nt] = j8_nat(185); if (t[nt]) nt++; nt = j8_fill(t, nt, 8, 2); if (nt < 8) nt = j8_fill(t, nt, 8, 3); if (nt < 8) return 0; } else if (g_udv_on && (nt = udv_toplist(t)) == 10) { } else { t[0] = j8_nat(216); nt = t[0] ? 1 : 0; nt = j8_fill(t, nt, 10, 2); if (nt < 10) nt = j8_fill(t, nt, 10, 3); if (nt < 10) return 0; }
    ho[0] = t[0]; if (kind == 2) ho[1] = t[1]; j8_draw(t, nt, kind == 2 ? 2 : 1); for (int i = 0; i < nt; i++) if (!(t[i] = in_club(t[i], 1))) return 0;
    if (!(r = j8_clone(src, comp))) { logf_("U18 tournaments: the rules could not be copied"); return 0; } j8_stages(r, &s);
    /* without the relegation games: stage 2 goes, the second group leads straight to the play-off */
    s[2] = s[3]; *(unsigned char***)(r + 0x14) -= 1; r[0x5A] = 3; r[0x5F] = 1; s[1][0x40] = 1; s[1][0x41] = 0xF9; for (int i = 0; i < 2; i++) { *(int*)(s[i] + 0x30) = 8; *(int*)(s[i] + 0x2C) = 2; s[i][0xA] = 0; } *(int*)(s[2] + 0x30) = 0x21; r[0x60] = kind == 1 ? 11 : 10;
    if (kind == 1) { static const short G[4] = { 109, 111, 113, 115 }, C[4] = { 117, 119, 121, 121 }; static const short G5[5] = { 109, 110, 112, 114, 115 }; for (int i = 0; i < 2; i++) { d = j8_dates(s[i], &n); for (int j = 0; j < n && j < 5; j++) j8_day(d[j], n == 5 ? G5[j] : G[j < 4 ? j : 3], 1); }      /* the database of the game itself plays the groups on five days, not four: the fifth stayed on January 2 and took the men of the U20 Worlds */
        d = j8_dates(s[2], &n); for (int j = 0; j < 4; j++) j8_cup(d[j], j, C[j], 1); }   /* April 20 to May 2 */
    else { static const short G[3] = { 214, 215, 216 }, C[3] = { 218, 220, 220 }; r[0x58] = 8; { unsigned char* q = *(unsigned char**)(r + 0x1C); *(short*)(q + 0x1C) = 151; *(short*)(q + 0x30) = 3; }      /* drawn on June 1 (the U20 Worlds: September), three games each in the groups */
       
        for (int i = 0; i < 2; i++) { s[i][0x3B] = 4; s[i][0x3A] = 3; s[i][0x3C] = 1; s[i][9] = 2; *(unsigned char***)(s[i] + 0x10) = *(unsigned char***)(s[i] + 0xC) + 3; d = j8_dates(s[i], &n); for (int j = 0; j < 3; j++) j8_day(d[j], G[j], 0); }
        d = j8_dates(s[2], &n); unsigned char* q = d[0]; for (int j = 0; j < 3; j++) d[j] = d[j + 1]; d[3] = q; *(unsigned char***)(s[2] + 0x10) -= 1; s[2][0x3B] = 4; s[2][0x3A] = 3; s[2][0x3C] = 3; d[0][0x5C] = 4; for (int j = 0; j < 3; j++) j8_cup(d[j], j, C[j], 0); }      /* August 3 to 9 (a day of rest before the final): straight to the semi-finals */
    if (!j8_setteams(r, t, nt)) { logf_("U18 tournaments: no team list"); return 0; }
    if (kind == 2) { j8_name(comp + 0x28, J8_CODE); j8_name(comp + 0x2C, J8_LONG); j8_name(comp + 0x30, "Hlinka Gretzky"); }
    j8_host(comp, r, j8_first(kind), ho[0], ho[1]); comp[0x42] = 1; comp[0x44] = 0; comp[0x45] = 1; *(short*)(comp + 0x3C) = kind == 1 ? 11 : 10; return 1; }

/* the year of the first edition: the next one that is at least four weeks away. U18 Worlds of season Y are played in April Y+1, Hlinka Gretzky of season Y in August Y */
static int j8_first(int kind) { int d, y, l; cur_date(&d, &y, &l); int sd = *(unsigned short*)VA(0xF818C0), sy = *(unsigned short*)VA(0xF818C2); if (sy > 1950 && sy < 2200 && sy * 366 + sd > y * 366 + d) { y = sy; d = sd; }   /* a new career: the clock is set to its first day a little later */
    return kind > 2 ? (d + 28 < udv_first(kind) ? y - 1 : y) : kind == 1 ? (d + 28 < 109 ? y - 1 : y) : (d + 28 < 214 ? y : y + 1); }
static struct { unsigned char* comp; int year, add; } g_j8_new[8]; static int g_j8_nn;
static int g_j8_run[J8_KIND];      /* played in this career, whatever the ini says now */
static int j8_drawn(int kind) { int d, y, l; cur_date(&d, &y, &l); return kind != 2 ? d >= 240 || d < 125 : d >= 148 && d < 224; }
static void iev_r16(void); static void iev_words(void); static void wcup_enter(void); static void wcup_roll(unsigned char* o); static void wcup_daily(void);      /* intlwc.inc */
static void j8_enter(void) { g_j8_nn = 0; g_j8_powgen = -1; wcup_enter(); iev_r16(); memset(g_j8_run, 0, sizeof g_j8_run); g_j8_hlgen = g_udv_gen = -1; g_j8_seed = (unsigned)in_day() * 2654435761u; if (!g_j8_ok || !j8_db()) return; int hl = j8_hluid();
    static const char* const J8_NM[J8_KIND] = { "", "U18 World Championship", "Hlinka Gretzky Cup", "U18 Worlds Division I", "U18 Worlds Division II", "U18 Worlds Division III" };
    for (int k = 1; k < J8_KIND; k++) { int on = k == 1 ? g_j8_u18 : k == 2 ? g_j8_hl : g_udv_on && g_j8_run[1] && (k == 3 || g_j8_run[k - 1]), uid = k == 1 ? J8_U18 : k == 2 ? hl : udv_uid(k); unsigned char *c = uid ? j8_comp(uid) : 0, *r = c ? j8_rules(c) : 0;
        int add = 0; if (r) { if (!j8_ours(r, k)) continue; const char* nm = J8_NM[k];      /* it is in this save already: only the switch counts */
            if (!on && c[0x42] && j8_drawn(k)) { logf_("%s: switched off once this season's edition is over", nm); on = 1; }      /* its games are in the calendar */
            if ((c[0x42] != 0) != on) { logf_("%s switched %s", nm, on ? "on" : "off"); if (on) { add = 1; unsigned char* h = *(unsigned char**)(r + 0x30); j8_host(c, r, j8_first(k), h ? *(unsigned char**)(h + 0x28) : 0, k == 2 ? j8_nat(185) : 0); } } c[0x42] = (unsigned char)on; }
        else { if (!on) continue; if (k == 2) { uid = 0; for (int i = 0; i < 3 && !uid; i++) if (j8_free(J8_HL[i])) uid = J8_HL[i]; } else if (k > 2) uid = udv_freeuid(); else if (!j8_free(uid)) uid = 0;
            if (!uid) { logf_("%s: no free competition in this database, not added", J8_NM[k]); continue; } c = j8_comp(uid); if (!(k > 2 ? udv_build(c, k) : j8_build(c, k))) continue; add = 1; g_j8_hlgen = g_udv_gen = -1; logf_("%s added: competition %d, first edition %d", J8_NM[k], uid, j8_first(k) + (k != 2)); }
        if (on) { g_j8_run[k] = 1; g_j8_new[g_j8_nn].comp = c; g_j8_new[g_j8_nn].add = add; g_j8_new[g_j8_nn++].year = j8_first(k); } } }      /* used only when the save has no file for the competition */
typedef int (__cdecl *j8_make_fn)(void*); static j8_make_fn g_j8_make;
SEP_HOOK static int __cdecl j8_make(void* key) { j8_enter(); int r = g_j8_make(key); g_j8_nn = 0; return r; }
/* the engine makes a competition for the career's first year; a new one in a running career gets the right year: 0xB74D20 thiscall(object, year, competition) ret 8 */
typedef void* (__fastcall *j8_ctor_fn)(void*, void*, int, unsigned char*); static j8_ctor_fn g_j8_ctor;
SEP_HOOK static void* __fastcall j8_ctor(void* o, void* e, int year, unsigned char* comp) { for (int i = 0; i < g_j8_nn; i++) if (g_j8_new[i].comp == comp) year = g_j8_new[i].year; return g_j8_ctor(o, e, year, comp); }

/* a competition added a moment ago has no file in the save; one of the same name left in the engine's temporary folder by another career must not be read: 0xB54DA0 thiscall(object, flag) ret 4, 0 = no file */
typedef char (__fastcall *j8_file_fn)(void*, void*, int); static j8_file_fn g_j8_file;
SEP_HOOK static char __fastcall j8_file(unsigned char* o, void* e, int f) { for (int i = 0; i < g_j8_nn; i++) if (g_j8_new[i].add && o && *(unsigned char**)(o + 4) == g_j8_new[i].comp) return 0; return g_j8_file(o, e, f); }

/* ---- who may play: 0x909CF0 stdcall(person) ret 4, "is he a junior of the national teams". For the two tournaments the limit is 18 ---- */
static int udv_window(int d) { for (int k = 3; k < J8_KIND; k++) if (g_j8_run[k] && udv_span(k, d)) return k; return 0; }
static int j8_window(void) { int d = *(unsigned short*)VA(0xFDA046); return g_j8_ok && g_j8_run[1] && d >= 96 && d <= 123 ? 1 : g_j8_ok && g_j8_run[2] && d >= 200 && d <= 222 ? 2 : g_j8_ok ? udv_window(d) : 0; }   /* from the shortlist, ten days ahead, to the day after the final */
typedef char (__stdcall *j8_age_fn)(unsigned char*); static j8_age_fn g_j8_age; static int g_j8_ctx;     /* set while a list or a squad for one of the two is made; everybody else gets the U20 answer, or the engine would throw the older men out of all U20 teams */
static int j8_u18(unsigned char* P) { int d = *(unsigned short*)VA(0xFDA046), y = j8_year() + (d >= 200 && d < 212); return y - *(unsigned short*)(P + 0x52) < 18; }      /* the last ten days of July count for August */
SEP_HOOK static char __stdcall j8_age(unsigned char* P) { char r = g_j8_age(P); return r && g_j8_ctx && P && readable(P, 0x54) ? j8_u18(P) : r; }
/* a new list of men before one of the two, and no other list in between may bring the U20 men back */
static int intl_junior_list(unsigned char* t, int comp) { int n = 0, k; unsigned char** v = in_comps(&n); if (!g_j8_ok || !v) return 0; k = comp >= 0 && comp < n ? j8_is(in_uid(v[comp])) : 0; if (k) t[0x38] = 0; g_u8_kind = k ? k : j8_window(); return g_j8_ctx = g_u8_kind != 0; }
static void intl_junior_done(void) { g_j8_ctx = 0; }
/* clubs: for the Hlinka Gretzky Cup everybody goes; for the U18 Worlds whoever's club is out of its play-offs (a club whose league is not played in detail: three of four are out) */
static int intl_junior_release(unsigned char* P, int uid) { int k = j8_is(uid); if (!k || !g_j8_ok || !j8_u18(P)) return -1; unsigned char *c = *(unsigned char**)(P + 0x34), *lg = c && readable(c, 0x34) ? *(unsigned char**)(c + 0x30) : 0, *o; if (k == 2 || !c || !lg) return 1; if (k > 2) { int cn = nation_uid(*(void**)(c + 0x28)); if (cn != 46 && cn != 216) return 1; } { in_census(0); int nk = in_nid(*(unsigned char**)(P + 0x1C)); if (nk >= 0 && g_in_cnt[nk][1] < 80) return 1; }      /* a small nation: its federation and the clubs agree, or there is no team */      /* divisions: the federation gets its boys; only a North American club in its play-offs keeps them */ int d, y, l; cur_date(&d, &y, &l);
    if ((o = j8_obj(lg)) != 0) return ((char (__fastcall*)(void*, void*, void*))VA(0xBA2FA0))(o, 0, c) != 0; return hash3((unsigned)*(int*)(c + 8), (unsigned)y, 91) % 4 != 0 || d >= 116; }

/* ---- what the U20 record held before ---- */
#define J8_KEEP 64
#define J8_KEEP1 24      /* in files written before the divisions */
typedef struct { short nat, kind; int day; unsigned char blk[14]; short n, played, z; int cap[3], id[75]; } j8_keep_t; static j8_keep_t g_j8_keep[J8_KEEP];
static struct { int magic, last, gone, champ, year; } g_j8s; static int g_j8_gen = -1;      /* last: the nation that goes down, by its number + 1 */
#define J8_MAGIC 0x3831584B
static void j8_sync(void) { career_poll();   /* the first day of a new career comes here before daily_tick: what was kept in the career before is not for this one */ if (g_j8_gen == g_sf_gen) return; g_j8_gen = g_sf_gen; memset(g_j8_keep, 0, sizeof g_j8_keep); memset(&g_j8s, 0, sizeof g_j8s); FILE* f = sf_open("modern_intl18"); if (!f) return; int h[2]; if (fread(h, sizeof h, 1, f) != 1 || h[0] != J8_MAGIC || (h[1] != (int)sizeof g_j8_keep && h[1] != (int)(J8_KEEP1 * sizeof *g_j8_keep)) || fread(&g_j8s, sizeof g_j8s, 1, f) != 1 || fread(g_j8_keep, h[1], 1, f) != 1) { memset(g_j8_keep, 0, sizeof g_j8_keep); memset(&g_j8s, 0, sizeof g_j8s); } fclose(f);
    int d = in_day(); for (int i = 0; i < J8_KEEP; i++) if (g_j8_keep[i].kind && (g_j8_keep[i].kind < 0 || g_j8_keep[i].kind >= J8_KIND || g_j8_keep[i].day > d || g_j8_keep[i].day < d - 200 || g_j8_keep[i].n < 0 || g_j8_keep[i].n > 75)) g_j8_keep[i].kind = 0; }
void intl18_loaded(void) { if (g_j8_ok) { j8_sync(); iev_words(); } }        /* savestate.inc: before the first save under another name */
void intl18_saved(void) { if (!g_j8_ok || g_j8_gen != g_sf_gen) return; FILE* f = sf_create("modern_intl18"); if (!f) return; int h[2] = { J8_MAGIC, sizeof g_j8_keep }; sf_commit(f, fwrite(h, sizeof h, 1, f) == 1 && fwrite(&g_j8s, sizeof g_j8s, 1, f) == 1 && fwrite(g_j8_keep, sizeof g_j8_keep, 1, f) == 1); }
static unsigned char* j8_rec(int nat) { unsigned char* t = *(unsigned char**)VA(0xFA25C8); unsigned char* a = t && readable(t, 0x40) ? *(unsigned char**)(t + 4) : 0; return a && nat >= 0 && readable(a + nat * 0x58, 0x58) ? a + nat * 0x58 : 0; }
static int j8_store(unsigned char* club, int kind) { unsigned char* nt = club ? *(unsigned char**)(club + 0x28) : 0; int k = in_nid(nt), f = -1; unsigned char* r = j8_rec(k); if (k < 0 || !r || in_club(nt, 1) != club) return -1; for (int i = 0; i < J8_KEEP; i++) { if (g_j8_keep[i].kind && g_j8_keep[i].nat == k) return -1; if (!g_j8_keep[i].kind && f < 0) f = i; } if (f < 0) return -1;
    j8_keep_t* q = &g_j8_keep[f]; memset(q, 0, sizeof *q); q->nat = (short)k; q->kind = (short)kind; q->day = in_day(); memcpy(q->blk, r + 0x4A, 14); q->played = *(short*)(r + 2); for (int i = 0; i < 3; i++) { unsigned char* P = *(unsigned char**)(club + 0x234 + 4 * i); q->cap[i] = P && readable(P, 0x84) ? *(int*)(P + 8) : -1; }
    for (int i = 0; i < 75; i++) { unsigned char* P = *(unsigned char**)(club + 0xAC + 4 * i); q->id[i] = P && readable(P, 0x84) ? *(int*)(P + 8) : -1; q->n += q->id[i] >= 0; }
    return f; }
/* did the engine touch the team? it is also asked long before a game, when that is put on the calendar, and then does nothing */
static int j8_same(j8_keep_t* q, unsigned char* club) { unsigned char* r = j8_rec(q->nat); if (!r || memcmp(q->blk, r + 0x4A, 14)) return 0; for (int i = 0; i < 75; i++) { unsigned char* P = *(unsigned char**)(club + 0xAC + 4 * i); if ((P && readable(P, 0x84) ? *(int*)(P + 8) : -1) != q->id[i]) return 0; } return 1; }
/* take a man out of a national team as the engine does it (0x9087C1): from both line-ups, from the squad, and off his own card */
static void j8_out(unsigned char* club, unsigned char* P) { typedef void (__fastcall *l_fn)(void*, void*, void*, void*, int); void* tm = *(void**)VA(0xFA2598); (void)tm; ((l_fn)VA(0x78FF80))(tm, 0, club, P, 1); ((l_fn)VA(0x78FF80))(tm, 0, club, P, 0); *(int*)(P + 0x30) = 0; P[0x76] = 0; ((void (__fastcall*)(void*, void*, void*))VA(0x9E4EB0))(club, 0, P); }
static void j8_restore(j8_keep_t* q) { int n; unsigned char** v = j8_nats(&n), *r = j8_rec(q->nat), *club = v && q->nat >= 0 && q->nat < n ? in_club(v[q->nat], 1) : 0; int np = 0, back = 0; unsigned char** pv = tbl_vec(9, &np); q->kind = 0; if (!club || !r || !pv) return; u8_wear(q->nat, 0);
    for (int i = 0; i < 75; i++) { unsigned char* P = *(unsigned char**)(club + 0xAC + 4 * i); if (P && readable(P, 0x84)) j8_out(club, P); else if (P) *(int*)(club + 0xAC + 4 * i) = 0; }
    for (int i = 0; i < 75; i++) *(int*)(club + 0xAC + 4 * i) = 0;
    int sen = 0; for (int i = 0; i < 75; i++) { unsigned char* P = q->id[i] >= 0 && q->id[i] < np - IN_VIRT ? pv[q->id[i]] : 0; if (!in_pd(P) || (*(void**)(P + 0x30) && ++sen) || (*(unsigned char**)(P + 0x1C) != v[q->nat] && *(unsigned char**)(P + 0x20) != v[q->nat])) continue; *(unsigned char**)(club + 0xAC + 4 * i) = P; back++; *(unsigned char**)(P + 0x30) = club; P[0x76] = 0xB; }   /* retired, or by now with the senior team: he stays away, as in the plain game */
    for (int i = 0; i < 3; i++) { unsigned char* P = q->cap[i] >= 0 && q->cap[i] < np - IN_VIRT ? pv[q->cap[i]] : 0; *(unsigned char**)(club + 0x234 + 4 * i) = P && readable(P, 0x84) && *(unsigned char**)(P + 0x30) == club ? P : 0; }      /* captain and his two alternates */
    { unsigned char *gm = *(unsigned char**)(club + 0x9C), *mm = *(unsigned char**)VA(0xFA255C); if (gm && ((char (__stdcall*)(void*))VA(0x90AEA0))(club) && readable(gm, 0x84) && !(gm[0x40] & 0x20) && mm && readable(mm, 8) && *(void**)(mm + 4)) { struct { short what, z; int club; } w = { 5, 0, *(int*)(club + 8) }; ((void* (__fastcall*)(void*, void*, void*, int))VA(0xC75D30))(*(void**)(mm + 4), 0, &w, 8); } }      /* a manager hired for the tournament only (0x90AEA0): the engine's own "short-term job over" (0x719893) */
    memcpy(r + 0x4A, q->blk, 14); *(short*)(r + 2) = q->played; if (g_log) fprintf(g_log, "INTL18 the U20 team of nation %d is back: %d of %d men, %d are with the senior team\n", q->nat, back, q->n, sen); }
/* before the engine names squads for a game, two days ahead: 0x908570 thiscall(nations, fixture) ret 4 */
typedef void (__fastcall *j8_fix_fn)(void*, void*, unsigned char*); static j8_fix_fn g_j8_fix;
SEP_HOOK static void __fastcall j8_fix(void* t, void* e, unsigned char* fx) { int n = 0, ci = fx && readable(fx, 0x20) ? *(short*)fx : -1; unsigned char** cv = in_comps(&n); int k = g_j8_ok && cv && ci >= 0 && ci < n ? j8_is(in_uid(cv[ci])) : 0;
    if (!k) { g_j8_fix(t, e, fx); return; }
    j8_sync(); int nc = 0, f[2] = { -1, -1 }; unsigned char **c = tbl_vec(6, &nc), *cl[2] = { 0, 0 }; for (int j = 0; j < 2; j++) { int id = *(int*)(fx + 8 + 4 * j); if (c && id >= 0 && id < nc && (cl[j] = c[id]) != 0) f[j] = j8_store(cl[j], k); }
    g_j8_ctx = 1; g_j8_fix(t, e, fx); g_j8_ctx = 0;
    for (int j = 0; j < 2; j++) if (f[j] >= 0) { j8_keep_t* q = &g_j8_keep[f[j]]; if (j8_same(q, cl[j])) { q->kind = 0; continue; } u8_wear(q->nat, 1); if (g_log) fprintf(g_log, "INTL18 kept the U20 team of nation %d: %d men\n", q->nat, q->n); } iev_words(); }

/* ---- the table of an edition, from its own games ---- */
typedef struct { unsigned char* nat; int pts, gd, gp; } j8_row;
static int j8_find(unsigned char** cl, int n, int club) { for (int i = 0; i < n; i++) if (*(int*)(cl[i] + 8) == club) return i; return -1; }
/* fixture: +0 competition, +8 and +0xC clubs, +0x35 and +0x36 goals after 60 minutes (0xFF: not played), +0x37 and +0x38 after overtime, +0x39 and +0x3A the shoot-out */
static int j8_games(unsigned char* c, unsigned char** cl, int n, int year, int d0, int d1, j8_row* t) { int nk, games = 0; void* fm = *(void**)VA(0xFD7E54); if (!c || !fm) return 0; for (int i = 0; i < n; i++) { memset(&t[i], 0, sizeof t[i]); t[i].nat = *(unsigned char**)(cl[i] + 0x28); }
    nk = (int)(*(int**)VA(0xFD9F28) - *(int**)VA(0xFD9F24)); typedef unsigned char* (__fastcall *gf_fn)(void*, void*, int, int, int, int);
    for (int d = d0; d <= d1; d++) for (int s = 0; s < 3; s++) for (int k = 0; k < nk; k++) { unsigned char* L = ((gf_fn)VA(0xBB8990))(fm, 0, year, d, s, k); if (!L) continue; int guard = 0; for (int* nd = *(int**)(L + 4); nd && nd[0] && guard++ < 4000; nd = (int*)nd[2]) { unsigned char* f = (unsigned char*)nd[0]; if (*(short*)f != *(int*)(c + 8) || f[0x35] > 60 || f[0x36] > 60) continue; int ot = f[0x37] <= 60 && f[0x38] <= 60;
        int a = j8_find(cl, n, *(int*)(f + 8)), b = j8_find(cl, n, *(int*)(f + 12)); if (a < 0 || b < 0) continue; int g = ot ? f[0x37] - f[0x38] : f[0x35] - f[0x36], reg = !ot; if (ot && !g) g = f[0x39] <= 60 && f[0x3A] <= 60 && f[0x39] > f[0x3A] ? 1 : -1; games++; t[a].gp++; t[b].gp++; t[a].gd += g; t[b].gd -= g; if (g > 0) { t[a].pts += reg ? 3 : 2; t[b].pts += !reg; } else { t[b].pts += reg ? 3 : 2; t[a].pts += !reg; } } }
    return games; }
static int j8_table(int uid, unsigned char* r, int year, int d0, int d1, j8_row* t) { unsigned char* cl[12]; int n = j8_teams(r, cl, 12); return j8_games(j8_comp(uid), cl, n, year, d0, d1, t); }
/* the U18 Worlds are over: who goes down. The last of the two groups, by points and goals */
static void j8_result(void) { unsigned char* r = j8_rules(j8_comp(J8_U18)); j8_row t[12]; int y = *(unsigned short*)(VA(0xFDA046) + 2), n; if (!r || !j8_ours(r, 1)) return; int g = j8_table(J8_U18, r, y, 105, 116, t); n = r[0x58]; if (g < 16 || n != 10) return; int w = 0; for (int i = 1; i < n; i++) if (t[i].pts < t[w].pts || (t[i].pts == t[w].pts && t[i].gd < t[w].gd)) w = i; g_j8s.last = in_nid(t[w].nat) + 1; g_j8s.year = y; if (g_log) fprintf(g_log, "INTL18 U18 Worlds %d: %d group games, nation %d goes down (%d points, %+d)\n", y, g, g_j8s.last - 1, t[w].pts, t[w].gd); }

/* ---- the host: an entry in the engine's list (0xFDCCB0, +0xC a vector sorted by year), else its look-up opens an "Error" window (0xBC05C0). The arena is the engine's choice (0xBC14A0) ---- */
static void j8_host(unsigned char* comp, unsigned char* r, int year, unsigned char* a, unsigned char* b) { unsigned char *m = VA(0xFDCCB0), **v = *(unsigned char***)(m + 0xC), **e = *(unsigned char***)(m + 0x10), *h = 0; int ci = *(int*)(comp + 8); if (!a) return; *(unsigned char**)(r + 0x30) = in_club(a, 0);
    for (; v && v < e; v++) if (*(int*)*v == ci && *(unsigned short*)(*v + 6) == year) h = *v;
    if (!h) { h = j8_new(0x40); if (!h) return; ((void* (__fastcall*)(void*, void*))VA(0xBC1A10))(h, 0); *(int*)h = ci; *(unsigned short*)(h + 6) = (unsigned short)year; h[0x3C] = 1; ((void (__fastcall*)(void*, void*, void*))VA(0x43CEC0))(m + 0xC, 0, &h);
        v = *(unsigned char***)(m + 0xC); e = *(unsigned char***)(m + 0x10); for (e--; e > v; e--) { unsigned char *x = e[-1], *y = e[0]; int kx = *(unsigned short*)(x + 6) * 65536 + *(unsigned short*)(x + 0x3A), ky = *(unsigned short*)(y + 6) * 65536 + *(unsigned short*)(y + 0x3A); if (kx < ky || (kx == ky && *(int*)x <= *(int*)y)) break; e[-1] = y; e[0] = x; } }
    typedef unsigned char* (__stdcall *ar_fn)(int, void*); unsigned char* q; *(int*)(h + 8) = *(int*)(a + 8); *(int*)(h + 0xC) = b ? *(int*)(b + 8) : -1; q = ((ar_fn)VA(0xBC14A0))(ci, a); *(int*)(h + 0x10) = q ? *(int*)(q + 8) : -1; q = b ? ((ar_fn)VA(0xBC14A0))(ci, b) : 0; *(int*)(h + 0x14) = q ? *(int*)(q + 8) : -1; }

/* ---- the next edition: 0xB75090 thiscall(object), at the end of a season; the engine then reads the rules again ---- */
typedef void (__fastcall *j8_roll_fn)(void*, void*); static j8_roll_fn g_j8_roll;
static void j8_next(unsigned char* o, int kind) { unsigned char *comp = *(unsigned char**)(o + 4), *r = j8_rules(comp), *cl[12], *t[12], *ho[2] = { 0, 0 }; int y = *(unsigned short*)(o + 0x44) + 1, n = 0, m; if (!r || !j8_ours(r, kind)) return; j8_sync(); if (kind == 1 && udv_on() && udv_field(o, comp, r, y, 0)) return; g_j8_seed = hash3((unsigned)in_day(), (unsigned)y, 613); j8_power(y); int k = j8_teams(r, cl, 12); for (int i = 0; i < k; i++) t[n++] = *(unsigned char**)(cl[i] + 0x28);
    if (kind == 2) { n = 0; t[n] = j8_nat(61); if (t[n]) n++; t[n] = j8_nat(185); if (t[n]) n++; n = j8_fill(t, n, 8, 2); if (n < 8) n = j8_fill(t, n, 8, 3); if (n != 8) return; ho[0] = t[0]; ho[1] = t[1]; }
    else { unsigned char *usa = j8_nat(216), **nv = j8_nats(&m); int out = -1; for (int i = 0; i < n; i++) if (g_j8s.last && in_nid(t[i]) == g_j8s.last - 1 && !(y == 2028 && t[i] == usa)) out = i;
        if (out < 0) for (int i = 0; i < n; i++) if (!(y == 2028 && t[i] == usa) && (out < 0 || g_j8_pow[in_nid(t[i])] < g_j8_pow[in_nid(t[out])])) out = i; if (out < 0 || n < 3) return;   /* no teams there: nothing to change */ unsigned char* down = t[out];
        int b = -1, bv = -1; for (int i = 0; nv && i < m && i < J8_N; i++) { int l = (signed char)nv[i][0x79], in = 0, v; for (int j = 0; j < n; j++) in |= t[j] == nv[i]; if (in || l < 1 || l > 3 || g_j8_pow[i] <= 0) continue; v = g_j8_pow[i] * 10 + j8_rnd(120); if (v > bv) { bv = v; b = i; } } if (b >= 0) t[out] = nv[b];      /* the winner of the division below, which is not played */
        int h = -1; for (int i = 0; i < n; i++) if (y == 2028 && t[i] == usa) h = i; if (h < 0) { unsigned char* was = *(unsigned char**)(r + 0x30) ? *(unsigned char**)(*(unsigned char**)(r + 0x30) + 0x28) : 0; do h = j8_rnd(n); while (t[h] == was || t[h] == t[out]); } unsigned char* x = t[0]; t[0] = t[h]; t[h] = x; ho[0] = t[0]; if (g_log) fprintf(g_log, "INTL18 U18 Worlds %d: nation %d down, %d up, host %d\n", y + 1, in_nid(down), b, in_nid(ho[0])); g_j8s.last = 0; }
    j8_draw(t, n, kind == 2 ? 2 : 1); for (int i = 0; i < n; i++) if (!(t[i] = in_club(t[i], 1))) return; j8_setteams(r, t, n); j8_host(comp, r, y, ho[0], ho[1]); }
SEP_HOOK static void __fastcall j8_roll(void* o, void* e) { unsigned char* c = g_j8_ok && o && readable(o, 0x48) ? *(unsigned char**)((char*)o + 4) : 0; int k = c && readable(c, 0x48) ? j8_is(*(int*)(c + 0xC)) : 0; if (k > 2) udv_roll(o, k); else if (k) j8_next(o, k); else if (c) wcup_roll(o); g_j8_roll(o, e); }

/* ---- every day: 0x907170 stdcall(date) ret 4, the national teams' daily work ---- */
typedef void (__stdcall *j8_day_fn)(void*); static j8_day_fn g_j8_daily;
/* is d inside the weeks of this tournament, from the shortlist to the day after its last game? */
static int j8_span(int kind, int d) { return kind == 1 ? d >= 96 && d <= 123 : kind == 2 ? d >= 200 && d <= 222 : udv_span(kind, d); }
static void j8_daily1(void) { wcup_daily(); j8_sync(); udv_daily(); int d = *(unsigned short*)VA(0xFDA046), top = 0; for (int i = 0; i < J8_KEEP; i++) top |= g_j8_keep[i].kind == 1; if (top && !j8_span(1, d) && !udv_on()) j8_result(); for (int i = 0; i < J8_KEEP; i++) if (g_j8_keep[i].kind && !j8_span(g_j8_keep[i].kind, d)) j8_restore(&g_j8_keep[i]); }
SEP_HOOK static void __stdcall j8_daily(void* date) { g_j8_daily(date); if (!g_j8_ok) return; j8_daily1(); u8_daily(); iev_words(); }

static void intl18_install(void) { g_j8_u18 = GetPrivateProfileIntA("intl", "u18_worlds", 1, g_ini) != 0; g_j8_hl = GetPrivateProfileIntA("intl", "hlinka", 1, g_ini) != 0; g_udv_on = g_j8_u18 && GetPrivateProfileIntA("intl", "u18_divisions", 1, g_ini) != 0;
    static const unsigned char sm[8] = { 0x83, 0xEC, 0x20, 0x53, 0x8B, 0x5C, 0x24, 0x28 }, sc[5] = { 0x53, 0x56, 0x57, 0x8B, 0xF9 }, sp[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }, sa[5] = { 0x51, 0x53, 0x8B, 0x5C, 0x24 };
    unsigned char* a = VA(0x909CF0); if (memcmp(a, sa, 5) || a[5] != 0x0C || memcmp(VA(0x907170), sp, 6) || memcmp(VA(0xB75090), sp, 6) || memcmp(VA(0xB54DA0), sp, 6) || memcmp(VA(0xB74D20), sc, 5) || memcmp(VA(0x97D930), sm, 8)) { logf_("U18 tournaments: bytes differ, off"); return; }
    static const unsigned char sl[7] = { 0x83, 0xEC, 0x3C, 0x8B, 0x54, 0x24, 0x44 }; if (!g_in_list) g_in_list = (in_list_fn)detour(0x5069D0, sl, 7, (void*)in_list, "national shortlist");
    if (!g_in_let) g_in_let = (in_ask_fn)detour(0x50A280, sp, 6, (void*)in_let, "national release");      /* the selection part is off */
    { unsigned char* b = VA(0x906C07); DWORD old; if (b[0] == 0x80 && b[1] == 0xF9 && b[2] == 0x10 && VirtualProtect(b, 3, PAGE_EXECUTE_READWRITE, &old)) g_in_age = 1; }
    g_j8_make = (j8_make_fn)detour(0x57D930, sm, 8, (void*)j8_make, "U18 tournaments"); g_j8_ctor = (j8_ctor_fn)detour(0x774D20, sc, 5, (void*)j8_ctor, "U18 tournaments, first year"); g_j8_file = (j8_file_fn)detour(0x754DA0, sp, 6, (void*)j8_file, "U18 tournaments, new file"); g_j8_roll = (j8_roll_fn)detour(0x775090, sp, 6, (void*)j8_roll, "U18 tournaments, next edition"); g_j8_daily = (j8_day_fn)detour(0x507170, sp, 6, (void*)j8_daily, "U18 tournaments, daily");
    { unsigned char s6[8]; memcpy(s6, a, 6); g_j8_age = (j8_age_fn)detour(0x509CF0, s6, 6, (void*)j8_age, "U18 age"); } { static const unsigned char s4[3] = { 0x83, 0xEC, 0x48 }; unsigned char s8[8]; memcpy(s8, VA(0x908570), 8); if (!memcmp(s8, s4, 3)) g_j8_fix = (j8_fix_fn)detour(0x508570, s8, 8, (void*)j8_fix, "U18 squads"); }
    g_j8_ok = g_in_let && g_in_list && g_j8_make && g_j8_ctor && g_j8_file && g_j8_roll && g_j8_daily && g_j8_age && g_j8_fix; if (!g_j8_ok) logf_("U18 tournaments: not all in place, off"); }

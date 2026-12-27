/* Sim speed, part "index": the target search 0x775DC0 again. log164 (20 Enhanced leagues): 1,600 searches a day in summer, 15 of the 17 s of a day; each walks about 20,000 people,
   and half of its time went into fetching each of them from memory only to say "too old", "too young" or "counts as a foreigner here".
   1. Players. For every list of 0x76CC80 one byte per person (year of birth, birthday passed today, North American) and one number for his nations are kept. A search works out once what
      each byte means for this club and this need (the same tests as speed_walk.inc) and once per pair of nations whether it counts as foreign (0x4BFE20); then the walk only looks at the byte
      and does not touch the person. Everybody who is not thrown out by that is looked at live as before. Birth, nations and the national team never change during a search.
      The index is made again when the engine builds its lists (0x76CC80, every 30 days) or works on them (0x76DB70, every day), when a list has changed in any other way (its people are summed up at the start
      of each search), on a new date, at the start of each slot, after the engine has made new players (0x933FA0) and after the mod's daily work. Whoever has
      a negotiation right that has run out, no record is always looked at live. With every eighth step of the walk one entry of the list is compared with the person himself;
      a difference is logged (OUT OF STEP) and the index is made again.
   2. College clubs: the engine's test 0x776E52 / 0x776EC5 (a foreigner, and the club or the kind of need takes none) is made in the walk too. As in speed_needs.inc only for people whose transfer flag is
      clear: for them everything in between only reads.
   3. Staff: 0x776B90 (at an NHL club) and 0x776BF0 (his contract costs more than the need allows) are made in the walk.
   Nobody else is thrown out than by the engine; order, random numbers and choice stay the same.
   ini [speed] index=1, verify=0 (1: the engine walks everybody and whoever it lets through is looked up in the index). */
#define IX_LISTS 16
#define IX_COMBO 8192
#define IX_PAIRS 3072
#define IX_GROUPS 192
typedef struct { const int* list; int n, cap; unsigned gen, use, sum; unsigned char* cell; unsigned short* nat; } ix_list;
static ix_list g_ix_l[IX_LISTS]; static struct { const void *a, *b; int c, used; } g_ix_nat[IX_COMBO];   /* used = number + 1 */ static int g_ix_natn; static unsigned g_ix_gen = 1, g_ix_use, g_ix_today;
static int g_ix_on; static unsigned g_ix_ep, g_ix_lgen, g_ix_qh, g_ix_qt, g_ix_made, g_ix_cut, g_ix_live, g_ix_bad, g_ix_seen, g_ix_staff, g_ix_aud; static int g_ix_s, g_ix_q[64]; static unsigned char g_ix_tab[256];
static unsigned g_ix_bh[131072]; static const unsigned char* g_ix_lt;   /* languages, below */
static ix_list* g_ix_cur; static int g_ix_kind; static int g_vq_on; static int vq_ask(const sx_ctx* x, const unsigned char* p, const unsigned char* d, const unsigned char* fl, int lim, unsigned char* f, const int* ent); static void vq_daily(void); static int vq_school(const unsigned char* p, const unsigned char* club);   /* speed_eval.inc */
typedef int (__fastcall *ix_days_fn)(const void*, void*, const void*); static ix_days_fn g_ix_days; SH_USED void *g_ix_back, *g_ix_g20;
static int ix_c(const unsigned char* p, const unsigned char* d) { int c = d[0x1F] >= 0x14 && d[0x1F] < 0x80; if (p[0x80] == 2 || p[0x80] == 3) c |= 2 + 2 * (p[0x81] < 3 ? p[0x81] : 3) + 8; return c; }   /* as in sx_for */
static int ix_nat(const unsigned char* p) { const unsigned char* d = SH_P(p, 0x24); if (!d) return -1; const void *a = SH_P(p, 0x1C), *b = SH_P(p, 0x20); int c = ix_c(p, d);
    unsigned h = (((unsigned)a * 2654435761u) ^ ((unsigned)b * 2246822519u) ^ (unsigned)c * 0x9E3779B9u) >> 19; for (int k = 0; k < 64; k++, h = (h + 1) & (IX_COMBO - 1)) {
        if (!g_ix_nat[h].used) { if (g_ix_natn >= IX_PAIRS) return -1; g_ix_nat[h].a = a; g_ix_nat[h].b = b; g_ix_nat[h].c = c; g_ix_nat[h].used = ++g_ix_natn; return g_ix_natn - 1; }
        if (g_ix_nat[h].a == a && g_ix_nat[h].b == b && g_ix_nat[h].c == c) return g_ix_nat[h].used - 1; } return -1; }
/* "counts as a foreigner" (0x4BFE20) depends on the pair of nations and, of the club, only on its nation, its competition and the rules it plays under (0x7B83F0). The answers are kept per such group of clubs until the index is made again */
static struct { const void *r, *n, *c; } g_ix_fk[IX_GROUPS]; static unsigned char g_ix_ft[IX_GROUPS][IX_PAIRS], *g_ix_fr; static int g_ix_fkn; static unsigned g_ix_fgen; static const void* g_ix_fc;
static void ix_group(const unsigned char* club) { if (g_ix_fgen != g_ix_gen) { g_ix_fgen = g_ix_gen; g_ix_fkn = 0; memset(g_ix_ft, 0, sizeof g_ix_ft); g_ix_fr = 0; } else if (g_ix_fr && g_ix_fc == club) return;
    const void *r = ((void* (__fastcall*)(void*, void*, const void*, int))VA(0x7B83F0))(*g_sn_tm, 0, club, 1), *n = SH_P(club, 0x28), *c = SH_P(club, 0x30); int i = 0; while (i < g_ix_fkn && (g_ix_fk[i].r != r || g_ix_fk[i].n != n || g_ix_fk[i].c != c)) i++;
    if (i == g_ix_fkn) { if (g_ix_fkn == IX_GROUPS) { g_ix_fkn = 0; memset(g_ix_ft, 0, sizeof g_ix_ft); i = 0; } g_ix_fk[i].r = r; g_ix_fk[i].n = n; g_ix_fk[i].c = c; g_ix_fkn++; } g_ix_fr = g_ix_ft[i]; g_ix_fc = club; }
static int ix_forn(const unsigned char* club, const unsigned char* p, int m) { unsigned char* v = g_ix_fr + m; if (!*v) *v = (unsigned char)(1 + (sx_ask(g_sx_foreign, p, club, 1, 0) != 0)); return *v - 1; }
static int ix_for(const unsigned char* club, const unsigned char* p) { if (!g_ix_on || !*g_sn_tm || !club) return -1; ix_group(club); int m = ix_nat(p); return m < 0 ? -1 : ix_forn(club, p, m); }
/* the byte: years since birth << 2 | birthday still to come << 1 | North American; 252, 253 = no birth date (the engine calls them 0 years old) or not born yet (the draft classes to come); 255 = look at him */
static int ix_cell(const unsigned char* p, unsigned char** rt, int rn, int lim, unsigned day, unsigned year) { unsigned bd = *(const unsigned short*)(p + 0x50), by = *(const unsigned short*)(p + 0x52), y = year - by; int none = (bd == 0x1F && by == 0x76C) || by - year - 1 < 100; if (y > 62 && !none) return 255;
    int r = SH_I(p, 0x3C); if (r >= 0 && r < rn && SH_I(p, 8) < lim && sh_rights(rt[r], day, year)) return 255; if (none) return 252 | sx_na(p); return (int)(y << 2) | ((short)bd > (short)day) << 1 | sx_na(p); }
#define IX_ENV unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt); unsigned char** rt = (unsigned char**)SH_P(g_sh_rights, 0xC); int rn = (int)((unsigned char**)SH_P(g_sh_rights, 0x10) - rt), lim = (int)cnt - 0x947; unsigned day = g_sh_today[0], year = g_sh_today[1]
static unsigned ix_sum(const int* list, int n) { unsigned a = 0, b = 0; for (int i = 0; i < n; i++) { a += (unsigned)list[3 * i] + 1; b += a; } return b ^ a << 7; }
static ix_list* ix_get(const int* list, int n, int first) { unsigned today = *(const unsigned*)g_sh_today; if (today != g_ix_today) { g_ix_today = today; g_ix_gen++; }
    ix_list *l = 0, *o = &g_ix_l[0]; for (int i = 0; i < IX_LISTS; i++) { if (g_ix_l[i].list == list && g_ix_l[i].n == n) { l = &g_ix_l[i]; break; } if (g_ix_l[i].use < o->use) o = &g_ix_l[i]; }
    if (!l) { l = o; l->gen = 0; } l->use = ++g_ix_use; unsigned sum = 0; if (l->gen == g_ix_gen) { if (!first) return l; sum = ix_sum(list, n); if (sum == l->sum) return l; g_ix_gen++; }
    if (l->cap < n) { free(l->cell); free(l->nat); l->cap = 0; l->list = 0; l->cell = (unsigned char*)malloc((unsigned)n + 1024); l->nat = (unsigned short*)malloc(2 * ((unsigned)n + 1024)); if (!l->cell || !l->nat) return 0; l->cap = n + 1024; }
    IX_ENV; g_ix_made++;
    for (int i = 0; i < n; i++) { unsigned id;
        if (i + 24 < n) { id = (unsigned)list[3 * (i + 24)]; if (id < cnt) SH_PF(v + id); }
        if (i + 16 < n) { id = (unsigned)list[3 * (i + 16)]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x50); SH_PF(q + 0x80); } }
        if (i + 8 < n) { id = (unsigned)list[3 * (i + 8)]; if (id < cnt) { unsigned char* q = v[id]; if (q) { int r = SH_I(q, 0x3C); SH_PF(SH_P(q, 0x24) + 0x1F); SH_PF(SH_P(q, 0x1C) + 0xC); if (r >= 0 && r < rn) SH_PF(rt + r); } } }
        if (i + 4 < n) { id = (unsigned)list[3 * (i + 4)]; if (id < cnt && v[id]) { int r = SH_I(v[id], 0x3C); if (r >= 0 && r < rn) SH_PF(rt[r] + 4); } }
        id = (unsigned)list[3 * i]; const unsigned char* p = id < cnt ? v[id] : 0; int c = p ? ix_cell(p, rt, rn, lim, day, year) : 255, t = c == 255 ? -1 : ix_nat(p);
        l->cell[i] = (unsigned char)(t < 0 ? 255 : c); l->nat[i] = (unsigned short)(t < 0 ? 0 : t); }
    l->list = list; l->n = n; l->sum = sum ? sum : ix_sum(list, n); l->gen = g_ix_gen; return l; }
/* what a byte means for this search: 1 = look at him, 2 = out, 3 = out if he counts as a foreigner. The tests of sx_out / sn_skip that need nothing else; p = somebody with this byte */
static int ix_mean(const sx_ctx* x, int kind, int cell, const unsigned char* p) { int na = cell & 1, a = cell >= 252 ? 0 : (cell >> 2) - ((cell >> 1) & 1), k = x->k, f = 0;
    if (kind == 1) return a < *g_sn_lo || a > *g_sn_hi ? 2 : x->r78 ? 3 : 1;
    if (a < 14 && !(a == 13 && na)) return 2;
    int nhlk = x->n && k == 0xA;
    if (x->n) { if (nhlk) { if (a > (x->n21 <= 0x22 ? 0x19 : 0x16)) return 2; } else if (a < 0x11 || ((k == 6 || k == 8) && a < 0x14 && na) || (k == 8 && a > 0x1B && na)) return 2; }
    else { if (k == 0xA || k == 0xC) { if (a > 0x14) return 2; if (!x->na) f = 1; }
        if (a < 0x14 && x->na && x->c30 && !x->cmax) return 2;
        if (x->na && x->lvl == 1 && !x->chl && a < 0x15) return 2;
        if ((!x->chl && a < 0x15) || k == 8) f = 1; }
    if (x->r78) f = 1;
    if (x->f73) { if ((unsigned char)(a - 0x14) > 5) return 2; f = 1; }
    if (x->chl && (k != 0xA || x->n21 > 0x1B) && !sx_old(x, p, a, 0, 0x10)) return 2;
    if (!nhlk) { if (x->cmax > 0 && sx_old(x, p, a, 0, -1)) return 2;
        if (!x->chl && !x->ja) { if (x->cmax > 0 && sx_old(x, p, a, 1, -1)) return 2; if (x->r25) f = 1;
            if (x->na && (k == 2 || k == 4 || k == 6)) { int t = x->team; if (t == 1 && a < 0x19) return 2; if (!x->f29 && ((t == 2 && a > 0x22 && (a >= 0x24 || k != 2)) || ((t == 3 || t == 4) && a > 0x20 && (a >= 0x22 || k != 2)))) return 2; } } }
    return f ? 3 : 1; }
/* 1 = out. i = place in the list */
static int ix_out(const sx_ctx* x, const ix_list* l, int kind, int i, unsigned char** v, const unsigned char* tf) { int c = l->cell[i]; if (c == 255) return 0; int t = g_ix_tab[c], id = l->list[3 * i];
    if (!t) t = g_ix_tab[c] = (unsigned char)ix_mean(x, kind, c, v[id]);
    if (t == 3) t = ix_forn(x->club, v[id], l->nat[i]) ? 2 : 1;
    return t == 2 && (kind != 1 || !(tf[id * 10] & 2)); }
/* a new search or a new index: forget what the bytes meant */
static void ix_start(ix_list* l, int kind, int i, const unsigned char* club) { ix_group(club); if (g_ix_ep == g_sx_ep && g_ix_cur == l && g_ix_lgen == l->gen && g_ix_kind == kind) return; g_sx_ep++; g_ix_ep = g_sx_ep; g_ix_cur = l; g_ix_lgen = l->gen; g_ix_kind = kind; g_ix_qh = g_ix_qt = 0; g_ix_s = i; memset(g_ix_tab, 0, sizeof g_ix_tab); }
static int ix_kind(const unsigned char* f) { if (!g_ix_on || !sn_plain()) return -1; if (sx_fits(f)) return 0; return sn_fits(f) && *g_sn_tm ? 1 : -1; }
static int __cdecl ix_players(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f, int kind) {
    ix_list* l = ix_get(list, n, i == 0); if (!l) return sx_scan(list, i, n, need, club, f);
    IX_ENV; unsigned char *fl = *g_sh_flag, *tf = kind ? SH_P(*g_sn_tm, 0x998) : 0; const unsigned char *self = SH_P(f, 0x284), *cb = SH_P(*g_sx_cm, 4); sx_ctx x; sx_make(&x, f, need, club, i); ix_start(l, kind, i, x.club);
    int lo = SH_I(f, 0xD0), hi = SH_I(f, 0xD4), lof = x.lvl == 3 ? 0 : (x.k == 0xA || x.k == 0xC) ? 0xE : 0xC;
    if (n > 0 && !(++g_ix_aud & 7)) { int j = (int)(((g_ix_aud >> 3) * 7919u) % (unsigned)n); unsigned id = (unsigned)list[3 * j]; int c = l->cell[j]; if (c != 255 && (id >= cnt || !v[id] || c != ix_cell(v[id], rt, rn, lim, day, year) || ix_nat(v[id]) != l->nat[j])) {
        if (g_ix_bad++ < 20) logf_("speed index: OUT OF STEP, person %u, entry %d", id, j); g_ix_gen++; g_ix_ep = 0; return ix_players(list, i, n, need, club, f, kind); } }
    if (g_ix_s < i) g_ix_s = i; while (g_ix_qh != g_ix_qt && g_ix_q[g_ix_qh & 63] < i) g_ix_qh++;
    const unsigned char *sm = 0, *se = 0, *fit = 0, *tq = 0, *by = 0; int smn = 0; { const unsigned char *q = *(unsigned char**)VA(0xFA257C), *w = *(unsigned char**)VA(0xF8CA34); if (g_vq_on == 1 && !kind && q && w && *g_sn_tm) { sm = SH_P(q, 0x30); se = SH_P(q, 4); fit = SH_P(w, 0); tq = SH_P(*g_sn_tm, 0x998); void* db = *g_sh_db; by = *(unsigned char**)VA(0xFA25D4); smn = ((int (__fastcall*)(void*, void*))((void**)*(void**)db)[0x38 / 4])(db, 0); } }   /* rows of the season table: 0x746A44 */
    const unsigned char* ce = l->cell; int s = g_ix_s, s0 = s, r = n; unsigned h = g_ix_qh, t = g_ix_qt;
    for (;;) { unsigned id;
        while (t - h < 25 && s < n) { while (s < n && ((!kind && g_ix_tab[ce[s]] == 2) || ix_out(&x, l, kind, s, v, tf))) s++; if (s < n) { id = (unsigned)list[3 * s]; if (id < cnt) SH_PF(v + id); g_ix_q[t++ & 63] = s++; } }
        if (h == t) break;
        if (t - h > 16) { id = (unsigned)list[3 * g_ix_q[(h + 16) & 63]]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x40); SH_PF(q + 0x77); SH_PF(fl + id * 0x34 + 0x16); } }
        if (t - h > 8) { id = (unsigned)list[3 * g_ix_q[(h + 8) & 63]]; if (id < cnt) { unsigned char* q = v[id]; if (q) { int z = SH_I(q, 0x3C); q = SH_P(q, 0x24); SH_PF(q + 0xC); SH_PF(q + 0x14); if (z >= 0 && z < rn) SH_PF(rt + z); int c = (int)id < lim ? SH_I(fl, id * 0x34) : -1; if (c >= 0) SH_PF(cb + c * 0xFC + 0xD7);
                if (sm) { SH_PF(SH_P(v[id], 0x28) + 0x18); SH_PF(q + 0x40); SH_PF(fit + id * 0x2C); SH_PF(tq + id * 10); SH_PF(by + id); SH_PF(g_ix_bh + (id & 131071)); if (c >= 0) { SH_PF(cb + c * 0xFC); SH_PF(cb + c * 0xFC + 0xF8); } } } } }      /* what the value of a man (0x8F1300) reads: favourite clubs, season, fitness, deals, languages, contract */
        if (t - h > 4) { id = (unsigned)list[3 * g_ix_q[(h + 4) & 63]]; if (id < cnt && v[id]) { int z = SH_I(v[id], 0x3C); if (z >= 0 && z < rn) SH_PF(rt[z] + 4); if (sm) { unsigned char* q = SH_P(v[id], 0x24); if (q) SH_PF(sm + (unsigned)SH_I(q, 8) * 68 + 0x1C); q = SH_P(v[id], 0x34); SH_PF(q + 0x30); if (g_ix_lt) SH_PF(g_ix_lt + g_ix_bh[id & 131071] * 8); } } }
        if (sm && t - h > 2) { id = (unsigned)list[3 * g_ix_q[(h + 2) & 63]]; unsigned char* q = id < cnt && v[id] ? SH_P(v[id], 0x24) : 0; int z = q ? SH_I(q, 8) : -1; if (z >= 0 && z < smn) { z = SH_I(sm, z * 68 + 0x1C); if (z >= 0) { SH_PF(se + z * 0x4A); SH_PF(se + z * 0x4A + 0x48); } } }
        int e = g_ix_q[h & 63]; g_ix_live++; id = (unsigned)list[3 * e]; unsigned char* p = id < cnt ? v[id] : 0;
        if (p == self) { h++; continue; }
        if (!p) { r = e; break; }
        if ((p[0x40] & 0x20) || fl[SH_I(p, 8) * 0x34 + 0x16] || p[0x77] == 5 || p[0x77] == 0x10 || p[0x76] == 0x10 || p[0x76] == 5) { h++; continue; }
        unsigned char* d = SH_P(p, 0x24); int z = SH_I(p, 0x3C), old = z >= 0 && z < rn && SH_I(p, 8) < lim && sh_rights(rt[z], day, year);
        if (kind) { if (d && !(lof && SH_S(d, lof) < lo) && !(SH_S(d, 0x14) > hi)) { g_sn_c[0]++; int q = sn_skip(p, tf, 1); if (!q && x.r78 && !(tf[SH_I(p, 8) * 10] & 2) && sx_for(&x, p, d)) q = 1; if (!q && !old && g_vq_on == 1 && !(tf[SH_I(p, 8) * 10] & 2) && !vq_school(p, club)) { h++; continue; } if (!q) { g_sn_c[3]++; r = e; break; } g_sn_c[q]++; } if (old) { r = e; break; } }
        else { if (old) { r = e; break; } if (d && !(lof && SH_S(d, lof) < lo) && !(SH_S(d, 0x14) > hi)) { int q = sx_out(&x, p, d, fl, lim); if (!q) { if (g_vq_on != 1 || !vq_ask(&x, p, d, fl, lim, f, list + 3 * e)) { r = e; break; } } else g_sx_n[q]++; } }
        h++; }
    g_ix_qh = h; g_ix_qt = t; g_ix_s = s; g_ix_cut += (unsigned)(s - s0); g_sx_ki = r < n ? r : n; if (!kind) { g_sx_walked += (unsigned)(r - i); if (r < n) g_sx_passed++; } return r; }
/* staff: sh_scan's tests and the two that follow */
static int ix_ndays(const unsigned char* date) { static struct { unsigned d, t; int v, used; } m[256]; unsigned k; memcpy(&k, date, 4); unsigned t = *(const unsigned*)g_sh_today, h = (k * 2654435761u) >> 24; if (m[h].used && m[h].d == k && m[h].t == t) return m[h].v;
    unsigned char td[8] = { 0 }; memcpy(td, g_sh_today, 5); m[h].v = g_ix_days(date, 0, td); m[h].d = k; m[h].t = t; m[h].used = 1; return m[h].v; }
/* staff.inc and staffrole.inc have put their own rules at these two places (0x776B89 who may be approached, 0x776BB6 what he costs: nothing, unless a human's club has him). Where a call no longer goes to the engine's function, the test is left out here */
static int g_ix_gate, g_ix_cost; static int ix_stock(unsigned va, unsigned to) { const unsigned char* t = VA(va); int rel; memcpy(&rel, t + 1, 4); return t[0] == 0xE8 && t + 5 + rel == (const unsigned char*)VA(to); }
static int ix_price(const unsigned char* p, const unsigned char* need, const unsigned char* fl, int lim) { const unsigned char* c = SH_P(p, 0x34); if (g_ix_gate && c && SH_P(c, 0x30) && SH_I(SH_P(c, 0x30), 0xC) == 0x2AF8) return 1;      /* 0x776B90 */
    if (!g_ix_cost) return 0; c = sx_contract(p, fl, lim); if (!c || (c[0xDA] & 0x3F) != 2) return 0; int m = SH_I(c, 0x10); m = m <= -1 ? -1 : (int)((unsigned)m * 0x34u); m = (int)((unsigned)m * (unsigned)ix_ndays(c + 0xD5)) / 365; return m && m >= SH_I(need, 8); }   /* 0x776BF0 */
static void sfk_begin(const unsigned char* club, int job, int first); static int g_sfs_on; static unsigned g_sfs_cut; static int sfs_ask(const unsigned char* p, const unsigned char* need, const unsigned char* club, const unsigned char* fl, int lim, unsigned char* f);   /* speed_staff.inc */
static int __cdecl ix_staff(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) { IX_ENV; unsigned char* fl = *g_sh_flag; const unsigned char *self = SH_P(f, 0x284), *cb = SH_P(*g_sx_cm, 4); int lo = SH_I(f, 0x118), hi = SH_I(f, 0xD4); sfk_begin(club, need[0], !i); if (!i) { g_stc_gen++; g_ix_gate = ix_stock(0x776B89, 0x6B53C0); g_ix_cost = ix_stock(0x776BB6, 0x983540); }
    for (; i < n; i++) { unsigned id;
        if (i + 24 < n) { id = (unsigned)list[3 * (i + 24)]; if (id < cnt) SH_PF(v + id); }
        if (i + 16 < n) { id = (unsigned)list[3 * (i + 16)]; if (id < cnt) { unsigned char* q = v[id]; SH_PF(q + 8); SH_PF(q + 0x40); SH_PF(q + 0x77); SH_PF(fl + id * 0x34 + 0x16); } }
        if (i + 8 < n) { id = (unsigned)list[3 * (i + 8)]; if (id < cnt) { unsigned char* q = v[id]; if (q) { int z = SH_I(q, 0x3C), c = (int)id < lim ? SH_I(fl, id * 0x34) : -1; SH_PF(SH_P(q, 0x34) + 0x30); SH_PF(SH_P(q, 0x34) + 0x240); SH_PF(SH_P(q, 0x28) + 0xC); SH_PF(q + 0x7B); SH_PF(g_ix_bh + (id & 131071)); q = SH_P(q, 0x2C); SH_PF(q + 0xC); SH_PF(q + 0x14); SH_PF(q + 0x28); if (z >= 0 && z < rn) SH_PF(rt + z); if (c >= 0) { SH_PF(cb + c * 0xFC + 0x10); SH_PF(cb + c * 0xFC + 0xD5); } } } }
        if (i + 4 < n) { id = (unsigned)list[3 * (i + 4)]; if (id < cnt && v[id]) { int z = SH_I(v[id], 0x3C); if (z >= 0 && z < rn) SH_PF(rt[z] + 4); unsigned char* c = SH_P(v[id], 0x34); if (c) SH_PF(SH_P(c, 0x30) + 0xC); if (g_ix_lt) SH_PF(g_ix_lt + g_ix_bh[id & 131071] * 8); } }
        id = (unsigned)list[3 * i]; unsigned char* p = id < cnt ? v[id] : 0;
        if (p == self) continue;
        if (!p) return i;
        if ((p[0x40] & 0x20) || fl[SH_I(p, 8) * 0x34 + 0x16] || p[0x77] == 5 || p[0x77] == 0x10 || p[0x76] == 0x10 || p[0x76] == 5) continue;
        unsigned char* d = SH_P(p, 0x2C);
        if (d && !(lo > SH_S(d, 0xC)) && !(SH_S(d, 0x14) > hi) && SH_P(p, 0x34) != club) { if (!ix_price(p, need, fl, lim)) { if (!g_sfs_on) return i; int y = SH_I(p, 0x3C); if ((y >= 0 && y < rn && SH_I(p, 8) < lim && sh_rights(rt[y], day, year)) || !sfs_ask(p, need, club, fl, lim, f)) return i; g_sfs_cut++; continue; } g_ix_staff++; }
        int z = SH_I(p, 0x3C); if (z >= 0 && z < rn && SH_I(p, 8) < lim && sh_rights(rt[z], day, year)) return i; }
    return n; }
static const void* g_ix_mp;
static int __cdecl ix_scan(const int* list, int i, int n, const unsigned char* need, const unsigned char* club, unsigned char* f) { g_ix_mp = 0; if (f[0x1C] != 0xB) { g_sn_staff = 1; int r = ix_staff(list, i, n, need, club, f); g_sn_sp += r < n; return r; }
    int k = ix_kind(f); return k < 0 ? sx_scan(list, i, n, need, club, f) : ix_players(list, i, n, need, club, f, k); }
/* verify: people the engine let through its tests (called from the check places of speed_needs.inc and speed_walk.inc) and staff behind 0x776BF0 */
static void ix_check(unsigned char* f) { int kind = ix_kind(f); if (kind < 0) return; const int* list = *(const int**)(f + 0x18); int i = SH_I(f, 0x5C), n = SH_I(f, 0x114); if (!list || i < 0 || i >= n) return; ix_list* l = ix_get(list, n, i == 0); if (!l) return;
    unsigned cnt; unsigned char** v = sh_vec(0x44, &cnt); sx_ctx x; sx_make(&x, f, SH_P(f, 0x27C), SH_P(f, 0x280), i); ix_start(l, kind, i, x.club); g_ix_seen++; if (v[list[3 * i]] != SH_P(f, 0x84)) return;
    const unsigned char *p = SH_P(f, 0x84), *d = SH_P(p, 0x24), *tf = kind ? SH_P(*g_sn_tm, 0x998) : 0; if (ix_out(&x, l, kind, i, v, tf) || (kind && x.r78 && d && !(tf[SH_I(p, 8) * 10] & 2) && sx_for(&x, p, d))) { g_ix_bad++; sh_note("index", SH_I(p, 8), kind); } }
SH_USED void __cdecl ix_seen(unsigned char* f, const unsigned char* p) { unsigned cnt; sh_vec(0x44, &cnt); g_ix_seen++; g_ix_gate = ix_stock(0x776B89, 0x6B53C0); g_ix_cost = ix_stock(0x776BB6, 0x983540); if (ix_price(p, SH_P(f, 0x27C), *g_sh_flag, (int)cnt - 0x947)) { g_ix_bad++; sh_note("staff price", SH_I(p, 8), 0); } }
__attribute__((naked)) static void ix_v_stub(void) { __asm__ volatile("movl %esp,%eax\n\t pushl %ebp\n\t pushl %eax\n\t call _ix_seen\n\t addl $8,%esp\n\t movl %ebx,%ecx\n\t call *_g_ix_g20\n\t jmp *_g_ix_back"); }   /* 0x776BF6: mov ecx,ebx; call 0x421A20 */
/* "may this club sign him" (0x7B85F0) is asked twice in a row about the same person: at 0x7777C2 and again at 0x77784A. In between only 0x7B8C50 and getters run, which change nothing it reads.
   The second question gets the first answer; the answer is forgotten at every step of the walk. ini [speed] twice=1 */
typedef char (__fastcall *ix_may_fn)(void*, void*, void*, void*); static ix_may_fn g_ix_may; static const void* g_ix_mc; static char g_ix_mr; static unsigned g_ix_msaved, g_ix_mno, g_ix_mv; static unsigned* g_ix_mcon;
static char __fastcall ix_may1(void* tm, void* edx, void* club, void* p) { if (g_ix_mp && g_ix_mp == p && g_ix_mc == club) { *g_ix_mcon = g_ix_mv; return g_ix_mr; }   /* asked by speed_eval.inc a moment ago */
    g_ix_mr = g_ix_may(tm, edx, club, p); g_ix_mc = club; g_ix_mp = p; g_ix_mv = *g_ix_mcon; return g_ix_mr; }
static char __fastcall ix_may2(void* tm, void* edx, void* club, void* p) { int hit = g_ix_mp && g_ix_mp == p && g_ix_mc == club; g_ix_mp = 0; if (!hit) return g_ix_may(tm, edx, club, p); g_ix_msaved++;
    if (g_sh_verify) { char r = g_ix_may(tm, edx, club, p); sh_count(); if ((r != 0) != (g_ix_mr != 0) || *g_ix_mcon != g_ix_mv) { g_ix_mno++; sh_note("may sign", SH_I(p, 8), r); } return r; }
    *g_ix_mcon = g_ix_mv; return g_ix_mr; }
/* languages (0x6F1E30, 0x6F2380, 0x6F22F0): one sorted table of (person, language, level) for everybody, searched with the C runtime's bsearch and its call-back about 17 steps deep, up to 6 times for each person a club looks at.
   Here the place where each person's rows begin is kept (all places are filled in one pass when many are not known). A place is right when the row before it belongs to a smaller person number and the row at it does not;
   both are read from the table each time, so a table that has moved or grown only costs a full search. Two equal rows: the engine's bsearch. ini [speed] lang=1 */
typedef void* (__cdecl *ix_bs_fn)(const void*, const void*, unsigned, unsigned, void*); static ix_bs_fn g_ix_bs; static unsigned g_ix_bmiss, g_ix_bhit, g_ix_bfull;
static void* __cdecl ix_bsearch(const void* key, const void* base, unsigned n, unsigned sz, void* cmp) { if (!key || !base || !n || sz != 8 || n > 0x0FFFFFFF) return g_ix_bs(key, base, n, sz, cmp);
    g_ix_lt = (const unsigned char*)base; const unsigned char *b = (const unsigned char*)base, *q; int id = SH_I(key, 0), la = ((const signed char*)key)[4];
#define IX_LT(e) (SH_I(e, 0) < id || (SH_I(e, 0) == id && ((const signed char*)(e))[4] < la))
#define IX_EQ(e) (SH_I(e, 0) == id && ((const signed char*)(e))[4] == la)
    unsigned h = (unsigned)id & 131071, at = g_ix_bh[h];
    if (at <= n && (!at || SH_I(b + at * 8, -8) < id) && (at == n || SH_I(b + at * 8, 0) >= id)) g_ix_bhit++;
    else { if (++g_ix_bmiss >= 256) { g_ix_bmiss = 0; int o = -1; for (unsigned i = 0; i < n; i++) { int e = SH_I(b + i * 8, 0); if (e != o) g_ix_bh[(unsigned)(o = e) & 131071] = i; } }
        unsigned lo = 0, hi = n; while (lo < hi) { unsigned m = (lo + hi) >> 1; if (SH_I(b + m * 8, 0) < id) lo = m + 1; else hi = m; } at = lo; g_ix_bh[h] = at; g_ix_bfull++; }
    while (at < n && IX_LT(b + at * 8)) at++; q = b + at * 8;
    void* r = at < n && IX_EQ(q) ? (void*)q : 0; if (r && at + 1 < n && IX_EQ(q + 8)) return g_ix_bs(key, base, n, sz, cmp);
    if (g_sh_verify) { sh_count(); if (g_ix_bs(key, base, n, sz, cmp) != r) sh_note("language", id, la); }
    return r; }
/* calls after which the index is made again; whatever the call goes to now (speed_season.inc has its clock on one of them) is called first */
typedef int (__fastcall *ix_any_fn)(void*, void*); static ix_any_fn g_ix_w[3];
static int __fastcall ix_w0(void* m, void* edx) { int r = g_ix_w[0](m, edx); g_ix_gen++; return r; }
static int __fastcall ix_w1(void* m, void* edx) { int r = g_ix_w[1](m, edx); g_ix_gen++; return r; }
static int __fastcall ix_w2(void* m, void* edx) { int r = g_ix_w[2](m, edx); g_ix_gen++; return r; }
static int ix_wrap(unsigned va, int k, void* to) { unsigned char* t = VA(va); int rel; if (t[0] != 0xE8) return 0; memcpy(&rel, t + 1, 4); g_ix_w[k] = (ix_any_fn)(t + 5 + rel); rel = (int)((unsigned char*)to - (t + 5)); return sh_write(t + 1, (unsigned char*)&rel, 4); }
static void ps_daily(void);   /* speed_pass.inc */
static void sfs_daily(void);
static void ix_daily(void) { ps_daily(); vq_daily(); sfs_daily(); if (!g_ix_on) return; logf_("speed index: %u thrown out by the index, %u players looked at, %u staff too dear, index made %u times, %d nation pairs | %u checked, OUT OF STEP or different %u | %u second questions saved | languages: %u at once, %u searched", g_ix_cut, g_ix_live, g_ix_staff, g_ix_made, g_ix_natn, g_ix_seen, g_ix_bad, g_ix_msaved, g_ix_bhit, g_ix_bfull); g_ix_msaved = g_ix_bhit = g_ix_bfull = 0; g_ix_cut = g_ix_live = g_ix_staff = g_ix_made = g_ix_seen = 0; }
static void speed_index_install(void) {
    if (!g_ini[0] || !g_sx_on || !GetPrivateProfileIntA("speed", "index", 1, g_ini)) { logf_("speed index: off"); return; }
    static const unsigned char s1[7] = { 0x0F,0x85,0xD0,0x0D,0,0,0x8B }, s2[5] = { 0x80,0x7C,0x24,0x68,0 }, s3[12] = { 0x3B,0x46,0x08,0x0F,0x8D,0x32,0x10,0,0,0x8B,0xCB,0xE8 }, s4[13] = { 0x8A,0x87,0xDA,0,0,0,0x24,0x3F,0x3C,0x02,0x75,0x31,0x6A }, s5[5] = { 0xB8,0xB1,0xF9,0x8C,0xB3 }, s6[14] = { 0x8B,0x41,0x34,0x85,0xC0,0x74,0x13,0x8B,0x40,0x30,0x85,0xC0,0x74,0x0C }, s7[9] = { 0x8B,0x51,0x10,0x53,0x83,0xFA,0xFF,0x0F,0x8E };
    if (memcmp(VA(0x776E52), s1, 7) || memcmp(VA(0x776E4D), s2, 5) || memcmp(VA(0x776BED), s3, 12) || memcmp(VA(0x776BA6), s4, 13) || memcmp(VA(0x776BC7), s5, 5) || memcmp(VA(0x6B53C0), s6, 14) || memcmp(VA(0x983540), s7, 9)) { logf_("speed index: off, bytes differ"); return; }
    g_ix_days = (ix_days_fn)VA(0xC60DA0); unsigned char* e = VA(0x400000);
    if (ix_wrap(0x89F44C, 0, (void*)ix_w0) + ix_wrap(0x89F45C, 1, (void*)ix_w1) + ix_wrap(0x89F48C, 2, (void*)ix_w2) != 3) { logf_("speed index: off, the daily steps were not found"); return; }
    if (g_sh_verify) { unsigned char* t = VA(0x776BF6); g_ix_g20 = VA(0x421A20); g_ix_back = t + 7; g_ix_on = sh_jmp(t, (void*)ix_v_stub, 7); }
    else { g_ix_on = 1; g_sh_scan_fn = ix_scan; }
    static const unsigned char s9[9] = { 0x8B,0x0D,0xA4,0x25,0xFA,0,0x55,0x53,0xE8 }; int m = 0, w = 0;
    g_ix_may = (ix_may_fn)VA(0x7B85F0); g_ix_mcon = (unsigned*)VA(0xFA2530);
    if (sh_on("twice") && sh_is(VA(0x777842), s9, 9, 2, 0xFA25A4)) m = patch_call(e, 0x3777C2, 0x3B85F0, (void*)ix_may1, "speed: may he sign") + patch_call(e, 0x37784A, 0x3B85F0, (void*)ix_may2, "speed: may he sign");
    g_ix_bs = (ix_bs_fn)VA(0xCEFE03); if (sh_on("lang") && !memcmp(VA(0x6F2400), "\x8B\x4C\x24\x04\x85\xC9", 6)) { static const unsigned S[3] = { 0x2F1FAF, 0x2F2324, 0x2F23B1 }; for (int i = 0; i < 3; i++) w += patch_call(e, S[i], 0x8EFE03, (void*)ix_bsearch, "speed: languages"); }
    logf_("speed index: second questions %d/2, languages %d/3", m, w);
    logf_("speed index: %s%s", g_ix_on ? "on" : "off", g_ix_on && g_sh_verify ? ", VERIFY (the engine walks everybody)" : ""); }

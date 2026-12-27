/* fightstory.inc: a fight told as a story: why, how it starts, who has the better of it, how it ends, what comes after. Text only (notes: out/fightlines).
   The engine decides who fights, every punch and who wins. Here its fight events (400 to 410) get the line that fits what has really happened so far, some are left out (the engine sends about 17 punches a fight),
   and a reason, a verdict and an afterword are added. Nothing the match uses is changed: own dice, and the added lines do not count as events (g_fl_busy).
   A fight in the engine (0xAE0560, 0xADFA20): eng+0x2524 + 20 x slot: +0/+1 teams, +2/+3 roster numbers, +4/+5 what each man has left = (Strength + Natural Fitness) / 10 at the start. A punch costs the other man Strength / 50,
   a miss costs the thrower 5 or 10, a fall everything he has. The first at zero has lost. So "ahead" = the bigger share of his own strength left.
   Lines: pools MOD_FL_* in ehm_modern_lines.idx, read here and not by pools_load. Needs pest.inc, clauses.inc before it, replay.inc after it. */
#define FL_POOLS 110
static void rp_ident(unsigned char* e, int* v); static unsigned rp_mix(unsigned h, unsigned v);
#define FL_MEM 56
typedef struct { char name[32]; int ev, first, count; } flpool_t;
static flpool_t g_flp[FL_POOLS]; static int g_flp_n, g_fl_on, g_fl_mid = 3, g_fl_after = 2, g_fl_remember = 1, g_fl_logon; static int g_fl_busy; static const flpool_t* g_fl_dec;
static struct { int day; unsigned short key; } g_flm[FL_MEM]; static unsigned g_flm_n;   /* lines of the last fights of other days */
enum { FLK_NONE, FLK_PUNCH, FLK_MISS, FLK_TIE, FLK_HUG, FLK_JERSEY, FLK_FALL };
typedef struct { void* pl[2]; unsigned char on, primary, nev, since, shown, lead, last, lastby, trade, run, said, turns; unsigned char land[2], p0[2]; } flf_t;   /* lead: 0 nobody, 1 / 2 = the man the lines have put in front */
enum { FLS_FEEL = 1, FLS_TRADE = 2, FLS_POWER = 4, FLS_INSIDE = 8, FLS_TIRED = 16, FLS_MISS = 32, FLS_TIE = 64, FLS_BACK = 128 };
typedef struct { void *a, *v; unsigned at; unsigned char kind; fe_t t; } flinc_t;                     /* 1 big hit, 2 dirty, 3 on the goalie */
/* one match's own state (in RPV of replay.inc, empty at the start) */
static struct { void* eng; unsigned rng, ninc, nused; flf_t f[6]; flinc_t inc[16]; unsigned short used[96]; void* pair[8][2]; unsigned npair, pairs, seconds;
    struct { void *w, *l, *hurt, *inst; unsigned at; unsigned char on, bad, draw, trail, talked; } end; fe_t scrum, fo; } g_fl;   /* the last scrum and the last faceoff, for the clip (fightlead.inc) */
static unsigned fl_rnd(unsigned n) { unsigned x = g_fl.rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; g_fl.rng = x; return n ? (x >> 3) % n : 0; }
static const flpool_t* fl_pool(const char* n) { for (int i = 0; i < g_flp_n; i++) if (!strcmp(g_flp[i].name + 7, n)) return *(unsigned short*)((char*)g_exe_base + 0x131198C + g_flp[i].ev * 20) >= g_flp[i].first + g_flp[i].count ? &g_flp[i] : 0; return 0; }
/* a line of the pool: not heard tonight, not in the last fights of other days; when all of them were, any but tonight's */
static int fl_pick(const flpool_t* q, int day) { int c[44], n = 0, pi = (int)(q - g_flp), cnt = q->count > 44 ? 44 : q->count; unsigned nu = g_fl.nused < 96 ? g_fl.nused : 96;
    for (int pass = 0; pass < 2 && !n; pass++) for (int i = 0; i < cnt; i++) { unsigned short k = (unsigned short)(pi << 8 | i); int bad = 0; for (unsigned u = 0; u < nu; u++) if (g_fl.used[u] == k) bad = 1; if (!bad && !pass) for (int m = 0; m < FL_MEM; m++) if (g_flm[m].key == k && g_flm[m].day && g_flm[m].day != day) bad = 1; if (!bad) c[n++] = i; }
    int i = n ? c[fl_rnd((unsigned)n)] : (int)fl_rnd((unsigned)cnt); g_fl.used[g_fl.nused++ % 96] = (unsigned short)(pi << 8 | i); return q->first + i; }
static void fl_note(void* eng) { int day = game_day(eng); if (!day || !g_fl_remember || (g_fl_remember < 2 && *(int*)((char*)eng + 0x2998) < 0)) return;   /* only what somebody has seen */
    unsigned nu = g_fl.nused < 96 ? g_fl.nused : 96; for (unsigned u = 0; u < nu; u++) { int have = 0; for (int m = 0; m < FL_MEM; m++) if (g_flm[m].key == g_fl.used[u] && g_flm[m].day == day) have = 1; if (!have) { int k = (int)(g_flm_n++ % FL_MEM); g_flm[k].day = day; g_flm[k].key = g_fl.used[u]; } } }
static void fl_log(const flpool_t* q, int v, void* p1, void* p2) { if (g_fl_logon && g_log) fprintf(g_log, "FL %s %d p1=%d p2=%d\n", q->name + 7, v - q->first, p1 ? person_id(p1) : -1, p2 ? person_id(p2) : -1); }
/* a line of its own, right now. p3 and n may be missing */
static int fl_say(void* eng, const char* pool, void* p1, void* p2, void* p3, int n) { const flpool_t* q = fl_pool(pool); void* h = *(void**)((char*)eng + 0x2500); if (!q || !p1 || !readable(h, 64)) return 0;
    int v = fl_pick(q, game_day(eng)), s0 = g_ovr_id, s1 = g_ovr_variant, s2 = g_ovr_engine_owned; int t1 = PB(p1, 0x664), t2 = p2 ? PB(p2, 0x664) : !t1, i2 = p2 ? PB(p2, 0x665) : -1, i3 = p3 ? PB(p3, 0x665) : -1, t3 = p3 ? PB(p3, 0x664) : t1;
    g_fl_busy = 1; g_ovr_engine_owned = 0; g_ovr_id = 8000 + q->ev; g_ovr_variant = v; ((add_event_t)((char*)g_exe_base + 0x7051A0))(h, 8000 + q->ev, eng, PB(p1, 0x665), t1, i2, t2, i3, t3, n); g_ovr_id = s0; g_ovr_variant = s1; g_ovr_engine_owned = s2; g_fl_busy = 0; fl_log(q, v, p1, p2); return 1; }
/* the engine's own event gets this line (and its players in this order) */
static int fl_put(unsigned* a, const char* pool, void* p1, void* p2) { const flpool_t* q = fl_pool(pool); if (!q) return 0; int v = fl_pick(q, game_day((void*)a[1])); a[0] = 8000 + q->ev; g_ovr_id = (int)a[0]; g_ovr_variant = v; g_ovr_engine_owned = 1;
    a[2] = PB(p1, 0x665); a[3] = PB(p1, 0x664); a[4] = PB(p2, 0x665); a[5] = PB(p2, 0x664); a[7] = a[3]; fl_log(q, v, p1, p2); return 1; }
static void fl_stock(unsigned* a, int id, int v, void* p1, void* p2) { a[0] = 8000 + id; g_ovr_id = 8000 + id; g_ovr_variant = v; g_ovr_engine_owned = 1; a[2] = PB(p1, 0x665); a[3] = PB(p1, 0x664); a[4] = PB(p2, 0x665); a[5] = PB(p2, 0x664); a[7] = a[3]; }
static void fl_drop(unsigned* a) { a[0] = 0; if (g_ovr_engine_owned) { g_ovr_engine_owned = 0; g_ovr_id = g_ovr_variant = -1; } }   /* the engine's own way out of add_event: an id under 8000. A line chosen for it must not wait for the next event */
static int fl_age(void* pl) { unsigned* st = staff_of(pl); return readable(st, 0x90) ? person_age((unsigned char*)st) : 27; }
static int fl_star(void* pl) { return pl_ca(pl, 0) >= g_star_ca; }
static int fl_score(void* e, int sd) { return pest_score_of((unsigned char*)e, sd & 1); }
static int fl_stage(unsigned char* e) { unsigned char* fx = *(unsigned char**)(e + 0x17bc); if (!fx) fx = rp_fixture(e); int st = readable(fx, 0x26) ? *(short*)(fx + 0x24) : 0; return st > 0 && (e[0x17b2] >= 10 || !(e[0x17b8] & 0x40)); }
/* fights this season before tonight; -1 = not to be said (playoffs, preseason, no record) */
static int fl_season(void* pl) { unsigned char* e = *(unsigned char**)((char*)pl + 0x24); unsigned* st = staff_of(pl); int doy = *(unsigned short*)(e + 0x17d0); if (!readable(st, 0x90) || fl_stage(e) || (doy >= 180 && doy < 274)) return -1;
    unsigned char* r = season_rec((unsigned char*)st); return r && readable(r, 0x58) && r[0xC] >= 1 && r[0xC] <= 90 && r[0x54] <= 60 ? r[0x54] : -1; }
static int fl_games(void* pl) { unsigned* st = staff_of(pl); unsigned char* r = readable(st, 0x90) ? season_rec((unsigned char*)st) : 0; return r && readable(r, 0x58) ? r[0xC] : 0; }
static flinc_t* fl_inc_of(void* who, int team, int kind) { int n = g_fl.ninc < 16 ? (int)g_fl.ninc : 16; flinc_t* b = 0; for (int i = 0; i < n; i++) { flinc_t* r = &g_fl.inc[i]; if (r->a == who && r->kind == kind && (!r->v || PB(r->v, 0x664) == team) && (!b || r->at > b->at)) b = r; } return b; }
static void fl_inc_add(void* a, void* v, int kind) { if (!readable(a, 0x800) || (v && !readable(v, 0x800))) return; flinc_t* r = &g_fl.inc[g_fl.ninc ? (g_fl.ninc - 1) & 15 : 0]; if (g_fl.ninc && r->a == a && r->v == v && r->kind == kind && g_game_events - r->at < 40) return; r = &g_fl.inc[g_fl.ninc++ & 15]; r->a = a; r->v = v; r->kind = (unsigned char)kind; r->at = g_game_events; r->t = fe_now(*(void**)((char*)a + 0x24)); }
/* what is remembered from earlier games: the heaviest thing between them. *off = the man who has to answer */
static int fl_grudge(void* a, void* b, void** off, int* ago) { int ia = person_id(a), ib = person_id(b), ca = club_id(a), cb = club_id(b), day = g_mem.today, best = -1; float bs = 11; if (ia < 0 || ib < 0) return -1; for (int i = 0; i < g_mem.n; i++) { mem_rec* r = &g_mem.r[i]; if (r->day >= day || r->strength <= bs) continue;
        int t = r->type; if (t == MT_FIGHT) { if ((r->actor == ia && r->victim == ib) || (r->actor == ib && r->victim == ia)) { best = t; bs = r->strength; *off = a; *ago = day - r->day; } continue; }
        if (t != MT_HIT_ON_STAR && t != MT_DIRTY_PENALISED && t != MT_DIRTY_UNCALLED && t != MT_INJURY_DIRTY && t != MT_INJURY_SEVERE_DIRTY) continue;
        if (r->actor == ia && r->victim_club == cb && ca != cb) { best = t; bs = r->strength; *off = a; *ago = day - r->day; } else if (r->actor == ib && r->victim_club == ca && ca != cb) { best = t; bs = r->strength; *off = b; *ago = day - r->day; } } return best; }
typedef struct { const char* pool; void *p1, *p2, *p3; int bad, n; fe_t t; } flwhy_t;   /* bad: there is something to be angry about */
static int fl_why_event(void* eng, void* a, void* b, flwhy_t* w) { w->t.ms = -1; void* o[2] = { a, b }; for (int kind = 3; kind >= 1; kind--) { flinc_t* x = 0; int k = 0; for (int i = 0; i < 2; i++) { flinc_t* r = fl_inc_of(o[i], PB(o[i ^ 1], 0x664), kind); if (r && (!x || r->at > x->at)) { x = r; k = i; } } if (!x) continue;
        inc_t* rec = kind == 3 ? 0 : inc_rec(eng, person_id(o[k]), club_id(o[k ^ 1])); if (kind == 2 && (!rec || rec->kind < 2)) continue;   /* the referee and the mod have to agree that it was dirty */
        void* v = x->v && x->v != o[k ^ 1] ? x->v : 0; w->p1 = o[k]; w->p2 = o[k ^ 1]; w->p3 = v; w->bad = 1; w->t = x->t; w->pool = kind == 3 ? "WHY_GOALIE" : kind == 2 ? (v ? "WHY_DIRTY3" : "WHY_DIRTY") : v ? (pl_protected(v) ? "WHY_STAR3" : "WHY_HIT3") : "WHY_HIT"; return 1; }
    unsigned a1 = 0, a2 = 0; int d1 = inc_find(eng, person_id(a), club_id(b), &a1), d2 = inc_find(eng, person_id(b), club_id(a), &a2); if (d1 || d2) { int f = d1 && (!d2 || a1 <= a2); w->p1 = f ? a : b; w->p2 = f ? b : a; inc_t* rec = inc_rec(eng, person_id(w->p1), club_id(w->p2)); w->pool = rec && rec->kind >= 2 ? "WHY_DIRTY" : "WHY_HIT"; w->bad = 1; if (rec) w->t = rec->t; return 1; }
    int e1 = inc_find_club(eng, club_id(a), club_id(b), &a1), e2 = inc_find_club(eng, club_id(b), club_id(a), &a2); if ((e1 || e2) && fl_rnd(100) < 55) { int f = e1 && (!e2 || a1 <= a2); w->p1 = f ? a : b; w->p2 = f ? b : a; w->pool = "WHY_TEAM"; w->bad = 1; int ca = club_id(w->p1), cb = club_id(w->p2); inc_t* q = 0; for (unsigned i = 0; i < g_inc_n && i < 32; i++) { inc_t* r = &g_inc[i]; if (r->eng == eng && r->aclub == ca && r->vclub == cb && (!q || r->at > q->at)) q = r; } if (q) w->t = q->t; return 1; } return 0; }
/* the clip and the line have the same reason (fightlead.inc) */
static void fl_lead(void* eng, const flwhy_t* w) { int g = w->pool && (!strncmp(w->pool, "WHY_GRUDGE", 10) || !strncmp(w->pool, "WHY_REMATCH", 11)); fe_lead(eng, w->pool, &w->t, g, w->p1, &g_fl.scrum, &g_fl.fo, g_fl_logon);
    if (g_fe_log && g_log && w->pool && w->t.ms >= 0) fprintf(g_log, "FEANS off=%d by=%d for=%d F=%d age=%d dt=%d %s\n", person_id(w->p1), person_id(w->p2), w->p3 ? person_id(w->p3) : -1, PS(w->p2, 0x6fe), fl_age(w->p2), *(int*)((char*)eng + 0x1730) - w->t.ms, w->pool); }
/* a = the man who asked, b = the man who said yes */
static void fl_why(void* eng, void* a, void* b, flwhy_t* w) { memset(w, 0, sizeof *w); w->t.ms = -1; w->p1 = a; w->p2 = b; unsigned char* e = (unsigned char*)eng; int po = fl_stage(e), same = 0; for (unsigned i = 0; i < g_fl.npair && i < 8; i++) if ((g_fl.pair[i][0] == a && g_fl.pair[i][1] == b) || (g_fl.pair[i][0] == b && g_fl.pair[i][1] == a)) same = 1;
    if (same) { w->pool = "WHY_SAMEPAIR"; w->bad = 1; return; } if (fl_why_event(eng, a, b, w)) return;
    { void* off = a; int ago = 0, t = fl_grudge(a, b, &off, &ago); if (t >= 0) { w->p1 = off; w->p2 = off == a ? b : a; w->pool = t == MT_FIGHT ? "WHY_REMATCH" : t == MT_HIT_ON_STAR ? "WHY_GRUDGE_STAR" : t == MT_INJURY_DIRTY || t == MT_INJURY_SEVERE_DIRTY ? "WHY_GRUDGE_INJ" : "WHY_GRUDGE_DIRTY"; w->bad = t != MT_FIGHT;
        if (ago >= 2 && ago <= 45 && fl_rnd(100) < 45) { w->pool = t == MT_FIGHT ? "WHY_REMATCH_DAYS" : "WHY_GRUDGE_DAYS"; w->n = ago; } return; } }
    struct { const char* p; void *x, *y; int w; } c[14]; int n = 0, tot = 0; float fa = a20(a, 0x6fe), fb = a20(b, 0x6fe); int ta = PB(a, 0x664), df = fl_score(e, ta) - fl_score(e, ta ^ 1);
#define FLC(P, X, Y, W) { c[n].p = P; c[n].x = X; c[n].y = Y; c[n].w = W; tot += W; n++; }
    if (PB(a, 0x78e)) FLC("WHY_AGAIN", a, b, 60) else if (PB(b, 0x78e)) FLC("WHY_AGAIN", b, a, 60)
    if (fa >= .62f && fb >= .62f) FLC("WHY_STAGED", a, b, 60) if (df <= -2 || (df == -1 && e[0x1739] >= 3)) FLC("WHY_SPARK", a, b, 45) if (e[0x1739] == 3 && (df >= 4 || df <= -4)) FLC("WHY_LATE", a, b, 45)
    { void* s = fl_star(a) && fa < .45f ? a : fl_star(b) && fb < .45f ? b : 0; if (s) FLC("WHY_SKILL", s, s == a ? b : a, 90) }
    { float ga = a20(a, 0x712), gb = a20(b, 0x712); if (ga >= .7f && ga > gb + .15f) FLC("WHY_PEST", a, b, 45) else if (gb >= .7f && gb > ga + .15f) FLC("WHY_PEST", b, a, 45) }
    for (int i = 0; i < 2; i++) { void* x = i ? b : a; if (fl_age(x) <= 21 && fl_age(i ? a : b) >= 24 && fl_season(x) == 0 && !PB(x, 0x78e) && a20(x, 0x6fe) < .6f && !mem_recent_fights(&g_mem, person_id(x), g_mem.today, 400)) { FLC("WHY_KID", x, i ? a : b, 70) break; } }
    if (fa > fb + .28f) FLC("WHY_MISMATCH", a, b, 45) else if (fb > fa + .28f) FLC("WHY_MISMATCH", b, a, 45)
    if (po) FLC("WHY_PLAYOFF", a, b, 60) if (e[0x1807]) FLC("WHY_RIVAL", a, b, 40) FLC("WHY_PLAIN", a, b, 35)
#undef FLC
    int r = (int)fl_rnd((unsigned)tot); for (int i = 0; i < n; i++) if ((r -= c[i].w) < 0) { w->pool = c[i].p; w->p1 = c[i].x; w->p2 = c[i].y; return; } }
/* who fights and who has won, on the ice too: the words of the commentary are gone after a moment */
static void fl_last(void* pl, char* o, int cap) { char n[64] = ""; unsigned* st = staff_of(pl); if (readable(st, 0x90)) name_ascii((unsigned char*)st, n, sizeof n); char* k = strrchr(n, ' '); snprintf(o, cap, "%s", k ? k + 1 : n); }
static void fl_sign(void* eng, void* a, void* b, int how) { if (!g_v2_on || !v2_seen((unsigned char*)eng)) return; char x[24], y[24], s[56]; fl_last(a, x, 13); fl_last(b, y, 13); int k = v2_ix(a), j = v2_ix(b); if (!x[0] || !y[0] || k < 0 || j < 0) return;
    snprintf(s, sizeof s, how == 0 ? "%.10s vs %.10s" : how == 1 ? "%.10s beats %.10s" : "%.9s, %.9s: even", x, y); s[23] = 0; v2_label(-1, (g_v2.m[k].x + g_v2.m[j].x) / 2, (g_v2.m[k].y + g_v2.m[j].y) / 2 - 60, s, how ? 5000 : 4200); }
/* A finished game that is opened again is played again by the engine. When it does not come out as the same match (the career has moved on, the program was started anew), a penalty can fall that never was. The record of the
   game (slot 0x20: events of 8 bytes from +0x30, number and team, man, type, second) says what did happen: a penalty that is not in it is not announced. 1 = not in the record */
static int fl_never(int ev, const unsigned* a) { if (ev < 8062 || ev > 8096 || ev == 8092 || ev == 8094) return 0; unsigned char* e = (unsigned char*)a[1]; if (!readable(e, 0x2A00) || e[0x9F0] != 1 || e[0x2600]) return 0; const unsigned char* r = (unsigned char*)bx_get(0x20);
    if (!r || !readable(r, 0x17F0) || *(int*)r != *(int*)(e + 0x17C8) || *(int*)(r + 4) != *(int*)(e + 0x17CC) || *(unsigned short*)(r + 8) != *(unsigned short*)(e + 0x17D0)) return 0; int s = AI32(e, 0x1730) / 1000, n = 0; for (int i = 0; i < 100 && r[0x30 + 8 * i] != 0xFF; i++) { const unsigned char* q = r + 0x30 + 8 * i; if (!q[0]) break; n++; int d = *(unsigned short*)(q + 6) - s; if ((q[0] & 1) == ((a[3] & 255) != 0) && q[1] == (a[2] & 255) && d >= -1 && d <= 1) return 0; }
    static int said; if (n && g_log && said++ < 60) fprintf(g_log, "REPLAY finished game is another match: penalty %d at %d:%02d for team %d man %d is not in its record (%d events)\n", ev - 8000, s / 60, s % 60, (int)(a[3] & 255), (int)(a[2] & 255), n); return n > 0; }
static flf_t* fl_find(void* a, void* b) { for (int i = 0; i < 6; i++) if (g_fl.f[i].on && ((g_fl.f[i].pl[0] == a && g_fl.f[i].pl[1] == b) || (g_fl.f[i].pl[0] == b && g_fl.f[i].pl[1] == a))) return &g_fl.f[i]; return 0; }
/* what the two have left, in the order of f->pl. 0 = the engine has no such fight */
static int fl_left(unsigned char* e, flf_t* f, int* l) { for (int k = 0; k < 6; k++) { unsigned char* s = e + 0x2524 + 20 * k; if (s[2] == 0xFF) continue; for (int o = 0; o < 2; o++) if (s[2 + o] == PB(f->pl[0], 0x665) && s[o] == PB(f->pl[0], 0x664) && s[3 - o] == PB(f->pl[1], 0x665) && s[1 - o] == PB(f->pl[1], 0x664)) { l[0] = (signed char)s[4 + o]; l[1] = (signed char)s[5 - o]; return 1; } } return 0; }
static void fl_start(void* eng, int ev, unsigned* a, void* asked, void* said) { void *p = player_at(eng, (int)a[3] & 0xff, (int)a[2] & 0xff), *q = player_at(eng, (int)a[5] & 0xff, (int)a[4] & 0xff); if (!p || !q || PB(p, 0x664) == PB(q, 0x664)) return; if (!asked) asked = p; if (!said) said = q;
    int act = 0; flf_t* f = 0; for (int i = 0; i < 6; i++) { if (g_fl.f[i].on) { int l[2]; if (!fl_left(eng, &g_fl.f[i], l)) g_fl.f[i].on = 0; else act = 1; } } for (int i = 0; i < 6 && !f; i++) if (!g_fl.f[i].on) f = &g_fl.f[i]; if (!f) return;
    memset(f, 0, sizeof *f); f->on = 1; f->pl[0] = asked; f->pl[1] = said; f->primary = !act; if ((PB(p, 0x66a) & 1) || (PB(q, 0x66a) & 1)) { if (!act) g_fl.end.bad = 0; if (g_brawl_text) fl_drop(a); return; }   /* goalies open with a line of their own (402) */
    if (act) { if (g_fl.pairs++ < 2) fl_put(a, "START_SECOND", p, q); else fl_drop(a); return; }   /* more than three pairs: that is what the brawl lines are for */
    g_fl.pairs = g_fl.seconds = 0; fl_sign(eng, p, q, 0);
    g_fl.end.on = 0; g_fl.end.bad = 0; g_fl.end.talked = 0; int own = g_ovr_variant >= 0 && (g_ovr_id & 0xffff) == (int)a[0]; flwhy_t w; int step = own && a[0] == 8400;
    if (ev == 8400 && !own) { memset(&w, 0, sizeof w); if (fl_why_event(eng, asked, said, &w) && w.p2 == p) { g_fl.end.bad = 1; fl_say(eng, w.pool, w.p1, w.p2, w.p3, 0); } else w.t.ms = -1; fl_lead(eng, &w); g_fl.end.bad = 1; return; }   /* he jumps him: the engine's own lines */
    fl_why(eng, asked, said, &w); g_fl.end.bad = (unsigned char)w.bad; fl_lead(eng, &w); if (g_fe_on && step && w.t.ms >= 0) { fl_say(eng, w.pool, w.p1, w.p2, w.p3, w.n); return; }   /* first why, then who steps in */
    if (step) { g_fl.end.bad = 0; if (fl_rnd(100) < 45) return; w.pool = "WHY_STEPUP"; w.p1 = p; w.p2 = q; w.p3 = 0; } else if (own && !(g_fe_on && w.t.ms >= 0) && fl_rnd(100) < 25) return;   /* sometimes the older one-line openings */
    if (!fl_say(eng, w.pool, w.p1, w.p2, w.p3, w.n)) return; if (own) { g_ovr_id = g_ovr_variant = -1; g_ovr_engine_owned = 0; a[0] = 8401; }
    float fa = a20(p, 0x6fe), fb = a20(q, 0x6fe), wp = a20(w.p1, 0x710) + a20(w.p1, 0x6fe) + a20(w.p1, 0x708); int st = !strcmp(w.pool, "WHY_STAGED");
    if (!step && !st && strcmp(w.pool, "WHY_TEAM") && strcmp(w.pool, "WHY_SPARK") && strcmp(w.pool, "WHY_SKILL") && strcmp(w.pool, "WHY_KID") && wp < 1.45f && w.bad && fl_rnd(100) < 70) { fl_put(a, "START_RELUCTANT", w.p1, w.p2); return; }
    if (a20(p, 0x6f2) >= .72f && a20(q, 0x6f2) >= .72f && fl_rnd(100) < 35) { fl_put(a, "START_BIG", p, q); return; }
    if (!w.bad && fl_rnd(100) < 25) { static const unsigned char ok[5] = { 0, 14, 15, 16, 17 }; for (int t = 0; t < 4; t++) { int v = ok[fl_rnd(5)]; unsigned short k = (unsigned short)(0xFF00 | v); int dup = 0; for (unsigned u = 0; u < g_fl.nused && u < 96; u++) if (g_fl.used[u] == k) dup = 1; if (dup) continue; g_fl.used[g_fl.nused++ % 96] = k; fl_stock(a, 401, v, p, q); return; } }
    fl_put(a, st || (!w.bad && fa >= .55f && fb >= .55f && fl_rnd(100) < 70) ? "START_WILLING" : "START_QUICK", p, q); }
/* one blow, miss, hold or fall. x = the man who does it */
static void fl_blow(void* eng, int ev, unsigned* a) { void *px = player_at(eng, (int)a[3] & 0xff, (int)a[2] & 0xff), *py = player_at(eng, (int)a[5] & 0xff, (int)a[4] & 0xff); if (!px || !py) return; flf_t* f = fl_find(px, py); if (!f) return;
    int x = f->pl[1] == px, y = x ^ 1, l[2]; if (!fl_left(eng, f, l)) return; if (!f->nev) for (int i = 0; i < 2; i++) f->p0[i] = (unsigned char)(l[i] > 0 ? l[i] : 1); if (f->nev < 250) f->nev++; if (f->since < 250) f->since++;
    int kind = ev <= 8405 ? FLK_PUNCH : ev == 8406 ? FLK_MISS : ev == 8407 ? FLK_TIE : ev == 8408 ? FLK_HUG : ev == 8409 ? FLK_JERSEY : FLK_FALL, pow_ = PS(px, 0x6f2) / 50, none = l[y] < 0 || l[x] < 0; if (pow_ < 2) pow_ = 2; float was = (float)l[x] / f->p0[x] - (float)l[y] / f->p0[y]; int m[2] = { l[0], l[1] };
    if (kind == FLK_PUNCH) { m[x] -= 1; m[y] -= pow_; } else if (kind == FLK_MISS) m[x] -= 5; else if (kind == FLK_TIE) { m[x] -= 1; m[y] -= 2; } else if (kind == FLK_HUG) { m[x] -= 2; m[y] -= 2; } else if (kind == FLK_JERSEY) { m[x] -= 5; m[y] -= 10; } else m[x] = 0;
    float hx = (float)m[x] / f->p0[x], hy = (float)m[y] / f->p0[y], d = hx - hy; (void)was; if (kind == FLK_PUNCH) { if (f->lastby == x + 1) f->run++; else { f->run = 1; if (f->lastby) f->trade++; } f->lastby = (unsigned char)(x + 1); if (f->land[x] < 250) f->land[x]++; } int landed = f->land[0] + f->land[1], prev = f->last, over = kind == FLK_PUNCH ? m[y] <= 0 && l[y] > 0 : 0; (void)prev; f->last = (unsigned char)kind;
    if (!f->primary) { fl_drop(a); return; } const char* p = 0; void *p1 = px, *p2 = py; int must = 0, lead = f->lead, room = f->shown < g_fl_mid + (f->nev > 14) && f->since >= 2;
    if (kind == FLK_FALL) { if (!none && fl_rnd(100) < 60) { p = "FALL"; must = 1; } }
    else if (kind == FLK_JERSEY) { p = "JERSEY"; must = 1; }
    else if (over) p = 0;   /* the last blow belongs to the verdict */
    else if (none) { if (!(f->said & FLS_FEEL) && l[y] < 0 && kind == FLK_PUNCH) { p = "NOANSWER"; must = 1; f->said |= FLS_FEEL; f->lead = (unsigned char)(x + 1); } }
    else if (kind == FLK_PUNCH) {
        if (landed == 1) { if (fl_rnd(100) < 78) { p = "FIRST"; must = 1; } f->said |= FLS_FEEL; }
        else if (f->turns < 2 && lead == y + 1 && d > .10f) { p = "TURN"; must = 1; f->lead = (unsigned char)(x + 1); f->turns++; }
        else if (f->turns == 2 && lead == y + 1 && d > .10f) { f->turns = 3; f->lead = 0; if (!(f->said & FLS_TRADE)) { p = "TRADE"; f->said |= FLS_TRADE; must = 1; } }   /* back and forth: from here on nobody is in front until the verdict */
        else if (landed == 2 && f->run == 1 && f->since == 1 && fl_rnd(100) < 55) { p = "REPLY"; must = 1; }
        else if (f->turns < 3 && lead != x + 1 && d > .22f && f->land[x] >= f->land[y] && f->land[x] >= 2) { p = "AHEAD"; must = f->shown < g_fl_mid + 1; if (must || room) f->lead = (unsigned char)(x + 1); }
        else if (room && lead == x + 1 && d > .38f && f->run >= 3) { p = "PILE"; f->shown++; }
        else if (room && lead == y + 1 && d < -.15f && !(f->said & FLS_BACK)) { p = "BACK"; f->said |= FLS_BACK; }
        else if (room && f->nev >= 8 && hx < .42f && hy < .42f && !(f->said & FLS_TIRED)) { p = "TIRED"; f->said |= FLS_TIRED; }
        else if (room && !lead && d < .2f && d > -.2f && f->trade >= 3 && f->land[0] >= 2 && f->land[1] >= 2 && !(f->said & FLS_TRADE)) { p = "TRADE"; f->said |= FLS_TRADE; }
        else if (room && pow_ >= 9 && !(f->said & FLS_POWER) && fl_rnd(100) < 45) { p = "POWER"; f->said |= FLS_POWER; }
        else if (room && landed >= 3 && !(f->said & FLS_INSIDE) && fl_rnd(100) < 40) { p = "INSIDE"; f->said |= FLS_INSIDE; } }
    else { int behind = d < -.15f && lead != x + 1, front = d > .15f && lead == x + 1;
        if (!landed) { if (!(f->said & FLS_FEEL)) { p = "FEEL"; must = 1; f->said |= FLS_FEEL; } }
        else if (!room) p = 0;
        else if (f->nev >= 8 && hx < .42f && hy < .42f && kind != FLK_MISS && !(f->said & FLS_TIRED)) { p = "TIRED"; f->said |= FLS_TIRED; }
        else if (kind == FLK_MISS) { if (!(f->said & FLS_MISS)) { if (behind) p = "MISS_BEHIND"; else if (!front && fl_rnd(100) < 45) p = "MISS"; if (p) f->said |= FLS_MISS; } }
        else if (!(f->said & FLS_TIE)) { p = behind ? "HANG" : front ? "HOLD_AHEAD" : d <= .22f && d >= -.22f ? "TIE" : 0; if (p) f->said |= FLS_TIE; } }
    if (!p || !(must || room) || !fl_put(a, p, p1, p2)) { fl_drop(a); return; }
    f->shown++; f->since = 0; if (!strcmp(p, "HANG") || !strcmp(p, "MISS_BEHIND")) f->lead = (unsigned char)(y + 1); }
/* 0xAE0132: the engine has just found that somebody has nothing left (it asks for the highlight here); the fight's numbers are still in place */
static void fl_over(void* eng) { unsigned char* e = (unsigned char*)eng; if (e[0x2600] || !readable(e, 0x2A00) || g_fl.eng != eng) return; for (int i = 0; i < 6; i++) { flf_t* f = &g_fl.f[i]; int l[2]; if (!f->on || !fl_left(e, f, l) || (l[0] != 0 && l[1] != 0)) continue; f->on = 0; if (!f->nev) continue;
        int dr = l[0] == 0 && l[1] <= 0 && l[0] >= l[1], w = l[1] > 0 ? 1 : 0, o; if (l[0] == 0 && l[1] == 0) dr = 1; else if (l[0] < 0 || l[1] < 0) { w = l[0] < 0 ? 1 : 0; dr = 0; } else dr = 0; o = w ^ 1; void *W = f->pl[w], *L = f->pl[o]; float h = (float)l[w] / f->p0[w]; int na = l[0] < 0 || l[1] < 0; const char* p;
        if (!f->primary) { if (!dr && !na && !g_fl.seconds && fl_rnd(100) < 60) g_fl.seconds += fl_say(eng, "E_SECOND", W, L, 0, 0); continue; }
        int early = f->land[o] > f->land[w] || f->lead == o + 1;
        if (na) p = "E_NOANSWER"; else if (dr) p = "E_DRAW"; else if (f->last == FLK_JERSEY) p = "E_JERSEY"; else if (f->last == FLK_FALL) p = f->lead == o + 1 ? "E_SLIP" : "E_DOWN";
        else if (early) p = "E_OUTLAST"; else if (f->nev <= 5) p = "E_SHORT"; else if (a20(L, 0x6fe) > a20(W, 0x6fe) + .2f && fl_rnd(100) < 60) p = "E_UPSET"; else if (h <= .34f || f->turns >= 3) p = "E_CLOSE"; else if (f->last == FLK_PUNCH && f->lastby == w + 1 && fl_rnd(100) < 50) p = "E_PUNCH"; else p = f->land[w] >= f->land[o] + 2 ? "E_BIG" : "E_CLOSE";
        if (g_fl_logon && g_log) fprintf(g_log, "FLEND %s w=%d l=%d left=%d/%d of %d/%d landed=%d/%d ev=%d shown=%d lead=%d\n", p, person_id(W), person_id(L), l[w], l[o], f->p0[w], f->p0[o], f->land[w], f->land[o], f->nev, f->shown, f->lead ? f->lead == w + 1 ? 1 : -1 : 0);
        fl_say(eng, p, W, L, 0, 0); fl_sign(eng, W, L, dr ? 2 : 1); g_fl.pair[g_fl.npair & 7][0] = W; g_fl.pair[g_fl.npair++ & 7][1] = L; void *hu = g_fl.end.hurt, *in = 0; int bad = g_fl.end.bad; memset(&g_fl.end, 0, sizeof g_fl.end); g_fl.end.on = 1; g_fl.end.w = W; g_fl.end.l = L; g_fl.end.hurt = hu == W || hu == L ? hu : 0; g_fl.end.inst = in; g_fl.end.bad = (unsigned char)bad; g_fl.end.draw = (unsigned char)(dr || na); ff_won(person_id(W), person_id(L), dr || na); g_fl.end.at = g_game_events; } }
static void fl_after(void* eng) { unsigned char* e = (unsigned char*)eng; void *W = g_fl.end.w, *L = g_fl.end.l; int dr = g_fl.end.draw, n = 0; g_fl.end.on = 0; if (!readable(W, 0x800) || !readable(L, 0x800)) return; int tw = PB(W, 0x664), sw = fl_score(e, tw), sl = fl_score(e, tw ^ 1), left = 1200 - (e[0x1735] * 60 + e[0x1736]);
    if (g_fl.end.hurt && PB(g_fl.end.hurt, 0x66c) == 0xF9) { fl_say(eng, "A_HURT", g_fl.end.hurt, g_fl.end.hurt == W ? L : W, 0, 0); n = 9; }
    else if (g_fl.end.inst && fl_rnd(100) < 80) n += fl_say(eng, "A_INSTIG", g_fl.end.inst, g_fl.end.inst == W ? L : W, 0, 0);
    void* o[2] = { W, L }; if (fl_rnd(2)) { o[0] = L; o[1] = W; }
    if (!n && e[0x1739] == 3 && left < 300 && sw != sl && fl_rnd(100) < 60) n += fl_say(eng, "A_LATE", W, L, 0, 0);
    for (int i = 0; i < 2 && !n; i++) if (fl_star(o[i]) && a20(o[i], 0x6fe) < .6f && !(e[0x1739] == 3 && left < 300) && fl_rnd(100) < 65) n += fl_say(eng, a20(o[i], 0x6fe) < .4f && fl_rnd(100) < 35 ? "A_SKILL" : "A_STAR", o[i], o[i ^ 1], 0, 0);
    for (int i = 0; i < 2 && !n; i++) if (PB(o[i], 0x78e) >= 2 && fl_rnd(100) < 60) n += fl_say(eng, "A_TWICE", o[i], o[i ^ 1], 0, 0);
    for (int i = 0; i < 2 && !n; i++) { int k = fl_season(o[i]); if (k < 0) continue; k += PB(o[i], 0x78e); if (k >= 2 && k < 60 && fl_rnd(100) < 30) n += fl_say(eng, "A_COUNT", o[i], o[i ^ 1], 0, k); else if (k == 1 && fl_games(o[i]) >= 20 && fl_rnd(100) < 35) n += fl_say(eng, "A_COUNTFIRST", o[i], o[i ^ 1], 0, 0); }
    if (n >= g_fl_after || (n && fl_rnd(100) < 60)) return;
    for (int i = 0; i < 2; i++) if (fl_age(o[i]) <= 21 && fl_age(o[i ^ 1]) >= 24 && a20(o[i], 0x6fe) < .6f && !n && fl_rnd(100) < 40) { fl_say(eng, "A_KID", o[i], o[i ^ 1], 0, 0); return; }
    int r = (int)fl_rnd(100), calm = a20(W, 0x714) + a20(L, 0x714) > .9f; if (g_fl.end.bad) { if (r < 38) { fl_say(eng, "A_TALK", a20(W, 0x714) < a20(L, 0x714) ? W : L, a20(W, 0x714) < a20(L, 0x714) ? L : W, 0, 0); return; } if (r < 55) { fl_say(eng, "A_NEXT", W, L, 0, 0); return; } } else if (r < (calm ? 34 : 18)) { fl_say(eng, "A_RESPECT", W, L, 0, 0); return; } else if (r < 44) { fl_say(eng, "A_NEXT", W, L, 0, 0); return; }
    if (dr) { fl_say(eng, "A_NEXT", W, L, 0, 0); return; } r = (int)fl_rnd(100); if (sw < sl && r < 45) fl_say(eng, "A_SPARK", W, L, 0, 0); else if (r < 62) fl_say(eng, tw ? "A_AWAY" : "A_HOME", W, L, 0, 0); else if (r < 84) fl_say(eng, "A_BENCH", W, L, 0, 0); else fl_say(eng, "A_LOST", L, W, 0, 0); }
/* H_ADD_EVENT, after the older lead-up lines have been chosen. ev = the event as the rest of the hook knows it; a = what the engine will write down. ask = the players as the engine named them */
static void fl_event(int ev, unsigned* a, const unsigned* ask) { unsigned char* e = (unsigned char*)a[1]; if (!g_fl_on || g_fl_busy || !g_flp_n || !g_game_detailed || !readable(e, 0x2600) || e[0x2600] || !fl_pool("FIRST") || !fl_pool("E_CLOSE")) return;   /* the texts are not in the game's events file: its own lines stay, none is taken out */
    if (g_fl.eng != e || !g_fl.rng) { memset(&g_fl, 0, sizeof g_fl); g_fl.eng = e; int v[4]; rp_ident(e, v); g_fl.rng = rp_mix(rp_mix(rp_mix(rp_mix(0x46495354u, (unsigned)v[0]), (unsigned)v[1]), (unsigned)v[2]), (unsigned)v[3]) | 1; }
    if (g_pd_att && g_pd_eng == (void*)e && g_pd_vic) fl_inc_add(g_pd_att, g_pd_vic, 2);
    if (a[0] == 8041 || a[0] == 8042) { void *x = player_at(e, (int)a[3] & 0xff, (int)a[2] & 0xff), *y = player_at(e, (int)a[5] & 0xff, (int)a[4] & 0xff); if (x && y && PB(x, 0x664) != PB(y, 0x664)) fl_inc_add(x, y, 1); return; }
    if (ev == 8040 && g_ovr_variant >= 0) { const pool_t* q = pool_find("MOD_PEST_GOALIE"); void* x = player_at(e, (int)a[3] & 0xff, (int)a[2] & 0xff); if (x && q && q->ev == 40 && g_ovr_variant >= q->first && g_ovr_variant < q->first + q->count) fl_inc_add(x, 0, 3); return; }
    if (ev == 8412) g_fl.scrum = fe_now(e); if (ev == 8385) g_fl.fo = fe_now(e);
    if (ev == 8412 && g_fl_dec) { int v = fl_pick(g_fl_dec, game_day(e)); g_ovr_id = 8000 + g_fl_dec->ev; g_ovr_variant = v; a[0] = (unsigned)g_ovr_id; fl_log(g_fl_dec, v, player_at(e, (int)a[3] & 0xff, (int)a[2] & 0xff), player_at(e, (int)a[5] & 0xff, (int)a[4] & 0xff)); g_fl_dec = 0; return; }
    if (ev == 8401 || ev == 8400) { fl_start(e, ev, a, player_at(e, (int)ask[1] & 0xff, (int)ask[0] & 0xff), player_at(e, (int)ask[3] & 0xff, (int)ask[2] & 0xff)); return; }
    if (ev >= 8403 && ev <= 8410) { fl_blow(e, ev, a); return; }
    int id = ev - 8000; if (ev == 8343 || ev == 8115) { if (ev == 8343) fl_note(e); memset(&g_fl.end, 0, sizeof g_fl.end); memset(g_fl.f, 0, sizeof g_fl.f); if (ev == 8343) g_fl.eng = 0; return; }
    if (id == 97 || id == 98 || id == 99 || id == 431) { void* x = player_at(e, (int)a[3] & 0xff, (int)a[2] & 0xff); if (g_fl.end.on) { if (x == g_fl.end.w || x == g_fl.end.l) g_fl.end.hurt = x; } else for (int i = 0; i < 6; i++) if (g_fl.f[i].on && x && (g_fl.f[i].pl[0] == x || g_fl.f[i].pl[1] == x)) g_fl.end.hurt = x; return; }
    if (!g_fl.end.on) return; if (id == 82) { for (int i = 0; i < 2; i++) { void* x = i ? g_fl.end.l : g_fl.end.w; if (readable(x, 0x800) && PB(x, 0x664) == ((int)a[3] & 0xff) && PB(x, 0x665) == ((int)a[2] & 0xff)) g_fl.end.inst = x; } return; }
    if ((id >= 62 && id <= 96) || id == 387 || id == 444 || (id >= 400 && id <= 413)) return; for (int i = 0; i < 6; i++) if (g_fl.f[i].on) { int l[2]; if (fl_left(e, &g_fl.f[i], l)) return; g_fl.f[i].on = 0; }   /* the penalties first, and the other pair */
    if (g_game_events - g_fl.end.at > 90) { g_fl.end.on = 0; return; } fl_after(e); fl_note(e); }
/* he would not go: say why when the score or the player says it. Same event and same dice for the match as the older lines */
static int fl_declined(void* eng, void* tg, void* pl) { if (!g_fl_on || !g_flp_n || g_fl.eng != eng || !readable(eng, 0x2600) || g_fl.end.on) return 0; for (int i = 0; i < 6; i++) if (g_fl.f[i].on) return 0; int t = PB(tg, 0x664), d = fl_score(eng, t) - fl_score(eng, t ^ 1); const flpool_t* q = fl_star(tg) && a20(tg, 0x6fe) < .5f && fl_rnd(100) < 60 ? fl_pool("D_STAR") : d > 0 && PB(eng, 0x1739) >= 2 && fl_rnd(100) < 65 ? fl_pool("D_LEAD") : 0; const pool_t* o = pool_find("MOD_FIGHT_DECLINED"); if (!q || !pool_ready(o)) return 0;
    pool_pick(o); g_fl_dec = q; fire_event_variant(eng, 8412, tg, pl, 0); g_fl_dec = 0; return 1; }
typedef void (__thiscall *flhl_fn)(void*, int); static flhl_fn g_fl_hl;
__attribute__((force_align_arg_pointer)) static void __fastcall fl_hl_wrap(void* eng, void* edx, int type) { (void)edx; g_fl_hl(eng, type); if (!g_fl_on || !g_flp_n) return; EnterCriticalSection(&g_cs); fl_over(eng); LeaveCriticalSection(&g_cs); }
static void fightstory_ini(void) { int x = GetPrivateProfileIntA("fight_story", "enabled", 1, g_ini); g_fl_on = x != 0; x = GetPrivateProfileIntA("fight_story", "middle_lines", 3, g_ini); g_fl_mid = x < 1 ? 1 : x > 12 ? 12 : x; x = GetPrivateProfileIntA("fight_story", "after_lines", 2, g_ini); g_fl_after = x < 1 ? 1 : x > 2 ? 2 : x; g_fl_remember = GetPrivateProfileIntA("fight_story", "remember", 1, g_ini); g_fl_logon = GetPrivateProfileIntA("fight_story", "log", 0, g_ini); }
static void fightstory_pools(const char* dir) { char path[MAX_PATH], line[160]; snprintf(path, sizeof path, "%sehm_modern_lines.idx", dir); FILE* f = fopen(path, "r"); if (!f) return; g_flp_n = 0; while (fgets(line, sizeof line, f)) { flpool_t q; if (strncmp(line, "MOD_FL_", 7) || sscanf(line, "%31[^,],%d,%d,%d", q.name, &q.ev, &q.first, &q.count) != 4 || q.ev < 0 || q.ev >= 445 || q.count <= 0 || q.first < 0) continue;
        if (g_flp_n < FL_POOLS) g_flp[g_flp_n++] = q; if (!g_ev_orig[q.ev] || q.first < g_ev_orig[q.ev]) g_ev_orig[q.ev] = (short)q.first; } fclose(f); }   /* the engine must not draw them by itself, also when the stories are off */
static void fightstory_install(unsigned char* base) { fightstory_ini(); if (g_flp_n) { g_fl_hl = (flhl_fn)(base + 0x6E8500); patch_call(base, 0x6E0132, 0x6E8500, (void*)fl_hl_wrap, "a fight is over (0xAE0132)"); } logf_("fight story: %s, %d pools", g_fl_on && g_flp_n ? "on" : "off", g_flp_n); }

/* v1.02 event days: the opening of free agency and trade deadline day are played in short rounds (EVENT_DAY_MAP.md).
   The game's main loop waits at 0x89F710 (call 0x8A1290) once a time slot is fully processed. The call is wrapped: on an event day the wrapper runs
   one round of the engine's own machinery, then opens the engine's own modal UI (0xC68F70) until Continue, and returns 1 so the loop asks again.
   When this slot's rounds are used up it returns the engine's own answer and the game moves on. Three slots x rounds_per_slot rounds a day.
   Free agency opens: July 1 for North American leagues (and leagues without a window), a league's own window opening day for the others.
     round: players decide in waves, stars first (their decision record is made due now; 0x6B7390 -> 0x6B8A40 judges all offers as always),
            clubs that are being outbid rebuild their offer (0x6B7440) and file it if it is higher, clubs whose own offer code would no longer make
            the offer after signing somebody else withdraw it (0x7A1250), clubs look for new targets (0x788860), news.
   Deadline day (last day of a league's trade window, the engine's own test 0x8A01E1..0x8A02B7):
     round: offers already on the table are answered (0x7AB0B0 / 0x7AAA60), clubs make new ones (0x788860), news: deals, then talks.
   No decision is made here: the rounds only choose WHEN the engine's functions run. A human on vacation gets the same rounds without stops or news.
   [events] july1_rounds=1 deadline_rounds=1 rounds_per_slot=2 (1..4) */
static int g_ev_fa_on = 1, g_ev_dl_on = 1, g_ev_rps = 2, g_ev_busy;
typedef struct { unsigned char* club; unsigned char fa, dl, na, human; } evc_t;
#define EV_CLUBS 1400
#define EV_IDS 24000
#define EV_PL 1500
#define EV_OFF 4000
static evc_t g_ev_c[EV_CLUBS]; static int g_ev_cn;
static unsigned char g_ev_map[EV_IDS];      /* by club id: 1 free agency event, 2 deadline event, 4 North American */
static unsigned char g_ev_sg[EV_IDS];       /* free agents signed today, by club id */
static struct { int key, gen, lp, kind, july, slot, sr, fresh, serial; } g_ev = { -1, 0, 0, 0, 0, -1, 0, 1, 0 };
/* free agents with offers: live fields are refilled from the pending list, the rest is remembered through the day */
typedef struct { int pid, n, w, y, club, rep, first, hw, hseen, part; unsigned char delayed, done; } evp_t; static evp_t g_ev_p[EV_PL]; static int g_ev_pn;
typedef struct { int pid, club, tid, id2, w, y; unsigned char job; } evo_t; static evo_t g_ev_o[EV_OFF]; static int g_ev_on;
typedef struct { char kind; int pid, a, b, w, y; } evl_t; static evl_t g_ev_l[256]; static int g_ev_ln;   /* what happened this round */
void evx_sign(int pid, int cid, int weekly, int years); void evx_round(int k, int K, int kind); void evx_closing(int on); void ed_due(int k); /* eventday.inc: the page of the day comes up by itself */ void td_round(int k, int K);
static void ev_line(char kind, int pid, int a, int b, int w, int y) { if (g_ev_ln < 256) { evl_t* l = &g_ev_l[g_ev_ln++]; l->kind = kind; l->pid = pid; l->a = a; l->b = b; l->w = w; l->y = y; }
    if (kind == 'S') evx_sign(pid, a, w, y);
    if (g_log) fprintf(g_log, "EVDAY %c pid=%d a=%d b=%d w=%d y=%d\n", kind, pid, a, b, w, y); }
/* ---- engine calls ---- */
typedef char (__fastcall *ev_wait_fn)(void*, void*); typedef void* (__fastcall *ev_dadd_fn)(void*, void*, void*, int*);
typedef void* (__fastcall *ev_win_fn)(void*, void*, void*, int); typedef char (__fastcall *ev_open_fn)(void*, void*, void*, void*);
typedef int (__fastcall *ev_prop_fn)(void*, void*, void*, int); typedef void (__fastcall *ev_disp_fn)(void*, void*, void*, int); typedef void (__fastcall *ev_disp1_fn)(void*, void*, void*);
typedef void (__fastcall *ev_proc_fn)(void*, void*, void*, int); typedef void (__fastcall *ev_adddec_fn)(void*, void*, void*, void*, int, int); typedef void (__cdecl *ev_sort_fn)(void*, int, int, void*);
typedef unsigned char* (__fastcall *ev_find_fn)(void*, void*, int, int); typedef void (__fastcall *ev_wd_fn)(void*, void*, void*, int, int);
typedef unsigned char* (__stdcall *ev_hum_fn)(int); typedef char (__stdcall *ev_hflag_fn)(void*); typedef char (__fastcall *ev_mode_fn)(void*, void*, void*);
static unsigned char* ev_tm(void) { unsigned char* tm = *(unsigned char**)VA(0xFA25A4); return tm && readable(tm, 0x9F0) ? tm : 0; }
static unsigned char* ev_cm(void) { unsigned char* cm = *(unsigned char**)VA(0xFA252C); return cm && readable(cm, 0x4C) ? cm : 0; }
static unsigned char* ev_offer(unsigned char* tm, int id) { unsigned char** arr = *(unsigned char***)tm; if (!arr || id < 0 || id >= *(int*)(tm + 4) || !readable(arr + id, 4)) return 0; unsigned char* o = arr[id]; return o && readable(o, 0x54) ? o : 0; }
static int ev_flag(int cid) { return cid >= 0 && cid < EV_IDS ? g_ev_map[cid] : 0; }
/* inbox: 0x6029B0 takes ECX, EDX and one stack argument that the caller removes */
static void ev_inbox(void* human) { void* c = human; int d = 0; void* f = VA(0x6029B0); __asm__ volatile("pushl $-1\n\t call *%%eax\n\t addl $4,%%esp" : "+a"(f), "+c"(c), "+d"(d) :: "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"); }
/* ---- humans ---- */
/* 0x4BAAD0 reads the people table of the database without a check: on the start screen there is none (crash of 23 Dec 08:33, uh_own for the colours of the menu) */
static int ev_db(void) { unsigned char* db = *(unsigned char**)VA(0xF815B0); if (!db || !readable(db, 0x100)) return 0; unsigned char* t = *(unsigned char**)(db + 0x44); if (!t || !readable(t, 12)) return 0; unsigned vt = (unsigned)(*(unsigned char**)t - (unsigned char*)g_exe_base); if (vt < 0x913000 || vt > 0xB80000) return 0;   /* its class: a table that is being taken down has none */ void* v = *(void**)(t + 8); return v && readable(v, 8) && *(void**)v; }
static unsigned char* ev_human(int i) { if (!ev_db()) return 0; unsigned char* h = ((ev_hum_fn)VA(0x4BAAD0))(i); return h && readable(h, 0x84) && h[0x80] == 1 ? h : 0; }
static int ev_here(unsigned char* h) {   /* at his desk and his club is part of today's event */
    unsigned char* c = *(unsigned char**)(h + 0x34); if (!c || !readable(c, 0x34) || !ev_flag(*(int*)(c + 8))) return 0; return !((ev_hflag_fn)VA(0x6EF710))(h) && !((ev_hflag_fn)VA(0x6EFAC0))(h); }
static int ev_present(void) { for (int i = 0; i < 30; i++) { unsigned char* h = ev_human(i); if (h && ev_here(h)) return 1; } return 0; }
/* ---- which clubs have their event today (worked out once per date; the windows are tested once each) ---- */
typedef struct { void* w; char empty, now, prev, d1, d4, d14; } evw_t;
static char ev_open(void* w, void* d) { return ((ev_open_fn)VA(0xB45800))(w, 0, d, 0); }
static void ev_classify(int july) { g_ev_cn = 0; memset(g_ev_map, 0, sizeof g_ev_map); g_ev.kind = 0; unsigned char* tm = ev_tm(); int n = 0; unsigned char** v = tbl_vec(6, &n); if (!tm || !v) return;
    static evw_t W[400]; int wn = 0; unsigned char* today = VA(0xFDA046); unsigned char D[5][8]; memset(D, 0, sizeof D);
    { static const int S[4] = { 1, 4, 14, 1 }; for (int i = 0; i < 4; i++) { int d = S[i]; ((ev_dadd_fn)(i < 3 ? VA(0xC606A0) : VA(0xC60990)))(today, 0, D[i], &d); } }
    for (int i = 0; i < n && g_ev_cn < EV_CLUBS; i++) { unsigned char* c = v[i]; if (!c || !readable(c, 0x25C)) continue; int id = *(int*)(c + 8); unsigned char* comp = *(unsigned char**)(c + 0x30); if (id < 0 || id >= EV_IDS || !comp || !readable(comp, 0x48)) continue;
        void* w = ((ev_win_fn)VA(0x7B83F0))(tm, 0, c, 1); evw_t* q = 0;
        if (w) { for (int j = 0; j < wn; j++) if (W[j].w == w) { q = &W[j]; break; }
            if (!q && wn < 400) { unsigned char* r = readable(w, 4) ? *(unsigned char**)w : 0; if (r && readable(r, 0x48)) { q = &W[wn++]; memset(q, 0, sizeof *q); q->w = w; q->empty = *(int*)(r + 0x10) == *(int*)(r + 0xC); q->now = ev_open(w, today);
                if (!q->empty) { q->d1 = ev_open(w, D[0]); q->d4 = ev_open(w, D[1]); q->d14 = ev_open(w, D[2]); q->prev = ev_open(w, D[3]); } } } }
        int nat = nation_uid(*(void**)(c + 0x28)), na = nat == 46 || nat == 216;
        int dl = g_ev_dl_on && q && !q->empty && q->now && !q->d1 && !q->d4 && (!na || !q->d14), fa = 0;
        if (g_ev_fa_on) fa = july ? (na || !q || q->empty || q->now) : (!na && q && !q->empty && q->now && !q->prev);
        if ((!dl && !fa) || !club_plan(c)) continue;                  /* only leagues that are really being played */
        evc_t* e = &g_ev_c[g_ev_cn++]; e->club = c; e->fa = fa; e->dl = dl; e->na = na; e->human = club_human(c); g_ev_map[id] = (fa ? 1 : 0) | (dl ? 2 : 0) | (na ? 4 : 0); g_ev.kind |= (fa ? 1 : 0) | (dl ? 2 : 0); }
    if (g_ev.kind && g_log) { int hu = 0; for (int i = 0; i < g_ev_cn; i++) hu += g_ev_c[i].human; fprintf(g_log, "EVDAY start date=%d/%d kind=%d clubs=%d human=%d windows=%d\n", *(unsigned short*)(today + 2), *(unsigned short*)today, g_ev.kind, g_ev_cn, hu, wn); } }
static int ev_setup(void) { unsigned char* d = VA(0xFDA046); int doy = *(unsigned short*)d, yr = *(unsigned short*)(d + 2); if (yr < 1901 || yr > 2199 || doy > 366) return 0; int key = yr * 400 + doy, lp = g_load_pending != 0, fresh = lp && !g_ev.lp; g_ev.lp = lp;
    if (key != g_ev.key || g_ev.gen != g_fz_gen || fresh) {   /* a new day, or a save was loaded */
        g_doy = doy; g_season_year = doy >= 181 + (d[4] ? 1 : 0) ? yr : yr - 1; if (fresh) g_cache_reset = 1; cache_reset_now(); g_ev.key = key; g_ev.gen = g_fz_gen; g_ev.slot = -1; g_ev.sr = 0; g_ev.fresh = 1; g_ev_pn = 0; memset(g_ev_sg, 0, sizeof g_ev_sg); g_ev.july = doy == 181 + (d[4] ? 1 : 0); ev_classify(g_ev.july); }
    return g_ev.kind; }
/* ---- pending free-agent offers ---- */
static int ev_free(unsigned char* P) { if (!*(unsigned char**)(P + 0x34)) return 1; unsigned char* c = main_contract(P); if (!c) return 1; unsigned char* d = VA(0xFDA046); int y = *(unsigned short*)(c + 0xD7), t = *(unsigned short*)(d + 2); return y < t || (y == t && *(unsigned short*)(c + 0xD5) < *(unsigned short*)d); }
static evp_t* ev_player(int pid) { for (int i = 0; i < g_ev_pn; i++) if (g_ev_p[i].pid == pid) return &g_ev_p[i]; return 0; }
static void ev_market(int k) { for (int i = 0; i < g_ev_pn; i++) { evp_t* p = &g_ev_p[i]; p->n = p->w = p->y = p->hw = p->part = 0; p->club = -1; } g_ev_on = 0; unsigned char *cm = ev_cm(), *tm = ev_tm(); if (!cm || !tm) return;
    unsigned char* lst = *(unsigned char**)(cm + 0x44); if (!lst || !readable(lst, 12)) return; int yr = *(unsigned short*)(VA(0xFDA046) + 2), cnt = *(int*)lst; unsigned char* nd = *(unsigned char**)(lst + 4);
    for (int g = 0; nd && g < cnt + 5 && g < 20000 && g_ev_on < EV_OFF && readable(nd, 0x10); g++, nd = *(unsigned char**)(nd + 8)) { unsigned char* r = *(unsigned char**)nd; if (!r || !readable(r, 0x11C) || r[0x10C] != 0xB || !r[0x10D] || r[0xFC] == 1) continue;
        int pid = *(int*)r, cid = *(int*)(r + 4), tid = *(int*)(r + 0x104); unsigned char* o = tid >= 0 ? ev_offer(tm, tid) : 0; if (tid >= 0 && (!o || o[0x34] == 7 || o[0x34] == 8 || o[0x44] != 7)) continue;   /* agreed, refused or a trade / offer sheet */
        unsigned char* club = club_by_index(cid); evp_t* p = ev_player(pid);
        if (!p) { unsigned char* P = find_by_id(9, pid); if (!P || !readable(P, 0x80) || P[0x77] != 0xB || !ev_free(P) || g_ev_pn >= EV_PL) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); p = &g_ev_p[g_ev_pn++]; memset(p, 0, sizeof *p); p->pid = pid; p->club = -1; p->hseen = 0; p->first = k; p->rep = pd && readable(pd, 0x14) ? *(short*)(pd + 0x12) : 0; }
        if (p->done || !club) continue; evo_t* q = &g_ev_o[g_ev_on++]; q->pid = pid; q->club = cid; q->tid = tid; q->id2 = *(int*)(r + 0x108); q->job = r[0x10C]; q->w = *(int*)(r + 0x10); q->y = *(unsigned short*)(r + 0xD7) - yr; if (q->y < 1) q->y = 1;
        p->n++; if (ev_flag(cid) & 1) p->part = 1; if (q->w > p->w) { p->w = q->w; p->y = q->y; p->club = cid; } if (club_human(club) && q->w > p->hw) p->hw = q->w; }
    for (int a = 1; a < g_ev_pn; a++) { evp_t t = g_ev_p[a]; int b = a; while (b > 0 && g_ev_p[b - 1].rep < t.rep) { g_ev_p[b] = g_ev_p[b - 1]; b--; } g_ev_p[b] = t; } }   /* best known first; nearly sorted after the first time */
/* make these players' decision records due now, in the engine's order, and let the engine judge them */
static int ev_due(const int* pid, int ln) { unsigned char* cm = ev_cm(); if (!cm || ln < 1 || ln > EV_PL) return 0; unsigned char* today = VA(0xFDA046); unsigned char slot = *(unsigned char*)VA(0xFDA04B); static unsigned char seen[EV_PL]; memset(seen, 0, sizeof seen);
    { unsigned char* a = *(unsigned char**)(cm + 0x10); int i0 = *(int*)(cm + 0x1C), i1 = *(int*)(cm + 0x18); if (i0 < 0 || i1 < i0 || i1 > 200000 || (i1 > i0 && (!a || !readable(a + i0 * 12, (i1 - i0) * 12)))) return 0;
        for (int i = i0; i < i1; i++) { unsigned char* r = a + i * 12; if (r[0xA] != 3 || *(int*)r < 0) continue; for (int j = 0; j < ln; j++) if (pid[j] == *(int*)r) { if (seen[j]) *(int*)r = -1; else { memcpy(r + 4, today, 5); r[9] = slot; seen[j] = 1; } break; } } }
    for (int j = 0; j < ln; j++) if (!seen[j]) { unsigned char* P = find_by_id(9, pid[j]); if (P) ((ev_adddec_fn)VA(0x6B7240))(cm, 0, P, today, slot, 0); }
    { int i0 = *(int*)(cm + 0x1C), m = *(int*)(cm + 0x18) - i0; if (m > 1) ((ev_sort_fn)VA(0xCEAEB0))(*(unsigned char**)(cm + 0x10) + i0 * 12, m, 12, VA(0x6C4FE0)); *(int*)(cm + 0x20) = 0; }
    ((ev_proc_fn)VA(0x6B7390))(cm, 0, today, slot); return 1; }
/* the wave: how many have decided by round k (0..K-1). Nobody decides before his market has been on the news for a round; a new human bid against
   rivals is taken back to them once. Records due now are then judged by the engine exactly as on any other day. */
void fm_said(int pid, int cid, int w);   /* market.inc */
static int h4_rfa(int pid); static void h4_deal(int pid, int club, int w, int y), h4_due(void);        /* handtest4.inc: named when he has signed */
static void ev_decide(int k, int K, int pause) { unsigned char *cm = ev_cm(), *tm = ev_tm(); if (!cm || !tm || k < 1) return; ev_market(k); static int L[EV_PL]; int ln = 0, live = 0, done = 0;
    for (int i = 0; i < g_ev_pn; i++) { if (g_ev_p[i].done) done++; else if (g_ev_p[i].n && g_ev_p[i].part) live++; }
    int want = (int)((done + live) * 0.85 * pow(k / (double)(K > 1 ? K - 1 : 1), 1.3) + 0.5) - done; if (want < 1) want = 1;
    for (int i = 0; i < g_ev_pn && ln < want; i++) { evp_t* p = &g_ev_p[i]; if (p->done || !p->n || !p->part || (p->first >= k && !g_ev.fresh)) continue;
        if (pause && p->hw && p->hw != p->hseen && p->n > 1 && !p->delayed) { p->delayed = 1; continue; } L[ln++] = i; }
    if (!ln) return; { static int id[EV_PL]; for (int j = 0; j < ln; j++) id[j] = g_ev_p[L[j]].pid; if (!ev_due(id, ln)) return; }
    /* what they chose: the winning club's offer goes on to 5, 6, 10..14 or 20 (done) */
    static int win[EV_PL]; for (int j = 0; j < ln; j++) win[j] = -1;
    for (int id = 0, m = *(int*)(tm + 4); id < m; id++) { unsigned char* o = ev_offer(tm, id); if (!o || o[0x34] == 7) continue; int s = o[0x44]; if (!(s == 5 || s == 6 || (s >= 0xA && s <= 0xE) || s == 0x14)) continue; int pid = *(int*)(o + 0x24); for (int j = 0; j < ln; j++) if (g_ev_p[L[j]].pid == pid) { win[j] = *(int*)(o + 0x20); break; } }
    for (int j = 0; j < ln; j++) { evp_t* p = &g_ev_p[L[j]]; unsigned char* P = find_by_id(9, p->pid); if (win[j] < 0 && P && !ev_free(P)) { unsigned char* c = main_contract(P); if (c) win[j] = *(int*)(c + 4); }
        int w = 0, y = 0, left = 0; for (int i = 0; i < g_ev_on; i++) if (g_ev_o[i].pid == p->pid && g_ev_o[i].club == win[j]) { w = g_ev_o[i].w; y = g_ev_o[i].y; }
        if (win[j] >= 0) { p->done = 1; if (win[j] < EV_IDS && g_ev_sg[win[j]] < 200) g_ev_sg[win[j]]++; h4_deal(p->pid, win[j], w, y); fm_said(p->pid, win[j], w); continue; }
        for (int i = 0; i < g_ev_on; i++) if (g_ev_o[i].pid == p->pid) { unsigned char* r = ((ev_find_fn)VA(0x6B6390))(cm, 0, p->pid, g_ev_o[i].club); unsigned char* o = r ? ev_offer(tm, g_ev_o[i].tid) : 0; if (r && (!o || o[0x44] == 7)) left++; }
        if (!left) ev_line('J', p->pid, -1, -1, 0, 0); }
    if (g_log) fprintf(g_log, "EVDAY wave round=%d live=%d done=%d want=%d decided=%d\n", k, live, done, want, ln); }
/* the club's own offer code run again, build only (nothing filed). Its standing offer to him is left out of its commitments for the call (flag +0xFC = 4,
   the engine's own "do not count" value in 0x423664), otherwise it would be counted twice. */
static unsigned char* ev_build(unsigned char* cm, evo_t* q, unsigned char* P, unsigned char* club, double mult) { static unsigned char buf[0x140]; memset(buf, 0, sizeof buf); unsigned char* r = ((ev_find_fn)VA(0x6B6390))(cm, 0, q->pid, q->club); if (!r) return 0;
    typedef unsigned char* (__fastcall *ct_fn)(unsigned char*, void*); ((ct_fn)VA(0x980330))(buf, 0); union { double d; int i[2]; } u; u.d = mult; unsigned char keep = r[0xFC]; r[0xFC] = 4;
    char ok = ((mkoff_fn)VA(0x6B7440))(cm, 0, P, club, buf, -1, 2, u.i[0], u.i[1]); r[0xFC] = keep; return ok && *(int*)buf == q->pid && *(int*)(buf + 4) == q->club ? buf : 0; }
static int fm_backs(int pid, unsigned char* club, int weekly);   /* market.inc */
static void ev_bidding(int k) { unsigned char *cm = ev_cm(), *tm = ev_tm(); if (!cm || !tm) return; ev_market(k); int calls = 0, m = g_ev_on;
    for (int i = 0; i < m && calls < 90; i++) { evo_t* q = &g_ev_o[i]; evp_t* p = ev_player(q->pid); if (!p || p->done || p->n < 2 || q->tid < 0) continue; unsigned char *club = club_by_index(q->club), *P = find_by_id(9, q->pid); if (!club || !P || club_run_by_human(club, 1) || !(ev_flag(q->club) & 1)) continue;
        unsigned char* o = ev_offer(tm, q->tid); if (!o || o[0x44] != 7 || *(int*)(o + 0x24) != q->pid || *(int*)(o + 0x20) != q->club || *(int*)(o + 0x3C) != q->id2) continue;
        if (g_ev_sg[q->club] && !fm_backs(q->pid, club, q->w)) { calls++; if (!ev_build(cm, q, P, club, 1.0)) { unsigned char** arr = *(unsigned char***)tm; ((ev_wd_fn)VA(0x7A1250))(tm, 0, arr + q->tid, 0, 9); p->n--; ag_broken(q->pid, q->club); ev_line('W', q->pid, q->club, -1, q->w, q->y); continue; } }   /* 9 = no separate news item */
        if (q->w >= p->w || p->w <= 0 || q->w <= 0) continue; plan_t* pl = club_plan(club); double will = 0.30 + (pl ? 0.40 * pl->risk + 0.20 * pl->window : 0.2) + 0.12 * ag_c(P, AG_MONEY) + 0.0015 * ag_rel(P, club);   /* his agent calls the others back */ if ((int)rnd(1000) >= (int)(will * 1000)) continue;
        double mult = p->w * 1.02 / q->w; if (mult < 1.02) mult = 1.02; if (mult > 1.18) mult = 1.18; calls++; unsigned char* c = ev_build(cm, q, P, club, mult); if (!c || *(int*)(c + 0x10) <= q->w + q->w / 50) continue;
        ((file_fn)VA(0x6B5CF0))(cm, 0, c, q->tid, q->id2, q->job, 0, 1, 0); unsigned char* r = ((ev_find_fn)VA(0x6B6390))(cm, 0, q->pid, q->club); int nw = r ? *(int*)(r + 0x10) : 0;   /* filing applies the market ceiling */
        if (nw > q->w) { int y = *(unsigned short*)(r + 0xD7) - *(unsigned short*)(VA(0xFDA046) + 2); ev_line('R', q->pid, q->club, -1, nw, y < 1 ? 1 : y); if (nw > p->w) p->w = nw; q->w = nw; } } }
/* ---- offers on the table are answered now. Only states in which a club has to act: 0 new, 1 counter came back, 5/6 accepted, 14 both confirmed.
   Never 4 (a manager let the time for his answer pass) or the closed ones: the dispatcher would delete those. An offer that waits for a manager at his desk is left alone:
   the dispatcher would take it that he has not answered in time (0x7AB14B, 0x7AB238: state 4) and the deal would be dead. */
static int ev_acts(int s) { return s == 0 || s == 1 || s == 5 || s == 6 || s == 0xE; }
static int ev_desk(int cid) { unsigned char* c = club_by_index(cid); if (!c || !club_human(c)) return 0; unsigned char* h = *(unsigned char**)(c + 0x9C); return h && readable(h, 0x84) && !((ev_hflag_fn)VA(0x6EFAC0))(h) && !((ev_hflag_fn)VA(0x6EF710))(h); }
static int ev_his(unsigned char* o) { return (o[0x44] == 0 && ev_desk(*(int*)(o + 0x1C))) || (o[0x44] == 1 && ev_desk(*(int*)(o + 0x20))); }
static int ev_human_offer(unsigned char* o) { unsigned char *a = club_by_index(*(int*)(o + 0x1C)), *b = club_by_index(*(int*)(o + 0x20)); return (a && club_human(a)) || (b && club_human(b)); }
static void ev_resolve(void) { unsigned char* tm = ev_tm(); if (!tm) return; int calls = 0;
    /* last day of a transfer window outside North America: a player whose club has agreed (state 7) also answers the buying club today */
    if (g_ev.kind & 2) { static int id7[400]; int c = 0; for (int id = 0, m = *(int*)(tm + 4); id < m && c < 400; id++) { unsigned char* o = ev_offer(tm, id); if (!o || o[0x34] == 7 || o[0x34] == 8 || o[0x44] != 7 || *(int*)(o + 0x1C) < 0 || (ev_flag(*(int*)(o + 0x20)) & 6) != 2) continue; int pid = *(int*)(o + 0x24), j = 0; while (j < c && id7[j] != pid) j++;
        if (j < c || pid < 0) continue; unsigned char *cm = ev_cm(), *r = cm ? ((ev_find_fn)VA(0x6B6390))(cm, 0, pid, *(int*)(o + 0x20)) : 0; if (r && r[0x10D]) id7[c++] = pid; } if (c) ev_due(id7, c); }
    static struct { int id, ser, a, b, pid; } S[1200]; int n = 0; for (int id = 0, m = *(int*)(tm + 4); id < m && n < 1200; id++) { unsigned char* o = ev_offer(tm, id); if (!o || !ev_acts(o[0x44]) || ev_his(o)) continue; int a = *(int*)(o + 0x1C), b = *(int*)(o + 0x20), fl = ev_flag(a) | ev_flag(b), t = o[0x34];
        int take = t == 7 ? (fl & 2) || ((fl & 1) && ev_human_offer(o)) : (fl & 2) && !((ev_flag(a) & 4) || (ev_flag(b) & 4)) && a >= 0 && t != 8; if (!take) continue;
        S[n].id = id; S[n].ser = *(int*)(o + 0x3C); S[n].a = a; S[n].b = b; S[n].pid = *(int*)(o + 0x24); n++; }
    for (int i = 0; i < n && calls < 2500; i++) { int last = -1; for (int step = 0; step < 4; step++) { unsigned char* o = ev_offer(tm, S[i].id); if (!o || *(int*)(o + 0x3C) != S[i].ser) break; last = o[0x44]; if (!ev_acts(last) || ev_his(o)) break;
            unsigned char** arr = *(unsigned char***)tm; calls++; if (o[0x34] == 7) ((ev_disp_fn)VA(0x7AB0B0))(tm, 0, arr + S[i].id, 0); else ((ev_disp1_fn)VA(0x7AAA60))(tm, 0, arr + S[i].id);
            o = ev_offer(tm, S[i].id); if (!o || *(int*)(o + 0x3C) != S[i].ser) break; int now = o[0x44]; if (now == last) break; last = now; }
        if (last == 0x14 && S[i].pid >= 0) ev_line('D', S[i].pid, S[i].b, S[i].a, 0, 0); }
    if (g_log) fprintf(g_log, "EVDAY resolve offers=%d calls=%d\n", n, calls); }
/* ---- clubs look for deals: the engine's proposer, a few turns a day per club, contenders and bigger clubs more often ---- */
static void ev_propose(int kind, int k, int K) { unsigned char* tm = ev_tm(); if (!tm) return; void* sm = *(void**)(tm + 0x980); if (!sm || !readable(sm, 0x74)) return; int calls = 0; g_ev.serial = *(int*)(tm + 0x984);
    for (int i = 0; i < g_ev_cn; i++) { evc_t* e = &g_ev_c[i]; if (!(kind & 1 ? e->fa : e->dl) || club_run_by_human(e->club, 1)) continue; unsigned h = hash3(*(int*)(e->club + 8), g_ev.key, 11); int turn;
        if (*(short*)(e->club + 0x240) <= 4250 && !e->na) turn = (int)(h % K) == k; else turn = (h + k) % (((ev_mode_fn)VA(0x78BBB0))(sm, 0, e->club) == 1 ? 2 : 3) == 0;
        if (!turn) continue; calls++; ((ev_prop_fn)VA(0x788860))(sm, 0, e->club, (kind & 2) && e->na ? 1 : 0); }
    if (kind & 2) for (int id = 0, m = *(int*)(tm + 4), s = 0; id < m && s < 60; id++) { unsigned char* o = ev_offer(tm, id); if (!o || *(int*)(o + 0x3C) < g_ev.serial || *(int*)(o + 0x24) < 0 || o[0x44] || ev_human_offer(o) || !((ev_flag(*(int*)(o + 0x1C)) | ev_flag(*(int*)(o + 0x20))) & 2)) continue; s++; ev_line('T', *(int*)(o + 0x24), *(int*)(o + 0x20), *(int*)(o + 0x1C), 0, 0); }
    if (g_log) fprintf(g_log, "EVDAY propose kind=%d round=%d clubs=%d new offers=%d\n", kind, k, calls, *(int*)(tm + 0x984) - g_ev.serial); }
/* ---- news: the game's free-text message, one or two per round, about the human's own league and the NHL ---- */
#define EV_CAP 470
static void ev_cat(char* b, int* n, const char* f, ...) { char t[200]; va_list ap; va_start(ap, f); vsnprintf(t, sizeof t, f, ap); va_end(ap); t[sizeof t - 1] = 0; int l = (int)strlen(t); if (*n + l >= EV_CAP) return; memcpy(b + *n, t, l + 1); *n += l; }   /* whole phrases only */
static void ev_send(unsigned char* h, const char* who, const char* body) { static unsigned char item[0x400]; memset(item, 0, sizeof item); void* nm = *(void**)VA(0xFA256C); if (!nm) return; int open; who = hl_who(who, body, &open);
    typedef void (__fastcall *ctor_fn)(void*, void*, int, int); typedef void (__fastcall *setd_fn)(void*, void*, int, int); typedef void (__fastcall *sets_fn)(void*, void*, int, const char*, short*); typedef void (__fastcall *add_fn)(void*, void*, void*, void*);
    ((ctor_fn)VA(0x9139A0))(item, 0, 0x86, 0); ((setd_fn)VA(0x91E1C0))(item, 0, 0, *(int*)(h + 8)); ((setd_fn)VA(0x91E1C0))(item, 0, 1, !open); ((setd_fn)VA(0x91E1C0))(item, 0, 2, 0);
    short nx = 7; ((sets_fn)VA(0x91E370))(item, 0, 7, who, &nx); ((setd_fn)VA(0x91E1C0))(item, 0, 6, nx); body = nf_fit(body, nx); ((sets_fn)VA(0x91E370))(item, 0, nx, body, &nx); ((add_fn)VA(0x738140))(nm, 0, item, h); }
static int ev_rel(int cid, unsigned char* hc) { unsigned char* c = club_by_index(cid); return c && (club_is_nhl(c) || (readable(c, 0x34) && *(void**)(c + 0x30) == *(void**)(hc + 0x30))); }
static const char* ev_cn(int cid, char* b) { club_short(club_by_index(cid), b, 40); if (!b[0]) strcpy(b, "another club"); return b; }
static const char* ev_pn(int pid, char* b) { unsigned char* P = find_by_id(9, pid); if (P) name_ascii(P, b, 40); else b[0] = 0; if (!b[0]) strcpy(b, "a player"); return b; }
static int ev_rep(int pid) { unsigned char* P = find_by_id(9, pid); unsigned char* pd = P ? *(unsigned char**)(P + 0x24) : 0; return pd && readable(pd, 0x14) ? *(short*)(pd + 0x12) : 0; }
static int ev_lines(char* b, int* n, char kind, unsigned char* hc, int max) { int c = 0; char p[48], x[48], y[48];
    for (int i = 0; i < g_ev_ln && c < max; i++) { evl_t* l = &g_ev_l[i]; if (l->kind != kind || !(ev_rel(l->a, hc) || ev_rel(l->b, hc))) continue; ev_pn(l->pid, p); c++;
        if (kind == 'S') { if (l->w) ev_cat(b, n, " %s with %s ($%.1fM x %d).", p, ev_cn(l->a, x), l->w * 52 / 1e6, l->y); else ev_cat(b, n, " %s with %s.", p, ev_cn(l->a, x)); }
        else if (kind == 'R') ev_cat(b, n, " %s raised to $%.1fM for %s.", ev_cn(l->a, x), l->w * 52 / 1e6, p); else if (kind == 'W') ev_cat(b, n, " %s is out on %s.", ev_cn(l->a, x), p);
        else if (kind == 'D') ev_cat(b, n, " %s to %s from %s.", p, ev_cn(l->a, x), ev_cn(l->b, y)); else if (kind == 'T') ev_cat(b, n, " %s listening on %s, %s among the callers.", ev_cn(l->b, y), p, ev_cn(l->a, x)); }
    return c; }
static int h3_deals(char* b, int* n, unsigned char* hc, int keep), h3_talks(char* b, int* n, unsigned char* hc, int max); static void h3_told(void), h3_same(void);        /* handtest3.inc: from the trade desk's record of the day */
static const char* ed_part(int i, int R, int fr);   /* eventday.inc */
static void ev_news(int k, int K, int closing) { static const char* SL[3] = { "morning", "afternoon", "evening" }; const char* sl = SL[g_ev.slot < 0 || g_ev.slot > 2 ? 0 : g_ev.slot];
    for (int a = 1; a < g_ev_ln; a++) { evl_t t = g_ev_l[a]; int r = ev_rep(t.pid), b = a; while (b > 0 && ev_rep(g_ev_l[b - 1].pid) < r) { g_ev_l[b] = g_ev_l[b - 1]; b--; } g_ev_l[b] = t; }   /* biggest names first */
    for (int i = 0; i < 30; i++) { unsigned char* h = ev_human(i); if (!h || !ev_here(h)) continue; unsigned char* hc = *(unsigned char**)(h + 0x34); int fl = ev_flag(*(int*)(hc + 8)); char b[512]; int n;
        if (fl & 2) { n = 0; b[0] = 0;
            if (closing) ev_cat(b, &n, "The deadline has passed. Late business:"); else ev_cat(b, &n, "Deadline day, %s (round %d of %d).%s", sl, k + 1, K, k == K - 1 ? " Last call: offers still open are answered when you continue." : ""); int at = n;
            if (!closing) { ev_cat(b, &n, " Deals:"); at = n; } { h3_same(); int nd = h3_deals(b, &n, hc, closing ? 0 : 100); nd += ev_lines(b, &n, 'D', hc, nd ? 3 : 8); (void)at; if (!nd) ev_cat(b, &n, " none."); }
            if (!closing) { ev_cat(b, &n, " Talks:"); int nt = h3_talks(b, &n, hc, 4); if (nt < 2) nt += ev_lines(b, &n, 'T', hc, nt ? 2 : 5); if (!nt) ev_cat(b, &n, " quiet for now."); }
            ev_send(h, "Deadline Day Insider", b); }
        if (fl & 1) { char wv[24]; snprintf(wv, sizeof wv, "%s", ed_part(k + 1, K, 1)); wv[0] = (char)(wv[0] | 32); sl = wv;        /* P274: the names of the page: noon, afternoon ... midnight */ if (k > 0) { n = 0; b[0] = 0; ev_cat(b, &n, "%s, %s (wave %d of %d). Signed:", g_ev.july ? "July 1" : "Window opening day", sl, k + 1, K); if (!ev_lines(b, &n, 'S', hc, 8)) ev_cat(b, &n, " nobody this round."); ev_lines(b, &n, 'R', hc, 3); ev_lines(b, &n, 'W', hc, 3); ev_send(h, "Free Agency Insider", b); }
            n = 0; b[0] = 0; ev_cat(b, &n, "Still on the market, %s:", sl); int c = 0; char p[48], x[48];
            for (int j = 0; j < g_ev_pn && c < 7; j++) { evp_t* e = &g_ev_p[j]; if (e->done || !e->n) continue; int ok = 0; for (int q = 0; q < g_ev_on && !ok; q++) ok = g_ev_o[q].pid == e->pid && ev_rel(g_ev_o[q].club, hc); if (!ok) continue; c++;
                ev_cat(b, &n, " %s%s: %d club%s in, top offer about $%.1fM x %d (%s)%s.", ev_pn(e->pid, p), h4_rfa(e->pid) ? " (RFA)" : "", e->n, e->n == 1 ? "" : "s", e->w * 52 / 1e6, e->y, ev_cn(e->club, x), e->hw ? ", you are in" : ""); }
            if (!c) ev_cat(b, &n, " no open offers."); ev_send(h, "Free Agency Insider", b); } } }
/* ---- one round ---- */
void office_fa_round(int k); void fm_round(int k);
static void ev_round(int k, int K, int pause, int closing) { cache_reset_now(); g_ev_ln = 0; DWORD t0 = GetTickCount();
    evx_round(k, K, g_ev.kind); evx_closing(closing); ev_resolve(); h4_due();
    if ((g_ev.kind & 1) && !closing) { office_fa_round(k); fm_round(k); ev_decide(k, K, pause); if (k > 0) ev_bidding(k); ev_propose(1, k, K); ev_market(k); }
    if ((g_ev.kind & 2) && !closing) { ev_propose(2, k, K); td_round(k, K); }
    if (pause) { ev_news(k, K, closing); h3_told(); }
    for (int i = 0; i < g_ev_pn; i++) g_ev_p[i].hseen = g_ev_p[i].hw; g_ev.fresh = 0;
    if (g_log) { fprintf(g_log, "EVDAY round=%d/%d slot=%d closing=%d pause=%d ms=%u\n", k + 1, K, g_ev.slot, closing, pause, (unsigned)(GetTickCount() - t0)); fflush(g_log); } }
/* ---- the wait at 0x89F710 ---- */
void sln_slot_leave(void);
static unsigned long long ev_q(void) { LARGE_INTEGER q; QueryPerformanceCounter(&q); return (unsigned long long)q.QuadPart; } static unsigned long long g_ev_tq[2]; static unsigned g_ev_tn; void ev_wait_ms(double k, double* leave, double* wait, unsigned* n) { *leave = g_ev_tq[0] * k; *wait = g_ev_tq[1] * k; *n = g_ev_tn; g_ev_tq[0] = g_ev_tq[1] = 0; g_ev_tn = 0; }   /* the clock of these two, for the line "speed squad" */
/* the same clock by the day, for the line "speed split": what stands there as event day rounds is mostly the game's own stop (screens at the desk, the autosave every 14 days). 0 leaving the slot, 1 the game's own stop, 2 the rounds, 3 the page after a round */
static unsigned long long g_ev_td[4]; void ev_day_ms(double k, double* v) { for (int i = 0; i < 4; i++) { v[i] = g_ev_td[i] * k; g_ev_td[i] = 0; } }
static char __fastcall ev_wait(void* snap, void* edx) { unsigned long long q0 = ev_q(); sln_slot_leave(); unsigned long long q1 = ev_q(); char r = ((ev_wait_fn)VA(0x8A1290))(snap, edx); g_ev_tq[0] += q1 - q0; g_ev_td[0] += q1 - q0; q0 = ev_q() - q1; g_ev_tq[1] += q0; g_ev_td[1] += q0; g_ev_tn++; if (r || g_ev_busy) return r;   /* the engine had its own stop (start of the day, unanswered item): it asks again */
    if (*(unsigned char*)VA(0xFA2C0E) || *(unsigned char*)VA(0xFDA097) || !ev_setup()) return 0;                  /* quitting / leaving to the menu / ordinary day */
    int slot = *(unsigned char*)VA(0xFDA04B); if (slot > 2) return 0; if (slot != g_ev.slot) { g_ev.slot = slot; g_ev.sr = 0; }
    int K = 3 * g_ev_rps, lim = g_ev_rps + ((g_ev.kind & 2) && slot == 2 ? 1 : 0);
    while (g_ev.sr < lim) { int closing = g_ev.sr >= g_ev_rps, k = slot * g_ev_rps + g_ev.sr; if (k > K - 1) k = K - 1; int pause = ev_present(); g_ev.sr++;
        g_ev_busy = 1; *(unsigned char*)VA(0xFA2C01) = 1; q0 = ev_q(); ev_round(k, K, pause, closing); g_ev_td[2] += ev_q() - q0; *(unsigned char*)VA(0xFA2C01) = 0; g_ev_busy = 0;
        if (!pause) continue;
        for (int i = 0; i < 30; i++) { unsigned char* h = ev_human(i); if (!h) continue; if (ev_here(h) || (!*(void**)(h + 0x34) && !*(void**)(h + 0x30))) ev_inbox(h); else ((void (__fastcall *)(void*, void*))VA(0x5D54B0))(h, 0); }
        ed_due(k); q0 = ev_q(); ((void (__cdecl *)(void))VA(0xC68F70))(); g_ev_td[3] += ev_q() - q0; return 1; }
    return 0; }
static void events_day_install(void) { if (!g_ini[0]) return; g_ev_fa_on = GetPrivateProfileIntA("events", "july1_rounds", 1, g_ini) != 0; g_ev_dl_on = GetPrivateProfileIntA("events", "deadline_rounds", 1, g_ini) != 0; g_ev_rps = GetPrivateProfileIntA("events", "rounds_per_slot", 2, g_ini);
    if (g_ev_rps < 1) g_ev_rps = 1; if (g_ev_rps > 4) g_ev_rps = 4; if (!g_ev_fa_on && !g_ev_dl_on) { logf_("event days: stock"); return; }
    patch_call((unsigned char*)g_exe_base, 0x49F710, 0x4A1290, (void*)ev_wait, "event days in rounds: free agency opening, trade deadline (0x89F710)"); }

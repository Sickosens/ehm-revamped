/* v0.95 Free Agent Frenzy tracker (EVENTS_UI_MAP 2.4 / 3.2). On July 1, 2 and 3 the human gets an insider message (news type 0x86, the game's own
   free-text message) listing the best free agents still unsigned and the market for each: how many clubs have offered, the best offer (AAV x term)
   and the club. He can open the player and make his own offer; decisions come the next day (fa.inc), so he competes with the AI clubs' offers.
   Pending offers: CM [0xFA252C] +0x44 list {count, head, tail}, node {rec*, size, next, prev}; rec 0x11C: +0 person id, +4 club idx, +0x10 weekly,
   +0xD7 word expiry year. [free_agency] frenzy_news=1 */
static int g_fz_on = 1, g_fz_last = -1, g_fz_gen; static int g_seed_done, g_seed_on = 1;
/* letters above 0xFF (Czech, Slovak, Polish, Latvian ...): the plain letter instead of a question mark */
static char fold_ch(unsigned short ch) { static const char T[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs"; return ch < 0x100 ? (char)ch : ch < 0x180 ? T[ch - 0x100] : ch >= 0x218 && ch <= 0x21B ? "SsTt"[ch - 0x218] : ch == 0x2018 || ch == 0x2019 ? '\'' : ch == 0x2013 || ch == 0x2014 ? '-' : '?'; }
static void nm_who(unsigned char* P, char* o, int cap);   /* handtest2.inc: "Elias Pettersson (D, 22)" when the league has two of that name */
static void name_ascii(unsigned char* P, char* out, int cap) { int n = 0; out[0] = 0;
    for (int k = 0; k < 2 && P; k++) { unsigned char* r = *(unsigned char**)(P + 0x48 + 4 * k); if (!r || !readable(r, 0x14)) continue; unsigned char* t = *(unsigned char**)(r + 0x10); if (!t || !readable(t, 4)) continue;
        int len = t[1]; if (len <= 0 || len > 40 || !readable(t, 4 + len * 2)) continue; if (k && n < cap - 1) out[n++] = ' ';
        for (int i = 0; i < len && n < cap - 1; i++) { unsigned short ch = *(unsigned short*)(t + 4 + i * 2); out[n++] = ch >= 128 && ch < 0xC0 ? '?' : fold_ch(ch); } }
    out[n] = 0; }
static int text_ascii(unsigned char* t, char* out, int cap) { int n = 0; out[0] = 0; if (!t || !readable(t, 4)) return 0; int len = t[1]; if (len <= 0 || len > 60 || !readable(t, 4 + len * 2)) return 0;
    for (int i = 0; i < len && n < cap - 1; i++) { unsigned short ch = *(unsigned short*)(t + 4 + i * 2); out[n++] = fold_ch(ch); } out[n] = 0; return n; }
static void club_short(unsigned char* club, char* out, int cap) { out[0] = 0; if (!club || !readable(club, 0x258)) return; char tmp[4][64]; int len[4];
    for (int k = 0; k < 4; k++) len[k] = text_ascii(*(unsigned char**)(club + 0x244 + 4 * k), tmp[k], 64);
    { static int once; if (!once && g_log) { once = 1; fprintf(g_log, "CLUBNAMES id=%d a=[%s] b=[%s] c=[%s] d=[%s]\n", *(int*)(club + 8), tmp[0], tmp[1], tmp[2], tmp[3]); } }
    int best = -1; for (int k = 0; k < 4; k++) if (len[k] >= 3 && len[k] <= 24 && (best < 0 || len[k] > len[best])) best = k; /* the longest name that still reads short */
    if (best >= 0) snprintf(out, cap, "%s", tmp[best]); }
typedef struct { int pid, n, best_w, best_years, best_club, sheet, yes; double v; } fz_t;
static void send_insider(const char* who, const char* body); static double cm_value_share(unsigned char* P); static int ev_free(unsigned char* P);
/* the market of the day: unrestricted men without a club, the best first by what they are worth, with or without offers. A restricted man only when a club that does not hold his rights has signed him to an offer sheet: until v2.18 the offers of their own clubs counted, and four RFAs stood in the letter of July 1 2028.
   An offer that was withdrawn (1) does not count, who has said yes (2) is not on the market any more */
static int fz_cmp(const void* a, const void* b) { const fz_t *x = a, *y = b; return x->v != y->v ? x->v < y->v ? 1 : -1 : x->pid - y->pid; }
static void frenzy_news(int day) {
    void* cm = *(void**)VA(0xFA252C); if (!cm || !readable((char*)cm + 0x44, 4)) return; unsigned char* lst = *(unsigned char**)((char*)cm + 0x44); if (!lst || !readable(lst, 12)) return;   /* [CM+0x44] -> list {count, head, tail} (0x6B5F4B) */
    static fz_t F[1200]; int nf = 0, np = 0, cnt = *(int*)lst, yr = *(unsigned short*)(VA(0xFDA046) + 2); unsigned char** pv = tbl_vec(9, &np), *league = *(unsigned char**)VA(0xF7FA1C);
    for (int i = 0; pv && i < np && nf < 1200; i++) { unsigned char* P = pv[i]; if (!P || !readable(P, 0x84) || P[0x77] != 0xB || !*(void**)(P + 0x24) || !readable(*(void**)(P + 0x24), 0x60) || *(short*)(*(unsigned char**)(P + 0x24) + 0xC) < 105 || !ev_free(P)) continue;
        unsigned char* rc = rights_club(P, league); fz_t* f = &F[nf++]; memset(f, 0, sizeof *f); f->pid = *(int*)(P + 8); f->sheet = rc ? *(int*)(rc + 8) : -1; f->v = cm_value_share(P); }
    unsigned char* node = *(unsigned char**)(lst + 4);
    for (int guard = 0; node && guard < cnt + 5 && guard < 20000 && readable(node, 0x10); guard++, node = *(unsigned char**)(node + 8)) {
        unsigned char* r = *(unsigned char**)node; if (!r || !readable(r, 0x110) || r[0xFC] == 1) continue; int pid = *(int*)r, cidx = *(int*)(r + 4), w = *(int*)(r + 0x10), yrs = *(unsigned short*)(r + 0xD7) - yr;
        unsigned char* club = club_by_index(cidx); if (!club_is_nhl(club)) continue; int i = 0; while (i < nf && F[i].pid != pid) i++; if (i == nf || F[i].sheet == *(int*)(club + 8)) continue; if (r[0xFC] == 2) F[i].yes = 1;
        F[i].n++; if (w > F[i].best_w) { F[i].best_w = w; F[i].best_years = yrs; F[i].best_club = *(int*)(club + 8); } }
    int k = 0; for (int i = 0; i < nf; i++) if (!F[i].yes && (F[i].sheet < 0 || F[i].n)) F[k++] = F[i]; nf = k; qsort(F, nf, sizeof *F, fz_cmp);
    char body[460]; int len = snprintf(body, sizeof body, "Free agency, day %d. Best players on the market:", day);
    int shown = 0; for (int i = 0; i < nf && shown < 6 && len < (int)sizeof body - 100; i++) { unsigned char* P = find_by_id(9, F[i].pid); if (!P) continue; char nm[48]; name_ascii(P, nm, sizeof nm); if (!nm[0]) continue; const char* rs = F[i].sheet < 0 ? "" : ", restricted, offer sheet";
        if (!F[i].n) { len += snprintf(body + len, sizeof body - len, " %s (%d) - no offer yet.", nm, real_age(P)); shown++; continue; }
        unsigned char* bc = find_by_id(6, F[i].best_club); char cn[48]; club_short(bc, cn, sizeof cn);
        len += snprintf(body + len, sizeof body - len, " %s (%d%s) - %d club%s, top $%.1fM x %d%s%s.", nm, real_age(P), rs, F[i].n, F[i].n == 1 ? "" : "s", F[i].best_w * 52 / 1e6, F[i].best_years < 1 ? 1 : F[i].best_years, cn[0] ? " from " : "", cn); shown++; }
    if (!shown) len += snprintf(body + len, sizeof body - len, " nobody of note.");
    if (g_log) { fprintf(g_log, "FRENZY day=%d players=%d offers=%d text=%s\n", day, nf, cnt, body); for (int i = 0; i < nf && i < 10; i++) fprintf(g_log, "FRENZY  pid=%d worth %.2f%% clubs=%d rights=%d\n", F[i].pid, F[i].v, F[i].n, F[i].sheet); }
    if (g_fz_on) send_insider("Free Agency Insider", body); }
static const char* so_the(const char* body);
static const char* hl_who(const char* who, const char* body, int* open);   /* headline.inc: a real headline */
static void send_insider(const char* who, const char* body) { body = so_the(body); int open; who = hl_who(who, body, &open); unsigned char* human = *(unsigned char**)VA(0xFDD90C); if (!human || !readable(human, 0x80)) return;
    static unsigned char item[0x400]; memset(item, 0, sizeof item);
    typedef void (__fastcall *ctor_fn)(void*, void*, int, int); typedef void (__fastcall *setd_fn)(void*, void*, int, int); typedef void (__fastcall *sets_fn)(void*, void*, int, const char*, short*); typedef void (__fastcall *add_fn)(void*, void*, void*, void*);
    ((ctor_fn)VA(0x9139A0))(item, 0, 0x86, 0); ((setd_fn)VA(0x91E1C0))(item, 0, 0, *(int*)(human + 8)); ((setd_fn)VA(0x91E1C0))(item, 0, 1, !open); ((setd_fn)VA(0x91E1C0))(item, 0, 2, 0);
    short nx = 7; ((sets_fn)VA(0x91E370))(item, 0, 7, who, &nx); ((setd_fn)VA(0x91E1C0))(item, 0, 6, nx); body = nf_fit(body, nx); ((sets_fn)VA(0x91E370))(item, 0, nx, body, &nx);
    void* nm = *(void**)VA(0xFA256C); if (nm) ((add_fn)VA(0x738140))(nm, 0, item, human); }
/* July 1: players with a modified NTC submit this year's exact list. The human gets one private message per player on his club naming the teams. */
static int clause_now(unsigned char* P, unsigned char* c, int* n, int* keep); void rcl_tick(void); static int rcl_known(unsigned char* P);
static void ntc_submissions(void) { unsigned char* human = *(unsigned char**)VA(0xFDD90C); unsigned char* club = (human && readable(human, 0x40)) ? *(unsigned char**)(human + 0x34) : 0;
    int all = 0; if (club && club_is_nhl(club) && readable(club, 0xAC + 75 * 4)) for (int r = 0; r < 75; r++) { unsigned char* P = *(unsigned char**)(club + 0xAC + r * 4); unsigned char* c;
        if (!P || !readable(P, 0x80) || !(c = main_contract(P)) || c[0xCB] != 1) continue; int n = 0; if (clause_now(P, c, &n, 0) != 3) continue;
        unsigned char* L[40]; int k = ntc_list(P, n, L);
        char nm[48], body[480]; name_ascii(P, nm, sizeof nm); int len = snprintf(body, sizeof body, "%s has submitted his %d-team no-trade list for %d-%02d:", nm, n, g_season_year, (g_season_year + 1) % 100);
        for (int i = 0; i < k && len < (int)sizeof body - 30; i++) { char cn[48]; club_short(L[i], cn, sizeof cn); len += snprintf(body + len, sizeof body - len, "%s %s", i ? "," : "", cn[0] ? cn : "?"); }
        if (len > (int)sizeof body - 2) len = sizeof body - 2;
        snprintf(body + len, sizeof body - len, ". He can be traded anywhere else without his consent."); send_insider(ag_who(P), body); all++;
        if (g_log) fprintf(g_log, "NTCLIST %s\n", body); }
    if (g_log) fprintf(g_log, "NTCLIST human club lists sent=%d\n", all); }
void frenzy_reset(void) { g_fz_last = -1; g_fz_gen++; g_seed_done = 0; }
void frenzy_daily(void) { if (!g_fz_on) return; int doy = *(unsigned short*)VA(0xFDA046), yr = *(unsigned short*)(VA(0xFDA046) + 2), lp = ((unsigned char*)VA(0xFDA046))[4];
    int j1 = 181 + (lp ? 1 : 0), d = doy - j1 + 1; if (d < 1 || d > 3) return; int key = yr * 10 + d; if (key == g_fz_last) return; g_fz_last = key; frenzy_news(d); if (d == 1) ntc_submissions(); }
static void frenzy_install(void) { if (g_ini[0]) g_seed_on = GetPrivateProfileIntA("clauses", "seed_league", 1, g_ini); if (g_ini[0]) g_fz_on = GetPrivateProfileIntA("free_agency", "frenzy_news", 1, g_ini); }

#include "auditlog.inc"
static int avg_wage(unsigned char* c) { return *(int*)(c + 0x3C) > 0 ? *(int*)(c + 0x3C) : *(int*)(c + 0x10); }   /* +0x3C is filled on demand */
/* ---- what was really signed (log), and clauses for contracts that existed before the mod ---- */
static struct { int pid; short club, end; } g_sg[2600]; static int g_sg_n, g_sg_ready;
static int g_sg_hint;   /* speed: rosters are walked in the same order every day, so he is usually the one after the last one found */
static int sg_find(int pid) { if (g_sg_hint < g_sg_n && g_sg[g_sg_hint].pid == pid) return g_sg_hint++; for (int i = 0; i < g_sg_n; i++) if (g_sg[i].pid == pid) { g_sg_hint = i + 1; return i; } return -1; }
void signed_scan(void) { if (!g_log) return; if (g_cache_reset) return; int m = nhl_clubs(), yr = *(unsigned short*)(VA(0xFDA046) + 2), doy = *(unsigned short*)VA(0xFDA046); static int seen_tag; if (seen_tag != g_fz_gen) { seen_tag = g_fz_gen; g_sg_n = 0; g_sg_ready = 0; }
    for (int i = 0; i < m; i++) { unsigned char* club = g_nhl[i]; if (!readable(club, 0xAC + 75 * 4)) continue; for (int r = 0; r < 75; r++) { unsigned char* P = *(unsigned char**)(club + 0xAC + r * 4); unsigned char* c; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || *(unsigned char**)(P + 0x34) != club || !(c = main_contract(P)) || !readable(c, 0xFC)) continue;
        int pid = *(int*)(P + 8), end = *(unsigned short*)(c + 0xD7), cid = *(int*)(club + 8), k = sg_find(pid), old = k >= 0 ? g_sg[k].end : 0, oc = k >= 0 ? g_sg[k].club : -1; int k0 = k; if (k < 0) { if (g_sg_n >= 2600) continue; k = g_sg_n++; g_sg[k].pid = pid; }
        if (g_sg_ready && old != end) { fprintf(g_log, "%s y=%d doy=%d pid=%d club=%d from=%d age=%d aav=%.2fM years=%d role=%d", k0 < 0 ? "ROSTERNEW" : "SIGNED", yr, doy, pid, cid, oc, person_age(P), avg_wage(c) * 52 / 1e6, end - yr, c[0xFB]);
            if (c[0xCB] == 1) fprintf(g_log, " clause=%s list=%d start=%d step=%d/%d", c[0xE1] == 2 ? "NMC" : c[0xE1] == 1 ? "NTC" : c[0xE1] == 3 ? "M-NTC" : "?", c[0xE9], c[0xF1] ? 2000 + c[0xF1] : 0, c[0xF2] ? 2000 + c[0xF2] : 0, c[0xF3]);
            au_signed(P, c, old, k0 < 0 ? -1 : oc == cid); fprintf(g_log, " lines="); for (int q = 0; q < 12; q++) fprintf(g_log, "%d ", ((int*)(c + 0x10))[q]); fputc('\n', g_log); }
        g_sg[k].club = (short)cid; g_sg[k].end = (short)end; } } g_sg_ready = 1; au_week(); }
/* The database carries only a few dozen no-trade clauses; about 315 NHL players have one (roughly 110 of them NMCs). Once per career, contracts of
   UFA-age NHL players get the clause their standing would have earned (every club, the human's too). Runs only while the league has fewer than 150. */
void clause_seed(void) { rcl_tick(); if (!g_seed_on || !g_cl_on || g_seed_done) return; int m = nhl_clubs(); if (m < 20) return; g_seed_done = 1; int have = 0, add = 0, nk[4] = {0}; int cap, flo, mn, elc; fin_schedule(g_season_year < 2026 ? 2026 : g_season_year, &cap, &flo, &mn, &elc);
    if (g_log) for (int i = 0; i < m; i++) for (int r = 0; r < 75; r++) { unsigned char* P = readable(g_nhl[i], 0xAC + 75 * 4) ? *(unsigned char**)(g_nhl[i] + 0xAC + r * 4) : 0; unsigned char* c; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || *(unsigned char**)(P + 0x34) != g_nhl[i] || !(c = main_contract(P)) || !readable(c, 0xFC)) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x30)) continue;
        fprintf(g_log, "MKTCAL pid=%d club=%d age=%d ca=%d rep=%d type=%d prod=%d aav=%.2f worth=%.2f end=%d role=%d\n", *(int*)(P + 8), *(int*)(g_nhl[i] + 8), person_age(P), *(short*)(pd + 0xC), *(short*)(pd + 0x12), pd[0x1C], prod_mult_x1000(P), avg_wage(c) * 52 / 1e6, market_value(P, cap) / 1e6, *(unsigned short*)(c + 0xD7), c[0xFB]); }
    for (int pass = 0; pass < 2; pass++) { if (pass && have >= 150) break; for (int i = 0; i < m; i++) { unsigned char* club = g_nhl[i]; if (!readable(club, 0xAC + 75 * 4)) continue; for (int r = 0; r < 75; r++) { unsigned char* P = *(unsigned char**)(club + 0xAC + r * 4); unsigned char* c; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || *(unsigned char**)(P + 0x34) != club || !(c = main_contract(P)) || !readable(c, 0xFC)) continue;
        if (!pass) { if (c[0xCB] == 1) { have++; int k = clause_kind(P, c); nk[k & 3]++; } continue; } if (c[0xCB] || person_age(P) < 27 || rcl_known(P)) continue;   /* the real clause is known: also when it is "none" */
        double sh = avg_wage(c) * 52.0 / cap; int age = person_age(P), left = *(unsigned short*)(c + 0xD7) - 1 - g_season_year; if (left < 0) continue; unsigned h = hash3(*(int*)(P + 8), 4711, 5) % 100; double nm = 0, nt = 0, md = 0;
        if (sh >= 0.095) { nm = 72; nt = 16; md = 8; } else if (sh >= 0.07) { nm = 48; nt = 14; md = 33; } else if (sh >= 0.05) { nm = 26; nt = 10; md = 54; } else if (sh >= 0.035) { nm = 9; nt = 6; md = 56; } else if (sh >= 0.025) { nm = 1; nt = 2; md = 34; } else continue; if (age >= 31) { nm *= 1.15; md *= 1.1; }
        int k = h < nm ? 2 : h < nm + nt ? 1 : h < nm + nt + md ? 3 : 0; if (!k) continue; c[0xCB] = 1; c[0xE1] = (unsigned char)k; c[0xE9] = k == 3 ? (unsigned char)(5 + (int)(sh * 160) + h % 5) : 0; if (c[0xE9] > 22) c[0xE9] = 22; c[0xF1] = c[0xF2] = c[0xF3] = 0; add++; nk[k]++; } } }
    if (g_log) fprintf(g_log, "CLAUSESEED league had %d, added %d: NTC=%d NMC=%d M-NTC=%d\n", have, add, nk[1], nk[2], nk[3]); }

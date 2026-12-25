/* Protected first-round picks (out/PROTECT_MAP.md).
   When an AI club trades its own 1st to another AI club, the pick can carry a protection (mostly top-10). If the draft lottery puts it inside the range,
   the original club keeps it and the holder gets the original club's next 1st, unprotected. No protection is possible when the next 1st is gone, is in the
   same deal, or the draft order is already known. If the original club gives up that next 1st later, the protection ends (Edmonton's 2026 pick had that clause).
   A deal with a human club never creates a protection. A protected pick that changes hands again keeps it, also when a human gets it; the trade screens show it.
   The pick table in the save is the truth, the side file only adds the protection: every record is checked against the table before it is used.
   [protect] enabled=1 news=1 chance_pct=100 */
enum { PT_FREE, PT_ACTIVE, PT_CONVEYED, PT_DEFERRED, PT_LAPSED, PT_VOID };
enum { PN_NEW = 1, PN_DONE = 2, PN_HUMAN = 4 };
typedef struct { int draft, made, done; short year, orig, holder, slot; unsigned char state, n, lottery, news; } ptrec_t;   /* made / done = day numbers, holder = first buyer, later the club that had it at the end */
#define PT_MAX 512
#define PT_MAGIC 0x31545250
static int g_pt_on, g_pt_news = 1, g_pt_pct = 100; static ptrec_t g_pt[PT_MAX]; static int g_pt_dirty, g_pt_day, g_pt_gen = -1;

/* ---- the engine's pick table: DRAFT_MANAGER +0x4C rows of 0x14 bytes, +0x54 count. Row: +4 original club, +6 owner, +8 year, +0xC draft id, +0x10 round, +0x11 slot (0xFF = order not known), +0x12 used ---- */
static unsigned char* pt_pick(int draft, int year, int orig) { unsigned char* dm = *(unsigned char**)VA(0xFA2534); if (!dm || !readable(dm, 0x58) || draft < 0 || orig < 0) return 0;
    unsigned char* a = *(unsigned char**)(dm + 0x4C); int n = *(int*)(dm + 0x54); if (!a || n <= 0 || n > 60000 || !readable(a, (unsigned)n * 0x14)) return 0;
    for (int i = 0; i < n; i++, a += 0x14) if (*(short*)(a + 4) == orig && a[0x10] == 1 && *(unsigned short*)(a + 8) == year && *(int*)(a + 0xC) == draft) return a;
    return 0; }
static int pt_owner(const unsigned char* k) { return *(const short*)(k + 6); }
static int pt_slot(const unsigned char* k) { int s = (signed char)k[0x11]; return s >= 1 ? s : 0; }
static int pt_nhl(int draft) { return draft >= 0 && draft == *(int*)VA(0xF814B4); }
static int pt_draft_ok(int draft) { return draft >= 0 && (pt_nhl(draft) || draft == *(int*)VA(0xF807F4) || draft == *(int*)VA(0xF806A4)); }   /* NHL, WHL, QMJHL. OHL 1sts cannot be traded in the game, the import draft has its own rules */
static unsigned char* pt_club(int id) { unsigned char* c = club_by_index(id); return c && readable(c, 0x258) && *(int*)(c + 8) == id ? c : 0; }
static int pt_same_league(unsigned char* a, unsigned char* b) { return a && b && *(void**)(a + 0x30) && *(void**)(a + 0x30) == *(void**)(b + 0x30); }
static ptrec_t* pt_find(int draft, int year, int orig) { for (int i = 0; i < PT_MAX; i++) { ptrec_t* r = &g_pt[i]; if (r->state == PT_ACTIVE && r->orig == orig && r->year == year && r->draft == draft) return r; } return 0; }
/* this 1st is what its club owes when an earlier, protected one stays at home: it cannot be sold on its own. The year of the protected pick, or 0 */
static int pt_tied(const unsigned char* k) { int o = *(const short*)(k + 4), y = *(const unsigned short*)(k + 8) - 1; unsigned char* p; return k[0x10] == 1 && !k[0x12] && pt_owner(k) == o && pt_find(*(const int*)(k + 0xC), y, o) && (p = pt_pick(*(const int*)(k + 0xC), y, o)) != 0 && !p[0x12] && pt_owner(p) != o ? y : 0; }
/* the original club can still fall back on its next 1st */
static unsigned char* pt_backup(int draft, int year, int orig) { unsigned char* k = pt_pick(draft, year + 1, orig); return k && pt_owner(k) == orig && !k[0x12] && !pt_slot(k) ? k : 0; }
/* the engine's own "pick changes hands" 0x6D1D30(pick, club), checked afterwards */
static int pt_move(unsigned char* k, unsigned char* club) { ((void (__stdcall*)(void*, void*))VA(0x6D1D30))(k, club); return pt_owner(k) == *(int*)(club + 8); }

/* ---- file, one per career ---- */
static void pt_save(void) { FILE* f = sf_create("modern_protect"); if (!f) return;
    int hd[3] = { PT_MAGIC, sizeof(ptrec_t), 0 }; for (int i = 0; i < PT_MAX; i++) hd[2] += g_pt[i].state != PT_FREE;
    int ok = fwrite(hd, sizeof hd, 1, f) == 1; for (int i = 0; i < PT_MAX && ok; i++) if (g_pt[i].state != PT_FREE) ok = fwrite(&g_pt[i], sizeof(ptrec_t), 1, f) == 1;
    if (sf_commit(f, ok)) g_pt_dirty = 0; }
static void pt_read(void) { memset(g_pt, 0, sizeof g_pt); g_pt_dirty = 0; FILE* f = sf_open("modern_protect"); if (!f) return; int hd[3], k = 0; ptrec_t r;
    if (fread(hd, sizeof hd, 1, f) == 1 && hd[0] == PT_MAGIC && hd[1] == (int)sizeof(ptrec_t) && hd[2] >= 0 && hd[2] <= PT_MAX) for (int i = 0; i < hd[2] && fread(&r, sizeof r, 1, f) == 1; i++)
        if (r.state >= PT_ACTIVE && r.state <= PT_VOID && r.orig >= 0 && r.holder >= 0 && r.year > 1900 && r.year < 2200 && r.n >= 1 && r.n <= 31) g_pt[k++] = r;
    fclose(f); }
/* an older save was loaded: later deals have not happened, later results are open again. On the day itself the pick table decides (pt_check) */
static int g_pt_rolled;
static void pt_rollback(int day) { for (int i = 0; i < PT_MAX; i++) { ptrec_t* r = &g_pt[i]; if (r->state == PT_FREE) continue; if (r->made > day) { memset(r, 0, sizeof *r); g_pt_rolled = 1; continue; }
        if (r->state != PT_ACTIVE && r->done >= day) { r->news = r->done > day ? 0 : r->news & PN_DONE ? r->news & ~PN_DONE : r->news | 0x80; r->state = PT_ACTIVE; r->done = 0; g_pt_rolled = 1; } } }   /* 0x80: already told today */
static int pt_sync(void) { void gmmind_loaded(void); gmmind_loaded(); int day; if (!g_pt_on || !role_date(&day)) return 0; if (g_pt_gen != g_sf_gen || day < g_pt_day) { g_pt_gen = g_sf_gen; pt_read(); g_pt_rolled = 0; if (!g_sf_exact) pt_rollback(day);   /* written with this very save: nothing in it is newer */
        int a = 0; for (int i = 0; i < PT_MAX; i++) a += g_pt[i].state == PT_ACTIVE; if (g_log) fprintf(g_log, "PROTECT save=%s day=%d active=%d\n", g_save_tag, day, a); }
    g_pt_day = day; return day; }
static void protect_saved(void) { void gmmind_saved(void); gmmind_saved(); if (g_pt_on && g_pt_gen == g_sf_gen) pt_save(); }

/* ---- which 1sts get a protection. Depends only on club, pick and season, so every valuation and the final deal agree ---- */
static int pt_in_offer(unsigned char* of, int draft, int year, int orig) { unsigned char* l = *(unsigned char**)(of + 0x10); if (!l || !readable(l, 8)) return 0; unsigned char* nd = *(unsigned char**)(l + 4);
    for (int g = 0; nd && g < 64 && readable(nd, 12); g++, nd = *(unsigned char**)(nd + 8)) { unsigned char* o = *(unsigned char**)nd; if (o && readable(o, 0x20) && *(int*)(o + 0x10) == orig && o[0x14] == 1 && *(int*)(o + 0x18) == draft && *(unsigned short*)(o + 0x1C) == year) return 1; }
    return 0; }
static int pt_decide(unsigned char* of, const unsigned char* k, int* lottery) {
    int orig = *(const short*)(k + 4), year = *(const unsigned short*)(k + 8), draft = *(const int*)(k + 0xC), day, d, y, lp; *lottery = 0;
    if (k[0x10] != 1 || k[0x12] || pt_owner(k) != orig || pt_slot(k) || !pt_draft_ok(draft) || of[0x34] != 7) return 0;
    int season = role_date(&day), nhl = pt_nhl(draft); if (!season) return 0; cur_date(&d, &y, &lp);
    if (year < season + 1 || (year == season + 1 && d >= (nhl ? 100 : 75) && d < 181 + (lp ? 1 : 0))) return 0;   /* season over: everybody knows about where it lands */
    unsigned h = hash3((unsigned)orig, (unsigned)(year * 8 + season % 8), 0x5054u + (unsigned)draft); int roll = (int)(h % 100), kind = (int)((h >> 9) % 100); if (roll >= 75 * g_pt_pct / 100) return 0;   /* cheap no before the look-ups */
    unsigned char *a = pt_club(*(int*)(of + 0x1C)), *b = pt_club(*(int*)(of + 0x20)), *c = pt_club(orig); if (!a || !b || (c != a && c != b) || !pt_same_league(a, b) || club_human(a) || club_human(b)) return 0;
    plan_t* p = club_plan(c); if (!p) return 0; int con = p->window > 0.45, weak = p->window < -0.35, ch = con ? 45 : weak ? 60 : 75; if (!nhl) ch /= 2; if (roll >= ch * g_pt_pct / 100) return 0;
    if (pt_in_offer(of, draft, year + 1, orig) || !pt_backup(draft, year, orig)) return 0;
    if (!nhl) return kind < 70 ? 5 : 3;                                    /* junior leagues are smaller */
    if (!con && kind >= (weak ? 95 : 90)) { int t = nhl_clubs(), n = t - 16; if (n >= 8 && n <= 24) { *lottery = 1; return n; } return 10; }
    if (!con && kind >= (weak ? 75 : 84)) return 3;
    return 10; }
/* the value of a 1st that is or would be protected: a little lower, more when it looks like a high pick this year. For pickv_wrap */
int protect_value(void* offer, unsigned char* k, unsigned char* club, int v) { if (!g_pt_on || v <= 0 || !k || !offer || !readable(k, 0x14) || k[0x10] != 1 || k[0x12] || pt_slot(k) || !readable(offer, 0x54) || !pt_sync()) return v;
    int orig = *(short*)(k + 4), lot, n; if (pt_tied(k)) return club && *(int*)(club + 8) == orig ? 1000000 : 0;   /* the fallback of a protected 1st: his club does not give it, for the others it is worth nothing. Without this it was sold and the protection simply ended (New Jersey, July 2028) */
    ptrec_t* r = pt_owner(k) != orig ? pt_find(*(int*)(k + 0xC), *(unsigned short*)(k + 8), orig) : 0; n = r ? r->n : pt_decide((unsigned char*)offer, k, &lot); if (!n) return v;
    plan_t* p = club_plan(pt_club(orig)); double m = p && p->window < -0.35 && n >= 5 ? 0.88 : 0.95; return (int)(v * m); }

/* ---- a trade is carried out (H_TRADEDONE, before the engine moves anything): memory and file only, the news waits for the daily pass ---- */
static ptrec_t* pt_new(void) { int b = -1; for (int i = 0; i < PT_MAX; i++) { if (g_pt[i].state == PT_FREE) return &g_pt[i]; if (g_pt[i].state != PT_ACTIVE && (b < 0 || g_pt[i].done < g_pt[b].done)) b = i; } return b >= 0 ? &g_pt[b] : 0; }
static const char* pt_label(const ptrec_t* r, char* b, int cap) { if (r->lottery) snprintf(b, cap, "lottery protected"); else snprintf(b, cap, "top-%d protected", r->n); return b; }
void protect_trade(unsigned char* of) { int day; void gmmind_trade(unsigned char*); gmmind_trade(of); if (!g_pt_on || !of || !readable(of, 0x54) || of[0x34] != 7 || !(day = pt_sync())) return; unsigned char* l = *(unsigned char**)(of + 0x10); if (!l || !readable(l, 8)) return; unsigned char* nd = *(unsigned char**)(l + 4); char lb[32];
    for (int g = 0; nd && g < 64 && readable(nd, 12); g++, nd = *(unsigned char**)(nd + 8)) { unsigned char* o = *(unsigned char**)nd; if (!o || !readable(o, 0x20) || o[0x14] != 1) continue;
        int from = *(int*)(o + 4), to = *(int*)(o + 8), orig = *(int*)(o + 0x10), draft = *(int*)(o + 0x18), year = *(unsigned short*)(o + 0x1C), lot; unsigned char* k = pt_pick(draft, year, orig); if (!k || from == to) continue;
        ptrec_t* r = pt_find(draft, year, orig); if (r && pt_owner(k) == orig) { r->state = PT_VOID; r->done = day; r->news = 0; r = 0; g_pt_dirty = 1; }   /* it had gone home before */
        if (r) { unsigned char* tc = pt_club(to); if (to != orig && tc && club_human(tc)) { r->news |= PN_HUMAN; g_pt_dirty = 1; } if (g_log) fprintf(g_log, "PROTECT moved %d 1st of %d: %d -> %d, still %s\n", year, orig, from, to, pt_label(r, lb, sizeof lb)); continue; }
        int n = from == orig ? pt_decide(of, k, &lot) : 0; if (!n || !(r = pt_new())) continue;
        memset(r, 0, sizeof *r); r->draft = draft; r->made = day; r->year = (short)year; r->orig = (short)orig; r->holder = (short)to; r->n = (unsigned char)n; r->lottery = (unsigned char)lot; r->news = PN_NEW; r->state = PT_ACTIVE; g_pt_dirty = 1;
        if (g_log) fprintf(g_log, "PROTECT created %d 1st of %d to %d: %s, else %d 1st (draft %d)\n", year, orig, to, pt_label(r, lb, sizeof lb), year + 1, draft); } }

/* ---- the result. Called right after the engine sets the draft order, and every day as a check ---- */
static void pt_close(ptrec_t* r, int state, int day, const char* why) { r->state = (unsigned char)state; r->done = day; int told = r->news & 0x80; r->news &= PN_NEW | PN_HUMAN; if (state == PT_VOID) r->news = 0; else if (told) r->news = 0; else r->news |= PN_DONE; g_pt_dirty = 1;
    static const char* const S[6] = { "-", "-", "conveyed", "deferred", "lapsed", "void" }; if (g_log) fprintf(g_log, "PROTECT %s %d 1st of %d holder=%d slot=%d range=%d %s\n", S[state], r->year, r->orig, r->holder, r->slot, r->n, why); }
static void pt_check(int day) { for (int i = 0; i < PT_MAX; i++) { ptrec_t* r = &g_pt[i]; if (r->state != PT_ACTIVE) continue; unsigned char* k = pt_pick(r->draft, r->year, r->orig); if (!k) { pt_close(r, PT_VOID, day, "(pick is gone)"); continue; }
        int own = pt_owner(k), s = pt_slot(k); r->slot = (short)s; unsigned char* nx = pt_pick(r->draft, r->year + 1, r->orig);
        if (own == r->orig) { if (s && s <= r->n && nx && pt_owner(nx) != r->orig) { r->holder = (short)pt_owner(nx); pt_close(r, PT_DEFERRED, day, "(already done)"); } else pt_close(r, PT_VOID, day, "(back with its club)"); continue; }
        r->holder = (short)own; if (k[0x12]) { pt_close(r, PT_CONVEYED, day, "(used)"); continue; }
        if (!(nx = pt_backup(r->draft, r->year, r->orig))) { pt_close(r, PT_LAPSED, day, "(next 1st not available)"); continue; }
        if (!s) continue; if (s > r->n) { pt_close(r, PT_CONVEYED, day, ""); continue; }
        unsigned char *oc = pt_club(r->orig), *hc = pt_club(own); if (!pt_same_league(oc, hc)) { pt_close(r, PT_LAPSED, day, "(clubs no longer in one league)"); continue; }
        if (!pt_move(nx, hc)) { pt_close(r, PT_CONVEYED, day, "(next 1st could not be moved)"); continue; }
        if (!pt_move(k, oc)) { *(short*)(nx + 6) = r->orig; pt_close(r, PT_CONVEYED, day, "(pick could not be moved)"); continue; }
        pt_close(r, PT_DEFERRED, day, ""); }
    for (int i = 0; i < PT_MAX; i++) if (g_pt[i].state == PT_ACTIVE) g_pt[i].news &= 0x7F; }
/* 0x6D2230 compile_turns_for_draft_picks (lottery + order), ret 0xC, wrapped at the NHL, WHL and QMJHL call sites */
static char __fastcall pt_turns(void* dm, void* edx, int year, int draft, void* vec) { char r = ((char (__fastcall*)(void*, void*, int, int, void*))VA(0x6D2230))(dm, edx, year, draft, vec); int day = pt_sync(); if (day) { pt_check(day); pt_save(); } return r; }

/* ---- news to the human, once a day, as the game's free-text message ---- */
static int g_pt_len; static char g_pt_body[480];
static void pt_flush(void) { if (g_pt_len > 0) { send_insider("Trade Insider", g_pt_body); g_pt_len = 0; } g_pt_body[0] = 0; }
static void pt_say(const char* s) { int l = (int)strlen(s); if (l > 440) return; if (g_pt_len + l + 2 > 450) pt_flush(); g_pt_len += snprintf(g_pt_body + g_pt_len, sizeof g_pt_body - g_pt_len, "%s%s", g_pt_len ? " " : "", s); }
static void pt_tell(void) { int any = 0; for (int i = 0; i < PT_MAX && !any; i++) any = g_pt[i].state != PT_FREE && (g_pt[i].news & 7); if (!any) return;
    unsigned char* hu = *(unsigned char**)VA(0xFDD90C); unsigned char* hc = hu && readable(hu, 0x40) ? *(unsigned char**)(hu + 0x34) : 0; if (hc && !readable(hc, 0x258)) hc = 0; pt_flush();
    for (int i = 0; i < PT_MAX; i++) { ptrec_t* r = &g_pt[i]; int nw = r->news & 7; if (r->state == PT_FREE || !nw) continue; r->news &= ~7; g_pt_dirty = 1; unsigned char *oc = pt_club(r->orig), *bc = pt_club(r->holder); if (!g_pt_news || !hc || !oc || !bc || !pt_same_league(hc, oc)) continue;
        char a[48], b[48], lb[32], in[32], s[400]; club_short(oc, a, sizeof a); club_short(bc, b, sizeof b); if (!a[0] || !b[0]) continue; pt_label(r, lb, sizeof lb); if (r->lottery) snprintf(in, sizeof in, "in the lottery"); else snprintf(in, sizeof in, "in the top %d", r->n);
        if (r->state == PT_ACTIVE) { if ((nw & PN_HUMAN) && hc == bc) snprintf(s, sizeof s, "The %d first round pick from %s that you acquired is %s. If it lands %s, %s will keep it and you will get their %d first round pick instead.", r->year, a, lb, in, a, r->year + 1);
            else if (nw & PN_NEW) snprintf(s, sizeof s, "The %d first round pick that %s traded to %s is %s. If it lands %s, %s will keep it and send their %d first round pick instead.", r->year, a, b, lb, in, a, r->year + 1); else continue; }
        else if (!(nw & PN_DONE)) continue;
        else if (r->state == PT_DEFERRED) snprintf(s, sizeof s, "%s will keep their %d first round pick. It is number %d overall and was %s. %s will get the %d first round pick instead, with no protection.", a, r->year, r->slot, lb, b, r->year + 1);
        else if (r->state == PT_CONVEYED) snprintf(s, sizeof s, "The %d first round pick from %s belongs to %s. It was %s, but is number %d overall.", r->year, a, b, lb, r->slot);
        else if (r->state == PT_LAPSED) snprintf(s, sizeof s, "The %d first round pick from %s, held by %s, is no longer %s, because the pick that would have replaced it is not available any more.", r->year, a, b, lb); else continue;
        if (r->state == PT_CONVEYED && !r->slot) continue;
        pt_say(s); if (g_log) fprintf(g_log, "PROTECTNEWS %s\n", s); }
    pt_flush(); }
static void protect_daily(void) { void gmmind_daily(void); gmmind_daily(); int day = pt_sync(); if (!day) return; if (g_pt_rolled) { g_pt_rolled = 0; g_pt_dirty = 1; } pt_check(day); pt_tell(); }

/* ---- trade screens: ", top-10 protected" behind the pick. Four calls of the text formatter 0xC5E210(buffer, format, ...) with the pick row in EDI ---- */
__attribute__((used)) static void* g_pt_fmt;
__attribute__((used, force_align_arg_pointer)) static void __cdecl pt_text(char* b, unsigned char* k) { if (!g_pt_on || !b || !k || !readable(k, 0x14) || k[0x10] != 1 || !pt_sync()) return; if (pt_owner(k) == *(short*)(k + 4)) { int y = pt_tied(k), l = 0; if (!y) return; while (l < 150 && b[l]) l++; if (l < 150) snprintf(b + l, 40, ", tied to the %d pick", y); return; }
    ptrec_t* r = pt_find(*(int*)(k + 0xC), *(unsigned short*)(k + 8), *(short*)(k + 4)); if (!r) return; int l = 0; while (l < 150 && b[l]) l++; if (l >= 150) return; char t[32]; pt_label(r, t, sizeof t); snprintf(b + l, 40, ", %s", t); }   /* the buffers hold 200 characters or more */
__attribute__((naked)) static void pt_fmt_stub(void) { __asm__ volatile("pushl %ebp\n\t movl %esp,%ebp\n\t pushl 24(%ebp)\n\t pushl 20(%ebp)\n\t pushl 16(%ebp)\n\t pushl 12(%ebp)\n\t pushl 8(%ebp)\n\t call *_g_pt_fmt\n\t addl $20,%esp\n\t"
    "pushal\n\t pushl %edi\n\t pushl 8(%ebp)\n\t call _pt_text\n\t addl $8,%esp\n\t popal\n\t popl %ebp\n\t ret"); }

static void protect_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("protect", "enabled", 1, g_ini)) { logf_("protected picks: off"); return; } g_pt_news = GetPrivateProfileIntA("protect", "news", 1, g_ini);
    g_pt_pct = GetPrivateProfileIntA("protect", "chance_pct", 100, g_ini); if (g_pt_pct < 0) g_pt_pct = 0; if (g_pt_pct > 130) g_pt_pct = 130; unsigned char* e = (unsigned char*)g_exe_base;
    static const unsigned char s[12] = { 0x8B,0x4C,0x24,0x04,0x56,0x57,0x85,0xC9,0x74,0x53,0x80,0x79 }; if (memcmp(VA(0x6D1D30), s, sizeof s)) { logf_("protected picks: pick mover differs, off"); return; }
    /* the text first: without it a human could get a protected pick unseen, so then the whole part stays off */
    static const unsigned T[4] = { 0x26B980, 0x26B9FB, 0x26C2B7, 0x26D50D }; g_pt_fmt = VA(0xC5E210); int ok = 0; for (int i = 0; i < 4; i++) ok += patch_call(e, T[i], 0x85E210, (void*)pt_fmt_stub, "protected picks: trade screen text");
    if (ok != 4) { logf_("protected picks: off"); return; }
    static const unsigned S[3] = { 0x2C5E7D, 0x2C61E3, 0x2C63E2 }; for (int i = 0; i < 3; i++) patch_call(e, S[i], 0x2D2230, (void*)pt_turns, "protected picks: after the draft order is set");   /* a miss is covered by the daily check */
    g_pt_on = 1; logf_("protected picks: on, chance %d%%, news %d", g_pt_pct, g_pt_news); }

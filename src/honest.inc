/* ---- a player talks straight to a manager who is a person (out/LOWBALL_MAP.md, part 2) ----
   1) An offer far under his price costs his own player some happiness (contract +0xF0, through the engine's 0x4D5B20) and morale, sized by the offer, his character and how often it happens.
      85% of the price and up costs nothing, a qualifying offer neither. It wears off, faster after a fair offer. It also adds to what is on his mind (playermind.inc), so a man who is insulted again
      and again goes to his GM and in the end may ask for a trade.
   2) In the last season of his deal (autumn, after New Year, June) and as a restricted player without a deal in summer he says once each time whether he wants to stay, why, and what it takes.
      The same reading as for computer clubs (kc_ready). What he said is kept and is how he behaves until he speaks again (after the first talk only stars and those who have changed their mind do): happy to stay = his price; wants to see = 6% more now; going to market = 20% more.
      About one in ten has an agent who gives nothing away or names a higher figure first.
   Only clubs of a person at his desk. One message a day with the agents' other messages, two days between these. Side file ehm_modern_talks_<save>.dat; without it everybody starts fresh.
   [free_agency] honest=1 */
static int g_ht_on, g_ht_gen = -1, g_ht_last = -1000;
/* begin ht_math (plain arithmetic, tested by bench/lowball) */
enum { HT_NONE, HT_STAY, HT_WAIT, HT_GO, HT_OUT };   /* OUT: he has asked for a trade and signs nothing here */
/* happiness lost over an offer of r times his price; n = insults he still remembers */
static int ht_loss_math(double r, int loy, int tem, int pro, int n) { if (r >= 0.80) return 0; if (r < 0) r = 0; double k = 1 + 0.03 * (10 - loy) + 0.04 * (10 - tem) + 0.03 * (10 - pro); if (k < 0.5) k = 0.5; if (k > 1.6) k = 1.6; double x = 60 * (0.85 - r) * k * (1 + 0.5 * (n > 3 ? 3 : n)); return x > 45 ? 45 : (int)(x + 0.5); }
/* sure: how likely he is to stay, u: his own draw (the pair kc_ready compares) */
static int ht_state_math(double sure, double u, int ufa, int asked, int owed) { double m = sure - 0.006 * owed - u; if (asked) return HT_GO; if (!ufa) return m < -0.15 ? HT_WAIT : HT_STAY; return m >= 0.10 ? HT_STAY : m >= -0.15 ? HT_WAIT : HT_GO; }
static double ht_factor_math(int state, int ufa) { return state == HT_GO ? (ufa ? 1.20 : 1.10) : state == HT_WAIT ? 1.06 : 1.0; }
/* 0 = straight, 1 = says nothing, 2 = names more than he wants */
static int ht_hold_math(double u, double pat, double tough, double leak) { double p = 0.08 + 0.08 * (pat > 0 ? pat : 0) + 0.08 * (tough > 0 ? tough : 0) + 0.05 * (leak > 0 ? leak : 0); return u >= p ? 0 : u < p * 0.45 ? 1 : 2; }
/* d = days since July 1. 1 autumn, 2 after New Year, 3 June, 4 a restricted player without a deal */
static int ht_stage_math(int d, int own) { if (!own) return d >= 1 && d < 75 ? 4 : 0; return d >= 75 && d < 185 ? 1 : d >= 185 && d < 300 ? 2 : d >= 335 ? 3 : 0; }
/* end ht_math */
typedef struct { int pid, key, cid, iday, hday; short season, owed; unsigned char n, stage, state, hold; } ht_t;   /* iday: last insult, hday: last day some of it wore off (both days of the game's calendar), stage: the last talk, state: what he said */
#define HT_CAP 512
static ht_t g_ht[HT_CAP]; static int g_ht_n; static struct { int day, pid, cid, state, why, sure100; } g_ht_live[256];
static ht_t* ht_get(unsigned char* P, unsigned char* club, int make) { int pid = *(int*)(P + 8), key = rl_key(P), cid = *(int*)(club + 8), w = -1; for (int i = 0; i < g_ht_n; i++) if (g_ht[i].pid == pid && g_ht[i].cid == cid) { if (g_ht[i].key == key) return &g_ht[i]; w = i; break; } if (!make) return 0;
    if (w < 0) { if (g_ht_n < HT_CAP) w = g_ht_n++; else { w = 0; for (int i = 1; i < g_ht_n; i++) if (g_ht[i].season < g_ht[w].season || (g_ht[i].season == g_ht[w].season && g_ht[i].owed < g_ht[w].owed)) w = i; } } memset(&g_ht[w], 0, sizeof *g_ht); g_ht[w].pid = pid; g_ht[w].key = key; g_ht[w].cid = cid; g_ht[w].season = (short)g_season_year; return &g_ht[w]; }
static int ht_mine(unsigned char* P, unsigned char* club) { if (!g_ht_on || !g_kc_on || g_load_pending || !P || !club || !readable(P, 0x84) || !hf_who(P, club)) return 0; unsigned char* o = *(unsigned char**)(P + 0x34); if (o) return o == club; return rights_club(P, *(unsigned char**)VA(0xF7FA1C)) == club; }
/* regulars and good prospects; the best first */
static double ht_rank(unsigned char* P) { unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60)) return 0; double sh = cm_value_share(P); if (sh >= HF_LEAST) return sh; int pa = *(short*)(pd + 14), ca = *(short*)(pd + 12); return person_age(P) <= 23 && pa >= 160 && ca >= 125 ? sh : 0; }
/* his mind today; remembered for the day */
static int ht_today(unsigned char* P, unsigned char* club, int* why, int* ufa) { static unsigned char none[0xFC]; unsigned char *c = 0, *o = *(unsigned char**)(P + 0x34); plan_t* p = club_plan(club); *why = KR_MARKET; *ufa = 0; if (!p) return HT_NONE; if (o ? !of_ending(P, club, &c) : 0) return HT_NONE; if (!c) c = none; *ufa = o ? of_ufa(P, club) : 0;
    int pid = *(int*)(P + 8), cid = *(int*)(club + 8); unsigned h = ((unsigned)pid * 2654435761u) >> 24; if (g_ht_live[h].pid == pid && g_ht_live[h].cid == cid && g_ht_live[h].day == g_day_seq && g_ht_live[h].state) { *why = g_ht_live[h].why; return g_ht_live[h].state; }
    double sure = 0; kc_ready(P, club, p, c, *ufa, why, &sure); ht_t* t = ht_get(P, club, 0); int owed = t ? t->owed : 0, s = ht_state_math(sure, of_noise(pid, cid, 97 + lk()), *ufa, (c[0xF9] & 0x08) != 0, owed); if (owed >= 12 && s != HT_STAY) *why = KR_MONEY;
    g_ht_live[h].pid = pid; g_ht_live[h].cid = cid; g_ht_live[h].day = g_day_seq; g_ht_live[h].state = s; g_ht_live[h].why = *why; g_ht_live[h].sure100 = (int)(sure * 100); return s; }
/* how he behaves: what he said last in these talks, or today's mind if he has not spoken yet. A request to be traded overrules it */
static int ht_state(unsigned char* P, unsigned char* club, int* ufa) { int why, s; if (!ht_mine(P, club) || ht_rank(P) <= 0) return HT_NONE; if (rt_going(P)) return HT_OUT; s = ht_today(P, club, &why, ufa); if (!s) return HT_NONE; if (why == KR_OUT) return HT_OUT; ht_t* t = ht_get(P, club, 0); return t && t->stage && t->season == g_season_year ? t->state : s; }
/* keepcore.inc: 1 = he talks and names a price, whatever the engine thinks of his interest; -1 = he has asked out; 0 = not a person's club or a depth player */
/* a restricted depth player of his own club or with his rights there: he has nowhere else to go, so he talks about every job (a free agent of next summer only when he wants to stay). The engine refused all of them after June 30 (no contract, little interest). [free_agency] role_expect=1 */
static int ht_depth(unsigned char* P, unsigned char* club) { unsigned char *c = 0, *o; if (!g_ct_job || !ht_mine(P, club) || rt_going(P) || ht_rank(P) > 0) return 0; if (!(o = *(unsigned char**)(P + 0x34))) return 1; if (!of_ending(P, club, &c)) return 0; if (of_ufa(P, club)) { int w_, u_; return ht_today(P, club, &w_, &u_) == HT_STAY; } return c && readable(c, 0xFC) && (c[0xF9] & 0x08) ? -1 : 1; }
static int ht_say(unsigned char* P, unsigned char* club) { int u, s = ht_state(P, club, &u); return s == HT_NONE ? ht_depth(P, club) : s == HT_OUT ? -1 : 1; }
/* lowball.inc: on his price */
static double ht_factor(unsigned char* P, unsigned char* club) { int u = 0, s = ht_state(P, club, &u); return s ? ht_factor_math(s, u) : 1; }
/* lowball.inc: what is left of a discount after a bad offer */
static double ht_sore(unsigned char* P, unsigned char* club) { if (!ht_mine(P, club)) return 0; ht_t* t = ht_get(P, club, 0); return t ? 0.003 * t->owed : 0; }
/* ---- insults ---- */
static void ht_happy(unsigned char* P, int d) { unsigned char* c = main_contract(P); if (!c || !readable(c, 0xFC) || !d) return; if (d > 0) { int h = (signed char)c[0xF0]; if (h >= 0) return; if (d > -h) d = -h; } ((void (__fastcall*)(void*, void*, int))VA(0x4D5B20))(c, 0, d); }   /* ret 4, takes a signed byte, holds it within -100..100 */
void mi_offer(unsigned char* P, double w); void mi_pleased(unsigned char* P);   /* playermind.inc */
/* agents.inc, the first time he looks at an offer: ratio = offer / his price */
static void ht_judged(unsigned char* P, unsigned char* club, double ratio) { int day; if (!ht_mine(P, club) || !role_date(&day)) return; ht_t* t = ht_get(P, club, 0); if (t && t->owed > 0 && ratio >= 0.93) { int b = (t->owed + 1) / 2; ht_happy(P, b); t->owed -= (short)b; t->n = 0; return; }
    if (t && t->n && day - t->iday > 200) t->n = 0; int x = ht_loss_math(ratio, P[0x7B], P[0x7F], P[0x7D], t ? t->n : 0); if (x < 1 || !(t = ht_get(P, club, 1))) return; if (t->n < 9) t->n++; t->iday = t->hday = day; t->owed = (short)(t->owed + x > 100 ? 100 : t->owed + x); g_ht_live[((unsigned)t->pid * 2654435761u) >> 24].day = -1;
    ht_happy(P, -x); unsigned char* pd = *(unsigned char**)(P + 0x24); int m = (signed char)pd[0x1B], d = x >= 20 ? 2 : x >= 10 ? 1 : 0; if (m - d >= 4 && m <= 20) pd[0x1B] = (unsigned char)(m - d); mi_offer(P, 0.9 * x);
    unsigned char* c = main_contract(P); if (g_log) fprintf(g_log, "HUMHURT pid=%d club=%d ratio=%.2f times=%d lost=%d happy=%d morale=%d loy=%d temp=%d prof=%d\n", t->pid, t->cid, ratio, t->n, x, c && readable(c, 0xFC) ? (signed char)c[0xF0] : 0, (signed char)pd[0x1B], P[0x7B], P[0x7F], P[0x7D]); }
static int ht_hurt(unsigned char* P, unsigned char* club) { ht_t* t = ht_mine(P, club) ? ht_get(P, club, 0) : 0; return t && t->owed >= 10; }
static void ht_signed(unsigned char* P, unsigned char* club) { ht_t* t = g_ht_on ? ht_get(P, club, 0) : 0; if (!t) return; if (t->owed > 0) { ht_happy(P, t->owed); mi_pleased(P); } *t = g_ht[--g_ht_n]; }
/* ---- what he says ---- */
static const char* const HT_WHY[KR_N] = { "He wants to know what other teams would offer.", "He wants to play for a contender.", "He wants a bigger role.", "He does not get along with the head coach.", "He does not feel that you have backed him.", "He has not been happy here.", "He would like to play somewhere else.", "He has asked for a trade.", "Your earlier offer hurt him." };
static void ht_text(char* b, int n, const char* nm, int s, int why, int hold, int stage, int ufa, const char* like, double m, int y) { char w[80]; if (hold == 1) { snprintf(b, n, "%s will leave the talking to me. We are not ready to say more about a new contract today.", nm); return; }
    if (s == HT_OUT) { snprintf(b, n, "%s has asked for a trade. He will not sign a new contract here.", nm); return; }
    snprintf(w, sizeof w, "$%.1fM a year for %d season%s", m / 1e6, y, y == 1 ? "" : "s");
    if (s == HT_STAY) snprintf(b, n, "%s wants to stay here. %s It would take about %s.", nm, like, w);
    else if (s == HT_WAIT) snprintf(b, n, "%s %s %s If you want it done now, it would take about %s.", nm, stage == 4 ? "is in no hurry to sign." : stage == 3 ? "has not made up his mind about staying." : "wants to see how the season goes before he decides.", HT_WHY[why], w);
    else snprintf(b, n, ufa ? "%s plans to go to market on July 1. %s It would take about %s to change his mind." : "%s would rather play for another team. %s It would take about %s to get him signed.", nm, HT_WHY[why], w); }
/* the number his agent names for the price m that hf_dollars has just given (its limits g_ct_x and g_ct_room are still there): the letter and the offer page say the same */
static double ht_said(int pid, double m, int stage, int hold) { double say = m * (1 + 0.08 * (of_noise(pid, stage, 613 + lk()) - 0.5)) * (hold == 2 ? 1.12 : 1); if (g_ct_x > 0 && say > m * CT_MOST / g_ct_x) say = m * CT_MOST / g_ct_x; if (g_ct_room > 0 && say > m * g_ct_room) say = m * g_ct_room; return floor(say / 1e5 + 0.5) * 1e5; }
static int rt_talk(unsigned char* P, unsigned char* club);   /* roots.inc */
static int ht_talk(unsigned char* P, unsigned char* club, int stage) { if (rt_going(P)) return rt_talk(P, club); int why, ufa, ext = *(void**)(P + 0x34) != 0, S = g_season_year + ext, pid = *(int*)(P + 8), cid = *(int*)(club + 8), s = ht_today(P, club, &why, &ufa); if (!s) return 0; if (why == KR_OUT) s = HT_OUT; ht_t *t = ht_get(P, club, 0), old; memset(&old, 0, sizeof old);
    if (t && t->stage && t->season == g_season_year && t->state == s && cm_value_share(P) < 4.5) { t->stage = (unsigned char)stage; return 0; }   /* nothing new: only the best are heard again */
    if (t) old = *t; else if (!(t = ht_get(P, club, 1))) return 0;
    t->stage = (unsigned char)stage; t->state = (unsigned char)s; t->season = (short)g_season_year;   /* first the word, then the price that goes with it */
    int y = ct_want(P, ext); double m = hf_dollars(P, club, y, S, ext); if (m <= 0) { if (old.pid) *t = old; else *t = g_ht[--g_ht_n]; return 0; }
    int hold = ht_hold_math(of_noise(pid, cid, 611 + lk()), ag_c(P, AG_PAT), ag_c(P, AG_TOUGH), ag_c(P, AG_LEAK)); double say = ht_said(pid, m, stage, hold); t->hold = (unsigned char)hold;
    plan_t* p = club_plan(club); const char* like = p && p->window > 0.3 ? "He believes in this team." : P[0x7B] >= 15 ? "Loyalty means a lot to him." : club_affinity(P, club) > 1.5 ? "He feels at home here." : "He likes it here."; char nm[48], b[420]; nm_who(P, nm, sizeof nm); ht_text(b, sizeof b, nm, s, why, hold, stage, ufa, like, say, y);
    /* market3: who has lost much of the season with a long injury offers a short deal beside the long one. [free_agency] ask_points=1 */
    if (g_ct_ap && !hold && ufa && s != HT_OUT && y >= 4 && ct_missed(P) > 0.4 && ct_longhurt(P)) { int z = person_age(P) >= 30 ? 2 : 3, l_ = (int)strlen(b); double w3 = ceil(ht_said(pid, hf_dollars(P, club, z, S, ext), stage, hold) / 1e5 - 1e-6) * 1e5; if (w3 > 0 && l_ + 110 < (int)sizeof b) snprintf(b + l_, sizeof b - l_, " After this injury a shorter deal is possible too: %d seasons at $%.1fM.", z, w3 / 1e6); }
    /* P179: a restricted man of 24 or less who asks for five years and more: the short way as well. The page and the decision take the same number (tp_price) */
    if (!hold && !ufa && (s == HT_STAY || s == HT_WAIT) && y >= 5 && person_age(P) <= 24) { double w3 = hf_dollars(P, club, 3, S, ext); w3 = w3 > 0 ? ceil(tp_price(P, club, 3, S, ext, ct_role(P), w3) / 1e5 - 1e-6) * 1e5 : 0; int l_ = (int)strlen(b); if (w3 > 0 && w3 < say * 0.93 && l_ + 90 < (int)sizeof b) snprintf(b + l_, sizeof b - l_, " A shorter deal is possible too: 3 seasons at $%.1fM.", w3 / 1e6); }
    if (!nm[0] || !ag_tell(club, ag_who(P), b)) { if (old.pid) *t = old; else *t = g_ht[--g_ht_n]; return 0; }
    static const char* const N[5] = { "-", "stay", "wait", "market", "out" }; if (g_log) fprintf(g_log, "HUMTALK pid=%d club=%d stage=%d says=%s why=%s hold=%d years=%d price=%.2fM said=%.2fM\n", pid, cid, stage, N[s], KC_WHY[why], hold, y, m / 1e6, say / 1e6); return 1; }
static int ht_due(unsigned char* P, unsigned char* club, int stage) { ht_t* t = ht_get(P, club, 0); return !t || t->season != g_season_year || t->stage != stage; }
static void ht_club(unsigned char* club) { int d = cm_days(), sO = ht_stage_math(d, 1), sR = ht_stage_math(d, 0); static struct { int day, cid, pid[8], n; } no;   /* those who had nothing to say today, so the next one gets his turn */
    if (no.day != g_day_seq || no.cid != *(int*)(club + 8)) { no.day = g_day_seq; no.cid = *(int*)(club + 8); no.n = 0; } for (int turn = 0; turn < 8; turn++) { unsigned char* B = 0; double bs = 0; int st = 0;
        if (sO) for (int i = 0; i < 75; i++) { unsigned char *P = *(unsigned char**)(club + 0xAC + 4 * i), *c; if (!of_ending(P, club, &c) || !ht_due(P, club, sO)) continue; int skip = 0; for (int j = 0; j < no.n; j++) skip |= no.pid[j] == *(int*)(P + 8); double w = skip ? 0 : ht_rank(P); if (w > bs) { bs = w; B = P; st = sO; } }
        else if (sR) for (int i = 0; i < g_fm_pn; i++) { fm_p_t* q = &g_fm_p[i]; if (q->rights != *(int*)(club + 8) || !evx_man(q->P, q->pid) || *(void**)(q->P + 0x34) || !ht_due(q->P, club, sR)) continue; int skip = 0; for (int j = 0; j < no.n; j++) skip |= no.pid[j] == q->pid; double w = skip ? 0 : ht_rank(q->P); if (w > bs) { bs = w; B = q->P; st = sR; } }
        if (!B) return; if (ht_mine(B, club) && ht_talk(B, club, st)) { g_ht_last = g_day_seq; return; } if (g_ag_msgday == g_day_seq || no.n >= 8) return; no.pid[no.n++] = *(int*)(B + 8); } }
static void ht_daily(void) { int day; if (!g_ht_on || !g_kc_on || !role_date(&day)) return;
    for (int i = g_ht_n - 1; i >= 0; i--) { ht_t* t = &g_ht[i]; if (t->owed > 0 && day - t->hday >= 14) { unsigned char* P = find_by_id(9, t->pid); int b = t->owed < 3 ? t->owed : 3; t->hday = day; t->owed -= (short)b; if (P && readable(P, 0x84) && rl_key(P) == t->key && *(unsigned char**)(P + 0x34) == club_by_index(t->cid)) ht_happy(P, b); } if (t->owed <= 0 && t->season < g_season_year) *t = g_ht[--g_ht_n]; }
    if (!g_ag_msg || g_day_seq - g_ht_last < 2 || g_ag_msgday == g_day_seq) return; for (int i = 0; i < 30; i++) { unsigned char *m = ev_human(i), *c = m ? *(unsigned char**)(m + 0x34) : 0; if (!c || !readable(c, 0x258) || !club_is_nhl(c) || !club_human(c) || !club_run_by_human(c, 0) || ((ev_hflag_fn)VA(0x6EF710))(m)) continue; ht_club(c); if (g_ag_msgday == g_day_seq) return; } }
/* ---- side file ---- */
#define HT_VER 0x31544C54   /* "TLT1" */
int tp_put(FILE* f); void tp_get(FILE* f, int day);   /* talkprice.inc */
static void ht_save(void) { int day; if (!g_ht_on || !role_date(&day)) return; FILE* f = sf_create("modern_talks"); if (!f) return; int h[4] = { HT_VER, day, g_day_seq - g_ht_last, 0 }; int ok = fwrite(h, sizeof h, 1, f) == 1; ok = ok && ss_put(f, g_ht_n, sizeof *g_ht, g_ht); ok = ok && ss_put(f, g_wc_saidn, sizeof *g_wc_said, g_wc_said);   /* waivercut.inc; at the end, an older file ends before it */ ok = ok && tp_put(f);   /* talkprice.inc, the same */ sf_commit(f, ok); }
static void ht_load(void) { tp_get(0, 0); g_wc_saidn = 0; g_ht_n = 0; g_ht_last = -1000; memset(g_ht_live, 0, sizeof g_ht_live); int day, h[4], n; if (!g_ht_on || !role_date(&day)) return; FILE* f = sf_open("modern_talks"); if (!f) return;
    if (fread(h, sizeof h, 1, f) == 1 && h[0] == HT_VER && h[1] <= day && (n = ss_get(f, HT_CAP, sizeof *g_ht, g_ht)) >= 0) { int w = 0; for (int i = 0; i < n; i++) { ht_t t = g_ht[i]; if (t.pid < 0 || t.state > HT_OUT || t.stage > 4 || t.owed < 0 || t.owed > 100 || t.iday > day || t.hday > day) continue; g_ht[w++] = t; } g_ht_n = w; { int k = ss_get(f, 64, sizeof *g_wc_said, g_wc_said); g_wc_saidn = k > 0 && k <= 64 ? k : 0; tp_get(f, day); } g_ht_last = g_day_seq - (h[2] > 0 ? h[2] : 0); } fclose(f); if (g_log) fprintf(g_log, "HUMTALK loaded %d\n", g_ht_n); }

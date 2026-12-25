/* ---- What a player wants from a manager who is a person (out/LOWBALL_MAP.md) ----
   Until v1.73 the answer to a person's offer was the better of two readings: the engine's own demand, which is far too low for some young stars, and the market price. A star the engine
   prices at 3M took 3M a year for as many years as the contract allows. Here the market price for the years on the table is the only one that counts, for what he asks and for what he answers.
   Only clubs of a person at his desk, only NHL contracts, only men worth 2% of the cap and more; entry-level deals keep their scale. Computer clubs and depth players never come here.
   [free_agency] human_floor=1 */
int kc_asked(void);   /* keepcore.inc: the engine's last demand, before the agent */
/* begin hf_math (plain arithmetic, tested by bench/lowball) */
#define HF_LEAST 2.0
/* how much of the way to his ceiling a deal of this length has to pay for: his agent knows that he gets better while it runs */
static double hf_grow(int age, int years) { static const double Y[8] = { 0, 0, 0, 0, 0.20, 0.32, 0.40, 0.45 }; double a = age <= 22 ? 1 : age == 23 ? 0.85 : age == 24 ? 0.65 : age == 25 ? 0.40 : 0; return years < 4 ? 0 : Y[years > 7 ? 7 : years] * a; }
/* percent of the cap a year. now = his value today, later = his value with the ability above (0 = the same), age = when the deal starts, ufa = he can choose his club then */
static double hf_price_math(double now, double later, int age, int ufa, int years) { if (years < 1) years = 1;
    if (ufa) return now * cm_term_pay(now, age < 27 ? 27 : age, 0, years);
    double p = now * cm_term_pay(now, age, 1, years); int free_ = years - (27 - age); if (years <= 3 && free_ > 0 && p < now * 0.97) p = now * 0.97;   /* a short deal that ends in free agency is no bridge */
    if (later * 1.04 > p && years >= 4) p = later * 1.04; if (years >= 4 && free_ > 0) p *= 1 + 0.015 * (free_ > 4 ? 4 : free_); return p; }
/* luck, agent and the market at his position together: at most 8% down, 10% up */
static double hf_own_math(double u, double eye, double ask, double scarce) { double m = (0.97 + 0.06 * u) * exp(eye > 0.08 ? 0.08 : eye < -0.08 ? -0.08 : eye) * ask * scarce; return m < 0.92 ? 0.92 : m > 1.10 ? 1.10 : m; }
/* what he lets go for a club he likes (p: fa_pref, +0.10 = he would take 10% less than elsewhere): 4% by habit, 15% at most */
static double hf_save_math(double p, double sore) { double d = 0.04 + (p > 0 ? 0.5 * p : 0) - sore; return d > 0.15 ? 0.15 : d < 0 ? 0 : d; }
/* the number the engine compares with 0.95. m = offer / price; what is short of it is made so low that his interest in the club cannot save it (the engine takes 0.85 from a club he likes) */
static double hf_ratio_math(double m, double p, double wait, double sore) { double neg = p < 0 ? (1 + p) * (wait > 1 ? wait : 1) : 1; if (neg > 1) neg = 1; double r = 0.9505 * m / (1 - hf_save_math(p, sore)) * neg; return r < 0.95 ? (r > 0.80 ? 0.80 : r) : r; }
/* end hf_math */
/* 0 = the market decides, 1 = entry-level by the engine's rule (0xB47F80, ret 8), 2 = a young man from another league who has never had an NHL contract: entry-level money for entry-level years */
static int hf_entry(unsigned char* P, unsigned char* club, int age) { typedef char (__fastcall *elc_fn)(void*, void*, void*, void*); if (((elc_fn)VA(0xB47F80))(0, 0, P, club)) return 1; if (age > 24) return 0; unsigned char *cur = *(unsigned char**)(P + 0x34), *t = *(unsigned char**)VA(0xFA2C20); if (cur && club_is_nhl(cur)) return 0;
    int n = 0, pid = *(int*)(P + 8), i = t && pid >= 0 && readable(t + pid * 0x34, 0x34) ? *(int*)(t + pid * 0x34 + 0xC) : -1; unsigned char** v = tbl_vec(6, &n); if (i >= 0 && v && i < n && v[i] && readable(v[i], 0x34) && club_is_nhl(v[i])) return 0; return 2; }
static int hf_entry_years(int age) { return age <= 21 ? 3 : age <= 23 ? 2 : 1; }
static double ht_factor(unsigned char* P, unsigned char* club); static double ht_sore(unsigned char* P, unsigned char* club);   /* honest.inc */
/* does this file speak for him? */
static int hf_who(unsigned char* P, unsigned char* club) { return g_hf_on && g_cm_on && g_fm_ask && P && club && readable(P, 0x84) && P[0x77] == 0xB && readable(club, 0x258) && club_is_nhl(club) && club_run_by_human(club, *(unsigned char**)(P + 0x34) == club ? 0 : 1) && *(void**)(P + 0x24) && readable(*(void**)(P + 0x24), 0x60); }
/* his price a year in percent of the cap for a deal of so many years that starts in season S; 0 = not our business. ext = he is under contract until then */
static double hf_price(unsigned char* P, unsigned char* club, int years, int S, int ext) { if (!hf_who(P, club)) return 0; if (years < 1) years = 1; int age = person_age(P), a = age + (ext ? 1 : 0), e = hf_entry(P, club, age); if (e == 1 || (e == 2 && years <= hf_entry_years(age))) return 0;
    unsigned char *pd = *(unsigned char**)(P + 0x24), *rc = 0; int own = *(unsigned char**)(P + 0x34) == club, pid = *(int*)(P + 8), g = ro_group(pd), ufa, d = cm_days(), cap, flo, mn, elc; if (g < 0 || g > 2) g = 2; fin_schedule(S < 2026 ? 2026 : S, &cap, &flo, &mn, &elc);
    if (own) ufa = of_ufa(P, club) || a >= 28; else { rc = rights_club(P, *(unsigned char**)VA(0xF7FA1C)); ufa = !rc || a >= 28; }
    double now = cm_value_share(P), k = ufa ? 0 : hf_grow(a, years), gap = *(short*)(pd + 14) - *(short*)(pd + 0xC), later = 0; if (k > 0 && gap > 0) { double x = cm_ability(pd) + k * (gap > 50 ? 50 : gap); later = cm_finish(cm_raw(g, x, 0, a, 1), 100.0 * mn / cap); }
    double p = hf_price_math(now, later, a, ufa, years); if (p < HF_LEAST) return 0;
    if (!own && ufa && d >= 0 && d < 300) p *= cm_late(now, d);
    p *= hf_own_math(cm_u(pid, lk(), 733), 0.10 * eye_err(pid, lk(), 211), ag_ask(P, club), own || !ufa ? 1 : cm_scarce(P, d)) * ht_factor(P, club); double lo = 100.0 * mn / cap; if (p > 19) p = 19; return p < lo ? lo : p; }
static int hf_years(unsigned char* P, unsigned char* club, unsigned char* c, int* S) { int i0 = office_new_from(P, club, c); *S = g_season_year + (i0 > 1); int y = *(unsigned short*)(c + 0xD7) - *S; return y < 1 ? 1 : y > 8 ? 8 : y; }
static double hf_dollars(unsigned char* P, unsigned char* club, int years, int S, int ext) { double p = hf_price(P, club, years, S, ext); int cap, flo, mn, elc; if (p <= 0) return 0; fin_schedule(S < 2026 ? 2026 : S, &cap, &flo, &mn, &elc); return p / 100.0 * cap; }
/* the offer against that price, a signing bonus spread over the years; 0 = no opinion */
static double hf_ratio(unsigned char* P, unsigned char* rec, unsigned char* club) { if (!g_hf_on || !P || !rec || !club || !readable(rec, 0xFC)) return 0; int k = rec[0xDA] & 0x3F, S; if ((k != 2 && k != 0) || !hf_who(P, club)) return 0; int y = hf_years(P, club, rec, &S); double w = hf_dollars(P, club, y, S, S > g_season_year); if (w <= 0) return 0;
    int b = *(int*)(rec + 8); double a = office_offer_aav(P, club, rec) + (b > 0 && b < 200000000 ? (double)b / y : 0); return a > 0 ? a / w : 0; }
/* the one-year offer at his old pay that keeps a restricted player's rights: a formality, nobody is offended by it */
static int hf_formal(unsigned char* P, unsigned char* rec, unsigned char* club) { int S; unsigned char* o = main_contract(P); if (*(unsigned char**)(P + 0x34) != club || !o || o == rec || !readable(o, 0xFC) || hf_years(P, club, rec, &S) != 1 || S == g_season_year || of_ufa(P, club)) return 0; return office_offer_aav(P, club, rec) >= 0.98 * 52.0 * *(int*)(o + 0x10); }
/* fa_prefA: what the engine's ratio has to become, or -1 = as before. An offer the engine calls worthless (a clause he needs is missing, the deal is over) stays that */
static double hf_answer(unsigned char* P, unsigned char* rec, double ratio, double p) { unsigned char* club = rec && readable(rec, 0xFC) ? club_by_index(*(int*)(rec + 4)) : 0; if (!club || !(ratio > 0.0001)) return -1; double m = hf_ratio(P, rec, club); if (m <= 0) return -1;
    if (ratio <= 0.15 || kc_asked() >= (g_season_year >= 2031 ? 100000000 : 30000000)) { static int nn; if (g_log && nn++ < 300) fprintf(g_log, "HUMOFFER pid=%d club=%d age=%d ratio=%.2f engine=%.2f asked=%.1fM: he names no price or the offer is worth nothing to him -> no\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), m, ratio, kc_asked() / 1e6); return ratio < 0.5 ? ratio : 0.5; }
    int S, y = hf_years(P, club, rec, &S), d = cm_days(); double wait = 1; if (d >= 3 && d <= 100 && !*(unsigned char**)(P + 0x34) && fm_best(P, rec)) wait = 1 + 0.06 * (1 - 0.35 * ag_c(P, AG_PAT)) * (d > 9 ? 8 : d - 1);
    double r = hf_ratio_math(m, p, wait, ht_sore(P, club)); static int nl; if (g_log && nl++ < 2000) { double a = office_offer_aav(P, club, rec); fprintf(g_log, "HUMOFFER pid=%d club=%d age=%d years=%d offered=%.2fM market=%.2fM ratio=%.2f engine=%.2f likes=%.2f -> %.2f %s\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), y, a / 1e6, a / m / 1e6, m, ratio, p, r, r >= 0.95 ? "yes" : "no"); } return r; }
/* agents.inc: the factor on the engine's demand c, whose yearly money is a; 0 = as before */
static double hf_demand(unsigned char* P, unsigned char* club, unsigned char* c, double a) { if (a <= 0 || !hf_who(P, club)) return 0; int S, y = hf_years(P, club, c, &S); double w = hf_dollars(P, club, y, S, S > g_season_year); if (w <= 0) return 0;
    static int nl; if (g_log && nl++ < 600) fprintf(g_log, "HUMASK pid=%d club=%d age=%d years=%d engine=%.2fM market=%.2fM\n", *(int*)(P + 8), *(int*)(club + 8), person_age(P), y, a / 1e6, w / 1e6); return w / a; }

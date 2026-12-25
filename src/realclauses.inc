/* Real clauses and the waiver decision (out/REALCLAUSES_MAP.md).
   1) ehm_modern_clauses.csv holds the real no-move / no-trade clause of every NHL contract of 2026-27, season by season. A row counts only while the man is on that
      contract (birth year, end year, cap hit). It is written into the contract at every load and every July 1, so older careers with an invented clause are put right
      and the step-downs follow the real years. "0" = known to have none: he never gets one. An extension signed in the season does not end the old protection early.
   2) A man asked to waive looks at his own club and the other one as they stand today (points so far, roster strength, last season), his age and ambition, how settled he
      is, his role, his family. A settled player on a winner says no; an old club or a home town alone is not enough.
   3) A no-move clause in force also stops the human's waivers and send-downs (the AI's were stopped in v0.99).
   [clauses] real=1 decide=1 nmc_human=1 */
static int g_rcl_on = 1, g_rcl_dec = 1;
#define RCL_MAX 1200
typedef struct { int pid; short born, end; float aav; char name[28]; unsigned char np, yr[5], k[5], n[5], keep[5], ap[5]; } rcl_t;   /* k 0 none 1 NTC 2 NMC 3 list; n = clubs blocked; keep = no waivers / minors; ap = teams on an approved list, for display (0: the list names the blocked ones) */
static rcl_t g_rcl[RCL_MAX]; static int g_rcl_n, g_rcl_gen = -1, g_rcl_season = -1, g_rcl_day = -1; static short g_rcl_h[4096];
static int rcl_find(int pid) { if (pid <= 0) return -1; for (unsigned h = ((unsigned)pid * 2654435761u) >> 20, t = 0; t < 4096; t++, h = (h + 1) & 4095) { int i = g_rcl_h[h] - 1; if (i < 0) return -1; if (g_rcl[i].pid == pid) return i; } return -1; }
static void rcl_index(void) { memset(g_rcl_h, 0, sizeof g_rcl_h); for (int i = 0; i < g_rcl_n; i++) if (g_rcl[i].pid > 0) { unsigned h = ((unsigned)g_rcl[i].pid * 2654435761u) >> 20; while (g_rcl_h[h]) h = (h + 1) & 4095; g_rcl_h[h] = (short)(i + 1); } }
static void rcl_read(void) { g_rcl_n = 0; char p[MAX_PATH + 40]; snprintf(p, sizeof p, "%s", g_ini); char* q = strrchr(p, '\\'); if (!q) q = strrchr(p, '/'); snprintf(q ? q + 1 : p, 32, "ehm_modern_clauses.csv"); FILE* f = fopen(p, "rb"); if (!f) { snprintf(p, sizeof p, "%sehm_modern_clauses.csv", g_dir); f = fopen(p, "rb"); }
    if (!f) { logf_("real clauses: no ehm_modern_clauses.csv, clauses are estimated"); return; } char l[400];
    while (g_rcl_n < RCL_MAX && fgets(l, sizeof l, f)) { if (l[0] == '#') continue; rcl_t r; memset(&r, 0, sizeof r); int b, e; float a; char nm[64], ph[120]; if (sscanf(l, "%d,%d,%d,%f,%63[^,],%119[^,\r\n]", &r.pid, &b, &e, &a, nm, ph) != 6 || b < 1960 || b > 2015 || e < 2027 || e > 2045) continue;
        r.born = (short)b; r.end = (short)e; r.aav = a; snprintf(r.name, sizeof r.name, "%s", nm); int bad = 0;
        for (char* s = ph; *s && strcmp(ph, "0") && r.np < 5; ) { int y = 0, n = 0, used = 0; char k = 0; if (sscanf(s, "%d:%c%n", &y, &k, &used) != 2 || y < 26 || y > 45) { bad = 1; break; } s += used; while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0'; int i = r.np++;
            r.yr[i] = (unsigned char)y; r.k[i] = k == 'N' ? 2 : k == 'T' ? 1 : k == 'M' || k == 'A' ? 3 : 0; if (r.k[i] == 3) { if (n < 1 || n > 30) { bad = 1; break; } r.n[i] = (unsigned char)(k == 'A' ? 31 - n : n); r.ap[i] = (unsigned char)(k == 'A' ? n : 0); } r.keep[i] = k == 'N'; if (*s == '+') { r.keep[i] = 1; s++; } while (*s == ' ') s++; }
        if (!bad) g_rcl[g_rcl_n++] = r; }
    fclose(f); rcl_index(); }
static int rcl_ph(const rcl_t* r, int season) { int j = -1; for (int i = 0; i < r->np; i++) if (2000 + r->yr[i] <= season) j = i; return j; }
/* is this contract the real one? */
static int rcl_orig(const rcl_t* r, unsigned char* c) { if (*(unsigned short*)(c + 0xD7) != r->end) return 0; int w = *(int*)(c + 0x3C); if (w <= 0 || r->aav <= 0) return 1; double a = w * 52 / 1e6; return fabs(a - r->aav) <= 0.05 + 0.12 * r->aav; }
/* he extended during the season: the old deal, and its clause, runs until its own end */
static int rcl_ext(const rcl_t* r, unsigned char* c) { if (*(unsigned short*)(c + 0xD7) <= r->end || g_season_year + 1 > r->end) return 0; int d = *(unsigned short*)(c + 0xD0), y = *(unsigned short*)(c + 0xD2); if (y < 2026 || y > 2045 || (d >= 181 && d < 273)) return c[0xCB] == 1 && c[0xF1] >= 20 && c[0xF1] <= 80 && 2000 + c[0xF1] > g_season_year; return (d >= 181 ? y : y - 1) + 1 <= r->end; }
int le_clause(unsigned char* P);      /* live_edit.inc: his clause was set by hand, the real one no longer counts */
static rcl_t* rcl_row(unsigned char* P) { if (!g_rcl_on || !g_rcl_n || le_clause(P)) return 0; int i = rcl_find(*(int*)(P + 8)); return i >= 0 && *(unsigned short*)(P + 0x52) == g_rcl[i].born ? &g_rcl[i] : 0; }
static int rcl_known(unsigned char* P) { if (le_clause(P)) return 1; rcl_t* r = rcl_row(P); unsigned char* c = r ? main_contract(P) : 0; return c && rcl_orig(r, c); }
/* the clause in force today: 0 none, 1 NTC, 2 NMC, 3 list of n clubs. keep: no waivers or minors without his consent. */
static int clause_now(unsigned char* P, unsigned char* c, int* n, int* keep) { int nn = 0, kp = 0, k = 0; rcl_t* r = rcl_row(P);
    if (r && (rcl_orig(r, c) || rcl_ext(r, c))) { int j = rcl_ph(r, g_season_year); if (j >= 0) { k = r->k[j]; nn = r->n[j]; kp = r->keep[j]; } }
    else if (c[0xCB] == 1) { k = clause_kind(P, c); nn = c[0xE9]; if (c[0xF1] ? g_season_year > 1900 && g_season_year < 2000 + c[0xF1] : person_age(P) < 27) k = 0;   /* not in force before its first season / before UFA age */
        else if (k <= 2 && c[0xF2] && g_season_year >= 2000 + c[0xF2]) { k = 3; nn = c[0xF3] ? c[0xF3] : 10; } if (k == 3 && !nn) nn = 10; kp = k == 2; }
    if (n) *n = nn; if (keep) *keep = kp; return k; }
/* the clause in the season that begins in `season`, for screens: clause_now for any year of this contract. *n: teams on the list; *ap: 1 = the teams he accepts, 0 = the teams he blocks */
static int clause_in(unsigned char* P, unsigned char* c, int season, int* n, int* ap) { *n = *ap = 0; rcl_t* r = rcl_row(P);
    if (r) { int o = rcl_orig(r, c); if (o || (season < r->end && rcl_ext(r, c))) { int j = rcl_ph(r, season); if (j < 0) return 0; *ap = r->ap[j] != 0; *n = r->ap[j] ? r->ap[j] : r->n[j]; return r->k[j]; } }
    if (c[0xCB] != 1) return 0; int k = clause_kind(P, c), born = *(unsigned short*)(P + 0x52); if (c[0xF1] ? season < 2000 + c[0xF1] : season - born < 27) return 0;
    if (c[0xF2] && season >= 2000 + c[0xF2]) { if (c[0xF3] == 31) return 0; if (k <= 2) { *n = c[0xF3] ? c[0xF3] : 10; return 3; } }   /* 31: carried over from the old deal, which has ended */
    if (k == 3) *n = c[0xE9] ? c[0xE9] : 10; return k; }
static void rcl_put(unsigned char* c, int cb, int k, int n, int st, int sd, int sn) { c[0xCB] = (unsigned char)cb; c[0xE1] = (unsigned char)k; c[0xE9] = (unsigned char)n; c[0xF1] = (unsigned char)st; c[0xF2] = (unsigned char)sd; c[0xF3] = (unsigned char)sn; }
/* write the real clause into the contract, in the form the rest of the mod reads. 1 = something changed */
static int rcl_write(rcl_t* r, unsigned char* c) { unsigned char o[6] = { c[0xCB], c[0xE1], c[0xE9], c[0xF1], c[0xF2], c[0xF3] }; int j = rcl_ph(r, g_season_year);
    if (rcl_orig(r, c)) { if (j < 0 || !r->k[j]) { int f = j + 1; while (f < r->np && !r->k[f]) f++; j = f < r->np && 2000 + r->yr[f] < r->end ? f : -1; }
        if (j < 0) rcl_put(c, 0, 0, 0, 0, 0, 0); else { int x = j + 1 < r->np && 2000 + r->yr[j + 1] < r->end && r->k[j + 1] == 3 && r->k[j] != 3; rcl_put(c, 1, r->k[j], r->n[j], r->yr[j], x ? r->yr[j + 1] : 0, x ? r->n[j + 1] : 0); } }
    else if (rcl_ext(r, c)) { if (c[0xCB] != 1 && j >= 0 && r->k[j]) rcl_put(c, 1, r->k[j], r->n[j], r->yr[j], r->end - 2000, 31); }   /* the new deal has none: carried by hand until the old one ends (step-down 31 marks it) */
    else if (c[0xCB] == 1 && c[0xF3] == 31 && c[0xF2] == r->end - 2000 && g_season_year >= r->end) rcl_put(c, 0, 0, 0, 0, 0, 0);
    return o[0] != c[0xCB] || (c[0xCB] && (o[1] != c[0xE1] || o[2] != c[0xE9])); }
static int rcl_nhl(unsigned char* P) { unsigned char* k = *(unsigned char**)(P + 0x34); return k && readable(k, 0x258) && club_is_nhl(k); }
/* the number of a man is only his place in ONE version of the database. After an update of the database it belongs to somebody else: a row whose number does not lead to this birth year and this contract is looked up by name and birth year; not found = as it was */
static void rcl_names(void) { static unsigned char need[RCL_MAX]; int left = 0, moved = 0; for (int i = 0; i < g_rcl_n; i++) { rcl_t* r = &g_rcl[i]; unsigned char* P = r->pid > 0 ? find_by_id(9, r->pid) : 0, *c; need[i] = !(P && readable(P, 0x80) && P[0x77] == 0xB && *(unsigned short*)(P + 0x52) == r->born && (c = main_contract(P)) && readable(c, 0xFC) && rcl_orig(r, c)); left += need[i]; } if (!left) return;
    int m = nhl_clubs(); for (int i = 0; i < m; i++) for (int k = 0; k < 75 && readable(g_nhl[i], 0xAC + 75 * 4); k++) { unsigned char* P = *(unsigned char**)(g_nhl[i] + 0xAC + 4 * k); if (!P || !readable(P, 0x80) || P[0x77] != 0xB) continue; char nm[48]; int got = 0;
        for (int j = 0; j < g_rcl_n; j++) if (need[j] && g_rcl[j].born == *(unsigned short*)(P + 0x52)) { if (!got) { got = 1; name_ascii(P, nm, sizeof nm); } if (!strncmp(nm, g_rcl[j].name, sizeof g_rcl[j].name - 1)) { if (g_rcl[j].pid != *(int*)(P + 8)) moved++; g_rcl[j].pid = *(int*)(P + 8); need[j] = 0; left--; } } }
    for (int j = 0; j < g_rcl_n; j++) if (need[j] && g_rcl[j].pid > 0) for (int i = 0; i < g_rcl_n; i++) if (i != j && !need[i] && g_rcl[i].pid == g_rcl[j].pid) { g_rcl[j].pid = 0; break; }   /* the number belongs to the man of another row */
    rcl_index(); logf_("real clauses: %d men found by name, %d not on this contract or not in this database%s", moved, left, moved > 200 ? " (the database is another version than the one the list was made with)" : ""); }
void rcl_tick(void) { if (!g_rcl_on || nhl_clubs() < 20) return; int first = g_rcl_gen != g_fz_gen; if (!first && g_rcl_season == g_season_year && g_day_seq - g_rcl_day < 7) return; if (first) { rcl_read(); rcl_names(); g_rcl_gen = g_fz_gen; } int nw = g_rcl_season != g_season_year; g_rcl_season = g_season_year; g_rcl_day = g_day_seq; int seen = 0, ch = 0;
    for (int i = 0; i < g_rcl_n; i++) { rcl_t* r = &g_rcl[i]; unsigned char* P = r->pid > 0 ? find_by_id(9, r->pid) : 0, *c; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || *(unsigned short*)(P + 0x52) != r->born || !rcl_nhl(P) || !(c = main_contract(P)) || !readable(c, 0xFC) || le_clause(P)) continue; if (rcl_orig(r, c)) seen++; if (rcl_write(r, c)) { ch++; if (g_log && ch < 400) fprintf(g_log, "REALCLAUSE pid=%d %s season=%d kind=%d list=%d\n", r->pid, r->name, g_season_year, c[0xCB] ? c[0xE1] : 0, c[0xE9]); } }
    if (first || nw) logf_("real clauses: %d contracts known, %d still running, %d clauses set or put right", g_rcl_n, seen, ch); }

/* ---- how close a club is to a Cup today, -1 .. +1. Before the season its roster and last season (club_plan); the points take over as games are played ---- */
static int st_standing(unsigned char* club, int* gp, int* pts, int* games);
static double rcl_mix(double w, int gp, int pts, int games) { if (gp <= 0 || games <= 0) return w; double g = (double)gp / games, live = ((double)pts / (2.0 * gp) - 0.56) / 0.10; if (live > 1) live = 1; if (live < -1) live = -1; double s = g / (g + 0.25); if (s > 0.75) s = 0.75; return w * (1 - s) + live * s; }
static double rcl_cup(unsigned char* club, int* gp) { static struct { unsigned char* c; int day, gp; double v; } M[64]; unsigned h = ((unsigned)(uintptr_t)club * 2654435761u) >> 26; if (M[h].c != club || M[h].day != g_day_seq) { plan_t* p = club_plan(club); int g = 0, pt = 0, G = 0; if (!st_standing(club, &g, &pt, &G)) g = 0; M[h].c = club; M[h].day = g_day_seq; M[h].gp = g; M[h].v = rcl_mix(p ? p->window : 0, g, pt, G); } if (gp) *gp = M[h].gp; return M[h].v; }
/* ---- plain arithmetic of the answer (bench/realclauses) ---- */
typedef struct { double own, dest, km, aff_noise, self, share; int kind, age, loy, amb, happy, tenure, fresh, role, sell, listed, fav, bad, family, gp, onlist; double kin; } rcl_q; double pc_kin(unsigned char* P, unsigned char* club);   /* fachoice.inc */
static double rcl_score(const rcl_q* q, const char** why) { double hun = (q->age >= 32 ? 1.2 : q->age >= 29 ? 1.0 : 0.6) * (1 + (q->amb - 10) * 0.03), s;
    /* what holds him: he chose this place and negotiated the right to stay */
    double B = 3.1 + (q->loy - 10) * 0.07 + (q->tenure > 15 ? 15 : q->tenure) * 0.08 + (q->own > 0 ? 1.6 * q->own : 0) + (q->kind == 2 ? 0.2 : 0) + (q->fresh ? 0.8 : 0) + (q->happy > 40 ? 0.3 : 0) + (q->gp < 25 ? 0.6 : 0) + 0.7 * q->self - (q->onlist ? 0.4 : 0);
    double cup = q->dest > 0.10 ? hun * ((q->own < 0 ? -1.4 * q->own : 0) + (q->dest - q->own > 0.2 ? 1.3 * (q->dest - q->own - 0.2) : 0)) : 0;
    double role = (q->happy < 0 ? -q->happy / 30.0 : 0) + (q->role >= 5 && q->share >= 0.04 ? 0.8 : 0), ask = (q->sell ? 0.7 : 0) + (q->listed ? 0.5 : 0), home = (q->km >= 0 && q->km < 300 ? (q->family ? 1.8 : 0.5) : 0) + 14 * q->kin;
    s = cup + role + ask + home + (q->fav ? 0.4 : 0) - (q->bad ? 3 : 0) - (q->dest < q->own ? 1.5 * (q->own - q->dest) : 0) + 0.5 * q->aff_noise - B;
    if (why) *why = s > 0 ? (cup >= role && cup >= home && cup >= ask ? "he wants a chance at the Cup" : home >= role && home >= ask ? "he wants to be close to his family" : role >= ask ? "he wants a bigger role" : "he knows the club wants to move on")
        : q->bad ? "he does not want to play there" : q->own > 0.25 && q->dest < q->own ? "he wants to win here, and he does not see a better team there" : q->dest <= 0.10 ? "he does not see that team winning soon" : q->fresh ? "he signed here to stay" : q->tenure >= 6 || q->loy >= 15 ? "this club is his home" : "he and his family are settled here";
    return s; }
static int rcl_decide(unsigned char* P, unsigned char* dest, unsigned char* c, int kind, int onlist, const char** why, double* sc) { unsigned char* own = *(unsigned char**)(P + 0x34); typedef char (__fastcall *pref_fn)(void*, void*); typedef char (__fastcall *mode_fn)(void*, void*, void*); rcl_q q; memset(&q, 0, sizeof q); int pid = *(int*)(P + 8), cid = *(int*)(dest + 8);
    q.kind = kind; q.onlist = onlist; q.own = own && readable(own, 0x258) ? rcl_cup(own, &q.gp) : 0; q.dest = rcl_cup(dest, 0); q.age = person_age(P); q.loy = P[0x7B]; q.amb = P[0x79]; q.happy = (signed char)c[0xF0];
    q.km = readable(dest, 0x30) ? city_km(*(unsigned char**)(P + 0x44), *(unsigned char**)(dest + 0x2C)) : -1; q.fav = ((pref_fn)VA(0x9F1BC0))(P, dest) != 0; q.bad = ((pref_fn)VA(0x9F1B90))(P, dest) != 0;
    int jy = *(unsigned short*)(P + 0x61); q.tenure = jy > 1980 && jy <= g_season_year ? g_season_year - jy : 0; int sd = *(unsigned short*)(c + 0xD0), sy = *(unsigned short*)(c + 0xD2), dn = *(unsigned short*)(VA(0xFDA046) + 2) * 365 + *(unsigned short*)VA(0xFDA046); q.fresh = sy > 1980 && dn - (sy * 365 + sd) >= 0 && dn - (sy * 365 + sd) < 300;
    int cap, flo, mn, elc; fin_schedule(g_season_year < 2026 ? 2026 : g_season_year, &cap, &flo, &mn, &elc); q.share = cap > 0 ? avg_wage(c) * 52.0 / cap : 0; q.role = c[0xFB]; q.listed = (c[0xF9] & 0x11) != 0;
    unsigned char* tm = *(unsigned char**)VA(0xFA25A4); void* sm = tm && readable(tm, 0x984) ? *(void**)(tm + 0x980) : 0; if (sm && readable(sm, 0x74) && own) { int m = ((mode_fn)VA(0x78BBB0))(sm, 0, own); q.sell = m == 2 || m == 3; }
    q.self = (hash3(pid, 911, 0) & 1023) / 511.5 - 1; q.aff_noise = (hash3(pid, cid, g_season_year) & 1023) / 511.5 - 1; q.family = hash3(pid, 733, g_season_year) % 100 < 8;   /* this year something at home matters */
    q.kin = pc_kin(P, dest) - (own ? pc_kin(P, own) : 0);   /* a brother there, or here */
    double s = rcl_score(&q, why); if (sc) *sc = s; return s > 0; }
/* the answer, remembered for the day. from = where the engine asked; the human is told once why his man, or the man he wants, said no */
extern int g_rcl_quiet;   /* deadline.inc looks through a whole league */
static int rcl_waive(unsigned char* P, unsigned char* dest, unsigned char* c, void* from) { static struct { int pid, cid, day, r; const char* why; char told; } M[256]; int pid = *(int*)(P + 8), cid = *(int*)(dest + 8); unsigned h = hash3(pid, cid, 5) & 255; unsigned char* own = *(unsigned char**)(P + 0x34);
    if (M[h].pid != pid || M[h].cid != cid || M[h].day != g_day_seq) { int n = 0, k = clause_now(P, c, &n, 0), r; const char* why = "no clause in force"; double sc = 0; g_cl_asked++;
        if (!k) r = 1; else if (k == 3 && !ntc_blocked(P, dest, n, 0)) { r = 1; why = "not on his list"; }
        else if ((c[0xF9] & 0x08) || (signed char)c[0xF0] <= -40) { int above = 0; double ad = club_affinity(P, dest) + 1.5 * rcl_cup(dest, 0); nhl_clubs(); for (int i = 0; i < g_nhl_n; i++) { unsigned char* q = g_nhl[i]; if (q && q != dest && q != own && readable(q, 0x258) && club_affinity(P, q) + 1.5 * rcl_cup(q, 0) > ad) above++; } r = above < 5; why = r ? "he wants out and this club is on his list" : "he wants out, but not to that club"; }
        else r = rcl_decide(P, dest, c, k, k == 3, &why, &sc);
        if (r) g_cl_waived++; M[h].pid = pid; M[h].cid = cid; M[h].day = g_day_seq; M[h].r = r; M[h].why = why; M[h].told = 0;
        if (g_log && !g_rcl_quiet) fprintf(g_log, "NTCW pid=%d dest=%d kind=%d n=%d own=%.2f there=%.2f happy=%d loy=%d s=%.2f -> %d (%s)\n", pid, cid, k, n, own ? rcl_cup(own, 0) : 0, rcl_cup(dest, 0), (signed char)c[0xF0], P[0x7B], sc, r, why); }
    if (!M[h].r && !M[h].told && from == (void*)VA(0x7AB36A) && own && (club_human(own) || club_human(dest))) { M[h].told = 1; char nm[48], cn[48], b[300]; name_ascii(P, nm, sizeof nm); club_short(dest, cn, sizeof cn); snprintf(b, sizeof b, "%s will not waive his clause to join %s: %s.", nm, cn, M[h].why); send_insider(ag_who(P), b); }
    return M[h].r; }

/* ---- the human's waivers (0x5BCC87, 0x633799) and send-downs (0x671E17, 0x671E39): he has to agree. Only by trade, or a buyout ---- */
static int rcl_human_stop(unsigned char* P) { unsigned char* c; int kp = 0; if (!P || !readable(P, 0x80) || P[0x77] != 0xB || !rcl_nhl(P) || !(c = main_contract(P))) return 0; clause_now(P, c, 0, &kp); if (!kp || (signed char)c[0xF0] <= -60) return 0;   /* so unhappy that he agrees to anything */
    char nm[48], b[240]; name_ascii(P, nm, sizeof nm); snprintf(b, sizeof b, "%s has a no-movement clause and does not agree to waivers or the minors. He can be traded with his consent, or bought out.", nm); send_insider(ag_who(P), b); if (g_log) fprintf(g_log, "NMCHUMAN pid=%d stopped\n", *(int*)(P + 8)); return 1; }
__attribute__((force_align_arg_pointer)) static char __stdcall rcl_waivers(unsigned char* P, int a, int b) { typedef char (__stdcall *wv_fn)(void*, int, int); return rcl_human_stop(P) ? 0 : ((wv_fn)VA(0x6CB500))(P, a, b); }
__attribute__((force_align_arg_pointer)) static char __stdcall rcl_minors(unsigned char* P, void* parent, void* aff, char* out) { typedef char (__stdcall *sd_t)(void*, void*, void*, char*); return rcl_human_stop(P) ? 1 : ((sd_t)VA(0x6B56E0))(P, parent, aff, out); }
static void realclauses_install(void) { if (!g_ini[0]) return; g_rcl_on = GetPrivateProfileIntA("clauses", "real", 1, g_ini); g_rcl_dec = GetPrivateProfileIntA("clauses", "decide", 1, g_ini); if (!g_cl_on) g_rcl_on = g_rcl_dec = 0;
    if (g_cl_on && GetPrivateProfileIntA("clauses", "nmc_human", 1, g_ini)) { unsigned char* b = (unsigned char*)g_exe_base; patch_call(b, 0x1BCC87, 0x2CB500, (void*)rcl_waivers, "no-move clause: human waivers (0x5BCC87)"); patch_call(b, 0x233799, 0x2CB500, (void*)rcl_waivers, "no-move clause: human waivers (0x633799)"); patch_call(b, 0x271E17, 0x2B56E0, (void*)rcl_minors, "no-move clause: human send-down (0x671E17)"); patch_call(b, 0x271E39, 0x2B56E0, (void*)rcl_minors, "no-move clause: human send-down (0x671E39)"); }
    logf_("real clauses %d, waiver decision %d", g_rcl_on, g_rcl_dec); }

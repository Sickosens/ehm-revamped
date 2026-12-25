/* ---- the Hall of Fame committee: careers in numbers, eighteen members, ballots. No engine access, no random generator: everything follows from the save's number, the year and the man.
   Rules: hhof.com/induction/electionprocedures.html (at most four men as players and one builder a year, 75% of the votes, a voter may name as many as there are places, run-off ballots
   in which the elected and the weakest fall out). Weights: fitted to 143 retired skaters and 39 goalies, in the Hall and not (out/HOF_MAP.md part 4). ---- */
#define HOF_VOTERS 18
#define HOF_NEED 14      /* 75% of 18 */
#define HOF_MEN 4
#define HOF_NOM 24
#define HOF_ROUNDS 8      /* run-off ballots of one election; with 12 every class would be full */
typedef struct { int pid, born, uid; char name[36]; unsigned char pos /* 0 forward, 1 defenceman, 2 goalie, 3 builder */, cups, as1, as2; unsigned short gp, g, a, w, so, caps, pgp, ppts; short y0, y1 /* years in which the first and the last NHL season began */, last /* last season with a game anywhere */, elig /* first year he may be elected */, year /* elected, 0 = not */; unsigned char votes, bestv, tries, capt; float p, ga /* points and goals at 3.05 goals a team and game */, pk /* points a game in his best seven seasons, same scale */, sv /* save percentage over the league's */, aw /* awards */; } hofc_t;
static unsigned hof_h(unsigned a, unsigned b, unsigned c) { unsigned h = 2166136261u; h = (h ^ a) * 16777619u; h ^= h >> 13; h = (h ^ b) * 16777619u; h ^= h >> 15; h = (h ^ c) * 16777619u; h ^= h >> 13; h *= 0x5bd1e995u; return h ^ h >> 15; }
static double hof_n(unsigned a, unsigned b, unsigned c) { double s = 0; for (unsigned k = 0; k < 4; k++) s += (hof_h(a, b, c * 4 + k) >> 8) / 16777216.0; return (s - 2) * 1.732; }      /* about normal, mean 0, spread 1 */
/* the parts of a case; w[] = how much a voter makes of each: 0 numbers, 1 brilliance, 2 awards, 3 Cups, 4 long service */
static double hof_case(const hofc_t* c, const double* w) { double gp = c->gp ? c->gp : 1, aw = sqrt(c->aw + .8 * c->as1 + .3 * c->as2), z, lead = c->capt * .04; if (lead > .4) lead = .4;
    lead += c->caps > 60 ? .2 : c->caps / 300.0; if (c->pgp >= 40 && c->pos < 2) { double q = c->ppts / (double)c->pgp - c->p / gp; lead += q > .25 ? .25 : q < -.35 ? -.35 : q; }
    double ppg = c->p / gp, pk = c->pk > 0 ? c->pk / 1.15 : ppg; ppg = .6 * ppg + .4 * pk;
    if (c->pos == 0) z = w[0] * (2.9 * c->p / 1000 + 2.6 * c->ga / 500) + w[1] * 2.2 * ppg + w[2] * .68 * aw + w[3] * .27 * c->cups + w[4] * .3 * (gp / 1000 - 1) - 8.75;
    else if (c->pos == 1) z = w[0] * 1.5 * c->p / 1000 + w[1] * .8 * ppg + w[2] * 1.15 * aw + w[3] * .6 * c->cups + w[4] * 1.0 * gp / 1000 - 5.75;
    else { double sv = c->sv * 100; if (sv > 2) sv = 2; if (sv < -.5) sv = -.5; z = w[0] * (2.3 * c->w / 400.0 + .7 * c->so / 50.0) + w[1] * .75 * sv + w[2] * .85 * aw + w[3] * .75 * c->cups + w[4] * .4 * gp / 1000 - 7.9; }
    return z + lead; }
static double hof_mean(const hofc_t* c) { static const double one[5] = { 1, 1, 1, 1, 1 }; return hof_case(c, one); }
/* one member's view this year. Members serve several years: their taste changes every fifth. A case grows a little while a man waits; a year has its mood */
static double hof_view(const hofc_t* c, unsigned seed, int year, int v) { double w[5]; unsigned m = seed ^ (unsigned)(v * 7919 + (year + v) / 5 * 104729); for (unsigned k = 0; k < 5; k++) { w[k] = 1 + .10 * hof_n(m, 11, k); }
    int wait = year - c->elig; double up = wait > 0 ? .04 * (wait > 8 ? 8 : wait) : 0; unsigned id = (unsigned)c->born * 131 + (unsigned)c->uid;
    return hof_case(c, w) + up + .45 * hof_n(m, 23, id) + .40 * hof_n(seed ^ 77, (unsigned)year, id); }
/* a builder: a coach's or a manager's work. cw = wins as a head coach, gy = seasons as general manager, cc / gc = Cups in those jobs, aa = coach or manager of the year */
typedef struct { int pid, born, uid; char name[36]; unsigned short cw, cg; unsigned char cc, gc, gy, cy, aa, tries, votes, bestv; short year, last, seen; short club, gwin; } hofb_t;
static double hof_bmean(const hofb_t* b, int year) { double c = b->cw / 260.0 + b->cc * 1.15 + b->aa * .45, g = b->gy / 7.0 + b->gc * 1.35, age = year - b->born, z = (c > g ? c + .35 * g : g + .35 * c) - 5.6; if (age < 60) z -= (60 - age) * .16; else z += (age > 72 ? 12 : age - 60) * .05; return z; }
/* the ballots. x[i][v] = view of voter v on nominee i; bar = what a voter wants to see before he writes a name down. Fills el[] (indices, in the order of election), votes of every nominee on his last ballot */
static int hof_ballots(double (*x)[HOF_VOTERS], int n, int places, double bar, int* el, unsigned char* votes) { int ne = 0; unsigned char out[HOF_NOM] = { 0 }; memset(votes, 0, n);
    for (int round = 0; round < HOF_ROUNDS && ne < places; round++) { int left = 0, cnt[HOF_NOM] = { 0 }, room = places - ne; for (int i = 0; i < n; i++) left += !out[i]; if (!left) break;
        for (int v = 0; v < HOF_VOTERS; v++) { unsigned char did[HOF_NOM] = { 0 }; for (int k = 0; k < room; k++) { int b = -1; for (int i = 0; i < n; i++) if (!out[i] && !did[i] && x[i][v] >= bar && (b < 0 || x[i][v] > x[b][v])) b = i; if (b < 0) break; did[b] = 1; cnt[b]++; } }
        int got = 0; for (int i = 0; i < n; i++) if (!out[i]) votes[i] = (unsigned char)cnt[i];
        while (ne < places) { int b = -1; for (int i = 0; i < n; i++) if (!out[i] && cnt[i] >= HOF_NEED && (b < 0 || cnt[i] > cnt[b])) b = i; if (b < 0) break; el[ne++] = b; out[b] = 1; got++; }
        if (got) continue; int lo = 99, more = 0; for (int i = 0; i < n; i++) if (!out[i] && cnt[i] > 0 && cnt[i] < lo) lo = cnt[i]; for (int i = 0; i < n; i++) if (!out[i] && cnt[i] > lo) more++; if (!more) break; for (int i = 0; i < n; i++) if (!out[i] && cnt[i] <= lo) out[i] = 1; }
    return ne; }
/* nominations: every member puts up the best man on his list whom nobody has named yet. c[] = the eligible ones */
static int hof_nominate(double (*view)(void*, int, int), void* ctx, int n, double bar, int* nom) { int m = 0; for (int v = 0; v < HOF_VOTERS && m < HOF_NOM; v++) { int b = -1; double bx = 0; for (int i = 0; i < n; i++) { int had = 0; for (int k = 0; k < m; k++) had |= nom[k] == i; if (had) continue; double q = view(ctx, i, v); if (q >= bar && (b < 0 || q > bx)) { b = i; bx = q; } } if (b >= 0) nom[m++] = b; } return m; }
typedef struct { hofc_t** c; unsigned seed; int year; } hof_ctx;
static double hof_view_c(void* p, int i, int v) { hof_ctx* k = p; return hof_view(k->c[i], k->seed, k->year, v); }
#define HOF_BAR -.1
/* one June: c = everybody who may be elected (at most a few hundred). Marks the elected (year) and everybody's votes; returns how many, el = their places in c[], mis = the best who missed (-1 = nobody mis) */
static int hof_june(hofc_t** c, int n, unsigned seed, int year, int* el, int* mis) { static double x[HOF_NOM][HOF_VOTERS]; int nom[HOF_NOM], e[HOF_MEN]; unsigned char vt[HOF_NOM]; hof_ctx k = { c, seed, year }; *mis = -1; int m = hof_nominate(hof_view_c, &k, n, HOF_BAR - .5, nom);
    for (int i = 0; i < m; i++) { for (int v = 0; v < HOF_VOTERS; v++) x[i][v] = hof_view(c[nom[i]], seed, year, v); }
    int ne = hof_ballots(x, m, HOF_MEN, HOF_BAR, e, vt); for (int i = 0; i < m; i++) { hofc_t* q = c[nom[i]]; q->votes = vt[i]; if (vt[i]) q->tries++; if (vt[i] > q->bestv) q->bestv = vt[i]; } for (int i = 0; i < ne; i++) { el[i] = nom[e[i]]; c[el[i]]->year = (short)year; }
    for (int i = 0; i < m; i++) if (!c[nom[i]]->year && vt[i] >= 7 && (*mis < 0 || vt[i] > c[*mis]->votes)) *mis = nom[i]; return ne; }
#define HOF_BBAR .35
static int hof_june_b(hofb_t** b, int n, unsigned seed, int year, int* mis) { static double x[HOF_NOM][HOF_VOTERS]; int nom[HOF_NOM], m = 0, e[1]; unsigned char vt[HOF_NOM]; *mis = -1;
    for (;;) { int t = -1; double tz = 0; for (int i = 0; i < n; i++) { int had = 0; for (int k = 0; k < m; k++) had |= nom[k] == i; double z = hof_bmean(b[i], year); if (!had && z > -1.2 && (t < 0 || z > tz)) { t = i; tz = z; } } if (t < 0 || m == 12) break; nom[m++] = t; }
    for (int i = 0; i < m; i++) for (int v = 0; v < HOF_VOTERS; v++) { unsigned id = (unsigned)b[nom[i]]->born * 131 + (unsigned)b[nom[i]]->uid, q = seed ^ (unsigned)(v * 7919 + (year + v) / 5 * 104729); x[i][v] = hof_bmean(b[nom[i]], year) + .5 * hof_n(q, 41, id) + .5 * hof_n(seed ^ 78, (unsigned)year, id); }
    int ne = hof_ballots(x, m, 1, HOF_BBAR, e, vt); for (int i = 0; i < m; i++) { hofb_t* q = b[nom[i]]; q->votes = vt[i]; if (vt[i]) q->tries++; if (vt[i] > q->bestv) q->bestv = vt[i]; } for (int i = 0; i < m; i++) if (!(ne && i == e[0]) && vt[i] >= 7 && (*mis < 0 || vt[i] > b[*mis]->votes)) *mis = nom[i];
    if (!ne) return -1; b[nom[e[0]]]->year = (short)year; return nom[e[0]]; }

/* v1.00 coach lineups (LINEUP_AI_MAP.md H1). The engine dresses 2G/6D/12F and fills the lines greedily by one score that ignores shooting side, faceoffs,
   who complements whom and last night's lines. After it finishes (0xAED2CE, AI clubs only) the head coach's own arrangement of the same dressed players
   is worked out and written to the lineup record: a search over swaps that maximises, weighted by real ice time per line,
     - how good each player is in the coach's eyes (ability, this season's production, how far he trusts youth, his judging ability),
     - how he suits the job of that line (scoring / second scoring / checking / energy), shifted by the coach's own style,
     - natural position, faceoffs for centres, shooting side (wingers and D pairs),
     - a line that fits together: a playmaker, a finisher and someone who wins pucks; one mover and one defender per pair,
     - lines that stay together (a stubborn coach changes them less).
   Then PP, PK and 4-on-4 units. Only players the engine already dressed, only slots it already filled. [coach] smart_lines=1 */
static int g_ln_on = 1; static unsigned char* g_ln_back;
typedef struct { int idx, pid, hand, age, dman; int pos[5]; double q, off, shoot, play, net, def, grit, fo, spd, qb, pk, cm, tired; int down, up; } lp_t;   /* cm, down, up: coachmind.inc */
#define LN_HIST 4096
static struct { int club; int f[4][3], d[3][2]; } g_ln_hist[LN_HIST];
static unsigned g_ln_n, g_ln_pairs[2], g_ln_pairs_lr[2], g_ln_oop[2], g_ln_keep, g_ln_keep_n; static double g_ln_fo[2]; static unsigned g_ln_fon;
static double at_(unsigned char* pd, int off) { return pd[off] > 100 ? 100 : pd[off]; }
double camp_ln(unsigned char*, unsigned char*);
static void ln_player(unsigned char* P, int idx, unsigned char* hc, lp_t* o) {
    unsigned char* pd = *(unsigned char**)(P + 0x24); memset(o, 0, sizeof *o); o->idx = idx; o->pid = *(int*)(P + 8); o->hand = pd[0x1E] == 1 ? 0 : 1; o->age = person_age(P);
    for (int i = 0; i < 5; i++) o->pos[i] = pd[0x20 + i];       /* LD RD LW C RW */
    int bd = o->pos[0] > o->pos[1] ? o->pos[0] : o->pos[1], bf = o->pos[2] > o->pos[3] ? o->pos[2] : o->pos[3]; if (o->pos[4] > bf) bf = o->pos[4]; o->dman = bd > bf;
    double cre = at_(pd, 0x4E), pas = at_(pd, 0x41), wr = at_(pd, 0x50), sl = at_(pd, 0x48), sh = at_(pd, 0x4A), otp = at_(pd, 0x3D), sp = at_(pd, 0x40), chk = at_(pd, 0x2F), psn = at_(pd, 0x44), poke = at_(pd, 0x43),
           ant = at_(pd, 0x2B), hit = at_(pd, 0x39), wrk = at_(pd, 0x4F), str = at_(pd, 0x4B), agg = at_(pd, 0x29), brv = at_(pd, 0x2E), bal = at_(pd, 0x2C), dfl = at_(pd, 0x32), sta = at_(pd, 0x49), acc = at_(pd, 0x27);
    o->shoot = wr * 0.5 + sl * 0.2 + otp * 0.3; o->play = pas * 0.4 + cre * 0.4 + sh * 0.2; o->off = (o->shoot + o->play) * 0.42 + sp * 0.16; o->net = str * 0.35 + dfl * 0.25 + brv * 0.2 + bal * 0.2;
    o->def = chk * 0.3 + psn * 0.3 + poke * 0.2 + ant * 0.2; o->grit = hit * 0.35 + wrk * 0.3 + str * 0.2 + agg * 0.15; o->fo = at_(pd, 0x35); o->spd = (sp + acc) * 0.5;
    o->qb = pas * 0.35 + cre * 0.25 + sl * 0.2 + sh * 0.1 + sp * 0.1; o->pk = o->def * 0.6 + brv * 0.12 + o->spd * 0.14 + sta * 0.14;
    int ca = *(short*)(pd + 12); double pm = prod_mult_x1000(P) / 1000.0; o->q = ca * 0.5 + (pm - 1.0) * 12.0 + camp_ln(P, hc);
    int ja = npd_attr(hc, 7), yg = npd_attr(hc, 15); if (ja < 0) ja = 60; if (yg < 0) yg = 50;
    if (o->age <= 22) o->q += (yg - 60) * 0.06; if (hc && readable(hc, 12)) o->q += eye_err(*(int*)(hc + 8), o->pid, g_season_year) * (100 - ja) * 0.07; }
double rt_coach(int a, int b); void rt_lines(unsigned char* club); void rt_match(unsigned char* coach, unsigned char* club);   /* roots.inc: points for two men who can, or cannot, talk to each other */
static double ln_posfit(int r) { return r >= 20 ? 0 : r >= 15 ? -(20 - r) * 0.7 : r >= 10 ? -4.0 - (15 - r) * 2.5 : -18.0 - (10 - r) * 1.5; }
/* how well he does the job at a place, the number of the lines page. k: 0 LD 1 RD 2 LW 3 C 4 RW */
static double ln_job(const lp_t* L, int k) { return k < 2 ? .5 * L->def + .25 * L->qb + .1 * L->spd + .15 * L->grit + .8 * ln_posfit(L->pos[k]) : .5 * L->off + .25 * L->def + .1 * L->spd + (k == 3 ? .075 * (L->fo + L->play) : .075 * (L->shoot + L->grit)) + ln_posfit(L->pos[k]); }
/* a man who is not rested: points off on the first line or pair (87% = 2.5), fewer further down */
static double ln_tired(unsigned char* P) { void* im = *(void**)VA(0xF8CA34); typedef int (__fastcall *cnd_fn)(void*, int, void*, int); int c = im ? ((cnd_fn)VA(0x4D8EC0))(im, 0, P, 1) & 255 : 100; return c < 1 || c >= 94 ? 0 : (94 - c) * .36; }
static int g_ln_own;   /* the lines of a person's club are being worked out: centres go by how well they do that job, and legs count. Computer clubs: as before */
static double g_ln_cw = 1.0, g_ln_co = 1.5;   /* the centre's job itself, and its order: the better centre stands on the higher line */
typedef struct { double att, phy, stub; } lcoach_t;
/* v1.57 the marks (ability, this season, the coach's opinion) that make a top-six forward and a top-four defenceman on this team tonight, set for the search of the lines only. What a man does well decides
   which line suits him, but it does not put a top-six man on the third line for a winger ten points worse (Wilson 161 on line 3, Arvidsson 144 on line 1 or 2, a whole season). [coach] tiers=1 pp_forwards=1 */
static int g_ln_mine = 1;   /* [coach] own_club_lines */ static int g_ln_tier = 1, g_ln_pp4 = 1; static double g_ln_cf, g_ln_cd;
static double ln_tier(double q, int low, double cut) { if (cut <= 0) return 0; if (low) return q > cut ? -.85 * (q - cut) : 0; return q < cut - 2 ? -.55 * (cut - 2 - q) : 0; }
static double ln_cut(lp_t** t, int n, int k) { double q[12]; int m = 0; for (int i = 0; i < n && i < 12; i++) if (t[i]) { double v = t[i]->q; int j = m++; while (j > 0 && q[j - 1] < v) { q[j] = q[j - 1]; j--; } q[j] = v; } return m > k ? (q[k - 1] + q[k]) / 2 : 0; }
static double ln_fval(const lp_t* p, int l, int k, const lcoach_t* c) {   /* k: 0 LW 1 C 2 RW */
    double v = p->q, pf = ln_posfit(p->pos[2 + k]);
    if (l == 0) v += 0.30 * (p->off - 60); else if (l == 1) v += 0.26 * (p->off - 60) + c->phy * 0.05 * (p->grit - 60);
    else if (l == 2) v += (0.20 - 0.10 * c->att) * (p->def - 60) + (0.05 + 0.10 * c->att) * (p->off - 60) + (0.07 + 0.05 * c->phy) * (p->grit - 60);
    else v += (0.20 + 0.08 * c->phy) * (p->grit - 60) + 0.10 * (p->def - 60) + 0.06 * (p->spd - 60);
    if (!p->down && !p->up) v += ln_tier(p->q, l >= 2, g_ln_cf); if (l < p->down) v -= 14.0 * (p->down - l); if (p->up && l >= p->up) v -= 9.0;   /* sent down, moved up (coachmind.inc) */
    if (g_ln_own) { static const double T[4] = { 1, .6, .2, 0 }; v -= p->tired * T[l]; static const double O[4] = { .7, .4, 0, 0 }; if (k == 1) v += (g_ln_cw + g_ln_co * O[l]) * (ln_job(p, 3) - 60); }
    if (k == 1) v += pf * 1.2 + 0.09 * (p->fo - 60); else { v += pf; int off_wing = (k == 0) ? p->hand == 1 : p->hand == 0; if (off_wing) v += p->shoot > 68 && p->shoot > p->play - 2 && l < 2 ? 0.8 : -1.5; }
    return v; }
static double ln_max3(double a, double b, double c) { double m = a > b ? a : b; return m > c ? m : c; }
static const double LNW[4] = { 1.0, 0.86, 0.68, 0.50 };
static int ln_together(int club_slot, int a, int b, int fwd) { if (club_slot < 0) return 0; if (fwd) { for (int l = 0; l < 4; l++) { int x = 0; for (int k = 0; k < 3; k++) { int id = g_ln_hist[club_slot].f[l][k]; if (id == a || id == b) x++; } if (x == 2) return 1; } }
    else for (int l = 0; l < 3; l++) { int u = g_ln_hist[club_slot].d[l][0], w = g_ln_hist[club_slot].d[l][1]; if ((u == a && w == b) || (u == b && w == a)) return 1; } return 0; }
#ifdef LN_REF
static double ln_line(const lp_t* a, const lp_t* b, const lp_t* c, int l, const lcoach_t* co, int hs) {
    const lp_t* t[3] = { a, b, c }; double v = 0; if (a && b && c) { double best = -1e9; static const int PM[6][3] = {{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
        for (int i = 0; i < 6; i++) { const lp_t *x = t[PM[i][0]], *y = t[PM[i][1]], *z = t[PM[i][2]]; double g = z->net > z->grit ? z->net : z->grit; double s = 0.10 * (x->play - 60) + 0.10 * (y->shoot - 60) + 0.07 * (g - 60); if (s > best) best = s; }
        double k = l < 2 ? 1.0 : 0.5; v += k * best + (l == 2 ? 0.06 : 0.03) * (ln_max3(a->def, b->def, c->def) - 60); if (a->hand == b->hand && b->hand == c->hand) v -= 1.0;
        if (a->spd < 50 && b->spd < 50 && c->spd < 50) v -= 2.0; }
    double st = (l < 2 ? 1.3 : 0.7) * (0.6 + 0.8 * co->stub); for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) if (t[i] && t[j] && ln_together(hs, t[i]->pid, t[j]->pid, 1)) v += st; if (a && b) v += rt_coach(a->pid, b->pid); if (a && c) v += rt_coach(a->pid, c->pid); if (b && c) v += rt_coach(b->pid, c->pid); return v; }
#endif
static double ln_pair(const lp_t* a, const lp_t* b, int l, const lcoach_t* co, int hs) { double v = 0; if (!a || !b) return 0;
    double s1 = 0.10 * (a->off - 58) + 0.12 * (b->def - 62), s2 = 0.10 * (b->off - 58) + 0.12 * (a->def - 62); v += s1 > s2 ? s1 : s2; if (a->def < 55 && b->def < 55) v -= 2.5;
    if (ln_together(hs, a->pid, b->pid, 0)) v += (l == 0 ? 1.8 : 1.1) * (0.6 + 0.8 * co->stub); return v + rt_coach(a->pid, b->pid); }
static double ln_dval(const lp_t* p, int l, int k, const lcoach_t* c) { double v = p->q + (0.10 - 0.04 * c->att) * (p->def - 60) + (0.05 + 0.06 * c->att) * (p->off - 58) + 0.04 * c->phy * (p->grit - 60) + ln_posfit(p->pos[k]) * 0.8;
    if (p->hand != k) v -= (k == 1 ? 3.0 : 3.6) - (p->qb > 65 ? (p->qb - 65) * 0.06 : 0); if (g_ln_own) v -= p->tired * (l == 0 ? 1 : l == 1 ? .4 : 0); if (l == 2 && p->age <= 21) v += 0.5; if (!p->down && !p->up) v += ln_tier(p->q, l == 2, g_ln_cd); if (l < p->down) v -= 14.0 * (p->down - l); if (p->up && l >= p->up) v -= 9.0; return v; }
#ifdef LN_REF
static double ln_ftotal(lp_t** f, int nf, const lcoach_t* co, int hs) { double s = 0; for (int l = 0; l < 4; l++) { lp_t* t[3]; for (int k = 0; k < 3; k++) { t[k] = l * 3 + k < nf ? f[l * 3 + k] : 0; if (t[k]) s += LNW[l] * ln_fval(t[k], l, k, co); } s += LNW[l] * ln_line(t[0], t[1], t[2], l, co, hs); } return s; }
static double ln_dtotal(lp_t** d, const lcoach_t* co, int hs) { static const double W[3] = { 1.0, 0.86, 0.66 }; double s = 0; for (int l = 0; l < 3; l++) { for (int k = 0; k < 2; k++) if (d[l * 2 + k]) s += W[l] * ln_dval(d[l * 2 + k], l, k, co); s += W[l] * ln_pair(d[l * 2], d[l * 2 + 1], l, co, hs); } return s; }
#endif
/* speed: the same swap search as with ln_ftotal / ln_dtotal, to the last bit: every term is worked out as there and added up in the same order, but a player's
   value in each slot is worked out once, a line only when a swap touches it, and the sum starts at the first line that changed. (ln_ftotal / ln_dtotal are the reference.) */
typedef struct { double a, b, g, def; int hand, slow, pid; } lfast_t;
static unsigned g_ln_lockf, g_ln_lockd;   /* places a person has filled himself: the search leaves them alone (0 for computer clubs) */
static double g_ln_say[12][12];   /* roots.inc, once for each search */
static double ln_line2(const lfast_t* T, const char tog[12][12], int a, int b, int c, int l, double st) { const lfast_t *x = a >= 0 ? &T[a] : 0, *y = b >= 0 ? &T[b] : 0, *z = c >= 0 ? &T[c] : 0; double v = 0;
    if (x && y && z) { double best = -1e9, s; s = x->a + y->b + z->g; if (s > best) best = s; s = x->a + z->b + y->g; if (s > best) best = s; s = y->a + x->b + z->g; if (s > best) best = s;
        s = y->a + z->b + x->g; if (s > best) best = s; s = z->a + x->b + y->g; if (s > best) best = s; s = z->a + y->b + x->g; if (s > best) best = s;
        double k = l < 2 ? 1.0 : 0.5; v += k * best + (l == 2 ? 0.06 : 0.03) * (ln_max3(x->def, y->def, z->def) - 60); if (x->hand == y->hand && y->hand == z->hand) v -= 1.0; if (x->slow && y->slow && z->slow) v -= 2.0; }
    if (x && y && tog[a][b]) v += st; if (x && z && tog[a][c]) v += st; if (y && z && tog[b][c]) v += st; if (x && y) v += g_ln_say[a][b]; if (x && z) v += g_ln_say[a][c]; if (y && z) v += g_ln_say[b][c]; return v; }
/* P225: the marks above let a pure right winger take the draws while a man who plays centre stood on the wing beside him. A man who can play there goes there first: the best line without a centre is looked at first, the same line before the others. Places a person has filled stay. [coach] real_centers=1. Log LINECENTER */
static int g_ln_rc = 1;
static void ln_centers(lp_t** f) { if (!g_ln_rc) return; for (int l = 0; l < 4; l++) { int c = l * 3 + 1, b = -1; double bs = -1e9; if (!f[c] || f[c]->pos[3] >= 15 || (g_ln_lockf >> c & 1)) continue; for (int j = 0; j < 12; j++) { if (j % 3 == 1 || !f[j] || (g_ln_lockf >> j & 1) || f[j]->pos[3] < 10 || f[j]->pos[3] < f[c]->pos[3] + 5) continue; int d = j / 3 - l; double s = (f[j]->pos[3] >= 15 ? 20 : f[j]->pos[3]) - 4 * (d < 0 ? -d : d) + (f[c]->pos[2 + j % 3] >= 15 ? 3 : 0); if (s > bs) { bs = s; b = j; } }
        if (b < 0) continue; lp_t* t = f[c]; f[c] = f[b]; f[b] = t; static int n; if (g_log && n++ < 200) fprintf(g_log, "LINECENTER line %d: pid=%d (C %d) for pid=%d (C %d)\n", l + 1, f[c]->pid, f[c]->pos[3], t->pid, t->pos[3]); } }
static void ln_fsearch(lp_t** f, const lcoach_t* co, int hs) { lfast_t T[12]; static double V[12][12]; char tog[12][12]; double st[4], t[16], pre[5]; int o[12]; lp_t* F[12]; memset(tog, 0, sizeof tog);
    for (int i = 0; i < 12; i++) { lp_t* p = F[i] = f[i]; o[i] = p ? i : -1; if (!p) continue; double g = p->net > p->grit ? p->net : p->grit; T[i].a = 0.10 * (p->play - 60); T[i].b = 0.10 * (p->shoot - 60); T[i].g = 0.07 * (g - 60); T[i].def = p->def; T[i].hand = p->hand; T[i].slow = p->spd < 50; T[i].pid = p->pid;
        for (int s = 0; s < 12; s++) V[i][s] = LNW[s / 3] * ln_fval(p, s / 3, s % 3, co); }
    for (int i = 0; i < 12; i++) for (int j = i + 1; j < 12; j++) g_ln_say[i][j] = g_ln_say[j][i] = F[i] && F[j] ? rt_coach(T[i].pid, T[j].pid) : 0;
    if (hs >= 0) for (int i = 0; i < 12; i++) for (int j = i + 1; j < 12; j++) if (F[i] && F[j]) tog[i][j] = tog[j][i] = (char)ln_together(hs, T[i].pid, T[j].pid, 1);
    for (int l = 0; l < 4; l++) st[l] = (l < 2 ? 1.3 : 0.7) * (0.6 + 0.8 * co->stub);
    #define LN_T(l) { const int* q = o + 3 * (l); double* w = t + 4 * (l); w[0] = q[0] >= 0 ? V[q[0]][3 * (l)] : 0; w[1] = q[1] >= 0 ? V[q[1]][3 * (l) + 1] : 0; w[2] = q[2] >= 0 ? V[q[2]][3 * (l) + 2] : 0; w[3] = LNW[l] * ln_line2(T, tog, q[0], q[1], q[2], l, st[l]); }
    for (int l = 0; l < 4; l++) LN_T(l)
    pre[0] = 0; for (int l = 0; l < 4; l++) pre[l + 1] = pre[l] + t[4 * l] + t[4 * l + 1] + t[4 * l + 2] + t[4 * l + 3]; double cur = pre[4];
    for (int pass = 0; pass < 12; pass++) { double best = cur + 1e-6; int bi = -1, bj = -1; for (int i = 0; i < 12; i++) for (int j = i + 1; j < 12; j++) { if (o[i] < 0 || o[j] < 0 || ((g_ln_lockf >> i | g_ln_lockf >> j) & 1)) continue; int li = i / 3, lj = j / 3; double k1[4], k2[4]; memcpy(k1, t + 4 * li, 32); memcpy(k2, t + 4 * lj, 32);
            int u = o[i]; o[i] = o[j]; o[j] = u; LN_T(li) if (lj != li) LN_T(lj) double s = pre[li]; for (int q = 4 * li; q < 16; q++) s += t[q]; if (s > best) { best = s; bi = i; bj = j; }
            u = o[i]; o[i] = o[j]; o[j] = u; memcpy(t + 4 * lj, k2, 32); memcpy(t + 4 * li, k1, 32); }
        if (bi < 0) break; int u = o[bi]; o[bi] = o[bj]; o[bj] = u; cur = best; LN_T(bi / 3) LN_T(bj / 3) for (int l = bi / 3; l < 4; l++) pre[l + 1] = pre[l] + t[4 * l] + t[4 * l + 1] + t[4 * l + 2] + t[4 * l + 3]; }
    for (int i = 0; i < 12; i++) f[i] = o[i] >= 0 ? F[o[i]] : 0; ln_centers(f); }
static void ln_dsearch(lp_t** d, const lcoach_t* co, int hs) { static const double W[3] = { 1.0, 0.86, 0.66 }; double V[6][6], P[3][6][6], t[9]; int o[6]; lp_t* D[6];
    for (int i = 0; i < 6; i++) { D[i] = d[i]; o[i] = i; for (int s = 0; s < 6; s++) V[i][s] = W[s / 2] * ln_dval(d[i], s / 2, s % 2, co); }
    for (int l = 0; l < 3; l++) for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) if (i != j) P[l][i][j] = W[l] * ln_pair(d[i], d[j], l, co, hs);
    #define LN_D(l) { t[3 * (l)] = V[o[2 * (l)]][2 * (l)]; t[3 * (l) + 1] = V[o[2 * (l) + 1]][2 * (l) + 1]; t[3 * (l) + 2] = P[l][o[2 * (l)]][o[2 * (l) + 1]]; }
    #define LN_DS(s) double s = 0; for (int l = 0; l < 3; l++) LN_D(l) for (int q = 0; q < 9; q++) s += t[q];
    LN_DS(cur0) double cur = cur0;
    for (int pass = 0; pass < 8; pass++) { double best = cur + 1e-6; int bi = -1, bj = -1; for (int i = 0; i < 6; i++) for (int j = i + 1; j < 6; j++) { if ((g_ln_lockd >> i | g_ln_lockd >> j) & 1) continue; int u = o[i]; o[i] = o[j]; o[j] = u; LN_DS(s) if (s > best) { best = s; bi = i; bj = j; } u = o[i]; o[i] = o[j]; o[j] = u; }
        if (bi < 0) break; int u = o[bi]; o[bi] = o[bj]; o[bj] = u; cur = best; }
    for (int i = 0; i < 6; i++) d[i] = D[o[i]]; }
#ifdef LN_REF
static void ln_fsearch0(lp_t** f, const lcoach_t* co, int hs) { double cur = ln_ftotal(f, 12, co, hs); for (int pass = 0; pass < 12; pass++) { double best = cur + 1e-6; int bi = -1, bj = -1; for (int i = 0; i < 12; i++) for (int j = i + 1; j < 12; j++) { if (!f[i] || !f[j]) continue; lp_t* t = f[i]; f[i] = f[j]; f[j] = t; double s = ln_ftotal(f, 12, co, hs); if (s > best) { best = s; bi = i; bj = j; } t = f[i]; f[i] = f[j]; f[j] = t; }
        if (bi < 0) break; lp_t* t = f[bi]; f[bi] = f[bj]; f[bj] = t; cur = best; } }
static void ln_dsearch0(lp_t** d, const lcoach_t* co, int hs) { double cur = ln_dtotal(d, co, hs); for (int pass = 0; pass < 8; pass++) { double best = cur + 1e-6; int bi = -1, bj = -1; for (int i = 0; i < 6; i++) for (int j = i + 1; j < 6; j++) { lp_t* t = d[i]; d[i] = d[j]; d[j] = t; double s = ln_dtotal(d, co, hs); if (s > best) { best = s; bi = i; bj = j; } t = d[i]; d[i] = d[j]; d[j] = t; }
        if (bi < 0) break; lp_t* t = d[bi]; d[bi] = d[bj]; d[bj] = t; cur = best; } }
#endif
static int g_ln_gen;
static int ln_hist_slot(int club, int make) { if (g_ln_gen != g_sf_gen) { g_ln_gen = g_sf_gen; memset(g_ln_hist, 0, sizeof g_ln_hist); } unsigned h = ((unsigned)club * 2654435761u) >> 20; for (int t = 0; t < 32; t++) { int k = (h + t) & (LN_HIST - 1); if (g_ln_hist[k].club == club) return k; if (!g_ln_hist[k].club) { if (make) { g_ln_hist[k].club = club; return k; } return -1; } } return -1; }
/* choose n players for special-teams slots: greedy by score per slot, never twice in a unit pair */
static double ln_ppval(const lp_t* p, int k, const lcoach_t* c) { (void)c; double v = p->q * 0.8 + (k < 2 ? p->qb * 0.55 : p->off * 0.5);
    if (k < 2) v += p->dman ? ln_posfit(p->pos[k] > p->pos[1 - k] ? p->pos[k] : p->pos[1 - k]) : -60; else { if (p->dman) v -= 60; if (k == 3) v += 0.10 * (p->net - 60) + 0.04 * (p->fo - 60) + ln_posfit(p->pos[3]) * 0.25; else v += (((k == 2) ? p->hand == 1 : p->hand == 0) ? 2.0 : 0) + 0.10 * (p->shoot - 60); } return v; }
/* v1.57 one power-play unit: the best quarterback among the defencemen, three forwards by their jobs (flank, middle, flank), and the second place at the point for the better man of two: the best forward left
   or the second defenceman. Clubs lean to the forward (four forwards and a defenceman: all but two NHL clubs on the first unit in 2021, forwards 74% of all power-play ice time in 2017-18), an attacking coach more,
   a careful one less; two defencemen stay together when the second is really better there, or when the good forwards have run out. B = what the staff think of each man in each place (sr_unit_bias).
   pick: 0 left point, 1 right point, 2 left flank, 3 middle, 4 right flank. A forward at the point shoots from there in the 2D engine (shotloc.inc goes by the place, not by the man) with his own hands. [coach] pp_forwards=1 */
static double ln_ppqb(const lp_t* p) { return p->q * 0.45 + p->qb * 0.60 + p->off * 0.28 + 0.06 * (p->shoot - 60) + ln_posfit(p->pos[0] > p->pos[1] ? p->pos[0] : p->pos[1]); }
static double ln_pppt(const lp_t* p, int k) { double v = p->q * 0.45 + p->qb * 0.45 + p->off * 0.20 + 0.12 * (p->shoot - 60) + 0.08 * (p->def - 55) + 0.05 * (p->spd - 60) + (k == 0 ? p->hand == 1 : p->hand == 0) * 1.5; return p->dman ? v + ln_posfit(p->pos[0] > p->pos[1] ? p->pos[0] : p->pos[1]) * 0.8 : v; }
static double g_ln_ppm[2] = { 11, 10 };   /* how much better the second defenceman has to be, first and second unit */
static int ln_ppunit(const lp_t* L, const char* have, int n, const char* used0, int u, const lcoach_t* co, const float (*B)[5], int* pick) { char used[80]; if (n > 80) return 0; memcpy(used, used0, n); int qb = -1; double bv = -1e9;
    for (int i = 0; i < n; i++) if (have[i] && !used[i] && L[i].dman) { double v = ln_ppqb(&L[i]) + (B ? B[i][0] : 0); if (v > bv) { bv = v; qb = i; } } if (qb < 0) return 0; int s = L[qb].pos[0] != L[qb].pos[1] ? L[qb].pos[1] > L[qb].pos[0] : L[qb].hand; pick[s] = qb; used[qb] = 1;
    static const int ORD[3] = { 2, 4, 3 }; for (int j = 0; j < 3; j++) { int k = ORD[j], b = -1; bv = -1e9; for (int i = 0; i < n; i++) if (have[i] && !used[i] && !L[i].dman) { double v = ln_ppval(&L[i], k, co) + (B ? B[i][k] : 0); if (v > bv) { bv = v; b = i; } } if (b < 0) return 0; pick[k] = b; used[b] = 1; }
    int k = !s, f = -1, d = -1; double fv = -1e9, dv = -1e9; for (int i = 0; i < n; i++) if (have[i] && !used[i]) { double v = ln_pppt(&L[i], k) + (B ? B[i][k] : 0); if (L[i].dman) { if (v > dv) { dv = v; d = i; } } else if (v > fv) { fv = v; f = i; } }
    if (f < 0 && d < 0) return 0; double m = g_ln_ppm[u != 0] + 6 * co->att - 2.5 * (co->stub > 1 ? 1 : co->stub < 0 ? 0 : co->stub); if (!g_ln_pp4) f = d >= 0 ? -1 : f; pick[k] = f < 0 || (d >= 0 && dv > fv + (m < 0 ? 0 : m)) ? d : f; return 1; }
/* log only: how many units had four forwards, by league */
static struct { int uid, n, c[2][3]; } g_ln_pp[48];
static void ln_ppcount(unsigned char* club, const lp_t* L, const unsigned char* sl, const char* have) { int uid = comp_uid_of_club(club), k = 0; while (k < 47 && g_ln_pp[k].n && g_ln_pp[k].uid != uid) k++; g_ln_pp[k].uid = uid; g_ln_pp[k].n++;
    for (int u = 0; u < 2; u++) { int d = 0, bad = 0; for (int q = 0; q < 5; q++) { int x = sl[22 + 5 * u + q]; if (x >= 23 || !have[x]) bad = 1; else d += L[x].dman; } g_ln_pp[k].c[u][bad ? 2 : d == 1 ? 0 : d == 2 ? 1 : 2]++; }
    if (g_log && g_ln_pp[k].n % 400 == 0) { double q = 100.0 / g_ln_pp[k].n; char ln[64] = ""; unsigned char* cp = *(unsigned char**)(club + 0x30); if (cp && readable(cp, 0x34)) text_ascii(*(unsigned char**)(cp + 0x2C), ln, sizeof ln); fprintf(g_log, "PPUNIT league=%d (%s) lineups=%d PP1 4F1D %.0f%% 3F2D %.0f%% other %.0f%% PP2 4F1D %.0f%% 3F2D %.0f%% other %.0f%%\n", uid, ln, g_ln_pp[k].n, q * g_ln_pp[k].c[0][0], q * g_ln_pp[k].c[0][1], q * g_ln_pp[k].c[0][2], q * g_ln_pp[k].c[1][0], q * g_ln_pp[k].c[1][1], q * g_ln_pp[k].c[1][2]); } }
static double ln_pkval(const lp_t* p, int k, const lcoach_t* c, int star) { double v = p->q * 0.35 + p->pk * 0.9; int dslot = k < 2; if (dslot != p->dman) return v - 80; if (dslot) { v += ln_posfit(p->pos[k]) * 0.5; if (p->hand != k) v -= 2.0; v += 0.08 * (p->grit - 60); } else { v += 0.06 * (p->fo - 60); if (star && p->def < 70) v -= 5.0; v += 0.03 * c->phy * (p->grit - 60); } return v; }
void roles_orders(void*, void*, unsigned char*); void rl_match(unsigned char* coach, unsigned char* club);   /* relations.inc */ double mi_bias(unsigned char* P, unsigned char* hc); void mi_match(unsigned char* coach, unsigned char* club);   /* playermind.inc */
static unsigned char* cp_fixture(unsigned char* eng); static void cmi_before(unsigned char* club, unsigned char* hc, int hs, unsigned char* fx, unsigned char** pv, lp_t* L, const char* have, lcoach_t* cf, lcoach_t* cd); static void cmi_units(lp_t* L, const char* have); static void cmi_after(unsigned char* club, unsigned char* fx, lp_t** f, lp_t** d);   /* coachmind.inc */
/* the four lines and three pairs of a person's club. Up to v2.02 the engine's own were left: at Ottawa in 2034 a man of ability 160 had 28 games on line 4, and a right wing took the draws there. Places he has filled
   himself (H) stay; the others are arranged as every coach does it. All three places of a line have to be filled. [coach] own_club_lines=1 */
static void ln_staff(unsigned char* club, unsigned char* hc, lp_t* L, const char* have, unsigned char* sl, const int* H) { lp_t *f[12], *d[6]; int ok = 1, okd = 1, cid = *(int*)(club + 8); g_ln_lockf = g_ln_lockd = 0; for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) { int s = 4 + 5 * l + k, i = sl[s]; f[l * 3 + k] = 0; if (i < 23 && have[i] && !L[i].dman) f[l * 3 + k] = &L[i]; else if (l < 3) ok = 0; else if (i < 23) ok = 0; if (H && H[s] > 0) g_ln_lockf |= 1u << (l * 3 + k); }
    for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) { int s = 2 + 5 * l + k, i = sl[s]; d[l * 2 + k] = 0; if (i < 23 && have[i] && L[i].dman) d[l * 2 + k] = &L[i]; else okd = 0; if (H && H[s] > 0) g_ln_lockd |= 1u << (l * 2 + k); }
    lcoach_t co; { int a = npd_attr(hc, 0), ph = npd_attr(hc, 22); co.att = a < 0 ? 0 : (a - 50) / 50.0; co.phy = ph < 0 ? 0 : (ph - 50) / 50.0; co.stub = hc && readable(hc, 0x80) ? hc[0x7A] / 20.0 : 0.5; if (co.stub > 1) co.stub = 1; } int hs = ln_hist_slot(cid, 1); if (hs < 0) ok = okd = 0; else { static struct { int cid, day, gen, f[4][3], d[3][2]; } W[8]; int z = cid & 7; if (W[z].cid == cid && W[z].day == g_day_seq && W[z].gen == g_sf_gen) { memcpy(g_ln_hist[hs].f, W[z].f, sizeof W[z].f); memcpy(g_ln_hist[hs].d, W[z].d, sizeof W[z].d); } else { W[z].cid = cid; W[z].day = g_day_seq; W[z].gen = g_sf_gen; memcpy(W[z].f, g_ln_hist[hs].f, sizeof W[z].f); memcpy(W[z].d, g_ln_hist[hs].d, sizeof W[z].d); } }   /* the same game set up again: from the same start */ rt_lines(club); g_ln_own = 1; int mv = 0, c0 = 0, c1 = 0;
    if (ok && g_ln_lockf != 0xFFF) { for (int l = 0; l < 4; l++) c0 += f[l * 3 + 1] && f[l * 3 + 1]->pos[3] < 15; g_ln_cf = g_ln_tier ? ln_cut(f, 12, 6) : 0; ln_fsearch(f, &co, hs); g_ln_cf = 0; for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) if (f[l * 3 + k]) { unsigned char* p = &sl[4 + 5 * l + k]; mv += *p != f[l * 3 + k]->idx; *p = (unsigned char)f[l * 3 + k]->idx; } for (int l = 0; l < 4; l++) c1 += f[l * 3 + 1] && f[l * 3 + 1]->pos[3] < 15; }
    if (okd && g_ln_lockd != 0x3F) { g_ln_cd = g_ln_tier ? ln_cut(d, 6, 4) : 0; ln_dsearch(d, &co, hs); g_ln_cd = 0; for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) { unsigned char* p = &sl[2 + 5 * l + k]; mv += *p != d[l * 2 + k]->idx; *p = (unsigned char)d[l * 2 + k]->idx; } }
    rt_lines(0); g_ln_own = 0; g_ln_lockf = g_ln_lockd = 0; if (hs >= 0) { if (ok) for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) g_ln_hist[hs].f[l][k] = f[l * 3 + k] ? f[l * 3 + k]->pid : -1; if (okd) for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) g_ln_hist[hs].d[l][k] = d[l * 2 + k]->pid; }
    static int nl; if (g_log && nl++ < 60) { fprintf(g_log, "LINEOWN club=%d forwards=%d pairs=%d moved=%d centres out of position %d -> %d line 4:", cid, ok, okd, mv, c0, c1); for (int k = 0; k < 3; k++) if (f[9 + k]) fprintf(g_log, " %d/q%.0f/pos%d", f[9 + k]->pid, f[9 + k]->q, f[9 + k]->pos[2 + k]); fputc(10, g_log); } }
/* a human manager's club: the engine fills every place he has left empty with its own rule, two defencemen on each power-play unit. The units he has not touched get the rule above; one place filled by him in a pair
   of units and the pair stays as it is. When he leaves the team to his staff (option 3 off) both are free. His other lines are never looked at */
int* su_lines(unsigned char* me, unsigned char* club, int* own);   /* qol.inc: his 64 places, or 0 */
static int vl_self(unsigned char* club);   /* retain.inc: he is there and coaches the games himself */
static void ln_human(unsigned char* club) { unsigned char* me = *(unsigned char**)(club + 0x9C); int own = 0; const int* H = su_lines(me, club, &own); if (own && !H) return; unsigned char* ct = *(unsigned char**)VA(0xFA2598); if (!ct || !readable(ct + 0x1354, 4)) return; int cid = *(int*)(club + 8); if (cid < 0 || cid > 60000) return; unsigned char* rec = *(unsigned char**)(ct + 0x1354); if (!rec) return; rec += cid * 0xAD8; if (!readable(rec, 0xAD8)) return; unsigned char* sl = rec + 0x9C0;
    static int H2[64]; if (vl_self(club)) { for (int s = 0; s < 64; s++) H2[s] = sl[s] < 23 && *(int*)(rec + 4 + 4 * sl[s]) > 0 ? *(int*)(rec + 4 + 4 * sl[s]) : 0; H = H2; own = 1; }   /* P300: every place that is filled is his; with option 3 on No nothing counted as his and pairs and wings were sorted anew in every game */
    int n = 0, nd = 0, nf = 0; unsigned char** pv = tbl_vec(9, &n); unsigned char* hc = *(unsigned char**)(club + 0xA4); if (!pv) return; static lp_t L[23]; static char have[23]; static float B[23][5]; memset(have, 0, sizeof have);
    for (int i = 0; i < 23; i++) { int id = *(int*)(rec + 4 + 4 * i); if (id < 0 || id >= n) continue; unsigned char* P = pv[id]; if (!P || !readable(P, 0x80) || *(int*)(P + 8) != id) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60) || pd[0x1F] >= 15) continue; ln_player(P, i, hc, &L[i]); if (g_vl_on) L[i].q += sr_line_bias(club, P, hc, L[i].dman) + mi_bias(P, hc); L[i].tired = ln_tired(P); have[i] = 1; if (L[i].dman) nd++; else nf++; for (int k = 0; k < 5; k++) B[i][k] = (float)sr_unit_bias(club, SR_PP, P, hc, k); }
    if (nd < 2 || nf < 6 || nd + nf < 10) return; if (g_ln_mine) ln_staff(club, hc, L, have, sl, own ? H : 0); if (!g_ln_pp4) return; lcoach_t co; { int a = npd_attr(hc, 0); co.att = a < 0 ? 0 : (a - 50) / 50.0; co.phy = 0; co.stub = hc && readable(hc, 0x80) ? hc[0x7A] / 20.0 : 0.5; if (co.stub > 1) co.stub = 1; }
    for (int g = 0; g < 2; g++) { int s0 = g ? 32 : 22, his = 0; if (own) for (int q = 0; q < 10; q++) his |= H[s0 + q] > 0; if (his) continue; char used[23] = { 0 }; int pk[2][5]; if (!ln_ppunit(L, have, 23, used, 0, &co, B, pk[0])) return; for (int k = 0; k < 5; k++) used[pk[0][k]] = 1; if (!ln_ppunit(L, have, 23, used, 1, &co, B, pk[1])) return;
        for (int u = 0; u < 2; u++) for (int k = 0; k < 5; k++) sl[s0 + 5 * u + k] = (unsigned char)pk[u][k]; static int nl; if (g_log && !g && nl++ < 40) fprintf(g_log, "PPHUMAN club=%d the two units he left open: %d and %d defencemen\n", cid, L[pk[0][0]].dman + L[pk[0][1]].dman, L[pk[1][0]].dman + L[pk[1][1]].dman); } }
/* fit enough to dress: the engine's own question, 2 = out */
static int wv_on_ir(int pid);   /* waivers.inc. A man on injured reserve is not dressed, even when he is only day-to-day: the engine's own pick asks 0x7578F0 too (0xAEEA7B). The lines page had such a man on line 1 without a word */
static int ln_sugfit(unsigned char* club, unsigned char* P) { (void)club; if (wv_on_ir(*(int*)(P + 8))) return 0; void* im = *(void**)VA(0xF8CA34); typedef unsigned char (__fastcall *fit_fn)(void*, int, void*, int, int); return im && ((fit_fn)VA(0x4D8D40))(im, 0, P, 0, 0) != 2; }
/* "Ask Coach" on the lines page (0x56D8C6), the places he left open there (0x56DBEF) and the tactics session (0x9A1C8A) come from 0x758210: club, the men in uniform (23 person pointers), their number, his own 64
   places or 0, out: 64 person ids, the live match or 0, side. Afterwards the power-play units follow the rule above, two pairs of units, each only when he has filled no place in it; and a fourth line without a centre
   gets one: a forward nobody has used, or a man of the line who can play there, or a winger of a higher line who can, for whom the winger of the fourth line goes up. The empty place is then on the wing */
typedef int (__stdcall *lnsug_fn)(unsigned char*, void*, int, int*, int*, void*, int); static int g_ln_sugn;
static int ln_sugfree(const int* H, int s) { return !H || H[s] <= 0; }
static void ln_suggest(unsigned char* club, unsigned char** v, int n, const int* H, int* out) { static lp_t L[23]; static char have[23]; static float B[23][5]; static unsigned char* Q[23]; memset(have, 0, sizeof have); memset(Q, 0, sizeof Q); unsigned char* hc = *(unsigned char**)(club + 0xA4); if (n > 23) n = 23; int nd = 0, nf = 0;
    for (int i = 0; i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x80) || P[0x77] != 0xB) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60) || pd[0x1F] >= 15) continue; ln_player(P, i, hc, &L[i]); if (g_vl_on) L[i].q += sr_line_bias(club, P, hc, L[i].dman) + mi_bias(P, hc); L[i].tired = ln_tired(P); Q[i] = P; }
    for (int s = 2; s < 22; s++) for (int i = 0; i < n; i++) if (Q[i] && v[i] == Q[i] && out[s] > 0 && out[s] == *(int*)(v[i] + 8)) { if (!have[i]) { if (L[i].dman) nd++; else nf++; } have[i] = 1; }   /* only men he has in a line or a pair: they are fit and dressed */
    /* the fourth line: 19 left wing, 20 centre, 21 right wing */
    if (out[20] <= 0 && ln_sugfree(H, 19) && ln_sugfree(H, 20) && ln_sugfree(H, 21)) { int b = -1; for (int i = 0; i < n; i++) if (v[i] && Q[i] == v[i] && !have[i] && !L[i].dman && L[i].pos[3] >= 15 && ln_sugfit(club, v[i]) && (b < 0 || L[i].q > L[b].q)) b = i;
        if (b >= 0) { out[20] = L[b].pid; have[b] = 1; nf++; }
        else { int w[2] = { -1, -1 }; for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) if (have[i] && out[19 + 2 * k] == L[i].pid) w[k] = i; int k = w[0] >= 0 && L[w[0]].pos[3] >= 15 ? 0 : w[1] >= 0 && L[w[1]].pos[3] >= 15 ? 1 : -1;
            if (k >= 0) { out[20] = out[19 + 2 * k]; out[19 + 2 * k] = -1; }
            else for (int l = 2; l >= 0 && out[20] <= 0; l--) for (int j = 0; j < 2 && out[20] <= 0; j++) { int s = 4 + 5 * l + 2 * j; if (!ln_sugfree(H, s)) continue; for (int i = 0; i < n; i++) if (have[i] && out[s] == L[i].pid && L[i].pos[3] >= 15) { int r = w[0] >= 0 && L[w[0]].pos[2 + 2 * j] >= 15 ? 0 : w[1] >= 0 && L[w[1]].pos[2 + 2 * j] >= 15 ? 1 : -1; if (r < 0) break; out[20] = out[s]; out[s] = out[19 + 2 * r]; out[19 + 2 * r] = -1; break; } } } }
    /* lines and pairs: the engine gives the places out one by one by a rough mark, so a right wing (Lekkerimaki, 37 there) came to centre the fourth line while a man who can play centre was on the wing of the third, and the better wing sat on line 4. The same search as for a match
       (ln_staff): every swap of two that makes the whole better, a man out of position costs most at centre. Places he has filled himself stay; the lines of the last match are only read. [coach] own_club_lines=1 */
    if (g_ln_mine && nd >= 2 && nf >= 6) { unsigned char sl[64]; memset(sl, 0xFF, sizeof sl); for (int s = 2; s < 22; s++) for (int i = 0; i < n; i++) if (have[i] && out[s] > 0 && out[s] == L[i].pid) sl[s] = (unsigned char)i; int hs = ln_hist_slot(*(int*)(club + 8), 1); if (hs >= 0) { static unsigned char keep[sizeof g_ln_hist[0]]; memcpy(keep, &g_ln_hist[hs], sizeof keep); ln_staff(club, hc, L, have, sl, H); memcpy(&g_ln_hist[hs], keep, sizeof keep); for (int s = 2; s < 22; s++) if (sl[s] < n && have[sl[s]] && ln_sugfree(H, s)) out[s] = L[sl[s]].pid; } }
    if (!g_ln_pp4 || nd < 2 || nf < 6 || nd + nf < 10) return; lcoach_t co; { int a = npd_attr(hc, 0); co.att = a < 0 ? 0 : (a - 50) / 50.0; co.phy = 0; co.stub = hc && readable(hc, 0x80) ? hc[0x7A] / 20.0 : 0.5; if (co.stub > 1) co.stub = 1; }
    for (int i = 0; i < n; i++) if (have[i]) for (int k = 0; k < 5; k++) B[i][k] = (float)sr_unit_bias(club, SR_PP, v[i], hc, k);
    for (int g = 0; g < 2; g++) { int s0 = g ? 32 : 22, his = 0; for (int q = 0; q < 10; q++) his |= !ln_sugfree(H, s0 + q); if (his) continue; char used[23] = { 0 }; int pk[2][5]; if (!ln_ppunit(L, have, n, used, 0, &co, B, pk[0])) return; for (int k = 0; k < 5; k++) used[pk[0][k]] = 1; if (!ln_ppunit(L, have, n, used, 1, &co, B, pk[1])) return;
        for (int u = 0; u < 2; u++) for (int k = 0; k < 5; k++) out[s0 + 5 * u + k] = L[pk[u][k]].pid;
        if (g_log && !g && g_ln_sugn++ < 60) fprintf(g_log, "PPSUGGEST club=%d own=%d PP1 %d D PP2 %d D line 4 %d/%d/%d\n", *(int*)(club + 8), H != 0, L[pk[0][0]].dman + L[pk[0][1]].dman, L[pk[1][0]].dman + L[pk[1][1]].dman, out[19], out[20], out[21]); } }
__attribute__((force_align_arg_pointer)) static int __stdcall ln_sug_wrap(unsigned char* club, void* vec, int n, int* H, int* out, void* match, int side) { int r = ((lnsug_fn)VA(0x758210))(club, vec, n, H, out, match, side); unsigned char** b = vec && readable(vec, 8) ? *(unsigned char***)vec : 0; int m = (signed char)n;
    if (g_ln_on && !match && club && readable(club, 0x260) && b && m > 0 && m <= 30 && readable(b, 4 * (m > 23 ? 23 : m)) && out && readable(out, 64 * 4) && (!H || readable(H, 64 * 4))) ln_suggest(club, b, m, H, out); return r; }
static void lineup_make(unsigned char* coach, unsigned char* formation, unsigned char* club) {
    if (g_ln_on && (g_ln_pp4 || g_ln_mine) && coach && club && readable(club, 0x260) && readable(coach, 0x670) && club_lines_human(club)) { ln_human(club); return; }
    (void)formation; if (!g_ln_on || !coach || !club || !readable(club, 0x260) || !readable(coach, 0x670) || (coach[0x66B] && !club_human(club)) || club_lines_human(club)) return;
    unsigned char* ct = *(unsigned char**)VA(0xFA2598); if (!ct || !readable(ct + 0x1354, 4)) return; int cid = *(int*)(club + 8); if (cid < 0 || cid > 60000) return;
    unsigned char* rec = *(unsigned char**)(ct + 0x1354); if (!rec) return; rec += cid * 0xAD8; if (!readable(rec, 0xAD8)) return; unsigned char* sl = rec + 0x9C0;
    int n = 0; unsigned char** pv = tbl_vec(9, &n); if (!pv) return; static lp_t L[23]; static char have[23]; unsigned char* hc = *(unsigned char**)(club + 0xA4); memset(have, 0, sizeof have); int cnt = 0;
    for (int i = 0; i < 23; i++) { int id = *(int*)(rec + 4 + 4 * i); if (id < 0 || id >= n) continue; unsigned char* P = pv[id]; if (!P || !readable(P, 0x80) || *(int*)(P + 8) != id) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x60)) continue; ln_player(P, i, hc, &L[i]); L[i].q += sr_line_bias(club, P, hc, L[i].dman) + mi_bias(P, hc); have[i] = 1; cnt++; }
    if (cnt < 15) return; lcoach_t co; { int a = npd_attr(hc, 0), ph = npd_attr(hc, 22); co.att = a < 0 ? 0 : (a - 50) / 50.0; co.phy = ph < 0 ? 0 : (ph - 50) / 50.0; co.stub = hc && readable(hc, 0x80) ? hc[0x7A] / 20.0 : 0.5; if (co.stub > 1) co.stub = 1; }
    int nhl = club_is_nhl(club), hs = ln_hist_slot(cid, 1); unsigned char* fx = cp_fixture(*(unsigned char**)(coach + 0x24)); lcoach_t cd; cmi_before(club, hc, hs, fx, pv, L, have, &co, &cd);
    rt_lines(club);   /* even strength: forwards */
    lp_t* f[12] = {0}; int ok = 1; for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) { int i = sl[2 + 5 * l + 2 + k]; if (i < 23 && have[i]) f[l * 3 + k] = &L[i]; else if (l < 3) ok = 0; }
    lp_t* d[6] = {0}; int okd = 1; for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) { int i = sl[2 + 5 * l + k]; if (i < 23 && have[i]) d[l * 2 + k] = &L[i]; else okd = 0; }
    if (nhl && ok && okd) { for (int l = 0; l < 3; l++) { g_ln_pairs[0]++; g_ln_pairs_lr[0] += d[l * 2]->hand != d[l * 2 + 1]->hand; } for (int l = 0; l < 4; l++) if (f[l * 3 + 1]) { g_ln_fo[0] += f[l * 3 + 1]->fo; if (f[l * 3 + 1]->pos[3] < 15) g_ln_oop[0]++; } }
    if (ok) { g_ln_cf = g_ln_tier ? ln_cut(f, 12, 6) : 0; ln_fsearch(f, &co, hs); g_ln_cf = 0;
        for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) if (f[l * 3 + k]) sl[2 + 5 * l + 2 + k] = (unsigned char)f[l * 3 + k]->idx; }
    if (okd) { g_ln_cd = g_ln_tier ? ln_cut(d, 6, 4) : 0; ln_dsearch(d, &cd, hs); g_ln_cd = 0;
        for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) sl[2 + 5 * l + k] = (unsigned char)d[l * 2 + k]->idx; }
    rt_lines(0); cmi_after(club, fx, f, d); cmi_units(L, have);
    /* special teams: refill only units the engine filled completely */
    char pp1[23]; memset(pp1, 0, sizeof pp1);
    { static float B[23][5]; int nd = 0, nf = 0; for (int i = 0; i < 23; i++) if (have[i]) { unsigned char *P = pv[L[i].pid], *pd = *(unsigned char**)(P + 0x24); if (pd[0x1F] >= 15) continue; if (L[i].dman) nd++; else nf++; for (int k = 0; k < 5; k++) B[i][k] = (float)sr_unit_bias(club, SR_PP, P, hc, k); }
      static char sk_[23]; for (int i = 0; i < 23; i++) sk_[i] = have[i] && (*(unsigned char**)(pv[L[i].pid] + 0x24))[0x1F] < 15;   /* no goalies */
      if (nd >= 2 && nf >= 6 && nd + nf >= 10) for (int g = 0; g < 2; g++) { char used[23] = { 0 }; int pk[2][5], ok2 = 1; for (int u = 0; u < 2 && ok2; u++) { ok2 = ln_ppunit(L, sk_, 23, used, u, &co, B, pk[u]); if (ok2) for (int k = 0; k < 5; k++) used[pk[u][k]] = 1; }
          if (ok2) for (int u = 0; u < 2; u++) for (int k = 0; k < 5; k++) { sl[(g ? 32 : 22) + 5 * u + k] = (unsigned char)L[pk[u][k]].idx; if (!g && !u) pp1[pk[u][k]] = 1; } } }
    for (int g = 2; g < 5; g++) { static const struct { int s, w, t; } G[5] = {{22,5,0},{32,5,0},{42,4,1},{50,3,1},{56,4,2}}; char used[23]; memset(used, 0, sizeof used); int both = 1; for (int q = 0; q < 2 * G[g].w; q++) { int x = sl[G[g].s + q]; if (x >= 23 || !have[x]) both = 0; } if (!both) continue;   /* refill only complete pairs of units, so nobody lands in both */
        for (int u = 0; u < 2; u++) { int s = G[g].s + u * G[g].w, w = G[g].w, full = 1, pick[5]; for (int k = 0; k < w; k++) if (sl[s + k] >= 23 || !have[sl[s + k]]) full = 0; if (!full) continue;
            for (int k = 0; k < w; k++) { double best = -1e9; int bi = -1; for (int i = 0; i < 23; i++) { if (!have[i] || used[i] || L[i].idx < 0) continue; unsigned char* P = pv[L[i].pid]; unsigned char* pd = *(unsigned char**)(P + 0x24); if (pd[0x1F] >= 15) continue;
                    double v = G[g].t == 1 ? ln_pkval(&L[i], k, &co, pp1[i]) : (k < 2 ? ln_dval(&L[i], 0, k, &co) - (L[i].dman ? 0 : 80) : L[i].q + 0.25 * (L[i].off - 60) + 0.10 * (L[i].spd - 60) + (k == 2 ? 0.05 * (L[i].fo - 60) : 0) - (L[i].dman ? 80 : 0)); if (G[g].t < 2) v += sr_unit_bias(club, SR_PK, P, hc, k); if (v > best) { best = v; bi = i; } }
                pick[k] = bi; if (bi < 0) { full = 0; break; } used[bi] = 1; }
            if (!full) break; for (int k = 0; k < w; k++) { sl[s + k] = (unsigned char)L[pick[k]].idx; } } }
    ln_ppcount(club, L, sl, have);
    if (hs >= 0) { if (nhl) { for (int l = 0; l < 2; l++) { int c0 = 0; for (int k = 0; k < 3; k++) if (f[l * 3 + k]) for (int m = 0; m < 3; m++) if (g_ln_hist[hs].f[l][m] == f[l * 3 + k]->pid) c0++; g_ln_keep += c0; g_ln_keep_n += 3; } }
        for (int l = 0; l < 4; l++) for (int k = 0; k < 3; k++) g_ln_hist[hs].f[l][k] = f[l * 3 + k] ? f[l * 3 + k]->pid : -1; for (int l = 0; l < 3; l++) for (int k = 0; k < 2; k++) g_ln_hist[hs].d[l][k] = d[l * 2 + k] ? d[l * 2 + k]->pid : -1; }
    if (nhl && ok && okd) { g_ln_fon += 4; for (int l = 0; l < 3; l++) { g_ln_pairs[1]++; g_ln_pairs_lr[1] += d[l * 2]->hand != d[l * 2 + 1]->hand; } for (int l = 0; l < 4; l++) if (f[l * 3 + 1]) { g_ln_fo[1] += f[l * 3 + 1]->fo; if (f[l * 3 + 1]->pos[3] < 15) g_ln_oop[1]++; }
        g_ln_n++; if (g_log && (g_ln_n <= 12 || g_ln_n % 400 == 0)) { fprintf(g_log, "LINEUP club=%d att=%.2f phy=%.2f stub=%.2f F", cid, co.att, co.phy, co.stub); for (int i = 0; i < 12; i++) if (f[i]) fprintf(g_log, "%s%d/%c%d", i % 3 ? "-" : " | ", f[i]->pid, f[i]->hand ? 'R' : 'L', (int)f[i]->q); fprintf(g_log, " D"); for (int i = 0; i < 6; i++) fprintf(g_log, "%s%d/%c%d", i % 2 ? "-" : " | ", d[i]->pid, d[i]->hand ? 'R' : 'L', (int)d[i]->q); fprintf(g_log, " PP1"); for (int k = 22; k < 27; k++) fprintf(g_log, " %d", sl[k] < 23 && have[sl[k]] ? L[sl[k]].pid : -1); fprintf(g_log, " PK1"); for (int k = 42; k < 46; k++) fprintf(g_log, " %d", sl[k] < 23 && have[sl[k]] ? L[sl[k]].pid : -1); fputc('\n', g_log); }
        if (g_log && g_ln_n % 200 == 0) fprintf(g_log, "LINESTAT n=%u LRpairs before=%.0f%% after=%.0f%% centre faceoffs before=%.1f after=%.1f centres out of position before=%u after=%u top6 kept=%.0f%%\n", g_ln_n, 100.0 * g_ln_pairs_lr[0] / g_ln_pairs[0], 100.0 * g_ln_pairs_lr[1] / g_ln_pairs[1], g_ln_fo[0] / g_ln_fon, g_ln_fo[1] / g_ln_fon, g_ln_oop[0], g_ln_oop[1], g_ln_keep_n ? 100.0 * g_ln_keep / g_ln_keep_n : 0.0); } 
    roles_orders(coach, formation, club); }
__attribute__((used)) void __cdecl lineup_built(unsigned char* coach, unsigned char* formation, unsigned char* club) { lineup_make(coach, formation, club); rl_match(coach, club); mi_match(coach, club); { void reset_match(unsigned char*, unsigned char*); reset_match(coach, club); } rt_match(coach, club); }   /* the lines are final now, his own or the human's */
/* 0xAED2CE: EDI = INGAME_COACH, [esp+0x18] formation, [esp+0x34] club */
__attribute__((naked)) static void lineup_stub(void) { __asm__ volatile(
    "pushal\n\t pushfl\n\t movl %%esp,%%ebp\n\t subl $144,%%esp\n\t andl $-16,%%esp\n\t"
    "movdqu %%xmm0,0(%%esp)\n\t movdqu %%xmm1,16(%%esp)\n\t movdqu %%xmm2,32(%%esp)\n\t movdqu %%xmm3,48(%%esp)\n\t movdqu %%xmm4,64(%%esp)\n\t movdqu %%xmm5,80(%%esp)\n\t movdqu %%xmm6,96(%%esp)\n\t movdqu %%xmm7,112(%%esp)\n\t"
    "subl $4,%%esp\n\t pushl 0x58(%%ebp)\n\t pushl 0x3c(%%ebp)\n\t pushl %%edi\n\t call _lineup_built\n\t addl $16,%%esp\n\t"
    "movdqu 0(%%esp),%%xmm0\n\t movdqu 16(%%esp),%%xmm1\n\t movdqu 32(%%esp),%%xmm2\n\t movdqu 48(%%esp),%%xmm3\n\t movdqu 64(%%esp),%%xmm4\n\t movdqu 80(%%esp),%%xmm5\n\t movdqu 96(%%esp),%%xmm6\n\t movdqu 112(%%esp),%%xmm7\n\t"
    "movl %%ebp,%%esp\n\t popfl\n\t popal\n\t pushl 0x18(%%esp)\n\t movl 0x38(%%esp),%%ebp\n\t jmp *%0\n\t" :: "m"(g_ln_back)); }
static void lineup_install(void) { if (!g_ini[0] || !(g_ln_on = GetPrivateProfileIntA("coach", "smart_lines", 1, g_ini))) { logf_("coach lineups: stock"); return; } g_vl_on = GetPrivateProfileIntA("coach", "staff_when_away", 1, g_ini) != 0; g_ln_tier = GetPrivateProfileIntA("coach", "tiers", 1, g_ini) != 0; g_ln_pp4 = GetPrivateProfileIntA("coach", "pp_forwards", 1, g_ini) != 0; g_ln_mine = GetPrivateProfileIntA("coach", "own_club_lines", 1, g_ini) != 0; g_ln_rc = GetPrivateProfileIntA("coach", "real_centers", 1, g_ini) != 0;
    unsigned char* a = VA(0xAED2CE); static const unsigned char s[8] = {0xFF,0x74,0x24,0x18,0x8B,0x6C,0x24,0x38}; DWORD old; if (memcmp(a, s, 8) || !VirtualProtect(a, 8, PAGE_EXECUTE_READWRITE, &old)) { g_ln_on = 0; logf_("coach lineups: bytes differ, skipped"); return; }
    { static const unsigned S[3] = { 0x16D8C6, 0x16DBEF, 0x5A1C8A }; for (int i = 0; i < 3; i++) patch_call((unsigned char*)g_exe_base, S[i], 0x358210, (void*)ln_sug_wrap, "Ask Coach and open places on the lines page"); }
    g_ln_back = VA(0xAED2D6); a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)lineup_stub - (a + 5)); a[5] = a[6] = a[7] = 0x90; VirtualProtect(a, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 8); logf_("coach lineups: realistic lines, pairs and units for AI clubs (0xAED2CE): OK"); }

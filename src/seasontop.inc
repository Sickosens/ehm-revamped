/* season leaders in the log: scoring, goalies and the table of the first league, the best three scorers of the others.
   Written at the start of each month from December to April and on day 108 (after the regular season). */
typedef struct { unsigned char *P, *club; int g, a, gp, ca, age, grp; double k; } top_t;
static int top_cmp(const void* x, const void* y) { double a = ((const top_t*)x)->k, b = ((const top_t*)y)->k; return a < b ? 1 : a > b ? -1 : 0; }
static void top_write(int year) { static top_t T[3][1600]; int n[3];
    for (int li = 0; li < g_lg_n; li++) { league_t* L = &g_lg[li]; if (!L->comp || !readable(L->comp, 0x10) || L->n < 6) continue; int id = *(int*)(L->comp + 0xC), nhl = id == 11000; n[0] = n[1] = n[2] = 0;
        for (int i = 0; i < L->n; i++) { unsigned char* c = L->p[i].club; if (!c || !readable(c, 0x1D8)) continue;
            for (int j = 0; j < 75; j++) { unsigned char* P = *(unsigned char**)(c + 0xAC + 4 * j); if (!P || !readable(P, 0x80)) continue; unsigned char* pd = *(unsigned char**)(P + 0x24); if (!pd || !readable(pd, 0x40)) continue;
                { unsigned char* own = *(unsigned char**)(P + 0x34); if (!own || !readable(own, 0x34) || *(unsigned char**)(own + 0x30) != L->comp) continue; }   /* season_rec is the record in the league of his contract: an NHL man in the AHL would stand here with his NHL points */
                unsigned char* r = season_rec(P); if (!r || !readable(r, 0x44) || !r[0xC]) continue; int grp = pd[0x1F] >= 15 ? 2 : pd[0x20] >= 15 || pd[0x21] >= 15 ? 1 : 0; int fw = pd[0x22]; if (pd[0x23] > fw) fw = pd[0x23]; if (pd[0x24] > fw) fw = pd[0x24]; int df = pd[0x20] > pd[0x21] ? pd[0x20] : pd[0x21]; if (grp != 2) grp = df > fw;
                if (n[grp] >= 1600) continue; top_t* t = &T[grp][n[grp]]; t->P = P; t->club = c; t->gp = r[0xC]; t->g = r[0xD]; t->a = *(unsigned short*)(r + 0x12); t->ca = *(short*)(pd + 12); t->grp = grp;
                if (grp == 2) { int sv = *(unsigned short*)(r + 0x3E), ga = *(unsigned short*)(r + 0xE); if (sv + ga < 200) continue; t->g = sv; t->a = ga; t->k = (double)sv / (sv + ga) - (t->gp < 25 ? 1 : 0); } else t->k = t->g + t->a + t->g * .001; n[grp]++; } }
        for (int g = 0; g < 3; g++) { if (!n[g]) continue; qsort(T[g], n[g], sizeof(top_t), top_cmp); if (!nhl && g) break; int m = nhl ? (g == 0 ? 20 : 12) : 3;
            for (int i = 0; i < m && i < n[g]; i++) { top_t* t = &T[g][i]; char nm[48], cn[48]; name_ascii(t->P, nm, sizeof nm); club_short(t->club, cn, sizeof cn);
                if (g < 2) fprintf(g_log, "TOP y=%d d=%d league=%d %c %d %s (%s) gp=%d g=%d a=%d pts=%d ca=%d\n", year, g_doy, id, "FD"[g], i + 1, nm, cn, t->gp, t->g, t->a, t->g + t->a, t->ca);
                else fprintf(g_log, "TOP y=%d d=%d league=%d G %d %s (%s) gp=%d sv=%.3f gaa=%.2f ca=%d\n", year, g_doy, id, i + 1, nm, cn, t->gp, (double)t->g / (t->g + t->a), (double)t->a / t->gp, t->ca); }
            if (nhl && g < 2) { int c[6] = {0}; for (int i = 0; i < n[g]; i++) { int p = T[g][i].g + T[g][i].a; c[0] += p >= 100; c[1] += p >= 80; c[2] += p >= 60; c[3] += T[g][i].g >= 50; c[4] += T[g][i].g >= 40; c[5] += T[g][i].g >= 30; } fprintf(g_log, "TOPN y=%d d=%d %c 100pts=%d 80pts=%d 60pts=%d 50g=%d 40g=%d 30g=%d\n", year, g_doy, "FD"[g], c[0], c[1], c[2], c[3], c[4], c[5]); } }
        if (nhl) for (int i = 0; i < L->n; i++) { unsigned char* c = L->p[i].club; int gp = 0, pts = 0, gm = 0; if (!c || !st_standing(c, &gp, &pts, &gm)) continue; char cn[48]; club_short(c, cn, sizeof cn); fprintf(g_log, "TABLE y=%d d=%d %s gp=%d pts=%d\n", year, g_doy, cn, gp, pts); } }
}
void top_daily(void) { static int done; int d = g_doy; if (!g_log || (d != 335 && d != 1 && d != 32 && d != 60 && d != 91 && d != 108)) return; int y = *(unsigned short*)VA(0xFDA048); if (done == y * 400 + d) return; done = y * 400 + d; top_write(y); }

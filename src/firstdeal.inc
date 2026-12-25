/* The first NHL contract of a man who is ready (bugs 61 and 67). [free_agency] first_deals=1
   1) An NHL club offers its own unsigned pick his entry-level deal from May 1, when his season is over; years left at a college or a junior club do not count. The engine does it on one evening in the middle of July for most,
      in June for some; clubs overseas ask on May 1. Undrafted men of that quality get offers from the clubs that need one.
   2) A club of the AHL or ECHL does not renew a man like that in May, June or the first half of July. It did so on June 20 for a minimum wage, so he was never free on July 1 (Cullen Potter, CA 129, ECHL, two summers).
   3) From July 1 market.inc looks at them too. It asked for an earlier professional deal and for the AHL as his last league, so nobody saw a man of the ECHL or of a college.
   Offer, filing and answer are the engine's (fm_offer). Clubs run by a person are not touched. Nothing is saved. Log: FIRSTDEAL offer / hold. Include after youngkeep.inc. */
static int g_f1d_on = 1, g_f1d_n, g_f1d_day = -1;
/* good enough for an NHL club to want him signed: a good AHL man at least, or nearly one and young with an NHL future; at 18 and 19 only a man who can play in the NHL now */
static int f1d_good(int ca, int pa, int age) { if (age < 18 || age > 30) return 0; if (age < 20) return ca >= g_nhl_lvl - 18; return ca >= g_nhl_lvl - 38 || (age <= 24 && pa >= g_nhl_lvl && ca >= g_nhl_lvl - 50); }
int f1d_want(unsigned char* P) { unsigned char* pd = g_f1d_on && P ? *(unsigned char**)(P + 0x24) : 0; return pd && readable(pd, 0x60) && f1d_good(*(short*)(pd + 12), *(short*)(pd + 14), person_age(P)); }
static int f1d_comp(unsigned char* c) { unsigned char* k = c && readable(c, 0x34) ? *(unsigned char**)(c + 0x30) : 0; return k && readable(k, 0x10) ? *(int*)(k + 0xC) : -1; }
/* colleges and junior leagues: years left there do not keep a man from the club that drafted him */
static int f1d_amat(unsigned char* c) { int u = f1d_comp(c); return u == 11029 || (u >= 11006 && u <= 11008) || u == 11119 || u == 11121; }
/* asked at the door of 0x6B7440 (fa.inc). 1 = no offer */
int f1d_stop(unsigned char* P, unsigned char* club) { if (!g_f1d_on || !readable(P, 0x84) || P[0x77] != 0xB || !readable(club, 0x258)) return 0; int u = f1d_comp(club); if (u != 11004 && u != 11005) return 0; unsigned char *t = VA(0xFDA046), *cur = *(unsigned char**)(P + 0x34); int doy = *(unsigned short*)t; if (doy < 121 || doy > 196 || !f1d_want(P) || (cur && club_is_nhl(cur)) || club_human(club)) return 0;
    if (g_log && g_f1d_n++ < 400) fprintf(g_log, "FIRSTDEAL hold day=%d pid=%d age=%d ca=%d club=%d league=%d\n", doy, *(int*)(P + 8), person_age(P), *(short*)(*(unsigned char**)(P + 0x24) + 12), *(int*)(club + 8), u); return 1; }
void f1d_daily(void) { if (!g_f1d_on || !g_fm_on || g_load_pending || g_f1d_day == g_day_seq) return; g_f1d_day = g_day_seq; unsigned char* t = VA(0xFDA046); int doy = *(unsigned short*)t, yr = *(unsigned short*)(t + 2), j1 = 181 + (t[4] ? 1 : 0), n = 0; if (doy < 121 || doy >= j1 - 1 || yr < 1901 || yr > 2199 || g_season_year < 1901) return;
    unsigned char** v = tbl_vec(9, &n); static fm_p_t* c; int k = 0; if (!c && !(c = calloc(300, sizeof *c))) return; if (!v) return; if (n > FM_PID) n = FM_PID;
    for (int i = 0; i < n && k < 300; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x84) || P[0x77] != 0xB || *(int*)(P + 8) != i || !f1d_want(P)) continue; unsigned char *cur = *(unsigned char**)(P + 0x34), *lc = 0, *pd = *(unsigned char**)(P + 0x24); if (cur && club_is_nhl(cur)) continue; unsigned char* rc = rights_club(P, *(unsigned char**)VA(0xF7FA1C));
        if (rc && (!readable(rc, 0x258) || !club_is_nhl(rc))) rc = 0; if (!ev_free(P) && !(rc && f1d_amat(cur))) continue; if (*(unsigned short*)(P + 0x6B) > 1900 && rc) continue;   /* a restricted free agent: market.inc and the qualifying offers */
        if (!rc) { int nc = 0; unsigned char** cv = tbl_vec(6, &nc); if (!cv || fm_last(i, cv, nc, &lc) < 0 || !lc || club_is_nhl(lc) || !yk_na(lc)) continue; }
        fm_p_t* q = &c[k++]; memset(q, 0, sizeof *q); q->P = P; q->pid = i; q->age = person_age(P); q->ca = *(short*)(pd + 12); q->g = (short)ro_group(pd); q->last = -1; q->share = cm_value_share(P); q->rights = rc ? *(int*)(rc + 8) : -1; if (q->g < 0 || q->g > 2) k--; }
    if (!k) return;
    /* the books of the clubs, without touching what fm_daily compares from week to week */
    size_t sz = sizeof g_fm_own + sizeof g_fm_last + sizeof g_fm_end; char* keep = malloc(sz); if (!keep) return; memcpy(keep, g_fm_own, sizeof g_fm_own); memcpy(keep + sizeof g_fm_own, g_fm_last, sizeof g_fm_last); memcpy(keep + sizeof g_fm_own + sizeof g_fm_last, g_fm_end, sizeof g_fm_end); int day = g_fm.day; fm_scan(-1, 0);
    memcpy(g_fm_own, keep, sizeof g_fm_own); memcpy(g_fm_last, keep + sizeof g_fm_own, sizeof g_fm_last); memcpy(g_fm_end, keep + sizeof g_fm_own + sizeof g_fm_last, sizeof g_fm_end); free(keep);
    int cap, flo, mn, elc, Y = g_season_year; fin_schedule(Y < 2026 ? 2026 : Y, &cap, &flo, &mn, &elc);
    for (int i = 0; i < k && g_fm_cn; i++) { fm_p_t* q = &c[i]; if (hash3((unsigned)q->pid, (unsigned)g_day_seq, 41) % 100 >= (q->rights >= 0 ? 30u : 20u)) continue; int bi = -1; double bs = -1e9;
        for (int j = 0; j < g_fm_cn; j++) { fm_c_t* f = &g_fm_c[j]; if (!f->ai || f->ctr + f->pend >= (q->rights >= 0 ? 49 : 47) || (q->rights >= 0 && f->cid != q->rights)) continue; int r = 0, tot = f->tot[q->g] < 64 ? f->tot[q->g] : 64; while (r < tot && f->ca[q->g][r] > q->ca) r++; if (q->rights < 0 && tot >= FM_ALL[q->g]) continue;
            double s = -r + 0.5 * (FM_ALL[q->g] - tot) + 4 * cm_u(q->pid, f->cid, 58 + Y); if (s > bs) { bs = s; bi = j; } }
        if (bi < 0) continue; fm_c_t* f = &g_fm_c[bi]; if (((ev_find_fn)VA(0x6B6390))(ev_cm(), 0, q->pid, f->cid)) continue; int r = 0; while (r < f->tot[q->g] && r < 64 && f->ca[q->g][r] > q->ca) r++; g_fm_amat = q->rights >= 0; int c4 = g_fm.chk[4], c5 = g_fm.chk[5], ok = fm_offer(q, f, r < FM_REG[q->g] - 1 ? 3 : 4, elc * 1.3 > mn * 1.6 ? elc * 1.3 : mn * 1.6); g_fm_amat = 0;
        if (g_log && g_f1d_n++ < 900) fprintf(g_log, "FIRSTDEAL %s day=%d pid=%d age=%d ca=%d club=%d rights=%d contracts=%d%s\n", ok ? "offer" : "no offer", doy, q->pid, q->age, q->ca, f->cid, q->rights, f->ctr, ok ? "" : g_fm.chk[4] > c4 ? " (under a deal elsewhere)" : g_fm.chk[5] > c5 ? " (not to be approached)" : ""); }
    g_fm.day = day; }
static void f1d_install(void) { static int done; if (done || !g_ini[0]) return; done = 1; g_f1d_on = GetPrivateProfileIntA("free_agency", "first_deals", 1, g_ini) != 0; logf_("first NHL deals for men who are ready: %d", g_f1d_on); }

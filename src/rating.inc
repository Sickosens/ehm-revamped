/* v1.00 match rating: credit the defensive work the engine does not measure (MATCH_RATING_MAP.md).
   Stock: every skater pays for ice time, only scoring-type events win it back, PK minutes / quiet shifts / 2D takeaways are worth nothing, so a
   good shutdown player ends most nights at 6.3 (= 6). The credit is worked out once, at the end of the match and before the three stars:
     - goals against while he was on the ice at even strength, against what is normal for his minutes
     - penalty-kill minutes, blocks (quick sim), takeaways (2D), part of the ice-time cost of heavy minutes
     - unrecorded defensive shifts: his defensive skills this game against the average skater IN THIS GAME (so it is zero-sum and fits any league)
   all weighed by position and Defensive Role; it shrinks for players who scored, so stars are not inflated. [rating] defensive_credit=1 */
static int g_rat_on = 1, g_rt_pct = 100; static unsigned g_rt_games; typedef int (__fastcall *stars_fn)(void*);
static struct { unsigned n; double w0, w1; } g_rt_s[6];   /* D: def / two-way / off, F: def / two-way / off */
#define RS(p, n) ((int)*((unsigned char*)(p) + 0x764 + (n)))
static double rt_def(unsigned char* p) { short* t = (short*)(p + 0x7F0); double v = (1.3 * t[15] + 1.1 * t[17] + t[22] + 0.7 * t[23] + 0.9 * t[24]) / 5.0; short* m = (short*)(p + 0x704); (void)m; return v; }
static void rating_credit(unsigned char* eng) { int ax = adv_active();
    if (!g_rat_on) return;
    if (!eng || !readable(eng, 0x2610)) return; unsigned char* pl[40]; double df[40]; int n = 0; double sum = 0; int quick = eng[0x2600] != 0;
    for (int t = 0; t < 2; t++) { unsigned char* tm = *(unsigned char**)(eng + 0x24F8 + 4 * t); if (!tm || !readable(tm, 0x24)) return; unsigned char* sk = *(unsigned char**)(tm + 0x20); if (!sk || !readable(sk, 20 * 0x828)) return;
        for (int i = 0; i < 20; i++) { unsigned char* p = sk + i * 0x828; if (p[0x665] == 0xFF || (*(unsigned short*)(p + 0x66A) & 1)) continue; int toi = RS(p, 0x0E) + RS(p, 0x10) + RS(p, 0x12); if (toi < 3 || n >= 40) continue; pl[n] = p; df[n] = rt_def(p); sum += df[n]; n++; } }
    if (n < 20) return; double avg = sum / n; if (avg < 40) return; g_rt_games++;
    int seed = *(unsigned short*)(eng + 0x17d0) + 400 * *(unsigned short*)(eng + 0x17d2);
    for (int k = 0; k < n; k++) { unsigned char* p = pl[k]; short* w = (short*)(p + 0x680); int isd = (*(unsigned short*)(p + 0x66A) & 2) != 0, of = p[0x726], dr = p[0x727]; if (of > 20) of = 20; if (dr > 20) dr = 20;
        double es = RS(p, 0x0E) + RS(p, 0x0F) / 60.0, pp = RS(p, 0x10), sh = RS(p, 0x12) + RS(p, 0x13) / 60.0, toi = es + pp + sh; int ga = RS(p, 0x0C), gf = RS(p, 0x0B);
        double wd = (isd ? 1.0 : 0.8) * (0.5 + dr / 40.0), c = 0;
        c += (quick ? (ax ? 150.0 : 300.0) : 120.0) * (0.040 * es - (quick ? ga : 0.0)) * wd;            /* 2D already charges goals against, the quick sim charges nobody */
        if (quick) c += (ax ? 55.0 : 110.0) * (gf - 0.040 * es);                                         /* and credits nobody for goals for */
        c += 24.0 * (sh > 8 ? 8 : sh) * wd;
        c += quick ? 105.0 * (RS(p, 0x21) > 5 ? 5 : RS(p, 0x21)) : 230.0 * (RS(p, 0x26) > 4 ? 4 : RS(p, 0x26)); if (!quick) c -= 70.0 * RS(p, 0x27);
        double q = (df[k] - avg) / (0.16 * avg); if (q > 2) q = 2; if (q < -2) q = -2;     /* quiet stops: skill against the game's average, with night-to-night noise */
        double nz = ((hash3(*(int*)(p + 0x50), seed, 61) & 1023) + (hash3(*(int*)(p + 0x50), seed, 62) & 1023)) / 1023.0 - 1.0;
        c += es * ((ax ? 5.0 : 11.0) * q + 9.0 * nz) * wd;
        double over = toi - (isd ? 17 : 14); if (over > 0) c += over * (quick ? (isd ? 22 : 28) : (*(unsigned short*)(p + 0x66A) == 0x24 ? 75 : 45)) * (0.4 + dr / 33.0); /* heavy minutes are trust, not a fault */
        if (!quick && *(unsigned short*)(p + 0x66A) == 0x24) c += 45.0 * toi;              /* 2D charges centres 150 a minute, wings 90 */
        double off = RS(p, 0) * 0.9 + RS(p, 1) * 0.75; if (c > 0) { double f = 1.0 - off / 3.0; c *= f < 0.3 ? 0.3 : f; }
        c = c * g_rt_pct / 100.0; if (c > 1300) c = 1300; if (c < -700) c = -700; if (*w >= 7500 && c > 250) c = 250;
        int v = *w + (int)c; if (v > 10000) v = 10000; if (v < 0) v = 0; int b = (isd ? 0 : 3) + (dr >= of + 4 ? 0 : of >= dr + 4 ? 2 : 1); g_rt_s[b].n++; g_rt_s[b].w0 += *w; g_rt_s[b].w1 += v; *w = (short)v; }
    if (g_log && g_rt_games % 500 == 0) { static const char* nm[6] = { "D-def", "D-two", "D-off", "F-def", "F-two", "F-off" }; fprintf(g_log, "RATSTAT games=%u quick=%d", g_rt_games, quick); for (int i = 0; i < 6; i++) if (g_rt_s[i].n) fprintf(g_log, " %s n=%u %.2f->%.2f", nm[i], g_rt_s[i].n, g_rt_s[i].w0 / g_rt_s[i].n / 1000, g_rt_s[i].w1 / g_rt_s[i].n / 1000); fputc('\n', g_log); } }
void camp_end(unsigned char* eng); void coachmind_end(unsigned char* eng); void systems_end(unsigned char* eng); void staffadvice_end(unsigned char* eng); void usage_end(unsigned char* eng); void fightstat_end(unsigned char* eng);
static int __fastcall rating_wrap(void* eng) { rating_credit((unsigned char*)eng); systems_end((unsigned char*)eng); staffadvice_end((unsigned char*)eng); usage_end((unsigned char*)eng); fightstat_end((unsigned char*)eng); { void rivalry_end(unsigned char* eng); rivalry_end((unsigned char*)eng); } adv_rating((unsigned char*)eng); stat2_end((unsigned char*)eng); camp_end((unsigned char*)eng); coachmind_end((unsigned char*)eng); staffrole_end((unsigned char*)eng); return ((stars_fn)VA(0xAE9220))(eng); }
static void rating_install(void) { if (!g_ini[0] || !(g_rat_on = GetPrivateProfileIntA("rating", "defensive_credit", 1, g_ini))) { g_rat_on = 0; logf_("defensive rating credit: off"); } g_rt_pct = GetPrivateProfileIntA("rating", "pct", 100, g_ini); if (g_rt_pct < 0 || g_rt_pct > 200) g_rt_pct = 100;
    int ok = patch_call((unsigned char*)g_exe_base, 0x6EAF03, 0x6E9220, (void*)rating_wrap, "match rating credit before the three stars"); logf_("match rating: defensive work counts: %s", ok ? "OK" : "FAILED"); }

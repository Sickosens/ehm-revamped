/* ---- whistle.inc (v2.77): how much a referee lets go in a big game.
   Real NHL: over a whole playoff year there are as many power plays as in the season or a few more, most of them in the first round, fewer in the later rounds; what changes is the end of a close game. So:
     playoffs         a few contacts more are let go, a little more with every round (by the date, 18 April to 20 June)
     third period     one goal or none between them: from the 10th minute on some, in the last five minutes and in overtime about half. In the season the same with less, more in the race for the playoffs and between rivals
   Only the engine's own small calls. What dirty.inc has seen (slashes to the head, hits from behind, a man who is hurt) is punished as always, and so are too many men and the puck over the glass.
   Asked once for each contact that would go to the referee (pest_judge). [playoffs] let_go_pct=100, 0 = off */
static float rw_share(int po, int per, int min, int diff, int doy, int big, int* seg) { float p = 0, q = 0; *seg = 0; if (diff < 0) diff = -diff;
    if (po) { float k = (doy - 108) / 62.0f; p = .02f + .07f * (k < 0 ? 0 : k > 1 ? 1 : k); }
    if (diff <= 1 && per >= 3) { if (per > 3 || min >= 15) { *seg = 2; q = po ? .50f : big ? .32f : .20f; } else if (min >= 10) { *seg = 1; q = po ? .25f : big ? .15f : .08f; } }
    return 1 - (1 - p) * (1 - q); }
static int rw_lets(unsigned char* foul) { if (g_rw_pct <= 0 || !g_game_detailed || !readable(foul, 0x750)) return 0; unsigned char* e = *(unsigned char**)(foul + 0x24); if (e != foul - 0x1874 || !readable(e, 0x2600) || e[0x2600]) return 0; pctx_t* c = pest_ctx(e); if (!c) return 0; int doy = *(unsigned short*)(e + 0x17d0), seg, po = c->po != 0;
    float p = rw_share(po, e[0x1739], e[0x1735], pest_score_of(e, 0) - pest_score_of(e, 1), doy, e[0x1807] || (doy >= 45 && doy <= 112), &seg) * g_rw_pct / 100.0f; if (p > .85f) p = .85f; g_rw[po].look[seg]++; if (rnd(10000) >= (unsigned)(p * 10000)) return 0; g_rw[po].let[seg]++; return 1; }

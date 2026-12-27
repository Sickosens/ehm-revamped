/* ---- who is left alone (out/FIGHTFEAR1_MAP.md) ----
   The better a man fights, the less an ordinary man chirps at him, hits him late, jumps him, asks him or says yes to him. Men of his own class still do. His team-mates are left alone a little more while he is dressed.
   Very brave or very hot-headed men are the exception. Somebody who did something dirty tonight has earned it: then the old rules hold.
   Toughness here = Fighting as it stands in this match + what the last months of fights say (won, lost, how many; mem_rec.flags of the fight: 0x10 the first man won, 0x20 the other one; not .pad, that belongs to replay.inc).
   How ready a man is to start one = Aggression, how hot-headed he is (Temperament) and Fighting together, for everybody in every league. The engine itself looks at the first and the last only.
   Also here: a man who cannot fight (Fighting under about 6) seldom starts one, a star says yes less often. Aggression alone does not make a fighter.
   The number of fights in a league stays with fightstat.inc; two heavyweights say yes to each other more often, so that fewer other fights do not mean fewer fights.
   [fights] fear=1 fear_pct=100 (0..150) own_class_pct=30 tendency_pct=100 (0 = Temperament does not count).   Log FEAR once every 200 games. Include after pest.inc's a20 is known (before dirty.inc) */
static int g_ff_on, g_ff_pct = 100, g_ff_own = 30, g_ff_ten = 100; static unsigned g_ff_c[12];   /* 0 looks, 1 no eye for him, 2 yes taken back, 3 own class says yes, 4 chirps left out, 5 jumps left out, 6 non-fighter lets it be, 7 star lets it be, 8 late plays looked at, 9 weight taken, 10 not the type */
static float ff_cl(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float ff_a(void* p, int off) { return ff_cl((PS(p, off) / 20.0f - 5) / 20.0f, 0, 1); }
/* 0..1 how ready he is: an average NHL man .35, an enforcer .8 */
static float ff_will(void* p) { return 0.40f * ff_a(p, 0x710) + 0.30f * (1 - ff_a(p, 0x714)) + 0.30f * ff_a(p, 0x6fe); }
/* games nobody watches: the engine's willingness of this match, turned by the Temperament. fightstat.inc fg_prep */
static void ff_quick(unsigned char* p) { if (!g_ff_on || !g_ff_ten) return; short* w = (short*)(p + 0x716); float x = 1 + g_ff_ten / 100.0f * (0.7f - ff_a(p, 0x714)), v = *w * ff_cl(x, 0.5f, 1.6f); if (*w > 0) *w = (short)(v > 900 ? 900 : v); }
/* calm men and men who cannot fight start fewer: 164 NHL games had .21 instead of .28. Those who are the type think of it more often, so that a league keeps its number. fightstat.inc fg_go */
static double ff_go(void) { return g_ff_on ? 1 + 0.30 * g_ff_ten / 100.0 : 1; }
/* won and lost in the months the memory keeps, -1..1 with few fights near 0; n = how many */
static float ff_record(int id, int* n) { int w = 0, l = 0; *n = 0; if (id <= 0 || !g_heat_on) return 0; for (int i = 0; i < g_mem.n; i++) { const mem_rec* r = &g_mem.r[i]; if (r->type != MT_FIGHT || (r->actor != id && r->victim != id)) continue; (*n)++; if (r->flags & 0x30) { if (!(r->flags & 0x20) == (r->actor == id)) w++; else l++; } } return (float)(w - l) / (w + l + 4); }
static struct { int id; unsigned at; float t; } g_ff_h[64];   /* the walk through the memory is asked once for a man and some events, not for every look */
static float ff_tough(void* p) { float f = ff_a(p, 0x6fe); int id = person_id(p), n; if (f < 0.45f || id <= 0) return f; unsigned k = (unsigned)id & 63; if (g_ff_h[k].id != id || g_game_events - g_ff_h[k].at > 3000) { float r = ff_record(id, &n); g_ff_h[k].id = id; g_ff_h[k].at = g_game_events; g_ff_h[k].t = ff_cl(0.12f * r + 0.015f * (n > 6 ? 6 : n), -0.08f, 0.16f); } return ff_cl(f + g_ff_h[k].t, 0, 1.1f); }
/* 0..1: how much p would rather have nothing to do with o */
static float ff_fear(void* p, void* o) { if (!g_ff_on || !p || !o) return 0; float t = ff_tough(o), gap = t - ff_tough(p); if (t < 0.55f || gap < 0.14f) return 0;
    float nerve = ff_cl(0.55f * ff_cl((ff_a(p, 0x708) - 0.85f) / 0.15f, 0, 1) + 0.55f * ff_cl((0.42f - ff_a(p, 0x714)) / 0.25f, 0, 1), 0, 0.75f);
    return ff_cl(ff_cl((gap - 0.10f) / 0.30f, 0, 1) * ff_cl((t - 0.45f) / 0.25f, 0, 1) * (1 - nerve) * g_ff_pct / 100.0f, 0, 0.97f); }
/* 0..1: the toughest man on the bench of this side */
static struct { unsigned char* e; int side; unsigned at; float v; } g_ff_gh[2];   /* these three belong to one match: in RPV of replay.inc */
static float ff_guard(unsigned char* e, int side) { int s = side != 0; if (g_ff_gh[s].e == e && g_game_events - g_ff_gh[s].at < 400) return g_ff_gh[s].v; float b = 0; unsigned char* T = *(unsigned char**)(e + 0x24F8 + 4 * s); unsigned char* sk = T && readable(T, 0x24) ? *(unsigned char**)(T + 0x20) : 0;
    if (sk && readable(sk, 20 * 0x828)) for (int i = 0; i < 20; i++) { unsigned char* p = sk + i * 0x828; if (p[0x665] == 0xFF) continue; float t = ff_a(p, 0x6fe); if (t > b) b = t; } g_ff_gh[s].e = e; g_ff_gh[s].side = s; g_ff_gh[s].at = g_game_events; g_ff_gh[s].v = ff_cl((b - 0.65f) / 0.30f, 0, 1); return g_ff_gh[s].v; }
/* what is left of the wish to do something to vic: his own fists, and a little the big man on his bench */
static float ff_shy(void* off, void* vic) { if (!g_ff_on || !off || !vic) return 1; unsigned char* e = *(unsigned char**)((char*)vic + 0x24); float x = 1 - 0.85f * ff_fear(off, vic); if (ff_tough(off) < 0.6f && readable(e, 0x2600)) x *= 1 - 0.12f * g_ff_pct / 100.0f * ff_guard(e, PB(vic, 0x664)); return x < 0.05f ? 0.05f : x; }
/* H_FIGHT_DECIDE, nobody has asked him: an ordinary man has no eye for the one everybody leaves alone. The engine has the rule itself: who is not brave (under 300) does not pick a man over 1.5 times his own Fighting. For this one look he is not brave. It is taken back before the next event */
static void* g_ff_pl; static short g_ff_set, g_ff_orig;
static void ff_restore(void) { if (g_ff_pl) { if (readable(g_ff_pl, 0x800) && *(short*)((char*)g_ff_pl + 0x708) == g_ff_set) *(short*)((char*)g_ff_pl + 0x708) = g_ff_orig; g_ff_pl = 0; } }
/* the bar is the match's own: mean readiness and mean Fighting of the skaters of both teams. With one bar for all, made for the NHL, nobody in a gentle league was the type (ECHL: .13 fights a game, real .49) */
static struct { unsigned char* e; unsigned at; float w, f; } g_ff_mh;
static void ff_mean(unsigned char* e, float* w, float* f) { if (g_ff_mh.e != e || g_game_events - g_ff_mh.at > 2000) { float a = 0, b = 0; int n = 0; for (int t = 0; t < 2; t++) { unsigned char* T = *(unsigned char**)(e + 0x24F8 + 4 * t); unsigned char* sk = T && readable(T, 0x24) ? *(unsigned char**)(T + 0x20) : 0; if (!sk || !readable(sk, 20 * 0x828)) continue; for (int i = 0; i < 20; i++) { unsigned char* p = sk + i * 0x828; if (p[0x665] == 0xFF || (p[0x66a] & 1)) continue; a += ff_will(p); b += ff_a(p, 0x6fe); n++; } }
        g_ff_mh.e = e; g_ff_mh.at = g_game_events; g_ff_mh.w = n ? a / n : 0.35f; g_ff_mh.f = n ? b / n : 0.24f; } *w = g_ff_mh.w; *f = g_ff_mh.f; }
/* 1 = he lets it be */
static int ff_look(void* pl, int fresh) { if (!g_ff_on || !readable(pl, 0x800) || (PB(pl, 0x66a) & 1)) return 0; unsigned char* e = *(unsigned char**)((char*)pl + 0x24); if (!readable(e, 0x2600)) return 0; g_ff_c[0]++;
    float gm = g_fight_go > 100 ? 100.0f / g_fight_go : 1;   /* a league that has to fight more than it does (fightstat.inc): these two rules step back */
    float mw, mf; ff_mean(e, &mw, &mf); if (!fresh && ff_a(pl, 0x6fe) < ff_cl(mf, 0, 0.24f) && rnd(100) < (unsigned)(gm * 70 * g_ff_pct / 100)) { g_ff_c[6]++; return 1; }
    if (!fresh && rnd(100) < (unsigned)(gm * 0.85f * g_ff_ten * ff_cl((ff_cl(mw + 0.22f, 0.30f, 0.58f) - ff_will(pl)) / 0.38f, 0, 1))) { g_ff_c[10]++; return 1; }
    float b = 0; int t = PB(pl, 0x664); for (int i = 1; i < 6; i++) { void* o = *(void**)((char*)e + 0x24c8 + 0x18 * (t ? 0 : 1) + 4 * i); if (!readable(o, 0x800) || (PB(o, 0x66a) & 1)) continue; float f = ff_fear(pl, o); if (f > b) b = f; }
    short* br = (short*)((char*)pl + 0x708); if (!fresh && b > 0 && *br >= 300 && !g_ff_pl && rnd(1000) < (unsigned)(1000 * b)) { g_ff_pl = pl; g_ff_orig = *br; g_ff_set = 290; *br = 290; g_ff_c[1]++; } return 0; }
/* ask_wrap: pl has asked tg, the engine has decided. own = tg did something tonight */
static void ff_answer(void* pl, void* tg, int own) { if (!g_ff_on) return; void** yes = (void**)((char*)tg + 0x694); float ft = ff_tough(tg), fp = ff_tough(pl);
    if (*yes == pl) { float f = ff_fear(tg, pl) * (own ? 0.2f : 0.45f);   /* a proud man often goes all the same: with the whole fear 13 of 48 fights fell away and the league stood at .21 a game */ if (rnd(1000) < (unsigned)(1000 * f)) { *yes = 0; g_ff_c[2]++; return; } if (!own && ft < 0.4f && pl_protected(tg) && rnd(100) < (unsigned)(60 * g_ff_pct / 100)) { *yes = 0; g_ff_c[7]++; } return; }
    float d = ft - fp; if (!*yes) g_ff_c[11]++; if (!*yes && ft >= 0.5f && fp >= 0.5f && d < 0.25f && d > -0.25f && !PB(tg, 0x78e) && !PB(pl, 0x78e) && rnd(100) < (unsigned)g_ff_own) { *yes = pl; g_ff_c[3]++; } }
/* fightstory.inc fl_over: who won */
static void ff_won(int w, int l, int draw) { if (draw) return; for (int i = g_mem.n - 1, k = 0; i >= 0 && k < 40; i--, k++) { mem_rec* r = &g_mem.r[i]; if (r->type != MT_FIGHT || (r->flags & 0x30) || !((r->actor == w && r->victim == l) || (r->actor == l && r->victim == w))) continue; r->flags |= r->actor == w ? 0x10 : 0x20; g_ff_h[(unsigned)w & 63].id = g_ff_h[(unsigned)l & 63].id = 0; return; } }
static void ff_stat(void) { static unsigned n; if (!g_ff_on || !g_log || ++n % 200) return; fprintf(g_log, "FEAR games=%u looks=%u no eye for him=%u yes taken back=%u own class=%u chirps out=%u jumps out=%u cannot fight=%u star=%u not the type=%u late plays=%u weight kept=%.3f\n", n, g_ff_c[0], g_ff_c[1], g_ff_c[2], g_ff_c[3], g_ff_c[4], g_ff_c[5], g_ff_c[6], g_ff_c[7], g_ff_c[10], g_ff_c[8], g_ff_c[8] ? 1 - g_ff_c[9] / 1000.0 / g_ff_c[8] : 1); }
static void fightfear_install(void) { g_ff_on = g_ini[0] && GetPrivateProfileIntA("fights", "fear", 1, g_ini) != 0; int x = g_ini[0] ? GetPrivateProfileIntA("fights", "fear_pct", 100, g_ini) : 100; g_ff_pct = x < 0 ? 0 : x > 150 ? 150 : x; x = g_ini[0] ? GetPrivateProfileIntA("fights", "own_class_pct", 30, g_ini) : 30; g_ff_own = x < 0 ? 0 : x > 100 ? 100 : x; x = g_ini[0] ? GetPrivateProfileIntA("fights", "tendency_pct", 100, g_ini) : 100; g_ff_ten = x < 0 ? 0 : x > 100 ? 100 : x; if (!g_ff_pct) g_ff_on = 0; logf_("feared fighters are left alone: %s, %d%%, own class %d%%", g_ff_on ? "on" : "off", g_ff_pct, g_ff_own); }

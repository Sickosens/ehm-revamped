/* ---- what led to the fight, and who answers (out/FIGHTLEAD1_MAP.md) ----
   1. The highlight list (eng+0x2990: start ms, end ms, type) is made while the engine plays ahead. A fight's clip there began 10 seconds back, whatever the reason. Now it begins with the reason that the text gives
      (fightstory.inc fl_why: the same record, so picture and words agree): up to 40 seconds of play before the fight = one clip; longer ago or in another period = a clip of its own at its place in the game, and at the
      fight a small label "From 12:34 of the 1st"; an earlier game = the label "From an earlier game" beside the line that tells it. No incident: the scrum it grew out of, or the faceoff it was dropped after.
   2. Somebody did something to a team-mate tonight: the one who goes to see him is the man for it, tough or a veteran, and not whoever is asked first. The fear rule of fightfear.inc counts. No such man on the ice
      = nobody for now, a later shift will do. He who was hit may go himself when he is no worse. How many fights there are is not touched here.
   [highlights] fight_lead=1   [fights] answer=1.   Needs fightfear.inc (fightfear1.diff) before it; fe_t stands at inc_t. */
#include "view2d_api.h"
static int hq_spoils(void); static int hq_live(const void* E); static void hq_show(void* e, int lab); static void hq_who(void* e, int lab, int a, int b); static void hq_what(const char* t); static int hq_kind(int ev); static void hq_want(unsigned char* e, int type, int post, int lead);   /* clips.inc */
static int person_age(unsigned char* p);
static int fe_age(void* pl) { unsigned* st = staff_of(pl); return readable(st, 0x84) ? person_age((unsigned char*)st) : 27; }
static int g_fe_on = 1, g_fe_ans = 1, g_fe_log; static unsigned g_fe_n[8];   /* 0 one clip, 1 clip of its own, 2 scrum, 3 faceoff, 4 earlier game, 5 nothing, 6 looks left to another man, 7 looks taken */
/* a clip from s to t. What it touches becomes part of it */
static void fe_clip(unsigned char* e, int s, int t, int type) { if (hq_live(e)) { int c = *(int*)(e + 0x1730); if (t >= c - 500) hq_want(e, type, 0, c - s); return; } if (!readable(e, 0x2A00) || *(int*)(e + 0x2998) < 0 || e[0x2600] || *(int*)(e + 0x299C)) return; if (s < 0) s = 0; if (t < s) return; int n = *(int*)(e + 0x2994), *L = *(int**)(e + 0x2990);
    if (!L || n >= *(int*)(e + 0x2998)) {   /* no room: the engine makes it (10 more) when it adds one; a clip far behind the end, taken off again */
        int c = *(int*)(e + 0x1730); *(int*)(e + 0x1730) = 0x20000000; ((void (__fastcall*)(void*, void*, int))((char*)g_exe_base + 0x6E8500))(e, 0, 3); *(int*)(e + 0x1730) = c; int m = *(int*)(e + 0x2994); L = *(int**)(e + 0x2990); if (m != n + 1 || !L) return; *(int*)(e + 0x2994) = n; }
    if (n < 0 || n >= *(int*)(e + 0x2998) || !readable(L, (unsigned)(n + 1) * 12)) return; int i = 0; while (i < n && L[3 * i + 1] < s) i++; int j = i;
    while (j < n && L[3 * j] <= t) { char k = (char)L[3 * j + 2]; if (L[3 * j] < s) s = L[3 * j]; if (L[3 * j + 1] > t) t = L[3 * j + 1]; if (k == 0 || k == 4) type = k; j++; }
    if (j == i) { memmove(L + 3 * (i + 1), L + 3 * i, (unsigned)(n - i) * 12); n++; } else if (j > i + 1) { memmove(L + 3 * (i + 1), L + 3 * j, (unsigned)(n - j) * 12); n -= j - i - 1; }
    L[3 * i] = s; L[3 * i + 1] = t; L[3 * i + 2] = type; *(int*)(e + 0x2994) = n; }
static void fe_label(void* who, const char* s) { int id = scene_push(V2_CHIRP, who, 0, V2_AUTO, V2_AUTO, 3500, V2F_NOHOLD); if (id > 0) scene_text(id, s); }
/* at the start of a fight, before the engine's own clip is added (that one takes over the start of ours). t = when the reason happened (ms < 0: no moment known), old = the reason lies in an earlier game */
static void fe_lead(void* eng, const char* pool, const fe_t* t, int old, void* who, const fe_t* scrum, const fe_t* fo, int log) { if (!g_fe_on) return; unsigned char* e = (unsigned char*)eng; fe_t now = fe_now(eng); int k = 5, d = t->ms >= 0 ? now.ms - t->ms : -1;
    if (d >= 0 && d <= 40000 && t->per == now.per) { k = 0; fe_clip(e, t->ms - 4000, now.ms, 2); }
    else if (d >= 0) { static const char* P[4] = { "1st", "2nd", "3rd", "overtime" }; k = 1; fe_clip(e, t->ms - 4000, t->ms + 3000, 2); char s[32]; snprintf(s, sizeof s, "From %d:%02d of %s%s", t->mn, t->sc, t->per >= 4 ? "" : "the ", P[t->per >= 1 && t->per <= 3 ? t->per - 1 : 3]); fe_label(who, s); }
    else if (old) { k = 4; fe_label(who, "From an earlier game"); }
    else if (scrum->ms >= 0 && scrum->per == now.per && now.ms - scrum->ms <= 25000) { k = 2; fe_clip(e, scrum->ms - 5000, now.ms, 2); }
    else if (fo->ms >= 0 && fo->per == now.per && now.ms - fo->ms <= 25000) { k = 3; fe_clip(e, fo->ms - 1000, now.ms, 2); }
    g_fe_n[k]++; if (g_log && (g_fe_log || log)) { static const char* K[6] = { "one clip", "two clips", "scrum", "faceoff", "earlier game", "plain" }; int n = *(int*)(e + 0x2998) >= 0 ? *(int*)(e + 0x2994) : -1; fprintf(g_log, "FLLEAD %s %s at=%d cause=%d clips=%d\n", K[k], pool ? pool : "-", now.ms, t->ms, n); } }
/* 0..1: how much he is the one to see to it */
static float fe_man(void* p, void* off, int vic) { float f = ff_a(p, 0x6fe), age = (float)fe_age(p), v = 0.42f * f + 0.16f * ff_a(p, 0x710) + 0.12f * (1 - ff_a(p, 0x714)) + 0.14f * ff_a(p, 0x708) + 0.16f * ff_cl((age - 22) / 10.0f, 0, 1);
    if (pl_protected(p) && f < 0.5f) v -= 0.2f; if (PB(p, 0x78e)) v -= 0.12f; if (person_id(p) == vic) v += 0.05f; return v * (1 - 0.8f * ff_fear(p, off)); }
/* may p look at the man who did it? No dice. later = the first chance has gone by: then the best of those out there is good enough */
static int fe_may(void* p, void* off, int vic, int later) { if (!g_fe_ans || !readable(p, 0x800) || !readable(off, 0x800)) return 1; unsigned char* e = *(unsigned char**)((char*)p + 0x24); int t = PB(p, 0x664) ? 1 : 0; float me = fe_man(p, off, vic), best = 0;
    for (int i = 1; i < 6; i++) { void* c = *(void**)(e + 0x24c8 + 0x18 * t + 4 * i); if (c == p || !readable(c, 0x800) || (PB(c, 0x66a) & 1)) continue; float v = fe_man(c, off, vic); if (v > best) best = v; }
    int ok = me >= best - 0.03f && me >= (later ? 0.28f : 0.36f); g_fe_n[ok ? 7 : 6]++; return ok; }
static void fightlead_install(void) { g_fe_on = !g_ini[0] || GetPrivateProfileIntA("highlights", "fight_lead", 1, g_ini) != 0; g_fe_ans = !g_ini[0] || GetPrivateProfileIntA("fights", "answer", 1, g_ini) != 0; logf_("fights: the clip begins with the reason %s, tough men and veterans answer %s", g_fe_on ? "on" : "off", g_fe_ans ? "on" : "off"); }

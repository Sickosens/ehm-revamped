/* Sim speed, part "new game": record_config.cfg at the start of a new career (0x96ED90, called at 0x89DB6C; one line = 0x96F020). A mod's file has 2,400 lines (the game's own 30) and each took 0.2 s, 8 minutes in all, because every line walked through
   - all people of the database for a man of that name (0x8CC9E0, the call at 0x96F164). His record is never used: the engine throws the answer away. The search only compares, so it is left out;
   - all first names (0x9D23B0, at 0x96F1A5) and all last names (0x9D2700, at 0x96F1BC), each copied and turned into narrow letters first. Now each list is read once and an answer is looked up; the first name that is the same to the letter counts, as before;
   - all clubs (0x8CC690, at 0x96F1DC) and competitions (0x8CC850, at 0x96F618), without looking at capitals and accents (0xC714F0: every letter through 0xC70FD0, the trade mark sign left out). Here too each list is read once, with the engine's own function for a letter.
   Nothing adds or renames anybody while the file is read; if a list changes its place or length all the same, everything kept is forgotten. All memory is given back when the file is done.
   The box "Parsing record_config.cfg - line N" is drawn at most every redraw_ms, like the others (speed_wait.inc).
   ini [speed] records=1; records_verify=1 = the engine answers every time as well and a difference is logged */
typedef struct { unsigned h; int i, next; } sng_e;
typedef struct { int off, n, on; unsigned vt; unsigned char** v; int* head; sng_e* e; } sng_t;
#define SNG_B 65536
#define SNG_M 4096
static sng_t g_sng[2] = { { 0x6C, 0, 0, 0xEEB65C }, { 0x70, 0, 0, 0xEEB930 } };
static int g_sng_in, g_sng_ver; static unsigned g_sng_q[5], g_sng_bad, g_sng_t; static void *g_sng_go[2], *g_sng_memo[2]; static ix_any_fn g_sng_o;
static unsigned char** sng_vec(int off, int* n) { unsigned char* t = SH_P(*(unsigned char**)VA(0xF815B0), off); unsigned char** q = *(unsigned char***)(t + 8); *n = (int)((unsigned char**)q[1] - (unsigned char**)q[0]); return (unsigned char**)q[0]; }
/* the text the engine compares (0xBD4BA0): the low byte of each letter; a text without the mark 1 in front is narrow already. l = letters, step = 1 or 2 bytes */
static const unsigned char* sng_text(const unsigned char* name, int* l, int* step) { const unsigned char* h = SH_P(name, 0x10); if (h && h[0] == 1) { *l = SH_I(h, 0) >> 8; *step = 2; return h + 4; } *step = 1; *l = h ? (int)strlen((const char*)h) : 0; return h; }
static unsigned sng_hash(const unsigned char* s, int l, int step) { unsigned h = 2166136261u; for (int i = 0; i < l && s[i * step]; i++) h = (h ^ s[i * step]) * 16777619u; return h ^ h >> 15; }
static int sng_same(const unsigned char* name, const unsigned char* s) { int l, k; const unsigned char* t = sng_text(name, &l, &k); int i = 0; for (; i < l && t[i * k]; i++) if (s[i] != t[i * k]) return 0; return s[i] == 0; }
static void sng_drop(sng_t* t) { free(t->head); free(t->e); t->head = 0; t->e = 0; t->on = 0; }
static int sng_make(sng_t* t, unsigned char** v, int n) { sng_drop(t); t->head = (int*)malloc(SNG_B * sizeof(int)); t->e = (sng_e*)malloc((n > 0 ? n : 1) * sizeof(sng_e)); if (!t->head || !t->e) { sng_drop(t); return 0; } memset(t->head, 255, SNG_B * sizeof(int));
    for (int i = n - 1; i >= 0; i--) { if (!v[i]) { sng_drop(t); return 0; } int l, k; const unsigned char* s = sng_text(v[i], &l, &k); unsigned h = sng_hash(s, l, k); t->e[i].h = h; t->e[i].i = i; t->e[i].next = t->head[h & (SNG_B - 1)]; t->head[h & (SNG_B - 1)] = i; }      /* from the back: the first of equal names comes first */
    t->v = v; t->n = n; t->on = 1; return 1; }
typedef void* (__stdcall *sng_name_fn)(const unsigned char*, int);
static void* sng_name(int k, const unsigned char* s, int nat) { sng_t* t = &g_sng[k]; char nar[256]; if (g_cfn_on && s && cfn_isutf8((const char*)s)) { int l, q = 0; for (const unsigned char* p = s; *p && q < 255; p += l) nar[q++] = (char)cfn_utf8(p, &l); nar[q] = 0; s = (const unsigned char*)nar; }   /* the low byte of each letter, as the engine compares */ if (!g_sng_in || !s || (k == 0 && nat)) return ((sng_name_fn)g_sng_go[k])(s, nat); int n; unsigned char** v = sng_vec(t->off, &n);
    if (*(void**)SH_P(*(unsigned char**)VA(0xF815B0), t->off) != (void*)VA(t->vt) || ((!t->on || t->v != v || t->n != n) && !sng_make(t, v, n))) return ((sng_name_fn)g_sng_go[k])(s, nat);
    unsigned h = sng_hash(s, 0x7FFFFFFF, 1); void* r = 0; for (int i = t->head[h & (SNG_B - 1)]; i >= 0; i = t->e[i].next) if (t->e[i].h == h && sng_same(v[i], s)) { r = v[i]; break; }
    g_sng_q[k]++; if (g_sng_ver) { void* o = ((sng_name_fn)g_sng_go[k])(s, nat); if (o != r && g_sng_bad++ < 20) sh_note(k ? "last name in record_config.cfg" : "first name in record_config.cfg", (int)(size_t)o, (int)(size_t)r); } return r; }
static void* __stdcall sng_first(const unsigned char* s, int nat) { return sng_name(0, s, nat); }
static void* __stdcall sng_last(const unsigned char* s, int x) { return sng_name(1, s, x); }
typedef void* (__fastcall *sng_memo_fn)(const char*); typedef int (__fastcall *sng_low_fn)(int);
/* clubs (k = 0) and competitions (k = 1): the texts as the engine compares them, one behind the other in s, item i from at[i] to at[i + 1] */
typedef struct { int n, on, len, cap; unsigned char** v; char* s; int *at, *next, *head; unsigned* h; } sng_c; static sng_c g_sng_c[2];
static void sng_cdrop(sng_c* c) { free(c->s); free(c->at); free(c->next); free(c->head); free(c->h); memset(c, 0, sizeof *c); }
static int sng_low(sng_c* c, const unsigned char* h) { int l = 0, wide = h && h[0] == 1; if (h) l = wide ? SH_I(h, 0) >> 8 : (int)strlen((const char*)h); if (l < 0 || l > 100000) return 0; if (c->len + l + 1 > c->cap) { int k = (c->len + l + 1) * 2; char* q = (char*)realloc(c->s, k); if (!q) return 0; c->s = q; c->cap = k; }
    for (int i = 0; i < l; i++) { int w = wide ? *(const unsigned short*)(h + 4 + 2 * i) : (unsigned short)(short)(signed char)h[i]; if ((w & 255) != 0x99) c->s[c->len++] = (char)((sng_low_fn)VA(0xC70FD0))(w); } return 1; }
static unsigned sng_chash(const char* s, int l) { unsigned h = 2166136261u; for (int i = 0; i < l; i++) h = (h ^ (unsigned char)s[i]) * 16777619u; return h ^ h >> 15; }
static int sng_cmake(sng_c* c, int k, unsigned char** v, int n) { sng_cdrop(c); c->at = (int*)malloc((n + 2) * sizeof(int)); c->next = (int*)malloc((n + 1) * sizeof(int)); c->h = (unsigned*)malloc((n + 1) * sizeof(unsigned)); c->head = (int*)malloc(SNG_M * sizeof(int)); if (!c->at || !c->next || !c->h || !c->head) { sng_cdrop(c); return 0; } memset(c->head, 255, SNG_M * sizeof(int));
    for (int i = 0; i < n; i++) { c->at[i] = c->len; if (v[i] && !sng_low(c, SH_P(v[i], k ? 0x2C : 0x244))) { sng_cdrop(c); return 0; } } c->at[n] = c->len;
    for (int i = n - 1; i >= 0; i--) { if (!v[i]) continue; unsigned h = sng_chash(c->s + c->at[i], c->at[i + 1] - c->at[i]); c->h[i] = h; c->next[i] = c->head[h & (SNG_M - 1)]; c->head[h & (SNG_M - 1)] = i; } c->v = v; c->n = n; c->on = 1; return 1; }
static void* sng_memo(int k, const char* s) { s = cfn_text(s);   /* cfgnames.inc */ sng_memo_fn go = (sng_memo_fn)g_sng_memo[k]; if (!g_sng_in || !s || s[0] == 1) return go(s); unsigned char* db = *(unsigned char**)VA(0xF815B0); int n, m = 0; unsigned char** v = sng_vec(k ? 0x58 : 0x38, &n);
    if (*(void**)SH_P(db, k ? 0x58 : 0x38) != (void*)VA(k ? 0xEEB690 : 0xEEB7C4) || (!k && *(void**)SH_P(db, 0x24) != (void*)VA(0xEEBA9C))) return go(s); if (!k) { sng_vec(0x24, &m); n -= 2 * m; } sng_c* c = &g_sng_c[k];      /* the clubs' list ends with two national teams for each country, which are not asked */
    if (n < 0 || ((!c->on || c->v != v || c->n != n) && !sng_cmake(c, k, v, n))) return go(s); int a = c->len; if (!sng_low(c, (const unsigned char*)s)) return go(s); int l = c->len - a; c->len = a; unsigned h = sng_chash(c->s + a, l); void* r = 0;
    for (int i = c->head[h & (SNG_M - 1)]; i >= 0; i = c->next[i]) if (c->h[i] == h && c->at[i + 1] - c->at[i] == l && !memcmp(c->s + c->at[i], c->s + a, l)) { r = v[i]; break; }
    g_sng_q[2 + k]++; if (g_sng_ver) { void* o = go(s); if (o != r && g_sng_bad++ < 20) sh_note(k ? "league in record_config.cfg" : "club in record_config.cfg", (int)(size_t)o, (int)(size_t)r); } return r; }
static void* __fastcall sng_club(const char* s) { return sng_memo(0, s); }
static void* __fastcall sng_comp(const char* s) { return sng_memo(1, s); }
/* 0x8CC9E0(first, last, 0, 1, 0), the caller cleans its three numbers and does not look at the answer */
__attribute__((naked)) static void sng_nobody(void) { __asm__ volatile("xorl %eax,%eax\n\t ret"); }
static void __stdcall sng_box(const char* txt, int val, int max, int row, const char* sub) { DWORD t = GetTickCount(); if (g_sng_in && g_sng_q[4]++ && t - g_sng_t < 100) return; g_sng_t = t; ((void (__stdcall*)(const char*, int, int, int, const char*))VA(0xC6F3F0))(txt, val, max, row, sub); }
static int __fastcall sng_file(void* m, void* edx) { LARGE_INTEGER a, b, f; QueryPerformanceCounter(&a); memset(g_sng_q, 0, sizeof g_sng_q); g_sng_in = 1; int r = g_sng_o(m, edx); g_sng_in = 0;
    for (int k = 0; k < 2; k++) { sng_drop(&g_sng[k]); sng_cdrop(&g_sng_c[k]); } QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f);
    logf_("speed records: record_config.cfg read in %.0f ms, %u first and %u last names looked up, %u clubs and %u leagues%s", (b.QuadPart - a.QuadPart) * 1000.0 / (double)f.QuadPart, g_sng_q[0], g_sng_q[1], g_sng_q[2], g_sng_q[3], g_sng_ver ? ", checked" : ""); return r; }
static void speed_newgame_install(void) { static const struct { unsigned at, to; void* f; } S[7] = { { 0x96F1A5, 0x9D23B0, (void*)sng_first }, { 0x96F1BC, 0x9D2700, (void*)sng_last }, { 0x96F1DC, 0x8CC690, (void*)sng_club }, { 0x96F618, 0x8CC850, (void*)sng_comp }, { 0x96F164, 0x8CC9E0, (void*)sng_nobody }, { 0x96EF70, 0xC6F3F0, (void*)sng_box }, { 0x89DB6C, 0x96ED90, (void*)sng_file } };
    static const unsigned char a[6] = { 0x83, 0xC4, 0x0C, 0x8D, 0x54, 0x24 }; int ok = g_ini[0] && GetPrivateProfileIntA("speed", "records", 1, g_ini) != 0; if (!ok) { logf_("speed records: off"); return; }
    for (int i = 0; i < 7 && ok; i++) { int r; memcpy(&r, VA(S[i].at) + 1, 4); ok = VA(S[i].at)[0] == 0xE8 && VA(S[i].at) + 5 + r == (unsigned char*)VA(S[i].to); } if (!ok || memcmp(VA(0x96F169), a, 6)) { logf_("speed records: off, bytes differ"); return; }
    g_sng_ver = GetPrivateProfileIntA("speed", "records_verify", 0, g_ini) != 0; g_sng_go[0] = VA(0x9D23B0); g_sng_go[1] = VA(0x9D2700); g_sng_memo[0] = VA(0x8CC690); g_sng_memo[1] = VA(0x8CC850); g_sng_o = (ix_any_fn)VA(0x96ED90);
    for (int i = 0; i < 7; i++) { int r = (int)((unsigned char*)S[i].f - (VA(S[i].at) + 5)); ok &= sh_write(VA(S[i].at) + 1, (unsigned char*)&r, 4); } logf_("speed records: %s", ok ? g_sng_ver ? "checked" : "on" : "a place could not be written"); }
/* ---- where a new career (0x975FE0), loading (0x977BA0) and saving (0x979FD0) spend their time ----
   After each of their steps the engine asks 0x8B0640 whether the player wants to leave, 40 to 50 places each. The clock is read there; the longest stretches are written to the log on the first game day after. Nothing is changed. ini [speed] start_split=1 */
static const struct { unsigned lo, hi; const char* n; } SST[3] = { { 0x975FE0, 0x977B90, "a new career" }, { 0x977BA0, 0x979FC8, "loading a save" }, { 0x979FD0, 0x97B400, "saving" } };
static struct { unsigned a, b; unsigned long long t; } g_sst[3][80]; static int g_sst_n[3], g_sst_k = -1; static unsigned g_sst_a; static unsigned long long g_sst_q; SH_USED void* g_sst_go;
SH_USED SD_NOFP void __cdecl sst_mark(unsigned char* ret) { LARGE_INTEGER q; QueryPerformanceCounter(&q); unsigned a = (unsigned)(ret - 5 - VA(0x400000)) + 0x400000; int k = a < SST[1].lo ? 0 : a < SST[2].lo ? 1 : 2; if (k != g_sst_k || a <= g_sst_a) g_sst_n[k] = 0; else if (g_sst_n[k] < 80) { int n = g_sst_n[k]++; g_sst[k][n].a = g_sst_a; g_sst[k][n].b = a; g_sst[k][n].t = (unsigned long long)q.QuadPart - g_sst_q; }
    g_sst_k = k; g_sst_a = a; QueryPerformanceCounter(&q); g_sst_q = (unsigned long long)q.QuadPart; }
__attribute__((naked)) static void sst_stub(void) { __asm__ volatile("pushal\n\t pushl 32(%esp)\n\t call _sst_mark\n\t addl $4,%esp\n\t popal\n\t jmp *_g_sst_go"); }
static void sst_day(void) { LARGE_INTEGER f; for (int k = 0; k < 3; k++) { int n = g_sst_n[k]; if (!n) continue; g_sst_n[k] = 0; g_sst_k = -1; QueryPerformanceFrequency(&f); unsigned long long all = 0; for (int i = 0; i < n; i++) all += g_sst[k][i].t; char b[500]; int l = 0; b[0] = 0;
        for (int r = 0; r < 9; r++) { int x = 0; for (int i = 1; i < n; i++) if (g_sst[k][i].t > g_sst[k][x].t) x = i; if (!g_sst[k][x].t) break; l += snprintf(b + l, sizeof b - l, " | %X to %X %.0f", g_sst[k][x].a, g_sst[k][x].b, g_sst[k][x].t * 1000.0 / (double)f.QuadPart); g_sst[k][x].t = 0; if (l > 440) break; }
        logf_("speed start: %s, first to last step %.0f ms%s", SST[k].n, all * 1000.0 / (double)f.QuadPart, b); } }
static void speed_start_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("speed", "start_split", 1, g_ini)) { logf_("speed start: off"); return; } g_sst_go = VA(0x8B0640); int m = 0; for (int k = 0; k < 3; k++) for (unsigned a = SST[k].lo; a < SST[k].hi - 5; a++) { unsigned char* t = VA(a); int r; if (t[0] != 0xE8) continue; memcpy(&r, t + 1, 4); if (t + 5 + r != (unsigned char*)g_sst_go) continue; r = (int)((unsigned char*)sst_stub - (t + 5)); m += sh_write(t + 1, (unsigned char*)&r, 4); a += 4; }
    logf_("speed start: %d steps of a new career, loading and saving are timed", m); }

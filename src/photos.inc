/* ---- a photo for every player and staff member who has one in the photo packs (out/PHOTOS_MAP.md) ----
   Every screen with a face asks 0x576950(person, string* out). It builds First_Last_day_month_year and looks in the folders of the Workshop packs
   ([0xFD958C]: +0x1C players, +0x28 staff). Here, only when it comes back empty:
     same       same name (accents, hyphens, dots, spaces, "Jr." do not count) and same birthday, in the player and the staff packs. Also for retired men and player-coaches,
                for whom the game does not look in every place
     loose      same birthday, same last name, same first letter (Mitch / Mitchell), one man only in the packs and in the database;
                or the same full name with one part of the birthday different (year by three at most), if one person in the database has that name
   Two possible men = no photo. New players the game makes up get a face from faces.inc, if its pack is there.
   The packs are listed once, when first needed, and again only if the game's list of folders changes. Shows files only; changes nothing in the game or the save.
   [photos] enabled=1 loose=1 retired=1 log=1 */
static int g_ph_on, g_ph_loose = 1, g_ph_ret = 1, g_ph_log = 1;
#define PH_MAX 200000
#define PH_DIRS 128
#define PH_NM 96
enum { PH_NONE, PH_EXACT, PH_SAME, PH_LOOSE };
typedef struct { unsigned full, last, date; int name; unsigned char kind, f0, ext, dir; } ph_t;      /* date = y << 9 | m << 5 | d; name = place in g_ph_pool */
typedef struct { unsigned full, last, date; int pid; unsigned char f0, pad[3]; } phm_t;                /* a person of the database */
typedef struct { unsigned char *P, *a, *b; unsigned bd; int gen; int hit; } phc_t;
static ph_t* g_ph; static int g_ph_n, g_ph_cap; static int* g_ph_bf; static WCHAR* g_ph_pool; static int g_ph_pn, g_ph_pc;        /* g_ph sorted by date, g_ph_bf by full name */
static phm_t* g_phm; static int g_phm_n; static int* g_phm_bf; static int g_phm_sf = -1, g_phm_cnt = -1, g_phm_day = -1;
static phc_t g_phc[4096]; static int g_ph_gen = 1, g_ph_bad; static unsigned g_ph_key; static unsigned char* g_ph_seen; static unsigned g_ph_seen_id; static int g_ph_seen_ok, g_ph_nl;
static int mf_made(unsigned char* P); static int faces_show(unsigned char* P, void** out); static void faces_photo(unsigned char* P);   /* faces.inc */
typedef void (__fastcall *ph_face_fn)(unsigned char*, void**); static ph_face_fn g_ph_face;

/* ---- names ---- */
static int ph_fold(unsigned c, char* o) { static const char L[] = "aaaaaaaceeeeiiiidnooooo ouuuuyts";   /* 0xC0..0xDF, the same 0x20 higher; only ae, thorn and sharp s are two letters */
    if (c < 0x80) { if (c >= 'A' && c <= 'Z') c += 32; if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { o[0] = (char)c; return 1; } return 0; }
    if (c == 0xC6 || c == 0xE6) { o[0] = 'a'; o[1] = 'e'; return 2; } if (c == 0xDF) { o[0] = o[1] = 's'; return 2; } if (c == 0xDE || c == 0xFE) { o[0] = 't'; o[1] = 'h'; return 2; } if (c == 0xFF) { o[0] = 'y'; return 1; }
    if (c == 0x8A || c == 0x9A) { o[0] = 's'; return 1; } if (c == 0x8E || c == 0x9E) { o[0] = 'z'; return 1; } if (c == 0x8C || c == 0x9C) { o[0] = 'o'; o[1] = 'e'; return 2; }
    if (c >= 0xC0 && c < 0x100) { char k = L[c & 31]; if (k == ' ') return 0; o[0] = k; return 1; }
    if (c >= 0x100 && c < 0x180) { if (c == 0x152 || c == 0x153) { o[0] = 'o'; o[1] = 'e'; return 2; } char k = fold_ch((unsigned short)c); o[0] = (char)(k | 32); return 1; } if (c >= 0x218 && c <= 0x21B) { o[0] = c < 0x21A ? 's' : 't'; return 1; } return 0; }
/* one name: folded, without what is not a letter; Jr., Sr., II, III, IV at the end left out; ae, oe, ue = a, o, u (Stuetzle / Stützle) */
static int ph_norm(const WCHAR* s, int n, char* o, int cap) { int k = 0, w = 0, nw = 0; char t[PH_NM * 2 + 4]; if (n > PH_NM) n = PH_NM;
    for (int i = 0; i <= n; i++) { int sep = i == n || s[i] == ' ' || s[i] == '_' || s[i] == '.' || s[i] == ',' || s[i] == '-';
        if (!sep) { k += ph_fold(s[i], t + k); continue; }
        int l = k - w; if (!l) continue; if (nw && ((l == 2 && (!memcmp(t + w, "jr", 2) || !memcmp(t + w, "sr", 2) || !memcmp(t + w, "ii", 2) || !memcmp(t + w, "iv", 2))) || (l == 3 && !memcmp(t + w, "iii", 3)))) k = w; else { nw++; w = k; } }
    int m = 0; for (int i = 0; i < k && m < cap - 1; i++) { o[m++] = t[i]; if ((t[i] == 'a' || t[i] == 'o' || t[i] == 'u') && i + 1 < k && t[i + 1] == 'e' && i) i++; } o[m] = 0; return m; }
static unsigned ph_hash(const char* s) { unsigned h = 2166136261u; while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; } return h; }
typedef struct { char f[PH_NM], l[PH_NM]; } phn_t;
static void ph_key(const phn_t* n, unsigned* full, unsigned* last, unsigned char* f0) { char b[PH_NM * 2]; snprintf(b, sizeof b, "%s%s", n->f, n->l); *full = ph_hash(b); *last = ph_hash(n->l); *f0 = (unsigned char)n->f[0]; }
/* the engine's strings: a pointer to { length << 8 | 1, 16-bit letters } or to a plain C string */
static int ph_text(const unsigned char* t, WCHAR* o, int cap) { int n = 0; o[0] = 0; if (!t || !readable(t, 8)) return 0;
    if (*t == 1) { int len = *(const int*)t >> 8; if (len <= 0 || len >= cap || !readable(t, 4 + len * 2)) return 0; memcpy(o, t + 4, len * 2); n = len; } else while (n < cap - 1 && readable(t + n, 1) && t[n]) { o[n] = t[n]; n++; }
    o[n] = 0; return n; }
static int ph_pname(unsigned char* P, int k, WCHAR* o, int cap) { unsigned char* r = *(unsigned char**)(P + 0x48 + 4 * k); o[0] = 0; return r && readable(r, 0x14) ? ph_text(*(unsigned char**)(r + 0x10), o, cap) : 0; }
/* birthday of a person: day of the year from 0, year, leap year (0xC60F30, tables 0xF818F4 / 0xF8190C) */
static unsigned ph_birth(unsigned char* P) { static const short E[13] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 366 }; int d = *(unsigned short*)(P + 0x50), y = *(unsigned short*)(P + 0x52), lp = P[0x54] != 0; if (d > 365 || y < 1850 || y > 2200) return 0;
    int m = 11; while (m > 0 && d < E[m] + (lp && m > 1)) m--; return (unsigned)y << 9 | (unsigned)(m + 1) << 5 | (unsigned)(d - E[m] - (lp && m > 1) + 1); }
static int ph_person(unsigned char* P, phn_t* n, unsigned* bd) { WCHAR w[PH_NM]; int k = ph_pname(P, 0, w, PH_NM); ph_norm(w, k, n->f, PH_NM); k = ph_pname(P, 1, w, PH_NM); ph_norm(w, k, n->l, PH_NM); *bd = ph_birth(P); return n->l[0] && n->f[0] && *bd; }

/* ---- the packs ---- */
/* First_Last_day_month_year; a space of the name may be an underscore too */
static int ph_parse(const WCHAR* s, int n, phn_t* nm, unsigned* date) { int v[3], e = n; for (int k = 2; k >= 0; k--) { int j = e; while (j > 0 && s[j - 1] >= '0' && s[j - 1] <= '9') j--; if (j == e || e - j > 4 || j < 2 || s[j - 1] != '_') return 0; int x = 0; for (int i = j; i < e; i++) x = x * 10 + s[i] - '0'; v[k] = x; e = j - 1; }
    if (v[0] < 1 || v[0] > 31 || v[1] < 1 || v[1] > 12 || v[2] < 1850 || v[2] > 2200) return 0; int u = 0; while (u < e && s[u] != '_') u++; if (!u || u >= e - 1) return 0;
    ph_norm(s, u, nm->f, PH_NM); ph_norm(s + u + 1, e - u - 1, nm->l, PH_NM); *date = (unsigned)v[2] << 9 | (unsigned)v[1] << 5 | (unsigned)v[0]; return nm->f[0] && nm->l[0]; }
static int ph_name(const ph_t* p, phn_t* nm) { const WCHAR* s = g_ph_pool + p->name; int n = 0; unsigned d; while (s[n]) n++; return ph_parse(s, n, nm, &d); }
static int ph_ext(const WCHAR* s, int n) { if (n < 5 || s[n - 4] != '.') return -1; char e[4] = { (char)(s[n - 3] | 32), (char)(s[n - 2] | 32), (char)(s[n - 1] | 32), 0 }; return !strcmp(e, "ehg") ? 0 : !strcmp(e, "png") ? 1 : !strcmp(e, "jpg") ? 2 : -1; }   /* the engine's three, in its order (0xD38930) */
static int __cdecl ph_cmp(const void* a, const void* b) { const ph_t *x = a, *y = b; return x->date != y->date ? (x->date < y->date ? -1 : 1) : x->name - y->name; }
static int __cdecl ph_cmpf(const void* a, const void* b) { int i = *(const int*)a, j = *(const int*)b; return g_ph[i].full != g_ph[j].full ? (g_ph[i].full < g_ph[j].full ? -1 : 1) : i - j; }
static int __cdecl ph_cmpm(const void* a, const void* b) { const phm_t *x = a, *y = b; return x->date != y->date ? (x->date < y->date ? -1 : 1) : x->pid - y->pid; }
static int __cdecl ph_cmpmf(const void* a, const void* b) { int i = *(const int*)a, j = *(const int*)b; return g_phm[i].full != g_phm[j].full ? (g_phm[i].full < g_phm[j].full ? -1 : 1) : i - j; }
static int ph_room(int len) { if (g_ph_n >= PH_MAX) return 0; if (g_ph_n == g_ph_cap) { int c = g_ph_cap ? g_ph_cap * 2 : 8192; ph_t* q = realloc(g_ph, c * sizeof *q); if (!q) return 0; g_ph = q; g_ph_cap = c; }
    if (g_ph_pn + len > g_ph_pc) { int c = g_ph_pc ? g_ph_pc * 2 : 262144; WCHAR* q = realloc(g_ph_pool, c * sizeof *q); if (!q) return 0; g_ph_pool = q; g_ph_pc = c; } return 1; }
static int ph_dir(const WCHAR* path, int kind, int rank) { WCHAR p[600]; int n = 0; while (path[n] && n < 590) { p[n] = path[n]; n++; } if (!n || n >= 590) return -1; if (p[n - 1] != '\\' && p[n - 1] != '/') p[n++] = '\\'; p[n++] = '*'; p[n] = 0;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW(p, &f); if (h == INVALID_HANDLE_VALUE) return -1; int c = 0;
    do { if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue; int l = 0; while (l < MAX_PATH && f.cFileName[l]) l++; int x = ph_ext(f.cFileName, l); if (x < 0) continue; phn_t nm; unsigned d; if (l - 4 > PH_NM + 12 || !ph_parse(f.cFileName, l - 4, &nm, &d)) { g_ph_bad++; continue; }
        if (!ph_room(l)) break; ph_t* q = &g_ph[g_ph_n++]; memset(q, 0, sizeof *q); q->date = d; q->kind = (unsigned char)kind; q->ext = (unsigned char)x; q->dir = (unsigned char)rank; ph_key(&nm, &q->full, &q->last, &q->f0); q->name = g_ph_pn; memcpy(g_ph_pool + g_ph_pn, f.cFileName, (l - 4) * 2); g_ph_pn += l - 4; g_ph_pool[g_ph_pn++] = 0; c++;
    } while (FindNextFileW(h, &f)); FindClose(h); return c; }
static void** ph_vec(int kind, int* n) { *n = 0; unsigned char* x = *(unsigned char**)VA(0xFD958C); if (!x || !readable(x, 0x40)) return 0; void **b = *(void***)(x + (kind ? 0x28 : 0x1C)), **e = *(void***)(x + (kind ? 0x2C : 0x20)); if (!b || e <= b || e - b > PH_DIRS || !readable(b, (unsigned)((char*)e - (char*)b))) return 0; *n = (int)(e - b); return b; }
/* packs whose photos are old ([photos] last=, Workshop ids) are looked at after all the others, by the engine as well: it goes through the folders in the order of these lists and takes the first hit.
   Only the order of the pointers in the list changes, never what they point to. The newer packs keep their order. */
static int g_ph_old[16], g_ph_nold;
static int ph_isold(const unsigned char* t) { WCHAR p[600]; int n = ph_text(t, p, 600); for (int i = 0; i < n; ) { if (p[i] < '0' || p[i] > '9') { i++; continue; } unsigned v = 0; int k = i; while (i < n && p[i] >= '0' && p[i] <= '9') v = v * 10 + (p[i++] - '0'); if (i - k < 8) continue; for (int q = 0; q < g_ph_nold; q++) if ((unsigned)g_ph_old[q] == v) return q + 1; } return 0; }
static void ph_order(void) { static unsigned done; if (!g_ph_nold) return; unsigned key = 17; void** v[2]; int n[2]; for (int k = 0; k < 2; k++) { v[k] = ph_vec(k, &n[k]); key = key * 31 + n[k]; for (int i = 0; i < n[k]; i++) key = key * 2654435761u + (unsigned)(uintptr_t)v[k][i]; } if (key == done) return;
    key = 17; for (int k = 0; k < 2; k++) { void* o[PH_DIRS]; int m = 0, old = 0; unsigned char r[PH_DIRS]; for (int i = 0; i < n[k]; i++) { r[i] = (unsigned char)ph_isold(v[k][i]); old += r[i] != 0; } for (int q = 0; q <= g_ph_nold; q++) for (int i = 0; i < n[k]; i++) if (r[i] == q) o[m++] = v[k][i];
        if (m == n[k] && memcmp(o, v[k], m * sizeof *o)) { memcpy(v[k], o, m * sizeof *o); if (g_log && g_ph_log) fprintf(g_log, "PHOTOS order: %d of %d %s folders are old packs, now looked at last\n", old, m, k ? "staff" : "player"); }
        key = key * 31 + n[k]; for (int i = 0; i < n[k]; i++) key = key * 2654435761u + (unsigned)(uintptr_t)v[k][i]; } done = key; }
static void ph_packs(void) { ph_order(); unsigned key = 17; for (int k = 0; k < 2; k++) { int n; void** v = ph_vec(k, &n); key = key * 31 + n; for (int i = 0; i < n; i++) key = key * 2654435761u + (unsigned)(uintptr_t)v[i]; } if (key == g_ph_key) return;
    g_ph_key = key; g_ph_gen++; g_ph_n = g_ph_pn = g_ph_bad = 0; LARGE_INTEGER a, b, q; QueryPerformanceCounter(&a); int nd = 0, no = 0, cnt[2] = { 0, 0 };
    for (int k = 0; k < 2; k++) { int n; void** v = ph_vec(k, &n); for (int i = 0; i < n; i++) { WCHAR p[600]; if (!ph_text(v[i], p, 600)) continue; int c = ph_dir(p, k, i); if (c < 0) no++; else { nd++; cnt[k] += c; } } }
    free(g_ph_bf); g_ph_bf = g_ph_n ? malloc(g_ph_n * sizeof(int)) : 0; if (!g_ph_bf) g_ph_n = 0; qsort(g_ph, g_ph_n, sizeof *g_ph, ph_cmp); for (int i = 0; i < g_ph_n; i++) g_ph_bf[i] = i; if (g_ph_n) qsort(g_ph_bf, g_ph_n, sizeof(int), ph_cmpf);
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&q); if (g_log && g_ph_log) fprintf(g_log, "PHOTOS packs: %d folders (%d not readable), %d player and %d staff photos, %d files with another kind of name, %.0f ms\n", nd, no, cnt[0], cnt[1], g_ph_bad, (double)(b.QuadPart - a.QuadPart) * 1000.0 / q.QuadPart); }

/* ---- the people, for "only one man": built when a loose match is asked for, again after a load and when people were added or a month has gone by ---- */
static void ph_people(void) { int n = 0; unsigned char** v = tbl_vec(9, &n), *t = VA(0xFDA046); int mon = *(unsigned short*)(t + 2) * 13 + *(unsigned short*)t / 30; if (!v) { g_phm_n = 0; g_phm_cnt = -1; return; } if (g_phm_sf == g_sf_gen && g_phm_cnt == n && g_phm_day == mon) return;
    phm_t* m = realloc(g_phm, (n + 1) * sizeof *m); if (m) g_phm = m; int* o = realloc(g_phm_bf, (n + 1) * sizeof *o); if (o) g_phm_bf = o; g_phm_n = 0; g_phm_sf = g_sf_gen; g_phm_cnt = n; g_phm_day = mon; g_ph_gen++; if (!m || !o) return;
    for (int i = 0; i < n; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x84) || !P[0x80]) continue; phn_t nm; unsigned d; if (!ph_person(P, &nm, &d)) continue; phm_t* q = &g_phm[g_phm_n++]; memset(q, 0, sizeof *q); q->pid = *(int*)(P + 8); q->date = d; ph_key(&nm, &q->full, &q->last, &q->f0); }
    qsort(g_phm, g_phm_n, sizeof *g_phm, ph_cmpm); for (int i = 0; i < g_phm_n; i++) g_phm_bf[i] = i; qsort(g_phm_bf, g_phm_n, sizeof(int), ph_cmpmf); }

/* ---- who is it ---- */
static int ph_first(unsigned date) { int a = 0, b = g_ph_n; while (a < b) { int m = (a + b) / 2; if (g_ph[m].date < date) a = m + 1; else b = m; } return a; }
static int ph_firstf(unsigned full) { int a = 0, b = g_ph_n; while (a < b) { int m = (a + b) / 2; if (g_ph[g_ph_bf[m]].full < full) a = m + 1; else b = m; } return a; }
static int phm_first(unsigned date) { int a = 0, b = g_phm_n; while (a < b) { int m = (a + b) / 2; if (g_phm[m].date < date) a = m + 1; else b = m; } return a; }
static int phm_firstf(unsigned full) { int a = 0, b = g_phm_n; while (a < b) { int m = (a + b) / 2; if (g_phm[g_phm_bf[m]].full < full) a = m + 1; else b = m; } return a; }
/* a player's own pack first for players, the staff pack first for everybody else; then the engine's order of file types */
static int ph_better(int i, int j, int player) { if (j < 0) return 1; int a = (g_ph[i].kind != 0) == (player != 0), b = (g_ph[j].kind != 0) == (player != 0); if (a != b) return a < b; if (g_ph[i].dir != g_ph[j].dir) return g_ph[i].dir < g_ph[j].dir; return g_ph[i].ext < g_ph[j].ext; }
static int ph_samefull(const phn_t* a, const phn_t* b) { char x[PH_NM * 2], y[PH_NM * 2]; snprintf(x, sizeof x, "%s%s", a->f, a->l); snprintf(y, sizeof y, "%s%s", b->f, b->l); return !strcmp(x, y); }
static int ph_onefield(unsigned a, unsigned b) { int y = (int)(a >> 9) - (int)(b >> 9), m = (a >> 5 & 15) != (b >> 5 & 15), d = (a & 31) != (b & 31); return (y != 0) + m + d == 1 && y >= -3 && y <= 3; }
static int ph_find(unsigned char* P, int* how) { phn_t me, o; unsigned bd, full, last; unsigned char f0; *how = PH_NONE; if (!ph_person(P, &me, &bd)) return -1; ph_packs(); if (!g_ph_n) return -1; ph_key(&me, &full, &last, &f0); int player = *(void**)(P + 0x24) != 0, best = -1, a = ph_first(bd);
    for (int i = a; i < g_ph_n && g_ph[i].date == bd; i++) if (g_ph[i].full == full && ph_name(&g_ph[i], &o) && ph_samefull(&me, &o) && ph_better(i, best, player)) best = i;
    if (best >= 0) { *how = PH_SAME; return best; } if (!g_ph_loose) return -1;
    /* Mitch / Mitchell */
    phn_t who; int men = 0; for (int i = a; i < g_ph_n && g_ph[i].date == bd; i++) { if (g_ph[i].last != last || g_ph[i].f0 != f0 || !ph_name(&g_ph[i], &o) || strcmp(o.l, me.l)) continue; if (!men) { who = o; men = 1; } else if (!ph_samefull(&who, &o)) men = 2; if (ph_better(i, best, player)) best = i; }
    if (men > 1) return -1; if (men == 1) { ph_people(); int n = 0; for (int i = phm_first(bd); i < g_phm_n && g_phm[i].date == bd; i++) if (g_phm[i].last == last && g_phm[i].f0 == f0 && g_phm[i].pid != *(int*)(P + 8)) n++; if (n) return -1; *how = PH_LOOSE; return best; }
    /* one part of the birthday wrong */
    unsigned date = 0; for (int k = ph_firstf(full); k < g_ph_n && g_ph[g_ph_bf[k]].full == full; k++) { int i = g_ph_bf[k]; if (!ph_name(&g_ph[i], &o) || !ph_samefull(&me, &o)) continue; if (date && date != g_ph[i].date) return -1; date = g_ph[i].date; if (ph_better(i, best, player)) best = i; }
    if (best < 0 || !ph_onefield(date, bd)) return -1; ph_people(); int n = 0; for (int k = phm_firstf(full); k < g_phm_n && g_phm[g_phm_bf[k]].full == full; k++) if (g_phm[g_phm_bf[k]].pid != *(int*)(P + 8)) n++; if (n) return -1; *how = PH_LOOSE; return best; }
static int ph_lookup(unsigned char* P, int* how) { phc_t* c = &g_phc[*(unsigned*)(P + 8) & 4095]; ph_packs(); unsigned bd = *(unsigned*)(P + 0x50) ^ (unsigned)P[0x54] << 31 ^ (*(void**)(P + 0x24) ? 0x40000000u : 0); unsigned char *a = *(unsigned char**)(P + 0x48), *b = *(unsigned char**)(P + 0x4C);
    if (c->P == P && c->a == a && c->b == b && c->bd == bd && c->gen == g_ph_gen) { *how = c->hit & 3; return (c->hit >> 2) - 1; }
    int i = ph_find(P, how); c->P = P; c->a = a; c->b = b; c->bd = bd; c->gen = g_ph_gen; c->hit = (i + 1) << 2 | *how; return i; }

/* ---- the screen ---- */
static int ph_empty(void** out) { unsigned char* t = *out; return !t || (readable(t, 4) && (*t == 1 ? *(int*)t >> 8 <= 0 : *t == 0)); }
/* the engine puts the path together itself (0x579CB0: folder by folder, checks that the file is there), so the result is of the same kind as its own */
static int ph_set(int i, void** out) { static const char* X[3] = { ".ehg", ".png", ".jpg" }; const ph_t* p = &g_ph[i]; const WCHAR* s = g_ph_pool + p->name; char fill[PH_NM + 24]; int n = 0; while (s[n]) n++; if (n + 4 >= (int)sizeof fill) return 0; memset(fill, 'x', sizeof fill); fill[n + 4] = 0;
    unsigned char* h = ((void* (__stdcall*)(const char*, int))VA(0xBD6D70))(fill, n + 4); if (!h) return 0; memcpy(h + 8, s, n * 2); for (int k = 0; k < 4; k++) *(unsigned short*)(h + 8 + (n + k) * 2) = (unsigned char)X[p->ext][k];
    void* name = 0; ((void (__thiscall*)(void**, void*))VA(0xBD6CE0))(&name, h); unsigned char* x = *(unsigned char**)VA(0xFD958C); int ok = 0;
    { void* f = VA(0x579CB0); void* vec = x + (p->kind ? 0x28 : 0x1C); void* nm = &name; void* c = vec; void* d = nm; int r; __asm__ volatile("pushl %4\n\t call *%3\n\t addl $4,%%esp" : "=a"(r), "+c"(c), "+d"(d) : "r"(f), "r"(out) : "memory", "cc"); ok = r & 0xFF; }
    { int u = *(short*)VA(0xFEA26C); if (ok && u >= 0 && u < 30 && *(short*)(VA(0xFDD908) + u * 0x690)) ((void* (__thiscall*)(void**, void**))VA(0x41AB40))(out, &name); }   /* 0x57738B: on another computer's screen only the file name, that game finds its own copy */
    ((void (__thiscall*)(void**))VA(0x41E6D0))(&name); return ok; }
int eg_photo_ok(unsigned char* P); int eg_picture(unsigned char* P, void** out);   /* existinggm.inc: a manager who is a man of the database, a face chosen for one */
static int ph_wanted(unsigned char* P) { if (!P || !readable(P, 0x84) || !P[0x80] || ((*(unsigned*)(P + 0x40) & 0x20) && !eg_photo_ok(P))) return 0; unsigned char* o = *(unsigned char**)VA(0xFA25A8); if (!o || !readable(o, 12) || (*(unsigned*)(o + 8) & 0x2000)) return 0;   /* fillers, managers (users\), "Profile Pictures" off */
    if (!g_ph_ret && !*(void**)(P + 0x24) && !*(void**)(P + 0x2C)) return 0; return 1; }
static void __fastcall __attribute__((force_align_arg_pointer)) ph_face(unsigned char* P, void** out) { if (g_ph_on) ph_order(); g_ph_face(P, out); if (out && !ph_empty(out)) faces_photo(P); else if (out && P && eg_picture(P, out)) return; if (!g_ph_on || !out || !ph_empty(out) || !ph_wanted(P)) return; rc_age(); int how, i = ph_lookup(P, &how); if (i >= 0 && how == PH_LOOSE && mf_made(P)) i = -1; if (i < 0) { faces_show(P, out); return; } int ok = ph_set(i, out); if (ok) faces_photo(P); else if (ph_empty(out)) faces_show(P, out);
    if (g_log && g_ph_log && g_ph_nl++ < 200) { char nm[64], f[PH_NM + 16]; int k = 0; for (const WCHAR* s = g_ph_pool + g_ph[i].name; *s && k < (int)sizeof f - 1; s++) f[k++] = *s < 0x100 ? (char)*s : '?'; f[k] = 0; name_ascii(P, nm, sizeof nm); fprintf(g_log, "PHOTOS shown: %s (id %d) <- %s, %s pack, %s%s\n", nm, *(int*)(P + 8), f, g_ph[i].kind ? "staff" : "player", how == PH_SAME ? "same name and birthday" : "loose", ok ? "" : ", but the file is gone"); } }

/* ---- once per career in a session: who has one ---- */
/* would the game itself find it: the name as it is or with the engine's plain letters (0xC70FD0), in the places it looks (players: player packs; staff: both, with the repair at 0x577325) */
static int ph_stock(unsigned char* P) { WCHAR w[2][PH_NM]; int n[2]; for (int k = 0; k < 2; k++) if (!(n[k] = ph_pname(P, k, w[k], PH_NM))) return 0; unsigned bd = ph_birth(P); if (!bd) return 0; int pl = *(void**)(P + 0x24) != 0; if (!pl && !*(void**)(P + 0x2C)) return 0;
    for (int pass = 0; pass < 2; pass++) { WCHAR b[PH_NM * 2 + 2]; int m = 0; for (int k = 0; k < 2; k++) { for (int i = 0; i < n[k]; i++) { unsigned c = w[k][i]; if (!pass) { if ((c & 0xFF) == 0x99) continue; c = ((unsigned (__fastcall*)(unsigned))VA(0xC70FD0))(c) & 0xFF; } b[m++] = (WCHAR)c; } if (!k) b[m++] = '_'; }
        for (int i = ph_first(bd); i < g_ph_n && g_ph[i].date == bd; i++) { if (pl && g_ph[i].kind) continue; const WCHAR* s = g_ph_pool + g_ph[i].name; int j = 0; for (; j < m; j++) { unsigned x = s[j], y = b[j]; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) break; }
            if (j < m || s[j] != '_') continue; char d[24]; snprintf(d, sizeof d, "_%u_%u_%u", bd & 31, bd >> 5 & 15, bd >> 9); int k = 0; while (d[k] && s[j + k] == (unsigned char)d[k]) k++; if (!d[k] && !s[j + k]) return 1; } } return 0; }
void photos_daily(void) { if (!g_ph_on || !g_ph_log || !g_log || g_load_pending) return; unsigned id = sf_id(); if (g_ph_seen_ok && g_ph_seen_id == id) return; int np = 0; unsigned char** v = tbl_vec(9, &np); if (!v) return; ph_packs(); if (!g_ph_n) { g_ph_seen_ok = 1; g_ph_seen_id = id; fprintf(g_log, "PHOTOS count: no photo packs\n"); return; }
    g_ph_seen_ok = 1; g_ph_seen_id = id; LARGE_INTEGER t0, t1, q; QueryPerformanceCounter(&t0); enum { G_NHL, G_PL, G_CO, G_GM, G_SC, G_N }; static const char* GN[G_N] = { "NHL players", "other players", "coaches", "GMs", "scouts" }; int c[G_N][4]; memset(c, 0, sizeof c); static int miss[2][60]; int nm[2] = { 0, 0 };
    for (int i = 0; i < np; i++) { unsigned char* P = v[i]; if (!P || !readable(P, 0x84) || !P[0x80] || (*(unsigned*)(P + 0x40) & 0x20)) continue; unsigned char* club = *(unsigned char**)(P + 0x34); if (!club || !readable(club, 0x258) || !club_plan(club)) continue; int nhl = club_is_nhl(club), g = -1, job = P[0x77];
        if (*(void**)(P + 0x24)) g = nhl ? G_NHL : G_PL; else if (job == 7 || job == 8 || job == 12 || job == 16) g = G_CO; else if (job == 5) g = G_GM; else if (job == 9 || job == 15) g = G_SC; if (g < 0) continue; int how = PH_NONE; if (ph_stock(P)) how = PH_EXACT; else ph_find(P, &how); c[g][how]++; if (how == PH_NONE && nm[!nhl] < 60) miss[!nhl][nm[!nhl]++] = i; }
    QueryPerformanceCounter(&t1); QueryPerformanceFrequency(&q); fprintf(g_log, "PHOTOS count (leagues in play; exact / same man, other pack or spelling / loose / none):"); for (int g = 0; g < G_N; g++) fprintf(g_log, " %s %d/%d/%d/%d;", GN[g], c[g][PH_EXACT], c[g][PH_SAME], c[g][PH_LOOSE], c[g][PH_NONE]); fprintf(g_log, " %.0f ms\n", (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / q.QuadPart);
    int k = 0; for (int s = 0; s < 2; s++) for (int i = 0; i < nm[s] && k < 60; i++, k++) { char b[64]; unsigned char* P = v[miss[s][i]]; unsigned d = ph_birth(P); name_ascii(P, b, sizeof b); if (k % 10 == 0) fprintf(g_log, "%sPHOTOS without:", k ? "\n" : ""); fprintf(g_log, " %s %u.%u.%u,", b, d & 31, d >> 5 & 15, d >> 9); } if (k) fprintf(g_log, "\n"); }
static void photos_install(void) { if (g_ini[0] && !GetPrivateProfileIntA("photos", "enabled", 1, g_ini)) { logf_("photos: off"); return; } if (g_ini[0]) { g_ph_loose = GetPrivateProfileIntA("photos", "loose", 1, g_ini) != 0; g_ph_ret = GetPrivateProfileIntA("photos", "retired", 1, g_ini) != 0; g_ph_log = GetPrivateProfileIntA("photos", "log", 1, g_ini) != 0; char b[256]; GetPrivateProfileStringA("photos", "last", "1611117815,1556070240,566750802", b, sizeof b, g_ini); for (char* c = b; *c && g_ph_nold < 16; ) { if (*c < '0' || *c > '9') { c++; continue; } g_ph_old[g_ph_nold++] = (int)strtoul(c, &c, 10); } }
    static const unsigned char s[6] = { 0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8 }; if (VA(0x41AB40)[0] != 0x56 || memcmp(VA(0x579CB0), s, 6) || memcmp(VA(0xBD6CE0), s, 6) || memcmp(VA(0x41E6D0), s, 6) || VA(0xBD6D70)[0] != 0x53 || VA(0xC70FD0)[0] != 0x66) { logf_("photos: engine differs, off"); return; }
    g_ph_face = (ph_face_fn)detour(0x176950, s, 6, (void*)ph_face, "photo of a person (0x576950)"); g_ph_on = g_ph_face != 0; }

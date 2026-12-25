/* Sim speed, part "season": the long loads when seasons end (30 April, 29 June - 1 July; box "Updating game data"). See out/SPEED_SEASON.md.
   The engine keeps player statistics, staff history, club records, awards and injuries of past seasons as linked lists in .tmp files. FILE_LLIST::add_node
   (0xC74110), get_nodes (0xC751F0) and update_nodes (0xC75610) each open the file, follow the chain with one seek and two reads per record, and close the file
   again. On the day after a nation's season 0x745640 does that several times for every player of the nation.
   1. While a day slot is worked out these three functions use one open file and a page cache. Same offsets, same bytes, same order of records; written back
      at the end of the slot. Anything unusual (bad offset, missing file, read error) goes to the engine's own function before a byte is changed.
      Any other access to such a file by name (save, load, delete, another open) first writes the cache back and closes it: hooks on the exe's file imports.
   2. The box is drawn at most every redraw_ms.
   No random number is drawn in any of these functions and none of the changed code calls the engine's generator.
   ini [speed] season=1, season_mb=32 (cache size), verify=0 (1: run old and new version of every call, log differences, results of the old one count; slow) */
#define SLN_PB 14
#define SLN_PG (1 << SLN_PB)
#define SLN_NF 12
typedef struct { void* obj; void* name; void* fp; int size, err; unsigned dirty; wchar_t base[64]; } sln_file;
typedef struct { short file; short dirty; int page; } sln_tag;
typedef struct { void* data; int size; void* next; void* prev; } sln_node;                    /* LLIST node 0x10 */
typedef struct { int n; sln_node* head; sln_node* tail; sln_node* it; } sln_list;                /* LLIST 0x10 */
typedef struct { void* name; int rs; void* fp; } sln_ll;                                      /* FILE_LLIST */
typedef void* (__fastcall *sln_open_fn)(void*, const char*); typedef int (__cdecl *sln_close_fn)(void*); typedef int (__cdecl *sln_seek_fn)(void*, int, int); typedef int (__cdecl *sln_tell_fn)(void*);
typedef unsigned (__cdecl *sln_rw_fn)(void*, unsigned, unsigned, void*); typedef void* (__cdecl *sln_new_fn)(unsigned); typedef void (__cdecl *sln_del_fn)(void*, unsigned);
typedef void* (__fastcall *sln_ladd_fn)(void*, void*, const void*, int); typedef void (__fastcall *sln_lfree_fn)(void*);
typedef int (__fastcall *sln_add_fn)(sln_ll*, void*, int*, int*, void*, int); typedef sln_list* (__fastcall *sln_get_fn)(sln_ll*, void*, int, int); typedef int (__fastcall *sln_upd_fn)(sln_ll*, void*, int, int, sln_list*, int);
static sln_open_fn sln_xopen; static sln_close_fn sln_xclose; static sln_seek_fn sln_xseek; static sln_tell_fn sln_xtell; static sln_rw_fn sln_xread, sln_xwrite; static sln_new_fn sln_xnew; static sln_del_fn sln_xdel; static sln_ladd_fn sln_xladd; static sln_lfree_fn sln_xlfree;
static sln_add_fn g_sln_add; static sln_get_fn g_sln_get; static sln_upd_fn g_sln_upd;
static sln_file g_sln_f[SLN_NF]; static sln_tag* g_sln_tag; static unsigned char* g_sln_mem; static unsigned g_sln_pages; static volatile int g_sln_live, g_sln_opening = -1; static int g_sln_verify, g_sln_hold, g_sln_lost, g_sln_inrel;
static unsigned g_sln_chg;   /* +1 whenever records that already stood in a history file may have changed (speed_draft.inc) */
static unsigned g_sln_ops[3], g_sln_back, g_sln_miss, g_sln_wr, g_sln_opens, g_sln_vn, g_sln_vbad, g_sln_werr;
static unsigned sln_slot(int f, int page) { return ((unsigned)page + (unsigned)f * 397u) % g_sln_pages; }
static int sln_len(const sln_file* F, int page) { int o = page << SLN_PB, n = F->size - o; return n > SLN_PG ? SLN_PG : n; }
static int g_sln_broken, g_sln_told; void sln_reset(void) { g_sln_broken = g_sln_told = 0; }   /* a write that failed: no more caching, the user is told */
static int sln_out(sln_file* F, unsigned s, int page, int n) { return !sln_xseek(F->fp, page << SLN_PB, 0) && sln_xwrite(g_sln_mem + ((size_t)s << SLN_PB), 1, (unsigned)n, F->fp) == (unsigned)n; }
static void sln_put(unsigned s) { sln_tag* t = &g_sln_tag[s]; sln_file* F = &g_sln_f[t->file]; t->dirty = 0; F->dirty--; if (g_sln_hold) { g_sln_lost = 1; return; } int n = sln_len(F, t->page);
    if (n > 0 && !sln_out(F, s, t->page, n) && (Sleep(200), !sln_out(F, s, t->page, n))) { F->err = 1; g_sln_broken = 1; if (g_sln_werr++ < 20) logf_("speed season: WRITE ERROR, page %d", t->page); } g_sln_wr++; }
/* page of file f; 0 = cannot be read. fresh = the page starts at or after the end of the data: nothing to read */
static unsigned char* sln_page(int f, int page) { unsigned s = sln_slot(f, page); sln_tag* t = &g_sln_tag[s]; unsigned char* p = g_sln_mem + ((size_t)s << SLN_PB); if (t->file == f && t->page == page) return p;
    if (t->file >= 0 && t->dirty) sln_put(s); t->file = -1; sln_file* F = &g_sln_f[f]; int n = sln_len(F, page); if (n < 0) n = 0;
    if (n && (sln_xseek(F->fp, page << SLN_PB, 0) || sln_xread(p, 1, (unsigned)n, F->fp) != (unsigned)n)) return 0;
    if (n < SLN_PG) memset(p + n, 0, SLN_PG - n); t->file = (short)f; t->page = page; t->dirty = 0; g_sln_miss++; return p; }
static int sln_rd(int f, int off, void* to, int n) { if (off < 0 || n < 0 || off > g_sln_f[f].size - n) return 0; unsigned char* d = to;
    while (n) { int o = off & (SLN_PG - 1), k = SLN_PG - o; if (k > n) k = n; unsigned char* p = sln_page(f, off >> SLN_PB); if (!p) return 0; memcpy(d, p + o, k); d += k; off += k; n -= k; } return 1; }
static void sln_wrt(int f, int off, const void* from, int n) { const unsigned char* d = from; sln_file* F = &g_sln_f[f];
    while (n) { int o = off & (SLN_PG - 1), k = SLN_PG - o; if (k > n) k = n; unsigned char* p = sln_page(f, off >> SLN_PB); if (!p) { F->err = 1; g_sln_broken = 1; if (g_sln_werr++ < 20) logf_("speed season: PAGE LOST at %d", off); return; }
        sln_tag* t = &g_sln_tag[sln_slot(f, off >> SLN_PB)]; if (!t->dirty) { t->dirty = 1; F->dirty++; } memcpy(p + o, d, k); d += k; off += k; n -= k; if (off > F->size) F->size = off; } }
/* are the pages of this range in memory or readable? (called before the first change, so that a write cannot fail half way) */
static int sln_ok(int f, int off, int n) { if (off < 0 || off > g_sln_f[f].size - n) return 0; for (int p = off >> SLN_PB; p <= (off + n - 1) >> SLN_PB; p++) if (!sln_page(f, p)) return 0; return 1; }
static void sln_drop(int f) { for (unsigned s = 0; s < g_sln_pages; s++) if (g_sln_tag[s].file == f) { g_sln_tag[s].file = -1; g_sln_tag[s].dirty = 0; } g_sln_f[f].dirty = 0; }
static void sln_release(int f) { sln_file* F = &g_sln_f[f]; if (!F->fp) return; g_sln_inrel++; g_sln_chg++;
    if (F->dirty) for (int p = 0; p <= F->size >> SLN_PB && F->dirty; p++) { unsigned s = sln_slot(f, p); if (g_sln_tag[s].file == f && g_sln_tag[s].page == p && g_sln_tag[s].dirty) sln_put(s); }
    void* fp = F->fp; sln_drop(f); F->fp = 0; F->obj = 0; F->base[0] = 0; g_sln_live--; if (sln_xclose(fp)) { g_sln_broken = 1; if (g_sln_werr++ < 20) logf_("speed season: CLOSE ERROR"); } g_sln_inrel--; }
static void sln_release_all(void) { for (int i = 0; i < SLN_NF; i++) sln_release(i); }
static int sln_file_of(sln_ll* o) {   /* index of the open file, -1 = use the engine's function */
    if (!g_sln_mem || o->rs < 4 || o->rs > 16384) return -1; int fr = -1;
    for (int i = 0; i < SLN_NF; i++) { if (g_sln_f[i].fp && g_sln_f[i].obj == o) { if (g_sln_f[i].name == o->name && !g_sln_f[i].err) return i; sln_release(i); } if (!g_sln_f[i].fp) fr = i; }
    if (fr < 0) { sln_release_all(); fr = 0; }
    sln_file* F = &g_sln_f[fr]; memset(F, 0, sizeof *F); g_sln_opening = fr; void* fp = sln_xopen(o, "r+b"); g_sln_opening = -1; if (!fp) { F->base[0] = 0; return -1; }
    int sz = sln_xseek(fp, 0, 2) ? -1 : sln_xtell(fp); if (sz < 0 || sz > 0x7FF00000) { sln_xclose(fp); F->base[0] = 0; return -1; }
    F->fp = fp; F->obj = o; F->name = o->name; F->size = sz; g_sln_live++; g_sln_opens++; return fr; }
static void sln_oldfp(sln_ll* o) { if (o->fp) { sln_xclose(o->fp); o->fp = 0; } }   /* the engine's functions begin with this */
#define SLN_MAXN 4096
static unsigned char g_sln_buf[16384];
/* the three functions on the cache; 0 = not done, nothing changed */
static int sln_new_add(sln_ll* o, int* first, int* last, const void* data) { sln_oldfp(o); int f = sln_file_of(o); if (f < 0) return 0; int rs = o->rs, end = g_sln_f[f].size, none = -1; if (end > 0x7FE00000) return 0;
    int app = end & (SLN_PG - 1); if (app && !sln_page(f, end >> SLN_PB)) return 0;                                                                     /* the page the end of the file is in */
    if (*first == -1 && *last == -1) { sln_wrt(f, end, data, rs); sln_wrt(f, end + rs, &none, 4); *last = end; *first = end; return 1; }
    if (*last == -1) { if (!sln_ok(f, *first, rs)) return 0; g_sln_chg++; sln_wrt(f, *first, data, rs); *last = *first; return 1; }
    int l = *last, nx; if (l < 0 || l > end - rs - 4 || !sln_rd(f, l + rs, &nx, 4)) return 0;
    if (nx > -1) { if (!sln_ok(f, nx, rs)) return 0; g_sln_chg++; sln_wrt(f, nx, data, rs); *last = nx; return 1; }
    sln_wrt(f, end, data, rs); sln_wrt(f, end + rs, &none, 4); sln_wrt(f, l + rs, &end, 4); *last = end; return 1; }
static int sln_new_get(sln_ll* o, int first, int last, sln_list** out) { *out = 0; sln_oldfp(o); if (last == -1) return 1; int f = sln_file_of(o), rs = o->rs, nx, cur; if (f < 0 || !sln_rd(f, first, g_sln_buf, rs) || !sln_rd(f, first + rs, &nx, 4)) return 0;
    sln_list* L = sln_xnew(0x10); L->n = 0; L->head = L->tail = L->it = 0; sln_xladd(L, 0, g_sln_buf, (short)rs);
    for (unsigned k = 0; nx != -1 && first != last; k++) { cur = nx; if (k > 1000000 || !sln_rd(f, cur, g_sln_buf, rs)) goto bad; sln_xladd(L, 0, g_sln_buf, (short)rs); if (cur == last) break; if (!sln_rd(f, cur + rs, &nx, 4) || nx == cur) goto bad; }
    *out = L; return 1;
bad: sln_xlfree(L); sln_xdel(L, 0x10); return 0; }
static void* sln_pop(sln_list* L) { sln_node* e = L->it; if (!e) return 0; L->it = e->next; return e->data; }
static int sln_new_upd(sln_ll* o, int first, int last, sln_list* L) { static int at[SLN_MAXN]; if (!L->head || !L->head->data) return 0; if (first == -1 || last == -1) return 0; sln_oldfp(o); int f = sln_file_of(o), rs = o->rs, n = 0, nx = first; if (f < 0) return 0;
    sln_node* e = L->head;   /* first the whole way without writing */
    for (;;) { if (n >= SLN_MAXN || !e || !e->data || !sln_ok(f, nx, rs)) return 0; at[n++] = nx; if (n > 1 && nx == last) break; int c = nx; if (!sln_rd(f, c + rs, &nx, 4)) return 0; if (nx == -1 || first == last) break; e = e->next; }
    L->it = L->head; for (int i = 0; i < n; i++) sln_wrt(f, at[i], sln_pop(L), rs); return 1; }
/* ---- [speed] verify=1: the new version works in memory only, the engine's version on the file; then both are compared ---- */
static int g_sln_vcur = -1; static void sln_vlog(const char* what, sln_ll* o, int a, int b, int c, int d) { if (g_sln_vbad++ < 200) logf_("speed season VERIFY: %s differs, record size %d: %d %d / %d %d", what, o->rs, a, b, c, d); }
static void sln_vbegin(sln_ll* o) { sln_release_all(); sln_oldfp(o); g_sln_hold = 1; g_sln_lost = 0; }
/* closes the file without writing; the changed pages stay in memory for sln_vcheck */
static void sln_vclose(void) { g_sln_hold = 0; g_sln_vcur = -1; for (int i = 0; i < SLN_NF; i++) if (g_sln_f[i].fp) { g_sln_inrel++; sln_xclose(g_sln_f[i].fp); g_sln_inrel--; g_sln_f[i].fp = 0; g_sln_f[i].base[0] = 0; g_sln_live--; g_sln_vcur = i; } }
static void sln_vcheck(sln_ll* o, const char* what) { int f = g_sln_vcur; if (f < 0) return; sln_file* F = &g_sln_f[f]; if (!g_sln_lost) { void* fp = sln_xopen(o, "rb"); if (fp) { sln_xseek(fp, 0, 2); int sz = sln_xtell(fp); if (sz != F->size) sln_vlog(what, o, F->size, sz, 0, 1);
            static unsigned char b[SLN_PG]; for (unsigned s = 0; s < g_sln_pages; s++) if (g_sln_tag[s].file == f) { int n = sln_len(F, g_sln_tag[s].page); if (n > 0 && (sln_xseek(fp, g_sln_tag[s].page << SLN_PB, 0) || sln_xread(b, 1, (unsigned)n, fp) != (unsigned)n || memcmp(b, g_sln_mem + ((size_t)s << SLN_PB), n))) sln_vlog(what, o, g_sln_tag[s].page, n, 0, 2); }
            sln_xclose(fp); } } sln_drop(f); F->obj = 0; }
/* ---- entries ---- */
static volatile int g_sln_active;
static int __fastcall sln_add(sln_ll* o, void* edx, int* first, int* last, void* data, int junk) { if (!g_sln_active) return g_sln_add(o, edx, first, last, data, junk); g_sln_ops[0]++;
    if (g_sln_verify) { int a = *first, b = *last; sln_vbegin(o); int d = sln_new_add(o, first, last, data), na = *first, nb = *last; sln_vclose(); *first = a; *last = b; int r = g_sln_add(o, edx, first, last, data, junk); g_sln_vn++; if (d) { if (na != *first || nb != *last) sln_vlog("add", o, na, nb, *first, *last); sln_vcheck(o, "add (file)"); } else { g_sln_back++; if (g_sln_vcur >= 0) sln_drop(g_sln_vcur); } return r; }
    if (sln_new_add(o, first, last, data)) return 0; g_sln_chg++; g_sln_back++; sln_release_all(); return g_sln_add(o, edx, first, last, data, junk); }
static sln_list* __fastcall sln_get(sln_ll* o, void* edx, int first, int last) { if (!g_sln_active) return g_sln_get(o, edx, first, last); g_sln_ops[1]++; sln_list* L;
    if (g_sln_verify) { sln_vbegin(o); int d = sln_new_get(o, first, last, &L); sln_vclose(); if (g_sln_vcur >= 0) sln_drop(g_sln_vcur); sln_list* R = g_sln_get(o, edx, first, last); g_sln_vn++; if (!d) { g_sln_back++; return R; }
        if (!L != !R) sln_vlog("get (list)", o, L != 0, R != 0, first, last); else if (L) { sln_node *a = L->head, *b = R->head; int i = 0; for (; a && b; a = a->next, b = b->next, i++) if (a->size != b->size || memcmp(a->data, b->data, a->size)) { sln_vlog("get (record)", o, i, a->size, first, last); break; } if (L->n != R->n || (!a != !b)) sln_vlog("get (count)", o, L->n, R->n, first, last); }
        if (L) { sln_xlfree(L); sln_xdel(L, 0x10); } return R; }
    if (sln_new_get(o, first, last, &L)) return L; g_sln_back++; sln_release_all(); return g_sln_get(o, edx, first, last); }
static int __fastcall sln_upd(sln_ll* o, void* edx, int first, int last, sln_list* L, int junk) { if (!g_sln_active) return g_sln_upd(o, edx, first, last, L, junk); g_sln_ops[2]++; g_sln_chg++;
    if (g_sln_verify) { sln_vbegin(o); int d = sln_new_upd(o, first, last, L); void* it = L->it; sln_vclose(); int r = g_sln_upd(o, edx, first, last, L, junk); g_sln_vn++; if (d) { if (it != (void*)L->it) sln_vlog("update (position)", o, 0, 0, first, last); sln_vcheck(o, "update (file)"); } else { g_sln_back++; if (g_sln_vcur >= 0) sln_drop(g_sln_vcur); } return r; }
    if (sln_new_upd(o, first, last, L)) return 0; g_sln_back++; sln_release_all(); return g_sln_upd(o, edx, first, last, L, junk); }
static void sln_bind(void) { sln_xopen = (sln_open_fn)VA(0xC622B0); sln_xclose = (sln_close_fn)VA(0xCF032B); sln_xseek = (sln_seek_fn)VA(0xCF0D29); sln_xtell = (sln_tell_fn)VA(0xCF2B14); sln_xwrite = (sln_rw_fn)VA(0xCF0780); sln_xread = (sln_rw_fn)VA(0xCF09A4);
    sln_xnew = (sln_new_fn)VA(0xCDD56C); sln_xdel = (sln_del_fn)VA(0xCDD819); sln_xladd = (sln_ladd_fn)VA(0xC75D30); sln_xlfree = (sln_lfree_fn)VA(0xC75C90); }
static void sln_cache_init(void) { for (unsigned i = 0; i < g_sln_pages; i++) g_sln_tag[i].file = -1; }
#ifndef SLN_TEST
/* ---- other ways to reach such a file: the exe's own file imports ---- */
static DWORD g_sln_tid; static unsigned g_sln_xopens;
static const wchar_t* sln_basename(const wchar_t* p) { const wchar_t* b = p; for (; *p; p++) if (*p == L'\\' || *p == L'/' || *p == L':') b = p + 1; return b; }
static void sln_seen(const wchar_t* w, int create) { if (!w || GetCurrentThreadId() != g_sln_tid) return; if (create && g_sln_active) g_sln_xopens++; if (g_sln_opening < 0 && (!g_sln_live || g_sln_inrel)) return; const wchar_t* b = sln_basename(w);
    if (g_sln_opening >= 0) { if (create) { int me = g_sln_opening; for (int i = 0; i < SLN_NF; i++) if (i != me && g_sln_f[i].fp && !_wcsicmp(g_sln_f[i].base, b)) sln_release(i);   /* two objects on one file: the newer one gets it */
            int n = 0; for (; b[n] && n < 63; n++) g_sln_f[me].base[n] = b[n]; g_sln_f[me].base[n] = 0; } return; }
    int wild = 0; for (const wchar_t* q = b; *q; q++) if (*q == L'*' || *q == L'?') wild = 1;
    for (int i = 0; i < SLN_NF; i++) if (g_sln_f[i].fp && (wild || !_wcsicmp(g_sln_f[i].base, b))) sln_release(i); }
static HANDLE (WINAPI *sln_o_cf)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); static BOOL (WINAPI *sln_o_del)(LPCWSTR); static BOOL (WINAPI *sln_o_mv)(LPCWSTR, LPCWSTR); static BOOL (WINAPI *sln_o_mvx)(LPCWSTR, LPCWSTR, DWORD);
static BOOL (WINAPI *sln_o_cp)(LPCWSTR, LPCWSTR, BOOL); static HANDLE (WINAPI *sln_o_ff)(LPCWSTR, LPWIN32_FIND_DATAW); static BOOL (WINAPI *sln_o_ga)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
static HANDLE WINAPI sln_h_cf(LPCWSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f) { sln_seen(n, 1); return sln_o_cf(n, a, b, c, d, e, f); }
static BOOL WINAPI sln_h_del(LPCWSTR n) { sln_seen(n, 0); return sln_o_del(n); }
static BOOL WINAPI sln_h_mv(LPCWSTR a, LPCWSTR b) { sln_seen(a, 0); sln_seen(b, 0); return sln_o_mv(a, b); }
static BOOL WINAPI sln_h_mvx(LPCWSTR a, LPCWSTR b, DWORD f) { sln_seen(a, 0); sln_seen(b, 0); return sln_o_mvx(a, b, f); }
static BOOL WINAPI sln_h_cp(LPCWSTR a, LPCWSTR b, BOOL f) { sln_seen(a, 0); sln_seen(b, 0); return sln_o_cp(a, b, f); }
static HANDLE WINAPI sln_h_ff(LPCWSTR n, LPWIN32_FIND_DATAW d) { sln_seen(n, 0); return sln_o_ff(n, d); }
static BOOL WINAPI sln_h_ga(LPCWSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID d) { sln_seen(n, 0); return sln_o_ga(n, l, d); }
static int sln_iat(unsigned va, void** old, void* to) { void** s = (void**)VA(va); DWORD o; if (!VirtualProtect(s, 4, PAGE_READWRITE, &o)) return 0; *old = *s; *s = to; VirtualProtect(s, 4, o, &o); return 1; }
/* ---- how long each step takes: one log line for a slot above slow_ms ---- */
enum { SLT_PASS, SLT_DEVEL, SLT_NATIONS, SLT_COMPS, SLT_CLUBREC, SLT_STATS, SLT_FINANCE, SLT_NATTEAMS, SLT_FIN, SLT_RETIRE, SLT_REGEN, SLT_FIXSWAP, SLT_WRITEBACK, SLT_N };
static const char* const SLN_NAME[SLT_N] = { "contract pass", "development", "nations (all)", "- competitions", "- club records", "- player stats", "- club finance", "national teams", "finance", "retirement", "new players", "fixture year swaps", "write back" };
static unsigned long long g_sln_t[SLT_N], g_sln_t0; static unsigned g_sln_c[SLT_N], g_sln_slow = 1500, g_sln_ms = 100, g_sln_last, g_sln_skip; static int g_sln_fixdepth;
static unsigned long long sln_q(void) { LARGE_INTEGER q; QueryPerformanceCounter(&q); return (unsigned long long)q.QuadPart; }
typedef int (__fastcall *sln_f0)(void*, void*); typedef int (__fastcall *sln_f1)(void*, void*, int); typedef int (__fastcall *sln_f3)(void*, void*, int, int, int);
#define SLN_T0(fn, va, id) static int __fastcall fn(void* c, void* d) { unsigned long long t = sln_q(); int r = ((sln_f0)VA(va))(c, d); g_sln_t[id] += sln_q() - t; g_sln_c[id]++; return r; }
#define SLN_T1(fn, va, id) static int __fastcall fn(void* c, void* d, int a) { unsigned long long t = sln_q(); int r = ((sln_f1)VA(va))(c, d, a); g_sln_t[id] += sln_q() - t; g_sln_c[id]++; return r; }
SLN_T0(sln_t_dev, 0x8A1F20, SLT_DEVEL) SLN_T0(sln_t_nat, 0x8A9140, SLT_NATIONS) SLN_T0(sln_t_comp, 0x8ACA70, SLT_COMPS) SLN_T1(sln_t_rec, 0x6A20C0, SLT_CLUBREC) SLN_T1(sln_t_sta, 0x745640, SLT_STATS) SLN_T1(sln_t_cf, 0x6DE2A0, SLT_FINANCE)
SLN_T1(sln_t_nt, 0x907170, SLT_NATTEAMS) SLN_T1(sln_t_fin, 0x6DB560, SLT_FIN) SLN_T0(sln_t_ret, 0x932720, SLT_RETIRE) SLN_T0(sln_t_reg, 0x933FA0, SLT_REGEN)
static unsigned long long g_sp_pass;    /* speed_parts.inc: contract pass, all slots */
static int __fastcall sln_t_pass(void* c, void* d, int a, int b, int e) { unsigned long long t = sln_q(); int r = ((sln_f3)VA(0x6AEB40))(c, d, a, b, e); g_sln_t[SLT_PASS] += sln_q() - t; g_sln_c[SLT_PASS]++; g_sp_pass += sln_q() - t; return r; }
typedef char (__fastcall *sln_year_fn)(unsigned char*, void*, int); static sln_year_fn g_sln_year;
static char __fastcall sln_year(unsigned char* o, void* edx, int y) { if (*(unsigned short*)(o + 0x1130) == (unsigned short)y) return g_sln_year(o, edx, y); g_sln_c[SLT_FIXSWAP]++; if (g_sln_fixdepth) return g_sln_year(o, edx, y);
    g_sln_fixdepth = 1; unsigned long long t = sln_q(); char r = g_sln_year(o, edx, y); g_sln_t[SLT_FIXSWAP] += sln_q() - t; g_sln_fixdepth = 0; return r; }
/* slot start 0x89E475 (constructor of the day's games) and slot end 0x89F6DC (date = last date processed) */
typedef void* (__fastcall *sln_day_fn)(void*, void*, int, int); typedef void* (__fastcall *sln_date_fn)(void*, void*, void*);
static unsigned long long g_sp_slot0;   /* speed_parts.inc: when this slot began */
static unsigned long long g_sn_all, g_sp_sg;   /* speed_needs.inc: time in the target search since the start; its value when this slot began (speed_parts.inc) */
static unsigned g_ix_gen;              /* speed_index.inc: a new slot, its index is made again */
static void* __fastcall sln_begin(void* o, void* edx, int date, int slot) { g_ix_gen++; g_sln_chg++; g_sp_sg = g_sn_all; g_sln_tid = GetCurrentThreadId(); g_sln_active = !g_sln_broken; memset(g_sln_t, 0, sizeof g_sln_t); memset(g_sln_c, 0, sizeof g_sln_c); memset(g_sln_ops, 0, sizeof g_sln_ops); g_sln_back = g_sln_miss = g_sln_wr = g_sln_opens = g_sln_xopens = g_sln_skip = 0; g_sln_t0 = 0; g_sp_slot0 = sln_q();
    return ((sln_day_fn)VA(0x8E35B0))(o, edx, date, slot); }
static int __fastcall sln_t_first(void* c, void* d, int a, int b, int e) { g_sln_t0 = sln_q(); return sln_t_pass(c, d, a, b, e); }
static void* __fastcall sln_end(void* o, void* edx, void* date) { unsigned long long t = sln_q(); sln_release_all(); g_sln_active = 0; g_sln_chg++; if (g_sln_broken && !g_sln_told) { g_sln_told = 1; MessageBoxA(0, "A history file could not be written (disk full or blocked). Do not overwrite your save. Free some space and load the last save again.", MOD_NAME, MB_OK | MB_ICONWARNING | MB_TASKMODAL); } unsigned long long n = sln_q(); g_sln_t[SLT_WRITEBACK] = n - t; g_sln_c[SLT_WRITEBACK] = 1;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); double k = 1000.0 / (double)f.QuadPart, all = g_sln_t0 ? (n - g_sln_t0) * k : 0;
    if (all >= g_sln_slow) { char b[1024]; int m = 0; for (int i = 0; i < SLT_N && m < 900; i++) if (g_sln_c[i]) m += snprintf(b + m, sizeof b - m, " | %s %.0f (%u)", SLN_NAME[i], g_sln_t[i] * k, g_sln_c[i]); b[m < 1023 ? m : 1023] = 0; unsigned char* d = VA(0xFDA046);
        logf_("speed season: day %d of %d: %.0f ms%s", *(unsigned short*)d + 1, *(unsigned short*)(d + 2), all, b);
        logf_("speed season: history files: %u added, %u read, %u updated, %u by the engine, %u opened, %u pages read, %u written; other files opened %u; box redraws skipped %u; verify %u calls, %u differences", g_sln_ops[0], g_sln_ops[1], g_sln_ops[2], g_sln_back, g_sln_opens, g_sln_miss, g_sln_wr, g_sln_xopens, g_sln_skip, g_sln_vn, g_sln_vbad); }
    return ((sln_date_fn)VA(0xC60630))(o, edx, date); }
/* the career is left (menu, quit): c703a0 is called on both ways out of the day loop */
void sln_slot_leave(void) { sln_release_all(); g_sln_active = 0; }
static void __cdecl sln_leave(void) { sln_release_all(); g_sln_active = 0; ((void (__cdecl *)(void))VA(0xC703A0))(); }
typedef void (__stdcall *sln_box_fn)(const char*, int, int, int, const char*);
static void __stdcall sln_box(const char* txt, int val, int max, int row, const char* sub) { unsigned now = GetTickCount(); if (val > 0 && val < max && now - g_sln_last < g_sln_ms) { g_sln_skip++; volatile unsigned char* nw = VA(0xFD8AC1); unsigned char o = *nw; *nw = 1; ((void (__cdecl *)(void))VA(0xC62A60))(); *nw = o; return; }
    ((sln_box_fn)VA(0xC6F3F0))(txt, val, max, row, sub); g_sln_last = GetTickCount(); }
static void speed_season_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "season", 1, g_ini)) { logf_("speed season: off"); return; }
    g_sln_verify = GetPrivateProfileIntA("speed", "verify", 0, g_ini) != 0; int mb = GetPrivateProfileIntA("speed", "season_mb", 32, g_ini), x = GetPrivateProfileIntA("speed", "redraw_ms", 100, g_ini); if (mb < 4) mb = 4; if (mb > 128) mb = 128; g_sln_ms = (x >= 0 && x <= 1000) ? (unsigned)x : 100;
    x = GetPrivateProfileIntA("speed", "slow_ms", 1500, g_ini); g_sln_slow = x >= 0 ? (unsigned)x : 1500;
    unsigned char* b = (unsigned char*)g_exe_base; sln_bind(); static const unsigned char s6[6] = { 0x81,0xEC,0x0C,0x02,0,0 }, sy[9] = { 0x83,0xEC,0x10,0x53,0x66,0x8B,0x5C,0x24,0x18 };
    /* all or nothing: begin and end of a slot and the three functions belong together */
    struct { unsigned va, to; } C[2] = { { 0x89E475, 0x8E35B0 }, { 0x89F6DC, 0xC60630 } }; int ok = 1; for (int i = 0; i < 2; i++) { unsigned char* t = VA(C[i].va); int rel; memcpy(&rel, t + 1, 4); if (t[0] != 0xE8 || t + 5 + rel != VA(C[i].to)) ok = 0; }
    if (memcmp(VA(0xC74110), s6, 6) || memcmp(VA(0xC751F0), s6, 6) || memcmp(VA(0xC75610), s6, 6)) ok = 0; if (!ok) { logf_("speed season: bytes differ, off"); return; }
    for (; mb >= 4 && !g_sln_mem; mb /= 2) { g_sln_mem = VirtualAlloc(0, (SIZE_T)mb << 20, MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE); if (g_sln_mem) { g_sln_pages = ((unsigned)mb << 20) >> SLN_PB; break; } }
    g_sln_tag = g_sln_mem ? calloc(g_sln_pages, sizeof(sln_tag)) : 0; if (!g_sln_tag) { g_sln_mem = 0; logf_("speed season: no memory, off"); return; } sln_cache_init();
    g_sln_add = (sln_add_fn)detour(0x874110, s6, 6, (void*)sln_add, "history file: add a record (0xC74110)"); g_sln_get = (sln_get_fn)detour(0x8751F0, s6, 6, (void*)sln_get, "history file: read a list (0xC751F0)"); g_sln_upd = (sln_upd_fn)detour(0x875610, s6, 6, (void*)sln_upd, "history file: update a list (0xC75610)");
    if (!g_sln_add || !g_sln_get || !g_sln_upd) { logf_("speed season: a detour failed, the engine's own file access stays"); return; }   /* g_sln_active stays 0: installed ones only pass through */
    int h = sln_iat(0xD13144, (void**)&sln_o_cf, (void*)sln_h_cf) + sln_iat(0xD13154, (void**)&sln_o_del, (void*)sln_h_del) + sln_iat(0xD13164, (void**)&sln_o_mv, (void*)sln_h_mv) + sln_iat(0xD13068, (void**)&sln_o_mvx, (void*)sln_h_mvx) + sln_iat(0xD13160, (void**)&sln_o_cp, (void*)sln_h_cp) + sln_iat(0xD13130, (void**)&sln_o_ff, (void*)sln_h_ff) + sln_iat(0xD13150, (void**)&sln_o_ga, (void*)sln_h_ga);
    if (h != 7) { logf_("speed season: file imports: %d of 7, the engine's own file access stays", h); return; }
    if (!patch_call(b, 0x49F6DC, 0x860630, (void*)sln_end, "season load: end of a day slot (0x89F6DC)") || !patch_call(b, 0x49E475, 0x4E35B0, (void*)sln_begin, "season load: start of a day slot (0x89E475)")) return;
    patch_call(b, 0x4A04DE, 0x8703A0, (void*)sln_leave, "season load: leaving the day loop A (0x8A04DE)"); patch_call(b, 0x4A0545, 0x8703A0, (void*)sln_leave, "season load: leaving the day loop B (0x8A0545)");
    static const struct { unsigned at, to; void* fn; } T[] = { { 0x89F15B, 0x6AEB40, (void*)sln_t_first }, { 0x89F3AC, 0x8A1F20, (void*)sln_t_dev }, { 0x89F41D, 0x8A9140, (void*)sln_t_nat }, { 0x89F423, 0x907170, (void*)sln_t_nt }, { 0x89F46B, 0x6DB560, (void*)sln_t_fin }, { 0x89F485, 0x932720, (void*)sln_t_ret }, { 0x89F48C, 0x933FA0, (void*)sln_t_reg },
        { 0x8A9617, 0x8ACA70, (void*)sln_t_comp }, { 0x8A97EA, 0x6A20C0, (void*)sln_t_rec }, { 0x8A9827, 0x745640, (void*)sln_t_sta }, { 0x8A9960, 0x6DE2A0, (void*)sln_t_cf } }; int nt = 0; for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) nt += patch_call(b, T[i].at - 0x400000, T[i].to - 0x400000, T[i].fn, "season load: timer");
    g_sln_year = (sln_year_fn)detour(0x7B49F0, sy, 9, (void*)sln_year, "fixture year swap 0xBB49F0 (counted)");
    int nb = 0; if (g_sln_ms) { static const unsigned B[] = { 0x8A9431, 0x8A9821, 0x8A9862, 0x8A99FB, 0x8A9B2B, 0x8A9C10, 0x8A9C9C }; for (int i = 0; i < 7; i++) nb += patch_call(b, B[i] - 0x400000, 0x86F3F0, (void*)sln_box, "season load: box"); }
    logf_("speed season: on, cache %u MB, box %d/7, timers %d/11%s", g_sln_pages >> (20 - SLN_PB), nb, nt, g_sln_verify ? ", VERIFY (slow)" : ""); }
#endif

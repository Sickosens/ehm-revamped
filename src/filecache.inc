/* Sim speed, part "career history files". The game keeps its long lists (player career stats, staff and club history ...) as linked lists in *.tmp files and
   FILE_LLIST::get_nodes (0xC751F0) does fopen + fread + fclose for EVERY list it reads. The daily contract pass (0x6AEB40 -> 0x74B9E0 / 0x749E10) reads the career
   stats of player after player, so player_stats_hist.tmp is opened thousands of times a day; opening is the slow part (Windows and the virus scanner look at each open).
   Here the handle of a .tmp file opened for reading only is kept when the game closes it, and handed out again, at position 0, at the next open.
   The bytes always come from the same file through the same ReadFile. A kept handle is really closed before the game writes, deletes, moves or copies any .tmp file,
   and when it has not been used for FC_IDLE ms. A second open while the first is in use goes to Windows as before. [speed] keep_files=1 */
#define FC_N 8
#define FC_IDLE 5000
typedef BOOL (WINAPI *fc_close_fn)(HANDLE); typedef BOOL (WINAPI *fc_del_fn)(LPCWSTR); typedef BOOL (WINAPI *fc_mv_fn)(LPCWSTR, LPCWSTR); typedef BOOL (WINAPI *fc_mvx_fn)(LPCWSTR, LPCWSTR, DWORD); typedef BOOL (WINAPI *fc_cp_fn)(LPCWSTR, LPCWSTR, BOOL);
static fc_close_fn g_fc_close; static fc_del_fn g_fc_del, g_fc_rmd; static fc_mv_fn g_fc_mv; static fc_mvx_fn g_fc_mvx; static fc_cp_fn g_fc_cp;
static struct { HANDLE h; int used; DWORD t; wchar_t path[300]; } g_fc[FC_N]; static CRITICAL_SECTION g_fc_cs; static int g_fc_on; static unsigned g_fc_open, g_fc_reuse, g_fc_drop;
static int fc_tmp(LPCWSTR n) { int k = 0; if (!n) return 0; while (k < 300 && n[k]) k++; return k > 4 && k < 300 && n[k - 4] == L'.' && (n[k - 3] | 32) == L't' && (n[k - 2] | 32) == L'm' && (n[k - 1] | 32) == L'p'; }
/* The film of a detailed game (*.2dg): the game writes it, opens it again to add four bytes, opens it a third time to read it all, and deletes it, all within a moment. Three times Windows and the virus scanner look at it.
   Here the first handle (asked for with the right to read as well) stays open until the film is deleted, another one is made, or somebody moves, copies or deletes files. A film that is not deleted is on the disk as before. [speed] keep_film=1 */
static struct { HANDLE h; int used; DWORD t; wchar_t path[300]; } g_film; static int g_film_on; static unsigned g_film_n[2];
static int fc_film(LPCWSTR n) { int k = 0; if (!n) return 0; while (k < 300 && n[k]) k++; return k > 4 && k < 300 && n[k - 4] == L'.' && n[k - 3] == L'2' && (n[k - 2] | 32) == L'd' && (n[k - 1] | 32) == L'g'; }
static void film_drop(int old_only) { if (g_film.h && !g_film.used && (!old_only || GetTickCount() - g_film.t > FC_IDLE)) { g_fc_close(g_film.h); g_film.h = 0; } }      /* inside g_fc_cs */
static HANDLE film_create(LPCWSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f) { HANDLE r = INVALID_HANDLE_VALUE; EnterCriticalSection(&g_fc_cs);
    if (d == OPEN_EXISTING && g_film.h && !g_film.used && !wcscmp(g_film.path, n)) { LARGE_INTEGER z; z.QuadPart = 0; if (SetFilePointerEx(g_film.h, z, 0, FILE_BEGIN)) { g_film.used = 1; r = g_film.h; g_film_n[1]++; LeaveCriticalSection(&g_fc_cs); return r; } }
    film_drop(0); if (d == CREATE_ALWAYS && a == GENERIC_WRITE && !g_film.h) { r = g_real_cfw(n, a | GENERIC_READ, b, c, d, e, f); if (r != INVALID_HANDLE_VALUE) { g_film.h = r; g_film.used = 1; wcscpy(g_film.path, n); g_film_n[0]++; } }
    LeaveCriticalSection(&g_fc_cs); return r != INVALID_HANDLE_VALUE ? r : g_real_cfw(n, a, b, c, d, e, f); }
/* really close the kept handles nobody is using: all of them, or only those left alone for a while */
static void fc_drop(int old_only) { if (!g_fc_on) return; EnterCriticalSection(&g_fc_cs); film_drop(old_only); DWORD t = GetTickCount(); for (int i = 0; i < FC_N; i++) if (g_fc[i].h && !g_fc[i].used && (!old_only || t - g_fc[i].t > FC_IDLE)) { g_fc_close(g_fc[i].h); g_fc[i].h = 0; g_fc_drop++; } LeaveCriticalSection(&g_fc_cs); }
static HANDLE fc_create(LPCWSTR n, DWORD a, DWORD b, LPSECURITY_ATTRIBUTES c, DWORD d, DWORD e, HANDLE f) {
    if (g_fc_on && g_film_on && fc_film(n)) return film_create(n, a, b, c, d, e, f);
    if (!g_fc_on || !fc_tmp(n)) return g_real_cfw(n, a, b, c, d, e, f);
    if (a != GENERIC_READ || d != OPEN_EXISTING || !(b & FILE_SHARE_READ)) { fc_drop(0); return g_real_cfw(n, a, b, c, d, e, f); }
    EnterCriticalSection(&g_fc_cs); HANDLE r = 0; int spare = -1, known = 0;
    for (int i = 0; i < FC_N && !r; i++) { if (!g_fc[i].h) { if (spare < 0) spare = i; continue; } if (wcscmp(g_fc[i].path, n)) continue; known = 1; if (g_fc[i].used) continue;
        LARGE_INTEGER z; z.QuadPart = 0; if (SetFilePointerEx(g_fc[i].h, z, 0, FILE_BEGIN)) { g_fc[i].used = 1; r = g_fc[i].h; g_fc_reuse++; } else { g_fc_close(g_fc[i].h); g_fc[i].h = 0; known = 0; spare = i; } }
    if (!r) { r = g_real_cfw(n, a, b, c, d, e, f); g_fc_open++; if (r != INVALID_HANDLE_VALUE && !known && spare >= 0) { g_fc[spare].h = r; g_fc[spare].used = 1; wcscpy(g_fc[spare].path, n); } }
    LeaveCriticalSection(&g_fc_cs); return r; }
static BOOL WINAPI fc_close(HANDLE h) { if (g_fc_on && h) { EnterCriticalSection(&g_fc_cs); if (g_film.h == h && g_film.used) { g_film.used = 0; g_film.t = GetTickCount(); LeaveCriticalSection(&g_fc_cs); return TRUE; } for (int i = 0; i < FC_N; i++) if (g_fc[i].h == h && g_fc[i].used) { g_fc[i].used = 0; g_fc[i].t = GetTickCount(); LeaveCriticalSection(&g_fc_cs); return TRUE; } LeaveCriticalSection(&g_fc_cs); } return g_fc_close(h); }
static BOOL WINAPI fc_del(LPCWSTR a) { if (g_fc_on && g_film_on && fc_film(a)) { EnterCriticalSection(&g_fc_cs); film_drop(0); LeaveCriticalSection(&g_fc_cs); } else fc_drop(0); return g_fc_del(a); }      /* a film has nothing to do with the kept lists */
static BOOL WINAPI fc_rmd(LPCWSTR a) { fc_drop(0); return g_fc_rmd(a); }
static BOOL WINAPI fc_mv(LPCWSTR a, LPCWSTR b) { fc_drop(0); BOOL r = g_fc_mv(a, b); DWORD e = GetLastError(); if (r) save_seen_w(b, 1); SetLastError(e); return r; }
static BOOL WINAPI fc_mvx(LPCWSTR a, LPCWSTR b, DWORD c) { fc_drop(0); BOOL r = g_fc_mvx(a, b, c); DWORD e = GetLastError(); if (r) save_seen_w(b, 1); SetLastError(e); return r; }
static BOOL WINAPI fc_cp(LPCWSTR a, LPCWSTR b, BOOL c) { fc_drop(0); BOOL r = g_fc_cp(a, b, c); DWORD e = GetLastError(); if (r) save_seen_w(b, 1); SetLastError(e); return r; }
/* once a game day: let go of files that are no longer being read */
static void fc_daily(void) { if (!g_fc_on) return; fc_drop(1); if (g_log && g_day_seq % 30 == 1) fprintf(g_log, "KEEPFILES opened=%u reused=%u dropped=%u films=%u reused=%u\n", g_fc_open, g_fc_reuse, g_fc_drop, g_film_n[0], g_film_n[1]); }
/* only calls made by the game's exe are changed (its import table); all six imports are needed, otherwise nothing is switched on */
static void filecache_install(unsigned char* base) { if (!g_ini[0] || !GetPrivateProfileIntA("speed", "keep_files", 1, g_ini)) { logf_("history files kept open: off"); return; }
    static const char* N[6] = { "CloseHandle", "DeleteFileW", "RemoveDirectoryW", "MoveFileW", "MoveFileExW", "CopyFileW" }; void* to[6] = { (void*)fc_close, (void*)fc_del, (void*)fc_rmd, (void*)fc_mv, (void*)fc_mvx, (void*)fc_cp }; DWORD* at[6] = { 0 };
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew); IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress) for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress); d->Name; d++) { if (_stricmp((char*)(base + d->Name), "KERNEL32.dll") || !d->OriginalFirstThunk) continue;
        IMAGE_THUNK_DATA* nm = (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk); IMAGE_THUNK_DATA* fn = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; nm->u1.AddressOfData; nm++, fn++) { if (nm->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue; const char* s = (const char*)((IMAGE_IMPORT_BY_NAME*)(base + nm->u1.AddressOfData))->Name; for (int i = 0; i < 6; i++) if (!strcmp(s, N[i])) at[i] = (DWORD*)&fn->u1.Function; } }
    int ok = g_real_cfw != 0; for (int i = 0; i < 6; i++) ok &= at[i] != 0; if (!ok) { logf_("history files kept open: imports not found, off"); return; }
    g_fc_close = (fc_close_fn)*at[0]; g_fc_del = (fc_del_fn)*at[1]; g_fc_rmd = (fc_del_fn)*at[2]; g_fc_mv = (fc_mv_fn)*at[3]; g_fc_mvx = (fc_mvx_fn)*at[4]; g_fc_cp = (fc_cp_fn)*at[5]; InitializeCriticalSection(&g_fc_cs);
    int n = 0; for (int i = 0; i < 6; i++) { DWORD old; if (!VirtualProtect(at[i], 4, PAGE_READWRITE, &old)) continue; *at[i] = (DWORD)to[i]; VirtualProtect(at[i], 4, old, &old); n++; }
    g_fc_on = n == 6; g_film_on = g_fc_on && GetPrivateProfileIntA("speed", "keep_film", 1, g_ini); logf_("history files kept open between reads (career stats): %s, films of detailed games %d", g_fc_on ? "OK" : "FAILED, off", g_film_on); }

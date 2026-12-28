/* EHM Revamped Setup: puts the free fan mod EHM Revamped into the folder of Eastside Hockey Manager 1.5.0 (Steam), turns it off and on, and takes it out again.
   Unofficial. Not affiliated with Sports Interactive, SEGA, the NHL or any club. Questions: Celtic, EHM community Discord.

   It does the same as files\Installer.ps1, step by step, in a window:
     1. checks that the download is complete (names and check sums in files\files.txt)
     2. looks for the game in all Steam libraries and checks that it is the original program 1.5.0
     3. looks for logo packs, photo packs and roster databases (it only reads them)
     4. after a click: adds the files of the mod to the folder of the game. No file of the game is changed or removed
   It starts no other program, uses no network, writes nothing into the registry and does not ask for administrator rights.
   What it reads outside of the package and the folder of the game: where Steam is (registry and libraryfolders.vdf), the folder Documents, the list of running programs (is the game open?).

   First half: the work, in a thread of its own. Second half: the window. */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <commdlg.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <dwmapi.h>

#ifndef DB_SHA      /* the roster database that the lists of the mod were made with */
#define DB_SHA "9FA6FC853E1F233DB06B8FDDFB206DFDA4908D1A7F76E09DFC68F6CC6D1CC2C9"
#define DB_VER L"11.2"
#endif
#define APP_ID   L"301120"
#define EXE_SIZE 12959048u
#define EXE_SHA  "D62935F241959BBF6417D1A4A07C6748343138BD6B87793ECBFEC4298656509B"
#define MARKER   L"ehm_revamped_files.txt"
#define DBMARK   L"ehm_revamped_database.txt"
#define NL       L"\r\n"
typedef WCHAR W;
#define NOINL __attribute__((noinline))

/* ================================================= memory, texts, errors ================================================= */
/* Memory of one job: taken piece by piece, given back all at once. Only the working thread uses it. */
typedef struct Chunk { struct Chunk* next; size_t used, size; } Chunk;
static Chunk* g_mem;
typedef struct { Chunk* c; size_t used; } Mark;
__attribute__((noreturn)) static void stop(const W* t);
static void* take(size_t n) {
    n = (n + 15) & ~(size_t)15;
    if (!g_mem || g_mem->size - g_mem->used < n) {
        size_t s = n > 65536 ? n : 65536; Chunk* c = HeapAlloc(GetProcessHeap(), 0, sizeof(Chunk) + 16 + s);
        if (!c) stop(L"There is not enough memory.");
        c->next = g_mem; c->used = 0; c->size = s; g_mem = c;
    }
    char* p = (char*)(((size_t)(g_mem + 1) + 15) & ~(size_t)15) + g_mem->used; g_mem->used += n; return p;
}
static Mark mark(void) { Mark m = { g_mem, g_mem ? g_mem->used : 0 }; return m; }
static void give_back(Mark m) { while (g_mem != m.c) { Chunk* n = g_mem->next; HeapFree(GetProcessHeap(), 0, g_mem); g_mem = n; } if (g_mem) g_mem->used = m.used; }

/* "stop" leaves the running job at once and comes out at the innermost attempt(). Rule: no file is open when stop is called. */
static void* g_jmp[5]; static const W* g_err; static volatile LONG g_cancel;
static void stop(const W* t) { g_err = t; __builtin_longjmp(g_jmp, 1); }
static NOINL int attempt(void (*f)(void*), void* a) {      /* 1 = stopped, the reason is in g_err */
    void* keep[5]; volatile int bad = 0; memcpy(keep, g_jmp, sizeof keep);
    if (__builtin_setjmp(g_jmp)) bad = 1; else f(a);
    memcpy(g_jmp, keep, sizeof keep); return bad;
}

static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int same(const W* a, const W* b) { return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL; }
static int same_a(const char* a, const char* b) { while (*a && low(*a) == low(*b)) a++, b++; return low(*a) == low(*b); }
static int starts(const W* s, const W* p) { while (*p) if (low(*s++) != low(*p++)) return 0; return 1; }
static int ends(const W* s, const W* e) { int n = lstrlenW(s), m = lstrlenW(e); return n >= m && starts(s + n - m, e); }
static W* join_(const W* first, ...) {      /* the texts one behind the other, up to 0 */
    size_t n = 1; va_list v; const W* s; va_start(v, first); for (s = first; s; s = va_arg(v, const W*)) n += lstrlenW(s); va_end(v);
    W *r = take(n * sizeof(W)), *p = r; va_start(v, first); for (s = first; s; s = va_arg(v, const W*)) while (*s) *p++ = *s++; va_end(v); *p = 0; return r;
}
#define cat(...) join_(__VA_ARGS__, (const W*)0)
#define path(a, b) cat(a, L"\\", b)
static W* num(unsigned n) { W* b = take(24); wsprintfW(b, L"%u", n); return b; }
static W* num_r(unsigned n) { W* b = take(40); wsprintfW(b, L"%6u", n); return b; }
static W* wide(const char* s, int n) { W* r = take((n + 1) * sizeof(W)); for (int i = 0; i < n; i++) r[i] = (unsigned char)s[i]; r[n] = 0; return r; }      /* for names of files: plain letters */
static W* parent(const W* p) { int n = lstrlenW(p); while (n && p[n - 1] != '\\' && p[n - 1] != '/') n--; if (n) n--; W* r = take((n + 1) * sizeof(W)); memcpy(r, p, n * sizeof(W)); r[n] = 0; return r; }
static const W* win_text(DWORD e) {
    if (e == ERROR_ACCESS_DENIED || e == ERROR_WRITE_PROTECT) return L"Windows does not allow it.";
    if (e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION) return L"Another program is using it at the moment.";
    if (e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL) return L"The drive is full.";
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return L"It is not there any more.";
    if (e == ERROR_VIRUS_INFECTED || e == ERROR_VIRUS_DELETED) return L"Your antivirus has stopped it. Please tell Celtic on the EHM community Discord; do not switch your antivirus off.";
    return cat(L"Windows error ", num(e), L".");
}
static void stop_file(const W* what, const W* file, DWORD e) { stop(cat(what, L" ", file, NL, win_text(e))); }

/* ================================================= what the window hears from the work ================================================= */
enum { M_LOG = WM_APP + 1, M_PROG, M_VIEW };
enum { R_WAIT, R_OK, R_BAD, R_LOOK, R_OFF };                       /* the marks of the list on the left */
enum { S_DOWNLOAD, S_NOGAME, S_VERSION, S_BLOCKED, S_READY, S_UPDATE, S_PART, S_ON, S_OFF };
typedef struct {
    int state, busy, installed, on, can_install, db_offer, db_copied, trouble, row[5];
    W sub[5][400], head[120], body[1800], note[500], db_text[300], version[40];
} View;
static HWND g_win; static int g_quiet;
static void say(const W* t) { if (g_quiet) return; size_t n = (lstrlenW(t) + 1) * sizeof(W); W* c = HeapAlloc(GetProcessHeap(), 0, n); if (!c) return; memcpy(c, t, n); if (!PostMessageW(g_win, M_LOG, 0, (LPARAM)c)) HeapFree(GetProcessHeap(), 0, c); }
static void progress(int per_mille) { PostMessageW(g_win, M_PROG, per_mille, 0); }
static void show(const View* v) { View* c = HeapAlloc(GetProcessHeap(), 0, sizeof *c); if (!c) return; memcpy(c, v, sizeof *c); if (!PostMessageW(g_win, M_VIEW, 0, (LPARAM)c)) HeapFree(GetProcessHeap(), 0, c); }
static void text_in(W* to, int room, const W* t) { lstrcpynW(to, t, room); }
#define SET(field, t) text_in(field, sizeof(field) / sizeof(W), t)

/* ================================================= files ================================================= */
static DWORD attr(const W* f) { return GetFileAttributesW(f); }
static int there(const W* f) { return attr(f) != INVALID_FILE_ATTRIBUTES; }
static int is_dir(const W* f) { DWORD a = attr(f); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static int is_link(const W* f) { DWORD a = attr(f); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT); }
typedef struct Ent { struct Ent* next; DWORD attr; ULONGLONG size; W name[1]; } Ent;
static Ent* list(const W* dir, int hidden) {      /* what lies in a folder */
    WIN32_FIND_DATAW d; Ent *first = 0, **at = &first; if (g_cancel) stop(L""); HANDLE h = FindFirstFileW(path(dir, L"*"), &d); if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (!lstrcmpW(d.cFileName, L".") || !lstrcmpW(d.cFileName, L"..") || (!hidden && (d.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN))) continue;
        Ent* e = take(sizeof(Ent) + lstrlenW(d.cFileName) * sizeof(W)); e->next = 0; e->attr = d.dwFileAttributes; e->size = ((ULONGLONG)d.nFileSizeHigh << 32) | d.nFileSizeLow; lstrcpyW(e->name, d.cFileName); *at = e; at = &e->next;
    } while (FindNextFileW(h, &d));
    FindClose(h); return first;
}
#define DIRS(e) if (!((e)->attr & FILE_ATTRIBUTE_DIRECTORY)) continue
#define FILES(e) if ((e)->attr & FILE_ATTRIBUTE_DIRECTORY) continue
typedef struct { unsigned char* p; DWORD n; } Buf;
static Buf read_all(const W* f) {
    HANDLE h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) stop_file(L"This file can not be read:", f, GetLastError());
    LARGE_INTEGER s; Buf b = { 0, 0 }; if (!GetFileSizeEx(h, &s) || s.QuadPart > 200000000) { CloseHandle(h); stop(cat(L"This file is too large: ", f)); }
    CloseHandle(h); b.p = take((size_t)s.QuadPart + 4);      /* closed while memory is taken, because that can stop */
    h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) stop_file(L"This file can not be read:", f, GetLastError());
    BOOL ok = ReadFile(h, b.p, (DWORD)s.QuadPart, &b.n, 0); DWORD e = GetLastError(); CloseHandle(h); if (!ok) stop_file(L"This file can not be read:", f, e);
    memset(b.p + b.n, 0, 4); return b;
}
static void write_all(const W* f, const void* p, DWORD n) {
    HANDLE h = CreateFileW(f, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0); if (h == INVALID_HANDLE_VALUE) stop_file(L"This file can not be written:", f, GetLastError());
    DWORD w = 0; BOOL ok = !n || WriteFile(h, p, n, &w, 0); DWORD e = GetLastError(); CloseHandle(h); if (!ok || w != n) stop_file(L"This file can not be written:", f, ok ? ERROR_DISK_FULL : e);
}
/* A read-only mark, for example of a downloaded file, is taken off. */
static void unlock(const W* f) { DWORD a = attr(f); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY)) SetFileAttributesW(f, a & ~FILE_ATTRIBUTE_READONLY); }
static void del(const W* f) { unlock(f); if (!DeleteFileW(f)) { DWORD e = GetLastError(); if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) stop_file(L"This file can not be removed:", f, e); } }
static void make_dir(const W* d) { if (is_dir(d)) return; W* p = parent(d); if (*p && !is_dir(p)) make_dir(p); if (!CreateDirectoryW(d, 0)) { DWORD e = GetLastError(); if (e != ERROR_ALREADY_EXISTS) stop_file(L"This folder can not be made:", d, e); } }
/* A file goes first under another name into the folder and takes its place only when it is complete, so a broken-off installation leaves no half file. */
static void swap(const W* part, const W* to) { unlock(part); unlock(to); if (!MoveFileExW(part, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DWORD e = GetLastError(); DeleteFileW(part); stop_file(L"This file can not be written:", to, e); } }
static void put(const W* from, const W* to) { W* part = cat(to, L".part"); unlock(part); if (!CopyFileW(from, part, FALSE)) { DWORD e = GetLastError(); DeleteFileW(part); stop_file(L"This file can not be written:", to, e); } swap(part, to); }
static void put_bytes(const W* to, const void* p, DWORD n) { W* part = cat(to, L".part"); unlock(part); write_all(part, p, n); swap(part, to); }
static int empty_dir(const W* d) { return !list(d, 1); }
static void del_tree(const W* d) {      /* a link to another place is taken away, never followed */
    for (Ent* e = list(d, 1); e; e = e->next) { W* f = path(d, e->name); if (!(e->attr & FILE_ATTRIBUTE_DIRECTORY)) del(f); else if (e->attr & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(f); else del_tree(f); }
    if (attr(d) & FILE_ATTRIBUTE_READONLY) unlock(d);
    if (!RemoveDirectoryW(d)) stop_file(L"This folder can not be removed:", d, GetLastError());
}

/* SHA-256 (public standard FIPS 180-4) */
static const DWORD K[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
typedef struct { DWORD h[8]; ULONGLONG n; unsigned char b[64]; } Sha;
static void sha_block(DWORD* h, const unsigned char* p) {
    DWORD w[64], s[8]; int i; for (i = 0; i < 16; i++, p += 4) w[i] = (DWORD)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    for (; i < 64; i++) { DWORD a = w[i - 15], b = w[i - 2]; w[i] = w[i - 16] + w[i - 7] + (ROR(a, 7) ^ ROR(a, 18) ^ (a >> 3)) + (ROR(b, 17) ^ ROR(b, 19) ^ (b >> 10)); }
    memcpy(s, h, 32);
    for (i = 0; i < 64; i++) {
        DWORD t = s[7] + (ROR(s[4], 6) ^ ROR(s[4], 11) ^ ROR(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i], u = (ROR(s[0], 2) ^ ROR(s[0], 13) ^ ROR(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t + u;
    }
    for (i = 0; i < 8; i++) h[i] += s[i];
}
static void sha_start(Sha* s) { static const DWORD H[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 }; memcpy(s->h, H, 32); s->n = 0; }
static void sha_more(Sha* s, const unsigned char* p, DWORD n) {
    DWORD have = (DWORD)(s->n & 63); s->n += n;
    if (have) { DWORD k = 64 - have; if (k > n) k = n; memcpy(s->b + have, p, k); p += k; n -= k; if (have + k < 64) return; sha_block(s->h, s->b); }
    for (; n >= 64; p += 64, n -= 64) sha_block(s->h, p);
    memcpy(s->b, p, n);
}
static void sha_end(Sha* s, char* hex) {
    ULONGLONG bits = s->n * 8; DWORD have = (DWORD)(s->n & 63); s->b[have++] = 0x80; if (have > 56) { memset(s->b + have, 0, 64 - have); sha_block(s->h, s->b); have = 0; }
    memset(s->b + have, 0, 56 - have); for (int i = 0; i < 8; i++) s->b[56 + i] = (unsigned char)(bits >> (56 - 8 * i)); sha_block(s->h, s->b);
    for (int i = 0; i < 64; i++) hex[i] = "0123456789ABCDEF"[(s->h[i / 8] >> (28 - 4 * (i % 8))) & 15];
    hex[64] = 0;
}
static char* sha_file(const W* f) {
    static unsigned char buf[1 << 18]; char* hex = take(65); Sha s; sha_start(&s);
    HANDLE h = CreateFileW(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); if (h == INVALID_HANDLE_VALUE) stop_file(L"This file can not be read:", f, GetLastError());
    for (;;) { DWORD n = 0; if (!ReadFile(h, buf, sizeof buf, &n, 0)) { DWORD e = GetLastError(); CloseHandle(h); stop_file(L"This file can not be read:", f, e); } if (!n) break; if (g_cancel) { CloseHandle(h); stop(L""); } sha_more(&s, buf, n); }
    CloseHandle(h); sha_end(&s, hex); return hex;
}

/* texts: one letter = one byte, as the game reads them. A file that an editor has saved as "Unicode" or with a mark at the beginning is turned back */
static Buf read_text(const W* f) {
    Buf b = read_all(f); W* w; int n;
    if (b.n >= 3 && b.p[0] == 0xEF && b.p[1] == 0xBB && b.p[2] == 0xBF) { n = MultiByteToWideChar(CP_UTF8, 0, (char*)b.p + 3, b.n - 3, 0, 0); w = take((n + 1) * sizeof(W)); MultiByteToWideChar(CP_UTF8, 0, (char*)b.p + 3, b.n - 3, w, n); }
    else if (b.n >= 2 && b.p[0] == 0xFF && b.p[1] == 0xFE) { w = (W*)(b.p + 2); n = (b.n - 2) / 2; }
    else return b;
    Buf r; r.n = n ? WideCharToMultiByte(CP_ACP, 0, w, n, 0, 0, 0, 0) : 0; r.p = take(r.n + 1); if (r.n) WideCharToMultiByte(CP_ACP, 0, w, n, (char*)r.p, r.n, 0, 0); r.p[r.n] = 0; return r;
}
static W* read_utf8(const W* f) { Buf b = read_all(f); int skip = b.n >= 3 && b.p[0] == 0xEF && b.p[1] == 0xBB && b.p[2] == 0xBF ? 3 : 0, n = b.n > (DWORD)skip ? MultiByteToWideChar(CP_UTF8, 0, (char*)b.p + skip, b.n - skip, 0, 0) : 0; W* w = take((n + 1) * sizeof(W)); if (n) MultiByteToWideChar(CP_UTF8, 0, (char*)b.p + skip, b.n - skip, w, n); w[n] = 0; return w; }
typedef struct { const char *p, *end; } Lines;
static int next_line(Lines* l, const char** s, int* n) { if (l->p >= l->end) return 0; const char* q = l->p; while (q < l->end && *q != '\r' && *q != '\n') q++; *s = l->p; *n = (int)(q - l->p); if (q < l->end) q += *q == '\r' && q + 1 < l->end && q[1] == '\n' ? 2 : 1; l->p = q; return 1; }
static Lines lines_of(Buf b) { Lines l = { (char*)b.p, (char*)b.p + b.n }; return l; }
static int ws(int c) { c &= 255; return c == ' ' || (c >= 9 && c <= 13) || c == 0xA0; }
static char* cut_text(const char* s, int n) { char* r = take(n + 1); memcpy(r, s, n); r[n] = 0; return r; }
typedef struct { char* p; DWORD n, room; } Out;      /* a text that grows */
static void add(Out* o, const char* s, DWORD n) { if (o->n + n > o->room) { DWORD r = (o->n + n) * 2 + 4096; char* q = take(r); memcpy(q, o->p, o->n); o->p = q; o->room = r; } memcpy(o->p + o->n, s, n); o->n += n; }
static void add_s(Out* o, const char* s) { add(o, s, lstrlenA(s)); }
static void add_line(Out* o, const char* s, int n) { add(o, s, n); add(o, "\r\n", 2); }

/* ================================================= the download ================================================= */
typedef struct Name { struct Name* next; char sum[65]; const char* a; W* name; } Name;      /* one line "check sum  name" */
static W g_files[2048], g_mod[2048];                                                        /* the folders files and files\mod of the package */
static int hex64(const char* s, int n) { if (n < 66) return 0; for (int i = 0; i < 64; i++) { int c = low(s[i]); if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0; } return ws(s[64]); }
static Name* sum_line(const char* s, int n) {
    if (!hex64(s, n)) return 0; Name* r = take(sizeof *r); r->next = 0; for (int i = 0; i < 64; i++) r->sum[i] = s[i] >= 'a' ? s[i] - 32 : s[i]; r->sum[64] = 0;
    int a = 64; while (a < n && ws(s[a])) a++; while (n > a && ws(s[n - 1])) n--; if (a == n) return 0; r->a = cut_text(s + a, n - a); r->name = wide(s + a, n - a); return r;
}
static Name* sum_list(const W* f) { Name *first = 0, **at = &first, *x; const char* s; int n; if (!there(f)) return 0; Lines l = lines_of(read_text(f)); while (next_line(&l, &s, &n)) if ((x = sum_line(s, n))) { *at = x; at = &x->next; } return first; }
static Name* find(Name* l, const W* n) { Name* r = 0; for (; l; l = l->next) if (same(l->name, n)) r = l; return r; }      /* the last one counts */
static int count(Name* l) { int n = 0; for (; l; l = l->next) n++; return n; }
static int bad_name(const W* s) { for (; *s; s++) if (*s == '\\' || *s == '/' || *s == ':') return 1; return 0; }
static W* db_file(const W* name) { return path(path(g_files, L"database"), name); }
static Name* check_package(int from, int to) {
    W* f = path(g_files, L"files.txt"); if (!there(f)) stop(L"The folder \"files\" is not beside this program. Close it, right click on the zip, choose Extract All, then start it again in the new folder.");
    Name *l = sum_list(f), *x; int n = count(l), i = 0; Mark m;
    for (x = l; x; x = x->next, i++) {
        if (bad_name(x->name)) stop(cat(L"files.txt holds a wrong name: ", x->name));
        m = mark(); W* p = path(g_mod, x->name);
        if (!there(p)) stop(cat(L"A file is missing: ", x->name, L". Your antivirus may have moved it. Please tell Celtic on the EHM community Discord; do not switch your antivirus off."));
        if (lstrcmpA(sha_file(p), x->sum)) stop(cat(L"This file is damaged or was changed: ", x->name, L". Please download the mod again."));
        give_back(m); if (to) progress(from + (to - from) * (i + 1) / n);
    }
    if (n < 5) stop(L"files.txt is damaged. Please download the mod again.");
    for (x = sum_list(path(g_files, L"database.txt")); x; x = x->next) { W* p = db_file(x->name); if (!there(p) || lstrcmpA(sha_file(p), x->sum)) stop(L"A file of the database is missing or damaged. Please download the mod again."); }
    return l;
}
static void package_version(W* to, int room) {      /* the first line of files.txt: "EHM Revamped 2.75: check sums ..." */
    *to = 0; W* f = path(g_files, L"files.txt"); if (!there(f)) return; Buf b = read_text(f); static const char T[] = "EHM Revamped "; int k = sizeof T - 1, i = 0;
    if (b.n < 20 || memcmp(b.p, T, k)) return; for (char* s = (char*)b.p + k; i < room - 1 && ((*s >= '0' && *s <= '9') || *s == '.'); s++) to[i++] = *s; to[i] = 0;
}

/* ================================================= Steam and the game (only read) ================================================= */
typedef struct Str { struct Str* next; W* s; } Str;
static void add_str(Str** l, W* s) { while (*l) l = &(*l)->next; *l = take(sizeof(Str)); (*l)->next = 0; (*l)->s = s; }
static W* full(const W* p) { W* b = take(4096 * sizeof(W)); DWORD n = GetFullPathNameW(p, 4096, b, 0); if (!n || n >= 4096) lstrcpynW(b, p, 4096); n = lstrlenW(b); while (n && (b[n - 1] == '\\' || b[n - 1] == '/')) b[--n] = 0; return b; }
static void reg(Str** l, HKEY root, const W* key, const W* name, REGSAM view) {
    HKEY k; if (RegOpenKeyExW(root, key, 0, KEY_QUERY_VALUE | view, &k)) return; W* b = take(2050 * sizeof(W)); DWORD n = 2048 * sizeof(W), t = 0; memset(b, 0, 2050 * sizeof(W));
    if (!RegQueryValueExW(k, name, 0, &t, (BYTE*)b, &n) && t == REG_SZ && *b) add_str(l, b); RegCloseKey(k);
}
static const W* quoted(const W* s, const W* key, W** val, int any_case) {      /* finds "key"   "value"; gives the place behind it */
    int k = lstrlenW(key);
    for (; *s; s++) {
        if (*s != '"') continue; int i = 0; while (i < k && (any_case ? low(s[1 + i]) == low(key[i]) : s[1 + i] == key[i])) i++;
        if (i < k || s[1 + k] != '"') continue; const W* p = s + k + 2; const W* a = p; while (*p && *p < 256 && ws(*p)) p++; if (p == a || *p != '"') continue;
        a = ++p; while (*p && *p != '"') p++; if (!*p || p == a) continue; *val = take((p - a + 1) * sizeof(W)); memcpy(*val, a, (p - a) * sizeof(W)); (*val)[p - a] = 0; return p + 1;
    }
    return 0;
}
static Str* steam_libraries(void) {
    Str *steam = 0, *libs = 0, *out = 0; W env[MAX_PATH];
    reg(&steam, HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", 0); reg(&steam, HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath", KEY_WOW64_32KEY); reg(&steam, HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath", KEY_WOW64_64KEY);
    DWORD n = GetEnvironmentVariableW(L"ProgramFiles(x86)", env, MAX_PATH); if (n && n < MAX_PATH) add_str(&steam, path(env, L"Steam"));
    for (; steam; steam = steam->next) {
        if (!there(steam->s)) continue; add_str(&libs, steam->s); W* vdf = path(steam->s, L"steamapps\\libraryfolders.vdf"); if (!there(vdf)) continue;
        const W* t = read_utf8(vdf); W* v; while ((t = quoted(t, L"path", &v, 0))) { W *a = v, *b = v; while (*a) { if (*a == '\\' && a[1] == '\\') a++; *b++ = *a++; } *b = 0; add_str(&libs, v); }
    }
    for (; libs; libs = libs->next) { W* f = full(libs->s); Str* o = out; if (!*f || !is_dir(cat(f, L"\\"))) continue; while (o && !same(o->s, f)) o = o->next; if (!o) add_str(&out, f); }      /* a library on a drive that is not there any more is left out */
    return out;
}
static W* find_game(Str* libs) {
    for (; libs; libs = libs->next) {
        W *apps = path(libs->s, L"steamapps"), *acf = path(apps, L"appmanifest_" APP_ID L".acf"), *dir = L"Eastside Hockey Manager", *v; if (there(acf) && quoted(read_utf8(acf), L"installdir", &v, 0)) dir = v;
        W* g = path(path(apps, L"common"), dir); if (there(path(g, L"ehm.exe"))) return g;
    }
    return 0;
}
static int in_steam(const W* g) { W *a = parent(g), *b = parent(a); return ends(a, L"\\common") && ends(b, L"\\steamapps"); }
static W* need_game(const W* g) {
    if (!g) stop(L"Eastside Hockey Manager was not found. You must own it on Steam and have it installed.");
    W* f = full(g); if (!there(path(f, L"ehm.exe"))) stop(cat(L"There is no ehm.exe in: ", f));
    if (!in_steam(f)) stop(cat(L"This is not the folder of a Steam game: ", f, L". The mod works only with the game in your Steam library."));
    return f;
}
static ULONGLONG size_of(const W* f) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(f, GetFileExInfoStandard, &d) ? ((ULONGLONG)d.nFileSizeHigh << 32) | d.nFileSizeLow : 0; }
static int right_exe(const W* g) { W* e = path(g, L"ehm.exe"); return size_of(e) == EXE_SIZE && !lstrcmpA(sha_file(e), EXE_SHA); }
static int has_beta(const W* g) { W *acf = path(parent(parent(g)), L"appmanifest_" APP_ID L".acf"), *v; if (!there(acf)) return 0; const W* t = read_utf8(acf); while ((t = quoted(t, L"BetaKey", &v, 1))) if (same(v, L"public-beta")) return 1; return 0; }
static const W T_BETA[] = L"This is not Eastside Hockey Manager 1.5.0. Steam gives version 1.5.0 only as a public beta. In Steam: right click on the game, Properties, Game Versions & Betas, choose public-beta, wait for the download, then start this again. The mod works only with the original program from Steam.";
static const W T_VERIFY[] = L"This is not the original Eastside Hockey Manager 1.5.0 from Steam. The mod works only with that. If you own the game: in Steam right click on it, Properties, Installed Files, Verify, then start this again.";
static void check_exe(const W* g) { if (!right_exe(g)) stop(has_beta(g) ? T_VERIFY : T_BETA); }
static int game_running(void) {
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W p; int r = 0; if (h == INVALID_HANDLE_VALUE) return 0;
    p.dwSize = sizeof p; for (BOOL ok = Process32FirstW(h, &p); ok && !r; ok = Process32NextW(h, &p)) r = same(p.szExeFile, L"ehm.exe"); CloseHandle(h); return r;
}
static void not_running(void) { if (game_running()) stop(L"Eastside Hockey Manager is running. Close it first, then try again. Nothing was changed."); }
static W* documents(void) { W* b = take(MAX_PATH * 2 * sizeof(W)); *b = 0; if (SHGetFolderPathW(0, CSIDL_PERSONAL, 0, 0, b) != S_OK || !*b) { DWORD n = GetEnvironmentVariableW(L"USERPROFILE", b, MAX_PATH); if (!n || n >= MAX_PATH) stop(L"The folder Documents was not found."); } return b; }
static void can_write(const W* g) {
    W* n = take(100); wsprintfW(n, L"ehm_revamped_test_%08x%08x.tmp", GetCurrentProcessId(), GetTickCount()); W* f = path(g, n);
    HANDLE h = CreateFileW(f, GENERIC_WRITE | DELETE, 0, 0, CREATE_NEW, FILE_FLAG_DELETE_ON_CLOSE, 0); int ok = h != INVALID_HANDLE_VALUE; DWORD e = GetLastError(); if (ok) CloseHandle(h);      /* an empty file that Windows takes away by itself */
    if (!ok && (e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL)) stop(L"The drive of the game is full. Nothing was changed.");
    if (!ok) stop(L"Windows does not allow writing in the folder of the game. Nothing was changed.\r\n\r\nOften this helps: close Steam and the game. If \"Controlled folder access\" of Windows is on, allow this program there. If it still does not work, please tell Celtic on the EHM community Discord.");
}

/* ================================================= logo and photo packs (only read) ================================================= */
static int picture(const W* n) { return ends(n, L".png") || ends(n, L".jpg") || ends(n, L".ehg"); }
static int photo_name(const W* n) {      /* ..._3_11_1997.png */
    if (!picture(n)) return 0; int i = lstrlenW(n) - 5, k; static const int most[3] = { 4, 2, 2 };
    for (int p = 0; p < 3; p++) { for (k = 0; i >= 0 && n[i] >= '0' && n[i] <= '9' && k < most[p]; k++) i--; if (!k || (!p && k != 4) || i < 0 || n[i] != '_') return 0; i--; }
    return 1;
}
static unsigned count_logos(const W* d) { unsigned n = 0; Mark m = mark(); for (Ent* e = list(d, 0); e; e = e->next) { if (e->attr & FILE_ATTRIBUTE_DIRECTORY) { if (!(e->attr & FILE_ATTRIBUTE_REPARSE_POINT)) n += count_logos(path(d, e->name)); } else n += picture(e->name); } give_back(m); return n; }
static unsigned count_photos(const W* d) { unsigned n = 0; Mark m = mark(); for (Ent* e = list(d, 0); e; e = e->next) { FILES(e); n += photo_name(e->name); } give_back(m); return n; }
static void one_pack(const W* f, const W* what, unsigned* l, unsigned* p) {
    if (!there(f)) return;
    unsigned a = count_logos(path(f, L"clubs")) + count_logos(path(f, L"logos\\clubs")), b = count_photos(f) + count_photos(path(f, L"players")) + count_photos(path(f, L"nonplayers"));
    if (a) say(cat(L"  logos:   ", num_r(a), L"  ", what)); if (b) say(cat(L"  photos:  ", num_r(b), L"  ", what)); *l += a; *p += b;
}
static W* workshop(const W* lib) { return path(lib, L"steamapps\\workshop\\content\\" APP_ID); }
static int has_ehm(const W* s) { for (; *s; s++) if (starts(s, L"EHM")) return 1; return 0; }
static void look_packs(Str* libs, const W* g, unsigned* l, unsigned* p) {
    Ent* e; say(L"Packs:");
    for (Str* s = libs; s; s = s->next) { W* w = workshop(s->s); for (e = list(w, 0); e; e = e->next) { DIRS(e); one_pack(path(w, e->name), cat(L"Steam Workshop item ", e->name), l, p); } }
    one_pack(path(g, L"data\\pictures"), L"folder of the game", l, p);
    W* si = path(documents(), L"Sports Interactive"); for (e = list(si, 0); e; e = e->next) { DIRS(e); if (has_ehm(e->name)) { W* d = path(si, e->name); one_pack(path(d, L"pictures"), L"Documents", l, p); one_pack(path(d, L"data\\pictures"), L"Documents", l, p); } }
    if (*l || *p) say(L"  The game uses these packs by itself, and so does the mod. They stay where they are.");
    if (!*l) say(L"  No club logos found. The pages work without them. For real logos open the Steam Workshop of the game and subscribe to a logo pack, for example \"Logo Mega Pack - Premier Pivot Rosters\"; Steam puts it in the right place.");
    if (!*p) say(L"  No player photos found. For photos subscribe to a player photo pack (facepack) in the same Workshop.");
}

/* ================================================= roster databases ================================================= */
/* The game takes a database from a folder of its own in data\database. Found ones are only read. One is copied only when the package brings one and the box is ticked, always into a new folder, never over a file that is
   there. What was copied is written down with its check sum, and only unchanged copies are removed again. */
typedef struct { int offer, seen; W *name, *credit; } DbPlan;
static void one_db(const W* d, const W* id, int in_game, const char* pack, DbPlan* r) {
    W* f = path(d, L"database.db"); if (!there(f)) return; char* s = sha_file(f); r->seen++; const W* t = lstrcmpA(s, DB_SHA) ? L"" : L"  (version " DB_VER L", the one the lists of the mod fit exactly)";
    if (in_game) { say(cat(L"  in the game:     ", id, t)); r->offer |= 2; if (pack && !lstrcmpA(s, pack)) r->offer |= 4; } else say(cat(L"  Steam Workshop:  item ", id, t));
}
static DbPlan db_plan(Str* libs, const W* g) {
    DbPlan r = { 0, 0, 0, 0 }; Ent *e, *k; W* conf = path(g_files, L"database.txt"); const char* pack = 0; say(L"Databases:");
    if (there(conf)) {
        const char* s; int n; Lines l = lines_of(read_text(conf)); while (next_line(&l, &s, &n)) { int v = n > 5 && !memcmp(s, "name=", 5) ? 5 : n > 7 && !memcmp(s, "credit=", 7) ? 7 : 0; if (!v) continue; int a = v; while (a < n && ws(s[a])) a++; while (n > a && ws(s[n - 1])) n--; W* t = wide(s + a, n - a); if (v == 5) r.name = t; else r.credit = t; }
        pack = sha_file(db_file(L"database.db"));
    }
    for (Str* s = libs; s; s = s->next) { W* w = workshop(s->s); for (e = list(w, 0); e; e = e->next) { DIRS(e); W* d = path(w, e->name); one_db(d, e->name, 0, 0, &r); for (k = list(d, 0); k; k = k->next) { DIRS(k); one_db(path(d, k->name), e->name, 0, 0, &r); } } }
    W* own = path(g, L"data\\database"); for (e = list(own, 0); e; e = e->next) { DIRS(e); one_db(path(own, e->name), e->name, 1, pack, &r); }
    W* si = path(documents(), L"Sports Interactive"); for (e = list(si, 0); e; e = e->next) { DIRS(e); if (has_ehm(e->name)) { W* d = path(path(si, e->name), L"databases"); for (k = list(d, 0); k; k = k->next) { DIRS(k); one_db(path(d, k->name), k->name, 1, pack, &r); } } }
    if (pack && r.name && !bad_name(r.name)) { say(cat(L"  in this package: ", r.name, L". ", r.credit ? r.credit : L"")); if (r.offer & 4) say(L"  The game has this database already."); r.offer = !(r.offer & 4); return r; }
    if (!(r.offer & 2)) say(L"  None in the game besides its own. The mod works with any database; its lists of real people fit one of the 2026-27 season best.");
    r.offer = 0; return r;
}
typedef struct Db { struct Db* next; W *sum, *rel; } Db;
static Db* db_marker(const W* g) {      /* lines "check sum  data\database\folder\file" */
    W* f = path(g, DBMARK); Db *first = 0, **at = &first; if (!there(f)) return 0; W* t = read_utf8(f); static const W P[] = L"data\\database\\"; int pl = lstrlenW(P);
    while (*t) {
        W* s = t; while (*t && *t != '\r' && *t != '\n') t++; if (*t) *t++ = 0; int n = lstrlenW(s), i = 0, slash = 0, bad = 0; if (n < 70) continue;
        while (i < 64 && ((s[i] >= '0' && s[i] <= '9') || (low(s[i]) >= 'a' && low(s[i]) <= 'f'))) i++; if (i < 64 || !ws(s[64])) continue; W* r = s + 64; while (*r && *r < 256 && ws(*r)) r++;
        if (!starts(r, P)) continue; for (W* q = r + pl; *q; q++) { if (*q == '\\') slash++; if (*q == '/' || *q == ':' || (*q == '.' && q[1] == '.')) bad = 1; } if (!slash || bad || r[pl] == '\\' || r[lstrlenW(r) - 1] == '\\') continue;
        Db* d = take(sizeof *d); s[64] = 0; d->sum = s; d->rel = r; d->next = 0; *at = d; at = &d->next;
    }
    return first;
}
static void add_w(Out* o, const W* s) { int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, 0, 0, 0, 0); char* b = take(n + 1); WideCharToMultiByte(CP_UTF8, 0, s, -1, b, n, 0, 0); add_s(o, b); }
static void db_walk(const W* d, const W* rel, Name*** at, ULONGLONG* sum) { for (Ent* e = list(d, 0); e; e = e->next) { W *f = path(d, e->name), *r = *rel ? path(rel, e->name) : cat(e->name); if (e->attr & FILE_ATTRIBUTE_DIRECTORY) { db_walk(f, r, at, sum); continue; } Name* x = take(sizeof *x); x->next = 0; x->name = r; *sum += e->size; **at = x; *at = &x->next; } }
typedef struct { const W *g, *name; } DbArg;
static void db_copy(void* v) {
    DbArg* a = v; W *src = path(g_files, L"database"), *to = path(path(a->g, L"data\\database"), a->name); Name *files = 0, **at = &files, *x; ULONGLONG sum = 0; ULARGE_INTEGER fr;
    if (there(to)) { say(cat(L"Database: there is already a folder data\\database\\", a->name, L". It was left as it is, nothing was copied.")); return; }
    db_walk(src, L"", &at, &sum); if (GetDiskFreeSpaceExW(a->g, &fr, 0, 0) && fr.QuadPart < sum + 104857600) { say(L"Database: not enough free space on the drive of the game, nothing was copied."); return; }
    Out o = { 0, 0, 0 }; add_s(&o, "\xEF\xBB\xBF" "EHM Revamped: database files copied by its installer, with check sums. Uninstall.bat removes them only if they are unchanged.\r\n");
    for (Db* d = db_marker(a->g); d; d = d->next) { add_w(&o, d->sum); add_s(&o, "  "); add_w(&o, d->rel); add_s(&o, "\r\n"); }
    for (x = files; x; x = x->next) { lstrcpyA(x->sum, sha_file(path(src, x->name))); add_s(&o, x->sum); add_s(&o, "  data\\database\\"); add_w(&o, a->name); add_s(&o, "\\"); add_w(&o, x->name); add_s(&o, "\r\n"); }
    put_bytes(path(a->g, DBMARK), o.p, o.n);
    for (x = files; x; x = x->next) {
        W *f = path(to, x->name), *s = path(src, x->name); make_dir(parent(f)); if (!CopyFileW(s, f, TRUE)) stop_file(L"This file can not be written:", f, GetLastError()); unlock(f);      /* TRUE = never over a file that is there */
        if (lstrcmpA(sha_file(f), x->sum)) { del(f); say(cat(L"Database: this file could not be copied: ", x->name)); return; }
    }
    say(cat(L"Database: copied to data\\database\\", a->name, L". Choose it when you start a new career. Careers you have are not changed."));
}
static void empty_dirs(const W* d) { for (Ent* e = list(d, 0); e; e = e->next) { DIRS(e); if (!(e->attr & FILE_ATTRIBUTE_REPARSE_POINT)) { W* f = path(d, e->name); empty_dirs(f); if (empty_dir(f)) RemoveDirectoryW(f); } } }
static void db_remove(const W* g) {
    unsigned n = 0, left = 0; Str *dirs = 0, *s; W* base = path(g, L"data\\database");
    for (Db* d = db_marker(g); d; d = d->next) {
        W *f = path(g, d->rel), *top = cat(d->rel + lstrlenW(L"data\\database\\")); for (W* q = top; *q; q++) if (*q == '\\') { *q = 0; break; }
        for (s = dirs; s && !same(s->s, top); s = s->next) { } if (!s) add_str(&dirs, top); if (!there(f)) continue; char* h = sha_file(f);
        if (same(wide(h, 64), d->sum)) { del(f); n++; } else left++;
    }
    for (s = dirs; s; s = s->next) { W* d = path(base, s->s); if (is_dir(d) && !is_link(d)) { empty_dirs(d); if (empty_dir(d)) RemoveDirectoryW(d); } }
    if (there(path(g, DBMARK))) del(path(g, DBMARK));
    if (n) say(cat(L"Database files copied by the installer and removed: ", num(n))); if (left) say(cat(L"Database files that you have changed since then stay: ", num(left)));
}

/* ================================================= the list of what was added ================================================= */
static Name* read_marker(const W* g) { return sum_list(path(g, MARKER)); }
/* d3d9.dll is also the name that ReShade and similar tools use: only a file that is really ours is renewed or removed */
static int is_ours(const W* f) {
    Mark m = mark(); Buf b = read_all(f); static const char T[] = "The file ehm_modern.dll of EHM Revamped"; DWORD n = 0, i; int k = sizeof T - 1, r = 0; for (i = 0; i < b.n; i++) if (b.p[i]) b.p[n++] = b.p[i];
    for (i = 0; i + k <= n && !r; i++) r = b.p[i] == 'T' && !memcmp(b.p + i, T, k); give_back(m); return r;
}
static int is_list(const W* n) { return starts(n, L"ehm_modern_") && lstrlenW(n) > 15 && (ends(n, L".csv") || ends(n, L".cfg")); }
/* lists of the mod (csv, cfg) that are not as this installer has put them there: the player has edited them, for example with the EHM Revamped Editor */
static Name* own_lists(const W* g, Name* had) {
    Name *first = 0, **at = &first;
    for (; had; had = had->next) {
        if (!is_list(had->name) || same(had->name, L"ehm_modern_events.cfg")) continue; W *f = path(g, had->name), *m = path(g_mod, had->name); if (!there(f)) continue; char* x = sha_file(f);
        if (lstrcmpA(x, had->sum) && !(there(m) && !lstrcmpA(sha_file(m), x))) { Name* c = take(sizeof *c); *c = *had; c->next = 0; *at = c; at = &c->next; }      /* the same as in this package: put there by an update that was broken off, not edited */
    }
    return first;
}
static int career_name(const W* n) { int l = lstrlenW(n); if (!starts(n, L"ehm_") || !ends(n, L".dat")) return 0; for (int i = 5; i < l - 5; i++) if (n[i] == '_') return 1; return 0; }
static W* career_folder(void) { return path(documents(), L"EHM Revamped career files"); }

/* The game's own text file is only read. A new file beside it holds its lines and the mod's:
   "# base: sum" = the lines for the game file with this check sum, "@ 1310" = the next lines stand behind line 1310, "- 7" = line 7 is left out, "& 7" = line 7 once more */
typedef struct { const char* s; int n; } Ln;
static Ln* split(Buf b, int* n) { int c = 1; DWORD i, a = 0; for (i = 0; i + 1 < b.n; i++) if (b.p[i] == '\r' && b.p[i + 1] == '\n') c++, i++; Ln* l = take(c * sizeof *l); c = 0; for (i = 0; i + 1 < b.n; i++) if (b.p[i] == '\r' && b.p[i + 1] == '\n') { l[c].s = (char*)b.p + a; l[c++].n = i - a; a = i + 2; i++; } l[c].s = (char*)b.p + a; l[c++].n = b.n - a; *n = c; return l; }
static int number_line(Ln l, char c) { if (l.n < 3 || l.n > 9 || l.s[0] != c || l.s[1] != ' ') return -1; int v = 0; for (int i = 2; i < l.n; i++) { if (l.s[i] < '0' || l.s[i] > '9') return -1; v = v * 10 + l.s[i] - '0'; } return v; }
static int sum_after(Ln l, const char* t, char* sum) { int k = lstrlenA(t); if (l.n < k + 64) return 0; for (int i = 0; i < k; i++) if (low(l.s[i]) != low(t[i])) return 0; for (int i = 0; i < 64; i++) { char c = l.s[k + i]; if (!((c >= '0' && c <= '9') || (low(c) >= 'a' && low(c) <= 'f'))) return 0; sum[i] = c >= 'a' ? c - 32 : c; } sum[64] = 0; return 1; }
static int make_text(const W* g, const W* out) {
    W* file = path(g, L"data\\match events\\events_eng.cfg"); if (!there(file)) return 0;
    char *have = sha_file(file), want[65] = "", sum[65]; int no, nn, i, k, where = -1, mine = 0, found = 0, first = 1; Ln *old = split(read_all(file), &no), *new = split(read_all(path(g_mod, L"commentary_lines.txt")), &nn);
    char* cut = take(no + 1); memset(cut, 0, no + 1); int *head = take((no + 1) * sizeof(int)), *tail = take((no + 1) * sizeof(int)), *next = take(nn * sizeof(int)); for (i = 0; i <= no; i++) head[i] = tail[i] = -1;
    for (i = 0; i < nn; i++) {
        if (sum_after(new[i], "# sha256 of the result: ", sum)) { lstrcpyA(want, sum); continue; }
        if (sum_after(new[i], "# base: ", sum)) { mine = !lstrcmpA(sum, have); found |= mine; where = -1; continue; }
        if (!mine || (new[i].n && new[i].s[0] == '#')) continue;
        if ((k = number_line(new[i], '-')) >= 0) { if (k >= 1 && k <= no) cut[k - 1] = 1; continue; }
        if ((k = number_line(new[i], '@')) >= 0) { where = k <= no ? k : -1; if (where >= 0) head[k] = tail[k] = -1; continue; }
        if (where < 0) continue; if ((k = number_line(new[i], '&')) >= 1 && k <= no) new[i] = old[k - 1];
        next[i] = -1; if (tail[where] < 0) head[where] = i; else next[tail[where]] = i; tail[where] = i;
    }
    if (!found) return 0; Out o = { 0, 0, 0 };
#define LINE(l) do { if (!first) add(&o, "\r\n", 2); first = 0; add(&o, (l).s, (l).n); } while (0)
    for (i = 0; i <= no; i++) { for (k = head[i]; k >= 0; k = next[k]) LINE(new[k]); if (i < no && !cut[i]) LINE(old[i]); }
    put_bytes(out, o.p, o.n); if (lstrcmpA(sha_file(out), want)) { del(out); return 0; } return 1;
}

/* An update keeps what you have changed yourself: a value that differs from the delivered file of the last version is taken over. */
typedef struct Key { struct Key* next; const char *sec, *key, *val; int used; } Key;
static int section(const char* s, int n, const char** name) { int a = 0, b; while (a < n && ws(s[a])) a++; if (a >= n || s[a] != '[') return 0; for (b = a + 2; b < n; b++) if (s[b] == ']') { *name = cut_text(s + a + 1, b - a - 1); return 1; } return 0; }
static int key_line(const char* s, int n, const char** k, const char** v) {
    int a = 0, e, b; while (a < n && ws(s[a])) a++; if (a >= n || s[a] == ';' || s[a] == '=') return 0; for (e = a; e < n && s[e] != '='; e++) { } if (e >= n) return 0;
    for (b = e; b > a && ws(s[b - 1]); b--) { } *k = cut_text(s + a, b - a); a = e + 1; while (a < n && ws(s[a])) a++; for (e = a; e < n && s[e] != ';'; e++) { } while (e > a && ws(s[e - 1])) e--; *v = cut_text(s + a, e - a); return 1;
}
static Key* find_key(Key* l, const char* sec, const char* key) { for (; l; l = l->next) if (same_a(l->key, key) && same_a(l->sec, sec)) return l; return 0; }
static Key* read_ini(const W* f) {
    Key *first = 0, **at = &first, *x; const char *s, *sec = "", *k, *v; int n; Lines l = lines_of(read_text(f));
    while (next_line(&l, &s, &n)) { if (section(s, n, &sec)) continue; if (!key_line(s, n, &k, &v)) continue; if ((x = find_key(first, sec, k))) { x->val = v; continue; } x = take(sizeof *x); x->next = 0; x->sec = sec; x->key = k; x->val = v; x->used = 0; *at = x; at = &x->next; }
    return first;
}
static int update_ini(const W* g) {
    W *fresh = path(g_mod, L"ehm_modern.ini"), *now = path(g, L"ehm_modern.ini"), *was = path(g, L"ehm_modern_delivered.ini"); int kept = 0;
    if (there(now) && there(was)) {
        Key *a = read_ini(now), *b = read_ini(was), *c = read_ini(fresh), *x, *y; const char *s, *sec = "", *d; int n; Out o = { 0, 0, 0 };
        for (x = a; x; x = x->next) x->used = !*x->sec || find_key(b, x->sec, x->key) || find_key(c, x->sec, x->key);      /* not used = what the mod itself or the player has added and no delivered file holds */
        Lines l = lines_of(read_text(fresh));
        while (next_line(&l, &s, &n)) {
            if (section(s, n, &sec)) { add_line(&o, s, n); for (x = a; x; x = x->next) if (!x->used && same_a(x->sec, sec)) { x->used = 1; add_s(&o, x->key); add_s(&o, "="); add_line(&o, x->val, lstrlenA(x->val)); } continue; }
            if (n && !ws(s[0]) && s[0] != ';' && s[0] != '=') {
                int e = 0; while (e < n && s[e] != '=') e++;
                if (e < n) { d = cut_text(s, e); x = find_key(a, sec, d); y = find_key(b, sec, d); if (x && y && !same_a(x->val, y->val)) { add(&o, s, e + 1); add_line(&o, x->val, lstrlenA(x->val)); kept++; continue; } }
            }
            add_line(&o, s, n);
        }
        for (x = a; x; x = x->next) if (!x->used) { add_s(&o, "\r\n["); add_s(&o, x->sec); add_s(&o, "]\r\n"); for (y = x; y; y = y->next) if (!y->used && same_a(y->sec, x->sec)) { add_s(&o, y->key); add_s(&o, "="); add_line(&o, y->val, lstrlenA(y->val)); if (y != x) y->used = 1; } x->used = 1; }
        put_bytes(now, o.p, o.n);
    } else put(fresh, now);
    put(fresh, was); return kept;
}

/* The new look and the trophy pictures: the same files, the same names and the same stamps as the mod itself uses, so that the skin is in the list at the first start already.
   If anything goes wrong here nothing is lost: the mod does it at its first start. A trophy picture that is there already from the player himself stays. */
typedef void (*pak_fn)(const W* g, const W* name, const unsigned char* p, DWORD n, int flag);
static DWORD u32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (DWORD)p[3] << 24; }
static int pak_read(const W* file, const W* g, pak_fn f, int flag, int from, int to, DWORD* version) {
    Buf b = read_all(file); if (b.n < 16 || memcmp(b.p, "EHMSKIN1", 8) || u32(b.p + 12) > 5000) stop(L"not readable"); DWORD c = u32(b.p + 12), q = 16, i; *version = u32(b.p + 8);
    for (int round = 0; round < 2; round++) for (q = 16, i = 0; i < c; i++) {      /* first a look at all names, then the work */
        if (b.n - q < 6) stop(L"not readable"); DWORD nl = b.p[q] | b.p[q + 1] << 8, size = u32(b.p + q + 2); q += 6; if (nl > b.n - q || size > b.n - q - nl) stop(L"not readable"); Mark m = mark(); const W* n = wide((char*)b.p + q, nl); q += nl;
        if (!round) { int bad = 0; for (const W* s = n; *s; s++) if (*s == ':' || (*s == '.' && s[1] == '.')) bad = 1; if (bad || !(starts(n, L"data\\skins\\rinkside") || starts(n, L"data\\fonts\\SairaCondensed") || starts(n, L"modern_trophies\\"))) stop(L"a name that does not belong there"); }
        else { f(g, n, b.p + q, size, flag); if (to && !(i & 15)) progress(from + (int)((to - from) * i / c)); }
        q += size; give_back(m);
    }
    return c;
}
static void unpack_one(const W* g, const W* name, const unsigned char* p, DWORD n, int own) { W* f = path(g, name); make_dir(parent(f)); if (own && there(f)) return; if (starts(name, L"data\\")) unlock(f); write_all(f, p, n); }
typedef struct { const W *g, *pak, *stamp; int keep, from, to, n; } PakArg;
static void unpack_job(void* v) { PakArg* a = v; DWORD ver; W* t = path(a->g, a->stamp); int own = a->keep && !there(t); a->n = pak_read(path(g_mod, a->pak), a->g, unpack_one, own, a->from, a->to, &ver); char b[24]; wsprintfA(b, "%u\r\n", ver); write_all(t, b, lstrlenA(b)); }
static void unpack(const W* g, const W* pak, const W* stamp, int keep, const W* what, int from, int to) { PakArg a = { g, pak, stamp, keep, from, to, 0 }; if (attempt(unpack_job, &a)) say(cat(what, L" will be put in place at the first start of the game (", g_err, L").")); else say(cat(what, L": ", num(a.n), L" files in place.")); }
/* takes out the trophy pictures that are still the ones of the mod; others stay */
static void trophy_out(const W* g, const W* name, const unsigned char* p, DWORD n, int flag) { (void)p; (void)flag; W* f = path(g, name); if (there(f) && !is_dir(f) && size_of(f) == n) del(f); }
static void trophies_job(void* v) { const W* g = v; DWORD ver; W *d = path(g, L"modern_trophies"), *t = path(d, L"version.txt"); pak_read(path(g, L"ehm_modern_trophies.pak"), g, trophy_out, 0, 0, 0, &ver); if (there(t)) del(t); if (empty_dir(d)) { if (!RemoveDirectoryW(d)) stop(win_text(GetLastError())); } else say(L"Your own pictures in modern_trophies stay."); }
static void remove_trophies(const W* g) { W* d = path(g, L"modern_trophies"); if (!is_dir(d) || is_link(d) || !there(path(g, L"ehm_modern_trophies.pak"))) return; if (attempt(trophies_job, (void*)g)) say(cat(L"The folder modern_trophies could not be taken out: ", g_err)); }

/* ================================================= install, on and off, uninstall ================================================= */
static W g_game[2048]; static int g_ask_skin, g_ask_db;      /* the folder of the game; the answers from the window */
static int g_changed;                                        /* 0 = it can still be said that nothing was changed */
static const W* conflict(const W* g, Name* names, Name* had) {      /* never over something that is not ours */
    for (; names; names = names->next) {
        W* f = path(g, names->name); int d3d = same(names->name, L"d3d9.dll"); if (!there(f) || (find(had, names->name) && !(d3d && !is_ours(f)))) continue;
        if (d3d) return L"There is already a d3d9.dll of another program in the folder of the game (ReShade and similar tools use this name). Both cannot work together. Nothing was changed.";
        return cat(L"There is already a file ", names->name, L" in the folder of the game that this installer has not put there. Nothing was changed.");
    }
    return 0;
}
static void install(void* v) {
    (void)v; g_changed = 0; say(L""); say(L"INSTALL"); Name *names = check_package(0, 150), *x; const W *g = need_game(g_game), *c; check_exe(g); not_running(); Name* had = read_marker(g);
    if ((c = conflict(g, names, had))) stop(c); can_write(g); progress(170);
    DbPlan db = { 0, 0, 0, 0 }; if (g_ask_db) { int q = g_quiet; g_quiet = 1; db = db_plan(steam_libraries(), g); g_quiet = q; }
    Name *mine = own_lists(g, had), *m; Out o = { 0, 0, 0 }; add_s(&o, "EHM Revamped: files added by its installer, with check sums. Uninstall.bat needs this list.\r\n");
    for (x = names; x; x = x->next) { m = find(mine, x->name); add_s(&o, m ? m->sum : x->sum); add_s(&o, "  "); add_line(&o, x->a, lstrlenA(x->a)); }      /* an edited list keeps the sum of the delivered one, so that it is still known as edited */
    static const char* const more[2] = { "ehm_modern_events.cfg", "ehm_modern_delivered.ini" }; for (int i = 0; i < 2; i++) { for (int k = 0; k < 64; k++) add(&o, "0", 1); add_s(&o, "  "); add_line(&o, more[i], lstrlenA(more[i])); }
    g_changed = 1; put_bytes(path(g, MARKER), o.p, o.n);      /* first, so that a broken-off installation can be repeated or removed */
    int n = count(names), i = 0;
    for (x = names; x; x = x->next) {
        progress(200 + 250 * i++ / n); if (same(x->name, L"ehm_modern.ini") || same(x->name, L"commentary_lines.txt") || same(x->name, L"d3d9.dll")) continue; W *from = path(g_mod, x->name), *to = path(g, x->name);
        if ((m = find(mine, x->name))) { if (lstrcmpA(x->sum, m->sum)) put(from, cat(to, L".new")); continue; }      /* a list he has edited stays; the new one lies beside it */
        put(from, to); if (!there(to) || lstrcmpA(sha_file(to), x->sum)) stop(cat(L"This file could not be copied: ", x->name, L". Press Install again. If it comes back, your antivirus may have moved it; please tell Celtic on the EHM community Discord."));
    }
    say(cat(L"Files of the mod: ", num(n - 1), L" in the folder of the game."));
    if (mine) { W* t = mine->name; for (m = mine->next; m; m = m->next) t = cat(t, L", ", m->name); say(cat(L"Lists you have edited yourself stay as they are: ", t, L". Where this version brings a newer one, it lies beside yours with .new at the end.")); }
    int kept = update_ini(g); if (kept) say(cat(L"Your own settings kept: ", num(kept)));
    if (!make_text(g, path(g, L"ehm_modern_events.cfg"))) say(L"The commentary file of your game was changed by you or by another mod, so the extra commentary is left out. Everything else works.");
    W* cf = career_folder(); int k = 0; if (is_dir(cf)) for (Ent* e = list(cf, 0); e; e = e->next) { FILES(e); W* t = path(g, e->name); if (career_name(e->name) && !there(t)) { put(path(cf, e->name), t); k++; } } if (k) say(cat(L"Career files of an earlier installation put back: ", num(k)));
    progress(480); if (g_ask_db && db.offer) { DbArg a = { g, db.name }; if (attempt(db_copy, &a)) say(cat(L"Database: not copied (", g_err, L"). The mod itself is not affected.")); }
    unpack(g, L"ehm_modern_skin.pak", L"data\\skins\\rinkside\\version.txt", 0, L"The new look", 500, 900); unpack(g, L"ehm_modern_trophies.pak", L"modern_trophies\\version.txt", 1, L"Trophy pictures", 900, 980);
    put(path(g_mod, L"d3d9.dll"), path(g, L"d3d9.dll")); progress(1000);      /* last: from now on the mod is on */
    say(L"Done. Start Eastside Hockey Manager in your Steam library, as always."); say(L"The new look comes on by itself at the first start. To change it: Preferences, Display, Skins.");
}
static int mod_on(const W* g) { Key* k = find_key(read_ini(path(g, L"ehm_modern.ini")), "mod", "enabled"); return !k || lstrcmpA(k->val, "0"); }
static void switch_mod(void* v) {
    (void)v; g_changed = 0; say(L""); W *g = need_game(g_game), *ini = path(g, L"ehm_modern.ini"); if (!read_marker(g) || !there(ini)) stop(L"EHM Revamped is not installed."); not_running(); can_write(g);
    int on = mod_on(g), n, done = 0; const char *s, *sec = "", *k, *val, *line = on ? "enabled=0" : "enabled=1"; Out o = { 0, 0, 0 }; Lines l = lines_of(read_text(ini));
    while (next_line(&l, &s, &n)) { if (!section(s, n, &sec) && same_a(sec, "mod") && key_line(s, n, &k, &val) && same_a(k, "enabled")) { s = line; n = 9; done = 1; } add_line(&o, s, n); }
    if (!done) { add_s(&o, "\r\n[mod]\r\n"); add_line(&o, line, 9); }
    g_changed = 1; put_bytes(ini, o.p, o.n);
    say(on ? L"The mod is now OFF. The game starts as it came from Steam. Careers started with the mod are best left alone until it is on again." : L"The mod is now ON.");
}
static int part_name(const W* n) { if (!ends(n, L".part")) return 0; W* b = cat(n); b[lstrlenW(b) - 5] = 0; return starts(b, L"ehm_modern") || same(b, MARKER) || same(b, L"commentary_lines.txt") || same(b, L"d3d9.dll") || (starts(b, L"ehm_") && ends(b, L".dat") && lstrlenW(b) > 8); }
static int move_out(const W* from, const W* to) { unlock(to); if (!CopyFileW(from, to, FALSE)) stop_file(L"This file can not be written:", to, GetLastError()); if (lstrcmpA(sha_file(from), sha_file(to))) return 0; del(from); return 1; }
static void uninstall(void* v) {
    (void)v; g_changed = 0; say(L""); say(L"UNINSTALL"); W *g = need_game(g_game), *f; Name* had = read_marker(g); if (!had) stop(cat(L"EHM Revamped is not installed in: ", g)); not_running(); can_write(g); say(cat(L"Folder: ", g)); progress(50);
    unsigned c = 0, n = 0; Ent *all = list(g, 0), *e; W* to = career_folder(); g_changed = 1;
    for (e = all; e; e = e->next) { FILES(e); if (!career_name(e->name)) continue; if (!c++) make_dir(to); move_out(path(g, e->name), path(to, e->name)); }
    if (c) say(cat(L"What the mod remembers of your careers: ", num(c), L" files moved to ", to));
    Str* ed = 0; for (Name* x = own_lists(g, had); x; x = x->next) add_str(&ed, x->name);
    for (e = all; e; e = e->next) { FILES(e); if ((starts(e->name, L"ehm_modern") && ends(e->name, L".bak")) || same(e->name, L"ehm_modern_situations.csv")) add_str(&ed, e->name); }
    if (ed) { SYSTEMTIME t; GetLocalTime(&t); W* b = take(100); wsprintfW(b, L"lists %04u-%02u-%02u %02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); to = path(to, b); make_dir(to); for (Str* s = ed; s; s = s->next) if (there(f = path(g, s->s))) move_out(f, path(to, s->s)); say(cat(L"Lists you have edited and their backups: moved to ", to)); }
    progress(250);
    for (e = list(g, 0); e; e = e->next) { FILES(e); int l = lstrlenW(e->name); W* b = cat(e->name); if (l > 4) b[l - 4] = 0; if ((ends(e->name, L".new") && is_list(b)) || part_name(e->name)) del(path(g, e->name)); }      /* .part: left by a broken-off installation */
    remove_trophies(g); progress(400);
    static const W* const logs[6] = { L"ehm_modern.log", L"ehm_modern_prev.log", L"ehm_modern_second.log", L"ehm_modern_crash.txt", L"ehm_modern_crash_tail.txt", L"ehm_modern_loader.txt" };
    Str* go = 0; for (Name* x = had; x; x = x->next) add_str(&go, x->name); for (int i = 0; i < 6; i++) add_str(&go, (W*)logs[i]);
    for (; go; go = go->next) {
        const W* k = go->s; if (bad_name(k) || !(starts(k, L"ehm_modern") || starts(k, L"commentary_lines") || same(k, L"d3d9.dll")) || !there(f = path(g, k))) continue;
        if (same(k, L"d3d9.dll") && !is_ours(f)) { say(L"The d3d9.dll in the folder is from another program and stays."); continue; } del(f); n++;
    }
    progress(600);
    if (g_ask_skin) {
        static const W* const own[4] = { L"data\\skins\\rinkside.skn", L"data\\skins\\rinkside.col", L"data\\fonts\\SairaCondensed-Bold.otf", L"data\\fonts\\SairaCondensed-LICENSE.txt" };
        W* d = path(g, L"data\\skins\\rinkside"); if (is_dir(d) && !is_link(d)) del_tree(d); for (int i = 0; i < 4; i++) if (there(f = path(g, own[i]))) { del(f); n++; }
    }
    progress(800); db_remove(g); del(path(g, MARKER)); progress(950);
    say(cat(L"Done, ", num(n), right_exe(g) ? L" files removed. The game is as it was before." : L" files removed. The ehm.exe is not the original 1.5.0 any more, for example because Steam has changed the version; this program has not touched it.")); progress(1000);
}

/* ================================================= how things stand ================================================= */
typedef struct { const W* folder; View* v; Str* libs; Name* names; } Look;
static void look_package(void* a) { Look* l = a; l->names = check_package(0, l->v->busy ? 400 : 0); }
static void look_libs(void* a) { ((Look*)a)->libs = steam_libraries(); }
static void look_game(void* a) { Look* l = a; const W* g = l->folder; if (!g || !*g) g = find_game(l->libs); W* f = need_game(g); if (lstrlenW(f) > 1500) stop(L"The path of the folder is too long."); lstrcpyW(g_game, f); }
static void look_version(void* a) { ((Look*)a)->v->row[2] = right_exe(g_game) ? R_OK : R_BAD; }
static void look_mod(void* a) {
    Look* l = a; View* v = l->v; const W* g = g_game; Name *had = read_marker(g), *x; int part = 0, older = 0; const W* c;
    v->db_copied = there(path(g, DBMARK)); v->installed = had != 0;
    if (had) {
        v->on = there(path(g, L"ehm_modern.ini")) && mod_on(g);
        for (x = had; x; x = x->next) if (!there(path(g, x->name)) && !same(x->name, L"commentary_lines.txt") && !same(x->name, L"ehm_modern_events.cfg")) part = 1;
        for (x = l->names; x; x = x->next) { Name* h = find(had, x->name); if (!h || lstrcmpA(h->sum, x->sum)) older = 1; }
        v->state = part ? S_PART : l->names && older ? S_UPDATE : v->on ? S_ON : S_OFF;
    } else v->state = S_READY;
    if (l->names && v->row[2] == R_OK) { v->can_install = 1; if ((c = conflict(g, l->names, had))) { v->can_install = 0; if (!had) v->state = S_BLOCKED; SET(v->body, c); } }
}
/* fills in what the window shows; folder = where the game was looked for by hand */
static void look(View* v, const W* folder) {
    W ver[40]; Look l = { folder, v, 0, 0 }; const W *bad_pack = 0, *bad_game = 0; package_version(ver, 40); SET(v->version, ver); g_game[0] = 0;
    for (int i = 0; i < 5; i++) { v->row[i] = R_WAIT; v->sub[i][0] = 0; }
    SET(v->sub[0], L"checking"); show(v);
    if (attempt(look_package, &l)) { bad_pack = g_err; v->row[0] = R_BAD; SET(v->sub[0], L"not complete"); say(cat(L"Download:  ", g_err)); l.names = 0; } else { v->row[0] = R_OK; SET(v->sub[0], cat(L"complete, ", num(count(l.names)), L" files")); say(cat(L"Download:  complete, ", num(count(l.names)), L" files")); }
    SET(v->sub[1], L"searching"); show(v); if (attempt(look_libs, &l)) l.libs = 0;
    if (attempt(look_game, &l)) { bad_game = g_err; v->row[1] = R_BAD; SET(v->sub[1], L"not found"); say(cat(L"Game:      ", g_err)); }
    else {
        v->row[1] = R_OK; { W drive[3] = { g_game[0], g_game[1], 0 }; SET(v->sub[1], cat(L"found on drive ", drive)); } say(cat(L"Game:      ", g_game)); SET(v->sub[2], L"checking"); show(v);
        if (attempt(look_version, &l)) { v->row[2] = R_BAD; say(g_err); } SET(v->sub[2], v->row[2] == R_OK ? L"1.5.0 from Steam" : L"not 1.5.0"); if (v->row[2] == R_OK) say(L"Version:   1.5.0, the original from Steam");
        if (attempt(look_mod, &l)) { v->state = S_BLOCKED; v->can_install = 0; SET(v->body, g_err); }
    }
    const W *head = L"", *body = L"", *note = L""; static const W SAVES[] = L"Before you start: copy your saves (Documents\\Sports Interactive\\EHM\\games) to a safe place. With the mod, start a new career.";
    if (bad_game) { v->state = S_NOGAME; head = L"Where is the game?"; body = folder && *folder ? cat(bad_game, L"\r\n\r\nPress Browse and choose the file ehm.exe of the game. In Steam: right click on the game, Manage, Browse local files.") : L"Eastside Hockey Manager was not found in your Steam libraries. You must own it on Steam and have it installed.\r\n\r\nIt is installed? Press Browse and choose the file ehm.exe of the game. In Steam: right click on the game, Manage, Browse local files."; }
    else if (v->row[2] == R_BAD && !v->installed) {
        int beta = has_beta(g_game); v->state = S_VERSION; say(beta ? T_VERIFY : T_BETA); head = beta ? L"Steam must repair the game" : L"The mod needs version 1.5.0";
        body = beta ? L"This is not the original program 1.5.0 from Steam. The mod works only with that. In Steam:\r\n\r\n1.  Right click on Eastside Hockey Manager\r\n2.  Properties, Installed Files, Verify\r\n3.  Wait until Steam is done, then press Check again"
                    : L"Your game has another version. Steam gives version 1.5.0 only as a public beta. In Steam:\r\n\r\n1.  Right click on Eastside Hockey Manager, Properties\r\n2.  Open Game Versions & Betas\r\n3.  Choose public-beta\r\n4.  Wait for the download, then press Check again";
    }
    else if (v->state == S_BLOCKED) { head = L"Another file is in the way"; body = v->body; say(body); }
    else if (v->state == S_READY) { head = L"Ready to install"; body = cat(L"EHM Revamped ", ver, L" adds ", num(count(l.names) + 3), L" files to the folder of the game. No file of the game is changed.\r\n\r\nThe new look goes into data\\skins\\rinkside, the trophy pictures into modern_trophies. You can turn the mod off or remove it here at any time."); note = SAVES; }
    else if (v->state == S_UPDATE) { head = cat(L"Update to version ", ver); body = cat(L"EHM Revamped is there already. Its files will be renewed. Your careers and the settings you have changed stay.", v->on ? L"" : L"\r\n\r\nThe mod is turned off, and it stays off."); note = L"Before you start: copy your saves (Documents\\Sports Interactive\\EHM\\games) to a safe place."; }
    else if (v->state == S_PART) { head = L"Some files are missing"; body = L"The installation of EHM Revamped is not complete. Press Install again.\r\n\r\nIf this comes back, your antivirus may have moved a file. Please tell Celtic on the EHM community Discord; do not switch your antivirus off."; }
    else if (v->state == S_ON) { head = L"The mod is on"; body = L"Start Eastside Hockey Manager in your Steam library, as always.\r\n\r\nThe new look comes on by itself at the first start. To change it: Preferences, Display, Skins."; note = L"Copy your saves (Documents\\Sports Interactive\\EHM\\games) to a safe place from time to time, and play the mod with a new career."; }
    else if (v->state == S_OFF) { head = L"The mod is off"; body = L"The game starts as it came from Steam."; note = L"Careers started with the mod are best left alone until it is on again."; }
    if (v->installed && v->row[2] == R_BAD) { say(has_beta(g_game) ? T_VERIFY : T_BETA); note = L"The game is not version 1.5.0 any more, so the mod does not run. In Steam: right click on the game, Properties, Game Versions & Betas, choose public-beta. If it is chosen already: Installed Files, Verify."; }
    if (bad_pack) { if (!v->installed) { v->state = S_DOWNLOAD; head = L"This download is not complete"; body = bad_pack; note = L""; } else note = bad_pack; }
    else if (v->installed && !v->can_install && v->row[2] == R_OK) { note = v->body[0] ? cat(v->body) : note; }
    v->row[4] = v->state == S_NOGAME ? R_WAIT : !v->installed ? R_OFF : v->state == S_PART ? R_LOOK : v->on ? R_OK : R_OFF;
    SET(v->sub[4], v->state == S_NOGAME ? L"" : !v->installed ? L"not installed" : v->state == S_PART ? L"not complete" : v->on ? L"installed and on" : L"installed and off");
    SET(v->head, head); SET(v->note, note); if (body != v->body) SET(v->body, body);
}

/* ================================================= the working thread ================================================= */
enum { OP_NONE, OP_LOOK, OP_INSTALL, OP_SWITCH, OP_REMOVE, OP_QUIT };
static volatile LONG g_op; static HANDLE g_go; static W g_folder[2048];      /* what the window asks for; the folder chosen by hand */
static View g_v; static int g_scanned;      /* 1 = the packs and databases have been looked at */
static void packs_job(void* a) {
    View* v = a; unsigned l = 0, p = 0; Str* libs = steam_libraries(); SET(v->sub[3], L"searching"); show(v); look_packs(libs, g_game, &l, &p); DbPlan d = db_plan(libs, g_game);
    v->db_offer = d.offer && v->can_install; if (v->db_offer) SET(v->db_text, cat(L"Copy the database of the package into the game too, as a new one beside yours: ", d.name));
    v->row[3] = l || p || d.seen ? R_OK : R_OFF; SET(v->sub[3], l || p || d.seen ? cat(num(l), L" logos, ", num(p), L" photos,\r\n", num(d.seen), d.seen == 1 ? L" database" : L" databases") : L"none found, see Details"); g_scanned = 1;
}
static void job(int op, W* folder) {
    View* v = &g_v; W keep_sub[400]; int keep_row = v->row[3], failed = 0; lstrcpynW(keep_sub, v->sub[3], 400); int db = v->db_offer; W db_text[300]; lstrcpyW(db_text, v->db_text); const W *why = L"", *head = 0, *body = 0;
    if (op != OP_LOOK) { failed = attempt(op == OP_INSTALL ? install : op == OP_SWITCH ? switch_mod : uninstall, 0); if (failed) { why = g_err; say(why); } }
    int changed = g_changed; W* game = cat(g_game); g_quiet = op != OP_LOOK; memset(v, 0, sizeof *v); v->busy = 1; if (op == OP_LOOK) show(v); else folder = *game ? game : folder;
    look(v, folder); g_quiet = 0; v->busy = 0;
    if (op != OP_LOOK) { v->row[3] = keep_row; lstrcpyW(v->sub[3], keep_sub); v->db_offer = db && v->can_install && !(op == OP_INSTALL && !failed && g_ask_db); lstrcpyW(v->db_text, db_text); }
    if (failed) { head = op == OP_INSTALL ? L"The installation has stopped" : op == OP_SWITCH ? L"This did not work" : L"The removal has stopped"; body = changed ? cat(why, L"\r\n\r\nThe game itself was not changed. You can simply try again.") : why; v->trouble = 1; v->note[0] = 0; }
    else if (op == OP_INSTALL && v->state == S_ON) head = L"Done. The mod is on";
    else if (op == OP_REMOVE) { head = L"EHM Revamped is removed"; body = right_exe(g_game) ? L"The game is as it was before. Your saves, databases and preferences were not touched.\r\n\r\nWhat was moved to Documents\\EHM Revamped career files is put back when you install the mod again." : L"The ehm.exe is not the original 1.5.0 any more, for example because Steam has changed the version. This program has not touched it."; v->note[0] = 0; }
    if (head) SET(v->head, head); if (body) SET(v->body, body);
    if (op == OP_LOOK) g_scanned = 0;
    v->busy = !g_scanned && *g_game && there(path(g_files, L"database.txt"));      /* a package with a database: its question has to be there before the button is */
    show(v); if (g_scanned || !*g_game) return;
    int bad = attempt(packs_job, v); if (g_cancel) return; v->busy = 0; if (bad) { v->row[3] = R_LOOK; SET(v->sub[3], L"could not be read, see Details"); say(g_err); } show(v);
}
static DWORD WINAPI worker(LPVOID p) {
    (void)p;
    for (;;) {
        WaitForSingleObject(g_go, INFINITE); LONG op = InterlockedExchange(&g_op, OP_NONE); if (op == OP_QUIT) return 0; if (!op) continue;
        W folder[2048]; lstrcpynW(folder, g_folder, 2048); InterlockedExchange(&g_cancel, 0); job(op, folder); Mark none = { 0, 0 }; give_back(none);
    }
}


/* ================================================= the window: drawing ================================================= */
#define C_BACK   0x0D141C      /* red green blue, near the colours of the skin Rinkside */
#define C_RAIL   0x131E29
#define C_LINE   0x2A3846
#define C_CARD   0x1A2632
#define C_TEXT   0xF3F5F7
#define C_SOFT   0xA9B6C2
#define C_DIM    0x7C8894
#define C_AMBER  0xF4C430
#define C_RED    0xC8102E
#define C_GOOD   0x7FDDA6
#define C_BAD    0xFF9A90
static COLORREF rgb(DWORD c) { return RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }
typedef struct { HDC dc; HBITMAP bm; HGDIOBJ old; DWORD* px; int w, h; } Canvas;
static int canvas(Canvas* c, HDC ref, int w, int h) {
    BITMAPINFO b; memset(&b, 0, sizeof b); b.bmiHeader.biSize = sizeof b.bmiHeader; b.bmiHeader.biWidth = w; b.bmiHeader.biHeight = -h; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; c->w = w; c->h = h; c->px = 0;
    c->dc = CreateCompatibleDC(ref); c->bm = CreateDIBSection(ref, &b, DIB_RGB_COLORS, (void**)&c->px, 0, 0); if (!c->dc || !c->bm || !c->px) { if (c->bm) DeleteObject(c->bm); if (c->dc) DeleteDC(c->dc); return 0; }
    c->old = SelectObject(c->dc, c->bm); SetBkMode(c->dc, TRANSPARENT); return 1;
}
static void canvas_end(Canvas* c, HDC to, int x, int y) { BitBlt(to, x, y, c->w, c->h, c->dc, 0, 0, SRCCOPY); SelectObject(c->dc, c->old); DeleteObject(c->bm); DeleteDC(c->dc); }
static float root(float x) { return __builtin_sqrtf(x); }
static float big(float a, float b) { return a > b ? a : b; }
static void dot(Canvas* c, int x, int y, DWORD col, float a) { if (a <= 0 || x < 0 || y < 0 || x >= c->w || y >= c->h) return; if (a > 1) a = 1; int k = (int)(a * 256), i = 256 - k; DWORD o = c->px[y * c->w + x], r = 0; for (int s = 0; s < 24; s += 8) r |= (((o >> s & 255) * i + (col >> s & 255) * k) >> 8) << s; c->px[y * c->w + x] = r; }
static void box(Canvas* c, int x, int y, int w, int h, float r, DWORD col) {      /* a box with round corners and smooth edges */
    if (r <= 0) { int a = x < 0 ? 0 : x, b = x + w > c->w ? c->w : x + w, e = y + h > c->h ? c->h : y + h; for (int j = y < 0 ? 0 : y; j < e; j++) for (int i = a; i < b; i++) c->px[j * c->w + i] = col; return; }
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) { float dx = big(x + r - i - .5f, i + .5f - (x + w - r)), dy = big(y + r - j - .5f, j + .5f - (y + h - r)); dot(c, i, j, col, dx > 0 && dy > 0 ? r + .5f - root(dx * dx + dy * dy) : 1); }
}
static void ring(Canvas* c, float cx, float cy, float r, float thick, DWORD col) {      /* thick = 0: a full disc */
    for (int j = (int)(cy - r - 2); j <= cy + r + 2; j++) for (int i = (int)(cx - r - 2); i <= cx + r + 2; i++) { float x = i + .5f - cx, y = j + .5f - cy, d = root(x * x + y * y); dot(c, i, j, col, thick > 0 ? thick / 2 + .5f - (d > r ? d - r : r - d) : r + .5f - d); }
}
static void stroke(Canvas* c, float x1, float y1, float x2, float y2, float thick, DWORD col) {
    float ex = x2 - x1, ey = y2 - y1, l = ex * ex + ey * ey, t = thick / 2 + 1; int a = (int)((x1 < x2 ? x1 : x2) - t), b = (int)(big(x1, x2) + t), d = (int)((y1 < y2 ? y1 : y2) - t), e = (int)(big(y1, y2) + t);
    for (int j = d; j <= e; j++) for (int i = a; i <= b; i++) { float x = i + .5f - x1, y = j + .5f - y1, k = l > 0 ? (x * ex + y * ey) / l : 0; k = k < 0 ? 0 : k > 1 ? 1 : k; x -= k * ex; y -= k * ey; dot(c, i, j, col, thick / 2 + .5f - root(x * x + y * y)); }
}

/* ================================================= the window ================================================= */
enum { B_CLOSE = IDCANCEL, B_MAIN = 101, B_SWITCH, B_REMOVE, B_BROWSE, B_BACK, B_DETAILS, B_BOX, T_HEAD, T_BODY, T_NOTE, T_LOG, T_FOOT };
enum { F_TITLE, F_HEAD, F_BODY, F_BOLD, F_SMALL, F_LOG, F_COUNT };
static HINSTANCE g_inst; static HFONT g_font[F_COUNT]; static HBRUSH g_back, g_card; static HWND g_hot; static WNDPROC g_button_proc; static HICON g_icon, g_icon_small;
static int g_dpi = 96, g_details, g_confirm, g_working, g_ready, g_done, g_box_on, g_main_id, g_parked; static View g_view; static RECT g_note, g_bar;
static HWND g_last;      /* where the keyboard was when the window went to the back */
static void focus(HWND h) { if (GetActiveWindow() == g_win) SetFocus(h); else g_last = h; }
static int S(int v) { return MulDiv(v, g_dpi, 96); }
static HWND ctl(int id) { return GetDlgItem(g_win, id); }
#define FOOT L"Unofficial, free fan mod. Not affiliated with Sports Interactive, SEGA, the NHL or any club."
#define WIDTH 760
#define HEIGHT 520
#define RAIL 232

static int CALLBACK font_seen(const LOGFONTW* l, const TEXTMETRICW* t, DWORD k, LPARAM p) { (void)l; (void)t; (void)k; *(int*)p = 1; return 0; }
static int has_font(const W* name) { LOGFONTW l; int yes = 0; memset(&l, 0, sizeof l); l.lfCharSet = DEFAULT_CHARSET; lstrcpynW(l.lfFaceName, name, LF_FACESIZE); HDC d = GetDC(0); EnumFontFamiliesExW(d, &l, font_seen, (LPARAM)&yes, 0); ReleaseDC(0, d); return yes; }
static HFONT font(const W* name, int px, int weight) { return CreateFontW(-S(px), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, name); }
static void fonts(void) {
    int bahn = has_font(L"Bahnschrift SemiBold Condensed"); const W* t = bahn ? L"Bahnschrift SemiBold Condensed" : L"Segoe UI Semibold"; for (int i = 0; i < F_COUNT; i++) if (g_font[i]) DeleteObject(g_font[i]);
    g_font[F_TITLE] = font(t, bahn ? 31 : 25, 600); g_font[F_HEAD] = font(t, bahn ? 32 : 26, 600); g_font[F_BODY] = font(L"Segoe UI", 15, 400); g_font[F_BOLD] = font(L"Segoe UI Semibold", 14, 600); g_font[F_SMALL] = font(L"Segoe UI", 12, 400); g_font[F_LOG] = font(L"Segoe UI", 13, 400);
    if (g_icon) DestroyIcon(g_icon); if (g_icon_small) DestroyIcon(g_icon_small);
    g_icon = LoadImageW(g_inst, MAKEINTRESOURCEW(1), IMAGE_ICON, S(32), S(32), 0); g_icon_small = LoadImageW(g_inst, MAKEINTRESOURCEW(1), IMAGE_ICON, S(16), S(16), 0);
    SendMessageW(g_win, WM_SETICON, ICON_BIG, (LPARAM)g_icon); SendMessageW(g_win, WM_SETICON, ICON_SMALL, (LPARAM)g_icon_small);
    for (int i = B_MAIN; i <= T_FOOT; i++) SendMessageW(ctl(i), WM_SETFONT, (WPARAM)g_font[i == T_HEAD ? F_HEAD : i == T_BODY || i == T_NOTE || i == B_BOX ? F_BODY : i == T_LOG ? F_LOG : i == T_FOOT ? F_SMALL : F_BOLD], 0);
    SendMessageW(ctl(B_CLOSE), WM_SETFONT, (WPARAM)g_font[F_BOLD], 0);
}
static int text_h(int f, const W* t, int w) { RECT r = { 0, 0, w, 0 }; HDC d = GetDC(g_win); HGDIOBJ o = SelectObject(d, g_font[f]); if (*t) DrawTextW(d, t, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS); SelectObject(d, o); ReleaseDC(g_win, d); return r.bottom; }
static int text_w(int f, const W* t) { RECT r = { 0, 0, 0, 0 }; HDC d = GetDC(g_win); HGDIOBJ o = SelectObject(d, g_font[f]); DrawTextW(d, t, -1, &r, DT_CALCRECT | DT_SINGLELINE); SelectObject(d, o); ReleaseDC(g_win, d); return r.right; }
static void set_text(int id, const W* t) { static W was[1800]; HWND h = ctl(id); GetWindowTextW(h, was, 1800); if (lstrcmpW(was, t)) SetWindowTextW(h, t); }
static void place(int id, int x, int y, int w, int h, int on) { HWND c = ctl(id); if (on) MoveWindow(c, x, y, w, h, TRUE); ShowWindow(c, on ? SW_SHOW : SW_HIDE); }
static int button(int id, int x, const W* t, int show_it, int enabled) { set_text(id, t); int w = text_w(F_BOLD, t) + S(34); if (w < S(84)) w = S(84); place(id, x, S(430), w, S(38), show_it); EnableWindow(ctl(id), enabled); return show_it ? x + w + S(10) : x; }

/* puts everything in its place, from what is known (g_view) and what is going on */
static void arrange(void) {
    View* v = &g_view; int x = S(RAIL + 32), w = S(WIDTH - RAIL - 64), y = S(34), h, busy = g_working || !g_ready; HWND had = GetActiveWindow() == g_win ? GetFocus() : g_last;
    const W *head = v->head, *body = v->body, *note = v->note; W box_text[340]; int box_ = 0; *box_text = 0;
    if (g_confirm) {
        head = L"Remove EHM Revamped?"; note = L""; box_ = 1; lstrcpyW(box_text, L"Remove the skin Rinkside too. Only when another skin is chosen in the game (Preferences, Display, Skins).");
        body = v->db_copied ? L"The game, your saves and your preferences stay as they are. A database that this program has copied is removed, but only if it is unchanged.\r\n\r\nWhat the mod remembers of your careers and the lists you have edited are moved to Documents\\EHM Revamped career files."
                            : L"The game, your saves, databases and preferences stay as they are.\r\n\r\nWhat the mod remembers of your careers and the lists you have edited are moved to Documents\\EHM Revamped career files.";
    } else if (v->db_offer && !g_working) { box_ = 1; lstrcpynW(box_text, v->db_text, 340); }
    if (g_working) { head = g_working == OP_INSTALL ? L"Installing" : g_working == OP_REMOVE ? L"Removing" : L"One moment"; body = g_working == OP_INSTALL ? L"The files are copied and checked. Please do not start the game now." : g_working == OP_REMOVE ? L"The files of the mod are taken out." : L""; note = L""; }
    else if (!g_ready) { head = L"One moment"; body = L"Checking the download and looking for the game."; note = L""; }
    h = text_h(F_HEAD, head, w); set_text(T_HEAD, head); place(T_HEAD, x, y, w, h, 1); y += h + S(14);
    place(T_LOG, x, y, w, S(384) - y, g_details); set_text(T_BODY, body); h = text_h(F_BODY, body, w); place(T_BODY, x, y, w, h + S(2), !g_details && *body); if (*body) y += h + S(18);
    SetRectEmpty(&g_note); set_text(T_NOTE, note); if (*note && !g_details) { int nw = w - S(32); h = text_h(F_BODY, note, nw); SetRect(&g_note, x, y, x + w, y + h + S(24)); place(T_NOTE, x + S(20), y + S(11), nw, h + S(2), 1); y += h + S(24) + S(14); } else place(T_NOTE, 0, 0, 0, 0, 0);
    set_text(B_BOX, box_text); h = text_h(F_BODY, box_text, w - S(30)); if (h < S(22)) h = S(22); place(B_BOX, x, y, w, h + S(4), box_ && !g_details); EnableWindow(ctl(B_BOX), !busy);
    SetRect(&g_bar, x, S(400), x + w, S(406));
    /* the row of buttons; the one that comes next is in amber */
    g_main_id = g_confirm || !g_ready || !v->installed || v->state == S_UPDATE || v->state == S_PART || v->trouble ? B_MAIN : v->on ? B_CLOSE : B_SWITCH;
    int bx = x, on = !busy;
    if (g_confirm) { bx = button(B_MAIN, bx, L"&Yes, remove it", 1, on); bx = button(B_BACK, bx, L"&Back", 1, on); button(B_SWITCH, 0, L"", 0, 0); button(B_REMOVE, 0, L"", 0, 0); button(B_BROWSE, 0, L"", 0, 0); }
    else {
        int again = !v->can_install && v->state != S_NOGAME; const W* t = v->state == S_NOGAME ? L"B&rowse..." : again ? L"C&heck again" : v->state == S_UPDATE ? L"&Update" : v->installed ? L"&Install again" : L"&Install";
        if (!g_ready) t = L"&Install"; bx = button(B_MAIN, bx, t, 1, on); bx = button(B_SWITCH, bx, v->on ? L"Turn o&ff" : L"Turn &on", v->installed && v->state != S_PART, on); bx = button(B_REMOVE, bx, L"&Uninstall", v->installed, on);
        bx = button(B_BROWSE, bx, L"B&rowse...", g_ready && v->state == S_VERSION, on); button(B_BACK, 0, L"", 0, 0);
    }
    set_text(B_CLOSE, L"&Close"); h = text_w(F_BOLD, L"&Close") + S(34); if (h < S(84)) h = S(84); place(B_CLOSE, x + w - h, S(430), h, S(38), 1); EnableWindow(ctl(B_CLOSE), !g_working);
    set_text(B_DETAILS, g_details ? L"Hide &details" : L"&Details"); place(B_DETAILS, S(24), S(430), S(RAIL - 48), S(38), 1); place(T_FOOT, S(24), S(495), S(WIDTH - 48), S(18), 1);
    if (busy) { if (!had || !IsWindowVisible(had) || !IsWindowEnabled(had)) { g_parked = 1; focus(ctl(B_DETAILS)); } }      /* the keyboard always has a place: during the work "Details", after it the button that comes next */
    else if (g_parked || !had || !IsWindowVisible(had) || !IsWindowEnabled(had)) { g_parked = 0; focus(ctl(g_confirm ? B_BACK : g_main_id)); }
    InvalidateRect(g_win, 0, FALSE);
}
static void mark_sign(Canvas* c, int kind, int cx, int cy) {
    float x = cx, y = cy, u = S(100) / 100.0f; DWORD in = C_BACK;
    if (kind == R_OK) { ring(c, x, y, 9 * u, 0, C_GOOD); stroke(c, x - 4 * u, y, x - 1 * u, y + 3.2f * u, 2 * u, in); stroke(c, x - 1 * u, y + 3.2f * u, x + 4.2f * u, y - 3.2f * u, 2 * u, in); }
    else if (kind == R_BAD) { ring(c, x, y, 9 * u, 0, C_BAD); stroke(c, x - 3.2f * u, y - 3.2f * u, x + 3.2f * u, y + 3.2f * u, 2 * u, in); stroke(c, x - 3.2f * u, y + 3.2f * u, x + 3.2f * u, y - 3.2f * u, 2 * u, in); }
    else if (kind == R_LOOK) { ring(c, x, y, 9 * u, 0, C_AMBER); stroke(c, x, y - 4.2f * u, x, y + .8f * u, 2 * u, in); ring(c, x, y + 4.2f * u, 1.2f * u, 0, in); }
    else { ring(c, x, y, 9 * u, 0, C_RAIL); ring(c, x, y, 8 * u, 2 * u, kind == R_OFF ? C_SOFT : C_LINE); }
}
static void word(Canvas* c, int f, DWORD col, const W* t, int x, int y, int w, int h, UINT how) { RECT r = { x, y, x + w, y + h }; SelectObject(c->dc, g_font[f]); SetTextColor(c->dc, rgb(col)); DrawTextW(c->dc, t, -1, &r, how | DT_NOPREFIX | DT_SINGLELINE); }
static void paint(HDC to) {
    static const W* const ROW[5] = { L"Download", L"Game", L"Version", L"Packs and databases", L"EHM Revamped" }; Canvas c; if (!canvas(&c, to, S(WIDTH), S(HEIGHT))) return; View* v = &g_view; int i, top = S(HEIGHT - 32), rail = S(RAIL);
    box(&c, 0, 0, c.w, c.h, 0, C_BACK); box(&c, 0, 0, rail, top, 0, C_RAIL);
    int one = S(1), two = S(2); box(&c, rail, 0, one, top, 0, C_LINE); box(&c, 0, top, c.w, one, 0, C_LINE);
    int a = text_w(F_TITLE, L"EHM"), ty = S(24), th = S(36); box(&c, S(24), ty + th, a, S(3), 0, C_RED);      /* the name as on the start screen of the mod */
    box(&c, S(33) - one / 2 - (one == 1 ? 0 : 1), S(120), two, S(4 * 62), 0, C_LINE); for (i = 0; i < 5; i++) mark_sign(&c, v->row[i], S(34), S(120 + 62 * i));
    if (!IsRectEmpty(&g_note)) { box(&c, g_note.left, g_note.top, g_note.right - g_note.left, g_note.bottom - g_note.top, S(4), C_CARD); box(&c, g_note.left, g_note.top + S(8), S(3), g_note.bottom - g_note.top - S(16), 0, C_AMBER); }
    if (g_working || !g_ready) { int w = g_bar.right - g_bar.left, h = g_bar.bottom - g_bar.top, k = MulDiv(w, g_done, 1000); box(&c, g_bar.left, g_bar.top, w, h, h / 2.0f, C_LINE); if (k < h) k = h; box(&c, g_bar.left, g_bar.top, k, h, h / 2.0f, C_AMBER); }
    if (g_details) { RECT r; GetWindowRect(ctl(T_LOG), &r); MapWindowPoints(0, g_win, (POINT*)&r, 2); box(&c, r.left - one, r.top - one, r.right - r.left + 2 * one, r.bottom - r.top + 2 * one, 0, C_LINE); }
    GdiFlush();
    word(&c, F_TITLE, C_TEXT, L"EHM", S(24), ty, a + S(4), th, DT_LEFT | DT_BOTTOM); word(&c, F_TITLE, C_AMBER, L"REVAMPED", S(24) + a + S(9), ty, rail - a - S(33), th, DT_LEFT | DT_BOTTOM);
    if (*v->version) { W t[60]; wsprintfW(t, L"Version %s", v->version); word(&c, F_SMALL, C_SOFT, t, S(24), S(69), S(180), S(18), DT_LEFT); }
    for (i = 0; i < 5; i++) { int y = S(120 + 62 * i), w = rail - S(56) - S(12); word(&c, F_BOLD, v->row[i] == R_WAIT ? C_DIM : C_TEXT, ROW[i], S(56), y - S(10), w, S(20), DT_LEFT | DT_VCENTER); RECT r = { S(56), y + S(10), S(56) + w, y + S(i == 3 ? 44 : 27) }; SelectObject(c.dc, g_font[F_SMALL]); SetTextColor(c.dc, rgb(v->row[i] == R_BAD ? C_BAD : v->row[i] == R_LOOK ? C_AMBER : C_SOFT)); DrawTextW(c.dc, v->sub[i], -1, &r, DT_LEFT | DT_NOPREFIX | (i == 3 ? DT_WORDBREAK : DT_SINGLELINE | DT_END_ELLIPSIS)); }
    canvas_end(&c, to, 0, 0);
}
static void paint_button(DRAWITEMSTRUCT* d) {
    Canvas c; int w = d->rcItem.right, h = d->rcItem.bottom, off = d->itemState & ODS_DISABLED, down = d->itemState & ODS_SELECTED, hot = g_hot == d->hwndItem && !off, first = (int)d->CtlID == g_main_id, side = d->CtlID == B_DETAILS; if (w <= 0 || h <= 0 || !canvas(&c, d->hDC, w, h)) return;
    DWORD back = side ? C_RAIL : C_BACK, fill = first ? (down ? 0xD9AB1F : hot ? 0xFFD75E : C_AMBER) : down ? 0x18232E : hot ? 0x324254 : 0x26323F, edge = first ? fill : 0x465768, col = first ? 0x141414 : C_TEXT; if (off) { fill = back; edge = C_LINE; col = C_DIM; }
    int one = S(1), two = S(2); float r = S(4); box(&c, 0, 0, w, h, 0, back); int focus = (d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT);
    if (focus) { box(&c, 0, 0, w, h, r + two, C_TEXT); box(&c, two, two, w - 2 * two, h - 2 * two, r, back); }
    int in = focus ? two + one : 0; box(&c, in, in, w - 2 * in, h - 2 * in, r, edge); box(&c, in + one, in + one, w - 2 * (in + one), h - 2 * (in + one), r - one, fill); GdiFlush();
    W t[80]; GetWindowTextW(d->hwndItem, t, 80); RECT q = { 0, 0, w, h }; SelectObject(c.dc, g_font[F_BOLD]); SetTextColor(c.dc, rgb(col)); DrawTextW(c.dc, t, -1, &q, DT_CENTER | DT_VCENTER | DT_SINGLELINE | (d->itemState & ODS_NOACCEL ? DT_HIDEPREFIX : 0)); canvas_end(&c, d->hDC, 0, 0);
}
static LRESULT paint_box(NMCUSTOMDRAW* n) {      /* the box to tick: a real check box of Windows, in our colours */
    if (n->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT; Canvas c; RECT r; GetClientRect(n->hdr.hwndFrom, &r); if (r.right <= 0 || !canvas(&c, n->hdc, r.right, r.bottom)) return CDRF_DODEFAULT;
    int on = g_box_on, one = S(1), s = S(20), focus = GetFocus() == n->hdr.hwndFrom, off = !IsWindowEnabled(n->hdr.hwndFrom); float u = S(100) / 100.0f; box(&c, 0, 0, c.w, c.h, 0, C_BACK);
    box(&c, 0, one, s, s, S(4), off ? C_LINE : focus ? C_TEXT : on ? C_AMBER : C_SOFT); int in = focus ? S(2) : S(1); box(&c, in, one + in, s - 2 * in, s - 2 * in, S(3), on && !off ? C_AMBER : C_BACK);
    if (on) { stroke(&c, 5 * u, one + 10 * u, 8.6f * u, one + 13.6f * u, 2.2f * u, off ? C_DIM : 0x141414); stroke(&c, 8.6f * u, one + 13.6f * u, 15 * u, one + 6.4f * u, 2.2f * u, off ? C_DIM : 0x141414); } GdiFlush();
    W t[340]; GetWindowTextW(n->hdr.hwndFrom, t, 340); RECT q = { S(30), 0, c.w, c.h }; SelectObject(c.dc, g_font[F_BODY]); SetTextColor(c.dc, rgb(off ? C_DIM : C_TEXT)); DrawTextW(c.dc, t, -1, &q, DT_WORDBREAK | DT_NOPREFIX); canvas_end(&c, n->hdc, 0, 0); return CDRF_SKIPDEFAULT;
}

/* what the buttons do */
static void order(int op) { InterlockedExchange(&g_cancel, 1); if (op == OP_LOOK) g_ready = 0; else g_working = op; g_done = 0; g_confirm = 0; arrange(); InterlockedExchange(&g_op, op); SetEvent(g_go); }
static void browse(void) {
    static W f[2048]; *f = 0; OPENFILENAMEW o; memset(&o, 0, sizeof o); o.lStructSize = sizeof o; o.hwndOwner = g_win; o.lpstrFilter = L"ehm.exe (Eastside Hockey Manager)\0ehm.exe\0"; o.lpstrFile = f; o.nMaxFile = 2048; o.lpstrTitle = L"Choose ehm.exe in the folder of the game";
    o.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT; if (!GetOpenFileNameW(&o)) return; int n = lstrlenW(f); while (n && f[n - 1] != '\\') n--; if (n) f[n - 1] = 0; lstrcpynW(g_folder, f, 2048); order(OP_LOOK);
}
static void box_set(int on) { g_box_on = on; SendMessageW(ctl(B_BOX), BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
static void leave(void) { if (g_working) { MessageBeep(MB_OK); return; } InterlockedExchange(&g_cancel, 1); InterlockedExchange(&g_op, OP_QUIT); SetEvent(g_go); DestroyWindow(g_win); }
static void command(int id) {
    View* v = &g_view; if (id == B_DETAILS) { g_details = !g_details; arrange(); return; } if (id == B_BOX) { g_box_on = SendMessageW(ctl(B_BOX), BM_GETCHECK, 0, 0) == BST_CHECKED; return; }
    if (id == B_CLOSE) { if (g_confirm && GetFocus() != ctl(B_CLOSE)) { command(B_BACK); return; } leave(); return; }      /* Esc on the question goes back */
    if (g_working || !g_ready) return;
    if (id == B_MAIN) { if (g_confirm) { g_ask_skin = g_box_on; order(OP_REMOVE); } else if (v->state == S_NOGAME) browse(); else if (!v->can_install) order(OP_LOOK); else { g_ask_db = v->db_offer && g_box_on; order(OP_INSTALL); } }
    if (id == B_SWITCH) order(OP_SWITCH); if (id == B_REMOVE) { g_confirm = 1; g_details = 0; box_set(0); arrange(); SetFocus(ctl(B_BACK)); } if (id == B_BACK) { g_confirm = 0; box_set(v->db_offer); arrange(); SetFocus(ctl(B_REMOVE)); } if (id == B_BROWSE) browse();
}
static LRESULT CALLBACK button_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEMOVE && g_hot != h) { TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); g_hot = h; InvalidateRect(h, 0, FALSE); } if (m == WM_MOUSELEAVE) { if (g_hot == h) g_hot = 0; InvalidateRect(h, 0, FALSE); } if (m == WM_ERASEBKGND) return 1;
    return CallWindowProcW(g_button_proc, h, m, w, l);
}
static void child(int id, const W* cls, DWORD style) { HWND h = CreateWindowExW(0, cls, L"", WS_CHILD | style, 0, 0, 0, 0, g_win, (HMENU)(INT_PTR)id, g_inst, 0); if (*cls == 'B') { WNDPROC p = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)button_proc); g_button_proc = p; } }
static void create(void) {
    child(T_HEAD, L"STATIC", SS_NOPREFIX); child(T_BODY, L"STATIC", SS_NOPREFIX); child(T_NOTE, L"STATIC", SS_NOPREFIX); child(B_BOX, L"BUTTON", BS_AUTOCHECKBOX | BS_MULTILINE | BS_TOP | WS_TABSTOP);
    child(T_LOG, L"EDIT", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP); child(B_MAIN, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(B_SWITCH, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(B_REMOVE, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(B_BROWSE, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(B_BACK, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP);
    child(B_CLOSE, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(B_DETAILS, L"BUTTON", BS_OWNERDRAW | WS_TABSTOP); child(T_FOOT, L"STATIC", SS_NOPREFIX); SetWindowTextW(ctl(T_FOOT), FOOT); SendMessageW(ctl(T_LOG), EM_SETLIMITTEXT, 0x100000, 0); SetWindowTheme(ctl(T_LOG), L"DarkMode_Explorer", 0);
    BOOL dark = TRUE; DwmSetWindowAttribute(g_win, 20 /* dark title bar */, &dark, sizeof dark);
}
static int screen_dpi(HWND h) { typedef UINT (WINAPI *fn)(HWND); fn f = (fn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"); int d = f && h ? (int)f(h) : 0; if (!d) { HDC s = GetDC(0); d = GetDeviceCaps(s, LOGPIXELSX); ReleaseDC(0, s); } return d ? d : 96; }
/* sets the scale. On a small screen with a large scale the window gets as large as fits */
static void scale(int dpi, const RECT* at) {
    MONITORINFO m; m.cbSize = sizeof m; RECT r = { 0, 0, 0, 0 }; DWORD st = (DWORD)GetWindowLongPtrW(g_win, GWL_STYLE); GetMonitorInfoW(MonitorFromWindow(g_win, MONITOR_DEFAULTTONEAREST), &m); int ww = m.rcWork.right - m.rcWork.left, wh = m.rcWork.bottom - m.rcWork.top;
    for (g_dpi = dpi;; g_dpi -= 4) { SetRect(&r, 0, 0, S(WIDTH), S(HEIGHT)); AdjustWindowRectEx(&r, st, FALSE, 0); int extra = MulDiv(16, dpi, 96); if (g_dpi <= 72 || (r.right - r.left <= ww && r.bottom - r.top + extra <= wh)) break; }
    int w = r.right - r.left, h = r.bottom - r.top, x = at ? at->left : m.rcWork.left + (ww - w) / 2, y = at ? at->top : m.rcWork.top + (wh - h) / 2; if (x + w > m.rcWork.right && !at) x = m.rcWork.left; if (y < m.rcWork.top) y = m.rcWork.top;
    SetWindowPos(g_win, 0, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE); GetClientRect(g_win, &r); if (r.right != S(WIDTH) || r.bottom != S(HEIGHT)) SetWindowPos(g_win, 0, 0, 0, w + S(WIDTH) - r.right, h + S(HEIGHT) - r.bottom, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE); fonts(); arrange();
}
static LRESULT CALLBACK window(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE: g_win = h; create(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_ACTIVATE: if (LOWORD(w) == WA_INACTIVE) { HWND f = GetFocus(); if (f && f != h) g_last = f; return 0; } break;
    case WM_SETFOCUS: SetFocus(g_last && IsWindowVisible(g_last) && IsWindowEnabled(g_last) ? g_last : ctl(g_working || !g_ready ? B_DETAILS : g_main_id)); return 0;
    case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); paint(d); EndPaint(h, &p); return 0; }
    case WM_DRAWITEM: paint_button((DRAWITEMSTRUCT*)l); return TRUE;
    case WM_NOTIFY: { NMHDR* n = (NMHDR*)l; if (n->idFrom == B_BOX && n->code == (UINT)NM_CUSTOMDRAW) return paint_box((NMCUSTOMDRAW*)l); break; }
    case WM_CTLCOLORSTATIC: { int id = GetDlgCtrlID((HWND)l), card = id == T_NOTE; SetTextColor((HDC)w, rgb(id == T_HEAD && g_view.trouble && g_ready && !g_working && !g_confirm ? C_AMBER : id == T_FOOT ? C_DIM : id == T_LOG ? C_SOFT : C_TEXT)); SetBkColor((HDC)w, rgb(card ? C_CARD : C_BACK)); return (LRESULT)(card ? g_card : g_back); }
    case WM_COMMAND: if (HIWORD(w) == BN_CLICKED && LOWORD(w) != T_LOG) command(LOWORD(w)); return 0;
    case WM_DPICHANGED: scale(HIWORD(w), (RECT*)l); return 0;
    case WM_CLOSE: leave(); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case M_LOG: { HWND e = ctl(T_LOG); W* t = (W*)l; int n = GetWindowTextLengthW(e); SendMessageW(e, EM_SETSEL, n, n); SendMessageW(e, EM_REPLACESEL, FALSE, (LPARAM)t); n = GetWindowTextLengthW(e); SendMessageW(e, EM_SETSEL, n, n); SendMessageW(e, EM_REPLACESEL, FALSE, (LPARAM)NL); HeapFree(GetProcessHeap(), 0, t); return 0; }
    case M_PROG: if ((int)w != g_done) { g_done = (int)w; InvalidateRect(h, &g_bar, FALSE); } return 0;
    case M_VIEW: {
        View* v = (View*)l; int offer = g_view.db_offer;
        if (v->busy) { if (!g_working) memcpy(&g_view, v, sizeof *v); }
        else { memcpy(&g_view, v, sizeof *v); g_working = 0; g_ready = 1; if (g_view.db_offer != offer && !g_confirm) box_set(g_view.db_offer); }
        HeapFree(GetProcessHeap(), 0, v); arrange(); return 0; }
    }
    return DefWindowProcW(h, m, w, l);
}
static int is_button(HWND h) { int id = h ? GetDlgCtrlID(h) : 0; return id == B_CLOSE || (id >= B_MAIN && id <= B_DETAILS); }
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR line, int how) {
    (void)prev; (void)line; g_inst = inst; HWND other = FindWindowW(L"EHMRevampedSetup", 0); if (other) { ShowWindow(other, SW_RESTORE); SetForegroundWindow(other); return 0; }
    static W me[2048]; DWORD n = GetModuleFileNameW(0, me, 2000); while (n && me[n - 1] != '\\') n--; me[n] = 0; lstrcpyW(g_files, me); lstrcatW(g_files, L"files"); lstrcpyW(g_mod, g_files); lstrcatW(g_mod, L"\\mod");
    InitCommonControls(); g_back = CreateSolidBrush(rgb(C_BACK)); g_card = CreateSolidBrush(rgb(C_CARD));
    WNDCLASSEXW c; memset(&c, 0, sizeof c); c.cbSize = sizeof c; c.lpfnWndProc = window; c.hInstance = inst; c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW); c.hbrBackground = g_back; c.lpszClassName = L"EHMRevampedSetup"; c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); if (!RegisterClassExW(&c)) return 1;
    if (!CreateWindowExW(0, L"EHMRevampedSetup", L"EHM Revamped Setup", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 400, 300, 0, 0, inst, 0)) return 1;
    scale(screen_dpi(g_win), 0); ShowWindow(g_win, how); UpdateWindow(g_win); g_go = CreateEventW(0, FALSE, FALSE, 0); HANDLE t = CreateThread(0, 1 << 20, worker, 0, 0, 0); if (!t) return 1; order(OP_LOOK);
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && is_button(GetFocus())) { if (!(m.lParam & 0x40000000)) SendMessageW(GetFocus(), BM_CLICK, 0, 0); continue; }
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { command(B_CLOSE); continue; }
        if (m.message == WM_KEYDOWN && m.wParam == VK_TAB && GetFocus() == ctl(T_LOG)) { SetFocus(GetNextDlgTabItem(g_win, ctl(T_LOG), GetKeyState(VK_SHIFT) < 0)); continue; }      /* a text field with many lines would keep the key */
        if (m.message == WM_KEYDOWN && m.wParam == VK_F5) { if (g_ready && !g_working && !g_confirm) order(OP_LOOK); continue; }
        if (!IsDialogMessageW(g_win, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    WaitForSingleObject(t, 3000); return (int)m.wParam;
}

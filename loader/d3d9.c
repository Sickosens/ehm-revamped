/* d3d9.dll of EHM Revamped: the way the mod comes into the running game. It lies beside ehm.exe. The game asks Windows for "d3d9.dll", and Windows looks beside the program first.
   - Every function is passed on to the real d3d9.dll of Windows.
   - Until the game asks for its picture (Direct3DCreate9), nothing at all is done here: nothing is read, nothing is changed. The game asks for it out of its own code, so by then Steam has started the game and has done
     everything it does at the start. Steam's part and steam_api.dll are never looked at or touched.
   - At that moment: is it the original program of the Steam version 1.5.0, started by Steam (genuine.h)? If not, a message says so and the mod stays off. If yes, ehm_modern.dll is loaded, before the game has read its
     texts, its skin or a career.
   - When the game reads "match events\events_eng.cfg" it gets the mod's own copy with more commentary. The game's file stays as it is.
   No file of the game is changed. [mod] enabled=0 in ehm_modern.ini: only the first line of this list. */
#include <windows.h>
#include "../src/genuine.h"
#define L_SITE 0x864E10u        /* where the game's own call of Direct3DCreate9 comes back to */
typedef HANDLE (WINAPI *cfw_fn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static unsigned char* g_exe; static WCHAR g_dir[MAX_PATH + 40]; static int g_dl; static cfw_fn g_cfw; static LONG g_done;
void* memset(void* d, int c, size_t n) { volatile unsigned char* p = d; while (n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { volatile unsigned char* p = d; const unsigned char* q = s; while (n--) *p++ = *q++; return d; }
static void path(WCHAR* o, const WCHAR* name) { lstrcpynW(o, g_dir, MAX_PATH + 1); lstrcpynW(o + g_dl, name, 40); }
static void note(const char* t, DWORD err) { WCHAR p[MAX_PATH + 80]; path(p, L"ehm_modern_loader.txt"); HANDLE f = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return;
    char b[400]; DWORD w; int n = wsprintfA(b, "%s", t); if (err) n += wsprintfA(b + n, " (Windows error %u)", err); n += wsprintfA(b + n, "\r\n"); WriteFile(f, b, n, &w, 0); CloseHandle(f); }
#ifdef L_QUIET
#define MessageBoxA(a, b, c, d) 0
#endif
static void say(const char* t, DWORD err) { note(t, err); MessageBoxA(0, t, "EHM Revamped", MB_OK | MB_ICONINFORMATION); }

static int ends(const WCHAR* s, const char* e) { int n = lstrlenW(s), m = lstrlenA(e); if (n < m) return 0; s += n - m; for (int i = 0; i < m; i++) { WCHAR a = s[i]; if (a == '/') a = '\\'; if (a >= 'A' && a <= 'Z') a += 32; if (a != (WCHAR)(unsigned char)e[i]) return 0; } return 1; }
static HANDLE WINAPI my_cfw(LPCWSTR n, DWORD acc, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t) {
    if (n && !(acc & GENERIC_WRITE) && disp == OPEN_EXISTING && ends(n, "\\match events\\events_eng.cfg")) { WCHAR p[MAX_PATH + 80]; path(p, L"ehm_modern_events.cfg"); HANDLE h = g_cfw(p, acc, sh, sa, disp, fl, t); if (h != INVALID_HANDLE_VALUE) return h; }
    return g_cfw(n, acc, sh, sa, disp, fl, t); }
/* the game's own table of the Windows functions it uses: where it asks for a file */
static void events(void) { IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_exe + ((IMAGE_DOS_HEADER*)g_exe)->e_lfanew); IMAGE_DATA_DIRECTORY* d = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!d->VirtualAddress) return;
    for (IMAGE_IMPORT_DESCRIPTOR* i = (IMAGE_IMPORT_DESCRIPTOR*)(g_exe + d->VirtualAddress); i->Name; i++) { if (lstrcmpiA((char*)g_exe + i->Name, "KERNEL32.dll") || !i->OriginalFirstThunk) continue; IMAGE_THUNK_DATA32 *n = (IMAGE_THUNK_DATA32*)(g_exe + i->OriginalFirstThunk), *a = (IMAGE_THUNK_DATA32*)(g_exe + i->FirstThunk);
        for (; n->u1.AddressOfData; n++, a++) if (!(n->u1.Ordinal & 0x80000000u) && !lstrcmpA((char*)((IMAGE_IMPORT_BY_NAME*)(g_exe + n->u1.AddressOfData))->Name, "CreateFileW")) { DWORD o; void** at = (void**)&a->u1.Function; if (!VirtualProtect(at, 4, PAGE_READWRITE, &o)) return; g_cfw = (cfw_fn)*at; *at = (void*)my_cfw; VirtualProtect(at, 4, o, &o); return; } } }

static void start(void) { DWORD n = GetModuleFileNameW(0, g_dir, MAX_PATH); if (!n || n >= MAX_PATH) return; while (n && g_dir[n - 1] != '\\') n--; g_dir[n] = 0; g_dl = (int)n;
    WCHAR p[MAX_PATH + 80]; path(p, L"ehm_modern.ini"); if (GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES || !GetPrivateProfileIntW(L"mod", L"enabled", 1, p)) return;
    int g = gn_check(); if (g == GN_FILE) { say("EHM Revamped works only with the original Eastside Hockey Manager 1.5.0 from Steam. This is another program file, so the mod stays off.\n\nPlease buy or install the game on Steam. If it is installed there: right click on the game, Properties, Betas, public-beta (this is version 1.5.0), then Installed Files, Verify.", 0); return; }
    if (g == GN_STEAM) { say("EHM Revamped works only when the game is started from your Steam library. The mod stays off.\n\nPlease close the game, open Steam, and start Eastside Hockey Manager there.", 0); return; }
    if (GetModuleHandleW(L"ehm_modern.dll")) return; events(); path(p, L"ehm_modern.dll"); if (LoadLibraryW(p)) note("The mod was loaded.", 0); else say("The file ehm_modern.dll of EHM Revamped could not be loaded. The game goes on without the mod.", GetLastError()); }

BOOL WINAPI DllMainCRTStartup(HINSTANCE h, DWORD why, LPVOID r) { (void)r; if (why == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(h); return TRUE; }

enum { D_N = 15 };
static const char* const FN[D_N] = { "Direct3DCreate9", "Direct3DCreate9Ex", "Direct3DShaderValidatorCreate9", "PSGPError", "PSGPSampleTexture", "D3DPERF_BeginEvent", "D3DPERF_EndEvent", "D3DPERF_GetStatus", "D3DPERF_QueryRepeatFrame", "D3DPERF_SetMarker", "D3DPERF_SetOptions", "D3DPERF_SetRegion", "DebugSetLevel", "DebugSetMute", "Direct3D9EnableMaximizedWindowedModeShim" };
static void* g_f[D_N]; static HRESULT WINAPI none(void) { return 0; }
/* is the game's own call of Direct3DCreate9 among those that wait on the stack? Steam's overlay puts itself between the game and this file, so the direct caller may be the overlay */
static int from_game(const unsigned* sp) { NT_TIB* t = (NT_TIB*)NtCurrentTeb(); const unsigned *top = (const unsigned*)t->StackBase, want = (unsigned)g_exe + L_SITE; for (int i = 0; i < 4096 && sp + i < top; i++) if (sp[i] == want) return 1; return 0; }
void* __cdecl real_fn(int i, const unsigned* sp) __asm__("_real_fn");
__attribute__((used, force_align_arg_pointer)) void* __cdecl real_fn(int i, const unsigned* sp) { static HMODULE m; if (!m) { WCHAR p[MAX_PATH + 20]; UINT n = GetSystemDirectoryW(p, MAX_PATH); if (n && n < MAX_PATH) { lstrcpyW(p + n, L"\\d3d9.dll"); m = LoadLibraryW(p); } }
    if (!g_f[i] && m) g_f[i] = (void*)GetProcAddress(m, FN[i]); if (!i && !g_done) { g_exe = (unsigned char*)GetModuleHandleW(0); if (from_game(sp) && !InterlockedExchange(&g_done, 1)) start(); } return g_f[i] ? g_f[i] : (void*)none; }
#define X(n, i) __attribute__((naked)) void n(void) { __asm__ volatile("movl %esp,%eax\n\t pushl %eax\n\t pushl $" #i "\n\t call _real_fn\n\t addl $8,%esp\n\t jmp *%eax\n\t"); }
X(p0,0) X(p1,1) X(p2,2) X(p3,3) X(p4,4) X(p5,5) X(p6,6) X(p7,7) X(p8,8) X(p9,9) X(p10,10) X(p11,11) X(p12,12) X(p13,13) X(p14,14)

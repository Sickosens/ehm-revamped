/* genuine.h: is this Eastside Hockey Manager 1.5.0 as Steam delivers it, started by Steam? Public build only: asked by d3d9.dll (the loader) and once more by ehm_modern.dll.
   Reads the program file on the disk and three facts Windows knows; changes nothing. There is no setting that skips it. Needs only kernel32. */
#ifndef GENUINE_H
#define GENUINE_H
#include <windows.h>
enum { GN_OK, GN_FILE, GN_STEAM };      /* GN_FILE: another program file; GN_STEAM: the right one, but not started out of the Steam library */
#ifndef GN_SIZE
#define GN_SIZE 12959048u
static const unsigned char GN_SHA[32] = { 0xD6,0x29,0x35,0xF2,0x41,0x95,0x9B,0xBF,0x64,0x17,0xD1,0xA4,0xA0,0x7C,0x67,0x48,0x34,0x31,0x38,0xBD,0x6B,0x87,0x79,0x3E,0xCB,0xFE,0xC4,0x29,0x86,0x56,0x50,0x9B };
#endif
static const unsigned GN_K[64] = { 0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
static unsigned gn_r(unsigned x, int n) { return x >> n | x << (32 - n); }
static void gn_block(unsigned* h, const unsigned char* p) { unsigned w[64], v[8]; int i; for (i = 0; i < 16; i++) w[i] = (unsigned)p[4*i] << 24 | (unsigned)p[4*i+1] << 16 | (unsigned)p[4*i+2] << 8 | p[4*i+3];
    for (; i < 64; i++) w[i] = w[i-16] + w[i-7] + (gn_r(w[i-15],7) ^ gn_r(w[i-15],18) ^ w[i-15] >> 3) + (gn_r(w[i-2],17) ^ gn_r(w[i-2],19) ^ w[i-2] >> 10); for (i = 0; i < 8; i++) v[i] = h[i];
    for (i = 0; i < 64; i++) { unsigned a = v[7] + (gn_r(v[4],6) ^ gn_r(v[4],11) ^ gn_r(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + GN_K[i] + w[i], b = (gn_r(v[0],2) ^ gn_r(v[0],13) ^ gn_r(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])); v[7]=v[6]; v[6]=v[5]; v[5]=v[4]; v[4]=v[3]+a; v[3]=v[2]; v[2]=v[1]; v[1]=v[0]; v[0]=a+b; }
    for (i = 0; i < 8; i++) h[i] += v[i]; }
static int gn_file(const WCHAR* path) { HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); if (f == INVALID_HANDLE_VALUE) return 0; int ok = 0; DWORD hi = 0, n; unsigned char* b = VirtualAlloc(0, 1 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (b && GetFileSize(f, &hi) == GN_SIZE && !hi) { unsigned h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 }, all = 0, i; int rd = 1;
        while (rd && all < GN_SIZE) { unsigned want = GN_SIZE - all < (1 << 20) ? GN_SIZE - all : 1 << 20; if (!ReadFile(f, b, want, &n, 0) || n != want) { rd = 0; break; } all += n; for (i = 0; i + 64 <= n; i += 64) gn_block(h, b + i);
            if (all == GN_SIZE) { unsigned char e[128]; unsigned r = n - i, z = r < 56 ? 64 : 128, k; for (k = 0; k < z; k++) e[k] = k < r ? b[i + k] : k == r ? 0x80 : 0; e[z-4] = (unsigned char)(GN_SIZE >> 21); e[z-3] = (unsigned char)(GN_SIZE >> 13); e[z-2] = (unsigned char)(GN_SIZE >> 5); e[z-1] = (unsigned char)(GN_SIZE << 3); gn_block(h, e); if (z == 128) gn_block(h, e + 64); } }
        if (rd) { ok = 1; for (i = 0; i < 32; i++) if ((unsigned char)(h[i >> 2] >> (24 - 8 * (i & 3))) != GN_SHA[i]) ok = 0; } }
    if (b) VirtualFree(b, 0, MEM_RELEASE); CloseHandle(f); return ok; }
static int gn_env(const WCHAR* n) { WCHAR v[24]; DWORD k = GetEnvironmentVariableW(n, v, 24); return k == 6 && !lstrcmpW(v, L"301120"); }
/* the file of the running program, where it lies, and what Steam tells a program that it starts */
static int gn_check(void) { WCHAR p[MAX_PATH + 1]; DWORD n = GetModuleFileNameW(0, p, MAX_PATH); if (!n || n >= MAX_PATH || !gn_file(p)) return GN_FILE;
    int in = 0; for (DWORD i = 0; i + 18 < n && !in; i++) { static const WCHAR S[] = L"\\steamapps\\common\\"; int k = 0; while (S[k] && (p[i + k] == S[k] || (p[i + k] >= 'A' && p[i + k] <= 'Z' && p[i + k] + 32 == S[k]))) k++; in = !S[k]; }
    return in && (gn_env(L"SteamAppId") || gn_env(L"SteamGameId")) ? GN_OK : GN_STEAM; }
#endif

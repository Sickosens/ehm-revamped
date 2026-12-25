/* skinpak.inc: the new look travels as one file, ehm_modern_skin.pak beside the DLL. At start-up it is unpacked into data\skins and data\fonts of this copy
   of the game, once per version (stamp file data\skins\rinkside\version.txt). Only names that begin with "data\skins\rinkside" or "data\fonts\SairaCondensed"
   are written, so nothing of the game's own can be replaced.
   Format: "EHMSKIN1", unsigned version, unsigned count, then count times { unsigned short name length, unsigned size, name, bytes }. */
static int sp_ok_name(const char* n) { if (strstr(n, "..") || strchr(n, ':') || n[0] == '\\') return 0; return !strncmp(n, "data\\skins\\rinkside", 19) || !strncmp(n, "data\\fonts\\SairaCondensed", 25); }
static void sp_dirs(char* path, int root) { for (char* p = path + root; *p; p++) if (*p == '\\') { *p = 0; CreateDirectoryA(path, 0); *p = '\\'; } }
static void skinpak_install(void) {
    char dir[MAX_PATH], path[MAX_PATH * 2]; if (!g_ini[0] || !GetPrivateProfileIntA("ui", "unpack_skin", 1, g_ini)) return;
    snprintf(dir, sizeof dir, "%s", g_ini); char* s = strrchr(dir, '\\'); if (!s) return; s[1] = 0; int root = (int)strlen(dir);
    snprintf(path, sizeof path, "%sehm_modern_skin.pak", dir); FILE* f = fopen(path, "rb"); if (!f) return;
    char mg[8]; unsigned h[2]; if (fread(mg, 8, 1, f) != 1 || memcmp(mg, "EHMSKIN1", 8) || fread(h, sizeof h, 1, f) != 1 || h[1] > 5000) { fclose(f); logf_("new look: the file ehm_modern_skin.pak is not readable"); return; }
    char stamp[MAX_PATH * 2]; snprintf(stamp, sizeof stamp, "%sdata\\skins\\rinkside\\version.txt", dir); unsigned have = 0; FILE* v = fopen(stamp, "r"); if (v) { if (fscanf(v, "%u", &have) != 1) have = 0; fclose(v); }
    if (have == h[0]) { fclose(f); logf_("new look: version %u is in place", have); return; }
    unsigned done = 0, bad = 0; char* buf = 0; unsigned cap = 0;
    for (unsigned i = 0; i < h[1]; i++) { unsigned short nl; unsigned size; char name[260]; if (fread(&nl, 2, 1, f) != 1 || fread(&size, 4, 1, f) != 1 || nl == 0 || nl >= sizeof name || size > 20000000 || fread(name, nl, 1, f) != 1) { bad++; break; } name[nl] = 0;
        if (size + 1 > cap) { char* nb = (char*)realloc(buf, size + 1); if (!nb) { bad++; break; } buf = nb; cap = size + 1; }
        if (size && fread(buf, size, 1, f) != 1) { bad++; break; } if (!sp_ok_name(name)) { bad++; continue; }
        snprintf(path, sizeof path, "%s%s", dir, name); sp_dirs(path, root); FILE* o = fopen(path, "wb"); if (!o) { bad++; continue; } if (size && fwrite(buf, size, 1, o) != 1) bad++; else done++; fclose(o); }
    free(buf); fclose(f); if (!bad && done == h[1] && (v = fopen(stamp, "w"))) { fprintf(v, "%u\n", h[0]); fclose(v); }
    logf_("new look: version %u unpacked, %u files, %u problems (Preferences > Display > Skins > Rinkside)", h[0], done, bad); }

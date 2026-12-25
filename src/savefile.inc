/* ---- side files: what the mod remembers beside a save (out/SAVEFILES_MAP.md) ----
   One rule for every module: memory is read when a career is loaded or started, and written when the game has written a save, at no other time. So the files of
   "Name_2" hold exactly what was true when Name_2.sav was written; quitting without saving forgets the same days in the game and in the mod.
   - Every .sav has its own files, ehm_<module>_<name>.dat. The rolling autosaves Name_1.sav, Name_2.sav, Name_3.sav are three different saves.
   - Every file starts with sfh_t: version, length, check sum, the career's own number (the game draws it for a new career and keeps it in the save, "Save As" too)
     and the game's count of saves. Another career's file, a cut-off one or a damaged one is not used. Written to .tmp, then renamed.
   - Files of v1.17 and older have no such header and one name for Name_1, Name_2, Name_3: they are still read when a save has no file of its own. */
#define SFV(x) ((unsigned char*)g_exe_base + ((x) - 0x400000))
#define SF_MAGIC 0x46534845   /* "EHSF" */
typedef struct { unsigned magic, ver, size, sum, id, count, pad[2]; } sfh_t;   /* 32 bytes; size = everything after it, sum = that and id and count */
static char g_save_tag[64] = "nosave", g_save_old[64], g_seen_tag[64], g_seen_old[64];   /* name for the files, and the name v1.17 would have used; seen = last .sav opened for reading */
static volatile int g_load_pending, g_adv_force;
static int g_sf_gen, g_sf_hook, g_sf_in, g_sf_exact; static unsigned g_live_id; static char g_sf_wr[64], g_sf_wro[64], g_sf_path[MAX_PATH + 160];   /* gen: goes up with every load and every new career; hook: the game's own save call is watched */
static unsigned sf_id(void) { return *(unsigned*)SFV(0xFA25D4); }       /* 0x9759AA new career, 0x978091 load, 0x97A545 save */
static unsigned sf_count(void) { return *(unsigned*)SFV(0xFA2ADC); }    /* 0x97A5AC: one more with every save, stored in it */
static int sf_named(void) { return strcmp(g_save_tag, "nosave") != 0; }
static void saves_written(const char* tag, const char* old);            /* savestate.inc */
/* file name -> tag. 0 = not a save, or the game's temporary file. A name that had to be changed or cut gets a number made from the whole name, so two names never share files */
static int sf_name(const wchar_t* w, char* t, char* old) { int n = 0; if (!w) return 0; while (n < 600 && w[n]) n++; if (n < 5 || n >= 600 || w[n - 4] != L'.' || (w[n - 3] | 32) != L's' || (w[n - 2] | 32) != L'a' || (w[n - 1] | 32) != L'v') return 0;
    int e = n - 4, b = e, k = 0, odd = 0; while (b > 0 && w[b - 1] != L'\\' && w[b - 1] != L'/') b--; if (e == b) return 0; unsigned h = 2166136261u; char s[600];
    for (int i = b; i < e; i++) { wchar_t c = w[i]; int ok = (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || c == L'_'; odd |= !ok; s[k++] = ok ? (char)c : '_'; if (c >= L'A' && c <= L'Z') c |= 32; h = (h ^ (c & 255)) * 16777619u; h = (h ^ (c >> 8)) * 16777619u; } s[k] = 0;
    if (!strncmp(s, "temp_save", 9)) return 0; int o = k; while (o > 0 && s[o - 1] >= '0' && s[o - 1] <= '9') o--; if (o < 1 || o == k || s[o - 1] != '_') o = k; else o--; if (o > 60) o = 60; memcpy(old, s, o); old[o] = 0;
    if (odd || k > 50 || !_stricmp(s, "nosave")) snprintf(t, 64, "%.48s-%08x", s, h); else snprintf(t, 64, "%s", s); return 1; }
static void save_seen_w(const wchar_t* w, int writing) { char t[64], o[64]; if (!sf_name(w, t, o)) return; { static int nr, nw; if (g_log && (writing ? nw++ < 400 : nr++ < 60)) fprintf(g_log, "SAVOPEN write=%d in=%d %s\n", writing, g_sf_in, t); }
    if (!writing) { strcpy(g_seen_tag, t); strcpy(g_seen_old, o); return; }   /* the load window opens every .sav to list it: only remember the name, GAME::load (gload_wrap) says when one is really loaded */
    if (g_sf_in) { strcpy(g_sf_wr, t); strcpy(g_sf_wro, o); return; }         /* the game is saving: the files follow when it has succeeded (gsave_wrap) */
    if (!g_sf_hook) saves_written(t, o); }
/* a career was loaded or started: everybody reads his file (or starts empty) at his next look */
static void career_new(const char* tag, const char* old) { snprintf(g_save_tag, sizeof g_save_tag, "%s", tag); snprintf(g_save_old, sizeof g_save_old, "%s", old); g_live_id = sf_id(); g_sf_gen++; g_cache_reset = 1; g_load_pending = 1; g_adv_force = 1; }
static void career_poll(void) { unsigned id = sf_id(); if (id == g_live_id || !id) return; if (!g_live_id) { g_live_id = id; return; } career_new("nosave", ""); if (g_log) fprintf(g_log, "NEWCAREER id=%08x\n", id); }
/* ---- one file ---- */
static unsigned sf_sum(FILE* f, const sfh_t* H, unsigned* size) { static unsigned b[16384]; unsigned h = ((2166136261u ^ H->id) * 16777619u ^ H->count) * 16777619u; size_t n; *size = 0; while ((n = fread(b, 1, sizeof b, f)) > 0) { *size += (unsigned)n; while (n & 3) ((char*)b)[n++] = 0; for (size_t i = 0; i < n / 4; i++) { h = (h ^ b[i]) * 16777619u; h ^= h >> 15; } } return h; }
static FILE* sf_create(const char* kind) { if (!sf_named()) return 0; snprintf(g_sf_path, sizeof g_sf_path, "%sehm_%s_%s.dat", g_dir, kind, g_save_tag); char t[MAX_PATH + 170]; snprintf(t, sizeof t, "%s.tmp", g_sf_path); FILE* f = fopen(t, "w+b"); sfh_t h; memset(&h, 0, sizeof h); if (f && fwrite(&h, sizeof h, 1, f) != 1) { fclose(f); DeleteFileA(t); f = 0; }
    if (!f && g_log) fprintf(g_log, "SAVEFILE cannot write %s\n", t); return f; }
/* the finished file takes its place. A read-only one (put back from a copy or by a sync program): the mark comes off. Held by another program: at most 2 seconds for all files of one save */
static int sf_move(const char* t, const char* p) { static unsigned c; static int g = -1, left; if (g != g_sf_gen || c != sf_count()) { g = g_sf_gen; c = sf_count(); left = 40; } for (;;) { if (MoveFileExA(t, p, MOVEFILE_REPLACE_EXISTING)) return 1; DWORD a = GetFileAttributesA(p); if (a == INVALID_FILE_ATTRIBUTES) return 0; if ((a & FILE_ATTRIBUTE_READONLY) && SetFileAttributesA(p, a & ~FILE_ATTRIBUTE_READONLY) && MoveFileExA(t, p, MOVEFILE_REPLACE_EXISTING)) return 1; if (left-- <= 0) return 0; Sleep(50); } }
static int sf_commit(FILE* f, int ok) { if (!f) return 0; char t[MAX_PATH + 170]; snprintf(t, sizeof t, "%s.tmp", g_sf_path); sfh_t h; memset(&h, 0, sizeof h); h.magic = SF_MAGIC; h.ver = 1; h.id = sf_id(); h.count = sf_count();
    if (ferror(f) || fflush(f) || fseek(f, sizeof h, SEEK_SET)) ok = 0; if (ok) { h.sum = sf_sum(f, &h, &h.size); if (ferror(f) || fseek(f, 0, SEEK_SET) || fwrite(&h, sizeof h, 1, f) != 1) ok = 0; } if (fclose(f)) ok = 0;
    if (ok && sf_move(t, g_sf_path)) return 1; if (!ok) DeleteFileA(t); if (g_log) fprintf(g_log, "SAVEFILE failed%s %s\n", ok ? " (cannot take its place, kept as .tmp)" : "", g_sf_path); return 0; }
/* open for reading, placed behind the header; 0 = none, damaged or another career's. g_sf_exact: written together with the very save that was loaded */
static FILE* sf_rb(const char* path) { FILE* f = fopen(path, "rb"); static int wg = -1, left; if (wg != g_sf_gen) { wg = g_sf_gen; left = 40; }
    if (!f && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) { while (!f && left-- > 0) { Sleep(50); f = fopen(path, "rb"); } if (g_log) fprintf(g_log, "SAVEFILE %s %s\n", f ? "was held by another program for a moment:" : "is there but cannot be opened:", path); }   /* a virus scanner or a backup; at most 2 seconds for all files of one load. Without them the next save would write empty ones over them */
    return f; }
static FILE* sf_try(const char* path) { g_sf_exact = 0; FILE* f = sf_rb(path);
    if (!f) return 0; sfh_t h; memset(&h, 0, sizeof h); size_t n = fread(&h, 1, sizeof h, f); if (n >= 4 && h.magic == SF_MAGIC) { unsigned z = 0; const char* why = n != sizeof h || h.ver != 1 ? "header" : h.id != sf_id() ? "another career" : sf_sum(f, &h, &z) != h.sum || z != h.size ? "damaged" : 0;
        if (why || fseek(f, sizeof h, SEEK_SET)) { if (g_log) fprintf(g_log, "SAVEFILE ignored (%s) %s\n", why ? why : "seek", path); fclose(f); return 0; } g_sf_exact = h.count == sf_count(); return f; }
    { static const sfh_t none; if (n == sizeof h && !memcmp(&h, &none, sizeof h)) { if (g_log) fprintf(g_log, "SAVEFILE ignored (only zeroes: the power went or the program ended before it was on the disk) %s\n", path); fclose(f); return 0; } }
    fseek(f, 0, SEEK_END); if ((n == sizeof h && h.ver == 1 && h.size + sizeof h == (unsigned)ftell(f)) || fseek(f, 0, SEEK_SET)) { if (g_log) fprintf(g_log, "SAVEFILE ignored (header) %s\n", path); fclose(f); return 0; } return f; }   /* v1.17 or older; but not one of ours whose first bytes are damaged */
/* the file of a save. When it is not the one written with this very save, that one may lie beside it as .tmp: complete, but something kept it from taking its place */
static FILE* sf_two(const char* p) { FILE* f = sf_try(p); int x = g_sf_exact; char t[MAX_PATH + 170]; if (f && x) return f; snprintf(t, sizeof t, "%s.tmp", p); if (GetFileAttributesA(t) == INVALID_FILE_ATTRIBUTES) return f; FILE* g = sf_try(t); if (g && g_sf_exact) { if (f) fclose(f); if (g_log) fprintf(g_log, "SAVEFILE read from %s\n", t); return g; } if (g) fclose(g); g_sf_exact = x; return f; }
static FILE* sf_open(const char* kind) { g_sf_exact = 0; if (!sf_named()) return 0; char p[MAX_PATH + 160]; snprintf(p, sizeof p, "%sehm_%s_%s.dat", g_dir, kind, g_save_tag); FILE* f = sf_two(p); if (f || !g_save_old[0] || !strcmp(g_save_old, g_save_tag)) return f;
    snprintf(p, sizeof p, "%sehm_%s_%s.dat", g_dir, kind, g_save_old); return sf_try(p); }

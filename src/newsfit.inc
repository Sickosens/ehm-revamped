/* v2.11 (sixth test game): messages that ended in the middle of a word. [news] whole_sentences=1 */
static int g_nf_on = 1;
/* a message holds 600 bytes, the headline first. nx = where the text starts (in units of 4 bytes); what does not fit went away in the middle of a word */
static int nf_room(int nx) { return nx < 0 || nx >= 0x94 ? 0 : (0x96 - nx) * 4 - 1; }
/* the text up to the last whole sentence that fits; without one, the last whole word and "..." */
static int nf_stop(const char* b, int i) {        /* does a sentence end with character i ? */
    char c = b[i], n = b[i + 1]; if (n && n != ' ' && n != '\n') return 0; if (c == '!' || c == '?') return 1; if (c == '"' && i > 0) return b[i - 1] == '.' || b[i - 1] == '!' || b[i - 1] == '?'; if (c != '.') return 0;
    int k = i; while (k > 0 && b[k - 1] != ' ' && b[k - 1] != '\n') k--; int l = i - k; if (l < 1) return 0; if (l == 1 && b[k] >= 'A' && b[k] <= 'Z') return 0;        /* "J. Smith" */
    static const char* const A[] = { "St", "Jr", "Sr", "Dr", "Mr", "vs", "No", "Mt", "Ft" }; for (unsigned a = 0; a < sizeof A / sizeof *A; a++) if (l == (int)strlen(A[a]) && !strncmp(b + k, A[a], l)) return 0; return 1; }
static void nf_clip(char* b, int room) { int l = (int)strlen(b), e = -1, q = 0; if (l <= room) return; for (int i = room - 1; i > room / 3; i--) if (nf_stop(b, i)) { e = i + 1; break; }
    if (e < 0) { e = room - 3; while (e > 0 && b[e] != ' ') e--; while (e > 0 && (b[e - 1] == ' ' || b[e - 1] == ',' || b[e - 1] == ':' || b[e - 1] == ';' || b[e - 1] == '-')) e--; if (e < 1) e = room - 3 > 0 ? room - 3 : 0; strcpy(b + e, "..."); e += 3; }
    b[e] = 0; for (int i = 0; i < e; i++) q += b[i] == '"'; if ((q & 1) && e < room) { b[e] = '"'; b[e + 1] = 0; } }
static const char* nf_fit(const char* body, int nx) { static char t[2048]; int room = nf_room(nx), l = (int)strlen(body); if (!g_nf_on || room < 40) return body; int odd = 0; 
    /* cut before it came here: exactly as long as one of the buffers it was written in, and no end */
    if (l <= room && (l == 429 || l == 439 || l == 469 || l == 479) && !strchr(".!?\")", body[l - 1])) { odd = 1; room = l - 1; } if (l <= room) return body;
    snprintf(t, sizeof t, "%s", body); nf_clip(t, room); static int nl; if (g_log && nl++ < 200) fprintf(g_log, "NEWSFIT %d of %d characters%s, ends \"%s\"\n", (int)strlen(t), l, odd ? " (cut before)" : "", strlen(t) > 30 ? t + strlen(t) - 30 : t); return t; }
/* the last letter or the full stop of a line was cut at the right edge of the text box (P295, P303): 0xC90F70 breaks a text where the width it measures (0xC911B4) no longer fits, to the last pixel, and the letters drawn reach a little further.
   A long text (messages, dialogs; 120 letters and more) breaks a few pixels earlier; labels and headings keep the game's own rule. [news] line_room=6 (pixels, 0 = off) */
static int g_nf_room = 6; static void* g_nf_w0; static int av_call_ok(unsigned va, unsigned target), qo_callfront(unsigned va, void* to, void** was, const char* what);   /* advstats_ui.inc, qol.inc */
static int __cdecl __attribute__((used, force_align_arg_pointer)) nf_width(int font, const char* line, const char* text) { int w = ((int (__fastcall*)(int, const char*))g_nf_w0)(font, line); return text && strnlen(text, 120) == 120 ? w + g_nf_room : w; }
__attribute__((naked)) static void nf_width_stub(void) { __asm__ volatile("pushl %%ebp\n\t pushl %%edx\n\t pushl %%ecx\n\t call %P0\n\t addl $12, %%esp\n\t ret" :: "i"(nf_width)); }   /* EBP = the whole text, EDX = the line so far, ECX = font (0xC91020..0xC911B4) */
/* the same in 0xC766B0, which breaks a message into rows of a table (the news page 0x602AA0 and 110 other places): the line so far is measured at 0xC769B3 and at 0xC767B5 the whole; EBP-0xC = the paragraph */
static void* g_nf_w1;
__attribute__((naked)) static void nf_row_stub(void) { __asm__ volatile("movl -12(%%ebp), %%eax\n\t pushl (%%eax)\n\t pushl %%edx\n\t pushl %%ecx\n\t call %P0\n\t addl $12, %%esp\n\t ret" :: "i"(nf_width)); }
static void newsfit_install(void) { static const unsigned char s[7] = { 0x8B, 0x8C, 0x24, 0x6C, 0x07, 0x00, 0x00 }; g_nf_room = GetPrivateProfileIntA("news", "line_room", 6, g_ini); if (g_nf_room < 0 || g_nf_room > 30) g_nf_room = 6; int ok = g_nf_room && !memcmp(VA(0xC911AD), s, 7) && av_call_ok(0xC911B4, 0xC90730) && qo_callfront(0xC911B4, (void*)nf_width_stub, &g_nf_w0, "room at the end of a line 0xC911B4"); if (ok) { void* w = 0; ok = av_call_ok(0xC769B3, 0xC90730) && av_call_ok(0xC767B5, 0xC90730) && qo_callfront(0xC769B3, (void*)nf_row_stub, &g_nf_w1, "room at the end of a row 0xC769B3") && qo_callfront(0xC767B5, (void*)nf_row_stub, &w, "room, the whole paragraph 0xC767B5"); } logf_("long texts break %d pixels earlier", ok ? g_nf_room : 0); }

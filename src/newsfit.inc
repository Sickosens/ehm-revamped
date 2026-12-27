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

/* Sim speed, part "draft": last season of a prospect (draft.inc, dra_last). The clubs ask about every prospect again at every pick, and each question made the engine read
   the man's whole career from player_stats_hist.tmp: 340,000 to 505,000 lists in one slot of the draft day, about 24 s on the owner's PC (log177, log183). The few lines of last
   season that count are kept here. Kept is what the file says, not the answer, so the answer is worked out as before. An entry holds for the same man, the same first and last
   record of his list, the same season year (the engine
   works it out from his present club, 0x4C4E80: a man who moves on 1 July can change it within a slot), and only until the slot ends or any existing record of a history file is written (g_sln_chg, speed_season.inc). Fixed table, nothing is allocated.
   ini [speed] draft=1; needs season=1. draft=2 (or verify=1): the file is read as before and compared, what it says counts. */
#define SDR_N 16384   /* 4096 groups of 4: draft.inc's own table of 8192 loses a man whenever two share a place, and those are the men who come here */
#define SDR_E 5
typedef struct { short c; unsigned short ga, rat, sv; unsigned char gp, gl, as, z; } sdr_line;
typedef struct { int pid, first, last; void* club; unsigned gen; short now, n; sdr_line e[SDR_E]; } sdr_man;
static sdr_man g_sdr[SDR_N]; static int g_sdr_on = -1, g_sdr_check; static unsigned g_sdr_hit, g_sdr_read, g_sdr_bad, g_sln_chg; static volatile int g_sln_active; static int g_sln_verify;
/* his entry, or 0 = read the file and keep nothing. *hit = the entry is filled */
static sdr_man* sdr_of(unsigned char* P, int* hit) { *hit = 0; if (g_sdr_on < 0) { g_sdr_on = g_ini[0] ? GetPrivateProfileIntA("speed", "draft", 1, g_ini) : 0; g_sdr_check = g_sdr_on == 2 || g_sln_verify; logf_("speed draft: %s", g_sdr_on ? g_sdr_check ? "checking" : "on" : "off"); }
    if (!g_sdr_on || !g_sln_active) return 0; unsigned char *psm = *(unsigned char**)VA(0xFA257C), *pd = *(unsigned char**)(P + 0x24); int n = 0; if (!psm || !readable(psm, 0x34) || !pd || !readable(pd, 12)) return 0;
    unsigned char* t = *(unsigned char**)(psm + 0x30); int id = *(int*)(pd + 8), pid = *(int*)(P + 8); if (!t || !tbl_vec(9, &n) || id < 0 || id >= n - 0x947 || pid <= 0 || !readable(t + id * 0x44, 0x44)) return 0;
    int first = *(int*)(t + id * 0x44 + 0x20), last = *(int*)(t + id * 0x44 + 0x24); void* club = *(void**)(P + 0x38); short now = ((short (__fastcall*)(void*))VA(0x4C4E80))(club); sdr_man *s = &g_sdr[((unsigned)pid & (SDR_N / 4 - 1)) * 4], *m = 0;
    for (int i = 0; i < 4; i++) { if (s[i].pid != pid) continue; m = &s[i]; if (m->first == first && m->last == last && m->now == now && m->club == club && m->gen == g_sln_chg) { *hit = 1; g_sdr_hit++; return m; } }
    for (int i = 0; i < 4 && !m; i++) if (s[i].gen != g_sln_chg) m = &s[i]; if (!m) m = &s[g_sdr_read & 3];
    m->pid = pid; m->first = first; m->last = last; m->now = now; m->club = club; m->gen = g_sln_chg - 1; m->n = 0; g_sdr_read++; return m; }
static void sdr_pack(sdr_line* l, int c, const unsigned char* b) { memset(l, 0, sizeof *l); l->c = (short)c; l->gp = b[0]; l->gl = b[1]; l->as = b[6]; l->ga = *(const unsigned short*)(b + 2); l->rat = *(const unsigned short*)(b + 0x10); l->sv = *(const unsigned short*)(b + 0x32); }
static void sdr_unpack(const sdr_line* l, unsigned char* b) { memset(b, 0, 0x4A); b[0] = l->gp; b[1] = l->gl; b[6] = l->as; *(unsigned short*)(b + 2) = l->ga; *(unsigned short*)(b + 0x10) = l->rat; *(unsigned short*)(b + 0x32) = l->sv; }

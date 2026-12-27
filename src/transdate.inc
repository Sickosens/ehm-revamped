/* The transfer manager's own calendar (out/AGREED1_MAP.md). 0x7A9BC0 runs three times a day and does all that is due: offers and trades are decided, agreed moves carried out (0x7A39E0), men set free leave their club. It keeps its own date (+0x979, slot
   +0x97E) and does nothing unless that is today. A new career is taken from July 1 to its first day by the loop at 0x89DD17 (called at 0x977AC5), which runs the contract pass every day but not this; the first
   free agent who signs in those weeks gives the transfer manager its date (July 2), and it stays there. The game's "run to date" (0x736A60 -> 0x8A07A0) leaves it behind as well. From then on it
   returns at once, every day, for the rest of the career: no offer is ever decided, no trade made, nobody leaves, and the list of men on their way out (+0x9CC) only grows, the same men over and over.
   Here: when its date lies behind today it is brought up to today, and what has piled up is dealt with over some weeks instead of on one day:
     - the 50 days of its diary (+0x18, three slots a day) are written new: an offer with a date still to come keeps it, an overdue one that somebody has to act on gets a day within the next TDS_OFF days (300 a day, a new career: tomorrow), through the engine's own 0x7AA8C0.
       Offers that wait (7, 8, 0xA, 0x13) stay as they are, as in the engine's own weekly look at overdue offers (0x7A9C4B)
     - a man who is on the list twice stays on it once (-1 in the others: the engine drops them); the men of a club run by a person leave at once, the others get a day within the next weeks (the engine keeps an entry whose day is later this year)
   Nothing happens in a career whose dates are right. [feature] transfer_date=1. Log TRDATE */
#define TDS_OFF 21
typedef void (__fastcall *tds_fn)(void*, void*, void*, int); static tds_fn g_tds_go; static int g_tds_n;
static int tds_day(int y, int d) { return y * 365 + (y - 1) / 4 + d; }
static void tds_fix(unsigned char* tm, const unsigned char* today, int slot) { int cd = *(const short*)today, cy = *(const short*)(today + 2), now = tds_day(cy, cd), was = *(short*)(tm + 0x979), wy = *(short*)(tm + 0x97B), n = *(int*)(tm + 4); unsigned char** o = *(unsigned char***)tm;
    if (n < 0 || n > 400000 || (n && (!o || !readable(o, n * 4)))) { logf_("TRDATE offers not readable, left alone"); return; }
    for (int i = 0; i < 150; i++) ((void (__fastcall*)(void*, void*))VA(0xC75CD0))(tm + 0x18 + 16 * i, 0);
    memcpy(tm + 0x979, today, 5); tm[0x978] = 0; tm[0x97E] = (unsigned char)slot; int late = 0, kept = 0, wait = 0, span = 1;
    for (int pass = 0, k = 0; pass < 2; pass++, span = late / 300 + 1 > TDS_OFF ? TDS_OFF : late / 300 + 1) for (int i = 0; i < n; i++) { unsigned char* e = o[i]; if (!e) continue; int st = e[0x44], d = tds_day(*(short*)(e + 0x2C), *(short*)(e + 0x2A)) - now, over = d < 0 || (d == 0 && e[0x2F] < slot);
        if (!over) { if (pass || e[0x2F] > 2) continue; kept++; if (d > 49) d = 49; ((int (__fastcall*)(void*, void*, void*, int))VA(0xC75D30))(tm + 0x18 + 16 * (3 * d + e[0x2F]), 0, e + 0x38, 4); continue; }
        if (st == 7 || st == 8 || st == 0xA || st == 0x13) { wait += !pass; continue; } if (!pass) { late++; continue; }
        ((void (__fastcall*)(void*, void*, void*, int, int))VA(0x7AA8C0))(tm, 0, e, 1 + (int)((long long)k * span / late), 0); k++; }
    /* the men on their way out */
    int* L = (int*)(tm + 0x9CC); int all = 0, twice = 0, own = 0, due = 0, days = 1, np = 0; unsigned char** pp = tbl_vec(9, &np); static unsigned char seen[1 << 16]; memset(seen, 0, sizeof seen);
    for (int pass = 0, k = 0; pass < 2; pass++) { if (pass) { days = due / 150 + 1; if (days > 28) days = 28; if (cd + days > 362) days = 362 - cd; }
        for (int* nd = (int*)L[1]; nd; nd = (int*)nd[2]) { int* e = (int*)nd[0]; if (!e) break; int id = e[0]; if (!pass) { all++; if (id < 0 || id >= np || id >= (int)sizeof seen * 8) continue; if (seen[id >> 3] >> (id & 7) & 1) { e[0] = -1; twice++; continue; } seen[id >> 3] |= 1 << (id & 7); }
            if (id < 0 || id >= np || e[0] < 0) continue; short *ed = (short*)(e + 4), *ey = ed + 1; if (*ed >= 0 && *ey == cy && *ed >= cd) continue; unsigned char *P = pp[id], *C = P ? *(unsigned char**)(P + 0x34) : 0; if (C && club_human(C)) { if (!pass) own++; *ed = *ey = -1; continue; }
            if (!pass) { due++; continue; } int in = days > 1 ? (int)((long long)k * days / due) : 0; k++; if (in > 0) { *ed = (short)(cd + in); *ey = (short)cy; } else *ed = *ey = -1; } }
    g_ps_lgen++;   /* speed_pass.inc looks at the list anew */
    logf_("TRDATE the transfer manager's date was %d/%d, today is %d/%d: brought up to date | offers: %d with a day to come, %d waiting, %d overdue, decided within %d days | men on their way out: %d entries, %d of them double, %d at clubs run by a person, %d others leave within %d days", was, wy, cd, cy, kept, wait, late, span, all, twice, own, due, days < 1 ? 1 : days); }
__attribute__((force_align_arg_pointer)) static void __fastcall tds_run(void* c, void* edx, unsigned char* date, int slot) { unsigned char* tm = *(unsigned char**)VA(0xFA25A4); int s = slot & 255;
    if (tm && date && s < 3 && *(short*)(tm + 0x97B) > 0) { int a = tds_day(*(short*)(tm + 0x97B), *(short*)(tm + 0x979)), b = tds_day(*(short*)(date + 2), *(short*)date); if (a < b || (a == b && tm[0x97E] < s)) { g_tds_n++; tds_fix(tm, date, s); } }
    g_tds_go(c, edx, date, slot); }
static void transdate_install(void) { static const unsigned char s[8] = { 0x83, 0xEC, 0x14, 0x53, 0x8B, 0x5C, 0x24, 0x1C }; if (!g_ini[0] || !GetPrivateProfileIntA("feature", "transfer_date", 1, g_ini)) { logf_("transfer date: stock"); return; }
    g_tds_go = (tds_fn)detour(0x3A9BC0, s, 8, (void*)tds_run, "the transfer manager's date (0x7A9BC0)"); }

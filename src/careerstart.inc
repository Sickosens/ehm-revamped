/* ---- careerstart.inc (v2.77): no trades before the first day of a career.
   With leagues whose season begins in July the engine plays the weeks up to the chosen start (June 30 to August 11) while it makes the career, before anybody can say which club he takes. Our desk and star trades worked in those weeks:
   Ottawa sent Ullmark to Philadelphia for Bonk, a first and a second on July 4, and the person found Bonk on his team on day one (28 Dec 2026). The rosters of the database are the rosters of the first day.
   Nobody = none of the 30 places for persons is taken. A person on vacation, without a club or in a network game takes his place, so nothing changes in a running career. [trades] before_start=1 brings the old way back */
static int g_cs_on = 1, g_cs_n;
static int cs_nobody(void) { static int seen = -1; if (!g_cs_on || !g_exe_base) return 0; if (seen == g_day_seq) return 0; if (!ev_db()) return 0; typedef unsigned char* (__stdcall *hum_fn)(int); for (int i = 0; i < 30; i++) { unsigned char* h = ((hum_fn)VA(0x4BAAD0))(i); if (h && readable(h, 0x84) && h[0x80]) { seen = g_day_seq; return 0; } } return 1; }
/* the engine's judge of a deal (dv_wrap): a trade between two clubs is refused, whoever thought of it. Contracts (other types) are not touched */
static int cs_refuses(void* o) { unsigned char* q = o; if (!q || !readable(q, 0x54) || q[0x34] != 7 || !cs_nobody()) return 0; if (g_log && g_cs_n++ < 5) fprintf(g_log, "CAREERSTART day %d: clubs %d and %d may not trade before the career begins\n", g_doy, *(int*)(q + 0x1C), *(int*)(q + 0x20)); return 1; }

/* ---- the leagues (dirty2, out/dirty2/LEAGUES.md) ---- [dirty] leagues=1; 0 = every league like the NHL
   scrum  scrums compared with the NHL, per cent. Nobody counts scrums: ESTIMATE
   pen    of 100 scrums between ordinary men that end with a penalty: ESTIMATE    ten = of 100 of those with ten minutes on top: ESTIMATE
   dirty  dirty acts compared with the NHL, per cent: ESTIMATE
   susp   suspensions per 1,000 games: NHL and SHL published, QMJHL from half of a published list, others ESTIMATE    len = length compared with the NHL, per cent
   How many penalties a league has in all is not decided here: what this file adds is taken out of the engine's own (pest.inc) */
enum { LGF_TEN = 1, LGF_COLLEGE = 2, LGF_JUNIOR = 4 };
typedef struct { short uid; const char* name; short scrum, pen, ten, dirty, susp, len; unsigned char fl; } dylgt_t;
static const dylgt_t DLG[] = {
  { 11000, "NHL",            100, 17, 10, 100, 14, 100, 0 },
  { 11004, "AHL",            115, 18, 10, 120, 22, 100, 0 },
  { 11005, "ECHL",           130, 20, 12, 145, 45, 100, 0 },
  { 11129, "SPHL",           135, 20, 12, 155, 50, 100, 0 },
  { 11009, "KHL",             75, 20, 14,  85, 35,  80, LGF_TEN },
  { 11003, "SHL",             70, 22, 15,  85, 85,  85, LGF_TEN },
  { 11001, "Liiga",           65, 21, 15,  80, 60,  80, LGF_TEN },
  { 11014, "National League", 65, 21, 15,  80, 55,  80, LGF_TEN },
  { 11010, "DEL",             75, 21, 15,  90, 45,  85, LGF_TEN },
  { 11011, "Czech Extraliga", 75, 21, 15,  90, 45,  85, LGF_TEN },
  { 11019, "Slovak Extraliga",80, 21, 15,  95, 45,  85, LGF_TEN },
  { 11015, "ICE Hockey League",80,21, 15,  95, 45,  85, LGF_TEN },
  { 11065, "EIHL",           105, 20, 12, 115, 45,  90, 0 },
  { 11020, "HockeyAllsvenskan",70,22, 15,  90, 70,  85, LGF_TEN },
  { 11091, "VHL",             80, 20, 14,  95, 35,  80, LGF_TEN },
  { 11002, "Mestis",          75, 21, 15,  90, 45,  80, LGF_TEN },
  { 11007, "OHL",            110, 21, 12, 115, 70, 110, LGF_JUNIOR },
  { 11006, "WHL",            120, 21, 12, 125, 70, 110, LGF_JUNIOR },
  { 11008, "QMJHL",          105, 21, 12, 110, 80, 100, LGF_JUNIOR },
  { 11119, "USHL",           110, 21, 12, 115, 50, 100, LGF_JUNIOR },
  { 11123, "NAHL",           120, 21, 12, 120, 50, 100, LGF_JUNIOR },
  { 11121, "BCHL",           100, 21, 12, 110, 50, 100, LGF_JUNIOR },
  { 11120, "AJHL",           115, 21, 12, 115, 55, 100, LGF_JUNIOR },
  { 11029, "NCAA",            70, 22,  6,  85, 30,  70, LGF_COLLEGE },
  { 0,     "other",           80, 20, 12,  90, 40,  85, 0 } };
#define DLG_N ((int)(sizeof DLG / sizeof *DLG))
static int g_dy_leagues = 1;
static int dy_lgi(int uid) { switch (uid) { case 11012: case 11021: case 11022: case 11023: case 11131: case 11132: case 11133: uid = 11029; break; } for (int i = 0; i < DLG_N - 1; i++) if (DLG[i].uid == uid) return i; return DLG_N - 1; }
static const dylgt_t* dy_lg(int uid) { return &DLG[g_dy_leagues ? dy_lgi(uid) : 0]; }
/* counts for the log */
typedef struct { unsigned games, scrums, even, extra, ten, acts, susp, fine; } dycnt_t; static dycnt_t g_dycnt[sizeof DLG / sizeof *DLG];
static dycnt_t* dy_cnt(int comp) { return &g_dycnt[dy_lgi(comp_uid_by_index(comp))]; }
static void dy_cntlog(void) { for (int i = 0; i < DLG_N; i++) { dycnt_t* n = &g_dycnt[i]; if (n->games) { double G = n->games; fprintf(g_log, "DIRTYLEAGUE %s games=%u scrums=%.2f minors each=%.3f one minor=%.3f with ten=%.3f dirty plays=%.2f suspended=%u fined=%u per 1000 games=%.0f\n", DLG[i].name, n->games, n->scrums / G, n->even / G, n->extra / G, n->ten / G, n->acts / G, n->susp, n->fine, n->susp * 1000 / G); } } }

/* hotgame.inc: how hot a match is before the puck drops, the stars who wanted out, and the man a bench goes after */
typedef struct { int set, hot, rv, ret[2], retk[2]; } hg_t;      /* hot 0..100; rv the rivalry in it; ret[s] = person on side s whose old club is the other side, retk how much they mind */
static const hg_t* hg_of(void* eng); static double hg_scrum(void* eng); static int hg_target(void* eng, int sd), hg_opening(void* eng); static void hg_make(hg_t* h, unsigned char* e, int c0, int c1), hg_begin(void* eng), hg_lines(void* eng), hg_note(void* eng, int kind), hg_end(void* eng);
static double hg_blood(void* eng), hg_nudge(void* eng, void* by, void* on); static int hg_hits(void* eng, int sd); static int hg_why(void* eng, char (*o)[80], int max);
static int hg_onice(unsigned char* e, int sd, int slot); static void hg_hit(void* eng, int sd, int slot);
static int g_hg_on = 1, g_hg_pct = 100;

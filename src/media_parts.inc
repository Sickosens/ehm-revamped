/* ---- media_parts.inc: the parts of the media module behind the power rankings: when they work, and their share of the side file ---- */
static void md_more_reset(void) { dl_reset(); mp_reset(); mock_reset(); }
static void md_more_get(FILE* f, int day) { (void)day; dl_get(f, day); mp_get(f); mock_get(f); }
static int md_more_put(FILE* f) { return dl_put(f) && mp_put(f) && mock_put(f); }
static void md_more_daily(int day, int doy, int year) { mp_daily(day); dl_daily(day, doy, year); mock_daily(day, doy, year); }

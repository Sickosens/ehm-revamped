/* the timed names of speed_daily.inc are plain functions again */
#undef fin_daily
#undef clause_seed
#undef signed_scan
#undef frenzy_daily
#undef roles_daily
#undef adv_daily
#undef camp_daily
#undef systems_daily
#undef junior_daily
#undef develop_daily
#undef relations_daily
#undef staffrole_ui_daily
#undef staffrole_daily
#undef protect_daily
#undef office_daily
#undef fm_daily
#undef pc_daily
#undef td_daily
#undef ag_daily
#undef ash_daily
#undef staffadvice_daily
#undef styles_daily
#undef scouts_daily
#undef top_daily
#undef usage_daily
#undef reinjury_daily
#undef stories_daily
#undef minds_daily
#undef recap_daily
#undef coachmind_daily
#undef photos_daily
#undef crashlog_daily
#undef statlog_daily
#undef fightstat_daily
#undef dirty_daily
static unsigned g_ix_gen;   /* speed_index.inc: the mod may have moved or made people, its index is made again */
__attribute__((used)) static void __cdecl daily_timed(void) { unsigned long long t = dp_q(); daily_tick(); g_ix_gen++; g_dp_all += dp_q() - t; }

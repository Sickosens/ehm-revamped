/* A GM looks for men who suit his club (out/GMSENSE_MAP.md). The log of 2027-28 (v1.77): one man differs by 0.54 between the 32 clubs in how well he suits them (style_player, -1..1), and the men they signed, bought or
   claimed suited their new club hardly better than any other: +0.04, +0.07, +0.05. The style was in the value of a trade and at 1 to 3 percent elsewhere, but not in the choice whom to call, where chance was larger.
   Here are only the weights; styles.inc says what the style is and how a man fits. Skill comes first: one point of the choice is one point of ability, and a perfect fit is worth two or three. The draft is left alone: there 5 percent
   already move a man two or three places. [gm] fit_sense=1, 0 = the weights of before. Log: GSFIT, one line for every man who comes to an NHL club */
static int g_sns_on;
double style_player(unsigned char* club, unsigned char* P, int* known);
static double sns_w(double was, double now) { return g_sns_on ? now : was; }
/* what the fit adds, 0 with the switch off */
static double sns_fit(unsigned char* club, unsigned char* P, double most) { return g_sns_on ? most * style_player(club, P, 0) : 0; }
static void sns_note(const char* how, unsigned char* club, unsigned char* P) { static int n; if (!g_sns_on || !g_log || !club || !P || n++ >= 1500) return; int known = 0; double f = style_player(club, P, &known); if (known) fprintf(g_log, "GSFIT %s pid=%d club=%d fit=%+.2f\n", how, *(int*)(P + 8), *(int*)(club + 8), f); }
static void gmsense_install(void) { g_sns_on = g_ini[0] && GetPrivateProfileIntA("gm", "fit_sense", 1, g_ini) != 0; logf_("GMs look for men who suit the club: %s", g_sns_on ? "on" : "off"); }

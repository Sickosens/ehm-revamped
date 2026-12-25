/* ---- media_tabs.inc: the tabs of the Media page beside the power rankings ---- */
#include "mediadraft_ui.inc"
#include "mediapred_ui.inc"
#include "mediamock_ui.inc"
static const char* mpg_tabname(int t) { switch (t) { case MT_POWER: return "Power Rankings"; case MT_PRED: return "Predictions"; case MT_DRAFT: return "Draft Rankings"; case MT_MOCK: return "Mock Drafts"; } return 0; }
static void mpg_other(int tab, int x, int y, int w, int h) { if (tab == MT_DRAFT) dz_draft(x, y, w, h); else if (tab == MT_PRED) pz_pred(x, y, w, h); else if (tab == MT_MOCK) pz_mock(x, y, w, h); }
static int mpg_oclick(int k, int v) { if (g_mpg.tab == MT_DRAFT) return dz_click(k, v); if (g_mpg.tab == MT_PRED || g_mpg.tab == MT_MOCK) return pz_click(k, v); return 0; }

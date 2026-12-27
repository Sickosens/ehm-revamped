/* tradeview.inc: "Add To Trade" opens the list of players on the contract view (play test P29, out/CAMP1_MAP.md).
   0x54E3D0 opens a club's roster. Data slot 7 is the view (bits 1 general, 2 contract, 4, 0x4000 ...), slot 0x2E says that it was opened to add a man to a trade (event 0x7E4 and its neighbour). The own club opened on the view used last,
   and every drawing keeps the view for the next time (0x550C18): so Roster Management came up in the trade, and a view chosen there would have come up on the roster page.
   Now: contract view the first time; if he picks another one there, that one from then on (this session); the roster page keeps its own view, sorting and filter. The two pages of the own club only (0x800, 0x1000, 0x10000) are not remembered. [ui] trade_contract_view=1 */
#define TPV_BITS 0x3D83Fu
#define TPV_OWN 0x11800u
static int g_tpv_on, g_tpv_up; static unsigned g_tpv = 2; static void *g_tpv_put0, *g_tpv_set0, *g_tpv_set1, *g_tpv_pref0;
static int tpv_trade(void) { return g_tpv_on && pcd_alone() && (qv_get(0x2E) & 255) == 1; }
/* 0x54EA54: slot 0x2E is written, slot 7 stands already */
SEP_HOOK static void __fastcall tpv_put(void* sm, void* edx, int slot, int v, int z) { int a[3] = { slot, v, z }; (void)edx; su_call(g_tpv_put0, (int)sm, 0, 3, a); if (slot == 0x2E && v == 1 && g_tpv_on && pcd_alone()) qv_put(7, (int)(((unsigned)qv_get(7) & ~TPV_BITS) | g_tpv)); }
/* 0x56A9D0, 0x56AA68: he has picked a view from the menu */
static void tpv_pick(int slot, int v) { unsigned b = (unsigned)v & TPV_BITS; if (slot == 7 && b && !(b & TPV_OWN) && tpv_trade()) g_tpv = b; }
SEP_HOOK static void __fastcall tpv_seta(void* sm, void* edx, int slot, int v, int z) { int a[3] = { slot, v, z }; (void)edx; su_call(g_tpv_set0, (int)sm, 0, 3, a); tpv_pick(slot, v); }
SEP_HOOK static void __fastcall tpv_setb(void* sm, void* edx, int slot, int v, int z) { int a[3] = { slot, v, z }; (void)edx; su_call(g_tpv_set1, (int)sm, 0, 3, a); tpv_pick(slot, v); }
/* 0x550C18: where the drawing keeps view, sorting and filter for the next time. In a trade: a copy that nobody reads */
SEP_HOOK static void* __fastcall tpv_pref(void* hm, void* edx, int who) { (void)edx; unsigned char* p = (unsigned char*)su_call(g_tpv_pref0, (int)hm, 0, 1, &who); static unsigned char own[0x40]; if (!p || !readable(p, 0x20) || !tpv_trade()) return p; memcpy(own, p, 0x20); return own; }
static void tradeview_install(void) { if (!g_ini[0] || !GetPrivateProfileIntA("ui", "trade_contract_view", 1, g_ini)) { logf_("add to trade: view used last, stock"); return; } static const struct { unsigned at, to; void* f; void** was; } S[4] = { { 0x54EA54, 0xC6C140, (void*)tpv_put, &g_tpv_put0 }, { 0x56A9D0, 0xC6C140, (void*)tpv_seta, &g_tpv_set0 }, { 0x56AA68, 0xC6C140, (void*)tpv_setb, &g_tpv_set1 }, { 0x550C18, 0x6F02A0, (void*)tpv_pref, &g_tpv_pref0 } };
    for (int i = 0; i < 4; i++) { unsigned char* q = VA(S[i].at); if (q[0] != 0xE8 || q + 5 + *(int*)(q + 1) != VA(S[i].to)) { logf_("add to trade: call 0x%X differs, stock", S[i].at); return; } }
    int n = 0; for (int i = 0; i < 4; i++) n += qo_callfront(S[i].at, S[i].f, S[i].was, "add to trade: view") != 0; g_tpv_on = g_tpv_up = n == 4; logf_("add to trade: contract view, %d of 4 places", n); }

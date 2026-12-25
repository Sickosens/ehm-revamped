/* ---- room for the filler players in the tables by person and by player record ----
   At a new career 0x4BACE0 puts 0x947 (2375) virtual players (person +0x80 = 2, each with a player record) at the END of the people and of the player records, for clubs that
   are short of men. The two counts the engine sizes its tables by (0x4B4750 people, 0x4B4790 player records) leave them out, but many functions index the tables with whatever
   person they are given: a filler's row lies behind the block. Nothing grows during a career; every filler has such numbers from the first day.
   Here each of these blocks gets TB_M more rows, set to what an unused row holds. The counts do not change, so saves are written and read exactly as before; a filler's row
   starts empty again after a load (the stock game read whatever lay there). No setting: it only makes the blocks larger. */
#define TB_M 4096
enum { TB_NEW, TB_ZAL };                                                                   /* 0xCDD84F(bytes), 0xBE7770(ecx bytes, edx 1 = zeroed) */
enum { TBF_ZERO, TBF_CTOR, TBF_FF, TBF_FF28, TBF_DATE, TBF_CLUB, TBF_RIGHTS, TBF_LAST };   /* what an unused row holds */
typedef struct { unsigned va; unsigned char kind, fill; unsigned short row; unsigned ctor; } tb_site;
static const tb_site TB_S[] = {
    { 0x976292, TB_NEW, TBF_CTOR, 0x1C, 0x9758C0 }, { 0x9781A8, TB_NEW, TBF_CTOR, 0x1C, 0x9758C0 },   /* [0xFA2C18] season counters, by player record: new career, load */
    { 0x9762F4, TB_NEW, TBF_CTOR, 1, 0x9758F0 },                                                      /* [0xFA2C14] one byte each, new career only */
    { 0x976363, TB_NEW, TBF_CTOR, 0xC, 0x975800 }, { 0x978341, TB_NEW, TBF_CTOR, 0xC, 0x975800 },     /* [0xFD7E58] by player record */
    { 0x9763AE, TB_NEW, TBF_CTOR, 0x34, 0x975900 }, { 0x9782CA, TB_NEW, TBF_CTOR, 0x34, 0x975900 },   /* [0xFA2C20] contracts, by person */
    { 0x97616F, TB_NEW, TBF_CTOR, 0x30, 0x975840 }, { 0x9766B5, TB_NEW, TBF_CTOR, 0x30, 0x975840 }, { 0x9783FF, TB_NEW, TBF_CTOR, 0x30, 0x975840 },   /* [0xFA25B4] draft, by person */
    { 0x79C379, TB_ZAL, TBF_ZERO, 10, 0 },                                                            /* [0xFA25A4]+0x998 transfer flags, by person */
    { 0x7962C3, TB_ZAL, TBF_ZERO, 8, 0 }, { 0x79AA40, TB_ZAL, TBF_ZERO, 8, 0 },                       /* +0xC948, by player record: load, new */
    { 0x4D62C1, TB_ZAL, TBF_CLUB, 0x2C, 0 }, { 0x4D9D63, TB_ZAL, TBF_CLUB, 0x2C, 0 },
    { 0x8D675A, TB_ZAL, TBF_FF28, 0x2C, 0 }, { 0x8D6573, TB_ZAL, TBF_FF28, 0x2C, 0 },
    { 0x940E57, TB_ZAL, TBF_FF, 0x1C, 0 }, { 0x9411CD, TB_ZAL, TBF_FF, 0x1C, 0 },
    { 0x6EA180, TB_ZAL, TBF_DATE, 6, 0 }, { 0x743F3D, TB_ZAL, TBF_RIGHTS, 0x44, 0 }, { 0x74D40C, TB_ZAL, TBF_LAST, 0x18, 0 },
    { 0x69ABB6, TB_ZAL, TBF_ZERO, 1, 0 }, { 0x6F1703, TB_ZAL, TBF_ZERO, 8, 0 }, { 0x98E892, TB_ZAL, TBF_ZERO, 8, 0 },
    /* the same tables when a save is loaded: the number of rows comes from the file there, so these four were missed. After a load a filler's row of the season table [PSM+0x30] was whatever lay behind the block:
       0x749550 read through it on 23 Dec 2026, 01:57 */
    { 0x74B09E, TB_ZAL, TBF_RIGHTS, 0x44, 0 }, { 0x74D768, TB_ZAL, TBF_LAST, 0x18, 0 }, { 0x69AD30, TB_ZAL, TBF_ZERO, 1, 0 }, { 0x6F1B26, TB_ZAL, TBF_ZERO, 8, 0 } };
#define TB_SN (sizeof TB_S / sizeof TB_S[0])
static unsigned g_tb_n; typedef void* (__cdecl *tb_new_fn)(unsigned); typedef void* (__fastcall *tb_zal_fn)(unsigned, int); typedef void (__fastcall *tb_ctor_fn)(void*);
static const tb_site* tb_find(void* ret) { unsigned va = (unsigned)((unsigned char*)ret - (unsigned char*)g_exe_base) + 0x400000 - 5; for (unsigned i = 0; i < TB_SN; i++) if (TB_S[i].va == va) return &TB_S[i]; return 0; }
static void tb_fill(const tb_site* s, unsigned char* p) { for (int i = 0; i < TB_M; i++, p += s->row) {
        if (s->fill == TBF_CTOR) { memset(p, 0, s->row); ((tb_ctor_fn)VA(s->ctor))(p); continue; }
        memset(p, s->fill == TBF_FF || s->fill == TBF_FF28 ? 0xFF : 0, s->row);
        switch (s->fill) { case TBF_FF28: p[0x28] = 0; break; case TBF_DATE: memcpy(p + 1, VA(0xFDA046), 5); break; case TBF_RIGHTS: memset(p + 4, 0xFF, 0x24); p[0] = 0xFE; p[1] = 0xFF; break;   /* 0x744000 */
            case TBF_LAST: memset(p, 0xFF, 0x14); break;                                          /* 0x74D450 */
            case TBF_CLUB: memcpy(p, VA(0xFDA046), 5); memset(p + 0xC, 0xFF, 9); p[6] = p[8] = 0x10; p[7] = p[9] = 0x27; memset(p + 0x18, 0xFF, 8); memset(p + 0x24, 0xFF, 4); p[0x28] = 0x32; break; } } }   /* 0x4D9E37 */
/* a size that is not a whole number of rows, or an unknown caller: the engine's own call, nothing added */
static int tb_ok(const tb_site* s, unsigned n) { return s && n && n < 0x20000000 && n % s->row == 0; }
static __attribute__((noinline)) void* __cdecl tb_new(unsigned n) { const tb_site* s = tb_find(__builtin_return_address(0)); tb_new_fn f = (tb_new_fn)VA(0xCDD84F); if (!tb_ok(s, n)) return f(n); unsigned char* p = f(n + TB_M * s->row); if (p) { tb_fill(s, p + n); g_tb_n++; } return p; }
static __attribute__((noinline)) void* __fastcall tb_zal(unsigned n, int z) { const tb_site* s = tb_find(__builtin_return_address(0)); tb_zal_fn f = (tb_zal_fn)VA(0xBE7770); if (!tb_ok(s, n)) return f(n, z); unsigned char* p = f(n + TB_M * s->row, z); if (p) { tb_fill(s, p + n); g_tb_n++; } return p; }
static void tables_install(void) { int ok = 0; if (!g_exe_base) return; for (unsigned i = 0; i < TB_SN; i++) ok += patch_call((unsigned char*)g_exe_base, TB_S[i].va - 0x400000, TB_S[i].kind == TB_NEW ? 0x8DD84F : 0x7E7770, TB_S[i].kind == TB_NEW ? (void*)tb_new : (void*)tb_zal, "table with room for filler players");
    logf_("tables with room for filler players: %d of %d", ok, (int)TB_SN); }

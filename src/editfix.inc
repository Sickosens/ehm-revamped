/* ---- edit fields that write into a dead stack frame (out/UIFIX145_MAP.md) ----
   An edit field (item flag 8) copies its text to an address it was given (item +0x54) after every key: 0xC97BE0, 0xC86C79. The day field of "Go on Vacation" is given a LOCAL buffer of the function that
   builds the screen (0x50CE04). That function is long over when a key comes, so the text lands somewhere in the stack of whoever runs now. In the stock game the place happens to be unused; with one more
   function between the main loop and 0xC7FB40 it is the return address of 0xC806A0: "1" made 0x..C7FC5E into 0x..C70031.
   The screen reads the text from the field itself, so nobody needs the copy. Before the keys are looked at (0xC86AA0, every time from 0xC7FB40) such addresses are set to 0, which both writers test for.
   Dead = on this stack, below the place where the main loop called the input function. An address above it belongs to a function that is still waiting (its window runs its own main loop) and stays. */
static unsigned g_ef_base, g_ef_cut; static int g_ef_nl; static void* g_ef_go;
static int ef_loop(unsigned r) { return r == (unsigned)(uintptr_t)VA(0xC6949E) || r == (unsigned)(uintptr_t)VA(0xC6974D) || r == (unsigned)(uintptr_t)VA(0xC6A911); }
/* every hook in front of 0xC7FB40 says where the main loop called it */
#define EF_MARK() do { unsigned* ef_f = (unsigned*)__builtin_frame_address(0); if (ef_loop(ef_f[1])) g_ef_base = (unsigned)(uintptr_t)(ef_f + 1); } while (0)
void nb_look(unsigned char* s);   /* playui.inc */
static void __fastcall __attribute__((force_align_arg_pointer)) ef_guard(unsigned char* s) { unsigned* f = (unsigned*)__builtin_frame_address(0); if (ef_loop(f[5])) g_ef_base = (unsigned)(uintptr_t)(f + 5);       /* own return address, three registers of 0xC7FB40, its return address */
    static unsigned char* s0; static int n0; static unsigned k; int n = *(short*)(s + 0x3905B2); if (n > 0 && n <= 2000 && g_ef_base > (unsigned)(uintptr_t)f && (s != s0 || n != n0 || *VA(0xFD8AC0) || *(int*)VA(0xFD8AD4) || *VA(0xFD80F6) || !(++k & 31))) { s0 = s; n0 = n;
        for (int i = 0; i < n; i++) { unsigned char* q = s + 0x169930 + i * 0x468; if (!(q[0xC] & 8)) continue; unsigned p = *(unsigned*)(q + 0x54); if (p && p < g_ef_base && g_ef_base - p < 0x40000) { *(unsigned*)(q + 0x54) = 0; g_ef_cut++; if (g_log && g_ef_nl++ < 40) fprintf(g_log, "EDITFIX field %d wrote to the stack %u bytes below the main loop: stopped\n", i, g_ef_base - p); } } }
    nb_look(s); ((void (__fastcall*)(unsigned char*))g_ef_go)(s); }
static void editfix_install(void) { static const unsigned char sg[6] = { 0x81, 0xEC, 0x3C, 0x01, 0, 0 }; if (VA(0xC69499)[0] != 0xE8 || VA(0xC69748)[0] != 0xE8 || VA(0xC6A90C)[0] != 0xE8) { logf_("edit fields: engine differs, no guard"); return; } g_ef_go = detour(0x886AA0, sg, 6, (void*)ef_guard, "edit fields: no text into a dead stack frame (0xC86AA0)"); logf_("edit fields: guard %s", g_ef_go ? "on" : "off"); }

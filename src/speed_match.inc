/* Sim speed, part "match": 0xAD9560, the distance on the ice (whole number, up to 4095). Every pass, shot, stick check and puck step of a detailed game asks for it: 11% of the time of such a
   game (sampled in the test harness). The engine finds the square root bit by bit in 90 instructions that each wait for the one before; one SSE instruction gives the same number.
   Same for every possible sum: all 2^32 sums were compared with the engine's own code (bench/speed159/n/iq2.c). ECX and EDX in, EAX out, nothing on the stack; ECX, EDX and flags are lost as before, xmm0 is kept
   because the engine's compiler may count on it. ini [speed] match=1 */
static int g_sm_board;
__attribute__((naked, used)) static void sm_dist(void) { __asm__ volatile(
    "subl $20,%esp\n\t movups %xmm0,(%esp)\n\t imull %edx,%edx\n\t imull %ecx,%ecx\n\t addl %edx,%ecx\n\t cmpl $0x1000000,%ecx\n\t jae 1f\n\t xorps %xmm0,%xmm0\n\t cvtsi2ss %ecx,%xmm0\n\t sqrtss %xmm0,%xmm0\n\t cvttss2si %xmm0,%eax\n\t"
    "movups (%esp),%xmm0\n\t addl $20,%esp\n\t ret\n1:\n\t movl $4095,%eax\n\t movups (%esp),%xmm0\n\t addl $20,%esp\n\t ret"); }
/* 0x8DFC20, one role of a tactic board: 120 positions (without / with the puck, 12 zones, 5 spots), each asked with 0x8E27B0, for 64 roles before every match. They depend on the role word and the six tactic
   settings only (speed_days.inc keeps single positions by the same key), so the 120 are kept together and copied. The first time the engine fills them itself; what it wrote is kept if it showed no error. [speed] match=1 */
#define SM_ROWS 4096
/* no SSE register is touched: whoever called the engine may count on them */
#define SM_NOSSE SD_NOFP
static inline void sm_copy(unsigned* to, const unsigned* from) { int c = 120; __asm__ volatile("rep movsl" : "+D"(to), "+S"(from), "+c"(c) :: "memory"); }
static struct sm_row { unsigned k0, k1; int ok; unsigned v[120]; } *g_sm_r; static struct { struct sm_row* r; unsigned k0, k1; unsigned* to; unsigned char was; int cmp; } g_sm_p; static unsigned char* g_sm_err; SH_USED void *g_sm_loop, *g_sm_end, *g_sm_end2; static unsigned g_sm_n[3];
SH_USED SM_NOSSE int __cdecl sm_role(unsigned char* o, int slot, unsigned* to, const unsigned char* tac) { g_sm_p.r = 0; if ((slot & 255) > 63) return 0; unsigned k0 = *(unsigned short*)(o + 0x1C2 + 2 * (slot & 255)) | (unsigned)tac[0x12] << 16 | (unsigned)tac[0x13] << 24, k1 = *(const unsigned*)(tac + 0x14), h = (k0 * 2654435761u) ^ (k1 * 2246822519u); h = (h ^ h >> 15) & (SM_ROWS - 1);
    struct sm_row* r = &g_sm_r[h]; to -= 60; g_sm_n[0]++; int hit = r->ok && r->k0 == k0 && r->k1 == k1; if (hit && !g_sh_verify) { sm_copy(to, r->v); return 1; }
    g_sm_n[1]++; g_sm_p.r = r; g_sm_p.k0 = k0; g_sm_p.k1 = k1; g_sm_p.to = to; g_sm_p.cmp = hit; g_sm_p.was = *g_sm_err; *g_sm_err = 1; return 0; }
SH_USED SM_NOSSE void __cdecl sm_role_end(void) { struct sm_row* r = g_sm_p.r; if (!r) return; g_sm_p.r = 0; if (!*g_sm_err) return; *g_sm_err = g_sm_p.was; if (g_sm_p.cmp && memcmp(r->v, g_sm_p.to, 480)) { g_sm_n[2]++; sh_note("tactic board", (int)g_sm_p.k0, (int)g_sm_p.k1); } r->k0 = g_sm_p.k0; r->k1 = g_sm_p.k1; sm_copy(r->v, g_sm_p.to); r->ok = 1; }
__attribute__((naked)) static void sm_role_stub(void) { __asm__ volatile("movl 0x24(%esp),%eax\n\t pushl %eax\n\t pushl %edi\n\t pushl %ecx\n\t pushl %ebx\n\t call _sm_role\n\t addl $16,%esp\n\t testl %eax,%eax\n\t je 1f\n\t movl %ebx,%esi\n\t jmp *_g_sm_end\n1:\n\t movl 0x2c(%esp),%ecx\n\t jmp *_g_sm_loop"); }   /* 0x8DFCB8, eight bytes of nothing before the loop */
__attribute__((naked)) static void sm_end_stub(void) { __asm__ volatile("call _sm_role_end\n\t movb $0,0x4ba20(%esi)\n\t jmp *_g_sm_end2"); }   /* 0x8DFD51 */
static int sm_board_install(void) { static const unsigned char a[16] = { 0x0F,0x1F,0x84,0,0,0,0,0,0x66,0x89,0x6C,0x24,0x18,0x33,0xDB,0x8B }, z[9] = { 0xC6,0x86,0x20,0xBA,0x04,0,0,0xB0,0x01 }, k[9] = { 0x55,0x8D,0x44,0x24,0x34,0x66,0x89,0x5C,0x24 };
    unsigned char *t = VA(0x8DFCB8), *u = VA(0x8DFD51); if (memcmp(t, a, 16) || memcmp(u, z, 9) || memcmp(VA(0x8DFCD0), k, 9)) return 0; g_sm_r = calloc(SM_ROWS, sizeof *g_sm_r); if (!g_sm_r) return 0; g_sm_err = VA(0xFD80F6); g_sm_loop = VA(0x8DFCC0); g_sm_end = VA(0x8DFD51); g_sm_end2 = VA(0x8DFD58);
    if (!sh_jmp(u, (void*)sm_end_stub, 7)) return 0; return sh_jmp(t, (void*)sm_role_stub, 8); }
#include "speed_plan.inc"   /* the way of a skater: [speed] match_plan, match_boards */
#include "speed_game.inc"   /* lines, somebody in the way, steps: [speed] match_lines, match_near, match_copy, match_notes */
#include "speed_spot.inc"   /* where to meet the puck: [speed] match_spot */
static void speed_match_install(void) {
    speed_plan_install(); speed_game_install(); speed_spot_install();
    g_rc_touch = g_ini[0] ? GetPrivateProfileIntA("speed", "touch", 1, g_ini) != 0 : 1;   /* readable() in ehm_modern.c */
    if (!g_ini[0] || !GetPrivateProfileIntA("speed", "match", 1, g_ini)) { logf_("speed match: off"); return; }
    static const unsigned char a[16] = { 0x0F,0xAF,0xD2,0x0F,0xAF,0xC9,0x56,0x57,0x8D,0x04,0x11,0x3D,0x00,0x00,0x40,0x00 }, z[14] = { 0x3B,0xD1,0x5F,0x0F,0x42,0xC6,0xD1,0xE8,0x5E,0xC3,0xCC,0xCC,0xCC,0xCC };
    unsigned char* t = VA(0xAD9560); int ok = !memcmp(t, a, 16) && !memcmp(VA(0xAD96A2), z, 14) && sh_jmp(t, (void*)sm_dist, 6); g_sm_board = sm_board_install(); logf_("speed match: distance on the ice %d, tactic boards %d", ok, g_sm_board); }

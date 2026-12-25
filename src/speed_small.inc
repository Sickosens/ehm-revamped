/* Sim speed, part "small": 0x4C0B60, the age of a person today (+ 0x9EE9C0), asked millions of times a day by searches, contracts and offers. The engine makes two one-time-initialiser
   checks, two copies of the date and three calls for a subtraction of two years: 84 instructions, here 25. Used when the engine is in its normal state (its date object is the plain one,
   both initialisers have run); otherwise the engine's function.
   ini [speed] small=1, verify=0 (1: both versions run, differences are logged, the engine's answer counts) */
SH_USED void *g_ss_age; SH_USED const unsigned *g_ss_dvt, *g_ss_i1, *g_ss_i2; SH_USED const unsigned char *g_ss_dsw; SH_USED const unsigned char *g_ss_date; SH_USED unsigned g_ss_plain;
__attribute__((naked, used)) static void ss_age(void) { __asm__ volatile(
    "testl %ecx,%ecx\n\t jz 9f\n\t movl _g_ss_dvt,%eax\n\t movl (%eax),%eax\n\t cmpl _g_ss_plain,%eax\n\t jne 9f\n\t movl _g_ss_dsw,%eax\n\t cmpb $0,(%eax)\n\t jne 9f\n\t movl _g_ss_i1,%eax\n\t cmpl $0x076C001F,(%eax)\n\t jne 9f\n\t movl _g_ss_i2,%eax\n\t cmpl $0x076C001F,(%eax)\n\t jne 9f\n\t"
    "cmpl $0x076C001F,0x50(%ecx)\n\t je 1f\n\t movl _g_ss_date,%edx\n\t movzbl 2(%edx),%eax\n\t subb 0x52(%ecx),%al\n\t movw 0x50(%ecx),%cx\n\t cmpw (%edx),%cx\n\t jle 2f\n\t decb %al\n2:\n\t ret\n1:\n\t xorl %eax,%eax\n\t ret\n9:\n\t jmp *_g_ss_age"); }
/* verify: the new answer, then the engine's; the engine's counts */
SH_USED void __cdecl ss_diff(const unsigned* a) { unsigned char fx[512] __attribute__((aligned(16))); if ((a[0] & 255) == (a[1] & 255)) return; __asm__ volatile("fxsave %0" : "=m"(fx)); sh_note("age", (int)(a[0] & 255), (int)(a[1] & 255)); __asm__ volatile("fxrstor %0" :: "m"(fx)); }
__attribute__((naked)) static void ss_age_v(void) { __asm__ volatile("pushl %ecx\n\t call _ss_age\n\t xchgl %eax,(%esp)\n\t movl %eax,%ecx\n\t call *_g_ss_age\n\t pushl %eax\n\t pushl %esp\n\t call _ss_diff\n\t addl $4,%esp\n\t popl %eax\n\t popl %ecx\n\t ret"); }
static void speed_small_install(void) {
    if (!g_ini[0] || !g_sh_db || !GetPrivateProfileIntA("speed", "small", 1, g_ini)) { logf_("speed small: off"); return; }
    g_ss_dvt = (unsigned*)VA(0xFD9690); g_ss_plain = (unsigned)VA(0xD56114); g_ss_dsw = VA(0xFD96F9); g_ss_i1 = (unsigned*)VA(0x17225EC); g_ss_i2 = (unsigned*)VA(0x1724204); g_ss_date = VA(0xFDA046);
    static const unsigned char s1[6] = { 0x83,0xEC,0x10,0x56,0x8B,0xF1 }, k1[8] = { 0x8A,0x5F,0x02,0x2A,0xD8,0x0F,0xB7,0xCA }; int a = 0, v = g_sh_verify;
    if (!memcmp(VA(0x9EEA1D), k1, 8)) { g_ss_age = detour(0xC0B60, s1, 6, v ? (void*)ss_age_v : (void*)ss_age, "speed: age (0x4C0B60)"); a = g_ss_age != 0; }
    logf_("speed small: age %d%s", a, v ? ", VERIFY" : ""); }

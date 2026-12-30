/* Coaching roles on screen (STAFFROLE_UI_MAP.md). Uses staffrole_api.h only; needs roles_ui.inc (rui_str, rui_cat, rui_item_t), clauses.inc (hash3, contract bytes) and retain.inc.
   Two things are kept apart: his POSITION (Assistant Coach, Associate Coach = second in command, Goaltending, Development, Skills, Video Coach) and the DUTIES he runs
   (power play, penalty kill, forwards, defence). Title = position + duties: "Assistant Coach (PP)", "Associate Coach (PP, PK)"; an interim head coach is "Interim Head Coach".
   1. Titles wherever the game prints the job of a person: Personnel list, profile, staff search, coach report window, draft room staff tree, scouting export; every club.
   2. A coach of the human's club has "Position" and "Duties" in the game's own person menu (Actions button; right click on his name). The head coach has "Duties".
   3. Contract offer to an assistant coach: rows "Position" and "Duties" (dropdowns; one duty or two that go together), "Salary For This Role", his interest with the reason. The choice travels in two free
      bytes of the contract record (+0xF2 / +0xF3, players only use them with a no-trade clause), which the game saves and clauses.inc copies; it takes effect when
      he has signed. When he decides, sr_accept has a say as well (ui_accept=1).
   4. Profile of a coach, table "Description": position and duties, what he is best at, influence and results at his club, interest in joining the human's club.
   Old values of the API (primary = power play coach ...) are read as an assistant coach with that duty.
   [staffroles] ui=1, ui_accept=1 */
#define SU_EV_ROLE 0xBF5     /* free numbers inside the engine's own range of person commands (0xBB8..0xC0B); no compare with them exists in the exe */
#define SU_EV_DUTY 0xBF6
#define SU_EV_OFFER 0xBF7
#define SU_V_HEAD 20         /* values of SU_EV_ROLE beside the positions */
#define SU_V_END 21
static int g_su_on, g_su_accept = 1; static unsigned g_su_log;
static void *g_su_job, *g_su_cell, *g_su_menu_t, *g_su_click_t, *g_su_tabdel, *g_su_con_back; static char g_su_txt[4][64]; static int g_su_ti;
static int g_su_pend[32], g_su_pn;
/* call an engine function: ecx, edx, n stack arguments (a[0] = the first). Works whoever cleans the stack. */
int __cdecl su_call(void* fn, int ecx, int edx, int n, const int* a);
__asm__(".text\n\t.globl _su_call\n_su_call:\n\t pushl %ebp\n\t movl %esp,%ebp\n\t pushl %ebx\n\t pushl %esi\n\t pushl %edi\n\t movl 24(%ebp),%esi\n\t movl 20(%ebp),%ebx\n"
    "1:\t testl %ebx,%ebx\n\t jz 2f\n\t decl %ebx\n\t pushl (%esi,%ebx,4)\n\t jmp 1b\n2:\t movl 12(%ebp),%ecx\n\t movl 16(%ebp),%edx\n\t call *8(%ebp)\n\t leal -12(%ebp),%esp\n\t popl %edi\n\t popl %esi\n\t popl %ebx\n\t popl %ebp\n\t ret\n");
#define SU_SM ((int)VA(0xFDD130))
static int su_data(int slot) { return su_call(VA(0xC6BEE0), SU_SM, 0, 1, &slot); }
static int su_color(unsigned va) { return *(unsigned short*)VA(va); }
static int su_role_ok(int r) { return r >= 0 && r < SR_N; }
/* positions 0..5 and duties 1..4 (0 = none), in an offer also 5..8 = two duties that go together; code = position << 4 | duty */
static const signed char SU_POS[6] = { -1, SR_ASSOCIATE, SR_GOALIES, SR_DEVELOPMENT, SR_SKILLS, SR_VIDEO }, SU_DUT[5] = { -1, SR_PP, SR_PK, SR_FORWARDS, SR_DEFENCE };
#define SU_CORE (SR_BIT(SR_PP) | SR_BIT(SR_PK) | SR_BIT(SR_FORWARDS) | SR_BIT(SR_DEFENCE))
static const char *const SU_LONG[6] = { "Assistant Coach", "Associate Coach", "Goaltending Coach", "Development Coach", "Skills Coach", "Video Coach" }, *const SU_BRIEF[6] = { "Ast.Coach", "Assoc.Coach", "G.Coach", "Dev.Coach", "Skills Coach", "Video Coach" };
static const char *const SU_DUTY[5] = { "None", "Power Play", "Penalty Kill", "Forwards", "Defense" }, *const SU_TAG[5] = { "", "PP", "PK", "F", "D" };
static const char *const SU_PAIR[4] = { "Defense and Penalty Kill", "Forwards and Power Play", "Defense and Power Play", "Forwards and Penalty Kill" };
static const unsigned char SU_PAIRD[4][2] = { { 4, 2 }, { 3, 1 }, { 4, 1 }, { 3, 2 } };
/* the k-th duty (0 or 1) of an entry as an API role, -1 = none */
static int su_drole(int i, int k) { return i > 4 && i < 9 ? SU_DUT[SU_PAIRD[i - 5][k]] : !k && i > 0 && i < 5 ? SU_DUT[i] : -1; }
static int su_dmask(int i) { int a = su_drole(i, 0), b = su_drole(i, 1); return (a >= 0 ? SR_BIT(a) : 0) | (b >= 0 ? SR_BIT(b) : 0); }
static int su_posidx(int r) { for (int i = 1; i < 6; i++) if (SU_POS[i] == r) return i; return 0; }
static int su_dutidx(int r) { for (int i = 1; i < 5; i++) if (SU_DUT[i] == r) return i; return 0; }
static const char* su_label(int r) { int d = su_dutidx(r); return d ? SU_DUTY[d] : SU_LONG[su_posidx(r)]; }
/* his position, from the title role; an associate is one even if an older record shows another title */
static int su_posof(unsigned char* P) { int i = su_posidx(sr_primary(P)); return i ? i : sr_duties(P) & SR_BIT(SR_ASSOCIATE) ? 1 : 0; }
/* the duty he knows most about among those he runs, 0 = none */
static int su_dutof(unsigned char* P) { int m = sr_duties(P), b = 0; double bs = -1; for (int i = 1; i < 5; i++) if (m >> SU_DUT[i] & 1) { double x = sr_skill(P, SU_DUT[i]); if (x > bs) { bs = x; b = i; } } return b; }
/* the API role that stands for a code in sr_wage / sr_accept, -1 = plain assistant; of two duties the one he is better at */
static int su_role(unsigned char* P, int code) { int p = SU_POS[code >> 4], a = su_drole(code & 15, 0), b = su_drole(code & 15, 1); return p >= 0 ? p : b >= 0 && sr_skill(P, b) > sr_skill(P, a) ? b : a; }
static const char* su_fit(double s) { return s >= 0.85 ? "outstanding" : s >= 0.70 ? "very good" : s >= 0.55 ? "good" : s >= 0.40 ? "fair" : s >= 0.25 ? "weak" : "poor"; }
static int su_person(unsigned char* P) { if (!P || (unsigned)P < 0x10000 || !readable(P, 0x84)) return 0; return find_by_id(9, *(int*)(P + 8)) == P; }
static unsigned char* su_club(unsigned char* P) { unsigned char* c = *(unsigned char**)(P + 0x34); return c && readable(c, 0x258) ? c : 0; }
/* the club run by the person at this screen, 0 = none */
static unsigned char* su_mine(void) { int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return 0; unsigned char* me = *(unsigned char**)(VA(0xFDD90C) + u * 0x690); if (!me || !readable(me, 0x84)) return 0;
    unsigned char* c = su_club(me); return c && *(unsigned char**)(c + 0x9C) == me && club_human(c) ? c : 0; }
/* ---- the role agreed in the contract: +0xF3 = 0xC0 | (position * 9 + duty), +0xF2 = +0xF3 ^ 0xA5. Two older forms are still read (^ 0x5A): 0xC0 | position << 3 | duty, and 0xA0 | role (15 = none) ---- */
static int su_tag(unsigned char* c) { if (!c) return -1; int v = c[0xF3], k = c[0xF2] ^ v; if (k == 0xA5 && v >= 0xC0) { v &= 63; return v < 54 ? v / 9 << 4 | v % 9 : -1; } if (k != 0x5A) return -1; if ((v & 0xF0) == 0xA0) { v &= 15; return v >= SR_N ? 0 : su_posidx(v) << 4 | su_dutidx(v); } if (v < 0xC0) return -1; v &= 63; return (v >> 3) < 6 && (v & 7) < 5 ? v >> 3 << 4 | (v & 7) : -1; }
static void su_settag(unsigned char* c, int code) { c[0xF3] = (unsigned char)(0xC0 | ((code >> 4) * 9 + (code & 15))); c[0xF2] = (unsigned char)(c[0xF3] ^ 0xA5); }
/* one man per single job: whoever did it before gives it up. An associate who loses the title is an assistant coach again and keeps his duties */
static void su_vacate(unsigned char* club, int r, unsigned char* P) { if (r < 0 || (r != SR_ASSOCIATE && sr_slots(club, r) > 1)) return;
    for (int k = -1; k < 5; k++) { unsigned char* h = *(unsigned char**)(club + (k < 0 ? 0xA4 : 0x1D8 + 4 * k)); if (!h || h == P || !su_person(h) || su_club(h) != club) continue; int m = sr_duties(h), p = sr_primary(h); if (m >> r & 1) sr_assign(h, club, m & ~SR_BIT(r), su_posidx(p) && p != r ? p : -1); } }
static void su_sync(unsigned char* P) { unsigned char* club = su_club(P); if (!club || P[0x77] != 8 || !club_human(club)) return; unsigned char* c = main_contract(P); if (!c || !readable(c, 0xFC)) return;
    int r = su_tag(c); if (r < 0 || *(int*)(c + 4) != *(int*)(club + 8)) return; c[0xF2] = c[0xF3] = 0;
    int p = SU_POS[r >> 4], d = su_dmask(r & 15), m = d ? (sr_duties(P) & SU_CORE) | d : 0;   /* a man who stays keeps the duties he had, unless the offer said "None" */
    su_vacate(club, p, P); su_vacate(club, su_drole(r & 15, 0), P); su_vacate(club, su_drole(r & 15, 1), P); sr_assign(P, club, p >= 0 ? m | SR_BIT(p) : m, p);
    if (g_log && g_su_log++ < 200) fprintf(g_log, "SRUI signed pid=%d club=%d position=%d duty=%d\n", *(int*)(P + 8), *(int*)(club + 8), r >> 4, r & 15); }
/* once a day (daily_tick): the men who were offered a role; once a week, and first after a start, everybody at the human's clubs */
void staffrole_ui_daily(void) { static int n; if (!g_su_on || !sr_on()) return;
    if (n++ % 7 == 0) { int k = 0; unsigned char** v = tbl_vec(9, &k); for (int i = 0; v && i < k; i++) { unsigned char* P = v[i]; if (P && P[0x77] == 8 && *(void**)(P + 0x34)) su_sync(P); } return; }
    for (int i = 0; i < g_su_pn; i++) { unsigned char* P = find_by_id(9, g_su_pend[i]); if (P && readable(P, 0x84)) su_sync(P); } }
static void su_note(int pid) { for (int i = 0; i < g_su_pn; i++) if (g_su_pend[i] == pid) return; if (g_su_pn == 32) { memmove(g_su_pend, g_su_pend + 1, sizeof(int) * 31); g_su_pn = 31; } g_su_pend[g_su_pn++] = pid; }
/* ---- 1. titles ---- */
/* head coach until somebody is found. The API answers it when it has the query (define SR_HAS_INTERIM in staffrole_api.h), else the club record of staffrole.inc */
static int su_interim(unsigned char* P) { unsigned char* c = su_club(P); if (!c || (P[0x77] != 7 && P[0x77] != 8)) return 0;
#ifdef SR_HAS_INTERIM
    return sr_interim(P) != 0;
#elif !defined SR_NO_INTERIM
    if (P[0x77] != 7 || *(unsigned char**)(c + 0xA4) != P) return 0; src_t* s = src_rec(*(int*)(c + 8), 0); return s && s->v.interim > 0 && s->v.interim == *(int*)(P + 8);
#else
    return 0;
#endif
}
/* THE title of a coach, for every file that prints one. 0 = not a head or assistant coach (out is empty), 1 = plain "Head Coach" / "Assistant Coach", 2 = something more */
int sr_title_text(unsigned char* P, char* out, int n, int brief) { if (n > 0) out[0] = 0; if (n < 2 || !su_person(P) || (P[0x77] != 7 && P[0x77] != 8)) return 0; int on = sr_on() && su_club(P);
    if (on && su_interim(P)) { rui_cat(out, 0, n, brief ? "Int.Head Coach" : "Interim Head Coach"); return 2; } if (P[0x77] == 7) { rui_cat(out, 0, n, "Head Coach"); return 1; }
    int pos = on ? su_posof(P) : 0, m = on ? sr_duties(P) & SU_CORE : 0, k = rui_cat(out, 0, n, (brief ? SU_BRIEF : SU_LONG)[pos]), c = 0; for (int i = 1; i < 5; i++) if (m >> SU_DUT[i] & 1) { k = rui_cat(out, k, n, c++ ? ", " : " ("); k = rui_cat(out, k, n, SU_TAG[i]); } if (c) rui_cat(out, k, n, ")"); return pos || c ? 2 : 1; }
/* the one job that says most about him, as sr_primary did before: goalies, development, skills, video; else his best duty; else associate; -1 = none */
int sr_main_role(unsigned char* P) { if (!sr_on() || !su_person(P) || P[0x77] != 8) return -1; int i = su_posof(P), d = su_dutof(P); return i > 1 ? SU_POS[i] : d ? SU_DUT[d] : SU_POS[i]; }
static int su_width(void) { int u = *(short*)VA(0xFEA26C); unsigned char* scr = u < 0 || u >= 30 ? 0 : *(unsigned char**)(VA(0xFDD934) + u * 0x690); return scr ? *(int*)(scr + 0x391944) : 1920; }
/* the text is used as a format by the engine: it gets its own copy without markup characters */
static int sc2_text(unsigned char* P, const char* stock, char* o, int n, int brief), sc2_contract(int row, unsigned char* E, unsigned char* F);   /* scouting2.inc */
__attribute__((used)) const char* __cdecl su_push(unsigned char* P, int brief, const char* stock) { char t[64]; if (!g_su_on || !P || !su_person(P)) return stock; if (P[0x77] == 8) su_sync(P); if (!dept_text(P, t, sizeof t, brief == 1) && !(brief && sc2_text(P, stock, t, sizeof t, su_width() < 1500)) && sr_title_text(P, t, sizeof t, brief == 1) < 2) return stock;
    if (brief == 2 && strlen(t) > 18 && su_width() < 1500 && !dept_text(P, t, sizeof t, 1)) sr_title_text(P, t, sizeof t, 1);   /* narrow job column */
    char* d = g_su_txt[g_su_ti++ & 3]; int n = 0; for (const char* s = t; *s && n < 63; s++) if (*s != '%' && *s != '<' && *s != '{') d[n++] = *s; d[n] = 0; return d; }
/* these replace the 5-byte "push text" of the inlined job name code: leave the text on the stack and go on (eax, ecx, edx are free there) */
static const char *g_su_long, *g_su_brief, *g_su_head, *g_su_headb;
#define SU_PUSH(name, who, brief, stock) __attribute__((naked)) static void name(void) { __asm__ volatile("pushl %0\n\t pushl $" #brief "\n\t pushl " who "\n\t call _su_push\n\t addl $12,%%esp\n\t xchgl %%eax,(%%esp)\n\t jmp *%%eax\n\t" :: "m"(stock)); }
SU_PUSH(su_push_ebp, "%%ebp", 0, g_su_long)
SU_PUSH(su_push_edi, "%%edi", 0, g_su_long)
SU_PUSH(su_push_ebx, "%%ebx", 0, g_su_long)
SU_PUSH(su_push_row, "_su_rowp", 0, g_su_long)
SU_PUSH(su_push_cell, "_su_rowp", 2, g_su_long)
SU_PUSH(su_push_rowb, "_su_rowp", 1, g_su_brief)
/* the same for "Head Coach" */
SU_PUSH(su_head_ebp, "%%ebp", 0, g_su_head)
SU_PUSH(su_head_edi, "%%edi", 0, g_su_head)
SU_PUSH(su_head_ebx, "%%ebx", 0, g_su_head)
SU_PUSH(su_head_row, "_su_rowp", 0, g_su_head)
SU_PUSH(su_head_cell, "_su_rowp", 2, g_su_head)
SU_PUSH(su_head_rowb, "_su_rowp", 1, g_su_headb)
__attribute__((used)) unsigned char* su_rowp;   /* the person of the job cell being drawn by 0x531910 (which gets only the job number) */
/* Personnel list 0x562A70: esi = person, [esp+0x28] of the caller = the club shown. A national team's list shows the national job: stock. */
__attribute__((used)) void __cdecl su_setrow(unsigned char* P, unsigned char* club) { su_rowp = P && club && readable(P, 0x84) && *(unsigned char**)(P + 0x34) == club ? P : 0; }
__attribute__((naked)) static void su_cell_club(void) { __asm__ volatile("pushl %%ecx\n\t pushl %%edx\n\t pushl 0x40(%%esp)\n\t pushl %%esi\n\t call _su_setrow\n\t addl $8,%%esp\n\t popl %%edx\n\t popl %%ecx\n\t jmp *%0\n\t" :: "m"(g_su_cell)); }
__attribute__((naked)) static void su_cell_edi(void) { __asm__ volatile("movl %%edi,_su_rowp\n\t jmp *%0\n\t" :: "m"(g_su_cell)); }
__attribute__((naked)) static void su_cell_none(void) { __asm__ volatile("movl $0,_su_rowp\n\t jmp *%0\n\t" :: "m"(g_su_cell)); }
/* get_staff_job 0x9EA000, its call of the name function: edi = person, dl = short form; cdecl */
__attribute__((naked)) static void su_job_stub(void) { __asm__ volatile("pushl %%ecx\n\t pushl %%edx\n\t movzbl %%dl,%%eax\n\t pushl $0\n\t pushl %%eax\n\t pushl %%edi\n\t call _su_push\n\t addl $12,%%esp\n\t popl %%edx\n\t popl %%ecx\n\t testl %%eax,%%eax\n\t jz 1f\n\t ret\n1:\t jmp *%0\n\t" :: "m"(g_su_job)); }
/* ---- 2. person menu ---- */
static int g_stp_on, stp_ask(int tab);      /* staffpage.inc */
#define SU_V_PAGE 24
static int su_item(int menu, const char* text, int ev, int val, int mark, int val2) { int a[5] = { ev, val, mark, val2, 0 }; return su_call(VA(0xC79260), menu, (int)text, 5, a) & 0xFFFF; }
static int su_sub(int menu, const char* text) { int it = su_item(menu, text, 0, 0, 0, 0); return it == 0xFFFF ? -1 : (short)su_call(VA(0xC79140), it, 0, 0, 0); }
/* jobs that clubs of this league do not have are not offered, unless he does one already */
static int su_has(unsigned char* P, unsigned char* club, int r) { return sr_slots(club, r) > 0 || (su_club(P) == club && (sr_duties(P) >> r & 1)); }
/* the engine wants room for 100 letters or more, with less it puts up the error box "get_staff_name() : invalid parameters" (0x9F0046) */
static void su_name(unsigned char* P, char* b, int n) { char t[204]; int a[2] = { 200, 1 }; memset(t, 0, sizeof t); if (n < 1) return; su_call(VA(0x9F0000), (int)P, (int)t, 2, a); t[200] = 0; snprintf(b, n, "%s", t); }
static int su_line(char* b, int cap, unsigned char* P, unsigned char* club, int r) { char nm[200]; unsigned char* h = sr_coach(club, r); int k = rui_cat(b, 0, cap, su_label(r)); k = rui_cat(b, k, cap, "  -  "); k = rui_cat(b, k, cap, su_fit(sr_skill(P, r)));
    if (h == P || (su_club(P) == club && (sr_duties(P) >> r & 1))) return k; if (h && su_person(h)) { su_name(h, nm, sizeof nm); nm[40] = 0; k = rui_cat(b, k, cap, ", now "); return rui_cat(b, k, cap, nm); } return rui_cat(b, k, cap, ", vacant"); }
static int mt_menu(int ret, unsigned char* P, int menu), mt_click(int i, unsigned char* P);      /* minutes.inc */
__attribute__((used)) int __cdecl su_menu(int ret, unsigned char* P, int menu) { if (g_su_on && (short)menu != -1 && P && readable(P, 0x84) && *(void**)(P + 0x24)) ret = mt_menu(ret, P, menu); if (g_su_on && (short)menu != -1) { ret = afs_menu(ret, P, menu); int q = dept_menu(ret, P, menu); if (q >= 0) return q; } if (!g_su_on || (short)menu == -1 || !sr_on() || !su_person(P) || (P[0x77] != 8 && P[0x77] != 7)) return ret; unsigned char* club = su_mine(); if (club && su_club(P) != club && g_stp_on) { su_item(menu & 0xFFFF, "Find a Coach", SU_EV_ROLE, SU_V_PAGE + 1, 0, (int)P); return 1; } if (!club || su_club(P) != club) return ret;
    su_sync(P); char b[160]; int m = sr_duties(P), pos = su_posof(P), asst = P[0x77] == 8, s; menu &= 0xFFFF; if (ret) su_call(VA(0xC79200), menu, 0, 0, 0);
#ifdef SR_HAS_INTERIM
    if (sr_can_name_head(P)) su_item(menu, "Name Head Coach", SU_EV_ROLE, SU_V_HEAD, 0, (int)P); if (sr_interim(P)) su_item(menu, "End Interim", SU_EV_ROLE, SU_V_END, 0, (int)P);
#endif
    if (g_stp_on) { su_item(menu, "Position And Duties", SU_EV_ROLE, SU_V_PAGE, 0, (int)P); su_item(menu, "Find a Coach", SU_EV_ROLE, SU_V_PAGE + 1, 0, (int)P); return 1; }
    if (asst) { if ((s = su_sub(menu, "Position")) == -1) return ret; for (int i = 0; i < 6; i++) { if (i && !su_has(P, club, SU_POS[i])) continue; if (i) su_line(b, sizeof b, P, club, SU_POS[i]); su_item(s & 0xFFFF, i ? b : SU_LONG[0], SU_EV_ROLE, i, i == pos, (int)P); } }
    if ((s = su_sub(menu, "Duties")) == -1) return asst ? 1 : ret; for (int i = 1; i < 5; i++) { if (!su_has(P, club, SU_DUT[i])) continue; su_line(b, sizeof b, P, club, SU_DUT[i]); su_item(s & 0xFFFF, b, SU_EV_DUTY, i, m >> SU_DUT[i] & 1, (int)P); }
    return 1; }
/* 0x534AA0: ecx = person, edx = action mask, (menu, no separators) on the stack, the caller cleans. Our lines follow the vanilla ones. */
__attribute__((naked)) static void su_menu_stub(void) { __asm__ volatile("pushl %%edx\n\t pushl %%ecx\n\t pushl 16(%%esp)\n\t pushl 16(%%esp)\n\t call *%0\n\t addl $8,%%esp\n\t movzbl %%al,%%eax\n\t pushl 12(%%esp)\n\t pushl 4(%%esp)\n\t pushl %%eax\n\t call _su_menu\n\t addl $12,%%esp\n\t popl %%ecx\n\t popl %%edx\n\t ret\n\t" :: "m"(g_su_menu_t)); }
/* ---- 3. contract offer ---- */
static int su_choice(unsigned char* P, unsigned char* club, unsigned char* c); static int dept_tag(const unsigned char* c);
static unsigned char* su_offer(void) {   /* the contract being written by this human: [human list][index] + 0x97980 */
    int u = *(short*)VA(0xFEA26C); if (u < 0 || u >= 30) return 0; unsigned char* me = *(unsigned char**)(VA(0xFDD90C) + u * 0x690); unsigned char* m = *(unsigned char**)VA(0xFA2554); if (!me || !m || !readable(m, 8)) return 0;
    int i = su_call(VA(0x6EEA40), (int)me, 0, 0, 0); if (i < 0 || i >= *(int*)(m + 4)) return 0; unsigned char* r = (*(unsigned char***)m)[i]; if (!r) return 0; r += 0x97980; return readable(r, 0xFC) ? r : 0; }
static int su_wage(unsigned char* P, unsigned char* club, int r) { if (club != su_mine()) return afs_wage(P, club, r); int w = sr_wage(P, club, r); unsigned char* d = (unsigned char*)su_data(0x32); if (d && readable(d, 0xFC) && *(int*)d == *(int*)(P + 8) && *(int*)(d + 0x10) > w && *(int*)(d + 0x10) < 2000000) w = *(int*)(d + 0x10);   /* never below what he asks for */
    int top = su_data(0x3C) / 52; if (top > 0 && w > top) w = top; return w > 0 ? w : 0; }
static void su_text(int tab, int col, int row, const char* s) { int a[10] = { tab, col, row, 2, 0, 1, 3, su_color(0xFD8CC8), (int)s, 0 }; su_call(VA(0xC70030), SU_SM, 0, 10, a); }
static void su_para(int tab, int* row, const char* s) { int ct[2] = { 0, 0 }, t = (int)s; su_call(VA(0xC76060), (int)ct, 0, 1, &t); int w = su_call(VA(0x4E5A00), SU_SM, 0, 0, 0) - 0xC;
    int a[9] = { tab, 0xC, w, (int)row, 3, su_color(0xFD8CC8), 0, 0, 0 }; su_call(VA(0xC766B0), (int)ct, 0, 9, a); ++*row; su_call(VA(0xC76030), (int)ct, 0, 0, 0); }
/* what he runs now as an entry of the list: a pair if he has both, else his best duty */
static int su_dutsof(unsigned char* P) { int m = sr_duties(P), b = 0; double bs = -1; for (int i = 5; i < 9; i++) if ((m & su_dmask(i)) == su_dmask(i)) { double x = sr_skill(P, su_drole(i, 0)) + sr_skill(P, su_drole(i, 1)); if (x > bs) { bs = x; b = i; } } return b ? b : su_dutof(P); }
/* two duties in one line: name, how well he fits on average, who has them now */
static int su_line2(char* b, int cap, unsigned char* P, unsigned char* club, int i) { int k = rui_cat(b, 0, cap, SU_PAIR[i - 5]), any = 0; unsigned char* seen = 0; k = rui_cat(b, k, cap, "  -  "); k = rui_cat(b, k, cap, su_fit((sr_skill(P, su_drole(i, 0)) + sr_skill(P, su_drole(i, 1))) / 2));
    for (int j = 0; j < 2; j++) { char nm[200]; unsigned char* h = sr_coach(club, su_drole(i, j)); if (!h || h == P || h == seen || !su_person(h)) continue; su_name(h, nm, sizeof nm); nm[40] = 0; k = rui_cat(b, k, cap, any++ ? " and " : ", now "); k = rui_cat(b, k, cap, nm); seen = h; } return k; }
/* what the offer says now: chosen by the human, else what he is at this club */
static int su_choice(unsigned char* P, unsigned char* club, unsigned char* c) { int t = su_tag(c); return t >= 0 ? t : su_club(P) == club && P[0x77] == 8 ? su_posof(P) << 4 | su_dutsof(P) : 0; }
static int amr_row(int row, int tab, unsigned char* P, unsigned char* club, int* room), amr_pick(int v); static void amr_after(void);     /* asstroom.inc */
/* one row with a dropdown: entry 0 is the plain one, the others say how well he fits and who has the job; the closed box shows the name only */
static void su_drop(int tab, int row, const char* head, unsigned char* P, unsigned char* club, int duty, int cur) { static const unsigned char ORD[9] = { 0, 5, 6, 7, 8, 1, 2, 3, 4 }; char b[200]; rui_item_t it[9]; memset(it, 0, sizeof it); int n = 0, sel = 0; su_text(tab, 0, row, head);
    for (int j = 0; j < (duty ? 9 : 6); j++) { int i = duty ? ORD[j] : j, r1 = duty ? su_drole(i, 0) : SU_POS[i], r2 = duty ? su_drole(i, 1) : -1; if (i && i != cur && (!su_has(P, club, r1) || (r2 >= 0 && !su_has(P, club, r2)))) continue;
        int k = !i || i == cur ? rui_cat(b, 0, sizeof b, !duty ? SU_LONG[i] : i > 4 ? SU_PAIR[i - 5] : SU_DUTY[i]) : r2 >= 0 ? su_line2(b, sizeof b, P, club, i) : su_line(b, sizeof b, P, club, r1); if (i == cur) sel = n; rui_str(&it[n].str, b, k); it[n].ev = SU_EV_OFFER; it[n++].val = (duty ? 0x200 : 0x100) | i; }
    int a[5] = { row, n, (int)it, sel, 0 }; su_call(VA(0xC7B6C0), tab, 1, 5, a); for (int i = 0; i < n; i++) su_call(VA(0x41E6D0), (int)&it[i].str, 0, 0, 0); }
/* P264: what the page offers now, a week: the first new year. +0x10 is written when the offer goes out */
static int su_offered(const unsigned char* c) { int w = *(const int*)(c + 0x14 + (su_data(0x23) ? 4 : 0)); return w > 0 ? w : *(const int*)(c + 0x10); }
/* 0x5A4E13 in the "Basic" page 0x5A2830: E = its esp ([+0x18] contract, [+0x24] table, [+0xA0] job, [+0x12] seasons), F = its ebp ([+8] person); returns the next free row */
__attribute__((used)) int __cdecl su_contract(int row, unsigned char* E, unsigned char* F) { if (g_su_on) { row = sc2_contract(row, E, F); row = afs_contract(row, E, F, 0); int q = dept_contract(row, E, F); if (q >= 0) return q; }
    if (!g_su_on || E[0xA0] != 8 || !sr_on()) return row; unsigned char *P = *(unsigned char**)(F + 8), *c = *(unsigned char**)(E + 0x18), *club = su_mine(); int tab = *(int*)(E + 0x24) & 0xFFFF;
    if (!club || !su_person(P) || !c || !readable(c, 0xFC) || *(int*)(c + 4) != *(int*)(club + 8) || su_data(0x30)) return row;
    int u = *(short*)VA(0xFEA26C); unsigned char* scr = *(unsigned char**)(VA(0xFDD934) + u * 0x690); int h = scr ? *(int*)(scr + 0x391948) : 0x300, room = (h - 1 - 0xCD) / 23 - row - ((signed char)E[0x12] + 6);   /* rows left for us once the wages, total and bonus are drawn */
    if (room < 1) return row; club = afs_target(P, club);
    int code = su_choice(P, club, c), pick = su_role(P, code); char b[200];
    su_drop(tab, row++, "Position", P, club, 0, code >> 4); if (room >= 2) su_drop(tab, row++, "Duties", P, club, 1, code & 15);
    room -= 2; row = amr_row(row, tab, P, club, &room); room += 2; if (pick < 0) return row;
    if (room >= 3) { int m = (int)(sr_least(P, club, su_wage(P, club, pick)) * 52); char t[200]; int a[3] = { (int)t, sizeof t, 0x22 }; t[0] = 0; su_call(VA(0x428FF0), (int)&m, 0, 3, a); t[60] = 0; int k = rui_cat(b, 0, sizeof b, t); rui_cat(b, k, sizeof b, " a year"); su_text(tab, 0, row, "Salary For This Role"); su_text(tab, 1, row, b); row++; }
    if (room >= 5) { char why[120]; why[0] = 0; int pc = sr_accept(P, club, pick, su_offered(c), why, sizeof why); why[sizeof why - 1] = 0; int k = rui_cat(b, 0, sizeof b, pc >= 80 ? "He is very keen on this role." : pc >= 60 ? "He is interested in this role." : pc >= 40 ? "He is undecided about this role." : pc >= 20 ? "He has little interest in this role." : "He does not want this role.");
        if (why[0]) { k = rui_cat(b, k, sizeof b, " "); rui_cat(b, k, sizeof b, why); } su_para(tab, &row, b); }
    return row; }
__attribute__((naked)) static void su_con_stub(void) { __asm__ volatile("movl %%esp,%%ecx\n\t pushl %%ebp\n\t pushl %%ecx\n\t pushl %%eax\n\t call _su_contract\n\t addl $12,%%esp\n\t incl %%eax\n\t movl %%edi,%%ecx\n\t movl %%eax,0xc(%%esp)\n\t jmp *%0\n\t" :: "m"(g_su_con_back)); }
static int su_pick(int v) { if ((v >> 8) == 6) return amr_pick(v); if ((v >> 8) == 5) return afs_pick(v); if ((v >> 8) == 3 || (v >> 8) == 4) return dept_pick(v); unsigned char *c = su_offer(), *club = su_mine(); unsigned char* P = c ? find_by_id(9, *(int*)c) : 0; if (!P || !club || *(int*)(c + 4) != *(int*)(club + 8) || (signed char)su_data(0x2C) != 8) return 0;
    club = afs_target(P, club); int code = su_choice(P, club, c), i = v & 0xFF; if ((v >> 8) == 1 && i < 6) code = i << 4 | (code & 15); else if ((v >> 8) == 2 && i < 9) code = (code & 0xF0) | i; else return 0; su_settag(c, code); su_note(*(int*)(P + 8)); int r = su_role(P, code);
    if (su_role_ok(r)) { int w = su_wage(P, club, r); if (w > 0) { *(int*)(c + 0x10) = w; for (int i = 0; i < 10; i++) if (!i || *(int*)(c + 0x14 + i * 4) > 0) *(int*)(c + 0x14 + i * 4) = w; } }   /* the engine's own "wage" handler writes the same fields */
    return 1; }
/* the first line of the page: the engine's "has no interest in negotiating terms" (0x5A3BDD, made at 0x5A3BE7 for everybody without a demand it likes) stood over our own "He is interested in this role" (P113). With a role chosen our line under it says what he thinks. Same arguments as 0xC5E210: buffer, format, name */
static void* __cdecl __attribute__((force_align_arg_pointer)) su_firstline(void* buf, const char* fmt, void* name) { typedef void* (__cdecl *say_fn)(void*, const char*, ...); if ((fmt == (const char*)VA(0xD76CD0) || fmt == (const char*)VA(0xD76AF4)) && g_su_on && sr_on()) { unsigned char *c = su_offer(), *club = su_mine(), *P = c ? find_by_id(9, *(int*)c) : 0; int job = (signed char)su_data(0x2C); if (P && club && su_person(P) && *(int*)(c + 4) == *(int*)(club + 8) && ((job == 9 && dept_tag(c) > 0) || (job == 8 && su_role_ok(su_role(P, su_choice(P, club, c)))))) fmt = "<%s - staff name> listens. What he thinks of the role you offer stands below."; }
    return ((say_fn)VA(0xC5E210))(buf, fmt, name); }
/* he answers an offer (0x6B7421): an offer that names a role must also interest him as a coach. If not, he sees it as a poor offer and the engine turns it down with its own news. */
typedef void (__fastcall *su_eval_fn)(void*, void*, unsigned char*);
/* "He is interested in this role", his own number offered, and four days later he rejected without a word (Cervenka, P116): after our yes the engine still weighed the money and its own idea of the club (0x6B9478 and on: 95% of his demand, or 85% with an interest over 3.15). Now an offer that suits him and pays what the job is worth
   counts as his full demand there; a better offer of another club still wins. Every no comes with a letter that says why. [staff_roles] keep_word=1. Log SRUI */
static void so_send(unsigned char* h, unsigned char* P, const char* head, const char* body);   /* stories.inc */ static int g_su_word = 1; static void* g_su_good[8]; static int g_su_club; static int g_su_gn; static struct { int pid, cid, on; char nm[48], why[120]; } g_su_why;
static void su_agrees(void* o) { if (g_su_word && g_su_gn < 8) g_su_good[g_su_gn++] = o, g_su_club = *(int*)((char*)o + 4); }
static void su_no(unsigned char* P, unsigned char* club, const char* why) { if (!g_su_word || !P || !club) return; g_su_why.pid = *(int*)(P + 8); g_su_why.cid = *(int*)(club + 8); g_su_why.on = 1; snprintf(g_su_why.why, sizeof g_su_why.why, "%s", why && why[0] ? why : "He is not convinced yet."); g_su_why.nm[0] = 0; name_ascii(P, g_su_why.nm, sizeof g_su_why.nm); }
double su_lift(void* rec, double ratio, double mul) {  for (int i = 0; i < g_su_gn; i++) if (g_su_good[i] == rec && fabs(ratio) > 1e-9 && ratio * mul < 1.02) { if (g_log && g_su_log++ < 200) fprintf(g_log, "SRUI keeps his word pid=%d club=%d: the engine had %.2f of his demand\n", *(int*)rec, *(int*)((char*)rec + 4), ratio * mul); return 1.02 / ratio; } return mul; }   /* fa.inc, fa_prefA */
static int se_fair(unsigned char* P, unsigned char* club, int weekly);   /* staffend.inc */
static void __fastcall su_eval(void* cm, void* edx, unsigned char* P) { g_su_gn = 0; g_su_why.on = 0; unsigned char* rec = 0; int keep[13], ids[2] = { 0, 0 };
    if (g_su_on && g_su_accept && sr_on() && su_person(P) && *(void**)(P + 0x2C)) for (int u = 0; u < 30 && !rec; u++) { unsigned char* me = *(unsigned char**)(VA(0xFDD90C) + u * 0x690); if (!me || !readable(me, 0x84)) continue; unsigned char* club = su_club(me);
        if (!club || !club_human(club) || *(unsigned char**)(club + 0x9C) != me) continue; ids[0] = *(int*)(P + 8); ids[1] = *(int*)(club + 8); unsigned char* o = (unsigned char*)su_call(VA(0x6B6390), (int)cm, 0, 2, ids);
        if (!o || !readable(o, 0x11C)) continue; if (dept_answer(P, club, o) == 0) { rec = o; memcpy(keep, o + 8, 52); for (int i = 0; i < 13; i++) *(int*)(o + 8 + i * 4) /= 10; } if (o[0x10C] != 8) { if (su_club(P) == club && o[0x10C] == P[0x77] && se_fair(P, club, *(int*)(o + 0x10))) su_agrees(o); continue; } int r = su_tag(o); if (r < 0) continue; su_note(ids[0]); r = su_role(P, r); if (!su_role_ok(r)) continue;
        char why[120]; why[0] = 0; int pc = sr_accept(P, club, r, *(int*)(o + 0x10), why, sizeof why), roll = (int)(hash3((unsigned)ids[0], (unsigned)(ids[1] * 16 + r), staff_ask()) % 100), yes = pc >= (g_su_word ? 60 : 65) || roll < pc; if (yes && pc >= 60 && *(int*)(o + 0x10) >= .97 * sr_wage(P, club, r)) su_agrees(o); if (!yes) su_no(P, club, why);
        if (g_log && g_su_log++ < 200) fprintf(g_log, "SRUI answer pid=%d club=%d role=%d chance=%d roll=%d -> %s\n", ids[0], ids[1], r, pc, roll, yes ? "engine decides" : "no");
        if (!yes) { rec = o; memcpy(keep, o + 8, 52); for (int i = 0; i < 13; i++) *(int*)(o + 8 + i * 4) /= 10; } }
    ((su_eval_fn)VA(0x6B8A40))(cm, edx, P); if (g_su_gn && !g_su_why.on) { int k_[2] = { *(int*)(P + 8), g_su_club }; unsigned char* o_ = (unsigned char*)su_call(VA(0x6B6390), (int)cm, 0, 2, k_); if (!o_ || (readable(o_, 0x11C) && o_[0xFC] == 1)) su_no(P, club_by_index(g_su_club), "He liked your offer, but another club made him a better one."); } g_su_gn = 0; dept_after();
    if (g_su_why.on && g_su_why.nm[0]) { unsigned char *C = club_by_index(g_su_why.cid), *h = C ? *(unsigned char**)(C + 0x9C) : 0; char b[430]; snprintf(b, sizeof b, "%s has thought about your offer and says no. %s", g_su_why.nm, g_su_why.why); g_su_why.on = 0; if (h && readable(h, 0x84) && *(unsigned char**)(P + 0x34) != C) { so_send(h, 0, "Your job offer", b); if (g_log) fprintf(g_log, "SRUI letter: %s\n", b); } }
    if (rec && (unsigned char*)su_call(VA(0x6B6390), (int)cm, 0, 2, ids) == rec) memcpy(rec + 8, keep, 52); }
/* ---- clicks: the common handler 0x8FDCA0 at the end of every screen's own one; ecx = item. -11 = draw the screen again ---- */
typedef int (__fastcall *su_click_fn)(int, void*);
static int su_duty(int ev, int i, unsigned char* P) { if (ev == SU_EV_ROLE && (i == SU_V_PAGE || i == SU_V_PAGE + 1)) return stp_ask(i - SU_V_PAGE); if (ev == SU_EV_ROLE && i >= 160 && P && readable(P, 0x84) && P[0x77] == 0xB) return mt_click(i, P); if (i >= 128) return afs_click(i, P); if (i >= 32) return dept_click(ev, i, P); unsigned char* club = su_mine(); if (!club || !su_person(P) || su_club(P) != club || (P[0x77] != 8 && P[0x77] != 7)) return 0; int m = sr_duties(P), p = sr_primary(P), r;
#ifdef SR_HAS_INTERIM
    if (ev == SU_EV_ROLE && i == SU_V_HEAD) return sr_can_name_head(P) ? sr_name_head(P) : 0; if (ev == SU_EV_ROLE && i == SU_V_END) return sr_interim(P) ? sr_interim_end(club) : 0;
#endif
    if (ev == SU_EV_ROLE) { if (P[0x77] != 8 || i < 0 || i > 5) return 0; r = SU_POS[i]; su_vacate(club, r, P); m &= SU_CORE; sr_assign(P, club, r >= 0 ? m | SR_BIT(r) : m, r); return 1; }
    if (i < 1 || i > 4) return 0; r = SU_DUT[i]; if (!su_posidx(p)) p = P[0x77] == 8 ? SU_POS[su_posof(P)] : -1; if (m >> r & 1) { sr_assign(P, club, m & ~SR_BIT(r), p); return 1; } su_vacate(club, r, P); sr_assign(P, club, m | SR_BIT(r), p); return 1; }
static int __fastcall su_click(int item, void* edx) { if (g_su_on && (short)item != -1) { int ev = su_call(VA(0xC6D720), SU_SM, 0, 1, &item) & 0xFFFF;
        if (ev == SU_EV_ROLE || ev == SU_EV_DUTY || ev == SU_EV_OFFER) { int v = su_call(VA(0xC70660), SU_SM, 0, 1, &item); if (sr_on()) { if (ev == SU_EV_OFFER) su_pick(v); else su_duty(ev, v, (unsigned char*)su_call(VA(0xC706A0), SU_SM, 0, 1, &item)); } return -11; } }
    { int r = ((su_click_fn)g_su_click_t)(item, edx); dept_after(); amr_after(); return r; } }
/* ---- 4. profile, table "Description" (0x510920): esi = table, edi = its last used row, ebp = person, E = its esp ([+0xEC] / [+0xF4] = top / bottom) ---- */
static int cst_profile(unsigned char* P, int row, int rows, int tab); static int sct_profile(unsigned char* P, int row, int rows, int tab); static int cmi_profile(unsigned char* P, int row, int rows, int tab);   /* styles.inc, scouts.inc */
__attribute__((used)) void __cdecl su_profile(unsigned char* P, int row, int tab, unsigned char* E) { if (!g_su_on || !su_person(P)) return; { int nr = (*(int*)(E + 0xF4) - *(int*)(E + 0xEC) - 0x23) / 23, j = P[0x77]; if (j == 9 || j == 15 || j == 4) { int st, r = dept_profile(P, row + 2, nr, tab & 0xFFFF, &st); if (!st && j != 4) sct_profile(P, r, nr, tab & 0xFFFF); return; } if (j == 5 || j == 7 || j == 16) row = cmi_profile(P, cst_profile(P, row + 2, nr, tab & 0xFFFF), nr, tab & 0xFFFF) - 2; } if (!sr_on()) return; unsigned char* np = *(unsigned char**)(P + 0x2C); if (!np || !readable(np, 0x30)) return;
    unsigned char *club = su_club(P), *me = su_mine(); int job = club ? P[0x77] : np[0x16]; if (job != 7 && job != 8 && job != 12) return; int n = (*(int*)(E + 0xF4) - *(int*)(E + 0xEC) - 0x23) / 23; char b[200]; tab &= 0xFFFF; row += 2; if (club) su_sync(P);
    int m = club && (job == 7 || job == 8) ? sr_duties(P) & SU_CORE : 0, pos = club && job == 8 ? su_posof(P) : 0, best = 0; double s[SR_N]; for (int r = 0; r < SR_N; r++) { s[r] = sr_skill(P, r); if (s[r] > s[best]) best = r; }
    if ((m || pos || (club && su_interim(P))) && row < n) { int k = rui_cat(b, 0, 110, job == 7 ? su_interim(P) ? "Interim Head Coach" : "Head Coach" : SU_LONG[pos]), c = 0; for (int i = 1; i < 5; i++) if (m >> SU_DUT[i] & 1) { k = rui_cat(b, k, 110, c++ ? ", " : ": "); k = rui_cat(b, k, 110, SU_DUTY[i]); } su_text(tab, 0, row, "Position And Duties"); su_text(tab, 2, row++, b); }
#ifdef SR_HAS_INTERIM
    { int w = 0, l = 0, o = 0, d = 0; if (club && row < n && sr_interim(P) && sr_interim_record(club, &w, &l, &o, &d)) { snprintf(b, sizeof b, "%d-%d-%d in %d day%s", w, l, o, d, d == 1 ? "" : "s"); su_text(tab, 0, row, "Interim Record"); su_text(tab, 2, row++, b); } }
#endif
    if (row < n) { int k = 0, used = 0; for (int j = 0; j < 3; j++) { int t = -1; for (int r = 0; r < SR_N; r++) if (!(used >> r & 1) && (t < 0 || s[r] > s[t])) t = r; used |= 1 << t; if (j) k = rui_cat(b, k, 110, ", "); k = rui_cat(b, k, 110, su_label(t)); k = rui_cat(b, k, 110, " ("); k = rui_cat(b, k, 110, su_fit(s[t])); k = rui_cat(b, k, 110, ")"); }
        su_text(tab, 0, row, "Best Suited To"); su_text(tab, 2, row++, b); }
    if (club && job == 8 && (pos || m)) {
        int q = m ? SU_DUT[su_dutof(P)] : SU_POS[pos]; if (row < n) { double y = sr_say(club, q); su_text(tab, 0, row, "Influence"); su_text(tab, 2, row++, y >= 0.70 ? "Head coach leaves this area to him" : y >= 0.45 ? "Head coach listens to him" : y >= 0.25 ? "Head coach hears him, but decides himself" : "Head coach rarely follows his advice"); }
        for (int i = 1; i < 6 && row < n; i++) { int r = i < 5 ? SU_DUT[i] : pos > 1 ? SU_POS[pos] : -1; if (r < 0 || (i < 5 && !(m >> r & 1)) || sr_coach(club, r) != P) continue; double e = sr_effect(club, r); char h[64]; int k = rui_cat(h, 0, sizeof h, "Work: "); rui_cat(h, k, sizeof h, su_label(r)); su_text(tab, 0, row, h);
            su_text(tab, 2, row++, e >= 0.45 ? "Among the best in the league" : e >= 0.15 ? "Better than most in the league" : e > -0.15 ? "Around the league average" : e > -0.45 ? "Below the league average" : "Among the weakest in the league"); } }
    if (me && club != me && job != 7 && row < n) { char why[120]; why[0] = 0; int pc = sr_accept(P, me, best, sr_wage(P, me, best), why, sizeof why); why[sizeof why - 1] = 0; int k = rui_cat(b, 0, 110, pc >= 60 ? "Would come as " : pc >= 35 ? "Might come as " : "Not likely to come as "); if (su_dutidx(best)) { k = rui_cat(b, k, 110, "Assistant Coach, "); } k = rui_cat(b, k, 110, su_label(best)); if (why[0]) { k = rui_cat(b, k, 110, ". "); rui_cat(b, k, 110, why); }
        su_text(tab, 0, row, "Interest In Your Team"); su_text(tab, 2, row, b); } }
__attribute__((naked)) static void su_prof_stub(void) { __asm__ volatile("pushl %%ecx\n\t leal 8(%%esp),%%eax\n\t pushl %%eax\n\t pushl %%esi\n\t pushl %%edi\n\t pushl %%ebp\n\t call _su_profile\n\t addl $16,%%esp\n\t popl %%ecx\n\t jmp *%0\n\t" :: "m"(g_su_tabdel)); }
/* "push offset text" (68 + relocated address) -> call of a stub that leaves the text on the stack */
static int su_patch_push(unsigned va, unsigned text, void* to) { unsigned char* t = VA(va); DWORD old; if (t[0] != 0x68 || *(unsigned char**)(t + 1) != VA(text) || !VirtualProtect(t, 5, PAGE_EXECUTE_READWRITE, &old)) return 0; *(int*)(t + 1) = (int)((unsigned char*)to - (t + 5)); t[0] = 0xE8; VirtualProtect(t, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), t, 5); return 1; }
static void staffrole_ui_install(void) {
    if (!g_ini[0] || !GetPrivateProfileIntA("staffroles", "ui", 1, g_ini)) { logf_("coaching roles on screen: off"); return; } g_su_accept = GetPrivateProfileIntA("staffroles", "ui_accept", 1, g_ini);
    static const unsigned char s_mk[8] = {0x53,0x57,0x8B,0x7C,0x24,0x10,0x8B,0xD7}, s_set[8] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x51,0x56}, s_click[6] = {0x55,0x8B,0xEC,0x83,0xE4,0xF8}, s_menu[6] = {0x81,0xEC,0x5C,0x03,0,0}, s_con[7] = {0x40,0x8B,0xCF,0x89,0x44,0x24,0x0C}, s_txt[4] = {0x51,0x6A,0,0x6A};
    if (memcmp(VA(0xBD6D70), s_mk, 8) || memcmp(VA(0xBD6CE0), s_set, 8) || memcmp(VA(0xC70030), s_txt, 4)) { logf_("coaching roles on screen: engine differs, skipped"); return; }
    unsigned char* e = (unsigned char*)g_exe_base; g_su_long = (const char*)VA(0xEECA68); g_su_brief = (const char*)VA(0xEECD34); g_su_head = (const char*)VA(0xD84BB4); g_su_headb = (const char*)VA(0xEECC78); g_su_cell = VA(0x531910); g_su_job = VA(0x9EA090); g_su_tabdel = VA(0x4E58F0); g_su_con_back = VA(0x5A4E1A);
    /* the click handler first: without it our menu lines and dropdown must not be shown */
    g_su_click_t = detour(0x4FDCA0, s_click, 6, (void*)su_click, "common screen handler 0x8FDCA0 (coaching role clicks)"); if (!g_su_click_t) return; g_su_on = 1;
    int k = su_patch_push(0x510EF4, 0xEECA68, (void*)su_push_ebp) + su_patch_push(0x51DA96, 0xEECA68, (void*)su_push_edi) + su_patch_push(0x575FB0, 0xEECA68, (void*)su_push_edi) + su_patch_push(0x5762FA, 0xEECA68, (void*)su_push_edi) + su_patch_push(0x965705, 0xEECA68, (void*)su_push_ebx)
        + su_patch_push(0x531A8C, 0xEECA68, (void*)su_push_cell) + su_patch_push(0x531CB9, 0xEECA68, (void*)su_push_row) + su_patch_push(0x531A75, 0xEECD34, (void*)su_push_rowb); 
    k += su_patch_push(0x510EFB, 0xD84BB4, (void*)su_head_ebp) + su_patch_push(0x51DA9D, 0xD84BB4, (void*)su_head_edi) + su_patch_push(0x575FB7, 0xD84BB4, (void*)su_head_edi) + su_patch_push(0x576301, 0xD84BB4, (void*)su_head_edi) + su_patch_push(0x96570C, 0xD84BB4, (void*)su_head_ebx)
        + su_patch_push(0x531AB6, 0xD84BB4, (void*)su_head_cell) + su_patch_push(0x531CC0, 0xD84BB4, (void*)su_head_row) + su_patch_push(0x531A9F, 0xEECC78, (void*)su_head_rowb); logf_("coaching role titles: %d of 16 places", k);
    patch_call(e, 0x16360E, 0x131910, (void*)su_cell_club, "personnel list job cell (0x56360E)"); patch_call(e, 0x16394D, 0x131910, (void*)su_cell_club, "personnel list job cell (0x56394D)");
    patch_call(e, 0x21DF83, 0x131910, (void*)su_cell_edi, "staff search job cell (0x61DF83)"); patch_call(e, 0x21DFB7, 0x131910, (void*)su_cell_none, "staff search national job cell (0x61DFB7)");
    patch_call(e, 0x5EA041, 0x5EA090, (void*)su_job_stub, "get_staff_job (0x9EA041): coaching role");
    patch_call(e, 0x1114D3, 0x0E58F0, (void*)su_prof_stub, "staff profile description rows (0x5114D3)");
    unsigned char* a = VA(0x534AA0); if (!memcmp(a, s_menu, 6)) g_su_menu_t = detour(0x134AA0, s_menu, 6, (void*)su_menu_stub, "person menu 0x534AA0 (position, duties)");
    a = VA(0x5A4E13); DWORD old; if (!memcmp(a, s_con, 7) && VirtualProtect(a, 7, PAGE_EXECUTE_READWRITE, &old)) { a[0] = 0xE9; *(int*)(a + 1) = (int)((unsigned char*)su_con_stub - (a + 5)); a[5] = a[6] = 0x90; VirtualProtect(a, 7, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 7); logf_("contract offer: coaching role rows (0x5A4E13): OK"); } else logf_("contract offer: coaching role rows: bytes differ, skipped");
    g_su_word = GetPrivateProfileIntA("staff_roles", "keep_word", 1, g_ini) != 0; if (g_su_word) patch_call(e, 0x1A3BE7, 0x85E210, (void*)su_firstline, "first line of an offer to a coach or scout (0x5A3BE7)");
    if (g_su_accept) patch_call(e, 0x2B7421, 0x2B8A40, (void*)su_eval, "answer to an offer with a coaching role (0x6B7421)"); }

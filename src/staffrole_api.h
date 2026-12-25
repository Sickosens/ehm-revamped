/* Coaching roles (duties) of a club's coaches. The engine knows head coach (7), assistant coach (8, a list of 5 at club+0x1D8), scouts (9), physio (10).
   A duty is extra information about a job-8 person (head coach may hold duties as well). A coach may hold several duties (real staffs do: "defence + penalty kill").
   staffrole.inc implements; staffrole_ui.inc, lineup.inc, develop.inc, staff.inc, office.inc and draftrec.inc use. Include before lineup.inc.
   MONEY: an engine contract holds the wage per WEEK (+0x10); a year is 52 of them (0x983540). sr_wage and sr_accept work per week, sr_wage_year in dollars a year. */
#ifndef STAFFROLE_API_H
#define STAFFROLE_API_H
enum { SR_ASSOCIATE = 0, SR_FORWARDS, SR_DEFENCE, SR_PP, SR_PK, SR_GOALIES, SR_DEVELOPMENT, SR_SKILLS, SR_VIDEO, SR_N };
#define SR_BIT(r) (1 << (r))
const char* sr_name(int role);                                              /* "Associate Coach", "Power Play Coach", ... */
int sr_on(void);
int sr_duties(unsigned char* P);                                            /* bit mask, 0 = none */
int sr_primary(unsigned char* P);                                           /* his POSITION: SR_ASSOCIATE, SR_GOALIES, SR_DEVELOPMENT, SR_SKILLS, SR_VIDEO; -1 = Assistant Coach. PP, PK, forwards and defence are duties: sr_duties */
unsigned char* sr_coach(unsigned char* club, int role);                     /* who does this job at the club (0 = nobody: the head coach covers it, weaker) */
int sr_slots(unsigned char* club, int role);                                /* how many such jobs a club of this league normally has */
double sr_skill(unsigned char* P, int role);                                /* 0..1 from his attributes and CA for this job */
double sr_effect(unsigned char* club, int role);                            /* about -1..+1: this club's result in the job against its league's average (0), incl. vacancy, head coach fit, tenure */
double sr_say(unsigned char* club, int role);                               /* 0..1: how much the head coach listens to him */
int sr_assign(unsigned char* P, unsigned char* club, int mask, int primary);/* 1 = done. primary = position or -1 (a duty counts as -1); SR_ASSOCIATE in the mask takes the title from the one who had it. A choice made here is kept; on a human club the mod stops filling duties by itself */
int sr_wage(unsigned char* P, unsigned char* club, int role);               /* realistic salary for this job, per WEEK as in engine contracts */
int sr_accept(unsigned char* P, unsigned char* club, int role, int weekly, char* why, int n);   /* 0..100 chance / interest, with a short reason in plain English */
/* ---- added by staffrole.inc ---- */
int sr_wage_year(unsigned char* P, unsigned char* club, int role);          /* the same in dollars a year; for a head coach (job 7) role = -1 */
int sr_staff_size(unsigned char* club);                                     /* how many assistants (job 8) a club of this league normally employs, 1..5 */
int sr_unit_stats(unsigned char* club, int role, int* goals, int* chances, int* rank, int* of);  /* SR_PP: goals / power plays; SR_PK: goals allowed / times short-handed; rank 1 = best of "of". 0 = nothing yet */
int sr_suggest(unsigned char* club, int role, int* pids, int max);          /* human club: SR_PP 10 players (two units D D W C W), SR_PK 8 (two units D D F F) the coach of that unit would use; returns how many */
int sr_report(unsigned char* club, int role, char* out, int n);             /* one or two plain sentences on how this job is going and what the coach advises */
double sr_develop(unsigned char* P, unsigned char* club);                   /* develop.inc: -1..1, how good the coaching is that this player gets, against his league */
double sr_line_bias(unsigned char* club, unsigned char* P, unsigned char* hc, int dman);                 /* lineup.inc: points on the coach's rating of a player */
double sr_unit_bias(unsigned char* club, int role, unsigned char* P, unsigned char* hc, int slot);       /* lineup.inc: the same for a PP or PK place */
double sr_hire_value(unsigned char* P, unsigned char* club);                /* staff.inc: 0..1 worth of an assistant for this club's open duties, -1 = off */
double sr_hc_bonus(unsigned char* P);                                       /* staff.inc: head-coach candidates; 1.0 = nothing special */
/* ---- interim head coach: job 7 and club+0xA4 like any head coach, with his old contract ---- */
#define SR_HAS_INTERIM 1
int sr_interim(unsigned char* P);                                           /* 1 = he is interim head coach of his club */
int sr_interim_record(unsigned char* club, int* w, int* l, int* o, int* days);                           /* 1 = the club has an interim; his record and days in the job */
int sr_can_name_head(unsigned char* P);                                     /* human club: show "Name Head Coach" for this man (the interim; any assistant when there is no head coach) */
int sr_name_head(unsigned char* P);                                         /* human club: he is head coach for good, new contract at a head coach's pay. 1 = done */
int sr_interim_end(unsigned char* club);                                    /* human club: the interim goes back to his old job, nobody follows him by himself. 0 = not done (five assistants) */
void staffrole_loaded(void); void staffrole_daily(void); void staffrole_saved(void); void staffrole_end(unsigned char* eng);
#endif

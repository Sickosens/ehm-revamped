/* broadcast_api.h - the show player (broadcast.inc): lottery, draft preview, live picks, awards show.
   Names and layout FIXED on Dec 24 2026; only append from here on. Prefix tv_ (bc_ belongs to benchcalls.inc).
   Game thread only. All texts are UTF-8 (tv_person / tv_club give UTF-8, so snprintf and %s just work, accents included).
   The player draws no random number of the game and writes nothing to the game. Every helper is safe with a missing person / club (pid or club -1): silhouette, neutral colours, "".

   HOW A SHOW IS MADE
     tv_show_t* s = tv_new("NHL Awards", "2027-28", seed);           seed: anything fixed for this show (year * 1000 + ...), so the words are the same when it is opened again
     tv_scene(s, draw_open, 0, 0);                                    chapter 0
       tv_say(s, TV_HOST, "Good evening from %s.", town);
     tv_scene(s, draw_hart, &hart, 1);  s->sc[s->n - 1].club = 498;   colours of the wipe and the lower third
       tv_say(s, TV_ANALYST, "%s had 131 points.", name);
     tv_scene(s, draw_all_winners, 0, 9); s->sc[s->n - 1].flags |= TV_F_RESULT;     what Esc / Skip shows before the show closes
     int r = tv_run(s);  tv_free(s);
   Lines run by themselves (reading time by length and speed). Space / click = finish this line, then the next one. Right arrow or "Next" = next chapter, Left = back to the start of the chapter, P = pause, S = speed,
   Esc or "Skip" = the TV_F_RESULT scene (a second time: close). Without such a scene the show just closes. */
#ifndef BROADCAST_API_H
#define BROADCAST_API_H

enum { TV_HOST, TV_ANALYST, TV_STAGE /* a voice at the podium */, TV_WHO_N };
enum { TV_REFUSED, TV_SEEN, TV_SKIPPED, TV_CLOSED /* window closed or size changed */ };
enum { TV_F_RESULT = 1,            /* the final result; Skip lands here */
       TV_F_NOLOWER = 2,           /* no lower third (full stage frame), lines are still timed */
       TV_F_CUT = 4,               /* no wipe before this scene */
       TV_F_WAIT = 8,              /* stays until the viewer goes on */
       TV_F_BARE = 16 };           /* no rink behind it, plain dark stage */
#define TV_LINES 12                /* most lines of a scene */

typedef struct tv_scene tv_scene_t; typedef struct tv_show tv_show_t;
typedef struct {
    int size;                      /* sizeof(tv_ctx_t) */
    int w, h;                      /* whole window */
    int small;                     /* 1 = window under 1280 wide or 800 high: use smaller letters */
    double k;                      /* letter and size factor: 1.0 at 1080 lines, 0.67 at 720 */
    int ms_line;                   /* ms since the present line began (show time: follows speed, stands still in a pause) */
    int ms_show;                   /* ms since the show began */
    int nlines;                    /* lines of this scene */
    int fast;                      /* 1 = the viewer skipped here: draw the end state at once (also do so for ms >= your longest move) */
    unsigned c1, c2, ink;          /* colours of scene->club 0xRRGGBB (c1 always readable on the dark stage), ink = letters on c1 */
    int mx, my;                    /* mouse */
    const tv_show_t* show;
} tv_ctx_t;
/* one frame of a scene inside its stage frame x, y, w, h (the lower third and the control bar are outside of it). line = 0.. the line being spoken; ms = time in this scene. Draw only: no engine calls that change anything, no allocation per frame */
typedef void (*tv_draw_fn)(const tv_ctx_t* c, const tv_scene_t* sc, int line, int ms, int x, int y, int w, int h);

struct tv_scene {
    tv_draw_fn draw; void* user; int chapter, club /* -1 = the show's colours */, flags, min_ms /* least time before it goes on by itself */, hold_ms /* extra time after the last line */;
    int a[8];                      /* free for the maker */
    char head[64];                 /* small headline at the top left, "" = the show's title */
    int n; struct { unsigned char who; const char* text; int wait_ms /* silence before it starts */; } ln[TV_LINES];
};
struct tv_show { char title[64], sub[64]; unsigned c1, c2; unsigned seed; int n, cap; tv_scene_t* sc; int last_scene /* where the viewer stopped */; void* priv; };

/* ---- making and running ---- */
tv_show_t* tv_new(const char* title, const char* sub, unsigned seed);
tv_scene_t* tv_scene(tv_show_t* s, tv_draw_fn draw, void* user, int chapter);            /* pointer is good until the next tv_scene */
int  tv_say(tv_show_t* s, int who, const char* fmt, ...);                                /* line for the newest scene; 0 = full. Text is copied and cleaned (no double blanks, first letter large) */
int  tv_run(tv_show_t* s);                                                               /* modal; TV_REFUSED when a window stands over the screen, in network games, on vacation, window under 1000 x 690, or shows are off */
void tv_free(tv_show_t* s);
int  tv_ready(void);                                                                     /* 1 = tv_run would start now */
int  tv_dump(const tv_show_t* s, void* file /* FILE* */);                                /* text-only run: every line, one per row (scene, chapter, who, text); returns the number of suspicious lines (empty name, "0 points", doubled word, "  ", unfilled %) */
extern int g_tv_on;                /* [broadcast] enabled */
extern int g_tv_speed;             /* [broadcast] speed: 0 slow, 1 normal, 2 fast */

/* ---- offers: nothing starts by itself. A gold button on the menu bar and a line in the league's menu, both only while the offer stands ---- */
enum { TV_O_LOTTERY, TV_O_PREVIEW, TV_O_PICK, TV_O_AWARDS, TV_O_CUP, TV_O_N };
typedef void (*tv_open_fn)(int slot, int val);
void tv_offer(int slot, const char* label /* "Watch the Awards Show" */, tv_open_fn open, int val, int last_day /* day number as g_day, the offer ends after it */);
void tv_offer_end(int slot);

/* ---- words: own random numbers, never the game's ---- */
unsigned tv_rnd(tv_show_t* s, unsigned n);                                               /* 0 .. n-1, fixed by the seed */
const char* tv_pick(tv_show_t* s, const char* const* bank, int n);                       /* one of n sentences, none twice in a show until all were used */
const char* tv_person(int pid, int how);                                                 /* how 0 "Connor McDavid", 1 "McDavid", 2 "Connor". One of 16 turning buffers */
const char* tv_club(int club, int how);                                                  /* how 0 "Ottawa Senators", 1 "Ottawa" / the game's short name */
const char* tv_ord(int n);                                                               /* "first" .. "tenth", then "11th" */

/* ---- time ---- */
enum { TV_LIN, TV_OUT /* slows down */, TV_INOUT, TV_BACK /* a little too far and back */ };
double tv_ease(int ms, int from, int dur, int kind);                                     /* 0..1; before `from` 0, after it 1 */
int  tv_count(int from_v, int to_v, int ms, int from, int dur);                          /* number that counts up */

/* ---- drawing: alpha 0..255 everywhere, colours 0xRRGGBB, cut off at the window ---- */
enum { TV_LEFT, TV_MID, TV_RIGHT };
enum { TV_REG = 1, TV_BOLD = 2, TV_BIG = 4 /* the large condensed letters */ };          /* font names; not the engine's numbers */
void tv_rect(int x, int y, int w, int h, unsigned col, int alpha);
void tv_grad(int x, int y, int w, int h, unsigned top, unsigned bottom, int a_top, int a_bottom);
void tv_slant(int x, int y, int w, int h, int lean, unsigned col, int alpha);             /* bar with slanted ends */
int  tv_text(int font, int size, int x, int base_y, unsigned col, int alpha, int al, int max_w, const char* s);   /* shrinks, then cuts with "..", returns the width */
int  tv_textw(int font, int size, const char* s);
int  tv_wrap(int font, int size, int x, int base_y, int w, int line_h, int max_lines, unsigned col, int alpha, int al, const char* s);  /* returns the number of lines; alpha 0 = only count */
void tv_logo(int club, int size, int x, int y, int alpha);                               /* x, y = left top of a square; first letter of the club on its colour when there is no logo */
void tv_face(int pid, int x, int y, int w, int h, int alpha);                            /* photo or the mod's face standing on the lower edge; silhouette if there is none */
enum { TV_C_FLIP = 1 /* turns over from the club's back */, TV_C_LOGO = 2, TV_C_WINNER = 4 /* gold frame and shine */, TV_C_DIM = 8 };
void tv_card(const tv_ctx_t* c, int pid, int club, int x, int y, int w, int h, int ms, int flags, const char* kicker, const char* sub);    /* person card: photo, name, logo, club colours. ms = time since it began to appear */
void tv_back(const tv_ctx_t* c, int club, int x, int y, int w, int h, const char* mid);   /* closed card or envelope front in the club's colours */
void tv_jersey(int club, const char* name, int number, int x, int y, int h, int alpha);   /* own simple drawing, number < 0 = none */
void tv_beam(int x, int y, int h, int half_w, unsigned col, int alpha);                   /* cone of light from above, x = centre, y = lamp */
void tv_glow(int cx, int cy, int rx, int ry, unsigned col, int alpha);
void tv_confetti(int x, int y, int w, int h, int ms, unsigned a, unsigned b);             /* starts at ms 0, thins out after 6 s */
void tv_dust(int x, int y, int w, int h, int ms, int alpha);                              /* slow points of light */
void tv_colours(int club, unsigned* c1, unsigned* c2, unsigned* ink);
/* ---- added later ---- */
void tv_card_name(const char* name);                                                     /* the name the next tv_card shows instead of the person's (somebody who is gone); used up by that card */
int  tv_ready_look(void);                                                                /* 1 = shows are on and installed at all: draw your links only then */
#endif

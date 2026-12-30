#ifndef VIEW2D_API_H
#define VIEW2D_API_H
/* view2d_api.h: what happens in the match, shown on the rink (view2d.inc, out/VIEW2D_MAP.md).
   scene_push tells the picture that something has just happened. It is only a picture: no dice of the match, nothing of the engine is written, the result and a replay stay the same.
   Always safe to call: view closed, quick sim, highlights being skipped, the engine playing ahead, module off or a player that does not fit = nothing happens, 0.

   scene_push(kind, a, b, x, y, ms, flags)
     a, b    the engine's players (the pointers of a match, pl), a = the man who does it, b = the man it happens to. b may be 0. a may be 0 for things without a man (V2_GLASS, V2_HATS, V2_NET)
     x, y    the place in the engine's own rink units (tenths of a foot, as pl+0x10 / pl+0x14). V2_AUTO, V2_AUTO = where b stands, else a, else the puck
     ms      how long, in time of the match (1000 = one second for the men on the ice). 0 = the usual length of this kind
     flags   V2F_*
   returns a number > 0 for scene_text, or 0. */
#define V2_AUTO (-32000)
enum {
  V2_NONE,
  /* two men, right now, also while play goes on */
  V2_HIT,        /* big hit: impact ring, b is knocked back */
  V2_DIRTY,      /* foul play in general: impact, b goes down for a moment */
  V2_KNEE,       /* knee on knee: b down, holds on */
  V2_SLEW,       /* slew foot, trip, low bridge: legs away, b down on his back */
  V2_SPEAR,      /* spear, butt end: stick mark from a to b, b bends */
  V2_SLASH,      /* slash, chop, cross-check: stick mark */
  V2_ELBOW,      /* head, elbow, high stick */
  V2_SHOVE,      /* push, facewash, chirp with contact */
  V2_CHIRP,      /* words only */
  /* dead time: men skate to their places and back before the puck drops */
  V2_FIGHT,      /* a and b square off (the engine's own fights come by themselves) */
  V2_SCRUM,      /* men gather round x, y, push, linesmen go in */
  V2_BRAWL,      /* everybody finds a partner */
  V2_GOALIES,    /* goalie b (or the far one) skates down the ice to goalie a */
  V2_GFIGHT,     /* the two goalies fight */
  V2_BOX,        /* a skates to the penalty box */
  V2_EJECT,      /* a leaves for the dressing room */
  V2_HURT,       /* a stays down, trainer comes, he is helped off. V2F_CARRIED = on a stretcher */
  V2_GOALIE_CHANGE, /* a = the goalie who leaves, b = the one who comes in */
  V2_TIMEOUT,    /* all to the benches. a = any man of the team that asked */
  V2_WHISTLE_SHOT,  /* a shoots after the whistle, b = the goalie */
  V2_CELEBRATE,  /* a scored, his team comes to him */
  /* mishaps. Things stay on the ice until play stops and somebody has picked them up */
  V2_STICK,      /* a's stick breaks: two pieces at x, y, a is marked "no stick" for ms (0 = until he is off the ice or 12 s) */
  V2_STICK_LOST, /* the same with a whole stick */
  V2_STICK_BACK, /* a has a stick again (from the bench, or b's) */
  V2_GLASS,      /* a pane breaks at the boards nearest to x, y; pieces, men with a shovel in dead time */
  V2_NET,        /* the net at the end of x is off its pegs */
  V2_NET_BACK,   /* and back */
  V2_HELMET,     /* a's helmet lies at x, y, a is marked until he is off or it is over */
  V2_GLOVE,      /* a glove or two on the ice */
  V2_HATS,       /* hats on the ice round x, y */
  V2_SKATE,      /* a has lost an edge or a blade: he limps off, marked */
  V2_PUCK_OUT,   /* puck over the glass at x, y */
  V2_LINES,      /* officials confer at x, y */
  V2_RUN,        /* a skates to the bench for a new stick (x, y = his bench) and back into the play */
  V2_KINDS };
#define V2F_LIVE     0x01   /* it happens while play goes on: only marks, nobody is moved (set by itself while the clock runs) */
#define V2F_NOHOLD   0x02   /* never keep the match waiting for it */
#define V2F_LONG     0x04   /* half as long again */
#define V2F_CARRIED  0x08   /* V2_HURT: on a stretcher */
#define V2F_BOARDS   0x10   /* against the boards, not in the open */
#define V2F_QUIET    0x20   /* no label */
#define V2F_DOWN     0x40   /* b stays down until the scene is over, whatever the kind */
int scene_push(int kind, void* a, void* b, int x, int y, int ms, int flags);
void scene_text(int scene, const char* label);        /* other words for the small label (up to 23 letters, plain English) */
int scene_watched(void* eng);                          /* 1 = somebody sees this match on the rink right now (for choosing words, never for the result) */
#endif

/* tacboard.inc: where the five men of an even-strength unit stand, for the systems the engine does not have. The engine keeps a table with a place for every slot of a team, by phase (0 without the puck, 1 with it), twelve
   zones in the direction the team attacks (0 behind the own net ... 3 own blue line, 4..7 neutral zone, 8 their blue line ... 11 behind their net) and five lanes from left to right, where the PUCK is: 0xAFDCA0 and 0xB04860
   fill it (team+0x50500 one way, +0x5F500 the other), 0xB22BAA reads it for every step of every man. Our systems are written into the same table after it is made; the men then skate by the engine's own rules.
   Feet from the own end boards (own net 17, blue lines 75 and 129, their net 189) and from the left boards (0..104). Roles: left defence, right defence, left wing, centre, right wing. */
enum { TBF_113, TBD_OVER, TBB_STRETCH, TBB_CLOSE, TBO_CYCLE, TBO_BEHIND, TBO_NET, TBO_POINT, TBM_N };
typedef struct { unsigned char ph, z0, base; signed char sym; unsigned char at[5][5][2]; signed char dx[5]; } tbd_t;      /* base = the zone the places are given for; dx = feet further up for every zone the puck is further up; sym = lanes 3 and 4 are the mirror of 1 and 0 */
#define TB_S { { 0 } }
static const tbd_t TBD[TBM_N] = {
  /* 1-1-3: one man steers the puck, the second reads the next pass, three wait in a line at the own blue line */
  [TBF_113] = { 0, 8, 10, 1, { { {109,24},{106,52},{138,18},{163,17},{109,84} }, { {108,22},{106,52},{139,30},{165,28},{109,84} }, { {108,20},{106,52},{140,46},{164,52},{109,85} }, TB_S, TB_S }, { 6, 6, 10, 13, 6 } },
  /* swarm: three men and the near wing on the puck's side, the far side is left open */
  [TBD_OVER] = { 0, 0, 1, 1, { { {21,13},{19,45},{35,12},{29,24},{33,42} }, { {19,26},{18,50},{33,22},{27,36},{34,50} }, { {17,43},{17,62},{33,40},{27,52},{33,64} }, TB_S, TB_S }, { 5, 2, 13, 7, 10 } },
  /* stretch: the far wing waits at the far blue line */
  [TBB_STRETCH] = { 1, 0, 1, 1, { { {20,16},{18,60},{56,5},{34,40},{118,88} }, { {20,26},{18,72},{56,5},{34,46},{118,86} }, { {18,34},{18,72},{60,6},{34,52},{118,84} }, TB_S, TB_S }, { 14, 13, 17, 17, 4 } },
  /* close support: five men within two short passes */
  [TBB_CLOSE] = { 1, 0, 1, 1, { { {18,14},{17,50},{44,7},{28,34},{52,58} }, { {18,24},{17,56},{44,8},{28,42},{52,66} }, { {17,32},{17,72},{46,12},{30,52},{46,92} }, TB_S, TB_S }, { 15, 15, 21, 19, 21 } },
  /* cycle: three forwards low on the puck's side */
  [TBO_CYCLE] = { 1, 8, 10, 1, { { {143,13},{136,58},{182,12},{169,17},{180,48} }, { {142,18},{136,64},{184,24},{170,30},{180,58} }, { {137,24},{137,80},{183,34},{172,46},{182,66} }, TB_S, TB_S }, { 4, 3, 5, 6, 3 } },
  /* behind the net: the centre works from behind the goal line, both wings in the slot */
  [TBO_BEHIND] = { 1, 8, 10, 1, { { {140,16},{137,66},{178,24},{196,40},{170,58} }, { {139,20},{137,72},{176,34},{197,46},{172,62} }, { {137,24},{137,80},{174,38},{197,52},{174,66} }, TB_S, TB_S }, { 3, 3, 4, 2, 4 } },
  /* net front: two men at the crease, the puck comes from the wall */
  [TBO_NET] = { 1, 8, 10, 1, { { {137,14},{136,66},{176,14},{183,46},{180,60} }, { {137,18},{136,74},{174,24},{183,48},{180,62} }, { {136,22},{136,82},{172,34},{184,48},{182,60} }, TB_S, TB_S }, { 3, 3, 4, 1, 1 } },
  /* low to high: the puck goes back to the points, defencemen walk in from the blue line, one forward covers for them */
  [TBO_POINT] = { 1, 8, 10, 1, { { {152,18},{144,56},{180,18},{182,50},{150,82} }, { {152,24},{146,66},{178,30},{183,52},{150,84} }, { {150,30},{150,74},{176,40},{184,52},{140,56} }, TB_S, TB_S }, { 3, 3, 5, 1, 3 } },
};
static const unsigned char TB_MIR[5] = { 1, 0, 4, 3, 2 };
static void tb_place(int t, int role, int z, int l, int* x, int* y) { const tbd_t* d = &TBD[t]; int m = d->sym && l > 2, r = m ? TB_MIR[role] : role, q = m ? 4 - l : l; *x = (d->at[q][r][0] + d->dx[r] * (z - d->base)) * 10 + 5; *y = (m ? 104 - d->at[q][r][1] : d->at[q][r][1]) * 10; if (*x < 60) *x = 60; if (*x > 1985) *x = 1985; if (*y < 30) *y = 30; if (*y > 1010) *y = 1010; }
/* T = the live team, slot0 = the first place of the unit (left defence), men in the engine's order: defence, defence, left wing, centre, right wing */
__attribute__((unused)) static void tb_write(unsigned char* T, int slot0, int t) { const tbd_t* d = &TBD[t]; for (int r = 0; r < 5; r++) for (int z = d->z0; z < d->z0 + 4; z++) for (int l = 0; l < 5; l++) { int x, y, k = (((slot0 + r) * 2 + d->ph) * 12 + z) * 5 + l; tb_place(t, r, z, l, &x, &y); int *a = (int*)(T + 0x50500 + 8 * k), *b = (int*)(T + 0x5F500 + 8 * k); a[0] = x; a[1] = y; b[0] = 0x801 - x; b[1] = 0x419 - y; } }

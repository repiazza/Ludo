#include <assert.h>
#include <raylib.h>
static float fStep(void) { return 1.0f; }
static int iKey(int key) { return key == KEY_ENTER; }
#define GetFrameTime fStep
#define IsKeyPressed iKey
#define main ludo_main
#include "../src/main.c"
#undef main

int main(void)
{
  GAME g;
  int n;
  srand(42);
  vInitGame(&g);
  vReportOpen(&g);
  assert(gfpLan && gfpAi);
  for (n = 0; n < 100000 && g.eState != GAME_OVER; n++) {
    if (g.iPlayer == HUMAN_PLAYER && g.eState == GAME_SELECT_PIECE)
      g.fMoveTimer = 0;
    vUpdateGame(&g);
  }
  assert(g.eState == GAME_OVER && !gfpLan);
  vUpdateGame(&g);
  assert(g.eState == GAME_WAIT_DICE && gfpLan);
  vResolveDice(&g, 6);
  vReportRoll(&g);
  vReportClose(&g);
  vInitGame(&g);
  vReportOpen(&g);
  vResolveDice(&g, 6);
  vReportRoll(&g);
  g.fMoveTimer = 0.1f;
  vUpdateGame(&g);
  assert(gastReport[HUMAN_PLAYER].ulTimeouts == 1 && !giPendingRoll);
  vReportClose(&g);
  return 0;
}

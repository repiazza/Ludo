#define main laboratory_main
#include "laboratorio.c"
#undef main

int main(void)
{
  GAME g;
  unsigned long streams[4];
  int n, turn, p, d, choice, i, j;
  for (n = 0; n < 1024; n++) {
    vInitGame(&g);
    g.iPlayer = (n / 4) % 4;
    vInitStreams(streams, 20270101UL, n);
    for (turn = 0; g.eState != GAME_OVER; turn++) {
      assert(turn < MAX_GAME_ROLLS);
      p = g.iPlayer;
      d = iRoll(&streams[p]);
      vResolveDice(&g, d);
      choice = -1;
      if (g.eState == GAME_END_TURN)
        vEndTurn(&g, 0);
      else {
        choice = p == n % 4 ? iSelectCpuPiece(&g) : iLegacySelectCpuPiece(&g);
        assert(choice >= 0 && iCanMovePiece(&g, choice));
        vMovePiece(&g, choice);
      }
      printf("%d %d %d %d %d %d %d %d", n, turn, p, d, choice,
             g.iPlayer, g.eState, g.iConsecutiveSixes);
      for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
          printf(" %d", g.aastPieces[i][j].iPosition);
      puts("");
    }
    assert(iCountFinished(&g, g.iPlayer) == 4);
  }
  return 0;
}

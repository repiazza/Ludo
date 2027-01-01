#ifndef LUDO_HEADLESS
#include <raylib.h>
#ifdef __ANDROID__
extern Camera2D stLudoView(void);
extern int iLudoDirectory(char *, int);
extern int iLudoTouch(int);
extern int iLudoDown(void);
extern Vector2 vLudoPoint(void);
extern void vLudoClear(void);
extern float fLudoDelta(void);
extern void LudoSuspend(void);
static int giReportError;
extern void vHudText(const char *, int, int, int, Color);
#define DrawText vHudText
#define LUDO_ROLL "Toque no dado"
#define LUDO_NEW "Nova partida"
#define LUDO_KEY iLudoTouch
#else
#define LUDO_ROLL "SPACE: Jogar dado"
#define LUDO_NEW "ENTER: Reiniciar"
#define LUDO_KEY IsKeyPressed
#endif
#include <stdio.h>
#include <string.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <time.h>

#define HUD_SIZE       230
#define SCREEN_WIDTH   (BOARD_SIZE + HUD_SIZE)
#define SCREEN_HEIGHT  BOARD_SIZE

#define PLAYER_COUNT   4
#define DICE_ROLLS     4
#define MAX_CONSECUTIVE_SIXES 3
#define DICE_INTERVAL  0.15f
#define CPU_DELAY      0.65f
#define MOVE_TIMEOUT   30.0f
#define HUMAN_PLAYER   PLAYER_BLUE
#define GRID_SIZE    15
#define CELL_SIZE    50
#define BOARD_SIZE   (GRID_SIZE * CELL_SIZE)
#define PIECE_COUNT       4
#define PATH_SIZE         52
#define HOME_START        51
#define FINISH_POSITION   56
#define PIECE_AT_BASE    -1
typedef struct {
  int iCount;
  int iIndex;
} OCCUPANCY;
typedef struct {
  int iX;
  int iY;
} CELL;

typedef struct {
  int iPosition;
} PIECE;
#define PI_VALUE     3.14159265358979323846
typedef enum {
  GAME_WAIT_DICE,
  GAME_ROLLING_DICE,
  GAME_SELECT_PIECE,
  GAME_END_TURN,
  GAME_OVER
} GAME_STATE;
typedef struct {
  GAME_STATE eState;
  int iPlayer;
  int iDice;
  int iRollCount;
  int iConsecutiveSixes;
  float fDiceTimer;
  float fMoveTimer;

  PIECE aastPieces[PLAYER_COUNT][PIECE_COUNT];
} GAME;
typedef enum {
  PLAYER_GREEN,
  PLAYER_YELLOW,
  PLAYER_RED,
  PLAYER_BLUE
} PLAYER;
#ifndef LUDO_HEADLESS
static const Color gcRed    = {239,  22,  29, 255};
static const Color gcGreen  = {  6, 158,  72, 255};
static const Color gcBlue   = { 32, 164, 230, 255};
static const Color gcYellow = {255, 223,  24, 255};
static const CELL gastPath[PATH_SIZE] = {

  /* Verde -> Amarelo */

  {1, 6}, {2, 6}, {3, 6}, {4, 6}, {5, 6},
  {6, 5}, {6, 4}, {6, 3}, {6, 2}, {6, 1},
  {6, 0}, {7, 0}, {8, 0},

  /* Amarelo -> Vermelho */

  {8, 1}, {8, 2}, {8, 3}, {8, 4}, {8, 5},
  {9, 6}, {10, 6}, {11, 6}, {12, 6}, {13, 6},
  {14, 6}, {14, 7}, {14, 8},

  /* Vermelho -> Azul */

  {13, 8}, {12, 8}, {11, 8}, {10, 8}, {9, 8},
  {8, 9}, {8, 10}, {8, 11}, {8, 12}, {8, 13},
  {8, 14}, {7, 14}, {6, 14},

  /* Azul -> Verde */

  {6, 13}, {6, 12}, {6, 11}, {6, 10}, {6, 9},
  {5, 8}, {4, 8}, {3, 8}, {2, 8}, {1, 8},
  {0, 8}, {0, 7}, {0, 6}
};
#endif
static const int gaiStart[PLAYER_COUNT] = {
  0, 13, 26, 39
};
#ifndef LUDO_HEADLESS
static const CELL gastBase[PLAYER_COUNT] = {
  {0, 0},  /* Verde    */
  {9, 0},  /* Amarelo  */
  {9, 9},  /* Vermelho */
  {0, 9}   /* Azul     */
};
static const CELL gaastHome[PLAYER_COUNT][6] = {

  /* Verde */

  {
    {1, 7}, {2, 7}, {3, 7},
    {4, 7}, {5, 7}, {6, 7}
  },

  /* Amarelo */

  {
    {7, 1}, {7, 2}, {7, 3},
    {7, 4}, {7, 5}, {7, 6}
  },

  /* Vermelho */

  {
    {13, 7}, {12, 7}, {11, 7},
    {10, 7}, {9, 7}, {8, 7}
  },

  /* Azul */

  {
    {7, 13}, {7, 12}, {7, 11},
    {7, 10}, {7, 9}, {7, 8}
  }
};

typedef struct {
  Vector2 vPosition;
  float fSize;
} PIECE_RENDER;

#endif
static int iCountPossibleMoves(const GAME *pstGame);
#ifndef LUDO_HEADLESS
static Vector2 vGetPiecePosition(const GAME *pstGame,
  int iPlayer,
  int iPiece);
static void vDrawPiece(float fX, float fY,
                       float fSize, Color cColor);
#endif
static void vMovePiece(GAME *pstGame, int iPiece);

static void vEndTurn(GAME *pstGame, int iExtraRoll);

static void vInitGame(GAME *pstGame);
#ifndef LUDO_HEADLESS
static int iSelectPiece(const GAME *pstGame);
#endif
static int iGetAbsolutePosition(
  const GAME *pstGame,
  int iPlayer,
  int iPiece);
#ifndef LUDO_HEADLESS
static OCCUPANCY stGetOccupancy(
  const GAME *pstGame,
  int iPlayer,
  int iPiece);

#endif
static int iIsSafeCell(int iIndex);
static int iCanMovePiece(const GAME *pstGame, int iPiece);
static int iSelectCpuPiece(const GAME *pstGame);
static void vResolveDice(GAME *pstGame, int iDice);
#ifndef LUDO_HEADLESS
static PIECE_RENDER stGetPieceRender(
  const GAME *pstGame,
  int iPlayer,
  int iPiece)
{
  PIECE_RENDER stRender;
  OCCUPANCY stOccupancy;
  float fOffset;
  int iSlot;

  stRender.vPosition = vGetPiecePosition(
    pstGame,
    iPlayer,
    iPiece
  );

  stRender.fSize = CELL_SIZE * 0.80f;

  stOccupancy = stGetOccupancy(
    pstGame,
    iPlayer,
    iPiece
  );

  /* Apenas uma peca: tamanho original. */

  if (stOccupancy.iCount == 1)
    return stRender;

  /* Reduz a escala das pecas. */

  stRender.fSize = CELL_SIZE * 0.40f;

  fOffset = CELL_SIZE * 0.24f;

  /* Duas pecas: lado a lado. */

  if (stOccupancy.iCount == 2) {

    if (stOccupancy.iIndex == 0)
      stRender.vPosition.x -= fOffset;
    else
      stRender.vPosition.x += fOffset;

    return stRender;
  }

  /* Tres ou mais pecas: quadrantes. */

  iSlot = stOccupancy.iIndex % 4;

  if (iSlot % 2 == 0)
    stRender.vPosition.x -= fOffset;
  else
    stRender.vPosition.x += fOffset;

  if (iSlot / 2 == 0)
    stRender.vPosition.y -= fOffset;
  else
    stRender.vPosition.y += fOffset;

  return stRender;
}
static int iSameCell(
  const GAME *pstGame,
  int iPlayerA,
  int iPieceA,
  int iPlayerB,
  int iPieceB)
{
  int iPositionA;
  int iPositionB;

  iPositionA =
    pstGame->aastPieces[iPlayerA][iPieceA].iPosition;

  iPositionB =
    pstGame->aastPieces[iPlayerB][iPieceB].iPosition;

  /* Cada peca possui seu proprio lugar na base. */

  if (iPositionA == PIECE_AT_BASE ||
      iPositionB == PIECE_AT_BASE)
    return 0;

  /* Corredores individuais de chegada. */

  if (iPositionA >= HOME_START ||
      iPositionB >= HOME_START) {

    return iPlayerA == iPlayerB &&
           iPositionA == iPositionB;
  }

  /* Percurso compartilhado. */

  return
    iGetAbsolutePosition(
      pstGame, iPlayerA, iPieceA
    )
    ==
    iGetAbsolutePosition(
      pstGame, iPlayerB, iPieceB
    );
}
static OCCUPANCY stGetOccupancy(
  const GAME *pstGame,
  int iPlayer,
  int iPiece)
{
  OCCUPANCY stOccupancy;
  int i;
  int j;

  stOccupancy.iCount = 1;
  stOccupancy.iIndex = 0;

  for (i = 0; i < PLAYER_COUNT; i++) {

    for (j = 0; j < PIECE_COUNT; j++) {

      /* Ignora a propria peca. */

      if (i == iPlayer && j == iPiece)
        continue;

      if (!iSameCell(
            pstGame,
            iPlayer, iPiece,
            i, j))
        continue;

      stOccupancy.iCount++;

      /*
       * Determina a ordem da peca dentro
       * do conjunto de pecas na mesma casa.
       */

      if (i < iPlayer ||
          (i == iPlayer && j < iPiece)) {

        stOccupancy.iIndex++;
      }
    }
  }

  return stOccupancy;
}
#endif
static int iCountCellPieces(const GAME *pstGame, int iIndex,
                            int iPlayer, int iPiece)
{
  int i, j, iCount;

  iCount = 0;
  for (i = 0; i < PLAYER_COUNT; i++) {
    for (j = 0; j < PIECE_COUNT; j++) {
      if (i == iPlayer && j == iPiece)
        continue;
      if (iGetAbsolutePosition(pstGame, i, j) == iIndex)
        iCount++;
    }
  }
  return iCount;
}

static int iCapturePieces(GAME *pstGame, int iPiece)
{
  int iPosition;
  int iOpponentPosition;
  int iCaptured;
  int i;
  int j;

  iCaptured = 0;

  iPosition = iGetAbsolutePosition(
    pstGame,
    pstGame->iPlayer,
    iPiece
  );

  /* Fora do percurso compartilhado. */

  if (iPosition < 0)
    return 0;

  /* Casas seguras nao permitem captura. */

  if (iIsSafeCell(iPosition) ||
      iCountCellPieces(pstGame, iPosition,
                       pstGame->iPlayer, iPiece) >= 2)
    return 0;

  for (i = 0; i < PLAYER_COUNT; i++) {

    /* Nao captura pecas do proprio jogador. */

    if (i == pstGame->iPlayer)
      continue;

    for (j = 0; j < PIECE_COUNT; j++) {

      iOpponentPosition =
        iGetAbsolutePosition(pstGame, i, j);

      if (iOpponentPosition == iPosition) {

        pstGame->aastPieces[i][j].iPosition =
          PIECE_AT_BASE;

        iCaptured++;
      }
    }
  }

  return iCaptured;
}
static int iGetAbsolutePosition(
  const GAME *pstGame,
  int iPlayer,
  int iPiece)
{
  int iPosition;

  iPosition =
    pstGame->aastPieces[iPlayer][iPiece].iPosition;

  /*
   * Pecas na base ou no corredor individual
   * nao pertencem ao percurso compartilhado.
   */

  if (iPosition == PIECE_AT_BASE ||
      iPosition >= HOME_START)
    return -1;

  return (gaiStart[iPlayer] + iPosition) % PATH_SIZE;
}
static int iIsSafeCell(int iIndex)
{
  if (iIndex < 0 || iIndex >= PATH_SIZE)
    return 0;

  /* Saidas: 0, 13, 26, 39; estrelas: 8, 21, 34, 47. */
  return iIndex % 13 == 0 || iIndex % 13 == 8;
}

#ifndef LUDO_HEADLESS
static Vector2 vGetPiecePosition(
  const GAME *pstGame,
  int iPlayer,
  int iPiece)
{
  Vector2 vPosition;
  CELL stCell;
  int iPosition;
  int iIndex;

  iPosition =
    pstGame->aastPieces[iPlayer][iPiece].iPosition;

  /* Peca dentro da base. */

  if (iPosition == PIECE_AT_BASE) {

    vPosition.x =
      gastBase[iPlayer].iX * CELL_SIZE +
      (int)((1.93f + (iPiece % 2) * 2.14f) *
      CELL_SIZE);

    vPosition.y =
      gastBase[iPlayer].iY * CELL_SIZE +
      (int)((1.93f + (iPiece / 2) * 2.14f) *
      CELL_SIZE);

    return vPosition;
  }

  /* Percurso comum. */

  if (iPosition < HOME_START) {

    iIndex =
      (gaiStart[iPlayer] + iPosition) % PATH_SIZE;

    stCell = gastPath[iIndex];
  }

  /* Corredor individual. */

  else {

    iIndex = iPosition - HOME_START;

    stCell = gaastHome[iPlayer][iIndex];
  }

  vPosition.x = (stCell.iX + 0.5f) * CELL_SIZE;
  vPosition.y = (stCell.iY + 0.5f) * CELL_SIZE;

  return vPosition;
}
static void vDrawDice(int iX, int iY,
                      int iSize, int iDice)
{
  Rectangle stRect;
  const char *pszNumber;
  int iFontSize;
  int iTextWidth;

  iFontSize = iSize / 2;

  pszNumber = TextFormat("%d", iDice);

  iTextWidth = MeasureText(
    pszNumber,
    iFontSize
  );

  DrawRectangle(
    iX, iY,
    iSize, iSize,
    WHITE
  );

  stRect.x = (float)iX;
  stRect.y = (float)iY;
  stRect.width = (float)iSize;
  stRect.height = (float)iSize;
  DrawRectangleLinesEx(stRect, 2.0f, BLACK);

  DrawText(
    pszNumber,
    iX + (iSize - iTextWidth) / 2,
    iY + (iSize - iFontSize) / 2,
    iFontSize,
    BLACK
  );
}

static Color cGetPlayerColor(int iPlayer)
{
  switch (iPlayer) {
    case PLAYER_GREEN:  return gcGreen;
    case PLAYER_YELLOW: return gcYellow;
    case PLAYER_RED:    return gcRed;
    case PLAYER_BLUE:   return gcBlue;
  }

  return BLACK;
}

static const char *pszGetPlayerName(int iPlayer)
{
  switch (iPlayer) {
    case PLAYER_GREEN:  return "VERDE";
    case PLAYER_YELLOW: return "AMARELO";
    case PLAYER_RED:    return "VERMELHO";
    case PLAYER_BLUE:   return "AZUL";
  }

  return "UNKNOWN";
}

static void vDrawHUD(const GAME *pstGame)
{
  int iX;
  int i;
  int iY;
  Color cColor;

  iX = BOARD_SIZE;

  DrawRectangle(
    iX, 0,
    HUD_SIZE, SCREEN_HEIGHT,
    RAYWHITE
  );

  DrawLine(iX, 0, iX, SCREEN_HEIGHT, BLACK);

  DrawText("LUDO", iX + 75, 30, 30, BLACK);

  DrawText("TURNO ATUAL", iX + 35, 100, 20, BLACK);

  cColor = cGetPlayerColor(pstGame->iPlayer);

  DrawRectangle(
    iX + 25, 135,
    HUD_SIZE - 50, 45,
    cColor
  );

  DrawRectangleLines(
    iX + 25, 135,
    HUD_SIZE - 50, 45,
    BLACK
  );

  DrawText(
    pszGetPlayerName(pstGame->iPlayer),
    iX + 35, 147,
    20, BLACK
  );

  /* Tempo restante da jogada (arredondado para cima). */
  DrawText(TextFormat("Tempo: %02d s",
                      (int)ceil(pstGame->fMoveTimer)),
           iX + 45, 190, 20,
           pstGame->fMoveTimer <= 5.0f ? gcRed : BLACK);

  /* Dado. */

  vDrawDice(
    iX + (HUD_SIZE - 120) / 2,
    220,
    120,
    pstGame->iDice
  );

  /* Estado atual. */

switch (pstGame->eState) {

  case GAME_WAIT_DICE:

    DrawText(
      pstGame->iPlayer == HUMAN_PLAYER ?
        LUDO_ROLL : "CPU: Jogando...",
      iX + 15, 370, 18, DARKGRAY
    );

    break;

  case GAME_ROLLING_DICE:

    DrawText(
      "Girando...",
      iX + 55, 370, 20, DARKGRAY
    );

    break;

  case GAME_SELECT_PIECE:

    DrawText(
      pstGame->iPlayer == HUMAN_PLAYER ?
        "Selecione uma peca" : "CPU: Escolhendo...",
      iX + 15, 370, 18, BLACK
    );

    DrawText(
      TextFormat(
        "Jogadas possiveis: %d",
        iCountPossibleMoves(pstGame)
      ),
      iX + 15, 400, 18, DARKGRAY
    );

    break;

  case GAME_END_TURN:

    DrawText(
      pstGame->iConsecutiveSixes >= MAX_CONSECUTIVE_SIXES ?
        "Tres seis: perdeu a vez" : "Sem movimentos",
      iX + 25, 370, 18, BLACK
    );

    break;

  case GAME_OVER:

    DrawText(
      "VENCEDOR!",
      iX + 40, 370, 25, BLACK
    );

    DrawText(
      LUDO_NEW,
      iX + 25, 400, 18, DARKGRAY
    );

    break;
}

#ifdef __ANDROID__
  /* Alternativa direta para pecas sobrepostas ou muito pequenas. */
  if (pstGame->eState == GAME_SELECT_PIECE && pstGame->iPlayer == HUMAN_PLAYER) {
    for (i = 0; i < PIECE_COUNT; i++) {
      if (iCanMovePiece(pstGame, i)) {
        DrawRectangle(iX + 8 + 54*i, 680, 50, 56, DARKBLUE);
        DrawText(TextFormat("B%d", i+1), iX + 18 + 54*i, 696, 22, WHITE);
      }
    }
  }
#endif
  /* Lista de jogadores. */

  for (i = 0; i < PLAYER_COUNT; i++) {

    iY = 470 + i * 50;

    if (i == pstGame->iPlayer) {
      DrawRectangle(
        iX + 10, iY,
        HUD_SIZE - 20, 40,
        LIGHTGRAY
      );
    }

    vDrawPiece(
      (float)(iX + 35),
      (float)(iY + 20),
      28.0f,
      cGetPlayerColor(i)
    );

    DrawText(
      TextFormat("%s (%s)", pszGetPlayerName(i),
                 i == HUMAN_PLAYER ? "VOCE" : "CPU"),
      iX + 60, iY + 10,
      15, BLACK
    );
  }
}

/*
 * LAN 1.0: somente eventos reais da interface, nunca estados simulados.
 * Cores G/Y/R/B, pecas 1..4, posicoes relativas B/00..50/H1..H5/F.
 * [dado] origem>destino x<capturada> * (protegida) + (bonus)
 * # (vitoria) @ (timeout); -- (sem movimento), !6 (terceiro seis).
 * ? indica dado oficial pendente quando a partida foi interrompida.
 * Os dois arquivos compartilham o identificador e o numero do evento.
 */
typedef struct {
  unsigned long ulRolls;
  unsigned long ulSixes;
  unsigned long ulMoves;
  unsigned long ulCaptures;
  unsigned long ulCaptured;
  unsigned long ulTimeouts;
  unsigned long ulNoMoves;
  unsigned long ulThirdSixes;
  unsigned long ulAutoRolls;
} REPORT_STATS;

static FILE *gfpLan = NULL;
static FILE *gfpAi = NULL;
static REPORT_STATS gastReport[PLAYER_COUNT];
static const char gacPlayerCode[PLAYER_COUNT] = {'G', 'Y', 'R', 'B'};
static unsigned long gulEvent = 0;
static int giPendingRoll = 0;
static int giAutoRoll = 0;

static void vLanPosition(char *pszPosition, int iPosition)
{
  if (iPosition == PIECE_AT_BASE)
    strcpy(pszPosition, "B");
  else if (iPosition == FINISH_POSITION)
    strcpy(pszPosition, "F");
  else if (iPosition >= HOME_START)
    sprintf(pszPosition, "H%d", iPosition - HOME_START + 1);
  else
    sprintf(pszPosition, "%02d", iPosition);
}

static int iReportExists(const char *pszName)
{
  FILE *fp;

  fp = fopen(pszName, "rb");
  if (fp == NULL)
    return 0;
  fclose(fp);
  return 1;
}

static void vReportHeader(FILE *fp, const GAME *pstGame,
                          const char *pszDate, const char *pszId,
                          const char *pszFormat)
{
  fprintf(fp, "[Format \"%s\"]\n[Game \"%s\"]\n"
              "[Date \"%s\"]\n[Engine \"Heuristic 2.0\"]\n"
              "[Blue \"Human\"]\n[Green \"CPU\"]\n"
              "[Yellow \"CPU\"]\n[Red \"CPU\"]\n"
              "[Timeout \"%.0f\"]\n[FirstPlayer \"%c\"]\n\n",
          pszFormat, pszId, pszDate, (double)MOVE_TIMEOUT,
          gacPlayerCode[pstGame->iPlayer]);
  fflush(fp);
}

static void vReportConfig(void);

static void vReportOpen(const GAME *pstGame)
{
  time_t tNow;
  struct tm *pstLocal;
  char szStamp[32], szDate[32], szId[64], szLanName[1104], szAiName[1104];
  char szDir[1024] = "";
  int i;

  memset(gastReport, 0, sizeof(gastReport));
  gulEvent = 0;
  giPendingRoll = 0;
  giAutoRoll = 0;

#ifdef __ANDROID__
  giReportError = 1;
  if (!iLudoDirectory(szDir, sizeof(szDir))) return;
#endif
  tNow = time(NULL);
  pstLocal = localtime(&tNow);
  if (pstLocal == NULL ||
      strftime(szStamp, sizeof(szStamp), "%Y%m%d_%H%M%S", pstLocal) == 0 ||
      strftime(szDate, sizeof(szDate), "%Y.%m.%d %H:%M:%S", pstLocal) == 0) {
    fputs("Ludo: nao foi possivel criar o relatorio (data).\n", stderr);
    return;
  }

  /* Nao sobrescreve partidas anteriores, inclusive no mesmo segundo. */
  for (i = 0; i < 10000; i++) {
    sprintf(szId, "LUDO_%s_%04d", szStamp, i);
    sprintf(szLanName, "%s%s.log", szDir, szId);
    sprintf(szAiName, "%s%s.ai.log", szDir, szId);
    if (!iReportExists(szLanName) && !iReportExists(szAiName))
      break;
  }
  if (i == 10000) {
    fputs("Ludo: nao ha nome livre para o relatorio.\n", stderr);
    return;
  }

  gfpLan = fopen(szLanName, "w");
  if (gfpLan != NULL)
    gfpAi = fopen(szAiName, "w");
  if (gfpLan == NULL || gfpAi == NULL) {
    if (gfpLan != NULL)
      fclose(gfpLan);
    if (gfpAi != NULL)
      fclose(gfpAi);
    gfpLan = NULL;
    gfpAi = NULL;
    fputs("Ludo: nao foi possivel abrir os relatorios.\n", stderr);
    return;
  }

  vReportHeader(gfpLan, pstGame, szDate, szId, "LAN 1.0");
  vReportHeader(gfpAi, pstGame, szDate, szId, "LAN AI 1.0");
  vReportConfig();
#ifdef __ANDROID__
  giReportError = 0;
#endif
  fflush(gfpAi);
}

/* Chamado uma vez por dado oficial, apos a animacao. */
static void vReportRoll(const GAME *pstGame)
{
  REPORT_STATS *pstStats;
  int iPlayer;

  if (gfpLan == NULL)
    return;
  iPlayer = pstGame->iPlayer;
  pstStats = &gastReport[iPlayer];
  gulEvent++;
  pstStats->ulRolls++;
  if (pstGame->iDice == 6)
    pstStats->ulSixes++;
  if (giAutoRoll)
    pstStats->ulAutoRolls++;

  giPendingRoll = 1;
  if (pstGame->eState == GAME_END_TURN) {
    if (pstGame->iConsecutiveSixes >= MAX_CONSECUTIVE_SIXES)
      pstStats->ulThirdSixes++;
    else
      pstStats->ulNoMoves++;
    fprintf(gfpLan, "%04lu. %c[%d]%s%s\n", gulEvent,
            gacPlayerCode[iPlayer], pstGame->iDice,
            pstGame->iConsecutiveSixes >= MAX_CONSECUTIVE_SIXES ?
              "!6" : "--", giAutoRoll ? "@" : "");
    fflush(gfpLan);
    giPendingRoll = 0;
  }
}

static void vReportMove(const GAME *pstBefore, const GAME *pstAfter,
                        int iPiece, int iTimeout)
{
  REPORT_STATS *pstStats;
  char szFrom[16], szTo[16];
  int iPlayer, i, j, iIndex, iDestination;

  if (gfpLan == NULL || !giPendingRoll)
    return;
  iPlayer = pstBefore->iPlayer;
  pstStats = &gastReport[iPlayer];
  pstStats->ulMoves++;
  if (iTimeout)
    pstStats->ulTimeouts++;

  iDestination = pstAfter->aastPieces[iPlayer][iPiece].iPosition;
  vLanPosition(szFrom, pstBefore->aastPieces[iPlayer][iPiece].iPosition);
  vLanPosition(szTo, iDestination);
  fprintf(gfpLan, "%04lu. %c%d[%d]%s>%s", gulEvent,
          gacPlayerCode[iPlayer], iPiece + 1, pstBefore->iDice,
          szFrom, szTo);

  /* Identifica as capturas efetivamente realizadas pelo motor. */
  for (i = 0; i < PLAYER_COUNT; i++) {
    if (i == iPlayer)
      continue;
    for (j = 0; j < PIECE_COUNT; j++) {
      if (pstBefore->aastPieces[i][j].iPosition != PIECE_AT_BASE &&
          pstAfter->aastPieces[i][j].iPosition == PIECE_AT_BASE) {
        fprintf(gfpLan, "x%c%d", gacPlayerCode[i], j + 1);
        pstStats->ulCaptures++;
        gastReport[i].ulCaptured++;
      }
    }
  }

  iIndex = iGetAbsolutePosition(pstAfter, iPlayer, iPiece);
  if (iDestination != FINISH_POSITION &&
      (iIndex < 0 || iIsSafeCell(iIndex) ||
       iCountCellPieces(pstAfter, iIndex, iPlayer, iPiece) >= 1))
    fputc('*', gfpLan);
  if (pstAfter->eState == GAME_OVER)
    fputc('#', gfpLan);
  else if (pstAfter->iPlayer == iPlayer)
    fputc('+', gfpLan);
  if (iTimeout)
    fputc('@', gfpLan);
  fputc('\n', gfpLan);
  fflush(gfpLan);
  giPendingRoll = 0;
}

static void vReportClose(const GAME *pstGame)
{
  int i, j, iFinished;
  const REPORT_STATS *pstStats;

  if (gfpLan == NULL)
    return;

  /* Dado oficial ja registrado, mas sem movimento: partida interrompida. */
  if (giPendingRoll) {
    fprintf(gfpLan, "%04lu. %c[%d]?%s\n", gulEvent,
            gacPlayerCode[pstGame->iPlayer], pstGame->iDice,
            giAutoRoll ? "@" : "");
    giPendingRoll = 0;
  }
  fputs("\n[Summary]\n", gfpLan);
  fprintf(gfpLan, "RESULT=%s\n",
          pstGame->eState == GAME_OVER ? "FINISHED" : "ABORTED");
  if (pstGame->eState == GAME_OVER)
    fprintf(gfpLan, "WINNER=%c\n", gacPlayerCode[pstGame->iPlayer]);
  else
    fputs("WINNER=-\n", gfpLan);

  for (i = 0; i < PLAYER_COUNT; i++) {
    pstStats = &gastReport[i];
    iFinished = 0;
    for (j = 0; j < PIECE_COUNT; j++) {
      if (pstGame->aastPieces[i][j].iPosition == FINISH_POSITION)
        iFinished++;
    }
    fprintf(gfpLan, "%c ROLLS=%lu SIXES=%lu MOVES=%lu CAPTURES=%lu "
                    "CAPTURED=%lu FINISHED=%d TIMEOUT_MOVES=%lu "
                    "NO_MOVES=%lu THIRD_SIXES=%lu TIMEOUT_ROLLS=%lu\n",
            gacPlayerCode[i], pstStats->ulRolls, pstStats->ulSixes,
            pstStats->ulMoves, pstStats->ulCaptures, pstStats->ulCaptured,
            iFinished, pstStats->ulTimeouts, pstStats->ulNoMoves,
            pstStats->ulThirdSixes, pstStats->ulAutoRolls);
  }
  fprintf(gfpAi, "[Result \"%s\"]\n",
          pstGame->eState == GAME_OVER ? "FINISHED" : "ABORTED");
  if (pstGame->eState == GAME_OVER)
    fprintf(gfpAi, "[Winner \"%c\"]\n", gacPlayerCode[pstGame->iPlayer]);
#ifdef __ANDROID__
  if (fflush(gfpLan) || fflush(gfpAi) || ferror(gfpLan) || ferror(gfpAi))
    giReportError = 1;
#endif
  if (ferror(gfpLan) || ferror(gfpAi))
    fputs("Ludo: erro de escrita nos relatorios.\n", stderr);
  if (fclose(gfpLan) != 0)
    fputs("Ludo: erro ao fechar o historico.\n", stderr);
  if (fclose(gfpAi) != 0)
    fputs("Ludo: erro ao fechar o relatorio da IA.\n", stderr);
  gfpLan = NULL;
  gfpAi = NULL;
}

static void vUpdateGame(GAME *pstGame)
{
  GAME stBefore;
  int iPiece, iTimeout;
  float fDelta;

#ifdef __ANDROID__
  fDelta = fLudoDelta();
#else
  fDelta = GetFrameTime();
#endif

  /* Um unico prazo para lancar o dado e escolher a peca. */
  if (pstGame->eState == GAME_WAIT_DICE ||
      pstGame->eState == GAME_ROLLING_DICE ||
      pstGame->eState == GAME_SELECT_PIECE) {
    pstGame->fMoveTimer -= fDelta;
    if (pstGame->fMoveTimer < 0.0f)
      pstGame->fMoveTimer = 0.0f;
  }

  switch (pstGame->eState) {

    case GAME_WAIT_DICE:

      pstGame->fDiceTimer += fDelta;

      if ((pstGame->iPlayer == HUMAN_PLAYER &&
           (LUDO_KEY(KEY_SPACE) ||
            pstGame->fMoveTimer <= 0.0f)) ||
          (pstGame->iPlayer != HUMAN_PLAYER &&
           pstGame->fDiceTimer >= CPU_DELAY)) {

        giAutoRoll = pstGame->iPlayer == HUMAN_PLAYER &&
                     pstGame->fMoveTimer <= 0.0f;
        pstGame->iRollCount = 0;
        pstGame->fDiceTimer = DICE_INTERVAL;

        pstGame->eState = GAME_ROLLING_DICE;
      }

      break;

    case GAME_ROLLING_DICE:

      pstGame->fDiceTimer += fDelta;

      if (pstGame->fDiceTimer >= DICE_INTERVAL) {

        pstGame->fDiceTimer -= DICE_INTERVAL;

        pstGame->iDice = (rand() % 6) + 1;

        pstGame->iRollCount++;

        if (pstGame->iRollCount >= DICE_ROLLS) {

          vResolveDice(pstGame, pstGame->iDice);
          vReportRoll(pstGame);
        }
      }

      break;

    case GAME_SELECT_PIECE:

      if (pstGame->iPlayer == HUMAN_PLAYER &&
          pstGame->fMoveTimer > 0.0f) {
        iPiece = iSelectPiece(pstGame);
      }
      else {
        pstGame->fDiceTimer += fDelta;
        if (pstGame->fMoveTimer > 0.0f &&
            pstGame->fDiceTimer < CPU_DELAY)
          break;
        iPiece = iSelectCpuPiece(pstGame);
      }

      if (iPiece >= 0) {
        stBefore = *pstGame;
        iTimeout = pstGame->iPlayer == HUMAN_PLAYER &&
                   pstGame->fMoveTimer <= 0.0f;
        vMovePiece(pstGame, iPiece);
        vReportMove(&stBefore, pstGame, iPiece, iTimeout);
        if (pstGame->eState == GAME_OVER)
          vReportClose(pstGame);
      }

      break;

    case GAME_END_TURN:

      /*
       * Aguarda um segundo para que o jogador
       * consiga visualizar o resultado.
       */

      pstGame->fDiceTimer += fDelta;

      if (pstGame->fDiceTimer >= 1.0f)
        vEndTurn(pstGame, 0);

      break;

    case GAME_OVER:

      if (LUDO_KEY(KEY_ENTER)) {
        vReportClose(pstGame);
        vInitGame(pstGame);
        vReportOpen(pstGame);
      }

      break;
  }
}
#endif
static void vInitGame(GAME *pstGame)
{
  int i;
  int j;

  pstGame->eState = GAME_WAIT_DICE;
  pstGame->iPlayer = HUMAN_PLAYER;
  pstGame->iDice = 1;
  pstGame->iConsecutiveSixes = 0;
  pstGame->iRollCount = 0;
  pstGame->fDiceTimer = 0.0f;
  pstGame->fMoveTimer = MOVE_TIMEOUT;

  for (i = 0; i < PLAYER_COUNT; i++) {
    for (j = 0; j < PIECE_COUNT; j++) {

      pstGame->aastPieces[i][j].iPosition =
        PIECE_AT_BASE;
    }
  }
}
static int iCanMovePiece(
  const GAME *pstGame,
  int iPiece)
{
  int iPosition;

  iPosition =
    pstGame->aastPieces
      [pstGame->iPlayer][iPiece].iPosition;

  /* Peca ja finalizada. */

  if (iPosition == FINISH_POSITION)
    return 0;

  /* Para sair da base precisa tirar 6. */

  if (iPosition == PIECE_AT_BASE)
    return pstGame->iDice == 6;

  /* Nao pode ultrapassar a chegada. */

  if (iPosition + pstGame->iDice > FINISH_POSITION)
    return 0;

  return 1;
}
/*
 * HEURISTICA 2.0
 *
 * Risco: enumeracao das faces do dado, em ate tres lancamentos
 * do mesmo adversario. Maximiza a chance de captura do alvo.
 * A combinacao dos riscos dos adversarios usa o tabuleiro fixo
 * como aproximacao; nao e a probabilidade exata da partida.
 *
 * Nenhuma avaliacao consome rand() ou modifica o GAME real.
 */
#define CPU_RISK_DEPTH 3

typedef struct {
  double dProgress;
  double dCapture;
  double dRisk;
  double dMobility;
  double dFuture;
  double dCompetitive;
  int iDepth;
  int iContinuous;
  int iDeltaRisk;
  int iRecovery;
  int iGroupRisk;
  int iRestrictions;
} CPU_CONFIG;

/* Peso de risco 0.75 selecionado no treino e reavaliado em outro lote. */
static CPU_CONFIG gstCpuConfig = {
  1.0, 1.0, 0.75, 1.0, 1.0, 1.0,
  CPU_RISK_DEPTH, 1, 1, 1, 1, 1
};

#ifndef LUDO_HEADLESS
static void vReportConfig(void)
{
  fprintf(gfpAi, "[RiskDepth \"%d\"]\n[RiskWeight \"%.6f\"]\n"
                  "[ProgressWeight \"%.6f\"]\n[CaptureWeight \"%.6f\"]\n"
                  "[MobilityWeight \"%.6f\"]\n[FutureWeight \"%.6f\"]\n"
                  "[CompetitiveWeight \"%.6f\"]\n\n",
          gstCpuConfig.iDepth, gstCpuConfig.dRisk, gstCpuConfig.dProgress,
          gstCpuConfig.dCapture, gstCpuConfig.dMobility,
          gstCpuConfig.dFuture, gstCpuConfig.dCompetitive);
}
#endif

typedef struct {
  double dScore;
  double dLossRisk;
  double dRiskBefore;
  double dRiskAfter;
  double dFuture;
  int iRestriction;
  int iPosition;
} CPU_MOVE;

static int iGetQuadrant(int iPosition)
{
  if (iPosition < 0)
    return 1;
  if (iPosition >= 3 * (PATH_SIZE / 4))
    return 4;
  return iPosition / (PATH_SIZE / 4) + 1;
}

static int iGetExchangeValue(int iPosition)
{
  return iGetQuadrant(iPosition) >= 3 ? 2 : 1;
}

static double dGetUsageValue(int iPosition)
{
  int iQuadrant, iOffset, iSpan;
  double dStart, dEnd;

  if (iPosition < 0)
    return 1.0;
  iQuadrant = iGetQuadrant(iPosition);
  dStart = (double)(1 << (iQuadrant - 1));

  if (!gstCpuConfig.iContinuous)
    return dStart;

  /* Ancoras 1, 2, 4, 8; continua valorizando no Q4. */
  if (iQuadrant == 4) {
    if (iPosition >= HOME_START)
      return 10.0;
    return 8.0 + 2.0 * (iPosition - 39) / (HOME_START - 39);
  }
  iSpan = PATH_SIZE / 4;
  iOffset = iPosition - (iQuadrant - 1) * iSpan;
  dEnd = dStart * 2.0;
  return dStart + (dEnd - dStart) * iOffset / iSpan;
}

static int iCountFinished(const GAME *pstGame, int iPlayer)
{
  int i, iCount;

  iCount = 0;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (pstGame->aastPieces[iPlayer][i].iPosition == FINISH_POSITION)
      iCount++;
  }
  return iCount;
}

static int iCountActive(const GAME *pstGame, int iPlayer)
{
  int i, iCount, iPosition;

  iCount = 0;
  for (i = 0; i < PIECE_COUNT; i++) {
    iPosition = pstGame->aastPieces[iPlayer][i].iPosition;
    if (iPosition >= 0 && iPosition < FINISH_POSITION)
      iCount++;
  }
  return iCount;
}

static double dStrategicMultiplier(int iFinished)
{
  static const double adMultiplier[PIECE_COUNT + 1] = {
    1.0, 1.5, 2.0, 4.0, 4.0
  };
  return adMultiplier[iFinished];
}

/*
 * DP da peca isolada: primeiro alcance de uma posicao e chegada
 * exata. Sem capturas, sem disputar dados com outras pecas.
 * Cada entrada e medida em numero esperado de lancamentos proprios.
 */
static double gadRecovery[FINISH_POSITION + 1];
static double gadRemaining[FINISH_POSITION + 2];
static int giCostsReady = 0;

static void vInitCosts(void)
{
  double adExpected[FINISH_POSITION + 1];
  double dSum;
  int iTarget, iPosition, iDice, iCount;

  if (giCostsReady)
    return;

  for (iTarget = 0; iTarget <= FINISH_POSITION; iTarget++) {
    adExpected[iTarget] = 0.0;
    for (iPosition = iTarget - 1; iPosition >= 0; iPosition--) {
      dSum = 0.0;
      iCount = 0;
      for (iDice = 1; iDice <= 6; iDice++) {
        if (iPosition + iDice < iTarget)
          dSum += adExpected[iPosition + iDice];
        iCount++;
      }
      adExpected[iPosition] = (6.0 + dSum) / iCount;
    }
    gadRecovery[iTarget] = 6.0 + adExpected[0];
  }

  gadRemaining[FINISH_POSITION + 1] = 0.0;
  for (iPosition = FINISH_POSITION - 1; iPosition >= 0; iPosition--) {
    dSum = 0.0;
    iCount = 0;
    for (iDice = 1; iDice <= 6; iDice++) {
      if (iPosition + iDice <= FINISH_POSITION) {
        dSum += gadRemaining[iPosition + iDice + 1];
        iCount++;
      }
    }
    gadRemaining[iPosition + 1] = (6.0 + dSum) / iCount;
  }
  gadRemaining[0] = 6.0 + gadRemaining[1];
  giCostsReady = 1;
}

static double dRecoveryCost(int iPosition)
{
  if (iPosition < 0)
    return 0.0;
  vInitCosts();
  if (!gstCpuConfig.iRecovery)
    return 6.0 + (iGetQuadrant(iPosition) - 1) * 4.0;
  return gadRecovery[iPosition];
}

static double dRemainingCost(int iPosition)
{
  vInitCosts();
  return gadRemaining[iPosition + 1];
}

static double dAssetValue(int iPosition, int iFinished)
{
  return dRecoveryCost(iPosition) * iGetExchangeValue(iPosition) *
         (1.0 + dGetUsageValue(iPosition) / 8.0) *
         dStrategicMultiplier(iFinished);
}

static int iIsProtectedCell(const GAME *pstGame, int iPlayer, int iPiece)
{
  int iIndex;

  iIndex = iGetAbsolutePosition(pstGame, iPlayer, iPiece);
  return iIndex < 0 || iIsSafeCell(iIndex) ||
         iCountCellPieces(pstGame, iIndex, iPlayer, iPiece) >= 1;
}

/* Poda pela distancia maxima que ainda poderia ser percorrida. */
static int iCanReachTarget(const GAME *pstGame, int iTarget, int iDepth)
{
  int iRelative, iPosition, i;

  iRelative = (iTarget - gaiStart[pstGame->iPlayer] + PATH_SIZE) % PATH_SIZE;
  if (iRelative >= HOME_START)
    return 0;

  for (i = 0; i < PIECE_COUNT; i++) {
    iPosition = pstGame->aastPieces[pstGame->iPlayer][i].iPosition;
    if (iPosition == PIECE_AT_BASE) {
      if (iRelative > 0 && iRelative <= 6 * (iDepth - 1))
        return 1;
    }
    else if (iPosition < HOME_START && iRelative > iPosition &&
             iRelative - iPosition <= 6 * iDepth)
      return 1;
  }
  return 0;
}

/*
 * Probabilidade condicional de capturar o alvo neste turno,
 * supondo que o atacante escolha a melhor acao para esse fim.
 * Cada face conta uma vez (MAX entre pecas, media entre dados).
 * O motor real resolve capturas, fim de turno e bonus.
 */
static double dThreatTurn(const GAME *pstGame, int iOwner, int iPiece,
                          int iDepth)
{
  GAME stRoll, stAfter;
  double dTotal, dBest, dValue;
  int iDice, i, iTarget, iAttacker, iPrevious;

  if (iDepth <= 0)
    return 0.0;

  iTarget = iGetAbsolutePosition(pstGame, iOwner, iPiece);
  if (iTarget < 0 || iIsSafeCell(iTarget) ||
      !iCanReachTarget(pstGame, iTarget, iDepth))
    return 0.0;

  iAttacker = pstGame->iPlayer;
  dTotal = 0.0;

  for (iDice = 1; iDice <= 6; iDice++) {
    stRoll = *pstGame;
    vResolveDice(&stRoll, iDice);
    dBest = 0.0;

    if (stRoll.eState == GAME_END_TURN) {
      vEndTurn(&stRoll, 0);
      if (iDepth > 1 && stRoll.iPlayer == iAttacker)
        dBest = dThreatTurn(&stRoll, iOwner, iPiece, iDepth - 1);
    }
    else {
      iPrevious = -2;
      for (i = 0; i < PIECE_COUNT; i++) {
        if (!iCanMovePiece(&stRoll, i))
          continue;

        /* Pecas com progresso identico produzem a mesma transicao. */
        if (stRoll.aastPieces[iAttacker][i].iPosition == iPrevious)
          continue;
        iPrevious = stRoll.aastPieces[iAttacker][i].iPosition;

        stAfter = stRoll;
        vMovePiece(&stAfter, i);

        if (stAfter.aastPieces[iOwner][iPiece].iPosition == PIECE_AT_BASE) {
          dBest = 1.0;
          break;
        }
        if (iDepth > 1 && stAfter.eState != GAME_OVER &&
            stAfter.iPlayer == iAttacker) {
          dValue = dThreatTurn(&stAfter, iOwner, iPiece, iDepth - 1);
          if (dValue > dBest)
            dBest = dValue;
          if (dBest >= 1.0)
            break;
        }
      }
    }
    dTotal += dBest;
  }
  return dTotal / 6.0;
}

/*
 * Estimativa de exposicao no ciclo dos adversarios.
 * A protecao de agrupamentos e avaliada no estado fornecido.
 * O produto usa os turnos isolados; nao simula as interacoes
 * entre adversarios (nem cadeias de bonus alem do horizonte).
 */
static double dCaptureRisk(const GAME *pstGame, int iPlayer, int iPiece,
                           int iDepth)
{
  GAME stEnemy;
  double dSurvival;
  int i, iEnemy;

  if (iIsProtectedCell(pstGame, iPlayer, iPiece))
    return 0.0;
  dSurvival = 1.0;
  for (i = 1; i < PLAYER_COUNT; i++) {
    iEnemy = (iPlayer + i) % PLAYER_COUNT;
    stEnemy = *pstGame;
    stEnemy.iPlayer = iEnemy;
    stEnemy.iConsecutiveSixes = 0;
    stEnemy.eState = GAME_WAIT_DICE;
    dSurvival *= 1.0 - dThreatTurn(&stEnemy, iPlayer, iPiece, iDepth);
  }
  return 1.0 - dSurvival;
}

static double dPieceLoss(const GAME *pstGame, int iPlayer, int iPiece,
                        double dRisk)
{
  int iPosition;

  iPosition = pstGame->aastPieces[iPlayer][iPiece].iPosition;
  return dRisk * dAssetValue(iPosition, iCountFinished(pstGame, iPlayer));
}

/* Indice competitivo: nao e uma probabilidade de vitoria. */
static double dCompetitiveThreat(const GAME *pstGame, int iPlayer)
{
  double dProgress, dExposure, dFinishNext, dInitial;
  int i, iPosition, iFinished, iDice;
  unsigned int uFinishFaces;

  iFinished = iCountFinished(pstGame, iPlayer);
  dInitial = dRemainingCost(PIECE_AT_BASE);
  dProgress = 0.0;
  dExposure = 0.0;
  dFinishNext = 0.0;
  uFinishFaces = 0U;

  for (i = 0; i < PIECE_COUNT; i++) {
    iPosition = pstGame->aastPieces[iPlayer][i].iPosition;
    if (iPosition == FINISH_POSITION)
      continue;
    dProgress += 1.0 - dRemainingCost(iPosition) / dInitial;
    dExposure += dCaptureRisk(pstGame, iPlayer, i, 1);
    if (iPosition >= FINISH_POSITION - 6)
      uFinishFaces |= 1U << (FINISH_POSITION - iPosition - 1);
  }
  for (iDice = 0; iDice < 6; iDice++) {
    if (uFinishFaces & (1U << iDice))
      dFinishNext += 1.0 / 6.0;
  }

  return (2.0 * iFinished + dProgress - 0.25 * dExposure +
          (iFinished == PIECE_COUNT - 1 ? 6.0 : 2.0) * dFinishNext) /
         (2.0 * PIECE_COUNT + 1.0);
}

static int iLowDiceRisk(const GAME *pstGame, int iPiece)
{
  int iIndex;

  if (pstGame->iDice == 1)
    return 3;
  if (pstGame->iDice == 2)
    return 2;
  iIndex = iGetAbsolutePosition(pstGame, pstGame->iPlayer, iPiece);
  if (pstGame->iDice == 3 && iIndex >= 0 &&
      iIndex % (PATH_SIZE / 4) == 0 &&
      iIndex != gaiStart[pstGame->iPlayer])
    return 1;
  return 0;
}

/* Qualidade das proximas oportunidades em tabuleiro fixo. */
static double dNextOpportunity(const GAME *pstGame, int iPlayer,
                               int iPiece, int iExtra)
{
  GAME stRoll, stAfter;
  double dTotal;
  int iDice, iSafe;

  if (pstGame->aastPieces[iPlayer][iPiece].iPosition == FINISH_POSITION)
    return 0.0;

  dTotal = 0.0;
  for (iDice = 1; iDice <= 6; iDice++) {
    stRoll = *pstGame;
    stRoll.iPlayer = iPlayer;
    if (!iExtra)
      stRoll.iConsecutiveSixes = 0;
    vResolveDice(&stRoll, iDice);

    if (stRoll.eState != GAME_SELECT_PIECE ||
        !iCanMovePiece(&stRoll, iPiece))
      continue;

    stAfter = stRoll;
    vMovePiece(&stAfter, iPiece);
    iSafe = iIsProtectedCell(&stAfter, iPlayer, iPiece);
    if (iSafe)
      dTotal += 1.0;
    else
      dTotal += 0.5 * (1.0 -
                       dCaptureRisk(&stAfter, iPlayer, iPiece, 1));
  }
  return dTotal / 6.0;
}

/* Numero esperado de alternativas legais distintas no proximo dado. */
static double dMobility(const GAME *pstGame, int iPlayer, int iExtra)
{
  GAME stRoll;
  int iDice, i, j, iPosition, iCount, iDuplicate;

  iCount = 0;
  for (iDice = 1; iDice <= 6; iDice++) {
    stRoll = *pstGame;
    stRoll.iPlayer = iPlayer;
    if (!iExtra)
      stRoll.iConsecutiveSixes = 0;
    vResolveDice(&stRoll, iDice);
    if (stRoll.eState != GAME_SELECT_PIECE)
      continue;
    for (i = 0; i < PIECE_COUNT; i++) {
      if (!iCanMovePiece(&stRoll, i))
        continue;
      iPosition = stRoll.aastPieces[iPlayer][i].iPosition;
      iDuplicate = 0;
      for (j = 0; j < i; j++) {
        if (stRoll.aastPieces[iPlayer][j].iPosition == iPosition)
          iDuplicate = 1;
      }
      if (!iDuplicate)
        iCount++;
    }
  }
  return iCount / 6.0;
}

static CPU_MOVE stEvaluateMove(const GAME *pstGame, int iPiece,
                              const double *padRiskBefore,
                              const double *padThreat)
{
  static const double adActivation[PIECE_COUNT] = {20.0, 9.0, 4.0, 1.0};
  GAME stAfter;
  CPU_MOVE stMove;
  double dUse, dProgress, dCapture, dLossBefore, dLossAfter;
  double dLoss, dRisk, dDeparture, dCompetitive, dTargetValue, dLeader;
  int i, j, iPlayer, iPosition, iDestination, iQuadrant, iOwnFinished;
  int iEnemyPosition, iEnemyFinished, iCaptured, iStrategic;
  int iBeforeSafe, iAfterSafe, iExtra, iLowRisk, iAfterFinished;

  iPlayer = pstGame->iPlayer;
  iPosition = pstGame->aastPieces[iPlayer][iPiece].iPosition;
  iQuadrant = iGetQuadrant(iPosition);
  iOwnFinished = iCountFinished(pstGame, iPlayer);
  dUse = dGetUsageValue(iPosition);
  iBeforeSafe = iIsProtectedCell(pstGame, iPlayer, iPiece);
  iLowRisk = iLowDiceRisk(pstGame, iPiece);

  /* Motor unico: a simulacao inclui todos os efeitos da jogada. */
  stAfter = *pstGame;
  vMovePiece(&stAfter, iPiece);
  iDestination = stAfter.aastPieces[iPlayer][iPiece].iPosition;
  iAfterFinished = iCountFinished(&stAfter, iPlayer);
  iAfterSafe = iIsProtectedCell(&stAfter, iPlayer, iPiece);
  iExtra = stAfter.eState != GAME_OVER && stAfter.iPlayer == iPlayer;

  stMove.iPosition = iPosition;
  stMove.iRestriction = 0;
  stMove.dRiskBefore = padRiskBefore[iPiece];
  stMove.dRiskAfter = 0.0;
  stMove.dFuture = 0.0;
  stMove.dLossRisk = 0.0;
  stMove.dScore = 0.0;
  if (stAfter.eState == GAME_OVER) {
    stMove.dScore = 1.0e9;
    return stMove;
  }

  dProgress = (dRemainingCost(iPosition) - dRemainingCost(iDestination)) *
              (3.0 + 0.65 * dUse);
  if (iPosition == PIECE_AT_BASE)
    dProgress = 5.0 + gstCpuConfig.dMobility *
                adActivation[iCountActive(pstGame, iPlayer)];

  if (iPosition < HOME_START && iDestination >= HOME_START)
    dProgress += 24.0;
  if (iDestination == FINISH_POSITION)
    dProgress += 10000.0;

  dCapture = 0.0;
  dLeader = 0.0;
  for (i = 0; i < PLAYER_COUNT; i++) {
    if (i != iPlayer && padThreat[i] > dLeader)
      dLeader = padThreat[i];
  }
  iCaptured = 0;
  iStrategic = 0;
  for (i = 0; i < PLAYER_COUNT; i++) {
    if (i == iPlayer)
      continue;
    iEnemyFinished = iCountFinished(pstGame, i);
    for (j = 0; j < PIECE_COUNT; j++) {
      iEnemyPosition = pstGame->aastPieces[i][j].iPosition;
      if (iEnemyPosition < 0 ||
          stAfter.aastPieces[i][j].iPosition != PIECE_AT_BASE)
        continue;

      iCaptured++;
      dCompetitive = 1.0 + gstCpuConfig.dCompetitive *
                           (2.0 * padThreat[i] - padThreat[iPlayer] - dLeader);
      if (dCompetitive < 0.4)
        dCompetitive = 0.4;
      dTargetValue = dAssetValue(iEnemyPosition, iEnemyFinished) *
                     dCompetitive;
      if (iEnemyPosition >= HOME_START - 6)
        dTargetValue *= 1.25;

      /* Excecao Q3 -> Q4: conserva a regra do placar aprovada. */
      if (iQuadrant == 3 && iGetQuadrant(iEnemyPosition) == 4 &&
          iEnemyFinished >= iOwnFinished && pstGame->iDice > 1) {
        iStrategic = 1;
        dTargetValue *= 1.35;
        if (iEnemyFinished == PIECE_COUNT - 1)
          dTargetValue *= 1.25;
      }
      dCapture += dTargetValue;
    }
  }

  dLossBefore = 0.0;
  dLossAfter = 0.0;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (i != iPiece && !gstCpuConfig.iGroupRisk)
      continue;
    dRisk = dCaptureRisk(&stAfter, iPlayer, i, gstCpuConfig.iDepth);
    if (i == iPiece)
      stMove.dRiskAfter = dRisk;

    dLossBefore += dPieceLoss(pstGame, iPlayer, i, padRiskBefore[i]);
    dLossAfter += dRisk *
      dAssetValue(stAfter.aastPieces[iPlayer][i].iPosition, iOwnFinished);
  }
  /* Usa o mesmo multiplicador antes/depois para comparar perdas. */
  dLoss = dLossAfter - (gstCpuConfig.iDeltaRisk ? dLossBefore : 0.0);

  /* O proximo dado e avaliado sem recursao da propria heuristica. */
  if (gstCpuConfig.dFuture != 0.0)
    stMove.dFuture = dNextOpportunity(&stAfter, iPlayer, iPiece, iExtra);
  if (iExtra && dLoss > 0.0)
    dLoss *= 1.0 - 0.5 * stMove.dFuture;

  dDeparture = 0.0;
  if (iQuadrant >= 3 && !iAfterSafe) {
    if (iBeforeSafe) {
      dDeparture = iLowRisk * dUse * dStrategicMultiplier(iOwnFinished);
      if (stMove.dRiskAfter > 0.0)
        stMove.iRestriction = 2;
    }
    if (iCaptured > 0 && (pstGame->iDice == 1 ||
                          stMove.dRiskAfter > 0.0))
      stMove.iRestriction = 2;
    if (iStrategic)
      stMove.iRestriction = 0;
  }

  /* Nao transforma uma preferencia por dados altos em ilegalidade. */
  if (!gstCpuConfig.iRestrictions)
    stMove.iRestriction = 0;
  if (iDestination == FINISH_POSITION)
    stMove.iRestriction = 0;

  stMove.dLossRisk = dLossAfter + dDeparture;
  stMove.dScore = gstCpuConfig.dProgress * dProgress +
                  gstCpuConfig.dCapture * dCapture -
                  gstCpuConfig.dRisk * (dLoss + dDeparture) +
                  gstCpuConfig.dMobility * 5.0 *
                  (dMobility(&stAfter, iPlayer, iExtra) -
                   dMobility(pstGame, iPlayer, 0)) +
                  gstCpuConfig.dFuture * (iExtra ? 8.0 : 4.0) *
                  stMove.dFuture;

  if (iAfterSafe && iDestination < FINISH_POSITION)
    stMove.dScore += 3.0 + dGetUsageValue(iDestination);
  if (iAfterFinished > iOwnFinished)
    stMove.dScore += 100.0;
  return stMove;
}

/* Restricoes estrategicas nao impedem uma jogada legal obrigatoria. */
static int iBetterCpuMove(CPU_MOVE stMove, CPU_MOVE stBest)
{
  if (stMove.iRestriction != stBest.iRestriction)
    return stMove.iRestriction < stBest.iRestriction;
  if (stMove.iRestriction > 0 &&
      fabs(stMove.dLossRisk - stBest.dLossRisk) > 1.0e-9)
    return stMove.dLossRisk < stBest.dLossRisk;
  if (fabs(stMove.dScore - stBest.dScore) > 1.0e-9)
    return stMove.dScore > stBest.dScore;
  return stMove.iPosition < stBest.iPosition;
}

static int iSelectCpuPiece(const GAME *pstGame)
{
  CPU_MOVE stMove, stBest = {0};
  double adRiskBefore[PIECE_COUNT], adThreat[PLAYER_COUNT];
  int i, iBest;
#ifndef LUDO_HEADLESS
  char szFrom[16], szTo[16];
  int iPosition;
  int iTrace;

  iTrace = gfpAi != NULL && giPendingRoll;
  if (iTrace)
    fprintf(gfpAi, "MOVE=%04lu PLAYER=%c DICE=%d SOURCE=%s SIXES=%d\n",
            gulEvent, gacPlayerCode[pstGame->iPlayer], pstGame->iDice,
            pstGame->iPlayer == HUMAN_PLAYER ? "TIMEOUT" : "CPU",
            pstGame->iConsecutiveSixes);
#endif

  iBest = -1;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (iCanMovePiece(pstGame, i)) {
      if (iBest == -1)
        iBest = i;
      else if (pstGame->aastPieces[pstGame->iPlayer][i].iPosition !=
               pstGame->aastPieces[pstGame->iPlayer][iBest].iPosition) {
        iBest = -2;
        break;
      }
    }
  }
  if (iBest >= -1) {
#ifndef LUDO_HEADLESS
    if (iTrace) {
      /* Caminho curto: nao inventa pontuacoes que nao foram calculadas. */
      for (i = 0; i < PIECE_COUNT; i++) {
        if (!iCanMovePiece(pstGame, i))
          continue;
        iPosition = pstGame->aastPieces[pstGame->iPlayer][i].iPosition;
        vLanPosition(szFrom, iPosition);
        vLanPosition(szTo, iPosition == PIECE_AT_BASE ?
                     0 : iPosition + pstGame->iDice);
        fprintf(gfpAi, "PIECE=%c%d FROM=%s TO=%s EVALUATED=NO\n",
                gacPlayerCode[pstGame->iPlayer], i + 1, szFrom, szTo);
      }
      if (iBest >= 0)
        fprintf(gfpAi, "SELECTED=%c%d REASON=FORCED_OR_EQUIVALENT\n\n",
                gacPlayerCode[pstGame->iPlayer], iBest + 1);
      else
        fputs("SELECTED=- REASON=NO_LEGAL_MOVE\n\n", gfpAi);
      fflush(gfpAi);
    }
#endif
    return iBest; /* Nenhuma, uma unica ou pecas equivalentes. */
  }

  for (i = 0; i < PIECE_COUNT; i++)
    adRiskBefore[i] = dCaptureRisk(pstGame, pstGame->iPlayer, i,
                                 gstCpuConfig.iDepth);
  for (i = 0; i < PLAYER_COUNT; i++)
    adThreat[i] = gstCpuConfig.dCompetitive != 0.0 ?
                  dCompetitiveThreat(pstGame, i) : 0.0;

  iBest = -1;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (!iCanMovePiece(pstGame, i))
      continue;
    stMove = stEvaluateMove(pstGame, i, adRiskBefore, adThreat);
#ifndef LUDO_HEADLESS
    if (iTrace) {
      iPosition = stMove.iPosition;
      vLanPosition(szFrom, iPosition);
      vLanPosition(szTo, iPosition == PIECE_AT_BASE ?
                   0 : iPosition + pstGame->iDice);
      fprintf(gfpAi, "PIECE=%c%d FROM=%s TO=%s EXCHANGE=%d USAGE=%.6f "
                      "RISK_BEFORE=%.6f ",
              gacPlayerCode[pstGame->iPlayer], i + 1, szFrom, szTo,
              iGetExchangeValue(iPosition), dGetUsageValue(iPosition),
              stMove.dRiskBefore);
      if (stMove.dScore == 1.0e9)
        fprintf(gfpAi, "RISK_AFTER=0 LOSS_RISK=NA FUTURE=NA "
                        "RESTRICTION=%d SCORE=%.6f REASON=WIN\n",
                stMove.iRestriction, stMove.dScore);
      else
        fprintf(gfpAi, "RISK_AFTER=%.6f LOSS_RISK=%.6f FUTURE=%.6f "
                        "RESTRICTION=%d SCORE=%.6f\n",
                stMove.dRiskAfter, stMove.dLossRisk, stMove.dFuture,
                stMove.iRestriction, stMove.dScore);
    }
#endif
    if (iBest < 0 || iBetterCpuMove(stMove, stBest)) {
      stBest = stMove;
      iBest = i;
    }
  }
#ifndef LUDO_HEADLESS
  if (iTrace) {
    fprintf(gfpAi, "SELECTED=%c%d\n\n",
            gacPlayerCode[pstGame->iPlayer], iBest + 1);
    fflush(gfpAi);
  }
#endif
  return iBest;
}

static int iCountPossibleMoves(const GAME *pstGame)
{
  int i;
  int iCount;

  iCount = 0;

  for (i = 0; i < PIECE_COUNT; i++) {

    if (iCanMovePiece(pstGame, i))
      iCount++;
  }

  return iCount;
}
/* Resolve apenas o resultado oficial, nao os quadros da animacao. */
static void vResolveDice(GAME *pstGame, int iDice)
{
  pstGame->iDice = iDice;
  if (iDice == 6)
    pstGame->iConsecutiveSixes++;
  else
    pstGame->iConsecutiveSixes = 0;

  pstGame->fDiceTimer = 0.0f;
  if (pstGame->iConsecutiveSixes >= MAX_CONSECUTIVE_SIXES ||
      iCountPossibleMoves(pstGame) == 0)
    pstGame->eState = GAME_END_TURN;
  else
    pstGame->eState = GAME_SELECT_PIECE;
}
static void vNextTurn(GAME *pstGame)
{
  pstGame->iConsecutiveSixes = 0;
  pstGame->iPlayer =
    (pstGame->iPlayer + 1) % PLAYER_COUNT;

  pstGame->eState = GAME_WAIT_DICE;
}
static void vEndTurn(GAME *pstGame, int iExtraRoll)
{
  pstGame->fDiceTimer = 0.0f;
  pstGame->fMoveTimer = MOVE_TIMEOUT;

  if (pstGame->eState == GAME_END_TURN ||
      pstGame->iConsecutiveSixes >= MAX_CONSECUTIVE_SIXES) {
    vNextTurn(pstGame);
    return;
  }

  if (iExtraRoll || pstGame->iDice == 6) {

    /* Mesmo jogador joga novamente. */

    pstGame->eState = GAME_WAIT_DICE;
  }
  else {

    vNextTurn(pstGame);
  }
}
static int iPlayerWon(const GAME *pstGame)
{
  return iCountFinished(pstGame, pstGame->iPlayer) == PIECE_COUNT;
}
static void vMovePiece(GAME *pstGame, int iPiece)
{
  PIECE *pstPiece;
  int iCaptured;
  int iExtraRoll;

  if (!iCanMovePiece(pstGame, iPiece))
    return;

  pstPiece =
    &pstGame->aastPieces
      [pstGame->iPlayer][iPiece];

  if (pstPiece->iPosition == PIECE_AT_BASE) {

    pstPiece->iPosition = 0;
  }
  else {

    pstPiece->iPosition += pstGame->iDice;
  }

  /* Verifica a captura de adversarios. */

  iCaptured = iCapturePieces(pstGame, iPiece);

  /* Verifica a condicao de vitoria. */

  if (iPlayerWon(pstGame)) {

    pstGame->eState = GAME_OVER;
    return;
  }

  /* Captura e chegada concedem um unico bonus por jogada. */
  iExtraRoll = iCaptured > 0 ||
               pstPiece->iPosition == FINISH_POSITION;

  /* O segundo seis nao reinicia a sequencia, mesmo com bonus. */
  if (iExtraRoll && pstGame->iConsecutiveSixes < 2)
    pstGame->iConsecutiveSixes = 0;

  vEndTurn(pstGame, iExtraRoll);
}
#ifndef LUDO_HEADLESS
static int iSelectPiece(const GAME *pstGame)
{
  PIECE_RENDER stRender;
  Vector2 vMouse;
  int i;

#ifdef __ANDROID__
  if (!iLudoDown()) return -1;
  vMouse = vLudoPoint();
  if (vMouse.x >= BOARD_SIZE) {
    for (i = 0; i < PIECE_COUNT; i++)
      if (iCanMovePiece(pstGame, i) && vMouse.y >= 680 && vMouse.y < 736 &&
          vMouse.x >= BOARD_SIZE + 8 + i*54 && vMouse.x < BOARD_SIZE + 58 + i*54)
        return i;
    return -1;
  }
#else
  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    return -1;

  vMouse = GetMousePosition();
#endif

  for (i = PIECE_COUNT - 1; i >= 0; i--) {

    if (!iCanMovePiece(pstGame, i))
      continue;

    stRender = stGetPieceRender(
      pstGame,
      pstGame->iPlayer,
      i
    );

    if (CheckCollisionPointCircle(
          vMouse,
          stRender.vPosition,
          stRender.fSize * 0.60f)) {

      return i;
    }
  }

  return -1;
}
/* Desenha uma celula do tabuleiro. */

static void vDrawCell(int iX, int iY, Color cColor)
{
  DrawRectangle(
    iX * CELL_SIZE,
    iY * CELL_SIZE,
    CELL_SIZE,
    CELL_SIZE,
    cColor
  );

  DrawRectangleLines(
    iX * CELL_SIZE,
    iY * CELL_SIZE,
    CELL_SIZE,
    CELL_SIZE,
    BLACK
  );
}

/* Desenha uma estrela de cinco pontas. */

static void vDrawStar(int iX, int iY, Color cColor)
{
  Vector2 avPoints[10];
  Vector2 vCenter;
  float fAngle;
  float fRadius;
  int i;

  vCenter.x = (iX + 0.5f) * CELL_SIZE;
  vCenter.y = (iY + 0.5f) * CELL_SIZE;

  for (i = 0; i < 10; i++) {
    fAngle = (float)(i * PI_VALUE / 5.0
                   - PI_VALUE / 2.0);

    fRadius = (i % 2 == 0)
            ? CELL_SIZE * 0.25f
            : CELL_SIZE * 0.12f;

    avPoints[i].x = vCenter.x
                  + (float)cos(fAngle) * fRadius;

    avPoints[i].y = vCenter.y
                  + (float)sin(fAngle) * fRadius;
  }

  for (i = 0; i < 10; i++) {
    DrawTriangle(
      vCenter,
      avPoints[(i + 1) % 10],
      avPoints[i],
      cColor
    );
  }
}

/* Desenha uma das quatro bases. */

static void vDrawBase(int iX, int iY, Color cColor)
{
  int iBaseX;
  int iBaseY;
  int iSize;
  int iMargin;
  int iCenterX;
  int iCenterY;
  int i;
  int j;
  float fRadius;

  iBaseX = iX * CELL_SIZE;
  iBaseY = iY * CELL_SIZE;
  iSize = 6 * CELL_SIZE;
  iMargin = (int)(CELL_SIZE * 0.7f);
  fRadius = CELL_SIZE * 0.52f;

  DrawRectangle(
    iBaseX,
    iBaseY,
    iSize,
    iSize,
    cColor
  );

  DrawRectangle(
    iBaseX + iMargin,
    iBaseY + iMargin,
    iSize - 2 * iMargin,
    iSize - 2 * iMargin,
    WHITE
  );

  DrawRectangleLines(
    iBaseX + iMargin,
    iBaseY + iMargin,
    iSize - 2 * iMargin,
    iSize - 2 * iMargin,
    DARKGRAY
  );

  for (i = 0; i < 2; i++) {
    for (j = 0; j < 2; j++) {
      iCenterX = iBaseX +
        (int)((1.93f + i * 2.14f) * CELL_SIZE);

      iCenterY = iBaseY +
        (int)((1.93f + j * 2.14f) * CELL_SIZE);

      DrawCircle(
        iCenterX,
        iCenterY,
        fRadius,
        cColor
      );

      DrawCircleLines(
        iCenterX,
        iCenterY,
        fRadius,
        DARKGRAY
      );
    }
  }

  DrawRectangleLines(
    iBaseX,
    iBaseY,
    iSize,
    iSize,
    BLACK
  );
}

static void vDrawPiece(float fX, float fY,
                       float fSize, Color cColor)
{
  Vector2 vTop;
  Vector2 vLeft;
  Vector2 vRight;
  Vector2 vHead;
  float fRadius;
  float fBorder;

  fRadius = fSize * 0.23f;
  fBorder = fSize * 0.05f;

  /* Corpo do peao. */

  vTop.x = fX;
  vTop.y = fY - fSize * 0.30f;

  vLeft.x = fX - fSize * 0.32f;
  vLeft.y = fY + fSize * 0.45f;

  vRight.x = fX + fSize * 0.32f;
  vRight.y = fY + fSize * 0.45f;

  DrawTriangle(vTop, vLeft, vRight, cColor);

  /* Contorno do corpo. */

  DrawLineEx(vTop, vLeft, fBorder, BLACK);
  DrawLineEx(vLeft, vRight, fBorder, BLACK);
  DrawLineEx(vRight, vTop, fBorder, BLACK);

  /* Cabeca do peao. */

  vHead.x = fX;
  vHead.y = fY - fSize * 0.30f;

  DrawCircleV(vHead, fRadius + fBorder, BLACK);
  DrawCircleV(vHead, fRadius, cColor);
}

static void vDrawPieces(const GAME *pstGame)
{
  PIECE_RENDER stRender;
  Color cColor;
  int i;
  int j;

  for (i = 0; i < PLAYER_COUNT; i++) {

    cColor = cGetPlayerColor(i);

    for (j = 0; j < PIECE_COUNT; j++) {

      stRender = stGetPieceRender(
        pstGame, i, j
      );

      /* Destaca as pecas selecionaveis. */

      if (pstGame->eState == GAME_SELECT_PIECE &&
          pstGame->iPlayer == i &&
          i == HUMAN_PLAYER &&
          iCanMovePiece(pstGame, j)) {

        DrawCircleV(
          stRender.vPosition,
          stRender.fSize * 0.65f,
          WHITE
        );

        DrawCircleLines(
          (int)stRender.vPosition.x,
          (int)stRender.vPosition.y,
          stRender.fSize * 0.65f,
          BLACK
        );
      }

      vDrawPiece(
        stRender.vPosition.x,
        stRender.vPosition.y,
        stRender.fSize,
        cColor
      );
    }
  }
}
static void vDrawPaths(void)
{
  int iX;
  int iY;

  for (iY = 0; iY < GRID_SIZE; iY++) {
    for (iX = 0; iX < GRID_SIZE; iX++) {
      if (
        ((iX >= 6 && iX <= 8) &&
         (iY < 6 || iY > 8))
        ||
        ((iY >= 6 && iY <= 8) &&
         (iX < 6 || iX > 8))
      ) {
        vDrawCell(iX, iY, WHITE);
      }
    }
  }

  /* Corredores de chegada. */

  for (iX = 1; iX <= 5; iX++)
    vDrawCell(iX, 7, gcGreen);

  for (iY = 1; iY <= 5; iY++)
    vDrawCell(7, iY, gcYellow);

  for (iX = 9; iX <= 13; iX++)
    vDrawCell(iX, 7, gcRed);

  for (iY = 9; iY <= 13; iY++)
    vDrawCell(7, iY, gcBlue);

  /* Casas iniciais. */

  vDrawCell(1,  6, gcGreen);
  vDrawCell(8,  1, gcYellow);
  vDrawCell(13, 8, gcRed);
  vDrawCell(6, 13, gcBlue);

  /* Estrelas das casas iniciais. */

  vDrawStar(1,  6, Fade(WHITE, 0.6f));
  vDrawStar(8,  1, Fade(WHITE, 0.6f));
  vDrawStar(13, 8, Fade(WHITE, 0.6f));
  vDrawStar(6, 13, Fade(WHITE, 0.6f));

  /* Casas seguras. */

  vDrawStar(6,  2, GRAY);
  vDrawStar(12, 6, GRAY);
  vDrawStar(8, 12, GRAY);
  vDrawStar(2,  8, GRAY);
}

/* Desenha os quatro triangulos centrais. */

static void vDrawCenter(void)
{
  Vector2 vTopLeft;
  Vector2 vTopRight;
  Vector2 vBottomLeft;
  Vector2 vBottomRight;
  Vector2 vCenter;

  vTopLeft.x = 6 * CELL_SIZE;
  vTopLeft.y = 6 * CELL_SIZE;

  vTopRight.x = 9 * CELL_SIZE;
  vTopRight.y = 6 * CELL_SIZE;

  vBottomLeft.x = 6 * CELL_SIZE;
  vBottomLeft.y = 9 * CELL_SIZE;

  vBottomRight.x = 9 * CELL_SIZE;
  vBottomRight.y = 9 * CELL_SIZE;

  vCenter.x = 7.5f * CELL_SIZE;
  vCenter.y = 7.5f * CELL_SIZE;

  DrawTriangle(
    vTopLeft, vCenter, vTopRight, gcYellow
  );

  DrawTriangle(
    vTopRight, vCenter, vBottomRight, gcRed
  );

  DrawTriangle(
    vBottomRight, vCenter, vBottomLeft, gcBlue
  );

  DrawTriangle(
    vBottomLeft, vCenter, vTopLeft, gcGreen
  );

  DrawLineV(vTopLeft, vBottomRight, BLACK);
  DrawLineV(vTopRight, vBottomLeft, BLACK);

  DrawRectangleLines(
    6 * CELL_SIZE,
    6 * CELL_SIZE,
    3 * CELL_SIZE,
    3 * CELL_SIZE,
    BLACK
  );
}

/* Desenha uma seta orientada para o centro. */

static void vDrawArrow(int iX, int iY,
                       int iDX, int iDY)
{
  Vector2 vStart;
  Vector2 vEnd;
  Vector2 vLeft;
  Vector2 vRight;
  float fX;
  float fY;
  float fSize;

  fX = (iX + 0.5f) * CELL_SIZE;
  fY = (iY + 0.5f) * CELL_SIZE;
  fSize = CELL_SIZE * 0.13f;

  vStart.x = fX - iDX * fSize;
  vStart.y = fY - iDY * fSize;

  vEnd.x = fX + iDX * fSize;
  vEnd.y = fY + iDY * fSize;

  vLeft.x = fX - iDY * fSize * 0.6f;
  vLeft.y = fY + iDX * fSize * 0.6f;

  vRight.x = fX + iDY * fSize * 0.6f;
  vRight.y = fY - iDX * fSize * 0.6f;

  DrawLineEx(vStart, vEnd, 2.0f, GRAY);
  DrawTriangle(vEnd, vRight, vLeft, GRAY);
}

/* Desenha o tabuleiro completo. */

static void vDrawBoard(void)
{
  vDrawBase(0, 0, gcGreen);
  vDrawBase(9, 0, gcYellow);
  vDrawBase(0, 9, gcBlue);
  vDrawBase(9, 9, gcRed);

  vDrawPaths();
  vDrawCenter();

  vDrawArrow(0,  7,  1,  0);
  vDrawArrow(7,  0,  0,  1);
  vDrawArrow(14, 7, -1,  0);
  vDrawArrow(7, 14,  0, -1);
}

#ifdef __ANDROID__
int main(int argc, char **argv)
#else
int main(void)
#endif
{
  GAME stGame;

  srand((unsigned int)time(NULL));

  vInitGame(&stGame);
  vReportOpen(&stGame);

  InitWindow(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    "Ludo"
  );

#ifdef __ANDROID__
  LudoSuspend();
  if (stLudoView().zoom < 0.7f)
    SetTextureFilter(GetFontDefault().texture, TEXTURE_FILTER_BILINEAR);
#endif
  SetTargetFPS(60);

  while (!WindowShouldClose()) {

    vUpdateGame(&stGame);
#ifdef __ANDROID__
    vLudoClear();
#endif

    BeginDrawing();

#ifdef __ANDROID__
    ClearBackground(DARKGRAY);
    BeginMode2D(stLudoView());
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, WHITE);
#else
    ClearBackground(WHITE);
#endif

    vDrawBoard();
    vDrawPieces(&stGame);
    vDrawHUD(&stGame);

#ifdef __ANDROID__
    if (giReportError || (gfpLan && (ferror(gfpLan) || ferror(gfpAi))))
      DrawText("Erro nos relatorios", 760, 5, 17, RED);
    EndMode2D();
#endif
    EndDrawing();
  }

  vReportClose(&stGame);
  CloseWindow();

  return 0;
}
#endif

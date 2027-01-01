/*
 * Laboratorio de Ludo: compilar separadamente de main.c.
 * gcc -std=c89 -pedantic -Wall -Wextra -O2 laboratorio.c -o laboratorio -lm
 * Nenhuma dependencia de Raylib. Politica anterior preservada abaixo.
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define LUDO_HEADLESS
#include "main.c"

/*
 * CPU: valor de troca, valor de uso e situacao da partida.
 * A avaliacao nao altera o estado real, nem consome rand().
 */

typedef struct {
  int iDirect;    /* Resultados distintos de 1 dado por adversario. */
  int iIndirect;  /* Resultados distintos de 6 + outro dado. */
} LEGACY_THREATS;

typedef struct {
  int iScore;
  int iRestriction; /* 0: normal; 1: cautela; 2: evitar. */
  int iLossRisk;
  int iPosition;
} LEGACY_CPU_MOVE;

static int iLegacyGetQuadrant(int iPosition)
{
  if (iPosition < 0)
    return 1;
  if (iPosition >= 3 * (PATH_SIZE / 4))
    return 4;

  return iPosition / (PATH_SIZE / 4) + 1;
}

static int iLegacyGetExchangeValue(int iPosition)
{
  return iLegacyGetQuadrant(iPosition) >= 3 ? 2 : 1;
}

static int iLegacyGetUsageValue(int iPosition)
{
  /* Q1 = 1, Q2 = 2, Q3 = 4, Q4 = 8. */
  return 1 << (iLegacyGetQuadrant(iPosition) - 1);
}

static int iLegacyCountFinished(const GAME *pstGame, int iPlayer)
{
  int i;
  int iCount;

  iCount = 0;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (pstGame->aastPieces[iPlayer][i].iPosition == FINISH_POSITION)
      iCount++;
  }
  return iCount;
}

static int iLegacyGetStrategicUsage(int iPosition, int iFinished)
{
  /* Escala x2: multiplicadores 1, 1.5, 2 e 4 sem float. */
  static const int aiMultiplier[PIECE_COUNT + 1] = {2, 3, 4, 8, 8};

  return iLegacyGetUsageValue(iPosition) * aiMultiplier[iFinished];
}

static int iLegacyIsProtectedCell(const GAME *pstGame, int iPlayer,
                            int iPiece)
{
  int iIndex;

  iIndex = iGetAbsolutePosition(pstGame, iPlayer, iPiece);

  /* Base e corredor final sao inacessiveis aos adversarios. */
  return iIndex < 0 || iIsSafeCell(iIndex) ||
         iCountCellPieces(pstGame, iIndex, iPlayer, iPiece) >= 1;
}

static LEGACY_THREATS stLegacyCountThreats(const GAME *pstGame, int iPlayer,
                              int iPiece)
{
  LEGACY_THREATS stThreats;
  int i, j, iRoll, iTarget, iRelative, iPosition, iDistance;
  unsigned int uDirect, uIndirect;

  stThreats.iDirect = 0;
  stThreats.iIndirect = 0;

  if (iLegacyIsProtectedCell(pstGame, iPlayer, iPiece))
    return stThreats;

  iTarget = iGetAbsolutePosition(pstGame, iPlayer, iPiece);

  for (i = 0; i < PLAYER_COUNT; i++) {
    if (i == iPlayer)
      continue;

    /* O destino precisa pertencer ao percurso comum do adversario. */
    iRelative = (iTarget - gaiStart[i] + PATH_SIZE) % PATH_SIZE;
    if (iRelative >= HOME_START)
      continue;

    uDirect = 0;
    uIndirect = 0;

    for (j = 0; j < PIECE_COUNT; j++) {
      iPosition = pstGame->aastPieces[i][j].iPosition;

      if (iPosition == PIECE_AT_BASE) {
        /* Um seis coloca a peca na saida, seguido de outro dado. */
        if (iRelative >= 1 && iRelative <= 6)
          uIndirect |= 1U << (iRelative - 1);
        continue;
      }

      if (iPosition >= HOME_START)
        continue;

      iDistance = iRelative - iPosition;

      if (iDistance >= 1 && iDistance <= 6)
        uDirect |= 1U << (iDistance - 1);
      else if (iDistance >= 7 && iDistance <= 12)
        uIndirect |= 1U << (iDistance - 7);
    }

    /* Duas pecas ameacando com o mesmo dado nao duplicam a chance. */
    for (iRoll = 0; iRoll < 6; iRoll++) {
      if (uDirect & (1U << iRoll))
        stThreats.iDirect++;
      if (uIndirect & (1U << iRoll))
        stThreats.iIndirect++;
    }
  }

  return stThreats;
}

/* Probabilidade qualitativa: uma ameaca direta vale 6 indiretas. */
static int iLegacyThreatWeight(LEGACY_THREATS stThreats)
{
  return 6 * stThreats.iDirect + stThreats.iIndirect;
}

static int iLegacyLowDiceRisk(const GAME *pstGame, int iPiece)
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

/*
 * Excecao estrategica: Q3 contra Q4, desde que o adversario nao
 * esteja atras no placar. Dado 1 continua sendo evitado.
 * Se ambos estiverem na ultima peca, a urgencia entra na pontuacao.
 */
static int iLegacyStrategicCapture(int iPosition, int iTargetPosition,
                              int iOwnFinished, int iEnemyFinished,
                              int iDice)
{
  return iLegacyGetQuadrant(iPosition) == 3 &&
         iLegacyGetQuadrant(iTargetPosition) == 4 &&
         iTargetPosition < HOME_START &&
         iEnemyFinished >= iOwnFinished &&
         iDice > 1;
}

static LEGACY_CPU_MOVE stLegacyEvaluateMove(const GAME *pstGame, int iPiece)
{
  GAME stAfter;
  LEGACY_CPU_MOVE stMove;
  LEGACY_THREATS stThreats;
  int i, j, iPlayer, iPosition, iDestination, iQuadrant;
  int iOwnFinished, iEnemyFinished, iEnemyPosition;
  int iUse, iStrategicUse, iExchange, iProtectedBefore;
  int iProtectedAfter, iThreat, iLowRisk, iCapture, iCaptureValue;
  int iStrategic, iUrgent, iProgress, iDepartureCost, iRiskPenalty;

  iPlayer = pstGame->iPlayer;
  iPosition = pstGame->aastPieces[iPlayer][iPiece].iPosition;
  iDestination = iPosition == PIECE_AT_BASE ?
                 0 : iPosition + pstGame->iDice;
  iQuadrant = iLegacyGetQuadrant(iPosition);
  iOwnFinished = iLegacyCountFinished(pstGame, iPlayer);
  iUse = iLegacyGetUsageValue(iPosition);
  iExchange = iLegacyGetExchangeValue(iDestination);
  iStrategicUse = iLegacyGetStrategicUsage(iDestination, iOwnFinished);
  iProtectedBefore = iLegacyIsProtectedCell(pstGame, iPlayer, iPiece);

  /* Simula destino e captura reais, sem trocar turno ou jogar dado. */
  stAfter = *pstGame;
  stAfter.aastPieces[iPlayer][iPiece].iPosition = iDestination;
  iCapture = iCapturePieces(&stAfter, iPiece);
  iProtectedAfter = iLegacyIsProtectedCell(&stAfter, iPlayer, iPiece);

  stThreats = stLegacyCountThreats(&stAfter, iPlayer, iPiece);
  iThreat = iLegacyThreatWeight(stThreats);
  iLowRisk = iLegacyLowDiceRisk(pstGame, iPiece);
  iCaptureValue = 0;
  iStrategic = 0;

  /* Pontua somente as pecas realmente capturadas na simulacao. */
  if (iCapture > 0) {
    for (i = 0; i < PLAYER_COUNT; i++) {
      if (i == iPlayer)
        continue;

      iEnemyFinished = iLegacyCountFinished(pstGame, i);
      for (j = 0; j < PIECE_COUNT; j++) {
        iEnemyPosition = pstGame->aastPieces[i][j].iPosition;
        if (iEnemyPosition < 0 ||
            stAfter.aastPieces[i][j].iPosition != PIECE_AT_BASE)
          continue;

        iUrgent = iEnemyPosition >= HOME_START - 6;
        iCaptureValue += 20 + 10 * iLegacyGetExchangeValue(iEnemyPosition) +
                         5 * iLegacyGetUsageValue(iEnemyPosition) +
                         6 * iEnemyFinished;

        if (iUrgent)
          iCaptureValue += 20;

        if (iLegacyStrategicCapture(iPosition, iEnemyPosition,
                              iOwnFinished, iEnemyFinished,
                              pstGame->iDice)) {
          iStrategic = 1;
          iCaptureValue += 30;
          if (iUrgent)
            iCaptureValue += 25;
          if (iEnemyFinished == PIECE_COUNT - 1)
            iCaptureValue += 40;
        }
      }
    }
  }

  iProgress = iPosition == PIECE_AT_BASE ? 1 : pstGame->iDice;
  iRiskPenalty = iThreat * (4 * iExchange + iStrategicUse) / 2;

  /* Outro dado permite tentar escapar, mas nao elimina a ameaca. */
  if (pstGame->iDice == 6 || iCapture > 0)
    iRiskPenalty = (iRiskPenalty * 3) / 4;

  iDepartureCost = 0;

  stMove.iPosition = iPosition;
  stMove.iRestriction = 0;

  /*
   * A partir da metade do percurso, abandonar a seguranca exige
   * cautela. Captura segura (dado > 1) ou a excecao estrategica
   * podem compensar a exposicao. A casa final nunca sofre captura.
   */
  if (iQuadrant >= 3 && !iProtectedAfter) {
    if (iProtectedBefore) {
      iDepartureCost = iStrategicUse * (1 + iLowRisk) / 2;
      if (iThreat > 0)
        stMove.iRestriction = 2;
      else if (iLowRisk >= 2 && iCapture == 0)
        stMove.iRestriction = 1;
    }

    if (iCapture > 0 && (pstGame->iDice == 1 || iThreat > 0))
      stMove.iRestriction = 2;

    if (iStrategic) {
      stMove.iRestriction = 0;
      /* Exposicao continua custando pontos, mas ha ganho estrategico. */
      iRiskPenalty /= 2;
    }
  }

  /*
   * Risco integral para o fallback: uma troca estrategica pode
   * receber desconto na pontuacao, nunca na perda potencial.
   */
  stMove.iLossRisk = iThreat * (4 * iExchange + iStrategicUse) / 2 +
                    iDepartureCost;
  stMove.iScore = iProgress * (5 + iUse) + iCaptureValue -
                  iRiskPenalty - iDepartureCost;

  if (iPosition == PIECE_AT_BASE)
    stMove.iScore += 14;

  if (iProtectedAfter)
    stMove.iScore += 15 + iUse;

  if (iPosition < HOME_START && iDestination >= HOME_START)
    stMove.iScore += 60 + 3 * iUse;

  /* Finalizar uma peca e receber outro dado tem prioridade maxima. */
  if (iDestination == FINISH_POSITION)
    stMove.iScore += 10000;

  return stMove;
}

/* Compara candidatos; em empate prioriza a peca mais atrasada. */
static int iLegacyBetterCpuMove(LEGACY_CPU_MOVE stMove, LEGACY_CPU_MOVE stBest)
{
  if (stMove.iRestriction != stBest.iRestriction)
    return stMove.iRestriction < stBest.iRestriction;

  /* Se todas as opcoes forem restritas, arrisca o menor patrimonio. */
  if (stMove.iRestriction > 0 && stMove.iLossRisk != stBest.iLossRisk)
    return stMove.iLossRisk < stBest.iLossRisk;

  if (stMove.iScore != stBest.iScore)
    return stMove.iScore > stBest.iScore;

  return stMove.iPosition < stBest.iPosition;
}

/* Evita jogadas restritas, mas nunca deixa de executar uma jogada legal. */
static int iLegacySelectCpuPiece(const GAME *pstGame)
{
  LEGACY_CPU_MOVE stMove;
  LEGACY_CPU_MOVE stBest;
  int i, iBest;

  iBest = -1;
  stBest.iRestriction = 0;
  stBest.iLossRisk = 0;
  stBest.iScore = 0;
  stBest.iPosition = 0;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (!iCanMovePiece(pstGame, i))
      continue;

    stMove = stLegacyEvaluateMove(pstGame, i);

    if (iBest < 0 || iLegacyBetterCpuMove(stMove, stBest)) {
      iBest = i;
      stBest = stMove;
    }
  }

  return iBest;
}


/* Simulacao reproduzivel: uma sequencia de dados por cor. */
#define MAX_GAME_ROLLS 20000
#define RNG_MASK 0xffffffffUL

typedef struct {
  int iWins;
  int iGames;
  long lRolls;
  long lOwnRolls;
  long lCaptures;
  long lCaptured;
  long lFinished;
} RESULT;

static unsigned long ulRandom(unsigned long *pulState)
{
  unsigned long ulValue;

  ulValue = *pulState;
  ulValue ^= (ulValue << 13) & RNG_MASK;
  ulValue ^= ulValue >> 17;
  ulValue ^= (ulValue << 5) & RNG_MASK;
  *pulState = ulValue & RNG_MASK;
  return *pulState;
}

static int iRoll(unsigned long *pulState)
{
  unsigned long ulValue;

  /* O gerador produz 1..2^32-1; exclui o resto da divisao por 6. */
  do {
    ulValue = ulRandom(pulState);
  } while (ulValue > 4294967292UL);
  return (int)((ulValue - 1UL) % 6UL) + 1;
}

static void vInitStreams(unsigned long *paulState, unsigned long ulSeed,
                         int iBlock)
{
  int i;
  unsigned long ulState;

  ulState = (ulSeed ^ ((unsigned long)(iBlock + 1) * 2654435761UL))
            & RNG_MASK;
  if (ulState == 0)
    ulState = 1;
  for (i = 0; i < PLAYER_COUNT; i++) {
    paulState[i] = ulRandom(&ulState);
    ulRandom(&ulState);
    ulRandom(&ulState);
    ulRandom(&ulState);
  }
}

static int iOnBoard(const GAME *pstGame, int iPlayer)
{
  int i, iCount;

  iCount = 0;
  for (i = 0; i < PIECE_COUNT; i++) {
    if (pstGame->aastPieces[iPlayer][i].iPosition != PIECE_AT_BASE)
      iCount++;
  }
  return iCount;
}

static RESULT stRun(int iGames, unsigned long ulSeed, int iNew,
                    CPU_CONFIG stConfig)
{
  RESULT stResult = {0};
  GAME stGame;
  unsigned long aulState[PLAYER_COUNT];
  int iGame, iRolls, iSeat, iCurrent, iChoice, i, j;
  int aiBefore[PLAYER_COUNT], iLost;

  gstCpuConfig = stConfig;
  for (iGame = 0; iGame < iGames; iGame++) {
    vInitGame(&stGame);
    iSeat = iGame % PLAYER_COUNT;
    stGame.iPlayer = (iGame / PLAYER_COUNT) % PLAYER_COUNT;
    vInitStreams(aulState, ulSeed, iGame);
    for (iRolls = 0; iRolls < MAX_GAME_ROLLS; iRolls++) {
      iCurrent = stGame.iPlayer;
      if (iCurrent == iSeat)
        stResult.lOwnRolls++;
      for (i = 0; i < PLAYER_COUNT; i++)
        aiBefore[i] = iOnBoard(&stGame, i);

      vResolveDice(&stGame, iRoll(&aulState[iCurrent]));
      if (stGame.eState == GAME_END_TURN)
        vEndTurn(&stGame, 0);
      else {
        if (iCurrent == iSeat && iNew)
          iChoice = iSelectCpuPiece(&stGame);
        else
          iChoice = iLegacySelectCpuPiece(&stGame);
        assert(iChoice >= 0 && iChoice < PIECE_COUNT);
        assert(iCanMovePiece(&stGame, iChoice));
        vMovePiece(&stGame, iChoice);
      }

      for (i = 0; i < PLAYER_COUNT; i++) {
        iLost = aiBefore[i] - iOnBoard(&stGame, i);
        if (iLost > 0) {
          if (i == iSeat)
            stResult.lCaptured += iLost;
          if (iCurrent == iSeat)
            stResult.lCaptures += iLost;
        }
        for (j = 0; j < PIECE_COUNT; j++) {
          assert(stGame.aastPieces[i][j].iPosition >= PIECE_AT_BASE);
          assert(stGame.aastPieces[i][j].iPosition <= FINISH_POSITION);
        }
      }
      if (stGame.eState == GAME_OVER)
        break;
    }
    if (stGame.eState != GAME_OVER) {
      fprintf(stderr, "Partida %d nao terminou em %d dados.\n",
              iGame, MAX_GAME_ROLLS);
      exit(EXIT_FAILURE);
    }
    assert(iCountFinished(&stGame, stGame.iPlayer) == PIECE_COUNT);
    stResult.iGames++;
    stResult.lRolls += iRolls + 1;
    stResult.lFinished += iCountFinished(&stGame, iSeat);
    if (stGame.iPlayer == iSeat)
      stResult.iWins++;
  }
  return stResult;
}

static void vPrintResult(const char *pszName, RESULT stResult)
{
  double dGames, dRate, dMargin, dCenter, dDen;

  dGames = stResult.iGames;
  dRate = stResult.iWins / dGames;
  /* IC Wilson por politica; nao e um teste da diferenca pareada. */
  dDen = 1.0 + 3.8416 / dGames;
  dCenter = (dRate + 3.8416 / (2.0 * dGames)) / dDen;
  dMargin = 1.96 * sqrt(dRate * (1.0 - dRate) / dGames +
                        3.8416 / (4.0 * dGames * dGames)) / dDen;

  printf("%-24s %4d/%-4d %6.2f%% [%5.1f,%5.1f] %8.1f %7.2f %7.2f %7.2f\n",
         pszName, stResult.iWins, stResult.iGames, 100.0 * dRate,
         100.0 * (dCenter - dMargin), 100.0 * (dCenter + dMargin),
         stResult.lRolls / dGames, stResult.lCaptures / dGames,
         stResult.lCaptured / dGames, stResult.lFinished / dGames);
  fflush(stdout);
}

static void vSetup(GAME *pstGame, int iPlayer)
{
  vInitGame(pstGame);
  pstGame->iPlayer = iPlayer;
}

static void vSet(GAME *pstGame, int iPlayer, int iPiece, int iPosition)
{
  pstGame->aastPieces[iPlayer][iPiece].iPosition = iPosition;
}

static void vSetAbs(GAME *pstGame, int iPlayer, int iPiece, int iAbsolute)
{
  int iPosition;

  iPosition = (iAbsolute - gaiStart[iPlayer] + PATH_SIZE) % PATH_SIZE;
  assert(iPosition < HOME_START);
  vSet(pstGame, iPlayer, iPiece, iPosition);
}

static int iClose(double dA, double dB)
{
  return fabs(dA - dB) < 1.0e-9;
}

static CPU_MOVE stTestMove(const GAME *pstGame, int iPiece)
{
  double adRisk[PIECE_COUNT], adThreat[PLAYER_COUNT];
  int i;

  for (i = 0; i < PIECE_COUNT; i++)
    adRisk[i] = dCaptureRisk(pstGame, pstGame->iPlayer, i,
                             gstCpuConfig.iDepth);
  for (i = 0; i < PLAYER_COUNT; i++)
    adThreat[i] = dCompetitiveThreat(pstGame, i);
  return stEvaluateMove(pstGame, iPiece, adRisk, adThreat);
}

static void vSelfTest(void)
{
  GAME stGame, stBefore;
  CPU_MOVE stMove;
  int i;

  assert(iGetQuadrant(12) == 1 && iGetQuadrant(13) == 2);
  assert(iGetQuadrant(25) == 2 && iGetQuadrant(26) == 3);
  assert(iGetQuadrant(38) == 3 && iGetQuadrant(39) == 4);
  assert(iGetExchangeValue(25) == 1 && iGetExchangeValue(26) == 2);
  assert(iClose(dGetUsageValue(26), 4.0));
  assert(dGetUsageValue(48) > dGetUsageValue(39));
  assert(iClose(dRecoveryCost(0), 6.0));
  assert(dRecoveryCost(45) > dRecoveryCost(13));
  assert(iClose(dRemainingCost(55), 6.0));
  assert(iClose(dRemainingCost(FINISH_POSITION), 0.0));

  vSetup(&stGame, PLAYER_GREEN);
  vResolveDice(&stGame, 5);
  assert(stGame.eState == GAME_END_TURN);
  assert(iSelectCpuPiece(&stGame) == -1);
  vResolveDice(&stGame, 6);
  assert(iSelectCpuPiece(&stGame) == 0);

  /* Um atacante isolado. Distancia 4, 8 e 14: 1/6, 1/36, 1/216. */
  vSetup(&stGame, PLAYER_YELLOW);
  vSet(&stGame, PLAYER_GREEN, 0, 30);
  for (i = 1; i < PIECE_COUNT; i++)
    vSet(&stGame, PLAYER_YELLOW, i, FINISH_POSITION);
  vSet(&stGame, PLAYER_YELLOW, 0, 13);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 3), 1.0 / 6.0));
  vSet(&stGame, PLAYER_YELLOW, 0, 9);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 3), 1.0 / 36.0));
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 1), 0.0));
  vSet(&stGame, PLAYER_YELLOW, 0, 3);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 3), 1.0 / 216.0));
  stGame.iConsecutiveSixes = 1;
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 3), 0.0));

  /* Mesmo resultado de dado para duas pecas nao duplica o risco. */
  stGame.iConsecutiveSixes = 0;
  vSet(&stGame, PLAYER_YELLOW, 0, 13);
  vSet(&stGame, PLAYER_YELLOW, 1, 13);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 1), 1.0 / 6.0));
  vSet(&stGame, PLAYER_YELLOW, 1, 14);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 1), 2.0 / 6.0));

  /* Um bonus de captura com dado 3 abre uma captura com dado 5. */
  vSet(&stGame, PLAYER_GREEN, 0, 30);
  vSet(&stGame, PLAYER_YELLOW, 0, 9);
  vSet(&stGame, PLAYER_YELLOW, 1, FINISH_POSITION);
  vSetAbs(&stGame, PLAYER_BLUE, 0, 25);
  assert(dThreatTurn(&stGame, PLAYER_GREEN, 0, 2) >= 2.0 / 36.0 - 1.0e-9);

  /* Estrelas, saidas e agrupamentos mistos protegem contra captura. */
  for (i = 0; i < PATH_SIZE; i++)
    assert(iIsSafeCell(i) == (i % 13 == 0 || i % 13 == 8));
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 26);
  vSetAbs(&stGame, PLAYER_BLUE, 0, 30);
  vSetAbs(&stGame, PLAYER_YELLOW, 0, 30);
  vResolveDice(&stGame, 4);
  vMovePiece(&stGame, 0);
  assert(iGetAbsolutePosition(&stGame, PLAYER_BLUE, 0) == 30);
  assert(iGetAbsolutePosition(&stGame, PLAYER_YELLOW, 0) == 30);
  assert(iClose(dCaptureRisk(&stGame, PLAYER_GREEN, 0, 3), 0.0));

  /* Saida de seguranca em Q3: quando ha alternativa, evite. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 26);
  vSet(&stGame, PLAYER_GREEN, 1, 4);
  vResolveDice(&stGame, 2);
  assert(stTestMove(&stGame, 0).iRestriction > 0);
  assert(iSelectCpuPiece(&stGame) == 1);
  vSet(&stGame, PLAYER_GREEN, 1, PIECE_AT_BASE);
  assert(iSelectCpuPiece(&stGame) == 0);

  /* Dois jogadores com um dado vencedor cada: uniao 11/36. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 30);
  vSetAbs(&stGame, PLAYER_YELLOW, 0, 28);
  vSetAbs(&stGame, PLAYER_RED, 0, 27);
  assert(iClose(dCaptureRisk(&stGame, PLAYER_GREEN, 0, 1),
                1.0 - (5.0 / 6.0) * (5.0 / 6.0)));

  /* Saida da base seguida de dado 3. */
  vSetup(&stGame, PLAYER_RED);
  vSet(&stGame, PLAYER_GREEN, 0, 29);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 2), 1.0 / 36.0));

  /* Ultima casa comum do atacante nao pode ser ultrapassada. */
  vSetup(&stGame, PLAYER_YELLOW);
  vSet(&stGame, PLAYER_GREEN, 0, 12);
  vSet(&stGame, PLAYER_YELLOW, 0, 49);
  assert(iClose(dThreatTurn(&stGame, PLAYER_GREEN, 0, 3), 0.0));

  /* Desmontar grupo pode deixar a outra peca exposta. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 30);
  vSet(&stGame, PLAYER_GREEN, 1, 30);
  vSetAbs(&stGame, PLAYER_YELLOW, 0, 28);
  assert(iClose(dCaptureRisk(&stGame, PLAYER_GREEN, 1, 1), 0.0));
  vResolveDice(&stGame, 4);
  vMovePiece(&stGame, 0);
  assert(dCaptureRisk(&stGame, PLAYER_GREEN, 1, 1) > 0.0);

  /* Q3 contra Q4: o placar condiciona a excecao. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 26);
  vSet(&stGame, PLAYER_GREEN, 1, 2);
  vSetAbs(&stGame, PLAYER_BLUE, 0, 30);
  vSetAbs(&stGame, PLAYER_YELLOW, 0, 28);
  vSet(&stGame, PLAYER_BLUE, 1, FINISH_POSITION);
  vResolveDice(&stGame, 4);
  stBefore = stGame;
  stMove = stTestMove(&stGame, 0);
  assert(stMove.iRestriction == 0);
  assert(iSelectCpuPiece(&stGame) == 0);
  assert(memcmp(&stBefore, &stGame, sizeof(stGame)) == 0);
  vSet(&stGame, PLAYER_GREEN, 2, FINISH_POSITION);
  vSet(&stGame, PLAYER_GREEN, 3, FINISH_POSITION);
  assert(stTestMove(&stGame, 0).iRestriction == 2);
  assert(iSelectCpuPiece(&stGame) == 1);

  /* Captura com dado 1 nao recebe a excecao estrategica. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 26);
  vSet(&stGame, PLAYER_GREEN, 1, 1);
  vSetAbs(&stGame, PLAYER_BLUE, 0, 27);
  vResolveDice(&stGame, 1);
  assert(stTestMove(&stGame, 0).iRestriction == 2);
  assert(iSelectCpuPiece(&stGame) == 1);

  /* Encerrar peca, nenhum movimento acima de 56. */
  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 54);
  vSet(&stGame, PLAYER_GREEN, 1, 7);
  vResolveDice(&stGame, 3);
  assert(!iCanMovePiece(&stGame, 0));
  vResolveDice(&stGame, 2);
  assert(iSelectCpuPiece(&stGame) == 0);
  vMovePiece(&stGame, 0);
  assert(stGame.iPlayer == PLAYER_GREEN && stGame.eState == GAME_WAIT_DICE);

  /* Primeiro 6 com captura reinicia; segundo 6 com captura nao. */
  for (i = 0; i < 2; i++) {
    vSetup(&stGame, PLAYER_GREEN);
    vSet(&stGame, PLAYER_GREEN, 0, 1);
    vSetAbs(&stGame, PLAYER_BLUE, 0, 7);
    stGame.iConsecutiveSixes = i;
    vResolveDice(&stGame, 6);
    vMovePiece(&stGame, 0);
    assert(stGame.iConsecutiveSixes == 2 * i);
    assert(stGame.iPlayer == PLAYER_GREEN);
    assert(stGame.aastPieces[PLAYER_BLUE][0].iPosition == PIECE_AT_BASE);
  }
  vResolveDice(&stGame, 6);
  assert(stGame.eState == GAME_END_TURN);
  vEndTurn(&stGame, 0);
  assert(stGame.iPlayer == PLAYER_YELLOW && stGame.iConsecutiveSixes == 0);
  assert(stGame.aastPieces[PLAYER_GREEN][0].iPosition == 7);

  vSetup(&stGame, PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 0, 50);
  stGame.iConsecutiveSixes = 1;
  vResolveDice(&stGame, 6);
  vMovePiece(&stGame, 0);
  assert(stGame.iConsecutiveSixes == 2 && stGame.iPlayer == PLAYER_GREEN);
  vSet(&stGame, PLAYER_GREEN, 1, FINISH_POSITION);
  vSet(&stGame, PLAYER_GREEN, 2, FINISH_POSITION);
  vSet(&stGame, PLAYER_GREEN, 3, 55);
  vResolveDice(&stGame, 1);
  vMovePiece(&stGame, 3);
  assert(stGame.eState == GAME_OVER);

  puts("Testes deterministicos: OK.");
}

static void vCompare(int iGames, unsigned long ulSeed, CPU_CONFIG stDefault)
{
  vPrintResult("Referencia 1.0", stRun(iGames, ulSeed, 0, stDefault));
  vPrintResult("Nova 2.0", stRun(iGames, ulSeed, 1, stDefault));
}

static void vAblation(int iGames, unsigned long ulSeed, CPU_CONFIG stDefault)
{
  CPU_CONFIG stConfig;
  const char *apszNames[] = {
    "Somente risco direto", "Sem delta de risco", "Uso discreto",
    "Recuperacao por Q", "Sem mobilidade", "Sem placar global",
    "Sem antecipacao", "Sem risco do grupo", "Sem restricoes"
  };
  int i;

  vCompare(iGames, ulSeed, stDefault);
  for (i = 0; i < 9; i++) {
    stConfig = stDefault;
    switch (i) {
      case 0: stConfig.iDepth = 1; break;
      case 1: stConfig.iDeltaRisk = 0; break;
      case 2: stConfig.iContinuous = 0; break;
      case 3: stConfig.iRecovery = 0; break;
      case 4: stConfig.dMobility = 0.0; break;
      case 5: stConfig.dCompetitive = 0.0; break;
      case 6: stConfig.dFuture = 0.0; break;
      case 7: stConfig.iGroupRisk = 0; break;
      case 8: stConfig.iRestrictions = 0; break;
    }
    vPrintResult(apszNames[i], stRun(iGames, ulSeed, 1, stConfig));
  }
}

static void vCalibrate(int iGames, unsigned long ulSeed, CPU_CONFIG stDefault)
{
  static const double adRisk[] = {1.0, 0.75, 1.35};
  static const char *apszName[] = {"Risco 1.00", "Risco 0.75", "Risco 1.35"};
  CPU_CONFIG stConfig, stBest;
  RESULT stResult;
  unsigned long ulHoldout;
  int i, iBestWins;

  iBestWins = -1;
  stDefault.dRisk = 1.0;
  stBest = stDefault;
  puts("Treino (peso de referencia 1.00):");
  for (i = 0; i < 3; i++) {
    stConfig = stDefault;
    stConfig.dRisk = adRisk[i];
    stResult = stRun(iGames, ulSeed, 1, stConfig);
    vPrintResult(apszName[i], stResult);
    if (stResult.iWins > iBestWins) {
      stBest = stConfig;
      iBestWins = stResult.iWins;
    }
  }

  printf("Peso selecionado no treino: %.2f\n", stBest.dRisk);
  ulHoldout = (ulSeed ^ 2246822519UL) & RNG_MASK;
  printf("Validacao independente, semente %lu:\n", ulHoldout);
  vCompare(iGames, ulHoldout, stDefault);
  vPrintResult("Peso selecionado", stRun(iGames, ulHoldout, 1, stBest));
}

int main(int argc, char **argv)
{
  CPU_CONFIG stDefault;
  int iGames;
  unsigned long ulSeed;
  const char *pszMode;

  stDefault = gstCpuConfig;
  pszMode = argc > 1 ? argv[1] : "--compare";
  iGames = argc > 2 ? atoi(argv[2]) : 128;
  ulSeed = argc > 3 ? strtoul(argv[3], NULL, 10) : 20270101UL;
  vSelfTest();
  if (strcmp(pszMode, "--selftest") == 0)
    return EXIT_SUCCESS;
  if (iGames < 16 || iGames % 16 != 0) {
    fputs("Informe um multiplo de 16 partidas (minimo 16).\n", stderr);
    return EXIT_FAILURE;
  }
  printf("Partidas por politica: %d; semente: %lu\n", iGames, ulSeed);
  puts("Politica                 Vitorias       Taxa [IC95%]       Dados   Captura  Perda  Salvas");
  if (strcmp(pszMode, "--compare") == 0)
    vCompare(iGames, ulSeed, stDefault);
  else if (strcmp(pszMode, "--ablation") == 0)
    vAblation(iGames, ulSeed, stDefault);
  else if (strcmp(pszMode, "--calibrate") == 0)
    vCalibrate(iGames, ulSeed, stDefault);
  else {
    fputs("Use --selftest, --compare, --ablation ou --calibrate.\n", stderr);
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

' ============================================================================
' ATARI-STYLE 2-PLAYER NETWORKED TETRIS FOR FOENIX/MCP MMBASIC
' Requires Foenix/MCP 2.1.0+ with FELINC networking (mcp-gen1 / K25)
' Run server.py on a host reachable over TCP (10.0.2.2:9000 on K25 emulator)
' ============================================================================
OPTION BASE 0
OPTION EXPLICIT

' --- Screen & tilemap layout constants (MODE GAME 640,480 -> 40x30 tiles) ---
CONST TILE_EMPTY = 11
CONST TILE_BG = 12
CONST TILE_BDR_V = 13
CONST TILE_BDR_H = 14
CONST TILE_BDR_TL = 15
CONST TILE_BDR_TR = 16
CONST TILE_BDR_BL = 17
CONST TILE_BDR_BR = 18
CONST TILE_FLASH = 9
CONST TILE_GHOST = 10
CONST TILE_GARB = 8

CONST P1_COL = 2
CONST P1_ROW = 6
CONST P2_COL = 28
CONST P2_ROW = 6
CONST P1_NEXT_COL = 14
CONST P2_NEXT_COL = 22
CONST NEXT_ROW = 7

' --- Embedded MOD SFX instrument numbers (in BRADINSK/KALINKA/TROIKA.MOD) ---
CONST SFX_MOVE = 10
CONST SFX_ROT = 11
CONST SFX_LOCK = 12
CONST SFX_CLEAR = 13
CONST SFX_TETRIS = 14
CONST SFX_GARB = 15
CONST SFX_OVER = 16

' --- Application states ---
CONST ST_CONNECT = 0
CONST ST_LOBBY = 1
CONST ST_PLAY = 2
CONST ST_RESULT = 3

' --- Palette RGB mirror for instant BOX fills ---
DIM INTEGER palRgb%(63)

' --- Tetromino shapes: shapeX%(type 1..7, rot 0..3, cell 0..3) ---
DIM INTEGER shapeX%(7, 3, 3), shapeY%(7, 3, 3)

' --- Playfield boards (0=empty, 1..7=pieces, 8=garbage) ---
DIM INTEGER myBoard%(19, 9), oppBoard%(19, 9)
DIM STRING oppRow$(19) LENGTH 10
DIM INTEGER prevOppX%(3), prevOppY%(3), prevOppOn%
DIM INTEGER prevMyX%(3), prevMyY%(3), prevMyOn%
DIM INTEGER prevGhX%(3), prevGhY%(3), prevGhOn%

' --- Local player state ---
DIM INTEGER curType%, curRot%, curX%, curY%, nxtType%
DIM INTEGER myScore%, myLines%, myLevel%, myOver%
DIM INTEGER oppScore%, oppLines%, oppLevel%, oppNext%, oppOver%
DIM INTEGER oppCurT%, oppCurR%, oppCurX%, oppCurY%, oppHasPiece%
DIM INTEGER pendGarb%, ghostOn%, musicIdx%, rawKbd%, pendingKey%
DIM INTEGER rngState%, bag%(6), bagPos%
DIM INTEGER appState%, netOpen%, myPid%
DIM STRING myName$ LENGTH 16
DIM STRING srvHost$ LENGTH 64
DIM STRING srvPort$ LENGTH 8
DIM STRING oppName$ LENGTH 16
DIM STRING matchMode$ LENGTH 8
DIM STRING statusMsg$ LENGTH 64
DIM STRING resultTitle$ LENGTH 32
DIM STRING resultSub$ LENGTH 64

' --- Lobby roster ---
CONST MAX_LOBBY = 16
DIM INTEGER lobId%(15), lobCount%, lobSel%, lobBuilding%
DIM STRING lobName$(15) LENGTH 16
DIM STRING lobStat$(15) LENGTH 12
DIM INTEGER invFromId%
DIM STRING invFromName$ LENGTH 16
DIM STRING invMode$ LENGTH 8

' --- Network RX ring buffer (filled by ON SOCKET, consumed in main loop) ---
CONST NETQ_MAX = 32
DIM STRING netBuf$
DIM STRING netQ$(31)
DIM INTEGER netQHead%, netQCount%, netLost%

' --- Input DAS tracking ---
DIM INTEGER keyPrevLeft%, keyPrevRight%, keyPrevUp%, keyPrevDown%
DIM INTEGER keyPrevZ%, keyPrevSpace%, keyPrevM%, keyPrevH%, keyPrevEsc%
DIM INTEGER dasDir%, dasStart%, dasNext%, dropNext%, softNext%
DIM INTEGER lockSent%

' ============================================================================
' INITIALIZATION
' ============================================================================
InitShapes
myName$ = "FOENIX"
srvHost$ = "10.0.2.2"
srvPort$ = "9000"
matchMode$ = "VS"
ghostOn% = 1
musicIdx% = 1

MODE GAME 640, 480
SetupPalette
BuildTileAtlas
TILEMAP CREATE 1, 64, 32
TILEMAP ATLAS 1, 1, #1, 16, 2
BLIT CLOSE #1
TILEMAP SHOW 1, 0

appState% = ST_CONNECT
statusMsg$ = "ENTER SERVER ADDRESS AND PRESS ENTER"

' ============================================================================
' MAIN APPLICATION LOOP
' ============================================================================
DO
  SELECT CASE appState%
    CASE ST_CONNECT
      RunConnectScreen
    CASE ST_LOBBY
      RunLobbyScreen
    CASE ST_PLAY
      RunMatchLoop
    CASE ST_RESULT
      RunResultScreen
  END SELECT
LOOP

' ============================================================================
' SHAPES & DETERMINISTIC 7-BAG RNG
' ============================================================================
SUB InitShapes
  LOCAL t%, r%, c%, v%
  RESTORE ShapeData
  FOR t% = 1 TO 7
    FOR r% = 0 TO 3
      FOR c% = 0 TO 3
        READ v%
        shapeX%(t%, r%, c%) = v%
        READ v%
        shapeY%(t%, r%, c%) = v%
      NEXT c%
    NEXT r%
  NEXT t%
END SUB

SUB SeedBag(seed%)
  rngState% = seed% AND &H7FFFFFFF
  IF rngState% = 0 THEN rngState% = 12345
  bagPos% = 7
END SUB

FUNCTION NextRand%(limit%)
  rngState% = (rngState% * 1103515245 + 12345) AND &H7FFFFFFF
  NextRand% = (rngState% >> 16) MOD limit%
END FUNCTION

FUNCTION DrawBagPiece%()
  LOCAL i%, j%, tmp%
  IF bagPos% >= 7 THEN
    FOR i% = 0 TO 6
      bag%(i%) = i% + 1
    NEXT i%
    FOR i% = 6 TO 1 STEP -1
      j% = NextRand%(i% + 1)
      tmp% = bag%(i%)
      bag%(i%) = bag%(j%)
      bag%(j%) = tmp%
    NEXT i%
    bagPos% = 0
  ENDIF
  DrawBagPiece% = bag%(bagPos%)
  INC bagPos%
END FUNCTION

' ============================================================================
' PALETTE & PROCEDURAL ATARI JEWEL TILE ATLAS (16x16 tiles)
' ============================================================================
SUB SetPal(idx%, col%)
  PALETTE SET idx%, col%
  palRgb%(idx%) = col%
END SUB

SUB SetupPalette
  ' Index 0 stays transparent on HUD bitmap
  palRgb%(0) = 0
  SetPal 1, &H0A0A16   ' Obsidian well
  SetPal 2, &H181434   ' Royal indigo palace BG
  SetPal 3, &H26204E   ' Palace masonry accent
  SetPal 4, &H8A1A22   ' Deep crimson border trim
  SetPal 5, &HF4C430   ' Bright gold border
  SetPal 6, &H926410   ' Dark bronze border
  SetPal 7, &HF4F4F8   ' Bright white
  SetPal 8, &HF8E4A8   ' Warm cream HUD
  SetPal 9, &HE83030   ' Alert crimson
  SetPal 10, &H303050  ' Faint well grid dot
  SetPal 11, &H121026  ' Dark HUD panel fill
  SetPal 12, &H48E868  ' Ready / Idle green
  SetPal 13, &HE8B030  ' Busy / Amber
  SetPal 14, &H2C2460  ' Selected row highlight

  ' 7 Atari faceted jewel colors (light, body, dark)
  ' 1: I - Cyan
  SetPal 16, &H7CF8FF : SetPal 17, &H18C8E0 : SetPal 18, &H086884
  ' 2: O - Yellow
  SetPal 19, &HFFF888 : SetPal 20, &HE8C018 : SetPal 21, &H946C08
  ' 3: T - Magenta
  SetPal 22, &HFF88FF : SetPal 23, &HD038D0 : SetPal 24, &H781480
  ' 4: S - Green
  SetPal 25, &H88FF98 : SetPal 26, &H20C840 : SetPal 27, &H0C6C1C
  ' 5: Z - Red
  SetPal 28, &HFF8888 : SetPal 29, &HE02828 : SetPal 30, &H801010
  ' 6: J - Blue
  SetPal 31, &H88B8FF : SetPal 32, &H2864E8 : SetPal 33, &H10308C
  ' 7: L - Orange
  SetPal 34, &HFFC078 : SetPal 35, &HE87818 : SetPal 36, &H8C3C08
  ' 8: Garbage - Cracked Stone
  SetPal 37, &HC8C8D4 : SetPal 38, &H7A7A8C : SetPal 39, &H444454
  ' 9: Flash Clear - Gleaming Gold
  SetPal 40, &HFFFFFF : SetPal 41, &HFFE860 : SetPal 42, &HD49818
  ' 10: Ghost outline
  SetPal 43, &H505884 : SetPal 44, &H1E2038
  ' Russian dome accents
  SetPal 45, &H20A8A0 : SetPal 46, &HE03838 : SetPal 47, &H3850B8
END SUB

SUB DrawFillIdx(x%, y%, w%, h%, idx%)
  BOX x%, y%, w%, h%, 0, , palRgb%(idx%)
END SUB

SUB DrawJewelTile(slot%, cLight%, cMid%, cDark%, isStone%)
  LOCAL ox%, oy%, i%
  ox% = ((slot% - 1) MOD 16) * 16
  oy% = ((slot% - 1) \ 16) * 16
  ' Fill main body
  DrawFillIdx ox%, oy%, 16, 16, cMid%
  ' 2px top & left bright bevel
  DrawFillIdx ox%, oy%, 15, 2, cLight%
  DrawFillIdx ox%, oy%, 2, 15, cLight%
  ' 2px bottom & right deep shadow bevel
  DrawFillIdx ox% + 1, oy% + 14, 15, 2, cDark%
  DrawFillIdx ox% + 14, oy% + 1, 2, 15, cDark%
  ' Outer crisp 1px dark seam on right & bottom
  DrawFillIdx ox%, oy% + 15, 16, 1, 1
  DrawFillIdx ox% + 15, oy%, 1, 16, 1
  ' Atari faceted inner jewel recess
  IF isStone% THEN
    ' Cracked stone texture
    DrawFillIdx ox% + 4, oy% + 5, 4, 1, cDark%
    DrawFillIdx ox% + 7, oy% + 6, 1, 4, cDark%
    DrawFillIdx ox% + 8, oy% + 9, 4, 1, cDark%
    PIXEL INDEX ox% + 3, oy% + 3, cLight%
    PIXEL INDEX ox% + 10, oy% + 4, cLight%
  ELSE
    DrawFillIdx ox% + 4, oy% + 4, 8, 8, cMid%
    DrawFillIdx ox% + 4, oy% + 4, 8, 1, cLight%
    DrawFillIdx ox% + 4, oy% + 4, 1, 8, cLight%
    DrawFillIdx ox% + 4, oy% + 11, 8, 1, cDark%
    DrawFillIdx ox% + 11, oy% + 4, 1, 8, cDark%
    ' Specular corner gleam
    PIXEL INDEX ox% + 2, oy% + 2, 7
    PIXEL INDEX ox% + 3, oy% + 2, 7
    PIXEL INDEX ox% + 2, oy% + 3, 7
  ENDIF
END SUB

SUB BuildTileAtlas
  LOCAL t%, ox%, oy%, i%
  BLIT CREATE #1, 256, 32
  PAGE WRITE #1
  CLS

  ' Tiles 1..7: Atari jewel tetrominoes
  FOR t% = 1 TO 7
    DrawJewelTile t%, 16 + (t% - 1) * 3, 17 + (t% - 1) * 3, 18 + (t% - 1) * 3, 0
  NEXT t%
  ' Tile 8: Cracked stone garbage block
  DrawJewelTile 8, 37, 38, 39, 1
  ' Tile 9: Line-clear gold flash block
  DrawJewelTile 9, 40, 41, 42, 0

  ' Tile 10: Ghost piece outline on obsidian well
  ox% = 9 * 16 : oy% = 0
  DrawFillIdx ox%, oy%, 16, 16, 1
  DrawFillIdx ox% + 1, oy% + 1, 14, 14, 44
  DrawFillIdx ox% + 2, oy% + 2, 12, 12, 1
  DrawFillIdx ox% + 1, oy% + 1, 14, 1, 43
  DrawFillIdx ox% + 1, oy% + 14, 14, 1, 43
  DrawFillIdx ox% + 1, oy% + 1, 1, 14, 43
  DrawFillIdx ox% + 14, oy% + 1, 1, 14, 43

  ' Tile 11: Empty playfield well with subtle alignment dot
  ox% = 10 * 16 : oy% = 0
  DrawFillIdx ox%, oy%, 16, 16, 1
  PIXEL INDEX ox% + 15, oy% + 15, 10

  ' Tile 12: Royal indigo Russian palace brickwork background
  ox% = 11 * 16 : oy% = 0
  DrawFillIdx ox%, oy%, 16, 16, 2
  DrawFillIdx ox%, oy% + 7, 16, 1, 3
  DrawFillIdx ox%, oy% + 15, 16, 1, 3
  DrawFillIdx ox% + 7, oy%, 1, 7, 3
  DrawFillIdx ox% + 15, oy% + 8, 1, 7, 3

  ' Tile 13: Vertical ornate gold/crimson border pillar
  ox% = 12 * 16 : oy% = 0
  DrawFillIdx ox%, oy%, 16, 16, 2
  DrawFillIdx ox% + 3, oy%, 10, 16, 4
  DrawFillIdx ox% + 3, oy%, 2, 16, 5
  DrawFillIdx ox% + 11, oy%, 2, 16, 6
  DrawFillIdx ox% + 7, oy% + 3, 2, 10, 5

  ' Tile 14: Horizontal ornate gold/crimson beam
  ox% = 13 * 16 : oy% = 0
  DrawFillIdx ox%, oy%, 16, 16, 2
  DrawFillIdx ox%, oy% + 3, 16, 10, 4
  DrawFillIdx ox%, oy% + 3, 16, 2, 5
  DrawFillIdx ox%, oy% + 11, 16, 2, 6
  DrawFillIdx ox% + 3, oy% + 7, 10, 2, 5

  ' Tiles 15..18: Ornate golden corner medallions (TL, TR, BL, BR)
  FOR i% = 15 TO 18
    ox% = ((i% - 1) MOD 16) * 16
    oy% = ((i% - 1) \ 16) * 16
    DrawFillIdx ox%, oy%, 16, 16, 2
    DrawFillIdx ox% + 2, oy% + 2, 12, 12, 6
    DrawFillIdx ox% + 3, oy% + 3, 10, 10, 5
    DrawFillIdx ox% + 5, oy% + 5, 6, 6, 4
    DrawFillIdx ox% + 7, oy% + 7, 2, 2, 7
  NEXT i%

  PAGE WRITE 0
END SUB

' ============================================================================
' ATARI RUSSIAN ARCHITECTURE ART & FRAME RENDERING
' ============================================================================
SUB DrawOnionDome(cx%, baseY%, radius%, domeCol%, stripeCol%)
  LOCAL y%, r%
  ' Golden spire needle
  LINE cx%, baseY% - radius% * 2 - 12, cx%, baseY% - radius% - 2, 1, PIXEL_RGB%(5)
  ' Spire bulb
  CIRCLE cx%, baseY% - radius% - 5, 3, 0, 1, PIXEL_RGB%(5), PIXEL_RGB%(5)
  ' Onion bulb body
  CIRCLE cx%, baseY% - radius% \ 2, radius%, 0, 1.15, domeCol%, domeCol%
  TRIANGLE cx% - radius% + 2, baseY% - radius% + 1, cx% + radius% - 2, baseY% - radius% + 1, cx%, baseY% - radius% * 2 + 2, domeCol%, domeCol%
  ' Decorative vertical gold ribs
  LINE cx%, baseY% - radius% * 2 + 4, cx%, baseY%, 1, stripeCol%
  ' Drum base
  BOX cx% - radius% + 3, baseY%, (radius% - 3) * 2, 14, 1, PIXEL_RGB%(5), PIXEL_RGB%(4)
END SUB

FUNCTION PIXEL_RGB%(idx%)
  PIXEL_RGB% = palRgb%(idx%)
END FUNCTION

SUB DrawAtariMarquee(cx%, topY%)
  ' Multi-colored Atari Tetris arcade title
  BOX cx% - 114, topY%, 228, 36, 2, PIXEL_RGB%(5), PIXEL_RGB%(4)
  BOX cx% - 110, topY% + 4, 220, 28, 1, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT cx% - 86, topY% + 6, "T", L, 1, 2, &HE02828
  TEXT cx% - 54, topY% + 6, "E", L, 1, 2, &HE87818
  TEXT cx% - 22, topY% + 6, "T", L, 1, 2, &HE8C018
  TEXT cx% + 10, topY% + 6, "R", L, 1, 2, &H20C840
  TEXT cx% + 42, topY% + 6, "I", L, 1, 2, &H18C8E0
  TEXT cx% + 74, topY% + 6, "S", L, 1, 2, &HD038D0
END SUB

SUB DrawFrameTiles(leftCol%, topRow%, innerW%, innerH%)
  LOCAL c%, r%
  ' Corners
  TILEMAP SET 1, leftCol% - 1, topRow% - 1, TILE_BDR_TL
  TILEMAP SET 1, leftCol% + innerW%, topRow% - 1, TILE_BDR_TR
  TILEMAP SET 1, leftCol% - 1, topRow% + innerH%, TILE_BDR_BL
  TILEMAP SET 1, leftCol% + innerW%, topRow% + innerH%, TILE_BDR_BR
  ' Top & bottom beams
  FOR c% = leftCol% TO leftCol% + innerW% - 1
    TILEMAP SET 1, c%, topRow% - 1, TILE_BDR_H
    TILEMAP SET 1, c%, topRow% + innerH%, TILE_BDR_H
  NEXT c%
  ' Left & right pillars
  FOR r% = topRow% TO topRow% + innerH% - 1
    TILEMAP SET 1, leftCol% - 1, r%, TILE_BDR_V
    TILEMAP SET 1, leftCol% + innerW%, r%, TILE_BDR_V
  NEXT r%
  ' Clear interior to well tiles
  FOR r% = topRow% TO topRow% + innerH% - 1
    FOR c% = leftCol% TO leftCol% + innerW% - 1
      TILEMAP SET 1, c%, r%, TILE_EMPTY
    NEXT c%
  NEXT r%
END SUB

SUB FillBackgroundTiles
  TILEMAP FILL 1, TILE_BG
END SUB

' ============================================================================
' MUSIC & EMBEDDED SFX CONTROL
' ============================================================================
SUB StartMusic
  LOCAL fname$
  PLAY STOP
  IF musicIdx% = 0 THEN EXIT SUB
  SELECT CASE musicIdx%
    CASE 1: fname$ = "BRADINSK.MOD"
    CASE 2: fname$ = "KALINKA.MOD"
    CASE 3: fname$ = "TROIKA.MOD"
  END SELECT
  ON ERROR SKIP 1
  PLAY MODFILE fname$, 11025
  IF MM.ERRNO = 0 THEN PLAY VOLUME 75, 75
  ON ERROR CLEAR
END SUB

FUNCTION MusicName$()
  SELECT CASE musicIdx%
    CASE 0: MusicName$ = "MUTE"
    CASE 1: MusicName$ = "BRADINSKY"
    CASE 2: MusicName$ = "KALINKA"
    CASE 3: MusicName$ = "TROIKA"
    CASE ELSE: MusicName$ = "MUTE"
  END SELECT
END FUNCTION

SUB CycleMusic
  musicIdx% = (musicIdx% + 1) MOD 4
  StartMusic
END SUB

SUB PlaySfx(sfxId%, vol%)
  IF musicIdx% = 0 THEN EXIT SUB
  IF MM.INFO$(SOUND) <> "MODFILE" THEN EXIT SUB
  LOCAL slot%
  slot% = 1
  IF MM.INFO(SAMPLE PLAYING 1) THEN slot% = 2
  IF MM.INFO(SAMPLE PLAYING 2) THEN slot% = 3
  ON ERROR SKIP 1
  PLAY MODSAMPLE sfxId%, slot%, vol%, 16000
  ON ERROR CLEAR
END SUB

' ============================================================================
' NETWORKING (TCP CLIENT + ON SOCKET INTERRUPT HANDLER)
' ============================================================================
SUB CloseNet
  IF netOpen% THEN
    ON ERROR SKIP 2
    ON SOCKET #1, 0
    CLOSE #1
    ON ERROR CLEAR
  ENDIF
  netOpen% = 0
  netBuf$ = ""
  netQHead% = 0
  netQCount% = 0
  netLost% = 0
END SUB

SUB NetSend(msg$)
  IF netOpen% = 0 THEN EXIT SUB
  ON ERROR SKIP 1
  PRINT #1, msg$
  IF MM.ERRNO <> 0 THEN
    netLost% = 1
    ON ERROR CLEAR
  ENDIF
END SUB

SUB OnNetData
  LOCAL ch% = MM.SOCKET%
  IF ch% <> 1 THEN EXIT SUB
  LOCAL freeLen%, chunk$, nl%, netLine$
  DO WHILE LOC(#1) > 0
    freeLen% = 255 - LEN(netBuf$)
    IF freeLen% <= 0 THEN
      ' Line exceeded buffer; flush as complete line
      PushNetLine netBuf$
      netBuf$ = ""
      freeLen% = 255
    ENDIF
    chunk$ = INPUT$(freeLen%, #1)
    IF LEN(chunk$) = 0 THEN EXIT DO
    netBuf$ = netBuf$ + chunk$
    DO
      nl% = INSTR(netBuf$, CHR$(10))
      IF nl% = 0 THEN EXIT DO
      netLine$ = LEFT$(netBuf$, nl% - 1)
      IF RIGHT$(netLine$, 1) = CHR$(13) THEN netLine$ = LEFT$(netLine$, LEN(netLine$) - 1)
      netBuf$ = MID$(netBuf$, nl% + 1)
      IF LEN(netLine$) > 0 THEN PushNetLine netLine$
    LOOP
  LOOP
  IF EOF(#1) = 1 THEN
    netLost% = 1
    ON SOCKET #1, 0
  ENDIF
END SUB

SUB PushNetLine(netLine$)
  LOCAL tail%
  IF netQCount% >= NETQ_MAX THEN EXIT SUB
  tail% = (netQHead% + netQCount%) MOD NETQ_MAX
  netQ$(tail%) = netLine$
  INC netQCount%
END SUB

FUNCTION PopNetLine$()
  IF netQCount% <= 0 THEN
    PopNetLine$ = ""
    EXIT FUNCTION
  ENDIF
  PopNetLine$ = netQ$(netQHead%)
  netQHead% = (netQHead% + 1) MOD NETQ_MAX
  INC netQCount%, -1
END FUNCTION

FUNCTION NextToken$(s$, tokPos%)
  LOCAL n%, start%
  n% = LEN(s$)
  DO WHILE tokPos% <= n% AND MID$(s$, tokPos%, 1) = " "
    INC tokPos%
  LOOP
  IF tokPos% > n% THEN
    NextToken$ = ""
    EXIT FUNCTION
  ENDIF
  start% = tokPos%
  DO WHILE tokPos% <= n% AND MID$(s$, tokPos%, 1) <> " "
    INC tokPos%
  LOOP
  NextToken$ = MID$(s$, start%, tokPos% - start%)
END FUNCTION

SUB ProcessNetQueue
  LOCAL netLine$, cmd$, p%, tok$, seed%, g%, handled%
  LOCAL t%, r%, x%, y%
  handled% = 0
  DO WHILE netQCount% > 0
    IF appState% = ST_PLAY AND handled% >= 6 THEN EXIT DO
    INC handled%
    netLine$ = PopNetLine$()
    p% = 1
    cmd$ = UCASE$(NextToken$(netLine$, p%))
    SELECT CASE cmd$
      CASE "WELCOME"
        myPid% = VAL(NextToken$(netLine$, p%))
        myName$ = NextToken$(netLine$, p%)
        statusMsg$ = "CONNECTED AS " + myName$
        IF appState% = ST_LOBBY THEN DrawLobbyStatus
      CASE "LOBBY"
        lobCount% = 0
        lobBuilding% = 1
      CASE "PLAYER"
        IF lobBuilding% AND lobCount% < MAX_LOBBY THEN
          lobId%(lobCount%) = VAL(NextToken$(netLine$, p%))
          lobName$(lobCount%) = NextToken$(netLine$, p%)
          lobStat$(lobCount%) = NextToken$(netLine$, p%)
          INC lobCount%
        ENDIF
      CASE "LOBBY_END"
        lobBuilding% = 0
        IF lobSel% >= lobCount% AND lobCount% > 0 THEN lobSel% = lobCount% - 1
        IF appState% = ST_LOBBY THEN DrawLobbyList
      CASE "INVITE"
        invFromId% = VAL(NextToken$(netLine$, p%))
        invFromName$ = NextToken$(netLine$, p%)
        invMode$ = NextToken$(netLine$, p%)
        IF invMode$ = "" THEN invMode$ = "VS"
        IF appState% = ST_LOBBY THEN DrawInviteBanner
      CASE "DECLINED"
        tok$ = NextToken$(netLine$, p%)
        statusMsg$ = tok$ + " DECLINED YOUR CHALLENGE"
        IF appState% = ST_LOBBY THEN DrawLobbyStatus
      CASE "ERR"
        statusMsg$ = MID$(netLine$, 5)
        IF appState% = ST_LOBBY THEN DrawLobbyStatus
      CASE "START"
        seed% = VAL(NextToken$(netLine$, p%))
        oppName$ = NextToken$(netLine$, p%)
        tok$ = NextToken$(netLine$, p%)
        IF tok$ <> "" THEN matchMode$ = tok$
        invFromId% = 0
        InitMatch seed%
        appState% = ST_PLAY
        EXIT SUB
      CASE "P"
        IF appState% = ST_PLAY THEN
          t% = VAL(NextToken$(netLine$, p%))
          r% = VAL(NextToken$(netLine$, p%))
          x% = VAL(NextToken$(netLine$, p%))
          y% = VAL(NextToken$(netLine$, p%))
          oppCurT% = t% : oppCurR% = r% : oppCurX% = x% : oppCurY% = y%
          oppHasPiece% = 1
          DrawOppPiece
        ENDIF
      CASE "B"
        IF appState% = ST_PLAY THEN
          tok$ = MID$(netLine$, 3)
          IF LEN(tok$) >= 200 THEN
            ApplyOppBoard tok$
          ENDIF
        ENDIF
      CASE "H"
        IF appState% = ST_PLAY THEN
          oppScore% = VAL(NextToken$(netLine$, p%))
          oppLines% = VAL(NextToken$(netLine$, p%))
          oppLevel% = VAL(NextToken$(netLine$, p%))
          oppNext% = VAL(NextToken$(netLine$, p%))
          DrawOppHud
        ENDIF
      CASE "G"
        IF appState% = ST_PLAY AND matchMode$ = "VS" THEN
          g% = VAL(NextToken$(netLine$, p%))
          IF g% > 0 THEN
            INC pendGarb%, g%
            IF pendGarb% > 12 THEN pendGarb% = 12
            PlaySfx SFX_GARB, 60
            DrawGarbageMeter
          ENDIF
        ENDIF
      CASE "OPP_OVER"
        IF appState% = ST_PLAY THEN
          oppScore% = VAL(NextToken$(netLine$, p%))
          oppLines% = VAL(NextToken$(netLine$, p%))
          oppOver% = 1
          DrawOppHud
          IF myOver% = 0 THEN
            resultTitle$ = "YOU WIN!"
            resultSub$ = oppName$ + " TOPPED OUT!"
            appState% = ST_RESULT
            EXIT SUB
          ENDIF
        ENDIF
      CASE "OPP_LEFT"
        IF appState% = ST_PLAY THEN
          resultTitle$ = "YOU WIN!"
          resultSub$ = oppName$ + " LEFT THE MATCH"
          appState% = ST_RESULT
          EXIT SUB
        ENDIF
    END SELECT
  LOOP
END SUB

' ============================================================================
' STATE 0: TITLE & SERVER CONNECTION SCREEN
' ============================================================================
SUB DrawConnectField(idx%, activeIdx%)
  LOCAL fy%, fval$, shown$, boxCol%
  fy% = 148 + idx% * 56
  SELECT CASE idx%
    CASE 0: fval$ = myName$
    CASE 1: fval$ = srvHost$
    CASE 2: fval$ = srvPort$
  END SELECT
  IF LEN(fval$) > 34 THEN shown$ = RIGHT$(fval$, 34) ELSE shown$ = fval$
  PAGE WRITE 0
  IF activeIdx% = idx% THEN boxCol% = PIXEL_RGB%(5) ELSE boxCol% = PIXEL_RGB%(6)
  BOX 168, fy% + 16, 304, 24, 2, boxCol%, PIXEL_RGB%(1)
  IF activeIdx% = idx% THEN
    TEXT 176, fy% + 22, shown$ + "_", L, 1, 1, PIXEL_RGB%(7)
  ELSE
    TEXT 176, fy% + 22, shown$, L, 1, 1, PIXEL_RGB%(8)
  ENDIF
END SUB

SUB DrawConnectStatus
  LOCAL msg$
  msg$ = statusMsg$
  IF LEN(msg$) > 42 THEN msg$ = LEFT$(msg$, 42)
  PAGE WRITE 0
  BOX 140, 366, 360, 34, 1, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT 320, 377, msg$, C, 1, 1, PIXEL_RGB%(13)
END SUB

SUB DrawConnectFrame(fieldIdx%)
  LOCAL i%, fy%, label$
  FillBackgroundTiles
  PAGE WRITE 0
  CLS
  ' Russian skyline silhouettes flanking the hint bar
  DrawOnionDome 52, 446, 20, PIXEL_RGB%(45), PIXEL_RGB%(5)
  DrawOnionDome 98, 452, 15, PIXEL_RGB%(46), PIXEL_RGB%(5)
  DrawOnionDome 542, 452, 15, PIXEL_RGB%(46), PIXEL_RGB%(5)
  DrawOnionDome 588, 446, 20, PIXEL_RGB%(47), PIXEL_RGB%(5)

  DrawAtariMarquee 320, 34
  TEXT 320, 82, "TWO-PLAYER NETWORK EDITION", C, 1, 1, PIXEL_RGB%(8)

  ' Ornate dialog panel
  BOX 140, 118, 360, 232, 2, PIXEL_RGB%(5), PIXEL_RGB%(11)
  BOX 146, 124, 348, 220, 1, PIXEL_RGB%(4), -1

  FOR i% = 0 TO 2
    fy% = 148 + i% * 56
    SELECT CASE i%
      CASE 0: label$ = "PLAYER NAME"
      CASE 1: label$ = "SERVER HOST"
      CASE 2: label$ = "SERVER PORT"
    END SELECT
    TEXT 168, fy%, label$, L, 1, 1, PIXEL_RGB%(8)
    DrawConnectField i%, fieldIdx%
  NEXT i%

  ' Status & hint bar
  DrawConnectStatus
  TEXT 320, 418, "[TAB/UP/DN] FIELD   [ENTER] CONNECT   [ESC] QUIT", C, 1, 1, PIXEL_RGB%(8)
END SUB

SUB RunConnectScreen
  LOCAL fieldIdx%, prevIdx%, k$, c%, spec$
  OPTION KEYBOARD CONSOLE
  PLAY STOP
  CloseNet
  FlushKeys
  fieldIdx% = 0
  DrawConnectFrame fieldIdx%

  DO WHILE appState% = ST_CONNECT
    c% = ReadKeyCode%()
    IF c% = 0 THEN
      PAUSE 16
      CONTINUE DO
    ENDIF
    k$ = CHR$(c%)
    SELECT CASE c%
      CASE 27 ' ESC -> exit game cleanly
        PLAY STOP
        CloseNet
        MODE TEXT
        END
      CASE 9, 129 ' TAB or Down arrow -> next field
        prevIdx% = fieldIdx%
        fieldIdx% = (fieldIdx% + 1) MOD 3
        DrawConnectField prevIdx%, fieldIdx%
        DrawConnectField fieldIdx%, fieldIdx%
      CASE 128 ' Up arrow -> previous field
        prevIdx% = fieldIdx%
        fieldIdx% = (fieldIdx% + 2) MOD 3
        DrawConnectField prevIdx%, fieldIdx%
        DrawConnectField fieldIdx%, fieldIdx%
      CASE 8, 127 ' Backspace
        IF fieldIdx% = 0 AND LEN(myName$) > 0 THEN
          myName$ = LEFT$(myName$, LEN(myName$) - 1)
          DrawConnectField 0, fieldIdx%
        ELSEIF fieldIdx% = 1 AND LEN(srvHost$) > 0 THEN
          srvHost$ = LEFT$(srvHost$, LEN(srvHost$) - 1)
          DrawConnectField 1, fieldIdx%
        ELSEIF fieldIdx% = 2 AND LEN(srvPort$) > 0 THEN
          srvPort$ = LEFT$(srvPort$, LEN(srvPort$) - 1)
          DrawConnectField 2, fieldIdx%
        ENDIF
      CASE 13 ' Enter -> connect!
        IF myName$ = "" THEN
          myName$ = "FOENIX"
          DrawConnectField 0, fieldIdx%
        ENDIF
        IF srvHost$ = "" THEN
          srvHost$ = "10.0.2.2"
          DrawConnectField 1, fieldIdx%
        ENDIF
        IF srvPort$ = "" THEN
          srvPort$ = "9000"
          DrawConnectField 2, fieldIdx%
        ENDIF
        statusMsg$ = "CONNECTING TO " + srvHost$ + ":" + srvPort$ + "..."
        DrawConnectStatus
        spec$ = "tcp:" + srvHost$ + ":" + srvPort$ + ",TIMEOUT=5000"
        ON ERROR SKIP 1
        OPEN spec$ FOR RANDOM AS #1
        IF MM.ERRNO <> 0 THEN
          statusMsg$ = "FAILED: " + MM.ERRMSG$
          ON ERROR CLEAR
          DrawConnectStatus
        ELSE
          netOpen% = 1
          netBuf$ = ""
          netQHead% = 0 : netQCount% = 0 : netLost% = 0
          lobCount% = 0 : lobSel% = 0 : invFromId% = 0
          ON SOCKET #1, OnNetData
          NetSend "HELLO " + myName$
          appState% = ST_LOBBY
          EXIT SUB
        ENDIF
      CASE ELSE
        IF c% >= 33 AND c% <= 126 THEN
          IF fieldIdx% = 0 AND LEN(myName$) < 12 THEN
            myName$ = myName$ + UCASE$(k$)
            DrawConnectField 0, fieldIdx%
          ELSEIF fieldIdx% = 1 AND LEN(srvHost$) < 48 THEN
            srvHost$ = srvHost$ + k$
            DrawConnectField 1, fieldIdx%
          ELSEIF fieldIdx% = 2 AND c% >= 48 AND c% <= 57 AND LEN(srvPort$) < 5 THEN
            srvPort$ = srvPort$ + k$
            DrawConnectField 2, fieldIdx%
          ENDIF
        ENDIF
    END SELECT
  LOOP
END SUB

' ============================================================================
' STATE 1: MULTIPLAYER LOBBY SCREEN
' ============================================================================
SUB DrawLobbyFrame
  FillBackgroundTiles
  PAGE WRITE 0
  CLS
  DrawAtariMarquee 320, 14
  TEXT 320, 58, "MULTIPLAYER LOBBY  -  " + srvHost$ + ":" + srvPort$, C, 1, 1, PIXEL_RGB%(8)

  ' Player roster panel
  BOX 64, 80, 512, 276, 2, PIXEL_RGB%(5), PIXEL_RGB%(11)
  BOX 68, 84, 504, 24, 0, , PIXEL_RGB%(4)
  TEXT 84, 90, "ID", L, 1, 1, PIXEL_RGB%(5)
  TEXT 140, 90, "PLAYER", L, 1, 1, PIXEL_RGB%(5)
  TEXT 360, 90, "STATUS", L, 1, 1, PIXEL_RGB%(5)
  TEXT 480, 90, "ROLE", L, 1, 1, PIXEL_RGB%(5)

  ' Settings & status panel
  BOX 64, 368, 512, 56, 2, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT 320, 440, "[UP/DN] PICK  [ENTER] CHALLENGE  [G] MODE  [M] MUSIC  [R] REFRESH  [ESC] BACK", C, 1, 1, PIXEL_RGB%(8)

  DrawLobbyList
  DrawLobbyStatus
  IF invFromId% > 0 THEN DrawInviteBanner
END SUB

SUB DrawLobbyList
  LOCAL i%, ry%, bg%, stCol%, role$
  BOX 70, 110, 500, 242, 0, , PIXEL_RGB%(11)
  IF lobCount% = 0 THEN
    TEXT 320, 210, "WAITING FOR PLAYERS...", C, 1, 1, PIXEL_RGB%(8)
    EXIT SUB
  ENDIF
  FOR i% = 0 TO lobCount% - 1
    IF i% >= 10 THEN EXIT FOR
    ry% = 114 + i% * 23
    IF i% = lobSel% THEN
      BOX 74, ry% - 2, 492, 21, 1, PIXEL_RGB%(5), PIXEL_RGB%(14)
    ENDIF
    TEXT 84, ry% + 2, "#" + STR$(lobId%(i%)), L, 1, 1, PIXEL_RGB%(8)
    TEXT 140, ry% + 2, lobName$(i%), L, 1, 1, PIXEL_RGB%(7)
    IF lobStat$(i%) = "IDLE" THEN stCol% = PIXEL_RGB%(12) ELSE stCol% = PIXEL_RGB%(13)
    TEXT 360, ry% + 2, lobStat$(i%), L, 1, 1, stCol%
    IF lobId%(i%) = myPid% THEN role$ = "(YOU)" ELSE role$ = ""
    TEXT 480, ry% + 2, role$, L, 1, 1, PIXEL_RGB%(5)
  NEXT i%
END SUB

SUB DrawLobbyStatus
  LOCAL modeTxt$
  BOX 68, 372, 504, 48, 0, , PIXEL_RGB%(11)
  IF matchMode$ = "VS" THEN modeTxt$ = "VS GARBAGE" ELSE modeTxt$ = "SCORE RACE"
  TEXT 82, 378, "MODE: " + modeTxt$, L, 1, 1, PIXEL_RGB%(5)
  TEXT 320, 378, "MUSIC: " + MusicName$(), L, 1, 1, PIXEL_RGB%(8)
  TEXT 82, 400, statusMsg$, L, 1, 1, PIXEL_RGB%(12)
END SUB

SUB DrawInviteBanner
  BOX 120, 180, 400, 112, 3, PIXEL_RGB%(5), PIXEL_RGB%(4)
  BOX 128, 188, 384, 96, 1, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT 320, 200, "CHALLENGE RECEIVED!", C, 1, 1, PIXEL_RGB%(5)
  TEXT 320, 224, invFromName$ + " (" + invMode$ + " MODE)", C, 1, 1, PIXEL_RGB%(7)
  TEXT 320, 256, "[Y] ACCEPT     [N] DECLINE", C, 1, 1, PIXEL_RGB%(12)
END SUB

SUB RunLobbyScreen
  LOCAL k$, c%, uk$
  OPTION KEYBOARD CONSOLE
  PLAY STOP
  FlushKeys
  DrawLobbyFrame

  DO WHILE appState% = ST_LOBBY
    ProcessNetQueue
    IF appState% <> ST_LOBBY THEN EXIT SUB
    IF netLost% THEN
      statusMsg$ = "DISCONNECTED FROM SERVER"
      appState% = ST_CONNECT
      EXIT SUB
    ENDIF

    c% = ReadKeyCode%()
    IF c% = 0 THEN
      PAUSE 16
      CONTINUE DO
    ENDIF
    uk$ = UCASE$(CHR$(c%))

    IF invFromId% > 0 THEN
      IF uk$ = "Y" OR c% = 13 THEN
        NetSend "ACCEPT " + STR$(invFromId%)
        invFromId% = 0
        statusMsg$ = "STARTING MATCH..."
        DrawLobbyFrame
      ELSEIF uk$ = "N" OR c% = 27 THEN
        NetSend "DECLINE " + STR$(invFromId%)
        invFromId% = 0
        statusMsg$ = "CHALLENGE DECLINED"
        DrawLobbyFrame
      ENDIF
      CONTINUE DO
    ENDIF

    SELECT CASE c%
      CASE 27 ' ESC -> disconnect
        statusMsg$ = "DISCONNECTED"
        appState% = ST_CONNECT
        EXIT SUB
      CASE 128, 119, 87 ' UP or W
        IF lobCount% > 0 THEN
          lobSel% = (lobSel% + lobCount% - 1) MOD lobCount%
          DrawLobbyList
        ENDIF
      CASE 129, 115, 83 ' DOWN or S
        IF lobCount% > 0 THEN
          lobSel% = (lobSel% + 1) MOD lobCount%
          DrawLobbyList
        ENDIF
      CASE 13 ' ENTER -> challenge selected player
        IF lobCount% > 0 THEN
          IF lobId%(lobSel%) = myPid% THEN
            statusMsg$ = "PICK ANOTHER PLAYER TO CHALLENGE"
            DrawLobbyStatus
          ELSEIF lobStat$(lobSel%) <> "IDLE" THEN
            statusMsg$ = lobName$(lobSel%) + " IS ALREADY IN A MATCH"
            DrawLobbyStatus
          ELSE
            NetSend "CHALLENGE " + STR$(lobId%(lobSel%)) + " " + matchMode$
            statusMsg$ = "CHALLENGING " + lobName$(lobSel%) + "..."
            DrawLobbyStatus
          ENDIF
        ENDIF
      CASE ELSE
        IF uk$ = "G" THEN
          IF matchMode$ = "VS" THEN matchMode$ = "RACE" ELSE matchMode$ = "VS"
          DrawLobbyStatus
        ELSEIF uk$ = "M" THEN
          musicIdx% = (musicIdx% + 1) MOD 4
          DrawLobbyStatus
        ELSEIF uk$ = "R" THEN
          NetSend "LIST"
          statusMsg$ = "REFRESHING LOBBY..."
          DrawLobbyStatus
        ENDIF
    END SELECT
  LOOP
END SUB

' ============================================================================
' STATE 2: 2-PLAYER TETRIS MATCH ENGINE
' ============================================================================
SUB InitMatch(seed%)
  LOCAL r%, c%
  FOR r% = 0 TO 19
    oppRow$(r%) = "0000000000"
    FOR c% = 0 TO 9
      myBoard%(r%, c%) = 0
      oppBoard%(r%, c%) = 0
    NEXT c%
  NEXT r%
  myScore% = 0 : myLines% = 0 : myLevel% = 0 : myOver% = 0
  oppScore% = 0 : oppLines% = 0 : oppLevel% = 0 : oppNext% = 0 : oppOver% = 0
  oppHasPiece% = 0 : prevOppOn% = 0 : prevMyOn% = 0 : prevGhOn% = 0
  pendGarb% = 0 : lockSent% = 0

  SeedBag seed%
  curType% = DrawBagPiece%()
  nxtType% = DrawBagPiece%()
  curRot% = 0 : curX% = 3 : curY% = 0

  ' Reset keyboard edge detectors
  keyPrevLeft% = 0 : keyPrevRight% = 0 : keyPrevUp% = 0 : keyPrevDown% = 0
  keyPrevZ% = 0 : keyPrevSpace% = 0 : keyPrevM% = 0 : keyPrevH% = 0 : keyPrevEsc% = 0
  dasDir% = 0 : dasStart% = 0 : dasNext% = 0

  DrawMatchLayout
  DrawMyPiece
  DrawMyHud
  DrawOppHud
  DrawGarbageMeter
  SendMyBoard
  SendMyPiece
  SendMyHud
  StartMusic
END SUB

SUB DrawMatchLayout
  FillBackgroundTiles
  DrawFrameTiles P1_COL, P1_ROW, 10, 20
  DrawFrameTiles P2_COL, P2_ROW, 10, 20
  DrawFrameTiles P1_NEXT_COL, NEXT_ROW, 4, 4
  DrawFrameTiles P2_NEXT_COL, NEXT_ROW, 4, 4

  PAGE WRITE 0
  CLS
  DrawAtariMarquee 320, 12

  ' Russian palace domes flanking the center HUD footer
  DrawOnionDome 240, 446, 13, PIXEL_RGB%(45), PIXEL_RGB%(5)
  DrawOnionDome 320, 444, 15, PIXEL_RGB%(46), PIXEL_RGB%(5)
  DrawOnionDome 400, 446, 13, PIXEL_RGB%(47), PIXEL_RGB%(5)

  ' Player banners
  BOX 24, 52, 176, 24, 1, PIXEL_RGB%(5), PIXEL_RGB%(4)
  TEXT 112, 58, myName$, C, 1, 1, PIXEL_RGB%(7)

  BOX 440, 52, 176, 24, 1, PIXEL_RGB%(5), PIXEL_RGB%(4)
  TEXT 528, 58, oppName$, C, 1, 1, PIXEL_RGB%(7)

  ' Next labels
  TEXT 256, 82, "NEXT", C, 1, 1, PIXEL_RGB%(5)
  TEXT 384, 82, "NEXT", C, 1, 1, PIXEL_RGB%(5)

  ' Center stats boxes
  BOX 214, 198, 212, 74, 2, PIXEL_RGB%(5), PIXEL_RGB%(11)
  TEXT 224, 206, "YOUR SCORE", L, 1, 1, PIXEL_RGB%(8)
  TEXT 224, 234, "LINES", L, 1, 1, PIXEL_RGB%(8)
  TEXT 332, 234, "LEVEL", L, 1, 1, PIXEL_RGB%(8)

  BOX 214, 282, 212, 74, 2, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT 224, 290, "OPP SCORE", L, 1, 1, PIXEL_RGB%(8)
  TEXT 224, 318, "LINES", L, 1, 1, PIXEL_RGB%(8)
  TEXT 332, 318, "LEVEL", L, 1, 1, PIXEL_RGB%(8)

  ' Mode & Music status
  LOCAL mLabel$
  IF matchMode$ = "VS" THEN mLabel$ = "VS GARBAGE" ELSE mLabel$ = "SCORE RACE"
  TEXT 320, 366, mLabel$ + "  |  " + MusicName$(), C, 1, 1, PIXEL_RGB%(5)

  ' Bottom controls guide
  TEXT 320, 462, "A/D:MOVE  W/Z:ROT  S:DOWN  SPC:DROP  H:GHOST  M:MUSIC  ESC:LOBBY", C, 1, 1, PIXEL_RGB%(8)
END SUB

SUB DrawNextPreview(baseCol%, ptype%)
  LOCAL r%, c%, i%, dx%, dy%
  FOR r% = 0 TO 3
    FOR c% = 0 TO 3
      TILEMAP SET 1, baseCol% + c%, NEXT_ROW + r%, TILE_EMPTY
    NEXT c%
  NEXT r%
  IF ptype% < 1 OR ptype% > 7 THEN EXIT SUB
  FOR i% = 0 TO 3
    dx% = shapeX%(ptype%, 0, i%)
    dy% = shapeY%(ptype%, 0, i%)
    IF ptype% > 1 THEN INC dy%, 1
    TILEMAP SET 1, baseCol% + dx%, NEXT_ROW + dy%, ptype%
  NEXT i%
END SUB

SUB DrawMyScore
  PAGE WRITE 0
  BOX 324, 204, 96, 18, 0, , PIXEL_RGB%(11)
  TEXT 416, 206, STR$(myScore%), R, 1, 1, PIXEL_RGB%(7)
END SUB

SUB DrawMyHud
  DrawMyScore
  BOX 274, 232, 50, 18, 0, , PIXEL_RGB%(11)
  TEXT 320, 234, STR$(myLines%), R, 1, 1, PIXEL_RGB%(12)
  BOX 382, 232, 38, 18, 0, , PIXEL_RGB%(11)
  TEXT 416, 234, STR$(myLevel%), R, 1, 1, PIXEL_RGB%(5)
  DrawNextPreview P1_NEXT_COL, nxtType%
END SUB

SUB DrawOppHud
  PAGE WRITE 0
  BOX 324, 288, 96, 18, 0, , PIXEL_RGB%(11)
  TEXT 416, 290, STR$(oppScore%), R, 1, 1, PIXEL_RGB%(7)
  BOX 274, 316, 50, 18, 0, , PIXEL_RGB%(11)
  TEXT 320, 318, STR$(oppLines%), R, 1, 1, PIXEL_RGB%(13)
  BOX 382, 316, 38, 18, 0, , PIXEL_RGB%(11)
  TEXT 416, 318, STR$(oppLevel%), R, 1, 1, PIXEL_RGB%(5)
  DrawNextPreview P2_NEXT_COL, oppNext%
END SUB

SUB DrawGarbageMeter
  PAGE WRITE 0
  BOX 214, 384, 212, 18, 1, PIXEL_RGB%(6), PIXEL_RGB%(11)
  IF pendGarb% > 0 THEN
    LOCAL w%
    w% = pendGarb% * 17
    IF w% > 208 THEN w% = 208
    BOX 216, 386, w%, 14, 0, , PIXEL_RGB%(9)
    TEXT 320, 387, "INCOMING GARBAGE: " + STR$(pendGarb%), C, 1, 1, PIXEL_RGB%(7)
  ELSE
    TEXT 320, 387, "GARBAGE QUEUE: 0", C, 1, 1, PIXEL_RGB%(8)
  ENDIF
END SUB

' --- Board & Piece Rendering on Hardware Tilemap ---
FUNCTION CanPlace%(ptype%, rot%, px%, py%)
  LOCAL i%, gx%, gy%
  FOR i% = 0 TO 3
    gx% = px% + shapeX%(ptype%, rot%, i%)
    gy% = py% + shapeY%(ptype%, rot%, i%)
    IF gx% < 0 OR gx% > 9 OR gy% > 19 THEN
      CanPlace% = 0
      EXIT FUNCTION
    ENDIF
    IF gy% >= 0 THEN
      IF myBoard%(gy%, gx%) <> 0 THEN
        CanPlace% = 0
        EXIT FUNCTION
      ENDIF
    ENDIF
  NEXT i%
  CanPlace% = 1
END FUNCTION

SUB RestoreMyCell(gx%, gy%)
  LOCAL v%
  IF gx% < 0 OR gx% > 9 OR gy% < 0 OR gy% > 19 THEN EXIT SUB
  v% = myBoard%(gy%, gx%)
  IF v% = 0 THEN v% = TILE_EMPTY
  TILEMAP SET 1, P1_COL + gx%, P1_ROW + gy%, v%
END SUB

SUB RestoreOppCell(gx%, gy%)
  LOCAL v%
  IF gx% < 0 OR gx% > 9 OR gy% < 0 OR gy% > 19 THEN EXIT SUB
  v% = oppBoard%(gy%, gx%)
  IF v% = 0 THEN v% = TILE_EMPTY
  TILEMAP SET 1, P2_COL + gx%, P2_ROW + gy%, v%
END SUB

SUB DrawMyPiece
  LOCAL i%, gx%, gy%, ghostY%
  ' Erase old ghost & old active piece
  IF prevGhOn% THEN
    FOR i% = 0 TO 3
      RestoreMyCell prevGhX%(i%), prevGhY%(i%)
    NEXT i%
    prevGhOn% = 0
  ENDIF
  IF prevMyOn% THEN
    FOR i% = 0 TO 3
      RestoreMyCell prevMyX%(i%), prevMyY%(i%)
    NEXT i%
    prevMyOn% = 0
  ENDIF

  ' Draw ghost drop preview first
  IF ghostOn% THEN
    ghostY% = curY%
    DO WHILE CanPlace%(curType%, curRot%, curX%, ghostY% + 1)
      INC ghostY%
    LOOP
    IF ghostY% > curY% THEN
      FOR i% = 0 TO 3
        gx% = curX% + shapeX%(curType%, curRot%, i%)
        gy% = ghostY% + shapeY%(curType%, curRot%, i%)
        prevGhX%(i%) = gx% : prevGhY%(i%) = gy%
        IF gy% >= 0 AND gy% <= 19 THEN
          TILEMAP SET 1, P1_COL + gx%, P1_ROW + gy%, TILE_GHOST
        ENDIF
      NEXT i%
      prevGhOn% = 1
    ENDIF
  ENDIF

  ' Draw active falling piece
  FOR i% = 0 TO 3
    gx% = curX% + shapeX%(curType%, curRot%, i%)
    gy% = curY% + shapeY%(curType%, curRot%, i%)
    prevMyX%(i%) = gx% : prevMyY%(i%) = gy%
    IF gy% >= 0 AND gy% <= 19 THEN
      TILEMAP SET 1, P1_COL + gx%, P1_ROW + gy%, curType%
    ENDIF
  NEXT i%
  prevMyOn% = 1
END SUB

SUB RedrawMyBoard
  LOCAL r%, c%, v%
  prevMyOn% = 0 : prevGhOn% = 0
  FOR r% = 0 TO 19
    FOR c% = 0 TO 9
      v% = myBoard%(r%, c%)
      IF v% = 0 THEN v% = TILE_EMPTY
      TILEMAP SET 1, P1_COL + c%, P1_ROW + r%, v%
    NEXT c%
  NEXT r%
END SUB

SUB DrawOppPiece
  LOCAL i%, gx%, gy%
  IF prevOppOn% THEN
    FOR i% = 0 TO 3
      RestoreOppCell prevOppX%(i%), prevOppY%(i%)
    NEXT i%
    prevOppOn% = 0
  ENDIF
  IF oppHasPiece% = 0 OR oppCurT% < 1 OR oppCurT% > 7 THEN EXIT SUB
  FOR i% = 0 TO 3
    gx% = oppCurX% + shapeX%(oppCurT%, oppCurR%, i%)
    gy% = oppCurY% + shapeY%(oppCurT%, oppCurR%, i%)
    prevOppX%(i%) = gx% : prevOppY%(i%) = gy%
    IF gx% >= 0 AND gx% <= 9 AND gy% >= 0 AND gy% <= 19 THEN
      TILEMAP SET 1, P2_COL + gx%, P2_ROW + gy%, oppCurT%
    ENDIF
  NEXT i%
  prevOppOn% = 1
END SUB

SUB ApplyOppBoard(flat$)
  LOCAL r%, c%, v%, ch%, rowStr$
  IF prevOppOn% THEN
    FOR r% = 0 TO 3
      RestoreOppCell prevOppX%(r%), prevOppY%(r%)
    NEXT r%
    prevOppOn% = 0
  ENDIF
  FOR r% = 0 TO 19
    rowStr$ = MID$(flat$, r% * 10 + 1, 10)
    IF rowStr$ <> oppRow$(r%) THEN
      oppRow$(r%) = rowStr$
      FOR c% = 0 TO 9
        ch% = ASC(MID$(rowStr$, c% + 1, 1)) - 48
        IF ch% < 0 OR ch% > 8 THEN ch% = 0
        IF ch% <> oppBoard%(r%, c%) THEN
          oppBoard%(r%, c%) = ch%
          v% = ch%
          IF v% = 0 THEN v% = TILE_EMPTY
          TILEMAP SET 1, P2_COL + c%, P2_ROW + r%, v%
        ENDIF
      NEXT c%
    ENDIF
  NEXT r%
  IF oppHasPiece% THEN DrawOppPiece
END SUB

SUB SendMyPiece
  NetSend "P " + STR$(curType%) + " " + STR$(curRot%) + " " + STR$(curX%) + " " + STR$(curY%)
END SUB

SUB SendMyHud
  NetSend "H " + STR$(myScore%) + " " + STR$(myLines%) + " " + STR$(myLevel%) + " " + STR$(nxtType%)
END SUB

SUB SendMyBoard
  LOCAL r%, c%, s$
  s$ = "B "
  FOR r% = 0 TO 19
    FOR c% = 0 TO 9
      s$ = s$ + CHR$(48 + myBoard%(r%, c%))
    NEXT c%
  NEXT r%
  NetSend s$
END SUB

' --- Piece Movement, Rotation (with Wall Kicks), Locking & Line Clears ---
SUB TryRotate(delta%)
  LOCAL nrot%, k%, kx%, ok%
  nrot% = (curRot% + delta% + 4) MOD 4
  ok% = 0
  FOR k% = 0 TO 4
    SELECT CASE k%
      CASE 0: kx% = 0
      CASE 1: kx% = -1
      CASE 2: kx% = 1
      CASE 3: kx% = -2
      CASE 4: kx% = 2
    END SELECT
    IF CanPlace%(curType%, nrot%, curX% + kx%, curY%) THEN
      curRot% = nrot%
      curX% = curX% + kx%
      ok% = 1
      EXIT FOR
    ENDIF
  NEXT k%
  IF ok% THEN
    PlaySfx SFX_ROT, 48
    DrawMyPiece
    SendMyPiece
  ENDIF
END SUB

SUB LockAndAdvance
  LOCAL i%, gx%, gy%, r%, c%, full%, cleared%, dst%, atk%, pts%, gap%, g%
  LOCAL clearRow%(19)
  ' Stamp active piece into myBoard%
  FOR i% = 0 TO 3
    gx% = curX% + shapeX%(curType%, curRot%, i%)
    gy% = curY% + shapeY%(curType%, curRot%, i%)
    IF gy% >= 0 AND gy% <= 19 AND gx% >= 0 AND gx% <= 9 THEN
      myBoard%(gy%, gx%) = curType%
    ENDIF
  NEXT i%
  prevMyOn% = 0 : prevGhOn% = 0

  ' Detect full rows
  cleared% = 0
  FOR r% = 0 TO 19
    full% = 1
    FOR c% = 0 TO 9
      IF myBoard%(r%, c%) = 0 THEN full% = 0 : EXIT FOR
    NEXT c%
    clearRow%(r%) = full%
    IF full% THEN INC cleared%
  NEXT r%

  IF cleared% > 0 THEN
    ' Atari golden flash on cleared lines
    FOR r% = 0 TO 19
      IF clearRow%(r%) THEN
        FOR c% = 0 TO 9
          TILEMAP SET 1, P1_COL + c%, P1_ROW + r%, TILE_FLASH
        NEXT c%
      ENDIF
    NEXT r%
    IF cleared% = 4 THEN PlaySfx SFX_TETRIS, 64 ELSE PlaySfx SFX_CLEAR, 60
    PAUSE 110

    ' Collapse remaining rows down
    dst% = 19
    FOR r% = 19 TO 0 STEP -1
      IF clearRow%(r%) = 0 THEN
        FOR c% = 0 TO 9
          myBoard%(dst%, c%) = myBoard%(r%, c%)
        NEXT c%
        INC dst%, -1
      ENDIF
    NEXT r%
    FOR r% = dst% TO 0 STEP -1
      FOR c% = 0 TO 9
        myBoard%(r%, c%) = 0
      NEXT c%
    NEXT r%

    ' Score & level
    SELECT CASE cleared%
      CASE 1: pts% = 40
      CASE 2: pts% = 100
      CASE 3: pts% = 300
      CASE 4: pts% = 1200
    END SELECT
    INC myScore%, pts% * (myLevel% + 1)
    INC myLines%, cleared%
    myLevel% = myLines% \ 10

    ' Attack garbage lines in VS mode (also cancels pending incoming garbage!)
    IF matchMode$ = "VS" THEN
      SELECT CASE cleared%
        CASE 1: atk% = 0
        CASE 2: atk% = 1
        CASE 3: atk% = 2
        CASE 4: atk% = 4
      END SELECT
      IF atk% > 0 AND pendGarb% > 0 THEN
        IF atk% >= pendGarb% THEN
          atk% = atk% - pendGarb%
          pendGarb% = 0
        ELSE
          pendGarb% = pendGarb% - atk%
          atk% = 0
        ENDIF
        DrawGarbageMeter
      ENDIF
      IF atk% > 0 THEN NetSend "G " + STR$(atk%)
    ENDIF
  ELSE
    PlaySfx SFX_LOCK, 56
  ENDIF

  ' Push any remaining incoming garbage from the bottom
  IF pendGarb% > 0 AND matchMode$ = "VS" THEN
    gap% = NextRand%(10)
    FOR g% = 1 TO pendGarb%
      FOR r% = 0 TO 18
        FOR c% = 0 TO 9
          myBoard%(r%, c%) = myBoard%(r% + 1, c%)
        NEXT c%
      NEXT r%
      FOR c% = 0 TO 9
        IF c% = gap% THEN myBoard%(19, c%) = 0 ELSE myBoard%(19, c%) = TILE_GARB
      NEXT c%
    NEXT g%
    pendGarb% = 0
    DrawGarbageMeter
  ENDIF

  RedrawMyBoard
  ' Spawn next piece
  curType% = nxtType%
  nxtType% = DrawBagPiece%()
  curRot% = 0 : curX% = 3 : curY% = 0

  SendMyBoard
  DrawMyHud
  SendMyHud

  IF CanPlace%(curType%, curRot%, curX%, curY%) = 0 THEN
    myOver% = 1
    PlaySfx SFX_OVER, 64
    NetSend "OVER " + STR$(myScore%) + " " + STR$(myLines%)
    resultTitle$ = "GAME OVER"
    resultSub$ = oppName$ + " WINS THE MATCH!"
    appState% = ST_RESULT
  ELSE
    DrawMyPiece
    SendMyPiece
  ENDIF
END SUB

FUNCTION GravityMs%(lv%)
  LOCAL ms%
  ms% = 720 - lv% * 55
  IF ms% < 75 THEN ms% = 75
  GravityMs% = ms%
END FUNCTION

SUB FlushKeys
  pendingKey% = 0
  DO WHILE INKEY$ <> ""
  LOOP
END SUB

' Buffered console key reader that decodes ANSI arrow sequences (ESC [ A/B/C/D)
' and both single-ESC and MCP double-ESC (27,27) cleanly.
FUNCTION ReadKeyCode%()
  LOCAL k$, k2$, k3$, c%, tries%, cc%
  IF pendingKey% > 0 THEN
    ReadKeyCode% = pendingKey%
    pendingKey% = 0
    EXIT FUNCTION
  ENDIF
  k$ = INKEY$
  IF k$ = "" THEN
    ReadKeyCode% = 0
    EXIT FUNCTION
  ENDIF
  c% = ASC(k$)
  IF c% = 27 THEN
    k2$ = INKEY$
    IF k2$ = "" THEN
      PAUSE 20
      k2$ = INKEY$
    ENDIF
    IF k2$ = "[" OR k2$ = "O" THEN
      ' Consume optional numeric/semicolon CSI params up to final letter
      DO
        k3$ = INKEY$
        tries% = 0
        DO WHILE k3$ = "" AND tries% < 3
          PAUSE 16
          k3$ = INKEY$
          INC tries%
        LOOP
        IF k3$ = "" THEN ReadKeyCode% = 0 : EXIT FUNCTION
        cc% = ASC(k3$)
        IF (cc% >= 48 AND cc% <= 57) OR cc% = 59 THEN CONTINUE DO
        SELECT CASE k3$
          CASE "A": ReadKeyCode% = 128 : EXIT FUNCTION ' Up
          CASE "B": ReadKeyCode% = 129 : EXIT FUNCTION ' Down
          CASE "C": ReadKeyCode% = 131 : EXIT FUNCTION ' Right
          CASE "D": ReadKeyCode% = 130 : EXIT FUNCTION ' Left
          CASE ELSE: ReadKeyCode% = 0 : EXIT FUNCTION
        END SELECT
      LOOP
    ENDIF
    IF k2$ <> "" AND ASC(k2$) <> 27 THEN pendingKey% = ASC(k2$)
    ReadKeyCode% = 27
    EXIT FUNCTION
  ENDIF
  ReadKeyCode% = c%
END FUNCTION

SUB RunMatchLoop
  LOCAL now%, c%, moved%, dropDist%, mLabel$, keysRead%, hardDropNext%

  ' Keep MCP console keyboard FIFO active so rapid key taps are buffered and never dropped.
  OPTION KEYBOARD CONSOLE
  rawKbd% = 0
  FlushKeys

  now% = TIMER
  dropNext% = now% + GravityMs%(myLevel%)
  hardDropNext% = 0

  DO WHILE appState% = ST_PLAY
    ProcessNetQueue
    IF appState% <> ST_PLAY THEN EXIT DO
    IF netLost% THEN
      statusMsg$ = "CONNECTION LOST"
      appState% = ST_CONNECT
      EXIT DO
    ENDIF

    ' Process all buffered keystrokes in order (zero lost taps)
    keysRead% = 0
    DO WHILE keysRead% < 16
      c% = ReadKeyCode%()
      IF c% = 0 THEN EXIT DO
      INC keysRead%
      now% = TIMER
      SELECT CASE c%
        CASE 27 ' ESC -> leave match to lobby
          NetSend "LEAVE"
          statusMsg$ = "RETURNED TO LOBBY"
          appState% = ST_LOBBY
          EXIT SUB
        CASE 109, 77 ' M -> cycle Atari music
          CycleMusic
          PAGE WRITE 0
          BOX 214, 362, 212, 18, 0, , PIXEL_RGB%(2)
          IF matchMode$ = "VS" THEN mLabel$ = "VS GARBAGE" ELSE mLabel$ = "SCORE RACE"
          TEXT 320, 366, mLabel$ + "  |  " + MusicName$(), C, 1, 1, PIXEL_RGB%(5)
        CASE 104, 72 ' H -> toggle ghost piece
          ghostOn% = 1 - ghostOn%
          DrawMyPiece
        CASE 97, 65, 130 ' A or Left -> move left
          hardDropNext% = 0
          IF CanPlace%(curType%, curRot%, curX% - 1, curY%) THEN
            INC curX%, -1
            PlaySfx SFX_MOVE, 36
            DrawMyPiece
            SendMyPiece
          ENDIF
        CASE 100, 68, 131 ' D or Right -> move right
          hardDropNext% = 0
          IF CanPlace%(curType%, curRot%, curX% + 1, curY%) THEN
            INC curX%, 1
            PlaySfx SFX_MOVE, 36
            DrawMyPiece
            SendMyPiece
          ENDIF
        CASE 119, 87, 120, 88, 128 ' W, X, or Up -> rotate CW
          hardDropNext% = 0
          TryRotate 1
        CASE 122, 90 ' Z -> rotate CCW
          hardDropNext% = 0
          TryRotate -1
        CASE 115, 83, 129 ' S or Down -> soft drop
          hardDropNext% = 0
          IF CanPlace%(curType%, curRot%, curX%, curY% + 1) THEN
            INC curY%
            INC myScore%, 1
            DrawMyPiece
            SendMyPiece
            DrawMyScore
            dropNext% = now% + GravityMs%(myLevel%)
          ELSE
            LockAndAdvance
            dropNext% = TIMER + GravityMs%(myLevel%)
            IF appState% <> ST_PLAY THEN EXIT SUB
          ENDIF
        CASE 32 ' Space -> hard drop (with bounce/key-repeat suppression)
          IF now% < hardDropNext% THEN
            hardDropNext% = now% + 220
          ELSE
            dropDist% = 0
            DO WHILE CanPlace%(curType%, curRot%, curX%, curY% + 1)
              INC curY%
              INC dropDist%
            LOOP
            INC myScore%, dropDist% * 2
            LockAndAdvance
            now% = TIMER
            dropNext% = now% + GravityMs%(myLevel%)
            hardDropNext% = now% + 220
            IF appState% <> ST_PLAY THEN EXIT SUB
            EXIT DO
          ENDIF
      END SELECT
    LOOP

    ' Natural gravity step
    now% = TIMER
    IF now% >= dropNext% THEN
      IF CanPlace%(curType%, curRot%, curX%, curY% + 1) THEN
        INC curY%
        DrawMyPiece
        SendMyPiece
        dropNext% = now% + GravityMs%(myLevel%)
      ELSE
        LockAndAdvance
        dropNext% = TIMER + GravityMs%(myLevel%)
        IF appState% <> ST_PLAY THEN EXIT DO
      ENDIF
    ENDIF

    PAUSE 8
  LOOP
END SUB

' ============================================================================
' STATE 3: MATCH RESULT OVERLAY
' ============================================================================
SUB RunResultScreen
  LOCAL k$, c%
  OPTION KEYBOARD CONSOLE
  PLAY STOP
  FlushKeys
  PAGE WRITE 0
  BOX 140, 156, 360, 160, 3, PIXEL_RGB%(5), PIXEL_RGB%(4)
  BOX 148, 164, 344, 144, 1, PIXEL_RGB%(6), PIXEL_RGB%(11)
  TEXT 320, 178, resultTitle$, C, 1, 2, PIXEL_RGB%(5)
  TEXT 320, 214, resultSub$, C, 1, 1, PIXEL_RGB%(7)
  TEXT 320, 240, myName$ + ": " + STR$(myScore%) + " (" + STR$(myLines%) + "L)", C, 1, 1, PIXEL_RGB%(12)
  TEXT 320, 258, oppName$ + ": " + STR$(oppScore%) + " (" + STR$(oppLines%) + "L)", C, 1, 1, PIXEL_RGB%(13)
  TEXT 320, 286, "[ENTER] RETURN TO LOBBY", C, 1, 1, PIXEL_RGB%(8)

  DO WHILE appState% = ST_RESULT
    ProcessNetQueue
    IF netLost% THEN
      statusMsg$ = "DISCONNECTED FROM SERVER"
      appState% = ST_CONNECT
      EXIT SUB
    ENDIF
    k$ = INKEY$
    IF k$ <> "" THEN
      c% = ASC(k$)
      IF c% = 13 OR c% = 32 OR c% = 27 THEN
        NetSend "LEAVE"
        statusMsg$ = "BACK IN LOBBY"
        appState% = ST_LOBBY
        EXIT SUB
      ENDIF
    ENDIF
    PAUSE 16
  LOOP
END SUB

' ============================================================================
' TETROMINO SHAPE TABLE (7 pieces x 4 rotations x 4 (x,y) pairs)
' Matches server.py SHAPES identically
' ============================================================================
ShapeData:
' 1: I (Cyan)
DATA 0,1, 1,1, 2,1, 3,1
DATA 2,0, 2,1, 2,2, 2,3
DATA 0,2, 1,2, 2,2, 3,2
DATA 1,0, 1,1, 1,2, 1,3
' 2: O (Yellow)
DATA 1,0, 2,0, 1,1, 2,1
DATA 1,0, 2,0, 1,1, 2,1
DATA 1,0, 2,0, 1,1, 2,1
DATA 1,0, 2,0, 1,1, 2,1
' 3: T (Magenta)
DATA 1,0, 0,1, 1,1, 2,1
DATA 1,0, 1,1, 2,1, 1,2
DATA 0,1, 1,1, 2,1, 1,2
DATA 1,0, 0,1, 1,1, 1,2
' 4: S (Green)
DATA 1,0, 2,0, 0,1, 1,1
DATA 1,0, 1,1, 2,1, 2,2
DATA 1,1, 2,1, 0,2, 1,2
DATA 0,0, 0,1, 1,1, 1,2
' 5: Z (Red)
DATA 0,0, 1,0, 1,1, 2,1
DATA 2,0, 1,1, 2,1, 1,2
DATA 0,1, 1,1, 1,2, 2,2
DATA 1,0, 0,1, 1,1, 0,2
' 6: J (Blue)
DATA 0,0, 0,1, 1,1, 2,1
DATA 1,0, 2,0, 1,1, 1,2
DATA 0,1, 1,1, 2,1, 2,2
DATA 1,0, 1,1, 0,2, 1,2
' 7: L (Orange)
DATA 2,0, 0,1, 1,1, 2,1
DATA 1,0, 1,1, 1,2, 2,2
DATA 0,1, 1,1, 2,1, 0,2
DATA 0,0, 1,0, 1,1, 1,2

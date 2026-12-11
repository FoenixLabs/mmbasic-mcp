IF MM.INFO$(SOUND) <> "OFF" OR MM.INFO(TRACK) <> "OFF" THEN ERROR "Initial audio state"

ON ERROR SKIP 1
PLAY WAV "TRUNCATE"
IF INSTR(MM.ERRMSG$, "Truncated WAV") = 0 THEN ERROR "Truncated WAV accepted"
ON ERROR CLEAR
ON ERROR SKIP 1
PLAY WAV "BADFMT"
IF INSTR(MM.ERRMSG$, "8- or 16-bit") = 0 THEN ERROR "Unsupported PCM accepted"
ON ERROR CLEAR
ON ERROR SKIP 1
PLAY TONE 20001, 0
IF MM.ERRNO = 0 THEN ERROR "Invalid tone accepted"
ON ERROR CLEAR

PLAY VOLUME 50, 100
PLAY TONE 1000, 1500, 450, ToneDone
IF MM.INFO$(SOUND) <> "TONE" THEN ERROR "TONE status"
PAUSE 110
PLAY PAUSE
PLAY PAUSE
IF MM.INFO(SOUND) <> "PAUSED" OR MM.INFO$(TRACK) <> "OFF" THEN ERROR "Pause status"
PAUSE 210
IF done% <> 0 THEN ERROR "Paused TONE callback"
PLAY VOLUME , 50
PLAY RESUME
PAUSE 650
IF done% <> 1 OR MM.INFO$(SOUND) <> "OFF" THEN ERROR "TONE completion"
PLAY VOLUME 100, 100

IF MM.DEVICE$ = "mcp-gen1" THEN statusAddr% = &HFEC22418 ELSE statusAddr% = &HFD004418
PLAY WAV "MEDIA/NESTED/STEREO", WavDone
IF MM.INFO$(SOUND) <> "WAV" THEN ERROR "WAV status"
IF UCASE$(MM.INFO$(TRACK)) <> "MEDIA/NESTED/STEREO.WAV" THEN ERROR "WAV track"
PAUSE 60
PLAY PAUSE
samplePos% = PEEK(WORD statusAddr%)
PAUSE 150
IF PEEK(WORD statusAddr%) <> samplePos% THEN ERROR "WAV position advanced while paused"
IF MM.INFO$(SOUND) <> "PAUSED" THEN ERROR "WAV pause status"
IF UCASE$(MM.INFO$(TRACK)) <> "MEDIA/NESTED/STEREO.WAV" THEN ERROR "Paused WAV track"
PLAY RESUME
PAUSE 60
IF PEEK(WORD statusAddr%) <= samplePos% THEN ERROR "WAV did not resume"
PAUSE 400
IF done% <> 2 OR MM.INFO$(TRACK) <> "OFF" THEN ERROR "WAV completion"

PLAY WAV "MONO8"
PAUSE 220
IF MM.INFO$(SOUND) <> "OFF" THEN ERROR "Mono WAV completion"

DIM left%(2047), right%(2047)
FOR word% = 0 TO 2047
  left%(word%) = &H2710D8F0
  IF word% AND 1 THEN right%(word%) = &HEC78EC78 ELSE right%(word%) = &H13881388
NEXT word%
PLAY ARRAY left%(), right%(), 48000, 8, 4000, ArrayDone
IF MM.INFO(SOUND) <> "ARRAY" THEN ERROR "ARRAY status"
ERASE left%, right%
PAUSE 180
IF done% <> 3 OR MM.INFO$(SOUND) <> "OFF" THEN ERROR "ARRAY completion"

PLAY TONE 960, 0, 400, ToneDone
PAUSE 70
PLAY CLOSE
PAUSE 500
IF done% <> 3 OR MM.INFO$(SOUND) <> "OFF" THEN ERROR "CLOSE fired callback"

PLAY TONE 440, 660, 250, ToneDone
PLAY PAUSE
PLAY TONE 660, 440, 250, ToneDone
IF MM.INFO$(SOUND) <> "PAUSED" THEN ERROR "Replacing a paused tone resumed it"
PLAY STOP
PAUSE 300
IF done% <> 3 OR MM.INFO$(SOUND) <> "OFF" THEN ERROR "STOP on paused tone"

PLAY WAV "LONG", WavDone
IF UCASE$(MM.INFO$(TRACK)) <> "LONG.WAV" THEN ERROR "Streaming WAV track"
endAt% = TIMER + 3600
DO WHILE TIMER < endAt%
  INC turns%
LOOP
IF MM.ERRNO <> 0 THEN ERROR MM.ERRMSG$
IF turns% = 0 OR done% <> 4 OR MM.INFO$(SOUND) <> "OFF" THEN ERROR "Streaming WAV completion"

PLAY WAV "ALBUM", WavDone
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 16) <> "/ALBUM/ALPHA.WAV" THEN ERROR "Playlist order"
PLAY PREVIOUS
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 9) <> "ALPHA.WAV" THEN ERROR "Playlist previous bound"
PLAY NEXT
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 8) <> "BETA.WAV" THEN ERROR "Playlist next"
PLAY PAUSE
PLAY NEXT
IF MM.INFO$(SOUND) <> "PAUSED" OR RIGHT$(UCASE$(MM.INFO$(TRACK)), 8) <> "ZETA.WAV" THEN ERROR "Playlist next while paused"
PLAY NEXT
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 8) <> "ZETA.WAV" THEN ERROR "Playlist next bound"
PLAY PREVIOUS
IF MM.INFO$(SOUND) <> "PAUSED" OR RIGHT$(UCASE$(MM.INFO$(TRACK)), 8) <> "BETA.WAV" THEN ERROR "Playlist previous while paused"
CHDIR "MEDIA"
PAUSE 200
IF done% <> 4 THEN ERROR "Playlist pause fired callback"
PLAY RESUME
PAUSE 580
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 8) <> "ZETA.WAV" OR done% <> 4 THEN ERROR "Playlist automatic advance"
PAUSE 450
IF done% <> 5 OR MM.INFO$(TRACK) <> "OFF" THEN ERROR "Playlist final callback"
CHDIR "../ALBUM"
PLAY WAV ""
IF RIGHT$(UCASE$(MM.INFO$(TRACK)), 9) <> "ALPHA.WAV" THEN ERROR "Current directory playlist"
PLAY STOP
ON ERROR SKIP 1
PLAY NEXT
IF INSTR(MM.ERRMSG$, "No audio playlist") = 0 THEN ERROR "Stopped playlist still active"
ON ERROR CLEAR

CHDIR ".."
PLAY WAV "BROKEN", WavDone
PAUSE 400
IF MM.INFO$(SOUND) <> "OFF" OR done% <> 5 THEN ERROR "Invalid playlist track did not stop"
IF INSTR(MM.ERRMSG$, "Invalid WAV header") = 0 THEN ERROR "Missing playlist error"
ON ERROR CLEAR

PLAY TONE 660, 880
PRINT "AUDIO CORE PASS"
END

SUB ToneDone
  INC done%
END SUB
SUB WavDone
  INC done%
END SUB
ArrayDone:
INC done%
IRETURN

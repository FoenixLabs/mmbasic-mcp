' Import the existing 17-pixel atlas grids as 16-pixel hardware images.
SUB NativeRoom
 LOCAL row%,col%,kind%,tile%
 portFloor%=17+difwall
 TILEMAP CREATE 1,64,64
 TILEMAP ATLAS 1,1,#9,18,14,17
 TILEMAP ATLAS 1,1,#9,18,14,17,portFloor%
 TILEMAP ATLAS 1,257,#8,18,14,17,portFloor%
 TILEMAP FILL 1,portFloor%
 FOR row%=0 TO 35
  FOR col%=0 TO 35
   kind%=st(row%,col%):tile%=0
   SELECT CASE kind%
   CASE 400 TO 599
    tile%=257+kind%-400
   CASE 600 TO 798
    tile%=1+kind%-600+difwall
   CASE 799,1023
    tile%=12+difwall
   END SELECT
   IF tile%>0 AND tile%<>portFloor% THEN TILEMAP SET 1,col%,row%,tile%
  NEXT col%
 NEXT row%
 TILEMAP SHOW 1,0
 LAYER SCROLL 0,(px+1)*16+SCX,(py+1)*16+SCY
END SUB

SUB NativeImages
 TILEMAP CREATE 3,32,32
 TILEMAP ATLAS 3,1,#12,18,14,17
 TILEMAP ATLAS 3,257,#5,18,14,17
 TILEMAP ATLAS 3,513,#8,18,14,17
 TILEMAP ATLAS 3,769,#9,18,14,17
END SUB

SUB RestoreNativeTile(col%,row%,kind%)
 IF kind%=434 THEN
  TILEMAP SET 1,col%,row%,291
 ELSE
  TILEMAP SET 1,col%,row%,portFloor%
 ENDIF
END SUB

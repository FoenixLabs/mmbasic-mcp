// <COPYRIGHT HOLDERS>  Geoff Graham, Peter Mather
// Copyright (c) 2021, <COPYRIGHT HOLDERS> All rights reserved.
// Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
// 1.    Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
// 2.    Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
//     in the documentation and/or other materials provided with the distribution.
// 3.    The name MMBasic be used when referring to the interpreter in any documentation and promotional material and the original copyright message be displayed
//     on the console at startup (additional copyright messages may be added).
// 4.    All advertising materials mentioning features or use of this software must display the following acknowledgement: This product includes software developed
//     by the <copyright holder>.
// 5.    Neither the name of the <copyright holder> nor the names of its contributors may be used to endorse or promote products derived from this software
//     without specific prior written permission.
// THIS SOFTWARE IS PROVIDED BY <COPYRIGHT HOLDERS> AS IS AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
// OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL <COPYRIGHT HOLDERS> BE LIABLE FOR ANY DIRECT,
// INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
// LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.


#include "../../Version.h"


int OptionFileErrorAbort = true;

// FatFs definitions
FATFS FatFs;
DIR dj;
FILINFO fno;

char FileGetChar(int fnbr);
char FilePutChar(char c, int fnbr);
int FileEOF(int fnbr);
char *GetCWD(void);
void File_CloseAll(void);
int InitSDCard(void);
int FindFreeFileNbr(void);
char *ChangeToDir(char *p);
void LoadImage(char *p);
void LoadFont(char *p);
int dirflags;
FRESULT FSerror;
const char H320[54]={0x42, 0x4D, 0x36, 0x84, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x40, 0x01, 0x00, 0x00, 0xF0, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x84, 0x03, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
const char H480[54]={0x42, 0x4D, 0x36, 0xFA, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0xE0, 0x01, 0x00, 0x00, 0x10, 0x01, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFA, 0x05, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
const char H800[54]={0x42, 0x4D, 0x36, 0x94, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x20, 0x03, 0x00, 0x00, 0xE0, 0x01, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x94, 0x11, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

/*****************************************************************************************
Mapping of errors reported by the file system to MMBasic file errors
*****************************************************************************************/
const int ErrorMap[] = {        0,                                  // 0
                               15,                                  // Assertion failed
                               12,                                  // Low level I/O error
                                1,                                  // No response from SDcard
                                6,                                  // Could not find the file
                                7,                                  // Could not find the path
                                7,                                  // The path name format is invalid
                               14,                                  // Prohibited access or directory full
                                8,                                  // Directory exists or path to it cannot be found
                               13,                                  // The file/directory object is invalid
                                2,                                  // SD card is write protected
                               13,                                  // The logical drive number is invalid
                                6,                                  // The volume has no work area
                               13,                                  // Not a FAT volume
                               13,                                  // Format aborted
                               13,                                  // Could not access volume
                               13,                                  // File sharing policy
                               13,                                  // Buffer could not be allocated
                                3,                                  // Too many open files
                               13                                   // Parameter is invalid
                            };

/******************************************************************************************
Text for the file related error messages reported by MMBasic
******************************************************************************************/
const char *FErrorMsg[] = {     "No error",                         // 0
                                "SD card not found",                // 1
                                "SD card is write protected",       // 2
                                "Not enough space",                 // 3
                                "",                                 // 4
                                "",                                 // 5
                                "Cannot find file",                 // 6
                                "Cannot find file or directory",    // 7
                                "Cannot create directory",          // 8
                                "",                                 // 9
                                "",                                 // 10
                                "",                                 // 11
                                "Hardware error",                   // 12
                                "File system error",                // 13
                                "Directory not empty"               // 14
                                    };




//////////////////////////////////////////////////////////////////////////////////////////////////////
//////////////////////////// MMBASIC COMMANDS & FUNCTIONS FOR THE SDCARD /////////////////////////////



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// configure the SD card parameters (chip select, write protect and card detect pins)
// this is called by the OPTION SDCARD command
void ConfigSDCard(char *p) {
    getargs(&p, 5, ",");
    if((argc <1) || argc>5) error("Argument count");

    Option.SDCARD_CS = Option.SD_CD = Option.SD_WP = 0;
    CheckPin(getinteger(argv[0]), OptionErrorCheck);
    Option.SDCARD_CS = getinteger(argv[0]);
    if(argc < 3)return;
    if(*argv[2] != NULL) {
        CheckPin(abs(getinteger(argv[2])), OptionErrorCheck);
        Option.SD_CD = getinteger(argv[2]);
    }
    if(argc < 5)return;
    if(*argv[4] != NULL) {
        CheckPin(abs(getinteger(argv[4])), OptionErrorCheck);
        Option.SD_WP = getinteger(argv[4]);
    }
}
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// setup the SD Card based on the settings saved in flash
void InitFileIO(void) {
    if(!Option.SDCARD_CS) return;
    SetAndReserve(Option.SDCARD_CS, P_OUTPUT, 1, EXT_BOOT_RESERVED);           // config CS as an output
    if(Option.SD_CD) {
        SetAndReserve(abs(Option.SD_CD), P_INPUT, 0, EXT_BOOT_RESERVED);       // config card detect as an input
        PinSetBit(abs(Option.SD_CD), CNPUSET);                                 // set a pullup on it
    }
    if(Option.SD_WP) {
        SetAndReserve(abs(Option.SD_WP), P_INPUT, 0, EXT_BOOT_RESERVED);       // config write protect as an input
        PinSetBit(abs(Option.SD_WP), CNPUSET);                                 // set a pullup on it
    }
    OpenSpiChannel();
}


void fastwrite480(int fnbr){
        char *linebuff;
        int i,j;
        unsigned int nbr;
            linebuff = GetTempMemory(23040); //16 lines
            f_write(FileTable[fnbr].fptr,H480,54, &nbr);
            ReadBuffer(0,271,479,271,linebuff); //480 * 3 = 1440
            ReadBuffer(0,270,13,270,&linebuff[1440]); //14 * 3 + 1440 = 1482
            //1482 + 54 = 1536 = 512*3 = sector boundary
            f_write(FileTable[fnbr].fptr,linebuff,1482, &nbr);
            for(i=VRes-2;i>=15;i-=16){
                ReadBuffer(14,i,479,i,linebuff);
                j=(480-14)*3;
                ReadBuffer(0,i-1,479,i-1,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-2,479,i-2,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-3,479,i-3,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-4,479,i-4,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-5,479,i-5,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-6,479,i-6,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-7,479,i-7,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-8,479,i-8,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-9,479,i-9,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-10,479,i-10,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-11,479,i-11,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-12,479,i-12,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-13,479,i-13,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-14,479,i-14,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-15,479,i-15,&linebuff[j]); j+=1440;
                ReadBuffer(0,i-16,13,i-16,&linebuff[j]);
                f_write(FileTable[fnbr].fptr,linebuff,23040, &nbr);
            }
            ReadBuffer(14,i,479,i,linebuff);
            j=(480-14)*3;
            ReadBuffer(0,i-1,479,i-1,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-2,479,i-2,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-3,479,i-3,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-4,479,i-4,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-5,479,i-5,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-6,479,i-6,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-7,479,i-7,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-8,479,i-8,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-9,479,i-9,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-10,479,i-10,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-11,479,i-11,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-12,479,i-12,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-13,479,i-13,&linebuff[j]); j+=1440;
            ReadBuffer(0,i-14,479,i-14,&linebuff[j]); j+=1440;
            f_write(FileTable[fnbr].fptr,linebuff,21558, &nbr);
}
void fastwrite320(int fnbr){
        char *linebuff;
        int i,j;
        unsigned int nbr;
            linebuff = GetTempMemory(7680); //8 lines
            f_write(FileTable[fnbr].fptr,H320,54, &nbr);
            ReadBuffer(0,239,319,239,linebuff); //320 * 3 = 960
            ReadBuffer(0,238,173,238,&linebuff[960]); //174 * 3 + 960 = 1482
            //1482 + 54 = 1536 = 512*3 = sector boundary
            f_write(FileTable[fnbr].fptr,linebuff,1482, &nbr);
            for(i=VRes-2;i>=7;i-=8){
                ReadBuffer(174,i,319,i,linebuff);
                j=(320-174)*3;
                ReadBuffer(0,i-1,319,i-1,&linebuff[j]); j+=960;
                ReadBuffer(0,i-2,319,i-2,&linebuff[j]); j+=960;
                ReadBuffer(0,i-3,319,i-3,&linebuff[j]); j+=960;
                ReadBuffer(0,i-4,319,i-4,&linebuff[j]); j+=960;
                ReadBuffer(0,i-5,319,i-5,&linebuff[j]); j+=960;
                ReadBuffer(0,i-6,319,i-6,&linebuff[j]); j+=960;
                ReadBuffer(0,i-7,319,i-7,&linebuff[j]); j+=960;
                ReadBuffer(0,i-8,173,i-8,&linebuff[j]); j+=960;
                f_write(FileTable[fnbr].fptr,linebuff,7680, &nbr);
            }
            ReadBuffer(174,i,319,i,linebuff);
            j=(320-174)*3;
            ReadBuffer(0,i-1,319,i-1,&linebuff[j]); j+=960;
            ReadBuffer(0,i-2,319,i-2,&linebuff[j]); j+=960;
            ReadBuffer(0,i-3,319,i-3,&linebuff[j]); j+=960;
            ReadBuffer(0,i-4,319,i-4,&linebuff[j]); j+=960;
            ReadBuffer(0,i-5,319,i-5,&linebuff[j]); j+=960;
            ReadBuffer(0,i-6,319,i-6,&linebuff[j]); j+=960;
            f_write(FileTable[fnbr].fptr,linebuff,6198, &nbr);
}


void cmd_save(void) {
    int fnbr;
    unsigned int nbr;
    char *p, *pp, *linebuff, *header;
    char b[STRINGSIZE];
    int i;
    if(!InitSDCard()) return;
    fnbr = FindFreeFileNbr();
    if((p = checkstring(cmdline, "IMAGE")) !=NULL){
        if((void *)ReadBuffer == (void *)DisplayNotSet) error("SAVE IMAGE not available on this display");
        pp = getCstring(p);
        if(strchr(pp, '.') == NULL) strcat(pp, ".BMP");
        if(!BasicFileOpen(pp, fnbr, FA_WRITE | FA_CREATE_ALWAYS)) return;
        if(HRes == 800)header = (char *)H800;
        if(HRes == 480)header = (char *)H480;
        if(HRes == 320)header = (char *)H320;
        if(HRes == 480){
            fastwrite480(fnbr);
        } else if (HRes == 320){
            fastwrite320(fnbr);
        } else {
          f_write(FileTable[fnbr].fptr, header, 54, &nbr);
            linebuff = GetMemory(HRes * 3);
            for(i = VRes - 1; i >= 0; i--){
                ReadBuffer(0, i, HRes - 1, i, linebuff);
                f_write(FileTable[fnbr].fptr, linebuff, HRes*3, &nbr);
            }
            FreeMemory(linebuff);
        }
    } else {
        p = getCstring(cmdline);                                    // get the file name and change to the directory
        if(strchr(p, '.') == NULL) strcat(p, ".BAS");
        if(!BasicFileOpen(p, fnbr, FA_WRITE | FA_CREATE_ALWAYS)) return;
        p  = ProgMemory;
        while(!(*p == 0 || *p == 0xff)) {                           // this is a safety precaution
            p = llist(b, p);                                        // expand the line
            pp = b;
            while(*pp) FilePutChar(*pp++, fnbr);                    // write the line to the SD card
            FilePutChar('\r', fnbr); FilePutChar('\n', fnbr);       // terminate the line
            if(p[0] == 0 && p[1] == 0) break;                       // end of the listing ?
        }
    }
    FileClose(fnbr);
}


// load a file into program memory
int FileLoadProgram(char *fname) {
    int fnbr;
    char *p, *buf;
    int c;

    if(!InitSDCard()) return false;
    ClearProgram();                                                 // clear any leftovers from the previous program
    fnbr = FindFreeFileNbr();
    p = getCstring(fname);
    if(strchr(p, '.') == NULL) strcat(p, ".BAS");
    if(!BasicFileOpen(p, fnbr, FA_READ)) return false;
    p = buf = GetTempMemory(EDIT_BUFFER_SIZE - 256*5);              // get all the memory while leaving space for the couple of buffers defined and the file handle
    while(!FileEOF(fnbr)) {                                         // while waiting for the end of file
        if((p - buf) >= EDIT_BUFFER_SIZE - 512) error("Not enough memory");
        c = FileGetChar(fnbr) & 0x7f;
        if(isprint(c) || c == '\r' || c == '\n' || c == TAB) {
            if(c == TAB) c = ' ';
            *p++ = c;                                               // get the input into RAM
        }
    }
    *p = 0;                                                         // terminate the string in RAM
    FileClose(fnbr);
    ClearSavedVars();                                               // clear any saved variables
    SaveProgramToFlash(buf, false);
    return true;
}


void cmd_load(void) {
    int autorun = false;
    char *p;

    p = checkstring(cmdline, "IMAGE");
  if(p) {
        LoadImage(p);
        return;
    }

    getargs(&cmdline, 3, ",");
    if(!(argc & 1) || argc == 0) error("Syntax");
    if(argc == 3) {
        if(toupper(*argv[2]) == 'R')
            autorun = true;
        else
            error("Syntax");
    } else if(CurrentLinePtr != NULL)
        error("Invalid in a program");

    if(!FileLoadProgram(argv[0])) return;

    if(autorun) {
        if(*ProgMemory != 0x01) return;                              // no program to run
        ClearRuntime();
        WatchdogSet = false;
        PrepareProgram(true);
        IgnorePIN = false;
        if(Option.ProgFlashSize != PROG_FLASH_SIZE) ExecuteProgram(ProgMemory + Option.ProgFlashSize);       // run anything that might be in the library
        nextstmt = ProgMemory;
    }
}



// search for a volume label, directory or file
// s$ = DIR$(fspec, DIR|FILE|ALL)       will return the first entry
// s$ = DIR$()                          will return the next
// If s$ is empty then no (more) files found
void fun_dir(void) {
    static DIR djd;
    char *p;
    static FILINFO fnod;
    static char pp[STRINGSIZE];
    getargs(&ep, 3, ",");
    if(argc != 0) dirflags = 0;
    if(!(argc == 0 || argc == 3)) error("Syntax");

    if(argc == 3) {
        if(checkstring(argv[2], "DIR"))
            dirflags = AM_DIR;
        else if(checkstring(argv[2], "FILE"))
            dirflags = -1;
        else if(checkstring(argv[2], "ALL"))
            dirflags = 0;
        else
            error("Invalid flag specification");
    }


    if(argc != 0) {
        // this must be the first call eg:  DIR$("*.*", FILE)
        p = getCstring(argv[0]);
        strcpy(pp,p);
        djd.pat = pp;
        if(!InitSDCard()) return;                                   // setup the SD card
        FSerror = f_opendir(&djd, "");
        ErrorCheck(0);
    }
        if(SDCardStat & STA_NOINIT){
           f_closedir(&djd);
            error("SD card not found");
        }
        if(dirflags == AM_DIR){
            for (;;) {
                FSerror = f_readdir(&djd, &fnod);                   // Get a directory item
                if (FSerror != FR_OK || !fnod.fname[0]) break;      // Terminate if any error or end of directory
                if (pattern_matching(pp, fnod.fname, 0, 0) && (fnod.fattrib & AM_DIR) && !(fnod.fattrib & AM_SYS)) break;     // Test for the file name
            }
        }
        else if(dirflags == -1){
            for (;;) {
                FSerror = f_readdir(&djd, &fnod);                   // Get a directory item
                if (FSerror != FR_OK || !fnod.fname[0]) break;      // Terminate if any error or end of directory
                if (pattern_matching(pp, fnod.fname, 0, 0) && !(fnod.fattrib & AM_DIR)&& !(fnod.fattrib & AM_SYS)) break;     // Test for the file name
            }
        }
        else {
            for (;;) {
                FSerror = f_readdir(&djd, &fnod);                   // Get a directory item
                if (FSerror != FR_OK || !fnod.fname[0]) break;      // Terminate if any error or end of directory
                if (pattern_matching(pp, fnod.fname, 0, 0) && !(fnod.fattrib & AM_SYS)) break;        // Test for the file name
            }
        }

    if (FSerror != FR_OK || !fnod.fname[0])f_closedir(&djd);
    sret = GetTempStrMemory();                                      // this will last for the life of the command
    strcpy(sret, fnod.fname);
    CtoM(sret);                                                     // convert to a MMBasic style string
    targ = T_STR;
}


void cmd_mkdir(void) {
    char *p;
    p = getCstring(cmdline);                                        // get the directory name and convert to a standard C string
    if(p[1] == ':') *p = toupper(*p) - 'A' + '0';                   // convert a DOS style disk name to FatFs device number
    if(!InitSDCard()) return;
    FSerror = f_mkdir(p);
    ErrorCheck(0);
}



void cmd_rmdir(void){
    char *p;
    p = getCstring(cmdline);                                        // get the directory name and convert to a standard C string
    if(p[1] == ':') *p = toupper(*p) - 'A' + '0';                   // convert a DOS style disk name to FatFs device number
    if(!InitSDCard()) return;
    FSerror = f_unlink(p);
    ErrorCheck(0);
}



void cmd_chdir(void){
    char *p;
    p = getCstring(cmdline);                                        // get the directory name and convert to a standard C string
    if(p[1] == ':') *p = toupper(*p) - 'A' + '0';                   // convert a DOS style disk name to FatFs device number
    if(!InitSDCard()) return;
    FSerror = f_chdir(p);
    ErrorCheck(0);
}



void fun_cwd(void) {
    sret = CtoM(GetCWD());
    targ = T_STR;
}



void cmd_kill(void){
    char *p;
    p = getCstring(cmdline);                                        // get the file name
    if(p[1] == ':') *p = toupper(*p) - 'A' + '0';                   // convert a DOS style disk name to FatFs device number
    if(!InitSDCard()) return;
    FSerror = f_unlink(p);
    ErrorCheck(0);
}



void cmd_seek(void) {
    int fnbr, idx;
    getargs(&cmdline, 5, ",");
    if(argc != 3) error("Syntax");
    if(*argv[0] == '#') argv[0]++;
    fnbr = getinteger(argv[0]);
    if(fnbr < 1 || fnbr > MAXOPENFILES || FileTable[fnbr].com <= MAXCOMPORTS) error("File number");
    if(FileTable[fnbr].com == 0) error("File number #% is not open", fnbr);
    if(!InitSDCard()) return;
    idx = getinteger(argv[2]) - 1;
    if(idx < 0) idx = 0;
    FSerror = f_lseek(FileTable[fnbr].fptr,idx);
    ErrorCheck(fnbr);
}


void cmd_name(void) {
    char *old, *new, ss[2];
    ss[0] = tokenAS;                                                // this will be used to split up the argument line
    ss[1] = 0;
    {                                                               // start a new block
        getargs(&cmdline, 3, ss);                                   // getargs macro must be the first executable stmt in a block
        if(argc != 3) error("Syntax");
        old = getCstring(argv[0]);                                  // get the old name
        if(old[1] == ':') *old = toupper(*old) - 'A' + '0';         // convert a DOS style disk name to FatFs device number
        new = getCstring(argv[2]);                                  // get the new name
        if(new[1] == ':') *new = toupper(*new) - 'A' + '0';         // convert a DOS style disk name to FatFs device number
        if(!InitSDCard()) return;
        FSerror = f_rename(old, new);
        ErrorCheck(NULL);
    }
}


extern int BMP_bDecode(int x, int y, int fnbr);

void LoadImage(char *p) {
  int fnbr;
  int xOrigin, yOrigin;

  // get the command line arguments
  getargs(&p, 5, ",");                                              // this MUST be the first executable line in the function
    if(argc == 0) error("Argument count");
    if(!InitSDCard()) return;

    p = getCstring(argv[0]);                                        // get the file name

    xOrigin = yOrigin = 0;
  if(argc >= 3) xOrigin = getinteger(argv[2]);                      // get the x origin (optional) argument
  if(argc == 5) yOrigin = getinteger(argv[4]);                      // get the y origin (optional) argument

  // open the file
  if(strchr(p, '.') == NULL) strcat(p, ".BMP");
  fnbr = FindFreeFileNbr();
    if(!BasicFileOpen(p, fnbr, FA_READ)) return;
    BMP_bDecode(xOrigin, yOrigin, fnbr);
    FileClose(fnbr);
}



#define MAXFILES 200
typedef struct ss_flist {
    char fn[_MAX_LFN];
    int fs;
} s_flist;

int strcicmp(char const *a, char const *b)
{
    for (;; a++, b++) {
        int d = tolower(*a) - tolower(*b);
        if (d != 0 || !*a)
            return d;
    }
}

void cmd_files(void) {
  int i, dirs, ListCnt;
  char *p, *q;
  int fcnt;
  char ts[STRINGSIZE] = "";
  s_flist *flist;
    static DIR djd;
    static FILINFO fnod;
  if(CurrentLinePtr) error("Invalid in a program");
//    OptionFileErrorAbort = 0;
    fcnt = 0;
   if(*cmdline)
      p = getCstring(cmdline);
    else
      p = "*";

    if(!InitSDCard()) error((char *)FErrorMsg[1]);                  // setup the SD card
    flist=GetMemory(sizeof(s_flist)*MAXFILES);
     // print the current directory
    q = GetCWD();
    MMPrintString(q); MMPrintString("\r\n");

    // search for the first file/dir
    FSerror = f_findfirst(&djd, &fnod, "", p);
    ErrorCheck(0);
    // add the file to the list, search for the next and keep looping until no more files
    while(FSerror == FR_OK && fnod.fname[0]) {
        if(fcnt >= MAXFILES) {
                error("Too many files to list");
        }
        if(!(fnod.fattrib & (AM_SYS | AM_HID))){
            // add a prefix to each line so that directories will sort ahead of files
            if(fnod.fattrib & AM_DIR)
                ts[0] = 'D';
            else
                ts[0] = 'F';

            // and concatenate the filename found
            strcpy(&ts[1], fnod.fname);

            // sort the file name into place in the array
            for(i = fcnt; i > 0; i--) {
                if( strcicmp((flist[i - 1].fn), (ts)) > 0)
                    flist[i] = flist[i - 1];
                else
                    break;
            }
            strcpy(flist[i].fn, ts);
            flist[i].fs = fnod.fsize;
            fcnt++;
        }
        FSerror = f_findnext(&djd, &fnod);
   }

    // list the files with a pause every screen full
  ListCnt = 2;
  for(i = dirs = 0; i < fcnt; i++) {
      if(flist[i].fn[0] == 'D') {
          dirs++;
            MMPrintString("   <DIR>  ");
      }
      else {
            IntToStrPad(ts, flist[i].fs, ' ', 10, 10); MMPrintString(ts);
            MMPrintString("  ");
        }
        MMPrintString(flist[i].fn + 1);
      MMPrintString("\r\n");
      // check if it is more than a screen full
      if(++ListCnt >= Option.Height && i < fcnt) {
          MMPrintString("PRESS ANY KEY ...");
          MMgetchar();
          MMPrintString("\r                 \r");
          ListCnt = 1;
      }
  }
    // display the summary
    IntToStr(ts, dirs, 10); MMPrintString(ts);
    MMPrintString(" director"); MMPrintString(dirs==1?"y, ":"ies, ");
    IntToStr(ts, fcnt - dirs, 10); MMPrintString(ts);
    MMPrintString(" file"); MMPrintString((fcnt-dirs)==1?"":"s");
  MMPrintString("\r\n");
    FreeMemory(flist);
    f_closedir(&djd);
  longjmp(mark, 1);                                                 // jump back to the input prompt
}





//////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////// ERROR HANDLING ////////////////////////////////////////////


void ErrorThrow(int e) {
    MMerrno = e;
    FSerror = e;
    strcpy(MMErrMsg, (char *)FErrorMsg[e]);
    if(e && OptionFileErrorAbort) error((char *)FErrorMsg[e]);
    return;
}


void ErrorCheck(int fnbr) {                                         // checks for an error, if fnbr is specified frees up the filehandle before sending error
    int e;
    e = (int)FSerror;
    if(fnbr != 0 && e != 0) ForceFileClose(fnbr);
    if(e >= 1 && e <= 19) ErrorThrow(ErrorMap[e]);
    return;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////// GENERAL I/O ////////////////////////////////////////////


void FileOpen(char *fname, char *fmode, char *ffnbr) {
    int fnbr;
    BYTE mode = 0;
    if(str_equal(fmode, "OUTPUT"))
        mode = FA_WRITE | FA_CREATE_ALWAYS;
    else if(str_equal(fmode, "APPEND"))
        mode = FA_WRITE | FA_OPEN_APPEND;
    else if(str_equal(fmode, "INPUT"))
        mode = FA_READ;
    else if(str_equal(fmode, "RANDOM"))
        mode = FA_WRITE | FA_OPEN_APPEND | FA_READ;
    else
        error("File access mode");

    if(*ffnbr == '#') ffnbr++;
    fnbr = getinteger(ffnbr);
    BasicFileOpen(fname, fnbr, mode);
}


// this performs the basic duties of opening a file, all file opens in MMBasic should use this
// it will open the file, set the FileTable[] entry and populate the file descriptor
// it returns with true if successful or false if an error
int BasicFileOpen(char *fname, int fnbr, int mode) {
    if(fnbr < 1 || fnbr > MAXOPENFILES) error("File number");
    if(FileTable[fnbr].com != 0) error("File number already open");
    if(!InitSDCard()) return false;
    // if we are writing check the write protect pin (negative pin number means that low = write protect)
    if((mode & FA_WRITE) && ((Option.SD_WP > 0 && PinRead(Option.SD_WP)) || (Option.SD_WP < 0 && !PinRead(Option.SD_WP))))
        ErrorThrow(4);
    else {
        FileTable[fnbr].fptr = GetMemory(sizeof(FIL));              // allocate the file descriptor
        if(fname[1] == ':') *fname = toupper(*fname) - 'A' + '0';   // convert a DOS style disk name to FatFs device number
        FSerror = f_open(FileTable[fnbr].fptr, fname, mode);        // open it
        ErrorCheck(fnbr);
    }

    if(FSerror) {
        ForceFileClose(fnbr);
        return false;
    } else
        return true;
}


//close the file and free up the file handle
// it will generate an error if needed
void FileClose(int fnbr) {
    ForceFileClose(fnbr);
    ErrorThrow(FSerror);
}


//close the file and free up the file handle
// it will NOT generate an error
void ForceFileClose(int fnbr) {
    if(fnbr && FileTable[fnbr].fptr != NULL){
        FSerror = f_close(FileTable[fnbr].fptr);
        FreeMemory(FileTable[fnbr].fptr);
        FileTable[fnbr].fptr = NULL;
    }
}



char FileGetChar(int fnbr) {
    char ch;
    unsigned int bw;
    if(!InitSDCard()) return 0;
    FSerror = f_read(FileTable[fnbr].fptr, &ch,1, &bw);
    ErrorCheck(fnbr);
    return ch;
}



char FilePutChar(char c, int fnbr) {
    static char t;
    unsigned int bw;
    t = c;
    if(!InitSDCard()) return 0;
    FSerror = f_write(FileTable[fnbr].fptr, &t, 1, &bw);
    ErrorCheck(fnbr);
    return t;
}



int FileEOF(int fnbr) {
    int i;
    if(!InitSDCard()) return 0;
    i = f_eof(FileTable[fnbr].fptr);
    return i;
}



char *GetCWD(void) {
    char *b;
    b = GetTempStrMemory();
    if(!InitSDCard()) return b;
    FSerror = f_getcwd(b, STRINGSIZE);
    ErrorCheck(0);
    b[0] = b[0] - '0' + 'A';
    return b;
}



int InitSDCard(void) {
    int i;
    if(BusSpeed < 30000000) error("CPU speed too low");
    ErrorThrow(0);                                                  // reset mm.errno to zero
    if(!Option.SDCARD_CS) error("SD card not configured");
    if(!MDD_SDSPI_CardDetectState()) { ErrorThrow(1); return false; }  // error if the card is not present
    if(!(SDCardStat & STA_NOINIT)) return true;                     // if the card is present and has been initialised we have nothing to do
    for(i = 0; i < MAXOPENFILES; i++)
        if(FileTable[i].com > MAXCOMPORTS)
            if(FileTable[i].fptr != NULL)
                ForceFileClose(i);
    i = f_mount(&FatFs, "", 1);
    if(i) { ErrorThrow(ErrorMap[i]); return false; }
    return true;
}



// finds the first available free file number.  Throws an error if no free file numbers
int FindFreeFileNbr(void) {
    int i;
    for(i = 1; i <= MAXOPENFILES; i++)
        if(FileTable[i].com == 0) return i;
    error("Too many files open");
    return 0;
}


// check the SD card to see if it has been removed.  Also check WAV playback
// this is called from cmd_pause(), the main ExecuteProgram() loop and the console's MMgetchar()
void CheckSDCard(void) {
    static int diskcheckrate = 0;
    if(CurrentlyPlaying == P_WAV)
        checkWAVinput();
    else {
        if((diskcheckrate++ % 4096) == 0) {
            if(!(SDCardStat & STA_NOINIT)){ //the card is supposed to be initialised - lets check
                char buff[4];
                if (disk_ioctl(0, MMC_GET_OCR, buff) != RES_OK){
                    BYTE s;
                    s = SDCardStat;
                    s |= (STA_NODISK | STA_NOINIT);
                    SDCardStat = s;
                }
            }
        }
    }
}

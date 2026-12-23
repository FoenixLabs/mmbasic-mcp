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



/**********************************************************************************
 the C language function associated with commands, functions or operators should be
 declared here
**********************************************************************************/
#if !defined(INCLUDE_COMMAND_TABLE) && !defined(INCLUDE_TOKEN_TABLE)
    void cmd_chdir(void);
    void cmd_close(void);
    void cmd_copy(void);
    void cmd_files(void);
    void cmd_kill(void);
    void cmd_load(void);
    void cmd_mkdir(void);
    void cmd_name(void);
    void cmd_open(void);
    void cmd_rmdir(void);
    void cmd_seek(void);
    void cmd_save(void);
    void fun_inputstr(void);
    void fun_cwd(void);
    void fun_eof(void);
    void fun_loc(void);
    void fun_lof(void);

#endif




/**********************************************************************************
 All command tokens tokens (eg, PRINT, FOR, etc) should be inserted in this table
**********************************************************************************/
#ifdef INCLUDE_COMMAND_TABLE

    { "Chdir",        T_CMD,              0, cmd_chdir    },
    { "Close",        T_CMD,              0, cmd_close    },
    { "Copy",         T_CMD,              0, cmd_copy     },
    { "Files",        T_CMD,              0, cmd_files    },
    { "Kill",         T_CMD,              0, cmd_kill     },
    { "Load",         T_CMD,              0, cmd_load     },
    { "Mkdir",        T_CMD,              0, cmd_mkdir    },
    { "Name",         T_CMD,              0, cmd_name     },
    { "Open",         T_CMD,              0, cmd_open     },
    { "Rmdir",        T_CMD,              0, cmd_rmdir    },
    { "Seek",         T_CMD,              0, cmd_seek     },
    { "Save",         T_CMD,              0, cmd_save     },

#endif


/**********************************************************************************
 All other tokens (keywords, functions, operators) should be inserted in this table
**********************************************************************************/
#ifdef INCLUDE_TOKEN_TABLE

    { "Input$(",  T_FUN | T_STR,      0, fun_inputstr },
    { "Eof(",     T_FUN | T_INT,      0, fun_eof      },
    { "Loc(",     T_FUN | T_INT,      0, fun_loc      },
    { "Lof(",     T_FUN | T_INT,      0, fun_lof      },
    { "Cwd$",     T_FNA | T_STR,      0, fun_cwd      },

#endif


#if !defined(INCLUDE_COMMAND_TABLE) && !defined(INCLUDE_TOKEN_TABLE)
    // General definitions used by other modules

    #ifndef FILE_IO_HEADER
    #define FILE_IO_HEADER

    // File related I/O
    extern char MMfputc(char c, int fnbr);
    extern int MMfgetc(int filenbr);
    extern void MMfopen(char *fname, char *mode, int fnbr);
    extern int MMfeof(int filenbr);
    extern void MMfclose(int fnbr);
    extern int FindFreeFileNbr(void);
    extern void CloseAllFiles(void);
    extern void MMgetline(int filenbr, char *p);
    extern int FileLoadProgram(char *fname);

    extern int OptionFileErrorAbort;
    extern char CurrentFile[STRINGSIZE];

#endif
#endif

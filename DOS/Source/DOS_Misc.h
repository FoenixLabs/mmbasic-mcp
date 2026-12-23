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

    void cmd_exitmmb(void);
    void cmd_system(void);
    void cmd_cls(void);
    void cmd_pause(void);
    void cmd_timer(void);
    void cmd_option(void);
    void cmd_wedit(void);
    void cmd_cursor(void);
    void cmd_colour(void);
    void cmd_settitle(void);

    void fun_date(void);
    void fun_time(void);
    void fun_timer(void);
    void fun_type(void);
    void fun_cmdline(void);
    void fun_hres(void);
    void fun_vres(void);

#endif




/**********************************************************************************
 All command tokens tokens (eg, PRINT, FOR, etc) should be inserted in this table
**********************************************************************************/
#if defined(INCLUDE_COMMAND_TABLE)

    { "Quit",       T_CMD,                0, cmd_exitmmb  },
    { "System",     T_CMD,                0, cmd_system   },
    { "Option",     T_CMD,                0, cmd_option   },
    { "Cls",        T_CMD,                0, cmd_cls      },
    { "Pause",      T_CMD,                0, cmd_pause    },
    { "Timer",      T_CMD | T_FUN,        0, cmd_timer    },
    { "WEdit",      T_CMD,                0, cmd_wedit    },
    { "Cursor",     T_CMD,                0, cmd_cursor   },
    { "Colour",     T_CMD,                0, cmd_colour   },
    { "Color",      T_CMD,                0, cmd_colour   },
    { "SetTitle",   T_CMD,                0, cmd_settitle },

#endif


/**********************************************************************************
 All other tokens (keywords, functions, operators) should be inserted in this table
**********************************************************************************/
#ifdef INCLUDE_TOKEN_TABLE

    { "As",           T_NA,               0, op_invalid   },
    { "Date$",        T_FNA | T_STR,      0, fun_date     },
    { "Time$",        T_FNA | T_STR,      0, fun_time     },
    { "Timer",        T_FNA | T_INT,      0, fun_timer    },
    { "MM.HRes",      T_FNA | T_INT,      0, fun_hres     },
    { "MM.VRes",      T_FNA | T_INT,      0, fun_vres     },
    { "MM.Device$",   T_FNA | T_STR,      0, fun_type     },
    { "MM.CmdLine$",  T_FNA | T_STR,      0, fun_cmdline  },

#endif


#if !defined(INCLUDE_COMMAND_TABLE) && !defined(INCLUDE_TOKEN_TABLE)
    // General definitions used by other modules

    #ifndef DOS_MISC_HEADER
    #define DOS_MISC_HEADER

    struct option_s {
        char Tab;
        char Listcase;
        int  Height;
        int  Width;
        int  ProgFlashSize;
        int  Autorun;
    };

    extern struct option_s Option;


#endif
#endif

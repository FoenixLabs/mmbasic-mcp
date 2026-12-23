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


#include <time.h>
#include <stdio.h>
#include <windows.h>
#include <wincon.h>
#include <process.h>
#include <tchar.h>
#include <conio.h>
#include <strsafe.h>

#include "..\..\Version.h"

extern FILE *MMFilePtr[MAXOPENFILES];
extern HANDLE *MMComPtr[MAXOPENFILES];
int cback = -1;

// Retrieve, format, and print out a message from the last error.
void system_error(char *msg) {
    char *ptr = NULL;
    FormatMessage(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM,
        0,
        GetLastError(),
        0,
        (char *)&ptr,
        1024,
        NULL);

    error(msg, ptr);
    LocalFree(ptr);
}


void SerialOpen(char *arg1, char *arg2) {
    HANDLE fd;
    BOOL fSuccess;
    COMMTIMEOUTS timeouts;
    DCB port;
    char ComPort[20] = "\\\\.\\";                                 // "
    char b;
    int i, fnbr, read = 0;
    if(*arg2 == '#') arg2++;
    fnbr = getint(arg2, 1, 10);
    fnbr--;
    if(MMFilePtr[fnbr] != NULL || MMComPtr[fnbr] != NULL) error("File number is already open");
  i = strlen(ComPort);
  while(*arg1 != ' ' && *arg1 != ':' && *arg1) {
      ComPort[i] = toupper(*arg1);
      i++ ; arg1++;
  }
  ComPort[i] = 0;
  if(*arg1 == ':') arg1++;
  skipspace(arg1);

    //  Open a handle to the specified com port.
    MMComPtr[fnbr] = CreateFile(ComPort, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL );
    if (MMComPtr[fnbr] == INVALID_HANDLE_VALUE) {
      MMComPtr[fnbr] = NULL;
      system_error("Cannot open port: $");
    }

  if(*arg1) {
        // get the current DCB, and adjust.
        memset(&port, 0, sizeof(port));
        port.DCBlength = sizeof(port);
        if ( !GetCommState(MMComPtr[fnbr], &port))
            system_error("Cannot configure port: $");
        if (!BuildCommDCB(arg1, &port))
            system_error("Cannot configure port: $");
        if (!SetCommState(MMComPtr[fnbr], &port))
            system_error("Cannot configure port: $");
  }

    // set short timeouts on the comm port.
    timeouts.ReadIntervalTimeout = 1;
    timeouts.ReadTotalTimeoutMultiplier = 1;
    timeouts.ReadTotalTimeoutConstant = 1;
    timeouts.WriteTotalTimeoutMultiplier = 1;
    timeouts.WriteTotalTimeoutConstant = 1;
    if (!SetCommTimeouts(MMComPtr[fnbr], &timeouts))
        system_error("Cannot configure port: $");
}


void SerialClose(HANDLE fd) {
  CloseHandle(fd);
}


int SerialEOF(HANDLE fd) {
    unsigned long int read;
    unsigned char c;
    if(cback != -1) return false;
    if(!ReadFile(fd, &c, 1, &read, NULL))
      system_error("Reading port: $");
    if(read == 0) return true;
    cback = c;
    return false;
}



int Serialgetc(HANDLE fd) {
  int c;
  while(SerialEOF(fd)) CheckAbort();
  c = cback;
  cback = -1;
  return c;
}


int Serialputc(int c, HANDLE fd) {
  unsigned long int written;
  if(!WriteFile(fd, &c, 1, &written, NULL))
      system_error("Writing to port: $");
    return c;
 }


int SerialRxQueueSize(HANDLE fd) {
    unsigned long int t;
    COMSTAT stat;
    if(!ClearCommError(fd, &t, &stat))
        system_error("Accessing port: $");
    targ = T_INT;
    return stat.cbInQue;
}

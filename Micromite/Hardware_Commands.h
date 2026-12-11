/***********************************************************************************************************************
MMBasic

Hardware_Commands.h

Declares the commands/tokens to be included in MMBasic's command and token tables.

Copyright 2011 - 2021 Geoff Graham.  All Rights Reserved.

This file and modified versions of this file are supplied to specific individuals or organisations under the following
provisions:

- This file, or any files that comprise the MMBasic source (modified or not), may not be distributed or copied to any other
  person or organisation without written permission.

- Object files (.o and .hex files) generated using this file (modified or not) may not be distributed or copied to any other
  person or organisation without written permission.

- This file is provided in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

************************************************************************************************************************/



#if defined(MX470)
    #include "MX470/XModem.h"
    #include "MX470/FileIO.h"
    #include "MX470/audio.h"
    #include "MX470/GUI.h"
    #include "MX470/MiscMX470.h"
#endif

#if defined(MX170)
    #include "MX170/XModem.h"
#endif

#include "General/Memory.h"
#include "General/External.h"
#include "General/MM_Misc.h"
#include "General/MM_Custom.h"
#include "General/Onewire.h"
#include "General/I2C.h"
#include "General/SerialFileIO.h"
#include "General/PWM.h"
#include "General/SPI.h"
#include "General/Editor.h"
#include "General/Touch.h"
#include "General/Draw.h"
#include "General/Flash.h"




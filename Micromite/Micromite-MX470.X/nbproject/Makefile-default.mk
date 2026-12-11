#
# Generated Makefile - do not edit!
#
# Edit the Makefile in the project folder instead (../Makefile). Each target
# has a -pre and a -post target defined where you can add customized code.
#
# This makefile implements configuration specific macros and targets.


# Include project Makefile
ifeq "${IGNORE_LOCAL}" "TRUE"
# do not include local makefile. User is passing all local related variables already
else
include Makefile
# Include makefile containing local settings
ifeq "$(wildcard nbproject/Makefile-local-default.mk)" "nbproject/Makefile-local-default.mk"
include nbproject/Makefile-local-default.mk
endif
endif

# Environment
MKDIR=gnumkdir -p
RM=rm -f 
MV=mv 
CP=cp 

# Macros
CND_CONF=default
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
IMAGE_TYPE=debug
OUTPUT_SUFFIX=elf
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
else
IMAGE_TYPE=production
OUTPUT_SUFFIX=hex
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
endif

ifeq ($(COMPARE_BUILD), true)
COMPARISON_BUILD=
else
COMPARISON_BUILD=
endif

ifdef SUB_IMAGE_ADDRESS

else
SUB_IMAGE_ADDRESS_COMMAND=
endif

# Object Directory
OBJECTDIR=build/${CND_CONF}/${IMAGE_TYPE}

# Distribution Directory
DISTDIR=dist/${CND_CONF}/${IMAGE_TYPE}

# Source Files Quoted if spaced
SOURCEFILES_QUOTED_IF_SPACED=../General/Editor.c ../General/External.c ../General/Flash.c ../General/Memory.c ../General/MM_Custom.c ../General/MM_Misc.c ../General/Onewire.c ../General/PWM.c ../General/SerialFileIO.c ../General/SPI.c ../General/Timers.c ../General/I2C.c ../General/Touch.c ../General/Draw.c ../General/SPI-LCD.c ../General/CFunctions.c ../ImageDecoders/BmpDecoder.c ../../MMBasic/Commands.c ../../MMBasic/Functions.c ../../MMBasic/MMBasic.c ../../MMBasic/Operators.c ../MX470/Console.c ../MX470/MiscMX470.c ../MX470/Serial.c ../MX470/SSD1963.c ../MX470/GUI.c ../MX470/Audio.c ../MX470/Keyboard.c ../MX470/XModem.c ../MX470/FileIO.c ../SDCard/ccsbcs.c ../SDCard/ff.c ../SDCard/mmc_pic32.c ../USB/usb_descriptors.c ../USB/src/usb.c ../USB/src/usb_cdc.c ../Main.c

# Object Files Quoted if spaced
OBJECTFILES_QUOTED_IF_SPACED=${OBJECTDIR}/_ext/96001159/Editor.o ${OBJECTDIR}/_ext/96001159/External.o ${OBJECTDIR}/_ext/96001159/Flash.o ${OBJECTDIR}/_ext/96001159/Memory.o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ${OBJECTDIR}/_ext/96001159/Onewire.o ${OBJECTDIR}/_ext/96001159/PWM.o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ${OBJECTDIR}/_ext/96001159/SPI.o ${OBJECTDIR}/_ext/96001159/Timers.o ${OBJECTDIR}/_ext/96001159/I2C.o ${OBJECTDIR}/_ext/96001159/Touch.o ${OBJECTDIR}/_ext/96001159/Draw.o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ${OBJECTDIR}/_ext/96001159/CFunctions.o ${OBJECTDIR}/_ext/932214533/BmpDecoder.o ${OBJECTDIR}/_ext/1614932786/Commands.o ${OBJECTDIR}/_ext/1614932786/Functions.o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ${OBJECTDIR}/_ext/1614932786/Operators.o ${OBJECTDIR}/_ext/2140252301/Console.o ${OBJECTDIR}/_ext/2140252301/MiscMX470.o ${OBJECTDIR}/_ext/2140252301/Serial.o ${OBJECTDIR}/_ext/2140252301/SSD1963.o ${OBJECTDIR}/_ext/2140252301/GUI.o ${OBJECTDIR}/_ext/2140252301/Audio.o ${OBJECTDIR}/_ext/2140252301/Keyboard.o ${OBJECTDIR}/_ext/2140252301/XModem.o ${OBJECTDIR}/_ext/2140252301/FileIO.o ${OBJECTDIR}/_ext/1769518032/ccsbcs.o ${OBJECTDIR}/_ext/1769518032/ff.o ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o ${OBJECTDIR}/_ext/1113418390/usb.o ${OBJECTDIR}/_ext/1113418390/usb_cdc.o ${OBJECTDIR}/_ext/1472/Main.o
POSSIBLE_DEPFILES=${OBJECTDIR}/_ext/96001159/Editor.o.d ${OBJECTDIR}/_ext/96001159/External.o.d ${OBJECTDIR}/_ext/96001159/Flash.o.d ${OBJECTDIR}/_ext/96001159/Memory.o.d ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d ${OBJECTDIR}/_ext/96001159/Onewire.o.d ${OBJECTDIR}/_ext/96001159/PWM.o.d ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d ${OBJECTDIR}/_ext/96001159/SPI.o.d ${OBJECTDIR}/_ext/96001159/Timers.o.d ${OBJECTDIR}/_ext/96001159/I2C.o.d ${OBJECTDIR}/_ext/96001159/Touch.o.d ${OBJECTDIR}/_ext/96001159/Draw.o.d ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d ${OBJECTDIR}/_ext/96001159/CFunctions.o.d ${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d ${OBJECTDIR}/_ext/1614932786/Commands.o.d ${OBJECTDIR}/_ext/1614932786/Functions.o.d ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d ${OBJECTDIR}/_ext/1614932786/Operators.o.d ${OBJECTDIR}/_ext/2140252301/Console.o.d ${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d ${OBJECTDIR}/_ext/2140252301/Serial.o.d ${OBJECTDIR}/_ext/2140252301/SSD1963.o.d ${OBJECTDIR}/_ext/2140252301/GUI.o.d ${OBJECTDIR}/_ext/2140252301/Audio.o.d ${OBJECTDIR}/_ext/2140252301/Keyboard.o.d ${OBJECTDIR}/_ext/2140252301/XModem.o.d ${OBJECTDIR}/_ext/2140252301/FileIO.o.d ${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d ${OBJECTDIR}/_ext/1769518032/ff.o.d ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d ${OBJECTDIR}/_ext/1113418390/usb.o.d ${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d ${OBJECTDIR}/_ext/1472/Main.o.d

# Object Files
OBJECTFILES=${OBJECTDIR}/_ext/96001159/Editor.o ${OBJECTDIR}/_ext/96001159/External.o ${OBJECTDIR}/_ext/96001159/Flash.o ${OBJECTDIR}/_ext/96001159/Memory.o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ${OBJECTDIR}/_ext/96001159/Onewire.o ${OBJECTDIR}/_ext/96001159/PWM.o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ${OBJECTDIR}/_ext/96001159/SPI.o ${OBJECTDIR}/_ext/96001159/Timers.o ${OBJECTDIR}/_ext/96001159/I2C.o ${OBJECTDIR}/_ext/96001159/Touch.o ${OBJECTDIR}/_ext/96001159/Draw.o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ${OBJECTDIR}/_ext/96001159/CFunctions.o ${OBJECTDIR}/_ext/932214533/BmpDecoder.o ${OBJECTDIR}/_ext/1614932786/Commands.o ${OBJECTDIR}/_ext/1614932786/Functions.o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ${OBJECTDIR}/_ext/1614932786/Operators.o ${OBJECTDIR}/_ext/2140252301/Console.o ${OBJECTDIR}/_ext/2140252301/MiscMX470.o ${OBJECTDIR}/_ext/2140252301/Serial.o ${OBJECTDIR}/_ext/2140252301/SSD1963.o ${OBJECTDIR}/_ext/2140252301/GUI.o ${OBJECTDIR}/_ext/2140252301/Audio.o ${OBJECTDIR}/_ext/2140252301/Keyboard.o ${OBJECTDIR}/_ext/2140252301/XModem.o ${OBJECTDIR}/_ext/2140252301/FileIO.o ${OBJECTDIR}/_ext/1769518032/ccsbcs.o ${OBJECTDIR}/_ext/1769518032/ff.o ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o ${OBJECTDIR}/_ext/1113418390/usb.o ${OBJECTDIR}/_ext/1113418390/usb_cdc.o ${OBJECTDIR}/_ext/1472/Main.o

# Source Files
SOURCEFILES=../General/Editor.c ../General/External.c ../General/Flash.c ../General/Memory.c ../General/MM_Custom.c ../General/MM_Misc.c ../General/Onewire.c ../General/PWM.c ../General/SerialFileIO.c ../General/SPI.c ../General/Timers.c ../General/I2C.c ../General/Touch.c ../General/Draw.c ../General/SPI-LCD.c ../General/CFunctions.c ../ImageDecoders/BmpDecoder.c ../../MMBasic/Commands.c ../../MMBasic/Functions.c ../../MMBasic/MMBasic.c ../../MMBasic/Operators.c ../MX470/Console.c ../MX470/MiscMX470.c ../MX470/Serial.c ../MX470/SSD1963.c ../MX470/GUI.c ../MX470/Audio.c ../MX470/Keyboard.c ../MX470/XModem.c ../MX470/FileIO.c ../SDCard/ccsbcs.c ../SDCard/ff.c ../SDCard/mmc_pic32.c ../USB/usb_descriptors.c ../USB/src/usb.c ../USB/src/usb_cdc.c ../Main.c



CFLAGS=
ASFLAGS=
LDLIBSOPTIONS=

############# Tool locations ##########################################
# If you copy a project from one host to another, the path where the  #
# compiler is installed may be different.                             #
# If you open this project with MPLAB X in the new host, this         #
# makefile will be regenerated and the paths will be corrected.       #
#######################################################################
# fixDeps replaces a bunch of sed/cat/printf statements that slow down the build
FIXDEPS=fixDeps

.build-conf:  ${BUILD_SUBPROJECTS}
ifneq ($(INFORMATION_MESSAGE), )
	@echo $(INFORMATION_MESSAGE)
endif
	${MAKE}  -f nbproject/Makefile-default.mk dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}

MP_PROCESSOR_OPTION=32MX470F512L
MP_LINKER_FILE_OPTION=
# ------------------------------------------------------------------------------------
# Rules for buildStep: assemble
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: assembleWithPreprocess
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: compile
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
${OBJECTDIR}/_ext/96001159/Editor.o: ../General/Editor.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Editor.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Editor.o.d" -o ${OBJECTDIR}/_ext/96001159/Editor.o ../General/Editor.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/External.o: ../General/External.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/External.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/External.o.d" -o ${OBJECTDIR}/_ext/96001159/External.o ../General/External.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Flash.o: ../General/Flash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Flash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Flash.o.d" -o ${OBJECTDIR}/_ext/96001159/Flash.o ../General/Flash.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Memory.o: ../General/Memory.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Memory.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Memory.o.d" -o ${OBJECTDIR}/_ext/96001159/Memory.o ../General/Memory.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Custom.o: ../General/MM_Custom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ../General/MM_Custom.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Misc.o: ../General/MM_Misc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ../General/MM_Misc.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Onewire.o: ../General/Onewire.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Onewire.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Onewire.o.d" -o ${OBJECTDIR}/_ext/96001159/Onewire.o ../General/Onewire.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/PWM.o: ../General/PWM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/PWM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/PWM.o.d" -o ${OBJECTDIR}/_ext/96001159/PWM.o ../General/PWM.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SerialFileIO.o: ../General/SerialFileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" -o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ../General/SerialFileIO.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SPI.o: ../General/SPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI.o ../General/SPI.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Timers.o: ../General/Timers.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Timers.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Timers.o.d" -o ${OBJECTDIR}/_ext/96001159/Timers.o ../General/Timers.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/I2C.o: ../General/I2C.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/I2C.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/I2C.o.d" -o ${OBJECTDIR}/_ext/96001159/I2C.o ../General/I2C.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Touch.o: ../General/Touch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Touch.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Touch.o.d" -o ${OBJECTDIR}/_ext/96001159/Touch.o ../General/Touch.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Draw.o: ../General/Draw.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Draw.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Draw.o.d" -o ${OBJECTDIR}/_ext/96001159/Draw.o ../General/Draw.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SPI-LCD.o: ../General/SPI-LCD.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ../General/SPI-LCD.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/CFunctions.o: ../General/CFunctions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" -o ${OBJECTDIR}/_ext/96001159/CFunctions.o ../General/CFunctions.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/932214533/BmpDecoder.o: ../ImageDecoders/BmpDecoder.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/932214533" 
	@${RM} ${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d 
	@${RM} ${OBJECTDIR}/_ext/932214533/BmpDecoder.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d" -o ${OBJECTDIR}/_ext/932214533/BmpDecoder.o ../ImageDecoders/BmpDecoder.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Commands.o: ../../MMBasic/Commands.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Commands.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Commands.o.d" -o ${OBJECTDIR}/_ext/1614932786/Commands.o ../../MMBasic/Commands.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Functions.o: ../../MMBasic/Functions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Functions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Functions.o.d" -o ${OBJECTDIR}/_ext/1614932786/Functions.o ../../MMBasic/Functions.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/MMBasic.o: ../../MMBasic/MMBasic.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" -o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ../../MMBasic/MMBasic.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Operators.o: ../../MMBasic/Operators.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Operators.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Operators.o.d" -o ${OBJECTDIR}/_ext/1614932786/Operators.o ../../MMBasic/Operators.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Console.o: ../MX470/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Console.o.d" -o ${OBJECTDIR}/_ext/2140252301/Console.o ../MX470/Console.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/MiscMX470.o: ../MX470/MiscMX470.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/MiscMX470.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d" -o ${OBJECTDIR}/_ext/2140252301/MiscMX470.o ../MX470/MiscMX470.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Serial.o: ../MX470/Serial.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Serial.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Serial.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Serial.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Serial.o.d" -o ${OBJECTDIR}/_ext/2140252301/Serial.o ../MX470/Serial.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/SSD1963.o: ../MX470/SSD1963.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/SSD1963.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/SSD1963.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/SSD1963.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/SSD1963.o.d" -o ${OBJECTDIR}/_ext/2140252301/SSD1963.o ../MX470/SSD1963.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/GUI.o: ../MX470/GUI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/GUI.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/GUI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/GUI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/GUI.o.d" -o ${OBJECTDIR}/_ext/2140252301/GUI.o ../MX470/GUI.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Audio.o: ../MX470/Audio.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Audio.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Audio.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Audio.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Audio.o.d" -o ${OBJECTDIR}/_ext/2140252301/Audio.o ../MX470/Audio.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Keyboard.o: ../MX470/Keyboard.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Keyboard.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Keyboard.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Keyboard.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Keyboard.o.d" -o ${OBJECTDIR}/_ext/2140252301/Keyboard.o ../MX470/Keyboard.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/XModem.o: ../MX470/XModem.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/XModem.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/XModem.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/XModem.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/XModem.o.d" -o ${OBJECTDIR}/_ext/2140252301/XModem.o ../MX470/XModem.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/FileIO.o: ../MX470/FileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/FileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/FileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/FileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/FileIO.o.d" -o ${OBJECTDIR}/_ext/2140252301/FileIO.o ../MX470/FileIO.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/ccsbcs.o: ../SDCard/ccsbcs.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ccsbcs.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d" -o ${OBJECTDIR}/_ext/1769518032/ccsbcs.o ../SDCard/ccsbcs.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/ff.o: ../SDCard/ff.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ff.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ff.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/ff.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/ff.o.d" -o ${OBJECTDIR}/_ext/1769518032/ff.o ../SDCard/ff.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/mmc_pic32.o: ../SDCard/mmc_pic32.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d" -o ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o ../SDCard/mmc_pic32.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1360907413/usb_descriptors.o: ../USB/usb_descriptors.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1360907413" 
	@${RM} ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d 
	@${RM} ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d" -o ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o ../USB/usb_descriptors.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1113418390/usb.o: ../USB/src/usb.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1113418390" 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb.o.d 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1113418390/usb.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1113418390/usb.o.d" -o ${OBJECTDIR}/_ext/1113418390/usb.o ../USB/src/usb.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1113418390/usb_cdc.o: ../USB/src/usb_cdc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1113418390" 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb_cdc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d" -o ${OBJECTDIR}/_ext/1113418390/usb_cdc.o ../USB/src/usb_cdc.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1472/Main.o: ../Main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/Main.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1472/Main.o.d" -o ${OBJECTDIR}/_ext/1472/Main.o ../Main.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
else
${OBJECTDIR}/_ext/96001159/Editor.o: ../General/Editor.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Editor.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Editor.o.d" -o ${OBJECTDIR}/_ext/96001159/Editor.o ../General/Editor.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/External.o: ../General/External.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/External.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/External.o.d" -o ${OBJECTDIR}/_ext/96001159/External.o ../General/External.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Flash.o: ../General/Flash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Flash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Flash.o.d" -o ${OBJECTDIR}/_ext/96001159/Flash.o ../General/Flash.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Memory.o: ../General/Memory.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Memory.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Memory.o.d" -o ${OBJECTDIR}/_ext/96001159/Memory.o ../General/Memory.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Custom.o: ../General/MM_Custom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ../General/MM_Custom.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Misc.o: ../General/MM_Misc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ../General/MM_Misc.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Onewire.o: ../General/Onewire.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Onewire.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Onewire.o.d" -o ${OBJECTDIR}/_ext/96001159/Onewire.o ../General/Onewire.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/PWM.o: ../General/PWM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/PWM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/PWM.o.d" -o ${OBJECTDIR}/_ext/96001159/PWM.o ../General/PWM.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SerialFileIO.o: ../General/SerialFileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" -o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ../General/SerialFileIO.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SPI.o: ../General/SPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI.o ../General/SPI.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Timers.o: ../General/Timers.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Timers.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Timers.o.d" -o ${OBJECTDIR}/_ext/96001159/Timers.o ../General/Timers.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/I2C.o: ../General/I2C.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/I2C.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/I2C.o.d" -o ${OBJECTDIR}/_ext/96001159/I2C.o ../General/I2C.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Touch.o: ../General/Touch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Touch.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Touch.o.d" -o ${OBJECTDIR}/_ext/96001159/Touch.o ../General/Touch.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Draw.o: ../General/Draw.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Draw.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Draw.o.d" -o ${OBJECTDIR}/_ext/96001159/Draw.o ../General/Draw.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/SPI-LCD.o: ../General/SPI-LCD.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ../General/SPI-LCD.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/CFunctions.o: ../General/CFunctions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" -o ${OBJECTDIR}/_ext/96001159/CFunctions.o ../General/CFunctions.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/932214533/BmpDecoder.o: ../ImageDecoders/BmpDecoder.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/932214533" 
	@${RM} ${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d 
	@${RM} ${OBJECTDIR}/_ext/932214533/BmpDecoder.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/932214533/BmpDecoder.o.d" -o ${OBJECTDIR}/_ext/932214533/BmpDecoder.o ../ImageDecoders/BmpDecoder.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Commands.o: ../../MMBasic/Commands.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Commands.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Commands.o.d" -o ${OBJECTDIR}/_ext/1614932786/Commands.o ../../MMBasic/Commands.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Functions.o: ../../MMBasic/Functions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Functions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Functions.o.d" -o ${OBJECTDIR}/_ext/1614932786/Functions.o ../../MMBasic/Functions.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/MMBasic.o: ../../MMBasic/MMBasic.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" -o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ../../MMBasic/MMBasic.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Operators.o: ../../MMBasic/Operators.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Operators.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1614932786/Operators.o.d" -o ${OBJECTDIR}/_ext/1614932786/Operators.o ../../MMBasic/Operators.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Console.o: ../MX470/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Console.o.d" -o ${OBJECTDIR}/_ext/2140252301/Console.o ../MX470/Console.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/MiscMX470.o: ../MX470/MiscMX470.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/MiscMX470.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/MiscMX470.o.d" -o ${OBJECTDIR}/_ext/2140252301/MiscMX470.o ../MX470/MiscMX470.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Serial.o: ../MX470/Serial.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Serial.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Serial.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Serial.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Serial.o.d" -o ${OBJECTDIR}/_ext/2140252301/Serial.o ../MX470/Serial.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/SSD1963.o: ../MX470/SSD1963.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/SSD1963.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/SSD1963.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/SSD1963.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/SSD1963.o.d" -o ${OBJECTDIR}/_ext/2140252301/SSD1963.o ../MX470/SSD1963.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/GUI.o: ../MX470/GUI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/GUI.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/GUI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/GUI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/GUI.o.d" -o ${OBJECTDIR}/_ext/2140252301/GUI.o ../MX470/GUI.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Audio.o: ../MX470/Audio.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Audio.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Audio.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Audio.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Audio.o.d" -o ${OBJECTDIR}/_ext/2140252301/Audio.o ../MX470/Audio.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/Keyboard.o: ../MX470/Keyboard.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Keyboard.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/Keyboard.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/Keyboard.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/Keyboard.o.d" -o ${OBJECTDIR}/_ext/2140252301/Keyboard.o ../MX470/Keyboard.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/XModem.o: ../MX470/XModem.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/XModem.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/XModem.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/XModem.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/XModem.o.d" -o ${OBJECTDIR}/_ext/2140252301/XModem.o ../MX470/XModem.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140252301/FileIO.o: ../MX470/FileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140252301" 
	@${RM} ${OBJECTDIR}/_ext/2140252301/FileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140252301/FileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140252301/FileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/2140252301/FileIO.o.d" -o ${OBJECTDIR}/_ext/2140252301/FileIO.o ../MX470/FileIO.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/ccsbcs.o: ../SDCard/ccsbcs.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ccsbcs.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/ccsbcs.o.d" -o ${OBJECTDIR}/_ext/1769518032/ccsbcs.o ../SDCard/ccsbcs.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/ff.o: ../SDCard/ff.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ff.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/ff.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/ff.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/ff.o.d" -o ${OBJECTDIR}/_ext/1769518032/ff.o ../SDCard/ff.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1769518032/mmc_pic32.o: ../SDCard/mmc_pic32.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1769518032" 
	@${RM} ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d 
	@${RM} ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1769518032/mmc_pic32.o.d" -o ${OBJECTDIR}/_ext/1769518032/mmc_pic32.o ../SDCard/mmc_pic32.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1360907413/usb_descriptors.o: ../USB/usb_descriptors.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1360907413" 
	@${RM} ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d 
	@${RM} ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1360907413/usb_descriptors.o.d" -o ${OBJECTDIR}/_ext/1360907413/usb_descriptors.o ../USB/usb_descriptors.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1113418390/usb.o: ../USB/src/usb.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1113418390" 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb.o.d 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1113418390/usb.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1113418390/usb.o.d" -o ${OBJECTDIR}/_ext/1113418390/usb.o ../USB/src/usb.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1113418390/usb_cdc.o: ../USB/src/usb_cdc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1113418390" 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d 
	@${RM} ${OBJECTDIR}/_ext/1113418390/usb_cdc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1113418390/usb_cdc.o.d" -o ${OBJECTDIR}/_ext/1113418390/usb_cdc.o ../USB/src/usb_cdc.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1472/Main.o: ../Main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/Main.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/1472/Main.o.d" -o ${OBJECTDIR}/_ext/1472/Main.o ../Main.c    -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: compileCPP
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: link
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk    
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE) -g -mdebugger -D__MPLAB_DEBUGGER_ICD4=1 -mprocessor=$(MP_PROCESSOR_OPTION)  -o dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}          -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)   -mreserve=data@0x0:0x1FC -mreserve=boot@0x1FC02000:0x1FC02FEF -mreserve=boot@0x1FC02000:0x1FC0275F  -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=__MPLAB_DEBUG=1,--defsym=__DEBUG=1,--defsym=__MPLAB_DEBUGGER_ICD4=1,--defsym=_min_stack_size=8192,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map"
	
else
dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk   
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE)  -mprocessor=$(MP_PROCESSOR_OPTION)  -o dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}          -DXPRJ_default=$(CND_CONF)    $(COMPARISON_BUILD)  -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=_min_stack_size=8192,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map"
	${MP_CC_DIR}\\xc32-bin2hex dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX470.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX} 
endif


# Subprojects
.build-subprojects:


# Subprojects
.clean-subprojects:

# Clean Targets
.clean-conf: ${CLEAN_SUBPROJECTS}
	${RM} -r build/default
	${RM} -r dist/default

# Enable dependency checking
.dep.inc: .depcheck-impl

DEPFILES=$(shell mplabwildcard ${POSSIBLE_DEPFILES})
ifneq (${DEPFILES},)
include ${DEPFILES}
endif

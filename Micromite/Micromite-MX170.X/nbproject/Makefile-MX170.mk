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
ifeq "$(wildcard nbproject/Makefile-local-MX170.mk)" "nbproject/Makefile-local-MX170.mk"
include nbproject/Makefile-local-MX170.mk
endif
endif

# Environment
MKDIR=gnumkdir -p
RM=rm -f 
MV=mv 
CP=cp 

# Macros
CND_CONF=MX170
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
IMAGE_TYPE=debug
OUTPUT_SUFFIX=elf
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
else
IMAGE_TYPE=production
OUTPUT_SUFFIX=hex
DEBUGGABLE_SUFFIX=elf
FINAL_IMAGE=dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}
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
SOURCEFILES_QUOTED_IF_SPACED=../General/External.c ../General/Flash.c ../General/I2C.c ../General/MM_Custom.c ../General/MM_Misc.c ../General/Memory.c ../General/Onewire.c ../General/PWM.c ../General/SPI.c ../General/SerialFileIO.c ../General/Timers.c ../General/Editor.c ../General/Draw.c ../General/SPI-LCD.c ../General/Touch.c ../General/CFunctions.c ../../MMBasic/Commands.c ../../MMBasic/Functions.c ../../MMBasic/MMBasic.c ../../MMBasic/Operators.c ../MX170/Console.c ../MX170/Serial.c ../MX170/MiscMX170.c ../MX170/XModem.c ../Main.c

# Object Files Quoted if spaced
OBJECTFILES_QUOTED_IF_SPACED=${OBJECTDIR}/_ext/96001159/External.o ${OBJECTDIR}/_ext/96001159/Flash.o ${OBJECTDIR}/_ext/96001159/I2C.o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ${OBJECTDIR}/_ext/96001159/Memory.o ${OBJECTDIR}/_ext/96001159/Onewire.o ${OBJECTDIR}/_ext/96001159/PWM.o ${OBJECTDIR}/_ext/96001159/SPI.o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ${OBJECTDIR}/_ext/96001159/Timers.o ${OBJECTDIR}/_ext/96001159/Editor.o ${OBJECTDIR}/_ext/96001159/Draw.o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ${OBJECTDIR}/_ext/96001159/Touch.o ${OBJECTDIR}/_ext/96001159/CFunctions.o ${OBJECTDIR}/_ext/1614932786/Commands.o ${OBJECTDIR}/_ext/1614932786/Functions.o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ${OBJECTDIR}/_ext/1614932786/Operators.o ${OBJECTDIR}/_ext/2140255184/Console.o ${OBJECTDIR}/_ext/2140255184/Serial.o ${OBJECTDIR}/_ext/2140255184/MiscMX170.o ${OBJECTDIR}/_ext/2140255184/XModem.o ${OBJECTDIR}/_ext/1472/Main.o
POSSIBLE_DEPFILES=${OBJECTDIR}/_ext/96001159/External.o.d ${OBJECTDIR}/_ext/96001159/Flash.o.d ${OBJECTDIR}/_ext/96001159/I2C.o.d ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d ${OBJECTDIR}/_ext/96001159/Memory.o.d ${OBJECTDIR}/_ext/96001159/Onewire.o.d ${OBJECTDIR}/_ext/96001159/PWM.o.d ${OBJECTDIR}/_ext/96001159/SPI.o.d ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d ${OBJECTDIR}/_ext/96001159/Timers.o.d ${OBJECTDIR}/_ext/96001159/Editor.o.d ${OBJECTDIR}/_ext/96001159/Draw.o.d ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d ${OBJECTDIR}/_ext/96001159/Touch.o.d ${OBJECTDIR}/_ext/96001159/CFunctions.o.d ${OBJECTDIR}/_ext/1614932786/Commands.o.d ${OBJECTDIR}/_ext/1614932786/Functions.o.d ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d ${OBJECTDIR}/_ext/1614932786/Operators.o.d ${OBJECTDIR}/_ext/2140255184/Console.o.d ${OBJECTDIR}/_ext/2140255184/Serial.o.d ${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d ${OBJECTDIR}/_ext/2140255184/XModem.o.d ${OBJECTDIR}/_ext/1472/Main.o.d

# Object Files
OBJECTFILES=${OBJECTDIR}/_ext/96001159/External.o ${OBJECTDIR}/_ext/96001159/Flash.o ${OBJECTDIR}/_ext/96001159/I2C.o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ${OBJECTDIR}/_ext/96001159/Memory.o ${OBJECTDIR}/_ext/96001159/Onewire.o ${OBJECTDIR}/_ext/96001159/PWM.o ${OBJECTDIR}/_ext/96001159/SPI.o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ${OBJECTDIR}/_ext/96001159/Timers.o ${OBJECTDIR}/_ext/96001159/Editor.o ${OBJECTDIR}/_ext/96001159/Draw.o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ${OBJECTDIR}/_ext/96001159/Touch.o ${OBJECTDIR}/_ext/96001159/CFunctions.o ${OBJECTDIR}/_ext/1614932786/Commands.o ${OBJECTDIR}/_ext/1614932786/Functions.o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ${OBJECTDIR}/_ext/1614932786/Operators.o ${OBJECTDIR}/_ext/2140255184/Console.o ${OBJECTDIR}/_ext/2140255184/Serial.o ${OBJECTDIR}/_ext/2140255184/MiscMX170.o ${OBJECTDIR}/_ext/2140255184/XModem.o ${OBJECTDIR}/_ext/1472/Main.o

# Source Files
SOURCEFILES=../General/External.c ../General/Flash.c ../General/I2C.c ../General/MM_Custom.c ../General/MM_Misc.c ../General/Memory.c ../General/Onewire.c ../General/PWM.c ../General/SPI.c ../General/SerialFileIO.c ../General/Timers.c ../General/Editor.c ../General/Draw.c ../General/SPI-LCD.c ../General/Touch.c ../General/CFunctions.c ../../MMBasic/Commands.c ../../MMBasic/Functions.c ../../MMBasic/MMBasic.c ../../MMBasic/Operators.c ../MX170/Console.c ../MX170/Serial.c ../MX170/MiscMX170.c ../MX170/XModem.c ../Main.c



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
	${MAKE}  -f nbproject/Makefile-MX170.mk dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}

MP_PROCESSOR_OPTION=32MX170F256D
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
${OBJECTDIR}/_ext/96001159/External.o: ../General/External.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/External.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/External.o.d" -o ${OBJECTDIR}/_ext/96001159/External.o ../General/External.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Flash.o: ../General/Flash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Flash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Flash.o.d" -o ${OBJECTDIR}/_ext/96001159/Flash.o ../General/Flash.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/I2C.o: ../General/I2C.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/I2C.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/I2C.o.d" -o ${OBJECTDIR}/_ext/96001159/I2C.o ../General/I2C.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/MM_Custom.o: ../General/MM_Custom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ../General/MM_Custom.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Misc.o: ../General/MM_Misc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ../General/MM_Misc.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Memory.o: ../General/Memory.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Memory.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Memory.o.d" -o ${OBJECTDIR}/_ext/96001159/Memory.o ../General/Memory.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Onewire.o: ../General/Onewire.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Onewire.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Onewire.o.d" -o ${OBJECTDIR}/_ext/96001159/Onewire.o ../General/Onewire.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/PWM.o: ../General/PWM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/PWM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/PWM.o.d" -o ${OBJECTDIR}/_ext/96001159/PWM.o ../General/PWM.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/SPI.o: ../General/SPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI.o ../General/SPI.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/SerialFileIO.o: ../General/SerialFileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" -o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ../General/SerialFileIO.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/Timers.o: ../General/Timers.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Timers.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Timers.o.d" -o ${OBJECTDIR}/_ext/96001159/Timers.o ../General/Timers.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Editor.o: ../General/Editor.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Editor.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Editor.o.d" -o ${OBJECTDIR}/_ext/96001159/Editor.o ../General/Editor.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/Draw.o: ../General/Draw.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Draw.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Draw.o.d" -o ${OBJECTDIR}/_ext/96001159/Draw.o ../General/Draw.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/SPI-LCD.o: ../General/SPI-LCD.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ../General/SPI-LCD.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed  -NoWunused-but-set-variable
	
${OBJECTDIR}/_ext/96001159/Touch.o: ../General/Touch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Touch.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Touch.o.d" -o ${OBJECTDIR}/_ext/96001159/Touch.o ../General/Touch.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/CFunctions.o: ../General/CFunctions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" -o ${OBJECTDIR}/_ext/96001159/CFunctions.o ../General/CFunctions.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/1614932786/Commands.o: ../../MMBasic/Commands.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Commands.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Commands.o.d" -o ${OBJECTDIR}/_ext/1614932786/Commands.o ../../MMBasic/Commands.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Functions.o: ../../MMBasic/Functions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Functions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Functions.o.d" -o ${OBJECTDIR}/_ext/1614932786/Functions.o ../../MMBasic/Functions.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/MMBasic.o: ../../MMBasic/MMBasic.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" -o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ../../MMBasic/MMBasic.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Operators.o: ../../MMBasic/Operators.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Operators.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Operators.o.d" -o ${OBJECTDIR}/_ext/1614932786/Operators.o ../../MMBasic/Operators.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/Console.o: ../MX170/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/Console.o.d" -o ${OBJECTDIR}/_ext/2140255184/Console.o ../MX170/Console.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/Serial.o: ../MX170/Serial.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Serial.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Serial.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/Serial.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/Serial.o.d" -o ${OBJECTDIR}/_ext/2140255184/Serial.o ../MX170/Serial.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/MiscMX170.o: ../MX170/MiscMX170.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/MiscMX170.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d" -o ${OBJECTDIR}/_ext/2140255184/MiscMX170.o ../MX170/MiscMX170.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/2140255184/XModem.o: ../MX170/XModem.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/XModem.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/XModem.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/XModem.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/XModem.o.d" -o ${OBJECTDIR}/_ext/2140255184/XModem.o ../MX170/XModem.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1472/Main.o: ../Main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/Main.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE) -g -D__DEBUG -D__MPLAB_DEBUGGER_ICD4=1  -fframe-base-loclist  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1472/Main.o.d" -o ${OBJECTDIR}/_ext/1472/Main.o ../Main.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
else
${OBJECTDIR}/_ext/96001159/External.o: ../General/External.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/External.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/External.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/External.o.d" -o ${OBJECTDIR}/_ext/96001159/External.o ../General/External.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Flash.o: ../General/Flash.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Flash.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Flash.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Flash.o.d" -o ${OBJECTDIR}/_ext/96001159/Flash.o ../General/Flash.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/I2C.o: ../General/I2C.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/I2C.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/I2C.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/I2C.o.d" -o ${OBJECTDIR}/_ext/96001159/I2C.o ../General/I2C.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/MM_Custom.o: ../General/MM_Custom.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Custom.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Custom.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Custom.o ../General/MM_Custom.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/MM_Misc.o: ../General/MM_Misc.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/MM_Misc.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/MM_Misc.o.d" -o ${OBJECTDIR}/_ext/96001159/MM_Misc.o ../General/MM_Misc.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Memory.o: ../General/Memory.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Memory.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Memory.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Memory.o.d" -o ${OBJECTDIR}/_ext/96001159/Memory.o ../General/Memory.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Onewire.o: ../General/Onewire.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Onewire.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Onewire.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Onewire.o.d" -o ${OBJECTDIR}/_ext/96001159/Onewire.o ../General/Onewire.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/PWM.o: ../General/PWM.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/PWM.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/PWM.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/PWM.o.d" -o ${OBJECTDIR}/_ext/96001159/PWM.o ../General/PWM.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/SPI.o: ../General/SPI.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI.o ../General/SPI.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/SerialFileIO.o: ../General/SerialFileIO.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SerialFileIO.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SerialFileIO.o.d" -o ${OBJECTDIR}/_ext/96001159/SerialFileIO.o ../General/SerialFileIO.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/96001159/Timers.o: ../General/Timers.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Timers.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Timers.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Timers.o.d" -o ${OBJECTDIR}/_ext/96001159/Timers.o ../General/Timers.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/Editor.o: ../General/Editor.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Editor.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Editor.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Editor.o.d" -o ${OBJECTDIR}/_ext/96001159/Editor.o ../General/Editor.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/Draw.o: ../General/Draw.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Draw.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Draw.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/Draw.o.d" -o ${OBJECTDIR}/_ext/96001159/Draw.o ../General/Draw.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3
	
${OBJECTDIR}/_ext/96001159/SPI-LCD.o: ../General/SPI-LCD.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/SPI-LCD.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/SPI-LCD.o.d" -o ${OBJECTDIR}/_ext/96001159/SPI-LCD.o ../General/SPI-LCD.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed  -NoWunused-but-set-variable
	
${OBJECTDIR}/_ext/96001159/Touch.o: ../General/Touch.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/Touch.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/Touch.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/96001159/Touch.o.d" -o ${OBJECTDIR}/_ext/96001159/Touch.o ../General/Touch.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/96001159/CFunctions.o: ../General/CFunctions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/96001159" 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o.d 
	@${RM} ${OBJECTDIR}/_ext/96001159/CFunctions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/96001159/CFunctions.o.d" -o ${OBJECTDIR}/_ext/96001159/CFunctions.o ../General/CFunctions.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/1614932786/Commands.o: ../../MMBasic/Commands.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Commands.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Commands.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Commands.o.d" -o ${OBJECTDIR}/_ext/1614932786/Commands.o ../../MMBasic/Commands.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Functions.o: ../../MMBasic/Functions.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Functions.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Functions.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Functions.o.d" -o ${OBJECTDIR}/_ext/1614932786/Functions.o ../../MMBasic/Functions.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/MMBasic.o: ../../MMBasic/MMBasic.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/MMBasic.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/MMBasic.o.d" -o ${OBJECTDIR}/_ext/1614932786/MMBasic.o ../../MMBasic/MMBasic.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1614932786/Operators.o: ../../MMBasic/Operators.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1614932786" 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o.d 
	@${RM} ${OBJECTDIR}/_ext/1614932786/Operators.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1614932786/Operators.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1614932786/Operators.o.d" -o ${OBJECTDIR}/_ext/1614932786/Operators.o ../../MMBasic/Operators.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/Console.o: ../MX170/Console.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Console.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Console.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/Console.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/Console.o.d" -o ${OBJECTDIR}/_ext/2140255184/Console.o ../MX170/Console.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/Serial.o: ../MX170/Serial.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Serial.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/Serial.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/Serial.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/Serial.o.d" -o ${OBJECTDIR}/_ext/2140255184/Serial.o ../MX170/Serial.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/2140255184/MiscMX170.o: ../MX170/MiscMX170.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/MiscMX170.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -Os -Wall -MMD -MF "${OBJECTDIR}/_ext/2140255184/MiscMX170.o.d" -o ${OBJECTDIR}/_ext/2140255184/MiscMX170.o ../MX170/MiscMX170.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G3 -minterlink-compressed
	
${OBJECTDIR}/_ext/2140255184/XModem.o: ../MX170/XModem.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/2140255184" 
	@${RM} ${OBJECTDIR}/_ext/2140255184/XModem.o.d 
	@${RM} ${OBJECTDIR}/_ext/2140255184/XModem.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/2140255184/XModem.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -mips16 -O2 -MMD -MF "${OBJECTDIR}/_ext/2140255184/XModem.o.d" -o ${OBJECTDIR}/_ext/2140255184/XModem.o ../MX170/XModem.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
${OBJECTDIR}/_ext/1472/Main.o: ../Main.c  nbproject/Makefile-${CND_CONF}.mk
	@${MKDIR} "${OBJECTDIR}/_ext/1472" 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o.d 
	@${RM} ${OBJECTDIR}/_ext/1472/Main.o 
	@${FIXDEPS} "${OBJECTDIR}/_ext/1472/Main.o.d" $(SILENT) -rsi ${MP_CC_DIR}../  -c ${MP_CC}  $(MP_EXTRA_CC_PRE)  -g -x c -c -mprocessor=$(MP_PROCESSOR_OPTION)  -O2 -MMD -MF "${OBJECTDIR}/_ext/1472/Main.o.d" -o ${OBJECTDIR}/_ext/1472/Main.o ../Main.c    -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -funsigned-char -G1 -minterlink-compressed -Wno-strict-aliasing
	
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: compileCPP
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
else
endif

# ------------------------------------------------------------------------------------
# Rules for buildStep: link
ifeq ($(TYPE_IMAGE), DEBUG_RUN)
dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk    
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE) -g -mdebugger -D__MPLAB_DEBUGGER_ICD4=1 -mprocessor=$(MP_PROCESSOR_OPTION) -O2 -o dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}          -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)   -mreserve=data@0x0:0x1FC -mreserve=boot@0x1FC00490:0x1FC00BEF  -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=__MPLAB_DEBUG=1,--defsym=__DEBUG=1,--defsym=__MPLAB_DEBUGGER_ICD4=1,--defsym=_min_stack_size=8192,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map",-s
	
else
dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${OUTPUT_SUFFIX}: ${OBJECTFILES}  nbproject/Makefile-${CND_CONF}.mk   
	@${MKDIR} dist/${CND_CONF}/${IMAGE_TYPE} 
	${MP_CC} $(MP_EXTRA_LD_PRE)  -mprocessor=$(MP_PROCESSOR_OPTION) -O2 -o dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX} ${OBJECTFILES_QUOTED_IF_SPACED}          -DXPRJ_MX170=$(CND_CONF)    $(COMPARISON_BUILD)  -Wl,--defsym=__MPLAB_BUILD=1$(MP_EXTRA_LD_POST)$(MP_LINKER_FILE_OPTION),--defsym=_min_stack_size=8192,-Map="${DISTDIR}/${PROJECTNAME}.${IMAGE_TYPE}.map",-s
	${MP_CC_DIR}\\xc32-bin2hex dist/${CND_CONF}/${IMAGE_TYPE}/Micromite-MX170.X.${IMAGE_TYPE}.${DEBUGGABLE_SUFFIX} 
endif


# Subprojects
.build-subprojects:


# Subprojects
.clean-subprojects:

# Clean Targets
.clean-conf: ${CLEAN_SUBPROJECTS}
	${RM} -r build/MX170
	${RM} -r dist/MX170

# Enable dependency checking
.dep.inc: .depcheck-impl

DEPFILES=$(shell mplabwildcard ${POSSIBLE_DEPFILES})
ifneq (${DEPFILES},)
include ${DEPFILES}
endif

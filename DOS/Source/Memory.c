/***********************************************************************************************************************
DOS MMBasic

Memory.c

This module manages all memory allocation for MMBasic running in the DOS environment.

Copyright 2011 - 2020 Geoff Graham.  All Rights Reserved.

This file and modified versions of this file are supplied to specific individuals or organisations under the following
provisions:

- This file, or any files that comprise the MMBasic source (modified or not), may not be distributed or copied to any other
  person or organisation without written permission.

- Object files (.o and .hex files) generated using this file (modified or not) may not be distributed or copied to any other
  person or organisation without written permission.

- This file is provided in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

************************************************************************************************************************/



//#define INCLUDE_FUNCTION_DEFINES
#include "../../Version.h"

// allocate static memory for programs, variables and the heap
// this is simple memory management because DOS has plenty of memory

// memory for the program
unsigned char ProgMemory[PROG_FLASH_SIZE];

// memory for the memory map used in heap management
unsigned int mmap[(HEAP_SIZE / PAGESIZE) / PAGESPERWORD];

// memory for the actual heap
unsigned char MMHeap[HEAP_SIZE];

// memory for the variable table
struct s_vartbl DOS_vartbl[MAXVARS];

// arrays used to track temporary strings
char *StrTmp[MAXTEMPSTRINGS];                                       // used to track temporary string space on the heap
#if defined(MCP)
#define MCP_TEMP_STR_SLOTS 64u
static int StrTmpLocalIndex[MAXTEMPSTRINGS];
static unsigned temp_count;
static unsigned char temp_str_pool[MCP_TEMP_STR_SLOTS * STRINGSIZE] __attribute__((aligned(4)));
static uint32_t temp_str_free[2] = { 0xFFFFFFFFu, 0xFFFFFFFFu };
#else
char StrTmpLocalIndex[MAXTEMPSTRINGS];                              // used to track the LocalIndex for each temporary string space on the heap
#endif
int TempMemoryIsChanged = false;                                    // used to prevent unnecessary scanning of strtmp[]


// global functions
unsigned int MBitsGet(void *addr);
void MBitsSet(void *addr, int bits);
void *getheap(int size);
unsigned int UsedHeap(void);





/***********************************************************************************************************************
 MMBasic commands
************************************************************************************************************************/


void cmd_memory(void) {
    int i, vcnt;
    int pbytes, pm, pp, gm, gp;
    char *p;

    // calculate the number of variables
    for(i = vcnt = 0; i < varcnt; i++) {
        if(vartbl[i].type != T_NOTYPE) vcnt++;
    }

    // count the number of lines in the program
    p = ProgMemory;
    pbytes = i = 0;
  while(1) {
      while(*p) { p++; pbytes++; }                                  // look for the zero marking the start of an element
      if(p[1] == 0) break;                                          // end of the program
      if(p[1] == T_LINENBR) {
          i++;
          p += 3;                                                   // skip over the line number
          pbytes += 3;
      } else if(p[1] == T_NEWLINE) {
          i++;
          p += 1;                                                   // skip over the new line token
          pbytes += 1;
      }
      p++;
      pbytes++;
      skipspace(p);
      if(p[0] == T_LABEL) {
          pbytes += p[1] + 2;
          p += p[1] + 2;                                            // skip over the label
      }
    }
    pm = (PROG_FLASH_SIZE + 512)/1024;       pp = ((PROG_FLASH_SIZE + 512) * 100)/PROG_FLASH_SIZE;
    gm = (UsedHeap() + 512)/1024;  gp = ((UsedHeap() + 512) * 100)/HEAP_SIZE;

  sprintf(inpbuf, "    Program:%4dK (%2d%%) used %3dK free (%d line%s)\r\n" , (pbytes + 512)/1024, (pbytes * 100)/PROG_FLASH_SIZE, (PROG_FLASH_SIZE - pbytes + 512)/1024, i, i == 1?"":"s");
  MMPrintString(inpbuf);
  sprintf(inpbuf, "  Variables:%4dK (%2d%%) used %3dK free (%d variables)\r\n", ((vcnt * (int)sizeof(struct s_vartbl)) + 512) / 1024, (vcnt * 100)/MAXVARS, (((MAXVARS * (int)sizeof(struct s_vartbl)) + 512) / 1024) - (((vcnt * (int)sizeof(struct s_vartbl)) + 512) / 1024), vcnt);
  MMPrintString(inpbuf);
  sprintf(inpbuf, "General RAM:%4dK (%2d%%) used %3dK free\r\n", gm, gp, (HEAP_SIZE/1024) - gm);
  MMPrintString(inpbuf);
}



/***********************************************************************************************************************
 Public memory management functions
************************************************************************************************************************/


// every time a variable is added this must be called to verify that enough memory is free
void m_alloc(int type, int size) {
    if(type == M_VAR) {
        vartbl = (struct s_vartbl *)DOS_vartbl;
        if(size >= MAXVARS * sizeof(struct s_vartbl)) error("Not enough memory");
    }
}



// get some memory from the heap
void *GetMemory(size_t msize) {
    TestStackOverflow();                                            // throw an error if we have overflowed the PIC32's stack
    return getheap(msize);                                          // allocate space
}


#if defined(MCP)
static void *alloc_temp_pool_slot(void)
{
    uint32_t bank0 = temp_str_free[0];
    if (bank0) {
        unsigned bit = (unsigned)__builtin_clz(bank0);
        temp_str_free[0] = bank0 ^ (0x80000000u >> bit);
        return temp_str_pool + bit * STRINGSIZE;
    }
    uint32_t bank1 = temp_str_free[1];
    if (bank1) {
        unsigned bit = (unsigned)__builtin_clz(bank1);
        temp_str_free[1] = bank1 ^ (0x80000000u >> bit);
        return temp_str_pool + (32u + bit) * STRINGSIZE;
    }
    return NULL;
}

static void *track_temp(char *data)
{
    StrTmp[temp_count] = data;
    StrTmpLocalIndex[temp_count++] = LocalIndex;
    TempMemoryIsChanged = true;
    return data;
}

void *McpTryGetTempMemory(size_t bytes)
{
    if (temp_count == MAXTEMPSTRINGS) return NULL;
    if (bytes && bytes <= STRINGSIZE) {
        void *fast = alloc_temp_pool_slot();
        if (fast) {
            memset(fast, 0, bytes);
            return track_temp(fast);
        }
    }
    char *data = McpTryGetMemory(bytes);
    return data ? track_temp(data) : NULL;
}
#endif

// Get a temporary buffer of any size, returns a pointer to the buffer
// The space only lasts for the length of the command or in the case of a sub/fun until it has exited.
// A pointer to the space is also saved in strtmp[] so that the memory can be automatically freed at the end of the command
// StrTmpLocalIndex[] is used to track the sub/fun nesting level at which it was created
void *GetTempMemory(int NbrBytes) {
#if defined(MCP)
    if (temp_count == MAXTEMPSTRINGS) error("Not enough memory");
    if (NbrBytes > 0 && (size_t)NbrBytes <= STRINGSIZE) {
        void *fast = alloc_temp_pool_slot();
        if (fast) {
            memset(fast, 0, (size_t)NbrBytes);
            return track_temp(fast);
        }
    }
    return track_temp(GetMemory(NbrBytes));
#else
    int i;
    for(i = 0; i < MAXTEMPSTRINGS; i++)
        if(StrTmp[i] == NULL) {
            StrTmpLocalIndex[i] = LocalIndex;
            StrTmp[i] = GetMemory(NbrBytes);
            TempMemoryIsChanged = true;
            return StrTmp[i];
        }
    error("Not enough memory");
    return NULL;
#endif
}

#if defined(MCP)
// Keep only live slots in the active range. Cleanup uses the owner level, so
// removing an allocation has no dependency on the order of the slots.
static void free_temp_slot(unsigned slot)
{
    unsigned char *addr = (unsigned char *)StrTmp[slot];
    if (addr >= temp_str_pool && addr < temp_str_pool + sizeof(temp_str_pool)) {
        unsigned idx = (unsigned)(addr - temp_str_pool) / STRINGSIZE;
        temp_str_free[idx >> 5] |= 0x80000000u >> (idx & 31u);
    } else {
        FreeMemory(addr);
    }
    --temp_count;
    StrTmp[slot] = StrTmp[temp_count];
    StrTmpLocalIndex[slot] = StrTmpLocalIndex[temp_count];
    StrTmp[temp_count] = NULL;
}
#endif


// get a temporary string buffer
// this is used by many BASIC string functions.  The space only lasts for the length of the command.
void *GetTempStrMemory(void) {
#if defined(MCP)
    if (temp_count == MAXTEMPSTRINGS) error("Not enough memory");
    void *fast = alloc_temp_pool_slot();
    if (fast) {
        memset(fast, 0, STRINGSIZE);
        return track_temp((char *)fast);
    }
#endif
    return GetTempMemory(STRINGSIZE);
}



// clear any temporary string spaces (these last for just the life of a command) and return the memory to the heap
// this will not clear memory allocated with a local index less than LocalIndex, sub/funs will increment LocalIndex
// and this prevents the automatic use of ClearTempMemory from clearing memory allocated before calling the sub/fun
void ClearTempMemory(void) {
#if defined(MCP)
    if (!temp_count) {
        TempMemoryIsChanged = false;
        return;
    }
    for (unsigned i = 0; i < temp_count;) {
        if (StrTmpLocalIndex[i] >= LocalIndex) free_temp_slot(i);
        else i++;
    }
#else
    int i;
//dp("ClearTempMemory");
    for(i = 0; i < MAXTEMPSTRINGS; i++) {
        if(StrTmpLocalIndex[i] >= LocalIndex && StrTmp[i] != NULL) {
            FreeMemory(StrTmp[i]);
            StrTmp[i] = NULL;
        }
    }
#endif
    TempMemoryIsChanged = false;
}



void ClearSpecificTempMemory(void *addr) {
#if defined(MCP)
    for (unsigned i = 0; i < temp_count; i++) {
        if (StrTmp[i] == addr) {
            free_temp_slot(i);
            return;
        }
    }
#else
    int i;
//dpIGClearSpecificTempMemory(%p)", addr);
    for(i = 0; i < MAXTEMPSTRINGS; i++) {
        if(StrTmp[i] == addr) {
            FreeMemory(addr);
            StrTmp[i] = NULL;
            return;
        }
    }
#endif
}



void FreeMemory(void *addr) {
    int bits;
//dp("FreeMemory(%p)", addr);
    do {
        if((unsigned char *)addr < MMHeap || (unsigned char *)addr >= RAMEND) return;
        bits = MBitsGet(addr);
        MBitsSet(addr, 0);
        addr += PAGESIZE;
    } while(bits != (PUSED | PLAST));
}



void InitHeap(void) {
    int i;
    for(i = 0; i < (HEAP_SIZE / PAGESIZE) / PAGESPERWORD; i++) mmap[i] = 0;
    for(i = 0; i < MAXTEMPSTRINGS; i++) StrTmp[i] = NULL;
#if defined(MCP)
    temp_count = 0;
    temp_str_free[0] = 0xFFFFFFFFu;
    temp_str_free[1] = 0xFFFFFFFFu;
#endif
}




/***********************************************************************************************************************
 Private memory management functions
************************************************************************************************************************/


unsigned int MBitsGet(void *addr) {
    unsigned int i, *p;
    size_t offset = (unsigned char *)addr - MMHeap;
    p = &mmap[(offset/PAGESIZE) / PAGESPERWORD];        // point to the word in the memory map
    i = ((offset/PAGESIZE) & (PAGESPERWORD - 1)) * PAGEBITS; // get the position of the bits in the word
    return (*p >> i) & ((1 << PAGEBITS) -1);
}



void MBitsSet(void *addr, int bits) {
    unsigned int i, *p;
    size_t offset = (unsigned char *)addr - MMHeap;
    p = &mmap[(offset/PAGESIZE) / PAGESPERWORD];        // point to the word in the memory map
    i = ((offset/PAGESIZE) & (PAGESPERWORD - 1)) * PAGEBITS; // get the position of the bits in the word
    *p = (bits << i) | (*p & (~(((1 << PAGEBITS) -1) << i)));
}



#if defined(MCP)
// Scan from the top, retaining the current free run across bitmap words.
static unsigned find_heap_page(unsigned pages)
{
    const unsigned used_mask = PUSED * (UINT_MAX / ((1u << PAGEBITS) - 1));
    const unsigned top_bit = PUSED << ((PAGESPERWORD - 1) * PAGEBITS);
    unsigned available = 0;

    for (unsigned word = sizeof(mmap) / sizeof(mmap[0]); word; word--) {
        unsigned end = word * PAGESPERWORD;
        unsigned first = end - PAGESPERWORD;
        if (!first) first = 1;  // Page zero is excluded by the heap allocator.
        unsigned bits = mmap[word - 1] & used_mask;

        if (!bits) {
            unsigned needed = pages - available;
            if (needed <= end - first) return end - needed;
            available += end - first;
        } else if (bits == used_mask) {
            available = 0;
        } else {
            for (unsigned bit = top_bit; end > first; bit >>= PAGEBITS) {
                end--;
                if (bits & bit) available = 0;
                else if (++available == pages) return end;
            }
        }
    }
    return 0;
}
#endif

static void *claim_heap(unsigned char *addr, unsigned pages, size_t size)
{
    unsigned last = pages - 1;
    MBitsSet(addr + last * PAGESIZE, PUSED | PLAST);
    while (last--) MBitsSet(addr + last * PAGESIZE, PUSED);
    memset(addr, 0, size);
    return addr;
}

static void *try_getheap(size_t size)
{
    if (!size || size > HEAP_SIZE) return NULL;
    unsigned pages = (size + PAGESIZE - 1) / PAGESIZE;
#if defined(MCP)
    unsigned first = find_heap_page(pages);
    if (first) return claim_heap(MMHeap + first * PAGESIZE, pages, size);
#else
    unsigned remaining = pages;
    for (unsigned char *addr = RAMEND - PAGESIZE; addr > MMHeap; addr -= PAGESIZE) {
        if (MBitsGet(addr) & PUSED) remaining = pages;
        else if (--remaining == 0) return claim_heap(addr, pages, size);
    }
#endif
    return NULL;
}

#if defined(MCP)
void *McpTryGetMemory(size_t size) {
    return try_getheap(size);
}
#endif

void *getheap(int size) {
    void *data = try_getheap(size);
    if(data) return data;
    // out of memory
    LocalIndex = 0;
    ClearTempMemory();                                              // hopefully this will give us enough to print the prompt
    error("Not enough memory");
    return NULL;                                                    // keep the compiler happy
}



int FreeSpaceOnHeap(void) {
    unsigned int nbr;
    unsigned char *addr;
    nbr = 0;
    for(addr = (unsigned char *)RAMEND -  PAGESIZE; addr > MMHeap; addr -= PAGESIZE)
        if(!(MBitsGet(addr) & PUSED)) nbr++;
    return nbr * PAGESIZE;
}



unsigned int UsedHeap(void) {
    unsigned int nbr;
    unsigned char *addr;
    nbr = 0;
    for(addr = (unsigned char *)RAMEND -  PAGESIZE; addr > MMHeap; addr -= PAGESIZE)
        if(MBitsGet(addr) & PUSED) nbr++;
    return nbr * PAGESIZE;
}



#ifdef __xDEBUG
void heapstats(char *m1) {
    int blk, siz, fre, hol;
    unsigned char *addr;
    blk = siz = fre = hol = 0;
    for(addr = (unsigned char *)RAMEND - PAGESIZE; addr >= MMHeap; addr -= PAGESIZE) {
        if(MBitsGet((void *)addr) & PUSED)
            {siz++; hol = fre;}
        else
            fre++;
        if(MBitsGet((void *)addr) & PLAST)
            blk++;
    }
    dp("%s allocations = %d (using %dKB)  holes = %dKB   free = %dKB", m1, blk, siz/4, hol/4, (fre - hol)/4);
}
#endif


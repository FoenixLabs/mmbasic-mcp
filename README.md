# MMBasic for Foenix/MCP

| Make target | PGZ | Distribution ZIP | Reference machine |
|---|---|---|---|
| `mcp-gen1` | `build/mcp-gen1/basic.pgz` | `build/mmbasic-mcp-gen1.zip` | Foenix A2560K Gen1 K25, MC68040V at 25 MHz |
| `mcp-gen2` | `build/mcp-gen2/basic.pgz` | `build/mmbasic-mcp-gen2.zip` | Foenix A2560Me, MC68LC060 at 66 MHz |

Both ports are based on MMBasic 5.05.05 and use the MCP bytecode VM by default. They share their MCP console, editor, timing, and filesystem code in [mcp](mcp/). The default build uses `-O2` and targets the instruction set common to the 68040 and 68060, with 68060 scheduling and software floating point.

## Build and run

Run `make` to build and package both ports, or run `make mcp-gen1` or `make mcp-gen2` to build and package one. Each ZIP contains that port's `basic.pgz`, `LICENSE`, and the language reference PDF at its root, along with the `samples/` directory. The build also produces an ELF with debug symbols and a linker map for each target. GNU Make and Python 3 are required. The default SDK is `~/opt/mcp-sdk-gcc-15.2.0-linux-x86_64`. Use `make SDK=/path/to/mcp-sdk` for a different install. [Language reference PDF](output/pdf/MMBasic-Language-Reference-Foenix-MCP.pdf)

To build just the interpreters, run `make build/mcp-gen1/basic.pgz build/mcp-gen2/basic.pgz`. These targets build from the port source and SDK alone. Sample projects are available in the repository. [Samples](samples/README.md)

Build and documentation helper tools live in [scripts](scripts/). Reference documents (hardware/OS manuals) and the source files for the generated language reference PDF live in [references](references/README.md). To regenerate the language reference PDF after editing `references/manual/`, run `npm --prefix scripts install && make manual`.

### Automated builds and releases

[Build and Release MCP Targets](.github/workflows/release.yml) builds both `mcp-gen1` and `mcp-gen2` distribution ZIPs in GitHub Actions using the cached Foenix MCP SDK (`toolchain-mcp-sdk-15.2.0` release asset):

- **Pull requests to `master`:** builds both targets and uploads workflow artifacts.
- **Pushes and merges to `master`:** updates the rolling `dev` pre-release with `mmbasic-mcp-gen1.zip`, `mmbasic-mcp-gen2.zip`, and `SHA256SUMS.txt`.
- **Versioned releases (`v*` tags):** run `scripts/release.sh <version>` (for example `scripts/release.sh 1.0.0`, or `--dry-run` to preview) from a clean, up-to-date `master` branch to create and push an annotated `vX.Y.Z` tag, which triggers GitHub Actions to publish the versioned GitHub Release.

When documenting a new command or function, add its syntax to the relevant summary table, then follow the table with detailed usage and a runnable BASIC example.

Extract `basic.pgz` from the ZIP for your board and copy it to a FAT volume mounted by MCP. If you keep both builds on one volume, put them in separate directories. Select **Foenix/MCP** in the multiboot menu, switch to the directory containing the PGZ, and enter its filename at the MCP prompt.

```text
basic.pgz
```

To run a BASIC file at startup, pass it as the first argument. For example, `basic.pgz demo.bas input.txt 3` runs `demo.bas` and makes `demo.bas input.txt 3` available through `MM.CMDLINE$`. MCP splits the launch line into arguments. MMBasic joins the arguments with single spaces, up to 255 bytes. `RUN` and `LOAD` preserve the current command-line string. `CHAIN file$ [, arguments$]` runs another program with the current globals and sets `MM.CMDLINE$` to the supplied string or an empty string. When a program ends, the BASIC prompt is available. Use `QUIT` to return to MCP.

At the BASIC prompt:

```basic
PRINT MM.DEVICE$
APPEND "PRINT 2 + 2"
RUN
SAVE "demo.bas"
LOAD "demo.bas", R
QUIT
```

## Capabilities shared by both ports

- Interactive text console through MCP. The prompt supports Backspace, Enter, `INKEY$`, and Ctrl-C. `APPEND "statement"` adds a source line to the end of the in-memory program. Use `EDIT` to edit the current program or a named file. `LOAD` opens a source file directly in program memory.
- A BASIC source file can use `#INCLUDE "path"` to load another file relative to its own directory. `SAVE` writes the expanded source.
- A running program can select `OPTION KEYBOARD RAW` to query the local keyboard with `KEYDOWN()`. Use `OPTION KEYBOARD CONSOLE` to resume normal text input. Local Ctrl-C and return to the prompt restore console operation.
- `CLS [colour]` clears the MCP text console and moves the cursor to the top left. Optional colour indexes `0`-`15` select the background for the clear and later console output. Without an argument, the command uses the current background.
- `CURSOR column, row` moves the console cursor using zero-based character cells. `AUTOSAVE [C]` accepts pasted source at the prompt until Ctrl+Z and replaces the in-memory program. Use `C` to remove apostrophe comments and compact spacing.
- Core MMBasic statements, string and numeric functions, arrays, loops, subroutines, and user-defined functions. `MM.DEVICE$` returns the build target name.
- `TYPE … END TYPE` defines records. Both ports support nested records, arrays, typed routine parameters and return values, and `LIST TYPE`. A period selects a member. Rename variables from older MCP programs that contain periods, for example from `sample.rate` to `sample_rate`.
- An array dimension can have one element under either array base. `BOUND(array(), dimension)` reports a bound. `destination() = source()` copies matching arrays by element count. `REDIM PRESERVE` can grow or shrink the final dimension while retaining existing values that still fit.
- `SORT array() [, index%()] [, flags] [, start] [, count]` stably sorts a one-dimensional integer, floating-point, or string array. The optional index array records original BASIC subscripts.
- `LONGSTRING` uses a one-dimensional integer array as a binary buffer. `LINPUT(buffer%(), #n, count)` replaces its contents with bytes from a disk file or UART. `LONGSTRING PRINT #n, buffer%();` writes the exact bytes. UART reads return available bytes immediately, up to the requested count.
- `INC variable [, value]` adds a numeric amount or appends a string. `ATAN2(y, x)` returns radians, `CHOICE(condition, a, b)` evaluates the selected branch, and `FIELD$()` and `FORMAT$()` extract fields and format numbers.
- MCP-managed FAT access. `FILES [path$]` lists a directory. `LOAD`, `RUN`, and `SAVE` work with plain-text BASIC files and default to the `.bas` extension. File-number I/O supports `OPEN` modes `INPUT`, `OUTPUT`, and `APPEND`, plus `CLOSE`, `PRINT #`, `INPUT #`, `LINE INPUT #`, and `EOF(#n)`.
- DOS-style `OPEN "COMn: baud=... parity=... data=... stop=..." AS #n` opens a UART for input and output. See [UART ports](#uart-ports) for board mappings and examples.
- `CHDIR`, `KILL`, `NAME` (also `RENAME`), and `RMDIR` manage entries on mounted volumes. `SEEK #n, position` uses one-based byte positions. `MKDIR` calls C `mkdir()`. The supplied K25 and A2560Me ROMs return an error for the MCP directory-creation service.
- `COPY source$ TO destination$` copies a file byte for byte and replaces an existing destination file after the copy is written.
- `INPUT$(count, #n)` reads raw bytes, `LOC(#n)` reports the one-based position, and `LOF(#n)` reports the file length. File number 0 provides nonblocking console input. `CWD$` reports the MCP working directory, and `DIR$(pattern$, FILE|DIR|ALL)` starts a search that `DIR$()` continues.
- `DATE$` and `TIME$` read and set the MCP real-time clock. `COLOR` and `COLOUR` use text palette indexes 0–15. `DEFINEFONT` and `FONT` load 8×16 text glyphs.
- `EPOCH()`, `DATETIME$()`, and `DAY$()` convert Unix timestamps and calendar dates. All three accept `NOW` to read the MCP clock. `DATETIME$()` supports dates beyond 2038.
- `MM.INFO()` and `MM.INFO$()` query `DEVICE`, `VERSION`, `DIRECTORY`, `ERRNO`, `ERRMSG`, `FONTWIDTH`, `FONTHEIGHT`, `HPOS`, `VPOS`, `HRES`, and `VRES`. File queries include `MM.INFO(EXISTS FILE path$)`, `MM.INFO(EXISTS DIR path$)`, and `MM.INFO(FILESIZE path$)`.
- `MM.HRES`, `MM.VRES`, `MM.HPOS`, and `MM.VPOS` report display size and cursor position in pixels. `MM.FONTWIDTH` and `MM.FONTHEIGHT` report the glyph size. `RGB()` packs a 24-bit colour, while console colours use palette indexes.
- `BIN2STR$()` and `STR2BIN()` convert binary numbers and strings using little-endian byte order by default. Pass `BIG` for big-endian order. `OWCRC8()` and `OWCRC16()` compute checksums in software. `MM.CMDLINE$` reports the launch arguments or the string supplied by `CHAIN`.
- `POKE` writes guest memory or a byte in a BASIC variable. `PEEK(BYTE address)`, `PEEK(WORD address)`, `PEEK(INTEGER address)`, and `PEEK(FLOAT address)` read an 8-bit byte, a 32-bit word, a signed 32-bit integer, or a 32-bit float, respectively. `PEEK` also accepts the legacy high/low address pair and the `VAR`, `VARADDR`, and `PROGMEM` forms.
- `PAUSE` and `TIMER` use MCP's nominal 60 Hz tick. Values are expressed in milliseconds with roughly 17 ms resolution.
- `PLAY TONE`, `PLAY WAV`, and `PLAY ARRAY` play through the native stereo PCM hardware on both boards. `PLAY WAV` accepts 8- or 16-bit mono or stereo PCM and streams files longer than 65,536 frames. Give it a directory to play up to 20 WAV files in filename order, with `PLAY NEXT` and `PLAY PREVIOUS` to change tracks. `PLAY PAUSE`, `RESUME`, `STOP`, `CLOSE`, and `VOLUME` control playback. `MM.INFO$(SOUND)` and `MM.INFO$(TRACK)` report its status. The language reference includes syntax, examples, and completion handlers.
- `PLAY MODFILE` streams ProTracker-style modules on both boards. During a module, `PLAY MODSAMPLE` uses one of four instrument slots and `PLAY EFFECT` uses a separate hardware voice for a WAV clip. Gen2 requires FPGA build 67 or later for module playback.
- `PLAY MP3` is available only on `mcp-gen2` (A2560Me) with FPGA build 70 or later. It streams single files or MP3 directory playlists through the VS1053b and uses the same playback controls and status queries as WAV. Pausing suspends file reads while the decoder plays out its queued audio.
- Both ports have RGB565 and indexed GUI drawing, two flippable pages, off-screen framebuffers, BMP loading and blits, and indexed game modes with scrolling tiles and native sprites. The language reference describes the mode and command syntax, examples, and board-specific limits.
- `SETTICK period, handler [, slot]` schedules a periodic BASIC handler in one of four slots. Use a zero period to disable the slot. A label or line-number handler ends with `IRETURN`. A parameterless `SUB` can return normally.
- Each build reserves 512 KiB for the tokenized program and 512 KiB for the BASIC heap. The limits include a 255-character input line before tokenization and listing expansion, 255-byte strings, and 10 BASIC file numbers.

## Full-screen BASIC editor

Type `EDIT` to open the current program or `EDIT "demo.bas"` to open a named file. A missing file starts as an empty draft. If you give a filename without an extension, the editor adds `.bas`. F1 and F2 save the named file and make a BASIC file current. F2 also runs BASIC source. A plain-text file saves with either key and leaves the program in memory alone. Use `SAVE "demo.bas"` at the prompt to write an unnamed edit to disk.

| Keys | Action |
|---|---|
| F1 / Ctrl+Q, F2 / Ctrl+W | Save and exit, or save and run |
| F3 / Ctrl+R, F6 / Ctrl+G / Shift+F3 | Find, or find the next match |
| F4 / Ctrl+T, Shift+Arrow | Start marking. F4 cuts, F5 copies, Delete removes, F10 exports, and Esc cancels the selection. |
| F5 / Ctrl+V / Ctrl+Y | Paste the clipboard |
| F7 / Ctrl+F / Shift+F4, F8 / Shift+F5 | Replace a match with entered text or reuse the clipboard |
| F9 / Ctrl+O, F10 / Ctrl+B | Insert a file, or export the clipboard or selection to a file |
| F11 | Help for a topic in local `HELP.TXT`, or the editor key guide |
| F12 / Ctrl+A | Re-indent BASIC source |
| Arrows / Ctrl+S, D, E, X | Move left, right, up, or down |
| Home / Ctrl+U, End / Ctrl+K | Move to line ends. Press twice for file ends, or use Ctrl+Home and Ctrl+End. |
| Page Up / Ctrl+P, Page Down / Ctrl+L | Move to the visible edge, then by a page |
| Insert / Ctrl+N | Toggle overtype |
| Enter, Tab, Shift+Tab / Ctrl+Z, Shift+Delete | Insert a newline, indent, remove spaces, or clear leading indentation |
| Backspace, Delete / Ctrl+] | Remove characters and join lines |
| Esc / Ctrl+C | Exit and confirm before discarding a dirty draft |

Both supplied MCP ROMs send Shift+Tab as Tab. Use Ctrl+Z to remove indentation from the Foenix keyboard. The clipboard holds multiline blocks as memory permits. Clipboard paste, file insert, and bracketed paste from a serial terminal each apply a block in one operation. Lines can contain up to 255 bytes. An invalid paste keeps the draft intact. A failed save leaves the editor open. See the language reference for worked editing examples, serial key requirements, and the `HELP.TXT` format.

Both ports write text and syntax colours directly to the VICKY block text planes at `$FECA_0000` and `$FECA_8000` at 1280 × 960 or 1280 × 1024. The renderer uses byte writes, redraws the edited line during ordinary typing, and skips unchanged cells. It restores the console text, colours, and cursor when the editor closes. A serial terminal can supply input while the editor display appears on the Foenix screen.

## Two-pane file manager

Type `FM` at the BASIC prompt or use `FM "WORK", "BACKUP"` to open two existing directories. Each pane remembers its own directory, selection, filter, and sort order. Browsing preserves the BASIC working directory. Use the Foenix display. A serial terminal can supply keystrokes.

| Keys | Action |
|---|---|
| Tab, Left / Ctrl+S, Right / Ctrl+D | Switch panes or activate one directly |
| Up / Ctrl+E, Down / Ctrl+X | Move the selection |
| Page Up / Ctrl+P, Page Down / Ctrl+L | Move by a page |
| Home / Ctrl+U, End / Ctrl+K, Ctrl+Home, Ctrl+End | Jump to the first or last entry |
| Backspace, G, / | Go to the parent, enter a path, or select by name prefix |
| Enter or F2 | Open a directory or run a BASIC file |
| S, F6 | Cycle name, date, and extension order, or refresh both panes |
| F9 or F, F10 or W | Set or clear a wildcard filter |
| F4 or E, F5 or Y | Edit the selected file or copy it to the other pane |
| R, Delete | Rename or confirm deletion of a file or empty directory |
| F11 or K | Make a directory using the MCP service behind `MKDIR` |
| F1, H, or ? | Show help |
| Esc or Ctrl+C | Close FM or cancel the current prompt |

The editor returns to the same panes after F1. F2 saves and runs BASIC source. Programs that end or stop with an error return to FM. Press Y to confirm a copy overwrite or deletion. Directory-creation failures appear on the status line. The language reference includes walkthroughs for these operations.

## UART ports

| UART | A2560K Gen1 K25 | A2560Me Gen2 | Emulator TCP |
|---|---|---|---|
| `COM1` | Reserved for the MCP serial console | Super I/O 16550, available to BASIC | 2562 |
| `COM2` | Super I/O 16550, available to BASIC | Super I/O 16550, available to BASIC | 2563 |
| `COM3` | Unavailable on K25 | FPGA UART on the FT4232 USB-C bridge, available to BASIC | 2561 on Gen2 |
| `COM4` | Unavailable on K25 | Reserved for the MCP serial console | 2560 on Gen2 |

Some Gen2 MCP builds route firmware diagnostics to `COM1`. Use `COM2` or `COM3` for data that must stay separate from those messages. The Gen1 FPGA debug link, Gen2 debug link, and onboard WizFi UART are separate from the numbered BASIC ports.

Use a string expression for the port settings. On a 16550 UART, omitted settings default to 9600 baud and 8N1. Baud must divide 115200 exactly and be at least 300. Data bits are 5–8, parity is `N`, `O`, `E`, `M`, or `S`, and stop bits are 1, 1.5 with 5 data bits, or 2 with 6–8 data bits. Gen2 `COM3` defaults to 115200 8N1. The `960000` and `921600` settings both select the FPGA's fast mode, which runs at 960000 baud in the documented RTL. BASIC uses polled receive buffers and provides no flow control.

This example sends a text line on either board and reads bytes as they arrive for up to two seconds.

```basic
OPEN "COM2: baud=9600 parity=N data=8 stop=1" AS #1
PRINT #1, "Hello from MMBasic"
started = TIMER
DO WHILE TIMER - started < 2000
  IF LOC(#1) > 0 THEN PRINT INPUT$(255, #1);
  PAUSE 10
LOOP
CLOSE #1
```

For a device that sends CR, LF or CRLF-terminated text on Gen2's USB-C UART:

```basic
OPEN "COM3: baud=115200 parity=N data=8 stop=1" AS #1
LINE INPUT #1, reply$
PRINT reply$
CLOSE #1
```

`INPUT$(n, #1)` reads up to 255 bytes without waiting for more. `LOC(#1)` counts buffered receive bytes, `EOF(#1)` is true when the receive buffer is empty, and `LOF(#1)` returns zero as in DOS/Windows. `LINE INPUT` waits for a line ending. A trailing semicolon on `PRINT #1` suppresses the default CRLF. UARTs share file numbers 1–10 with disk files, and each port can be open once.

## Hardware capabilities and limits

| Interface | A2560K Gen1 K25 (`mcp-gen1`) | A2560Me (`mcp-gen2`) |
|---|---|---|
| GPIO | The Super I/O has board-specific GPIO configuration and data registers. The manual documents board-specific assignments without a user GPIO pinout. `SETPIN` and `PIN()` are absent. | The LPC Super I/O has runtime GPIO registers for board functions. The manual gives no user GPIO pinout. `SETPIN` and `PIN()` are absent. |
| I²C | GAVIN has no I²C master. The FPGA configures the DVI transmitters over an internal I²C bus. BEATRIX's documented WM8776 control port uses a separate three-wire serial link. BASIC `I2C` is absent. | FPGA build 84 and later have a CPU-accessible master at `$FEC0_0E00`. It shares the system bus with the RP2040 supervisor and onboard HDMI, MAC EEPROM, fan/temperature, and clock hardware. BASIC `I2C` is absent. |
| SPI | The front SD slot uses a dedicated SPI master. The built-in keyboard has a separate SPI connection. BASIC uses MCP for SD files. The `SPI` command is absent. | SD0 and SD1 use dedicated SPI controllers. The 10M02 supplies the SD2 SPI controller. BASIC uses MCP for mounted files. The `SPI` command is absent. |
| Video and audio | MCP text console, GUI bitmap and VGE game graphics on channel B. The BEATRIX sample player provides stereo PCM playback and streaming. | MCP text console, GUI bitmap and GGE game graphics (FPGA build 60 or later). The GGE sample player provides stereo PCM playback on build 66 or later and WAV streaming on build 67 or later. The VS1053b provides `PLAY MP3` on build 70 or later. |
| Other interfaces | MCP owns storage and keyboard access. Networking, ADC, PWM, and pin interrupts are outside the port. | MCP owns storage and keyboard access. Networking, PCIe, ADC, PWM, and pin interrupts are outside the port. |

Additional limitations on both targets include basic prompt line editing, no separate random-access `OPEN` mode, and no persistent MMBasic options or saved variables. Compatibility with other Gen1 boards is unverified.

### Hardware references

- *A2560K Gen1 (K25) Hardware Reference*, rev 0.2. See GAVIN and Super I/O, pp. 36, 41, 46–49, VICKY III block text, p. 72, DVI transmitter initialization, p. 79, the GDMA and blitter, pp. 51–63, GUI bitmap mode, pp. 73–74, VGE, pp. 82–96, and the BEATRIX codec control port, p. 107.
- *A2560Me Hardware Reference*, rev 1.8. See SD controllers, pp. 35–36, USB-C UARTs, pp. 38–39, the Super I/O and GAVIN I²C master, pp. 41–42, VICKY II block text, p. 62, the GUI bitmap engine, pp. 69–71, VDMA, pp. 84–87, and GGE, pp. 103–115.

## Porting existing BASIC programs

The DOS/Windows build in this tree uses 64-bit integers and double-precision floats. Other MMBasic editions vary. When moving a program to either MCP port, check these assumptions first.

| Assumption in an existing program | MCP behavior |
|---|---|
| Large counters, masks, or shifts | `INTEGER` and `%` are signed 32-bit. Shift counts range from 0 through 31. |
| Double-precision calculations | `FLOAT` and `!` use IEEE 754 binary32. Unsuffixed variables default to `FLOAT` unless the program changes `OPTION DEFAULT`. |
| Direct memory access and binary records | Numeric elements and fields occupy four bytes. Use `SINGLE` for float fields and check the widths and byte order of file records. |
| Eight-byte `LONGSTRING` or audio array elements | A `LONGSTRING` payload element holds four bytes. Each `PLAY ARRAY` element packs two signed 16-bit samples. |
| Platform devices and commands | Use MCP paths and UART assignments, and check the language reference for each board's graphics and audio capabilities. `QUIT` returns to MCP. |

Specify the type of variables and routine parameters when exact range, precision, or by-reference behavior matters. Names remain case-insensitive. A period separates record members.

## Integer arithmetic

Both MCP ports use signed 32-bit `INTEGER` and `%` values, from −2,147,483,648 through 2,147,483,647. Integer arithmetic runs on the 68040/68060's native 32-bit registers. Integer addition, subtraction, multiplication, negation and nonnegative powers wrap at 32 bits. Shifts accept counts of 0 through 31. `INC` and integer division report overflow when their result is out of range.

Integer array elements and numeric record fields are four bytes. `PEEK(INTEGER address)` and `POKE INTEGER address, value` transfer four bytes. `PEEK(WORD address)` returns a signed integer with the original 32 bits. Use hexadecimal literals such as `&HFEC03000` for addresses with the high bit set.

`LONGSTRING` holds four payload bytes per element after its length element, so double the payload element count when adapting an older buffer. `PLAY ARRAY` packs two 16-bit samples per element, first sample in the low half. `BIN2STR$` and `STR2BIN` support eight-byte integer file fields when their values fit a signed or unsigned 32-bit word. Numeric Unix timestamps span 13 December 1901 through 19 January 2038. `TIMER` wraps at the signed 32-bit millisecond boundary.

Both boards also provide signed and unsigned 32-bit integer multipliers and dividers at `$FEC03000`. K25 holds result reads until they are ready. A2560Me requires roughly 12 bus clocks between the final operand write and the result read. The baseline tests check the FPGA registers on both emulators alongside native CPU arithmetic. The emulator models report the FPGA integer results immediately.

## Floating-point arithmetic

Both MCP ports use IEEE 754 binary32 for `FLOAT`, including `!` variables, unsuffixed variables with the default type, array elements, and record fields. A float occupies four bytes and has about seven significant decimal digits. Every integer through 16,777,216 in magnitude fits exactly. Use `INTEGER` or the `%` suffix for exact whole numbers within the signed 32-bit range.

`PEEK(FLOAT address)` and `POKE FLOAT address, value` read and write four bytes at even addresses. `BIN2STR$` and `STR2BIN` use the four-byte IEEE 754 `SINGLE` type for real data. MCP uses single-precision math, and its decimal input rounds directly to binary32. Decimal output formats the stored value using integer arithmetic.

A2560Me with FPGA build 87 or later can accelerate floating-point `+`, `-`, `*`, `/`, `SQR()`, `SIN()`, and `COS()` through the Floating Math Block. BASIC probes the block on startup. Gen1 and older Gen2 builds use software. On supported Gen2 builds, software handles exceptional values and trigonometric angles outside the hardware's approximately −π to +π range. See the *A2560Me Hardware Reference*, pp. 49–52.

## Bytecode execution

At the start of execution, the default MCP runtime compiles the loaded, tokenized BASIC program into in-memory bytecode. The VM executes arithmetic, branches, loops, and routine calls. Supported `IF` and `SELECT CASE` forms and `KEYDOWN()` have dedicated bytecode paths. A source-to-bytecode lookup cache helps the VM resume after calling existing command handlers.

Keep the same BASIC source files and use `LIST`, `EDIT`, `SAVE`, and `RUN` as usual. The system builds bytecode for the loaded program automatically. The prompt, features handled by existing routines, and execution with `TRACE ON` use the interpreter paths. Loading or replacing a program, restarting it with `RUN`, or writing to program memory invalidates compiled state as applicable.

Use separate build directories to compare the default VM with the reference interpreter.

```sh
make BUILD_DIR=build/vm test-mcp
make BUILD_DIR=build/reference MCP_BYTECODE=0 test-mcp
```

The regression fixtures exercise typed arithmetic, strings, multidimensional subscripts, nested calls, `EVAL`, branches, and error recovery.

## Graphics

| Mode | Drawing size | Colour |
|---|---|---|
| `MODE TEXT` | MCP console | Text palette |
| `MODE 8, 16` | 640 × 480 | RGB565 |
| `MODE 8, 8` | 640 × 480 | Indexed |
| `MODE GAME 320, 240` | 320 × 240 | Indexed, doubled on output |
| `MODE GAME 320, 200` | 320 × 200 | Indexed, doubled on output |
| `MODE GAME 640, 480` | 640 × 480 | Indexed |
| `MODE GAME 640, 400` | 640 × 400 | Indexed |

`PAGE WRITE` selects where to draw and `PAGE DISPLAY` selects what to show. `PAGE FLIP` exchanges the visible page and back page after rendering. In game modes the bitmap is the HUD, with four native tile layers and four sprite layers underneath. Use `TILEMAP SHOW` and `LAYER SCROLL` for backgrounds and `SPRITE COMMIT` to apply numbered sprite changes. `TILEMAP ATLAS` imports a grid of images from an indexed page. `SPRITE QUEUE` and `SPRITE PRESENT` submit a frame of sprites that share a tilemap atlas. Index zero is transparent on game layers.

`BLIT CREATE #n, width, height` allocates a blank off-screen buffer. Select it with `PAGE WRITE #n` to draw into it. `BLIT COPY` can then draw a cropped region of the buffer onto a screen page or another buffer.

`PAGE SCROLL` shifts a page or buffer and wraps the edges by default. `LOAD PNG` draws a noninterlaced PNG into the current page. `BLIT LOADPNG` can capture a rectangular region of a PNG as a blit buffer. Both commands support alpha cutoffs for transparent pixels.

Run `make test-mcp-graphics` to verify the page operations, drawing, BMPs, display restoration, and a captured game scene with WAV playback. `MM.INFO(GRAPHICS DMA)` reports whether the accelerator probe succeeded. The local Gen1 emulator uses the CPU fallback. Gen2 exercises VDMA under MCP. Emulator captures and exact launch commands go into `build/mcp-graphics-*/`.

Run `make test-mcp-compat` to exercise nested includes, keyboard press and release events, and simultaneous tracker and WAV playback in both MCP emulators. The tests generate their own BASIC and audio inputs. PNG decoding uses uPNG and tracker playback uses Jean-François Del Nero's HxCMOD renderer.

## Emulator verification

Run `make test-mcp` to build both PGZs and run the baseline regression suite under MCP. The suite uses Python 3, mtools, and Linux user and network namespaces (`unshare` and `ip`). It uses the local emulator checkouts in `~/Projects/a2560-gen1-emu` and `~/Projects/A2560Me_Emulator`. Set `A2560_GEN1_ROOT` or `A2560_EMU_ROOT` to use other checkout locations, and `A2560_GEN1_BIN` or `A2560_GEN2_BIN` to use a specific emulator binary. If a checkout has no built emulator, the suite uses CMake and SDL2 development files to build it under `build/emulators/`.

Both headless runs select **Foenix/MCP** in multiboot, start `basic.pgz BASELINE.BAS`, and check the interpreter, timers, FAT file operations, error recovery, and binary and text UART I/O. The runner checks the utility backports in `STEP2.BAS` and saves and reloads structures in `TYPES.BAS`. `BUFFERS.BAS` verifies sorting with both array bases and compares a binary disk file byte for byte. `LONGUART.BAS` round-trips 600 binary bytes through each supported UART. `ARRAYS.BAS` checks array bounds, assignment, resizing, and rollback. `CHAINA.BAS` and `CHAINB.BAS` check carried globals, explicit arguments, failed transfers, and cleanup across repeated transfers. The suite also exercises named-file editing, multiline copy and paste, search and replace, file import and export, save failure recovery, the two-pane file manager, `NEW`, `LOAD`, `RUN`, and `QUIT`. It creates a fresh Gen1 IDE image and a raw Gen2 SD0 image for each run. Logs, emulator commands, and final screenshots are saved under `build/mcp-baseline-*/`.

MCP builds also check both token tables at compile time. Each table can contain up to 127 real entries. The byte `0xFF` is reserved by the interpreter.

| Port | Multiboot and firmware | Writable test volume | Headless input |
|---|---|---|---|
| `mcp-gen1` | A2560 Gen1 emulator, `--machine k25`, Foenix/MCP 2.0.26 from block 1 | FAT32 IDE image at `/hd/`. MCP could read files from the emulated SD card but reported it as write-protected. | `--keys-at 165 1 --type-at 700`, then `basic.pgz SMOKE.BAS` and Enter on COM1 |
| `mcp-gen2` | A2560Me Emulator, Foenix/MCP 3.0.180 from block 1 | Folder-backed FAT32 SD0 at `/sd0/`. The boot configuration was supplied on SD2. | `--keys-at 300 1 --type-at 650`, then `basic.pgz SMOKE.BAS` and Enter on COM4 |

The 900-frame smoke runs checked integer loops, floating-point math, strings, `TIMER` and `PAUSE`, file creation, readback, EOF, and return to MCP. The 1,150-frame prompt runs used PS/2 input to check `APPEND`, `SAVE`, `NEW`, `LOAD ..., R`, `LIST`, `FILES`, error recovery and return to MCP. Both started with the multiboot loader in block 0 and selected MCP. These checks cover the supplied emulators and firmware images.

The editor checks booted the same MCP ROMs and launched the matching PGZ on COM1 or COM4 at frame 650. Test copies of the emulators mapped additional PS/2 navigation and function keys into their scripted input at frame 750. Both 1,400-frame runs confirmed editing, save and run, discard, copy and paste, and return to MCP with zero bus errors. A 1,980-frame K25 run also verified search across 101 rows and preserved the original program after an overlong edited line failed validation.

### Native PCM probe

Run `make test-mcp-pcm` to build standalone probe PGZs with the same SDK and boot both emulators into MCP. The test uses a disposable IDE image on K25 and a disposable SD0 image on A2560Me. Each `build/mcp-pcm-*/gen*/` directory contains the probe, exact emulator command, console log, and a stereo WAV capture.

K25 allocates an aligned 8 KiB buffer in the SDK's SRAM heap. A2560Me uses an initialized 8 KiB load segment at `$0100_0000`, in CPU-visible DDR3, while its program and heap stay in SRAM. The DDR3 slot belongs to this standalone probe for the test run. A reusable buffer allocator for the interpreter is a separate step.

The probe pushes the 16-byte CPU cache lines covering the buffer before each playback, and gives the Gen2 DDR3 write buffer time to drain. It reports the cache control register it observed. The emulator CPUs execute the cache push instruction with coherent memory, so the test covers instruction execution and DMA visibility of rewritten data. Physical cache coherency requires a board test.

The WAV check compares the left and right PCM samples, confirms a natural one-shot end and five exact wraps to a nonzero loop point after rewriting the buffer, and checks the STOP ramp and trailing silence. The guest must return to the MCP prompt with the voice idle, the DAC status clear, and zero emulator bus errors.

Run `make test-mcp-audio` to verify the BASIC `PLAY` commands. The regression uses the regular `basic.pgz` on each board and checks completion handlers, pause position, stereo and mono WAV playback, packed arrays, continuous PCM across multiple streaming buffer wraps, playlist navigation and automatic advance, and cleanup on stopping or leaving a program. The emulator logs and recordings go under `build/mcp-audio-*/`. The production Gen2 PGZ reserves its 256 KiB PCM buffer in DDR3. Gen1 allocates the SRAM needed for the current sound. Both refill the buffer in halves when streaming.

Run `make test-mcp-mp3` to include the Gen2 MP3 regression. It uses `ffmpeg` with `libmp3lame` to generate its inputs and checks decoded stereo audio, pause and resume, volume, completion, playlist navigation, and decoder release. The Gen1 regression checks that `PLAY MP3` reports the Gen2 requirement.

Some A2560Me emulator builds discard partial MP3 frames when the FPGA FIFO briefly empties. For those builds, apply [the decoder fragment fix](tests/mcp/a2560me-mp3-fragments.patch) in a separate emulator checkout and rebuild it. Run the regression with `A2560_GEN2_BIN=/absolute/path/to/a2560-gen2-emu make test-mcp-mp3` to use that binary with the configured MCP boot ROMs.

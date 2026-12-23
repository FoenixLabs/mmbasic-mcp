<!--page start-->
# 1 | Getting started
MMBasic for Foenix/MCP runs as a PGZ application on the A2560K K25 and the A2560Me. Both builds use the 5.05.05 interpreter and share BASIC syntax, the full-screen editor, and file commands. MCP provides the console, filesystem, and clock tick.

| Target | Reference machine | Firmware used in emulator verification |
|---|---|---|
| **mcp-gen1** | A2560K Gen1 K25, MC68040V at 25 MHz | Foenix/MCP 2.0.26 |
| **mcp-gen2** | A2560Me, MC68LC060 at 66.67 MHz | Foenix/MCP 3.0.180 |

## From multiboot to the BASIC prompt

1. Extract <code>basic.pgz</code> from <code>mmbasic-mcp-gen1.zip</code> for the K25 or <code>mmbasic-mcp-gen2.zip</code> for the A2560Me. Copy it to a FAT volume that MCP can mount.
2. Select **Foenix/MCP** from the multiboot menu.
3. At the MCP prompt, navigate to the directory containing the PGZ and enter <code>basic.pgz</code>. Use separate directories if you keep both builds on one volume.

<div class="flow"><span>Multiboot</span><b>→</b><span>Foenix/MCP</span><b>→</b><span>MMBasic prompt</span></div>

| At the MCP prompt | What opens |
|---|---|
| <code>basic.pgz</code> | The BASIC prompt |
| <code>basic.pgz demo.bas</code> | Runs <code>demo.bas</code> and then displays the BASIC prompt |
| <code>basic.pgz demo.bas one two</code> | Runs the program with <code>demo.bas one two</code> available through <code>MM.CMDLINE$</code> |

At the BASIC <code>&gt;</code> prompt, try these statements one at a time. Type the statements without the prompt character.

~~~basic
PRINT MM.DEVICE$
PRINT MM.VER
PRINT (7 + 5) * 3
QUIT
~~~

<code>MM.DEVICE$</code> returns the port name, <code>MM.VER</code> returns the numeric encoding of the interpreter version, and the arithmetic example prints <code>36</code>. <code>QUIT</code> returns to MCP.

## Build from source

Run <code>make</code> at the project root to build both ports, or specify <code>make mcp-gen1</code> or <code>make mcp-gen2</code>. The build uses the Foenix MCP SDK with GCC 15.2.0, the 68000 instruction set, and software floating point. The default SDK path is <code>~/opt/mcp-sdk-gcc-15.2.0-linux-x86_64</code>. Set <code>SDK=/path/to/sdk</code> to select another installation. Each port writes <code>basic.pgz</code> to its own subdirectory under <code>build/</code>. Its ZIP in <code>build/</code> contains the PGZ and this reference PDF. The build also produces an ELF and linker map for each port.

<!--page launch-arguments-->
# Command-line arguments

At the MCP prompt, put the BASIC program filename immediately after the PGZ name, followed by any arguments the program needs.

~~~
basic.pgz demo.bas input.txt 3
~~~

MMBasic loads and runs <code>demo.bas</code>. <code>MM.CMDLINE$</code> contains <code>demo.bas input.txt 3</code>. The PGZ name is excluded. Both builds use the same syntax.

The MCP shell splits the line into arguments at spaces. MMBasic joins the arguments it receives with single spaces and limits the result to 255 bytes. The shell's own command length also applies. Use a filename without spaces on the supplied MCP shell. Quoting a filename does not make the shell pass it as one argument.

The program receives one read-only string. This example obtains the text after the program filename.

~~~basic
args$ = MM.CMDLINE$
separator = INSTR(args$, " ")
IF separator > 0 THEN PRINT MID$(args$, separator + 1)
~~~

It prints <code>input.txt 3</code> for the example above. Starting the PGZ without arguments gives an empty string. <code>RUN</code> and <code>LOAD</code> preserve the current string. [<code>CHAIN</code>](#chain) supplies an argument string for the next program.

<!--page editor-->
# 2 | Console and full-screen editor
Use the BASIC prompt to execute statements or open the editor. The editor draws source text and syntax colours directly to the Foenix display. A serial terminal can send input through the MCP console.

| Syntax | Action |
|---|---|
| <code>EDIT</code> | Open the current program in memory. |
| <code>EDIT file$</code> | Open a named BASIC or plain-text file. BASIC adds <code>.bas</code> when the filename has no extension. |

## Editor function keys

| Keys | Action |
|---|---|
| F1 or Ctrl+Q | Save and exit. A BASIC file also becomes the current program. |
| F2 or Ctrl+W | Save and run BASIC source. For a plain-text file, save and exit. |
| F3 or Ctrl+R | Find text without regard to case. Enter accepts the previous search. |
| F4 or Ctrl+T | Start marking. In mark mode, F4 or Ctrl+T cuts and F5 or its aliases copy. |
| F5, Ctrl+V, or Ctrl+Y | Paste at the cursor, or copy the selection in mark mode. |
| F6, Ctrl+G, or Shift+F3 | Find the next match. The search wraps at the end of the file. |
| F7, Ctrl+F, or Shift+F4 | Replace the match at the cursor. The replacement also becomes the clipboard. |
| F8 or Shift+F5 | Replace the match at the cursor with the clipboard. |
| F9 or Ctrl+O | Insert a text file at the cursor. Give the full filename with its extension. |
| F10 or Ctrl+B | Export the clipboard, or export the current selection in mark mode. |
| F11 | Show help. Press Esc or F11 to return. |
| F12 or Ctrl+A | Re-indent the BASIC source. |
| Esc or Ctrl+C | Cancel a selection or leave the editor. Press Y to discard unsaved changes. |

## Editing in memory

Type <code>EDIT</code> and enter the following program.

~~~basic
FOR count% = 1 TO 3
PRINT "Line "; count%
NEXT count%
~~~

Press **F12** to indent the loop, then **F2** to apply the edits and print three lines. Use <code>SAVE "demo.bas"</code> at the prompt if you want a disk copy. In-memory edits do not write a program file.

<!--page editor-keys-->
# Navigation, selection and paste

| Keys | Action |
|---|---|
| Left / Ctrl+S, Right / Ctrl+D | Move along the line. |
| Up / Ctrl+E, Down / Ctrl+X | Move between lines. |
| Home / Ctrl+U, End / Ctrl+K | Move to the start or end of the line. Press twice to go to the start or end of the file. |
| Ctrl+Home, Ctrl+End | Go directly to the start or end of the file. |
| Page Up / Ctrl+P, Page Down / Ctrl+L | Move to the top or bottom visible line, then by a page. |
| Shift+Arrow | Start or extend a selection. |
| Insert or Ctrl+N | Toggle between inserting and overwriting characters. |
| Enter, Tab | Insert a newline or spaces up to the next tab stop. |
| Backspace, Delete / Ctrl+] | Remove the previous or next character. In mark mode, Delete removes the selection and keeps the clipboard. |
| Shift+Tab or Ctrl+Z | Remove up to one tab stop's worth of spaces at the cursor. |
| Shift+Delete | At the start of a line, remove its indentation. Elsewhere, delete one character. |

MCP or the terminal must forward the appropriate escape sequence for modified navigation and function keys. The control alternatives work when the terminal forwards the control byte. Some terminals intercept Ctrl+S and Ctrl+Q for flow control. In that case, use the arrow and function keys or disable software flow control. Both supplied MCP ROMs send Shift+Tab as an ordinary Tab. Use Ctrl+Z to remove indentation on the Foenix keyboard. Ctrl+I also sends Tab. Use F8 or Shift+F5 to repeat a replacement. Print Screen supplies no editor input on these ROMs.

For a serial key map, F7 through F12 send <code>ESC [</code> followed by <code>18&#126;</code>, <code>19&#126;</code>, <code>20&#126;</code>, <code>21&#126;</code>, <code>23&#126;</code>, and <code>24&#126;</code>. Serial Shift+Tab sends <code>ESC [ Z</code>.

## Copy or move a block

Move to one end of a block and press **F4**. Move to the other end with the arrows, Page Down, or End. Press **F5** to copy or **F4** to cut. Move the cursor to the destination and press **F5** to insert the block. A clipboard may span many lines and grows with the available memory. It lasts for the current editor session.

The editor checks an entire paste before applying it. If an inserted or joined line would exceed 255 bytes, the editor keeps the draft intact. A terminal that sends bracketed paste can send a multiline block directly, using <code>ESC [ 200 &#126;</code> and <code>ESC [ 201 &#126;</code> as delimiters. Imported files and terminal pastes accept CR, LF, and CRLF and expand tabs using <code>OPTION TAB</code>.

<!--page editor-files-->
# Editing named files

Open a file from the BASIC prompt. If it does not exist, the editor starts with an empty draft and creates the file on save.

~~~basic
EDIT "demo.bas"
~~~

Enter the program below. Press **F2** to save it to disk, make it the current program, and run it.

~~~basic
PRINT "first draft"
PRINT "first draft"
~~~

## Find, replace and format

Open <code>EDIT "demo.bas"</code> again. Press **F3**, enter <code>first draft</code> and press Enter. Press **F7**, enter <code>second draft</code> and press Enter. Press **F6** for the other match and **F8** to reuse the same replacement. An empty F7 replacement deletes the match. Press **F1** to save, then type <code>RUN</code> to check both lines.

**F12** gives multiline BASIC blocks a two-space indent. When the source contains blank lines, press Enter to keep them, N to remove them, or Esc to cancel. It recognises blocks such as <code>IF</code>, <code>FOR</code>, <code>SELECT CASE</code>, and <code>TYPE</code>.

## Import, export and help

To keep a block in a separate file, mark it and press **F10**, then enter <code>block.txt</code>. To use that block in another session, press **F9** and enter <code>block.txt</code>. F10 also exports the clipboard outside mark mode. File inserts and exports use the filename as typed.

**F11** looks for a topic under the cursor in <code>HELP.TXT</code> in the current directory. For example, place <code>&#126;PRINT</code> on a line and write the help text on subsequent lines. The next topic begins on a new line with <code>&#126;</code>. Use the arrows or Page Up and Page Down to scroll. If no topic is available, F11 displays the editor key guide.

<div class="note"><strong>Saving a draft</strong><p>A named save writes a temporary file before replacing the destination. If validation or a disk write fails, the draft stays open so you can correct the problem or export the text. Plain-text files such as <code>notes.txt</code> save without loading or running BASIC. The 255-byte line limit also applies to plain text.</p></div>

<!--page paste-source-->
# Pasting a program at the prompt

| Syntax | Use |
|---|---|
| <code>AUTOSAVE</code> | Paste BASIC source at the prompt. Press Ctrl+Z to finish and replace the program in memory. |
| <code>AUTOSAVE C</code> | Paste source with repeated spacing and apostrophe comments removed outside quoted strings. Blank lines are omitted. |

Use <code>RUN</code> to execute the new program or <code>SAVE</code> to write it to a file. Ctrl+C cancels the paste and keeps the previous in-memory program. A source line can contain up to 255 characters.

<!--page files-->
# 3 | Programs and files
MCP supplies the currently mounted FAT volumes and working directory. Bare filenames are relative to that directory. Use a path appropriate to the target firmware and selected volume when reading or writing elsewhere. Directory name examples in the verification setup include <code>/sd/</code> and <code>/hd/</code> on K25 and <code>/sd0/</code> on A2560Me.

## Program files

| Syntax | Effect |
|---|---|
| <code>FILES [path$]</code> | List the current directory or the directory named by the string expression. |
| <code>LOAD "demo.bas"</code> | Replace program memory with tokenized source. Run it later with <code>RUN</code>. |
| <code>LOAD "demo.bas", R</code> | Load and run the source in one command. |
| <code>RUN ["demo.bas"]</code> | Start the current program or load and run the specified file. |
| <code>SAVE "demo.bas"</code> | Write the current program as text. An existing file of that name is replaced. |
| <code>LIST [ALL]</code>, <code>LIST TYPE [typename]</code> | List the program, with paging by default. <code>LIST TYPE</code> lists [structure definitions](#records). <code>ALL</code> suppresses the page prompt. |
| <code>NEW</code> | Clear the program and runtime state. |

Program filenames are string expressions, so enclose literal paths in quotes. <code>LOAD</code>, <code>RUN</code> with a filename, and <code>SAVE</code> add <code>.bas</code> when the last path component has no dot. Program loading accepts LF, CRLF, and CR line endings. <code>SAVE</code> writes CRLF. Loading tokenizes each line in source order. Saving expands the tokens back to source text and can normalize case and spacing.

~~~basic
APPEND "PRINT 2 + 2"
SAVE "four"
NEW
LOAD "four", R
~~~

The last command prints <code>4</code>. If program tokenization fails while loading a file, the staged text is discarded before the current program is replaced.

## Data-file modes

~~~basic
OPEN filename$ FOR INPUT AS #n
OPEN filename$ FOR OUTPUT AS #n
OPEN filename$ FOR APPEND AS #n
CLOSE #n
~~~

| Mode | Use |
|---|---|
| <code>INPUT</code> | Read an existing file from the beginning. |
| <code>OUTPUT</code> | Create a new file or truncate an existing file before writing. |
| <code>APPEND</code> | Create a file if needed and add new output at its end. |

Use file numbers **1-10** in BASIC. Close an open number before reusing it. Data filenames passed to <code>OPEN</code> retain the supplied extension. The implementation accepts the number with or without <code>#</code> in <code>OPEN</code> and <code>CLOSE</code>. Include <code>#</code> when directing input or output to a file. [UART handles](#uart) use the same file numbers.

<!--page chain-->
# Chaining programs

| Syntax | Purpose |
|---|---|
| <code>CHAIN file$ [, arguments$]</code> | Load and start another BASIC file, keeping the global values and constants. An omitted argument string is empty. |
| <code>MM.CMDLINE$</code> | Read the argument string supplied by <code>CHAIN</code>, up to 255 bytes. |

## Pass globals and one argument string

Use <code>CHAIN</code> at the BASIC prompt or at the top level of a program. Both arguments are string expressions. If the filename has no extension, BASIC adds <code>.bas</code>. The working directory determines where relative paths are resolved. The destination starts at its first statement. It can use the globals immediately.

Save this as <code>PREP.BAS</code>.

~~~basic
OPTION BASE 1
DIM totals%(2) = (8, 13)
CONST reportId% = 7
CHAIN "REPORT", "north wing, summary"
~~~

Save this as <code>REPORT.BAS</code> in the same directory and run <code>PREP.BAS</code> from that directory.

~~~basic
OPTION BASE 1
PRINT reportId%
PRINT totals%(2)
PRINT "["; MM.CMDLINE$; "]"
~~~

The output is 7, 13, and <code>[north wing, summary]</code>. Spaces, commas, and quotes in the argument string arrive as supplied. <code>RUN</code> and <code>LOAD</code> preserve the current value of <code>MM.CMDLINE$</code>.

## Keep data across the transition

Global strings, arrays, records, and constants keep their values. The destination uses the same <code>OPTION BASE</code> for preserved arrays. A record's type and nested types must be declared in the destination with matching names and field definitions. Independent type declarations may appear in a different order.

Local and <code>STATIC</code> variables are released. BASIC closes open files and UARTs, cancels <code>SETTICK</code> handlers, and starts with fresh loop and return stacks and a fresh <code>DATA</code> cursor. Declaration options such as <code>OPTION EXPLICIT</code> use their startup defaults.

## Handle a failed transfer

A load or preparation error leaves the source program, its globals, and its open handles available. Use <code>ON ERROR SKIP</code> if the source should continue after a missing file or incompatible type.

~~~basic
DIM value% = 7
ON ERROR SKIP
CHAIN "MISSING", "retry"
IF MM.ERRNO <> 0 THEN PRINT value%
ON ERROR CLEAR
~~~

If <code>MISSING.BAS</code> is absent, the original program prints 7.

<!--page file-io-->
# Reading and writing records
<code>PRINT #n</code> uses the same formatting as console <code>PRINT</code>, with output redirected to a file. The default line ending is CRLF. A trailing semicolon or comma suppresses the final line break. The comma is a column separator that emits a tab, so include literal commas when producing comma-separated records.

<code>LINE INPUT #n, variable$</code> reads a whole line into a string. <code>INPUT #n, a, b$</code> reads one line and assigns its comma-delimited fields. The variable types determine whether fields are converted to numbers or kept as text. Quoted text fields can contain a comma.

## Write a file and read it back

~~~basic
DIM STRING record

OPEN "readings.txt" FOR OUTPUT AS #1
PRINT #1, "north,14"
PRINT #1, "south,21"
CLOSE #1

OPEN "readings.txt" FOR INPUT AS #1
DO WHILE EOF(#1) = 0
    LINE INPUT #1, record
    PRINT record
LOOP
CLOSE #1
~~~

The program writes and prints two records. <code>EOF(#n)</code> returns <code>0</code> while another byte can be read and <code>-1</code> at end of file. It does not consume the next byte. An unterminated final line can still be read.

<div class="note"><strong>File lifetime</strong><p>Close data files before starting a new run. <code>RUN</code>, program replacement, and <code>QUIT</code> close open BASIC file handles. <code>CLOSE</code> flushes buffered output and is the point to check for a write or close error.</p></div>

## Storage boundaries

| Task | Available interface |
|---|---|
| Open and list FAT storage | MCP mounts media, and BASIC accesses it through <code>FILES</code> and the program and stream commands. |
| Change directories or manage filenames | See [Directory management](#fs-management) for <code>CHDIR</code>, <code>NAME</code>, <code>KILL</code>, and <code>RMDIR</code>. |
| Position in an open file | <code>SEEK</code> sets a one-based byte position on an open stream. See [Directory management and seeking](#fs-management). |
| Diagnose a write failure | Confirm that the volume is mounted and writable. The K25 emulator's SD card was readable but reported as write-protected by the test firmware. The emulated IDE volume at <code>/hd/</code> passed file-creation and readback checks. |


<!--page fs-management-->
# Directory management and file position

| Syntax | Use |
|---|---|
| <code>CHDIR path$</code> | Change the MCP working directory. Relative file paths follow the new directory. |
| <code>MKDIR path$</code> | Create a directory using the C <code>mkdir()</code> interface. Support depends on the MCP firmware. |
| <code>RMDIR path$</code> | Remove an existing empty directory. |
| <code>KILL path$</code> | Delete an existing file. |
| <code>NAME old$ AS new$</code>, <code>RENAME old$ AS new$</code> | Rename a file or directory using the MCP filesystem. |
| <code>COPY source$ TO destination$</code> | Copy bytes to a file, including any zero bytes. A complete copy replaces an existing destination file. |
| <code>SEEK #n, position</code> | Reposition an open file stream. Byte <code>1</code> is the start of the file. |
| <code>CWD$</code> | Return the current MCP path, including the volume. |
| <code>DIR$(pattern$, FILE)</code>, <code>DIR$(pattern$, DIR)</code>, <code>DIR$(pattern$, ALL)</code>, <code>DIR$()</code> | Start a file, directory, or combined search. Use <code>DIR$()</code> for subsequent matches. Results are basenames. An empty string means the search is exhausted. |
| <code>INPUT$(count, #n)</code> | Read up to 255 raw bytes. The result can be shorter at EOF and can contain zero bytes. With <code>#0</code>, read available console keys without waiting. |
| <code>LOC(#n)</code> | Return the one-based byte position, or the count of queued console keys for <code>#0</code>. |
| <code>LOF(#n)</code> | Return the length in bytes without moving the logical position. Buffered writes are flushed first. <code>LOF(#0)</code> returns zero. |

<code>DIR$</code> accepts a path prefix and matches case-insensitively. Use <code>?</code> for one character and <code>&#42;</code> for any number of characters. <code>*.*</code> also matches names without extensions. A new search replaces the previous search.

<code>SEEK</code> clears the end-of-file state of the stream. For an <code>INPUT</code> stream, the next read starts at the requested position. A stream opened for <code>OUTPUT</code> can seek within the bytes written so far. Writes to an <code>APPEND</code> stream still go to the file's end.

~~~basic
OPEN "letters.txt" FOR OUTPUT AS #1
PRINT #1, "abcdef"
CLOSE #1
OPEN "letters.txt" FOR INPUT AS #1
SEEK #1, 4
LINE INPUT #1, part$
CLOSE #1
PRINT part$
~~~

The example prints <code>def</code>. Use relative filenames after <code>CHDIR</code> when working with the supplied MCP firmware.

<div class="note"><strong>Directory creation on the supplied ROMs</strong><p>The BASIC command calls standard C <code>mkdir()</code>. The SDK adapter forwards directory creation to the MCP service. The supplied Gen1 2.0.26 and Gen2 3.0.180 ROMs both returned an error for this service. Create the directory on the host FAT volume or from MCP's shell when available.</p></div>


<!--page file-manager-->
# Two-pane file manager
Use the Foenix display for <code>FM</code>. Both panes show directories on MCP-mounted FAT volumes. The highlighted header identifies the active pane.

| Syntax | Use |
|---|---|
| <code>FM [left$ [, right$]]</code> | Open the file manager as the final statement on a line at the BASIC prompt. Each optional string sets one starting directory. |

## File manager keys

| Key | Action |
|---|---|
| Tab | Switch to the other pane. |
| Left / Ctrl+S, Right / Ctrl+D | Activate the left or right pane. |
| Up / Ctrl+E, Down / Ctrl+X | Move the selection one entry. |
| Page Up / Ctrl+P, Page Down / Ctrl+L | Move the selection by a page. |
| Home / Ctrl+U, End / Ctrl+K | Go to the first or last entry. Ctrl+Home and Ctrl+End also work. |
| Backspace | Go to the parent directory, stopping at the volume root. |
| Enter or F2 | Enter the selected directory or run the selected <code>.BAS</code> file. |
| G | Go to a directory. A relative path starts from the active pane. |
| / | Select the first displayed name that begins with the text you enter. |
| S | Cycle through name, newest first, and extension order. |
| F6 | Refresh both panes. |
| F9 or F | Set the active pane's case-insensitive wildcard filter. |
| F10 or W | Clear the active pane's filter. |
| F4 or E | Open the selected file in <code>EDIT</code>. |
| F5 or Y | Copy the selected file to the other pane. |
| R | Rename the selected entry in its directory. |
| Delete | Remove the selected file or empty directory after confirmation. |
| F11 or K | Make a directory in the active pane. |
| F1, H, or ? | Show the key guide. Use these keys, Esc, or Ctrl+C to return. |
| Esc or Ctrl+C | Close the file manager. In a prompt these keys cancel the prompt. |

The first time you type <code>FM</code>, both panes start in the BASIC working directory. The manager remembers each pane's directory, selection, sort order, and filter until BASIC exits. Relative arguments to the <code>FM</code> command are relative to <code>CWD$</code>. Browsing leaves <code>CWD$</code> unchanged.

<!--page file-manager-usage-->
# File manager workflows

## Browse and filter

If <code>WORK</code> and <code>BACKUP</code> exist under your current directory, open them side by side.

~~~basic
FM "WORK", "BACKUP"
~~~

Press **Left** to activate <code>WORK</code>. Press **F9**, type <code>&#42;.BAS</code>, and press Enter to show BASIC source files. The pattern uses <code>&#42;</code> for any number of characters and <code>?</code> for one character. Directories stay visible. Press **/** and enter a prefix such as <code>REPORT.B</code> to select a matching entry. Use Enter to open it.

**S** changes the active pane's sort order. Directories come first and sort by name. Files can sort by name, by FAT timestamp with newest first, or by extension and then name. The file size column uses bytes. The bottom row above the shortcuts shows the selected entry's timestamp or the last operation's result.

## Copy, rename and delete

1. Select <code>REPORT.BAS</code> on the left and press **F5**. If the file exists on the right, press **Y** to replace it or **N** to keep it. BASIC writes a temporary copy before replacing an existing file.
2. Press **Right**, select the copy, and press **R**. Enter <code>REPORT2.BAS</code>. Rename requires a new name in the same directory.
3. To remove the backup, select <code>REPORT2.BAS</code>, press **Delete**, and press **Y**. FM deletes files and empty directories one at a time.

## Edit and run

Select a file and press **F4** to edit it. **F1** in the editor saves and brings you back to the same panes. **F2** in the editor saves and runs BASIC source. From the file manager, **Enter** on a <code>.BAS</code> file runs it directly. A program that ends or stops with an error returns to the file manager. A program that executes <code>QUIT</code> returns to the MCP shell. Relative paths in a running program use BASIC’s working directory.

<div class="note"><strong>MCP media</strong><p>F11 calls the same <code>mkdir()</code> as BASIC's <code>MKDIR</code>. The supplied Gen1 and Gen2 MCP ROMs return an error for directory creation. The file manager shows the error in its status line. Serial input can control the manager while the panels remain on the Foenix display.</p></div>

<!--page uart-->
# UART ports and serial I/O

Open a serial port with the DOS/Windows form <code>OPEN comspec$ AS #n</code>. File numbers 1–10 are shared with disk files. Each UART can be open once.

| Port | A2560K Gen1 K25 | A2560Me Gen2 |
|---|---|---|
| <code>COM1</code> | MCP serial console | Super I/O 16550 at <code>$FEC023F8</code> |
| <code>COM2</code> | Super I/O 16550 at <code>$FEC022F8</code> | Super I/O 16550 at <code>$FEC022F8</code> |
| <code>COM3</code> | Unavailable | FPGA USB-C UART at <code>$FEC00B00</code> |
| <code>COM4</code> | Unavailable | MCP serial console |

BASIC reserves the MCP console UART for each board. Some Gen2 firmware builds send diagnostics through <code>COM1</code>. <code>COM2</code> and <code>COM3</code> avoid those messages. The FPGA debug link and onboard WizFi UART are separate.

| Settings | Super I/O 16550 | Gen2 COM3 |
|---|---|---|
| <code>baud</code> | An exact divisor of 115200, at least 300. Default 9600. | 115200 by default. 960000 or 921600 selects the FPGA fast mode, which runs at 960000 baud in the documented RTL. |
| <code>data</code>, <code>parity</code>, <code>stop</code> | 5–8 data bits. Parity N, O, E, M or S. One stop bit, 1.5 with 5 data bits, or two with 6–8. Defaults to 8N1. | 8N1 only. |

On either board, send a line on <code>COM2</code> and read any response already buffered.

~~~basic
OPEN "COM2: baud=9600 parity=N data=8 stop=1" AS #1
PRINT #1, "STATUS"
PAUSE 100
IF LOC(#1) > 0 THEN PRINT INPUT$(255, #1);
CLOSE #1
~~~

On Gen2, read a USB-C text line using the default COM3 settings.

~~~basic
OPEN "COM3:" AS #1
LINE INPUT #1, reply$
PRINT reply$
CLOSE #1
~~~

<code>INPUT$</code> returns available bytes without waiting and preserves binary data. <code>LOC</code> counts queued bytes, <code>EOF</code> reports an empty receive buffer, and <code>LOF</code> returns zero. <code>LINE INPUT</code> waits for CR, LF or CRLF. End <code>PRINT #n</code> with a semicolon to send without CRLF. Receive polling fills a 1024-byte buffer per port. Hardware and software flow control are unavailable, so read regularly on a continuous stream.

<!--page runtime-->
# MCP execution and porting

## The bytecode virtual machine

Both MCP ports compile the loaded, tokenized program to in-memory bytecode when execution starts. The VM runs typed expressions, control flow, and routine calls. Common forms of `IF` and `SELECT CASE`, and `KEYDOWN()`, have dedicated instructions. A source-to-bytecode cache speeds up lookups when the VM resumes after a shared command handler.

Keep your programs as BASIC source. Open and edit them with `LOAD` and `EDIT`, inspect them with `LIST`, and save them with `SAVE`. `RUN` prepares the program again. `CHAIN` replaces the running program and builds bytecode for the new source. A write to program memory invalidates the compiled code.

Prompt commands and features delegated to shared command handlers use interpreter paths. `TRACE ON` uses the source interpreter to report line positions. To build the reference interpreter for comparison, use a separate build directory.

```sh
make BUILD_DIR=build/reference MCP_BYTECODE=0
```

## Moving a program from another MMBasic port

The DOS/Windows build in this source tree uses 64-bit integers and double-precision floats by default. Other editions vary. Check the following when bringing a program to MCP.

| Program dependency | What to use on MCP |
|---|---|
| Exact counters and bit masks | `INTEGER` or `%` for signed 32-bit values. Valid shift counts are 0 through 31. |
| Fractional work | `FLOAT` or `!` for IEEE 754 binary32, about seven significant decimal digits. Unsuffixed variables default to `FLOAT`. |
| File layouts and memory offsets | Numeric elements occupy four bytes. Use `SINGLE` for a four-byte float field and specify the byte order expected by the file. |
| Byte buffers and packed audio | Each `LONGSTRING` payload element holds four bytes. Each `PLAY ARRAY` element packs two signed 16-bit samples. |

Names are case-insensitive. A period selects a record member. Give a variable and its parameter matching explicit types when a routine must update its caller's value. See [binary conversion](#binary), [language limits](#limits), and [cross-port compatibility](#compatibility) for more details.

<!--page language-->
# 4 | Source and data types
A BASIC source line can begin with an optional line number and label. The colon after a label declares a target. Elsewhere a colon separates statements. Use an apostrophe to start a comment outside a quoted string, or start a statement with <code>REM</code>.

~~~text
[line-number] [label:] statement [ : statement ... ]
~~~

~~~basic
10 REM Demonstrate labels and paired statements
20 subtotal% = 12 : GOTO display
30 END
40 display: PRINT "Total "; subtotal%
~~~

A branch names <code>display</code> without the colon. Program execution follows source order unless a statement redirects it. Names and keywords are case-insensitive. Start variable names with a letter or underscore. Continue with letters, digits, or underscores. A period selects a [structure member](#records). Rename variables from older MCP programs that contain periods, for example from <code>sample.rate</code> to <code>sample_rate</code>.

## Value types and notation

| Type | Suffix | Representation and use |
|---|---|---|
| <code>INTEGER</code> | <code>%</code> | Signed 32-bit whole number from −2,147,483,648 through 2,147,483,647. |
| <code>FLOAT</code> | <code>!</code> | 32-bit IEEE 754 single precision. Unsuffixed variables normally default to this numeric type. |
| <code>STRING</code> | <code>$</code> | Length-counted string, up to 255 bytes. Use quoted literals or functions that return a string. |

An explicit declaration can name a type instead of using the suffix. Both <code>DIM INTEGER total</code> and <code>DIM total AS INTEGER</code> declare an integer. <code>LET</code> is optional for assignment.

~~~basic
DIM INTEGER total
DIM volts AS FLOAT
DIM STRING title
total = &H2A
volts = 1.25E-3
title = "Sample"
PRINT title; " "; total
~~~

| Literal | Interpretation |
|---|---|
| <code>42</code>, <code>0.125</code>, <code>1.25E-3</code> | Decimal whole number, fraction, and scientific notation |
| <code>&H2A</code>, <code>&O52</code>, <code>&B101010</code> | Hexadecimal, octal, and binary forms of 42 |
| <code>"Foenix"</code> | String literal. Use <code>CHR$(34)</code> to build a quotation-mark character into a string. |

<!--page arrays-->
# Declarations, arrays, and options

| Command | Purpose |
|---|---|
| <code>DIM [type] name[(bounds)]</code> | Declare a scalar or allocate an array. The bounds are inclusive. |
| <code>CONST name = expression</code> | Bind a name to a value that cannot be reassigned. |
| <code>LOCAL [type] name</code> | Declare a variable for the active routine call. |
| <code>STATIC [type] name</code> | Keep routine-local state between calls during the current run. |
| <code>ERASE name[, name ...]</code> | Release variables or arrays so they can be declared again. |
| <code>CLEAR</code> | Clear variables while keeping the program in memory. |

The default array base is zero, so <code>DIM INTEGER bins(4)</code> makes five elements, <code>bins(0)</code> through <code>bins(4)</code>. Set <code>OPTION BASE 1</code> before dimensioning arrays to make that declaration allocate four elements. More than one bound makes a multidimensional array. Declare an array before use. See [array bounds and copying](#array-operations) for single-element dimensions, whole-array assignment, and resizing.

~~~basic
OPTION EXPLICIT
OPTION BASE 1
DIM INTEGER row, counts(2, 3)
DIM STRING label$(3) LENGTH 16
counts(2, 3) = 42
label$(1) = "Completed"
PRINT label$(1); " "; counts(2, 3)
~~~

## MCP build options

| Syntax | Effect |
|---|---|
| <code>OPTION BASE 0</code> or <code>OPTION BASE 1</code> | Choose the starting index for arrays. Set it before declaring an array or a structure variable. |
| <code>OPTION EXPLICIT</code> | Require declaration before use. |
| <code>OPTION DEFAULT INTEGER</code>, <code>FLOAT</code>, <code>STRING</code>, or <code>NONE</code> | Choose the type for unsuffixed variables, or require a type with <code>NONE</code>. |
| <code>OPTION CASE LOWER</code>, <code>UPPER</code>, or <code>TITLE</code> | Format keywords and built-in names in listings and saved source. |
| <code>OPTION TAB 2</code>, <code>4</code>, or <code>8</code> | Set tab expansion for the console, editor, and text loading. |

<code>RUN</code> resets the runtime array base and declaration defaults. Put the options your program needs at the top of its source. Listing case and tab width are session settings and are not saved across MCP launches.

<!--page array-operations-->
# Array bounds and whole-array assignment

| Syntax | Purpose |
|---|---|
| <code>DIM name(base)</code> | Declare a one-element array with the subscript set to the current array base. Any dimension can have one element. |
| <code>BOUND(array() [, dimension])</code> | Return an inclusive upper bound. The default dimension is 1. Use dimension 0 to get the array base. |
| <code>[LET] destination() = source()</code> | Copy all elements into an existing array with the same element type and count. |
| <code>REDIM [PRESERVE] array(bounds) [, array(bounds) ...]</code> | Resize existing arrays. <code>PRESERVE</code> retains values that fit and changes only the last bound. |

## Declare one element and read a bound

An upper bound equal to the array base gives one element. Under base 0 use <code>DIM value%(0)</code>. Under base 1 use <code>DIM value%(1)</code>. Give every bound when declaring a multidimensional array, even for dimensions with a single valid subscript.

~~~basic
OPTION BASE 0
DIM count%(0) = (42)
DIM column%(0, 2) = (5, 6, 7)
PRINT count%(0)
PRINT BOUND(column%(), 1)
PRINT BOUND(column%(), 2)
~~~

This prints 42, 0, and 2. <code>column%(0, 1)</code> is 6. An attempt to use first subscript 1 is out of bounds. With base 1, <code>DIM column%(1, 3)</code> gives the same number of elements. Set the base before declaring arrays. <code>BOUND</code> reports an error if the requested dimension is absent.

## Copy a whole array

Put empty parentheses on both sides. Declare both arrays first. The element counts and types must match. For strings, the declared <code>LENGTH</code> must also match. For records, both arrays need the same user-defined type. Shapes can differ because the copy follows storage order, with the first subscript varying fastest.

~~~basic
OPTION BASE 0
DIM samples%(3) = (10, 20, 30, 40)
DIM grid%(1, 1)
grid%() = samples%()
samples%(0) = 99
PRINT grid%(0, 0)
PRINT grid%(0, 1)
~~~

This prints 10 and 30. Changing the source afterward leaves the copied values intact. The same syntax works with a routine's whole-array parameter and updates the caller's destination.

<!--page array-resizing-->
# Resizing arrays with REDIM

## Grow or shrink the final dimension

Use <code>REDIM PRESERVE</code> to keep existing elements whose subscripts still fit. BASIC initialises newly allocated numeric elements to zero and strings to empty. If you shrink and later grow an array, the removed elements return as empty or zero values. The type and string <code>LENGTH</code> stay the same.

~~~basic
OPTION BASE 0
DIM labels$(1) LENGTH 8 = ("start", "tail")
REDIM PRESERVE labels$(BOUND(labels$()) + 2)
PRINT BOUND(labels$())
PRINT labels$(1)
REDIM PRESERVE labels$(0)
REDIM PRESERVE labels$(2)
PRINT labels$(0)
PRINT LEN(labels$(1))
~~~

This prints 3, <code>tail</code>, <code>start</code>, and 0. Bound expressions can read the old array through <code>BOUND()</code>.

## Resize several arrays or start with a cleared shape

Separate targets with commas. With <code>PRESERVE</code>, the number of dimensions and all earlier bounds stay fixed on each target. Plain <code>REDIM</code> clears the data and can also change the shape.

~~~basic
OPTION BASE 0
DIM readings!(1, 0) = (1.25, 2.5)
DIM order%(0) = (5)
REDIM PRESERVE readings!(1, 3), order%(2)
PRINT readings!(1, 0)
PRINT readings!(0, 3)
PRINT order%(0)
REDIM readings!(0, 2)
PRINT readings!(0, 0)
~~~

This prints 2.5, 0, 5, and 0. Resize an owning global or <code>LOCAL</code> array. Routine parameters and <code>STATIC</code> names are references. The owner cannot resize while a live reference or a <code>FOR</code> counter uses its storage.

BASIC evaluates all the bounds before it resizes any array in the list. A changed storage size needs room for both the old and new storage until the command succeeds. If validation or allocation fails, the resize leaves every target's dimensions and data intact.

<!--page sort-->
# Sorting arrays

| Syntax | Purpose |
|---|---|
| <code>SORT array() [, index%()] [, flags] [, start] [, count]</code> | Sort a one-dimensional integer, floating-point, or string array in place. |
| <code>index%()</code> | Fill a separate integer array of the same size with each element's original BASIC subscript. |
| <code>flags</code> | Add 1 for descending order, 2 to ignore ASCII letter case, and 4 to place empty strings last. The default is 0. |
| <code>start</code>, <code>count</code> | Choose the first subscript and how many elements to sort. The default is the entire array from <code>OPTION BASE</code>. |

## Keep a map back to the original rows

Pass the whole array with empty parentheses. Equal keys keep their original relative order. Use the index array to look up values in a companion array. When sorting a range, the index array records the original subscript for every entry, including those outside the range.

~~~basic
OPTION BASE 1
DIM scores%(4) = (18, 7, 18, 11)
DIM source%(4)
SORT scores%(), source%()
FOR row% = 1 TO 4
  PRINT scores%(row%); " from "; source%(row%)
NEXT
~~~

The scores are 7, 11, 18, 18. The corresponding source subscripts are 2, 4, 1, 3. The two scores of 18 keep their original order.

## Sort a range or use string flags

Use adjacent commas to omit an argument before one you supply. For example, <code>SORT values%(),,,2,5</code> sorts five elements beginning at subscript 2. If you omit the count, sorting continues to the array's upper bound. Subscripts are based on <code>OPTION BASE</code>.

~~~basic
DIM names$(3) LENGTH 12
names$(1) = "Ada"
names$(2) = ""
names$(3) = "grace"
SORT names$(),,7
PRINT names$(1)
PRINT names$(2)
PRINT LEN(names$(3))
~~~

With the same base of 1, this lists <code>grace</code>, <code>Ada</code>, and <code>0</code>. Flag 7 combines descending order, case folding, and empty strings last. String comparisons use the full stored length, including any zero bytes. Floating-point NaNs sort after ordered values. Sorting uses four scratch bytes per element in the range. If allocation fails, both arrays keep their original contents.

<!--page expressions-->
# Expressions and precedence
Parentheses make grouping explicit. The table is ordered from tighter to looser binding. The comparisons return <code>1</code> when true and <code>0</code> when false. Conditions treat zero as false and nonzero as true.

| Group | Operators | Meaning |
|---|---|---|
| Prefix | <code>-</code>, <code>NOT</code> | Negate the following value, or test it for zero. Use <code>NOT (x = y)</code> to negate the comparison as a whole. |
| Power | <code>^</code> | Exponentiation. Parenthesize the base to make the placement of a minus sign unambiguous. |
| Multiplicative | <code>&#42;</code>, <code>/</code>, <code>\</code>, <code>MOD</code> | Multiply, floating division, integer division, and integer remainder. Integer division truncates the quotient toward zero. |
| Additive | <code>+</code>, <code>-</code> | Add or subtract numbers. <code>+</code> also concatenates two strings. |
| Shifts | <code>&lt;&lt;</code>, <code>&gt;&gt;</code> | Shift a 32-bit integer left or right. Right shifts fill with zero bits. Use a shift count from 0 to 31. |
| Relational | <code>&lt;&gt;</code>, <code>&lt;</code>, <code>&gt;</code>, <code>&lt;=</code>, <code>&gt;=</code> | Compare two numbers or two strings. <code>=&lt;</code> and <code>=&gt;</code> are accepted aliases. |
| Equality | <code>=</code> | Test equality in an expression. It also separates the target from the value in an assignment statement. |
| Bitwise | <code>AND</code>, <code>OR</code>, <code>XOR</code> | Combine integer bits. These operators share a precedence level. Parentheses improve readability in mixed conditions. |

Integer operands can yield integer results. Mixing an integer with a float generally promotes numeric arithmetic to floating point. <code>/</code> is floating division even when both operands are whole numbers. Convert explicitly with <code>STR$</code> or <code>VAL</code> when changing between string and numeric representations.

~~~basic
PRINT 7 / 2
PRINT 7 \ 2
PRINT 7 MOD 2
PRINT (&H80 >> 3)
PRINT ("north" + "-west")
~~~

These print <code>3.5</code>, <code>3</code>, <code>1</code>, <code>16</code>, and <code>north-west</code> respectively. Integer addition, subtraction, multiplication, negation and nonnegative powers wrap at 32 bits. An out-of-range integer quotient raises an error.

<div class="note"><strong>Boolean conditions</strong><p>Use explicit comparisons on either side of <code>AND</code> or <code>OR</code> when combining Boolean tests. These operators work on evaluated integer values, so a preceding test cannot be used to guard an unsafe expression on the right-hand side.</p></div>

<!--page records-->
# User-defined types

| Syntax | Purpose |
|---|---|
| <code>TYPE typename</code> … <code>END TYPE</code> | Define a named record with one member declaration per line. |
| <code>member[(bounds)] AS datatype</code> | Define a member of type <code>INTEGER</code>, <code>FLOAT</code>, <code>STRING [LENGTH n]</code>, or an earlier user-defined type. |
| <code>DIM name[(bounds)] AS typename [= (values)]</code> | Allocate one record or an array of records. The optional list fills scalar members and member arrays in declaration order. |
| <code>LOCAL name AS typename</code>, <code>STATIC name AS typename</code> | Declare a record for a routine call or retain it between calls. |
| <code>record.member</code>, <code>records(i).member(j)</code> | Read or write a member using its declared type. |
| <code>destination = source</code> | Copy one record into another record of the same type. |
| <code>LIST TYPE [typename]</code> | List all record definitions or one named definition, with offsets and sizes in bytes. |

## Define, initialise, and copy a record

Put <code>TYPE</code> blocks in program source. BASIC reads the definitions before the first statement runs. Each new record starts with zero numeric values and empty strings. Use <code>LENGTH</code> for a shorter string capacity. The default is 255 bytes. Member types come from the definition, so use member names without <code>$</code>, <code>%</code>, or <code>!</code>.

~~~basic
TYPE Reading
  id AS INTEGER
  volts AS FLOAT
  label AS STRING LENGTH 12
END TYPE

DIM first AS Reading = (1, 3.25, "input")
DIM snapshot AS Reading
snapshot = first
INC first.id
PRINT snapshot.id; " "; first.id
PRINT snapshot.label; " "; snapshot.volts
~~~

The first line prints <code>1 2</code> with BASIC's numeric spacing. The copy has its own storage, so its ID stays at 1. The second line shows <code>input</code> and 3.25. At the prompt, enter <code>LIST TYPE Reading</code> to inspect the definition or <code>LIST TYPE</code> to see all types. Listings include each member's byte offset and the record's total size.

<!--page record-arrays-->
# Nested records, arrays, and routines

## Index a record or member array

A member can use an earlier record type. Write each array subscript immediately after its name. Member bounds are decimal literals, and the bounds include the upper index. Set <code>OPTION BASE</code> before declaring records.

~~~basic
OPTION BASE 1
TYPE Position
  x AS INTEGER
  y AS INTEGER
END TYPE
TYPE Sample
  location AS Position
  volts(3) AS FLOAT
END TYPE

DIM samples(2) AS Sample
samples(1).location.x = 8
samples(1).volts(3) = 3.25
samples(2) = samples(1)
PRINT samples(2).location.x; " "; samples(2).volts(3)
~~~

This prints 8 and 3.25. Assign members individually for a type with nested records. Initializer lists work for types whose members are integers, floats, strings, or arrays of those types.

## Pass and return a record

A typed parameter refers to its caller's record. Changes in the routine are visible to the caller. For a parameter declared as <code>items() AS Typename</code>, pass the whole record array as <code>items()</code>. Use the same <code>AS Typename</code> syntax to declare a function result and assign the call directly to a record of that type.

~~~basic
TYPE CounterState
  count AS INTEGER
END TYPE
DIM state AS CounterState
state = StartCount(10)
Advance state
PRINT state.count

FUNCTION StartCount(start AS INTEGER) AS CounterState
  StartCount.count = start
END FUNCTION

SUB Advance(value AS CounterState)
  INC value.count
END SUB
~~~

This prints 11. Use <code>LOCAL state AS CounterState</code> for a fresh record on every call or <code>STATIC state AS CounterState</code> to keep its contents between calls. There are up to 32 types per program and 32 members per type. Use [whole-array assignment](#array-operations) to copy arrays of the same record type. Use typed parameters to pass record arrays to routines. The CMM2 <code>STRUCT</code> file command and <code>STRUCT()</code> query are outside this backport.

<!--page control-->
# 5 | Decisions and loops

## IF and SELECT CASE

Use <code>IF expression THEN statement</code> for a single conditional action. Add <code>ELSE statement</code> for a second action. For a multiline block, place the body after a line ending in <code>THEN</code>, and finish it with <code>ENDIF</code> or <code>END IF</code>.

~~~basic
DIM INTEGER samples = 7
IF samples = 0 THEN
    PRINT "No readings"
ELSEIF samples < 5 THEN
    PRINT "Small batch"
ELSE
    PRINT "Ready to process"
ENDIF

SELECT CASE samples
    CASE 0
        PRINT "Empty"
    CASE 1 TO 9
        PRINT "One-digit count"
    CASE ELSE
        PRINT "Larger batch"
END SELECT
~~~

<code>SELECT CASE</code> evaluates one tested value. Case arms can supply a single value, a list, a range, or a comparison using an operator. <code>CASE ELSE</code> handles values that matched no earlier arm.

## Repetition

| Form | Test or advance point |
|---|---|
| <code>FOR i = first TO last [STEP increment]</code> … <code>NEXT [i]</code> | The counter advances at <code>NEXT</code>. The default step is one. Supply a negative step for descending loops. |
| <code>DO WHILE condition</code> … <code>LOOP</code> | Test before entering and before later iterations. |
| <code>DO</code> … <code>LOOP WHILE condition</code> | Test after the body. Repeat while the condition is true. |
| <code>DO</code> … <code>LOOP UNTIL condition</code> | Test after the body. Repeat until the condition becomes true. |
| <code>DO</code> … <code>LOOP</code> | Repeat until the program branches or leaves the loop. |
| <code>WHILE condition</code> … <code>WEND</code> | Alternate spelling for a pre-test loop. |

<code>EXIT FOR</code> leaves the active counted loop. <code>EXIT DO</code> and its alias <code>EXIT</code> leave the active conditional loop. <code>CONTINUE FOR</code> and <code>CONTINUE DO</code> advance the corresponding active loop.

<!--page routines-->
# Branches, subroutines, and functions

## Branch targets

| Statement | Behavior |
|---|---|
| <code>GOTO target</code> | Transfer execution to a label or line number. |
| <code>GOSUB target</code> | Branch to a label or line number and remember where to return. |
| <code>RETURN</code> | Resume after a <code>GOSUB</code>, or leave an active <code>SUB</code>. |
| <code>ON n GOTO a, b, …</code> | Select a branch using a one-based position. Zero or a position above the list falls through. |
| <code>ON n GOSUB a, b, …</code> | Select a subroutine using the same indexing rule. |

Put <code>END</code> before label-based subroutines that would otherwise be reached in source order. <code>END</code> returns to the BASIC prompt. <code>QUIT</code> returns to MCP.

## Named routines

Declare a <code>SUB</code> to add a named statement and a <code>FUNCTION</code> to add a named expression. Define them at program level. Normal execution skips the definition bodies. Assign a value to the function's own name to return a value.

~~~basic
DIM INTEGER total = 36
ShowPair total, Twice%(total)
END

SUB ShowPair(original%, doubled%)
    PRINT original%; " becomes "; doubled%
END SUB

FUNCTION Twice%(value%)
    Twice% = value% * 2
END FUNCTION
~~~

Subroutine arguments can be supplied with or without parentheses. Function calls in expressions use parentheses. A writable variable supplied directly can be passed by reference when its type matches the parameter, so assigning the parameter may change the caller's value. An expression such as <code>value% + 0</code> passes a computed value. Missing scalar arguments default to zero or an empty string. Formal parameter types can also use <code>AS</code> declarations.

Use <code>LOCAL</code> for per-call scratch variables and <code>STATIC</code> for values to retain between calls. A whole array can be passed to a matching empty-parentheses array parameter, with matching element types. <code>EXIT SUB</code> and <code>EXIT FUNCTION</code> return early.

<!--page data-errors-->
# Embedded data and error recovery

## DATA, READ, and RESTORE

<code>DATA</code> embeds literal fields in the program. <code>READ</code> assigns successive fields to typed variables. <code>RESTORE</code> restarts at the first data item. Supply a label or a line number to restart from that part of the program.

~~~basic
DIM STRING region
DIM INTEGER count
READ region, count
PRINT region; " "; count
RESTORE
READ region, count
PRINT region; " "; count
END

DATA "north", 14
DATA "south", 21
~~~

The program prints <code>north 14</code> twice, with BASIC’s numeric spacing. Requesting more fields than remain raises an error. Use a separate <code>RESTORE</code> when rereading the same dataset.

## Errors and tracing

| Statement | Effect |
|---|---|
| <code>ERROR ["message"]</code> | Raise an interpreter error and optionally attach a message. |
| <code>ON ERROR ABORT</code> | Return to the prompt when an error occurs. This is the normal behavior. |
| <code>ON ERROR IGNORE</code> | Keep executing after errors until the policy is changed. |
| <code>ON ERROR SKIP [n]</code> | Suppress errors for the next statement, or for the next <code>n</code> statements. |
| <code>ON ERROR CLEAR</code> | Clear <code>MM.ERRNO</code> and <code>MM.ERRMSG$</code> without changing the handling policy. |
| <code>TRACE ON</code>, <code>TRACE OFF</code> | Enable or disable statement tracing. <code>TRON</code> and <code>TROFF</code> are aliases. |
| <code>TRACE LIST [n]</code> | List recent trace locations. |
| <code>CONTINUE</code> | Resume from a saved stop point when the interpreter has one. |

~~~basic
ON ERROR IGNORE
ERROR "Example diagnostic"
IF MM.ERRNO <> 0 THEN PRINT MM.ERRMSG$
ON ERROR CLEAR
ON ERROR ABORT
~~~

The demonstration prints the error message and restores the default error policy. Use Ctrl+C to interrupt BASIC execution at the console. If the program stopped on a source error, <code>EDIT</code> can open near the reported location when the interpreter has recorded it.

<!--page commands-->
# 6 | Command reference
Brackets mark optional parts and an ellipsis indicates repetition. A suffix such as <code>$</code> in an argument name indicates which type the command expects. BASIC keywords appear in uppercase in syntax descriptions.

## Program and session commands

| Syntax | Use |
|---|---|
| <code>APPEND line$</code> | Append one source line to the current program while at the prompt. |
| <code>CLEAR</code> | Clear variables without removing the program. |
| <code>CONTINUE</code> | Resume from a saved stop point. The loop variants are in the control-flow table. |
| <code>EDIT [file$]</code> | Edit the current program or a named text file on the Foenix display. See [Editing keys](#editor). |
| <code>END</code> | Stop the current BASIC program and return to its prompt. |
| <code>LIST [ALL]</code> | Print the current program. <code>ALL</code> suppresses paging. |
| <code>LOAD path$ [, R]</code> | Load source from a file at the prompt. Add <code>, R</code> to run it. |
| <code>MEMORY</code> | Report program, variable, and BASIC heap usage. |
| <code>NEW</code> | Clear program memory and runtime state. |
| <code>OPTION setting</code> | Control array base, declarations, listing case, or tab width. See [options](#arrays). |
| <code>QUIT</code> | Close BASIC files and return to the MCP shell. |
| <code>REM text</code> | Introduce a source comment. An apostrophe is the shorthand form. |
| <code>RUN [path$]</code> | Clear runtime state and start the current program, or load and run a source file. |
| <code>SAVE path$</code> | Save the current program as a text file. |

## File and console commands

| Syntax | Use |
|---|---|
| <code>CLOSE #n [, #n ...]</code> | Close one or more BASIC file numbers. |
| <code>CLS [colour]</code> | Clear the MCP text console and move the cursor to the top left. Optional background palette index <code>0</code>-<code>15</code>. |
| <code>FILES [path$]</code> | List files and directories on an MCP-mounted volume. |
| <code>INPUT [prompt,] variable [, …]</code> | Read comma-separated fields from the console. With a literal prompt, <code>;</code> adds a question mark after it. |
| <code>INPUT #n, variable [, …]</code> | Read a line of comma-separated fields from an open input file. |
| <code>LINE INPUT [prompt,] variable$</code> | Read a whole console line into a string. |
| <code>LINE INPUT #n, variable$</code> | Read a whole line from a file. |
| <code>OPEN path$ FOR mode AS #n</code> | Open a data file as <code>INPUT</code>, <code>OUTPUT</code>, or <code>APPEND</code>. |
| <code>PRINT [#n,] [expression …]</code> | Display or write values. Use <code>?</code> as a shorthand for <code>PRINT</code>. |

<!--page command-flow-->
# Control-flow commands

| Syntax | Use |
|---|---|
| <code>IF condition THEN statement [ELSE statement]</code> | Execute a statement conditionally on one line. |
| <code>IF condition THEN</code> | Begin a multiline conditional. |
| <code>ELSEIF condition THEN</code>, <code>ELSE IF …</code> | Supply a further conditional arm of a multiline <code>IF</code>. |
| <code>ELSE</code> | Supply the fallback arm of an <code>IF</code>. |
| <code>ENDIF</code>, <code>END IF</code> | Close a multiline <code>IF</code>. |
| <code>SELECT CASE expression</code> | Begin a selection block based on a single value. |
| <code>CASE match [, match …]</code> | Match a value, range, list entry, or comparison. Example <code>CASE IS &gt; 100</code>. |
| <code>CASE ELSE</code> | Supply the fallback when no other case matches. |
| <code>END SELECT</code> | Close a selection block. |
| <code>FOR counter = start TO finish [STEP n]</code> | Begin a counted loop. |
| <code>NEXT [counter [, counter …]]</code> | Advance one or more counted loops. When nesting explicitly, name the innermost counter first. |
| <code>EXIT FOR</code> | Leave the active <code>FOR</code> loop. |
| <code>CONTINUE FOR</code> | Continue at the corresponding <code>NEXT</code>. |
| <code>DO [WHILE condition]</code> | Start a loop, optionally testing before entry. |
| <code>LOOP [WHILE condition]</code>, <code>LOOP [UNTIL condition]</code> | End a <code>DO</code> body. Use a trailing test with a plain <code>DO</code>. |
| <code>WHILE condition</code>, <code>WEND</code> | Open and close a pre-test loop. |
| <code>EXIT DO</code>, <code>EXIT</code> | Leave the active <code>DO</code> or <code>WHILE</code> loop. |
| <code>CONTINUE DO</code> | Continue at the end of the active conditional loop. |
| <code>GOTO target</code> | Jump to a line number or label. |
| <code>GOSUB target</code> | Call a label- or number-based routine. |
| <code>RETURN</code> | Return from <code>GOSUB</code> or a named subroutine. |
| <code>ON index GOTO target [, …]</code> | Branch by a one-based index into the target list. |
| <code>ON index GOSUB target [, …]</code> | Call by a one-based index into the target list. |

<!--page command-data-->
# Data, routines, diagnostics, and timing

| Syntax | Use |
|---|---|
| <code>CONST name = value [, …]</code> | Declare named constants. |
| <code>DATA item [, item …]</code> | Supply literal values for <code>READ</code>. |
| <code>DIM [type] name[(bounds)] [, …]</code> | Declare scalars or arrays. <code>AS type</code> can annotate a name. String declarations can specify <code>LENGTH n</code>. |
| <code>ERASE name [, …]</code> | Remove named variables or arrays and free their storage. |
| <code>LET name = expression</code> | Assign to a variable or array element. <code>LET</code> can be omitted. |
| <code>LOCAL [type] name [, …]</code> | Declare variables scoped to the active call. |
| <code>READ variable [, …]</code> | Consume fields from the program's <code>DATA</code> stream. |
| <code>RESTORE [target]</code> | Reset the position in the <code>DATA</code> stream. |
| <code>STATIC [type] name [, …]</code> | Declare local state retained across calls until runtime state is cleared. |
| <code>SUB name [(parameters)]</code> | Begin a named subroutine definition. |
| <code>END SUB</code>, <code>EXIT SUB</code> | Finish a subroutine normally or return early. <code>EXIT SUB</code> goes inside the definition. |
| <code>FUNCTION name[(parameters)]</code> | Begin a user-defined function. The return variable shares its name. |
| <code>END FUNCTION</code>, <code>EXIT FUNCTION</code> | Return the function value normally or early. |
| <code>ERROR [message$]</code> | Raise a BASIC error. |
| <code>ON ERROR ABORT</code>, <code>IGNORE</code>, <code>SKIP [n]</code>, or <code>CLEAR</code> | Change error recovery or clear the reported error. See [error recovery](#data-errors). |
| <code>TRACE ON</code>, <code>TRACE OFF</code>, <code>TRACE LIST [n]</code> | Control the trace or show recent source locations. |
| <code>TRON</code>, <code>TROFF</code> | Turn tracing on or off. |
| <code>RANDOMIZE seed</code> | Seed the pseudo-random sequence. The seed is a nonnegative integer up to 2,147,483,647. |
| <code>PAUSE milliseconds</code> | Wait using the MCP tick. The interval is limited to 2,147,483,647 ms. |
| <code>TIMER = milliseconds</code> | Set the elapsed timer's current value. This assignment accepts signed 32-bit milliseconds. |

<!--page functions-->
# 7 | Function reference
Names ending in <code>$</code> return strings. Parentheses are part of the call for functions that take arguments. Names such as <code>PI</code> and <code>TIMER</code> can be read directly as expressions.

## Mathematics

| Function | Result |
|---|---|
| <code>ABS(x)</code> | Magnitude of a numeric value. |
| <code>ACOS(x)</code>, <code>ASIN(x)</code> | Inverse cosine and sine in radians, for inputs from -1 through 1. |
| <code>ATN(x)</code> | Inverse tangent in radians. |
| <code>CINT(x)</code> | Convert to an integer using BASIC's numeric coercion. Ordinary fractions round to the nearest integer; floats beyond about ±8.39 million truncate toward zero. |
| <code>COS(x)</code>, <code>SIN(x)</code>, <code>TAN(x)</code> | Trigonometric functions taking radians. |
| <code>DEG(radians)</code>, <code>RAD(degrees)</code> | Convert angle units. |
| <code>EXP(x)</code> | Raise e to the power x. |
| <code>FIX(x)</code> | Discard the fraction, truncating toward zero. |
| <code>INT(x)</code> | Floor to the next integer at or below x. For -2.7, the result is -3. |
| <code>LOG(x)</code> | Natural logarithm. Use a positive argument. |
| <code>MAX(a [, b …])</code>, <code>MIN(a [, b …])</code> | Find the largest or smallest numeric argument. For portable results with this implementation, keep inputs within approximately ±3.4 × 10<sup>38</sup>. The result is a float. |
| <code>PI</code> | The constant π. |
| <code>RND</code>, <code>RND()</code> | Next pseudo-random float in the interval from 0 inclusive to 1 exclusive. <code>RANDOMIZE</code> sets the seed. |
| <code>SGN(x)</code> | Return -1, 0, or 1 according to the sign of x. |
| <code>SQR(x)</code> | Square root of a nonnegative number. |

~~~basic
PRINT INT(-2.7); " "; FIX(-2.7); " "; CINT(-2.7)
PRINT SIN(RAD(30))
RANDOMIZE 42
PRINT RND
~~~

The first line prints <code>-3 -2 -3</code> with BASIC's numeric spacing. The second is approximately <code>0.5</code>. Reusing a seed repeats the pseudo-random sequence on the same build.

<!--page strings-->
# Strings, search, and formatting

| Function | Result |
|---|---|
| <code>ASC(text$)</code> | Byte value of the first character, or 0 for an empty string. |
| <code>CHR$(code)</code> | A one-byte string with the specified value, from 0 through 255. |
| <code>INSTR([start,] text$, search$)</code> | Position of the first case-sensitive match at or after <code>start</code>. Positions begin at 1. Returns 0 when there is no match. |
| <code>LCASE$(text$)</code>, <code>UCASE$(text$)</code> | Lowercase or uppercase form of the text. |
| <code>LEFT$(text$, n)</code>, <code>RIGHT$(text$, n)</code> | Up to <code>n</code> characters from the left or right end. |
| <code>LEN(text$)</code> | Number of bytes in the string. |
| <code>MID$(text$, start [, n])</code> | Substring from a one-based position. Omitting the count takes the remainder; a start past the end returns an empty string. |
| <code>SPACE$(n)</code>, <code>SPC(n)</code> | A string consisting of <code>n</code> spaces. |
| <code>STR$(x [, m [, n [, pad$]]])</code> | Format a number. <code>m</code> gives the minimum pre-decimal width, <code>n</code> controls fractional digits, and the first byte of <code>pad$</code> sets the padding. A negative <code>n</code> requests exponential notation. |
| <code>STRING$(n, value)</code> | Repeat a byte <code>n</code> times. Use a numeric byte value or the first byte of a nonempty string. |
| <code>TAB(column)</code> | Return the spacing that moves a console print to the one-based column. When already past it, begin a new line. |

~~~basic
record$ = "north,14"
separator% = INSTR(record$, ",")
PRINT UCASE$(LEFT$(record$, separator% - 1))
PRINT VAL(MID$(record$, separator% + 1))
PRINT STRING$(12, "-")
~~~

The output is <code>NORTH</code>, <code>14</code>, and a line of 12 dashes. BASIC text processing uses byte positions. When reading comma-separated values with <code>INPUT #</code>, fields are assigned directly by variable type. Use <code>LINE INPUT #</code> and the functions above when the whole record needs custom handling.

<!--page builtins-->
# Conversion, console, and status values

## Conversion and evaluation

| Function | Result |
|---|---|
| <code>BIN$(n [, digits])</code> | Binary representation of an integer. Optional width gives a minimum with leading zeroes. |
| <code>HEX$(n [, digits])</code> | Hexadecimal representation with optional zero padding. |
| <code>OCT$(n [, digits])</code> | Octal representation with optional zero padding. |
| <code>VAL(text$)</code> | Convert numeric text to a value. Recognizes decimal and the <code>&H</code>, <code>&O</code>, and <code>&B</code> prefixes. |
| <code>EVAL(expression$)</code> | Evaluate BASIC expression text and return its numeric or string value. |

## Clearing the console

<code>CLS [colour]</code> clears the MCP console area and homes its cursor. The firmware's status header stays visible. Omit the argument to keep the current background. A palette index from <code>0</code> through <code>15</code> sets the background for the clear and subsequent output, keeping the current foreground. For example, <code>CLS 1 : PRINT "New screen"</code> clears with background index 1, then prints from the top left.

## Read-only values and file status

| Function or value | Result |
|---|---|
| <code>EOF(#n)</code> | End-of-file status for an open input number. Returns -1 at EOF and 0 when more input is available. |
| <code>INKEY$</code> | Next pending console character, or an empty string when no input is ready. |
| <code>MM.CMDLINE$</code> | MCP launch arguments or the current [<code>CHAIN</code>](#chain) argument string, up to 255 bytes. |
| <code>MM.DEVICE$</code> | The port name, <code>mcp-gen1</code> or <code>mcp-gen2</code>. |
| <code>MM.ERRNO</code> | Current interpreter error number. Clear it and the message with <code>ON ERROR CLEAR</code>. |
| <code>MM.ERRMSG$</code> | Message recorded for the interpreter error. The stored message can be shorter than the printed diagnostic. |
| <code>MM.VER</code> | Numeric version encoding. The sign-on banner shows the version as <code>5.05.05</code>. |
| <code>POS</code> | Tracked one-based column for BASIC console output. |
| <code>TIMER</code> | Elapsed timer value in milliseconds. See [MCP timing](#platform). |

~~~basic
PRINT HEX$(&B101010, 4)
PRINT VAL("&H2A")
PRINT EVAL("2 + 3 * 4")
PRINT MM.DEVICE$
~~~

These print <code>002A</code>, <code>42</code>, <code>14</code>, and the build-specific device name.

<!--page binary-data-->
# Binary conversion and checksums

| Function | Result |
|---|---|
| <code>BIN2STR$(type, value [, BIG])</code> | Encode a number as a byte string. The string can contain zero bytes. |
| <code>STR2BIN(type, bytes$ [, BIG])</code> | Decode a byte string of the exact size for its type. |
| <code>OWCRC8(count, byte [, …])</code> | Compute the Dallas/Maxim CRC-8 starting at zero. |
| <code>OWCRC16(count, value [, …])</code> | Compute CRC-16 starting at zero using the low byte of each value. The input range is 0-65535. |

Binary conversions default to little-endian byte order. Use <code>BIG</code> to select big-endian byte order. Types are <code>INT8</code>, <code>INT16</code>, <code>INT32</code>, <code>INT64</code> and their <code>UINT</code> equivalents, plus <code>SINGLE</code> for 32-bit IEEE 754 floating-point values. Decoded integers must fit a signed or unsigned 32-bit word.

The CRC functions process supplied values in software. The count must match the number of values. A single call accepts up to 49 values.

~~~basic
packet$ = BIN2STR$(UINT16, &HABCD, BIG)
PRINT HEX$(ASC(packet$), 2)
PRINT HEX$(STR2BIN(UINT16, packet$, BIG), 4)
~~~

The example prints <code>AB</code> and <code>ABCD</code>.

<!--page longstrings-->
# Long string commands and functions

| Command | Purpose |
|---|---|
| <code>LONGSTRING CLEAR buf%()</code>, <code>LONGSTRING RESIZE buf%(), count</code> | Set the length to 0 or a specified byte count. |
| <code>LONGSTRING LOAD buf%(), count, text$</code>, <code>LONGSTRING APPEND buf%(), text$</code> | Replace the buffer with a prefix of a normal string or append a normal string. |
| <code>LONGSTRING COPY dest%(), src%()</code>, <code>LONGSTRING CONCAT dest%(), src%()</code> | Replace or append from another long string. |
| <code>LONGSTRING LEFT dest%(), src%(), count</code>, <code>LONGSTRING RIGHT dest%(), src%(), count</code> | Copy a prefix or suffix. |
| <code>LONGSTRING MID dest%(), src%(), start [, count]</code> | Copy a slice from a one-based position. The default count reaches the end. |
| <code>LONGSTRING TRIM buf%(), count</code>, <code>LONGSTRING REPLACE buf%(), text$, start</code> | Remove a leading byte count or overwrite bytes at a one-based position. |
| <code>LMID(buf%(), start [, count]) = text$</code> | Replace a span with a normal string, optionally changing the length. |
| <code>LONGSTRING SETBYTE buf%(), index, byte</code> | Store a byte from 0 to 255 at an index that follows <code>OPTION BASE</code>. |
| <code>LONGSTRING LCASE buf%()</code>, <code>LONGSTRING UCASE buf%()</code> | Convert ASCII letters in place. |
| <code>LONGSTRING BASE64 ENCODE src%(), dest%()</code>, <code>LONGSTRING BASE64 DECODE src%(), dest%()</code> | Convert a buffer to or from padded Base64. |
| <code>LONGSTRING PRINT [#n,] buf%() [;]</code> | Write the payload to a console, file, or UART. Suppress the final CRLF with a trailing semicolon. |

| Function | Result |
|---|---|
| <code>LLEN(buf%())</code> | Current payload length in bytes. |
| <code>LGETBYTE(buf%(), index)</code> | Byte from 0 to 255 at an index that follows <code>OPTION BASE</code>. |
| <code>LGETSTR$(buf%(), start, count)</code> | Up to 255 bytes as a normal string, starting at a one-based position. |
| <code>LCOMPARE(left%(), right%())</code> | <code>-1</code>, <code>0</code>, or <code>1</code> according to byte order. |
| <code>LINSTR(buf%(), text$ [, start])</code> | One-based position of a literal byte sequence, or 0 if absent. |
| <code>LINPUT(buf%(), #n, count)</code> | Replace the payload with bytes read from a file, UART, or console and return the number read. |

The [buffer examples](#longstring-use) explain capacity and indexes. The [editing examples](#longstring-edit) cover slicing and Base64. The [I/O examples](#longstring-io) show file and UART transfers.

<!--page longstring-use-->
# Working with long strings

## Allocate and fill a buffer

Declare a one-dimensional integer array. Its first element stores the current length, and each remaining element holds four payload bytes. <code>DIM packet%(256)</code> holds 1,024 payload bytes with <code>OPTION BASE 0</code>. Use <code>DIM packet%(257)</code> for the same capacity with base 1. The largest upper bound is 32,767, so a base-0 array holds up to 131,068 payload bytes, subject to available heap.

<code>LOAD</code> replaces the payload with up to the requested number of bytes from a normal string. <code>APPEND</code> adds all its bytes, including zero bytes. <code>CONCAT</code> appends a long string, and <code>COPY</code> replaces the destination. The destination must already be large enough.

~~~basic
DIM packet%(256), copy%(256)
LONGSTRING LOAD packet%(), 12, "Tag"
LONGSTRING APPEND packet%(), CHR$(0) + CHR$(255)
LONGSTRING COPY copy%(), packet%()
PRINT LLEN(copy%())
PRINT LINSTR(copy%(), CHR$(0))
PRINT LGETBYTE(copy%(), 4)
~~~

With base 0 this prints 5, 4, and 255. <code>SETBYTE</code> and <code>LGETBYTE</code> index all allocated payload bytes using the array base. <code>RESIZE</code> sets the logical length and can expose bytes you set earlier. <code>CLEAR</code> resets the length to zero and retains the underlying bytes. This example replaces the copy with one byte followed by the original five bytes.

~~~basic
LONGSTRING CLEAR copy%()
LONGSTRING SETBYTE copy%(), 0, 65
LONGSTRING RESIZE copy%(), 1
LONGSTRING CONCAT copy%(), packet%()
PRINT LLEN(copy%())
~~~

The result has six bytes and starts with <code>A</code>.

<!--page longstring-edit-->
# Slicing, editing, and encoding buffers

## Slice, edit, and compare

<code>LEFT</code>, <code>RIGHT</code>, and <code>MID</code> write into a long string. They stop at the end of the source. <code>LGETSTR$</code> returns a normal string of up to 255 requested bytes. <code>MID</code>, <code>LGETSTR$</code>, <code>LINSTR</code>, <code>REPLACE</code>, and <code>LMID</code> count positions from 1. <code>TRIM</code> drops a byte count from the front. <code>REPLACE</code> keeps the length. In <code>LMID</code>, use count 0 to insert and <code>""</code> to delete the chosen span.

~~~basic
LONGSTRING LOAD packet%(), 5, "abCde"
LONGSTRING MID copy%(), packet%(), 2, 3
LONGSTRING UCASE copy%()
LMID(copy%(), 2, 1) = "-"
PRINT LGETSTR$(copy%(), 1, 3)
PRINT LCOMPARE(copy%(), packet%())
~~~

This prints <code>B-D</code> and <code>-1</code>. <code>LCOMPARE</code> compares unsigned bytes and treats a matching shorter prefix as smaller. The next example edits the original buffer while leaving <code>copy%()</code> available for encoding.

~~~basic
LONGSTRING RIGHT packet%(), packet%(), 4
LONGSTRING LEFT packet%(), packet%(), 3
LONGSTRING TRIM packet%(), 1
LONGSTRING REPLACE packet%(), "X", 1
LONGSTRING LCASE packet%()
PRINT LGETSTR$(packet%(), 1, 2)
~~~

The result is <code>xd</code>. <code>LCASE</code> lowers ASCII letters.

## Encode and decode Base64

Reserve four encoded bytes for each group of up to three input bytes. Decoding expects padded Base64 with no whitespace. The source and destination may also be the same array.

~~~basic
LONGSTRING BASE64 ENCODE copy%(), packet%()
PRINT LGETSTR$(packet%(), 1, 4)
LONGSTRING BASE64 DECODE packet%(), packet%()
PRINT LGETSTR$(packet%(), 1, 3)
~~~

Using the previous example's <code>B-D</code> buffer, this prints <code>Qi1E</code> and then <code>B-D</code>.

<!--page longstring-io-->
# File and UART transfers with long strings

## Write and read a binary file

Use the standard <code>OPEN</code> and <code>CLOSE</code> commands. A trailing semicolon on <code>LONGSTRING PRINT</code> suppresses CRLF. <code>LINPUT</code> replaces the destination and returns how many bytes it read. At end of file it returns 0 and leaves an empty payload. Check the returned count when reading a fixed-size record.

~~~basic
DIM payload%(256), received%(256)
FOR i% = 0 TO 599
  LONGSTRING APPEND payload%(), CHR$(i% MOD 256)
NEXT
OPEN "packet.bin" FOR OUTPUT AS #1
LONGSTRING PRINT #1, payload%();
CLOSE #1

OPEN "packet.bin" FOR INPUT AS #1
n% = LINPUT(received%(), #1, 1024)
CLOSE #1
PRINT n%
PRINT LCOMPARE(payload%(), received%())
~~~

On a writable volume, the file contains 600 bytes and the program prints 600 and 0. Use a fresh filename if you want to keep an existing file with that name. <code>LINPUT</code> also respects the current file position set by <code>SEEK</code>.

## Poll a UART and echo a packet

Open a [UART](#uart) with the DOS-style settings string. COM2 is available on both ports. A UART read returns up to the requested number of currently available bytes. Poll <code>LOC(#n)</code> when the protocol calls for a complete packet before reading. The count supplied to <code>LINPUT</code> must fit in the destination's capacity.

~~~basic
DIM packet%(128)
OPEN "COM2: baud=9600 parity=N data=8 stop=1" AS #1
PRINT #1, "Ready"
DO WHILE LOC(#1) < 4
  PAUSE 10
LOOP
n% = LINPUT(packet%(), #1, 4)
LONGSTRING PRINT #1, packet%();
CLOSE #1
PRINT n%
~~~

When the serial peer receives <code>Ready</code>, send four bytes. It receives the same four bytes, including any zeros, and the BASIC console prints 4. The platform console is available as <code>#0</code> for nonblocking <code>LINPUT</code>. Its keyboard input follows the same rules as <code>INPUT$()</code>.

<!--page utilities-->
# Utility commands and functions

| Syntax | Use |
|---|---|
| <code>INC variable [, value]</code> | Add a numeric increment (default 1) or append a supplied string. The target can be an array element. String capacity and integer overflow are checked. |
| <code>RENAME old$ AS new$</code> | Rename a file using the same operation as <code>NAME</code>. |
| <code>ATAN2(y, x)</code> | Return the angle in radians, using both signs to determine the quadrant. |
| <code>CHOICE(condition, yes, no)</code> | Evaluate and return the selected expression. A nonzero condition selects <code>yes</code>. |
| <code>FIELD$(text$, n [, delimiters$ [, quotes$]])</code> | Extract a one-based field. Comma is the default delimiter. Quote characters protect delimiters inside quotes and remain in the result. Leading and trailing spaces are removed. Empty and missing fields return an empty string. |
| <code>FORMAT$(number [, format$])</code> | Format a number using one <code>e</code>, <code>E</code>, <code>f</code>, <code>g</code>, or <code>G</code> conversion. The default is <code>%g</code>. Literal text, width, precision, and the flags <code>-</code>, <code>0</code>, <code>+</code>, and space are supported. The output limit is 255 bytes. |
| <code>EPOCH(datetime$)</code>, <code>EPOCH(NOW)</code> | Return signed Unix seconds from 1970-01-01. |
| <code>DATETIME$(epoch)</code>, <code>DATETIME$(NOW)</code> | Return the date and time as <code>DD-MM-YYYY HH:MM:SS</code>. |
| <code>DAY$(date$)</code>, <code>DAY$(NOW)</code> | Return the English weekday name. |
| <code>MM.INFO(query)</code>, <code>MM.INFO$(query)</code> | Query MCP capabilities or filesystem metadata. Both spellings return the value type defined by the query. |

Calendar strings accept day-month-year or four-digit year-month-day. Use hyphens or slashes and, for <code>EPOCH</code>, append a space and a 24-hour <code>HH:MM:SS</code>. Two-digit years use the 2000s. The conversions use signed 32-bit Unix seconds and apply no time-zone offset. For <code>NOW</code>, all three functions read the MCP RTC.

## MM.INFO queries

| Query | Result |
|---|---|
| <code>DEVICE</code>, <code>VERSION</code>, <code>DIRECTORY</code> | Target name, numeric MMBasic version, or current MCP path with a trailing slash. |
| <code>ERRNO</code>, <code>ERRMSG</code> | The interpreter's last error number or message. |
| <code>HRES</code>, <code>VRES</code>, <code>HPOS</code>, <code>VPOS</code>, <code>FONTWIDTH</code>, <code>FONTHEIGHT</code> | Screen, cursor, and glyph measurements in pixels. |
| <code>EXISTS FILE path$</code>, <code>EXISTS DIR path$</code> | 1 when the specified kind of entry exists, or 0 otherwise. |
| <code>FILESIZE path$</code> | Size in bytes, -1 when the entry cannot be found, or -2 for a directory. |

<!--page utility-usage-->
# Using INC, RENAME, and expression utilities

## INC

Use <code>INC variable</code> to add one to a numeric variable. Supply a second argument to choose the increment. Numeric array elements also work. When the target is a string, the second argument supplies the text to append. If the result exceeds the string's declared length, BASIC reports an error and preserves the original value.

~~~basic
count% = 10
INC count%
INC count%, -3
label$ = "PORT"
INC label$, "-" + FORMAT$(count%)
PRINT count%, label$
~~~

The count is 8 and the label is <code>PORT-8</code>. Constants cannot be changed.

## RENAME

Use <code>RENAME old$ AS new$</code> with two path strings. Relative paths are resolved from the current MCP working directory. <code>NAME</code> uses the same operation.

~~~basic
OPEN "draft.txt" FOR OUTPUT AS #1
PRINT #1, "ready"
CLOSE #1
RENAME "draft.txt" AS "ready.txt"
PRINT MM.INFO(EXISTS FILE "ready.txt")
~~~

This prints <code>1</code> after the rename on a writable volume.

## ATAN2 and CHOICE

<code>ATAN2(y, x)</code> returns radians. Use it to find a direction from the origin when either coordinate can be negative. <code>DEG()</code> converts the result to degrees. <code>CHOICE</code> evaluates the condition first and evaluates only the branch it selects. The branch can return an integer, a float or a string.

~~~basic
PRINT DEG(ATAN2(1, -1))
samples% = 0
PRINT CHOICE(samples% > 0, 100 / samples%, "No samples")
~~~

The first line prints <code>135</code>. The second prints <code>No samples</code> without evaluating the division.

## FIELD$ and FORMAT$

<code>FIELD$</code> counts from one and treats each delimiter character separately. Consecutive delimiters create empty fields. Specify a quote character when a field may contain a delimiter. The quote characters stay in the returned text.

~~~basic
q$ = CHR$(34)
line$ = "07;" + q$ + "left;right" + q$ + ";OK"
PRINT FIELD$(line$, 2, ";", q$)
PRINT FORMAT$(24.1, "Voltage %09.3f V")
~~~

The results are <code>"left;right"</code> and <code>Voltage 00024.100 V</code>. The format uses zero padding, a minimum numeric width of nine, and three digits after the decimal point.

<!--page calendar-info-usage-->
# Using calendar functions and MM.INFO

## EPOCH and DATETIME$

Convert a calendar string to a signed Unix timestamp with <code>EPOCH</code>. Pass the timestamp to <code>DATETIME$</code> to get the day-first display form. Arithmetic on the timestamp works across midnight and month boundaries. <code>NOW</code> reads the MCP clock. Set or maintain the RTC in UTC when its readings must match UTC timestamps from elsewhere.

~~~basic
stamp% = EPOCH("2028-02-29 23:59:59")
PRINT DATETIME$(stamp% + 1)
PRINT DATETIME$(-1)
~~~

The results are <code>01-03-2028 00:00:00</code> and <code>31-12-1969 23:59:59</code>.

## DAY$

Pass a date string without the time to <code>DAY$</code>. It returns an English weekday name. The keyword <code>NOW</code> uses the date from the MCP clock.

~~~basic
PRINT DAY$("2028-02-29")
PRINT DAY$(NOW)
~~~

The first result is <code>Tuesday</code>. The second depends on the RTC date.

## MM.INFO and MM.INFO$

Put the query keyword inside the parentheses. File and directory queries also take a path expression after the keyword. Use the returned number to distinguish missing files, directories, and zero-length files. The directory query returns the current MCP working path with a trailing slash.

~~~basic
target$ = "demo.bas"
IF MM.INFO(EXISTS FILE target$) THEN
  PRINT target$; " has"; MM.INFO(FILESIZE target$); " bytes"
ELSE
  PRINT "No file named "; target$
ENDIF

PRINT MM.INFO$(DEVICE)
PRINT MM.INFO$(DIRECTORY)
PRINT MM.INFO(HRES); " by "; MM.INFO(VRES)
~~~

This works on both MCP ports. The device is <code>mcp-gen1</code> or <code>mcp-gen2</code>, and the display values are pixels. Use <code>ERRNO</code> and <code>ERRMSG</code> after <code>ON ERROR SKIP</code> to inspect an error. Use <code>ON ERROR CLEAR</code> to clear those values.

<!--page platform-->
# 8 | Foenix/MCP platform reference

## Console and display

MCP owns console I/O. The editor uses the local block-text screen, with the VICKY channel-B layout on K25 and the corresponding VICKY II layout on A2560Me. Both ports render the program by writing character and colour bytes directly to screen memory. The normal console text and cursor are restored after exiting the editor.

| Editor surface | Address or shape |
|---|---|
| Character plane | <code>$FECA_0000</code> |
| Colour plane | <code>$FECA_8000</code>; foreground in the high nibble, background in the low nibble |
| Text layout | 160-byte row stride. MCP's border reduces the visible part of the grid. |
| Display modes | 1280 × 960 and 1280 × 1024 in MCP block-text mode |

## MCP timing

<code>TIMER</code> and <code>PAUSE</code> use MCP's nominal 60 Hz tick, so time is quantized in increments of about 17 ms. They report or accept milliseconds. This timer measures elapsed time and can be offset by assignment. Read and set calendar time through the [RTC commands](#display-tools).

~~~basic
TIMER = 0
PAUSE 250
PRINT TIMER
~~~

The example measures roughly a quarter-second. Treat the printed value as tick-quantized elapsed time.

## Board interfaces and BASIC exposure

| Interface | A2560K K25 | A2560Me |
|---|---|---|
| Storage | SD and IDE are available through mounted MCP volumes, subject to the firmware and media. | Mounted FAT media are visible through MCP, including SD0 in the verification setup. |
| GPIO | Super I/O GPIO is board-specific. BASIC provides no pin API. | Super I/O GPIO is used by board functions. BASIC provides no pin API. |
| I²C | The boards' internal configuration links are outside the BASIC command set. | FPGA build 84 and later expose the shared system I²C master to the CPU. BASIC leaves the onboard bus to firmware and system software. |
| SPI | SD and keyboard use dedicated links. BASIC accesses storage through MCP. | Dedicated SPI controllers serve SD slots. BASIC accesses mounted volumes through MCP. |

The ports provide a text console, UART I/O, sequential file I/O and [native PCM playback](#sound). K25 uses the BEATRIX sample player with an SRAM buffer. A2560Me uses the GGE sample player with a dedicated DDR3 buffer. PCM playback requires FPGA build 66 or later, and WAV streaming requires build 67 or later. A2560Me alone supports `PLAY MP3` through the VS1053b on FPGA build 70 or later. The [graphics chapter](#graphics) covers GUI drawing, game layers and sprites. Networking, GPIO, I²C, SPI, 1-Wire and pin interrupts are outside the implemented interface.

A2560Me with FPGA build 87 or later provides the Floating Math Block. When detected, BASIC can use it for floating-point addition, subtraction, multiplication, division, square root, sine, and cosine. Gen1 and older Gen2 builds use software. Software also handles exceptional operands and results and trig angles beyond the hardware range of approximately -pi to +pi.


<!--page display-tools-->
# Console colours, fonts, and RTC

| Syntax | Use |
|---|---|
| <code>CURSOR column, row</code> | Move the cursor in the console region. Column and row are zero-based character cells. An out-of-range coordinate leaves the cursor in place. |
| <code>COLOR foreground [, background]</code>, <code>COLOUR foreground [, background]</code> | Set the MCP text palette indexes <code>0</code>-<code>15</code> for subsequent output. Omit the background to preserve it. Use <code>CLS</code> to fill the current console area. |
| <code>DEFINEFONT #n</code> | Begin an embedded text-font definition, with <code>n</code> from 2 to 16. |
| <code>END DEFINEFONT</code> | End the font block. Use a separate line for each delimiter. |
| <code>FONT #n [, 1]</code> | Use a defined 8×16 font in the current program. <code>FONT #1</code> restores the firmware font. The MCP block-text grid uses scale 1. |
| <code>DATE$</code> and <code>DATE$ = value$</code> | Read the RTC date as <code>DD-MM-YYYY</code>, or set it with that format. The setter also accepts slash separators and two-digit years in the 2000s. |
| <code>TIME$</code> and <code>TIME$ = value$</code> | Read or set the 24-hour RTC time. Input accepts an hour alone or <code>HH:MM[:SS]</code>. Omitted fields become zero. |
| <code>MM.HRES</code>, <code>MM.VRES</code> | Physical display width and height in pixels. |
| <code>MM.HPOS</code>, <code>MM.VPOS</code> | Zero-based console cursor offsets in pixels from the console origin. |
| <code>MM.FONTWIDTH</code>, <code>MM.FONTHEIGHT</code> | The console glyph width and height in pixels, 8 and 16. |
| <code>RGB(red, green, blue)</code>, <code>RGB(WHITE)</code> | Return a packed <code>&amp;HRRGGBB</code> value with component inputs from 0 to 255. The named colours are BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, YELLOW, BROWN, GRAY and WHITE. Console commands use 0-15 palette indexes. |

The RTC setters update the system clock.

## Embedded 8×16 text font

The first hexadecimal word contains width, height, first character, and character count, starting at the least significant byte. Following words supply 16 row bytes for each glyph, with the earliest row in the low byte of each word. This example replaces character 65 with a solid 8×16 glyph.

~~~basic
FONT #2
PRINT "A"
FONT #1
END

DEFINEFONT #2
  01411008
  FFFFFFFF FFFFFFFF FFFFFFFF FFFFFFFF
END DEFINEFONT
~~~

Custom definitions replace only their declared character range. Reverting from a custom font uses MCP's screen initialization to restore the built-in glyphs and clears the screen.


<!--page tick-interrupts-->
# Periodic BASIC interrupts

| Syntax | Use |
|---|---|
| <code>SETTICK period, handler [, slot]</code> | Run a handler periodically. The period is in milliseconds, rounded up to an MCP tick. Slots are 1 through 4 and default to 1. |
| <code>SETTICK 0, 0 [, slot]</code> | Disable the timer in the specified slot. |
| <code>IRETURN</code> | Return to the interrupted code from a label or line-number handler. A parameterless <code>SUB</code> also returns normally at <code>END SUB</code>. |

Timers run while a BASIC program is executing. They dispatch between statements and during standalone <code>PAUSE</code> statements. MCP ticks run at about 60 Hz. The runtime skips periods missed while a handler or another statement is busy. Handlers do not interrupt one another.

~~~basic
DIM beats%
SETTICK 100, countBeat
PAUSE 350
SETTICK 0, 0
PRINT beats%
END

SUB countBeat
  beats% = beats% + 1
END SUB
~~~

<!--page memory-access-->
# Memory access with PEEK and POKE

| Syntax | Use |
|---|---|
| <code>POKE BYTE address, value</code> | Write one byte to the supplied guest address. |
| <code>POKE WORD address, value</code> | Write a 32-bit longword at a four-byte-aligned address. |
| <code>POKE INTEGER address, value</code>, <code>POKE FLOAT address, value</code> | Write four bytes at an even address as an integer or a float. |
| <code>POKE VAR variable, byteOffset, value</code> | Write a byte within the storage of a writable scalar or array element. Offsets are zero-based. |
| <code>POKE high, low, value</code> | Write one byte through the legacy high- and low-16-bit address syntax. |
| <code>PEEK(BYTE address)</code>, <code>PEEK(WORD address)</code> | Read an unsigned byte or a 32-bit word as a signed integer. |
| <code>PEEK(INTEGER address)</code>, <code>PEEK(FLOAT address)</code> | Read a signed 32-bit integer or single-precision float. |
| <code>PEEK(high, low)</code> | Read an unsigned byte using the legacy high- and low-16-bit address syntax. |
| <code>PEEK(VAR variable, offset)</code>, <code>PEEK(VARADDR variable)</code> | Read a byte from a scalar or array element, or return its address. Byte zero of a string holds its length. |
| <code>PEEK(PROGMEM, offset)</code> | Read a byte from the tokenized BASIC program buffer. |

Memory access uses big-endian byte order and zero-based offsets. <code>PEEK</code> and <code>POKE</code> require four-byte alignment for `WORD` and even addresses for `INTEGER` and `FLOAT`. Use a mapped address and the access width documented for the target register.

## Reading back a BASIC variable

~~~basic
DIM value%
POKE VAR value%, 7, 42
PRINT PEEK(VAR value%, 3)
PRINT PEEK(INTEGER PEEK(VARADDR value%))
~~~

Both lines print 42. A BASIC integer occupies four bytes, with its least significant byte at offset 3.


<!--page limits-->
# Appendix A | Limits and troubleshooting

| Resource | MCP build configuration |
|---|---|
| Tokenized program memory | 512 KiB, shared by loaded and edited BASIC programs |
| BASIC heap | 512 KiB for arrays, strings, and temporary BASIC storage |
| Variable table | 500 configured slots, including declarations created by active routines |
| Names | Up to 32 characters before the optional type suffix, subject to syntax and reserved names |
| Arrays | Up to eight dimensions, with inclusive upper bounds and an array base of 0 or 1 |
| String value | Up to 255 bytes; declarations can reserve a smaller length |
| Source line | Up to 255 input characters before token and listing checks. Expansion can lower the usable source length for a specific line. |
| BASIC file handles | 10 numbered inputs or outputs |
| Configured control-flow tables | 50 <code>FOR</code> frames, 50 conditional loop frames, 1,000 return-stack entries, and 512 definition slots. Available memory and nesting can impose smaller practical limits. |
| Editor working memory | Source text and its edit buffer require free MCP process memory in addition to the BASIC heap. |

## Quick checks

| Symptom | Check |
|---|---|
| PGZ name is rejected at startup | Confirm that the boot menu selected **Foenix/MCP** and that the PGZ is visible from the MCP working directory. |
| <code>EDIT</code> opens but no editor appears in a serial terminal | Look at the Foenix display. The full-screen editor renders directly to VICKY. |
| Edit or load reports a long line | Split the statement across program lines. The keyboard editor also expands tabs into spaces. |
| Running a program clears variables or closes files | <code>RUN</code> resets runtime state. Put declarations and file opens inside the program. |
| Saving or opening for output fails | Check the volume and its write protection. In the verified K25 setup, the IDE FAT volume was writable. |
| A command from an older example is unknown | Use the command and function tables in this manual to check which language features are present in the MCP build. |

## Emulator coverage

The Gen1 K25 and Gen2 A2560Me builds were verified as PGZ applications launched from Foenix/MCP after multiboot. Tests covered console input, edits, timing, save and reload, file creation and readback, and return to the MCP shell. Both emulators confirmed <code>CLS</code> with normal and bright background indexes, cursor homing, and rejection of an out-of-range index. The Gen2 manual example check also exercised typed arrays, a named function, <code>GOSUB</code>, file EOF, error recovery, bit shifts, and <code>EVAL</code>.


<!--page graphics-hardware-->
# Hardware capabilities and port limits

| Feature | A2560K K25 (Gen1) | A2560Me (Gen2) |
|---|---|---|
| GUI bitmap | VICKY III channel B. Pages in SDRAM. Indexed or RGB565 at 640 × 480. | VICKY II GUI bitmap in DDR3. Indexed or RGB565 at 640 × 480. |
| Game output | VGE fetches from VRAM. Native output at about 60 Hz for 480 lines and 70 Hz for 400 lines. | GGE fetches from DDR3. Native output at about 60 Hz for 480 lines and 70 Hz for 400 lines. Requires FPGA build 60 or later. |
| Game layers in BASIC | One indexed page as the HUD, four native tile layers, four sprite groups. | One indexed page as the HUD, four native tile layers, four of the hardware's eight sprite layers. |
| Tiles | 16 × 16 tiles with horizontal and vertical flip. Map coordinates wrap. | 16 × 16 tiles with horizontal and vertical flip. Map coordinates wrap. |
| Sprite scanlines | 64 sprite slots per group. First 32 of each group on a scanline are visible, subject to VRAM bandwidth. | 32 sprite slots per layer. First 64 across all layers on a scanline are visible. |
| Rectangle operations | K25 GUI blitter for large fills and copies, including zero-key copies. CPU rendering applies when the probe fails. | DDR3 VDMA for large fills and copies, including zero-key copies. CPU rendering applies when the probe fails. |

BASIC uses CPU code for diagonal lines, circles, filled triangles, bitmap glyphs, overlapping copies and flipped blits. The video driver publishes CPU-written ranges before display or DMA reads. For double buffering, draw on the back page and present it with `PAGE FLIP`.

The high-resolution GUI timings, 32-bit GUI pixels, K25 8×8 and 32×32 hardware sprites, Gen2 32×32 hardware tiles, the extra hardware bitmap layers, and independently programmable per-layer palettes are hardware capabilities outside this BASIC interface. The library supplies one shared graphics palette, a fixed game layer order, and the modes listed in the command summary. CMM2 image rotation, warp, 3D, and deferred page-copy forms are outside this implementation.

For a game, draw the HUD on a transparent indexed bitmap, use a tile layer for the background, and stage actor positions with `SPRITE SHOW`. Commit the actors together, and use `LAYER SCROLL` for camera motion. The language uses software rectangle checks to report sprite identities and screen edges. Read the scanline counter with `MM.INFO(SPRITE OVERFLOW)` when a crowded scene drops sprites.

The K25 emulator exercises the CPU path because its GUI blitter registers are stubs. The Gen2 emulator exercises VDMA. Emulator verification covers the drawing and layer output. Physical boards are required to measure memory bandwidth and verify the cache and DMA behaviour on hardware.

<!--page networking-->
# Unified TCP/UDP networking

MMBasic extends its numbered file channels (`#1`–`#10`) so IPv4 TCP and UDP sockets work with standard stream I/O commands (`PRINT #`, `INPUT #`, `LINE INPUT #`, `INPUT$()`, `LOC()`, `EOF()`, `CLOSE #`), supplemented by `ACCEPT()`, `PEER$()`, `ON SOCKET` and `MM.SOCKET%`. On **mcp-gen1 (A2560K)**, sockets run through Foenix/MCP's built-in FELINC stack (MCP 2.1.0+ with LAN9221 Ethernet). Opening a socket starts MCP networking automatically if it is off. On **mcp-gen2 (A2560Me)**, network opens report `Network unavailable`.

| Form | `OPEN` syntax | Role |
|---|---|---|
| TCP client | `OPEN "tcp:<host>:<port>[,TIMEOUT=<ms>][,NONBLOCK]" FOR <mode> AS #n` | Connects to an IPv4 address or hostname. `TIMEOUT` defaults to 10000 ms. `NONBLOCK` returns immediately. |
| TCP server | `OPEN "tcp:[<bind_ip>]:<port>" FOR <mode> AS #n` | Listens on a local TCP port (`"tcp::8080"` binds all interfaces). |
| UDP endpoint | `OPEN "udp:[<host>]:<port>[,LOCAL=<port>][,BROADCAST]" FOR <mode> AS #n` | Sends to `<host>:<port>` (filtering replies to that peer unless overridden) or listens on `<port>` when `<host>` is blank. |

`<mode>` may be `RANDOM`, `INPUT`, or `OUTPUT`; all three open a bidirectional channel.

| Command / Function | TCP listener (`tcp::port`) | TCP stream (client / accepted) | UDP channel (`udp:...`) |
|---|---|---|---|
| `LOC(#n)` | `1` if a client is waiting for `ACCEPT(#n)`, else `0`. | Unread bytes in the receive buffer (`>= 0`). | Byte size of the next queued datagram (`> 0`), or `0`. |
| `EOF(#n)` | Always `0` while open. | `0` while open or connecting; `1` when closed with 0 bytes left or when `NONBLOCK` connect fails/times out. | Always `0` while open. |
| `INPUT$(k, #n)` | Raises error. | Reads up to `k` available bytes immediately (max 255). | Dequeues one datagram, updates `PEER$(#n)`, returns up to `k` bytes (max 255) and discards any remainder. |
| `PRINT #n, ...` | Raises error. | Sends bytes over the TCP stream. | Sends one atomic UDP datagram per statement (end with `;` to omit CRLF). Errors if no peer is set. |
| `INPUT #n` / `LINE INPUT #n` | Raises error. | Reads delimited fields or a line up to LF (stripping optional CR). | Reads from the next incoming datagram and updates `PEER$(#n)`. |
| `CLOSE #n` | Stops listening, releases port immediately, clears `ON SOCKET`. | Closes stream cleanly, clears `ON SOCKET`, frees `#n`. | Releases bound UDP port, clears `ON SOCKET`, frees `#n`. |

<div class="note"><strong>Lifecycle and error handling</strong><p><code>NEW</code>, <code>RUN</code>, <code>END</code>, <code>CLEAR</code>, <code>QUIT</code>, Ctrl+C, and unhandled runtime errors automatically clear all <code>ON SOCKET</code> handlers, close all open sockets, and release bound ports immediately for reuse. Broken writes, timeouts, and unreachable hosts report errors through <code>ON ERROR</code> and <code>MM.ERRNO</code>.</p></div>

<!--page networking-tcp-loops-->
# TCP polling-loop examples

Polling loops check `LOC(#n)` and `EOF(#n)` alongside a short `PAUSE` so programs stay responsive and handle Ctrl+C without blocking on network reads.

## TCP client with timeout and HTTP fetch

~~~basic
ON ERROR SKIP 1
OPEN "tcp:example.com:80,TIMEOUT=3000" FOR RANDOM AS #1
IF MM.ERRNO <> 0 THEN PRINT "Connect failed: "; MM.ERRMSG$ : END
ON ERROR ABORT

PRINT #1, "GET / HTTP/1.0"
PRINT #1, "Host: example.com"
PRINT #1, ""
DO WHILE EOF(#1) = 0
  IF LOC(#1) > 0 THEN PRINT INPUT$(255, #1); ELSE PAUSE 16
LOOP
CLOSE #1
~~~

## Multi-client TCP echo server in a polling loop

~~~basic
DIM INTEGER clients%(10)
OPEN "tcp::9000" FOR RANDOM AS #1
PRINT "TCP echo server on "; PEER$(#1)

DO
  IF LOC(#1) > 0 THEN
    c% = ACCEPT(#1)
    IF c% > 0 THEN
      clients%(c%) = 1
      PRINT "Connected #"; c%; " "; PEER$(#c%)
    ENDIF
  ENDIF
  FOR c% = 2 TO 10
    IF clients%(c%) THEN
      IF LOC(#c%) > 0 THEN
        PRINT #c%, INPUT$(255, #c%);
      ELSEIF EOF(#c%) = 1 THEN
        PRINT "Closed #"; c%
        CLOSE #c% : clients%(c%) = 0
      ENDIF
    ENDIF
  NEXT c%
  PAUSE 16
LOOP
~~~

<!--page networking-udp-->
# UDP polling-loop and broadcast examples

UDP channels are connectionless. Opening `"udp::<port>"` binds a local listening port; each `INPUT$()`, `LINE INPUT #`, or `INPUT #` dequeues one datagram and updates `PEER$(#n)` with the sender's `"ip:port"`. Call `PEER$(#n, sender$)` to aim subsequent `PRINT #n` statements at that peer.

## Multi-peer UDP echo server

~~~basic
OPEN "udp::9001" FOR RANDOM AS #1
PRINT "UDP echo server on port 9001"
DO
  IF LOC(#1) > 0 THEN
    msg$ = INPUT$(255, #1)
    sender$ = PEER$(#1)
    PEER$(#1, sender$)
    PRINT #1, "ECHO:" + msg$;
  ELSE
    PAUSE 16
  ENDIF
LOOP
~~~

Each `PRINT #1, ...;` sends a single atomic UDP datagram without trailing CRLF. If `INPUT$(k, #1)` requests fewer bytes than the datagram length, the remaining bytes of that datagram are discarded.

## Connected UDP and broadcast

Supplying a remote host sets a default destination and filters incoming replies to that peer unless overridden with `PEER$`. Add `,LOCAL=<port>` to bind a fixed local port, or `,BROADCAST` to permit broadcast destinations.

~~~basic
OPEN "udp:192.168.1.50:9000,LOCAL=9005" FOR RANDOM AS #1
PRINT #1, "PING";
DO WHILE LOC(#1) = 0 : PAUSE 16 : LOOP
PRINT "Reply from "; PEER$(#1); ": "; INPUT$(255, #1)
CLOSE #1

OPEN "udp:255.255.255.255:9002,BROADCAST" FOR OUTPUT AS #2
PRINT #2, "DISCOVER";
CLOSE #2
~~~

<!--page networking-events-->
# Event-driven TCP server with ON SOCKET

`ON SOCKET #n, SubName` dispatches a parameterless `SUB` (or label/line number) cooperatively at statement boundaries and during `PAUSE` whenever channel `#n` becomes ready: a pending client on a TCP listener (`LOC(#n) > 0`), unread data or datagrams (`LOC(#n) > 0`), a `NONBLOCK` connect completion or failure, or a TCP disconnect (`EOF(#n) = 1`).

Inside the handler, `MM.SOCKET%` returns the channel number (`1`–`10`) currently being serviced (`0` outside a callback). Interrupts are masked while a handler runs to prevent re-entry and are level-triggered: returning without draining `LOC(#n)` or closing an `EOF(#n) = 1` socket leaves the interrupt eligible to fire again after the next main-program statement.

## Event-driven multi-client TCP server

~~~basic
DIM INTEGER ticks%
OPEN "tcp::9000" FOR RANDOM AS #1
ON SOCKET #1, OnAccept
PRINT "Event-driven server on "; PEER$(#1)

DO
  INC ticks%
  PAUSE 16
LOOP
END

SUB OnAccept
  LOCAL c% = ACCEPT(#MM.SOCKET%)
  IF c% > 0 THEN
    PRINT "Accepted #"; c%; " from "; PEER$(#c%)
    ON SOCKET #c%, OnData
  ENDIF
END SUB

SUB OnData
  LOCAL c% = MM.SOCKET%
  IF LOC(#c%) > 0 THEN PRINT #c%, INPUT$(255, #c%);
  IF EOF(#c%) = 1 THEN
    PRINT "Disconnected #"; c%
    CLOSE #c%
  ENDIF
END SUB
~~~

`CLOSE #c%` automatically clears `#c%`'s handler. Use `ON SOCKET #n, 0` to disable a handler without closing the socket.

<!--page networking-events-client-->
# Event-driven non-blocking client and UDP

Combine `NONBLOCK` with `ON SOCKET` to initiate a TCP connection in the background while the main loop continues updating the display or servicing other channels.

## Non-blocking TCP client with ON SOCKET

~~~basic
DIM INTEGER done%
OPEN "tcp:example.com:80,TIMEOUT=3000,NONBLOCK" FOR RANDOM AS #1
ON SOCKET #1, OnHttp
PRINT "Connecting in background..."

DO WHILE done% = 0
  PAUSE 16
LOOP
CLOSE #1
END

SUB OnHttp
  STATIC INTEGER sent%
  LOCAL c% = MM.SOCKET%
  IF sent% = 0 AND EOF(#c%) = 0 THEN
    PRINT #c%, "GET / HTTP/1.0"
    PRINT #c%, "Host: example.com"
    PRINT #c%, ""
    sent% = 1
  ENDIF
  IF LOC(#c%) > 0 THEN PRINT INPUT$(255, #c%);
  IF EOF(#c%) = 1 THEN done% = 1
END SUB
~~~

## Event-driven UDP listener

~~~basic
OPEN "udp::9001" FOR RANDOM AS #1
ON SOCKET #1, OnDatagram
DO
  PAUSE 16
LOOP
END

SUB OnDatagram
  LOCAL ch% = MM.SOCKET%
  IF LOC(#ch%) > 0 THEN
    LOCAL payload$ = INPUT$(255, #ch%)
    PEER$(#ch%, PEER$(#ch%))
    PRINT #ch%, "ACK:" + payload$;
  ENDIF
END SUB
~~~

<!--page provenance-->
# Appendix B | References and revision

## Document sources

| Reference | What it supplies |
|---|---|
| Geoff Graham, [MMBasic Language Manual, version 4.5](https://mmbasic.com/Download/MMBasic%20Language%20Manual.pdf), 2014 | Language-reference scope and historical terminology. Its hardware sections describe the original platforms. |
| MMBasic 5.05.05 and the Foenix/MCP port source | Command and function registration, parser behavior, resource limits, console integration, editor behavior, and storage support. The current MCP build governs the syntax in this edition. |
| *A2560Me Hardware Reference*, revision 1.8 | Visual style and A2560Me hardware details. See SD controllers (pp. 35-36), USB-C UARTs (pp. 38-39), Super I/O and system I²C (pp. 41-42), and block text (p. 62). |
| *A2560K Gen1 (K25) Hardware Reference*, revision 0.2 | K25 port hardware details. See SD SPI (p. 36), Super I/O and UARTs (pp. 46-49), and channel-B block text (p. 72). |

## Revision record

| Revision | Date | Scope |
|---|---|---|
| 1.14 | 2026-12-07 | Added the two-pane file manager and its key reference. |
| 1.13 | 2026-12-07 | Added named-file editing, multiline paste, and editor shortcuts. |
| 1.12 | 2026-12-07 | Added <code>CHAIN</code> with global variables and explicit arguments. |
| 1.11 | 2026-12-07 | Added single-element dimensions, whole-array assignment, `BOUND()`, and `REDIM PRESERVE`. |
| 1.10 | 2026-12-07 | Added stable array sorting and long strings with disk and UART byte I/O. |
| 1.9 | 2026-12-07 | Added structures and reserved periods in variable names for member access. |
| 1.8 | 2026-12-07 | Added RC6 utility commands, calendar conversions and MCP information queries. |
| 1.7 | 2026-12-07 | Added DOS-style UART I/O, board-specific port mappings, and serial examples. |
| 1.6 | 2026-12-06 | Documented the distribution ZIPs and the shared <code>basic.pgz</code> launch name. |
| 1.5 | 2026-12-06 | Added <code>COPY</code>, <code>CURSOR</code>, <code>AUTOSAVE</code>, <code>SETTICK</code>, and <code>IRETURN</code>, plus launch-argument examples. |
| 1.4 | 2026-12-06 | Added file and directory functions, display values, launch arguments, binary conversion, and CRC functions. |
| 1.3 | 2026-12-06 | Added <code>PEEK</code> and expanded the cross-port inventory to include functions and read-only values. |
| 1.2 | 2026-12-06 | Added directory and file commands, RTC access, console colours, text fonts, and <code>POKE</code>. |
| 1.1 | 2026-12-06 | Added <code>CLS [colour]</code> and the cross-port command inventory. |
| 1.0 | 2026-12-06 | Initial Foenix/MCP edition for MMBasic 5.05.05 on the A2560K K25 and A2560Me. |

## Attribution and license

This edition is based on *MMBasic Language Manual*, version 4.5, by Geoff Graham (copyright 2011-2014), licensed under [Creative Commons Attribution-NonCommercial-ShareAlike 3.0 Australia](https://creativecommons.org/licenses/by-nc-sa/3.0/au/). The Foenix/MCP edition rewrites the explanations, uses new examples, and replaces the original platform guidance with the two MCP ports. This edition is available under the same license.

### MMBasic source code copyright notice

The MMBasic 5.05.05 core source files carry the following copyright header, and the Foenix/MCP port prints `Copyright 2011-2021 Geoff Graham` and `Copyright 2026-2027 Jesus Garcia` at startup:

~~~text
MMBasic

Copyright 2011 - 2021 Geoff Graham.  All Rights Reserved.

This file and modified versions of this file are supplied to specific individuals or
organisations under the following provisions:

- This file, or any files that comprise the MMBasic source (modified or not), may not
  be distributed or copied to any other person or organisation without written
  permission.

- Object files (.o and .hex files) generated using this file (modified or not) may not
  be distributed or copied to any other person or organisation without written
  permission.

- This file is provided in the hope that it will be useful, but WITHOUT ANY WARRANTY;
  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
  PURPOSE.
~~~

Rapid navigation is available from the [contents](#contents), [alphabetical index](#index), and PDF bookmarks.

<!--page compatibility-->
# Appendix C | Commands and functions in other ports
The comparison uses the command tables in this source tree for DOS/Windows, Micromite MX170, and Micromite MX470. The tables list other-port command names that are absent from MCP. Aliases are shown by name. Entries such as <code>PIN(…)</code> are included because the other interpreter registers a statement form as well as a function.

| Ports that register the names | Commands absent from MCP |
|---|---|
| DOS/Windows only | <code>SETTITLE</code>, <code>SYSTEM</code>, <code>WEDIT</code> |
| MX170 and MX470 | <code>CFUNCTION</code>, <code>CPU</code>, <code>CSUB</code>, <code>DS18B20 START</code>, <code>END CFUNCTION</code>, <code>END CSUB</code>, <code>GUI</code>, <code>I2C</code>, <code>IR</code>, <code>KEYPAD</code>, <code>LCD</code>, <code>LIBRARY</code>, <code>ONEWIRE</code>, <code>PIN(…)</code>, <code>PORT(…)</code>, <code>PULSE</code>, <code>PWM</code>, <code>RBOX</code>, <code>RTC</code>, <code>SERVO</code>, <code>SETPIN</code>, <code>SPI</code>, <code>TEMPR START</code>, <code>VAR</code>, <code>WATCHDOG</code>, <code>XMODEM</code> |
| MX470 only | <code>ARC</code>, <code>BACKLIGHT</code>, <code>CTRLVAL(…)</code>, <code>SPI2</code> |
| Optional on MX170 and MX470 | <code>DHT22</code>, <code>HUMID</code> |

The optional entries require <code>INCL_DHT22</code>. Shared statements may have platform-specific forms. For example, MCP registers <code>ON</code>, <code>OPTION</code>, and <code>OPEN</code>, with the forms documented in the MCP chapters of this reference.

## Functions and read-only values absent from MCP

Other ports also register the following functions and read-only values. Their dependencies include Micromite GPIO, serial buses, a watchdog, graphics, GUI controls, touch, and LCD scanline reporting.

| Ports that register the names | Functions and read-only values absent from MCP |
|---|---|
| MX170 and MX470 | <code>DS18B20</code>, <code>MM.I2C</code>, <code>MM.ONEWIRE</code>, <code>MM.WATCHDOG</code>, <code>PIN</code>, <code>PORT</code>, <code>PULSIN</code>, <code>SPI</code>, <code>TEMPR</code>, <code>TOUCH</code> |
| MX470 only | <code>CTRLVAL</code>, <code>GETSCANLINE</code>, <code>MSGBOX</code>, <code>SPI2</code> |
| Optional on MX170 and MX470 | <code>DISTANCE</code> |

<code>DISTANCE</code> requires the optional Micromite <code>INCL_DISTANCE</code> build setting.

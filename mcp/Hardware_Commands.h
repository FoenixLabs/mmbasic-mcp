/* Included with different definitions to build the interpreter's token tables. */
#if defined(INCLUDE_COMMAND_TABLE)
    { "Append",       T_CMD,         0, cmd_append },
    { "Chdir",         T_CMD,         0, cmd_chdir },
    { "Close",        T_CMD,         0, cmd_close },
    { "Cls",          T_CMD,         0, cmd_cls },
    { "Color",         T_CMD,         0, cmd_colour },
    { "Colour",        T_CMD,         0, cmd_colour },
    { "Date$",         T_CMD,         0, cmd_date },
    { "DefineFont",   T_CMD,         0, cmd_definefont },
    { "End DefineFont", T_CMD,       0, cmd_end_definefont },
    { "Edit",         T_CMD,         0, cmd_edit },
    { "Files",        T_CMD,         0, cmd_files },
    { "FM",            T_CMD,         0, cmd_fm },
    { "Font",         T_CMD,         0, cmd_font },
    { "Kill",          T_CMD,         0, cmd_kill },
    { "Load",         T_CMD,         0, cmd_load },
    { "Memory",       T_CMD,         0, cmd_memory },
    { "Mkdir",         T_CMD,         0, cmd_mkdir },
    { "Name",          T_CMD,         0, cmd_name },
    { "Open",         T_CMD,         0, cmd_open },
    { "Option",       T_CMD,         0, cmd_option },
    { "Pause",        T_CMD,         0, cmd_pause },
    { "Poke",          T_CMD,         0, cmd_poke },
    { "Quit",         T_CMD,         0, cmd_quit },
    { "Rmdir",         T_CMD,         0, cmd_rmdir },
    { "Save",         T_CMD,         0, cmd_save },
    { "Seek",          T_CMD,         0, cmd_seek },
    { "Time$",         T_CMD,         0, cmd_time },
    { "Timer",        T_CMD,         0, cmd_timer },
    { "AutoSave",     T_CMD,         0, cmd_autosave },
    { "Copy",         T_CMD,         0, cmd_copy },
    { "Cursor",       T_CMD,         0, cmd_cursor },
    { "IReturn",      T_CMD,         0, cmd_ireturn },
    { "SetTick",      T_CMD,         0, cmd_settick },
    { "Inc",          T_CMD,         0, cmd_inc },
    { "Rename",       T_CMD,         0, cmd_name },
    { "Type",         T_CMD,         0, cmd_type },
    { "End Type",     T_CMD,         0, cmd_endtype },
    { "Sort",         T_CMD,         0, cmd_sort },
    { "LongString",   T_CMD,         0, cmd_long_string },
    { "LMid(",        T_CMD | T_FUN, 0, cmd_lmid },
    { "ReDim",        T_CMD,         0, cmd_redim },
    { "Chain",        T_CMD,         0, cmd_chain },
    { "Play",         T_CMD,         0, cmd_play },
    { "Mode", T_CMD, 0, cmd_mode },
    { "Page", T_CMD, 0, cmd_page },
    { "Framebuffer", T_CMD, 0, cmd_framebuffer },
    { "Pixel", T_CMD, 0, cmd_pixel },
    { "Line", T_CMD, 0, cmd_line },
    { "Box", T_CMD, 0, cmd_box },
    { "Circle", T_CMD, 0, cmd_circle },
    { "Triangle", T_CMD, 0, cmd_triangle },
    { "Text", T_CMD, 0, cmd_text },
    { "Blit", T_CMD, 0, cmd_blit },
    { "Palette", T_CMD, 0, cmd_palette },
    { "Wait Vblank", T_CMD, 0, cmd_wait_vblank },
    { "Tilemap", T_CMD, 0, cmd_tilemap },
    { "Layer", T_CMD, 0, cmd_layer },
    { "Sprite", T_CMD, 0, cmd_sprite },
    { "Peer$(",       T_CMD | T_FUN, 0, cmd_peer },
#elif defined(INCLUDE_TOKEN_TABLE)
    { "As",           T_NA,          0, op_invalid },
    { "Date$",        T_FNA | T_STR, 0, fun_date },
    { "Eof(",         T_FUN | T_INT, 0, fun_eof },
    { "MM.Device$",   T_FNA | T_STR, 0, fun_device },
    { "Time$",        T_FNA | T_STR, 0, fun_time },
    { "Timer",        T_FNA | T_INT, 0, fun_timer },
    { "Peek(",        T_FUN | T_INT | T_NBR, 0, fun_peek },
    { "Input$(",      T_FUN | T_STR, 0, fun_inputstr },
    { "KeyDown(",     T_FUN | T_INT, 0, fun_keydown },
    { "Loc(",         T_FUN | T_INT, 0, fun_loc },
    { "Lof(",         T_FUN | T_INT, 0, fun_lof },
    { "Cwd$",         T_FNA | T_STR, 0, fun_cwd },
    { "Dir$(",        T_FUN | T_STR, 0, fun_dir },
    { "MM.HRes",      T_FNA | T_INT, 0, fun_hres },
    { "MM.VRes",      T_FNA | T_INT, 0, fun_vres },
    { "MM.HPos",      T_FNA | T_INT, 0, fun_hpos },
    { "MM.VPos",      T_FNA | T_INT, 0, fun_vpos },
    { "MM.FontWidth",  T_FNA | T_INT, 0, fun_fontwidth },
    { "MM.FontHeight", T_FNA | T_INT, 0, fun_fontheight },
    { "MM.CmdLine$",   T_FNA | T_STR, 0, fun_cmdline },
    { "RGB(",         T_FUN | T_INT, 0, fun_rgb },
    { "Bin2Str$(",    T_FUN | T_STR, 0, fun_bin2str },
    { "Str2Bin(",     T_FUN | T_INT | T_NBR, 0, fun_str2bin },
    { "OWCRC8(",      T_FUN | T_NBR, 0, fun_owcrc8 },
    { "OWCRC16(",     T_FUN | T_NBR, 0, fun_owcrc16 },
    { "Atan2(",       T_FUN | T_NBR, 0, fun_atan2 },
    { "Field$(",      T_FUN | T_STR, 0, fun_field },
    { "Format$(",     T_FUN | T_STR, 0, fun_format },
    { "Choice(",      T_FUN | T_INT | T_NBR | T_STR, 0, fun_choice },
    { "Epoch(",       T_FUN | T_INT, 0, fun_epoch },
    { "DateTime$(",   T_FUN | T_STR, 0, fun_datetime },
    { "Day$(",        T_FUN | T_STR, 0, fun_day },
    { "MM.Info(",     T_FUN | T_INT | T_NBR | T_STR, 0, fun_info },
    { "MM.Info$(",    T_FUN | T_INT | T_NBR | T_STR, 0, fun_info },
    { "LLen(",        T_FUN | T_INT, 0, fun_llen },
    { "LGetByte(",    T_FUN | T_INT, 0, fun_lgetbyte },
    { "LGetStr$(",    T_FUN | T_STR, 0, fun_lgetstr },
    { "LCompare(",    T_FUN | T_INT, 0, fun_lcompare },
    { "LInStr(",      T_FUN | T_INT, 0, fun_linstr },
    { "LInput(",      T_FUN | T_INT, 0, fun_linput },
    { "Bound(",       T_FUN | T_INT, 0, fun_bound },
    { "Pixel(", T_FUN | T_INT, 0, fun_pixel },
    { "PixelIndex(", T_FUN | T_INT, 0, fun_pixelindex },
    { "Sprite(", T_FUN | T_INT, 0, fun_sprite },
    { "Accept(",      T_FUN | T_INT, 0, fun_accept },
    { "Peer$(",       T_FUN | T_STR, 0, fun_peer },
    { "MM.Socket%",   T_FNA | T_INT, 0, fun_socket },
#else
void cmd_mode(void);
void cmd_page(void);
void cmd_framebuffer(void);
void cmd_pixel(void);
void cmd_line(void);
void cmd_box(void);
void cmd_circle(void);
void cmd_triangle(void);
void cmd_text(void);
void cmd_blit(void);
void cmd_palette(void);
void cmd_wait_vblank(void);
void cmd_tilemap(void);
void cmd_layer(void);
void cmd_sprite(void);
void fun_pixel(void);
void fun_pixelindex(void);
void fun_sprite(void);
void cmd_append(void);
void cmd_play(void);
void cmd_autosave(void);
void cmd_chdir(void);
void cmd_close(void);
void cmd_cls(void);
void cmd_colour(void);
void cmd_copy(void);
void cmd_cursor(void);
void cmd_date(void);
void cmd_definefont(void);
void cmd_end_definefont(void);
void cmd_edit(void);
void cmd_files(void);
void cmd_font(void);
void cmd_fm(void);
void cmd_inc(void);
void cmd_ireturn(void);
void cmd_kill(void);
void cmd_load(void);
void cmd_memory(void);
void cmd_mkdir(void);
void cmd_name(void);
void cmd_open(void);
void cmd_option(void);
void cmd_pause(void);
void cmd_poke(void);
void cmd_quit(void);
void cmd_rmdir(void);
void cmd_save(void);
void cmd_seek(void);
void cmd_settick(void);
void cmd_time(void);
void cmd_timer(void);
void cmd_type(void);
void cmd_endtype(void);
void cmd_sort(void);
void cmd_long_string(void);
void cmd_lmid(void);
void cmd_redim(void);
void cmd_chain(void);
void fun_date(void);
void fun_device(void);
void fun_eof(void);
void fun_inputstr(void);
void fun_loc(void);
void fun_lof(void);
void fun_cwd(void);
void fun_dir(void);
void fun_hres(void);
void fun_vres(void);
void fun_hpos(void);
void fun_vpos(void);
void fun_fontwidth(void);
void fun_fontheight(void);
void fun_cmdline(void);
void fun_rgb(void);
void fun_bin2str(void);
void fun_str2bin(void);
void fun_owcrc8(void);
void fun_owcrc16(void);
void fun_peek(void);
void fun_keydown(void);
void fun_time(void);
void fun_timer(void);
void fun_atan2(void);
void fun_field(void);
void fun_format(void);
void fun_choice(void);
void fun_epoch(void);
void fun_datetime(void);
void fun_day(void);
void fun_info(void);
void fun_llen(void);
void fun_lgetbyte(void);
void fun_lgetstr(void);
void fun_lcompare(void);
void fun_linstr(void);
void fun_linput(void);
void fun_bound(void);
void cmd_peer(void);
void fun_accept(void);
void fun_peer(void);
void fun_socket(void);
#endif

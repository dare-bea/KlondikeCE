#include "klondike.h"
#include "klondike_serial.h"

#include "main_error.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <graphx.h>
#include "gfx/gfx.h"
#include "gamepalette_colors.h"

#include <keypadc.h>

#include <fontlibc.h>
#include "fonts.h"

#ifdef CRASH_DUMP
#include <stdio.h>
#endif

/* -- COMPILE TIME FLAGS --
 * `CRASH_DUMP` - Dump the game struct when some assertion fails
 * `SHOW_MOVE_AVAILABLITY` - Calculate and show if a move is available from the
 *      hovered tableau/waste pile when you are not holding it.
 * `ONE_CARD_PER_STOCK_DRAW` - When drawing from the stock, move one card to the waste instead of three.
 * `DISABLE_SAVING` - Disable saving
 */

struct KlondikeGame game;
struct {
        size_t pos; // pos == CURSOR_WASTE_POS: Waste
        size_t from_pos; // from_pos == CURSOR_WASTE_POS: Waste
        bool holding_cards;
} cursor = {0};

#define CURSOR_WASTE_POS (TABLEAU_PILES)
#define CURSOR_STOCK_POS (TABLEAU_PILES + 1)

uintmax_t game_secs = 0;
clock_t game_start = 0;

struct Error main_error = NO_ERROR;

// Implemented in ./main_step.c
extern struct Error step(void);

// Implemented in ./main_draw.c
extern struct Error draw(void);

// Implemented in ./main_error.c
extern void error_screen(struct Error error);

#pragma region main
int main(void)
{
        srand(time(NULL));

        gfx_Begin();
        gfx_SetPalette(gamepalette, sizeof_gamepalette, 0);
        gfx_SetDrawBuffer();
        fontlib_SetNewlineOptions(FONTLIB_ENABLE_AUTO_WRAP);
        fontlib_SetLineSpacing(0, 1);
        kb_SetMode(MODE_3_CONTINUOUS);
        kb_EnableOnLatch();
        kb_ClearOnLatch();

        #ifndef DISABLE_SAVING
        bool loaded_save_data = false;
        if (!kb_IsDown(kb_KeyPrgm)) {
                FILE *save = fopen("KLONDIKE", "r");
                if (save) {
                        char buf[11] = {0};
                        if (fread(buf, sizeof(char), 10, save) != 10) {
                                // main_errno = 7, errline = __LINE__;
                                goto open_save_error;
                        }
                        if (strncmp(buf, "KLONDIKE\n", 9)) {
                                // main_errno = 7, errline = __LINE__;
                                goto open_save_error;
                        }
                        switch (buf[9]) {
                                case 0:
                                        // No save game
                                        break;
                                case 1:
                                        if (!KlondikeGame_fread(&game, save)) {
                                                main_error = ERROR(Errno_READING_SAVE, buf[9]);
                                        } else {
                                                loaded_save_data = true;
                                        }
                                        break;
                                default:
                                        main_error = ERROR(Errno_UNKNOWN_SAVE_VERSION, buf[9]);
                                        break;
                        }
                        if (main_error.errno) {
                                remove("KLONDIKE");
                        } else if (!KlondikeGame_invariants_hold(&game)) {
                                remove("KLONDIKE");
                                main_error = ERROR(Errno_GAME_INVARIANTS, buf[9]);
                        }
                open_save_error:;
                        if (fclose(save) == EOF) {
                                main_error = ERROR(Errno_CLOSING_SAVE, main_error.errno);
                        }
                }
        }
        if (!loaded_save_data && !main_error.errno) {
                if (!KlondikeGame_init(&game)) {
                        main_error = ERROR(Errno_GAME_INIT, 0);
                }
        }
        bool save_and_quit = false;
        #else
        if (!KlondikeGame_init(&game)) {
                main_error = ERROR(Errno_GAME_INIT, 0)
        }
        #endif

        if (!main_error.errno)
                KlondikeGame_check_status(&game);

        game_start = clock();
        game_secs = (uintmax_t)(game.timer / CLOCKS_PER_SEC);
        while (!main_error.errno && !kb_On) {
                #ifndef DISABLE_SAVING
                if (kb_IsDown(kb_KeyZoom)) {
                        save_and_quit = true;
                        break;
                }
                #endif
                main_error = step();
                if (main_error.errno) {
                        if (main_error.errno == 4)
                                draw();
                        break;
                }
                main_error = draw();
                if (main_error.errno) {
                        break;
                }
        }
        #ifndef DISABLE_SAVING
        if (save_and_quit || main_error.errno) {
                game.timer += clock() - game_start;
                struct Error error_before = main_error;
                main_error = NO_ERROR;
                FILE *save = error_before.errno
                        ? fopen("KLONouch", "w")
                        : fopen("KLONDIKE", "w");
                if (!save) {
                        main_error = ERROR(Errno_WRITING_SAVE, 0);
                } else {
                        if (fwrite("KLONDIKE\n\1", sizeof(char), 10, save) != 10) {
                                main_error = ERROR(Errno_WRITING_SAVE, 0);
                                goto save_and_quit_error;
                        }
                        if (!KlondikeGame_fwrite(&game, save)) {
                                main_error = ERROR(Errno_WRITING_SAVE, 0);
                                goto save_and_quit_error;
                        }
                save_and_quit_error:;
                        if (fclose(save) == EOF) {
                                main_error = ERROR(Errno_CLOSING_SAVE, main_error.errno);
                        }
                }
                if (!main_error.errno)
                        main_error.dumped_save = true;
                if (error_before.errno) {
                        bool dumped_save = main_error.dumped_save;
                        main_error = error_before;
                        main_error.dumped_save = dumped_save;
                }
        } else {
                FILE *save = fopen("KLONDIKE", "w");
                if (!save) {
                        main_error = ERROR(Errno_WRITING_SAVE, 0);
                } else {
                        if (fwrite("KLONDIKE\n\0", sizeof(char), 10, save) != 10) {
                                main_error = ERROR(Errno_WRITING_SAVE, 0);
                        }
                        if (fclose(save) == EOF) {
                                main_error = ERROR(Errno_CLOSING_SAVE, main_error.errno);
                        }
                }
                if (!main_error.errno)
                        main_error.dumped_save = true;
        }
        #endif

        if (main_error.errno) {
                error_screen(main_error);
        }

        if (!main_error.errno || main_error.errno > 1) {
                KlondikeGame_free(&game);
        }

        gfx_End();
        while (kb_AnyKey()) {
                // Wait for key to be released
        }
        return main_error.errno;
}

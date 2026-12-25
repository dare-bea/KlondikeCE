#ifndef ERROR_H
#define ERROR_H

#include <stdbool.h>

enum Errno {
        Errno_NONE = 0,
        Errno_GAME_INIT,
        Errno_GAME_ACTION,
        Errno_MAIN_DRAW,
        Errno_GAME_INVARIANTS,
        Errno_READING_SAVE,
        Errno_WRITING_SAVE,
        Errno_UNKNOWN_SAVE_VERSION,
        Errno_CLOSING_SAVE,
};
#define ERRNO_COUNT 9

static char const *error_strings[ERRNO_COUNT] = {
        "NONE",
        "GAME INITIALIZATION",
        "GAME ACTION",
        "MAIN DRAW",
        "GAME INVARIANTS",
        "READING SAVE FILE",
        "WRITING SAVE FILE",
        "UNKNOWN SAVE FILE VERSION",
        "CLOSING SAVE FILE",
};

struct Error {
        enum Errno errno;
        int additional;
        char const *file;
        int line;
        bool dumped_save;
};

#define NO_ERROR ((struct Error) {0})
#define ERROR(errno, additional) ((struct Error) {(errno), (additional), __FILE__, __LINE__, false})

#endif

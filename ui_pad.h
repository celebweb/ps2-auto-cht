#ifndef UI_PAD_H
#define UI_PAD_H

typedef enum {
    CONFLICT_OVERWRITE_ONE,
    CONFLICT_SKIP_ONE,
    CONFLICT_OVERWRITE_ALL,
    CONFLICT_SKIP_ALL
} ConflictAction;

void ui_pad_init(void);
void ui_pad_close(void);
void ui_wait_exit_button(void);
ConflictAction ui_ask_overwrite(const char *game_id);

#endif

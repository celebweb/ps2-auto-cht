#include "ui_pad.h"
#include <kernel.h>
#include <libpad.h>
#include <debug.h>

static char padBuf[256] __attribute__((aligned(64)));

void ui_pad_init(void) {
    padInit(0);
    padPortOpen(0, 0, padBuf);
    // Esperar hasta 1 segundo a que el mando estabilice su estado
    for (int i = 0; i < 60; i++) {
        int state = padGetState(0, 0);
        if (state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) {
            break;
        }
        for (volatile int d = 0; d < 300000; d++);
    }
}

void ui_pad_close(void) {
    padPortClose(0, 0);
    padEnd();
}

static u32 wait_new_button(u32 mask) {
    struct padButtonStatus buttons;
    u32 paddata = 0;
    u32 old_pad = 0;

    if (padGetState(0, 0) == PAD_STATE_STABLE) {
        if (padRead(0, 0, &buttons) != 0) {
            old_pad = 0xffff ^ buttons.btns;
        }
    }

    while (1) {
        int state = padGetState(0, 0);
        if (state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) {
            if (padRead(0, 0, &buttons) != 0) {
                paddata = 0xffff ^ buttons.btns;
                u32 new_pad = paddata & ~old_pad;
                old_pad = paddata;

                if (new_pad & mask) {
                    return (new_pad & mask);
                }
            }
        }
        for (volatile int d = 0; d < 200000; d++);
    }
}

void ui_wait_exit_button(void) {
    wait_new_button(PAD_CROSS | PAD_START);
}

ConflictAction ui_ask_overwrite(const char *game_id) {
    scr_printf("\n  [!] %s.cht ya existe en CHT/.\n", game_id);
    scr_printf("      [X] Sobreescribir (crea .bak)   [O] Omitir\n");
    scr_printf("      [Triangulo] Sobreescribir TODO  [Cuadrado] Omitir TODO\n");
    scr_printf("      Esperando eleccion... ");

    u32 btn = wait_new_button(PAD_CROSS | PAD_CIRCLE | PAD_TRIANGLE | PAD_SQUARE);
    scr_printf("\n");

    if (btn & PAD_CROSS)    return CONFLICT_OVERWRITE_ONE;
    if (btn & PAD_TRIANGLE) return CONFLICT_OVERWRITE_ALL;
    if (btn & PAD_SQUARE)   return CONFLICT_SKIP_ALL;
    return CONFLICT_SKIP_ONE;
}

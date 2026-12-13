#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <ctype.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopcontrol.h>
#include <sbv_patches.h>
#include <libpad.h>
#include <debug.h>
#include <zlib.h>
#include "cheats_db.h"

extern unsigned char sio2man_irx[];
extern unsigned int size_sio2man_irx;
extern unsigned char padman_irx[];
extern unsigned int size_padman_irx;
extern unsigned char iomanX_irx[];
extern unsigned int size_iomanX_irx;
extern unsigned char fileXio_irx[];
extern unsigned int size_fileXio_irx;
extern unsigned char bdm_irx[];
extern unsigned int size_bdm_irx;
extern unsigned char bdmfs_fatfs_irx[];
extern unsigned int size_bdmfs_fatfs_irx;
extern unsigned char usbd_irx[];
extern unsigned int size_usbd_irx;
extern unsigned char usbmass_bd_irx[];
extern unsigned int size_usbmass_bd_irx;

static char padBuf[256] __attribute__((aligned(64)));

#define ENTRY_SIZE 24

static inline unsigned int read_u32_le(const unsigned char *p) {
    return (unsigned int)p[0] |
           ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) |
           ((unsigned int)p[3] << 24);
}

int extract_game_id(const char *filename, char *out_id) {
    int len = strlen(filename);
    for (int i = 0; i <= len - 11; i++) {
        if (isalpha((unsigned char)filename[i]) &&
            isalpha((unsigned char)filename[i+1]) &&
            isalpha((unsigned char)filename[i+2]) &&
            isalpha((unsigned char)filename[i+3]) &&
            filename[i+4] == '_' &&
            isdigit((unsigned char)filename[i+5]) &&
            isdigit((unsigned char)filename[i+6]) &&
            isdigit((unsigned char)filename[i+7]) &&
            filename[i+8] == '.' &&
            isdigit((unsigned char)filename[i+9]) &&
            isdigit((unsigned char)filename[i+10])) {
            memcpy(out_id, &filename[i], 11);
            out_id[11] = '\0';
            for (int j = 0; j < 4; j++) out_id[j] = toupper((unsigned char)out_id[j]);
            return 1;
        }
    }
    return 0;
}

const unsigned char* find_in_db(const char *game_id, unsigned int count, const unsigned char *entries) {
    int left = 0, right = (int)count - 1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        const unsigned char *entry = entries + (mid * ENTRY_SIZE);
        int cmp = strncmp(game_id, (const char *)entry, 11);
        if (cmp == 0) return entry;
        if (cmp < 0) right = mid - 1;
        else left = mid + 1;
    }
    return NULL;
}

void scan_and_export(const char *folder_path, unsigned int db_count, const unsigned char *entries, const unsigned char *data_blob) {
    DIR *dir = opendir(folder_path);
    if (!dir) {
        scr_printf("Carpeta no encontrada: %s\n", folder_path);
        return;
    }

    scr_printf("Escaneando %s...\n", folder_path);
    struct dirent *ent;
    char game_id[12];
    char out_path[64];
    int found_any = 0;

    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        if (extract_game_id(ent->d_name, game_id)) {
            found_any = 1;
            scr_printf(" > %s ... ", game_id);

            const unsigned char *match = find_in_db(game_id, db_count, entries);
            if (match) {
                unsigned int offset    = read_u32_le(match + 12);
                unsigned int comp_size = read_u32_le(match + 16);
                unsigned int raw_size  = read_u32_le(match + 20);

                snprintf(out_path, sizeof(out_path), "mass:/CHT/%s.cht", game_id);
                unsigned char *raw_buf = (unsigned char *)malloc(raw_size + 1);
                if (raw_buf) {
                    uLongf dest_len = raw_size;
                    int zres = uncompress(raw_buf, &dest_len, data_blob + offset, comp_size);
                    if (zres == Z_OK) {
                        FILE *f = fopen(out_path, "wb");
                        if (f) {
                            fwrite(raw_buf, 1, dest_len, f);
                            fclose(f);
                            scr_printf("[OK] (%u B)\n", (unsigned int)dest_len);
                        } else {
                            scr_printf("[ERR escritura]\n");
                        }
                    } else {
                        scr_printf("[ERR zlib %d]\n", zres);
                    }
                    free(raw_buf);
                } else {
                    scr_printf("[ERR RAM]\n");
                }
            } else {
                scr_printf("[Sin trucos en DB]\n");
            }
        }
    }

    if (!found_any) {
        scr_printf("  (Sin ISOs validas)\n");
    }
    closedir(dir);
}

void wait_for_exit_button(void) {
    struct padButtonStatus buttons;
    u32 paddata = 0;
    u32 old_pad = 0;
    u32 new_pad = 0;

    // Leer estado inicial para evitar disparo accidental si ya venia apretado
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
                new_pad = paddata & ~old_pad;
                old_pad = paddata;

                if (new_pad & (PAD_CROSS | PAD_START)) {
                    break;
                }
            }
        }
        for (volatile int d = 0; d < 200000; d++);
    }
}

void exit_to_launcher(void) {
    padPortClose(0, 0);
    padEnd();
    SifExitRpc();
    LoadExecPS2("rom0:OSDSYS", 0, NULL);
}

int main(int argc, char *argv[]) {
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {};
    while (!SifIopSync()) {};
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    sbv_patch_disable_prefix_check();

    init_scr();
    scr_printf("=== AUTO-CHT OFFLINE PARA PS2 (v1.5) ===\n\n");
    scr_printf("Cargando drivers USB y Mando...\n");

    SifExecModuleBuffer(sio2man_irx, size_sio2man_irx, 0, NULL, NULL);
    SifExecModuleBuffer(padman_irx, size_padman_irx, 0, NULL, NULL);
    padInit(0);
    padPortOpen(0, 0, padBuf);

    SifExecModuleBuffer(iomanX_irx, size_iomanX_irx, 0, NULL, NULL);
    SifExecModuleBuffer(fileXio_irx, size_fileXio_irx, 0, NULL, NULL);
    SifExecModuleBuffer(bdm_irx, size_bdm_irx, 0, NULL, NULL);
    SifExecModuleBuffer(bdmfs_fatfs_irx, size_bdmfs_fatfs_irx, 0, NULL, NULL);
    SifExecModuleBuffer(usbd_irx, size_usbd_irx, 0, NULL, NULL);
    SifExecModuleBuffer(usbmass_bd_irx, size_usbmass_bd_irx, 0, NULL, NULL);
    nopdelay();

    DIR *test = NULL;
    for (int i = 0; i < 25; i++) {
        test = opendir("mass:/");
        if (test) { closedir(test); break; }
        for (volatile int d = 0; d < 5000000; d++);
    }
    for (volatile int d = 0; d < 10000000; d++);

    if (!test) {
        scr_printf("ERROR: No se detecto pendrive FAT32 en mass:/\n");
        scr_printf("Presiona [X] para salir...\n");
        wait_for_exit_button();
        exit_to_launcher();
    }

    mkdir("mass:/CHT", 0777);

    unsigned int db_count = read_u32_le(cheats_db);
    const unsigned char *entries = cheats_db + 4;
    const unsigned char *data_blob = cheats_db + 4 + (db_count * ENTRY_SIZE);

    scr_printf("Base de datos lista: %u juegos.\n\n", db_count);

    scan_and_export("mass:/DVD", db_count, entries, data_blob);
    scan_and_export("mass:/CD", db_count, entries, data_blob);

    scr_printf("\n============================================\n");
    scr_printf("Proceso finalizado!\n");
    scr_printf("Presiona [X] o [START] para salir.\n");

    wait_for_exit_button();
    exit_to_launcher();
    return 0;
}

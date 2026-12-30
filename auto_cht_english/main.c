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
#include <debug.h>
#include <zlib.h>
#include <strings.h>
#include <elf-loader.h>

#include "cheats_db.h"
#include "ui_pad.h"
#include "iso_reader.h"

extern unsigned char sio2man_irx[];
extern unsigned int size_sio2man_irx;
extern unsigned char padman_irx[];
extern unsigned int size_padman_irx;
extern unsigned char mcman_irx[];
extern unsigned int size_mcman_irx;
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

#define ENTRY_SIZE 24
#define MAX_TRACKED_GAMES 512

// Colors in 0x00BBGGRR format
#define COLOR_WHITE  0x00FFFFFF
#define COLOR_GREEN  0x0000FF00
#define COLOR_YELLOW 0x0000FFFF
#define COLOR_RED    0x000000FF
#define COLOR_GRAY   0x00888888

typedef struct {
    int total_detected;
    int created;
    int overwritten;
    int skipped;
    int missing_db;
    int errors;
} AppStats;

static char processed_ids[MAX_TRACKED_GAMES][12];
static int processed_count = 0;

static char missing_ids[MAX_TRACKED_GAMES][12];
static int missing_count = 0;

static int global_overwrite_mode = 0; // 0 = ask, 1 = overwrite all, 2 = skip all

// Prints a line in color, then goes back to white
#define print_color(color, ...) do { \
    scr_setfontcolor(color); \
    scr_printf(__VA_ARGS__); \
    scr_setfontcolor(COLOR_WHITE); \
} while (0)

static inline unsigned int read_u32_le(const unsigned char *p) {
    return (unsigned int)p[0] |
           ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) |
           ((unsigned int)p[3] << 24);
}

static int already_processed(const char *gid) {
    for (int i = 0; i < processed_count; i++) {
        if (strcmp(processed_ids[i], gid) == 0) return 1;
    }
    if (processed_count < MAX_TRACKED_GAMES) {
        strcpy(processed_ids[processed_count++], gid);
    }
    return 0;
}

static void record_missing(const char *gid) {
    for (int i = 0; i < missing_count; i++) {
        if (strcmp(missing_ids[i], gid) == 0) return;
    }
    if (missing_count < MAX_TRACKED_GAMES) {
        strcpy(missing_ids[missing_count++], gid);
    }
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

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    return 0;
}

static void backup_existing_file(const char *path) {
    char bak_path[128];
    snprintf(bak_path, sizeof(bak_path), "%s.bak", path);
    remove(bak_path);
    rename(path, bak_path);
}

void process_game_id(const char *game_id, const char *cht_dir, unsigned int db_count,
                     const unsigned char *entries, const unsigned char *data_blob, AppStats *stats) {
    if (already_processed(game_id)) return;
    stats->total_detected++;

    const unsigned char *match = find_in_db(game_id, db_count, entries);
    if (!match) {
        stats->missing_db++;
        record_missing(game_id);
        return;
    }

    char out_path[128];
    snprintf(out_path, sizeof(out_path), "%s/%s.cht", cht_dir, game_id);

    int existed = file_exists(out_path);
    if (existed) {
        if (global_overwrite_mode == 2) {
            stats->skipped++;
            return;
        } else if (global_overwrite_mode == 0) {
            scr_clear();
            scr_setfontcolor(COLOR_YELLOW);
            ConflictAction act = ui_ask_overwrite(game_id);
            scr_setfontcolor(COLOR_WHITE);
            scr_clear();
            scr_printf("Checking games...\n\n");

            if (act == CONFLICT_SKIP_ONE) {
                stats->skipped++;
                return;
            } else if (act == CONFLICT_SKIP_ALL) {
                global_overwrite_mode = 2;
                stats->skipped++;
                return;
            } else if (act == CONFLICT_OVERWRITE_ALL) {
                global_overwrite_mode = 1;
            }
        }
    }

    unsigned int offset    = read_u32_le(match + 12);
    unsigned int comp_size = read_u32_le(match + 16);
    unsigned int raw_size  = read_u32_le(match + 20);

    if (raw_size == 0) {
        print_color(COLOR_RED, " %s  ERR: empty DB entry\n", game_id);
        stats->errors++;
        return;
    }

    unsigned char *raw_buf = (unsigned char *)malloc(raw_size + 1);
    if (!raw_buf) {
        print_color(COLOR_RED, " %s  ERR: out of memory\n", game_id);
        stats->errors++;
        return;
    }

    uLongf dest_len = raw_size;
    int zres = uncompress(raw_buf, &dest_len, data_blob + offset, comp_size);
    if (zres == Z_OK && dest_len > 0) {
        if (existed) {
            backup_existing_file(out_path);
        }
        FILE *f = fopen(out_path, "wb");
        if (f) {
            size_t written = fwrite(raw_buf, 1, dest_len, f);
            fclose(f);
            if (written == dest_len) {
                if (existed) {
                    print_color(COLOR_GREEN, " %s  Updated (+ .bak)\n", game_id);
                    stats->overwritten++;
                } else {
                    print_color(COLOR_GREEN, " %s  Created\n", game_id);
                    stats->created++;
                }
            } else {
                print_color(COLOR_RED, " %s  ERR: partial write\n", game_id);
                stats->errors++;
            }
        } else {
            print_color(COLOR_RED, " %s  ERR: could not create file\n", game_id);
            stats->errors++;
        }
    } else {
        print_color(COLOR_RED, " %s  ERR: zlib %d\n", game_id, zres);
        stats->errors++;
    }

    free(raw_buf);
}

void scan_folder(const char *folder_path, const char *cht_dir, unsigned int db_count,
                 const unsigned char *entries, const unsigned char *data_blob, AppStats *stats) {
    DIR *dir = opendir(folder_path);
    if (!dir) {
        scr_printf("Folder not found: %s\n", folder_path);
        return;
    }

    scr_printf("Scanning %s...\n", folder_path);
    struct dirent *ent;
    char game_id[12];
    char full_path[256];
    int found_any = 0;

    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.') continue;

        int is_iso = 0;
        if (!has_valid_game_ext(ent->d_name, &is_iso)) {
            continue;
        }

        if (extract_id_from_filename(ent->d_name, game_id)) {
            found_any = 1;
            process_game_id(game_id, cht_dir, db_count, entries, data_blob, stats);
        } else {
            // No ID in the name: look for it inside the image (.iso or .zso)
            snprintf(full_path, sizeof(full_path), "%s/%s", folder_path, ent->d_name);
            int is_multi = 0;
            if (extract_id_from_disc_image(full_path, !is_iso, game_id, &is_multi)) {
                found_any = 1;
                process_game_id(game_id, cht_dir, db_count, entries, data_blob, stats);
            } else if (is_multi) {
                print_color(COLOR_YELLOW, " Multi-loader ignored: %s\n", ent->d_name);
            }
        }
    }

    if (!found_any) {
        scr_printf("  (No valid games)\n");
    }
    closedir(dir);
}

void scan_ul_cfg(const char *ul_path, const char *cht_dir, unsigned int db_count,
                 const unsigned char *entries, const unsigned char *data_blob, AppStats *stats) {
    FILE *f = fopen(ul_path, "rb");
    if (!f) return;

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize <= 0 || (fsize % 64) != 0) {
        scr_printf("Warning: %s has an invalid size (%ld B).\n", ul_path, fsize);
        fclose(f);
        return;
    }

    scr_printf("Scanning USBUtil games (%s)...\n", ul_path);
    unsigned char block[64];
    char game_id[12];

    while (fread(block, 1, 64, f) == 64) {
        // Bytes 32..46 contain "ul.XXXX_XXX.XX"
        char raw_str[16];
        memcpy(raw_str, &block[32], 15);
        raw_str[15] = '\0';

        const char *id_start = raw_str;
        if (strncmp(raw_str, "ul.", 3) == 0) {
            id_start = raw_str + 3;
        }

        if (is_valid_ps2_id(id_start)) {
            memcpy(game_id, id_start, 11);
            game_id[11] = '\0';
            for (int j = 0; j < 4; j++) game_id[j] = toupper((unsigned char)game_id[j]);
            process_game_id(game_id, cht_dir, db_count, entries, data_blob, stats);
        }
    }
    fclose(f);
}

static void read_opl_usb_prefix(const char *root_dev, char *prefix_out, size_t max_len) {
    prefix_out[0] = '\0';
    char cfg_path[128];
    snprintf(cfg_path, sizeof(cfg_path), "%s/OPL/conf_opl.cfg", root_dev);

    FILE *f = fopen(cfg_path, "r");
    if (!f) return;

    char line[128];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "usb_prefix=", 11) == 0) {
            char *val = line + 11;
            // Strip line breaks and extra slashes
            size_t len = strcspn(val, "\r\n");
            val[len] = '\0';
            while (*val == '/' || *val == '\\') val++;
            len = strlen(val);
            while (len > 0 && (val[len - 1] == '/' || val[len - 1] == '\\')) {
                val[--len] = '\0';
            }
            if (strlen(val) > 0 && strlen(val) < max_len) {
                strcpy(prefix_out, val);
            }
            break;
        }
    }
    fclose(f);
}

static void write_missing_log(const char *cht_dir) {
    if (missing_count == 0) return;

    char log_path[128];
    snprintf(log_path, sizeof(log_path), "%s/auto_cht_missing.txt", cht_dir);
    FILE *f = fopen(log_path, "w");
    if (!f) return;

    fprintf(f, "# Detected games with no cheats in the database:\n");
    for (int i = 0; i < missing_count; i++) {
        fprintf(f, "%s\n", missing_ids[i]);
    }
    fclose(f);
}

// Exit paths, in priority order. "usb:" is the detected drive.
static const char *EXIT_PATHS[] = {
    "usb:/BOOT/BOOT.ELF",
    "usb:/APPS/OPL/OPNPS2LD.ELF",
    "mc0:/FORTUNA/BOOT.ELF",
    "mc1:/FORTUNA/BOOT.ELF",
    "mc0:/FUNTUNA/BOOT.ELF",
    "mc1:/FUNTUNA/BOOT.ELF",
    "mc0:/BOOT/BOOT.ELF",
    "mc1:/BOOT/BOOT.ELF",
    "mc0:/APPS/OPNPS2LD.ELF",
    "mc1:/APPS/OPNPS2LD.ELF"
};

// Avoids relaunching this program (e.g. when installed as BOOT.ELF)
static int is_self(const char *path, const char *self) {
    if (!self) return 0;
    const char *a = strchr(path, ':');
    const char *b = strchr(self, ':');
    if (!a || !b) return 0;
    // mass:, mass0: and mass1: count as the same device
    if (strncmp(path, "mass", 4) == 0) {
        if (strncmp(self, "mass", 4) != 0) return 0;
    } else if (strncmp(path, self, a - path + 1) != 0) {
        return 0;
    }
    a++;
    b++;
    while (*a == '/' || *a == '\\') a++;
    while (*b == '/' || *b == '\\') b++;
    return strcasecmp(a, b) == 0;
}

static void exit_to_launcher(const char *usb_root, const char *self) {
    ui_pad_close();

    int total = sizeof(EXIT_PATHS) / sizeof(EXIT_PATHS[0]);
    for (int i = 0; i < total; i++) {
        char path[128];
        if (strncmp(EXIT_PATHS[i], "usb:", 4) == 0) {
            if (!usb_root) continue;
            snprintf(path, sizeof(path), "%s%s", usb_root, EXIT_PATHS[i] + 4);
        } else {
            snprintf(path, sizeof(path), "%s", EXIT_PATHS[i]);
        }

        if (!is_self(path, self) && file_exists(path)) {
            scr_printf("\nLaunching: %s\n", path);
            LoadELFFromFile(path, 0, NULL); // only returns on failure
        }
    }

    scr_printf("\nCould not open BOOT.ELF or OPL. Returning to PS2 menu...\n");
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
    scr_printf("=== AUTO-CHT OFFLINE FOR PS2 (v2.0) ===\n\n");
    scr_printf("Loading USB and controller drivers...\n");

    SifExecModuleBuffer(sio2man_irx, size_sio2man_irx, 0, NULL, NULL);
    SifExecModuleBuffer(padman_irx, size_padman_irx, 0, NULL, NULL);
    SifExecModuleBuffer(mcman_irx, size_mcman_irx, 0, NULL, NULL); // access to mc0:/mc1:
    ui_pad_init();

    SifExecModuleBuffer(iomanX_irx, size_iomanX_irx, 0, NULL, NULL);
    SifExecModuleBuffer(fileXio_irx, size_fileXio_irx, 0, NULL, NULL);

    SifExecModuleBuffer(bdm_irx, size_bdm_irx, 0, NULL, NULL);
    SifExecModuleBuffer(bdmfs_fatfs_irx, size_bdmfs_fatfs_irx, 0, NULL, NULL);
    SifExecModuleBuffer(usbd_irx, size_usbd_irx, 0, NULL, NULL);
    SifExecModuleBuffer(usbmass_bd_irx, size_usbmass_bd_irx, 0, NULL, NULL);
    nopdelay();

    // Detect USB drive at mass0:/ or mass1:/
    const char *usb_root = NULL;
    const char *candidates[] = { "mass0:", "mass1:" };
    for (int attempt = 0; attempt < 25 && !usb_root; attempt++) {
        for (int c = 0; c < 2; c++) {
            char test_path[16];
            snprintf(test_path, sizeof(test_path), "%s/", candidates[c]);
            DIR *test = opendir(test_path);
            if (test) {
                closedir(test);
                usb_root = candidates[c];
                break;
            }
        }
        if (!usb_root) {
            for (volatile int d = 0; d < 4000000; d++);
        }
    }

    if (!usb_root) {
        scr_printf("ERROR: No USB device (FAT32/exFAT) found at mass0:/ or mass1:/\n");
        scr_printf("Press [X] or [START] to exit...\n");
        ui_wait_exit_button();
        exit_to_launcher(NULL, argc > 0 ? argv[0] : NULL);
    }

    char usb_prefix[64];
    read_opl_usb_prefix(usb_root, usb_prefix, sizeof(usb_prefix));

    char base_dir[128];
    if (usb_prefix[0] != '\0') {
        snprintf(base_dir, sizeof(base_dir), "%s/%s", usb_root, usb_prefix);
        scr_printf("Device: %s/ (OPL prefix: %s)\n", usb_root, usb_prefix);
    } else {
        snprintf(base_dir, sizeof(base_dir), "%s", usb_root);
        scr_printf("Device: %s/\n", usb_root);
    }

    char cht_dir[128];
    snprintf(cht_dir, sizeof(cht_dir), "%s/CHT", base_dir);
    mkdir(cht_dir, 0777);

    unsigned int db_count = read_u32_le(cheats_db);
    const unsigned char *entries = cheats_db + 4;
    const unsigned char *data_blob = cheats_db + 4 + (db_count * ENTRY_SIZE);
    scr_printf("Database ready: %u games.\n\n", db_count);

    AppStats stats = {0};
    char dvd_dir[128], cd_dir[128], ul_path[128];
    snprintf(dvd_dir, sizeof(dvd_dir), "%s/DVD", base_dir);
    snprintf(cd_dir, sizeof(cd_dir), "%s/CD", base_dir);
    snprintf(ul_path, sizeof(ul_path), "%s/ul.cfg", base_dir);

    scan_folder(dvd_dir, cht_dir, db_count, entries, data_blob, &stats);
    scan_folder(cd_dir, cht_dir, db_count, entries, data_blob, &stats);
    scan_ul_cfg(ul_path, cht_dir, db_count, entries, data_blob, &stats);

    write_missing_log(cht_dir);

    // Keep the screen if there were errors, so they can be read
    if (stats.errors == 0) scr_clear();

    print_color(COLOR_YELLOW, "\n=== FINAL SUMMARY ===\n\n");
    scr_printf("  Games detected    : %d\n\n", stats.total_detected);
    print_color(COLOR_GREEN, "  New CHT files     : %d\n", stats.created);
    print_color(COLOR_GREEN, "  Updated CHT files : %d\n", stats.overwritten);
    print_color(COLOR_GRAY, "  Skipped CHT files : %d\n", stats.skipped);
    print_color(COLOR_GRAY, "  No cheats in DB   : %d\n", stats.missing_db);
    if (stats.missing_db > 0) {
        print_color(COLOR_GRAY, "  (list in CHT/auto_cht_missing.txt)\n");
    }
    if (stats.errors > 0) {
        print_color(COLOR_RED, "  Errors            : %d\n", stats.errors);
    }
    scr_printf("\nPress [X] or [START] to exit.\n");

    ui_wait_exit_button();
    exit_to_launcher(usb_root, argc > 0 ? argv[0] : NULL);
    return 0;
}

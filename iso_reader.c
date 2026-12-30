#include "iso_reader.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>

static const char *VALID_PREFIXES[] = {
    "SLUS", "SCUS", "SLES", "SCES", "SLPM", "SLPS", "SCPS",
    "SLAJ", "SCAJ", "SLKA", "SCKA", "SIPS", "PAPX", "PBPX", "PCPX",
    NULL
};

static inline unsigned int read_u32_le(const unsigned char *p) {
    return (unsigned int)p[0] |
           ((unsigned int)p[1] << 8) |
           ((unsigned int)p[2] << 16) |
           ((unsigned int)p[3] << 24);
}

int is_valid_ps2_id(const char *str) {
    if (!str || strlen(str) < 11) return 0;

    char prefix[5];
    for (int i = 0; i < 4; i++) {
        if (!isalpha((unsigned char)str[i])) return 0;
        prefix[i] = toupper((unsigned char)str[i]);
    }
    prefix[4] = '\0';

    if (str[4] != '_' || str[8] != '.') return 0;
    if (!isdigit((unsigned char)str[5]) ||
        !isdigit((unsigned char)str[6]) ||
        !isdigit((unsigned char)str[7]) ||
        !isdigit((unsigned char)str[9]) ||
        !isdigit((unsigned char)str[10])) {
        return 0;
    }

    for (int i = 0; VALID_PREFIXES[i] != NULL; i++) {
        if (strcmp(prefix, VALID_PREFIXES[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

int has_valid_game_ext(const char *filename, int *is_iso_out) {
    if (is_iso_out) *is_iso_out = 0;
    if (!filename) return 0;

    const char *dot = strrchr(filename, '.');
    if (!dot) return 0;

    char ext[8] = {0};
    for (int i = 0; i < 7 && dot[i]; i++) {
        ext[i] = tolower((unsigned char)dot[i]);
    }

    if (strcmp(ext, ".iso") == 0) {
        if (is_iso_out) *is_iso_out = 1;
        return 1;
    }
    if (strcmp(ext, ".zso") == 0) {
        return 1;
    }
    return 0;
}

int extract_id_from_filename(const char *filename, char *out_id) {
    int len = strlen(filename);
    for (int i = 0; i <= len - 11; i++) {
        if (is_valid_ps2_id(&filename[i])) {
            memcpy(out_id, &filename[i], 11);
            out_id[11] = '\0';
            for (int j = 0; j < 4; j++) {
                out_id[j] = toupper((unsigned char)out_id[j]);
            }
            return 1;
        }
    }
    return 0;
}

#define SECTOR_SIZE     2048
#define ZSO_HEADER_SIZE 24
#define ZSO_MAX_BLOCK   65536
#define ZSO_MAX_ALIGN   11

typedef struct {
    FILE *f;
    int is_zso;
    // Solo para .zso
    unsigned long long total_size;
    unsigned int block_size;
    unsigned int align;
    long cached_block; // bloque ya descomprimido en zso_block, o -1
} DiscImage;

// Estaticos para no cargar el stack (la lectura no es reentrante)
static unsigned char zso_block[ZSO_MAX_BLOCK];
static unsigned char zso_comp[ZSO_MAX_BLOCK + (1 << ZSO_MAX_ALIGN)];

static int read_at(FILE *f, unsigned long long offset, void *buf, size_t len) {
    if (offset > 0x7FFFFFFFULL) return 0; // limite de fseek
    if (fseek(f, (long)offset, SEEK_SET) != 0) return 0;
    return fread(buf, 1, len, f) == len;
}

// Descomprime un bloque LZ4 "raw". Termina al completar dst_len bytes,
// porque con align > 0 la entrada puede traer relleno al final.
static int lz4_decompress(const unsigned char *src, size_t src_len,
                          unsigned char *dst, size_t dst_len) {
    size_t ip = 0, op = 0;

    while (ip < src_len) {
        unsigned int token = src[ip++];
        unsigned char b;

        // Literales
        size_t len = token >> 4;
        if (len == 15) {
            do {
                if (ip >= src_len) return 0;
                b = src[ip++];
                len += b;
            } while (b == 255);
        }
        if (len > src_len - ip || len > dst_len - op) return 0;
        memcpy(dst + op, src + ip, len);
        ip += len;
        op += len;
        if (op == dst_len) return 1;

        // Coincidencia (copia desde lo ya descomprimido)
        if (src_len - ip < 2) return 0;
        size_t offset = src[ip] | (src[ip + 1] << 8);
        ip += 2;
        if (offset == 0 || offset > op) return 0;

        len = token & 15;
        if (len == 15) {
            do {
                if (ip >= src_len) return 0;
                b = src[ip++];
                len += b;
            } while (b == 255);
        }
        len += 4;
        if (len > dst_len - op) return 0;
        while (len--) { // byte a byte: origen y destino pueden solaparse
            dst[op] = dst[op - offset];
            op++;
        }
        if (op == dst_len) return 1;
    }
    return 0;
}

static int zso_open(DiscImage *d) {
    unsigned char h[ZSO_HEADER_SIZE];
    if (!read_at(d->f, 0, h, sizeof(h))) return 0;
    if (memcmp(h, "ZISO", 4) != 0) return 0;

    d->total_size = (unsigned long long)read_u32_le(&h[8]) |
                    ((unsigned long long)read_u32_le(&h[12]) << 32);
    d->block_size = read_u32_le(&h[16]);
    d->align      = h[21];
    d->cached_block = -1;

    if (d->block_size < SECTOR_SIZE || d->block_size > ZSO_MAX_BLOCK ||
        d->block_size % SECTOR_SIZE != 0 || d->align > ZSO_MAX_ALIGN) {
        return 0;
    }
    return 1;
}

static int zso_read_sector(DiscImage *d, unsigned int lba, unsigned char *out) {
    unsigned long long pos = (unsigned long long)lba * SECTOR_SIZE;
    if (pos + SECTOR_SIZE > d->total_size) return 0;

    unsigned int block  = (unsigned int)(pos / d->block_size);
    unsigned int within = (unsigned int)(pos % d->block_size);

    if ((long)block != d->cached_block) {
        unsigned char idx[8];
        if (!read_at(d->f, ZSO_HEADER_SIZE + (unsigned long long)block * 4, idx, 8)) return 0;

        unsigned int cur  = read_u32_le(idx);
        unsigned int next = read_u32_le(idx + 4);
        unsigned long long start = (unsigned long long)(cur & 0x7FFFFFFF) << d->align;
        unsigned long long end   = (unsigned long long)(next & 0x7FFFFFFF) << d->align;

        // Bloque sin comprimir: leer el sector directamente
        if (cur & 0x80000000) return read_at(d->f, start + within, out, SECTOR_SIZE);

        if (end <= start || end - start > d->block_size + (1u << d->align)) return 0;
        size_t comp_len = (size_t)(end - start);

        // El ultimo bloque puede ser mas corto que block_size
        unsigned long long left = d->total_size - (unsigned long long)block * d->block_size;
        size_t raw_len = (left < d->block_size) ? (size_t)left : d->block_size;

        d->cached_block = -1;
        if (!read_at(d->f, start, zso_comp, comp_len)) return 0;
        if (!lz4_decompress(zso_comp, comp_len, zso_block, raw_len)) return 0;
        d->cached_block = (long)block;
    }

    memcpy(out, zso_block + within, SECTOR_SIZE);
    return 1;
}

static int read_sector(DiscImage *d, unsigned int lba, unsigned char *out) {
    if (d->is_zso) return zso_read_sector(d, lba, out);
    return read_at(d->f, (unsigned long long)lba * SECTOR_SIZE, out, SECTOR_SIZE);
}

// Lee el Primary Volume Descriptor (sector 16) y directorio raiz de una ISO9660
// para encontrar SYSTEM.CNF y extraer el ID real de BOOT2.
static int parse_system_cnf(DiscImage *d, char *out_id, int *is_multiloader) {
    unsigned char sector[SECTOR_SIZE];
    // Sector 16 = Primary Volume Descriptor
    if (!read_sector(d, 16, sector)) return 0;

    // Verificar firma "\x01CD001"
    if (sector[0] != 1 || memcmp(&sector[1], "CD001", 5) != 0) {
        return 0;
    }

    // Root Directory Record comienza en byte 156 del PVD
    unsigned int root_lba  = read_u32_le(&sector[156 + 2]);
    unsigned int root_size = read_u32_le(&sector[156 + 10]);

    if (root_lba == 0 || root_size == 0 || root_size > 65536) {
        return 0;
    }

    // Buscar SYSTEM.CNF en el directorio raiz (maximo 4 sectores)
    unsigned int sectors_to_read = (root_size + 2047) / 2048;
    if (sectors_to_read > 4) sectors_to_read = 4;

    unsigned int sys_cnf_lba  = 0;
    unsigned int sys_cnf_size = 0;

    for (unsigned int s = 0; s < sectors_to_read && sys_cnf_lba == 0; s++) {
        if (!read_sector(d, root_lba + s, sector)) break;
        unsigned int pos = 0;
        while (pos < 2048) {
            unsigned char rec_len = sector[pos];
            if (rec_len < 34) break;
            if (pos + rec_len > 2048) break;

            unsigned char name_len = sector[pos + 32];
            if (name_len >= 10 && pos + 33 + name_len <= 2048) {
                if (strncasecmp((char *)&sector[pos + 33], "SYSTEM.CNF", 10) == 0) {
                    sys_cnf_lba  = read_u32_le(&sector[pos + 2]);
                    sys_cnf_size = read_u32_le(&sector[pos + 10]);
                    break;
                }
            }
            pos += rec_len;
        }
    }

    if (sys_cnf_lba == 0 || sys_cnf_size == 0) {
        return 0;
    }

    // Leer SYSTEM.CNF (cabe en 1 sector)
    if (!read_sector(d, sys_cnf_lba, sector)) return 0;
    sector[(sys_cnf_size < 2047) ? sys_cnf_size : 2047] = '\0';

    // Buscar linea BOOT2
    char *boot_ptr = strstr((char *)sector, "BOOT2");
    if (!boot_ptr) return 0;

    // Detectar lanzadores multi-juego conocidos
    if (strstr(boot_ptr, "MULTILOA") || strstr(boot_ptr, "BOOT.ELF")) {
        if (is_multiloader) *is_multiloader = 1;
        return 0;
    }

    // Extraer el ID tras cdrom0:\ o cdrom0:/
    int boot_len = strlen(boot_ptr);
    if (boot_len > 80) boot_len = 80;
    for (int i = 0; i <= boot_len - 11; i++) {
        if (is_valid_ps2_id(&boot_ptr[i])) {
            memcpy(out_id, &boot_ptr[i], 11);
            out_id[11] = '\0';
            for (int j = 0; j < 4; j++) {
                out_id[j] = toupper((unsigned char)out_id[j]);
            }
            return 1;
        }
    }

    return 0;
}

int extract_id_from_disc_image(const char *filepath, int is_zso,
                               char *out_id, int *is_multiloader) {
    if (is_multiloader) *is_multiloader = 0;

    DiscImage d = {0};
    d.is_zso = is_zso;
    d.f = fopen(filepath, "rb");
    if (!d.f) return 0;

    int found = 0;
    if (!is_zso || zso_open(&d)) {
        found = parse_system_cnf(&d, out_id, is_multiloader);
    }
    fclose(d.f);
    return found;
}

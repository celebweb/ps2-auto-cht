#ifndef ISO_READER_H
#define ISO_READER_H

int is_valid_ps2_id(const char *str);
int has_valid_game_ext(const char *filename, int *is_iso_out);
int extract_id_from_filename(const char *filename, char *out_id);
// Lee SYSTEM.CNF dentro de una imagen .iso (is_zso = 0) o .zso (is_zso = 1).
// Devuelve 1 si encontro el ID (out_id necesita 12 bytes).
int extract_id_from_disc_image(const char *filepath, int is_zso,
                               char *out_id, int *is_multiloader);

#endif

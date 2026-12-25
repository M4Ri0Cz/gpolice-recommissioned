#ifndef GP_PRESENTATION_PACKS_H
#define GP_PRESENTATION_PACKS_H
/* Start-up check of the HD presentation packs (docs/GRAPHICS-MENU.md#hd-presentation).
 * Reads each pack's header and record table, and compares the sizes they
 * declare with the file. Pixel checksums are left to the loaders, which mark
 * a pack damaged if they still refuse it. Returns GP_PACK_PRESENT,
 * GP_PACK_MISSING, GP_PACK_DAMAGED or, for the HUD pack when
 * GP_HUD_PHOSPHOR=0, GP_PACK_OFF. */
int gp_presentation_probe(int pack,const char *path);
#endif

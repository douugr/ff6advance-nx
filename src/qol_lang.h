#ifndef QOL_LANG_H
#define QOL_LANG_H
/*
 * Final Fantasy VI — game text language. lang/ptbr.bin (tools/lang/build.py)
 * holds pieces that go over the ROM in memory; the ROM file is not touched.
 *
 *   Language = pt-BR | en      ; qol.ini [QoL]
 *
 * A change waits until the player is on the map with no dialogue open: open text
 * is still being read, and a menu has its font already loaded.
 */
void QolLangAfterConfig(void);
void QolLangBeforeFrame(void);
int  QolLangPortuguese(void);
int  QolLangAvailable(void);
void QolLangSet(int portuguese);

#endif

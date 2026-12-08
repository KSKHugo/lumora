/* Lumora – Sprachen der Oberfläche. MIT-Lizenz.
 *
 * Die Sprache folgt der Systemsprache der PSP (Deutsch, Englisch, Spanisch, Französisch,
 * Japanisch; alle anderen → Englisch). In ms0:/LUMORA/settings.txt kann mit
 * "language=de|en|es|fr|ja" eine feste Sprache gewählt werden ("auto" = Systemsprache).
 * "ui=blades|classic" wählt die Oberfläche des Startbildschirms, "sounds=on|off" die Klänge. */
#ifndef LUMORA_LANG_H
#define LUMORA_LANG_H

typedef enum { LANG_DE, LANG_EN, LANG_ES, LANG_FR, LANG_JA, LANG_COUNT } Lang;

typedef enum {
#define X(id, de, en, es, fr, ja) id,
#include "lang_strings.h"
#undef X
    T_COUNT
} TextId;

#define LANG_AUTO (-1)

void lm_lang_init(void);           /* Einstellung lesen; einmal beim Start */
const char *T(TextId id);          /* Text in der aktuellen Sprache */
Lang lm_lang_current(void);
int lm_lang_setting(void);         /* LANG_AUTO oder Lang */
void lm_lang_set(int setting);     /* ändern und in settings.txt speichern */
Lang lm_lang_system(void);         /* Systemsprache der PSP, abgebildet */
const char *lm_lang_name(Lang l);  /* "Deutsch", "English", … (immer in der eigenen Sprache) */
const char *lm_lang_code(Lang l);  /* "de", "en", … */

/* Weitere Einstellungen in settings.txt ("schlüssel=wert"); get gibt 1 zurück, wenn vorhanden. */
#include <stddef.h>
int lm_setting_get(const char *key, char *out, size_t cap);
void lm_setting_put(const char *key, const char *value);

#endif

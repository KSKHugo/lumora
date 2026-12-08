/* Lumora – Sprachen der Oberfläche. MIT-Lizenz. */
#include "lang.h"

#include <psputility.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../platform/fs.h"

#define SETTINGS_FILE LUMORA_ROOT "/settings.txt"

static const char *const k_text[T_COUNT][LANG_COUNT] = {
#define X(id, de, en, es, fr, ja) [id] = { de, en, es, fr, ja },
#include "lang_strings.h"
#undef X
};

static const char *const k_code[LANG_COUNT] = { "de", "en", "es", "fr", "ja" };
static const char *const k_name[LANG_COUNT] = { "Deutsch", "English", "Español", "Français", "日本語" };

static int s_setting = LANG_AUTO;
static Lang s_lang = LANG_EN;

Lang lm_lang_system(void)
{
    int v = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH;
    if (sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &v) < 0)
        return LANG_EN;
    switch (v) {
    case PSP_SYSTEMPARAM_LANGUAGE_GERMAN:   return LANG_DE;
    case PSP_SYSTEMPARAM_LANGUAGE_SPANISH:  return LANG_ES;
    case PSP_SYSTEMPARAM_LANGUAGE_FRENCH:   return LANG_FR;
    case PSP_SYSTEMPARAM_LANGUAGE_JAPANESE: return LANG_JA;
    default:                                return LANG_EN;
    }
}

static void apply(void)
{
    s_lang = s_setting == LANG_AUTO ? lm_lang_system() : (Lang)s_setting;
}

/* ---------------------------------------------------------------- settings.txt
 * Zeilen "schlüssel=wert". Beim Ändern bleiben die übrigen Zeilen erhalten. */

int lm_setting_get(const char *key, char *out, size_t cap)
{
    size_t n = 0, kl = strlen(key);
    char *buf = lm_fs_read_all(SETTINGS_FILE, &n);
    int found = 0;
    if (!buf)
        return 0;
    for (size_t i = 0; i + kl < n && !found; i++) {
        if ((i == 0 || buf[i - 1] == '\n') && memcmp(buf + i, key, kl) == 0 && buf[i + kl] == '=') {
            size_t v = i + kl + 1, e = v;
            while (e < n && buf[e] != '\n' && buf[e] != '\r')
                e++;
            size_t len = e - v < cap - 1 ? e - v : cap - 1;
            memcpy(out, buf + v, len);
            out[len] = 0;
            found = 1;
        }
    }
    free(buf);
    return found;
}

void lm_setting_put(const char *key, const char *value)
{
    size_t n = 0, kl = strlen(key);
    char *buf = lm_fs_read_all(SETTINGS_FILE, &n);
    char out[1024];
    size_t o = 0;
    /* übrige Zeilen übernehmen */
    for (size_t i = 0; buf && i < n;) {
        size_t e = i;
        while (e < n && buf[e] != '\n')
            e++;
        size_t len = e - i;
        int same = len > kl && memcmp(buf + i, key, kl) == 0 && buf[i + kl] == '=';
        if (!same && len > 0 && o + len + 1 < sizeof(out) - 64) {
            memcpy(out + o, buf + i, len);
            o += len;
            out[o++] = '\n';
        }
        i = e + 1;
    }
    free(buf);
    o += (size_t)snprintf(out + o, sizeof(out) - o, "%s=%s\n", key, value);
    lm_fs_write_all(SETTINGS_FILE, out, o);
}

void lm_lang_init(void)
{
    s_setting = LANG_AUTO;
    char v[8];
    if (lm_setting_get("language", v, sizeof(v)))
        for (int l = 0; l < LANG_COUNT; l++)
            if (strncmp(v, k_code[l], 2) == 0)
                s_setting = l;
    apply();
}

const char *T(TextId id)
{
    if ((unsigned)id >= T_COUNT)
        return "?";
    const char *s = k_text[id][s_lang];
    return s ? s : k_text[id][LANG_EN];
}

Lang lm_lang_current(void) { return s_lang; }
int lm_lang_setting(void) { return s_setting; }
const char *lm_lang_name(Lang l) { return (unsigned)l < LANG_COUNT ? k_name[l] : "?"; }
const char *lm_lang_code(Lang l) { return (unsigned)l < LANG_COUNT ? k_code[l] : "en"; }

void lm_lang_set(int setting)
{
    s_setting = setting >= 0 && setting < LANG_COUNT ? setting : LANG_AUTO;
    apply();
    lm_setting_put("language", s_setting == LANG_AUTO ? "auto" : k_code[s_setting]);
}

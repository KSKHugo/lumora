/* Lumora – Bildschirme der Hülle. MIT-Lizenz. */
#ifndef LUMORA_SCREENS_H
#define LUMORA_SCREENS_H

#include <stddef.h>

typedef enum { VIEW_ASPECT, VIEW_FULL, VIEW_ORIGINAL, VIEW_COUNT } ViewMode;

typedef struct {
    ViewMode view;
    int smooth;      /* 1 = weicher Filter */
    int slot;        /* aktueller Spielstand-Slot 0–9 */
} Settings;

extern Settings g_settings;
extern volatile int g_quit_requested;
extern int g_has_launcher;

/* ROM-Auswahl. Rückgabe: 1 = Pfad gewählt, 0 = Programm beenden. */
int lm_screen_browser(const char *system_name, char *out_path, size_t out_size);

typedef enum { PAUSE_RESUME, PAUSE_QUIT_GAME } PauseResult;
PauseResult lm_screen_pause(const char *game_title);

/* Spielbild gemäß Einstellungen zeichnen (dim: 0xFFFFFFFF = normal). */
void draw_game_frame(unsigned int modulate);

void lm_screen_message(const char *title, const char *text);

#endif

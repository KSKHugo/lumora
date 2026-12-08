/* Lumora – Gestaltung: Farben, Schrift, Hintergrund, Kopf- und Fußzeile. MIT-Lizenz. */
#ifndef LUMORA_THEME_H
#define LUMORA_THEME_H

#include <stddef.h>
#include <stdint.h>

#include "../platform/gfx.h"

/* Markenfarben */
#define C_NAVY_TOP  RGB(0x1A, 0x21, 0x50)
#define C_NAVY_BOT  RGB(0x07, 0x0A, 0x19)
#define C_CYAN      RGB(0x38, 0xE1, 0xFF)
#define C_VIOLET    RGB(0x8B, 0x5C, 0xF6)
#define C_PINK      RGB(0xF4, 0x72, 0xB6)
#define C_TEXT      RGB(0xEE, 0xF1, 0xFF)
#define C_MUTED     RGBA(0xFF, 0xFF, 0xFF, 0xA0)
#define C_DIM       RGBA(0xFF, 0xFF, 0xFF, 0x70)
#define C_INK       RGB(0x0B, 0x0F, 0x26)

typedef enum { FONT_REGULAR, FONT_BOLD } FontKind;
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } TextAlign;
typedef enum { BTN_CROSS, BTN_CIRCLE, BTN_TRIANGLE, BTN_SQUARE } ButtonGlyph;

void lm_theme_init(void);
void lm_theme_shutdown(void);
void lm_theme_tick(void);
void lm_theme_debug(const char *when);   /* Animationszeit weiterzählen */

float lm_text_draw(FontKind f, float x, float y, float size, uint32_t color, TextAlign a, const char *s);
float lm_text_width(FontKind f, float size, const char *s);
/* Hochkant von unten nach oben. x = Grundlinie (die Schrift liegt links davon),
 * y = Anfang (ALIGN_LEFT), Mitte (ALIGN_CENTER) oder Ende (ALIGN_RIGHT) der Zeile. */
void lm_text_draw_up(FontKind f, float x, float y, float size, uint32_t color, TextAlign a, const char *s);
/* Kürzt s (UTF-8) so, dass es höchstens maxw breit ist; hängt dann "…" an. */
void lm_text_fit(FontKind f, float size, char *s, size_t cap, float maxw);

void lm_theme_background(uint32_t top, uint32_t bottom);
void lm_theme_header(const char *title, const char *subtitle);
/* Fußzeile: abwechselnd Glyph-Typ und Text, z. B. BTN_CROSS, "Spielen", -1 */
void lm_theme_hints(int count, const ButtonGlyph *glyphs, const char *const *labels, const char *right);
void lm_theme_glyph(ButtonGlyph g, float cx, float cy);
void lm_theme_row(float x, float y, float w, float h, int selected);
void lm_theme_toast(const char *text);

#endif

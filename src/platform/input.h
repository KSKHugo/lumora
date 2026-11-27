/* Lumora – Tasten der PSP. MIT-Lizenz. */
#ifndef LUMORA_INPUT_H
#define LUMORA_INPUT_H

#include <stdint.h>

void input_init(void);
void input_update(void);          /* einmal pro Frame */
uint32_t input_held(void);        /* PSP_CTRL_*-Bits, Analogstick als Steuerkreuz */
uint32_t input_pressed(void);     /* neu gedrückt seit letztem Frame */
uint32_t input_repeat(void);      /* wie pressed, mit Tastenwiederholung fürs Menü */
void input_wait_release(void);    /* blockiert, bis alle Tasten losgelassen sind */

/* Selbsttest: simulierte Tasten {von_frame, bis_frame, PSP_CTRL-Bits}. */
typedef struct { uint32_t from, to, buttons; } InputStep;
void input_set_script(const InputStep *steps, int count);
uint32_t input_frame(void);

#endif

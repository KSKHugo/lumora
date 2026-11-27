/* Lumora – Tasten der PSP. MIT-Lizenz. */
#include "input.h"

#include <pspctrl.h>
#include <pspdisplay.h>

#define ANALOG_DEADZONE 48
#define REPEAT_DELAY 18
#define REPEAT_RATE 4

static uint32_t s_held, s_prev;
static int s_repeat_timer;
static const InputStep *s_script;
static int s_script_len;
static uint32_t s_frame;

void lm_input_set_script(const InputStep *steps, int count)
{
    s_script = steps;
    s_script_len = count;
    s_frame = 0;
}

uint32_t lm_input_frame(void) { return s_frame; }

void lm_input_init(void)
{
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
}

void lm_input_update(void)
{
    SceCtrlData pad;
    sceCtrlPeekBufferPositive(&pad, 1);

    uint32_t b = pad.Buttons;
    if (pad.Lx < 128 - ANALOG_DEADZONE) b |= PSP_CTRL_LEFT;
    if (pad.Lx > 128 + ANALOG_DEADZONE) b |= PSP_CTRL_RIGHT;
    if (pad.Ly < 128 - ANALOG_DEADZONE) b |= PSP_CTRL_UP;
    if (pad.Ly > 128 + ANALOG_DEADZONE) b |= PSP_CTRL_DOWN;

    s_frame++;
    for (int i = 0; i < s_script_len; i++)
        if (s_frame >= s_script[i].from && s_frame <= s_script[i].to)
            b |= s_script[i].buttons;

    s_prev = s_held;
    s_held = b;

    const uint32_t dirs = PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER;
    if (s_held & dirs)
        s_repeat_timer++;
    else
        s_repeat_timer = 0;
}

uint32_t lm_input_held(void) { return s_held; }

uint32_t lm_input_pressed(void) { return s_held & ~s_prev; }

uint32_t lm_input_repeat(void)
{
    uint32_t r = lm_input_pressed();
    const uint32_t dirs = PSP_CTRL_UP | PSP_CTRL_DOWN | PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER;
    if (s_repeat_timer > REPEAT_DELAY && ((s_repeat_timer - REPEAT_DELAY) % REPEAT_RATE) == 0)
        r |= s_held & dirs;
    return r;
}

void lm_input_wait_release(void)
{
    do {
        sceDisplayWaitVblankStart();
        lm_input_update();
    } while (s_held);
}

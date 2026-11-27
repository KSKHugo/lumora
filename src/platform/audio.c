/* Lumora – Tonausgabe mit Resampler und dynamischer Ratenanpassung. MIT-Lizenz.
 *
 * Der Emulator liefert Ton in seiner eigenen Abtastrate (z. B. 65 536 Hz bei gpSP).
 * Wir rechnen linear auf 44 100 Hz um und passen das Verhältnis leicht an den
 * Füllstand des Ringpuffers an. So laufen Bild (V-Sync, 59,94 Hz) und Ton ohne
 * Knacksen synchron, obwohl die Bildraten der Konsolen leicht abweichen. */
#include "audio.h"

#include <math.h>
#include <pspaudio.h>
#include <pspkernel.h>
#include <string.h>

#define OUT_RATE 44100
#define CHUNK    1024          /* Frames pro Ausgabeblock (~23 ms) */
#define RING     8192          /* Frames im Ringpuffer, Zweierpotenz */
#define TARGET   (CHUNK * 3)   /* gewünschter Füllstand */
#define MAX_SKEW 0.005         /* ±0,5 % Ratenanpassung */

static int16_t s_ring[RING * 2];
static volatile uint32_t s_rd, s_wr;
static volatile int s_running;
static SceUID s_thread = -1;

static double s_in_rate = 32768.0;
static double s_pos;           /* Position im aktuellen Eingabeblock, >= -1 */
static int16_t s_prev_l, s_prev_r;

static int lm_audio_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    static int16_t __attribute__((aligned(64))) out[CHUNK * 2];

    while (s_running) {
        uint32_t avail = s_wr - s_rd;
        uint32_t n = avail < CHUNK ? avail : CHUNK;
        for (uint32_t i = 0; i < n; i++) {
            uint32_t idx = (s_rd + i) & (RING - 1);
            out[2 * i] = s_ring[2 * idx];
            out[2 * i + 1] = s_ring[2 * idx + 1];
        }
        if (n < CHUNK)
            memset(out + 2 * n, 0, (CHUNK - n) * 2 * sizeof(int16_t));
        s_rd += n;
        sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, out);
    }
    return 0;
}

void lm_audio_init(void)
{
    sceAudioSRCChReserve(CHUNK, OUT_RATE, 2);
    s_running = 1;
    s_thread = sceKernelCreateThread("lumora_audio", lm_audio_thread, 0x12, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (s_thread >= 0)
        sceKernelStartThread(s_thread, 0, NULL);
}

void lm_audio_shutdown(void)
{
    s_running = 0;
    if (s_thread >= 0) {
        sceKernelWaitThreadEnd(s_thread, NULL);
        sceKernelDeleteThread(s_thread);
        s_thread = -1;
    }
    sceAudioSRCChRelease();
}

void lm_audio_set_input_rate(double rate)
{
    s_in_rate = rate > 1000.0 ? rate : 32768.0;
    lm_audio_clear();
}

void lm_audio_clear(void)
{
    s_rd = s_wr;
    s_pos = 0.0;
    s_prev_l = s_prev_r = 0;
}

size_t lm_audio_push(const int16_t *data, size_t frames)
{
    if (!frames)
        return 0;

    uint32_t fill = s_wr - s_rd;
    double skew = (double)((int)TARGET - (int)fill) / (double)TARGET;
    if (skew > 1.0) skew = 1.0;
    if (skew < -1.0) skew = -1.0;
    /* Puffer leer → etwas mehr Ausgabe erzeugen; Puffer voll → etwas weniger. */
    double step = s_in_rate / (OUT_RATE * (1.0 + MAX_SKEW * skew));

    double pos = s_pos;
    uint32_t wr = s_wr;
    for (;;) {
        int i = (int)floor(pos);
        if (i + 1 >= (int)frames)
            break;
        float f = (float)(pos - i);
        int16_t al = i < 0 ? s_prev_l : data[2 * i];
        int16_t ar = i < 0 ? s_prev_r : data[2 * i + 1];
        int16_t bl = data[2 * (i + 1)];
        int16_t br = data[2 * (i + 1) + 1];
        if (wr - s_rd < RING) {
            uint32_t idx = wr & (RING - 1);
            s_ring[2 * idx] = (int16_t)(al + (bl - al) * f);
            s_ring[2 * idx + 1] = (int16_t)(ar + (br - ar) * f);
            wr++;
        }
        pos += step;
    }
    s_wr = wr;
    s_pos = pos - (double)frames;
    s_prev_l = data[2 * (frames - 1)];
    s_prev_r = data[2 * (frames - 1) + 1];
    return frames;
}

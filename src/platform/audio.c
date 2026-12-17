/* Lumora – Tonausgabe mit Resampler und dynamischer Ratenanpassung. MIT-Lizenz.
 *
 * Der Emulator liefert Ton in seiner eigenen Abtastrate (z. B. 65 536 Hz bei gpSP).
 * Wir rechnen linear auf 44 100 Hz um und passen das Verhältnis leicht an den
 * Füllstand des Ringpuffers an. So laufen Bild (V-Sync, 59,94 Hz) und Ton ohne
 * Knacksen synchron, obwohl die Bildraten der Konsolen leicht abweichen.
 *
 * Die PSP rechnet nur einfach genaue Gleitkommazahlen in Hardware; double wird
 * in Software nachgebildet und ist sehr langsam. Pro Ausgabe-Sample wird deshalb
 * nur mit ganzen Zahlen gerechnet (Festkomma 16.16), Gleitkomma nur einmal pro
 * Aufruf. */
#include "audio.h"

#include <pspaudio.h>
#include <pspkernel.h>
#include <string.h>

#define OUT_RATE 44100
#define CHUNK    1024          /* Frames pro Ausgabeblock (~23 ms) */
#define RING     8192          /* Frames im Ringpuffer, Zweierpotenz */
#define TARGET   (CHUNK * 3)   /* gewünschter Füllstand */
#define SKIP_BELOW  (CHUNK * 2)      /* darunter lassen Kerne das Zeichnen aus */
#define HURRY_BELOW (CHUNK * 5 / 2)  /* darunter wartet das Spiel nicht auf den Bildschirm */
#define MAX_SKEW 0.005f        /* ±0,5 % Ratenanpassung */

static int16_t s_ring[RING * 2];
static volatile uint32_t s_rd, s_wr;
static volatile int s_running;
static volatile uint32_t s_underruns;
static SceUID s_thread = -1;

static float s_in_rate = 32768.0f;
static int s_idx;              /* Position im aktuellen Eingabeblock, >= -1 */
static uint32_t s_frac;        /* Nachkommaanteil, 16 Bit */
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
        if (n < CHUNK) {
            memset(out + 2 * n, 0, (CHUNK - n) * 2 * sizeof(int16_t));
            s_underruns++;
        }
        s_rd += n;
        sceAudioSRCOutputBlocking(PSP_AUDIO_VOLUME_MAX, out);
    }
    return 0;
}

/* Puffer sofort auf den Zielfüllstand bringen (mit Stille). Sonst startet er leer, und die
 * Ratenanpassung (±0,5 %) bräuchte rund 14 s, um ihn aufzufüllen – so lange stünde er ständig kurz
 * vor dem Leerlaufen: Kerne ließen Bilder aus (Auto-Frameskip), und schon kleine Verzögerungen
 * knackten. Gilt beim Start und nach jedem Pause-Menü. */
static void prefill(void)
{
    uint32_t wr = s_wr;
    for (uint32_t i = 0; i < TARGET; i++) {
        uint32_t idx = (wr - TARGET + i) & (RING - 1);
        s_ring[2 * idx] = s_ring[2 * idx + 1] = 0;
    }
    s_rd = wr - TARGET;
}

void lm_audio_init(void)
{
    prefill();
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
    s_in_rate = rate > 1000.0 ? (float)rate : 32768.0f;
    lm_audio_clear();
}

void lm_audio_clear(void)
{
    prefill();
    s_idx = 0;
    s_frac = 0;
    s_prev_l = s_prev_r = 0;
}

unsigned lm_audio_fill_percent(void)
{
    /* 100 % = doppelter Zielfüllstand; der Zielwert selbst liegt bei 50 %. */
    uint32_t fill = s_wr - s_rd;
    uint32_t p = fill * 50u / TARGET;
    return p > 100 ? 100 : p;
}

int lm_audio_underrun_likely(void)
{
    /* Kerne mit Auto-Frameskip lassen das Zeichnen aus, solange dies gilt. Unter zwei Blöcken
     * (~46 ms) statt erst unter einem: Die Ausgabe holt immer einen ganzen Block auf einmal. Bei
     * weniger als einem Block Vorrat ist der nächste Aussetzer kaum noch zu verhindern, und das
     * Spiel fällt so weit zurück, dass die Taktung neu ansetzt. */
    return (s_wr - s_rd) < SKIP_BELOW;
}

int lm_audio_low(void)
{
    /* Liefert der Kern (fast) keinen Ton, füllt auch Vorarbeiten den Puffer nicht: Dann normal
     * warten, sonst liefe das Spiel ungebremst. Ein Bild bringt bei 60 Hz 735 Frames Ton. */
    static uint32_t last_wr;
    uint32_t made = s_wr - last_wr;
    last_wr = s_wr;
    return made >= OUT_RATE / 120 && (s_wr - s_rd) < HURRY_BELOW;
}

uint32_t lm_audio_underruns(void)
{
    return s_underruns;
}

size_t lm_audio_push(const int16_t *data, size_t frames)
{
    if (!frames)
        return 0;

    int fill = (int)(s_wr - s_rd);
    float skew = (float)(TARGET - fill) / (float)TARGET;
    if (skew > 1.0f) skew = 1.0f;
    if (skew < -1.0f) skew = -1.0f;
    /* Puffer leer → etwas mehr Ausgabe erzeugen; Puffer voll → etwas weniger. */
    uint32_t step = (uint32_t)(s_in_rate / ((float)OUT_RATE * (1.0f + MAX_SKEW * skew)) * 65536.0f);
    uint32_t step_int = step >> 16, step_frac = step & 0xFFFF;

    int i = s_idx;
    uint32_t frac = s_frac;
    uint32_t wr = s_wr;
    const uint32_t rd = s_rd;
    while (i + 1 < (int)frames) {
        int al = i < 0 ? s_prev_l : data[2 * i];
        int ar = i < 0 ? s_prev_r : data[2 * i + 1];
        int bl = data[2 * (i + 1)];
        int br = data[2 * (i + 1) + 1];
        if (wr - rd < RING) {
            /* 15 Bit Gewicht: Differenz (max. 17 Bit) × Gewicht passt in 32 Bit. */
            int w = (int)(frac >> 1);
            uint32_t idx = wr & (RING - 1);
            s_ring[2 * idx] = (int16_t)(al + (((bl - al) * w) >> 15));
            s_ring[2 * idx + 1] = (int16_t)(ar + (((br - ar) * w) >> 15));
            wr++;
        }
        frac += step_frac;
        i += (int)step_int + (int)(frac >> 16);
        frac &= 0xFFFF;
    }
    s_wr = wr;
    s_idx = i - (int)frames;
    s_frac = frac;
    s_prev_l = data[2 * (frames - 1)];
    s_prev_r = data[2 * (frames - 1) + 1];
    return frames;
}

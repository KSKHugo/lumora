/* Lumora – kurze Klänge der Oberfläche. MIT-Lizenz.
 *
 * Die Klänge werden beim Start berechnet (keine Tondateien): Das Wischen beim Blattwechsel ist
 * Rauschen durch einen Bandpass, dessen Mittenfrequenz mit der Lautstärke steigt und wieder
 * fällt, dazu ein leiser Anschlag. Es wandert im Stereobild in die Richtung, in die sich die
 * Blätter bewegen.
 *
 * Ein eigener Tonkanal mit eigenem Thread spielt sie ab; der Thread schläft, solange nichts klingt. */
#include "platform/sfx.h"

#include <math.h>
#include <pspaudio.h>
#include <pspkernel.h>
#include <stdint.h>
#include <stdlib.h>

#define RATE 44100
#define BLOCK 512                      /* Frames je Ausgabeblock (Vielfaches von 64) */
#define SWOOSH_SEC 0.26f

static int16_t *s_buf[SFX_COUNT];
static int s_len;                      /* Frames je Klang, Vielfaches von BLOCK */
static int s_ch = -1;
static SceUID s_sema = -1, s_thread = -1;
static volatile int s_req = -1, s_run;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Wischen; dir = -1 wandert nach links, +1 nach rechts */
static void make_swoosh(int16_t *out, int frames, int dir)
{
    uint32_t seed = 0x1234567u;
    float low = 0, band = 0, peak = 0;
    float *tmp = malloc(sizeof(float) * 2 * frames);
    if (!tmp)
        return;
    const float ta = 0.055f, td = 0.075f, pi = 3.14159265f;
    for (int i = 0; i < frames; i++) {
        float t = (float)i / RATE;
        /* Hüllkurve: weich an, dann abklingen */
        float env = t < ta ? sinf(0.5f * pi * t / ta) : expf(-(t - ta) / td);
        env *= clampf((SWOOSH_SEC - t) / 0.03f, 0.0f, 1.0f);              /* sauberes Ende */
        /* Bandpass (Chamberlin-Zustandsfilter), heller, je lauter */
        float fc = 550.0f + 2900.0f * powf(env, 0.8f);
        float f = 2.0f * sinf(pi * fc / RATE), q = 0.75f;
        seed = seed * 1664525u + 1013904223u;
        float noise = (float)(int32_t)seed / 2147483648.0f;
        low += f * band;
        float high = noise - low - q * band;
        band += f * high;
        float s = (band + 0.35f * low) * env;
        /* leiser Anschlag am Anfang */
        if (t < 0.012f)
            s += 0.18f * sinf(2 * pi * 1750.0f * t) * (1.0f - t / 0.012f);
        /* Stereobild: von einer Seite zur anderen (0 = links, 1 = rechts) */
        float u = clampf(t / (SWOOSH_SEC * 0.75f), 0.0f, 1.0f);
        u = u * u * (3 - 2 * u);
        float p = dir < 0 ? 0.8f - 0.6f * u : 0.2f + 0.6f * u;
        tmp[2 * i] = s * cosf(p * 0.5f * pi);
        tmp[2 * i + 1] = s * sinf(p * 0.5f * pi);
        float a = fabsf(tmp[2 * i]) > fabsf(tmp[2 * i + 1]) ? fabsf(tmp[2 * i]) : fabsf(tmp[2 * i + 1]);
        if (a > peak)
            peak = a;
    }
    float g = peak > 0 ? 0.42f * 32767.0f / peak : 0;   /* gut hörbar, aber nicht laut */
    for (int i = 0; i < 2 * frames; i++)
        out[i] = (int16_t)clampf(tmp[i] * g, -32767.0f, 32767.0f);
    free(tmp);
}

static int sfx_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    while (s_run) {
        sceKernelWaitSema(s_sema, 1, NULL);
        int cur = -1, pos = 0;
        while (s_run) {
            int r = s_req;
            if (r >= 0) {           /* neuer Klang ersetzt den laufenden */
                s_req = -1;
                cur = r;
                pos = 0;
            }
            if (cur < 0)
                break;
            sceAudioOutputPannedBlocking(s_ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, s_buf[cur] + pos * 2);
            pos += BLOCK;
            if (pos >= s_len)
                cur = -1;
        }
    }
    return 0;
}

void lm_sfx_init(void)
{
    if (s_ch >= 0)
        return;
    s_len = ((int)(SWOOSH_SEC * RATE) + BLOCK - 1) / BLOCK * BLOCK;
    for (int i = 0; i < SFX_COUNT; i++) {
        s_buf[i] = calloc((size_t)s_len * 2, sizeof(int16_t));
        if (!s_buf[i])
            return;
    }
    make_swoosh(s_buf[SFX_SWOOSH_LEFT], s_len, -1);
    make_swoosh(s_buf[SFX_SWOOSH_RIGHT], s_len, +1);

    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO);
    if (ch < 0)
        return;
    s_sema = sceKernelCreateSema("lumora_sfx", 0, 0, 1, NULL);
    s_run = 1;
    s_thread = sceKernelCreateThread("lumora_sfx", sfx_thread, 0x12, 0x2000, PSP_THREAD_ATTR_USER, NULL);
    if (s_sema < 0 || s_thread < 0) {
        s_run = 0;
        sceAudioChRelease(ch);
        return;
    }
    s_ch = ch;
    sceKernelStartThread(s_thread, 0, NULL);
}

void lm_sfx_shutdown(void)
{
    if (s_ch < 0)
        return;
    s_run = 0;
    sceKernelSignalSema(s_sema, 1);
    sceKernelWaitThreadEnd(s_thread, NULL);
    sceKernelDeleteThread(s_thread);
    sceKernelDeleteSema(s_sema);
    sceAudioChRelease(s_ch);
    s_ch = -1;
}

void lm_sfx_play(Sfx s)
{
    if (s_ch < 0 || s < 0 || s >= SFX_COUNT)
        return;
    s_req = (int)s;
    sceKernelSignalSema(s_sema, 1);
}

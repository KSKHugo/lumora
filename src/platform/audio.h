/* Lumora – Tonausgabe mit Resampler und dynamischer Ratenanpassung. MIT-Lizenz. */
#ifndef LUMORA_AUDIO_H
#define LUMORA_AUDIO_H

#include <stddef.h>
#include <stdint.h>

void audio_init(void);
void audio_shutdown(void);
void audio_set_input_rate(double rate);
void audio_clear(void);
/* Interleaved Stereo (L, R). Gibt die Anzahl verarbeiteter Frames zurück. */
size_t audio_push(const int16_t *data, size_t frames);

#endif

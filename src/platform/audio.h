/* Lumora – Tonausgabe mit Resampler und dynamischer Ratenanpassung. MIT-Lizenz. */
#ifndef LUMORA_AUDIO_H
#define LUMORA_AUDIO_H

#include <stddef.h>
#include <stdint.h>

void lm_audio_init(void);
void lm_audio_shutdown(void);
void lm_audio_set_input_rate(double rate);
void lm_audio_clear(void);
/* Interleaved Stereo (L, R). Gibt die Anzahl verarbeiteter Frames zurück. */
size_t lm_audio_push(const int16_t *data, size_t frames);

/* Füllstand des Puffers für die Auto-Frameskip der Kerne (0–100, Ziel 50). */
unsigned lm_audio_fill_percent(void);
int lm_audio_underrun_likely(void);
/* Vorrat deutlich unter dem Ziel: Das Spiel soll vorarbeiten, statt auf den Bildschirm zu warten.
 * Einmal je Spielbild aufrufen. */
int lm_audio_low(void);
/* Anzahl Ausgabeblöcke, die seit dem Start nicht voll waren (für das Protokoll). */
uint32_t lm_audio_underruns(void);

#endif

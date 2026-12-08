/* Lumora – kurze Klänge der Oberfläche (eigener Tonkanal, beim Start berechnet). MIT-Lizenz. */
#ifndef LUMORA_SFX_H
#define LUMORA_SFX_H

typedef enum {
    SFX_SWOOSH_LEFT,    /* Wischen, wandert von rechts nach links (nächstes Blatt) */
    SFX_SWOOSH_RIGHT,   /* Wischen, wandert von links nach rechts (vorheriges Blatt) */
    SFX_COUNT
} Sfx;

void lm_sfx_init(void);
void lm_sfx_shutdown(void);
/* Spielt einen Klang ab; ein laufender Klang wird ersetzt. Ohne lm_sfx_init wirkungslos. */
void lm_sfx_play(Sfx s);

#endif

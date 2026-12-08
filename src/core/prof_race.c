/*
 * Messversion für RACE (Neo Geo Pocket): zerlegt die Rechenzeit des Kerns, damit klar wird,
 * wo sich Beschleunigen lohnt. Nur in lumora_race eingebunden (siehe CMakeLists.txt).
 *
 * Der Kern selbst bleibt unverändert: Seine Funktionen werden beim Linken umgeleitet
 * (-Wl,--wrap=…), der HALT-Befehl wird in der Befehlstabelle durch eine zählende Fassung ersetzt.
 *
 * Gemessen wird je Bild:
 *   - Zeilen:  myGraphicsBlitLine (Zeichnen einer Bildzeile)
 *   - Z80:     ngpSoundExecute (Tonprozessor nachholen) – Zeit und Anzahl der Aufrufe
 *   - Mischen: sound_update + dac_update (Ton für das Bild erzeugen)
 *   - Prozessor: der Rest der Kernzeit (TLCS-900H samt Zeitgebern und Speicherzugriffen)
 *   - HALT:    Anteil der Prozessortakte, die das Spiel im HALT-Befehl wartet
 *   - Warteschleifen: Anteil der Takte, die der Lumora-Patch in Warteschleifen überspringt
 *   - Stellen: Stichprobe des Programmzählers je Bildzeile, je Fenster ausgegeben; eine
 *              Warteschleife ohne HALT zeigt sich als wenige Adressen mit großem Anteil
 */
#include <pspkernel.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "platform/audio.h"
#include "platform/fs.h"

/* aus RACE */
extern int (*instr_table[256])();
extern int halt(void);
extern unsigned int gen_regsPC;
extern unsigned char mainram[];
/* Lumora-Patch: übersprungene Takte in Warteschleifen (schwach: fehlt ohne den Patch) */
extern unsigned int tlcs_idle_skipped __attribute__((weak));
void __real_myGraphicsBlitLine(unsigned char render);
void __real_ngpSoundExecute(void);
void __real_sound_update(uint16_t *chip_buffer, int length_bytes);
void __real_dac_update(uint16_t *dac_buffer, int length_bytes);

#define NOW() sceKernelGetSystemTimeLow()
#define CPU_CYCLES_PER_FRAME (6144000 / 60)
#define PROF_WINDOW 600
#define HOT_SLOTS 1024

typedef struct {
    uint64_t core, lines, z80, mix;   /* µs */
    uint32_t frames, line_calls, rendered, z80_calls, halts, timer_calls, idle, low, fill_min, fill_sum;
} Acc;

static Acc s_win, s_all;
static int s_ready;
static float s_timer_cost;            /* µs je Aufruf von sceKernelGetSystemTimeLow */

typedef struct { uint32_t pc, n; } Hot;
static Hot s_hot[HOT_SLOTS];
static uint32_t s_hot_total, s_hot_lost;

static int prof_halt(void)
{
    s_win.halts++;
    return halt();
}

static void setup(void)
{
    s_ready = 1;
    instr_table[0x05] = prof_halt;    /* 0x05 = HALT */
    uint32_t t0 = NOW();
    for (int i = 0; i < 1000; i++)
        (void)NOW();
    s_timer_cost = (NOW() - t0) / 1000.0f;
    lm_fs_log("[Prof] RACE-Messversion aktiv, Zeitmessung kostet %.2f µs je Aufruf\n", s_timer_cost);
}

static void hot_add(uint32_t pc)
{
    pc &= 0xFFFFFF;
    uint32_t h = (pc * 2654435761u) >> 24;
    for (int i = 0; i < 16; i++) {
        Hot *e = &s_hot[(h + i) & (HOT_SLOTS - 1)];
        if (e->n == 0) { e->pc = pc; e->n = 1; s_hot_total++; return; }
        if (e->pc == pc) { e->n++; s_hot_total++; return; }
    }
    s_hot_lost++;
    s_hot_total++;
}

void __wrap_myGraphicsBlitLine(unsigned char render)
{
    hot_add(gen_regsPC);
    uint32_t t = NOW();
    __real_myGraphicsBlitLine(render);
    s_win.lines += NOW() - t;
    s_win.line_calls++;
    s_win.rendered += render ? 1 : 0;
    s_win.timer_calls += 2;
}

void __wrap_ngpSoundExecute(void)
{
    uint32_t t = NOW();
    __real_ngpSoundExecute();
    s_win.z80 += NOW() - t;
    s_win.z80_calls++;
    s_win.timer_calls += 2;
}

void __wrap_sound_update(uint16_t *chip_buffer, int length_bytes)
{
    uint32_t t = NOW();
    __real_sound_update(chip_buffer, length_bytes);
    s_win.mix += NOW() - t;
    s_win.timer_calls += 2;
}

void __wrap_dac_update(uint16_t *dac_buffer, int length_bytes)
{
    uint32_t t = NOW();
    __real_dac_update(dac_buffer, length_bytes);
    s_win.mix += NOW() - t;
    s_win.timer_calls += 2;
}

static void report(const char *label, const Acc *a)
{
    if (a->frames == 0)
        return;
    float f = (float)a->frames;
    float core = a->core / 1000.0f / f, lines = a->lines / 1000.0f / f;
    float z80 = a->z80 / 1000.0f / f, mix = a->mix / 1000.0f / f;
    float meas = a->timer_calls * s_timer_cost / 1000.0f / f;
    float cpu = core - lines - z80 - mix;
    lm_fs_log("[Prof] %s je Bild %.2f ms: Prozessor %.2f, Z80 %.2f (%.0f Aufrufe), Zeilen %.2f "
              "(%.0f Aufrufe, %.0f %% der Bilder gezeichnet), Mischen %.2f; Messaufwand ca. %.2f; "
              "HALT %.1f %%, übersprungene Warteschleifen %.1f %% der Takte\n",
              label, core, cpu, z80, a->z80_calls / f, lines, a->line_calls / f,
              a->line_calls ? a->rendered * 100.0f / a->line_calls : 0.0f, mix, meas,
              a->halts * 8 * 100.0f / (CPU_CYCLES_PER_FRAME * f), a->idle * 100.0f / (CPU_CYCLES_PER_FRAME * f));
}

/* häufigste Stellen des Programmzählers seit dem letzten Bericht, danach Tabelle leeren */
static void hot_report(void)
{
    if (s_hot_total == 0)
        return;
    char buf[256];
    int len = snprintf(buf, sizeof(buf), "[Prof] Häufigste Stellen (%u Stichproben):", (unsigned)s_hot_total);
    for (int k = 0; k < 6; k++) {
        int best = -1;
        for (int i = 0; i < HOT_SLOTS; i++)
            if (s_hot[i].n && (best < 0 || s_hot[i].n > s_hot[best].n))
                best = i;
        if (best < 0)
            break;
        len += snprintf(buf + len, sizeof(buf) - len, " %06X %.1f %%", (unsigned)s_hot[best].pc,
                        s_hot[best].n * 100.0f / (s_hot_total ? s_hot_total : 1));
        s_hot[best].n = 0;
        if (len >= (int)sizeof(buf) - 24)
            break;
    }
    lm_fs_log("%s%s\n", buf, s_hot_lost ? " (seltene Stellen teils nicht erfasst)" : "");
    memset(s_hot, 0, sizeof(s_hot));
    s_hot_total = s_hot_lost = 0;
}

static void add(Acc *dst, const Acc *src)
{
    dst->core += src->core; dst->lines += src->lines; dst->z80 += src->z80; dst->mix += src->mix;
    dst->frames += src->frames; dst->line_calls += src->line_calls; dst->rendered += src->rendered;
    dst->z80_calls += src->z80_calls; dst->halts += src->halts; dst->timer_calls += src->timer_calls;
    dst->idle += src->idle;
}

/* aus main.c nach jedem Bild des Kerns aufgerufen */
void lm_prof_frame(uint32_t core_us)
{
    if (!s_ready) {
        setup();
        return;                       /* erstes Bild (vor dem Umstellen der Tabelle) nicht zählen */
    }
    static unsigned int idle0;
    /* Füllstand des Tonpuffers nach dem Bild (vorläufig, zur Klärung des Auslassens) */
    unsigned fp = lm_audio_fill_percent();
    if (s_win.frames == 0 || fp < s_win.fill_min) s_win.fill_min = fp;
    s_win.fill_sum += fp;
    s_win.low += lm_audio_underrun_likely() ? 1 : 0;
    s_win.core += core_us;
    s_win.frames++;
    unsigned int idle = &tlcs_idle_skipped ? tlcs_idle_skipped : 0;
    s_win.idle += idle - idle0;
    idle0 = idle;
    if (s_win.frames == PROF_WINDOW) {
        report("Fenster", &s_win);
        lm_fs_log("[Prof] Tonpuffer nach dem Bild: Ø %u %%, min %u %%, %u Bilder fast leer\n",
                  (unsigned)(s_win.fill_sum / s_win.frames), (unsigned)s_win.fill_min, (unsigned)s_win.low);
        /* Prüfsumme des Arbeitsspeichers: gleiche Eingaben müssen mit und ohne Beschleunigung
         * denselben Wert ergeben (Nachweis, dass sich die Emulation nicht verändert) */
        uint32_t h = 2166136261u;
        for (unsigned i = 0; i < (64 + 32 + 128) * 1024; i++)
            h = (h ^ mainram[i]) * 16777619u;
        lm_fs_log("[Prof] Prüfsumme Arbeitsspeicher nach %u Bildern: %08X\n", (unsigned)(s_all.frames + s_win.frames), (unsigned)h);
        hot_report();
        add(&s_all, &s_win);
        memset(&s_win, 0, sizeof(s_win));
    }
}

void lm_prof_end(void)
{
    if (!s_ready)
        return;
    add(&s_all, &s_win);
    report("Gesamt", &s_all);
    if (s_win.frames >= 60)
        hot_report();               /* Rest nach dem letzten vollen Fenster */
}

/* Lumora – Autostart beim Einschalten der PSP (über das XMB-Plugin LUMOBOOT.PRX). MIT-Lizenz. */
#ifndef LUMORA_AUTOSTART_H
#define LUMORA_AUTOSTART_H

/* 1, wenn die Custom Firmware Plugins lädt und LUMOBOOT.PRX neben der Lumora-EBOOT liegt. */
int lm_autostart_supported(const char *base_dir);
/* 1, wenn der Eintrag in PLUGINS.TXT aktiv ist. */
int lm_autostart_enabled(const char *self_pbp);
/* Ein- oder ausschalten. Rückgabe 0 = erfolgreich. */
int lm_autostart_set(int on, const char *self_pbp, const char *base_dir);

#endif

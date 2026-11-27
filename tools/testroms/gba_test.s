@ Lumora-Test-ROM für den GBA (eigene Arbeit, MIT). Zeigt ein bewegtes Farbmuster,
@ spielt einen Ton; Taste A (PSP ✕/◯ je nach Belegung) invertiert die Farben.
.arm
.text
.global _start
_start:
    b main
    .space 0xBC                @ Header (wird vom Skript gefüllt)
main:
    mov r0, #0x04000000
    mov r1, #0x0400
    orr r1, r1, #0x3           @ Modus 3, BG2 an
    strh r1, [r0]
    mov r1, #0x80
    strh r1, [r0, #0x84]       @ Ton: Master an
    ldr r1, =0xFF77
    strh r1, [r0, #0x80]       @ Lautstärke L/R, alle Kanäle
    mov r1, #2
    strh r1, [r0, #0x82]       @ PSG 100 %
    ldr r1, =0xF780
    strh r1, [r0, #0x62]       @ Kanal 1: 50 % Puls, Hüllkurve
    ldr r1, =0x8700
    strh r1, [r0, #0x64]       @ Frequenz + Start
    mov r7, #0
frame:
1:  ldrh r1, [r0, #6]          @ auf VBlank warten
    cmp r1, #160
    bne 1b
    add r9, r0, #0x130
    ldrh r8, [r9]              @ KEYINPUT (gedrückt = 0)
    tst r8, #1
    ldreq r10, =0x7FFF
    movne r10, #0
    mov r2, #0x06000000
    mov r3, #0
ylp:
    mov r4, #0
xlp:
    add r5, r4, r7
    and r5, r5, #31
    and r6, r3, #31
    orr r5, r5, r6, lsl #5
    add r6, r4, r3
    mov r6, r6, lsr #3
    and r6, r6, #31
    orr r5, r5, r6, lsl #10
    eor r5, r5, r10
    strh r5, [r2], #2
    add r4, r4, #1
    cmp r4, #240
    blt xlp
    add r3, r3, #1
    cmp r3, #160
    blt ylp
2:  ldrh r1, [r0, #6]
    cmp r1, #160
    beq 2b
    add r7, r7, #2
    b frame
.ltorg

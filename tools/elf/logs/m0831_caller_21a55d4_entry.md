### Llamador del constructor: ELF 0x02161a70 -> 0x021a55d4 (lr 0x02161a74)

```
0x02161a20: ldr      r2, [r0]
0x02161a24: ldr      r4, [pc, #0x20]
            ; literal @0x02161a4c = 0x00917ccc
0x02161a28: ldr      r4, [pc, r4]
            ; literal no resuelto: list index out of range
0x02161a2c: ldr      r3, [r2, #0x60]
0x02161a30: mov      r2, #0
0x02161a34: ldr      r1, [r4, #8]
0x02161a38: blx      r3
0x02161a3c: ldr      r1, [r4, #8]
0x02161a40: subs     r0, r0, #1
0x02161a44: movne    r0, r1
0x02161a48: pop      {r4, sl, fp, pc}
0x02161a4c: addseq   r7, r1, ip, asr #25
0x02161a50: push     {r4, sl, fp, lr}
0x02161a54: add      fp, sp, #8
0x02161a58: ldr      r2, [r0]
0x02161a5c: ldr      r4, [pc, #0x20]
            ; literal @0x02161a84 = 0x00917c94
0x02161a60: ldr      r4, [pc, r4]
            ; literal no resuelto: list index out of range
0x02161a64: ldr      r3, [r2, #0x60]
0x02161a68: mov      r2, #0
0x02161a6c: ldr      r1, [r4, #0x10]
0x02161a70: blx      r3   <== call (r2 = 3er argumento)
0x02161a74: ldr      r1, [r4, #0x10]
0x02161a78: subs     r0, r0, #1
```

Nota: el `bl` de 0x02161a70 fija lr=0x02161a74, que es exactamente el valor observado en la
parada de entrada; por tanto este es el llamador y su r2 es el argumento que llega NULL.

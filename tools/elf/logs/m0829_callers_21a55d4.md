### Referencias a `0x021a55d4` (constructor del JavaMethod)

Ramas ARM directas: 0. Llamadas Thumb BL/BLX: 0. Referencias literales: 3.

**slot 0x?** (None, fichero 0x299867c)

**slot 0x?** (None, fichero 0x2998760)

**slot 0x?** (None, fichero 0x29989f8)

Conclusión: el constructor no tiene ni un solo llamador directo; se invoca sólo a través
de slots de vtable/función instalados en `.data.rel.ro`. Es despacho virtual, coherente con
el `blx r1` de 0x021a5608: el objeto receptor (r7) debe venir de una vtable construida en
tiempo de ejecución, y llega nulo.

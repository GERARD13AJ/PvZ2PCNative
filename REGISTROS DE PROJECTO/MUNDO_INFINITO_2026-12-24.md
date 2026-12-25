# El mundo infinito (idea del usuario, 24-12-2026)

Va primero, antes que los nutrientes que faltan (lo pidió el usuario el 24-12 por la tarde).

## Lo que quiere

- Un mundo distinto a todos que sea una mezcla de todos. Se repiten los mundos ya hechos, y los niveles se generan solos: una vez toca el Lejano Oeste,
  otra los Mares Piratas, otra el Futuro… al azar, siempre diferente. Así es infinito de verdad.
- El propio mundo elige al azar, en cada ronda, el lugar, cuántos zombis y la dificultad. Como mucho, dos chiles negros. Está pensado para después del
  postgame.
- **Llaves (corregido por el usuario, 24-12):** la llave es la que dan los mundos de PvZ 2 al terminarlos (Egipto, el Oeste, los Mares Piratas…). Son
  once y hacen falta todas. **Los orígenes no cuenta**: nadie tiene que tener el primer juego para tener este mundo, ni para ninguna otra cosa.
- Premios: primero las plantas del 1 que faltan (imitadora, hoja paraguas, planterna, imán de oro y grano de café), siguiendo la cronología. Más
  adelante, las de la tienda. Cuando ya está todo, gemas y monedas. Quien no tenga Los orígenes no puede tener las del 1: para esa persona, los premios
  empiezan por lo siguiente de la lista.
- Los jardines y zombis de Los orígenes salen en la mezcla solo si esa persona ya ha creado ese mundo.

## Cambio pedido por el usuario (24-12, 21:1x): manda sobre lo de arriba

- Se empieza con **todas las plantas que tenga el jugador** hasta ese momento, no con las cartas de una zona infinita.
- **Llaves**: las ORIGINALES de cada mundo (pirámide, calavera pirata, sombrero de vaquero, futuro, gorro de mago, caracola, hielo, engranaje, radiocasete, cráneo de
  dinosaurio y reloj; foto suya). Cada mundo ganado **abre un poco más** del infinito. Ya no hacen falta las once para entrar. No son las World Keys que ya tenemos.
- **Ultra difícil**: cada avance es para ver cuánto aguantas.
- **Dos partes.** Primera: se ganan los premios. Segunda, «a ver cuánto aguantas»: empieza cuando ya no quedan premios; solo da lo básico (gemas, monedas…) y en cada
  ronda se multiplican más los zombis y la dificultad.
- Al pasar a la segunda, y entre rondas, una pantalla para elegir: **«Aceptar el reto» o «Dejarlo aquí»**, muy bonita, al estilo de PvZ 2. Si el juego no la tiene, se hace.

## Solo apuntado, para más adelante (no hacerlo ahora: gastaría mucho uso)

- Una escena al entrar por primera vez, con el propio jugador como narrador, jugando en un móvil. Le da pereza gastar dinero y pregunta a Chris y Dave
  si craquea o hackea el juego. Le dicen que no, que hay un método nuevo: ese mundo. Entonces entra. Luego, conversaciones como las de los otros mundos
  con Penny, pero hablando con el propio usuario.

## Límites

- No se tocan compras, pagos ni comprobaciones de EA: los premios se dan jugando, con los sistemas del propio juego.
- Sin pistas de lo que hay dentro en páginas públicas.

## Cómo se hace

CONSTRUIDO (motor M0.8.96, launcher 0.3.15; con el M0.8.95 la isla no salía en el mapa), **esperando la prueba del usuario**. Los premios todavía NO están hechos.

- **Datos** (`tools/infinite_world.py`): 220 rondas (11 mundos x 5 fuerzas x 4 maneras de elegir zombis) sacadas de la zona infinita de cada mundo, con visitantes
  que el propio juego ya manda allí. `build_last_world.py --infinite JUEGO.obb SALIDA` las hace solo con PvZ 2 (unos 14 MB, unos 20 segundos aquí); con Los
  orígenes van siempre incluidas. `textures/infinite.txt` le dice al motor el nivel, las llaves y los lugares.
- **Nivel**: el juego solo conoce los niveles de su lista. `tutorial_plantlevels2`, que nada usa, presta su sitio a `modern_dangerroom3` (0xa983dc).
- **Sorteo** (`infinite_world.cpp`): al empezar una ronda nueva sale un lugar de una bolsa barajada, sin repetir hasta que salen todos. La fuerza sube cada cuatro
  rondas, con algo de suerte. Se guarda en `infinite_world.txt`, junto a la partida: la misma ronda es el mismo sitio aunque se cierre el juego.
- **Llaves**: último día de cada uno de los once mundos en la partida (+0x140). Contador y candado con `won=` en `patches.txt`.
- **Para probarlo**: en F8, GAMEPLAY, «MUNDO INFINITO SIN LLAVES». No toca la partida y se apaga al cerrar. Ninguna partida del usuario tenía un mundo terminado.
- **Apagarlo**: Ajustes, Extras. `[mods] infinite_world = 0` y el motor sirve `worldmaplist_without`.
- **Solo se sabrá jugando**: el mapa de un único nodo, el cambio de mundo entre rondas, el aspecto de la isla y los dos chiles.
- **Falta**: premios (primero las cinco plantas del 1), y los jardines y zombis de Los orígenes en la mezcla de quien lo tenga.

## Leído del juego para el cambio pedido (13.5.2), todavía sin usar

- Registro de una zona infinita (0x48 bytes, lista en jugador+0x174; lo busca o lo crea 0x1aa4c2c): nombre en +0, ronda en +0xc, lista en +0x18 (de 4 bytes cada una; parece el
  número de cada carta que se tiene, por confirmar), +0x28 a +0x35 sin identificar, lista en +0x38 (de 16 bytes cada una, sin identificar).
- `DangerRoomModule` (tabla 0x2986a84): copia el registro al empezar (0x1cc2a60) y en 0x1cc2bc8 (parece el final de la ronda). `StartingPlants` se declara en 0x1cbffe8.
- Pantalla entre rondas: `DangerRoomLevelIntro` 0x1051530 crea `DangerRoomStatScreen` (0x185b584) salvo si app+0xb0c vale 7. Candidata para «Aceptar el reto / Dejarlo aquí».
- Las razones por las que una carta no se ofrece se deciden en la función que contiene 0xc7a2ec.

## Hecho en el motor M0.8.99, esperando la prueba del usuario

- Se entra con todas las plantas del jugador; los botones entre rondas dicen «Aceptar el reto» y «Dejarlo aquí»; la fuerza sube cada dos rondas y no tiene fin.
- Falta: premios en su orden, segunda parte solo con lo básico (el juego trae `CashOutRanks`, sin confirmar), y una pantalla más bonita si la del juego no basta.

## Motor M0.9.0, esperando la prueba del usuario

- **Hacen falta las 11 llaves para entrar** (corrección del usuario; ya no vale con una). Los orígenes no tiene llave. En la isla, las 11 originales: oscuras hasta terminar cada mundo.
- Premios: una planta de la tienda por ronda superada, de las más comunes a las más raras; sin plantas por ganar, monedas y gemas y más dificultad.
- Cartel de madera al superar la ronda. Faltan las cinco plantas del 1 (van primero cuando existan).

## Motor M0.9.4 — Los orígenes en la mezcla (2026-12-25), esperando la prueba del usuario

- Hecho: lugar `origenes` (jardín de la piscina de Los orígenes, sus zombis y sus mezclas) en los datos que hace Los orígenes; 12 lugares en total; `can_come` admite lugares sin llave propia. Ver `IMPLEMENTATION_LOG.md` M0.9.4.
- Falta todavía: las cinco plantas del 1 como primeros premios (no existen) y el resto de lo apuntado en los registros.
- M0.9.5: las rondas de origenes usan las reglas de nuestra zona infinita (`modern_dangerroom2`): un carril de agua, música de la piscina del primer juego y plantas de Los orígenes disponibles.

- M0.9.6 (arreglos): las rondas de origenes solo van sin música propia si la música del primer juego se pudo hacer (antes iban sin música propia siempre, y sin canción del 1 habrían quedado en silencio). Comprobado que el mundo infinito hecho solo (`--infinite`) sigue igual: 11 lugares, ninguna ronda, texto ni archivo de origenes (232 archivos, 62 dibujos, borrado después).

- M0.9.8 (arreglo del selector): en el mundo infinito TODOS los lugares (Mares Piratas, los demas mundos y Los origenes) ofrecen todas las plantas de Los origenes, igual que las rondas de origenes. Antes `known_day()` en `g_visit` solo las daba con dias ganados de Los origenes en la partida o con el truco F8 sin llaves, asi que Mares Piratas y los demas lugares mostraban un catalogo reducido. Los niveles normales de PvZ 2 siguen igual. Explicado en `IMPLEMENTATION_LOG.md` M0.9.8.

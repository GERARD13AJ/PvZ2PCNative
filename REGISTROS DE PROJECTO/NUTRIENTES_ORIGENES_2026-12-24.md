# Los orígenes: nutrientes de cada planta (decididos por el usuario el 2026-12-24)

Este mundo es de final del juego: los nutrientes pueden ser fuertes. **Regla de «permanente»** (aclarada por el usuario): al ponerlos sale el
golpe con su animación y, al acabar, la planta se queda mejorada para siempre, como la plantorcha del 2 con su fuego azul. No son dos cosas distintas.

Estado: **DATOS** = construido con los números del propio juego, espera la prueba del usuario. **MOTOR** = hay que programarlo. **DIBUJO** = además,
animación nueva. **?** = por decidir.

**Aviso (2026-12-24, noche):** nada de lo marcado como MOTOR o CONSTRUIDO se había ejecutado hasta el motor M0.8.97 (fallo nuestro). Todo eso sigue por probar.

| Planta | Lo que quiere el usuario | Estado |
|---|---|---|
| Lanzaguisantes | Lo deja para el final | ? |
| Girasol | Más soles que ningún girasol del 2, al estilo del 1 | DATOS: 300 (el 2 llega a 250) |
| Petacereza, jalapeño, comepiedras | Sin nutriente | Ya es así |
| Nuez | Se vuelve cascarrabias, con músculos marcados pero sin brazos | Coraza de 12000 (antes 8000) y el doble de vida para siempre: CONSTRUIDO (M0.8.93), por probar. DIBUJO: la cara y los músculos |
| Nuez alta (la decide el agente) | — | Coraza de 16000 (antes 12000) y el doble de vida para siempre: CONSTRUIDO (M0.8.93), por probar |
| Papapum | Papapums armadas al instante en todas las casillas de alrededor (8, más ella) | CONSTRUIDO (M0.8.92), por probar. Las que el 2 lanza de más, si no caben al lado, van a otro sitio del césped |
| Hielaguisantes | Plantorcha de hielo dentro de la misma planta (no en otra casilla): sus disparos congelan más | Una bala de cada tres congela (antes, una de veinte): CONSTRUIDO, por probar. DIBUJO: la plantorcha de hielo |
| Repetidora | Ráfaga de 16 por segundo durante 20 s (bajar si es demasiado); después, para siempre, dispara 4 como la guisantralladora | Ráfaga: DATOS. Quedarse como guisantralladora: CONSTRUIDO, por probar |
| Planta carnívora | Sorbe zombis, se los come, dispara sus cabezas y con lo que sobra abona: da nutriente a toda su línea | Abonar la fila: CONSTRUIDO, por probar. Disparar cabezas: MOTOR |
| Seta desesporada | Crece como una humoseta, pero con sus propios disparos (no atraviesan) | Se queda con el alcance de una humoseta (4 casillas), el doble de daño y de vida, y ya no caduca: CONSTRUIDO (M0.8.93), por probar. En el 2, dar nutriente a una anima a todas las del jardín, así que mejoran todas. DIBUJO: que crezca |
| Seta solar | Crece al instante y suelta un montón de sol muy seguido | DATOS: 450 |
| Humoseta | Un solo disparo a toda la línea que quita el 75 % de un Zombistein | DATOS: 2250 de 3000 |
| Hipnoseta | Al ponerlo, un solo Zombistein hipnotizado (confirmado). Después, cuando se la comen, un zombi bailón de los nuestros | El Zombistein: CONSTRUIDO (M0.8.92), por probar. El bailón no existe todavía en nuestro mundo; mientras, quien la muerda queda hipnotizado, como sin nutriente |
| Seta miedica | Ráfaga un rato, sin miedo | DATOS: 90 disparos en 5 s |
| Seta congelada y petaseta | SÍ llevan (confirmado) y son las más bestias. Petaseta, todo el jardín; congelada, todo helado mucho más rato y con daño. Se les da mientras se hinchan (ver abajo, punto 4) | CONSTRUIDO, por probar |
| Apisonaflor | Aplasta alrededor 5 veces, una por segundo | Cinco zombis seguidos (antes dos), al ritmo del juego: CONSTRUIDO (M0.8.93), por probar |
| Nenúfar | Se duplica como en el 2 y además da su nutriente a la planta que lleva encima y a las de los nenúfares de al lado | CONSTRUIDO, por probar |
| Tripitidora | Ametralladora triple; cada pocos disparos uno más gordo («ta ta ta, ¡pumba!») | Más ráfaga: DATOS. El gordo: MOTOR |
| Zampalga | Se zambulle y sale un zombi acuático fuerte hipnotizado | Hunde de 5 a 8 (antes de 3 a 5) y sale un caracubo hipnotizado, el más fuerte de los que saben nadar: CONSTRUIDO (M0.8.93), por probar |
| Pinchohierba | Como en el 2, aguanta más y les tira conos, cubos y demás | Doble de daño y más rato: DATOS. Se queda con 4 veces la vida y la mitad más de daño: CONSTRUIDO, por probar. Tirar conos y cubos: MOTOR |
| Plantorcha | Como en el 2, pero al blanco vivo; el tronco se quema un poco y queda durísimo, tipo obsidiana | Seis veces la vida para siempre, y el fuego que ya deja el 2 (guisantes de 60): CONSTRUIDO (M0.8.93), por probar. DIBUJO: el blanco vivo y la obsidiana |
| Seta marina | Lo piensa el agente. Propuesta: marea que empuja a los zombis del agua y luego dispara más lejos para siempre | Ráfaga doble que cruza el agua; se queda con el doble de alcance, la mitad más de daño y sin caducar: CONSTRUIDO (M0.8.93), por probar. La marea: MOTOR |
| Cactus | Ráfaga; se estira y se encoge muy deprisa para pinchar globos, zombis lejanos y los que tiene encima | Más rato y pincho doble: DATOS. Resto: MOTOR |
| Trebolador | Como el poder que lanza zombis por los aires, pero al instante. Actúa al plantarlo: ver si se puede | MOTOR |
| Bipetidora | Más rápido; la cabeza de atrás el doble y con bola gigante de vez en cuando; al acabar, dos bolas gigantes | Velocidad: DATOS. Bolas: MOTOR |
| Frustrella | Cae del cielo un meteorito de estrellas y estalla en un montón de estrellas (idea de PvZ Fusion) | MOTOR |
| Calabaza | De hierro reforzado | Coraza de 16000 (antes 8000) y el triple de vida para siempre: CONSTRUIDO (M0.8.93), por probar. DIBUJO: el hierro |
| Magnetoseta | Más lejos, más objetos y un 10–25 % más fuerte | Objetos, 20 a 25: DATOS. Se queda con dos casillas más de ancho y un 20 % más rápida: CONSTRUIDO (M0.8.93), por probar |
| Coltapulta | Lanza un montonazo al cielo | DATOS: tres tandas en vez de una |
| Maceta | Como el nenúfar: se duplica y mejora lo que lleva encima | CONSTRUIDO, por probar |
| Lanzamaíz | Primera descarga: mantequilla y maíz a todos. Después, para siempre, dos disparos por zombi (mantequilla y maíz), con la mantequilla durando menos | La descarga ya la da el 2. Se queda lanzando el doble de seguido, la mitad mantequilla, que dura un 40 % menos: CONSTRUIDO (M0.8.93), por probar |
| Ajo | El usuario NO quiere cambios de carril al azar ni zombis atascados delante: descuadran las estrategias. Quiere que se queden parados, pensando («¿a qué me huele la boca?»), se giren un poco hacia atrás y un veneno los mate poco a poco. Propuesta: al ponerlo, los de SU fila se paran, se huelen el aliento, dan un paso atrás y quedan envenenados. Para siempre: quien lo muerde cambia de carril igual que hoy, y además se va envenenado | MOTOR |
| Melonpulta y melonpulta congelada | 30 % más de daño y más área | DATOS |
| Birasol | 55 soles más que la que más da en el 2 | DATOS: 350 (los soles van de 50 en 50, y el tope del 2 es 250) |
| Pinchorroca | Como el del 2, mucho más resistente y devuelve golpes; aguanta cosas imposibles | Daño y rato: DATOS. Se queda con 10 veces la vida y la mitad más de daño: CONSTRUIDO, por probar. Devolver golpes: MOTOR |
| Margarita | Lluvia de monedas | DATOS: 12 |

## Las nueve que faltan

| Planta | Nutriente del usuario | De qué planta del 2 puede tomar el funcionamiento |
|---|---|---|
| Guisantralladora | Dispara de 8 en 8 para siempre | `megagatling` |
| Melancoseta | Al ponerlo, 5 s de explosión que llega a medio mapa; después, para siempre, más alcance y un poco más de daño | `gloomvine` (golpea alrededor) |
| Espadaña | Mogollón de disparos en todas direcciones. Esos van rectos, no persiguen; los normales sí | `homingthistle` (persigue) |
| Mazorca cañón | 150 puntos más de daño y más área para siempre; al ponerlo, dispara como loca | `banana` (se apunta a mano) |
| Imitadora | Copia la última planta puesta (o la que elijas y se queda fijada); con nutriente, lo que copie sale ya abonado | `imitater`; las plantas abonadas del jardín ya salen con nutriente |
| Hoja paraguas | Con una se tapa todo el mapa | MOTOR |
| Planterna | Con dos se quita toda la niebla | MOTOR |
| Imán de oro | Con dos se recoge todo (soles, monedas…) menos el premio del final. Para siempre | MOTOR |
| Grano de café | Instantáneo, sin decidir | MOTOR |

La espadaña y la melancoseta el usuario las recordaba con otro nombre; no se ha podido confirmar el oficial.

## Orden de trabajo

1. Primera tanda, solo datos: hecha, por probar.
2. Guisantralladora, melancoseta, espadaña y mazorca cañón: construidas con el funcionamiento de una planta del 2, por probar (2026-12-24). Salen después del nivel 32,
   como las otras mejoras. Al darles nutriente:
   - Guisantralladora: lluvia de guisantes. Se queda disparando de 8 en 8: CONSTRUIDO (M0.8.91), por probar.
   - Melancoseta: cinco golpes en cinco segundos, a 4,5 casillas a la redonda (450 cada uno al nivel 1). Se queda llegando una casilla más lejos y con un tercio más de daño: CONSTRUIDO, por probar.
   - Espadaña: cuatro segundos de púas rectas alrededor. Que cubran las 24 direcciones es lo que indican los números del juego: mirarlo al probar.
   - Mazorca cañón: ocho mazorcas seguidas. Ocupa una casilla (en el 1, dos). Se queda con 150 más de daño y más área (radio de 1 a 1,7): CONSTRUIDO, por probar.
3. Motor. Nenúfar, maceta y carnívora: construidas (M0.8.90), por probar. El cambio por una versión mejorada, construido (M0.8.91), por probar. Papapum e hipnoseta, construidas (M0.8.92), por probar. Nuez, nuez alta, calabaza, apisonaflor, zampalga, plantorcha, seta desesporada, seta marina, magnetoseta y lanzamaíz, construidas (M0.8.93), por probar. Después, el resto.
   Para «se queda mejorada»: al acabar el golpe, cambiar la planta por otra igual pero mejorada, escondida de las listas; así casi todo vuelve a ser cosa de datos.

4. Petaseta y seta congelada: CONSTRUIDAS, por probar (motor M0.8.94). El usuario lo quiere así (24-12): que se vea natural, que estallen al
   momento, que se note que ahí cabe algo, y la espera «exageradamente justa» (1, 1,5 o 2 segundos como mucho). Se hinchan como siempre; mientras lo
   hacen ya aceptan nutriente. Si el jugador lo lleva en la mano, aguantan la respiración temblando cada vez más, segundo y medio como mucho; si no lo
   lleva, estallan como siempre. Con nutriente tiemblan medio segundo y estallan: la petaseta alcanza todo el jardín con el doble de daño (un
   Zombistein cae); la congelada hiela el triple de tiempo y pega 300 al helar (simplificación: el daño llega al helar, no al romperse el hielo).
   Los números están en `HOLD`, `HELD` y `RUSH` de `tools/last_world_cast.py` y en `FED` de `tools/build_last_world.py`.

## El mundo especial infinito

- Una zona aparte: cada victoria da algo que no se puede conseguir jugando en ningún mundo. Cuando ya lo tienes todo, solo gemas, monedas y recursos.
- Aquí van las plantas menos esenciales. Antes: mirar si la zona infinita original admite esos premios. No toca compras ni pagos.

## Dibujos de las que se quedan mejoradas (M0.8.98): CONSTRUIDOS, por probar

- Nuez cascarrabias (músculos, sin brazos), calabaza de hierro, plantorcha de obsidiana, hielaguisantes con llama de hielo y seta desesporada grande.
- El usuario vio la hoja (24-12): el fuego de la plantorcha «parece de hielo», lo quiere blanco vivo, «como una estrella de neutrones»; y la seta, más grande. Hecho: blanco incandescente con
  borde dorado y resplandor, y la seta 1,8 veces la normal.
- La nuez alta no cambia de dibujo, solo de vida.

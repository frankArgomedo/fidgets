# swarm: survivors-like de bolsillo

Nombre provisional (`swarm` u `horde`; ninguno choca con un comando de Windows).
Estado: **en diseño**, con prototipo en `widgets/swarm/swarm.c` (paso 2 hecho).

Género: *survivors-like* (también *bullet heaven*). Se toman sus mecánicas (ataque
automático, oleadas que crecen, elegir una mejora al subir de nivel); nunca el nombre,
las armas, los personajes ni el aspecto de un juego concreto.

## Probar el prototipo

No va en los releases (`widgets/swarm/PROTOTIPO`) ni en los README. En cualquier máquina
con el repo y [Zig](https://ziglang.org/) (`winget install zig.zig`):

```powershell
.\build.ps1 swarm
$env:SWARM_LOG = "$env:APPDATA\fidgets\swarm_partidas.txt"; .\bin\swarm.exe
```

Con `SWARM_LOG`, cada partida terminada (y cada formación) se anota en ese archivo; sin
la variable no escribe nada. El simulador: `.\herramientas\simular.ps1` (ver
«Simulación»).

Para probar una parte sin empezar de cero, `SWARM_START` con el minuto (hasta 30):
eliges el ataque y después, una tras otra y con el reloj quieto, las tarjetas que
tendrías a esa altura (~1 cada 16 s: ~18 desde el min 5, ~36 desde el 10); la vida, la
velocidad y los eventos son los de ese minuto (la primera formación a los 5–15 s, el
jefe a los 20–40 s). Desde el min 10 la build queda completa.
No cuenta para el récord y el registro lo anota (`desde_min=`). Al principio las
tarjetas se elegían al azar, pero la build pesa demasiado («como es random afecta en
algo»: desde el 10, sin vida ni cadencia, 47 s).

```powershell
$env:SWARM_START = 5; $env:SWARM_LOG = "$env:APPDATA\fidgets\swarm_partidas.txt"; .\bin\swarm.exe
```

Para volver a empezar de cero en esa misma consola: `Remove-Item Env:SWARM_START`.

Para probar un tipo de jefe, `SWARM_BOSS` hace que todos sean de ese tipo (0
embestidor, 1 saltador); combinado con `SWARM_START = 4`, el primero llega a los 20–40 s:

```powershell
$env:SWARM_START = 4; $env:SWARM_BOSS = 1; .\bin\swarm.exe
```

Para controlar la build (las tarjetas son al azar en una partida normal), `SWARM_BUILD`
con una lista: cada mejora con su nivel (sin número, 5) y con `-` las que no deben salir
nunca. Con `SWARM_START` empiezas en ese minuto con esa build ya puesta, sin elegir
tarjetas; sin él, solo cuenta lo que lleva `-`. No va a récord. Nombres: `shot`, `aura`,
`orbit`, `wave`, `dmg`, `rate`, `area`, `speed`, `magnet`, `health`.

```powershell
$env:SWARM_START = 4; $env:SWARM_BUILD = "shot4,wave4,rate3,health3,-speed"; .\bin\swarm.exe
```

En el simulador, `simular.ps1 -Build "..."`: los bots eligen primero esas tarjetas (en
el orden de los nombres de arriba) y las que llevan `-` no salen; con `-Desde`, empiezan
con esa build. Ejemplo con el saltador y el bot jugador: tomando velocidad primero, 2:53
de mediana (descuida los ataques y muere antes); sin velocidad nunca, 5:12.

## Decidido

### Partida infinita
- Sin reloj ni final: la dificultad sube sin parar y la partida termina al morir.
- Récord: el tiempo sobrevivido, contando solo el tiempo de juego (`now_seconds()`,
  sumando solo mientras corre, sin las pausas).
- Al cerrar se guarda la partida y al reabrir queda en «en pausa · clic para seguir»
  (regla «Cerrar»: una partida dura más de un minuto). Importa porque se cierra fácil
  sin querer: clic central, Ctrl+Alt+Q o apagar la PC. Si se cierra en las tarjetas,
  vuelve con las mismas tarjetas. La partida guardada se borra al leerla: matar el
  proceso después de un error no deja volver atrás. Hecho (2026-12-01).

### Sin progreso permanente
Cada partida empieza de cero. Dentro de la partida subes de nivel; al terminar, todo se
reinicia. Así los récords son comparables («Justo»).

### Controles
- WASD por scan code (posición física, cualquier distribución); flechas como
  alternativa. Moverse = mantener la tecla (`on_key` recibe pulsar y soltar).
- Juego que avanza solo y se juega con el teclado: se pausa al perder el foco
  («en pausa · clic para seguir»).
- Esc pausa (también en las tarjetas). Nunca termina la partida: es una tecla que se
  pulsa sin querer («Justo»).
- En la pausa (Esc, foco, ocultar o al reabrir), debajo del aviso, un botón «nueva
  partida»: el primer clic lo cambia a «¿seguro? clic otra vez» y el segundo vuelve a
  elegir ataque, sin récord; Esc lo cancela y un clic en otra parte sigue jugando. Es la forma de
  empezar de cero ahora que cerrar guarda la partida (2026-12-01).

### Cámara y mapa
Cámara sobre el personaje y mapa infinito (lo que define al género: siempre se puede
escapar corriendo).
- Solo existen los enemigos cercanos; los que quedan lejos desaparecen y vuelven a
  aparecer por delante. Coordenadas relativas al jugador: no cuesta memoria.
- Rejilla de puntos tenue para que se note el movimiento (decorativa, alfa baja; no es
  un panel de fondo).
- Descartadas: cámara fija con el mapa del tamaño de la celda (te acorralan en las
  esquinas y no se siente como el género) y mapa cerrado de ~3×3 celdas (agrega paredes
  sin aportar mucho).

### Animaciones
- **Mecánica** (jugador, enemigos, proyectiles): siempre, a `FPS_MOVE`; reducir
  animaciones no la cambia.
- **Efectos que informan** (destello al recibir daño, enemigo que muere): transitorios
  ≤ 300 ms; con reducir animaciones saltan a su final.
- **Adorno** (números de daño, sacudir la pantalla, partículas): no se usan.
- En reposo y en pausa, fps = 0.

### Ataques y pasivas
Unidades: vista de ~114 px hasta el borde, enemigos ≤ 75 px/s, enemigo básico con
10 de vida al empezar. Números de partida: los ajusta la simulación.

**Cupos:** hasta 3 ataques de 4 y 4 pasivas de 6, para que cada partida deje algo
afuera y elegir importe. 7 cosas × 5 niveles = 35 niveles; el primer ataque empieza en
nivel 1, así que son **34 subidas hasta el techo**.

**Ataque inicial: lo eliges tú.** La partida empieza con una tarjeta de 4 opciones (en
2×2), una por ataque, que se elige con clic o con 1–4. Es el único gesto para empezar
(«Aviso para empezar») y el clic le da el teclado al widget.
- Un solo récord: es una decisión dentro de la partida, como las demás tarjetas, no un
  ajuste del menú que cambie la dificultad (la regla de un récord por combinación de
  ajustes no aplica).
- Por eso mismo, los 4 inicios deben ser parejos: la simulación corre el bot con cada
  uno y sus medianas no deberían separarse más de ~20 %. Si uno gana siempre, se
  ajustan sus números.
- Cada ataque tiene que servir solo durante el primer minuto.

**Tarjetas:** mejoras distintas al azar, entre subir algo que tienes y algo nuevo
mientras haya cupo. Con todo al máximo ya no hay tarjetas ni cura: empieza la recta
final (ver «Curva de dificultad»).

| Ataque | Nivel 1 | Nv 2 | Nv 3 | Nv 4 | Nv 5 |
|---|---|---|---|---|---|
| **Disparo**: cada proyectil a un enemigo distinto (el más cercano, el segundo…) en la vista; 180 px/s | 1 proyectil, daño 10, cada 1,0 s | 2 proyectiles | daño 15 | atraviesa 1 enemigo | 3 proyectiles, cada 0,8 s |
| **Aura**: daña a todo lo que está dentro | radio 24 px, 5 de daño cada 0,5 s | radio 30 | daño 7 | radio 36 | daño 9 y frena 30 % |
| **Órbita**: bolas de 8 px girando a tu alrededor | 1 bola a 32 px, una vuelta cada 2 s, daño 10 | 2 bolas | daño 14 | 3 bolas | a 40 px, una vuelta cada 1,5 s |
| **Onda**: anillo que crece y empuja | cada 4 s, hasta 60 px en 0,3 s, daño 12, empuja 20 px | hasta 72 px | cada 3 s | daño 18 | hasta 84 px, empuja 32 |

- Cada uno resuelve otra cosa: el disparo mata de a uno y desde lejos, el aura limpia
  lo que se te pega, la órbita protege el anillo de en medio y la onda te saca cuando
  te rodean. El nivel 5 de cada uno cambia cómo se juega.
- Órbita y aura golpean a un mismo enemigo como máximo una vez cada 0,5 s (el daño no
  depende de los fps).
- El rastro y las evoluciones quedan para la segunda versión.

| Pasiva | Por nivel | Al nivel 5 | A qué se aplica |
|---|---|---|---|
| **Daño** | +10 % | +50 % | todos los ataques |
| **Cadencia** | −8 % de espera | −40 % | todo lo que se repite (disparo, golpes del aura, onda, vuelta de la órbita) |
| **Alcance** | +10 % de radio | +50 % | aura, órbita, onda y tamaño del proyectil |
| **Velocidad** | +8 % | 70 → ~98 px/s | tu movimiento |
| **Imán** | +12 px | 16 → 76 px | radio para recoger gemas |
| **Vida** | +20 máx. y +0,3/s de regeneración | 200 máx., 1,5/s | tú (100 al empezar; el básico quita 10 al tocarte) |

Tensión buscada: empiezas a 70 px/s y el enemigo rápido va a 75; sin la pasiva de
velocidad no puedes escapar de él, solo matarlo (tiene poca vida). Con nivel 2, sí.

En las tarjetas: nombre (≤ 10 caracteres en los dos idiomas), un ícono de ~24 px
dibujado con figuras (10 en total, segunda señal además del nombre) y el nivel como
5 puntitos (no depende del idioma).

| Español | English |
|---|---|
| Disparo | Shot |
| Aura | Aura |
| Órbita | Orbit |
| Onda | Wave |
| Daño | Damage |
| Cadencia | Fire rate |
| Alcance | Area |
| Velocidad | Speed |
| Imán | Magnet |
| Vida | Health |

En el juego, cada ataque tiene su forma: punto, anillo tenue, bolas, anillo que crece.

### Enemigos
Mismas unidades: el jugador empieza con 100 de vida y 70 px/s; vista de ~114 px.

| Tipo | Forma y tamaño | Vida | Velocidad | Daño | Gema | Desde |
|---|---|---|---|---|---|---|
| **Básico** | triángulo, 12 px | 10 | 40 px/s | 10 | 1 XP | min 0 |
| **Rápido** | triángulo estrecho que apunta hacia donde va, 10 px | 5 | 75 px/s (el tope) | 6 | 1 XP | min 1:30–2:30 |
| **Lento** | cuadrado, 14 px | 40 | 25 px/s | 15 | 3 XP | min 3:30–4:30 |
| **Jefe** | cuadrado grande con borde, 24 px | 300 | 35 px/s | 20 | gema grande: lo que falte para subir de nivel | min 3:30–4:30, y cada 1:30–2:30 |

- Cada tipo pide otra respuesta: el básico es el relleno; del rápido no se escapa sin
  la pasiva de velocidad, pero muere con cualquier cosa; el lento se esquiva fácil pero
  tapa el camino y aguanta; el jefe pone a prueba el daño de la build y siempre deja una
  subida de nivel.
- Con la curva: la **vida** la multiplica la curva (todos los tipos, también el jefe);
  la **velocidad** de básico y lento sube de a poco entre el min 4 y el 12 (básico
  40 → 55, lento 25 → 35 px/s; el rápido ya va al tope de 75); el **daño** sube +10 %
  cada 2 min, hasta ×2.
- **El lento y el jefe resisten:** el empuje de la onda y el frenado del aura les
  afectan la mitad (al jefe el empuje no le afecta).
- **Formaciones:** ver «Eventos al azar».

Proporción de tipos que aparecen:

| Minuto | Básico | Rápido | Lento |
|---|---|---|---|
| 0–2 | 100 % | — | — |
| 2–4 | 80 % | 20 % | — |
| 4+ | 60 % | 25 % | 15 % |

- Aparición: ~0,7 enemigos/s al empezar, subiendo hasta el tope de ~54 visibles hacia
  el min 4. Arreglo fijo de **128 enemigos** (los visibles, los que vienen llegando de
  fuera de la vista y una formación).
- Todos van derecho hacia el jugador y **se empujan un poco entre sí** para no apilarse
  en un punto (se ve cuántos hay; con 128 son ~8.100 comparaciones por frame).
- El que queda a más de ~170 px reaparece por delante: escapar corriendo no quita la
  presión.
- **La cola del grupo reaparece delante:** con el cupo de 54 lleno en ¾ o más, los que
  quedan fuera de la vista y detrás de hacia donde vas reaparecen por delante, a un
  ritmo que es una recta desde el inicio: **0,12 por segundo por cada minuto** (0,36 en
  el min 3, 1,2 en el 10, 1,8 en el 15; sin tope). Al principio era fijo (1,5 por
  segundo desde que se llenaba el cupo, hacia el min 3–4) y se sentían más enemigos en
  toda la partida («siento más enemigos en general»): no había más, pero los que antes
  quedaban atrás salían al paso. Sin esto, el grupo que te sigue ocupaba todo el cupo y por delante no
  aparecía nadie: arrastrarlo alcanzaba para siempre («apretaba un poco más al inicio
  que cuando me mataron»). Con pocos enemigos no hace falta (ya aparecen por todos
  lados) y en esas partidas cambiaba la duración (órbita: 4:25 → 2:58).
- **Flecha al jefe:** mientras el jefe está fuera de la vista, una flecha en el borde de
  la ventana apunta hacia él (información: alfa ≥ 200). Que no aparezca de sorpresa.

### Gemas y experiencia
- Gemas: rombos de 6 px; caen donde muere el enemigo y vuelan hacia el jugador al entrar
  en el radio del imán. **No vencen nunca** (perderlas por no llegar a tiempo iría contra
  «Justo»).
- Tope de 32 gemas en memoria: con el tope lleno, la más lejana (la que quedó atrás)
  se suma a la nueva, que cae cerca del jugador. No se pierde experiencia y no queda
  lejos. La gema que acumula se ve más grande.
- El nivel *n* pide **5 + 4·(n−1)** XP (5, 9, 13, 17…) **hasta un tope de 85** (desde
  el nivel 21). La experiencia que entra deja de crecer hacia el min 5 (la aparición
  llega a su tope); sin el tope, las últimas tarjetas se espaciaban hasta ~30 s («siento
  que es algo más lento al final»). Con él, una cada ~15–18 s hasta el techo.

| Hito | XP acumulada | Objetivo |
|---|---|---|
| Nivel 2 | 5 | ~10–15 s |
| Nivel 5 | 44 | ~1 min |
| Nivel 15 | 490 | ~4 min |
| Techo (34 subidas) | 2.050 | ~9 min |

- El techo llega más o menos cuando termina una buena partida: una normal termina con
  cupo libre, y curar 30 casi nunca se ve.
- Una tarjeta cada ~10–15 s al principio y cada ~25 s al final: las recompensas van
  al principio.
- La simulación comprueba estos hitos, junto con la mediana del bot y que los 4 inicios
  queden parejos.

### Accesibilidad
Las formas son la segunda señal además del color: jugador = círculo, gemas = rombos, y
cada tipo de enemigo su forma y tamaño (triángulo, triángulo estrecho, cuadrado, cuadrado
grande con borde).

### Curva de dificultad
La partida termina cuando la amenaza supera el poder del jugador. **El poder tiene
techo y la amenaza no**: cada mejora tiene nivel máximo y hay cupos (34 subidas hasta el
techo, ver «Ataques y pasivas»). Así
la partida es infinita en las reglas pero siempre termina, y lo que dura lo deciden
cómo juegas y qué eliges.

Qué sube:

**Una curva continua por variable, solo según el minuto** (igual para todos), sin
tramos ni topes. Al principio tu build crece más rápido que la dificultad (la parte de
armarte); hacia el min 8–10 se cruzan y después la dificultad te pasa cada vez más
rápido. El cierre sale solo, sin un momento en que «cambia el juego».

| Qué | Cómo sube | Min 4 | Min 10 | Min 15 |
|---|---|---|---|---|
| Enemigos por segundo | hasta el min 4; después el tope de ~54 visibles (15 % de cobertura) y la cola del grupo reaparece delante | | | |
| Vida | igual hasta el min 2; después ln(x) = 0,207·t + 0,0082·t² (t = min − 2): crece cada minuto un poco más (~×1,23/min al empezar, ~×1,45 en el min 12) | ×1,5 | ×7,6 | ×28 |
| Velocidad | +4,5 % por minuto desde el min 4, sin tope | ×1 | ×1,27 | ×1,5 |
| Daño | ln(x) = 0,05·m + 0,001·m², sin tope | ×1,24 | ×1,8 | ×2,6 |
| Tipos de enemigo y formaciones | en ventanas al azar | | | |

- **Vida igual hasta el min 2:** el arma inicial mata al básico de un golpe. Con la vida
  subiendo desde el principio pedía dos y la partida normal caía a 1:42.
- **Velocidad:** el básico (40 px/s) llega a 51 en el min 10 y a 60 en el 15; tú vas a
  70–98. Los normales no deberían superarte: moverte bien es la habilidad central. El
  rápido (75) te supera hacia el min 11 con la velocidad al máximo.
- **Daño sin tope y acelerando:** con tope (×2 desde el min ~14) la regeneración
  aguantaba los roces de quien arrastra al grupo.
- **El techo** (todo al máximo: cupos llenos y nivel 5) solo significa que ya no hay
  tarjetas ni cura al subir de nivel; no cambia la dificultad.

Cómo se llegó aquí: primero ×1,27 por minuto desde el min 2 (antes, +25 %/min desde el
min 4 y el doble cada 2 min desde el 8: una meseta cómoda y después una pared). Después,
una **recta final** que empezaba al completar la build: vida ×1,5/min, velocidad y daño
+10 %/min. Funcionaba, pero era un rompecabezas de tramos con cortes en minutos
distintos y rompía «Justo» (la dificultad dependía de cuándo completabas la build:
juntar gemas te adelantaba lo difícil). Las curvas continuas dan los mismos tiempos
con menos reglas.

Fases:

| Minuto | Qué pasa | Para qué |
|---|---|---|
| 0–1 | Solo el básico, pocos y lentos; primera subida de nivel a los ~10–15 s | Quien juega 2 min ya eligió mejoras y sintió que crece: las recompensas van al principio |
| 1–4 | Más enemigos hasta el tope; llegan el **rápido y débil** y el **lento con mucha vida** | Se arma la build; cada tipo pide otra respuesta |
| 2:30–4 | Primeras **formaciones** (anillo, estampida) | Se resuelven moviéndote, no con daño: llegan aunque la build sea débil |
| 4–8 | Tope de cantidad; los enemigos aceleran; **jefes**; muro (5) y anillo doble (7) | La build se pone a prueba; cada formación pide otra respuesta |
| ~8–10 | La dificultad alcanza a la build; quien juega bien completa la build hacia el 9 | Una muy buena partida termina 1–3 min después, peleando |

### Eventos al azar
Lo que tenía fecha fija se volvía predecible (el anillo del min 6 sorprendía una vez).
**Las curvas siguen el reloj, igual para todos** (vida, velocidad, daño, ritmo de
aparición): así cada partida es igual de difícil en promedio y los récords se comparan.
**Los eventos caen al azar dentro de ventanas**, distintos en cada partida:

| Evento | Ventana |
|---|---|
| Llega el rápido | min 1:30–2:30 |
| Llega el lento | min 3:30–4:30 |
| Jefe | el primero entre el min 3:30 y el 4:30 (después de la primera formación); después cada 1:30–2:30 (~5 en una buena partida; si no matas uno a tiempo, el siguiente lo alcanza) |
| Formación | la primera entre el min 2:30 y el 3:30; después cada 35–60 s |
| Olas | 25–45 s fuertes y 8–12 s de respiro |

**Formaciones:** una al azar entre las desbloqueadas, nunca la misma dos veces seguidas.

| Formación | Desde | Qué es | Qué pide |
|---|---|---|---|
| **Anillo** | siempre | 15 enemigos en círculo fuera de la vista, con un hueco de ~60° | abrirse paso o salir por el hueco |
| **Estampida** | siempre | franja de dos filas de 22 rápidos (~350 px, más ancha que la vista; la segunda 14 px atrás y corrida medio lugar) que cruza en línea recta por donde estás, con un hueco de 3 | llegar al hueco a tiempo (2 s de aviso) |
| **Muro** | min 5 | fila de 64 lentos (~1.000 px) con **el triple de vida**, que avanza en línea recta a 1,4 veces el paso del lento (~37–49 px/s), con un hueco de 3 cerca del centro | buscar el hueco o romper la pared; rodearlo se puede, pero pide ~5 s de costado a toda velocidad |
| **Anillo doble** | min 7 | dos anillos con los huecos en lados opuestos | elegir por dónde salir |

- Desde el min 10, uno de cada tres enemigos de los anillos es lento.
- **Muro largo:** con 510 px «aún lo pude rodear». Se probó que se corriera de costado
  para quedar frente a ti: no se rodeaba, pero «se siente raro» y la masa que te sigue,
  arrastrada por el muro, tapaba el hueco («terminé pasando asumiendo daño»). Quedó
  recto y de ~1.000 px (64 lentos; memoria de 128 enemigos). Descartados también: en
  arco (rodeable corriendo hacia atrás; parecido al anillo) y una pinza de dos muros
  (se escapa justo; parecida al anillo doble).
- **Las filas pasan a través de los demás enemigos** sin empujarlos ni ser empujadas:
  si arrastraran a la masa que te sigue, la juntarían en el hueco. Por un momento se
  ven encimadas con la masa; la fila, el hueco y tú se siguen leyendo.
- Las de línea recta no persiguen: cruzan y desaparecen al alejarse. Nada las empuja
  (ni los otros enemigos ni la onda): la fila no se deforma y aparta a los demás.
- El hueco cae al azar cerca del medio. Antes eran de ~100 px y pasaban lejos si te
  movías («las vi pasar muy lejos»); más anchas que la vista, te alcanzan siempre.
- **Despeje:** 3 s antes de cada formación no aparecen enemigos sueltos, para que llegue
  con la pantalla más vacía y se lea como un evento (con 54 en pantalla, 8 más no se
  notaban).
- **Aviso:** el anillo se ve venir (~2 s); la estampida y el muro arrancan lejos y se
  anuncian ~2 s antes con tres flechas en el borde, del lado por donde vienen. Las
  flechas de aviso (y la del jefe) van en `accent`, para no confundirse con enemigos.
- Si no hay lugar en memoria, se liberan los enemigos más lejanos.

Otros:
- **Jefe:** un enemigo grande (~24 px) con mucha vida y **embestida doble**: cada ~4 s,
  si está a la vista, se para 0,55 s marcando con una línea de puntos `accent` hacia
  donde estabas y se lanza en línea recta hasta 90 px más allá de ese punto (210 px como
  máximo): siempre te cruza y termina a la vista (el borde está a 120 px); al terminar
  vuelve a apuntarte, con un aviso corto de 0,35 s, y se lanza otra vez, ya desde
  dentro de la vista. Con 210 px fijos la segunda lo dejaba encima de ti y la primera de
  la vuelta siguiente salía ~90 px de la vista («se sale de la vista más
  frecuentemente»); antes de la doble, el regreso desde fuera lo dejaba a ~40 px y salía
  ~33 px. Hace la segunda más difícil (te llega en ~0,9 s desde el aviso en vez de
  ~1,65 s); si se siente injusta, alargar su aviso a 0,45 s. Probado: «ahora no se sale
  de nuestra vista». La velocidad sigue la curva de los enemigos: 160 px/s en el min 4 (~1,6 veces tu
  velocidad base), ~200 en el min 10, ~240 en el min 15; así no queda atrás cuando subes
  la tuya. El aviso no cambia con el tiempo (es tiempo de reacción). Mientras embiste,
  nada lo empuja ni lo frena. Pide mirarlo y apartarse a tiempo; antes era un lento
  grande y «solo es tiempo» matarlo.
  Antes era una sola embestida a 110 px/s fija con 0,8 s de aviso: «no noto la
  dificultad, la única vez que me mató fue porque me acerqué mucho» (con la velocidad al
  máximo, 98 px/s, embestía casi a tu paso). Una escolta se descartó («no me agrada»).
  Con bots que esquivan la línea (ver Simulación) la muy buena queda en 8:52 y el que
  arrastra al grupo en 10:15; el jefe es ~10–15 % del daño recibido. Probado desde el min 5: «se nota más rápido», «la segunda embestida sí
  es más desafiante, se siente como un verdadero jefe».
- **Fuera de la vista, te alcanza embistiendo:** no camina, encadena embestidas hacia
  ti con 0,3 s de pausa (~95 px/s de media, casi tu velocidad máxima: solo escapas
  huyendo en línea recta con la velocidad al máximo). La flecha del borde late (más
  grande) con cada embestida. Al entrar en la vista corta la embestida y vuelve a
  caminar; nunca entra embistiendo sin la línea de aviso.
  Antes te seguía a 35 px/s y con velocidad alta quedaba lejos («si escapaba los dejaba
  muy lejos», 3 jefes a la vez sin enfrentarlos). Se descartaron: reaparecer por delante
  como los demás (un jefe es único: «se teletransporta») y correr más rápido fuera de la
  vista («medio raro»).
  Otros juegos del género no teletransportan a sus jefes: te persiguen por el mapa y
  tienen cómo alcanzarte (un salto), o el mapa es cerrado.
- **Sin enemigos que disparan** en la primera versión; pueden llegar después como un
  tipo nuevo.

Justo:
- La curva depende solo del **tiempo de juego** (el mismo del récord, que no corre en
  pausa) y es igual para todos: nada de dificultad que se adapta a cómo vas. Lo único
  al azar es cuándo y cuál evento, con el mismo reparto para todos.
- Ningún enemigo aparece a menos de ~100 px del jugador: aparecen fuera de la vista.
- Tras un golpe, ~0,5 s de invulnerabilidad (con su destello transitorio): no se muere
  de un solo golpe.
- Un **modo difícil** (la misma curva, más rápida) con su propio récord queda para
  después.

Cómo se ajusta: con la simulación (ver «Simulación»). Objetivo: mediana del bot
~4–5 min, para que una persona que piensa sus mejoras llegue a 6–10.

### Tipos de jefe
Decidido el 2026-12-02. Tres tipos: el **embestidor** (el de siempre), el **saltador** y
el **vórtice**. Hecho: la bolsa y el saltador; falta el vórtice.

Reglas para todos:
- **Igual de difíciles en un mismo minuto:** cada tipo tiene su propia vida (y, si hace
  falta, velocidad), ajustada con el simulador para que quite parecida vida por minuto;
  el reloj los endurece a todos por igual. Nada de jefe fácil, medio y difícil: el tipo
  sale al azar, y con dificultades distintas dos partidas tendrían suerte distinta y los
  récords no se compararían. Todos hacen el mismo daño (20 × la curva): lo que cambia
  es el comportamiento.
- **Al azar desde el primero, con una bolsa:** al empezar la partida se mezclan los
  tipos y salen en ese orden; al vaciarse se mezclan de nuevo, sin repetir el último.
  Una partida normal ve 0 o 1 jefe: si el primero fuera siempre el mismo, casi nadie
  vería los otros. Cada uno trae su aviso visible, así que no hace falta aprender de a
  uno. Cuándo salen no cambia (el primero en el min 3:30–4:30, después cada 1:30–2:30).
- **Rojo como los enemigos**, con el centro oscuro de jefe; la **forma** dice cuál es,
  elegida por lo que hace: el embestidor, un bloque (un ariete); el saltador, una
  cúpula que se aplasta y se estira (algo que rebota); el vórtice, una espiral con
  brazos que salen del cuerpo. Los avisos, en `accent`.
- **Solo piden moverte:** nada que dependa de a dónde apuntan tus ataques (son
  automáticos). Y cada uno resuelve cómo alcanzarte si huyes.

**Saltador** (cúpula; vida ×0,85, porque pasa tiempo en el aire):
- Camina hacia ti (35 px/s). Cada 1,5 s de caminar, si se ve, se aplasta 0,25 s y salta.
- Al despegar marca un **círculo de puntos de 38 px** donde vas a estar en 0,5 s si
  sigues igual (quieto: donde estás). El círculo queda fijo y se llena como cuenta
  regresiva. Vuela 0,9 s: va más alto que su sombra y tenue, no te toca ni recibe
  daño, y el disparo no lo apunta.
- Cae en el centro: si estás dentro, te golpea (el daño de tocarlo); aparta a los
  enemigos que haya en el círculo (esquivarlo te deja un claro) y un anillo rojo breve
  marca el golpe.
- **Rebota:** 0,3 s después vuelve a aplastarse (0,15 s) y salta otra vez, igual. Tras
  el segundo queda 1 s quieto: el momento de pegarle.
- **Justo:** desde el centro hay que recorrer ~44 px: 0,63 s a tu velocidad base, más
  ~0,22 s de reacción = ~0,85 s; vuela 0,9 s. Por eso el rebote no es más rápido: con
  0,65 s (probado) desde quieto no se podía salir. Si vas corriendo, el círculo cae
  delante: frenar o girar es inmediato, pero hay que decidirlo.
- Fuera de la vista salta hacia ti de a 150 px con 0,3 s de pausa (~97 px/s de media,
  como el embestidor). Nunca cae sobre ti sin el círculo.
- **Ajuste con el simulador** (bots que salen del círculo por el lado con menos
  enemigos; todos los jefes de un tipo, `simular.ps1 -Jefe`). Embestidor: bot jugador
  4:10 de mediana, el que arrastra al grupo 6:22. Saltador: con un salto de 32 px y 1 s,
  4:26 y 7:53 (casi no golpeaba: 0,5 golpes por minuto contra 1,9); con el rebote de
  0,65 s, 4:14 y 6:31, pero injusto; con todo lo de arriba, **4:17 y 6:42**. Golpea
  poco de forma directa (0,5 por minuto): su peligro es a dónde te obliga a ir, que
  suele ser contra la masa. La vida de cada tipo se ajusta al final, con el vórtice.
- **Probado** (2026-12-02, desde el min 4, todos saltadores, con traza):
  - sin velocidad (disparo 4, onda 4, cadencia 3, vida 3, imán 2, daño 1): moriste a
    los 25 s del jefe (sin traza);
  - con velocidad 5: 21 saltos, al caer **fuera el 100 %**, reaccionas al círculo en
    ~226 ms (como a la línea del embestidor, 223); nunca te tocó, moriste por la masa a
    los ~50 s. «Lo sentí más fácil, ya que subí velocidad»;
  - sin velocidad (parecida a la primera): 13 saltos, **fuera el 77 %**; los 3 que te
    alcanzaron te tomaron saliendo (a ~28–32 px del centro, el borde a 38); lo mataste
    en ~33 s.
  Con el embestidor estabas fuera de su camino el 63 %. **La dificultad queda así**
  («creo que la dificultad está bien»): con una build normal se parece al embestidor; la
  pasiva de velocidad es su contra.

**Vórtice** (espiral; por hacer):
- Camina hacia ti. Cada ~4,5 s avisa ~0,6 s (los brazos se alargan y giran, y aparecen
  estelas `accent` en espiral) y **traga** ~1 s: a ti te arrastra con el ~55 % de tu
  velocidad (igual con cualquier build), desde cualquier distancia (así te alcanza); a
  los enemigos y a las gemas, a ~60 px/s dentro de ~150 px, así que se amontonan sobre
  él. Las formaciones y los otros jefes no se mueven.
- Pide resistir el tirón hacia una bola de enemigos; las gemas que se juntan ahí son
  un premio con riesgo. Que todo se mueva hacia él es el indicador: solo arrastrarte a
  ti, con flechas en tu camino, se sentía como una cuerda y no como un vórtice.

Descartados, con su razón:
- **Bombardero** (marca varios círculos con un hueco) y **pulso** (anillo que estalla
  alrededor de él): de la misma familia que el embestidor y el saltador (ver el aviso
  y apartarte); el bombardero carga demasiado la pantalla de 240 px. El pulso queda de
  reserva si el vórtice no convence.
- **Serpiente:** para encerrarte tendría que medir más que la ventana (~250 px), y
  llena la pantalla de círculos rojos; en la práctica era un embestidor que dobla con
  un muro detrás.
- **Gemelos** (dos jefes unidos por un rayo): bastaba quedarse detrás de uno.
- **Divisor** (se parte al morir): mientras vive solo camina («solo es tiempo»).
- **Invocador** (suelta escoltas): es la escolta que ya se descartó.
- **Acorazado** (solo recibe daño de espaldas): no decides a dónde disparas.
- **Lanzador** y cualquier jefe con **proyectiles:** en el género se usan (Brotato,
  Halls of Torment), pero en 240 px a opacidad baja, entre ~54 enemigos, ensucian y
  mezclan dos tipos de peligro.
- **Invisible:** choca con «Claro».

### Celda, cantidad de enemigos y tarjetas
Decidido con el prototipo (fotos a 200, 240 y 280, al 100 % y al 25 % de opacidad,
sobre fondo oscuro y claro).

- **Celda 240×240.** Es la menor que cumple el requisito de reacción: desde el borde
  hay ~114 px hasta el jugador, ~1,5 s para el enemigo rápido (75 px/s). En 200 son
  ~94 px (1,25 s) y las tarjetas no dan para «Velocidad»; en 280 sobra espacio en el
  inicio y los enemigos se ven chicos.
- **Enemigos:** tope de 54 visibles (15 % de cobertura con enemigos de 12 px) y 128 en
  memoria (los visibles, los que llegan y una formación entera). Se ve lleno pero se lee.
  Fórmula: visibles ≈ cobertura × área útil ÷ área de un enemigo; con más de ~20 % ya
  no se ve por dónde escapar. Al llegar al tope, la presión sube con más vida, no con
  más cantidad.
- **3 tarjetas** de ~72 px al subir de nivel; la de inicio, 4 ataques en 2×2.
- **Sin panel en pausa ni al elegir:** el juego se atenúa (alfa /4), el fondo no.

Consumo con la pantalla llena (54 enemigos, 3 ataques; `consumo.ps1` con
`SWARM_FILL=1`): .exe 101 KB, memoria 1,79 MB, CPU en reposo 0 ms, dibujo 0,51–0,74 ms
por frame (con 128 en memoria: 102,5 KB, 1,80 MB, 0,49 ms; igual que con 64). Todo
dentro de los topes.

### Simulación (paso 3)
`herramientas\simular.ps1 [partidas] [semilla] [ms de reacción]` compila
`herramientas\swarm_sim.c`, que incluye `swarm.c` tal cual (la misma lógica del widget),
y juega cientos de partidas sin ventana con dos bots que eligen tarjetas al azar:
- **jugador:** esquiva lo cercano, va por las gemas y, con un ataque de cerca, se acerca
  a los enemigos hasta tenerlos a tiro;
- **que solo huye:** nunca se acerca a nada (mide si escapar sin pelear alcanza);
- **que arrastra al grupo:** gira alrededor del centro de la masa que lo sigue a
  ~60–110 px, con la masa a un costado, hacia el lado con menos enemigos por delante, y
  va por las gemas cercanas; sube sus ataques, junta tres pronto (sin órbita) y de
  pasivas elige velocidad, vida, cadencia y daño (como tus trazas).

`-Desde <min>` empieza en ese minuto como `SWARM_START`; `-Bots <n>` corre uno solo
(1 jugador, 2 el que huye, 3 el que arrastra al grupo). Los tres esquivan la embestida
del jefe mirando su línea de aviso (`-SinEsquivar` lo apaga), y cada bot resume cuántas
veces lo golpea el jefe por minuto y qué parte del daño es suya.

**Calibración del que arrastra al grupo:** a **44 ms** reproduce tus partidas con esa
estrategia: desde el min 10, mediana **17:06** (tú: 17:09); desde cero, **15:14** con
el techo a ~9:15 (tú: 15:24, techo en el 10:04). A 175 ms muere enseguida (10:48 desde
el 10): arrastrar al grupo bien pide planear, y una persona lo compensa con reacción.
El bot jugador no arrastra al grupo, y por eso decía 2–3 min tras el techo mientras tú
aguantabas 5–7.

**Calibración con partidas reales** (registro `SWARM_LOG`, eligiendo siempre la primera
tarjeta, que equivale a elegir al azar como el bot): disparo 5:06, aura 3:44, órbita
4:14, onda 9:46; mediana ~4:40. Caen entre el bot de 156 y el de 200 ms: el bot
decide cada **~175 ms** por defecto.

Lo que salió de la simulación y de jugar:
- **Hitos de experiencia:** se cumplen con cualquier bot: nivel 2 a ~0:10, nivel 5 a
  ~0:50, nivel 15 a ~3:40, techo a ~10 min (~9 min con el tope de experiencia).
- **Ataques iniciales parejados:** la órbita (daño 8 no mataba de un golpe al básico)
  y el aura eran los peores. Subidos: órbita 10 / 14, aura 5 / 7 / 9.
- **Huir sin pelear no alcanza** salvo con reflejos imposibles (~22 ms).
- **Desde el min ~10 no se sentía difícil** (eligiendo a gusto: 17:21 en nivel 37, «me
  dejé morir»): la cantidad dejaba de subir en el min 4, rodear al grupo funcionaba
  demasiado bien y la onda y el aura neutralizaban todo. Arreglos: anillos, enemigos
  que aceleran, resistencia del lento y el jefe, y la vida en una sola curva.
- **Las gemas quedaban lejos** (la sobrante se sumaba a la más lejana): ahora te siguen.
- **El disparo rendía poco al subir** (los proyectiles extra iban al mismo enemigo):
  ahora cada uno va a un enemigo distinto.

- **Después del techo no pasaba nada interesante** (con los arreglos: 14:56 en nivel 44,
  «me dejé morir»; los anillos se notaban la primera vez y después no): recta final,
  formaciones que rotan y eventos al azar.

Hoy (formaciones, recta final y eventos al azar), 100 partidas por inicio:

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 5:19 | 5:04 | 4:54 | 4:24 | **5:00** | 0:52–2:00 |
| 44 ms (una muy buena partida) | 11:21 | 10:55 | 10:37 | 11:40 | **11:04** | 2:00–3:04 |
| ~175 ms, solo huye | | | | | 2:11 | |

Mediana en el borde alto del objetivo (4–5 min), inicios a menos de 20 % entre sí y una
buena partida termina 2–3 min después del techo.

Con estampida y muro grandes y el despeje: mediana **4:39** (disparo 5:03, aura 4:41,
órbita 4:44, onda 4:22); solo huye 2:06.

- **Formaciones que no se notaban** (2 partidas: 5:25 y 13:32, «me mataron», la recta
  final «lo más apretado» pero sin corte de golpe): estampida y muro más anchos que la
  vista, con hueco, que no se deforman, y despeje antes de cada formación.

**Ritmo de las tarjetas** (bot de 44 ms para llegar al techo; mediana del segundo en que
sale cada una). Antes del tope de experiencia, las últimas se espaciaban: +21 s en el
nivel 28, +25 s en el 32, ~30 s cerca del techo (10:15). Con el tope de 85:

| Nivel | 2 | 3 | 4 | 5 | 8 | 12 | 16 | 20 | 24 | 28 | 32 | 35 (techo) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Segundo | 10 | 20 | 31 | 48 | 96 | 164 | 234 | 299 | 367 | 431 | 498 | 548 |
| Espera | 10 | 10 | 11 | 17 | 19 | 16 | 18 | 16 | 16 | 15 | 18 | 18 |

Las tres primeras salen cada ~10 s y después cada ~15–18 s hasta el techo. Tus tiempos
reales (13, 19, 32, 42, 63, 76, 98 s) coinciden con el bot.

- **Formaciones tarde:** con la primera en el min 5–7, la mitad de las partidas
  terminaba sin ver ninguna (las 3 tuyas). Ahora la primera llega en el min 2:30–3:30
  (muro desde el 5, anillo doble desde el 7). Sola, no cambia la mediana (4:40).
- Probado y descartado: pedir más experiencia al inicio para que todas las tarjetas
  salieran cada ~18 s desde la primera. La build llegaba débil a la mitad (nivel 15 a
  4:18 en vez de 3:37) y la mediana bajaba a 3:25.

Hoy (formaciones desde el min 2:30 y tope de experiencia), 100 partidas por inicio:

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 5:15 | 4:42 | 4:41 | 4:48 | **4:50** | 1:47–2:26 |
| 44 ms (una muy buena partida) | 10:46 | 11:44 | 11:24 | 11:37 | **11:16** | 2:50–3:56 |

- **Jefe sin desafío y tarde** («es fácil matarlo, solo es tiempo»; con el primero en
  el min 5–7, una partida normal no veía ninguno): embestida y primer jefe en el min
  3:30–4:30. Con eso (el bot no lee el aviso; esquiva solo lo que tiene cerca):

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:36 | 4:21 | 4:15 | 4:17 | **4:22** | 1:16–2:14 |
| 44 ms (una muy buena partida) | 10:41 | 10:01 | 10:52 | 11:30 | **10:55** | 2:43–3:33 |

Con jefes cada 2:30–3:30 una buena partida veía ~3; ahora cada 1:30–2:30 (~5):

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:51 | 4:37 | 4:19 | 4:47 | **4:35** | 1:46–2:12 |
| 44 ms (una muy buena partida) | 10:41 | 10:49 | 10:28 | 11:09 | **10:47** | 2:55–3:26 |

- **Final largo, jefes que quedaban atrás y muro fácil de rodear** (15:24, techo en el
  10:04, «me dejé morir porque era largo»): velocidad que sube en la recta final, jefe
  que te alcanza embistiendo y muro de ~510 px más rápido.

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:55 | 4:33 | 4:21 | 4:19 | **4:29** | 1:41–2:18 |
| 44 ms (una muy buena partida) | 9:52 | 8:59 | 10:45 | 11:12 | **10:31** | 2:21–2:41 |

- **Estampida que se veía chica y muro que se rodeaba** (desde el min 5 con
  `SWARM_START`: el jefe «volvía embistiendo», «el muro aún lo pude rodear», la
  estampida «es pequeña»): estampida en doble fila y muro que se corre de lado.
- **El muro que se corría se sentía raro y llegaba con el hueco tapado:** muro recto de
  ~1.000 px y filas que no empujan a la masa.

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:50 | 4:19 | 4:25 | 4:16 | **4:25** | 1:46–2:09 |
| 44 ms (una muy buena partida) | 10:19 | 9:47 | 10:22 | 10:50 | **10:28** | 2:24–2:38 |

- **Arrastrar al grupo alargaba la recta final** (5–7,5 min con el bot que arrastra):
  la cola del grupo reaparece delante (1,5 por segundo con el cupo en ¾) y el daño sube
  +10 %/min sin tope tras el techo. Ajustes probados: con 2 por segundo y +20 %/min,
  1:30–1:55 (corto; el daño pesaba poco: sin él, 1:53–2:33); reciclando siempre, la
  órbita caía a 2:58; solo con el cupo lleno, el que arrastra volvía a 3:42–5:12.

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras el techo |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:25 | 4:18 | 4:18 | 4:04 | **4:15** | 1:13–1:52 |
| 44 ms (una muy buena partida) | 10:51 | 10:20 | 10:31 | 10:49 | **10:36** | 1:56–2:18 |
| Arrastra al grupo, 44 ms | 11:44 | 12:01 | 10:49 | 11:44 | **11:35** | 2:15–2:44 |
| Arrastra al grupo, 44 ms, desde el min 10 | 12:12 | 12:42 | 12:23 | 12:27 | **12:28** | 2:12–2:42 |

- **Curvas continuas** en vez de tramos y recta final (ver «Curva de dificultad»; «con
  gradual me refería a toda la partida»). Ajustes probados: con la vida subiendo desde
  el min 0, la partida normal caía a 1:42; con la vida acelerando más (0,011·t²), la muy
  buena caía a 8:37 sin acortar las largas de quien arrastra; con el daño acelerando el
  doble (0,002·m²), la muy buena caía a 9:31 y quien arrastra terminaba 1:25–1:55 tras
  completar la build.

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras completar la build |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:43 | 4:15 | 4:14 | 4:09 | **4:23** | 0:56–1:49 |
| 44 ms (una muy buena partida) | 9:38 | 9:57 | 9:36 | 10:43 | **9:57** | 1:47–2:03 |
| Arrastra al grupo, 44 ms | 11:10 | 10:42 | 9:48 | 10:57 | **10:48** | 1:59–2:13 |
| Arrastra al grupo, 44 ms, desde el min 10 | 11:58 | 13:27 | 11:51 | 11:57 | **12:06** | 1:51–3:27 |

Las más largas de quien arrastra (p90) bajaron de 16–18 a 13–15 min.

- **Reciclaje de la cola gradual** (una recta, 0,12/s por minuto, en vez de 1,5/s fijo;
  con 0,15 la muy buena caía a 9:25). Probado desde cero con las curvas continuas:
  6:39, nivel 26, «se siente bien».

| Bot | Disparo | Aura | Órbita | Onda | Mediana | Tras completar la build |
|---|---|---|---|---|---|---|
| ~175 ms (como una persona) | 4:50 | 4:27 | 4:07 | 4:25 | **4:28** | 1:23–1:44 |
| 44 ms (una muy buena partida) | 9:20 | 9:20 | 9:44 | 10:17 | **9:44** | 1:27–2:17 |
| Arrastra al grupo, 44 ms | 11:00 | 11:11 | 8:50 | 11:14 | **10:53** | 1:58–2:15 |

- **Embestida doble y más rápida, y los bots la esquivan.** Los tres bots miran la
  línea de aviso (y el camino mientras embiste): si están en él, se apartan hacia el
  costado al que ya iban, sumado a lo demás que hacen (con su tiempo de reacción).
  Apartarse siempre al costado más cercano y olvidando lo demás le cortaba la partida
  al que arrastra al grupo (9:51 → 6:23: invertía su giro y se metía en el grupo).
  `-SinEsquivar` lo apaga para comparar. «Golpes del jefe» = veces que te toca por
  minuto con un jefe en juego.

| Bot | Mediana sin esquivar | Mediana esquivando | Golpes del jefe/min (sin → con) | Daño que es del jefe (con) | Tras completar la build |
|---|---|---|---|---|---|
| ~175 ms | 4:10 | **4:10** | 4,3 → 1,9 | 9 % | — |
| 44 ms | 6:51 | **8:52** | 3,1 → 1,1 | 15 % | — |
| Arrastra al grupo, 44 ms | 9:51 | **10:15** | 1,7 → 1,0 | 13 % | 1:39–1:45 |

  Sin esquivar, el bot sobrestimaba el jefe (la muy buena bajaba a 6:51). Esquivando,
  el jefe es ~10–15 % del daño que recibe una buena partida: se siente, sin decidirla.
  Tras completar la build quedan ~1:40 con el bot (objetivo 2–3 min); tu partida desde
  el min 10 (antes de este cambio) aguantó 2:41.

- **Calibración con trazas (`SWARM_TRACE`).** El widget graba 5 veces por segundo tu
  posición, teclas, vida, enemigos a <30/60/120 px, el hueco al más cercano, el centro
  del grupo y el jefe; y al frame cada cambio de teclas y de fase del jefe, y cada golpe.
  El simulador graba lo mismo para el bot, y `herramientas\comparar_traza.py` resume
  ambos. Dos partidas tuyas desde cero: 12:31 y 13:44, build completa 9:10 y 9:52, y
  **3:21 y 3:52 tras la build**; el bot que arrastra al grupo hacía 10:30 con 1:45.
  - Arrastras al grupo a la misma distancia que el bot (~60 px), pero con la mitad de
    enemigos cerca desde el primer minuto (0–3 min: 3,9 a <120 px; el bot 15).
  - Giras alrededor del grupo a los dos lados por igual (el bot, 76 % a uno). Enseñarle
    a girar hacia el lado más libre lo emparejó (50 %) pero casi no cambió su duración.
  - Hacerlo más cauto (apartarse desde 40–60 px en vez de 30) lo empeoró (7:56).
  - **La diferencia eran las tarjetas:** juntas tres ataques pronto (disparo, aura,
    onda) y de pasivas velocidad, vida, cadencia y **daño**; el bot elegía imán y dejaba
    los ataques nuevos para el final. Con tus tarjetas: 12:43 empezando con disparo,
    build a 9:23, **3:17 tras la build**, el jefe 5 % de los golpes (tú 5 %).

| Bot que arrastra al grupo, 44 ms, con tus tarjetas | Disparo | Aura | Órbita | Onda | Mediana | Tras completar la build |
|---|---|---|---|---|---|---|
| | 12:28 | 12:19 | 11:52 | 12:25 | **12:17** | 2:23–3:03 |

  Así, quien arrastra al grupo con una buena build queda en ~2:20–3 min tras completarla:
  dentro del objetivo. Una tercera partida tuya (con imán en vez de daño): 10:49, build
  a 9:45, 1:04 tras la build. Tus tres: 3:21, 3:52 y 1:04 tras la build (mediana 3:21);
  el bot 2:54 de mediana: calibrado. Con los eventos al frame: pulsas una dirección de
  costado ~220 ms después de que aparece la línea del jefe y al embestir ya estás fuera
  de su camino el 63 % de las veces (el bot: 45 ms y 56 %; sus 44 ms no son tu reacción
  literal, compensan que decide peor).

El registro (`SWARM_LOG`) anota también el segundo del techo (`techo=`, -1 si no llegó),
cada formación (`formacion=… segundo=…`) y el segundo de cada tarjeta (`tarjetas=…`,
desde el nivel 2).

### Pruebas de jefes y de la partida (2026-12-02)
Con `SWARM_BUILD` y `-Jefe` en el simulador (~50 tandas de 40 a 400 partidas; bot 1 =
jugador a ~175 ms, bot 3 = el que arrastra al grupo a 44 ms). Sin cambios en el juego
todavía: lo de abajo está **por discutir** (ver «Con qué jugador se calibra»).

Calibración de los bots con tus trazas:
- Embestidor: el bot queda fuera de su camino el 58 % (tú 63 %).
- Saltador: el bot salía del círculo el 98–99 % (tú 77 % sin velocidad, 100 % con
  velocidad 5). Con una demora de 350 ms antes de reaccionar al círculo (más su
  decisión cada ~175 ms: ~440 ms en total), 78 % y 97 %: queda así por defecto
  (`SIM_JUMP_DELAY`). Sin calibrar, el saltador parecía mucho más fácil de lo que es.

Jefes (mediana bot 1 / bot 3, todos los jefes de un tipo):

| Build | Embestidor | Saltador (vida ×0,85) | Saltador (vida ×0,70) |
|---|---|---|---|
| al azar | 4:11 / 12:18 | 4:11 / 12:10 | 4:18 / 12:18 |
| sin velocidad | 5:17 / 12:02 | 4:33 / 11:27 | 4:31 / 11:40 |
| con velocidad (primero) | 3:14 / 11:59 | 3:13 / 11:40 | — |
| completa desde el min 8, con velocidad | 10:22 / 12:21 | 10:27 / 12:08 | — |
| completa desde el min 8, con alcance en vez de velocidad | 11:10 / 12:30 | 10:59 / 11:53 | — |

- Con build al azar cuestan lo mismo. Sin velocidad, el saltador es más difícil (20–45 s
  menos) y llega a ser hasta el ~60 % del daño recibido; con velocidad casi no toca.
- El bot 1 mataba al saltador mucho menos que al embestidor (38 % contra 55 %): se
  quedaba y seguía golpeando. Con vida ×0,70, 48 % en 31 s (el embestidor 55 % en 33 s)
  y las medianas al azar iguales. Propuesta: vida ×0,70.

La partida en general (bolsa de jefes):
- **Tres ataques pronto** es lo que más pesa: el bot 1 dura 8:35 priorizándolos, contra
  4:18 al azar.
- Priorizar una pasiva hasta el 5 antes que nada empeora al bot 1, salvo vida (4:44):
  velocidad 2:51, imán 3:16, daño 3:35, alcance 3:46, cadencia 4:08. Ojo: «hasta el 5
  antes que nada» es un extremo artificial (deja los ataques sin subir).
- **Imán** es la peor mejora para los dos bots (bot 3: 12:05 → 10:44).
- El bot 3 muere a las ~11:50–12:20 con casi cualquier build (sin vida, 10:51): el
  cierre lo pone el reloj, como se decidió; las tarjetas del final pesan poco.
- Órbita, el ataque inicial más débil en casi todas (10–40 s menos).

Métricas nuevas del simulador por tipo de jefe: cuántos salen, cuántos mueren y en
cuánto, y en qué parte de las muertes el golpe final fue suyo.

### Con qué jugador se calibra (2026-12-02)
Discutido tras las pruebas de arriba; cambia cómo se leen y qué se mide de nuevo.

**El problema:** el bot que arrastra al grupo, calibrado contigo, decide cada **44 ms**
(una persona, ~200–250 ms). Coincide contigo en cuánto dura la partida, pero por otro
camino: peor estrategia con reflejos sobrehumanos. Ante algo nuevo puede reaccionar
distinto (con el saltador hubo que agregarle 350 ms de demora). Calibrar solo por la
duración no alcanza.

**Tres referencias, cada una para una pregunta** (más una configuración extrema):

| Referencia | Para qué | Cómo |
|---|---|---|
| **Jugador típico** | la dificultad: el ritmo, cuándo muere la mayoría, cuántos jefes ve (objetivo: mediana ~4–5 min) | reacción normal, distracciones y errores, tarjetas razonables pero no perfectas; si juegan otras personas con traza, calibrado con ellas |
| **Tú** | lo único comprobado contra una persona real: multiplicar tus partidas, predecir cómo te iría con algo que no jugaste (el vórtice) y servir de base a los otros | calibrado con tus trazas en todo (esquivar, distancia al grupo, giros, tarjetas), no solo en la duración |
| **Techo humano** | que sea justo y sin trampas: si se puede jugar para siempre, si algo es imposible de esquivar, si una estrategia rompe el juego; no fija la dificultad | la mejor estrategia que se encuentre, con límites humanos; probado con 150, 200 y 250 ms para ver cuánto depende el juego de la reacción (si con 150 cambia todo, premia demasiado los reflejos) |
| **Perfecto** (configuración, no otro bot) | dos revisiones: golpes que no se pueden evitar ni con juego perfecto (injustos) y estrategias que sobreviven indefinidamente (agujeros) | el techo humano con los límites en cero: reacción instantánea, sin distracciones ni errores |

**Tu nivel:** no se sabe con certeza (solo hay datos tuyos). Juegas como quien conoce
el género (tres ataques pronto, arrastrar al grupo; 10–15 min desde cero, el bot típico
~4): probablemente por encima del típico. Para saberlo, que jueguen **2 o 3 personas
más con traza** (`SWARM_TRACE`), sin explicarles nada: daría el ancla real del jugador
típico, que hoy es una suposición.

**Reacción** (referencias generales, no medidas aquí):

| | Promedio | Muy entrenada | Élite |
|---|---|---|---|
| Simple (aparece algo y aprietas) | ~250 ms | ~180–200 ms | ~150 ms |
| Con elección (ver el aviso y decidir hacia dónde) | ~400–450 ms | ~300 ms | ~250 ms |

Tú: ~223 ms ante la línea del embestidor (simple, con la demora de pantalla y teclado
incluida) y ~440 ms ante el círculo del saltador (con elección). La práctica mejora
sobre todo la de elección, porque se aprende a anticipar (eso ya es conocimiento).

**Qué hace a un jugador** (los bots de hoy solo tienen la reacción y una estrategia fija):
1. Límites del cuerpo: reacción simple y con elección; precisión (8 direcciones, teclas
   que se sueltan tarde); percepción (avisos chicos en 240 px a opacidad baja).
2. Conocimiento y estrategia: cómo moverse (distancia al grupo, giros, gemas), qué
   tarjetas elegir, anticipar (p.ej. que el saltador apunta hacia donde vas).
3. Lo humano: **atención** (es un widget para jugar mientras haces otra cosa: a veces
   no se ve un aviso; quizás lo más importante aquí), errores y variación (una tecla
   equivocada, una mala decisión), saturación (con muchas amenazas se decide peor),
   ánimo (en una prueba te dejaste morir tras matar al jefe).
Sin algo del grupo 3, un bot siempre juega mejor que una persona con su misma reacción.

**Cómo afecta a lo propuesto arriba:**
- Saltador con vida ×0,70: se sostiene (medido con el bot jugador, el típico, y la
  demora del círculo calibrada contigo); confirmarlo con el techo humano.
- Pasivas «trampa» e imán: **no se sostienen como se midieron**. «Una pasiva hasta el 5
  antes que nada» no lo hace nadie; medir con la misma cantidad de tarjetas (tres
  ataques más una pasiva distinta cada vez). Que tres ataques pronto pesen mucho sí
  parece firme (tú lo haces).
- El cierre a las ~12 min: lo midió el bot de 44 ms; con el techo humano una buena
  estrategia podría estirar la partida y hacer que las tarjetas del final importen.

**Cómo seguimos** (en este orden):
1. Bots con todo como parámetro: reacción simple, reacción con elección, probabilidad
   de no ver un aviso, errores, saturación; la estrategia aparte (sus ~10 números:
   distancia al grupo, gemas, giro, tarjetas…).
2. Recalibrar el bot «tú» con tus trazas en todos esos indicadores, a ~200 ms.
3. Jugador típico: ese bot con más reacción, más distracción y peores tarjetas (con
   otras personas, si juegan).
4. Techo humano: buscar automáticamente la mejor estrategia (búsqueda de parámetros con
   el simulador; horas con 16 núcleos, sin redes neuronales) con límites humanos, y
   probarlo a 150, 200 y 250 ms; más la configuración perfecta para las dos revisiones.
5. Repetir las pruebas de jefes y de la partida con los tres (y las pasivas con la
   misma cantidad de tarjetas).
6. Recién entonces decidir: vida del saltador, pasivas e imán, cierre de las ~12 min.
7. Después, el vórtice (probado con los mismos bots).

### Paso 1 hecho: el bot con parámetros (2026-12-02)
`swarm_sim.c` separa los límites de una persona de su forma de jugar, cada grupo en una
variable «clave=valor,…» (`simular.ps1 -Humano "…" -Estrategia "…"`). Lo que no se
nombra queda como antes: con todo por defecto, la salida es idéntica a la de antes
(comprobado con la misma semilla).

| Humano (`SIM_HUMANO`) | Qué es | Por defecto |
|---|---|---|
| `period` | ms entre decisiones | 175 (el argumento de reacción lo pisa) |
| `lag` | reacción simple: lo que decide llega a las teclas tanto después (ve el pasado) | 0 |
| `charge`, `jump` | reacción con elección ante la línea y el círculo, además de `lag` | 0 y 350 |
| `miss` | % de avisos del jefe que no ve | 0 |
| `err` | % de decisiones equivocadas (una dirección al azar o soltar todo) | 0 |
| `jitter` | imprecisión: gira lo que quería hasta ± tantos grados | 0 |
| `sat` | saturación: con 10 enemigos a < 80 px decide y reacciona (1 + sat) veces más lento | 0 |
| `lapse`, `lapse_s` | distracciones por minuto (deja de mirar y mantiene las teclas) y su duración | 0 y 1 s |

Estrategia (`SIM_ESTRATEGIA`): `scare`, `melee_scare`, `kite_scare` (a cuánto hueco se
aparta), `boss_w`, `gem_r`, `gem_w`, `orbit_in`, `orbit_out`, `mass_r`, `orbit_pick`,
`cards`, `melee_reach` (hasta dónde se acerca con un ataque de cerca) y `anticip`
(decide sobre dónde estarán las cosas dentro de tantos ms). Lo humano usa un azar
propio, aparte del de la partida.

Cada parámetro mueve el resultado hacia donde debe (bot jugador, mediana; bot que
arrastra, a 44 ms): `miss=30` 4:16 → 4:07 y el saltador pasa de 12 % a 27 % del daño
(bot 3); `err=15` 4:16 → 2:06; `sat=2` 4:16 → 0:59; `lapse=6` 4:16 → 3:03; `jump=0`
deja al saltador casi sin golpes; `charge=250` casi no cambia (la línea avisa con
tiempo de sobra).

**Hallazgo: los bots de hoy no sirven con la reacción de una persona.** Con `lag=200`
el bot jugador dura 0:24 de mediana (antes 4:16) y el que arrastra, 2:15 (antes 12:18).
Es gradual (25 ms: 4:01; 50: 3:24; 100: 1:03; 150: 0:35), no un error. En una partida
concreta (aura, un solo enemigo cerca) las teclas van hacia un lado mientras ya decidió
el contrario: **oscila**. Su forma de decidir (sumar un empujón por cada enemigo cercano
y la atracción de las gemas, y recalcular cada 175 ms) solo funciona si ve el presente;
corregir números no lo arregla: más margen (`melee_scare` 40–60), no acercarse
(`melee_reach=99`) o anticipar (`anticip` 100–300) dejan al jugador en 0:23–0:38 (el
que arrastra, con `anticip=200`, sube a 4:24). Una persona con 200 ms no juega así:
elige una dirección pensando en lo que va a pasar y se compromete con ella.

Consecuencia para el paso 2: antes de calibrar hace falta **otra forma de decidir**,
que aguante el retraso. Propuesta: en cada decisión, probar las 8 direcciones y quedarse
quieto, imaginar ~0,5 s hacia adelante (él con esa dirección; los enemigos acercándose)
y puntuar cada una (cuánto se acerca lo peligroso, gemas, el giro alrededor de la
masa), como ya hace para salir del círculo del salto. Sus pesos serían la estrategia.

### Cómo buscar la estrategia (discutido el 2026-12-02)
- **Varias estrategias:** habrá familias distintas (arrastrar al grupo, pelear dentro
  del aura, huir disparando), cada una con su mejor punto; mejorar de a poco lleva al
  mejor de la familia donde se empezó, no al mejor de todos. Por eso se busca desde
  varios puntos de partida. Si una familia aplasta a las demás, es una señal para el
  diseño (el juego empuja a jugar de una sola forma).
- **En qué basarse:** el techo humano, en la mejor encontrada; el bot «tú», en la tuya
  (la que reproduce tus trazas); el típico, en una razonable pero imperfecta.
- **No es adivinar:** no se programa la mejor, se programa el espacio (la forma de
  decidir y sus pesos) y la computadora busca dentro. Su límite: no encuentra lo que el
  bot no sabe hacer; para eso, mirar las trazas del mejor y que jueguen personas.
- **Cuándo es «la mejor»:** nunca con certeza. En la práctica: búsquedas desde puntos
  distintos llegan a lo mismo; seguir mejora menos que el ruido; agregarle algo nuevo
  al bot casi no mejora; ninguna persona le gana. Un agujero encontrado está probado;
  no encontrarlo no prueba que no haya (el techo medido es un mínimo).
- **IA:** por capas. (1) Esta forma de decidir y búsqueda de parámetros (evolutiva,
  p.ej. CMA-ES): barata y se entiende. (2) Para el techo, un **planificador** que usa
  el propio simulador para probar jugadas (con los mismos límites humanos y solo lo que
  se ve en pantalla), como segunda opinión: si le gana claramente al de parámetros, al
  espacio le falta algo (mirar qué hace y agregarlo). (3) Aprendizaje por refuerzo (una
  red que aprende jugando millones de partidas): solo si (1) y (2) se estancan; caro,
  delicado y una caja negra. Imitar tus partidas: descartado, hacen falta cientos.

### Bot 4: el que mira adelante (2026-12-02)
`-Bots 4`. En cada decisión prueba las 8 direcciones y quedarse quieto; para cada una
imagina los próximos `lag` + 0,6 s (primero sigue con lo último que ordenó, después esa
dirección), con los que lo persiguen acercándose, las filas derecho, el embestidor
siguiendo su línea y el círculo del saltador (solo los avisos que vio y a los que ya
reaccionó), y elige la de menor costo. Pesos (`SIM_ESTRATEGIA`, prefijo `l_`):
`l_horizon`, `l_safe` (hueco que quiere), `l_danger`, `l_hit` (tocar), `l_jump` (caer
en el círculo), `l_gem`, `l_atk` (enemigos a tiro de un ataque de cerca), `l_orbit_d`,
`l_orbit`, `l_tan` (girar alrededor de la masa), `l_keep` (inercia), `l_still`; más
`boss_w`, `gem_r`, `mass_r`. Tarjetas como el que arrastra. Los bots 1–3 no cambian.

Errores encontrados al hacerlo (para no repetirlos):
- El círculo dura 0,9 s en el aire y el horizonte era de 0,6 s: en la primera decisión
  no veía la caída y seguía hacia el centro (el saltador apunta adonde vas). Ahora el
  círculo cuenta siempre, suponiendo que sigue en esa dirección hasta la caída.
- Durante su retraso suponía que seguiría con las teclas actuales, no con lo que acaba
  de ordenar (decide cada 175 ms y el retraso es de 200): abandonaba la salida buena.
- `jump=350` se calibró con bots sin `lag`: ya incluye la reacción simple. Con `lag=200`
  corresponde `jump=150` (la demora total queda igual, ~440 ms con la decisión).

Resultados, con los pesos por defecto, sin ajustar (100 partidas por ataque, bolsa):

| | Bot 1 (jugador) | Bot 3 (arrastra) | Bot 4 (mira adelante) |
|---|---|---|---|
| Decide cada 44 ms, sin retraso | — | 12:15 | 6:29 (con `l_safe=30`, 10:28) |
| Decide cada 175 ms, sin retraso | 4:15 | — | 6:00 |
| Reacción humana (`lag=200,jump=150`) | 0:24 | 2:18 | **5:40** (con `l_safe=30`, 6:16) |

- Con reacción humana es el único que juega: el embestidor casi no lo toca (0,3 golpes
  por minuto) y el saltador es lo que más daña (~3 por minuto, como el bot 1 con la
  misma demora; coherente con tu 77 % fuera del círculo).
- Sin ajustar está por debajo del bot 3 con reflejos sobrehumanos. Con aura de inicio
  se queda en ~5 min en todas las pruebas: por defecto no busca tener enemigos a tiro
  (`l_atk=0`). Eso se lo debe dar la búsqueda, no un ajuste a mano.

Siguiente: el paso 2 (calibrarlo contigo, buscando sus pesos para que se parezca a tus
trazas, a ~200 ms) necesita primero la búsqueda automática de pesos, que también es la
base del techo humano (paso 4).

### Ver a un bot jugar (2026-12-02)
`herramientas\ver_bot.ps1` abre swarm de verdad (en pantalla) jugado por un bot:
`-Bot` (1–4, por defecto 4), `-Humano` (por defecto `lag=200,jump=150`), `-Estrategia`,
`-Reaccion`, `-Ataque`, `-Velocidad` (pasos de juego por cuadro), `-Jefe`, `-Desde`,
`-Build`. Es una copia aparte con otro nombre interno (`swarmbot`, en `swarm_sim.c`,
`SIM_VER`): no toca tu partida guardada ni tu récord. Elige el ataque y las tarjetas
solo (las deja ver un momento), no se pausa sin el teclado, y empieza otra partida 5 s
después del resultado. Visto así, el bot 4 sin ajustar deja muchas gemas sin recoger.

### Búsqueda automática de la estrategia: paso 4 (2026-12-02)
`python herramientas\buscar_estrategia.py --salida <carpeta> [--humano …] [--desde …]
[--fijos …] [--gens 40] [--pop 14] [--partidas 20] [--semilla n]`. CMA-ES (escrito con
numpy, sin otras dependencias) sobre 15 pesos del bot 4 (`l_*`, `boss_w`, `gem_r`,
`mass_r`), en un espacio normalizado a [0, 1] (algunos en escala logarítmica). Objetivo:
el **promedio** de duración (menos ruido que la mediana), 20 partidas por ataque inicial
(80 por estrategia). Todas las estrategias de una generación juegan las mismas partidas
(misma semilla) y la semilla cambia en cada generación. Al final evalúa la estimación,
la mejor vista y los pesos por defecto con 768 partidas nuevas. Escribe
`busqueda.csv` (cada generación) y `mejor.txt`. Las tarjetas no se buscan todavía (las
del que arrastra, `cards=2`).

**Primera búsqueda** (desde los pesos por defecto, reacción `lag=200,jump=150`, 40
generaciones, 39 min): de **5:51 a 12:43 de promedio** (mediana 12:57, 800 partidas
nuevas); casi lo mismo que el bot 3 con reflejos sobrehumanos (12:15). Otra vez el
cierre a los ~12–13 min, ahora con reacción humana: refuerza que lo pone el reloj del
juego. La mejor vista:
`l_horizon=0.3,l_safe=20.04,l_danger=2.943,l_hit=38.87,l_jump=3000,l_gem=5.151,l_atk=3.68,l_orbit_d=87.27,l_orbit=0,l_tan=4,l_keep=0.1627,l_still=-1,boss_w=8,gem_r=79.87,mass_r=131.6`
(gira mucho alrededor de la masa sin haber partido de ahí, casi nunca se queda quieto,
mucho peso al círculo y a apartarse del jefe, algo de enemigos a tiro). Quedó pegada al
límite en horizonte, salto, giro, jefe y quedarse quieto, y al final no se asentaba (el
paso crecía): se ampliaron esos límites (horizonte desde 0,1; margen desde 0; peligro
hasta 40; salto hasta 30 000; giro hasta 12; quieto desde −4; jefe hasta 30).

**Tres búsquedas más, con los límites ampliados** (2026-12-02; 40 generaciones cada
una, ~13 min; evaluadas con 768 partidas nuevas, las mismas para todas):

| Búsqueda | Desde | Desde dura | Estimación final | Mejor vista |
|---|---|---|---|---|
| a2 | la mejor de la primera | 12:43 | **13:18** (± 5 s), mediana 13:38 | 13:21 |
| b | arrastrar al grupo (`l_tan=2.5,l_orbit=1.5,l_atk=0`) | 6:24 | **13:12** (± 5 s), mediana 13:43 | 13:11 |
| c | pelear de cerca (`l_atk=6,l_tan=0,l_orbit=0,l_safe=15`) | 8:52 | **13:35** (± 6 s), mediana 14:08 | 13:25 |

(Los pesos por defecto: 5:52 con las mismas partidas.)

- **Llegan al mismo techo desde tres puntos muy distintos:** ~13:10–13:35 de promedio.
  c queda ~20 s arriba (unas 3 veces el error), poco. Con este bot y la reacción
  humana (`lag=200,jump=150`), **el techo humano está en ~13:20 de promedio y ~13:45
  de mediana**; el cierre de las ~12–13 min lo pone el juego, no la estrategia.
- **No convergen en los pesos:** hay varias familias que duran lo mismo. Pelear
  (`l_atk` 6–10 en b y c) o no (casi 0 en a2); masa cerca (`mass_r` 145) o lejos (260);
  gemas cerca (`gem_r` 68) o lejos (200). Lo que comparten las tres, y parece ser lo que
  importa: horizonte ~0,4 s; peligro bajo (`l_danger` 0,5–0,8); el círculo del saltador
  enorme (`l_jump` 2 000–30 000: nunca caer dentro); apartarse del jefe (`boss_w`
  6–19); girar alrededor de la masa (`l_tan` 4–6).
- Tus partidas completas (13:44, 10:49 y 10:11) quedan cerca de ese techo: la mejor
  lo pasa. Ojo: el bot no elige tarjetas (usa las tuyas, `cards=2`), y tú sí.
- La mejor (c, estimación):
  `l_horizon=0.3942,l_safe=58.23,l_danger=0.6585,l_hit=42.17,l_jump=2369,l_gem=6.199,l_atk=9.64,l_orbit_d=40.87,l_orbit=2.996,l_tan=6.294,l_keep=0,l_still=0.8434,boss_w=18.7,gem_r=201.5,mass_r=244.1`
- a2 (estimación, la que no pelea):
  `l_horizon=0.4117,l_safe=27.2,l_danger=0.7586,l_hit=28.06,l_jump=1.358e+04,l_gem=8.478,l_atk=0.02142,l_orbit_d=102.5,l_orbit=1.532,l_tan=4.846,l_keep=0.3404,l_still=-3.102,boss_w=8.82,gem_r=68.45,mass_r=145.1`
- b (estimación):
  `l_horizon=0.4179,l_safe=39.46,l_danger=0.4812,l_hit=90.63,l_jump=3e+04,l_gem=4.264,l_atk=5.805,l_orbit_d=79.95,l_orbit=0.3899,l_tan=3.867,l_keep=0.2063,l_still=-0.6775,boss_w=6.196,gem_r=115.2,mass_r=260`

**El techo según la reacción** (2026-12-02/03; cada una buscada desde la mejor, c, con
esos límites; 768 partidas nuevas):

| Reacción | Límites | Promedio | Mediana |
|---|---|---|---|
| reflejos perfectos | `period=22,lag=0,jump=0` | **17:33** | 17:49 |
| 150 ms | `lag=150,jump=150` | 13:37 | 14:18 |
| 200 ms (la base) | `lag=200,jump=150` | 13:35 | 14:08 |
| 250 ms | `lag=250,jump=150` | 9:22 | 10:39 |

- **Bajo los 200 ms casi no se gana nada;** sobre ellos se pierde mucho (−4 min con
  50 ms más). Tu reacción está justo en ese borde, y por eso el típico (240 ms y algo
  de error) cae a la mitad que tú.
- **El juego sí permite durar más** (17:33), pero solo decidiendo en cada cuadro sin
  retraso: el cierre de las ~13 min es para reacción humana. Lo que mata a ~13 min
  no es una pared fija del juego sino la presión que crece más rápido de lo que una
  persona puede reaccionar.
- La de reflejos perfectos se cortó (había que apagar la laptop) en la generación 21
  de 30 y se retomó desde su estimación con el mismo paso (`--sigma 0.124`, 10
  generaciones más): pasó de 16:40 a 17:33. Su estrategia: horizonte corto (0,32 s:
  con reflejos no necesita prever), margen enorme (`l_safe` ~85), mucho giro
  (`l_tan` ~10) y poco peso al jefe (`boss_w` ~3–4).
  `l_horizon=0.3178,l_safe=84.98,l_danger=1.159,l_hit=9.8,l_jump=8387,l_gem=5.168,l_atk=6.537,l_orbit_d=46.3,l_orbit=1.633,l_tan=9.462,l_keep=3,l_still=-0.224,boss_w=3.796,gem_r=161.7,mass_r=186.1`

**Velocidad de las simulaciones** (para no volver a perder tiempo):
- La laptop (Ryzen AI 7 350, 8 núcleos y 16 hilos) da ~4 veces lo de un solo proceso
  con 14 a la vez: al trabajar todos los núcleos baja la frecuencia y cada núcleo se
  reparte entre dos hilos. Es el techo; la GPU y la NPU no sirven aquí (habría que
  reescribir el juego para la GPU; la NPU solo ejecuta redes neuronales).
- **El freno real era otro:** el juego llamaba a `widget_reduce_motion()` en cada golpe
  y esa función le preguntaba a Windows cada vez (`SystemParametersInfoW`, que pasa por
  un candado del sistema compartido por todos los procesos). Con 14 simulaciones se
  hacían fila y la CPU quedaba al ~20 %. Ahora la base guarda el valor y lo relee con
  `WM_SETTINGCHANGE`: CPU al ~90 % y cada generación ~2,7 veces más rápida, con
  resultados idénticos. También ahorra esa consulta en el widget real.
- Modo servidor del simulador (`SIM_SERVIDOR`): cada simulador queda vivo y evalúa lo
  que le piden («semilla partidas estrategia» → «OK mean=… med=…»), con el estado del
  juego restaurado antes de cada pedido (la lista de la partida guardada) y el azar
  reiniciado con `rnd_seed` (nuevo en la base). Da lo mismo que una ejecución normal;
  ayudó poco (el freno era el de arriba), pero evita miles de procesos.
- Cada evaluación va en 4 pedazos (semillas `semilla*10+k`), para que una generación no
  espere a la estrategia más lenta.
- Probado y descartado: pedirle a Windows que no ponga los procesos de fondo en modo de
  eficiencia (no cambió nada).

### Paso 2: el bot «tú» (en curso, 2026-12-02)
`buscar_estrategia.py --objetivo parecido` busca los pesos del bot 4 que más se
parecen a tus trazas (`%APPDATA%\fidgets\swarm_trazas.txt`, 4 partidas: 2 desde cero y
2 desde el min 4; las búsquedas usaron además una quinta desde cero, de 10:11), con los mismos límites humanos que el techo (`lag=200,jump=150`).
- **Cómo se mide el parecido:** las cuentas de `comparar_traza.py` (ahora se puede
  importar) sobre las trazas que graba el simulador en modo servidor (la ruta va al
  final del pedido). Cada medida tiene una tolerancia («cuánto de diferencia es una
  unidad») y la nota es el promedio de (diferencia/tolerancia)²; 0 = igual a ti. La
  lista, con sus tolerancias, es `SIMIL` en el script: duración, build completa y lo
  que duras tras ella; distancia al grupo (p25, mediana, p75); hueco al más cercano
  (p10, p25, mediana); enemigos a <30 y <60 px; tiempo moviéndote; cambios de teclas
  (pesa la mitad: el bot decide cada 175 ms); inversiones y sentido del giro; fuera de
  la línea y del círculo; golpes por minuto y la parte del embestidor y del saltador.
- Quedan fuera las reacciones al jefe (223 ms a la línea, 202 ms al círculo): las fijan
  los límites humanos, no la estrategia.
- Tus medidas: duración 12:16 (mediana de 2), build 9:48, tras la build 2:28; grupo a
  46/64/82 px; hueco 11/21/35 px; 0,8 enemigos a <30 px y 3,7 a <60; te mueves el 98 %;
  104 cambios de teclas/min; inviertes el giro 16/min, 48 % antihorario; fuera de la
  línea el 63 %, del círculo el 91 %; 3,1 golpes/min (embestidor 4 %, saltador 3 %).
- Prueba corta: los pesos por defecto dan diferencia ~5 (duran 4–5 tolerancias menos que
  tú, más enemigos a <60 px, el saltador pega 5 tolerancias más); una estrategia al
  azar de la primera generación ya dio 2,6.
- Con 4 partidas tuyas el parecido tiene su propio ruido (sobre todo la duración); más
  partidas tuyas con traza lo afinarían.
- **Resultado** (50 generaciones cada una, ~10 min; evaluadas con 192 partidas nuevas;
  tus medidas con las 5 partidas: duración mediana 10:49 de 3 completas):

  | Búsqueda | Desde | Diferencia final |
  |---|---|---|
  | d | los pesos por defecto (5,2) | **0,66** |
  | e | la mejor de duración (a1) | 1,05 |

  e no llegó: desde la estrategia del techo le cuesta salir (su paso crecía al final).
  **El «tú» es d** (estimación):
  `l_horizon=0.6465,l_safe=46.27,l_danger=0.4584,l_hit=3.167,l_jump=7462,l_gem=9.896,l_atk=6.991,l_orbit_d=153.1,l_orbit=2.752,l_tan=0.7104,l_keep=0.0064,l_still=2.257,boss_w=27.74,gem_r=222.5,mass_r=202.1`
  - Se parece en casi todo (a menos de una tolerancia): duración, build, distancia al
    grupo, enemigos cerca, golpes por minuto, línea y círculo. Lo que más se aparta:
    invierte el giro algo más (+1,6), el saltador le pega algo más (+1,8) y el
    embestidor algo menos (−1,1); deja un hueco al más cercano algo menor (−1,2).
  - **En qué se diferencia del techo** (y comparten d y e): mira más lejos (horizonte
    0,6–0,7 s contra ~0,4), le pesa poco cada golpe (`l_hit` ~3 contra 28–90), se
    aparta mucho más del jefe (`boss_w` 20–30) y va mucho más por las gemas (`l_gem`
    10–13 con `gem_r` ~220). Es decir: juegas más por las gemas y menos por no
    recibir golpes, y eso cuesta ~2–3 min (el «tú» dura 9:47 de promedio y 11:02 de
    mediana; el techo 13:20 y ~13:45).
  - Tus medidas de reacción en las trazas (~220 ms a la línea, ~190 ms al círculo)
    salen bajas porque cambias de teclas muy seguido (algunos cambios caen justo tras
    el aviso por azar); al bot le pasa igual, así que comparar es justo, pero no son
    tu reacción real.

### Paso 3: el típico sintético y los niveles (2026-12-02)
No hay otras personas que jueguen con traza, así que el típico sale del «tú» con
límites humanos de una persona promedio: **la misma estrategia, peores límites**.
`herramientas\niveles.py --estrategia … [--niveles …]` juega una estrategia con cada
nivel (768 partidas por nivel, las mismas en todos) y mide lo mismo que en tus trazas.
- La reacción tiene base: Woods et al. 2015 (1 469 adultos de 18 a 65 años) da 231 ms
  de media en reacción simple (~190 ms la cifra clásica de universitarios; +0,55 ms
  por año de edad), y decidir entre opciones cuesta 100–300 ms más. Los avisos sin
  ver, los errores, la imprecisión y las distracciones son criterio propio.
- Una debilidad: nadie comprueba el típico con partidas reales; es una estimación.

| Nivel | Límites | Promedio | Mediana | Build completa |
|---|---|---|---|---|
| tú | `lag=200,jump=150` | 9:47 | 11:02 | sí (10:00) |
| típico | `lag=240,charge=50,jump=200,period=200,miss=10,err=5,jitter=10,lapse=1` | 6:25 | 6:08 | menos de la mitad (las que llegan, a los 9:53) |
| flojo | `lag=280,charge=100,jump=250,period=225,miss=20,err=10,jitter=15,lapse=2,sat=1` | 4:29 | 4:26 | ninguna |

(Techo, con su propia estrategia y los límites del «tú»: 13:20 y ~13:45.)

- El «tú» con sus límites repite tus partidas: mediana 11:02 contra tus 10:49.
- **La pendiente es fuerte:** con 40 ms más de reacción y algunos errores, el típico
  dura la mitad que tú y casi nunca completa la build; el flojo, menos de 5 min.
  El juego hoy está hecho para alguien como tú. Es lo que hay que mirar en el paso 6
  (cierre de las ~12 min, vida del saltador, pasivas): si un jugador típico debería
  llegar a la build o no.
- La «reacción» medida en las trazas apenas cambia entre niveles (línea 333 → 355 →
  400 ms, círculo ~200 ms en los tres): confirma que esa medida no sirve para estimar
  la reacción real (los cambios de teclas son demasiado seguidos).

### Paso 5: las pruebas con los bots calibrados (2026-12-03)
`herramientas\pruebas_bots.py`: cada prueba con techo (estrategia c, 200 ms), «tú»,
típico (el «tú» con límites de típico) y, en las de jefes, el techo con reflejos
perfectos; 448 partidas por prueba y bot (224 el perfecto), las mismas semillas en
todas. Perillas nuevas del simulador: `SIM_SALTADOR_VIDA`, `SIM_PASIVAS` (las 4 pasivas
que prefiere el bot, en orden) y `SIM_LISTA`. Medianas (promedio entre paréntesis
cuando importa):

| Prueba | Techo | «Tú» | Típico | Perfecto |
|---|---|---|---|---|
| normal (bolsa de jefes) | 14:09 | 10:45 | **5:56** | 17:49 |
| solo embestidores | 16:55 | 12:07 | 7:42 | 18:51 |
| solo saltadores, vida ×0,85 (hoy) | 12:23 (11:22) | 8:46 (8:28) | 5:05 (5:34) | 16:37 |
| solo saltadores, vida ×0,70 | 12:46 (11:46) | 9:42 (8:56) | 5:14 (5:50) | 16:48 |
| sin velocidad (`-speed`) | 11:16 | 11:12 | 10:23 | — |
| build completa desde el min 8, con velocidad | 14:15 | 12:06 | 10:54 | — |
| ídem con alcance en vez de velocidad | 11:42 | 11:45 | 11:22 | — |
| pasivas: imán en lugar de velocidad (imán primero) | 10:20 | 7:18 | 6:18 | — |
| imán en lugar de vida | 7:10 | 6:06 | 4:48 | — |
| imán en lugar de cadencia | 12:24 | 9:05 | 5:33 | — |
| imán en lugar de daño | 13:48 | 10:08 | 5:52 | — |
| alcance en lugar de daño | 13:36 | 10:56 | 5:42 | — |

(Las pasivas del bot, en orden de preferencia: velocidad, vida, cadencia, daño; el
cambio deja la nueva en el lugar de la que sale. Tres ataques primero, igual en todas.)

**Jefes**
- **El saltador es mucho más difícil que el embestidor**, para todos: solo saltadores
  cuesta ~4:30 al techo, ~3:20 al «tú» y ~2:40 al típico frente a solo embestidores.
  Antes (bot 1, al azar) costaban lo mismo: con bots que esquivan bien, el embestidor
  casi no pega (el «tú» 0,01 golpes/min) y el saltador sí (0,9/min; el típico 2,2/min,
  y es el golpe final en el 39 % de sus muertes).
- **Vida ×0,70 ayuda poco:** +23 s al techo, +56 s al «tú», +9 s al típico (mueren el
  59 % de los saltadores en vez del 53 % con el «tú»; 88 s en vez de 97). No cierra la
  diferencia con el embestidor; lo que cuesta es esquivarlo, no matarlo.
- Con reflejos perfectos el saltador casi no pega (0,02–0,04/min): **se puede esquivar
  siempre**. El embestidor sí le pega al perfecto (0,4–0,5/min, golpe final en el
  20–40 % de sus muertes), pero el «tú» lo esquiva casi siempre a 200 ms: es su
  estrategia (poco peso al jefe, `boss_w` ~4), no un golpe inevitable.
- **Sin agujeros:** ninguna partida del perfecto llegó al corte de los 30 min (p75
  18:39 en la partida normal, 19:51 con solo embestidores).

**Pasivas** (con la misma cantidad de tarjetas)
- **Vida es la más valiosa** para los tres: sin ella, el que peor queda de todas las
  pruebas (techo 7:10, «tú» 6:06).
- Imán, daño y alcance valen parecido (cambiar daño por imán o alcance: −35 s a +10 s).
  **El imán no es una trampa**; es una de las tres pasivas flojas.
- Cadencia vale bastante más que daño (imán por cadencia: −1:45 al techo, −1:40 al
  «tú»).
- **El orden importa mucho, sobre todo para el típico.** Sin velocidad (con vida
  primero) el típico pasa de 5:56 a **10:23** y completa la build el 65 % de las veces
  (con velocidad primero, el 5 %); el «tú» casi igual (11:12) y el techo pierde (11:16).
  Con el imán primero (imán por velocidad), el típico queda en 6:18.
- **La velocidad premia la habilidad:** con la build completa desde el min 8, velocidad
  en vez de alcance da +2:33 al techo, +21 s al «tú» y −28 s al típico. Para quien
  reacciona lento, moverse más rápido no ayuda (llega antes a donde no debía).

**Dificultad y cierre**
- El típico dura **5:56 de mediana**, cerca del objetivo de ~4–5 min (ver «Con qué
  jugador se calibra»); el «tú» 10:45 y el techo 14:09.
- Con la build completa (desde el min 8) los tres caen entre los ~11 y ~14 min: el
  cierre sigue ahí con cualquier jugador; el techo dura ~5 min tras completarla, el
  «tú» ~3 y el típico ~2:20.

### Paso 5 repetido: el juego de hoy (2026-12-04)
Las mismas pruebas con el juego de hoy (tarjetas v9, curva de T5, reponer 8 s, opción A
de 6b) y los bots de T7 (techo de «pelear», «tú» nuevo, típico = el «tú» nuevo con sus
límites, perfecto como antes). 448 partidas por prueba y bot (224 el perfecto). Salen
las pruebas del imán (ya no está) y del saltador a 0,70; entran los dos planes de los
criterios. Medianas:

| Prueba | Techo | «Tú» | Típico | Perfecto |
|---|---|---|---|---|
| normal (bolsa de jefes; tarjetas del bot) | 11:58 | 6:59 | 6:28 | 13:57 |
| solo embestidores | 12:38 | 7:22 | 6:53 | 13:40 |
| solo saltadores (vida 0,5) | 11:31 | 6:32 | 5:56 | 13:44 |
| sin velocidad (`-speed`) | 9:56 | 9:00 | 8:31 | — |
| build completa desde el min 8, con velocidad | 12:33 | 9:36 | 9:08 | — |
| ídem con alcance en vez de velocidad | 9:56 | 9:11 | 9:06 | — |
| plan vida, velocidad, cadencia, armadura | **13:15** | 7:22 | 6:42 | — |
| plan vida, daño, cadencia, armadura | 10:08 | **9:03** | **8:22** | — |

**Jefes**
- **La diferencia entre jefes casi se cerró:** solo saltadores cuesta ~1:07 al techo,
  ~50 s al «tú» y ~57 s al típico frente a solo embestidores (antes ~4:30, ~3:20 y
  ~2:40).
- En la partida normal se mata a casi todos: el «tú» al 87 % de los embestidores (en
  29 s) y al 79 % de los saltadores (20 s); el típico 86 % y 72 %; el techo 86 % y 80 %.
  El saltador sigue pegando más (el «tú» 1,8 golpes/min con él en juego contra 0,01 del
  embestidor), pero es el golpe final solo en el 7 % de las muertes del «tú» (14 % del
  típico): ya no es «el que cierra».
- El perfecto sigue sin recibir golpes del saltador (0,01/min) y ninguna partida llega
  al corte de 30 min.

**Duración y cierre**
- Con las tarjetas que elige el bot, el «tú» dura 6:59 y el típico 6:28; con el plan
  que mejor le va a cada uno, el «tú» 9:03 y el típico 8:22 (tú, 7:38 de mediana en tus
  2 partidas con la opción A). El techo, 13:15 con su plan; el perfecto 13:57 (antes
  17:49: el daño del final cierra también al que nunca recibe un golpe del saltador).
- Con la build completa desde el min 8 todos caen entre los ~9 y ~12:30 min: el cierre
  sigue ahí; el techo dura ~3 min tras completarla, el «tú» ~1 y el típico ~40 s.

**Pasivas: situacional, como se decidió**
- Velocidad o daño cambian el resultado al revés según quién juega: el techo pierde
  3:07 sin velocidad (plan con daño, 10:08) y el «tú» y el típico ganan 1:40 (9:03 y
  8:22). Con la build completa desde el min 8, velocidad en vez de alcance da +2:37 al
  techo y +25 s al «tú»; al típico, ~0.
- Quien esquiva bien necesita velocidad; quien no, daño. Ninguna pasiva es una trampa
  para todos ni imprescindible para todos.

### Estudio de las tarjetas (2026-12-03)
`herramientas\estudio_tarjetas.py`, con techo, «tú» y típico, 336 partidas por prueba y
bot. Perillas nuevas del simulador: `cards=3` (elige al azar, sin plan), `SIM_TODAS`
(elige entre todas las mejoras posibles, no entre las 3 que salen) y `SIM_ATAQUES` (los
tres ataques que junta). Hoy las tarjetas son 3 al azar entre todo lo que se puede
tomar, sin preferencia ni volver a tirar. Medianas:

**¿Importa elegir?** Muchísimo, y más cuanto mejor juegas:

| | Techo | «Tú» | Típico |
|---|---|---|---|
| tus tarjetas (3 ataques, velocidad, vida, cadencia, daño) | 14:01 | 10:43 | 5:54 |
| vida primero | 13:58 | 11:07 | 6:54 |
| al azar | **6:22** | **6:17** | **4:40** |

**¿Pesa la suerte de las 3 que salen?** Poco en la mediana: eligiendo entre todas, tus
tarjetas ganan +14 s / +5 s / −19 s. Sí recorta la mala suerte (el «tú»: p25 de 7:08 a
9:27) y ayuda al típico con vida primero (6:54 → 8:21).

**Cada pasiva tomada primero** (luego las de siempre):

| Primero | Techo | «Tú» | Típico |
|---|---|---|---|
| velocidad | 14:01 | 10:43 | 5:54 |
| vida | 13:58 | 11:07 | 6:54 |
| cadencia | 13:51 | 11:26 | 6:10 (build 23 %) |
| daño | 13:48 | 10:21 | 5:34 |
| alcance | 13:29 | 10:58 | 5:52 |
| **imán** | **10:53** | **6:34** | **5:05** |

**Pasivas con la build completa** (desde el min 8; disparo, aura, onda): las 15
combinaciones de 4 de 6. Lo que más pesa:
- **Sin vida:** −3 a −4 min al techo (~10–11:18), −1 a −2:40 al «tú».
- **Sin velocidad:** −2:40 al techo; al «tú» casi nada; **el típico dura más sin ella**
  (vida+cadencia+daño+alcance 11:22, su mejor combinación, contra 10:48).
- Sin cadencia: ~−1 min. La cuarta: daño ≈ alcance > imán (el imán ~−1 min al «tú» y al
  típico).
- De la mejor a la peor combinación: 4:30 al techo, 2:40 al «tú», 2:20 al típico.
- Orden de valor tarde: **vida > velocidad (solo para el que esquiva bien) > cadencia >
  daño ≈ alcance > imán**.

**Ataques:**

| | Techo | «Tú» | Típico |
|---|---|---|---|
| empezar con disparo | 14:28 | 11:23 | 7:26 |
| empezar con aura | 14:11 | 10:46 | 5:39 |
| empezar con onda | 14:25 | 11:00 | 5:54 |
| **empezar con órbita** | 13:09 | **7:45** | 5:06 |
| juntar disparo+aura+onda | 14:41 | 11:10 | 6:18 |
| juntar disparo+órbita+onda | 12:51 | 11:15 | 6:55 |
| juntar disparo+aura+órbita | 12:24 | 8:36 | 5:10 |
| juntar aura+órbita+onda | 12:49 | **6:54** | 4:37 |
| con la build completa desde el min 8 (los 4 tríos) | 13:11–14:31 | 11:26–12:03 | 10:20–10:48 |

- **La regla de los 4 inicios parejos (±20 %) no se cumple:** con el «tú», órbita queda
  −32 % frente a disparo; con el típico, órbita −31 % y aura −24 %.
- Hacen falta disparo **y** onda: el trío sin uno de los dos es el que se cae.
- Tarde, los ataques casi no importan (los 4 tríos a ~40 s con el «tú»): el problema de
  la órbita es el comienzo.

**Lo que corrige de antes:** el imán *sí* es una trampa, pero **tomado pronto** (−4 min
al «tú»); como cuarta pasiva solo es floja. Falta entender por qué pronto cuesta tanto
(¿ocupa el lugar de vida y velocidad cuando más falta hacen, o cambia cómo se mueve el
bot al ir por gemas lejanas?).

### Rehacer las tarjetas (decidido el 2026-12-03)
Tras el estudio de arriba: **dirección «situacional, sin trampas»**. Ninguna tarjeta es
mala en todo; cada una vale según el momento, lo que ya tienes y cómo juegas. Se
mantiene algo de jerarquía (que elegir importe), pero sin trampas ni imprescindibles y
con más de una build buena. Descartadas: «jerarquía clara» (lo de hoy: una build
correcta y trampas para quien no sabe) y «todo vale parecido» (elegir pierde peso).

**Fijo:** se elige entre **3 tarjetas** al subir de nivel. Todo lo demás se puede
revisar: cuántas mejoras hay y cuáles, si se puede tener todo (hoy no: cupos de 3
ataques y 4 pasivas), cómo sube cada una por nivel, y la experiencia.

**¿Convergen los estilos?** En el movimiento, no: tres búsquedas del techo llegaron a lo
mismo (~13:20) con pesos distintos (pelear o no, masa cerca o lejos), y tú juegas otro
estilo que también funciona. Comparten mirar ~0,4 s adelante, no caer en el círculo,
apartarse del jefe y girar alrededor de la masa. En las tarjetas no se sabe: todas las
búsquedas usaron tus tarjetas fijas, y el estudio sugiere una sola build dominante
(disparo, aura, onda; velocidad, vida, cadencia, daño).

**Opinión acordada** (los 6 puntos):
1. **Cada tarjeta resuelve un problema distinto**, como ya hacen los ataques (el disparo
   mata de lejos, el aura limpia lo pegado, la onda saca del cerco). Las pasivas no lo
   cumplen: vida resuelve todo (máximo y regeneración: siempre la mejor); el imán no
   resuelve ningún peligro (las gemas no vencen: solo ahorra caminar; por eso es
   trampa); daño, cadencia y alcance son multiplicadores intercambiables. Para que sean
   situacionales, que dependan de lo que tienes (p.ej. alcance fuerte con aura y onda;
   cadencia con el disparo).
2. **Cantidad: cerca de las 10 de hoy.** Con 3 al azar, cada mejora de más baja la
   probabilidad de ver la que necesitas (hoy la suerte pesa poco porque el mazo es
   chico), y en 240 px cada tarjeta necesita un nombre de ≤ 10 caracteres y un ícono de
   24 px legibles con opacidad baja. Cambiar *cuáles* antes que *cuántas* (rehacer o
   quitar el imán, partir la vida).
3. **No se puede tener todo:** los cupos hacen que elegir importe y que cada partida sea
   distinta (cada partida deja algo fuera). Se mantienen.
4. **Progresión por nivel:** primero medir cuánto vale cada subida de cada tarjeta. Con
   eso, decidir si las primeras subidas pesan más («las recompensas van al principio») y
   qué cambia en el nivel 5.
5. **La experiencia va atada:** hoy 34 subidas llegan al techo a los ~9 min, cuando la
   dificultad alcanza a la build. Si cambian las tarjetas o los niveles, se recalibra la
   curva de experiencia para que el cruce siga ahí (y el imán, si queda como tarjeta de
   economía, entra en esa cuenta).
6. **Criterios para saber que quedó** (los mide el simulador con el «tú» y el típico):
   - sin trampas: ninguna tarjeta tomada primero cuesta más de ~15 % frente a la mejor;
   - sin imprescindibles: ninguna build completa pierde más de ~25 % por no tener una;
   - los 4 inicios dentro de ±20 % (ya decidido);
   - elegir sigue importando: al azar, más de ~30 % peor que con un plan;
   - varias builds buenas: una búsqueda automática de la build (sus preferencias como
     parámetros, como se buscó el movimiento), desde puntos distintos, llega a builds
     distintas que duran parecido. Si convergen a una, todavía hay una dominante.

**Plan de las tarjetas** (es el paso 6c del plan general):

| # | Paso | Estado |
|---|---|---|
| T1 | Ficha por tarjeta: qué problema resuelve, para qué estilo, con qué se combina, cómo sube por nivel (la propongo; decides tú) | hecho (ver «Decidido» abajo) |
| T2 | Medir cuánto vale cada nivel de cada tarjeta actual (punto de partida) | hecho (ver «T2» abajo) |
| T3 | Tarjetas ajustables desde el simulador sin recompilar (sus números como perillas) | hecho (ver «T3» abajo) |
| T4 | Ajustar hasta pasar los criterios del punto 6, con la búsqueda de builds (preferencias de tarjetas como parámetros de `buscar_estrategia.py`) | hecho: v9 (ver «T4» abajo), más reponer con 8 s y la curva nueva |
| T5 | Recalibrar la curva de experiencia (techo a los ~9 min) | hecho: vida ×2,0, tope 60 (ver «T5» abajo) |
| T6 | Llevarlo al juego y que lo juegues (lo que ningún bot reemplaza: si se siente bien) | hecho: en el juego y jugado (3 partidas que cuentan: 8:04, 6:37, 9:10; «en general bien») |
| T7 | Rehacer los bots con las tarjetas nuevas: volver a buscar el techo y el «tú» (sus pesos se ajustaron con las tarjetas de hoy; el «tú» con tus trazas nuevas) y repetir las pruebas del paso 5 | hecho: techo (13:20), «tú» (7:15, con tus 3 partidas) y el paso 5 repetido (ver «Paso 5 repetido») |

#### T1: fichas de las tarjetas (propuesta del 2026-12-03, falta que decidas)
Los números son de partida: los fija T4 con el simulador. Lo que se decide aquí es qué
hace cada tarjeta, contra qué y para quién.

**Los problemas que pone la partida** (cada tarjeta debería resolver alguno):
- **Relleno:** muchos básicos que llegan de todos lados.
- **Rápido:** 75 px/s, poca vida; no se le escapa sin velocidad.
- **Lento:** mucha vida, tapa el camino.
- **Jefes:** el embestidor (esquivar y daño a uno) y el saltador (salir del círculo).
- **Cerco y formaciones:** anillo, estampida, muro; se resuelven moviéndote o abriendo
  paso.
- **Desgaste:** roces que suman, sobre todo al arrastrar al grupo.
- **Tarde:** la vida de los enemigos crece sin tope; pide daño.

**Tres estilos** (los que la búsqueda de builds debería encontrar, cada uno con su
build buena):
- **Corredor:** arrastra al grupo y gira alrededor (como juegas tú). Velocidad, disparo,
  onda u órbita.
- **Tanque:** se queda y deja que lleguen. Aura, órbita, vida, armadura, alcance.
- **Cazador:** va por lo duro (jefes, lentos) y mata rápido. Disparo, daño, cadencia.

**Ataques**

| Tarjeta | Resuelve | Estilo | Combina con | Flojo contra | Cambio propuesto |
|---|---|---|---|---|---|
| **Disparo** | lo lejano y lo duro de a uno (lento, jefe, el rápido que viene) | corredor, cazador | cadencia, daño | el cerco (mata de a uno) | ninguno de fondo; con la cadencia ligada a él, gana quien lo elige |
| **Aura** | lo que se te pega (relleno, rápidos) | tanque | alcance, vida, armadura | lo lejano, el jefe | frenar desde el nv 3 (no solo el 5): otra salida del cerco además de la onda |
| **Órbita** | el anillo intermedio: lo que entra a 30–40 px, sobre todo rápidos; protege mientras corres | corredor, tanque | alcance (radio), cadencia (giro) | lo duro | **inicio más fuerte** (hoy −32 %): nv 1 con 2 bolas; nv 5 con 4 |
| **Onda** | el cerco y las formaciones: abre paso | todos | alcance, cadencia | lo duro (poco daño) | que sea control y no daño (menos daño, más empuje), y que no sea la única salida (aura y velocidad también lo son) |

**Pasivas**

| Tarjeta | Resuelve | Estilo | Aplica a | Cambio propuesto |
|---|---|---|---|---|
| **Daño** | lo duro: jefe, lento, la vida tardía | cazador | todos los ataques | queda igual |
| **Cadencia** | lo mucho y blando (más golpes) | cazador, corredor | ~~disparo, onda, giro de la órbita~~ todo (ver «Decidido») | ~~ya no al aura~~ |
| **Alcance** | cubrir espacio | tanque | ~~aura, órbita, onda~~ todo (ver «Decidido») | ~~ya no al disparo~~; en el disparo, que se note |
| **Velocidad** | el rápido y escapar | corredor | tu movimiento | las primeras subidas pesan más (pasar al rápido es lo que cuenta) |
| **Vida** | golpes grandes (jefes) y aguantar tarde | todos, más el tanque | tú | **partirla**: solo máximo (+25, y cura eso al tomarla) y una regeneración chica; ya no resuelve todo |
| **Armadura** (nueva) | el desgaste: muchos roces chicos | tanque, corredor que arrastra | tú | −2 de daño por golpe por nivel (mínimo 1). Fuerte al principio y contra rápidos; pierde valor con la curva de daño. Ícono: escudo |
| **Imán** | nada (las gemas no vencen: solo ahorra caminar; por eso es trampa) | — | — | **quitarlo** (el radio base sube, p.ej. a 28 px) o rehacerlo como tarjeta de economía (ver abajo) |

**El imán: dos caminos.**
- **Quitarlo (lo que recomiendo):** quedan 10 tarjetas (4 ataques y 6 pasivas, como
  hoy) y la economía de experiencia la fija T5 para todos.
- **Rehacerlo como «Codicia» / «Greed»:** +X % de experiencia y algo de radio.
  Invertir pronto para armarte antes, inútil al llegar al techo: sería situacional por
  el momento. El riesgo es que se vuelva imprescindible al principio. Serían 11
  tarjetas.

**Reglas comunes:**
- **No sale lo que no te sirve:** una tarjeta que no hace nada con lo que tienes no se
  ofrece (alcance sin ataques de área). Una tarjeta sin efecto es una trampa.
- **Cupos:** 3 ataques y 4 pasivas, como hoy; con 6–7 pasivas siempre quedan 2–3 fuera.
- **Por nivel:** el nivel 5 de cada ataque cambia cómo se juega (ya es así). Si las
  primeras subidas de las pasivas pesan más (p.ej. daño +15, +12, +10, +8, +5) se
  decide con lo que mida T2.
- **Nombres:** «Armadura» / «Armor» y «Codicia» / «Greed» caben en 10 caracteres.

**Decidido (2026-12-03):**
1. **Imán: se quita.** Quedan 10 tarjetas: 4 ataques y 6 pasivas (daño, cadencia,
   alcance, velocidad, vida, armadura). El radio base para recoger gemas sube (~28 px;
   lo fija T5 con la experiencia).
2. **Vida y armadura:** sí, como arriba.
3. **Cadencia y alcance atados a ataques: no convence.** El jugador no tiene cómo
   enterarse: la tarjeta solo muestra nombre, ícono y nivel, y que la cadencia no
   afecte al aura no se ve en ningún lado (rompe «Claro»). Tampoco sirve «el alcance
   solo agranda lo redondo»: sigue siendo una excepción que hay que adivinar.
   **Decidido: las dos aplican a todos los ataques, como hoy**, con una
   regla de una línea cada una: cadencia = todo se repite más seguido; alcance = todo
   se ve más grande. En el disparo, el alcance agranda el proyectil de forma que se
   note (hoy +10 % por nivel, casi invisible; p.ej. +20 %: el doble al nv 5, y un
   proyectil más grande acierta más y roza a dos enemigos). Lo situacional sale de lo
   que se ve: un aura más grande cambia más que una bala más grande, y eso se nota
   jugando. Descartado rehacer el alcance: el problema era la regla escondida, no la
   tarjeta. **El nombre se decidió en T6 (se queda «Alcance» / «Area»)**: «alcance» hace pensar en llegar
   más lejos, no en agrandar, y ninguna alternativa convenció («Tamaño» se lee como el
   del jugador; tampoco «Área», «Más grande», «Expansión», «Amplitud», «Magnitud» ni
   «Radio»). Se elige en T6 viendo la tarjeta y el efecto en el juego (fotos en los
   dos idiomas). Mientras tanto se llama «área»; el ícono (cuatro flechas hacia
   afuera) no cambia. En el
   código sigue `IT_AREA` / `area` hasta T6.
4. **Ataques:** sí: órbita más fuerte al inicio, aura frena desde el nv 3, onda como
   control.
5. **«No sale lo que no te sirve»:** sí. Con el alcance aplicando a todo, hoy ninguna
   tarjeta cae en esto; queda como regla para las que vengan.

#### T2: cuánto vale cada nivel de las tarjetas de hoy (2026-12-03)
`herramientas\valor_niveles.py`. Empieza en un minuto con una build de referencia
**congelada** (`SIM_CONGELAR`: no toma más tarjetas) y cambia el nivel de una sola
tarjeta (0 = sin ella, con el cupo vacío); mide cuánto dura desde ese minuto. Órbita y
área entran en lugar de aura y daño. Mismas semillas en todas las casillas, 336
partidas por casilla, promedios. Con la build completa, congelada o libre da lo mismo
(4:25 y 4:25): la perilla no sesga.

- **Min 3** (~12 niveles: disparo 2, aura 1, onda 2, velocidad 2, vida 2, cadencia 1,
  daño 1): techo 2:20, «tú» 2:29, típico 1:57.
- **Min 8** (build completa: disparo, aura, onda, velocidad, vida, cadencia y daño al
  5): techo 6:47, «tú» 4:25, típico 3:06.

De nivel 0 a 5 (lo demás igual):

| | Min 3: techo | «tú» | típico | Min 8: techo | «tú» | típico |
|---|---|---|---|---|---|---|
| Disparo | 2:17 → 2:31 (nv 4) → **3:53** | 2:19 → 2:39 → **3:51** | 1:38 → 2:04 → **3:11** | 5:59 → 6:30 → 6:47 | 3:23 → 3:39 → **4:25** | 2:10 → 2:28 → **3:06** |
| Aura | 2:16 → 2:33 → **3:11** | 2:22 → 2:36 → 2:55 | 1:45 → 2:07 → 2:20 | 4:53 → 5:09 → **6:47** | 3:26 → 3:41 → **4:25** | 2:22 → 2:36 → **3:06** |
| Onda | **2:33** → 2:46 → 3:19 (nv 1: 2:18) | **2:59** → 2:44 → 3:17 (nv 1: 2:37) | **2:10** → 2:13 → 2:37 (nv 1: 1:59) | 5:42 → 6:33 → 6:47 | 3:32 → 4:07 → 4:25 | 2:03 → 2:43 → 3:06 |
| Órbita (por aura) | 2:16 → 2:41 → 3:14 | 2:22 → 2:40 → 3:00 | 1:45 → 2:04 → 2:15 | 4:53 → 5:08 → 5:05 | 3:26 → 3:50 → 3:56 | 2:22 → 2:44 → 2:51 |
| Velocidad | 1:52 → 3:20 → **4:58** | 1:57 → 3:05 → 3:34 | 1:38 → 2:12 → 2:20 | **3:08** → 4:51 → **6:47** | 3:01 → 3:53 → 4:25 | 2:32 → 2:49 → 3:06 |
| Vida | **1:49** → 2:51 → 3:12 | **1:49** → 3:02 → 3:21 | **1:22** → 2:22 → 2:37 | **2:31** → 5:46 → 6:47 | **2:00** → 3:50 → 4:25 | **1:25** → 2:43 → 3:06 |
| Cadencia | 2:16 → 2:36 → 3:08 | 2:27 → 2:42 → 3:00 | 1:56 → 2:09 → 2:21 | 5:48 → 6:29 → 6:47 | 3:19 → 3:53 → 4:25 | 2:03 → 2:39 → 3:06 |
| Daño | 2:20 → 2:29 → 2:35 | 2:29 → 2:31 → 2:40 | 1:55 → 2:02 → 2:06 | **6:45** → 6:53 → 6:47 | 3:43 → 4:08 → 4:25 | 2:21 → 2:55 → 3:06 |
| Área (por daño) | 2:20 → 2:27 → 2:35 | 2:29 → 2:33 → 2:30 | 1:55 → 1:59 → 2:01 | 6:45 → 6:36 → 6:25 | 3:43 → 4:01 → 4:03 | 2:21 → 2:52 → 3:00 |

(nv 0 → nv 4 → nv 5; la tabla completa, nivel por nivel, la escribe la herramienta.)

Lo que dice, para T4:
1. **Los ataques suben al revés:** los niveles 1–4 casi no cambian nada y todo el
   valor está en el 5 (disparo con el «tú» al min 3: 2:39 en el nv 4, 3:51 en el 5;
   aura con el techo al min 8: 5:09 → 6:47, por el frenado). Va contra «las
   recompensas van al principio»: hay que repartir el salto entre los niveles.
2. **Vida gana en todo momento y con todos**, casi en línea recta (~+50 s por nivel al
   techo tarde). Confirma partirla en vida y armadura.
3. **Velocidad depende del estilo:** enorme para el techo (sin ella 3:08 frente a 6:47;
   el paso del nv 4 al 5 vale 2 min, el umbral para seguir escapando del rápido cuando
   acelera), media para el «tú», poca para el típico. Situacional como se busca; el
   umbral en un solo nivel es lo que hay que suavizar.
4. **Daño casi no vale:** al principio casi nada (+11 a +15 s de 0 a 5) y al techo
   tarde tampoco (sin daño, igual). Tarde ayuda al «tú» y al típico (+42 y +45 s). Le
   falta su problema (jefes, lentos).
5. **Área ≈ daño** (en lugar de daño): al principio nada; tarde ayuda al «tú» y al
   típico y un poco en contra al techo. Hoy no tiene papel propio.
6. **La onda al principio estorba:** en los niveles 1–2 se dura menos que sin ella (el
   «tú»: sin onda 2:59, con nv 1 2:37), con los tres bots. Algo de su empuje juega en
   contra (¿desordena el grupo que el bot arrastra?, ¿empuja gemas fuera de alcance?).
   Ver antes de rehacerla como control.
7. **Órbita en lugar de aura:** parecida hasta el nv 4; sin el salto del nv 5 queda
   debajo tarde (techo 5:05 frente a 6:47).
8. **Corrección al «Estudio de las tarjetas»:** en los bloques que empiezan en el min 8
   con build fija (D y F, y `min8_*` de `pruebas_bots.py`), las partidas que empezaban
   con un ataque fuera de la build lo tenían en nv 1 y perdían uno de la build (1 de
   cada 4 partidas). El orden de las pasivas no debería cambiar, pero los números están
   algo corridos. `SIM_INICIOS` (ataques iniciales que juega) lo evita; aquí se usa.

#### T3: las tarjetas como perillas (2026-12-03)
- En `swarm.c` los números de las tarjetas son tablas: los ataques por nivel (más
  `SHOT_PIERCE` y `AURA_SLOW`, que antes estaban escritos en el código) y las pasivas
  con 6 valores, desde «sin ella» (`P_DMG`, `P_RATE`, `P_AREA`, `P_AREA_SHOT`,
  `P_SPEED`, `P_MAGNET`, `P_HP`, `P_REGEN`, `P_ARMOR`). Así una pasiva puede subir
  distinto en cada nivel (p.ej. que las primeras pesen más).
- **Armadura** ya existe en el código (`IT_ARMOR`, «Armadura» / «Armor», ícono de
  escudo): resta a cada golpe (mínimo 1). En el juego está apagada (`ITEM_OFF`) y vale
  0 hasta T6. Vida cura al tomarla lo que suma su tabla (antes, 20 fijo).
- **`SIM_TARJETAS`** en el simulador: «tabla=v,v,…;tabla=…» cambia cualquier tabla sin
  recompilar, y «off=magnet,area» / «on=armor» saca o agrega tarjetas al mazo. Ejemplo:
  «on=armor;off=magnet;armor=0,2,4,6,8,10». `SWARM_BUILD` puede poner una tarjeta
  apagada (para medirla).
- Con los valores por defecto nada cambia: el simulador viejo y el nuevo dan la misma
  salida byte a byte en cuatro pruebas (los cuatro bots, el bot 4 desde el min 0, la
  build completa desde el min 8, y órbita, área e imán desde el min 4). El widget
  compila (67 KB) y el llenado pasa. La partida guardada cambió de formato
  (`SAVE_VERSION` 3): una guardada antes se descarta (no había ninguna).

#### T4: matar no daba respiro → reponer con 8 s de demora (decidido el 2026-12-03)
En T2 la onda temprano hacía durar *menos*. No es el empuje sino el **daño**: con la
onda sin daño, el «tú» pasa de 2:29 a 3:11 (min 3, build congelada). Tampoco son las
gemas (sin ir por ellas pasa igual) ni la build congelada (tomando tarjetas, igual).
La causa: con el cupo de 54 lleno, cada enemigo muerto **se repone al instante** (la
aparición va a ~3,5 por segundo y solo se frena por el cupo) en el borde, **por
cualquier lado, también por delante**. Para quien arrastra al grupo, matar convierte a
los que venían detrás en nuevos que salen al paso. Por eso daño y área valían poco.

Probado (`SIM_REAPARECER`: el lugar de un muerto queda ocupado unos segundos antes de
que aparezca otro), 336 partidas, promedios:

| Demora | Techo | «Tú» | Típico | Al azar / plan (techo, «tú», típico) | Onda al min 3, sin → con nv 2 (techo, «tú», típico) |
|---|---|---|---|---|---|
| 0 s (antes) | 13:20 | 9:40 | 6:34 | 57, 71, 74 % | 2:33→2:20, 2:59→2:29, 2:10→1:57 |
| 2 s | 14:05 | 10:20 | 6:32 | | 2:36→2:25, 3:00→2:30, 2:13→2:00 |
| 4 s | 14:34 | 11:09 | 6:49 | | 2:32→2:27, 3:04→2:42, 2:16→2:07 |
| **8 s** | 15:10 | 12:24 | 7:42 | 57, 59, 69 % | 2:36→2:36, 3:07→2:57, 2:20→2:21 |
| 12 s | 15:28 | 13:19 | 8:21 | 53, 56, 66 % | 2:38→2:41, 3:16→3:05, 2:27→2:21 |
| 16 s | 15:29 | 13:38 | 8:52 | 50, 56, 64 % | 2:36→2:50, 3:22→3:15, 2:32→2:35 |

- **Decidido: 8 s.** Ahí la onda deja de estorbar (al «tú», que arrastra al grupo, le
  cuesta 10 s y así se queda: matar le sirve poco a ese estilo, y eso es situacional);
  más demora solo alarga las partidas. Elegir pesa más (al azar el «tú» queda en 59 %
  del plan, antes 71 %).
- **Reabre la dificultad:** las partidas se alargan (el «tú» +2:44). La curva de vida de
  los enemigos se ajusta junto con T5 para que el cierre siga hacia los ~12 min.
- En el código: `RESPAWN_S` en `swarm.c` (sigue en 0 en el juego hasta T6) y
  `SIM_REAPARECER`; las herramientas de T4 usan 8. La partida guardada todavía no
  guarda los lugares ocupados (hace falta al llevarlo al juego).

#### T4: versiones de las tarjetas contra los criterios (2026-12-03)
`herramientas\criterios.py` (partida entera, 336 partidas por prueba, reponer 8 s):
inicios parejos (peor ≥ 80 % del mejor), al azar ≤ 70 % del plan, cada pasiva primero
≥ 85 % de la mejor, sin cada tarjeta ≥ 75 % del plan (la que falta la reemplaza la mejor
de las que sobran). Promedios del «tú» / típico:

| Versión | Plan | Inicios | Al azar | Peor pasiva primero | Peor «sin» |
|---|---|---|---|---|---|
| hoy | 12:24 / 7:42 | 82 / **64 %** | 59 / 69 % | **imán 62 / 62 %** | **vida 63**, disparo 67 % |
| v1 | 10:33 / 6:48 | 82 / **76 %** | **70 / 80 %** | **armadura 81 / 79 %** | **disparo 72**, vida 73 % |
| v2 | 12:57 / 9:46 | 90 / 86 % | **71** / 68 % | 95 / 89 % | **disparo 65**, vida 73 % (típico) |
| v3 | 13:09 / 10:17 | 92 / 87 % | **77 / 71 %** | 97 / 92 % | disparo **73**, vida **74 %** (típico) |
| **v4** | 14:32 / 12:31 | 96 / 90 % | **76** / 67 % | 96 / 94 % | vida 83 / 80 % |

Las versiones (`SIM_TARJETAS`; todas sin imán, radio base 28, con armadura):
- **v1:** vida +25 de máximo por nivel y regeneración 0,1/s por nivel; armadura 1 por
  nivel; el salto del nv 5 de los ataques repartido; órbita con 2 bolas desde el nv 1;
  aura frena desde el nv 3 (15 / 20 / 30 %); onda con la mitad de daño (8–12) y más
  empuje (24–40); pasivas con más peso en las primeras subidas (daño 1,15 / 1,28 / 1,39 /
  1,48 / 1,55; cadencia 0,90 → 0,64; área 1,12 → 1,45; área en el disparo hasta ×2;
  velocidad 77 / 83 / 88 / 93 / 98).
- **v2:** armadura 2 / 3,5 / 5 / 6 / 7; regeneración 0,15 por nivel; aura más fuerte al
  principio (radio 26–36, daño 6–10); órbita daño 12–18; algo de salto en el nv 5 del
  disparo (4 proyectiles, cada 0,75 s) y de la onda (90 px). Plan del bot: vida primero.
- **v3:** armadura hasta 8; órbita más lejos (34–44 px); onda daño 10–16.
- **v4:** niveles 4–5 de los ataques mucho más fuertes (premiar enfocarse): disparo
  atraviesa 2 y cada 0,7 s; aura radio 40, daño 12, frena 40 %; órbita 48 px, vuelta
  1,3 s, daño 22; onda cada 2,6 s, 96 px, daño 20, empuje 46.

Lo que mostró:
- Sin trampas y sin imprescindibles se logra (v4: toda pasiva primero 94–100 %; sin
  cualquier tarjeta ≥ 80 %), y los inicios quedan parejos (90–96 %).
- **La tensión es «elegir importa»:** antes, buena parte de lo que perdía el azar era
  caer en trampas (el imán). Con las tarjetas parejas, al azar el «tú» llega al 76 %.
  Premiar el enfoque (v4) ayudó al típico (67 %) pero no al «tú».
- **Todo dura mucho más** (v4: «tú» 14:32, típico 12:31; antes 9:40 y 6:34): con
  partidas largas todos llegan a la build completa, también el que elige al azar, y
  elegir pesa menos. Hay que recalibrar la dificultad antes de juzgar este criterio.
- Las pasivas quedaron casi iguales entre sí (94–100 %): cuidado con «todo vale
  parecido». La búsqueda de builds dirá si hay varias builds buenas *distintas*.

v4 como `SIM_TARJETAS` (para `criterios.py --tarjetas` o `buscar_estrategia.py`):

```
off=magnet;on=armor;magnet=28,28,28,28,28,28;health=100,125,150,175,200,225;regen=0,0.15,0.3,0.45,0.6,0.75;armor=0,2,4,5.5,7,8;shot_n=1,2,2,3,4;shot_dmg=10,10,13,15,18;shot_cd=1,0.95,0.9,0.85,0.7;shot_pierce=0,0,1,1,2;aura_r=26,30,32,36,40;aura_dmg=6,7,8,10,12;aura_slow=0,0,0.15,0.25,0.4;orb_n=2,2,3,3,4;orb_r=34,36,38,42,48;orb_t=2,1.9,1.8,1.6,1.3;orb_dmg=12,12,14,18,22;wave_cd=4,3.7,3.4,3,2.6;wave_r=60,66,72,82,96;wave_dmg=10,10,12,16,20;wave_push=24,28,32,38,46;dmg=1,1.15,1.28,1.39,1.48,1.55;rate=1,0.9,0.82,0.75,0.69,0.64;area=1,1.12,1.22,1.31,1.39,1.45;area_shot=1,1.2,1.4,1.6,1.8,2;speed=70,77,83,88,93,98
```

#### T4: volver a las duraciones de antes (2026-12-03)
Con v4 y 8 s todo duraba ~5 min más. Primero se probó compensar con los enemigos
(`SIM_CURVA`, factor sobre la curva de vida o de daño, tope de experiencia 60 para
completar la build hacia los 9 min):

| Curva (v4) | Techo | «Tú» | Típico | Al azar / plan |
|---|---|---|---|---|
| vida ×2,28 | 13:11 | 10:10 | 7:09 | 56 / 67 / 76 % |
| daño ×3,84 | **10:49** | 10:23 | 8:26 | 74 / 76 / 67 % |
| vida ×1,6, daño ×2,2 | 11:44 | 10:00 | 7:46 | 66 / 69 / 70 % |

- Subir el daño hace una **pared**: el techo dura casi lo mismo que el «tú» (jugar mejor
  no se nota). Descartado.
- Subir la vida ×2,28 mantiene las diferencias, pero desde el min 8 matar se apaga (un
  básico pide ~50 disparos en el min 10; antes 4) y la recta final sería solo esquivar.
- **Decidido (2026-12-03): bajar el poder de las tarjetas**, sobre todo lo defensivo
  (vida, armadura y regeneración juntas aguantaban demasiado), con una curva de vida
  moderada:
  - **v5:** vida hasta 200, regeneración hasta 0,5/s, armadura hasta 6.
  - **v6:** vida 100 / 115 / 130 / 145 / 160 / 175, armadura hasta 3,5.
  - **v7:** armadura 0 / 1,5 / 2,5 / 3 / 3,5 / 4 (en v6, tomada primero quedaba floja).
- **Curva:** vida de los enemigos ×1,75 (`hp_a=0.36225,hp_b=0.014350`: en el min 10 un
  básico tiene ~30 veces su vida inicial, antes ~9) y **tope de experiencia 60** (antes
  85). Duraciones (v6, ×1,7): techo 13:06, «tú» 10:46 (mediana 11:04), típico 7:56
  (antes 6:34: el típico queda más largo; es sintético y que quien juega peor dure algo
  más no va contra la dirección). Build completa hacia los 8:20.

**Criterios con v7** (y la curva): pasan todos salvo la armadura tomada primero con el
típico, 84 % (hace falta 85: dentro del ruido; se da por bueno).

| | «Tú» | Típico |
|---|---|---|
| con el plan | 10:35 (10:53) | 8:16 (8:35) |
| inicios | 93 % | 85 % |
| al azar | 65 % | 64 % |
| peor pasiva primero | armadura 90 % | armadura 84 % |
| peor «sin» | vida 85 % | disparo 80 % |

v7 como `SIM_TARJETAS` (con `SIM_REAPARECER=8` y `SIM_CURVA=hp_a=0.36225,hp_b=0.014350,xp_cap=60`):

```
off=magnet;on=armor;magnet=28,28,28,28,28,28;health=100,115,130,145,160,175;regen=0,0.1,0.2,0.3,0.4,0.5;armor=0,1.5,2.5,3,3.5,4;shot_n=1,2,2,3,4;shot_dmg=10,10,13,15,18;shot_cd=1,0.95,0.9,0.85,0.7;shot_pierce=0,0,1,1,2;aura_r=26,30,32,36,40;aura_dmg=6,7,8,10,12;aura_slow=0,0,0.15,0.25,0.4;orb_n=2,2,3,3,4;orb_r=34,36,38,42,48;orb_t=2,1.9,1.8,1.6,1.3;orb_dmg=12,12,14,18,22;wave_cd=4,3.7,3.4,3,2.6;wave_r=60,66,72,82,96;wave_dmg=10,10,12,16,20;wave_push=24,28,32,38,46;dmg=1,1.15,1.28,1.39,1.48,1.55;rate=1,0.9,0.82,0.75,0.69,0.64;area=1,1.12,1.22,1.31,1.39,1.45;area_shot=1,1.2,1.4,1.6,1.8,2;speed=70,77,83,88,93,98
```

**Búsqueda de builds con v7** (`buscar_estrategia.py --espacio tarjetas`: el bot «tú»
elige entre las 3 que salen la de más peso, y CMA-ES busca los pesos que más duran;
40 generaciones de 96 partidas por estrategia, ~11 min cada búsqueda; la mejor vista,
evaluada con 768 partidas nuevas). Desde tres puntos de partida distintos:

| Desde | Dura | Ataques | Pasivas |
|---|---|---|---|
| corredor (velocidad, disparo, onda) | 10:29 | disparo, onda, aura | cadencia, daño, vida, velocidad |
| tanque (aura, órbita, vida, armadura, área) | 10:33 | disparo, órbita, aura u onda | **área**, vida, cadencia, velocidad |
| cazador (disparo, daño, cadencia) | 10:50 | disparo, onda, aura | vida, cadencia, daño, velocidad |
| *el plan del bot* | *10:35* | *disparo, aura, onda* | *vida, velocidad, cadencia, daño* |

- **Hay más de una build buena** (dentro de ~3 %): una con órbita y área en vez de
  onda y daño. Con las tarjetas de antes la búsqueda sugería una sola.
- **El disparo está en todas** (no es imprescindible: sin él 80–91 %, pero es el mejor).
- **La armadura no entra en ninguna** (peso mínimo en las seis búsquedas, cortas y
  largas). No es trampa (tomada primero 84–90 %), pero no se gana un lugar.
- Las búsquedas cortas (20 generaciones de 32 partidas) dieron lo mismo con más ruido.
- La «estimación» final de CMA-ES se fue a los extremos (pesos ±5) y dura menos
  (9:14–9:30): con 11 pesos y este ruido, sirve la mejor vista, no la estimación.

#### T4: la armadura y el daño con papel propio (2026-12-03)
- **Armadura por porcentaje, salvo los golpes del jefe** (`P_ARMOR_PCT`, `armor_pct`):
  12 / 22 / 30 / 37 / 43 %. Es la del montón (rodeado, arrastrando al grupo); la vida es
  la de los jefes. En el plan (vida, velocidad, cadencia, daño), ponerla en lugar del
  daño: «tú» 107 %, típico 97 %; en lugar de la vida, 76–79 % (no la reemplaza). Con la
  armadura fija entraba peor (99 %) y la búsqueda nunca la elegía. → **v8**.
- Búsqueda de builds con v8: la armadura entra en las tres, pero **el daño en ninguna**:

  | Desde | Dura | Ataques | Pasivas |
  |---|---|---|---|
  | corredor | 11:29 | disparo, onda, aura | cadencia, velocidad, vida, armadura |
  | tanque | 11:15 | órbita, aura, disparo | área, vida, velocidad, armadura |
  | cazador | 11:14 | disparo, onda, aura | velocidad, cadencia, vida, armadura |

- **El daño es del que no esquiva:** la búsqueda usa al «tú». Con el típico, daño en
  lugar de velocidad ya dura más (104 %). Algo más fuerte (1,20 / 1,36 / 1,50 / 1,62 /
  1,72): típico 110 % en lugar de velocidad; «tú» 98 % en lugar de cadencia. → **v9**.
- **v9 pasa los cuatro criterios** (plan vida, velocidad, cadencia, armadura):

  | | «Tú» | Típico |
  |---|---|---|
  | con el plan | 11:20 (11:45) | 8:02 (8:15) |
  | inicios | 94 % | 83 % |
  | al azar | 64 % | 69 % |
  | peor pasiva primero | área 90 % | armadura 88 % |
  | peor «sin» | vida 84 % | disparo 80 % |

- Quinto criterio (varias builds buenas): sí, tres builds distintas dentro de ~2 %
  (con v8; las pasivas que se dejan fuera cambian según el estilo).
- Con v9 el «tú» duraba más que su objetivo (mediana 11:45; tus partidas 10:49): lo
  resolvió T5.

v9 = v7 con `armor=0,0,0,0,0,0;armor_pct=0,0.12,0.22,0.30,0.37,0.43` y
`dmg=1,1.2,1.36,1.5,1.62,1.72`.

En el código: `HP_A`, `HP_B`, `DMG_A`, `DMG_B`, `SPD_K`, `XP_STEP` y `XP_CAP` dejaron
de ser constantes (`SIM_CURVA`); el juego sigue con los valores de antes hasta T6.

#### T5: la curva con v9 (2026-12-04)
- **Vida de los enemigos ×2,0** (`hp_a=0.414,hp_b=0.0164`; antes ×1,75, se estimaba
  ~×1,85): buscada para que el «tú» con el plan vuelva a la mediana de tus partidas
  (10:43; tus 10:49). Tope de experiencia 60, igual. Con v9, 8 s y 336 partidas:

  | Tope de experiencia | Techo | «Tú» | Típico | Build completa (techo / «tú» / típico) |
  |---|---|---|---|---|
  | 50 | 14:04 | 11:28 | 8:28 | 96 % a los 7:50 / 89 % 8:05 / 49 % 8:06 |
  | **60** | **13:49** | **10:43** | **7:22** | **87 % a los 9:16** / 52 % 9:42 / 7 % 9:33 |
  | 70 | 13:11 | 9:53 | 7:02 | 44 % a los 11:23 / 4 % 11:03 / 0 % |

  (medianas). Con 60 el techo completa la build hacia los ~9 min, que era el objetivo;
  más vida retrasa la experiencia (se mata menos), por eso pasó de 8:20 a 9:16 sin
  tocar el tope. Al azar: techo 6:54, «tú» 6:22, típico 5:07.
- **Criterios con la curva nueva: pasan los cuatro.** El típico con el plan del «tú»
  (vida, velocidad, cadencia, armadura) quedaba en 72 % al azar (hace falta ≤ 70), pero
  ese no es su plan: sin velocidad dura 108 %. Con el suyo (vida, daño, cadencia,
  armadura):

  | | «Tú» | Típico (su plan) |
  |---|---|---|
  | con el plan | 10:11 (10:43) | 7:44 (8:08) |
  | inicios | 87 % | 90 % |
  | al azar | 65 % | 68 % |
  | peor pasiva primero | área 90 % | armadura 86 % |
  | peor «sin» | vida y disparo 85 % | disparo 82 % |

- Que cada estilo tenga su plan (el que esquiva toma velocidad; el que no, daño) es lo
  que pedía «situacional».

Para T6: v9, `SIM_REAPARECER=8` y `SIM_CURVA=hp_a=0.414,hp_b=0.0164,xp_cap=60`.

#### T6: en el juego (2026-12-04)
- `swarm.c` juega con la v9 (las tablas con sus números; la armadura sale, el imán no),
  la curva de T5 (`HP_A = 0.414`, `HP_B = 0.0164`, `XP_CAP = 60`) y `RESPAWN_S = 8`.
  Comprobado con el simulador: sin perillas da partidas idénticas (byte a byte, 3
  semillas) a la v9 con `SIM_TARJETAS`, `SIM_REAPARECER=8` y `SIM_CURVA`.
- La partida guardada lleva los lugares ocupados (`ghost_t`, `ghost_n`; `SAVE_VERSION`
  4, así que una guardada con la versión de antes no se carga). Probado: guardar con 9
  lugares ocupados, reabrir y volver a guardar da el mismo archivo.
- El imán sigue en el código (apagado con `ITEM_OFF`): el simulador y los bots de T7 lo
  nombran. Se quita con las perillas de prueba al terminar.
- Llenado pasa; 67,5 KB.
- **Nombre de «área»:** fotos de la tarjeta con Alcance / Cobertura / Extensión /
  Envergadura y Area / Reach / Size / Spread («Envergadura» no cabe en la tarjeta).
  **Decidido: «Alcance» / «Area»** (los textos que ya tenía; el ícono de flechas hacia
  afuera ayuda a leerlo como agrandar).
- Jugado (2026-12-04): «lo sentí bien en general»; tus partidas, en «T7».

#### T7: los bots con las tarjetas nuevas (2026-12-04, en curso)
- **Techo:** dos búsquedas de movimiento (`buscar_estrategia.py`, 40 generaciones, ~15
  min cada una; plan vida, velocidad, cadencia, armadura; evaluadas con las mismas 768
  partidas nuevas):

  | | Promedio | Mediana |
  |---|---|---|
  | el techo de antes, con el juego nuevo | 12:56 (± 6 s) | 13:38 |
  | desde el techo de antes (mejor vista) | 13:09 (± 5 s) | 13:57 |
  | **desde «pelear de cerca» (estimación)** | **13:20 (± 4 s)** | **13:54** |

  El techo casi no se mueve (+24 s): el de antes ya servía, y sigue en ~13:20 como con
  las tarjetas viejas; el cierre lo sigue poniendo el juego. Queda el de «pelear» en
  `pruebas_bots.py` (pelea más de cerca y se mueve alrededor de la masa).
- **«Tú»:** espera tus partidas con traza (`swarm_trazas_t6.txt`; la primera, de 5:10,
  no cuenta: jugada sin concentrarte y eligiendo tarjetas para probar). Hasta ahora una
  que cuenta: 8:04, muerte por el saltador. El registro ahora anota cada tarjeta
  ofrecida y la elegida; una partida cortada a las 6:26 (se cerró Claude, que la había
  abierto) mostró la vida ofrecida 8 veces en 24 subidas.
- Tus partidas que cuentan (2026-12-04): 8:04, 6:37 y 9:10. En las tres moriste con el
  saltador en juego, pero **sus golpes directos fueron pocos**: 2 al final de la de
  8:04 (con el último), ninguno en la de 6:37 y 2 de 12 en la de 9:10; el resto, enemigos
  comunes. Es lo que ya se había visto: su peligro es a dónde te obliga a ir (contra la
  masa), no el aplastón. Con su caída **quedas fuera del círculo el 96 %** (tus trazas
  viejas, 94 %) y reaccionas en 180 ms (antes 190): esquivarlo no se te da peor que antes.
  Para comparar con los bots falta medir lo mismo en ellos (cuántas muertes llegan con el
  saltador en juego, no solo su golpe final, que es 25–32 %).
- **Medido en los bots** (`FIN` ahora trae la parte del daño recibido con un saltador en
  juego y si había uno al morir; 336 partidas, juego de hoy):

  | | Saltador al morir | Daño con saltador en juego |
  |---|---|---|
  | techo | 98 % | 85 % |
  | «tú» | 95 % (87 % en las que terminan entre el min 6 y el 10) | 76 % (72 %) |
  | típico | 80 % | 56 % |
  | tus 3 partidas | 3 de 3 | 94, 38 y 55 % |

  **No es algo tuyo: el saltador está en casi todas las muertes de todos.** Tampoco es
  por la vida ×2,0 de T5: con la curva de antes de T4, el «tú» muere con saltador en
  juego el 93 % (mata al 65 % de los saltadores en 71 s; hoy al 43 % en 101 s). Que
  esté presente no dice que sea la causa (los golpes son sobre todo de la masa), pero
  el saltador es, de hecho, el que acompaña el cierre. Va para 6b: ¿está bien que el
  cierre llegue casi siempre con él? (Las trazas viejas no sirven para comparar: dos de
  las partidas completas no registran ningún salto.)
- **Por orden de salida** (`SALTO` por saltador con `SIM_LISTA`; 336 partidas):

  | | 1.º saltador | 2.º saltador | 3.º |
  |---|---|---|---|
  | techo | sale 4:29; lo mata el 93 % (en 70 s) | sale 8:55; lo mata el 23 %; si no, muere 4:26 después | sale 12:39; nunca |
  | «tú» | sale 5:10; lo mata el 80 % (85 s) | sale 8:37; lo mata el **1 %**; muere 2:10 después | sale 11:57; nunca |
  | típico | sale 4:25; lo mata el 45 % (46 s) | sale 8:03; nunca; muere 56 s después | — |
  | tus 3 partidas | sale 3:39–3:54; lo mataste en 20–27 s | sale 6:24–8:12; nunca; moriste 5, 13 y 58 s después | — |

  **El primero se pasa; desde el segundo, nadie lo mata**: su vida sigue la curva de los
  enemigos (en el min 8, ~9 veces la del min 4) y se queda hasta que mueres. Por eso
  está en casi todas las muertes. Con él en juego el «tú» aguanta ~2 min y tú 5–58 s:
  ahí está la diferencia con el bot (esquivarlo y la masa a la vez; el «tú» se calibró
  con trazas de la versión vieja).
- **Con el embestidor pasa lo mismo** (`JEFE tipo orden …`): al 2.º embestidor el «tú»
  lo mata el 7 % (el 1.º, 92 %), el techo el 40 %, el típico nunca. **Desde el segundo
  jefe, de cualquier tipo, casi nadie lo mata**: es la vida de los jefes, que sigue la
  curva. Lo que hace al saltador el que mata es que cuesta más esquivarlo, y ahí sigue
  sin cumplirse lo que se buscaba («con una build normal se parece al embestidor»):
  1.º saltador muerto 80 % («tú») y 45 % (típico) contra 92 % y 81 % del embestidor.
  Dos cosas para 6b: (1) si los jefes de después del min ~8 deben poder matarse (vida
  de jefe con su propia curva, más lenta); (2) acercar el saltador al embestidor.
- **Decidido probar (1), opción A** (2026-12-04: que los jefes se puedan matar). Nueva
  perilla: los jefes con su propia curva de vida (`BOSS_A`, `BOSS_B` en `swarm.c`;
  `SIM_CURVA` `boss_a`, `boss_b`; por defecto, la de los demás: el juego no cambia).
  Jefes con k × la curva de hoy (336 partidas por fila; «2.º muerto» = el «tú»):

  | Jefes | Enemigos | «Tú» | Build completa («tú») | 2.º embestidor | 2.º saltador | Saltador al morir |
  |---|---|---|---|---|---|---|
  | k = 1 (hoy) | vida ×2,0 | 10:43 | 52 % a los 9:42 | 7 % | 1 % | 95 % |
  | k = 0,5 | vida ×2,0 | 12:17 | 74 % a los 9:31 | 71 % en 87 s | 49 % en 108 s | 83 % |
  | k = 0,5 | vida ×2,5 | 10:41 | **3 %** | 57 % | 44 % | 69 % |
  | **k = 0,5** | **vida ×2,0, daño ×1,62** | **10:40** | **62 % a los 9:20** | **61 % en 77 s** | **37 % en 100 s** | **71 %** |
  | k = 0,6 | vida ×2,0, daño ×1,46 | 10:40 | 57 % a los 9:27 | 48 % en 90 s | 28 % en 123 s | 75 % |

  - Con jefes más débiles las partidas se alargan; devolverlas a ~10:45 subiendo la
    vida de los enemigos **rompe la build** (se mata menos, llega menos experiencia: 3 %
    la completa; bajar el tope de experiencia lo arregla a saltos: tope 42, 21 %; tope
    35, 90 % y el «tú» en 12:16). **Subiendo su daño no**: la build sigue llegando.
  - Con k = 0,5 y daño ×1,62: techo 14:01 (hoy 13:54; mata al 2.º saltador el 81 %),
    típico 6:58 (hoy 7:22; el 15 %). Al «tú» le gana al 2.º jefe en 1–2 min; el cierre
    queda más de la masa (saltador al morir 71 %, hoy 95 %).
  - Sigue (2): el 2.º saltador muere bastante menos que el 2.º embestidor (37 % contra
    61 %).
  - Ojo: es lo contrario de lo decidido en T4 («bajar el poder de las tarjetas» en vez
    de inflar a los enemigos); aquí sube solo el daño, y hay que repetir los criterios.
- **Criterios con la opción A:**
  - Daño ×1,62 parejo (`dmg_a`, `dmg_b` × 1,62): el «tú» pasa; el típico no, en «cada
    pasiva primero»: velocidad 82 %, armadura 84 % (armadura primero = las mismas cuatro
    del plan en otro orden: con más daño desde el inicio, la vida temprana pesa demasiado).
  - **Daño solo al final** (`dmg_b` 0,001 → 0,00536; `dmg_a` como hoy): el principio
    queda como antes. «Tú» 10:43, techo 13:42, típico 7:32 (hoy 7:22); 2.º embestidor
    58 % en 78 s, 2.º saltador 37 % en 100 s (el «tú»); saltador al morir 66 %. El «tú»
    pasa los cuatro; el típico (su plan: vida, daño, cadencia, armadura) pasa tres:

    | | «Tú» | Típico | Típico en T5 |
    |---|---|---|---|
    | con el plan | 10:10 (10:39) | 8:16 (8:35) | 7:44 (8:08) |
    | inicios | 91 % | 84 % | 90 % |
    | al azar | 66 % | 63 % | 68 % |
    | pasivas primero | área 89 % (la peor) | **velocidad 81 %** (armadura 87 %) | velocidad 90 % |
    | peor «sin» | vida 86 % | disparo 82 % | disparo 82 % |

  - Falta decidir la velocidad para quien esquiva poco: con la opción A, tomarla primero
    le cuesta 19 % (con el «tú», 98 %: es la carta del que esquiva).
  - Todo lo de la opción A se midió con el «tú» de antes (10:09 con el juego de hoy);
    hay que repetirlo con el nuevo (abajo).
- **El «tú» nuevo** (2026-12-04): `buscar_estrategia.py --objetivo parecido` con tus 3
  partidas que cuentan (las 2.ª–4.ª de `swarm_trazas_t6.txt`), límites `lag=200,jump=150`,
  50 generaciones (~20 min cada búsqueda). Tus medidas: duración 8:04 (mediana de 3),
  build en 1 de 3 (7:49), grupo a 39/59/79 px, 160 cambios de teclas/min (antes 104),
  37 inversiones del giro/min (antes 16), 1,9 golpes/min (antes 3,1), saltador 11 % de
  los golpes y embestidor 0 %.

  | Búsqueda | Diferencia | Mediana (336 partidas) |
  |---|---|---|
  | el «tú» de antes, tal cual | 1,33 | 10:09 |
  | a: desde el de antes (mejor vista) | 0,32 | 6:24 |
  | b: desde los pesos por defecto | 0,40 | 6:49 |
  | **c: desde a, con la duración ×4** (`--pesos dur=4`, opción nueva; estimación) | **0,35** | **7:15** |

  - a y b se parecen en cómo te mueves pero duran ~1:30 menos: con 3 partidas la
    duración pesaba como cada una de las otras 19 medidas. c casi no pierde parecido y
    queda a −0,6 tolerancias (~50 s) de tu mediana, dentro del ruido de 3 partidas
    (6:37–9:10). **El «tú» es c** (en `pruebas_bots.py`):
    `l_horizon=0.6631,l_safe=25.98,l_danger=1.207,l_hit=2.554,l_jump=1160,l_gem=12.08,l_atk=5.029,l_orbit_d=117.1,l_orbit=1.336,l_tan=3.244,l_keep=0.2009,l_still=2.199,boss_w=11.83,gem_r=147.4,mass_r=257.5`
  - Con el juego de hoy (336 partidas):

    | | Tarjetas del bot | Plan vida, velocidad, cadencia, armadura |
    |---|---|---|
    | «tú» nuevo | 7:15 (p25–p75 6:15–8:12), build 15 % | 7:23 (6:24–8:45), build 15 % |
    | típico nuevo (misma estrategia, sus límites) | 6:18, build 3 % | 6:34, build 3 % |
    | «tú» de antes | 10:09, build 62 % | 10:43, build 52 % |
    | típico de antes | 7:09, build 13 % | 7:22, build 7 % |

  - Qué cambió en los pesos respecto al «tú» de antes: menos peso a apartarse del jefe
    (`boss_w` 12 contra 28), algo más a las gemas cercanas, mucho más cambio de teclas.
    El saltador al morir baja a 60–73 % (antes 85–95 %): mueres antes, a menudo con el
    primero o sin él.
  - Ojo: el «tú» y el típico duran ahora ~3 min menos que con el de antes; todo lo que se
    calibró con el «tú» de antes (la opción A, el típico de los criterios) hay que
    repetirlo con este.
- **Meta de duración** (decidido 2026-12-04): **se queda la curva de hoy (×2,0)**, con
  tu partida en ~8 min («para mi caso, en lo que me divierte y el tiempo que le puedo
  dedicar»); quien juega mejor dura más solo (techo ~13:50). Para comparar: volver a la
  meta de T5 (~10:45 con el «tú» nuevo) pedía bajar la curva a ×1,39 (techo 15:16,
  típico 8:58).
- **La opción A con el «tú» nuevo** (jefes con la mitad de la curva; el daño del final
  buscado para que el «tú» con su plan siga en 7:23; 336 partidas):

  | | Hoy | Opción A, daño de hoy | **Opción A, `dmg_b` 0,00589** |
  |---|---|---|---|
  | «tú» | 7:23 | 8:29 | **7:19** |
  | típico | 6:34 | | 6:39 |
  | techo | 13:54 | | 13:21 |
  | «tú» mata al 2.º embestidor | 7 % en 149 s | 70 % en 57 s | 65 % en 52 s |
  | «tú» mata al 2.º saltador | 1 % en 154 s | 35 % en 65 s | **19 % en 58 s** |
  | techo: 2.º embestidor / 2.º saltador | 40 % / 23 % | | 90 % / 79 % |
  | «tú» muere con saltador en juego | 73 % | 57 % | 49 % |

  - El daño del final casi no mueve la duración entre 0,0045 y 0,006 (7:29–7:15): el
    «tú» muere antes de que pese. Los 2.º jefes salen hacia el 7:50–8:20, así que el
    «tú» apenas llega a ellos; el techo sí y los mata. El 2.º saltador sigue mucho más
    difícil que el 2.º embestidor (19 % contra 65 %): para el paso 4.
  - Sin subir el daño, la opción A da +1 min al «tú» (8:29): matar jefes se nota en el
    tiempo. Se siguió la meta de no cambiar la duración, pero queda como alternativa.
- **Criterios con el «tú» nuevo** (336 partidas por prueba):

  | | «Tú», plan vida-velocidad-cadencia-armadura | «Tú», plan vida-daño-cadencia-armadura | Típico (vida-daño-cadencia-armadura) |
  |---|---|---|---|
  | **hoy:** con el plan | 7:31 (7:23) | 8:31 (8:39) | 7:12 (7:32) |
  | inicios | 91 % | 97 % | 91 % |
  | al azar | **74 % (falla)** | 65 % | 66 % |
  | pasivas primero, la peor | velocidad 87 % | **velocidad 84 % (falla)**, armadura 85 % | **velocidad 84 % (falla)** |
  | peor «sin» | vida 92 % | disparo 86 % | disparo 84 % |
  | **opción A:** con el plan | 7:27 (7:21) | 8:51 (8:53) | 7:59 (8:18) |
  | inicios | 89 % | 93 % | 95 % |
  | al azar | **73 % (falla)** | 61 % | 60 % |
  | pasivas primero, la peor | **velocidad 84 % (falla)** | **velocidad 77 % (falla)** | **velocidad 77 % (falla)** |
  | peor «sin» | vida 94 % | disparo 89 % | disparo 80 % |

  - **Con el «tú» nuevo la velocidad ya no es la carta del que esquiva:** sin ella el
    «tú» dura 116 % (hoy) y 122 % (opción A), y su mejor plan es el del típico, sin
    velocidad (8:39 contra 7:23, más cerca de tus 8:04 reales, aunque tú tomaste
    velocidad en 2 de las partidas). El de antes, que esquivaba más, la necesitaba (98 %).
  - Así que **el paso 3 ya no es solo para quien esquiva poco: hoy la velocidad es la
    carta floja para todos** (84–87 % primero; 77 % con la opción A, que castiga más
    retrasar vida y armadura). El juego de hoy ya no pasa los criterios con los bots
    nuevos; la opción A no lo empeora en nada más que en eso.
  - Lo demás pasa con margen; con el plan sin velocidad, «al azar» queda en 60–65 %.
- **Paso 3: ¿se puede arreglar la velocidad?** (2026-12-04, con la opción A). Subirla
  empeora: velocidad primero pasa a 73–76 % con cada subida ×1,5 y a 69–74 % con ×2
  (hoy 76–77 %). Duración (mediana, 336 partidas) según cuánto da la tarjeta, con dos
  planes (vida o velocidad primero, luego cadencia y armadura):

  | Velocidad (nivel 0 → 5) | Techo | «Tú» | Típico |
  |---|---|---|---|
  | sin efecto (70 siempre) | 8:11 / 8:05 | 6:59 / 6:37 | 6:23 / 6:09 |
  | ×0,5 (70 → 84) | 9:41 / 9:32 | 7:12 / 6:52 | 6:28 / 5:58 |
  | **hoy (70 → 98)** | **13:21 / 13:36** | **7:21 / 6:59** | **6:39 / 6:11** |
  | ×1,5 (70 → 112) | 14:51 / 14:44 | 7:06 / 6:24 | 6:31 / 5:59 |
  | ×2 (70 → 126) | 14:43 / 14:42 | 6:53 / 6:12 | 6:27 / 5:49 |
  | base 85 (85 → 113) | 14:39 / 14:30 | 7:01 / 6:31 | 6:33 / 5:46 |

  - **La velocidad es la carta del que esquiva bien:** al techo le vale ~5 min (sin
    ella, 8:11); al «tú» y al típico, 15–20 s, y más velocidad los empeora (con su
    reacción, cada decisión los lleva más lejos, contra la masa). Subirla solo infla el
    techo (~14:45, rompe el cierre) y no ayuda a quien esquiva poco; bajarla hunde al
    techo sin ayudar a nadie.
  - Ninguna versión de la tarjeta sirve a todos: no hay número que la arregle.
  - Tus partidas no lo deciden: la de 9:10 llevaba velocidad 5, la de 6:37 velocidad 3
    y la de 8:04 ninguna.
  - **Decidido (2026-12-04): la velocidad queda como está, situacional.** Es la carta
    del que esquiva bien; quien esquiva poco toma daño. El criterio «cada pasiva
    primero» no se le exige a la velocidad con los bots que esquivan poco (sí con el
    techo).
- **Paso 4: el saltador como el embestidor** (2026-12-04, con la opción A; 1008
  partidas por bot; qué parte de los que salen se mata, y en cuánto):

  | Vida del saltador | «Tú»: emb 1.º / salt 1.º | «Tú»: emb 2.º / salt 2.º | Techo: emb 2.º / salt 2.º | Típico: emb 1.º / salt 1.º |
  |---|---|---|---|---|
  | 0,85 (hoy) | 92 % 26 s / 77 % 29 s | 55 % / **22 %** | 93 % / 78 % | 91 % / 55 % |
  | 0,6 | 94 % / 85 % 22 s | 52 % / 32 % | 93 % / 87 % | 90 % / 71 % |
  | **0,5** | 94 % / 87 % 19 s | 52 % / **43 %** | 94 % / **92 %** | 89 % / 74 % |
  | 0,4 | 96 % / 91 % 16 s | 53 % / 45 % | 94 % / 94 % | 91 % / 82 % |

  - El saltador no aguanta más que el embestidor (con 0,85 ya se mata en ~29 s contra
    26): **es más peligroso por segundo de pelea** (sus saltos te llevan contra la
    masa). Para que se mate tan seguido como el embestidor tiene que durar menos.
  - **0,5 (la mitad de vida que el embestidor):** el techo los mata igual (92 contra
    94 %), el «tú» se acerca (43 contra 52 % en el 2.º; 87 contra 94 % en el 1.º); el
    típico sigue más atrás (74 contra 89 % en el 1.º). 0,4 empareja algo más, pero se
    mata en 16 s, menos de dos tercios del embestidor.
  - Con 0,5 el «tú» duraba 7:35: el daño del final sube a **`dmg_b` 0,00768** (búsqueda
    con 1008 partidas; la duración casi no se mueve entre 0,0068 y 0,0085) y queda en
    7:16; techo 13:20, típico 6:35. Saltador al morir: «tú» 33 % (hoy 73 %), techo 69 %
    (hoy 98 %).
  - Criterios (`criterios.py --saltador 0.5`, opción nueva; la velocidad no cuenta):
    el «tú» con su mejor plan (vida, daño, cadencia, armadura; 9:02) pasa todo; el
    típico pasa todo salvo armadura primero, en el borde (84 %; sin el cambio del
    saltador, 85 %).
  - **La opción A queda:** jefes con la mitad de la curva (`boss_a` 0,207, `boss_b`
    0,0082), saltador 0,5, `dmg_b` 0,00768 (`dmg_a` como hoy). Pasada a `swarm.c`
    (2026-12-04); el daño de los enemigos queda en ~×1,4 en el min 4, ~×3,6 en el 10 y
    ~×12 en el 15 (antes ×1,24, ×1,8 y ×2,7).
  - **Tus 2 primeras partidas con la opción A** (2026-12-04; `swarm_trazas_a.txt`,
    `swarm_partidas_a.txt`):
    - 6:20 (disparo, órbita, onda; vida 5): mataste al embestidor (sale 3:56) en 30 s;
      moriste 17 s después de que saliera el saltador (6:03), con un golpe suyo y el
      resto de enemigos comunes.
    - 8:57, build completa a los 8:38 (disparo, órbita, onda; cadencia, área, vida,
      armadura): **mataste a los tres jefes**: saltador (4:25) en 7 s, embestidor (5:57)
      en 15 s y el 2.º saltador (7:32) en 14 s. Moriste sin jefe en juego, por los comunes
      (4 golpes en los últimos 11 s).
    - Duración: mediana 7:38 (el «tú» con la opción A, 7:16; tus partidas de T6, 8:04).
      Los jefes te duran menos que al «tú» (7–30 s contra 18–27 s el 1.º): la órbita a 5
      les pega mucho.
    - Cómo la sentiste: «bien».


**Resuelto en T4:** quedan las 10 (4 ataques; daño, cadencia, área, velocidad, vida y
armadura). Área se ganó su lugar con órbita y aura (build del tanque), la armadura con
su papel nuevo y el daño con quien no esquiva. Lo que se discutió antes:

**Abierto para T4: ¿qué tarjetas quedan?** Lo fijo es elegir entre 3; el mazo no.
T2 dice que hoy área y daño no tienen papel propio. En T4 se prueba darles uno y, si no
se lo ganan (criterios del punto 6), quitarlos. El costo de quitar: sin imán ni área
quedan 5 pasivas para 4 cupos y cada partida deja fuera solo una (elegir pesa menos).
También se puede probar agregar.

### Dónde estamos en el plan (2026-12-04)
| # | Paso | Estado |
|---|---|---|
| 1 | Bots con todo como parámetro | hecho (más el bot 4, que aguanta la reacción humana) |
| 2 | Bot «tú» calibrado con tus trazas | hecho: el «tú» (diferencia 0,66; dura 9:47 de promedio, 11:02 de mediana) |
| 3 | Jugador típico | hecho, sintético: típico 6:25 de promedio y flojo 4:29 (sin trazas de otras personas) |
| 4 | Techo humano | hecho: 13:35 con 200 ms (150 ms igual, 250 ms 9:22); reflejos perfectos 17:33 |
| 5 | Repetir las pruebas de jefes y de la partida con los tres | hecho (ver «Paso 5»), más el «Estudio de las tarjetas»; repetido con el juego de hoy (2026-12-04, «Paso 5 repetido») |
| 6a | Cierre de las ~12 min | **decidido: se queda** (funciona con los tres jugadores) |
| 6b | Saltador (y los jefes) | hecho. Medido (T7): desde el 2.º jefe, de cualquier tipo, casi nadie lo mata (su vida sigue la curva) y el saltador está en ~95 % de las muertes. **Decidido: opción A, que los jefes se puedan matar**: probada en el simulador (jefes con la mitad de la curva, daño de los enemigos solo al final, `dmg_b` 0,00536); el «tú» pasa los criterios, el típico falla en velocidad primero (81 %). Recalibrada con el «tú» nuevo (2026-12-04: `dmg_b` 0,00589; el «tú» sigue en 7:19; meta de ~8 min decidida). La velocidad queda situacional (decidido 2026-12-04: ningún número la arregla; vale ~5 min al techo y 15–20 s a los demás). Saltador con la mitad de vida (0,5) y `dmg_b` 0,00768: el techo mata al 2.º saltador como al 2.º embestidor, el «tú» casi. **En el juego desde el 2026-12-04** (`BOSS_A` 0,207, `BOSS_B` 0,0082, `BK_HP` del saltador 0,5, `DMG_B` 0,00768; el simulador sin perillas da partidas idénticas byte a byte, 3 semillas). Jugada (2 partidas, 6:20 y 8:57): «bien». Paso 5 repetido: entre jefes ya cuesta ~1 min en vez de ~3–4; el saltador es el golpe final en el 7 % de las muertes del «tú». **Hecho** |
| 6c | Tarjetas (y experiencia) | **rehacerlas**: ver «Rehacer las tarjetas»; T1–T7 hechos |
| 7 | Vórtice | falta (probado con los mismos bots, después de 6) |

**Para no olvidar** (además de las tablas):
- El widget no cambió de comportamiento del 2026-12-02 al 2026-12-04: todo lo de los
  pasos 1–5 y T1–T5 es del simulador. En T6 (2026-12-04) el juego pasó a las tarjetas
  nuevas, la curva de T5 y la reposición con 8 s. La opción A de 6b pasó al juego el mismo día
  (jefes con la mitad de la curva, saltador 0,5, `DMG_B` 0,00768).
- **Orden de lo que sigue** (2026-12-04): 1) recalibrar el «tú» con tus 3 partidas
  nuevas (hecho: 7:15); 2) recalibrar la opción A con él (hecho: `dmg_b` 0,00589); 3) la velocidad
  (hecho: queda situacional); 4) acercar el saltador al
  embestidor (hecho: vida 0,5, `dmg_b` 0,00768); 5) llevar la opción A al juego y jugarla (hecho: «bien», 2 partidas); 6) repetir las pruebas del paso 5 (hecho); 7) vórtice; al final, limpieza.
- Tus partidas: abrir swarm desde una ventana propia de PowerShell con `SWARM_TRACE` y
  `SWARM_LOG` (`swarm_trazas_t6.txt`, `swarm_partidas_t6.txt`); si lo abre Claude, se
  cierra con él. La primera partida de `swarm_trazas_t6.txt` (5:10) no cuenta, y en el
  registro hay una cortada (6:26) sin línea final.
- Herramientas nuevas: `buscar_estrategia.py` (techo y «tú»), `niveles.py`,
  `pruebas_bots.py`, `estudio_tarjetas.py`, `ver_bot.ps1`. Los bots (techo, «tú»,
  típico, perfecto) están definidos en `pruebas_bots.py`.
- Más partidas tuyas con traza (`SWARM_TRACE`) siempre ayudan al «tú»; otras personas
  no van a jugar (el típico queda sintético).
- Al terminar swarm: quitar las perillas de prueba del widget (`SWARM_*`), README,
  CHANGELOG y quitar `PROTOTIPO`.

## Por decidir

- **Ficha e ícono: hechos** (2026-12-01). La ficha está al inicio de `swarm.c`; el
  ícono (tú con tu aura, cuatro enemigos que te apuntan y una gema) lo dibuja
  `herramientas/iconos.py`. Con el ícono el .exe pesaba 116,5 KB (tope 128). Sigue como
  prototipo: faltan los README, el CHANGELOG y quitar las perillas.
- **Peso: resuelto** (2026-12-02). Un programa vacío ya pesaba 57 KB: era el arranque
  del runtime de C que mete el compilador. Sin él (`-nostdlib`, entrada propia en la
  base) todos los .exe bajan a la mitad: swarm 116,5 → 62,5 KB, cube 106 → 52,5,
  typing 111,5 → 58, dot 90 → 36,5. Llenado y consumo pasan igual, y las fotos de
  cube, typing y dot salen idénticas. En swarm, una partida con la misma semilla es
  idéntica hasta ~1,5 min y después se separa: las funciones matemáticas ahora son las
  de Windows y no las que traía el compilador, y la mínima diferencia de decimales
  crece con el tiempo. El simulador sigue con el runtime normal; como sus resultados
  son estadísticos, no cambia nada.
- **Llenado y consumo: revisados** (2026-12-01). `llenado.ps1 swarm` pasa en todos los
  estados y en los dos idiomas (inicio, jugando, en pausa, tarjetas de mejora,
  resultado); los nombres más largos («Velocidad», «Fire rate», «Cadencia») caben en la
  tarjeta con unos px de sobra. El mundo (enemigos, gemas, ataques) se dibujaba hasta el
  borde de la celda: ahora se recorta al margen con `gfx_clip` (nuevo en la base); la
  barra de vida quedaba 1 px dentro del margen. `consumo.ps1 swarm`: 107 KB, 1,80 MB,
  0 ms en reposo, ~0,3–0,4 ms por frame (con la pantalla llena). La traza
  (`SWARM_TRACE`) reserva su memoria solo si está activa (como arreglos fijos sumaba
  ~0,6 MB siempre).
- **Dificultad: cerrada** (2026-12-01, «la dificultad ya está bien»). Formaciones, jefe
  con embestida doble, curvas continuas y reciclaje de la cola probados en partidas
  reales (ver cada sección). Con el bot calibrado con tus trazas: una partida normal
  ~4:10, una muy buena (tarjetas al azar) ~8:50 y quien arrastra al grupo con buena
  build ~12:15, con ~2:20–3 min tras completar la build (tú: 3:21, 3:52 y 1:04). Que la
  muy buena quede bajo los ~10 min se acepta. El problema de que la recta final no
  cerraba al arrastrar al grupo (5–7 min tras el techo) quedó resuelto con el reciclaje
  de la cola y el daño sin tope.
- **Tipos de jefe:** decididos (2026-12-02), ver «Tipos de jefe». Hecho el saltador;
  falta el vórtice.
- **Bots por referencia** (jugador típico, tú, techo humano, perfecto): hechos
  (pasos 1–5, 2026-12-03); ver «Dónde estamos en el plan». Otras personas no van a
  jugar con traza: el típico queda sintético.
- **Tarjetas y experiencia:** se rehacen (dirección «situacional, sin trampas»); ver
  «Rehacer las tarjetas».

## Lo que necesita la base
- **Guardar un bloque de estado: hecho** (2026-12-01). `widget_save` / `widget_load`
  escriben y leen `%APPDATA%\fidgets\<name>.sav` (junto al .ini) con versión, tamaño y
  suma; uno que no coincide se descarta y swarm empieza de cero. swarm además revisa
  tipos e índices. Cerrar sesión o apagar la PC (`WM_ENDSESSION`) ahora también pasa
  por `on_close`. En modo foto, el evento `close` llama a `on_close` (así `llenado.ps1`
  prueba la partida reabierta).

## Encaje con los principios
- **Discreto:** todo se mueve solo mientras juegas; en reposo y en pausa, quieto; sin
  sonido ni adornos.
- **Liviano:** el widget que más trabaja mientras se juega; pone a prueba los topes
  (0 en reposo, ≤ 3 ms por frame), no los rompe.
- **Justo:** sin progreso permanente, nada aparece de sorpresa, las pausas no castigan.
- **Claro:** formas como segunda señal, tarjetas cortas, récord de una sola cifra.
- **Coherente:** paleta, menú, pausa y foco como los demás.

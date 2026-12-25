# Estado de The Hole

> Para retomar en una conversación nueva: "lee el ESTADO.md de the_hole".
> Actualizado: 25/12/2026 (0.18.0). Medidas e historia: proyecto de Claude "Javhastudios Plugins", `claude/reverb-dos-salas.md`, `claude/the-hole-relevo.md` y `claude/the-hole-gate.md`.

## Plan (decidido por el usuario)
1. Un plugin que funcione como el hardware, **con todos sus controles**. 2. Después, una versión simplificada. No recortar mandos en la primera.

## Versión 0.18.0 (25/12/2026): M/S en su propio botón, solo con Ancho
- **Corrección del usuario:** el M/S no es un ecualizador; lo quiere solo para abrir o centrar la reverb, como último ajuste antes de la Mezcla.
- **Botón M/S debajo de Turbo**, con su pestaña: un único mando, **Ancho** (0 % mono, 100 % tal cual, 200 % los lados el doble). El punto del botón avisa si no está al 100 %. El arco del mando sale del 100 %.
- Ancho va ahora al final de `Reverb.h`, **detrás de todo (efecto y EQ de Después, e Inversa) y delante de Salida y Mezcla**. Va con el preset; los de dentro lo ponen al 100 %. Moverlo ya no obliga a rehacer la Inversa.
- **Quitado el EQ en M/S** (parámetro `eqms`): el de Después vuelve a ser solo L/R. Un preset o proyecto guardado en la 0.17.0 con el EQ en M/S se abre con esos valores en L/R.

## Preparado para el aspecto definitivo (25/12/2026)
- El usuario está haciendo él el aspecto en 3D. No tocar la interfaz hasta que lo entregue.
- **Fuente de las cifras y del nombre del preset: Javha Matriz**, dibujada por el usuario (Miguel Sar) con su editor. Va en `Fuentes/`, dentro del plugin, como `theme::lcd (tamaño)`; aún no se usa en pantalla.
  Todos los derechos reservados; permiso para The Hole en `Fuentes/LICENCIA-JavhaMatriz.txt`. Todos los caracteres miden lo mismo. No tiene å ni ø. Su ∞ se lee mal en pequeño: seguir con "-inf".
- **Las cifras y los rótulos que cambian (filas de la tabla, pestañas) los escribe el código**; en el fondo renderizado solo queda lo fijo, como el nombre.
- Pendiente del usuario: el verde exacto y la fuente de los rótulos.

## Versión 0.17.0 (22/12/2026): M/S a la salida, Difuminar y familia Tadeo
(El M/S de esta versión se cambió en la 0.18.0.)
- **M/S a la salida** (petición del usuario). En el ecualizador de Después, un botón **L / R ↔ M / S**: en M/S, los siete mandos de cada lado pasan a ser del Medio
  (lo que suena igual en L y R) y de los Lados (lo que es distinto). Con L = R (que en M/S se llama M = S) los dos van iguales. El de Antes sigue siendo L/R.
  **Ancho** (0 a 200 %, de salida 100 %), en la misma página: 0 % deja la reverb en mono; 200 %, el doble de lados. Funciona aunque el ecualizador esté apagado.
  Solo toca la reverb, no el original. Sin retraso. Medido: a 0 % L y R iguales; a 200 % los lados ×2 y el centro igual; en M/S, bajar graves en Lados no toca el Medio.
- **Difuminar** en la Inversa (interruptor, apagado de salida; petición del usuario). Antes de darle la vuelta, la respuesta pasa por ocho pasa-todos (distintos en cada lado):
  cada eco suelto se vuelve muchos pegados y la subida es una nube, sin copias del sonido que se distingan. Mismo color y misma energía.
  Medido con la curtosis (lo "a golpes" que va el sonido; un ruido da 3) de 100 a 300 ms antes del original: Brilliant Hall pasa de 55 a 3,6.
- **Familia "Tadeo"**: Media noche, Resonador, Tensión y Un pasillo torcido, los presets del usuario tal cual (solo el volumen igualado con los demás).
  Los presets de dentro ya pueden traer el volumen de las reflexiones y de la cola (Tensión lleva las reflexiones a −12,4 dB).
- Botón del ecualizador: "EQ on"/"EQ off", para que quepa al lado del de L/R–M/S.

## Versión 0.16.0 (22/12/2026): ocho presets Oscuros y franja de abajo ordenada
- **Familia nueva "Oscuros"** (petición del usuario: "unos cuantos que suenen un poco oscuros"): Penumbra (Hall), Lana (Plate con algo de Movimiento), Bodega (Room),
  Brasas (Hall con Turbo de 140 ms), Ceniza (Hall con Shimmer una octava abajo y algo de Feedback), Sótano (Muelle con Turbo), Bruma nocturna (Hall gigante con COLOR y
  Movimiento en la rayita) y Carbón (Plate con COLOR).
  - Medidos, no de oído: agudos entre −2 y +2 dB frente a los medios (los presets normales van de +2 a +6; Terciopelo, Plancha oscura y Abismo, a −3/−4).
    Los graves no duran más que los medios: como mucho 1,14 veces (los que sonaban espesos sin querer pasaban de 1,2).
  - Volumen igualado con los demás, con un programa de bombo, caja y acordes ponderado como el oído (con esa medida los 50 de antes quedan a ±1,3 dB). Ceniza queda 0,7 dB por debajo.
- **Franja de abajo** (petición del usuario: el botón Efecto se solapaba con Turbo). A la izquierda, dos columnas de botones iguales: Antes y Después; EQ y Efecto;
  el botón del ecualizador o el selector de efecto; L = R y Lado L/R. A la derecha, en columna y del mismo tamaño: Color, Inversa y Turbo. Lo de cada pestaña, en medio.

## Versión 0.15.0 (21/12/2026): Turbo
- **Turbo** (propio; truco del usuario, que lo hace con un delay y una reverb aparte). Pestaña nueva bajo Inversa. Un delay limpio con mucho feedback **delante de la reverb**, en todos los tipos:
  cada repetición pasa una sola vez por la reverb, así que la cola dura lo que duren las repeticiones y no cambia de color (al contrario que el Feedback de la pestaña Color, que se espesa en cada vuelta).
  - **Tiempo** (1 ms a 2 s, de salida 50 ms), **Feedback** (0 a 99,5 %, de salida 90 %) y **Cantidad** (volumen de las repeticiones que entran, de salida 100 %). Los dos primeros a mano y con mucho margen, como pidió el usuario.
  - Entra el original más las repeticiones: la primera a Cantidad y cada una siguiente multiplicada por Feedback. Sin modulación, sin ruido y sin filtros.
  - Al mover el Tiempo, se desliza en unos 50 ms (como una cinta), sin chasquidos. Encender y apagar, con un fundido de 10 ms.
  - Debajo del botón se ve cuánto duran las repeticiones (hasta bajar 60 dB). Con tiempos muy cortos (menos de unos 30 ms) puede sonar a zumbido metálico: es lo normal de un delay así.
  - Va con el preset: los del hardware y los propios lo apagan. Lo coge también la Inversa.
  - Medido: con 100 ms al 80 %, la cola dura 3,1 s (calculado 3,1). Al 99,5 % con ruido durante 20 s no se dispara.
- No confundir con la familia de presets "Turbo" (Doble con un Delay que alimenta a una plancha), que sigue igual.

## Versión 0.14.0 (21/12/2026): Inversa, y Silbidos en el Muelle
- **Inversa** (propia; pestaña nueva junto a Color, `Source/dsp/Reverse.h`). Lo que pidió el usuario: la reverb "de película de miedo", que crece ANTES del sonido y acaba justo en él.
  Es el truco de estudio (dar la vuelta a la voz, ponerle reverb y volver a darle la vuelta) hecho en directo con la reverb que haya puesta, con cualquier preset.
  - Cómo: en otro hilo se graba lo que contesta una copia de la reverb a un golpe en cada lado, se le da la vuelta y se aplica por convolución (trozos de 51,2 ms, el trabajo
    repartido muestra a muestra para que no dé tirones). Se rehace sola al mover cualquier mando (cuando se queda quieto 120 ms) y entra con un fundido de un trozo, sin saltos.
  - **Subida** (0,5 a 4 s, de salida 2 s): cuánto antes empieza a crecer. El primer 30 % entra suave, para que no arranque de golpe si la cola es más larga que la subida.
  - **Reverb normal** (−inf a +6 dB, de salida −inf): la de siempre, después del sonido, para envolverlo por los dos lados.
  - **Retraso:** todo (original, reverb normal y al revés) sale retrasado la subida más 102 ms; el plugin se lo dice al DAW, que lo compensa al mezclar. Para tocar en directo no sirve.
    Al encenderla, apagarla o cambiar la subida, el sonido se calla 10 ms y vuelve. Al preparar (o exportar) ya está lista desde el principio.
  - Quedan fuera los efectos de antes y de después (gate, autopan… no se pueden dar la vuelta) y Freeze. COLOR, Movimiento, Feedback, Shimmer, Infinite, mutes y ecualizadores sí cuentan.
  - No es del preset: al cambiar de preset se queda como esté. Los presets del usuario sí la guardan.
  - Medido: la cola al revés coincide con la normal dada la vuelta a −31 dB; suena igual de fuerte (0,998); nada antes de la subida. Gasto: unos 2-4 % más de un núcleo.
- **Silbidos del Muelle** (interruptor, apagado de salida; el usuario pidió "que se puedan activar"): los agudos que la unidad suelta tarde. Cinco vueltas en fila, solo de 4 a 7 kHz:
  el sonido crece, llega a lo más alto hacia 1,5 s a unos −30 dB de la cola al empezar, y se apaga. Siguen a la Duración. Van con la cola (Mute Cola). Ajustados con lo apuntado de las
  tomas (4-7 kHz, 1-2 s, −30 dB), sin volver a medirlos contra ellas.
- **Empuje:** se queda como está, subiendo el volumen como la unidad (decisión del usuario).

## Versión 0.12.0 (21/12/2026): Shimmer, y Blackhole en el 70 %
- **COLOR y Movimiento recalibrados** (petición del usuario): al 70 % suenan como su Blackhole con modulación, y lo marca una rayita naranja en el mando. Por encima siguen: COLOR funde del todo
  y aprieta los difusores (g hasta 0,64); Movimiento mueve más y oscurece más.
- **Shimmer** (aparte del Feedback; comparten Graves, Brillo y limitador): otra vuelta que cambia de tono cada vez. **Tono** de −24 a +24 semitonos, +12 de salida. Cambio de tono de
  dos lecturas que se cruzan (ventanas de 51 y 48 ms, una por lado). Al 80 % florece y se apaga en unos 10 s; al 100 % se sostiene. En Freeze se para.
- La pestaña Color queda: COLOR, Movimiento | Feedback, Shimmer, Tono | Graves, Brillo | Infinite, Freeze.

## Versión 0.11.0 (21/12/2026): Movimiento aparte, e Infinite sin golpes
- **Hallazgo** con una segunda toma del Blackhole del usuario, sin modulación y Mix 100: **lo oscuro viene de la modulación**. Sin ella, la cola dura lo mismo en todas las bandas (unos 16 s)
  y es brillante (8 kHz +9 dB frente a 1 kHz a los 2 s); con Depth 51, 8 kHz dura 5 s y queda a −16 dB.
- **COLOR** ya no oscurece: solo pegamento (difusores, lados juntos). **Movimiento** (nuevo): difusores que se mueven dentro de cada vuelta de la cola (de 6 a 24 palabras) y, con ellos,
  menos agudos, como en Blackhole. COLOR y Movimiento al máximo: 4 kHz +4/−4 y 8 kHz +2/−18 (Blackhole con modulación: +3/−3 y +2/−16). A 0, nada.
- **Infinite, arreglado (aviso del usuario):** al quitarlo, la cola vuelve a su duración en 1,5 s en vez de caer de golpe con tiempos cortos; al volver a ponerlo, ya no suena de golpe lo del Infinite anterior
  (los difusores se vacían). Filtros y ganancia de cada vuelta pasan de forma gradual.
- Pendiente de medir: Blackhole es menos denso que COLOR al máximo (sus ecos siguen sueltos a 1 s); se deja, porque el usuario quiere el "pegamento".

## Versión 0.10.1 (21/12/2026): COLOR calibrado con Blackhole
Con la toma del usuario de su Blackhole (Mix 100, Gravity 86, Size 92, Predelay None, Low 1, High 0, Mod Depth 51 y Rate 36, Feedback 18, Resonance 0), comparada con «Cisterna» (11 s).
- Blackhole: lados igual de fuertes desde el primer momento; brillo respecto a 1 kHz +3 dB a 4 kHz y +2 a 8 kHz entre 0,1 y 0,5 s, y −3 y −16 entre 1,5 y 3 s; ecos que se juntan poco a poco.
- COLOR al máximo queda en +3/+0 y −4/−17, con los lados a −3 dB (0,1 s primeros) y 0 dB después. Antes oscurecía de más (−34 a 8 kHz) y fundía los ecos demasiado pronto.
- Cambios: cruce de lados 0,5 (antes y en la cola), paso bajo más suave, difusores con g 0,5, al máximo queda un 15 % de lo nítido, cada vuelta se oscurece un 12 % (antes 35 %).
- La toma sin modulación se grabó con Mix 18 (según su captura): no se ha usado.

## Versión 0.10.0 (21/12/2026): pestaña Color (COLOR, Feedback, Infinite y Freeze)
Extras propios, en `Source/dsp/Space.h`. A 0 o apagados no tocan nada (comprobado: salida idéntica bit a bit). Los presets del hardware los ponen a 0.
- **COLOR** (idea del usuario: de la claridad del hardware al empaste tipo Blackhole, "el pegamento"; en toda la reverb). Al subirlo: mezcla la salida con una versión pasada por
  cuatro difusores que se mueven (g 0,62, 6 a 25 ms), con los lados más juntos (30 %) y un paso bajo suave; los lados se cruzan un 25 % antes de la cola y cada vuelta se oscurece (Rotate High × 0,65 al máximo).
  Ajustado a oído y con medidas; **pendiente de calibrar con tomas del Blackhole del usuario** (pista `Prueba_Espacios_48k_24bit.wav`).
- **Feedback:** la salida (antes del efecto y el ecualizador de después) vuelve a entrar, antes de los predelays. Graves (paso alto, 20 Hz a 1 kHz) y Brillo (paso bajo de dos polos, 1 a 18 kHz).
  Para que no se quede pitando: tres difusores que se mueven, un 20 % de cruce y un desplazador de frecuencia de 1,5 Hz (izquierda sube, derecha baja). Limitador limpio sobre la salida.
  El mando se reparte con la energía que devuelve cada preset: medido con 45 presets, la cola empieza a sostenerse hacia el 85 % del mando en todos los tipos (60 % a 150 %).
- **Infinite** (Hall, Room y Plate): las vueltas de la cola dejan de perder sonido, con dos difusores que se mueven en cada línea para que no suene a bucle. Si sube mucho, se frena un poco.
  **Freeze**: lo mismo y, además, cierra la entrada. En Gate, Early y Doble no hacen nada (no hay cola que congelar).
- Pestaña **Color** junto a Antes y Después.

## Versión 0.9.0 (20/12/2026): primeras ideas propias
Las tres pequeñas de la lista del usuario, y los presets con todos los mandos.
- **Retraso** (abajo a la derecha): mueve toda la reverb, ecos y cola, sin cambiarla. De 2,4 a 11 ms; de salida 2,807, el del hardware. Por debajo de unos 2,34 ms no se puede sin retrasar el original
  (es lo que tardan las dos conversiones a 40 kHz). Al moverlo se desliza en unos 40 ms. **Va con el preset** (decisión del usuario).
- **Los presets guardan todo:** Mezcla, Entrada, Salida, mutes y sus volúmenes, además del Retraso. Los de dentro del plugin y los del hardware se abren con Mezcla 100 %, Entrada y Salida a 0 dB,
  sin mutes y volúmenes a 0 dB. Los `.thehole` antiguos, que no los llevan, se abren con esos mismos valores.
- **Candados** en Mezcla, Entrada y Salida: cerrado, ese mando no cambia al elegir otro preset, ni cuenta como cambio (sin asterisco). Se guardan con el proyecto, no con el preset.
- **Onda Cuadrada** en el Autopan (propia: el hardware no la tiene). Salta de lado con un fundido de 5 ms, cuando el seno pasa por la mitad.
- «Plancha cortada»: Attack de 2 ms, para quitar el clic al abrir el gate.

## Versión 0.8.2 (20/12/2026): más tiempos medidos
Seis tomas nuevas del usuario (presets 18, 19, 27, 43, 64 y 85), con la pista de siempre y solo reverb.
- **Spread 1,4 y 1,3** de Hall (y del Plate, que usa la mitad): los doce difusores de cada uno, medidos con el 19 y el 27. El 19 pasa de no parecerse a −28,6 dB; el 27, a −20 dB.
  Arregla también 23, 29, 32, 33, 87, 89, 51, 52, 56 y 97 en su parte de Spread.
- **Size 0,9 del Hall** (posición 19): las cuatro líneas, medidas con el 18. Pasa de −6 a −19 dB.
- La tabla de tiempos tiene ahora 18 posiciones (se añaden la 9, 12, 17, 19 y 23).
- **Sin cerrar:** el 85 (Size y Spread 0,7) y el 43 (Room, Size 1,2 y Spread 0,9) encajan en sus primeros ecos, pero no en el resto de la cola: algo más cambia ahí (volumen de cada eco o
  fuerza de los difusores con colas muy cortas). Se dejan calculados. El 64 ya coincidía (−24,7 dB): Size 1,6 del Gate no necesitaba cambios.
- Visto de paso: con un ecualizador encendido, el hardware retrasa todo una palabra (0,025 ms). No se imita: no se oye.

## Versión 0.8.1 (20/12/2026): Autopan completo, cierre del gate y Spread 1,1 del Plate
Medido con seis tomas del usuario (preset 63 y cinco del 69).
- **Autopan:** ondas Especial 1 (t²) y Especial 2 (t·(2 − t)), con t = triángulo de 0 a 1. **Disparo** (Trigger, Trigger Threshold, LFO Step, LFO Start): el barrido espera en LFO Start y, al llegar al umbral,
  avanza LFO Step grados a la velocidad de LFO Freq; si la señal sigue por encima, encadena otro tramo. Un solo lado cuenta la mitad. Error frente a las tomas: −32 dB. Falta solo el disparo por nota MIDI.
- **Gate de los efectos, corregido:** cierra en **Threshold − Hysteresis** (antes, Hysteresis²/Threshold), y el nivel que oye cae 95 dB por segundo, sin sostener. Medido en el 63: 0,0716 frente a 0,0711 calculado.
  En golpes cortos acierta a 5 ms; en tonos de 1 s el hardware tarda hasta 60 ms más, sin explicar.
- **Los disparos "Entrada" oyen lo que sale del efecto y del ecualizador de antes**, no la entrada limpia. En el 63, que lleva exciter, se abre antes con agudos.
- **Plate a Spread 1,1:** los difusores de entrada de la derecha son 683 y 1297 (estaban calculados). El lado derecho del 63 pasa de −13 a unos −32 dB.
- La duda de 1,5 dB con que abre el gate era la ganancia de la conexión del usuario: coincide en los dos puntos medidos del 63.
- **Plancha cortada** (preset propio): Threshold 4 % e Hysteresis 0, para que se abra también con batería floja, y volumen recalculado (sonaba 3,6 dB de más). Los 50 vuelven a estar a ±1 dB.

## Versión 0.8.0 (20/12/2026): 50 presets propios y guardar los del usuario
- **50 presets de The Hole** (`Source/dsp/Presets.h`), en siete familias: Salas, Halls, Plates, Golpes, Gigantes, Turbo y Movimiento. Valores y nombres inventados por Claude; ajustados midiendo (volumen, duración
  por zonas, color, parecido entre lados), no de oído. Todos suenan igual de fuertes con batería y acordes, con 1 dB de margen. Los tres halls medidos siguen y suenan entre 2 y 6 dB más fuertes.
- **Presets del usuario:** un archivo `.thehole` por preset en `Documentos/The Hole/Presets`. Guardar, Guardar como, cambiar el nombre y borrar (a la papelera). No llevan Mezcla, Entrada, Salida, mutes ni sus volúmenes.
- Flechas para pasar de uno a otro y un asterisco cuando se ha movido algo. "Abrir SysEx…" está ahora en el menú "Más…".

## Versión 0.7.2 (20/12/2026): volumen de reflexiones y de cola
- Un volumen al lado de cada mute, de −inf a +12 dB, con el mismo reparto que los mutes. Pedido por el usuario. A 0 dB no cambia nada. Tampoco cambia con el preset.
- El usuario da por buenos los mutes y el turbo (Delay 1 que alimenta a un Plate en Doble).

## Versión 0.7.1 (20/12/2026): Entrada
- **Entrada** (−24 a +24 dB): sube lo que va a la reverb sin tocar el original. Equivale al envío al hardware. El usuario avisó de que el 63 no sonaba: su gate no se abre si los picos no pasan de unos −10 dB. No es parte del preset.
- El panel del Gate muestra si está abierto y cuánto le llega, en la misma escala que Threshold.
- El usuario compara con el hardware y dice que suenan "prácticamente igual".

## Versión 0.7.0 (20/12/2026): los efectos de antes y después
Medidos con catorce tomas del usuario (presets 66, 69, 75, 90, 93, 95, 96 y 98). Motor en `Fx.h`. Suenan los 100 de fábrica; 93, 96 y 98, que son solo efectos, se abren como Early Reflection sin ecos y con Direct al 100 %.
- **Exciter:** no distorsiona, es lineal. Por debajo de unos 3 kHz solo gira la fase; por encima, nivel = 1,505 + 1,717 × mando (de −1 a 1) con la fase invertida, y media de dos muestras seguidas. A 0 no toca nada.
  Medido a −100, +10, +25, +37 y +100 %. El mono lleva además un segundo PEQ y sale una muestra más tarde.
- **Phaser:** cuatro pasa-todos iguales de tres muestras y una muestra en la vuelta. LFO en triángulo sobre el coeficiente: −(1 − Limit + Depth × triángulo).
- **Flanger:** una sola línea de 64 palabras para los dos lados, lectura lineal, con el mismo recorrido: 64 × (1 − Limit + Depth × triángulo).
- **Gate:** Release es lo que tarda en bajar 20 dB. Sostiene 80 ms y cierra bastante por debajo de Hysteresis (se usa Hysteresis²/Threshold). Attack, sin medir.
- **Autopan:** cada entrada cruza entera al otro lado y vuelve; Phase invierte lo que cruza. Ondas: seno y triángulo. Faltan las dos especiales y el disparo, que ningún preset de fábrica usa.
- **Ecualizador corregido:** subir y bajar son curvas inversas, en las tres bandas; medido de −12 a +10 dB. Cambia un poco el sonido de lo que suba graves o agudos. Ahora puede ir distinto en cada lado (ocho presets lo usan).
- **Delay 1:** los filtros están a la entrada de la línea, así que el primer eco también los lleva. **Plate mono:** el último eco del centro falta ya a Size 0,8.
- **Output Level** (nuevo): se lee de los presets; muchos bajan 6 dB aquí. Con él, el nivel del plugin coincide con las tomas en ±0,2 dB.
- Error frente a las tomas: gate −37 dB, autopan −32, delays de −27 a −37, phaser, flanger y exciter de −19 a −28 (ahí cuenta también acertar la posición del barrido).
- **Sin medir:** Attack del gate y si los dos lados del phaser barren juntos (se supone que sí).

## Versión 0.6.1 (20/12/2026): solo textos
- Quitado el nombre del hardware de la pantalla, los avisos, los comentarios del código, el README y este archivo. **Norma del usuario: no volver a ponerlo**; aquí se dice "el hardware".
- Los tres presets de fábrica y sus nombres se quedan durante el desarrollo, por decisión del usuario. Cambiarlos por propios antes de vender o repartir el plugin.
- El sonido no cambia.

## Versión 0.6.0 (20/12/2026): Early Reflection y dobles. Ya están todos los tipos de reverb del hardware
- **Early Reflection:** 48 ecos por lado, sin cola, con Predelay, paso de CH1 a CH2 y sonido directo. Error frente a la toma del 5: de −35 a −37 dB.
- **Dobles:** dos reverbs mono a la vez (Plate, Gate, Early Reflection, Delay 1 o Delay 2 en cada hueco). La entrada izquierda va a la 1 y la derecha, a la 2; la 1 puede alimentar además
  a la 2. Medidos con los presets 6, 7, 76 y 82: de −29 a −38 dB. Motor en `Mono.h`.
  - **Plate mono:** tres líneas (LA a la izquierda, LB a la derecha, RB al centro), cada una vuelve a sí misma. Difusores de entrada del lado izquierdo. El último eco de RB falta cuando no cabe.
  - **Gate mono:** las listas L y R del Gate, con 14 ecos más el final, y una sola cadena de Spread por lado.
  - **Delay 1:** una línea, dos salidas por lado y vuelta con PEQ, graves y agudos. **Delay 2:** un predelay con su vuelta, y un delay por lado.
- **Cruce de la entrada** (Input Pan del hardware), en todos los tipos: 50 y 50 la convierte en mono. Con él se lee también el nivel de entrada.
- Los tiempos viven ahora en `Tables.h`, con las posiciones 6, 8 y 21 nuevas (en parte). Al cambiar de tipo, fundido de 5 ms.
- Las listas de ecos se guardan con el proyecto, pero no son parámetros del DAW (son 94 ecos por lado).
- Mutes: Reflexiones calla los ecos sueltos, los Delay, las Early Reflections y el sonido directo; Cola, los Plate y los Gate. Solo callan lo que sale: la reverb 1 sigue alimentando a la 2.
- Con los 100 de fábrica suenan 97. Los otros tres (93, 96 y 98) son solo efectos.
- **Sin medir:** los filtros de la vuelta de los Delay (se usan los mismos shelving y la misma campana del ecualizador), Center Phase invertida (se invierte en la derecha), Early Reflection mono,
  CH1 a CH2, Direct Level y el paso a la 2 con niveles distintos de 100 %. En los Delay, lo que vuelve se limita para que nunca crezca; el hardware quizá lo permita.

## Versión 0.5.0 (19/12/2026): Gate, mutes y tabla de tiempos única
- **Gate**, sacado de diez tomas del usuario. No tiene nada que vuelva: son tres reverbs cortas (izquierda, derecha y centro), cada una una lista fija de 18 ecos más uno
  final en el Gate Time, y luego la caja Spread. Error en los cuatro recorridos: de −32 a −39 dB. Early Ref. va directa a la salida.
  - Envelope: las lineales bajan a cero en el Envelope Time y las exponenciales, 60 dB. En las 1 todos los ecos llevan la misma fase; en las 2 alternan. Al revés: los mismos volúmenes en orden contrario.
  - Release Form cambia los coeficientes de Spread (medido a 10, 50 y 100).
- **Dos mutes: Reflexiones y Cola.** No tocan niveles, fundido de 10 ms, no cambian al elegir preset y se guardan con el proyecto. La cola sigue sonando por dentro.
  En Gate, Cola calla las tres reverbs cortas y Reflexiones, la Early Ref. El 2nd Early Ref. tiene ahora su propia caja Spread, igual que la de la cola, para poder separarlos.
- **Hall, Room, Plate y Gate comparten una sola tabla de tiempos** (`Hall.h`, posiciones 5 a 25): Room usa de la 5 a la 15; Hall y Plate, de la 15 a la 25; Gate, todas.
  Medidas: 5, 7, 10, 15, 16 (en parte), 18, 20, 22, 24 y 25. Con eso Size 0,5, 1,2 y 1,4 ya son exactos, y Spread de Room, también a 1,5, 1,8, 2,0, 2,2 y 2,5.
- **Los coeficientes de Spread siguen a la duración** también en Hall, Room y Plate. Mejora a casi todos: Recital, de −33 a −37 dB de media; Standard Large, de −27,5 a −30,7.
- **Plate** confirmado con tres tomas nuevas (47, 59 y 86): de −25 a −32 dB. El 2nd Predelay se salta el Spread de entrada y los dos Cross Predelay no cruzan, como se suponía.
- Con los 100 de fábrica suenan 70: 28 Hall, 14 Room, 22 Plate y 6 Gate.
- **Sin medir:** las demás posiciones de la tabla; Predelay 2 del Gate (se supone como el 1); a qué distancia del final deja de sonar el último eco del Gate (entre 180 y 340 palabras; se usa 256);
  coeficientes de Spread con duraciones por debajo del paso 13 del panel o por encima del 31. El exciter, aún sin hacer: lo llevan los Gate 4, 67 y 68 (y 64, en mono). El 64, el 65 y el 66 usan además el efecto gate.

## Versión 0.4.0 (19/12/2026): Plate
- Sacado de una sola toma del usuario, Gold-foil plate (3), con los valores del hardware. Error en los cuatro recorridos: entre −30 y −35 dB. Tono plano (±0,5 dB).
- **En qué se diferencia del Hall:** seis líneas en vez de cuatro (las dos nuevas, LC y RC, vuelven a su propio lado); un Spread también a la entrada, con solo dos
  difusores; el Spread de salida es una sola cadena por lado; sin Rotate Bass. Pesos de las salidas y duración, como en el Hall.
- **Ecos nuevos:** Early Ref. 3, 2nd Predelay y 2nd Cross Predelay. Los dos últimos entran en la cola sin pasar por Spread. En la toma, el Cross Early Ref. sale por su mismo lado.
- **Sin medir:** Size y Spread distintos de 1,0 (cuatro líneas y la salida usan la tabla del Hall; lo demás, proporcional), Predelay 2, 2nd Predelay y los dos Cross Predelay
  (recorrido según el esquema del manual; se supone que no cruzan, como en el Hall).
- La tabla de ecos cambia de filas según el tipo. Con los 100 de fábrica suenan 64: 28 Hall, 14 Room y 22 Plate.

## Versión 0.3.0 (18/12/2026, noche): Room y ecualizador de antes
- **Room** usa la misma arquitectura que Hall (cuatro líneas con seis salidas, cadena de difusores) con tiempos más cortos. Sacado de dos tomas del usuario
  con valores conocidos: Studio ambience for drum (2) y Nemo's submarine (45). Error: 45, unos −27 dB; 2, entre −23 y −25. Tono plano (±0,5 dB).
- **Tablas medidas de Room:** Size 0,7 y 1,0; Spread 0,5 y 1,0. Lo demás se calcula; **Spread por encima de 1,0 y Size 0,5 o más de 1,0 son los menos seguros**.
- **Peso de las seis salidas:** depende solo de cuánto vuelve en cada vuelta, con la misma tabla para Hall y Room (cinco puntos medidos). Recital mejora a −34 dB.
- **Ecualizador antes de la reverb** (Pre EQ). Lee el "stereo EQ" y el ecualizador del "exciter + EQ"; el exciter en sí no está hecho, y se avisa si un preset lo usa.
- Con los 100 de fábrica suenan 42: 28 Hall y 14 Room.

## Versión 0.2.0 (18/12/2026, noche): valores exactos del hardware
El usuario aportó el contenido de la memoria interna de su hardware, donde están los 100 presets de fábrica con sus números. Solo se han leído
los datos de los presets; el programa interno no se ha analizado ni copiado. **Ni ese archivo ni el volcado de los 100 presets se suben a este repositorio** (es público).
- El usuario tiene el archivo con los 100 presets de fábrica, para "Abrir SysEx…": 28 de tipo Hall. El plugin guarda una copia del último SysEx abierto en
  `Documentos/The Hole/SysEx` y lo vuelve a cargar solo.
- Los mandos usan ya la escala del panel del hardware. Con los valores del hardware, sin retoques: Brilliant −35,9 dB, Classical −35, Recital −27,5,
  Standard Large −29,6, y las cinco tomas de Size, Spread y Presence, unos −30.
- Corregidos: Reverb Time de Standard Large es 2,4 s y el de Classical 2,0. **En el Hall, el Cross Predelay no cruza**: alimenta la cola de su lado.
- Tabla exacta de Size y Spread a 0,8 (de Recital Hall). Medidas: 0,5, 0,8, 1,0 y 1,5. Las demás se calculan.
- El realce de graves solo está en tres de las cuatro líneas; la cuarta lleva un nivel fijo en su lugar.

## Versión 0.1.1 (18/12/2026): Size, Spread y Presence medidos
Con cinco tomas del usuario desde Standard Large Hall (la toma `Size_0_5_04` era en realidad Size 1,5; la buena de 0,5 es la `_03`):
- **Size y Spread tienen una tabla de tiempos por valor**, no una escala: 0,5 equivale a ×0,65 y 1,5 a ×1,53. Exactas las de 0,5, 1,0 y 1,5 (`Hall.h`);
  en los valores intermedios se calcula (9 % por cada 0,1, al número primo más cercano), sin medir.
- **Size cambia también la duración real:** lo que se pierde en cada vuelta es fijo. Reverb Time 3 s: a Size 0,5 dura 1,95 s; a 1,5, 4,57 s.
- **Presence:** un polo simple, confirmado a 0,5 y 0,8.
- Error frente a las tomas: entre −28,8 y −29,7 dB en las cinco, con tono plano (±0,2 dB de 40 Hz a 8 kHz).

## Versión 0.1.0: algoritmo Hall
- **Motor** (`Source/dsp`, sin JUCE): trabaja a 40 kHz como el hardware, dentro de proyectos a cualquier frecuencia. El original sale sin retraso;
  la reverb lleva los 2,807 ms fijos medidos en el hardware. Tiempos exactos a la muestra (1 palabra = 0,025 ms).
- **Comparado con las grabaciones** (los cuatro recorridos entre lados): Brilliant −33,5 dB, Standard Large −29, Classical −33.
  Tono plano: ±0,1 dB de 200 Hz a 5 kHz y ±0,15 de 30 Hz a 10 kHz, usando solo mandos del hardware.
- **Presets:** tres halls de fábrica. Brilliant, con los valores del manual. Desde la 0.2.0, los tres con los del hardware.
- **SysEx:** botón "Abrir SysEx…". Lee volcados completos (19h) y sueltos (1Ch–1Eh). Con el archivo del usuario: 50 presets, 16 de tipo Hall.
  Los demás salen atenuados. Avisa si el preset llevaba otro efecto (phaser, flanger…) que aún no existe aquí.
  El archivo no se guarda con el proyecto: solo los ajustes del preset elegido. No subir aquí volcados de presets de terceros.

## Provisional, por confirmar con tomas nuevas
- **Size y Spread a 0,6, 0,7 y 1,3 (Size), 0,6, 0,7 y 0,9 (Spread):** calculados, sin medir.
- **Rotate Bass:** escala sacada de +0,5, +0,6 y +2,0 dB. Valores negativos o altos, sin comprobar.
- **Pesos de las seis salidas de cada línea:** medidos a 2,0 y 2,4 s; en medio se interpola y fuera se mantienen.
- **Cross Early Ref.:** cruza de verdad (comprobado en Nemo, de tipo Room); el valor de cada canal es lo que sale por él.

## Lo siguiente
1. Que el usuario siga probando los efectos.
2. Ideas apuntadas por el usuario en el proyecto de Claude (`claude/the-hole-relevo.md`). Siguiente del orden: SP2016.  No empezar hasta que las pida.
3. Aspecto definitivo. Ajustar los 50 presets con lo que diga el usuario de oído.
- **Pro Tools:** solo carga plugins AAX, y la versión normal exige además firma de PACE. Esta versión no lleva AAX.

## Pruebas
`tests/engine_test.cpp` (ecos en su sitio, cruces, duración, extremos, chasquidos, SysEx), `tests/smoke.cpp` (plugin completo, ratón y capturas) y pluginval nivel 5, en cada subida.

## Versión 0.13.0 (21/12/2026): Muelle
Tipo nuevo, propio (`Source/dsp/Spring.h`), medido con cinco tomas de una unidad de muelles del usuario (tres muelles por lado; mandos Input, Dry y Reverb).
- **Cómo es:** Empuje → techo → filtros del transductor (paso alto 230 Hz, paso bajo hacia 7,6 kHz) → retraso de 23,7 ms (primer golpe, limpio, igual en todas las frecuencias)
  → tres muelles en paralelo, con vueltas de 26,8, 30,4 y 34,2 ms (el lado R, algo distintas a propósito) y 25 difusores estirados en cada vuelta: los agudos llegan algo más tarde
  en cada rebote (medido: unos 6 ms más tarde a 3,5 kHz que a 800 Hz en el primer rebote). Los tres se mezclan entre sí sin perder nada, para que los rebotes se espesen.
- **Medido y comprobado:** primer golpe 23,7 ms; primeros rebotes entre 52 y 66 ms; cola de unos 2,7 s de 250 Hz a 2 kHz, más corta en agudos; espectro del golpe y de la cola a ±2 dB
  entre 200 Hz y 5 kHz.
- **Empuje** (1 a 10, como el Input de la unidad): cada número sube unos 3,9 dB. Al apretar, la unidad **no recorta en seco**: sujeta el nivel (techo fijo) y da pocos armónicos
  (−15 a −24 dB aun muy apretada). Se imita con un limitador rápido (1 ms, suelta en 150 ms) y un redondeo suave. Con la rampa y los tonos de la pista de efectos: compresión y
  armónicos a 2-3 dB de la unidad. El volumen sube con el Empuje, como en la unidad: referencia en el 4.
- **Duración** (0,5 a 10 s, de salida 2,7) y **Brillo** (−100 a +100 %): extras, de salida los de la unidad.
- Mute Reflexiones = el primer golpe; Mute Cola = los rebotes. Funcionan COLOR, Movimiento, Feedback (se sostiene hacia el 85 %), Shimmer (se sostiene al 100 %), Infinite y Freeze.
- No imitado: el sonido seco que se cuela en el lado R y el cruce entre lados (averías de la unidad, decisión del usuario) y unos silbidos agudos tardíos (de 4 a 7 kHz, hacia 1-2 s, a −30 dB).
- Seis presets en la familia **Muelles**: tal cual, limpio, apretado, oscuro, largo y dub. Botón «Muelle» junto a los demás tipos.

## Versión 0.12.1

- **Shimmer más suave en la mitad del recorrido.** Con colas largas se notaba cargado ya al 40-50 %. Ahora el mando sigue una curva: lo que antes daba el 20 % lo da hacia el 45 %, el 70 % se parece al antiguo 50 %, y el 100 % queda igual (se sostiene). Medido con Marea, Horizonte de sucesos y Planeta hueco.


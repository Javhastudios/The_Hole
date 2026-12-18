# Estado de The Hole

> Para retomar en una conversación nueva: "lee el ESTADO.md de the_hole".
> Actualizado: 18/12/2026. Medidas e historia: proyecto de Claude "Javhastudios Plugins", `claude/reverb-dos-salas.md` y `claude/r7-hall-referencia.md`.

## Plan (decidido por el usuario)
1. Un plugin que funcione como la Sony DPS-R7, **con todos sus controles**. 2. Después, una versión simplificada. No recortar mandos en la primera.

## Versión 0.1.0: algoritmo Hall
- **Motor** (`Source/dsp`, sin JUCE): trabaja a 40 kHz como la máquina, dentro de proyectos a cualquier frecuencia. El original sale sin retraso;
  la reverb lleva los 2,807 ms fijos medidos en la R7. Tiempos exactos a la muestra (1 palabra = 0,025 ms).
- **Comparado con las grabaciones** (los cuatro recorridos entre lados): Brilliant −33,5 dB, Standard Large −29, Classical −33.
  Tono plano: ±0,1 dB de 200 Hz a 5 kHz y ±0,15 de 30 Hz a 10 kHz, usando solo mandos de la R7.
- **Presets:** tres halls de fábrica. Brilliant, con los valores del manual. Standard Large y Classical, deducidos: los tiempos son exactos, pero
  sus niveles de Predelay (75 % y 50/20 %) guardan solo la proporción medida entre ellos; el valor absoluto es estimado.
- **SysEx:** botón "Abrir SysEx…". Lee volcados completos (19h) y sueltos (1Ch–1Eh). Con el archivo del usuario: 50 presets, 16 de tipo Hall.
  Los demás salen atenuados. Avisa si el preset llevaba otro efecto (phaser, flanger…) que aún no existe aquí.
  El archivo no se guarda con el proyecto: solo los ajustes del preset elegido. No subir aquí presets de Sony ni de terceros.

## Provisional, por confirmar con tomas nuevas
- **Size y Spread:** se supone que escalan todos los tiempos de su caja. Sin comprobar. Las tomas son a 1,0.
- **Presence:** un polo simple; encaja con Standard Large y Classical a 0,8 (valor deducido, no leído en la máquina).
- **Rotate Bass:** escala sacada de tres puntos (+0,6 y unos +2,3 dB). Valores negativos o altos, sin comprobar.
- **Pesos de las seis salidas de cada línea:** medidos a 2,0–2,35 s y a 3,0 s; en medio se interpola y fuera se mantienen.
- **Cross Predelay y Cross Early Ref.:** según el diagrama del manual; sin medir. El ajuste de cada lado es lo que le llega desde el otro.
- El ecualizador de la R7 tiene valores separados por lado; aquí son comunes (se lee el del izquierdo).

## Lo siguiente
1. Tomas pedidas al usuario desde Standard Large Hall: Size 0,5 y 1,5; Spread 0,5 y 1,5; Presence 0,5.
2. Room (¿Recital Hall?), Plate, Gate, Early Reflection, Delay 1 y 2. Hay tomas de varios.
3. Efectos de antes y después. 4. Presets propios y aspecto definitivo.
- **Pro Tools:** solo carga plugins AAX, y la versión normal exige además firma de PACE. Esta versión no lleva AAX.

## Pruebas
`tests/engine_test.cpp` (ecos en su sitio, cruces, duración, extremos, chasquidos, SysEx), `tests/smoke.cpp` (plugin completo, ratón y capturas) y pluginval nivel 5, en cada subida.

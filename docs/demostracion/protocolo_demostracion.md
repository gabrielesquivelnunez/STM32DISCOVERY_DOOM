# Protocolo de demostración y experimentos

Cada objetivo específico de la propuesta tiene un experimento que lo comprueba en vivo, un criterio de aceptación y una tabla para anotar el resultado. Las mismas tablas alimentan la sección de *Resultados experimentales* del informe.

**Preparación (antes de la demostración):**
- Dos firmwares compilados y guardados con nombre:
  ```bash
  tools/compilar.sh && cp build_cli/STM32DISCOVERY_DOOM.elf ~/fw_juego.elf
  EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1" tools/compilar.sh && cp build_cli/STM32DISCOVERY_DOOM.elf ~/fw_medicion.elf
  EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1 -DHWJ_FILTER_SIZE=1" tools/compilar.sh && cp build_cli/STM32DISCOVERY_DOOM.elf ~/fw_sin_filtro.elf
  ```
- Para grabar cualquiera: `openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program ~/fw_juego.elf verify reset exit"`
- Terminal con `picocom -b 115200 /dev/ttyACM0` abierta y visible para el profesor.
- Memoria USB de respaldo y joystick de repuesto a mano.

---

## E1. El DOOM base corre en la tarjeta (objetivo 1)

**Procedimiento:** con `fw_juego.elf`, presionar RESET con la memoria USB conectada.
**Criterio:** los LEDs pasan de rojo+verde a solo verde y el juego llega al menú principal.

| Resultado | Observación |
|---|---|
| ☐ Cumple | |

## E2. Conexión eléctrica y calibración (objetivo 2)

**Procedimiento:** mostrar el cableado (3V, GND, PA5, PC3, PC8). Presionar RESET sin tocar el joystick y leer la línea `[HWJ] init`.
**Criterio:** centros dentro de 1500–2600 y sin `AVISO`. Medir con multímetro unos 3,3 V entre +5V y GND del módulo.

| Prueba | Centro X | Centro Y | V módulo | Cumple |
|---|---|---|---|---|
| Arranque 1 | | | | ☐ |
| Arranque 2 | | | | ☐ |
| Arranque 3 | | | | ☐ |

**Prueba de robustez:** desconectar VRx y presionar RESET. Debe aparecer `EJES DESACTIVADOS` y el jugador no debe moverse.

| Resultado | ☐ Cumple |
|---|---|

## E3. Estabilidad en reposo: zona muerta y filtro (objetivo 3)

**Procedimiento:** con `fw_juego.elf` (`HWJ_DEBUG=1`), dejar el joystick en reposo durante 60 s mirando el serial.
**Criterio:** `dir ----` durante todo el intervalo, y el desplazamiento en reposo (`off`) siempre menor que la zona muerta (500).

| Eje | `off` mínimo | `off` máximo | ¿Alguna dirección falsa? |
|---|---|---|---|
| X | | | ☐ No |
| Y | | | ☐ No |

## E4. Rango y dirección de cada eje (objetivos 2 y 3)

**Procedimiento:** llevar el joystick a cada tope y anotar el valor crudo (`raw`) y la dirección.

| Posición | raw X | raw Y | dir esperada | dir obtenida |
|---|---|---|---|---|
| Adelante | | | U | |
| Atrás | | | D | |
| Izquierda | | | L | |
| Derecha | | | R | |

## E5. Antirrebote del botón (objetivo 3)

**Procedimiento:** con `fw_juego.elf`, en el juego y con al menos 3 armas, presionar el botón del joystick 20 veces.
**Criterio:** cada pulsación cambia exactamente un arma; no se salta ninguna por rebote.

| Pulsaciones | Cambios de arma | Cumple |
|---|---|---|
| 20 | | ☐ |

## E6. Mapeo de controles (objetivo 4)

| Acción | Control | Funciona |
|---|---|---|
| Avanzar / retroceder | Joystick Y | ☐ |
| Girar izquierda / derecha | Joystick X | ☐ |
| Proporcionalidad (poca inclinación = giro lento) | Joystick X | ☐ |
| Cambiar arma | Botón del joystick | ☐ |
| Disparar | Botón azul | ☐ |
| Navegar el menú | Joystick | ☐ |
| Aceptar en el menú | Botón del joystick / botón azul | ☐ |
| Abrir menú (Escape) | Táctil, esquina superior izquierda | ☐ |
| Usar / abrir puertas | Táctil, centro | ☐ |

## E7. Cuadros por segundo (objetivo 5)

**Procedimiento:** con `fw_medicion.elf`, jugar 60 s en E1M1 y anotar las líneas `[MED] fps`.

| Escena | FPS mín | FPS máx | FPS promedio |
|---|---|---|---|
| Menú / demo | | | |
| E1M1 jugando | | | |
| Con `HWJ_DEBUG=1` (referencia) | | | ≈ 21 |

## E8. Latencia del botón (objetivo 5)

**Procedimiento:** con `fw_medicion.elf`, presionar el botón del joystick 30 veces separadas (en el juego). El firmware imprime cada medición y el acumulado.
**Medición:** desde el flanco físico (EXTI en PC8, contador DWT) hasta que `DG_GetKey()` entrega el evento al motor. Incluye el antirrebote de 20 ms y la espera al siguiente cuadro.
**Criterio de jugabilidad:** latencia promedio menor que unos 100 ms. A esto se suma, como máximo, un cuadro de dibujo (1/FPS).

| n | Mínimo (ms) | Máximo (ms) | Promedio (ms) |
|---|---|---|---|
| 30 | | | |

**Validación independiente (opcional, con osciloscopio):** canal 1 en PC8 (flanco al presionar). Sirve para confirmar el ancho y los rebotes del pulsador.

## E9. Retraso del filtro: con y sin filtro (objetivo 5)

**Procedimiento:** con `fw_medicion.elf` (filtro de 8) y luego `fw_sin_filtro.elf` (filtro de 1), llevar el joystick de reposo al tope 20 veces por eje y anotar las líneas `[MED] eje`.

| Filtro | Retraso promedio (ms) | Cuadros promedio | Direcciones falsas en reposo (E3) |
|---|---|---|---|
| 8 muestras | | | |
| 1 muestra (sin filtro) | | | |

**Resultado teórico esperado:** con un empuje al tope (desplazamiento ≈ 2047) y zona muerta de 500, el filtro de 8 necesita ⌈500·8/2047⌉ = 2 cuadros, es decir 2/FPS ≈ 95 ms a 21 FPS. Sin filtro reacciona en el mismo cuadro. A cambio, sin filtro un pico aislado de ruido sí puede producir una dirección falsa.

---

## Pruebas adicionales que podría pedir el profesor

| Pedido | Cómo responder |
|---|---|
| "Cambie la zona muerta" | `EXTRA_CFLAGS="-DHWJ_DEADZONE_DEFAULT=200" tools/compilar.sh`, grabar y mostrar E3 |
| "Quite el filtro" | Grabar `fw_sin_filtro.elf` y mostrar E9 |
| "Más o menos sensible" | `-DHWJ_TURN_MAX=300` o `600` |
| "Desconecte el joystick" | Prueba de robustez de E2 |
| "Muestre los valores crudos" | `fw_juego.elf` con picocom (`HWJ_DEBUG=1`) |

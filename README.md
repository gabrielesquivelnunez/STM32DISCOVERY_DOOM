# DOOM con joystick físico en la STM32F429I-Discovery

Proyecto final del curso **IE-0624 Laboratorio de Microcontroladores**, Escuela de Ingeniería Eléctrica, Universidad de Costa Rica, II ciclo 2026. **Grupo 10.**

| Integrante | Carné |
|---|---|
| Gabriel Esquivel Núñez | C22799 |
| Sheyla Miller Segura | C34919 |

Se agrega un **joystick analógico físico (módulo KY-023)** al port de DOOM para la tarjeta STM32F429I-DISC1 hecho por [bane9](https://github.com/bane9/STM32DISCOVERY_DOOM), que se basa en [doomgeneric](https://github.com/ozkl/doomgeneric). El port original solo se controla con la pantalla táctil y el botón azul. Este proyecto:

- lee los dos ejes del joystick con el **ADC1**, programado directamente por registros;
- estabiliza la lectura con un **filtro de promedio móvil con buffer circular** y una **zona muerta** regulable;
- lee el botón por GPIO con **antirrebote**;
- convierte la inclinación en **movimiento proporcional** dentro del juego (poca inclinación = movimiento lento);
- incluye un **modo de medición** de cuadros por segundo, latencia del botón y retraso del filtro.

El README original del port se conserva en [README_original.md](README_original.md).

---

## 1. Material necesario

| Elemento | Detalle |
|---|---|
| Tarjeta | STM32F429I-DISC1 (placa MB1075), con ST-LINK integrado |
| Joystick | Módulo KY-023 (2 ejes analógicos y botón) |
| Cables | 5 cables Dupont hembra-hembra de ~20 cm |
| Memoria USB | FAT32, con `doom.wad` en la raíz |
| Adaptador OTG | Micro-USB macho a USB-A hembra (para conectar la memoria USB a la tarjeta) |
| Cable mini-USB | Para el ST-LINK (programación, alimentación y consola serial) |

**Software (Ubuntu 24.04):**
```bash
sudo apt install gcc-arm-none-eabi openocd stlink-tools picocom
sudo usermod -aG dialout $USER     # para usar el puerto serial (cerrar sesión y volver a entrar)
```
Opcional: STM32CubeIDE. El proyecto sigue siendo un proyecto válido de CubeIDE.

**WAD shareware (gratuito):**
```bash
sudo apt install doom-wad-shareware
cp /usr/share/games/doom/doom1.wad /media/$USER/<MEMORIA_USB>/doom.wad
```
El firmware busca `doom.wad`; el nombre se cambia en `Core/Src/main.c`, línea 158.

---

## 2. Conexión del joystick

**Haga la conexión con la tarjeta desconectada de todo USB.**

| Joystick KY-023 | Tarjeta | Cabecera | Configuración en el firmware |
|---|---|---|---|
| +5V | **3V** | P2 | Alimentar a **3,3 V, nunca a 5 V** |
| GND | GND | P2 | Referencia |
| VRx | **PA5** | P2, columna interior | ADC1_IN5, modo analógico |
| VRy | **PC3** | P2, columna interior | ADC1_IN13, modo analógico |
| SW | **PC8** | P1, columna exterior | Entrada con pull-up interno, activa en bajo |

Diagrama: [docs/diseno/conexion.svg](docs/diseno/conexion.svg). Detalles eléctricos: [docs/diseno/conexion.md](docs/diseno/conexion.md).

---

## 3. Compilación

### Opción A: terminal (sin CubeIDE)
```bash
tools/compilar.sh
```
Genera `build_cli/STM32DISCOVERY_DOOM.elf` y `.bin`. Para pasar opciones al compilador:
```bash
EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1" tools/compilar.sh   # modo de medición
```

### Opción B: STM32CubeIDE
File → Open Projects from File System → seleccionar esta carpeta → Build (configuración `Debug` o `Release`). Los archivos nuevos de `VirtualJoystick/` ya forman parte del proyecto.

---

## 4. Instalación (grabar el firmware)

1. Conectar el **mini-USB de arriba (ST-LINK)** a la computadora.
2. Comprobar la conexión:
   ```bash
   st-info --probe          # debe mostrar dev-type: STM32F42x_F43x
   ```
3. Grabar:
   ```bash
   openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
     -c "program build_cli/STM32DISCOVERY_DOOM.elf verify reset exit"
   ```
   Debe terminar en `** Verified OK **`. El firmware queda guardado en la flash.

`build/STM32DISCOVERY_DOOM.bin` es el firmware **original** de bane9, sin el joystick.

---

## 5. Uso

1. Poner la memoria USB en el **micro-USB de abajo (USB USER)** con el adaptador OTG.
2. Encender la tarjeta o presionar **RESET** (botón negro) **sin tocar el joystick**: durante unos 2 s se calibra el centro.
3. LEDs: rojo y verde = esperando la memoria USB; solo verde = juego corriendo; solo rojo = error.

### Controles

| Control | En el juego | En los menús |
|---|---|---|
| Joystick adelante / atrás | Avanzar / retroceder (proporcional) | Flecha arriba / abajo |
| Joystick izquierda / derecha | Girar (proporcional) | Flecha izquierda / derecha |
| Botón del joystick (presionar la palanca) | Siguiente arma | Enter |
| Botón azul de la tarjeta | Disparar | Enter |
| Pantalla táctil | Controles originales del port (ver [README_original.md](README_original.md)) | |

### Consola serial
```bash
picocom -b 115200 /dev/ttyACM0        # salir: Ctrl+A y luego Ctrl+X
```
Al arrancar se imprime `[HWJ] init: centro X=... Y=...`. Con `HWJ_DEBUG=1` (valor por defecto) se imprime cada 200 ms:
```
X raw/promedio/desplazamiento | Y raw/promedio/desplazamiento | SW botón | dir UDLR | fps
```
Si aparece `AVISO` o `[SIN EJES]`, la calibración falló (joystick desconectado o sin alimentación). Para no mover al jugador, los ejes se desactivan hasta el siguiente RESET.

---

## 6. Ajustes

Todos son macros en [VirtualJoystick/hw_joystick.h](VirtualJoystick/hw_joystick.h) y [VirtualJoystick/hwj_filter.h](VirtualJoystick/hwj_filter.h). También se pueden pasar con `EXTRA_CFLAGS="-DMACRO=valor"`.

| Macro | Valor | Efecto |
|---|---|---|
| `HWJ_DEADZONE_DEFAULT` | 500 | Zona muerta alrededor del centro (cuentas del ADC, 0–4095) |
| `HWJ_FILTER_SIZE` | 8 | Muestras del promedio móvil (1 = sin filtro) |
| `HWJ_TURN_MAX` | 400 | Velocidad máxima de giro (el teclado usa 640) |
| `HWJ_FORWARD_MAX` | 20 | Velocidad máxima de avance (el teclado usa 25) |
| `HWJ_FULL_SCALE` | 1800 | Desplazamiento donde se alcanza la velocidad máxima |
| `HWJ_INVERT_X` / `HWJ_INVERT_Y` | 0 / 1 | Invertir un eje según el montaje |
| `HWJ_DEBOUNCE_MS` | 20 | Antirrebote del botón |
| `HWJ_CALIB_SAMPLES` | 32 | Muestras para calibrar el centro |
| `HWJ_DEBUG` | 1 | Estado del joystick por serial cada 200 ms |
| `HWJ_MEASURE` | 0 | Modo de medición (ver abajo) |

---

## 7. Modo de medición

```bash
EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1" tools/compilar.sh                       # con filtro
EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1 -DHWJ_FILTER_SIZE=1" tools/compilar.sh    # sin filtro
```
Mensajes por serial:
- `[MED] fps` cada segundo.
- `[MED] boton`: latencia desde el flanco físico del botón hasta que el motor recibe el evento. El flanco lo captura una interrupción EXTI en PC8 y el tiempo se mide con el contador de ciclos DWT, a 168 MHz. Incluye el antirrebote de 20 ms. Muestra mínimo, máximo y promedio acumulados.
- `[MED] eje`: retraso que agrega el filtro, desde que la muestra cruda sale de la zona muerta hasta que la salida filtrada da dirección.

Protocolo de experimentos para la demostración: [docs/demostracion/protocolo_demostracion.md](docs/demostracion/protocolo_demostracion.md).

---

## 8. Archivos del proyecto

| Archivo | Cambio |
|---|---|
| `VirtualJoystick/hw_joystick.c/.h` | **Nuevo.** ADC1 por registros, calibración, botón con antirrebote, control proporcional, depuración y medición |
| `VirtualJoystick/hwj_filter.c/.h` | **Nuevo.** Promedio móvil con buffer circular y zona muerta (lógica pura) |
| `VirtualJoystick/virtual_joystick.c/.h` | Integra el joystick en la entrada existente; eventos `VJ_JOY_*` |
| `DOOM/doomgeneric_stm32discovery.c` | Traduce los eventos del joystick a teclas de DOOM |
| `DOOM/g_game.c` | Suma el movimiento proporcional en `G_BuildTiccmd()` |
| `tools/compilar.sh` | **Nuevo.** Compilación completa con `arm-none-eabi-gcc` |
| `tools/empaquetar_entrega.sh` | **Nuevo.** Genera `datos_II-2026_10.tar.gz` |
| `docs/` | **Nuevo.** Diseño eléctrico, informe (LaTeX IEEE), presentación (Beamer), protocolo de demostración |

---

## 9. Evidencia en video

- [Funcionamiento completo](https://youtu.be/mJQBWYou6Ts): controles, cambio de arma con el botón del joystick.
- [Funcionamiento desde cero](https://youtu.be/rCl1BN9R6Fk): flasheo, LEDs y arranque.
- [Menú con el joystick](https://youtu.be/pnj2j-WH0fg)

Capturas, fotos y logs de las pruebas: `docs/evidencia/`.

---

## 10. Créditos y licencia

- Port original para la STM32F429I-DISC1: Branislav ([bane9/STM32DISCOVERY_DOOM](https://github.com/bane9/STM32DISCOVERY_DOOM)).
- Motor: [doomgeneric](https://github.com/ozkl/doomgeneric), derivado de Chocolate Doom y del código fuente de DOOM de id Software.
- Licencia: **GPL-3.0** (ver [LICENSE](LICENSE)). Las modificaciones de este proyecto se distribuyen bajo la misma licencia.

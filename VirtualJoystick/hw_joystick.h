/*
 * hw_joystick.h
 *
 * Joystick fisico analogico (modulo KY-023) para DOOM en la STM32F429I-DISC1.
 *
 * Conexion:
 *   VCC ("+5V") -> 3V   (alimentar a 3,3 V, NUNCA a 5 V)
 *   GND         -> GND
 *   VRx         -> PA5  (ADC1_IN5)
 *   VRy         -> PC3  (ADC1_IN13)
 *   SW          -> PC8  (entrada con pull-up interno, activo en bajo)
 *
 * Proyecto IE-0624, Grupo 10. Licencia GPL-3.0.
 */

#ifndef HW_JOYSTICK_H_
#define HW_JOYSTICK_H_

#include <stdint.h>
#include <stdbool.h>

/* ---------------- Ajustes ---------------- */

/* Zona muerta alrededor del centro, en cuentas del ADC (0..4095).
 * Ajustar mirando el valor "off" en reposo por el serial. */
#ifndef HWJ_DEADZONE_DEFAULT
#define HWJ_DEADZONE_DEFAULT 500
#endif

/* Muestras para calibrar el centro al arrancar (no tocar el joystick). */
#ifndef HWJ_CALIB_SAMPLES
#define HWJ_CALIB_SAMPLES 32
#endif

/* Antirrebote del boton, en ms. */
#ifndef HWJ_DEBOUNCE_MS
#define HWJ_DEBOUNCE_MS 20
#endif

/* Invertir ejes segun como quede montado el modulo.
 * Convencion: X positivo = derecha, Y positivo = arriba (avanzar).
 * Con el modulo del grupo el eje Y salia al reves; X estaba bien. */
#ifndef HWJ_INVERT_X
#define HWJ_INVERT_X 0
#endif

#ifndef HWJ_INVERT_Y
#define HWJ_INVERT_Y 1
#endif

/* ---- Sensibilidad (control proporcional dentro del juego) ----
 * Fuera de la zona muerta, la velocidad crece linealmente con la inclinacion
 * hasta llegar al maximo en HWJ_FULL_SCALE cuentas del centro.
 * Referencia del teclado en DOOM, por tic (35 tics/s):
 *   giro: 320 (primeros 6 tics) y luego 640 (unidades de angleturn)
 *   avance: 25 caminando, 50 corriendo
 * Bajar estos valores = joystick menos sensible. */
#ifndef HWJ_TURN_MAX
#define HWJ_TURN_MAX 400
#endif

#ifndef HWJ_FORWARD_MAX
#define HWJ_FORWARD_MAX 20
#endif

/* Desplazamiento (en cuentas) donde se alcanza el maximo. Menor que 2047
 * porque muchos KY-023 no llegan a los extremos del ADC. */
#ifndef HWJ_FULL_SCALE
#define HWJ_FULL_SCALE 1800
#endif

/* 1: imprime por el serial (115200) cada HWJ_DEBUG_PERIOD_MS el estado del
 * joystick y los cuadros por segundo. Poner en 0 para medir latencia/FPS
 * sin la carga del printf. */
#ifndef HWJ_DEBUG
#define HWJ_DEBUG 1
#endif

/* 1: modo de medicion para el informe y la demostracion. Imprime por serial:
 *   [MED] fps        cada segundo (cuadros por segundo del juego)
 *   [MED] boton      latencia desde el flanco fisico del boton (interrupcion
 *                    EXTI en PC8, medido con el contador de ciclos DWT) hasta
 *                    que el motor de DOOM recibe el evento
 *   [MED] eje        retraso que agrega el filtro: tiempo desde que la
 *                    muestra cruda sale de la zona muerta hasta que la salida
 *                    filtrada da direccion
 * Recomendado con HWJ_DEBUG=0. Se puede activar sin editar el codigo:
 *   EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1" tools/compilar.sh
 * y comparar con y sin filtro agregando -DHWJ_FILTER_SIZE=1. */
#ifndef HWJ_MEASURE
#define HWJ_MEASURE 0
#endif

#ifndef HWJ_DEBUG_PERIOD_MS
#define HWJ_DEBUG_PERIOD_MS 200
#endif

/* ---------------- API ---------------- */

typedef struct
{
	int8_t  x;          /* -1 izquierda, 0 centro, +1 derecha */
	int8_t  y;          /* -1 abajo,     0 centro, +1 arriba  */
	bool    button;     /* true = presionado (ya con antirrebote) */

	/* Datos crudos, utiles para depurar y para el informe. */
	uint16_t raw_x, raw_y;     /* ultima lectura del ADC */
	uint16_t avg_x, avg_y;     /* salida del filtro */
	int16_t  off_x, off_y;     /* avg - centro (con inversion aplicada) */
	uint16_t center_x, center_y;
} hwj_state_t;

/* Configura pines y ADC1, y calibra el centro. Llamar una vez al iniciar,
 * con el joystick en reposo. */
void hwj_init(void);

/* Lee ambos ejes y el boton y actualiza el estado. Llamar una vez por cuadro. */
void hwj_update(void);

/* Estado actual (copia). */
hwj_state_t hwj_get_state(void);

/* Movimiento proporcional para el tic actual: giro (positivo = derecha) y
 * avance (positivo = adelante). 0 si esta dentro de la zona muerta o si la
 * calibracion fallo. Lo llama G_BuildTiccmd() en g_game.c. */
void hwj_get_analog(int* turn, int* forward);

/* Lo llama DG_GetKey() cuando entrega al motor el evento de presionar el
 * boton del joystick. Solo hace algo con HWJ_MEASURE=1. */
void hwj_measure_button_delivered(void);

/* Cambia la zona muerta en tiempo de ejecucion. */
void hwj_set_deadzone(uint16_t deadzone);

#endif /* HW_JOYSTICK_H_ */

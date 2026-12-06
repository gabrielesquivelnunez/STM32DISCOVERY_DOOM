/*
  hwj_filter.h
 
  Filtro de promedio movil con buffer circular y zona muerta para los ejes
  del joystick fisico, no depende del hardware
 
  Proyecto IE-0624, Grupo 10. Licencia GPL-3.0 (igual que el port base).
 */

#ifndef HWJ_FILTER_H_
#define HWJ_FILTER_H_

#include <stdint.h>

/* Cantidad de muestras del buffer circular
  El filtro avanza una muestra por cuadro por lo que => mas muestras = mas estable pero
  entonces hay mas retraso.  */
#ifndef HWJ_FILTER_SIZE
#define HWJ_FILTER_SIZE 8 //Con 8 un empuje sostenido reacciona en ~3 a 6 cuadros.
#endif

typedef struct
{
	uint16_t buf[HWJ_FILTER_SIZE];
	uint32_t sum;
	uint8_t  idx;
} hwj_filter_t;

/* Deja el buffer en cero */
void hwj_filter_reset(hwj_filter_t* f);

/* Llena todo el buffer con un mismo valor (porejemplo el centro calibrado) */
void hwj_filter_fill(hwj_filter_t* f, uint16_t value);

/* Mete una muestra nueva, sacando la mas vieja O(1). */
void hwj_filter_push(hwj_filter_t* f, uint16_t sample);

/* Promedio actual del buffer. */
uint16_t hwj_filter_avg(const hwj_filter_t* f);

/* Direccion de un eje -1, 0 o +1 segun el desplazamiento respecto al centro
 y la zona muerta (|offset| <= zonamuerta -> 0) */
int hwj_axis_direction(int32_t offset, int32_t deadzone);

#endif /* HWJ_FILTER_H_ */

/*
 * hwj_filter.c
 *
 * Proyecto IE-0624, Grupo 10. Licencia GPL-3.0.
 */

#include "hwj_filter.h"

void hwj_filter_reset(hwj_filter_t* f)
{
	hwj_filter_fill(f, 0);
}

void hwj_filter_fill(hwj_filter_t* f, uint16_t value)
{
	for(int i = 0; i < HWJ_FILTER_SIZE; i++)
	{
		f->buf[i] = value;
	}

	f->sum = (uint32_t) value * HWJ_FILTER_SIZE;
	f->idx = 0;
}

void hwj_filter_push(hwj_filter_t* f, uint16_t sample)
{
	/* La suma se mantiene en linea se resta la muestra que sale y se suma
	  la que entra, sin tener que recorrer el buffer */
	f->sum -= f->buf[f->idx];
	f->buf[f->idx] = sample;
	f->sum += sample;

	f->idx++;
	if(f->idx >= HWJ_FILTER_SIZE)
	{
		f->idx = 0;
	}
}

uint16_t hwj_filter_avg(const hwj_filter_t* f)
{
	return (uint16_t) (f->sum / HWJ_FILTER_SIZE);
}

int hwj_axis_direction(int32_t offset, int32_t deadzone)
{
	if(offset > deadzone)
	{
		return 1;
	}

	if(offset < -deadzone)
	{
		return -1;
	}

	return 0;
}

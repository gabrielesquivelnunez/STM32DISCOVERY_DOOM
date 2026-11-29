/*
 * hw_joystick.c
 *
 * Controlador del joystick fisico (KY-023).
 *
 * El modulo ADC de HAL no esta habilitado en este proyecto
 * (HAL_ADC_MODULE_ENABLED comentado y sin stm32f4xx_hal_adc.c en Drivers/),
 * asi que ADC1 se programa directamente por registros (CMSIS). HAL se usa
 * solo para los GPIO y para HAL_GetTick().
 *
 * Reloj: SYSCLK 168 MHz, APB2 = 84 MHz -> ADCCLK = PCLK2/4 = 21 MHz
 * (maximo 36 MHz). Muestreo de 84 ciclos por la impedancia del
 * potenciometro: (84 + 12) / 21 MHz = ~4,6 us por conversion.
 *
 * Proyecto IE-0624, Grupo 10. Licencia GPL-3.0.
 */

#include "hw_joystick.h"
#include "hwj_filter.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>

/* ---------------- Pines ---------------- */

#define HWJ_X_PORT     GPIOA
#define HWJ_X_PIN      GPIO_PIN_5
#define HWJ_X_CHANNEL  5U          /* ADC1_IN5  */

#define HWJ_Y_PORT     GPIOC
#define HWJ_Y_PIN      GPIO_PIN_3
#define HWJ_Y_CHANNEL  13U         /* ADC1_IN13 */

#define HWJ_SW_PORT    GPIOC
#define HWJ_SW_PIN     GPIO_PIN_8

/* Un centro fuera de este rango indica que el eje no esta conectado o que el
 * joystick se estaba moviendo al arrancar. */
#define HWJ_CENTER_MIN 1500U
#define HWJ_CENTER_MAX 2600U
#define HWJ_CENTER_NOMINAL 2048U

#define HWJ_ADC_TIMEOUT 100000U

/* ---------------- Estado ---------------- */

static hwj_filter_t filter_x;
static hwj_filter_t filter_y;
static hwj_state_t  state;
static uint16_t     deadzone = HWJ_DEADZONE_DEFAULT;

/* false si la calibracion fallo (eje al aire o sin alimentacion): los ejes
 * se ignoran para que el jugador no se mueva solo. El boton sigue activo. */
static bool         axes_ok = true;

/* Antirrebote */
static bool     sw_last_raw;
static uint32_t sw_last_change_ms;

#if HWJ_DEBUG
static uint32_t dbg_last_ms;
static uint32_t dbg_frames;
#endif

#if HWJ_MEASURE
/* Contador de ciclos DWT: 168 ciclos = 1 us a 168 MHz */
#define CYC_PER_US (SystemCoreClock / 1000000U)

static uint32_t med_last_ms;
static uint32_t med_frames;

/* Boton: t0 lo toma la interrupcion en el primer flanco de bajada */
static volatile uint32_t med_btn_t0;
static volatile bool     med_btn_pending;
static volatile bool     med_btn_armed;     /* boton suelto y estable */
static uint32_t med_btn_n, med_btn_sum_us, med_btn_min_us, med_btn_max_us;

/* Ejes: retraso del filtro */
typedef struct
{
	int8_t   raw_dir;       /* direccion con la muestra cruda */
	uint32_t t0_cyc;        /* cuando la cruda salio de la zona muerta */
	uint32_t t0_frame;
	bool     waiting;
} med_axis_t;

static med_axis_t med_ax[2];
static uint32_t   med_frame_count;
#endif

/* ---------------- ADC por registros ---------------- */

static void adc1_init(void)
{
	RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
	(void) RCC->APB2ENR; /* esperar a que el reloj quede activo */

	/* Prescaler comun: PCLK2 / 4 */
	ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;

	ADC1->CR2 = 0;
	ADC1->CR1 = 0;               /* 12 bits, sin scan, sin interrupciones */

	/* 84 ciclos de muestreo (SMP = 100b) en los canales 5 y 13 */
	ADC1->SMPR2 = (ADC1->SMPR2 & ~ADC_SMPR2_SMP5)  | ADC_SMPR2_SMP5_2;
	ADC1->SMPR1 = (ADC1->SMPR1 & ~ADC_SMPR1_SMP13) | ADC_SMPR1_SMP13_2;

	ADC1->SQR1 = 0;              /* una sola conversion en la secuencia */

	ADC1->CR2 |= ADC_CR2_ADON;
	HAL_Delay(1);                /* tSTAB (~3 us), con holgura */
}

static uint16_t adc1_read(uint32_t channel)
{
	ADC1->SQR3 = channel;
	ADC1->SR = 0;                /* limpia EOC/OVR */
	ADC1->CR2 |= ADC_CR2_SWSTART;

	for(uint32_t t = 0; t < HWJ_ADC_TIMEOUT; t++)
	{
		if(ADC1->SR & ADC_SR_EOC)
		{
			return (uint16_t) (ADC1->DR & 0x0FFFU);
		}
	}

	/* No deberia pasar; se devuelve el centro para no mover al jugador. */
	return HWJ_CENTER_NOMINAL;
}

/* ---------------- GPIO ---------------- */

static void gpio_init(void)
{
	GPIO_InitTypeDef gpio = {0};

	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOC_CLK_ENABLE();

	gpio.Mode = GPIO_MODE_ANALOG;
	gpio.Pull = GPIO_NOPULL;

	gpio.Pin = HWJ_X_PIN;
	HAL_GPIO_Init(HWJ_X_PORT, &gpio);

	gpio.Pin = HWJ_Y_PIN;
	HAL_GPIO_Init(HWJ_Y_PORT, &gpio);

	gpio.Pin   = HWJ_SW_PIN;
#if HWJ_MEASURE
	gpio.Mode  = GPIO_MODE_IT_FALLING; /* sigue leyendose como entrada */
#else
	gpio.Mode  = GPIO_MODE_INPUT;
#endif
	gpio.Pull  = GPIO_PULLUP;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(HWJ_SW_PORT, &gpio);
}

static inline bool sw_read_raw(void)
{
	/* Activo en bajo: SW cierra a tierra al presionar. */
	return HAL_GPIO_ReadPin(HWJ_SW_PORT, HWJ_SW_PIN) == GPIO_PIN_RESET;
}

/* ---------------- Medicion ---------------- */

#if HWJ_MEASURE
static void measure_init(void)
{
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

	med_last_ms = HAL_GetTick();
	med_btn_min_us = 0xFFFFFFFFU;

	HAL_NVIC_SetPriority(EXTI9_5_IRQn, 15, 0);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

	printf("[MED] modo de medicion activo (filtro=%d muestras)\r\n",
		   HWJ_FILTER_SIZE);
}

/* PC8 -> EXTI linea 8 (EXTI9_5). Solo toma la marca de tiempo del primer
 * flanco de una pulsacion; los rebotes posteriores se ignoran. */
void EXTI9_5_IRQHandler(void)
{
	if(EXTI->PR & EXTI_PR_PR8)
	{
		EXTI->PR = EXTI_PR_PR8;

		if(med_btn_armed && !med_btn_pending)
		{
			med_btn_t0 = DWT->CYCCNT;
			med_btn_pending = true;
			med_btn_armed = false;
		}
	}
}

static void measure_axis(int idx, const char* name, int32_t raw_off, int8_t filt_dir)
{
	med_axis_t* a = &med_ax[idx];
	int8_t rd = (int8_t) hwj_axis_direction(raw_off, deadzone);

	if(rd != 0 && a->raw_dir == 0)
	{
		a->t0_cyc = DWT->CYCCNT;
		a->t0_frame = med_frame_count;
		a->waiting = true;
	}
	else if(rd == 0)
	{
		a->waiting = false;
	}

	a->raw_dir = rd;

	if(a->waiting && filt_dir != 0)
	{
		uint32_t us = (DWT->CYCCNT - a->t0_cyc) / CYC_PER_US;
		printf("[MED] eje %s: retraso del filtro %lu.%lu ms (%lu cuadros)\r\n",
			   name, (unsigned long) (us / 1000), (unsigned long) ((us % 1000) / 100),
			   (unsigned long) (med_frame_count - a->t0_frame));
		a->waiting = false;
	}
}

static void measure_update(int32_t raw_off_x, int32_t raw_off_y)
{
	med_frame_count++;
	med_frames++;

	/* Rearmar la medicion del boton cuando esta suelto y estable */
	if(!state.button && !sw_last_raw && !med_btn_pending)
	{
		med_btn_armed = true;
	}

	if(axes_ok)
	{
		measure_axis(0, "X", raw_off_x, state.x);
		measure_axis(1, "Y", raw_off_y, state.y);
	}

	uint32_t now = HAL_GetTick();
	uint32_t elapsed = now - med_last_ms;
	if(elapsed >= 1000U)
	{
		uint32_t fps10 = (med_frames * 10000U) / elapsed;
		printf("[MED] fps %lu.%lu\r\n",
			   (unsigned long) (fps10 / 10), (unsigned long) (fps10 % 10));
		med_last_ms = now;
		med_frames = 0;
	}
}
#endif

void hwj_measure_button_delivered(void)
{
#if HWJ_MEASURE
	if(!med_btn_pending)
	{
		return;
	}

	uint32_t us = (DWT->CYCCNT - med_btn_t0) / CYC_PER_US;
	med_btn_pending = false;

	med_btn_n++;
	med_btn_sum_us += us;
	if(us < med_btn_min_us) med_btn_min_us = us;
	if(us > med_btn_max_us) med_btn_max_us = us;

	uint32_t avg = med_btn_sum_us / med_btn_n;

	printf("[MED] boton: %lu.%lu ms | n=%lu min=%lu.%lu max=%lu.%lu prom=%lu.%lu ms\r\n",
		   (unsigned long) (us / 1000), (unsigned long) ((us % 1000) / 100),
		   (unsigned long) med_btn_n,
		   (unsigned long) (med_btn_min_us / 1000), (unsigned long) ((med_btn_min_us % 1000) / 100),
		   (unsigned long) (med_btn_max_us / 1000), (unsigned long) ((med_btn_max_us % 1000) / 100),
		   (unsigned long) (avg / 1000), (unsigned long) ((avg % 1000) / 100));
#endif
}

/* ---------------- Calibracion ---------------- */

static uint16_t calibrate(uint32_t channel, const char* name, bool* ok)
{
	uint32_t sum = 0;

	for(int i = 0; i < HWJ_CALIB_SAMPLES; i++)
	{
		sum += adc1_read(channel);
		HAL_Delay(1);
	}

	uint16_t center = (uint16_t) (sum / HWJ_CALIB_SAMPLES);

	if(center < HWJ_CENTER_MIN || center > HWJ_CENTER_MAX)
	{
		printf("[HWJ] AVISO: centro %s = %u fuera de rango (%u..%u); "
			   "revisar cableado/alimentacion\r\n",
			   name, center, HWJ_CENTER_MIN, HWJ_CENTER_MAX);
		center = HWJ_CENTER_NOMINAL;
		*ok = false;
	}

	return center;
}

/* ---------------- API ---------------- */

void hwj_init(void)
{
	gpio_init();
	adc1_init();

	axes_ok = true;
	state.center_x = calibrate(HWJ_X_CHANNEL, "X", &axes_ok);
	state.center_y = calibrate(HWJ_Y_CHANNEL, "Y", &axes_ok);

	if(!axes_ok)
	{
		printf("[HWJ] EJES DESACTIVADOS: conecte el joystick y presione RESET "
			   "sin tocarlo\r\n");
	}

	hwj_filter_fill(&filter_x, state.center_x);
	hwj_filter_fill(&filter_y, state.center_y);

	sw_last_raw = sw_read_raw();
	sw_last_change_ms = HAL_GetTick();
	state.button = false;

	printf("[HWJ] init: centro X=%u Y=%u, zona muerta=%u, filtro=%d muestras\r\n",
		   state.center_x, state.center_y, deadzone, HWJ_FILTER_SIZE);

#if HWJ_DEBUG
	dbg_last_ms = HAL_GetTick();
	dbg_frames = 0;
#endif

#if HWJ_MEASURE
	measure_init();
#endif
}

static void update_button(void)
{
	uint32_t now = HAL_GetTick();
	bool raw = sw_read_raw();

	if(raw != sw_last_raw)
	{
		sw_last_raw = raw;
		sw_last_change_ms = now;
	}
	else if((now - sw_last_change_ms) >= HWJ_DEBOUNCE_MS)
	{
		state.button = raw;
	}
}

#if HWJ_DEBUG
static void debug_print(void)
{
	uint32_t now = HAL_GetTick();
	dbg_frames++;

	uint32_t elapsed = now - dbg_last_ms;
	if(elapsed < HWJ_DEBUG_PERIOD_MS)
	{
		return;
	}

	/* FPS x10 para no usar flotantes en printf */
	uint32_t fps10 = (dbg_frames * 10000U) / elapsed;

	printf("%sX %4u/%4u/%+5d | Y %4u/%4u/%+5d | SW %d | dir %c%c%c%c | fps %lu.%lu\r\n",
		   axes_ok ? "" : "[SIN EJES] ",
		   state.raw_x, state.avg_x, state.off_x,
		   state.raw_y, state.avg_y, state.off_y,
		   state.button ? 1 : 0,
		   state.y > 0 ? 'U' : '-',
		   state.y < 0 ? 'D' : '-',
		   state.x < 0 ? 'L' : '-',
		   state.x > 0 ? 'R' : '-',
		   (unsigned long) (fps10 / 10), (unsigned long) (fps10 % 10));

	dbg_last_ms = now;
	dbg_frames = 0;
}
#endif

void hwj_update(void)
{
	state.raw_x = adc1_read(HWJ_X_CHANNEL);
	state.raw_y = adc1_read(HWJ_Y_CHANNEL);

	hwj_filter_push(&filter_x, state.raw_x);
	hwj_filter_push(&filter_y, state.raw_y);

	state.avg_x = hwj_filter_avg(&filter_x);
	state.avg_y = hwj_filter_avg(&filter_y);

	int32_t off_x = (int32_t) state.avg_x - (int32_t) state.center_x;
	int32_t off_y = (int32_t) state.avg_y - (int32_t) state.center_y;

#if HWJ_INVERT_X
	off_x = -off_x;
#endif
#if HWJ_INVERT_Y
	off_y = -off_y;
#endif

	state.off_x = (int16_t) off_x;
	state.off_y = (int16_t) off_y;

	if(axes_ok)
	{
		state.x = (int8_t) hwj_axis_direction(off_x, deadzone);
		state.y = (int8_t) hwj_axis_direction(off_y, deadzone);
	}
	else
	{
		state.x = 0;
		state.y = 0;
	}

	update_button();

#if HWJ_MEASURE
	{
		int32_t rx = (int32_t) state.raw_x - (int32_t) state.center_x;
		int32_t ry = (int32_t) state.raw_y - (int32_t) state.center_y;
#if HWJ_INVERT_X
		rx = -rx;
#endif
#if HWJ_INVERT_Y
		ry = -ry;
#endif
		measure_update(rx, ry);
	}
#endif

#if HWJ_DEBUG
	debug_print();
#endif
}

hwj_state_t hwj_get_state(void)
{
	return state;
}

/* Escala lineal: 0 en el borde de la zona muerta, max en HWJ_FULL_SCALE. */
static int scale_axis(int32_t off, int32_t max)
{
	int32_t mag = off < 0 ? -off : off;

	if(mag <= deadzone)
	{
		return 0;
	}

	int32_t span = HWJ_FULL_SCALE - (int32_t) deadzone;
	if(span <= 0)
	{
		span = 1;
	}

	int32_t v = ((mag - (int32_t) deadzone) * max) / span;
	if(v > max)
	{
		v = max;
	}

	return off < 0 ? -v : v;
}

void hwj_get_analog(int* turn, int* forward)
{
	if(!axes_ok)
	{
		*turn = 0;
		*forward = 0;
		return;
	}

	*turn    = scale_axis(state.off_x, HWJ_TURN_MAX);
	*forward = scale_axis(state.off_y, HWJ_FORWARD_MAX);
}

void hwj_set_deadzone(uint16_t dz)
{
	deadzone = dz;
}

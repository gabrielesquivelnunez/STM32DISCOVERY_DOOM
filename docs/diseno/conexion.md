# Diseño eléctrico: joystick KY-023 en la STM32F429I-DISC1

![Diagrama de conexión](conexion.svg)

## Tabla de conexión

| Joystick | Pin STM32 | Cabecera | Periférico | Configuración |
|---|---|---|---|---|
| +5V | 3V | P2 | Alimentación | 3,3 V (el módulo es solo un par de potenciómetros y un pulsador; funciona a 3,3 V) |
| GND | GND | P2 | Referencia | — |
| VRx | PA5 | P2, columna interior | ADC1_IN5 | Modo analógico, sin pull |
| VRy | PC3 | P2, columna interior | ADC1_IN13 | Modo analógico, sin pull |
| SW | PC8 | P1, columna exterior | GPIO / EXTI8 | Entrada, pull-up interno, activa en bajo |

## Por qué estos pines

- El port ya ocupa muchos pines: LTDC, FMC/SDRAM, SPI5 (PF7/8/9), I2C3 (PA8/PC9), USART1 (PA9/PA10), USB_OTG_HS (PB12–PB15), y además PA7, PC1, PC2, PC4, PD11–PD13, PG13 y PG14. En `STM32DISCOVERY_DOOM.ioc` no aparecen ni PA5, ni PC3, ni PC8.
- Solo quedan **3 pines con ADC libres** (PA5, PC3 y PF6). Cada joystick analógico necesita 2, así que el diseño usa **un solo joystick**. PF6 (ADC3_IN4) queda de reserva.

## Por qué 3,3 V y no 5 V

Los pines del ADC del STM32F429 no toleran 5 V en modo analógico. Si el módulo se alimenta a 5 V, el cursor del potenciómetro puede llegar a 5 V y dañar la entrada. A 3,3 V la salida de cada eje va de 0 a 3,3 V, que es exactamente el rango del ADC (0–4095).

## Parámetros del ADC

| Parámetro | Valor | Justificación |
|---|---|---|
| Resolución | 12 bits | 0–4095 equivale a 0–3,3 V; centro ≈ 2048 |
| Reloj del ADC | PCLK2 / 4 = 84 MHz / 4 = 21 MHz | Máximo permitido: 36 MHz |
| Tiempo de muestreo | 84 ciclos | Alta impedancia del potenciómetro (~10 kΩ) |
| Tiempo por conversión | (84 + 12) / 21 MHz ≈ 4,6 µs | Leer ambos ejes cada cuadro es despreciable |
| Modo | Conversión simple por software (SWSTART), un canal a la vez | |

El ADC se programa por registros porque el driver de ADC de HAL no está incluido en el proyecto (`HAL_ADC_MODULE_ENABLED` está comentado).

## Botón

El pulsador SW cierra a tierra al presionarlo. Se usa el pull-up interno de PC8, con un antirrebote por tiempo de 20 ms. En el modo de medición, PC8 además genera una interrupción EXTI por flanco de bajada para tomar la marca de tiempo de la pulsación.

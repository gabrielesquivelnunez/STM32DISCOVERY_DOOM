#!/bin/bash
# Compila el firmware completo con arm-none-eabi-gcc, sin STM32CubeIDE.
# Usa las mismas opciones que la configuracion Release del .cproject.
# Uso (desde cualquier carpeta):  tools/compilar.sh
# Opciones extra del compilador (p. ej. modo de medicion):
#   EXTRA_CFLAGS="-DHWJ_DEBUG=0 -DHWJ_MEASURE=1" tools/compilar.sh
# Salida: build_cli/STM32DISCOVERY_DOOM.elf y .bin
set -e
R="$(cd "$(dirname "$0")/.." && pwd)"
O="$R/build_cli"
rm -rf "$O"; mkdir -p "$O/obj"
CF="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -DUSE_HAL_DRIVER -DSTM32F429xx -Ofast -ffunction-sections -fdata-sections -Wall -std=gnu11 --specs=nano.specs $EXTRA_CFLAGS"
INC=""
for d in Core/Inc Drivers/STM32F4xx_HAL_Driver/Inc Drivers/STM32F4xx_HAL_Driver/Inc/Legacy \
         Drivers/CMSIS/Device/ST/STM32F4xx/Include Drivers/CMSIS/Include FATFS/Target FATFS/App \
         USB_HOST/App USB_HOST/Target Middlewares/Third_Party/FatFs/src \
         Middlewares/ST/STM32_USB_Host_Library/Core/Inc \
         Middlewares/ST/STM32_USB_Host_Library/Class/MSC/Inc DOOM/include; do
  INC="$INC -I$R/$d"
done
cd "$R"
OBJS=""
echo "Compilando..."
for f in $(find Core DOOM Display Drivers FATFS Middlewares USB_HOST Utilities VirtualJoystick filesystem umm_malloc \
           \( -name "*.c" -o -name "*.s" \) | grep -v "/Templates/"); do
  o="$O/obj/$(echo "$f" | tr / _).o"
  arm-none-eabi-gcc $CF $INC -c "$f" -o "$o" 2>>"$O/warnings.txt" || { echo "ERROR compilando $f (ver $O/warnings.txt)"; exit 1; }
  OBJS="$OBJS $o"
done
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard --specs=nano.specs --specs=nosys.specs \
  -T"$R/STM32F429ZITX_FLASH.ld" -Wl,--gc-sections -Wl,-Map="$O/STM32DISCOVERY_DOOM.map" $OBJS -lm \
  -o "$O/STM32DISCOVERY_DOOM.elf"
arm-none-eabi-objcopy -O binary "$O/STM32DISCOVERY_DOOM.elf" "$O/STM32DISCOVERY_DOOM.bin"
arm-none-eabi-size "$O/STM32DISCOVERY_DOOM.elf"
echo "Listo: $O/STM32DISCOVERY_DOOM.elf"

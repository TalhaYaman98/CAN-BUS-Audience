################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Modules/Src/Can_Bx.c \
../Modules/Src/Launching.c \
../Modules/Src/Slcan.c \
../Modules/Src/Usb_Cdc.c 

OBJS += \
./Modules/Src/Can_Bx.o \
./Modules/Src/Launching.o \
./Modules/Src/Slcan.o \
./Modules/Src/Usb_Cdc.o 

C_DEPS += \
./Modules/Src/Can_Bx.d \
./Modules/Src/Launching.d \
./Modules/Src/Slcan.d \
./Modules/Src/Usb_Cdc.d 


# Each subdirectory must supply rules for building sources it contributes
Modules/Src/%.o Modules/Src/%.su Modules/Src/%.cyclo: ../Modules/Src/%.c Modules/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F407xx -c -I../USB_DEVICE/App -I../USB_DEVICE/Target -I../Core/Inc -I../Modules/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Modules-2f-Src

clean-Modules-2f-Src:
	-$(RM) ./Modules/Src/Can_Bx.cyclo ./Modules/Src/Can_Bx.d ./Modules/Src/Can_Bx.o ./Modules/Src/Can_Bx.su ./Modules/Src/Launching.cyclo ./Modules/Src/Launching.d ./Modules/Src/Launching.o ./Modules/Src/Launching.su ./Modules/Src/Slcan.cyclo ./Modules/Src/Slcan.d ./Modules/Src/Slcan.o ./Modules/Src/Slcan.su ./Modules/Src/Usb_Cdc.cyclo ./Modules/Src/Usb_Cdc.d ./Modules/Src/Usb_Cdc.o ./Modules/Src/Usb_Cdc.su

.PHONY: clean-Modules-2f-Src


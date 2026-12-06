################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Modules/Src/Can_Auto.c \
../Modules/Src/Can_Bx.c \
../Modules/Src/Display.c \
../Modules/Src/Launching.c \
../Modules/Src/Slcan.c \
../Modules/Src/Soft_I2c.c \
../Modules/Src/Ssd1306.c \
../Modules/Src/Uart_Com.c 

OBJS += \
./Modules/Src/Can_Auto.o \
./Modules/Src/Can_Bx.o \
./Modules/Src/Display.o \
./Modules/Src/Launching.o \
./Modules/Src/Slcan.o \
./Modules/Src/Soft_I2c.o \
./Modules/Src/Ssd1306.o \
./Modules/Src/Uart_Com.o 

C_DEPS += \
./Modules/Src/Can_Auto.d \
./Modules/Src/Can_Bx.d \
./Modules/Src/Display.d \
./Modules/Src/Launching.d \
./Modules/Src/Slcan.d \
./Modules/Src/Soft_I2c.d \
./Modules/Src/Ssd1306.d \
./Modules/Src/Uart_Com.d 


# Each subdirectory must supply rules for building sources it contributes
Modules/Src/%.o Modules/Src/%.su Modules/Src/%.cyclo: ../Modules/Src/%.c Modules/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m3 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103x6 -c -I../Core/Inc -I../Modules/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F1xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfloat-abi=soft -mthumb -o "$@"

clean: clean-Modules-2f-Src

clean-Modules-2f-Src:
	-$(RM) ./Modules/Src/Can_Auto.cyclo ./Modules/Src/Can_Auto.d ./Modules/Src/Can_Auto.o ./Modules/Src/Can_Auto.su ./Modules/Src/Can_Bx.cyclo ./Modules/Src/Can_Bx.d ./Modules/Src/Can_Bx.o ./Modules/Src/Can_Bx.su ./Modules/Src/Display.cyclo ./Modules/Src/Display.d ./Modules/Src/Display.o ./Modules/Src/Display.su ./Modules/Src/Launching.cyclo ./Modules/Src/Launching.d ./Modules/Src/Launching.o ./Modules/Src/Launching.su ./Modules/Src/Slcan.cyclo ./Modules/Src/Slcan.d ./Modules/Src/Slcan.o ./Modules/Src/Slcan.su ./Modules/Src/Soft_I2c.cyclo ./Modules/Src/Soft_I2c.d ./Modules/Src/Soft_I2c.o ./Modules/Src/Soft_I2c.su ./Modules/Src/Ssd1306.cyclo ./Modules/Src/Ssd1306.d ./Modules/Src/Ssd1306.o ./Modules/Src/Ssd1306.su ./Modules/Src/Uart_Com.cyclo ./Modules/Src/Uart_Com.d ./Modules/Src/Uart_Com.o ./Modules/Src/Uart_Com.su

.PHONY: clean-Modules-2f-Src


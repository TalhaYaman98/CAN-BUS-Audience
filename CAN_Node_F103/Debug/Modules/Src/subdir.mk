################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Modules/Src/Can_Bx.c \
../Modules/Src/Can_Message.c \
../Modules/Src/Launching.c \
../Modules/Src/Node_Id.c 

OBJS += \
./Modules/Src/Can_Bx.o \
./Modules/Src/Can_Message.o \
./Modules/Src/Launching.o \
./Modules/Src/Node_Id.o 

C_DEPS += \
./Modules/Src/Can_Bx.d \
./Modules/Src/Can_Message.d \
./Modules/Src/Launching.d \
./Modules/Src/Node_Id.d 


# Each subdirectory must supply rules for building sources it contributes
Modules/Src/%.o Modules/Src/%.su Modules/Src/%.cyclo: ../Modules/Src/%.c Modules/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m3 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F103xB -c -I../Core/Inc -I../Modules/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc -I../Drivers/STM32F1xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F1xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfloat-abi=soft -mthumb -o "$@"

clean: clean-Modules-2f-Src

clean-Modules-2f-Src:
	-$(RM) ./Modules/Src/Can_Bx.cyclo ./Modules/Src/Can_Bx.d ./Modules/Src/Can_Bx.o ./Modules/Src/Can_Bx.su ./Modules/Src/Can_Message.cyclo ./Modules/Src/Can_Message.d ./Modules/Src/Can_Message.o ./Modules/Src/Can_Message.su ./Modules/Src/Launching.cyclo ./Modules/Src/Launching.d ./Modules/Src/Launching.o ./Modules/Src/Launching.su ./Modules/Src/Node_Id.cyclo ./Modules/Src/Node_Id.d ./Modules/Src/Node_Id.o ./Modules/Src/Node_Id.su

.PHONY: clean-Modules-2f-Src


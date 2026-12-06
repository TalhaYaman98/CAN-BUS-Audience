/*
 *  Launching.c
 */

#include "Launching.h"

#include "Can_Bx.h"
#include "Can_Auto.h"
#include "Uart_Com.h"
#include "Slcan.h"
#include "Display.h"
#include "Ssd1306.h"
#include "Soft_I2c.h"

#include <string.h>

bridge_t bridge = {0};

static void Bridge_Init(void);
static void Bridge_Update(void);
static void Launch_Periodic(void);
static void Led_Write(uint8_t on);
static void Led_Update(void);

static uint32_t monitor_tick = 0;
static uint32_t pulse_tick   = 0;


static void Bridge_Init(void){
    memset(&bridge, 0, sizeof(bridge));

    bridge.id.hw_version = HW_VERSION;
    bridge.id.sw_version = SW_VERSION;
}


static void Bridge_Update(void){
    /* Kanal durumu */
    bridge.can.is_open    = can_bus.is_open;
    bridge.can.silent     = (can_bus.mode == CAN_BUS_SILENT) ? 1U : 0U;
    bridge.can.rate       = can_auto.rate;
    bridge.can.auto_state = can_auto.state;

    /* Haberleşme durumu */
    bridge.comm.tec             = can_stats.tec;
    bridge.comm.rec             = can_stats.rec;
    bridge.comm.error_warning   = can_stats.error_warning;
    bridge.comm.error_passive   = can_stats.error_passive;
    bridge.comm.bus_off         = can_stats.bus_off;
    bridge.comm.can_rx_dropped  = can_stats.rx_dropped;
    bridge.comm.can_tx_dropped  = can_stats.tx_dropped;

    bridge.comm.uart_rx_dropped = uart_stats.rx_dropped;
    bridge.comm.uart_tx_dropped = uart_stats.tx_dropped;
    bridge.comm.uart_rx_errors  = uart_stats.rx_errors;

    bridge.comm.oled_present    = ssd1306.present;
    bridge.comm.oled_nack       = soft_i2c_stats.nack_count;
}


void Launch_Init(void){
    Bridge_Init();
    Uart_Init();                                        // USART1 RX kesmesi
    Display_Init();                                     // SSD1306 (PB10/PB11, soft I2C)
    Slcan_Init();
    CanAuto_Init();                                     // Hız taraması -> silent dinleme

    monitor_tick = HAL_GetTick();
}


void Launch_Handler(void){
    Slcan_Task();                                       // PC -> komut / TX ring
    CAN_RxPump();                                       // RX ring -> ASCII -> UART + ekran günlüğü
    CanAuto_Task();                                     // Hız taraması / kilit izleme
    CAN_TxPump();                                       // TX ring -> mailbox
    Uart_TxPump();                                      // UART tamponu -> PC
    Launch_Periodic();
    Bridge_Update();
    Display_Task();                                     // En fazla 1 OLED sayfası (~4 ms)
    Led_Update();
}


static void Launch_Periodic(void){
    uint32_t now = HAL_GetTick();

    /* CAN hata sayaçları */
    if ((now - monitor_tick) >= LAUNCH_MONITOR_PERIOD_MS){
        monitor_tick = now;
        CAN_ErrorMonitor();                             // TEC / REC / bus-off
    }
}


/* --- LED (PC13, aktif LOW) -------------------------------------------- */

static void Led_Write(uint8_t on){
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}


/*
 *  Kanal kapalı : 1 Hz yanıp söner
 *  Kanal açık   : saniyede bir kısa yanma + hattan gelen her frame'de kısa yanma
 */
static void Led_Update(void){
    uint32_t now = HAL_GetTick();

    if (!bridge.can.is_open){
        bridge.led.rx_pulse = 0;
        Led_Write(((now / LED_CLOSED_HALF_MS) & 1U) ? 1U : 0U);
        return;
    }

    if (bridge.led.rx_pulse){
        bridge.led.rx_pulse = 0;
        pulse_tick = now;
    }

    if (((now - pulse_tick) < LED_PULSE_MS) || ((now % LED_ALIVE_PERIOD_MS) < LED_ALIVE_ON_MS)){
        Led_Write(1);
    }
    else{
        Led_Write(0);
    }
}

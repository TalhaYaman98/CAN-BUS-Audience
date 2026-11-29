/*
 *  Launching.c
 */

#include "Launching.h"

#include "Can_Bx.h"
#include "Usb_Cdc.h"
#include "Slcan.h"

#include <string.h>

bridge_t bridge = {0};

static void Bridge_Init(void);
static void Bridge_Update(void);
static void Launch_Periodic(void);
static void Led_Update(void);

static uint32_t monitor_tick   = 0;
static uint32_t heartbeat_tick = 0;
static uint32_t rx_led_tick    = 0;
static uint32_t tx_led_tick    = 0;


static void Bridge_Init(void){
    memset(&bridge, 0, sizeof(bridge));

    bridge.id.hw_version = HW_VERSION;
    bridge.id.sw_version = SW_VERSION;
}


static void Bridge_Update(void){
    /* Kanal durumu */
    bridge.can.is_open = can_bus.is_open;
    bridge.can.silent  = (can_bus.mode == CAN_BUS_SILENT) ? 1U : 0U;

    /* Haberleşme durumu */
    bridge.comm.tec            = can_stats.tec;
    bridge.comm.rec            = can_stats.rec;
    bridge.comm.error_passive  = can_stats.error_passive;
    bridge.comm.bus_off        = can_stats.bus_off;
    bridge.comm.can_rx_dropped = can_stats.rx_dropped;
    bridge.comm.can_tx_dropped = can_stats.tx_dropped;

    bridge.comm.usb_connected  = usb_stats.connected;
    bridge.comm.usb_rx_dropped = usb_stats.rx_dropped;
    bridge.comm.usb_tx_dropped = usb_stats.tx_dropped;
}


void Launch_Init(void){
    Bridge_Init();
    Slcan_Init();                                       // Kanal kapalı başlar; PC 'O' / 'L' ile açar

    monitor_tick   = HAL_GetTick();
    heartbeat_tick = monitor_tick;
}


void Launch_Handler(void){
    Slcan_Task();                                       // PC -> komut / TX ring
    CAN_RxPump();                                       // RX ring -> ASCII -> USB tamponu
    CAN_TxPump();                                       // TX ring -> mailbox
    Usb_TxPump();                                       // USB tamponu -> PC
    Launch_Periodic();
    Bridge_Update();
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


/*
 *  Discovery LED'leri:
 *      Yeşil   : çalışıyor (kanal kapalı yavaş, açık hızlı)
 *      Turuncu : hattan frame alındı
 *      Mavi    : hatta frame gönderildi
 *      Kırmızı : error passive veya bus-off
 */
static void Led_Update(void){
    uint32_t now    = HAL_GetTick();
    uint32_t period = bridge.can.is_open ? LED_HEARTBEAT_OPEN_MS : LED_HEARTBEAT_CLOSED_MS;

    if ((now - heartbeat_tick) >= period){
        heartbeat_tick = now;
        HAL_GPIO_TogglePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin);
    }

    if (bridge.led.rx_pulse){
        bridge.led.rx_pulse = 0;
        rx_led_tick         = now;
        HAL_GPIO_WritePin(LED_ORANGE_GPIO_Port, LED_ORANGE_Pin, GPIO_PIN_SET);
    }
    else if ((now - rx_led_tick) >= LED_PULSE_MS){
        HAL_GPIO_WritePin(LED_ORANGE_GPIO_Port, LED_ORANGE_Pin, GPIO_PIN_RESET);
    }

    if (bridge.led.tx_pulse){
        bridge.led.tx_pulse = 0;
        tx_led_tick         = now;
        HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_SET);
    }
    else if ((now - tx_led_tick) >= LED_PULSE_MS){
        HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_RESET);
    }

    HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin,
                      (bridge.comm.error_passive || bridge.comm.bus_off) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

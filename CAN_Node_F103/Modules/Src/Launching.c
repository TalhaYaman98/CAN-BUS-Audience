/*
 *  Launching.c
 */

#include "Launching.h"

#include "Can_Message.h"
#include "Can_Bx.h"
#include "Node_Id.h"

#include <string.h>

node_t node = {0};

static void Node_Init(void);
static void Node_Update(void);
static void Launch_Periodic(void);

static void Led_Write(uint8_t on);
static void Led_Startup(void);
static void Led_Update(void);

static uint32_t hb_tick        = 0;
static uint32_t uptime_tick    = 0;
static uint32_t monitor_tick   = 0;
static uint32_t blink_off_tick = 0;


static void Node_Init(void){
    memset(&node, 0, sizeof(node));

    node.id.hw_version   = HW_VERSION;
    node.id.sw_version   = SW_VERSION;
    node.config.led_mode = LED_MODE_AUTO;
}


static void Node_Update(void){
    /* Haberleşme durumu */
    node.comm.tec        = can_stats.tec;
    node.comm.rec        = can_stats.rec;
    node.comm.bus_off    = can_stats.bus_off;
    node.comm.tx_dropped = can_stats.tx_dropped;
    node.comm.rx_dropped = can_stats.rx_dropped;

    node.comm.peer_alive = (node.comm.peer_seen &&
                            ((HAL_GetTick() - node.comm.peer_last_tick) < LAUNCH_PEER_TIMEOUT_MS)) ? 1U : 0U;
}


void Launch_Init(void){
    uint32_t now;

    Node_Init();
    CAN_MessageInit();                                  // PB0 oku -> adres -> filtre -> CAN start

    node.config.hb_period_ms = (node.id.node_index == NODE_INDEX_MIN) ? LAUNCH_HB_NODE1_MS
                                                                       : LAUNCH_HB_NODE2_MS;
    Led_Startup();                                      // Düğüm numarası kadar yanıp söner

    now          = HAL_GetTick();
    hb_tick      = now;
    uptime_tick  = now;
    monitor_tick = now;
}


void Launch_Handler(void){
    CAN_RxPump();
    Launch_Periodic();
    CAN_TxPump();
    Node_Update();
    Led_Update();
}


static void Launch_Periodic(void){
    uint32_t now = HAL_GetTick();

    if ((now - hb_tick) >= node.config.hb_period_ms){
        hb_tick = now;
        CAN_SendHeartbeat();
    }

    if ((now - uptime_tick) >= LAUNCH_UPTIME_PERIOD_MS){
        uptime_tick = now;
        CAN_SendUptime();
    }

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


static void Led_Startup(void){
    for (uint8_t i = 0; i < node.id.node_index; i++){
        Led_Write(1);
        HAL_Delay(LED_STARTUP_ON_MS);
        Led_Write(0);
        HAL_Delay(LED_STARTUP_OFF_MS);
    }
}


/*
 *  Karşı düğüm duyuluyorsa her frame'de kısa yanar.
 *  LAUNCH_PEER_TIMEOUT_MS boyunca bir şey gelmezse 1 Hz yanıp söner:
 *  ya karşı düğüm kapalı ya da hatta (kablo, terminasyon, transceiver) sorun var.
 */
static void Led_Update(void){
    uint32_t now = HAL_GetTick();

    switch (node.config.led_mode){
        case LED_MODE_ON:
            Led_Write(1);
            return;
        case LED_MODE_OFF:
            Led_Write(0);
            return;
        default:
            break;
    }

    if (node.comm.peer_alive){
        if (node.comm.rx_blink){
            node.comm.rx_blink = 0;
            blink_off_tick     = now;
            Led_Write(1);
        }
        else if ((now - blink_off_tick) >= LED_BLINK_MS){
            Led_Write(0);
        }
    }
    else{
        node.comm.rx_blink = 0;
        Led_Write(((now / LED_ALONE_HALF_MS) & 1U) ? 1U : 0U);
    }
}

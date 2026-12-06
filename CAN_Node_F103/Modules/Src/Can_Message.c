/*
 *  Can_Message.c
 */

#include "Can_Message.h"
#include <string.h>

static void ParseP2PMessage(const can_frame_t *f);
static void ParseBroadcastMessage(const can_frame_t *f);
static void SendPingReply(const can_frame_t *f);
static uint32_t MakeTxId(uint8_t prio, uint8_t pgn, uint8_t dest);
static uint8_t  IsPeerAddress(uint8_t address);
static uint8_t  HeartbeatFlags(void);


void CAN_MessageInit(void){
    NodeId_Read();                                      // PB0 jumper'ından kimlik

    node.id.node_id    = node_id.address;
    node.id.node_index = node_id.index;

    CAN_BusInit(node.id.node_id);                       // Filtreler bu adrese göre kurulur
}


static uint32_t MakeTxId(uint8_t prio, uint8_t pgn, uint8_t dest){
    return CAN_ID_MAKE(prio, pgn, dest, node.id.node_id);
}


/* Karşı düğüm mü? (kendi yayınımız filtreden geçse de sayılmaz) */
static uint8_t IsPeerAddress(uint8_t address){
    if (address == node.id.node_id) return 0U;

    return ((address >= (NODE_UNIT_BASE + NODE_INDEX_MIN)) &&
            (address <= (NODE_UNIT_BASE + NODE_INDEX_MAX))) ? 1U : 0U;
}


static uint8_t HeartbeatFlags(void){
    uint8_t flags = 0;

    if (node.comm.peer_alive)                               flags |= HB_FLAG_PEER_ALIVE;
    if (node.config.led_mode != LED_MODE_AUTO)              flags |= HB_FLAG_LED_MANUAL;
    if ((node.comm.tec >= 96U) || (node.comm.rec >= 96U))   flags |= HB_FLAG_CAN_WARNING;
    if (node.comm.bus_off)                                  flags |= HB_FLAG_BUS_OFF;

    return flags;
}


/*
 *  Donanım filtresi adres ve broadcast ayrımını zaten yapıyor.
 *  Buradaki kontroller ikinci savunma hattı.
 */
void CAN_RxHandler(const can_frame_t *f){
    if (node.comm.rx_total < 0xFFFFU) node.comm.rx_total++;

    if (f->id.pdu_format >= 0xC0U){
        ParseBroadcastMessage(f);
    }
    else if (f->id.pdu_specific == node.id.node_id){
        ParseP2PMessage(f);
    }
}


static void ParseP2PMessage(const can_frame_t *f){
    uint16_t period;

    switch (f->id.pdu_format){

        case PGN_CMD_PING:
            SendPingReply(f);
            break;

        case PGN_SET_PERIOD:
            if (f->dlc < 1U){
                CAN_SendACK(PGN_SET_PERIOD, ACK_ERR_WRONG_PARAM);
                break;
            }
            period = (uint16_t)((uint16_t)f->data[0] * LAUNCH_HB_UNIT_MS);   // 10 ms birim

            if ((period < LAUNCH_HB_MIN_MS) || (period > LAUNCH_HB_MAX_MS)){
                CAN_SendACK(PGN_SET_PERIOD, ACK_ERR_WRONG_PARAM);
                break;
            }
            node.config.hb_period_ms = period;
            CAN_SendACK(PGN_SET_PERIOD, ACK_OK);
            break;

        case PGN_SET_LED:
            if ((f->dlc < 1U) || (f->data[0] >= LED_MODE_COUNT)){
                CAN_SendACK(PGN_SET_LED, ACK_ERR_WRONG_PARAM);
                break;
            }
            node.config.led_mode = f->data[0];
            CAN_SendACK(PGN_SET_LED, ACK_OK);
            break;

        case PGN_GET_INFO:
            CAN_SendInfo();
            break;

        default:
            CAN_SendACK(f->id.pdu_format, ACK_ERR_WRONG_CMD);
            break;
    }
}


static void ParseBroadcastMessage(const can_frame_t *f){
    if (!IsPeerAddress(f->id.source_address)){
        return;                                         // PC veya bilinmeyen kaynak
    }

    switch (f->id.pdu_format){

        case PGN_HEARTBEAT:
            if (f->dlc >= HB_LEN){
                node.comm.peer_counter = f->data[HB_IDX_COUNTER];
            }
            node.comm.peer_last_tick = HAL_GetTick();
            node.comm.peer_seen      = 1;
            node.comm.rx_blink       = 1;
            break;

        case PGN_UPTIME:
            node.comm.peer_last_tick = HAL_GetTick();
            node.comm.peer_seen      = 1;
            node.comm.rx_blink       = 1;
            break;

        default:
            break;
    }
}


/* --- Gönderim fonksiyonları ------------------------------------------- */

void CAN_SendACK(uint8_t pgn, uint8_t status){
    uint8_t p[ACK_LEN];
    p[0] = pgn;                                         // Hangi komuta cevap
    p[1] = status;                                      // Gerçek sonuç

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_ACKNOWLEDGE, NODE_HOST_ADDR), p, ACK_LEN);
}


/* Ping cevabı: [0] düğüm no, [1..4] gelen payload aynen (fazlası kesilir) */
static void SendPingReply(const can_frame_t *f){
    uint8_t p[CAN_MSG_MAX_LEN];
    uint8_t len = (f->dlc > PING_ECHO_MAX) ? PING_ECHO_MAX : f->dlc;

    p[0] = node.id.node_index;
    if (len > 0U){
        memcpy(&p[1], f->data, len);
    }

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_PING_REPLY, 0U), p, (uint8_t)(len + 1U));
}


/*
 *  Heartbeat: canlılık + kayıp tespiti.
 *  [1] sayaç 00..FF dolanır; ardışıklık kopuyorsa hatta frame kaybı var demektir.
 */
void CAN_SendHeartbeat(void){
    uint8_t p[HB_LEN];

    node.comm.tx_counter++;

    p[HB_IDX_INDEX]   = node.id.node_index;
    p[HB_IDX_COUNTER] = node.comm.tx_counter;
    p[HB_IDX_PEER]    = node.comm.peer_counter;
    p[HB_IDX_FLAGS]   = HeartbeatFlags();

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_HEARTBEAT, 0U), p, HB_LEN);
}


/* Uptime: saniye, MSB önce; FFFF'de durur */
void CAN_SendUptime(void){
    uint8_t  p[UPTIME_LEN];
    uint32_t sec = HAL_GetTick() / 1000U;

    if (sec > 0xFFFFU) sec = 0xFFFFU;

    p[0] = (uint8_t)((sec >> 8) & 0xFFU);
    p[1] = (uint8_t)(sec & 0xFFU);

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_UPTIME, 0U), p, UPTIME_LEN);
}


void CAN_SendInfo(void){
    uint8_t p[INF_LEN];

    p[INF_IDX_INDEX]  = node.id.node_index;
    p[INF_IDX_HW]     = node.id.hw_version;
    p[INF_IDX_SW]     = node.id.sw_version;
    p[INF_IDX_PERIOD] = (uint8_t)(node.config.hb_period_ms / LAUNCH_HB_UNIT_MS);
    p[INF_IDX_LED]    = node.config.led_mode;

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_INFO, 0U), p, INF_LEN);
}

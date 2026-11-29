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
static void     PutU16(uint8_t *p, uint16_t v);
static void     PutU32(uint8_t *p, uint32_t v);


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


static void PutU16(uint8_t *p, uint16_t v){
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}


static void PutU32(uint8_t *p, uint32_t v){
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8)  & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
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
            if (f->dlc < 2U){
                CAN_SendACK(PGN_SET_PERIOD, ACK_ERR_WRONG_PARAM);
                break;
            }
            period = (uint16_t)(f->data[0] | ((uint16_t)f->data[1] << 8));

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
                node.comm.peer_counter = f->data[HB_IDX_COUNTER];   // LSB first -> düşük byte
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
    uint8_t p[2];
    p[0] = pgn;                                         // Hangi komuta cevap
    p[1] = status;                                      // Gerçek sonuç

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_ACKNOWLEDGE, NODE_HOST_ADDR), p, 2U);
}


/*
 *  Ping cevabı: [0] düğüm sırası, [1..] gelen payload aynen.
 *  Gelen 8 byte ise son byte sığmaz ve düşer.
 */
static void SendPingReply(const can_frame_t *f){
    uint8_t p[8];
    uint8_t len = (f->dlc > 7U) ? 7U : f->dlc;

    p[0] = node.id.node_index;
    if (len > 0U){
        memcpy(&p[1], f->data, len);
    }

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_PING_REPLY, 0U), p, (uint8_t)(len + 1U));
}


/*
 *  Heartbeat: hem canlılık hem kayıp tespiti.
 *  Sayaç ardışıklığı kopuyorsa hatta frame kaybı var demektir.
 */
void CAN_SendHeartbeat(void){
    uint8_t p[HB_LEN];

    node.comm.tx_counter++;

    p[HB_IDX_INDEX] = node.id.node_index;
    PutU32(&p[HB_IDX_COUNTER], node.comm.tx_counter);
    p[HB_IDX_PEER]  = node.comm.peer_counter;
    PutU16(&p[HB_IDX_RX], node.comm.rx_total);

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_HEARTBEAT, 0U), p, HB_LEN);
}


void CAN_SendUptime(void){
    uint8_t p[UPTIME_LEN];

    PutU32(p, HAL_GetTick() / 1000U);

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_UPTIME, 0U), p, UPTIME_LEN);
}


void CAN_SendInfo(void){
    uint8_t  p[INF_LEN];
    uint32_t uptime = HAL_GetTick() / 1000U;

    p[INF_IDX_INDEX] = node.id.node_index;
    p[INF_IDX_HW]    = node.id.hw_version;
    p[INF_IDX_SW]    = node.id.sw_version;
    PutU16(&p[INF_IDX_PERIOD], node.config.hb_period_ms);
    p[INF_IDX_LED]   = node.config.led_mode;
    PutU16(&p[INF_IDX_UPTIME], (uint16_t)((uptime > 0xFFFFU) ? 0xFFFFU : uptime));

    CAN_Post(MakeTxId(CAN_PRIO_NORMAL, PGN_INFO, 0U), p, INF_LEN);
}

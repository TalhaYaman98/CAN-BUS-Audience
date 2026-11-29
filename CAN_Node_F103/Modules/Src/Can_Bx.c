/*
 *  Can_Bx.c
 *  STM32F103 bxCAN donanım katmanı
 */

#include "Can_Bx.h"
#include <string.h>

can_stats_t  can_stats  = {0};
can_timing_t can_timing = {0};

static can_frame_t      tx_ring[CAN_TX_RING_SIZE];
static volatile uint8_t tx_head = 0, tx_tail = 0;

static can_frame_t      rx_ring[CAN_RX_RING_SIZE];
static volatile uint8_t rx_head = 0, rx_tail = 0;

static void CAN_FilterSet32(uint8_t bank, uint32_t id, uint32_t mask, uint32_t fifo);
static void CAN_RxRingPush(const CAN_RxHeaderTypeDef *hdr, const uint8_t *data);


/*
 *  bxCAN filtre register formatı (32-bit scale, extended ID):
 *
 *      FilterIdHigh  = ID[28:13]
 *      FilterIdLow   = ID[12:0] << 3 | IDE << 2 | RTR << 1
 *
 *  IDE bitini maskeye de koyuyoruz; böylece sadece extended frame'ler eşleşir.
 */
static void CAN_FilterSet32(uint8_t bank, uint32_t id, uint32_t mask, uint32_t fifo){
    CAN_FilterTypeDef f;

    f.FilterBank           = bank;
    f.FilterMode           = CAN_FILTERMODE_IDMASK;
    f.FilterScale          = CAN_FILTERSCALE_32BIT;

    f.FilterIdHigh         = (uint16_t)((id   >> 13) & 0xFFFFU);
    f.FilterIdLow          = (uint16_t)(((id   << 3) & 0xFFF8U) | CAN_ID_EXT);
    f.FilterMaskIdHigh     = (uint16_t)((mask >> 13) & 0xFFFFU);
    f.FilterMaskIdLow      = (uint16_t)(((mask << 3) & 0xFFF8U) | CAN_ID_EXT);

    f.FilterFIFOAssignment = fifo;
    f.FilterActivation     = CAN_FILTER_ENABLE;
    f.SlaveStartFilterBank = 14;                        // Tek CAN'lı F103'te önemsiz

    if (HAL_CAN_ConfigFilter(&hcan, &f) != HAL_OK){
        Error_Handler();
    }
}


/*
 *  Donanım filtresi, FD-CAN versiyonundaki yazılım dispatch'inin yerini alır:
 *
 *      Bank 0 -> pdu_specific == nodeID   (bana gelen P2P)     -> FIFO0
 *      Bank 1 -> pdu_format[7:5] == 0b110 (0xC0-0xDF broadcast) -> FIFO1
 *
 *  Başka node'lara giden trafik MCU'yu hiç uyandırmaz.
 *  14 bankın 2'si kullanıldı; kalanı bootloader ve genişleme için duruyor.
 */
void CAN_BusInit(uint8_t nodeID){
    tx_head = tx_tail = 0;
    rx_head = rx_tail = 0;
    memset(&can_stats, 0, sizeof(can_stats));

    CAN_TimingRead();                                   // Gerçek timing'i çöz ve doğrula

    CAN_FilterSet32(0, ((uint32_t)nodeID << 8), 0x0000FF00U, CAN_FILTER_FIFO0);
    CAN_FilterSet32(1, 0x00C00000U,             0x00E00000U, CAN_FILTER_FIFO1);

    if (HAL_CAN_ActivateNotification(&hcan,
            CAN_IT_RX_FIFO0_MSG_PENDING |
            CAN_IT_RX_FIFO1_MSG_PENDING |
            CAN_IT_ERROR                |
            CAN_IT_BUSOFF) != HAL_OK){
        Error_Handler();
    }

    if (HAL_CAN_Start(&hcan) != HAL_OK){
        Error_Handler();
    }
}


/* --- Bit timing doğrulama --------------------------------------------- */

/*
 *  BTR register yerleşimi (bxCAN):
 *      BRP  bit  9:0   -> Prescaler - 1
 *      TS1  bit 19:16  -> BS1 - 1        (maks 16 tq)
 *      TS2  bit 22:20  -> BS2 - 1        (maks  8 tq)
 *      SJW  bit 25:24  -> SJW - 1        (maks  4 tq)
 *
 *  Değerler donanımdan okunur; kodda baud varsayımı yapılmaz.
 *  CubeMX ayarı değiştirilip kod güncellenmezse mismatch bayrağı yakalar.
 */
void CAN_TimingRead(void){
    uint32_t btr = hcan.Instance->BTR;

    can_timing.prescaler = (uint8_t)((btr & 0x3FFU) + 1U);
    can_timing.bs1_tq    = (uint8_t)(((btr >> 16) & 0x0FU) + 1U);
    can_timing.bs2_tq    = (uint8_t)(((btr >> 20) & 0x07U) + 1U);
    can_timing.sjw_tq    = (uint8_t)(((btr >> 24) & 0x03U) + 1U);

    can_timing.total_tq  = (uint8_t)(1U + can_timing.bs1_tq + can_timing.bs2_tq);
    can_timing.pclk1     = HAL_RCC_GetPCLK1Freq();

    can_timing.bitrate   = can_timing.pclk1 /
                           ((uint32_t)can_timing.prescaler * (uint32_t)can_timing.total_tq);

    /* Örnekleme noktası = (1 + BS1) / toplam, %  x10 olarak */
    can_timing.sample_point_x10 = (uint16_t)((1000UL * (1U + can_timing.bs1_tq))
                                             / can_timing.total_tq);

    can_timing.mismatch = ((can_timing.prescaler != CAN_EXP_PRESCALER) ||
                           (can_timing.bs1_tq    != CAN_EXP_BS1_TQ)    ||
                           (can_timing.bs2_tq    != CAN_EXP_BS2_TQ)    ||
                           (can_timing.sjw_tq    != CAN_EXP_SJW_TQ)) ? 1U : 0U;

    can_timing.sp_warning = ((can_timing.sample_point_x10 < CAN_SP_MIN_X10) ||
                             (can_timing.sample_point_x10 > CAN_SP_MAX_X10)) ? 1U : 0U;

    /*
     *  Bring-up sırasında burada durmak, "CAN çalışmıyor" avının yarısını bitirir.
     *  Seri üretim firmware'inde bu bloğu kaldırıp bayrakları statü paketine yazın.
     */
    if (can_timing.mismatch || can_timing.sp_warning){
        __NOP();                                        // <-- breakpoint koyun
    }
}


/* --- TX --------------------------------------------------------------- */

/*
 *  Ring'e yazar, donanıma dokunmaz. ISR içinden çağrılabilir.
 *  Dönüş: 1 = kuyruğa alındı, 0 = kuyruk dolu (frame düştü).
 */
uint8_t CAN_Post(uint32_t id, const uint8_t *data, uint8_t len){
    uint8_t  ok      = 0;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint8_t next = (uint8_t)((tx_head + 1U) & CAN_TX_RING_MASK);

    if (next != tx_tail){
        if (len > 8U) len = 8U;

        tx_ring[tx_head].id.Identifier = id;
        tx_ring[tx_head].dlc           = len;

        memset(tx_ring[tx_head].data, 0, 8);
        if ((data != NULL) && (len > 0U)){
            memcpy(tx_ring[tx_head].data, data, len);
        }

        tx_head = next;
        ok = 1;
    }
    else{
        if (can_stats.tx_dropped < 0xFFFFU) can_stats.tx_dropped++;
    }

    __set_PRIMASK(primask);
    return ok;
}


/*
 *  Ring'i boş mailbox'lara aktarır. Main loop'ta her turda çağrılır.
 *  Bloklamaz: mailbox yoksa frame ring'de bekler.
 */
void CAN_TxPump(void){
    CAN_TxHeaderTypeDef hdr;
    uint32_t            mailbox;

    while ((tx_head != tx_tail) && (HAL_CAN_GetTxMailboxesFreeLevel(&hcan) > 0U)){

        can_frame_t *f = &tx_ring[tx_tail];

        hdr.ExtId              = f->id.Identifier & 0x1FFFFFFFU;
        hdr.StdId              = 0;
        hdr.IDE                = CAN_ID_EXT;
        hdr.RTR                = CAN_RTR_DATA;
        hdr.DLC                = f->dlc;
        hdr.TransmitGlobalTime = DISABLE;

        if (HAL_CAN_AddTxMessage(&hcan, &hdr, f->data, &mailbox) != HAL_OK){
            break;                                      // Mailbox kapıldı, sonraki turda dene
        }

        tx_tail = (uint8_t)((tx_tail + 1U) & CAN_TX_RING_MASK);
    }
}


/* --- RX --------------------------------------------------------------- */

static void CAN_RxRingPush(const CAN_RxHeaderTypeDef *hdr, const uint8_t *data){
    uint8_t next = (uint8_t)((rx_head + 1U) & CAN_RX_RING_MASK);

    if (next != rx_tail){
        rx_ring[rx_head].id.Identifier = (hdr->IDE == CAN_ID_EXT) ? hdr->ExtId : hdr->StdId;
        rx_ring[rx_head].dlc           = (uint8_t)hdr->DLC;
        memcpy(rx_ring[rx_head].data, data, 8);
        rx_head = next;
    }
    else{
        if (can_stats.rx_dropped < 0xFFFFU) can_stats.rx_dropped++;
    }
}


/*
 *  ISR görevi sadece FIFO'yu boşaltmak.
 *  FDCAN'deki gibi callback sonunda ActivateNotification tekrarı GEREKMEZ.
 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *h){
    CAN_RxHeaderTypeDef hdr;
    uint8_t             data[8];

    while (HAL_CAN_GetRxFifoFillLevel(h, CAN_RX_FIFO0) > 0U){
        if (HAL_CAN_GetRxMessage(h, CAN_RX_FIFO0, &hdr, data) != HAL_OK) break;
        CAN_RxRingPush(&hdr, data);
    }
}

void HAL_CAN_RxFifo1MsgPendingCallback(CAN_HandleTypeDef *h){
    CAN_RxHeaderTypeDef hdr;
    uint8_t             data[8];

    while (HAL_CAN_GetRxFifoFillLevel(h, CAN_RX_FIFO1) > 0U){
        if (HAL_CAN_GetRxMessage(h, CAN_RX_FIFO1, &hdr, data) != HAL_OK) break;
        CAN_RxRingPush(&hdr, data);
    }
}


/*
 *  Frame'leri protokol katmanına verir. Main loop context'inde çalıştığı için
 *  CAN_RxHandler içinden ACK göndermek serbesttir.
 */
void CAN_RxPump(void){
    can_frame_t f;

    while (rx_head != rx_tail){
        uint32_t primask = __get_PRIMASK();
        __disable_irq();

        f       = rx_ring[rx_tail];
        rx_tail = (uint8_t)((rx_tail + 1U) & CAN_RX_RING_MASK);

        __set_PRIMASK(primask);

        CAN_RxHandler(&f);
    }
}


/*
 *  Can_Message.c gelene kadar linkin bozulmaması için zayıf tanım.
 *  Protokol katmanı aynı isimle güçlü tanımı sağlayınca bu ezilir.
 */
__weak void CAN_RxHandler(const can_frame_t *frame){
    (void)frame;
}


/* --- Hata izleme ------------------------------------------------------ */

/*
 *  Saha teşhisinin can damarı: kablo, terminasyon ve gürültü problemleri
 *  buradaki sayaçlardan anlaşılır. Değerleri statü paketine yazın.
 *
 *  ABOM = ENABLE olduğu için bus-off'tan dönüş donanım tarafından yapılır.
 */
void CAN_ErrorMonitor(void){
    uint32_t esr = hcan.Instance->ESR;

    can_stats.tec = (uint8_t)((esr >> 16) & 0xFFU);
    can_stats.rec = (uint8_t)((esr >> 24) & 0xFFU);
    can_stats.lec = (uint8_t)((esr >> 4)  & 0x07U);

    uint8_t off = (esr & CAN_ESR_BOFF) ? 1U : 0U;

    if (off && !can_stats.bus_off){                     // Yeni bus-off girişi
        if (can_stats.busoff_count < 0xFFFFU) can_stats.busoff_count++;
    }
    can_stats.bus_off = off;
}


void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *h){
    (void)h;
    /* Sayaç okuma main loop'ta; burada sadece kesme temizlenir. */
}

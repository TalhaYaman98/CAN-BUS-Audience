/*
 *  Can_Bx.c
 *  STM32F407 bxCAN donanım katmanı
 */

#include "Can_Bx.h"
#include <string.h>

can_bus_t    can_bus    = {0};
can_stats_t  can_stats  = {0};
can_timing_t can_timing = {0};

static can_frame_t      tx_ring[CAN_TX_RING_SIZE];
static volatile uint8_t tx_head = 0, tx_tail = 0;

static can_frame_t      rx_ring[CAN_RX_RING_SIZE];
static volatile uint8_t rx_head = 0, rx_tail = 0;

static void CAN_FilterAcceptAll(void);
static void CAN_RingsReset(void);
static void CAN_RxRingPush(const CAN_RxHeaderTypeDef *hdr, const uint8_t *data);


/*
 *  Bus monitörü: maske = 0 -> her ID eşleşir (std + ext, data + remote).
 *  Tek bank yeterli; hepsi FIFO0'a gider.
 */
static void CAN_FilterAcceptAll(void){
    CAN_FilterTypeDef f;

    f.FilterBank           = 0;
    f.FilterMode           = CAN_FILTERMODE_IDMASK;
    f.FilterScale          = CAN_FILTERSCALE_32BIT;

    f.FilterIdHigh         = 0;
    f.FilterIdLow          = 0;
    f.FilterMaskIdHigh     = 0;
    f.FilterMaskIdLow      = 0;

    f.FilterFIFOAssignment = CAN_FILTER_FIFO0;
    f.FilterActivation     = CAN_FILTER_ENABLE;
    f.SlaveStartFilterBank = 14;                        // CAN1: 0-13, CAN2: 14-27

    if (HAL_CAN_ConfigFilter(&hcan1, &f) != HAL_OK){
        Error_Handler();
    }
}


static void CAN_RingsReset(void){
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    tx_head = tx_tail = 0;
    rx_head = rx_tail = 0;

    __set_PRIMASK(primask);
}


/*
 *  Kanal açılışı. HAL_CAN_Init'in BS1/BS2/SJW değerleri CubeMX'ten gelir;
 *  sadece prescaler ve mod değiştirilir.
 *
 *  Dönüş: 1 = açıldı, 0 = zaten açık veya HAL hatası.
 */
uint8_t CAN_BusOpen(uint16_t prescaler, can_bus_mode_e mode){
    if (can_bus.is_open) return 0U;

    hcan1.Init.Prescaler = prescaler;
    hcan1.Init.Mode      = (mode == CAN_BUS_SILENT) ? CAN_MODE_SILENT : CAN_MODE_NORMAL;

    if (HAL_CAN_Init(&hcan1) != HAL_OK){
        return 0U;
    }

    CAN_FilterAcceptAll();
    CAN_RingsReset();
    memset(&can_stats, 0, sizeof(can_stats));

    CAN_TimingRead();                                   // Gerçek timing'i çöz ve doğrula

    if (HAL_CAN_ActivateNotification(&hcan1,
            CAN_IT_RX_FIFO0_MSG_PENDING |
            CAN_IT_ERROR                |
            CAN_IT_BUSOFF) != HAL_OK){
        return 0U;
    }

    if (HAL_CAN_Start(&hcan1) != HAL_OK){
        return 0U;
    }

    can_bus.is_open   = 1;
    can_bus.mode      = (uint8_t)mode;
    can_bus.prescaler = prescaler;
    return 1U;
}


void CAN_BusClose(void){
    if (!can_bus.is_open) return;

    HAL_CAN_DeactivateNotification(&hcan1,
            CAN_IT_RX_FIFO0_MSG_PENDING |
            CAN_IT_ERROR                |
            CAN_IT_BUSOFF);
    HAL_CAN_Stop(&hcan1);

    CAN_RingsReset();
    can_bus.is_open = 0;
}


/* --- Bit timing doğrulama --------------------------------------------- */

/*
 *  BTR register yerleşimi (bxCAN):
 *      BRP  bit  9:0   -> Prescaler - 1
 *      TS1  bit 19:16  -> BS1 - 1        (maks 16 tq)
 *      TS2  bit 22:20  -> BS2 - 1        (maks  8 tq)
 *      SJW  bit 25:24  -> SJW - 1        (maks  4 tq)
 *      SILM bit 31     -> 1 = silent mod
 */
void CAN_TimingRead(void){
    uint32_t btr = hcan1.Instance->BTR;

    can_timing.prescaler = (uint16_t)((btr & 0x3FFU) + 1U);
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

    can_timing.mismatch = ((can_timing.bs1_tq != CAN_EXP_BS1_TQ) ||
                           (can_timing.bs2_tq != CAN_EXP_BS2_TQ) ||
                           (can_timing.sjw_tq != CAN_EXP_SJW_TQ)) ? 1U : 0U;

    can_timing.sp_warning = ((can_timing.sample_point_x10 < CAN_SP_MIN_X10) ||
                             (can_timing.sample_point_x10 > CAN_SP_MAX_X10)) ? 1U : 0U;

    if (can_timing.mismatch || can_timing.sp_warning){
        __NOP();                                        // <-- breakpoint koyun
    }
}


/* --- TX --------------------------------------------------------------- */

/*
 *  Ring'e yazar, donanıma dokunmaz. ISR içinden çağrılabilir.
 *  Dönüş: 1 = kuyruğa alındı, 0 = kuyruk dolu (frame düştü).
 */
uint8_t CAN_Post(const can_frame_t *frame){
    uint8_t  ok      = 0;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    uint8_t next = (uint8_t)((tx_head + 1U) & CAN_TX_RING_MASK);

    if (next != tx_tail){
        tx_ring[tx_head] = *frame;
        if (tx_ring[tx_head].dlc > 8U) tx_ring[tx_head].dlc = 8U;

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

    if (!can_bus.is_open) return;

    while ((tx_head != tx_tail) && (HAL_CAN_GetTxMailboxesFreeLevel(&hcan1) > 0U)){

        can_frame_t *f = &tx_ring[tx_tail];

        hdr.IDE                = f->ide ? CAN_ID_EXT : CAN_ID_STD;
        hdr.ExtId              = f->ide ? (f->id & 0x1FFFFFFFU) : 0U;
        hdr.StdId              = f->ide ? 0U : (f->id & 0x7FFU);
        hdr.RTR                = f->rtr ? CAN_RTR_REMOTE : CAN_RTR_DATA;
        hdr.DLC                = f->dlc;
        hdr.TransmitGlobalTime = DISABLE;

        if (HAL_CAN_AddTxMessage(&hcan1, &hdr, f->data, &mailbox) != HAL_OK){
            break;                                      // Mailbox kapıldı, sonraki turda dene
        }

        tx_tail = (uint8_t)((tx_tail + 1U) & CAN_TX_RING_MASK);
    }
}


/* --- RX --------------------------------------------------------------- */

static void CAN_RxRingPush(const CAN_RxHeaderTypeDef *hdr, const uint8_t *data){
    uint8_t next = (uint8_t)((rx_head + 1U) & CAN_RX_RING_MASK);

    if (next != rx_tail){
        rx_ring[rx_head].ide = (hdr->IDE == CAN_ID_EXT)    ? 1U : 0U;
        rx_ring[rx_head].rtr = (hdr->RTR == CAN_RTR_REMOTE) ? 1U : 0U;
        rx_ring[rx_head].id  = rx_ring[rx_head].ide ? hdr->ExtId : hdr->StdId;
        rx_ring[rx_head].dlc = (hdr->DLC > 8U) ? 8U : (uint8_t)hdr->DLC;
        memcpy(rx_ring[rx_head].data, data, 8);
        rx_head = next;
    }
    else{
        if (can_stats.rx_dropped < 0xFFFFU) can_stats.rx_dropped++;
    }
}


/* ISR görevi sadece FIFO'yu boşaltmak. */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *h){
    CAN_RxHeaderTypeDef hdr;
    uint8_t             data[8];

    while (HAL_CAN_GetRxFifoFillLevel(h, CAN_RX_FIFO0) > 0U){
        if (HAL_CAN_GetRxMessage(h, CAN_RX_FIFO0, &hdr, data) != HAL_OK) break;
        CAN_RxRingPush(&hdr, data);
    }
}


/*
 *  Frame'leri protokol katmanına verir. Main loop context'inde çalıştığı için
 *  CAN_RxHandler içinden USB'ye yazmak serbesttir.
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


__weak void CAN_RxHandler(const can_frame_t *frame){
    (void)frame;
}


/* --- Hata izleme ------------------------------------------------------ */

/*
 *  Kablo, terminasyon ve hız uyuşmazlığı problemleri buradaki sayaçlardan
 *  anlaşılır. Silent modda TEC artmaz; REC hızı yanlış seçildiğini gösterir.
 *
 *  ABOM = ENABLE olduğu için bus-off'tan dönüş donanım tarafından yapılır.
 */
void CAN_ErrorMonitor(void){
    if (!can_bus.is_open){
        can_stats.tec = can_stats.rec = 0;
        can_stats.error_warning = can_stats.error_passive = can_stats.bus_off = 0;
        return;
    }

    uint32_t esr = hcan1.Instance->ESR;

    can_stats.tec = (uint8_t)((esr >> 16) & 0xFFU);
    can_stats.rec = (uint8_t)((esr >> 24) & 0xFFU);
    can_stats.lec = (uint8_t)((esr >> 4)  & 0x07U);

    can_stats.error_warning = (esr & CAN_ESR_EWGF) ? 1U : 0U;
    can_stats.error_passive = (esr & CAN_ESR_EPVF) ? 1U : 0U;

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

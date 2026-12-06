/*
 *  Can_Auto.c
 */

#include "Can_Auto.h"

can_auto_t can_auto = {0};

/* APB1 = 36 MHz.  bitrate = 36 MHz / (prescaler * (1 + BS1 + BS2)) */
const can_bitrate_t can_rate_table[CAN_RATE_COUNT] = {
    [CAN_RATE_10K]  = {   10000U, 200U, 15U, 2U, 2U },
    [CAN_RATE_20K]  = {   20000U, 100U, 15U, 2U, 2U },
    [CAN_RATE_50K]  = {   50000U,  40U, 15U, 2U, 2U },
    [CAN_RATE_100K] = {  100000U,  20U, 15U, 2U, 2U },
    [CAN_RATE_125K] = {  125000U,  16U, 15U, 2U, 2U },
    [CAN_RATE_250K] = {  250000U,   8U, 15U, 2U, 2U },
    [CAN_RATE_500K] = {  500000U,   4U, 15U, 2U, 2U },     // Grid_IO_Board
    [CAN_RATE_800K] = {  800000U,   3U, 12U, 2U, 2U },     // 15 tq, %86,7
    [CAN_RATE_1M]   = { 1000000U,   2U, 15U, 2U, 2U },
    [CAN_RATE_33K3] = {   33333U,  60U, 15U, 2U, 2U },
    [CAN_RATE_83K3] = {   83333U,  24U, 15U, 2U, 2U },
};

static const char *const rate_text[CAN_RATE_COUNT] = {
    [CAN_RATE_10K]  = "10 kbit/s",
    [CAN_RATE_20K]  = "20 kbit/s",
    [CAN_RATE_50K]  = "50 kbit/s",
    [CAN_RATE_100K] = "100 kbit/s",
    [CAN_RATE_125K] = "125 kbit/s",
    [CAN_RATE_250K] = "250 kbit/s",
    [CAN_RATE_500K] = "500 kbit/s",
    [CAN_RATE_800K] = "800 kbit/s",
    [CAN_RATE_1M]   = "1 Mbit/s",
    [CAN_RATE_33K3] = "33.3 kbit/s",
    [CAN_RATE_83K3] = "83.3 kbit/s",
};

/* Sahada en sık görülenden en aza doğru */
static const uint8_t scan_order[CAN_RATE_COUNT] = {
    CAN_RATE_500K, CAN_RATE_250K, CAN_RATE_125K, CAN_RATE_1M,
    CAN_RATE_100K, CAN_RATE_50K,  CAN_RATE_83K3, CAN_RATE_800K,
    CAN_RATE_20K,  CAN_RATE_33K3, CAN_RATE_10K,
};

static uint8_t  order[CAN_RATE_COUNT];                  // Bu taramanın sırası (son bulunan hız başta)
static uint32_t window_tick    = 0;                     // Adayın açıldığı an
static uint32_t rx_base        = 0;                     // Aday açılınca can_stats.rx_frames
static uint8_t  window_error   = 0;                     // Bu adayda alım hatası görüldü
static uint32_t last_rx_frames = 0;                     // Kilitliyken son görülen frame sayısı
static uint32_t last_valid_tick = 0;                    // Kilitliyken son geçerli frame zamanı

static void CanAuto_BuildOrder(void);
static void CanAuto_TryCandidate(void);
static void CanAuto_Next(void);
static void CanAuto_Lock(void);


/*
 *  Bu çalışmada daha önce bir hıza kilitlenildiyse ilk o denenir
 *  (kablo çıkıp aynı hatta geri takılınca anında kilitlenir).
 *  Kalanlar scan_order sırasıyla. Açılışta son hız bilinmez: RAM'de tutulur.
 */
static void CanAuto_BuildOrder(void){
    uint8_t n = 0;

    if (can_auto.last_rate < CAN_RATE_COUNT){
        order[n++] = can_auto.last_rate;
    }
    for (uint8_t i = 0; i < CAN_RATE_COUNT; i++){
        if (scan_order[i] != can_auto.last_rate){
            order[n++] = scan_order[i];
        }
    }
}


static void CanAuto_TryCandidate(void){
    can_auto.rate = order[can_auto.step];

    CAN_BusClose();
    (void)CAN_BusOpen(&can_rate_table[can_auto.rate], CAN_BUS_SILENT);

    rx_base      = can_stats.rx_frames;                 // BusOpen sayaçları sıfırlar; yine de baz al
    window_error = 0;
    window_tick  = HAL_GetTick();
}


static void CanAuto_Next(void){
    can_auto.step++;
    if (can_auto.step >= CAN_RATE_COUNT){
        can_auto.step = 0;
        if (can_auto.rounds < 0xFFFFU) can_auto.rounds++;
    }
    CanAuto_TryCandidate();
}


/*
 *  Hız bulundu. Kanal bu hızda silent açık.
 *  CAN_AUTO_ACK_WHEN_LOCKED ise normal moda alınır (ACK verilir): hız artık
 *  geçerli CRC'lerle kanıtlandığı için hatta hata frame'i basma riski yoktur.
 */
static void CanAuto_Lock(void){
    can_auto.state     = CAN_AUTO_LOCKED;
    can_auto.last_rate = can_auto.rate;                 // Yeniden taramada ilk bu denenir

#if CAN_AUTO_ACK_WHEN_LOCKED
    CAN_BusClose();
    (void)CAN_BusOpen(&can_rate_table[can_auto.rate], CAN_BUS_NORMAL);
#endif

    last_rx_frames     = can_stats.rx_frames;           // BusOpen sayaçları sıfırladıktan sonra
    last_valid_tick    = HAL_GetTick();
}


void CanAuto_Init(void){
    can_auto.last_rate = CAN_RATE_COUNT;                // Henüz bulunan hız yok

    CanAuto_Start();
}


void CanAuto_Start(void){
    CanAuto_BuildOrder();

    can_auto.state  = CAN_AUTO_SCANNING;
    can_auto.step   = 0;
    can_auto.rounds = 0;

    CanAuto_TryCandidate();
}


void CanAuto_Stop(void){
    can_auto.state = CAN_AUTO_OFF;
}


void CanAuto_Task(void){
    uint32_t now = HAL_GetTick();

    switch (can_auto.state){

        case CAN_AUTO_SCANNING:{
            uint32_t frames = can_stats.rx_frames - rx_base;

            if (CAN_TakeLastError()) window_error = 1;

            if (frames >= CAN_AUTO_LOCK_FRAMES){
                CanAuto_Lock();                         // Birden fazla geçerli CRC: hız kesin
            }
            else if (window_error && (frames == 0U)){
                CanAuto_Next();                         // Hat konuşuyor ama anlayamıyoruz: yanlış hız
            }
            else if ((now - window_tick) >= CAN_AUTO_WINDOW_MS){
                if ((frames == 1U) && !window_error){
                    CanAuto_Lock();                     // Seyrek trafik: tek temiz frame yeterli
                }
                else{
                    CanAuto_Next();                     // Sessiz (veya şüpheli): sıradaki
                }
            }
            break;
        }

        case CAN_AUTO_LOCKED:
            if (can_stats.rx_frames != last_rx_frames){
                last_rx_frames  = can_stats.rx_frames;
                last_valid_tick = now;
            }
            (void)CAN_TakeLastError();                  // LEC'i taze tut (tarama dönüşünde eski hata kalmasın)

            /*
             *  CAN_AUTO_RELOCK_MS boyunca geçerli frame yok:
             *      - hat sessiz (kablo çıktı, düğümler kapandı)  veya
             *      - hat konuşuyor ama anlaşılmıyor (sistem / hız değişti)
             *  İkisinde de yeniden taranır. Kayıtlı hız yine ilk denenir;
             *  aynı hatta geri takılınca anında kilitlenir.
             */
            if ((now - last_valid_tick) >= CAN_AUTO_RELOCK_MS){
                CanAuto_Start();
            }
            break;

        default:
            break;
    }
}


const char *CanAuto_RateText(uint8_t rate){
    return (rate < CAN_RATE_COUNT) ? rate_text[rate] : "?";
}

/*
 *  Can_Auto.h
 *  Otomatik bit hızı tespiti (auto-baud)  --  bilinmeyen hatta yazılım değiştirmeden dinleme
 *
 *  Yöntem:
 *      Aday hızlar sırayla SILENT modda denenir. Silent modda bxCAN hatta hiç
 *      bit basmaz (ACK yok, hata frame'i yok); yanlış hız denenirken karşı
 *      sistem rahatsız edilmez.
 *
 *      Her aday için:
 *          - CRC'si geçerli CAN_AUTO_LOCK_FRAMES frame geldi  -> hız doğru, kilitlen
 *          - frame gelmeden stuff / form / CRC hatası geldi  -> hız yanlış, sıradaki
 *          - CAN_AUTO_WINDOW_MS boyunca hiçbir şey yok        -> hat sessiz, sıradaki
 *
 *      Kalıcı kayıt yoktur: her açılışta hız baştan taranır (flash yazılmaz).
 *
 *      Kilitliyken CAN_AUTO_RELOCK_MS boyunca geçerli frame gelmezse (hat
 *      sessizleşti, kablo çıktı veya sistem / hız değişti) tarama kendiliğinden
 *      yeniden başlar; son bulunan hız (RAM'de) ilk sırada denenir.
 *
 *  Sınırlar:
 *      - Hatta trafik olmalı; sessiz hatta hız bulunamaz (tarama sürer).
 *      - Tarama sırasında hatta tek düğüm varsa: silent modda ACK vermediğimiz
 *        için o düğüm aynı frame'i tekrarlar. Error passive'e düştüğünde frame'leri
 *        geçerli görünür ve hız yine bulunur; kilitlendikten sonra
 *        CAN_AUTO_ACK_WHEN_LOCKED = 1 ise ACK verilir ve düğüm normale döner.
 *      - Sadece klasik CAN; CAN FD frame'leri hata olarak görünür.
 *
 *  Hızlar (APB1 = 36 MHz):
 *      18 tq ailesi (BS1 15, BS2 2, SJW 2, %88,9): 10k..1M (800k hariç), 33,3k, 83,3k
 *      800 kbit/s: 15 tq (BS1 12, BS2 2, SJW 2, %86,7) -> prescaler 3
 */

#ifndef CAN_AUTO_H_
#define CAN_AUTO_H_

#include "main.h"
#include "Can_Bx.h"

/*
 *  Sıralama SLCAN 'S' komutuyla aynıdır (S0..S8).
 *  Son ikisi sadece otomatik taramada kullanılır.
 */
typedef enum{
    CAN_RATE_10K = 0,                           // S0
    CAN_RATE_20K,                               // S1
    CAN_RATE_50K,                               // S2
    CAN_RATE_100K,                              // S3
    CAN_RATE_125K,                              // S4
    CAN_RATE_250K,                              // S5
    CAN_RATE_500K,                              // S6
    CAN_RATE_800K,                              // S7
    CAN_RATE_1M,                                // S8
    CAN_RATE_33K3,                              // GMLAN tek telli hatlar
    CAN_RATE_83K3,                              // Bazı araç konfor hatları
    CAN_RATE_COUNT
} can_rate_e;

#define CAN_RATE_SLCAN_COUNT    9U              // S0..S8
#define CAN_RATE_DEFAULT        CAN_RATE_500K

typedef enum{
    CAN_AUTO_OFF = 0,                           // Elle seçim (SLCAN S / O / L / C)
    CAN_AUTO_SCANNING,                          // Hız aranıyor
    CAN_AUTO_LOCKED,                            // Hız bulundu, dinleniyor
} can_auto_state_e;

/*
 *  Kilitlendikten sonra ACK ver (1) / verme (0).
 *
 *  Tarama her zaman silent yapılır. Hız bulunduktan sonra:
 *      1 -> kanal NORMAL moda alınır; monitör her geçerli frame'e ACK verir.
 *           Hatta tek düğüm kalsa bile (diğeri çıkarıldı / resette) o düğüm
 *           ACK alıp normal çalışmaya devam eder, mesajları ekranda akar.
 *           Monitör hatta bir düğüm gibi görünür (sadece ACK ve hata frame'i
 *           basar, kendiliğinden veri göndermez).
 *      0 -> kanal silent kalır; hatta HİÇ bit basılmaz. Tek düğüm kalırsa o
 *           düğüm ACK alamaz ve aynı frame'i durmadan tekrarlar.
 */
#define CAN_AUTO_ACK_WHEN_LOCKED    1U

#define CAN_AUTO_WINDOW_MS      1000U           // Bir adayda en uzun bekleme (hat sessizse)
#define CAN_AUTO_LOCK_FRAMES    2U              // Kilitlenmek için gereken geçerli frame
#define CAN_AUTO_RELOCK_MS      3000U           // Kilitliyken bu süre geçerli frame yoksa yeniden tara

typedef struct{
    uint8_t  state;                             // can_auto_state_e
    uint8_t  rate;                              // Denenen / kilitlenen / elle seçilen hız (can_rate_e)
    uint8_t  last_rate;                         // Son kilitlenilen hız (CAN_RATE_COUNT = henüz yok)
    uint8_t  step;                              // Tarama sırasındaki konum
    uint16_t rounds;                            // Tamamlanan tam tur sayısı
} can_auto_t;

extern can_auto_t          can_auto;
extern const can_bitrate_t can_rate_table[CAN_RATE_COUNT];

void        CanAuto_Init(void);                 // Taramayı baştan başlat
void        CanAuto_Start(void);                // Taramayı (yeniden) başlat  -- SLCAN 'A'
void        CanAuto_Stop(void);                 // Elle moda geç (kanala dokunmaz)
void        CanAuto_Task(void);                 // Ana döngü
const char *CanAuto_RateText(uint8_t rate);     // "500 kbit/s", "1 Mbit/s" ...

#endif /* CAN_AUTO_H_ */

/*
 *  Ssd1306.h
 *  SSD1306 128x64 OLED sürücüsü  (Soft_I2c üzerinden, adres 0x3C)
 *
 *  Ekran 8 sayfadan (page) oluşur; her sayfa 8 piksel yüksekliğinde bir
 *  metin satırıdır. 5x7 font + 1 boşluk = 6 piksel -> satır başına 21 karakter.
 *
 *  Katman sınırı:
 *      Ssd1306.c -> çerçeve tamponu, font, sayfa gönderimi
 *      Display.c -> ne gösterileceği (durum satırları, frame günlüğü)
 *
 *  Gönderim bloklamaz şekilde bölünür: Ssd1306_Task() her çağrıda en fazla
 *  bir "kirli" sayfayı (128 byte) gönderir.
 */

#ifndef SSD1306_H_
#define SSD1306_H_

#include "main.h"

#define SSD1306_I2C_ADDR    0x3CU               // Varsayılan adres
#define SSD1306_I2C_ADDR_2  0x3DU               // Bazı modüllerde (DC/SA0 pini yüksek)
#define SSD1306_WIDTH       128U
#define SSD1306_HEIGHT      64U
#define SSD1306_PAGES       (SSD1306_HEIGHT / 8U)

/*
 *  Montaj yönü: 1 = ekran 180° döndürülür (modül ters takılı).
 *  Yazılar ters görünüyorsa bu değeri değiştirmek yeterli.
 */
#define SSD1306_FLIP_180    1U

#define SSD1306_CHAR_W      6U                  // 5 piksel font + 1 boşluk
#define SSD1306_LINE_CHARS  (SSD1306_WIDTH / SSD1306_CHAR_W)    // 21

typedef struct{
    uint8_t address;                            // Cevap veren I2C adresi (0x3C / 0x3D)
    uint8_t present;                            // 1 = açılışta ACK alındı
    uint8_t dirty;                              // bit n = sayfa n gönderilmeli
} ssd1306_t;

extern ssd1306_t ssd1306;

void Ssd1306_Init(void);                        // Başlatma dizisi + ekranı temizle
void Ssd1306_ClearLine(uint8_t page);           // Bir satırı tamponda temizle
void Ssd1306_WriteLine(uint8_t page, const char *s);    // Satırı yaz (kalanı temizlenir)
void Ssd1306_Task(void);                        // En fazla 1 kirli sayfayı gönder

#endif /* SSD1306_H_ */

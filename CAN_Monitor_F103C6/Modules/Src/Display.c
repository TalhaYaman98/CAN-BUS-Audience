/*
 *  Display.c
 */

#include "Display.h"
#include "Ssd1306.h"
#include "Launching.h"
#include "Can_Auto.h"
#include <string.h>

static char    log_lines[DISPLAY_LOG_LINES][DISPLAY_LINE_LEN];
static uint8_t log_head  = 0;                           // Bir sonraki yazılacak satır (en eski)
static uint8_t log_count = 0;
static uint8_t log_dirty = 0;
static uint8_t idle_shown = 0;                          // 1 = "Hat bekleniyor" ekranda
static uint32_t refresh_tick    = 0;
static uint32_t last_frame_tick = 0;                    // Son frame (RX/TX) zamanı

static const char HEX_CHARS[] = "0123456789ABCDEF";

static uint8_t PutText(char *dst, uint8_t pos, const char *s);
static uint8_t PutDec(char *dst, uint8_t pos, uint32_t v, uint8_t digits);
static void    Display_DrawStatus(void);
static void    Display_DrawLog(void);


/* --- Küçük yazı yardımcıları (printf yok: C6'da flash dar) ------------ */

static uint8_t PutText(char *dst, uint8_t pos, const char *s){
    while ((*s != '\0') && (pos < (DISPLAY_LINE_LEN - 1U))){
        dst[pos++] = *s++;
    }
    dst[pos] = '\0';
    return pos;
}


/* Sabit genişlikte, başı sıfırlı onluk sayı (taşarsa en büyük değer) */
static uint8_t PutDec(char *dst, uint8_t pos, uint32_t v, uint8_t digits){
    uint32_t limit = 1;

    for (uint8_t i = 0; i < digits; i++) limit *= 10U;
    if (v >= limit) v = limit - 1U;

    for (int8_t i = (int8_t)(digits - 1U); i >= 0; i--){
        if ((pos + (uint8_t)i) < (DISPLAY_LINE_LEN - 1U)){
            dst[pos + (uint8_t)i] = (char)('0' + (v % 10U));
        }
        v /= 10U;
    }
    pos = (uint8_t)(pos + digits);
    if (pos > (DISPLAY_LINE_LEN - 1U)) pos = DISPLAY_LINE_LEN - 1U;
    dst[pos] = '\0';
    return pos;
}


/* --- Public ----------------------------------------------------------- */

void Display_Init(void){
    memset(log_lines, 0, sizeof(log_lines));
    log_head  = 0;
    log_count = 0;
    log_dirty = 1;

    Ssd1306_Init();
    Ssd1306_WriteLine(0, DISPLAY_TITLE);
    Ssd1306_WriteLine(1, "UART 115200 / SLCAN");
    Ssd1306_WriteLine(DISPLAY_IDLE_LINE, "Hiz araniyor...");
    idle_shown = 1;

    refresh_tick    = HAL_GetTick();
    last_frame_tick = refresh_tick;
}


/*
 *  Frame'i tek satırlık metne çevirip günlük ring'ine yazar.
 *  Sadece RAM'e yazar; I2C trafiği Display_Task'ta, periyodik olarak yapılır.
 */
void Display_LogFrame(const can_frame_t *f, display_dir_e dir){
    char   *s = log_lines[log_head];
    uint8_t n = 0;

    s[n++] = (dir == DISPLAY_DIR_TX) ? '>' : '<';

    if (f->ide){
        for (int8_t i = 7; i >= 0; i--) s[n++] = HEX_CHARS[(f->id >> (i * 4)) & 0x0FU];
    }
    else{
        for (int8_t i = 2; i >= 0; i--) s[n++] = HEX_CHARS[(f->id >> (i * 4)) & 0x0FU];
    }
    s[n++] = ' ';

    if (f->rtr){
        s[n++] = 'R'; s[n++] = 'T'; s[n++] = 'R';
    }
    else{
        for (uint8_t i = 0; (i < f->dlc) && ((n + 2U) <= (DISPLAY_LINE_LEN - 1U)); i++){
            s[n++] = HEX_CHARS[(f->data[i] >> 4) & 0x0FU];
            s[n++] = HEX_CHARS[f->data[i] & 0x0FU];
        }
    }
    s[n] = '\0';

    log_head = (uint8_t)((log_head + 1U) % DISPLAY_LOG_LINES);
    if (log_count < DISPLAY_LOG_LINES) log_count++;
    log_dirty       = 1;
    idle_shown      = 0;
    last_frame_tick = HAL_GetTick();
}


/*
 *  0. satır: başlık.
 *  1. satır: hız ve kaynağı
 *            "Araniyor:250 kbit/s"   otomatik tarama sürüyor (denenen hız)
 *            "Hiz:500 kbit/s (oto)"  otomatik bulundu
 *            "Hiz:500 kbit/s (L)"    elle, dinleyici modu
 *            "Hiz:500 kbit/s (O)"    elle, normal mod
 *  2. satır: R = hattan alınan frame, T = PC'den hatta gönderilen frame,
 *            hata alanı: OK / WR (warning) / EP (error passive) / BO (bus-off)
 */
static void Display_DrawStatus(void){
    char    s[DISPLAY_LINE_LEN];
    uint8_t n;

    Ssd1306_WriteLine(0, DISPLAY_TITLE);

    if (bridge.can.auto_state == CAN_AUTO_SCANNING){
        n = PutText(s, 0, "Araniyor:");
        n = PutText(s, n, CanAuto_RateText(bridge.can.rate));
    }
    else{
        n = PutText(s, 0, "Hiz:");
        n = PutText(s, n, CanAuto_RateText(bridge.can.rate));
        if (bridge.can.auto_state == CAN_AUTO_LOCKED) n = PutText(s, n, " (oto)");
        else if (bridge.can.is_open)                  n = PutText(s, n, bridge.can.silent ? " (L)" : " (O)");
    }
    Ssd1306_WriteLine(1, s);

    n = PutText(s, 0, "R:");
    n = PutDec (s, n, bridge.comm.rx_frames, 5U);
    n = PutText(s, n, " T:");
    n = PutDec (s, n, bridge.comm.tx_frames, 5U);
    n = PutText(s, n, " ");
    if (bridge.comm.bus_off)            n = PutText(s, n, "BO");
    else if (bridge.comm.error_passive) n = PutText(s, n, "EP");
    else if (bridge.comm.error_warning) n = PutText(s, n, "WR");
    else                                n = PutText(s, n, "OK");
    Ssd1306_WriteLine(2, s);
}


/*
 *  Günlük satırları: en eski üstte, en yeni altta.
 *
 *  Hat sessizken (idle_shown) son satır "Hat bekleniyor..." / "Kanal kapali"
 *  için ayrılır ve günlüğün son DISPLAY_LOG_LINES - 1 frame'i yerinde kalır:
 *  hat koptuğunda en son ne geldiği ekranda görülmeye devam eder.
 */
static void Display_DrawLog(void){
    uint8_t rows  = idle_shown ? (uint8_t)(DISPLAY_LOG_LINES - 1U) : DISPLAY_LOG_LINES;
    uint8_t shown = (log_count < rows) ? log_count : rows;
    uint8_t first = (uint8_t)((log_head + DISPLAY_LOG_LINES - shown) % DISPLAY_LOG_LINES);

    for (uint8_t row = 0; row < rows; row++){
        uint8_t page = (uint8_t)(DISPLAY_STATUS_LINES + row);

        if (row < shown){
            Ssd1306_WriteLine(page, log_lines[(first + row) % DISPLAY_LOG_LINES]);
        }
        else{
            Ssd1306_ClearLine(page);
        }
    }

    if (idle_shown){
        const char *msg;

        if (bridge.can.auto_state == CAN_AUTO_SCANNING) msg = "Hiz araniyor...";
        else if (bridge.can.is_open)                    msg = "Hat bekleniyor...";
        else                                            msg = "Kanal kapali";

        Ssd1306_WriteLine(DISPLAY_IDLE_LINE, msg);
    }
}


void Display_Task(void){
    uint32_t now = HAL_GetTick();

    if ((now - refresh_tick) >= DISPLAY_PERIOD_MS){
        refresh_tick = now;

        Display_DrawStatus();                           // Değişmeyen satır I2C'ye gitmez

        if (!idle_shown && ((now - last_frame_tick) >= DISPLAY_IDLE_TIMEOUT_MS)){
            idle_shown = 1;                             // Hat sessizleşti
            log_dirty  = 1;
        }

        /* Sessizken de çiz: kanal açılıp kapanırsa son satır güncellenir (değişmeyen satır gitmez) */
        if (log_dirty || idle_shown){
            log_dirty = 0;
            Display_DrawLog();
        }
    }

    Ssd1306_Task();                                     // En fazla 1 sayfa
}

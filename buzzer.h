#ifndef BUZZER_H
#define BUZZER_H

#include "stm32l1xx_hal.h"

// Định nghĩa cấu trúc nốt nhạc
typedef struct {
    uint16_t frequency; // Tần số (Hz)
    uint16_t duration;  // Thời gian (ms)
} Tone_TypeDef;

// Định nghĩa các hằng số nốt nhạc cơ bản
// Định nghĩa các hằng số nốt nhạc cơ bản (Đã bổ sung đầy đủ quãng 4 và 5)
#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_B4  494

#define NOTE_C5  523
#define NOTE_D5  587  // <--- Đã bổ sung nốt D5 bị thiếu
#define NOTE_E5  659
#define NOTE_F5  698  // Bổ sung thêm F5
#define NOTE_G5  784
#define NOTE_A5  880  // Bổ sung thêm A5
#define NOTE_B5  988  // Bổ sung thêm B5

#define NOTE_C6  1047
#define NOTE_E6  1319

// Danh sách âm thanh chuẩn từ giao diện Menu
typedef enum {
    BUZZER_SOUND_CLICK = 0,
    BUZZER_SOUND_BANG,
    BUZZER_SOUND_USB_CONNECTED,
    BUZZER_SOUND_USB_DISCONNECTED,
    BUZZER_SOUND_LETS_GO,
    BUZZER_SOUND_STARTUP,
    BUZZER_SOUND_3BEEP,
    BUZZER_SOUND_WELCOME,
    BUZZER_SOUND_GOODBYE,
    BUZZER_SOUND_HIGHSCORE,
    BUZZER_SOUND_LOWSCORE,
    BUZZER_SOUND_SUPER_MARIO,
    BUZZER_SOUND_MERRY_CHRISTMAS,
    BUZZER_SOUND_MAX
} buzzer_sound_t;

// Khai báo extern các mảng giai điệu
extern const Tone_TypeDef tones_click[];
extern const Tone_TypeDef tones_bang[];
extern const Tone_TypeDef tones_usb_connected[];
extern const Tone_TypeDef tones_usb_disconnected[];
extern const Tone_TypeDef tones_lets_go[];
extern const Tone_TypeDef tones_startup[];
extern const Tone_TypeDef tones_3beep[];
extern const Tone_TypeDef tones_welcome[];
extern const Tone_TypeDef tones_goodbye[];
extern const Tone_TypeDef tones_highscore[];
extern const Tone_TypeDef tones_lowscore[];
extern const Tone_TypeDef tones_smb[];
extern const Tone_TypeDef tones_merry_christmas[];

// Các hàm giao tiếp của Layer Buzzer
void Buzzer_Init(TIM_HandleTypeDef *htim);
void Buzzer_Play(buzzer_sound_t sound);
void Buzzer_Process(void);
void Buzzer_Stop(void);

#endif /* BUZZER_H */

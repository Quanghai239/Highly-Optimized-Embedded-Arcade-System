#include "buzzer.h"

static TIM_HandleTypeDef *buzzer_htim;
static const Tone_TypeDef *current_melody = NULL;
static uint16_t current_note_index = 0;
static uint32_t note_start_time = 0;
static uint8_t is_playing = 0;

/* ====================================================================
 * ĐỊNH NGHĨA CÁC BẢN NHẠC (Kết thúc bằng {0, 0})
 * ==================================================================== */

const Tone_TypeDef tones_click[] = { {2000, 30}, {0, 0} };
const Tone_TypeDef tones_bang[]  = { {300, 40}, {150, 40}, {80, 50}, {0, 0} };
const Tone_TypeDef tones_startup[] = { {NOTE_C5, 100}, {NOTE_E5, 100}, {NOTE_G5, 100}, {NOTE_C6, 300}, {0, 0} };
const Tone_TypeDef tones_lowscore[] = { {NOTE_G4, 250}, {NOTE_F4, 250}, {NOTE_E4, 250}, {NOTE_C4, 500}, {0, 0} };
const Tone_TypeDef tones_smb[] = { {NOTE_E5, 150}, {NOTE_E5, 150}, {0, 50}, {NOTE_E5, 150}, {0, 50}, {NOTE_C5, 150}, {NOTE_E5, 150}, {0, 50}, {NOTE_G5, 300}, {0, 0} };

const Tone_TypeDef tones_usb_connected[]    = { {NOTE_C5, 100}, {NOTE_E5, 100}, {NOTE_G5, 100}, {0, 0} };
const Tone_TypeDef tones_usb_disconnected[] = { {NOTE_G5, 100}, {NOTE_E5, 100}, {NOTE_C5, 100}, {0, 0} };
const Tone_TypeDef tones_lets_go[]          = { {NOTE_C5, 100}, {NOTE_G5, 100}, {NOTE_C6, 200}, {0, 0} };
const Tone_TypeDef tones_3beep[]            = { {NOTE_C6, 100}, {0, 50}, {NOTE_C6, 100}, {0, 50}, {NOTE_C6, 100}, {0, 0} };
const Tone_TypeDef tones_welcome[]          = { {NOTE_C5, 200}, {NOTE_E5, 200}, {NOTE_G5, 400}, {0, 0} };
const Tone_TypeDef tones_goodbye[]          = { {NOTE_G5, 200}, {NOTE_E5, 200}, {NOTE_C5, 400}, {0, 0} };
const Tone_TypeDef tones_highscore[]        = { {NOTE_C5, 100}, {NOTE_E5, 100}, {NOTE_G5, 100}, {NOTE_C6, 100}, {NOTE_E6, 400}, {0, 0} };
const Tone_TypeDef tones_merry_christmas[]  = { {NOTE_G4, 250}, {NOTE_C5, 250}, {NOTE_C5, 125}, {NOTE_D5, 125}, {NOTE_C5, 250}, {NOTE_B4, 250}, {NOTE_A4, 500}, {0, 0} };

/* ====================================================================
 * HÀM KHỞI TẠO VÀ XỬ LÝ PHẦN CỨNG
 * ==================================================================== */
void Buzzer_Init(TIM_HandleTypeDef *htim) {
    buzzer_htim = htim;
    HAL_TIM_PWM_Stop(buzzer_htim, TIM_CHANNEL_3);
}

static void Buzzer_SetFrequency(uint16_t freq) {
    uint32_t arr_val; // Khai báo chuẩn C89 ở đầu block

    if (freq == 0) {
        __HAL_TIM_SET_COMPARE(buzzer_htim, TIM_CHANNEL_3, 0);
    } else {
        arr_val = (1000000 / freq) - 1;
        __HAL_TIM_SET_AUTORELOAD(buzzer_htim, arr_val);
        __HAL_TIM_SET_COMPARE(buzzer_htim, TIM_CHANNEL_3, arr_val / 2);
    }
}

void Buzzer_Play(buzzer_sound_t sound) {
    switch (sound) {
        case BUZZER_SOUND_CLICK:             current_melody = tones_click; break;
        case BUZZER_SOUND_BANG:              current_melody = tones_bang; break;
        case BUZZER_SOUND_USB_CONNECTED:     current_melody = tones_usb_connected; break;
        case BUZZER_SOUND_USB_DISCONNECTED:  current_melody = tones_usb_disconnected; break;
        case BUZZER_SOUND_LETS_GO:           current_melody = tones_lets_go; break;
        case BUZZER_SOUND_STARTUP:           current_melody = tones_startup; break;
        case BUZZER_SOUND_3BEEP:             current_melody = tones_3beep; break;
        case BUZZER_SOUND_WELCOME:           current_melody = tones_welcome; break;
        case BUZZER_SOUND_GOODBYE:           current_melody = tones_goodbye; break;
        case BUZZER_SOUND_HIGHSCORE:         current_melody = tones_highscore; break;
        case BUZZER_SOUND_LOWSCORE:          current_melody = tones_lowscore; break;
        case BUZZER_SOUND_SUPER_MARIO:       current_melody = tones_smb; break;
        case BUZZER_SOUND_MERRY_CHRISTMAS:   current_melody = tones_merry_christmas; break;
        default: return;
    }

    current_note_index = 0;
    is_playing = 1;
    note_start_time = HAL_GetTick();

    Buzzer_SetFrequency(current_melody[0].frequency);
    HAL_TIM_PWM_Start(buzzer_htim, TIM_CHANNEL_3);
}

void Buzzer_Process(void) {
    uint32_t current_time;     // Khai báo chuẩn C89 lên ĐẦU hàm
    uint16_t current_duration; // Khai báo chuẩn C89 lên ĐẦU hàm

    if (!is_playing || current_melody == NULL) return;

    current_time = HAL_GetTick();
    current_duration = current_melody[current_note_index].duration;

    if (current_time - note_start_time >= current_duration) {
        current_note_index++;
        note_start_time = current_time;

        if (current_melody[current_note_index].duration == 0) {
            Buzzer_Stop();
        } else {
            Buzzer_SetFrequency(current_melody[current_note_index].frequency);
        }
    }
}

void Buzzer_Stop(void) {
    is_playing = 0;
    current_melody = NULL;
    HAL_TIM_PWM_Stop(buzzer_htim, TIM_CHANNEL_3);
}

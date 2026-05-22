#include "game_archery.h"
#include "chuongtrinhchinh.h"
#include "oled_ak.h"
#include "buzzer.h"
#include "stm32l1xx_hal.h"

#define APP_ABS(x) ((x) < 0 ? -(x) : (x))

/* ====================================================================
 * BỘ NHỚ CỤC BỘ (STATIC) NỘI BỘ GAME
 * ==================================================================== */
static uint8_t is_game_initialized = 0;

static uint8_t game_select_cursor = 0;
static uint8_t game_mode = 0;

static uint8_t is_shooting = 0;
static uint8_t is_exploding = 0;
static uint8_t explode_x = 0;
static int16_t explode_y = 0;

static int16_t arrow_x_10 = 0;
static int16_t prev_arrow_x_10 = 0;
static int16_t bow_y = 25;
static int16_t arrow_y = 25;

static const int16_t ARROW_SPEED_10 = 150;
static const int16_t METEOR_SPEED_10 = 8;

static uint16_t score = 0;

/* MẢNG LƯU KỶ LỤC: 2 chế độ (Mode 0, Mode 1) x 3 hạng (Top 1, 2, 3) */
static uint16_t highscores[2][3] = {{0, 0, 0}, {0, 0, 0}};
static uint8_t leaderboard_cursor = 0; // Con trỏ Menu Kỷ lục

#define MAX_METEORS 5
typedef struct {
    int16_t x_10;
    int16_t y;
    uint8_t active;
} Meteor_t;

static Meteor_t meteors[MAX_METEORS];
static uint32_t last_spawn_tick = 0;

/* ====================================================================
 * THUẬT TOÁN RANDOM RTOS
 * ==================================================================== */
static uint32_t game_seed = 12345;

static uint16_t App_Random(void) {
    game_seed = (game_seed * 1103515245) + 12345;
    return (uint16_t)(game_seed >> 16);
}

/* ====================================================================
 * MÔ ĐUN QUẢN LÝ BỘ NHỚ EEPROM (TOP 3 LEADERBOARD)
 * ==================================================================== */
#define EEPROM_BASE_ADDR 0x08080000

static void EEPROM_Load_HighScores(void) {
    int m, r;
    uint32_t addr = EEPROM_BASE_ADDR;
    for (m = 0; m < 2; m++) {
        for (r = 0; r < 3; r++) {
            uint32_t val = *(__IO uint32_t *)addr;
            if (val == 0xFFFFFFFF || val > 30000) {
                highscores[m][r] = 0; // RAM trống hoặc lỗi thì đưa về 0
            } else {
                highscores[m][r] = (uint16_t)val;
            }
            addr += 4; // Tăng địa chỉ lên 1 Word (4 bytes)
        }
    }
}

static void EEPROM_Save_HighScores(void) {
    int m, r;
    uint32_t addr = EEPROM_BASE_ADDR;
    HAL_FLASHEx_DATAEEPROM_Unlock();
    for (m = 0; m < 2; m++) {
        for (r = 0; r < 3; r++) {
            HAL_FLASHEx_DATAEEPROM_Program(FLASH_TYPEPROGRAMDATA_WORD, addr, (uint32_t)highscores[m][r]);
            addr += 4;
        }
    }
    HAL_FLASHEx_DATAEEPROM_Lock();
}

static void Add_New_Score(uint8_t mode, uint16_t new_score) {
    // Thuật toán sàng lọc và đẩy kỷ lục cũ xuống
    if (new_score > highscores[mode][0]) {
        highscores[mode][2] = highscores[mode][1]; // Top 2 thành Top 3
        highscores[mode][1] = highscores[mode][0]; // Top 1 thành Top 2
        highscores[mode][0] = new_score;           // Top 1 mới
        EEPROM_Save_HighScores();
    }
    else if (new_score > highscores[mode][1] && new_score != highscores[mode][0]) {
        highscores[mode][2] = highscores[mode][1];
        highscores[mode][1] = new_score;
        EEPROM_Save_HighScores();
    }
    else if (new_score > highscores[mode][2] && new_score != highscores[mode][1]) {
        highscores[mode][2] = new_score;
        EEPROM_Save_HighScores();
    }
}

/* ====================================================================
 * CÁC HÀM ĐỒ HỌA PIXEL
 * ==================================================================== */
static void In_Chi_So(uint8_t x, uint8_t y, const char* text, uint16_t num) {
    char buf[20];
    uint8_t i = 0;
    while(text[i] != '\0') { buf[i] = text[i]; i++; }
    if (num == 0) { buf[i++] = '0'; }
    else {
        char rev[6]; uint8_t j = 0;
        while(num > 0) { rev[j++] = (num % 10) + '0'; num /= 10; }
        while(j > 0) { buf[i++] = rev[--j]; }
    }
    buf[i] = '\0';
    OLED_AK_SetCursor(x, y);
    OLED_AK_WriteString(buf);
}

static void Draw_Pixel_Bow_Perfect(uint8_t x, uint8_t y) {
    OLED_AK_DrawLine(x, y - 7, x, y + 7, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x, y - 7, x + 4, y - 4, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 4, y - 4, x + 6, y - 1, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 6, y - 1, x + 6, y + 1, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 6, y + 1, x + 4, y + 4, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 4, y + 4, x, y + 7, OLED_AK_COLOR_WHITE);
}

static void Draw_Pixel_Arrow_Fixed(int16_t x, int16_t y) {
    OLED_AK_DrawLine(x, y, x + 11, y, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawPixel(x + 10, y - 1, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawPixel(x + 10, y + 1, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawPixel(x + 1, y - 1, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawPixel(x + 1, y + 1, OLED_AK_COLOR_WHITE);
    if (is_shooting) {
        OLED_AK_DrawPixel(x - 3, y, OLED_AK_COLOR_WHITE);
        OLED_AK_DrawPixel(x - 6, y, OLED_AK_COLOR_WHITE);
    }
}

static void Draw_Meteoroid(uint8_t x, int16_t y) {
    OLED_AK_DrawRect(x, (uint8_t)(y - 4), 10, 9, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 3, (uint8_t)(y - 4), x + 3, (uint8_t)(y + 4), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 6, (uint8_t)(y - 4), x + 6, (uint8_t)(y + 4), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x, (uint8_t)(y - 1), x + 9, (uint8_t)(y - 1), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x, (uint8_t)(y + 2), x + 9, (uint8_t)(y + 2), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 12, (uint8_t)(y - 2), x + 16, (uint8_t)(y - 2), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x + 11, (uint8_t)(y + 1), x + 15, (uint8_t)(y + 1), OLED_AK_COLOR_WHITE);
}

static void Draw_Bang(uint8_t x, int16_t y) {
    OLED_AK_DrawLine(x - 8, (uint8_t)(y - 8), x + 8, (uint8_t)(y + 8), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x - 8, (uint8_t)(y + 8), x + 8, (uint8_t)(y - 8), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x, (uint8_t)(y - 10), x, (uint8_t)(y + 10), OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(x - 10, (uint8_t)y, x + 10, (uint8_t)y, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(x - 3, (uint8_t)(y - 3), 7, 7, OLED_AK_COLOR_BLACK);
    OLED_AK_DrawRect(x - 2, (uint8_t)(y - 2), 5, 5, OLED_AK_COLOR_WHITE);
}

static void Draw_Game_UI() {
    int i;
    OLED_AK_DrawRect(0, 0, 127, 50, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawRect(1, 1, 125, 48, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(22, 0, 22, 50, OLED_AK_COLOR_WHITE);

    for (i = 5; i < 50; i += 5) {
        OLED_AK_DrawLine(20, i, 24, i, OLED_AK_COLOR_WHITE);
    }

    In_Chi_So(2, 54, "Score:", score);
    OLED_AK_SetCursor(75, 54);
    if (game_mode == 0) OLED_AK_WriteString("Win:100");
    else OLED_AK_WriteString("Win:INF");
}

/* ====================================================================
 * GIAO DIỆN BẢNG XẾP HẠNG (LEADERBOARD)
 * ==================================================================== */
void Archery_Leaderboard_Select_Handler(uint32_t events) {
    if (!is_game_initialized) {
        EEPROM_Load_HighScores();
        is_game_initialized = 1;
    }

    if (events & EVT_BIT_UP) {
        leaderboard_cursor = (leaderboard_cursor == 0) ? 1 : 0;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
    if (events & EVT_BIT_DOWN) {
        leaderboard_cursor = (leaderboard_cursor == 1) ? 0 : 1;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }

    OLED_AK_SetCursor(26, 4);
    OLED_AK_WriteString("LEADERBOARD");
    OLED_AK_DrawRect(5, 18, 118, 16, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(10, 22);
    OLED_AK_WriteString("OPT 1: FIXED 100P");
    OLED_AK_DrawRect(5, 38, 118, 16, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(10, 42);
    OLED_AK_WriteString("OPT 2: ENDLESS");

    if (leaderboard_cursor == 0) {
        OLED_AK_DrawRect(4, 17, 120, 18, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(112, 22); OLED_AK_WriteString("<");
    } else {
        OLED_AK_DrawRect(4, 37, 120, 18, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(112, 42); OLED_AK_WriteString("<");
    }

    if (events & EVT_BIT_SHOOT) {
        Buzzer_Play(BUZZER_SOUND_CLICK);
        current_state = STATE_LEADERBOARD_VIEW; // Vào xem Top 3
    }
}

void Archery_Leaderboard_View_Handler(uint32_t events) {
    OLED_AK_DrawRect(0, 0, 127, 63, OLED_AK_COLOR_WHITE);

    OLED_AK_SetCursor(14, 4);
    if (leaderboard_cursor == 0) OLED_AK_WriteString("TOP: FIXED 100P");
    else OLED_AK_WriteString("TOP: ENDLESS");

    OLED_AK_DrawLine(10, 14, 118, 14, OLED_AK_COLOR_WHITE);

    // Hiển thị mảng kỷ lục theo đúng chế độ đã chọn
    In_Chi_So(24, 20, "1ST: ", highscores[leaderboard_cursor][0]);
    In_Chi_So(24, 32, "2ND: ", highscores[leaderboard_cursor][1]);
    In_Chi_So(24, 44, "3RD: ", highscores[leaderboard_cursor][2]);

    if (events & EVT_BIT_SHOOT) {
        Buzzer_Play(BUZZER_SOUND_CLICK);
        current_state = STATE_MAIN_MENU; // Thoát ra Menu chính
    }
}

/* ====================================================================
 * KIẾN TRÚC FSM THỰC THI GAME BẮN CUNG
 * ==================================================================== */

void Archery_Game_Select_Handler(uint32_t events) {
    int i;

    if (!is_game_initialized) {
        EEPROM_Load_HighScores(); // Load lại mảng EEPROM thay vì 1 biến
        is_game_initialized = 1;
    }

    if (events & EVT_BIT_UP) {
        game_select_cursor = (game_select_cursor == 0) ? 1 : 0;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
    if (events & EVT_BIT_DOWN) {
        game_select_cursor = (game_select_cursor == 1) ? 0 : 1;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }

    OLED_AK_SetCursor(22, 4);
    OLED_AK_WriteString("ARCHERY OPTIONS");
    OLED_AK_DrawRect(5, 18, 118, 16, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(10, 22);
    OLED_AK_WriteString("OPT 1: FIXED 100P");
    OLED_AK_DrawRect(5, 38, 118, 16, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(10, 42);
    OLED_AK_WriteString("OPT 2: ENDLESS MODE");

    if (game_select_cursor == 0) {
        OLED_AK_DrawRect(4, 17, 120, 18, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(112, 22); OLED_AK_WriteString("<");
    } else {
        OLED_AK_DrawRect(4, 37, 120, 18, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(112, 42); OLED_AK_WriteString("<");
    }

    if (events & EVT_BIT_SHOOT) {
        game_mode = game_select_cursor;
        score = 0; bow_y = 25; is_shooting = 0; is_exploding = 0;

        for(i = 0; i < MAX_METEORS; i++) { meteors[i].active = 0; }

        last_spawn_tick = HAL_GetTick();
        current_state = STATE_PLAYING;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
}

void Archery_Playing_Handler(uint32_t events) {
    int i;
    Draw_Game_UI();

    if (HAL_GetTick() - last_spawn_tick > 400) {
        uint8_t valid_spawn = 0;
        int16_t proposed_y;
        int attempts;

        for (attempts = 0; attempts < 10; attempts++) {
            proposed_y = (App_Random() % 28) + 10;
            valid_spawn = 1;
            for(i = 0; i < MAX_METEORS; i++) {
            	if(meteors[i].active && APP_ABS(proposed_y - meteors[i].y) < 12) {
                    valid_spawn = 0; break;
                }
            }
            if (valid_spawn) break;
        }

        if (valid_spawn) {
            for(i = 0; i < MAX_METEORS; i++) {
                if(!meteors[i].active) {
                    meteors[i].active = 1;
                    meteors[i].x_10 = 1250;
                    meteors[i].y = proposed_y;
                    last_spawn_tick = HAL_GetTick();
                    break;
                }
            }
        }
    }

    for(i = 0; i < MAX_METEORS; i++) {
        if(meteors[i].active) {
            int16_t meteor_px;

            meteors[i].x_10 -= (METEOR_SPEED_10 + (score * 10 / 100));
            meteor_px = meteors[i].x_10 / 10;

            Draw_Meteoroid((uint8_t)meteor_px, meteors[i].y);

            // Xử lý thua cuộc: Gửi điểm vào bộ máy quét Kỷ lục
            if (meteor_px <= 22) {
                Add_New_Score(game_mode, score);
                current_state = STATE_GAMEOVER;
                Buzzer_Play(BUZZER_SOUND_LOWSCORE);
                return;
            }
        }
    }

    if (events & EVT_BIT_UP) { bow_y -= 4; if (bow_y < 8) bow_y = 8; }
    if (events & EVT_BIT_DOWN) { bow_y += 4; if (bow_y > 41) bow_y = 41; }
    Draw_Pixel_Bow_Perfect(12, bow_y);

    if (events & EVT_BIT_SHOOT) {
        if (is_shooting == 0) {
            is_shooting = 1; arrow_x_10 = 180; prev_arrow_x_10 = 180; arrow_y = bow_y;
            Buzzer_Play(BUZZER_SOUND_CLICK);
        }
    }

    if (is_exploding > 0) {
        Draw_Bang(explode_x, explode_y);
        is_exploding--;
    }

    if (is_shooting == 1) {
        int16_t curr_head_px;
        int16_t prev_tail_px;
        int hit_index = -1;
        int16_t closest_px = -1;

        prev_arrow_x_10 = arrow_x_10;
        arrow_x_10 += ARROW_SPEED_10;

        curr_head_px = (arrow_x_10 / 10) + 11;
        prev_tail_px = (prev_arrow_x_10 / 10);

        for(i = 0; i < MAX_METEORS; i++) {
            if(meteors[i].active) {
                int16_t meteor_px = meteors[i].x_10 / 10;

                if (curr_head_px >= meteor_px && prev_tail_px <= meteor_px + 10) {
                    if (arrow_y >= meteors[i].y - 6 && arrow_y <= meteors[i].y + 6) {
                        if (closest_px < 0 || meteor_px < closest_px) {
                            closest_px = meteor_px; hit_index = i;
                        }
                    }
                }
            }
        }

        if (hit_index != -1) {
            score += 10;
            meteors[hit_index].active = 0;
            is_shooting = 0; is_exploding = 8;
            explode_x = (uint8_t)(meteors[hit_index].x_10 / 10) + 4;
            explode_y = meteors[hit_index].y;

            Buzzer_Play(BUZZER_SOUND_BANG);

            // Xử lý thắng cuộc (Mode 0): Gửi điểm vào bộ máy quét Kỷ lục
            if (game_mode == 0 && score >= 100) {
                Add_New_Score(game_mode, score);
                current_state = STATE_WIN;
                Buzzer_Play(BUZZER_SOUND_SUPER_MARIO);
            }
        } else {
            if ((arrow_x_10 / 10) > 128) is_shooting = 0;
            else Draw_Pixel_Arrow_Fixed((int16_t)(arrow_x_10 / 10), arrow_y);
        }
    } else {
        Draw_Pixel_Arrow_Fixed(6, bow_y);
    }
}

void Archery_GameOver_Handler(uint32_t events) {
    Draw_Game_UI();
    OLED_AK_FillRect(20, 10, 88, 30, OLED_AK_COLOR_BLACK);
    OLED_AK_DrawRect(20, 10, 88, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(38, 15);
    OLED_AK_WriteString("GAME OVER");
    In_Chi_So(40, 28, "Score: ", score);

    if (events & EVT_BIT_SHOOT) {
        Buzzer_Stop();
        current_state = STATE_MAIN_MENU;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
}

void Archery_Win_Handler(uint32_t events) {
    Draw_Game_UI();
    OLED_AK_FillRect(20, 10, 88, 30, OLED_AK_COLOR_BLACK);
    OLED_AK_DrawRect(20, 10, 88, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(40, 15);
    OLED_AK_WriteString("YOU WIN!");
    OLED_AK_SetCursor(22, 28);
    OLED_AK_WriteString("[BTN 1] TO MENU");

    if (events & EVT_BIT_SHOOT) {
        Buzzer_Stop();
        current_state = STATE_MAIN_MENU;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
}

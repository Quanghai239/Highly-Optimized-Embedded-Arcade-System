#include "chuongtrinhchinh.h"
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "timers.h"
#include "button.h"
#include "oled_ak.h"
#include "buzzer.h"
#include "game_archery.h"
#include "app_clock.h"
#include <stdio.h>

volatile GameState_t current_state = STATE_BOOT;
extern TIM_HandleTypeDef htim3;

static button_t nut_nhan, nut_nhan_2, nut_nhan_3;
static uint8_t main_menu_cursor = 0;
static uint32_t boot_timer_start = 0;

TaskHandle_t TaskInput_Handle;
TaskHandle_t TaskDisplay_Handle;

int _write(int file, char *ptr, int len) {
    int i;
    for (i = 0; i < len; i++) { ITM_SendChar((*ptr++)); }
    return len;
}

static void button_hw_init(void) { }
static uint8_t button_hw_read(void) { return (uint8_t)HAL_GPIO_ReadPin(BTN_1_GPIO_Port, BTN_1_Pin); }
static uint8_t button2_hw_read(void) { return (uint8_t)HAL_GPIO_ReadPin(BTN_2_GPIO_Port, BTN_2_Pin); }
static uint8_t button3_hw_read(void) { return (uint8_t)HAL_GPIO_ReadPin(BTN_3_GPIO_Port, BTN_3_Pin); }

static void button_callback(void *obj) {
    button_t *btn = (button_t *)obj;
    uint32_t notify_bits = 0;

    if (btn->state == BUTTON_SW_STATE_PRESSED) {
        if (btn->id == 1) notify_bits = EVT_BIT_SHOOT;
        else if (btn->id == 2) notify_bits = EVT_BIT_UP;
        else if (btn->id == 3) notify_bits = EVT_BIT_DOWN;
    }

    if (notify_bits != 0 && TaskDisplay_Handle != NULL) {
        xTaskNotify(TaskDisplay_Handle, notify_bits, eSetBits);
    }
}

static void Draw_ALB_Big_Logo(void) {
    OLED_AK_DrawLine(10, 10, 118, 10, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(10, 11, 118, 11, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(10, 49, 118, 49, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(10, 50, 118, 50, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(10, 26, 14, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(14, 30, 10, 34, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(11, 26, 15, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(15, 30, 11, 34, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(118, 26, 114, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(114, 30, 118, 34, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(117, 26, 113, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(113, 30, 117, 34, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(34, 15, 6, 4, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(34, 15, 22, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(35, 15, 23, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(36, 15, 24, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(32, 19, 26, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(33, 19, 27, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(39, 15, 51, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(38, 15, 50, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(37, 15, 49, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(35, 19, 43, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_DrawLine(36, 19, 44, 44, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(28, 34, 20, 4, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(22, 42, 5, 3, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(47, 42, 5, 3, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(58, 15, 6, 29, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(58, 40, 18, 5, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(84, 15, 6, 30, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(84, 15, 18, 4, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(84, 28, 18, 4, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(84, 41, 18, 4, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(99, 16, 5, 13, OLED_AK_COLOR_WHITE);
    OLED_AK_FillRect(100, 31, 5, 11, OLED_AK_COLOR_WHITE);
}

void State_Boot_Handler(uint32_t events) {
    if (boot_timer_start == 0) {
        boot_timer_start = HAL_GetTick();
        Buzzer_Play(BUZZER_SOUND_STARTUP);
    }
    Draw_ALB_Big_Logo();
    if (HAL_GetTick() - boot_timer_start >= 2000) {
        current_state = STATE_MAIN_MENU;
    }
}

void State_Main_Menu_Handler(uint32_t events) {
    if (events & EVT_BIT_UP) {
        main_menu_cursor = (main_menu_cursor == 0) ? 2 : main_menu_cursor - 1;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }
    if (events & EVT_BIT_DOWN) {
        main_menu_cursor = (main_menu_cursor == 2) ? 0 : main_menu_cursor + 1;
        Buzzer_Play(BUZZER_SOUND_CLICK);
    }

    OLED_AK_SetCursor(32, 2);
    OLED_AK_WriteString("ALB PLATFORM");

    OLED_AK_DrawRect(5, 14, 118, 14, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(12, 17);
    OLED_AK_WriteString("1. SELECT GAME");

    OLED_AK_DrawRect(5, 30, 118, 14, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(12, 33);
    OLED_AK_WriteString("2. DIGITAL CLOCK");

    // Option 3 nay đã được Mở khóa
    OLED_AK_DrawRect(5, 46, 118, 14, OLED_AK_COLOR_WHITE);
    OLED_AK_SetCursor(12, 49);
    OLED_AK_WriteString("3. LEADERBOARD");

    if (main_menu_cursor == 0) {
        OLED_AK_DrawRect(4, 13, 120, 16, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(110, 17); OLED_AK_WriteString("<");
    } else if (main_menu_cursor == 1) {
        OLED_AK_DrawRect(4, 29, 120, 16, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(110, 33); OLED_AK_WriteString("<");
    } else if (main_menu_cursor == 2) {
        OLED_AK_DrawRect(4, 45, 120, 16, OLED_AK_COLOR_WHITE);
        OLED_AK_SetCursor(110, 49); OLED_AK_WriteString("<");
    }

    if (events & EVT_BIT_SHOOT) {
        if (main_menu_cursor == 0) {
            current_state = STATE_GAME_SELECT;
            Buzzer_Play(BUZZER_SOUND_CLICK);
        }
        else if (main_menu_cursor == 1) {
            current_state = STATE_CLOCK_DISPLAY;
            Buzzer_Play(BUZZER_SOUND_CLICK);
        }
        else if (main_menu_cursor == 2) {
            current_state = STATE_LEADERBOARD_SELECT; // Đẩy vào State Bảng Xếp Hạng
            Buzzer_Play(BUZZER_SOUND_CLICK);
        }
    }
}

typedef void (*StateHandler_t)(uint32_t events);

const StateHandler_t StateMachine[STATE_MAX] = {
    State_Boot_Handler,
    State_Main_Menu_Handler,
    Archery_Game_Select_Handler,
    Archery_Playing_Handler,
    Archery_GameOver_Handler,
    Archery_Win_Handler,
    Clock_Display_Handler,
    Archery_Leaderboard_Select_Handler, // Menu Chọn chế độ xem kỷ lục
    Archery_Leaderboard_View_Handler    // Menu hiển thị Top 1,2,3
};

static void App_Task_Input(void *pvParameters) {
    while (1) {
        button_timer_polling(&nut_nhan);
        button_timer_polling(&nut_nhan_2);
        button_timer_polling(&nut_nhan_3);
        Buzzer_Process();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void App_Task_Display(void *pvParameters) {
    TickType_t xLastWakeTime;
    const TickType_t xFrequency = pdMS_TO_TICKS(16);
    uint32_t notified_value;

    OLED_AK_Init();
    printf("\n--- ALB PLATFORM BOOTING ---\n");

    xLastWakeTime = xTaskGetTickCount();

    while (1) {
        notified_value = 0;
        xTaskNotifyWait(0x00, 0xFFFFFFFF, &notified_value, 0);

        OLED_AK_Clear();
        StateMachine[current_state](notified_value);
        OLED_AK_Update();

        vTaskDelayUntil(&xLastWakeTime, xFrequency);
    }
}

void App_Init(void) {
    Buzzer_Init(&htim3);

    button_init(&nut_nhan,   1, 3, button_hw_init, button_hw_read,  button_callback);
    button_init(&nut_nhan_2, 1, 2, button_hw_init, button2_hw_read, button_callback);
    button_init(&nut_nhan_3, 1, 1, button_hw_init, button3_hw_read, button_callback);

    button_set_auto_repeat(&nut_nhan_2, 1, 150, 25);
    button_set_auto_repeat(&nut_nhan, 1, 150, 25);

    button_enable(&nut_nhan);
    button_enable(&nut_nhan_2);
    button_enable(&nut_nhan_3);

    xTaskCreate(App_Task_Input,   "Task_Input",   128, NULL, 3, &TaskInput_Handle);
    xTaskCreate(App_Task_Display, "Task_Display", 256, NULL, 2, &TaskDisplay_Handle);
}

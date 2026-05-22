/*
 * chuongtrinhchinh.h
 *
 *  Created on: May 6, 2026
 *      Author: Hai
 */

#ifndef CHUONGTRINHCHINH_H
#define CHUONGTRINHCHINH_H

#include <stdint.h>

#define EVT_BIT_SHOOT   (1 << 0)
#define EVT_BIT_UP      (1 << 1)
#define EVT_BIT_DOWN    (1 << 2)

typedef enum {
    STATE_BOOT = 0,
    STATE_MAIN_MENU,
    STATE_GAME_SELECT,
    STATE_PLAYING,
    STATE_GAMEOVER,
    STATE_WIN,
    STATE_CLOCK_DISPLAY,
    STATE_LEADERBOARD_SELECT, // Trạng thái chọn xem kỷ lục Mode 1 hay 2
    STATE_LEADERBOARD_VIEW,   // Trạng thái hiển thị Top 1, 2, 3
    STATE_MAX
} GameState_t;

extern volatile GameState_t current_state;

void App_Init(void);

#endif /* CHUONGTRINHCHINH_H */

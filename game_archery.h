/*
 * game_archery.h
 *
 *  Created on: May 16, 2026
 *      Author: Hai
 */
#ifndef GAME_ARCHERY_H
#define GAME_ARCHERY_H

#include <stdint.h>

// Các hàm vòng đời của Game Bắn Cung
void Archery_Game_Select_Handler(uint32_t events);
void Archery_Playing_Handler(uint32_t events);
void Archery_GameOver_Handler(uint32_t events);
void Archery_Win_Handler(uint32_t events);

// Các hàm quản lý Kỷ lục (Leaderboard)
void Archery_Leaderboard_Select_Handler(uint32_t events);
void Archery_Leaderboard_View_Handler(uint32_t events);

#endif /* GAME_ARCHERY_H */

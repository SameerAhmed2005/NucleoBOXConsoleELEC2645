#ifndef GAME_1_H
#define GAME_1_H
 
#include "Menu.h"
#include <stdint.h>
 
// Screen size
#define SCREEN_W 240
#define SCREEN_H 240
 
// Player settings
#define PLAYER_Y 205
#define PLAYER_SPEED 6
 
// Bullet settings
#define MAX_BULLETS 8
#define BULLET_SPEED 5
 
// Enemy types
#define ENEMY_EASY 0
#define ENEMY_FAST 1
#define ENEMY_BRUTE 2
 
// Powerup types
#define POWERUP_TRIPLE 0
#define POWERUP_LIFE 1
 
// Object limits
#define MAX_ENEMIES 3
#define MAX_STARS 25
#define MAX_POWERUPS 3
 
// Game timing
#define FRAME_TIME 30
 
// Difficulty levels
#define DIFF_EASY 0
#define DIFF_MEDIUM 1
#define DIFF_HARD 2
 
/**
* @brief Runs Game 1 and returns the next menu state.
*/
MenuState Game1_Run(void);
 
#endif // GAME_1_H
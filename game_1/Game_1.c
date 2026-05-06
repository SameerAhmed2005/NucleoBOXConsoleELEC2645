#include "Game_1.h"
#include "InputHandler.h"
#include "LCD.h"
#include "PWM.h"
#include "Buzzer.h"
#include "Joystick.h"
#include "stm32l4xx_hal.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
 
// stores the player's position on the screen
typedef struct {
    int x, y;
} player_t;
 
// stores bullet position, direction and active state
typedef struct {
    int x, y;
    int vx, vy;
    uint8_t active;
 
} bullet_t;
 
// stores enemy position, type and health
typedef struct {
    int x, y;
    uint8_t active;
    uint8_t type;
    uint8_t health;
} enemy_t;
 
typedef struct {
    int x, y, speed;
} star_t;
 
// stores current buzzer state
typedef struct {
    uint8_t active;
    uint16_t freq;
    uint32_t end_time;
} sound_t;
 
// stores powerup position, type and active state
typedef struct {
    int x, y;
    uint8_t active;
    uint8_t type;
} powerup_t;
 
static const uint8_t player_sprite[8][8] = {
    {255,255, 2, 2, 2, 2,255,255},
    {255, 2, 2, 2, 2, 2, 2,255},
    {2, 2,255, 2, 2,255, 2,  2},
    {2, 2, 2, 2, 2, 2, 2,  2},
    {255, 2, 2, 2, 2, 2, 2,255},
    {255,255, 2, 2, 2, 2,255,255},
    {255, 2,255,255,255,255, 2,255},
    {2,255,255,255,255,255,255, 2}
};
 
static const uint8_t enemy_sprite[8][8] = {
    {255, 4,255,255,255,255, 4,255},
    {4, 4, 4,255,255, 4, 4, 4},
    {4, 4, 4, 4, 4, 4, 4, 4},
    {255, 4, 4, 4, 4, 4, 4,255},
    {4,255, 4,255,255, 4,255, 4},
    {255, 4,255,255,255,255, 4,255},
    {4,255,255,255,255,255,255, 4},
    {255,255, 4,255,255, 4,255,255}
};
 
static const uint8_t bullet_sprite[8][8] = {
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255, 7, 7,255,255,255},
    {255,255,255,255,255,255,255,255}
};
 
static player_t player;
static bullet_t bullets[MAX_BULLETS];
static enemy_t enemies[MAX_ENEMIES];
static star_t stars[MAX_STARS];
static int player_lives = 3;
static uint8_t game_over = 0;
static int score = 0;
static int high_score = 0;
static uint8_t difficulty = DIFF_MEDIUM;
 
static powerup_t powerups[MAX_POWERUPS];
static uint8_t triple_shot = 0;
static uint32_t triple_shot_end = 0;
static sound_t sound;
 
extern ST7789V2_cfg_t cfg0;
extern Buzzer_cfg_t buzzer_cfg;
extern Joystick_cfg_t joystick_cfg;
extern Joystick_t joystick_data;
extern InputState current_input;
 
static void game_init(void);
 
static void game_handle_input(void);
static void game_update(void);
static void game_render(void);
 
static void update_bullets(void);
static void update_enemies(void);
static void update_stars(void);
 
static void draw_player(void);
static void draw_bullets(void);
static void draw_enemies(void);
static void draw_stars(void);
 
static void update_powerups(void);
static void draw_powerups(void);
static void difficulty_select(void);
 
static void check_bullet_collisions(void);
static void check_player_collisions(void);
static void fire_bullet(void);
 
static void sound_play(uint16_t freq, uint16_t duration);
static void sound_update(void);
 
MenuState Game1_Run(void)
{
    srand(HAL_GetTick());
    difficulty_select();
    game_init();
    while (1)
    {
        uint32_t start = HAL_GetTick();
 
        Input_Read();
        Joystick_Read(&joystick_cfg, &joystick_data);
 
        if (game_over == 0) {
            if (current_input.btn2_pressed) {
                return MENU_STATE_HOME;
            }   
            game_handle_input();
            game_update();
            game_render();
        } else {
            if (score > high_score) {
                high_score = score;
            }
            char final_score_str[20];
            sprintf(final_score_str, "Score: %d", score);
            
            char high_score_str[20];
            sprintf(high_score_str, "High Score: %d", high_score);
 
            LCD_Fill_Buffer(0);
            LCD_printString("GAME OVER", 50, 90, 1, 2);
            LCD_printString(final_score_str , 50, 110, 1, 2);
            LCD_printString(high_score_str, 50, 130, 1, 1);
            LCD_printString("BT3 = Restart", 50, 150, 1, 2);
            LCD_printString("BT2 = Menu", 50, 170, 1, 2);
            
            if (current_input.btn3_pressed) {
                game_init();
                score = 0;
            }
            if (current_input.btn2_pressed) {
                return MENU_STATE_HOME;
            }
        }
        sound_update();
        LCD_Refresh(&cfg0);
 
        uint32_t frame = HAL_GetTick() - start;
        if (frame < FRAME_TIME) {
            HAL_Delay(FRAME_TIME - frame);
        }
    }
}
 
static void game_init(void) // resets score, lives, player position, enemies, bullets, stars and powerups
{
    score = 0;
    triple_shot = 0;
    triple_shot_end = 0;
    if (difficulty == DIFF_EASY) {
        player_lives = 5;
    } else if (difficulty == DIFF_MEDIUM) {
        player_lives = 3;
    } else {
        player_lives = 1;
    }
    game_over = 0;
 
    player.x = SCREEN_W / 2;
    player.y = PLAYER_Y;
 
    for (int i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = 0;
    }
 
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemies[i].active = 1;
        enemies[i].x = rand() % (SCREEN_W - 16);
        enemies[i].y = -(rand() % 100);
 
        enemies[i].type = rand() % 3;
        if (enemies[i].type == ENEMY_BRUTE) {
            enemies[i].health = 2;
        } else {
            enemies[i].health = 1;
        }
    }
 
    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].x = rand() % (SCREEN_W -16);
        stars[i].y = rand() % SCREEN_H;
        stars[i].speed = 1 + rand() % 2;
    }
    for (int i = 0; i < MAX_POWERUPS; i++) {
        powerups[i].active = 0;
    }
}
 
static void game_handle_input(void) // reads joystick movement and buttin input for shooting
{
    if (joystick_data.x_processed > 700) {
        player.x += PLAYER_SPEED;
    } else if (joystick_data.x_processed < -700) {
        player.x -= PLAYER_SPEED;
    }
    // keeps the player inside the screen
    if (player.x < 0) player.x = 0;
    if (player.x > SCREEN_W - 8) player.x = SCREEN_W - 8;
 
    if (current_input.btn3_pressed) {
        fire_bullet();
        sound_play(2000, 30);
    }
}
 
static void difficulty_select(void) //displays the difficulty menu before game starts
{
    int selected = difficulty;
    uint32_t last_move_time = 0;
 
    while (1)
    {
        Input_Read();
        Joystick_Read(&joystick_cfg, &joystick_data);
 
        uint32_t now = HAL_GetTick();
        // stops joystick from scrolling through options too quickly
        if (joystick_data.y_processed < -700) {
            if (now - last_move_time > 200) {
                selected--;
 
                if (selected < DIFF_EASY) {
                    selected = DIFF_HARD;
                }
 
                last_move_time = now;
            }
        } else if (joystick_data.y_processed > 700) {
            if (now - last_move_time > 200) {
                selected++;
 
                if (selected > DIFF_HARD) {
                    selected = DIFF_EASY;
                }
 
                last_move_time = now;
            }
        }
 
        LCD_Fill_Buffer(0);
        LCD_printString("SELECT DIFFICULTY", 20, 45, 1, 2);
        if (selected == DIFF_EASY) {
            LCD_printString("> EASY", 65, 90, 1, 2);
        } else {
            LCD_printString("  EASY", 65, 90, 1, 2);
        } if (selected == DIFF_MEDIUM) {
            LCD_printString("> MEDIUM", 65, 120, 1, 2);
        } else {
            LCD_printString("  MEDIUM", 65, 120, 1, 2);
        } if (selected == DIFF_HARD) {
            LCD_printString("> HARD", 65, 150, 1, 2);
        } else {
            LCD_printString("  HARD", 65, 150, 1, 2);
        }
        LCD_printString("JOY up/down", 55, 195, 1, 1);
        LCD_printString("BT3 select", 60, 215, 1, 1);
        LCD_Refresh(&cfg0);
 
        if (current_input.btn3_pressed) {
            difficulty = selected;
            HAL_Delay(200);
            break;
        }
 
        HAL_Delay(30);
    }
}
 
static void update_bullets(void)
{
    for (int i = 0; i < MAX_BULLETS; i++) {  
        if (bullets[i].active == 1) {
            bullets[i].x += bullets[i].vx;
            bullets[i].y += bullets[i].vy;
            if (bullets[i].y < 0) {
                bullets[i].active = 0;
            } else if (bullets[i].x < 0) {
                bullets[i].active = 0;
            } else if (bullets[i].x > SCREEN_W - 8) {
                bullets[i].active = 0;
            }
        }
    }
}
 
static void update_enemies(void) // moves enemies and checks if they pass the player
{
    for (int i  = 0; i < MAX_ENEMIES; i++) {
        // enemy speed changes depending on difficulty and enemy type
        int speed = 2;
 
        if (difficulty == DIFF_EASY) {
            speed -= 1;
        } else if (difficulty == DIFF_HARD) {
            speed += 1;
        } if (enemies[i].type == ENEMY_FAST) {
            speed += 1;
        } else if (enemies[i].type == ENEMY_BRUTE) {
            speed -= 1;
        } if (speed < 1) speed = 1;
        enemies[i].y += speed;
        if (enemies[i].y > SCREEN_H) { // if enemy reaches the bottom, player loses a life
            player_lives--;
            sound_play(500,80);
            enemies[i].x = rand() % (SCREEN_W - 16);
            enemies[i].y = -(rand() % 100);
            enemies[i].type = rand() % 3;
            if (enemies[i].type == ENEMY_BRUTE) {
                enemies[i].health = 2;
            } else {
                enemies[i].health = 1;
            } if (player_lives <= 0) {
                game_over = 1;
            }   
        }
    }
}
 
static void update_stars(void)
{
    for (int i = 0; i < MAX_STARS; i++) {
        stars[i].y += stars[i].speed;
        if (stars[i].y > SCREEN_H) {
            stars[i].y = 0;
            stars[i].x = rand() % SCREEN_W;
        }
    }
}
 
static void game_render(void) //draws all game objects and ui elements onto the screen.
{
    // Clear screen before drawing new frame
    LCD_Fill_Buffer(0);
 
    draw_stars();
    draw_player();
    draw_bullets();
    draw_enemies();
    draw_powerups();
    LCD_printString("SPACE SHOOTER", 28, 8, 1, 2);
 
    char lives_str[20];
    sprintf(lives_str, "Lives: %d", player_lives);
    LCD_printString(lives_str, 5, 25, 1, 2);
    char score_str[20];
    sprintf(score_str, "Score: %d", score);
    LCD_printString(score_str, 110, 25, 1, 2);
    char high_score_str[20];
    sprintf(high_score_str, "High: %d", high_score);
    LCD_printString(high_score_str, 120, 45, 1, 2);
 
    if (triple_shot == 1) {
        LCD_printString("TRIPLE", 5, 45, 1, 2);
    }
   
}
 
static void draw_player(void)
{
    LCD_Draw_Sprite_Colour_Scaled(
        player.x - 8,
        player.y - 8,
        8, 8,
        (uint8_t*)player_sprite,
        2,
        2
    );
}
 
static void draw_bullets(void)
{
    for (int i = 0; i < MAX_BULLETS; i++) {
        if (bullets[i].active) {
            LCD_Draw_Sprite_Colour_Scaled(bullets[i].x, bullets[i].y, 8, 8, (uint8_t*)bullet_sprite, 7, 1);
        }
    }
}
 
static void draw_enemies(void){
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active == 1) {
            uint8_t colour = 4;
            if (enemies[i].type == ENEMY_FAST) {
                colour = 6;
            } else if (enemies[i].type == ENEMY_BRUTE) {
                colour = 3;
            }
            LCD_Draw_Sprite_Colour_Scaled(
                enemies[i].x,
                enemies[i].y,
                8, 8,
                (uint8_t*)enemy_sprite,
                colour,
                2
            );
        }
    }
}
 
static void draw_stars(void)
{
    for (int i = 0; i < MAX_STARS; i++) {
        LCD_Set_Pixel(stars[i].x, stars[i].y, 1);
    }
}
 
static void fire_bullet(void)
{
    int shots_to_fire = 1;
    // fires bullets at an angle and through the middle
    if (triple_shot == 1) {
        shots_to_fire = 3;
    }
    for (int s= 0; s < shots_to_fire; s++) {
        for (int i = 0; i < MAX_BULLETS; i++) {
            if (bullets[i].active == 0) {
                bullets[i].active = 1;
                bullets[i].y = player.y - 12;
 
                if (s == 0) {
                    bullets[i].x = player.x - 4;
                    bullets[i].vx = 0;
                    bullets[i].vy = -5;
                } else if (s == 1) {
                    bullets[i].x = player.x - 6;
                    bullets[i].vx = -2;
                    bullets[i].vy = -5;
                } else if (s == 2) {
                    bullets[i].x = player.x + 2;
                    bullets[i].vx = 2;
                    bullets[i].vy = -5;
                }
                break;
            }
        }
    }
}
 
static void sound_play(uint16_t freq, uint16_t duration)
{
    sound.freq = freq;
    sound.end_time = HAL_GetTick() + duration;
    sound.active = 1;
    buzzer_tone(&buzzer_cfg, freq, duration);
}
 
static void sound_update(void)
{
    if (sound.active && HAL_GetTick() > sound.end_time) {
        buzzer_off(&buzzer_cfg);
        sound.active = 0;
    }
}
 
static uint8_t rect_collision(int x1, int y1, int w1, int h1, int x2, int y2, int w2, int h2)
{
    if (x1 < x2 + w2 && x1 + w1 > x2 && y1 < y2 + h2 && y1 + h1 > y2) {
        return 1;
    }
    return 0;
}
 
static void check_bullet_collisions(void)
{
    for (int b = 0; b < MAX_BULLETS; b++) {
        if (bullets[b].active == 1) {
            for (int e = 0; e < MAX_ENEMIES; e++) {
                if (enemies[e].active == 1) {
                    if (rect_collision(bullets[b].x, bullets[b].y, 6, 10,enemies[e].x, enemies[e].y, 12, 12)) {
                        enemies[e].health--;
                        bullets[b].active = 0;
                        if (enemies[e].health <= 0) {
                            // destroyed enemies have a chance to drop a powerup
                            if (rand() % 5 == 0) {
                                for (int p = 0; p < MAX_POWERUPS; p++) {
                                    if (powerups[p].active == 0) {
                                        powerups[p].active = 1;
                                        powerups[p].x = enemies[e].x;
                                        powerups[p].y = enemies[e].y;
                                        powerups[p].type = rand() % 2;
                                        break;
                                    }
                                }
                            }
                            // harder enemies give higher score
                            if (enemies[e].type == ENEMY_EASY) {
                                score += 5;
                            } else if (enemies[e].type == ENEMY_FAST) {
                                score += 10;
                            } else if (enemies[e].type == ENEMY_BRUTE) {
                                score += 20;
                            }
                            enemies[e].x = rand() % (SCREEN_W - 16);
                            enemies[e].y = -(rand() % 100);
                            enemies[e].type = rand() % 3;
                            if (enemies[e].type == ENEMY_BRUTE) {
                                enemies[e].health = 2;
                            } else {
                                enemies[e].health = 1;
                            }
                        }
                        sound_play(1200, 40);
                        break;
                    }
                }
            }
        }
    }
}
 
static void check_player_collisions(void)
{
    for (int e = 0; e < MAX_ENEMIES; e++) {
        if (enemies[e].active == 1) {
            if (rect_collision(player.x-8, player.y-8, 16, 16,
                enemies[e].x, enemies[e].y, 16, 16)) {
                enemies[e].x = rand() % (SCREEN_W - 16);
                enemies[e].y = -(rand() % 100);
                sound_play(500, 80);
                // resets player position after collision
                player.x = SCREEN_W / 2;
                player_lives--;
                if (player_lives <= 0) {
                    game_over = 1;
                }
            }
        }
    }
}
 
static void update_powerups(void)
{
    for (int i = 0; i < MAX_POWERUPS; i++) {
         if (powerups[i].active == 1) {
            powerups[i].y += 2;
            // removes powerups once they leave the screen
            if (powerups[i].y > SCREEN_H) {
                powerups[i].active = 0;
                continue;
            }
            if (rect_collision(player.x - 8, player.y - 8, 16, 16, powerups[i].x, powerups[i].y, 10, 10)) {
                if (powerups[i].type == POWERUP_TRIPLE) {
                    triple_shot = 1;
                    triple_shot_end = HAL_GetTick() + 5000;
                }
                else if (powerups[i].type == POWERUP_LIFE) {
                    player_lives++;
                }
                powerups[i].active = 0;
                sound_play(1800, 50);
            }
        }
    }
    if (triple_shot == 1 && HAL_GetTick() > triple_shot_end) {
        triple_shot = 0;
    }
}
 
static void draw_powerups(void)
{
    for (int i = 0; i < MAX_POWERUPS; i++) {
        if (powerups[i].active == 1) {
            int x0 = powerups[i].x;
            int y0 = powerups[i].y;
            // draw T shape for triple
            if (powerups[i].type == POWERUP_TRIPLE) {
                for (int x = 0; x < 10; x++) {
                    LCD_Set_Pixel(x0 + x, y0, 6);
                }
                for (int y = 0; y < 10; y++) {
                    LCD_Set_Pixel(x0 + 5, y0 + y, 6);
                }
            }
            // draw cross shape for extra life
            else if (powerups[i].type == POWERUP_LIFE) {
                for (int j = 0; j < 10; j++) {
                    LCD_Set_Pixel(x0 + 4, y0 + j, 2);
                    LCD_Set_Pixel(x0 + 5, y0 + j, 2);
                    LCD_Set_Pixel(x0 + j, y0 + 4, 2);
                    LCD_Set_Pixel(x0 + j, y0 + 5, 2);
                }
            }
        }
    }
}
 
static void game_update(void)
{
    update_bullets();
    update_enemies();
    update_stars();
    check_bullet_collisions();
    check_player_collisions();
    update_powerups();
}
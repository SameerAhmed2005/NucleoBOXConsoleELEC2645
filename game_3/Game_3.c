#include "Game_3.h"
#include "InputHandler.h"
#include "Menu.h"
#include "LCD.h"
#include "PWM.h"
#include "Buzzer.h"
#include "stm32l4xx_hal.h"
#include <stdio.h>
#include "RacingEngine.h"
#include "Joystick.h"

extern ST7789V2_cfg_t cfg0;
extern PWM_cfg_t pwm_cfg;      // LED PWM control
extern Buzzer_cfg_t buzzer_cfg; // Buzzer control
static float bestdist = 0;


#define GAME3_FRAME_TIME_MS 16  // ~60 FPS (faster than others!)
extern Joystick_cfg_t joystick_cfg;
extern Joystick_t joystick_data;
static RacingEngine_t racing_engine;

//main game loop 
MenuState Game3_Run(void) {
    // Play a brief startup sound
    buzzer_tone(&buzzer_cfg, 1500, 30);  // 1.5kHz at 30% volume
    HAL_Delay(50);  // Brief beep duration
    buzzer_off(&buzzer_cfg);  // Stop the buzzer
    
    MenuState exit_state = MENU_STATE_HOME;  // Default: return to menu

    //call init function from RacingEngine
    RacingEngine_Init(&racing_engine);
    //1 Start Screen
    LCD_Fill_Buffer(4);
    LCD_printString("Wrong Way!", 50, 80, 1, 3);
    LCD_printString("by Sameer Ahmed", 50, 120, 1, 1);
    LCD_Refresh(&cfg0);
    //show for 2 secs
    HAL_Delay(2000);
    //2 Instructions Screen 1
    LCD_Fill_Buffer(4);
    LCD_printString("How to play:", 60, 20, 1, 2);
    LCD_printString("Dodge oncoming", 40, 60, 1, 2);
    LCD_printString("traffic!", 80, 85, 1, 2);
    LCD_printString("Press joystick", 40, 120, 1, 2);
    LCD_printString("to beep!", 80, 145, 1, 2);
    LCD_printString("How far can", 55, 180, 1, 2);
    LCD_printString("you go??", 75, 205, 1, 2);
    LCD_Refresh(&cfg0);
    //show for 3 secs
    HAL_Delay(3000);
    //2 Instructions Screen 2
    LCD_Fill_Buffer(4);
    LCD_printString("How to play:", 50, 20, 1, 2);
    LCD_printString("Stay between", 40, 60, 1, 2);
    LCD_printString("the road markings!", 20, 85, 1, 2);
    LCD_printString("Press BTN2", 55, 140, 1, 2);
    LCD_printString("to exit game", 45, 165, 1, 2);
    LCD_Refresh(&cfg0);
    //show for 2 secs
    HAL_Delay(2000);
    //Main Game
    while (1) {
        uint32_t frame_start = HAL_GetTick();
        Input_Read();
        Joystick_Read(&joystick_cfg, &joystick_data);
        UserInput input = Joystick_GetInput(&joystick_data);
        //call update function from RacingEngine
        RacingEngine_Update(&racing_engine, input);
        //checks if switch button presssed
        if (current_input.btn2_pressed) {
                    buzzer_off(&buzzer_cfg);
                    return MENU_STATE_HOME;
                }
        //if game is over stop buzzer from car accelerating
        if (racing_engine.game_over) {
            buzzer_off(&buzzer_cfg);
        //compare game distance to overall best distance
        if (racing_engine.distance > bestdist) {
            bestdist = racing_engine.distance;
        }
        //game over Screen
        LCD_Fill_Buffer(4);
        LCD_printString("Game Over!", 30, 80, 1, 3);
        //display distance and best distance
        char dist[32];
        sprintf(dist, "Distance: %dm", (int)racing_engine.distance);
        LCD_printString(dist, 20, 130, 1, 2);
        char best[32];
        sprintf(best, "Best: %dm", (int)bestdist);
        LCD_printString(best, 20, 160, 1, 2);
        LCD_Refresh(&cfg0);
        HAL_Delay(3000);
        return MENU_STATE_HOME;

    }
        //call draw func from RacingEngine
        LCD_Fill_Buffer(0);
        RacingEngine_Draw(&racing_engine);
        LCD_Refresh(&cfg0);
        
        uint32_t frame_time = HAL_GetTick() - frame_start;
        if (frame_time < GAME3_FRAME_TIME_MS) {
            HAL_Delay(GAME3_FRAME_TIME_MS - frame_time);
        }
}
    return exit_state;  // Tell main where to go next
}

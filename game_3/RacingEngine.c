#include "RacingEngine.h"
#include "LCD.h"
#include "ST7789V2_Driver.h"
#include "Utils.h"
#include "Buzzer.h"
#include "gpio.h"
#include "main.h"
#include "racingsprites.h"
#include "PWM.h"
#include "InputHandler.h"
#include "stm32l4xx_hal.h"

// Buzzer control
extern Buzzer_cfg_t buzzer_cfg;
// LED PWM control
extern PWM_cfg_t pwm_cfg;    

//init function  
void RacingEngine_Init(RacingEngine_t *engine) {
    engine->car_x = 88;
    engine->car_y = 170;
    engine->scroll_offset = 0;
    engine->scroll_speed = 3;
    engine->obs_y = -30;
    engine->obs_x = 110;
    engine->obs2_x = 180;
    engine->obs2_y = -120;
    engine->distance = 0;
    engine->game_over = 0;
}
//draw function
void RacingEngine_Draw(RacingEngine_t *engine) {
    //Draw road edges
    LCD_Draw_Line(5, 0, 10, 240,1 );
    LCD_Draw_Line(235, 0, 230, 240, 1);
    //grass on left and right of road
    LCD_Draw_Rect(0, 0, 5, 240, 3, 1);    
    LCD_Draw_Rect(235, 0, 5, 240, 3, 1);  
    //scrolling road centre marking
    //lane 1 and 2 marking
    for (int y = engine->scroll_offset - 300; y < 240; y += 40) {
        LCD_Draw_Line(87,y, 87, y+20, 1);
    }
    //lane 2 and 3 marking
    for (int y = engine->scroll_offset - 300; y < 240; y += 40) {
        LCD_Draw_Line(153,y, 153, y+20, 1);
    }
    //players car
    LCD_Draw_Sprite_Scaled(engine->car_x, engine->car_y, 57, 28, (uint8_t*) &playercar[0][0], 1);
    //obstacle cars
    //if loop makes sure objects only appear when the reach the top of screen 
    if(engine->obs_y > 0) {
        //blue car
        LCD_Draw_Sprite_Scaled(engine->obs_x, engine->obs_y, 57, 28, (uint8_t*) &bluecar[0][0], 1);
    }
   //if loop makes sure objects only appear when the reach the top of screen 
    if(engine->obs2_y > 0) {
        //grey car
        LCD_Draw_Sprite_Scaled(engine->obs2_x, engine->obs2_y, 57, 28, (uint8_t*) &greycar[0][0], 1);
    }
    //show distance and speed top left of screen
    //distance
    char dis[32];
    sprintf(dis, "Distance: %dm", (int)engine->distance);
    LCD_printString(dis, 10, 5, 1, 2);
    //speed
    int mph = (int)(engine->scroll_speed * 15);
    char speed[32];
    sprintf(speed, "%d mph", mph);
    LCD_printString(speed, 10, 20, 1, 2);
}

//update function
void RacingEngine_Update(RacingEngine_t *engine, UserInput input) {
    //checks if joystick is pressed for the horn
    if (current_input.btn3_pressed) {
        buzzer_tone(&buzzer_cfg, 800, 100);
        PWM_SetDuty(&pwm_cfg, 0);
    }
    //increases buzzer frequency with speed
    else {
        buzzer_tone(&buzzer_cfg, 200 + (int)(engine->scroll_speed * 50), 1);
        PWM_SetDuty(&pwm_cfg, 100);
    }

    //speed increases with distance but limits at 8
    engine->scroll_speed = 2 + (engine->distance / 500);
    if (engine->scroll_speed > 8) {
        engine->scroll_speed = 8;
    }
    //distance increase
    engine->distance += engine->scroll_speed;
    //joystick direction west and east
    if (input.direction == W) {
        engine->car_x -= 5;
    }
    if (input.direction == E) {
        engine->car_x += 5;
    }
    //scroll offset for road marking increase with speed
    engine->scroll_offset += engine->scroll_speed;
    if (engine->scroll_offset > 240) { 
        engine->scroll_offset = 0;
    }
    //boundary collision if car goes outside highway
    if (engine->car_x < 5 || engine->car_x > 215) {
        engine->game_over = 1;
        buzzer_tone(&buzzer_cfg, 600, 80);
        HAL_Delay(500);
        buzzer_off(&buzzer_cfg);
    }
    //obstacles travel at twice the scroll speed give illusion moving faster
    engine->obs_y += engine->scroll_speed*2;
    engine->obs2_y += engine->scroll_speed*2;
    //obstacles spawn random positions but at centre of lanes
    //lane 1,2 and 3 centres
    int lanes[3] = {40, 110, 180};
    if (engine->obs_y > 240) { 
        engine->obs_y = 0;
        engine->obs_x = lanes[Random_U16(3)];
    }
    if (engine->obs2_y > 240) { 
        engine->obs2_y = 0;
        engine->obs2_x = lanes[Random_U16(3)];
    }
    //AABB collision between player and obstacle car
    AABB carbox = {engine->car_x+4, engine->car_y+4,27,58};
    AABB obsbox = {engine->obs_x, engine->obs_y,27,58};
    if (AABB_Collides(&carbox, &obsbox)) {
        PWM_SetDuty(&pwm_cfg, 0);
        HAL_Delay(200);
        PWM_SetDuty(&pwm_cfg, 100);
        engine->game_over = 1;
        buzzer_tone(&buzzer_cfg, 600, 80);
        HAL_Delay(500);
        buzzer_off(&buzzer_cfg);
    }
    //AABB collision between player and obstacle car 2
    AABB obs2box = {engine->obs2_x, engine->obs2_y,27,58};
    if (AABB_Collides(&carbox, &obs2box)) {
        PWM_SetDuty(&pwm_cfg, 0);
        HAL_Delay(200);
        PWM_SetDuty(&pwm_cfg, 100);
        engine->game_over = 1;
        buzzer_tone(&buzzer_cfg, 600, 80);
        HAL_Delay(500);
        buzzer_off(&buzzer_cfg);
    }
    //Proximity Detection for obstacle 1
    float obs_dist_y = engine->obs_y - engine->car_y;
    float obs_dist_x = engine->obs_x - engine->car_x;
    if (obs_dist_y > -70 && obs_dist_y < 0 && 
        obs_dist_x > -40 && obs_dist_x < 40) {
        buzzer_tone(&buzzer_cfg, 1000, 5);
        PWM_SetDuty(&pwm_cfg, 0);
    }
    //Proximity Detection for obstacle 2
    float obs2_dist_y = engine->obs2_y - engine->car_y;
    float obs2_dist_x = engine->obs2_x - engine->car_x;
    if (obs2_dist_y > -70 && obs2_dist_y < 0 && 
        obs2_dist_x > -40 && obs2_dist_x < 40) {
        buzzer_tone(&buzzer_cfg, 1000, 5);
        PWM_SetDuty(&pwm_cfg, 0);
    }
}
    






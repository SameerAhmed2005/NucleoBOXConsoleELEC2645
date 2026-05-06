#ifndef RACING_ENGINE_H
#define RACING_ENGINE_H

#include "Joystick.h"
#include <stdint.h>

typedef struct {
    //Players car
    float car_x;
    float car_y;
    //Track scrolling
    float scroll_offset;
    float scroll_speed;
    //Obstacle
    float obs_x;
    float obs_y;
    float obs2_x;
    float obs2_y;
    //distance
    float distance;
    //Game state
    uint8_t game_over;
}   RacingEngine_t;

//func prototypes
void RacingEngine_Init(RacingEngine_t *engine);
void RacingEngine_Draw(RacingEngine_t *engine);
void RacingEngine_Update(RacingEngine_t *engine, UserInput input);
#endif


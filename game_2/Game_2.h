#ifndef GAME_2_H
#define GAME_2_H
 
#include "Menu.h"
#include "maze_map.h"
#include "InputHandler.h"
#include "LCD.h"
#include "Buzzer.h"
#include "Joystick.h"
#include "stm32l4xx_hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
 
//   BT3 single  = confirm / play again
//   BT3 double  = go back
//   Joystick    = navigate menus / move player
 
MenuState Game2_Run(void);
 
#endif /* GAME_2_H */
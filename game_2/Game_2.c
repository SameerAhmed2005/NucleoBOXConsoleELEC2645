// Game_2.c
// Purpose: Top-down maze game with difficulty select, fog of war,
//          flare collectibles, scrolling camera, 3-star system, leaderboard
// Author:  Abid
// Date:    2026
 
#include "Game_2.h"
 
#define FRAME_TIME          50
#define MOVE_COOLDOWN      150
 
// Difficulty levels
#define DIFF_EASY    0
#define DIFF_MEDIUM  1
#define DIFF_HARD    2
 
// Fog of war settings
#define FOG_RADIUS           2
#define FLARE_COUNT          6
#define FLARE_DURATION_MS 2000
#define FLARE_WARNING_MS  1000
 
// Star collectible settings
#define STAR_COUNT     3
#define COL_STAR_LIT   4  // yellow — collected star in maze / earned on leaderboard
#define COL_STAR_GREY  5  // grey   — uncollected in maze / not earned on leaderboard
 
// Colour palette indices
#define COL_BLACK   0
#define COL_PATH    1
#define COL_WALL    5
#define COL_PLAYER  2
#define COL_EXIT    3
#define COL_START   4
#define COL_HUD     1
#define COL_BAR     4
#define COL_SEL     2
#define COL_FLARE   4
 
// Structs
typedef struct {
  int16_t col;
  int16_t row;
  uint8_t active;
} FlareItem_t;
 
typedef struct {
  int16_t col;
  int16_t row;
  uint8_t collected;
} MazeStar_t;
 
typedef struct {
  int16_t col;
  int16_t row;
} Player_t;
 
typedef struct {
  int16_t col;
  int16_t row;
} Camera_t;
 
// Externals — defined in main.c
extern ST7789V2_cfg_t cfg0;
extern Buzzer_cfg_t   buzzer_cfg;
extern Joystick_cfg_t joystick_cfg;
extern InputState     current_input;
 
// Forward declarations
static void load_difficulty(int diff);
static void maze_init(void);
static void maze_handle_input(void);
static void maze_update(void);
static void maze_render(uint32_t elapsed);
static void camera_update(void);
static void flares_spawn(void);
static void flares_update(void);
static void flares_check_collect(void);
static void stars_load(void);
static void stars_check_collect(void);
static int  stars_count_collected(void);
static void draw_maze(void);
static void draw_player(void);
static void draw_exit(void);
static void draw_flares(void);
static void draw_stars(void);
static void draw_hud(uint32_t elapsed);
static void draw_star_icon(uint16_t cx, uint16_t cy, uint8_t lit);
static void render_diff_select(int selected);
static void render_win_screen(uint32_t ms, uint8_t new_best, int stars_this_run);
static void render_leaderboard(void);
static uint8_t tile_is_lit(int16_t col, int16_t row);
static uint8_t maze_cell(int16_t col, int16_t row);
static int16_t tile_pix_x(int16_t col);
static int16_t tile_pix_y(int16_t row);
static void sound_collect(void);
static void sound_flare_warn(void);
static void sound_win(void);
static void sound_move(void);
static void sound_select(void);
static void sound_back(void);
static void sound_star(void);
 
// Game state variables
static Player_t    player;
static Camera_t    camera;
static FlareItem_t flares[FLARE_COUNT];
static MazeStar_t  maze_stars[STAR_COUNT];
static int16_t     maze_rows;
static int16_t     maze_cols;
static int16_t     start_col;
static int16_t     start_row;
static int16_t     exit_col;
static int16_t     exit_row;
static int16_t     vp_w;
static int16_t     vp_h;
static uint8_t     tile_size;
static uint8_t     fog_on;
static uint8_t     flare_active;
static uint8_t     flare_warned;
static uint32_t    flare_end_tick;
static uint32_t    last_move_tick;
static uint32_t    game_start_tick;
 
// Leaderboard — persists across runs within same power-on session
// stars_at_best_time stores stars collected on the run that achieved the best time
static uint32_t best_times[3]         = {0, 0, 0};
static uint8_t  stars_at_best_time[3] = {0, 0, 0};
 
static int difficulty = DIFF_EASY;
static const uint8_t *maze_ptr;
 
// Maze helpers
static uint8_t maze_cell(int16_t col, int16_t row) {
  if (col < 0 || col >= maze_cols || row < 0 || row >= maze_rows) {
    return 1;
  }
  return *(maze_ptr + row * maze_cols + col);
}
 
static int16_t tile_pix_x(int16_t col) {
  return (int16_t)(MAZE_OFFSET_X + (col - camera.col) * tile_size);
}
 
static int16_t tile_pix_y(int16_t row) {
  return (int16_t)(MAZE_OFFSET_Y + (row - camera.row) * tile_size);
}
 
// Returns 1 if tile should be drawn bright, 0 if fogged
// Uses Chebyshev distance — a square check, no sqrt needed
static uint8_t tile_is_lit(int16_t col, int16_t row) {
  int16_t dc;
  int16_t dr;
  if (!fog_on || flare_active) {
    return 1;
  }
  dc = col - player.col;
  if (dc < 0) {
    dc = -dc;
  }
  dr = row - player.row;
  if (dr < 0) {
    dr = -dr;
  }
  if (dc > dr) {
    if (dc <= FOG_RADIUS) {
      return 1;
    }
    return 0;
  } else {
    if (dr <= FOG_RADIUS) {
      return 1;
    }
    return 0;
  }
}
 
// Difficulty settings
static void load_difficulty(int diff) {
  if (diff == DIFF_EASY) {
    maze_ptr  = &maze_easy[0][0];
    maze_rows = MAZE_EASY_ROWS;
    maze_cols = MAZE_EASY_COLS;
    tile_size = MAZE_EASY_TILE;
    start_col = MAZE_EASY_START_COL;
    start_row = MAZE_EASY_START_ROW;
    exit_col  = MAZE_EASY_EXIT_COL;
    exit_row  = MAZE_EASY_EXIT_ROW;
    fog_on    = 0;
  } else if (diff == DIFF_MEDIUM) {
    maze_ptr  = &maze_medium[0][0];
    maze_rows = MAZE_MEDIUM_ROWS;
    maze_cols = MAZE_MEDIUM_COLS;
    tile_size = MAZE_MEDIUM_TILE;
    start_col = MAZE_MEDIUM_START_COL;
    start_row = MAZE_MEDIUM_START_ROW;
    exit_col  = MAZE_MEDIUM_EXIT_COL;
    exit_row  = MAZE_MEDIUM_EXIT_ROW;
    fog_on    = 0;
  } else {
    maze_ptr  = &maze_hard[0][0];
    maze_rows = MAZE_HARD_ROWS;
    maze_cols = MAZE_HARD_COLS;
    tile_size = MAZE_HARD_TILE;
    start_col = MAZE_HARD_START_COL;
    start_row = MAZE_HARD_START_ROW;
    exit_col  = MAZE_HARD_EXIT_COL;
    exit_row  = MAZE_HARD_EXIT_ROW;
    fog_on    = 1;
  }
  vp_w = MAZE_VIEWPORT_W / tile_size;
  vp_h = MAZE_VIEWPORT_H / tile_size;
}
 
// Stars (collectibles) — fixed positions loaded from maze_map.h
static void stars_load(void) {
  int i;
  if (difficulty == DIFF_EASY) {
    maze_stars[0].col = MAZE_EASY_STAR0_COL;
    maze_stars[0].row = MAZE_EASY_STAR0_ROW;
    maze_stars[1].col = MAZE_EASY_STAR1_COL;
    maze_stars[1].row = MAZE_EASY_STAR1_ROW;
    maze_stars[2].col = MAZE_EASY_STAR2_COL;
    maze_stars[2].row = MAZE_EASY_STAR2_ROW;
  } else if (difficulty == DIFF_MEDIUM) {
    maze_stars[0].col = MAZE_MEDIUM_STAR0_COL;
    maze_stars[0].row = MAZE_MEDIUM_STAR0_ROW;
    maze_stars[1].col = MAZE_MEDIUM_STAR1_COL;
    maze_stars[1].row = MAZE_MEDIUM_STAR1_ROW;
    maze_stars[2].col = MAZE_MEDIUM_STAR2_COL;
    maze_stars[2].row = MAZE_MEDIUM_STAR2_ROW;
  } else {
    maze_stars[0].col = MAZE_HARD_STAR0_COL;
    maze_stars[0].row = MAZE_HARD_STAR0_ROW;
    maze_stars[1].col = MAZE_HARD_STAR1_COL;
    maze_stars[1].row = MAZE_HARD_STAR1_ROW;
    maze_stars[2].col = MAZE_HARD_STAR2_COL;
    maze_stars[2].row = MAZE_HARD_STAR2_ROW;
  }
  for (i = 0; i < STAR_COUNT; i++) {
    maze_stars[i].collected = 0;
  }
}
 
static void stars_check_collect(void) {
  int i;
  for (i = 0; i < STAR_COUNT; i++) {
    if (maze_stars[i].collected == 0) {
      if (maze_stars[i].col == player.col && maze_stars[i].row == player.row) {
        maze_stars[i].collected = 1;
        sound_star();
      }
    }
  }
}
 
static int stars_count_collected(void) {
  int i;
  int count = 0;
  for (i = 0; i < STAR_COUNT; i++) {
    if (maze_stars[i].collected) {
      count++;
    }
  }
  return count;
}
 
// Camera — centres on player, clamped to maze boundaries
static void camera_update(void) {
  int16_t ideal_col = player.col - vp_w / 2;
  int16_t ideal_row = player.row - vp_h / 2;
  int16_t max_col   = maze_cols - vp_w;
  int16_t max_row   = maze_rows - vp_h;
  if (ideal_col < 0) {
    ideal_col = 0;
  }
  if (ideal_col > max_col) {
    ideal_col = max_col;
  }
  if (ideal_row < 0) {
    ideal_row = 0;
  }
  if (ideal_row > max_row) {
    ideal_row = max_row;
  }
  camera.col = ideal_col;
  camera.row = ideal_row;
}
 
// Sprites (flare collectibles) — randomly placed on open tiles at game start
static void flares_spawn(void) {
  int i;
  int placed   = 0;
  int attempts = 0;
  int overlap;
  srand((unsigned int)HAL_GetTick());
  for (i = 0; i < FLARE_COUNT; i++) {
    flares[i].active = 0;
  }
  while (placed < FLARE_COUNT && attempts < 2000) {
    int16_t c = (int16_t)(1 + rand() % (maze_cols - 2));
    int16_t r = (int16_t)(1 + rand() % (maze_rows - 2));
    attempts++;
    if (maze_cell(c, r) != 0 || (c == start_col && r == start_row) || (c == exit_col && r == exit_row)) {
      attempts++;
    } else {
      overlap = 0;
      for (i = 0; i < STAR_COUNT; i++) {
        if (maze_stars[i].col == c && maze_stars[i].row == r) {
          overlap = 1;
        }
      }
      for (i = 0; i < placed; i++) {
        if (flares[i].col == c && flares[i].row == r) {
          overlap = 1;
        }
      }
      if (overlap == 0) {
        flares[placed].col    = c;
        flares[placed].row    = r;
        flares[placed].active = 1;
        placed++;
      }
    }
  }
}
 
static void flares_check_collect(void) {
  int i;
  if (!fog_on) {
    return;
  }
  for (i = 0; i < FLARE_COUNT; i++) {
    if (flares[i].active == 1 && flares[i].col == player.col && flares[i].row == player.row) {
      flares[i].active = 0;
      flare_active     = 1;
      flare_warned     = 0;
      flare_end_tick   = HAL_GetTick() + FLARE_DURATION_MS;
      sound_collect();
    }
  }
}
 
// Counts down the flare timer and plays warning sound 1s before darkness returns
static void flares_update(void) {
  uint32_t now;
  uint32_t remaining;
  if (!flare_active) {
    return;
  }
  now = HAL_GetTick();
  if (flare_end_tick > now) {
    remaining = flare_end_tick - now;
  } else {
    remaining = 0;
  }
  if (!flare_warned && remaining <= FLARE_WARNING_MS) {
    flare_warned = 1;
    sound_flare_warn();
  }
  if (remaining == 0) {
    flare_active = 0;
  }
}
 
// Init
static void maze_init(void) {
  load_difficulty(difficulty);
  stars_load();
  player.col      = start_col;
  player.row      = start_row;
  camera.col      = 0;
  camera.row      = 0;
  flare_active    = 0;
  flare_warned    = 0;
  last_move_tick  = 0;
  game_start_tick = HAL_GetTick();
  camera_update();
  if (fog_on) {
    flares_spawn();
  }
}
 
// Input — reads joystick and moves player one tile if valid
static void maze_handle_input(void) {
  Joystick_t jd;
  int16_t nc;
  int16_t nr;
  float ax;
  float ay;
  Joystick_Read(&joystick_cfg, &jd);
  if (jd.direction == CENTRE || jd.magnitude < 0.3f) {
    return;
  }
  if ((HAL_GetTick() - last_move_tick) < MOVE_COOLDOWN) {
    return;
  }
  nc = player.col;
  nr = player.row;
  if (jd.coord_mapped.x < 0) {
    ax = -jd.coord_mapped.x;
  } else {
    ax = jd.coord_mapped.x;
  }
  if (jd.coord_mapped.y < 0) {
    ay = -jd.coord_mapped.y;
  } else {
    ay = jd.coord_mapped.y;
  }
  if (jd.direction == N) {
    nr--;
  } else if (jd.direction == S) {
    nr++;
  } else if (jd.direction == E) {
    nc++;
  } else if (jd.direction == W) {
    nc--;
  } else if (jd.direction == NE) {
    if (ay >= ax) {
      nr--;
    } else {
      nc++;
    }
  } else if (jd.direction == NW) {
    if (ay >= ax) {
      nr--;
    } else {
      nc--;
    }
  } else if (jd.direction == SE) {
    if (ay >= ax) {
      nr++;
    } else {
      nc++;
    }
  } else if (jd.direction == SW) {
    if (ay >= ax) {
      nr++;
    } else {
      nc--;
    }
  }
  if (nc < 0 || nc >= maze_cols || nr < 0 || nr >= maze_rows) {
    return;
  }
  if (maze_cell(nc, nr) == 1) {
    return;  // wall collision
  }
  player.col     = nc;
  player.row     = nr;
  last_move_tick = HAL_GetTick();
  camera_update();
  sound_move();
  flares_check_collect();
  stars_check_collect();
}
 
// Update
static void maze_update(void) {
  flares_update();
  maze_handle_input();
}
 
// Creating star shape using individual pixel calls
static void draw_star_icon(uint16_t cx, uint16_t cy, uint8_t lit) {
  uint8_t col;
  if (lit) {
    col = COL_STAR_LIT;
  } else {
    col = COL_STAR_GREY;
  }
  LCD_Set_Pixel(cx,     cy - 3, col);
  LCD_Set_Pixel(cx,     cy - 2, col);
  LCD_Set_Pixel(cx + 3, cy - 1, col);
  LCD_Set_Pixel(cx + 2, cy,     col);
  LCD_Set_Pixel(cx + 2, cy + 3, col);
  LCD_Set_Pixel(cx + 1, cy + 2, col);
  LCD_Set_Pixel(cx - 2, cy + 3, col);
  LCD_Set_Pixel(cx - 1, cy + 2, col);
  LCD_Set_Pixel(cx - 3, cy - 1, col);
  LCD_Set_Pixel(cx - 2, cy,     col);
  LCD_Set_Pixel(cx,     cy - 1, col);
  LCD_Set_Pixel(cx,     cy,     col);
  LCD_Set_Pixel(cx,     cy + 1, col);
  LCD_Set_Pixel(cx - 1, cy,     col);
  LCD_Set_Pixel(cx + 1, cy,     col);
  LCD_Set_Pixel(cx - 1, cy + 1, col);
  LCD_Set_Pixel(cx + 1, cy + 1, col);
}
 
// Drawing — each function handles one layer of the game scene
static void draw_maze(void) {
  int16_t row;
  int16_t col;
  int16_t px;
  int16_t py;
  uint8_t lit;
  uint8_t cell;
  uint8_t colour;
  for (row = camera.row; row < camera.row + vp_h + 1; row++) {
    for (col = camera.col; col < camera.col + vp_w + 1; col++) {
      px  = tile_pix_x(col);
      py  = tile_pix_y(row);
      if (px >= MAZE_OFFSET_X && px + tile_size <= MAZE_OFFSET_X + MAZE_VIEWPORT_W) {
        if (py >= MAZE_OFFSET_Y && py + tile_size <= MAZE_OFFSET_Y + MAZE_VIEWPORT_H) {
          lit  = tile_is_lit(col, row);
          cell = maze_cell(col, row);
          if (lit) {
            if (cell) {
              colour = COL_WALL;
            } else {
              colour = COL_PATH;
            }
          } else {
            colour = COL_BLACK;  // fogged tile — invisible
          }
          LCD_Draw_Rect((uint16_t)px, (uint16_t)py, tile_size, tile_size, colour, 1);
        }
      }
    }
  }
  if (tile_is_lit(start_col, start_row)) {
    px = tile_pix_x(start_col);
    py = tile_pix_y(start_row);
    if (px >= MAZE_OFFSET_X && py >= MAZE_OFFSET_Y) {
      LCD_Draw_Rect((uint16_t)px, (uint16_t)py, tile_size, tile_size, COL_START, 0);
    }
  }
}
 
static void draw_exit(void) {
  int16_t px;
  int16_t py;
  if (!tile_is_lit(exit_col, exit_row)) {
    return;
  }
  px = tile_pix_x(exit_col);
  py = tile_pix_y(exit_row);
  if (px < MAZE_OFFSET_X || px + tile_size > MAZE_OFFSET_X + MAZE_VIEWPORT_W) {
    return;
  }
  if (py < MAZE_OFFSET_Y || py + tile_size > MAZE_OFFSET_Y + MAZE_VIEWPORT_H) {
    return;
  }
  LCD_Draw_Rect((uint16_t)px, (uint16_t)py, tile_size, tile_size, COL_EXIT, 1);
  if (tile_size >= 8) {
    LCD_printChar('E', (uint16_t)(px + 1), (uint16_t)(py + 1), COL_BLACK);
  }
}
 
static void draw_player(void) {
  int16_t px = tile_pix_x(player.col);
  int16_t py = tile_pix_y(player.row);
  uint16_t cx;
  uint16_t cy;
  uint8_t r;
  if (px < MAZE_OFFSET_X || px + tile_size > MAZE_OFFSET_X + MAZE_VIEWPORT_W) {
    return;
  }
  if (py < MAZE_OFFSET_Y || py + tile_size > MAZE_OFFSET_Y + MAZE_VIEWPORT_H) {
    return;
  }
  cx = (uint16_t)(px + tile_size / 2);
  cy = (uint16_t)(py + tile_size / 2);
  r  = (uint8_t)(tile_size / 2 - 1);
  if (r < 1) {
    r = 1;
  }
  LCD_Draw_Circle(cx, cy, r, COL_PLAYER, 1);
}
 
static void draw_flares(void) {
  int i;
  int16_t px;
  int16_t py;
  uint8_t icon;
  if (!fog_on) {
    return;
  }
  for (i = 0; i < FLARE_COUNT; i++) {
    if (flares[i].active == 1 && tile_is_lit(flares[i].col, flares[i].row)) {
      px = tile_pix_x(flares[i].col);
      py = tile_pix_y(flares[i].row);
      if (px >= MAZE_OFFSET_X && px + tile_size <= MAZE_OFFSET_X + MAZE_VIEWPORT_W) {
        if (py >= MAZE_OFFSET_Y && py + tile_size <= MAZE_OFFSET_Y + MAZE_VIEWPORT_H) {
          icon = tile_size / 2 - 1;
          if (icon < 1) {
            icon = 1;
          }
          LCD_Draw_Rect((uint16_t)(px + tile_size / 2 - icon / 2),
                        (uint16_t)(py + tile_size / 2 - icon / 2),
                        icon, icon, COL_FLARE, 1);
        }
      }
    }
  }
}
 
static void draw_stars(void) {
  int i;
  int16_t px;
  int16_t py;
  uint16_t cx;
  uint16_t cy;
  for (i = 0; i < STAR_COUNT; i++) {
    if (maze_stars[i].collected == 0 && tile_is_lit(maze_stars[i].col, maze_stars[i].row)) {
      px = tile_pix_x(maze_stars[i].col);
      py = tile_pix_y(maze_stars[i].row);
      if (px >= MAZE_OFFSET_X && px + tile_size <= MAZE_OFFSET_X + MAZE_VIEWPORT_W) {
        if (py >= MAZE_OFFSET_Y && py + tile_size <= MAZE_OFFSET_Y + MAZE_VIEWPORT_H) {
          cx = (uint16_t)(px + tile_size / 2);
          cy = (uint16_t)(py + tile_size / 2);
          draw_star_icon(cx, cy, 1);  // always yellow when visible in maze
        }
      }
    }
  }
}
 
static void draw_hud(uint32_t elapsed) {
  int total_seconds;
  int minutes;
  int seconds;
  int tenths;
  uint32_t bw;
  uint32_t now;
  uint32_t rem;
  char buf[20];
  int i;
  int remaining_flares = 0;
  // Calculate time components for display
  total_seconds = (int)(elapsed / 1000);
  minutes       = total_seconds / 60;
  seconds       = total_seconds % 60;
  tenths        = (int)((elapsed % 1000) / 100);
  sprintf(buf, "%02d:%02d.%d", minutes, seconds, tenths);
  LCD_printString("MAZE",    2,   2, COL_HUD,  1);
  LCD_printString(buf,      75,   2, COL_HUD,  1);
  LCD_printString("B2=QUIT", 170, 2, COL_WALL, 1);
  // Stars collected counter in HUD
  for (i = 0; i < STAR_COUNT; i++) {
    draw_star_icon((uint16_t)(125 + i * 12), 6, maze_stars[i].collected);
  }
  if (fog_on && flare_active) {
    now = HAL_GetTick();
    if (flare_end_tick > now) {
      rem = flare_end_tick - now;
    } else {
      rem = 0;
    }
    bw = rem * 240UL / FLARE_DURATION_MS;
    if (bw > 239) {
      bw = 239;
    }
    LCD_Draw_Rect(0, 14, (uint16_t)bw, 4, COL_FLARE, 1);
  } else {
    bw = (elapsed % 60000) * 240UL / 60000UL;
    if (bw > 239) {
      bw = 239;
    }
    LCD_Draw_Rect(0, 14, (uint16_t)bw, 4, COL_BAR, 1);
  }
  LCD_Draw_Line(0, 19, 239, 19, COL_WALL);
  if (fog_on) {
    for (i = 0; i < FLARE_COUNT; i++) {
      if (flares[i].active) {
        remaining_flares++;
      }
    }
    sprintf(buf, "*%d", remaining_flares);
    LCD_printString(buf, 155, 2, COL_FLARE, 1);
  }
}
 
// Render — clears buffer, draws all layers, refreshes LCD
static void maze_render(uint32_t elapsed) {
  LCD_Fill_Buffer(COL_BLACK);
  draw_maze();
  draw_flares();
  draw_stars();
  draw_exit();
  draw_player();
  draw_hud(elapsed);
  LCD_Refresh(&cfg0);
}
 
// Leaderboard with best time and stars collected on that best time run
static void render_leaderboard(void) {
  const char *labels[3] = {"Easy  ", "Medium", "Hard  "};
  char buf[24];
  int i;
  int s;
  int total_seconds;
  int minutes;
  int seconds;
  int tenths;
  uint16_t y;
  uint16_t sx;
  uint16_t sy;
  for (i = 0; i < 3; i++) {
    y = (uint16_t)(168 + i * 20);
    if (best_times[i] == 0) {
      sprintf(buf, "%s  --:--.--", labels[i]);
    } else {
      // Calculate time components for display
      total_seconds = (int)(best_times[i] / 1000);
      minutes = total_seconds / 60;
      seconds = total_seconds % 60;
      tenths  = (int)((best_times[i] % 1000) / 100);
      sprintf(buf, "%s  %02d:%02d.%d", labels[i], minutes, seconds, tenths);
    }
    LCD_printString(buf, 10, y, COL_HUD, 1);
    // 3 star icons showing stars collected on the best time run
    for (s = 0; s < STAR_COUNT; s++) {
      sx = (uint16_t)(175 + s * 14);
      sy = (uint16_t)(y + 3);
      if (s < stars_at_best_time[i]) {
        draw_star_icon(sx, sy, 1);
      } else {
        draw_star_icon(sx, sy, 0);
      }
    }
  }
}
 
// Difficulty select screen
static void render_diff_select(int selected) {
  const char *labels[3] = {"  EASY  ", " MEDIUM ", "  HARD  "};
  int i;
  uint16_t y;
  LCD_Fill_Buffer(COL_BLACK);
  LCD_printString("SELECT LEVEL", 30, 15, COL_HUD, 2);
  for (i = 0; i < 3; i++) {
    y = (uint16_t)(55 + i * 30);
    if (i == selected) {
      LCD_Draw_Rect(15, y - 2, 210, 20, COL_SEL, 1);
      LCD_printString(labels[i], 55, y, COL_BLACK, 2);
    } else {
      LCD_printString(labels[i], 55, y, COL_HUD, 2);
    }
  }
  LCD_printString("UP/DOWN = Navigate", 8, 130, COL_HUD, 1);
  LCD_printString("BT3     = Select",   8, 143, COL_HUD, 1);
  LCD_printString("BT2     = Main Menu",8, 156, COL_HUD, 1);
  render_leaderboard();
  LCD_Refresh(&cfg0);
}
 
static void render_win_screen(uint32_t final_ms, uint8_t new_best, int stars_this_run) {
  int total_seconds;
  int minutes;
  int seconds;
  int tenths;
  char buf[20];
  int s;
  uint16_t sx;
  // Calculate time components for display
  total_seconds = (int)(final_ms / 1000);
  minutes       = total_seconds / 60;
  seconds       = total_seconds % 60;
  tenths        = (int)((final_ms % 1000) / 100);
  sprintf(buf, "%02d:%02d.%d", minutes, seconds, tenths);
  LCD_Fill_Buffer(COL_BLACK);
  LCD_printString("YOU ESCAPED!", 28,  55, COL_EXIT,   2);
  LCD_printString("TIME:",        72,  92, COL_HUD,    2);
  LCD_printString(buf,            55, 110, COL_BAR,    2);
  // Show stars from the best time run, not necessarily this run
  for (s = 0; s < STAR_COUNT; s++) {
    sx = (uint16_t)(80 + s * 32);
    if (s < stars_at_best_time[difficulty]) {
      draw_star_icon(sx, 145, 1);
    } else {
      draw_star_icon(sx, 145, 0);
    }
  }
  if (new_best) {
    LCD_printString("NEW BEST!", 68, 162, COL_PLAYER, 2);
  }
  LCD_printString("BT3 = Play Again",  10, 190, COL_HUD, 1);
  LCD_printString("BT2 = Diff Select", 10, 205, COL_HUD, 1);
  LCD_Refresh(&cfg0);
  (void)stars_this_run;  // stars_this_run not used — display shows best time stars
}
 
// Sound effects
static void sound_move(void) {
  buzzer_tone(&buzzer_cfg, 880, 100);
  HAL_Delay(8);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_select(void) {
  buzzer_tone(&buzzer_cfg, 880, 100);
  HAL_Delay(60);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_back(void) {
  buzzer_tone(&buzzer_cfg, 440, 100);
  HAL_Delay(80);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_star(void) {
  buzzer_tone(&buzzer_cfg, 1200, 100);
  HAL_Delay(70);
  buzzer_tone(&buzzer_cfg, 1600, 100);
  HAL_Delay(80);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_collect(void) {
  buzzer_tone(&buzzer_cfg, 1000, 100);
  HAL_Delay(60);
  buzzer_tone(&buzzer_cfg, 1400, 100);
  HAL_Delay(80);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_flare_warn(void) {
  buzzer_tone(&buzzer_cfg, 600, 100);
  HAL_Delay(40);
  buzzer_tone(&buzzer_cfg, 400, 100);
  HAL_Delay(40);
  buzzer_off(&buzzer_cfg);
}
 
static void sound_win(void) {
  static const uint16_t notes[]     = {523, 659, 784, 1047};
  static const uint16_t durations[] = { 80,  80,  80,  200};
  int i;
  for (i = 0; i < 4; i++) {
    buzzer_tone(&buzzer_cfg, notes[i], 100);
    HAL_Delay(durations[i]);
  }
  buzzer_off(&buzzer_cfg);
}
// Public entry point
MenuState Game2_Run(void) {
  int selected       = DIFF_EASY;
  uint32_t last_joy_move = 0;
 
  while (1) {
    // Difficulty select loop
    while (1) {
      uint32_t now = HAL_GetTick();
      Input_Read();
      if (current_input.btn3_pressed) {
        sound_select();
        difficulty = selected;
        break;
      }
      if (current_input.btn2_pressed) {
        sound_back();
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);
        return MENU_STATE_HOME;
      }
      if (now - last_joy_move > 300) {
        Joystick_t jd;
        Joystick_Read(&joystick_cfg, &jd);
        if (jd.direction == N || jd.direction == NE || jd.direction == NW) {
          selected = (selected - 1 + 3) % 3;
          last_joy_move = now;
        } else if (jd.direction == S || jd.direction == SE || jd.direction == SW) {
          selected = (selected + 1) % 3;
          last_joy_move = now;
        }
      }
      render_diff_select(selected);
      HAL_Delay(FRAME_TIME);
    }
 
    maze_init();
    buzzer_tone(&buzzer_cfg, 880, 25);
    HAL_Delay(80);
    buzzer_off(&buzzer_cfg);
 
    while (1) {
      uint32_t frame_start = HAL_GetTick();
      uint32_t elapsed     = frame_start - game_start_tick;
      Input_Read();
      if (current_input.btn2_pressed) {
        sound_back();
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);
        break;
      }
      maze_update();
      if (player.col == exit_col && player.row == exit_row) {
        int stars_this_run = stars_count_collected();
        uint8_t new_best   = 0;
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_SET);
        sound_win();
        // Update best time and record stars collected on that run
        if (best_times[difficulty] == 0 || elapsed < best_times[difficulty]) {
          best_times[difficulty]         = elapsed;
          stars_at_best_time[difficulty] = (uint8_t)stars_this_run;
          new_best = 1;
        }
        // Win screen loop
        while (1) {
          Input_Read();
          if (current_input.btn3_pressed) {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);
            maze_init();
            break;
          }
          if (current_input.btn2_pressed) {
            sound_back();
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_15, GPIO_PIN_RESET);
            goto diff_select;
          }
          render_win_screen(elapsed, new_best, stars_this_run);
          HAL_Delay(FRAME_TIME);
        }
        continue;
      }
      maze_render(elapsed);
      uint32_t ft = HAL_GetTick() - frame_start;
      if (ft < FRAME_TIME) {
        HAL_Delay(FRAME_TIME - ft);
      }
    }
    diff_select:;
  }
}
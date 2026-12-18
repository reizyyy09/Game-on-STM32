#include <string.h>
#include "main.h"

#define INVUL_TICKS 10
#define CAM_MAX     (WORLD_W - SCREEN_W)

static const char level[SCREEN_H][WORLD_W + 1] = {
"........................................................................................................................................................................................................", // 0
"........................................................................................................................................................................................................", // 1
"........................................................................................................................................................................................................", // 2
"........................................................................................................................................................................................................", // 3
"........................................................................................................................................................................................................", // 4
".................................................................................................................................................................m......................................", // 5
"...............................m.............................m........................m..............................................m.............................................................F####", // 6
"......................................................................................................................m.........................................###................m......##############", // 7
"..........................................m.....................................m.....##.........................m..............................................###.......................##############", // 8
"......................................................................m...............##..............................##.....................m..............###.###..##...........###.....##############", // 9
".....................................................m..........................##....##....##...................##...##....................####............###.###...............###.....##############", // 10
"...............................s....................###......s........##........##....##....##......s.......##...##...##...##........s......####.....s......###.###.........###...###.....##############", // 11
"..P.......m...m...m...........sss...................###.....sss.................##....##....##.....sss......##...##...##...##.......sss.....####....sss.....###.###.........###...###.....##############", // 12
"#########################################....#######################......################################.....................####################################......###############################", // 13
"#########################################....#######################......################################.....................####################################......###############################", // 14
"#########################################....#######################......################################.....................####################################......###############################", // 15
};

static uint8_t x_cur = 0, start_x = 0, start_y = 0, cam_x = 0;
static int8_t  y_cur = 3, vy = 0;
static uint8_t coin = 0, hp = PLAYER_HP, invul = 0;
static uint8_t taken[SCREEN_H][WORLD_W];

static uint8_t is_solid(int16_t x, int16_t y) {
    if (x < 0 || x >= WORLD_W) return 1;
    if (y < 0 || y >= SCREEN_H) return 0;
    return level[y][x] == '#' || level[y][x] == 's';
}

static uint8_t is_spike(int16_t x, int16_t y) {
    if (x < 0 || x >= WORLD_W || y < 0 || y >= SCREEN_H) return 0;
    return level[y][x] == 's';
}

static uint8_t is_coin(int16_t x, int16_t y) {
    if (x < 0 || x >= WORLD_W || y < 0 || y >= SCREEN_H) return 0;
    return level[y][x] == 'm' && !taken[y][x];
}

static void collect_money(void) {
    for (int8_t dy = 0; dy < PLAYER_HEIGHT; dy++) {
        int16_t y = y_cur - dy;
        if (is_coin(x_cur, y)) {
            taken[y][x_cur] = 1;
            coin++;
        }
    }
}

static void reset_game(void) {
    x_cur = start_x;
    y_cur = start_y;
    vy = 0;
    hp = PLAYER_HP;
    invul = 0;
    coin = 0;
    memset(taken, 0, sizeof(taken));
}

static void check_hazards(void) {
    if (invul) { invul--; return; }

    if (is_spike(x_cur, y_cur + 1) || is_spike(x_cur, y_cur - PLAYER_HEIGHT) ||
        is_spike(x_cur - 1, y_cur) || is_spike(x_cur - 1, y_cur - 1) ||
        is_spike(x_cur + 1, y_cur) || is_spike(x_cur + 1, y_cur - 1)) {
        invul = INVUL_TICKS;
        vy = -3;
        if (--hp == 0) reset_game();
    }
}

static void load_level(void) {
    for (uint8_t y = 0; y < SCREEN_H; y++)
        for (uint16_t x = 0; x < WORLD_W; x++)
            if (level[y][x] == 'P') { start_x = x; start_y = y; }
    x_cur = start_x;
    y_cur = start_y;
}

static void jump(void) {
    if (button_pressed_event(BTN_JUMP) && is_solid(x_cur, y_cur + 1)&& !is_solid(x_cur, y_cur - PLAYER_HEIGHT)) vy = -4;
}

static void go_right(void) {
    if (button_is_down(BTN_RIGHT) && !is_solid(x_cur + 1, y_cur) && !is_solid(x_cur + 1, y_cur - 1)) x_cur++;
}

static void go_left(void) {
    if (button_is_down(BTN_LEFT) && !is_solid(x_cur - 1, y_cur) && !is_solid(x_cur - 1, y_cur - 1)) x_cur--;
}

static void apply_gravity(void) {
    if (vy < 2) vy++;

    int8_t  step  = (vy > 0) ? 1 : -1;
    uint8_t steps = (vy > 0) ? vy : -vy;

    for (uint8_t i = 0; i < steps; i++) {
        int16_t ny    = y_cur + step;
        int16_t probe = (step > 0) ? ny : ny - (PLAYER_HEIGHT - 1);
        if (is_solid(x_cur, probe)) { vy = 0; break; }
        y_cur = ny;
    }

    if (y_cur > SCREEN_H + 3) reset_game();   /* упал в яму */
}

static void apply_camera(void) {
    int16_t c = (int16_t)x_cur - 15;
    if (c < 0) c = 0;
    if (c > CAM_MAX) c = CAM_MAX;
    cam_x = c;
}

static void draw_world(void) {
    display_clear();

    for (uint8_t y = 0; y < SCREEN_H; y++)
        for (uint8_t x = 0; x < SCREEN_W; x++)
            if (is_solid(cam_x + x, y) || is_coin(cam_x + x, y))
                display_set_pixel(x, y, 1);

    for (uint8_t i = 0; i < coin; i++) display_set_pixel(i, 0, 1);                
    for (uint8_t i = 0; i < hp; i++)   display_set_pixel(SCREEN_W - 1 - i, 0, 1); 

    if (!(invul & 1)) {                                                        
        display_set_pixel(x_cur - cam_x, y_cur, 1);
        display_set_pixel(x_cur - cam_x, y_cur - 1, 1);
    }
}

int main(void) {
    timer_init();
    display_init();
    buttons_init();

    load_level();
    apply_camera();
    draw_world();

    uint32_t next_tick = millis() + GAME_TICK_MS;

    while (1) {
        display_refresh();
        buttons_update();

        uint32_t now = millis();
        /* Разность со знаком нужна, чтобы сравнение работало
         * даже после переполнения millis() через 49 дней. */
        if ((int32_t)(now - next_tick) >= 0) {
            next_tick += GAME_TICK_MS;

            apply_gravity();
            jump();
            go_right();
            go_left();
            collect_money();
            check_hazards();

            if (y_cur >= 0 && y_cur < SCREEN_H && level[y_cur][x_cur] == 'F') reset_game();

            apply_camera();
            draw_world();
        }
    }
}

#ifndef INIT_H_
#define INIT_H_

#include <stdint.h>
#include "stm32f429xx.h"

/* Размер LED-матрицы P10 */
#define SCREEN_W 32
#define SCREEN_H 16

void timer_init(void);       /* запускает SysTick на 1 мс */
uint32_t millis(void);       /* сколько миллисекунд прошло с запуска */

void display_init(void);
void display_clear(void);
void display_set_pixel(uint8_t x, uint8_t y, uint8_t on);
void display_refresh(void);

/*Кнопки
D0 (PG9)  - прыжок
D1 (PG14) - вправо
D2 (PF15) - влево
 */
enum { BTN_JUMP, BTN_RIGHT, BTN_LEFT, BTN_COUNT };

void buttons_init(void);
void buttons_update(void);
uint8_t button_pressed_event(uint8_t id);
uint8_t button_is_down(uint8_t id);

#endif /* INIT_H_ */

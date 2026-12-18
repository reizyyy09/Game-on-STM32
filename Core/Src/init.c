#include "init.h"
#include <string.h>

/* Пины панели P10 
 * R   PA7  (SPI1_MOSI, D11)
 * CLK   PA5  (SPI1_SCK,  D13)
 * LAT          PE9  (D6)
 * OE     PD15 (D9)
 * A          PF14 (D4)
 * B       PE11 (D5)
 */
#define PIN_OE         15
#define PIN_LAT         9
#define PIN_A          14
#define PIN_B          11
#define PIN_SPI_SCK     5
#define PIN_SPI_MOSI    7
#define SPI_AF          5

#define GPIO_MODE_INPUT   0U
#define GPIO_MODE_OUTPUT  1U
#define GPIO_MODE_AF      2U

#define ROW_BYTES       16   /* байт в одной строке кадра (128 бит) */
#define SCAN_STEPS       4   /* сколько раз за кадр переключаем строки */
#define ROWS_PER_STEP    4   /* сколько строк горит одновременно */

#define BRIGHTNESS_ON   10
#define BRIGHTNESS_OFF  100
#define LAT_DELAY_LOOPS 5

#define DEBOUNCE_MS      5

uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

void timer_init(void)
{
    ms_ticks = 0;
    SysTick_Config(SystemCoreClock / 1000U);
}

uint32_t millis(void)
{
    return ms_ticks;
}

__STATIC_FORCEINLINE void pin_high(GPIO_TypeDef *port, uint8_t pin)
{
    port->BSRR = 1U << pin;
}

__STATIC_FORCEINLINE void pin_low(GPIO_TypeDef *port, uint8_t pin)
{
    port->BSRR = 1U << (pin + 16);
}

__STATIC_FORCEINLINE void pin_write(GPIO_TypeDef *port, uint8_t pin, uint8_t level)
{
    if (level) {
        pin_high(port, pin);
    } else {
        pin_low(port, pin);
    }
}

__STATIC_FORCEINLINE void oe_enable(void)
{
    pin_high(GPIOD, PIN_OE);
}

__STATIC_FORCEINLINE void oe_disable(void)
{
    pin_low(GPIOD, PIN_OE);
}

void gpio_set_mode(GPIO_TypeDef *port, uint8_t pin, uint32_t mode)
{
    uint32_t shift = (uint32_t)pin * 2U;
    uint32_t mask  = 3U << shift;

    port->MODER = (port->MODER & ~mask) | (mode << shift);
}

void gpio_output(GPIO_TypeDef *port, uint8_t pin)
{
    gpio_set_mode(port, pin, GPIO_MODE_OUTPUT);
}

void gpio_input_pullup(GPIO_TypeDef *port, uint8_t pin)
{
    uint32_t shift = (uint32_t)pin * 2U;

    gpio_set_mode(port, pin, GPIO_MODE_INPUT);
    port->PUPDR = (port->PUPDR & ~(3U << shift)) | (1U << shift);
}

void gpio_af(GPIO_TypeDef *port, uint8_t pin, uint8_t af)
{
    uint8_t  reg   = pin / 8;        
    uint8_t  index = pin % 8;       
    uint32_t shift = (uint32_t)index * 4U;
    uint32_t mask  = 0xFU << shift;

    gpio_set_mode(port, pin, GPIO_MODE_AF);
    port->AFR[reg] = (port->AFR[reg] & ~mask) | ((uint32_t)af << shift);
}

uint8_t frame_buffer[SCAN_STEPS][ROW_BYTES];

void delay_loops(uint32_t loops)
{
    while (loops--) {
        __NOP();
    }
}

void display_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN
                  | RCC_AHB1ENR_GPIODEN
                  | RCC_AHB1ENR_GPIOEEN
                  | RCC_AHB1ENR_GPIOFEN;
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    __DSB();

    gpio_output(GPIOD, PIN_OE);
    gpio_output(GPIOE, PIN_LAT);
    gpio_output(GPIOE, PIN_B);
    gpio_output(GPIOF, PIN_A);

    gpio_af(GPIOA, PIN_SPI_SCK, SPI_AF);
    gpio_af(GPIOA, PIN_SPI_MOSI, SPI_AF);

    GPIOA->OSPEEDR |= (3U << (PIN_SPI_SCK * 2))
                    | (3U << (PIN_SPI_MOSI * 2));

    SPI1->CR1 = SPI_CR1_MSTR
              | SPI_CR1_SSM
              | SPI_CR1_SSI
              | SPI_CR1_BR_0
              | SPI_CR1_BR_1;
    SPI1->CR2 = 0;
    SPI1->CR1 |= SPI_CR1_SPE;

    pin_low(GPIOE, PIN_LAT);
    oe_disable();
    display_clear();
}

void display_clear(void)
{
    memset(frame_buffer, 0xFF, sizeof(frame_buffer));  
}

void display_set_pixel(uint8_t x, uint8_t y, uint8_t on)
{
    if (x >= SCREEN_W || y >= SCREEN_H) return;

    uint8_t scan_step   = y % SCAN_STEPS;   
    uint8_t row_in_step = y / SCAN_STEPS;  
    uint8_t block       = x / 8;           
    uint8_t bit         = 7 - (x % 8);      

    uint8_t byte = block * ROWS_PER_STEP + (ROWS_PER_STEP - 1 - row_in_step);
    uint8_t mask = (uint8_t)(1U << bit);

    if (on) {
        frame_buffer[scan_step][byte] &= (uint8_t)~mask;   /* 0 = горит */
    } else {
        frame_buffer[scan_step][byte] |= mask;
    }
}

void send_row(const uint8_t *row)
{
    for (uint8_t i = 0; i < ROW_BYTES; i++) {
        while ((SPI1->SR & SPI_SR_TXE) == 0) { }  
        SPI1->DR = row[i];
    }

    while ((SPI1->SR & SPI_SR_BSY) != 0) { }      
    (void)SPI1->DR;                             
}

void display_refresh(void)
{
    for (uint8_t step = 0; step < SCAN_STEPS; step++) {
        send_row(frame_buffer[step]);

        oe_disable();                             
        pin_write(GPIOF, PIN_A, step % 2);
        pin_write(GPIOE, PIN_B, step / 2);

        pin_high(GPIOE, PIN_LAT);             
        delay_loops(LAT_DELAY_LOOPS);
        pin_low(GPIOE, PIN_LAT);

        oe_enable();                            
        delay_loops(BRIGHTNESS_ON);
        oe_disable();                             
        delay_loops(BRIGHTNESS_OFF);
    }
}
typedef struct {
    GPIO_TypeDef *port;
    uint8_t  pin;
    uint8_t  raw;          // что на пине сейчас 
    uint8_t  pressed;      //подтверждённое состояние 
    uint8_t  event;        //было новое нажатие 
    uint32_t changed_ms;   //когда последний раз менялся raw
} button_t;

//Точки перед .port и .pin — это именованная инициализация полей структуры

button_t buttons[BTN_COUNT] = {
    [BTN_JUMP]  = { .port = GPIOG, .pin =  9 },
    [BTN_RIGHT] = { .port = GPIOG, .pin = 14 },
    [BTN_LEFT]  = { .port = GPIOF, .pin = 15 },
};

void buttons_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOFEN | RCC_AHB1ENR_GPIOGEN;
    __DSB();

    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        gpio_input_pullup(buttons[i].port, buttons[i].pin);
    }
}

void buttons_update(void)
{
    uint32_t now = millis();

    for (uint8_t i = 0; i < BTN_COUNT; i++) {
        button_t *b = &buttons[i];

        uint8_t level_high = (b->port->IDR & (1U << b->pin)) != 0;
        uint8_t is_down    = !level_high;

        if (is_down != b->raw) {
            b->raw = is_down;
            b->changed_ms = now;
        }

        uint8_t settled = (now - b->changed_ms) >= DEBOUNCE_MS;

        if (settled && is_down != b->pressed) {
            b->pressed = is_down;
            if (is_down) {
                b->event = 1;
            }
        }
    }
}

uint8_t button_pressed_event(uint8_t id)
{
    if (!buttons[id].event) {
        return 0;
    }

    buttons[id].event = 0;
    return 1;
}

uint8_t button_is_down(uint8_t id)
{
    return buttons[id].pressed;
}
/* STM32F429ZI, Six-channel sequencer.
 * Clock: HSI 16 MHz -> PLL -> 168 MHz; SysTick: 1 ms.
 * LED1..3: PB0/PB7/PB14. LED4..6: PF12/PF14/PF15.
 * USER: PC13 active HIGH, EXTI13. Button2: PF13 active LOW.
 * PC13 and PF13 share EXTI13: Button2 is sampled every millisecond.
 */
#include "stm32f429xx.h"
#include <stdint.h>

#define LED_COUNT 6U
#define DEBOUNCE_MS 30U
#define LONG_PRESS_MS 2000U
#define LINE13 (1UL << 13)

volatile uint32_t system_ms;
volatile uint8_t user_irq_active;

/* LOGIC BEGIN */
typedef struct {
    uint8_t candidate, stable;
    uint32_t changed_at;
} Button;

/* These variables can be inspected in the debugger. Indices start at zero. */
uint8_t enabled_count = 0;
uint8_t selected_led = 0;
uint8_t frequency_index[LED_COUNT] = {0};
uint8_t led_state[LED_COUNT] = {0};
static uint32_t phase[LED_COUNT];
static uint32_t led_updated_at[LED_COUNT];
static const uint8_t frequency_tenths[3] = {3, 10, 16};
static Button user_button, external_button;
static uint32_t external_pressed_at;
static uint8_t external_long_handled;

/* Return 1 on a debounced press, -1 on release, 0 otherwise. */
static int button_update(Button *b, uint8_t pressed, uint32_t now)
{
    if (pressed != b->candidate) {
        b->candidate = pressed;
        b->changed_at = now;
    }
    if (b->stable != b->candidate &&
        (uint32_t)(now - b->changed_at) >= DEBOUNCE_MS) {
        b->stable = b->candidate;
        return b->stable ? 1 : -1;
    }
    return 0;
}

static void enable_next_led(uint32_t now)
{
    if (enabled_count == LED_COUNT) {
        enabled_count = 0;
        for (uint32_t i = 0; i < LED_COUNT; ++i) {
            led_state[i] = 0;
            phase[i] = 0;
            led_updated_at[i] = now;
        }
    } else {
        uint8_t i = enabled_count++;
        led_state[i] = 1;
        phase[i] = 0;
        led_updated_at[i] = now;
    }
}

static void select_next_led(void)
{
    selected_led = (uint8_t)((selected_led + 1U) % LED_COUNT);
}

static void change_frequency(uint32_t now)
{
    uint8_t i = selected_led;
    frequency_index[i] = (uint8_t)((frequency_index[i] + 1U) % 3U);
    phase[i] = 0;
    led_updated_at[i] = now;
    led_state[i] = (i < enabled_count) ? 1U : 0U;
}

static void external_button_task(uint8_t pressed, uint32_t now)
{
    int event = button_update(&external_button, pressed, now);
    if (event == 1) {
        external_pressed_at = external_button.changed_at;
        external_long_handled = 0;
    }
    if (event == -1 && !external_long_handled) {
        uint32_t held = external_button.changed_at - external_pressed_at;
        if (held >= LONG_PRESS_MS) select_next_led();
        else change_frequency(now);
    }
    if (external_button.stable && external_button.candidate &&
        !external_long_handled &&
        (uint32_t)(now - external_pressed_at) >= LONG_PRESS_MS) {
        select_next_led();
        external_long_handled = 1;
    }
}

static void update_led_states(uint32_t now)
{
    for (uint32_t i = 0; i < LED_COUNT; ++i) {
        uint32_t elapsed = now - led_updated_at[i];
        led_updated_at[i] = now;
        if (i >= enabled_count) {
            led_state[i] = 0;
            phase[i] = 0;
        } else {
            /* 5000 units per half cycle; fractional ms are carried forward. */
            uint64_t total = phase[i] +
                (uint64_t)elapsed * frequency_tenths[frequency_index[i]];
            if ((total / 5000U) & 1U) led_state[i] ^= 1U;
            phase[i] = (uint32_t)(total % 5000U);
        }
    }
}
/* LOGIC END */

static void clock_init(void)
{
    SysTick->CTRL = 0;
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}
    RCC->CFGR &= ~RCC_CFGR_SW;
    while (RCC->CFGR & RCC_CFGR_SWS) {}
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) {}

    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;  /* Scale 1, 168 MHz without over-drive. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) |
        FLASH_ACR_LATENCY_5WS | FLASH_ACR_ICEN |
        FLASH_ACR_DCEN | FLASH_ACR_PRFTEN;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_5WS) {}

    /* HSI / 16 * 336 / 2 = 168 MHz; PLLQ = 7. */
    RCC->PLLCFGR = 16U | (336U << 6) | (7U << 24);
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE |
        RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) |
        RCC_CFGR_PPRE1_DIV4 | RCC_CFGR_PPRE2_DIV2;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) {}
    while (!(PWR->CSR & PWR_CSR_VOSRDY)) {}
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}
    SystemCoreClock = 168000000U;
}

static void gpio_output(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = 1UL << (pin + 16U);
    port->OTYPER &= ~(1UL << pin);
    port->PUPDR &= ~(3UL << (pin * 2U));
    port->OSPEEDR &= ~(3UL << (pin * 2U));
    port->MODER = (port->MODER & ~(3UL << (pin * 2U))) |
        (1UL << (pin * 2U));
}

static void gpio_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN |
        RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIOFEN;
    (void)RCC->AHB1ENR;
    gpio_output(GPIOB, 0);
    gpio_output(GPIOB, 7);
    gpio_output(GPIOB, 14);
    gpio_output(GPIOF, 12);
    gpio_output(GPIOF, 14);
    gpio_output(GPIOF, 15);

    /* Keep the explicit address access used in the previous lab for PB0. */
    *(volatile uint32_t *)0x40020400UL =
        (*(volatile uint32_t *)0x40020400UL & ~3UL) | 1UL;

    GPIOC->MODER &= ~(3UL << 26);
    GPIOC->PUPDR = (GPIOC->PUPDR & ~(3UL << 26)) | (2UL << 26);
    GPIOF->MODER &= ~(3UL << 26);
    GPIOF->PUPDR = (GPIOF->PUPDR & ~(3UL << 26)) | (1UL << 26);
}

static void exti_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;
    SYSCFG->EXTICR[3] = (SYSCFG->EXTICR[3] & ~(15UL << 4)) | (2UL << 4);
    EXTI->IMR &= ~LINE13;
    EXTI->RTSR |= LINE13;
    EXTI->FTSR &= ~LINE13;
    EXTI->PR = LINE13;  /* Write 1 to clear ONLY line 13. */
    NVIC_ClearPendingIRQ(EXTI15_10_IRQn);
    NVIC_SetPriority(EXTI15_10_IRQn, 5);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
    EXTI->IMR |= LINE13;
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & LINE13) {
        EXTI->IMR &= ~LINE13;  /* Mask until a stable release. */
        EXTI->PR = LINE13;
        user_irq_active = 1;
    }
}

void SysTick_Handler(void)
{
    ++system_ms;
}

static void user_button_task(uint32_t now)
{
    uint8_t pressed = (GPIOC->IDR & LINE13) ? 1U : 0U;
    int event = button_update(&user_button, pressed, now);
    if (event == 1 && user_irq_active) enable_next_led(now);
    if (user_irq_active && !user_button.stable && !user_button.candidate &&
        (uint32_t)(now - user_button.changed_at) >= DEBOUNCE_MS) {
        EXTI->PR = LINE13;
        user_irq_active = 0;
        EXTI->IMR |= LINE13;
    }
}

static void write_leds(void)
{
    static const uint8_t pins[LED_COUNT] = {0, 7, 14, 12, 14, 15};
    for (uint32_t i = 0; i < LED_COUNT; ++i) {
        GPIO_TypeDef *port = (i < 3U) ? GPIOB : GPIOF;
        port->BSRR = 1UL << (pins[i] + (led_state[i] ? 0U : 16U));
    }
}

int main(void)
{
    __disable_irq();
    clock_init();
    gpio_init();
    exti_init();
    system_ms = 0;
    SysTick->LOAD = 168000U - 1U;
    SysTick->VAL = 0;
    NVIC_SetPriority(SysTick_IRQn, 6);
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
        SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
    __enable_irq();

    uint32_t previous_ms = 0;
    for (;;) {
        uint32_t now = system_ms;
        if (now == previous_ms) continue;
        previous_ms = now;
        user_button_task(now);
        external_button_task((GPIOF->IDR & LINE13) ? 0U : 1U, now);
        update_led_states(now);
        write_leds();
    }
}

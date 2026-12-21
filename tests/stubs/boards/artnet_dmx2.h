#define BOARD_DMX_PORT_COUNT 2
#define BOARD_RESET_PORT 0
#define BOARD_RESET_PIN 0
#define RCC_GPIOE 0
#define GPIO_MODE_INPUT 0
#define GPIO_CNF_INPUT_PULL_UPDOWN 0
#define RCC_GPIOA 1
#define RCC_GPIOD 2
#define BOARD_DMX1_SWITCH_PORT 1
#define BOARD_DMX1_SWITCH 11
#define BOARD_DMX2_SWITCH_PORT 2
#define BOARD_DMX2_SWITCH 3
void rcc_periph_clock_enable(int peripheral);
void gpio_set(int port, int pin);
void gpio_set_mode(int port, int mode, int config, int pin);
int gpio_get(int port, int pin);

#define BOARD_STA_CLOCK RCC_GPIOA
#define BOARD_STA_PORT 1
#define BOARD_STA_PIN 12
#define BOARD_STA_ACTIVE_HIGH 1
#define GPIO_MODE_OUTPUT_2_MHZ 1
#define GPIO_CNF_OUTPUT_PUSHPULL 1
void gpio_clear(int port, int pin);

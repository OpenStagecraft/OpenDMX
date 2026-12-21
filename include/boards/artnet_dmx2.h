#ifndef OPEN_DMX_ARTNET_DMX2_H
#define OPEN_DMX_ARTNET_DMX2_H

#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/usart.h>

#ifndef ODN_BOARD_ID
#error "Select a board ID through the model profile"
#endif
#define BOARD_NAME "ArtNet-DMX2"
#define BOARD_ID ODN_BOARD_ID
#define BOARD_CLOCK RCC_CLOCK_HSE25_72MHZ
#define BOARD_ETH_PHY_ADDRESS 0u
#define BOARD_ETH_AFIO AFIO_MAPR_MII_RMII_SEL
#define BOARD_ETH_MCO_PORT GPIOA
#define BOARD_ETH_MCO_PIN GPIO8
#define BOARD_ETH_MDIO_PORT GPIOA
#define BOARD_ETH_MDIO_PIN GPIO2
#define BOARD_ETH_MDC_PORT GPIOC
#define BOARD_ETH_MDC_PIN GPIO1
#define BOARD_ETH_TX_PORT GPIOB
#define BOARD_ETH_TX_PINS (GPIO11 | GPIO12 | GPIO13)

/* Default RMII routing. REF_CLK is PA1. CRS_DV/RXD0/RXD1 are PA7/PC4/PC5. */
#define BOARD_DMX_PORT_COUNT 2
#define BOARD_DMX1_UART USART1
#define BOARD_DMX1_DATA_PORT GPIOA
#define BOARD_DMX1_TX GPIO9
#define BOARD_DMX1_RX GPIO10
#define BOARD_DMX1_ENABLE_PORT GPIOC
#define BOARD_DMX1_ENABLE GPIO9
#define BOARD_DMX1_SWITCH_PORT GPIOA
#define BOARD_DMX1_SWITCH GPIO11
#define BOARD_DMX2_UART USART2
#define BOARD_DMX2_DATA_PORT GPIOD
#define BOARD_DMX2_TX GPIO5
#define BOARD_DMX2_RX GPIO6
#define BOARD_DMX2_ENABLE_PORT GPIOD
#define BOARD_DMX2_ENABLE GPIO4
#define BOARD_DMX2_SWITCH_PORT GPIOD
#define BOARD_DMX2_SWITCH GPIO3
#define BOARD_DMX_AFIO AFIO_MAPR_USART2_REMAP

/* Both transceivers tie /RE to DE. Low selects receive. The active-low
 * panel switches on PA11 and PD3 are configurable and default to no action. */
#define BOARD_STA_CLOCK RCC_GPIOA
#define BOARD_STA_ACTIVE_HIGH 1
#define BOARD_STA_PORT GPIOA
#define BOARD_STA_PIN GPIO12
#define BOARD_RESET_PORT GPIOE
#define BOARD_RESET_PIN GPIO2

static inline void board_dmx_receive_mode(void)
{
    rcc_periph_clock_enable(RCC_GPIOC);
    rcc_periph_clock_enable(RCC_GPIOD);
    gpio_clear(BOARD_DMX1_ENABLE_PORT, BOARD_DMX1_ENABLE);
    gpio_clear(BOARD_DMX2_ENABLE_PORT, BOARD_DMX2_ENABLE);
    gpio_set_mode(BOARD_DMX1_ENABLE_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL,
                  BOARD_DMX1_ENABLE);
    gpio_set_mode(BOARD_DMX2_ENABLE_PORT, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL,
                  BOARD_DMX2_ENABLE);
}

#endif

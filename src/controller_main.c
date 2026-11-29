#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/uart.h"
#include "controller_link.h"
#include <stdio.h>

#define CONTROLLER_UART uart1

enum sensor_gpio {
    S_ONE = 44,
    S_TWO = 45,
    S_THREE = 46,
    S_FOUR = 47,
};

int read_adc(enum sensor_gpio pin) {
    const uint32_t sample_count = 16;
    const uint32_t threshold = 2048;
    static bool adc_initialized;

    if (!adc_initialized) {
        adc_init();
        adc_initialized = true;
    }

    adc_gpio_init(pin);
    adc_select_input(pin - ADC_BASE_PIN);

    uint32_t sum = 0;
    for (uint32_t i = 0; i < sample_count; i++) {
        sum += adc_read();
    }

    return sum / sample_count > threshold;
}

static void init_controller_uart_tx(void) {
    uart_init(CONTROLLER_UART, CONTROLLER_BAUD);
    gpio_set_function(CONTROLLER_TX_PIN, GPIO_FUNC_UART);
    uart_set_format(CONTROLLER_UART, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(CONTROLLER_UART, false, false);
    uart_set_fifo_enabled(CONTROLLER_UART, true);
}

static void send_sensor_states(void) {
    uint8_t packet = read_adc(S_ONE);
    packet |= read_adc(S_TWO) << 1;
    packet |= read_adc(S_THREE) << 2;
    packet |= read_adc(S_FOUR) << 3;

    uart_write_blocking(CONTROLLER_UART, &packet, 1);
}

int main(void) {
    stdio_init_all();

    init_controller_uart_tx();

    while (1) {
        send_sensor_states();
        sleep_ms(10);
    }
}

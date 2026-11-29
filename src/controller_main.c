#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "controller_link.h"
#include <stdio.h>

#define CONTROLLER_UART uart1

static void init_controller_uart_tx(void) {
    uart_init(CONTROLLER_UART, CONTROLLER_BAUD);
    gpio_set_function(CONTROLLER_TX_PIN, GPIO_FUNC_UART);
    uart_set_format(CONTROLLER_UART, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(CONTROLLER_UART, false, false);
    uart_set_fifo_enabled(CONTROLLER_UART, true);
}

static void send_sensor_states(uint8_t packet) {
    packet &= SENSOR_MASK;
    uart_write_blocking(CONTROLLER_UART, &packet, 1);
}

int main(void) {
    stdio_init_all();

    init_controller_uart_tx();

    while (1) {
        send_sensor_states(0x00);
        sleep_ms(1000);

        send_sensor_states(0x01);
        sleep_ms(1000);

        send_sensor_states(0x01);
        sleep_ms(1000);

        send_sensor_states(0x00);
        sleep_ms(1000);

        send_sensor_states(0x05);
        sleep_ms(1000);

        send_sensor_states(0x04);
        sleep_ms(1000);

        send_sensor_states(0x00);
        sleep_ms(1000);

        send_sensor_states(0x0F);
        sleep_ms(1000);
    }
}
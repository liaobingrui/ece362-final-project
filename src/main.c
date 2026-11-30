#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "lcd.h"
#include <stdio.h>
#include <string.h>
#include <math.h>  
#include "audio.h" 
#include <stdint.h>
#include "song_chart.h"
#include <stdbool.h>
#include "hardware/uart.h"
#include "controller_link.h"

/****************************************** */
#define PIN_SDI    11
#define PIN_CS     9
#define PIN_SCK    10
#define PIN_DC     7
#define PIN_nRESET 8

#define NOTE_START_Y 60
#define NOTE_SPEED 100
#define HIT_LINE_Y 270
#define NOTE_HEIGHT 18
#define NOTE_WIDTH 40
#define HIT_WINDOW_PX 20
#define PLAYFIELD_BOTTOM_Y 300

#define HIT_WINDOW_MS ((HIT_WINDOW_PX * 1000) / NOTE_SPEED)

#define CONTROLLER_UART uart1
#define UART_LINK_TEST 0

#define TEST_AUTOPLAY 0

static void handle_lane_press_at(int lane, uint32_t song_time);

static int score = 0;
static int hit_count = 0;
static int miss_count = 0;

static const uint16_t lane_colors[4] = {
    RED, GREEN, YELLOW, BLUE
};

typedef enum {
    NOTE_PENDING,
    NOTE_HIT,
    NOTE_MISSED
} NoteState;

static NoteState note_state[SONG_NOTE_COUNT] = {NOTE_PENDING};

static void poll_keyboard_input(uint32_t song_time) {
    int ch = getchar_timeout_us(0);

    switch (ch) {
        case 'd':
            handle_lane_press_at(0, song_time);
            break;

        case 'f':
            handle_lane_press_at(1, song_time);
            break;

        case 'j':
            handle_lane_press_at(2, song_time);
            break;

        case 'k':
            handle_lane_press_at(3, song_time);
            break;

        default:
            break;
    }
}

static void poll_controller_input(uint32_t song_time) {
    static uint8_t previous_packet = 0;

    while (uart_is_readable(CONTROLLER_UART)) {
        uint8_t packet = (uint8_t)uart_getc(CONTROLLER_UART);

        if (packet > SENSOR_MASK) {
            continue;
        }

        uint8_t new_presses = packet & ~previous_packet;

        for (int i = 0; i < NUM_SENSORS; i++) {
            if (new_presses & (1u << i)) {
                handle_lane_press_at(i, song_time);
            }
        }

        previous_packet = packet;
    }
}

static int get_note_y(size_t i, uint32_t song_time) {
    int32_t delta_ms = (int32_t)song_time - (int32_t)song_chart[i].hit_time_ms;

    return HIT_LINE_Y - NOTE_HEIGHT / 2 + (delta_ms * NOTE_SPEED) / 1000;
}

static void handle_lane_press_at(int lane, uint32_t song_time) {
    if (lane < 0 || lane >= 4) return;

    for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
        if (song_chart[i].lane != lane) {
            continue;
        }

        if (note_state[i] != NOTE_PENDING) {
            continue;
        }

        int32_t distance = (int32_t)song_time - (int32_t)song_chart[i].hit_time_ms;

        if (distance < 0) {
            distance = -distance;
        }

        if (distance <= HIT_WINDOW_MS) {
            note_state[i] = NOTE_HIT;
            score += 100;
            return;
        }
    }
}

void handle_lane_press(int lane) {
    handle_lane_press_at(lane, get_song_time_ms());
}

static void update_missed_notes(uint32_t song_time) {
    for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
        if (note_state[i] != NOTE_PENDING) {
            continue;
        }

        int32_t delta_ms = (int32_t)song_time - (int32_t)song_chart[i].hit_time_ms;

        if (delta_ms > HIT_WINDOW_MS) {
            note_state[i] = NOTE_MISSED;
            miss_count++;
        }
    }
}

void init_spi_lcd() {
    gpio_set_function(PIN_CS, GPIO_FUNC_SIO);
    gpio_set_function(PIN_DC, GPIO_FUNC_SIO);
    gpio_set_function(PIN_nRESET, GPIO_FUNC_SIO);

    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_set_dir(PIN_DC, GPIO_OUT);
    gpio_set_dir(PIN_nRESET, GPIO_OUT);

    gpio_put(PIN_CS, 1); // CS high
    gpio_put(PIN_DC, 0); // DC low
    gpio_put(PIN_nRESET, 1); // nRESET high

    // initialize SPI1 with 48 MHz clock
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SDI, GPIO_FUNC_SPI);
    spi_init(spi1, 100 * 1000 * 1000);
    spi_set_format(spi1, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
}

static void init_controller_uart_rx(void) {
    uart_init(CONTROLLER_UART, CONTROLLER_BAUD);
    gpio_set_function(CONTROLLER_RX_PIN, GPIO_FUNC_UART);
    gpio_pull_up(CONTROLLER_RX_PIN);
    uart_set_format(CONTROLLER_UART, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(CONTROLLER_UART, false, false);
    uart_set_fifo_enabled(CONTROLLER_UART, true);
}

static void test_controller_uart(void) {
    while (1) {
        while (uart_is_readable(CONTROLLER_UART)) {
            uint8_t packet = (uint8_t)uart_getc(CONTROLLER_UART);

            if (packet > SENSOR_MASK) {
                continue;
            }

            printf("RX: 0x%02X | ", (unsigned)packet);

            for (int i = 0; i < NUM_SENSORS; i++) {
                if (packet & (1u << i)) {
                    printf("S%d: 1  ", i);
                } else {
                    printf("S%d: 0  ", i);
                }
            }

            printf("\n");
        }

        sleep_ms(1);
    }
}

Picture* load_image(const char* image_data);
void free_image(Picture* pic);

int main() {
    stdio_init_all();

    init_controller_uart_rx();

#if UART_LINK_TEST
    test_controller_uart();
#endif

    init_spi_lcd();

    LCD_Setup();
    LCD_Clear(0x0000); // Clear the screen to black

    int displayed_score = -1;

    for (int x = 60; x <= 180; x += 60) 
    {
        LCD_DrawFillRectangle(x, 50, x, PLAYFIELD_BOTTOM_Y, GRAY);
    }

    LCD_DrawFillRectangle(0, HIT_LINE_Y, 239, HIT_LINE_Y, WHITE);

    int previous_y[SONG_NOTE_COUNT];

    for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
        previous_y[i] = -1;
    }

    init_pwm_song();

    while (1) 
    {
        // Step 1: Erase previously drawn notes.
        for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
            if (previous_y[i] == -1) {
                continue;
            }

            int x = song_chart[i].lane * 60 + 10;

            LCD_DrawFillRectangle(x, previous_y[i], x + NOTE_WIDTH, previous_y[i] + NOTE_HEIGHT, BLACK);

            previous_y[i] = -1;
        }

        // Step 2: Read current audio playback time.
        uint32_t song_time = get_song_time_ms();

        // Step 3: Test scoring without ADC.
    #if TEST_AUTOPLAY
        for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
            if (note_state[i] != NOTE_PENDING) {
                continue;
            }

            int32_t delta_ms = (int32_t)song_time - (int32_t)song_chart[i].hit_time_ms;

            if (delta_ms >= 0 && delta_ms <= HIT_WINDOW_MS) {
                handle_lane_press_at(song_chart[i].lane, song_time);
            }
        }

    #else
        poll_controller_input(song_time);
        poll_keyboard_input(song_time);

    #endif  

        update_missed_notes(song_time);

        // Step 4: Draw all visible notes.
        for (size_t i = 0; i < SONG_NOTE_COUNT; i++) {
            if (note_state[i] != NOTE_PENDING) {
                continue;
            }

            int32_t delta_ms = (int32_t)song_time - (int32_t)song_chart[i].hit_time_ms;

            int y = get_note_y(i, song_time);

            if (y < NOTE_START_Y || y + NOTE_HEIGHT > PLAYFIELD_BOTTOM_Y) {
                continue;
            }

            int lane = song_chart[i].lane;
            int x = lane * 60 + 10;

            LCD_DrawFillRectangle(x, y, x + NOTE_WIDTH, y + NOTE_HEIGHT, lane_colors[lane]);

            previous_y[i] = y;
        }

        // Step 5: Restore the hit line.
        LCD_DrawFillRectangle(0, HIT_LINE_Y, 239, HIT_LINE_Y, WHITE);

        // Step 6: Update the displayed score.
        if (score != displayed_score) {
            char score_text[32];

            snprintf(score_text, sizeof(score_text), "SCORE: %d", score);

            LCD_DrawFillRectangle(0, 0, 239, 35, BLACK);

            LCD_DrawString(10, 10, WHITE, BLACK, score_text, 16, 0);

            displayed_score = score;
        }

        if (is_song_finished()) {
            LCD_Clear(0x0000);
            char score_text[32];
            char miss_text[32];
            snprintf(score_text, sizeof(score_text), "SCORE: %d", score);
            snprintf(miss_text, sizeof(miss_text), "MISS: %d", miss_count);
            LCD_DrawString(10, 10, WHITE, BLACK, score_text, 16, 0);
            LCD_DrawString(10, 30, WHITE, BLACK, miss_text, 16, 0);

            break;
        }

        sleep_ms(10);
    }

    for(;;);
}
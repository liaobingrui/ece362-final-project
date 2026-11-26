#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "lcd.h"
#include <stdio.h>
#include <string.h>
#include <math.h>  
#include "audio.h" 
#include <stdint.h>

/****************************************** */
#define PIN_SDI    11
#define PIN_CS     9
#define PIN_SCK    10
#define PIN_DC     7
#define PIN_nRESET 8

typedef struct {
    int lane;
    int y;
    uint16_t color;
} Note;

#define NOTE_START_Y 80
#define NOTE_SPEED 100
#define NOTE_CYCLE_MS 2000
#define HIT_LINE_Y 270
#define NOTE_HEIGHT 18
#define NOTE_WIDTH 40
#define HIT_WINDOW_PX 20

#define TEST_AUTOPLAY 1

static int score = 0;

const uint32_t note_offsets[4] = {
    0, 500, 1000, 1500
};

static uint32_t scored_cycle[4] = {
    UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX
};

void handle_lane_press(int lane) {
    if (lane < 0 || lane >= 4) return;

    uint32_t song_time = get_song_time_ms();

    uint32_t elapsed = (song_time + note_offsets[lane]) % NOTE_CYCLE_MS;

    uint32_t cycle = (song_time + note_offsets[lane]) / NOTE_CYCLE_MS;

    int y = NOTE_START_Y + (elapsed * NOTE_SPEED) / 1000;
    int center_y = y + NOTE_HEIGHT / 2;

    int distance = center_y - HIT_LINE_Y;
    if (distance < 0) distance = -distance;

    if (distance <= HIT_WINDOW_PX && scored_cycle[lane] != cycle) {
        scored_cycle[lane] = cycle;
        score += 100;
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

Picture* load_image(const char* image_data);
void free_image(Picture* pic);

int main() {
    stdio_init_all();

    init_spi_lcd();

    LCD_Setup();
    LCD_Clear(0x0000); // Clear the screen to black

    int displayed_score = -1;

    for (int x = 60; x <= 180; x += 60) 
    {
        LCD_DrawLine(x, 50, x, 290, GRAY);
    }

    LCD_DrawLine(0, 270, 239, 270, WHITE);

    Note notes[4] = {
        {0, 0, RED},
        {1, 0, GREEN},
        {2, 0, YELLOW},
        {3, 0, BLUE}
    };

    init_pwm_song();

    while (1) 
    {
        // Step 1: Erase each note at its old position.
        for (int i = 0; i < 4; i++) 
        {
            int x = notes[i].lane * 60 + 10;

            LCD_DrawFillRectangle(x, notes[i].y, x + NOTE_WIDTH, notes[i].y + NOTE_HEIGHT, BLACK);
        }

        // Step 2: Move each note downward.
        uint32_t song_time = get_song_time_ms();

        for (int i = 0; i < 4; i++) {
            uint32_t elapsed = (song_time + note_offsets[i]) % NOTE_CYCLE_MS;

            notes[i].y = NOTE_START_Y + (elapsed * NOTE_SPEED) / 1000;
        }

        #if TEST_AUTOPLAY
        for (int i = 0; i < 4; i++) {
            int center_y = notes[i].y + NOTE_HEIGHT / 2;

            if (center_y >= HIT_LINE_Y - 10 && center_y <= HIT_LINE_Y + 10) {
                handle_lane_press(i);
            }
        }
        #endif

        // Step 3: Draw each note at its new position.
        for (int i = 0; i < 4; i++) 
        {
            uint32_t cycle = (song_time + note_offsets[i]) / NOTE_CYCLE_MS;

            if (scored_cycle[i] == cycle) {
                continue;
            }

            int x = notes[i].lane * 60 + 10;

            LCD_DrawFillRectangle(x, notes[i].y, x + NOTE_WIDTH, notes[i].y + NOTE_HEIGHT, notes[i].color);
        }

        // Step 4: Restore the hit line.
        LCD_DrawLine(0, HIT_LINE_Y, 239, HIT_LINE_Y, WHITE);

        if (score != displayed_score) {
            char score_text[32];

            snprintf(score_text, sizeof(score_text), "SCORE: %d", score);

            LCD_DrawFillRectangle(0, 0, 239, 35, BLACK);

            LCD_DrawString(10, 10, WHITE, BLACK, score_text, 16, 0);

            displayed_score = score;
        }

        sleep_ms(10);
    }

    for(;;);
}
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/adc.h"

#define SENSOR_PIN      47
#define ADC_CHANNEL     7
#define ADC_MAX         4095.0f
#define VCC             3.3f
#define R_FIXED         10000.0f

#define CHANGE_THRESHOLD 10
#define SAMPLE_DELAY_MS  10
#define NUM_SAMPLES      16

void init_adc(void)
{
    adc_init();
    adc_gpio_init(SENSOR_PIN);
    adc_select_input(ADC_CHANNEL);
}

uint16_t read_sensor(void)
{
    uint32_t sum = 0;

    // Average samples to reduce ADC noise
    for (int i = 0; i < NUM_SAMPLES; i++)
    {
        sum += adc_read();
    }

    return sum / NUM_SAMPLES;
}

int main(void)
{
    stdio_init_all();
    init_adc();

    sleep_ms(2000);

    printf("Pressure sensor initialized.\n");

    int last_value = -1;

    while (1)
    {
        uint16_t raw = read_sensor();

        // Only print when the reading changes significantly
        if (last_value == -1 ||
            abs((int)raw - last_value) >= CHANGE_THRESHOLD)
        {
            float voltage = VCC * raw / ADC_MAX;

            if (raw == 0)
            {
                printf("ADC: %4u | Voltage: %.3f V | "
                       "Resistance: out of range\n",
                       raw, voltage);
            }
            else
            {
                float resistance =
                    R_FIXED * (VCC / voltage - 1.0f);

                printf("ADC: %4u | Voltage: %.3f V | "
                       "Resistance: %.2f kOhm\n",
                       raw, voltage, resistance / 1000.0f);
            }

            last_value = raw;
        }

        sleep_ms(SAMPLE_DELAY_MS);
    }
}

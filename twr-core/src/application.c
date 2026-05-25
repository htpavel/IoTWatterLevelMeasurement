#include <application.h>

// Správný ADC kanál pro svorkovnici A (GPIO P4) na Sensor Modulu
#define SENSOR_ADC_CHANNEL TWR_ADC_CHANNEL_A4
#define SENSOR_MAX_DEPTH_METERS 3.0f 

// ID naší jediné úlohy
twr_scheduler_task_id_t task_id;
twr_led_t led;

// Stavy našeho automatu
typedef enum {
    STATE_PREPARE = 0,
    STATE_MEASURE = 1
} state_t;

state_t current_state = STATE_PREPARE;

void level_measure_task(void *param)
{
    (void) param;

    if (current_state == STATE_PREPARE)
    {
        // --- 1. FÁZE: Zapnutí senzoru ---
        twr_module_sensor_init();
        twr_module_sensor_set_mode(TWR_MODULE_SENSOR_CHANNEL_A, TWR_MODULE_SENSOR_MODE_INPUT);
        
        current_state = STATE_MEASURE;
        
        // Probuzení za 500 ms pro stabilizaci sondy
        twr_scheduler_plan_current_relative(500);
    }
    else if (current_state == STATE_MEASURE)
    {
        // --- 2. FÁZE: Samotné měření ---
        uint16_t adc_value;
        twr_adc_init();

        // 1. REÁLNÉ MĚŘENÍ HLADINY VODY
        if (twr_adc_get_value(SENSOR_ADC_CHANNEL, &adc_value))
        {
            float voltage = ((float)adc_value / 4095.0f) * 3.0f;
            float water_level = (voltage / 3.0f) * SENSOR_MAX_DEPTH_METERS;
            if (water_level < 0.0f) water_level = 0.0f;

            twr_led_pulse(&led, 100);
            twr_radio_pub_float("water-level/meters", &water_level);
        }

        // 2. REÁLNÉ MĚŘENÍ BATERIE (Přes doporučený kanál TWR_ADC_CHANNEL_A6)
        uint16_t vref_raw;
        
        // Inicializace a ustálení převodníku
        twr_adc_get_value(TWR_ADC_CHANNEL_A6, &vref_raw); // První měření na probuzení
        
        if (twr_adc_get_value(TWR_ADC_CHANNEL_A6, &vref_raw) && vref_raw > 0)
        {
            // Přepočet napájecího napětí (VCC) ze vnitřní reference procesoru
            float battery_voltage = (1.20f * 4095.0f) / (float)vref_raw;

            // Logická pojistka pro rozsah 2x AAA baterií (cca 2.0V až 3.2V)
            if (battery_voltage > 1.5f && battery_voltage < 3.5f)
            {
                twr_radio_pub_float("battery/voltage", &battery_voltage);
            }
        }

        // Vypneme napájení senzoru na Sensor Modulu
        twr_module_sensor_set_mode(TWR_MODULE_SENSOR_CHANNEL_A, TWR_MODULE_SENSOR_MODE_INPUT); 
        
        current_state = STATE_PREPARE;

        // Opakování celé smyčky za 5 sekund
        twr_scheduler_plan_current_relative(5000);
    }
}

void application_init(void)
{
    // Inicializace LED
    twr_led_init(&led, TWR_GPIO_LED, false, false);
    
    // Inicializace rádia v úsporném režimu
    twr_radio_init(TWR_RADIO_MODE_NODE_SLEEPING);

    // Registrace jedné úlohy (bezpečně a bez zásahu do configu)
    task_id = twr_scheduler_register(level_measure_task, NULL, 0);
    twr_scheduler_plan_now(task_id);
}
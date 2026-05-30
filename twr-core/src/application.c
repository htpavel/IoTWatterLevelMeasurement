#include <application.h>

// Správný ADC kanál pro svorkovnici A (GPIO P4) na Sensor Modulu
#define SENSOR_ADC_CHANNEL TWR_ADC_CHANNEL_A4

// Tvoje sonda měří maximálně 5 metrů
#define SENSOR_MAX_DEPTH_METERS 3.0f 

twr_scheduler_task_id_t task_id;
twr_led_t led;

// Handler, který zpracuje přesné napětí z Battery Modulu (spustí se 2x denně)
void battery_event_handler(twr_module_battery_event_t event, void *event_param)
{
    (void) event_param;

    if (event == TWR_MODULE_BATTERY_EVENT_UPDATE)
    {
        float voltage;
        if (twr_module_battery_get_voltage(&voltage))
        {
            twr_radio_pub_float("battery/voltage", &voltage);
        }
    }
}

// Hlavní úloha pro měření hladiny vody
void level_measure_task(void *param)
{
    (void) param;

    uint16_t adc_value;

    // !!! KLÍČOVÁ ZMĚNA: Před každým měřením pin explicitně inicializujeme !!!
    twr_adc_init();

    // Přímé měření analogové hodnoty (0 až 4095) na svorce A
    if (twr_adc_get_value(SENSOR_ADC_CHANNEL, &adc_value))
    {
        // Převod digitální hodnoty na napětí. Strop procesoru je 3.0 V.
        float voltage = ((float)adc_value / 4095.0f) * 3.0f;
        
        // Přepočet napětí na metry (při 1.5 V z baterie to bude přesně 2.5 m)
        float water_level = (voltage / 3.0f) * SENSOR_MAX_DEPTH_METERS;
        if (water_level < 0.0f) water_level = 0.0f;

        // Bliknutí LED pro vizuální kontrolu, že krabička žije a měří
        twr_led_pulse(&led, 100);
        
        // Publikuje na MQTT: node/core-incubator/water-level/meters
        twr_radio_pub_float("water-level/meters", &water_level);
    }

    // TESTOVACÍ INTERVAL: Měří každých 5 minut
    twr_scheduler_plan_current_relative(5 * 60 * 1000);
}

void application_init(void)
{
    // Inicializace indikační LED na desce
    twr_led_init(&led, TWR_GPIO_LED, false, false);
    
    // Inicializace rádia v úsporném režimu (Node Sleeping)
    twr_radio_init(TWR_RADIO_MODE_NODE_SLEEPING);

    // Inicializace Battery Modulu a registrace jeho handleru
    twr_module_battery_init();
    twr_module_battery_set_event_handler(battery_event_handler, NULL);
    twr_module_battery_set_update_interval(12 * 60 * 60 * 1000);

    // Registrace úlohy měření hladiny do plánovače
    task_id = twr_scheduler_register(level_measure_task, NULL, 0);
    twr_scheduler_plan_now(task_id);
}
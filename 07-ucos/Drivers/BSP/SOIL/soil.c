/**
 ****************************************************************************************************
 * @file        soil.c
 * @author      Gemini Engineering
 * @brief       Driver for an analog soil moisture sensor.
 * @note        Includes a simulation mode for demonstration without hardware.
 ****************************************************************************************************
 */

#include "soil.h"
#include "./BSP/ADC/adc.h"

// --- FIX: Include the main RTOS header to get OS variables ---
#include "os.h"


// --- SIMULATION MODE ---
#define SIMULATION_MODE 1

// Simulation variable
static uint8_t sim_moisture = 100;
static uint32_t last_dry_time = 0;

void Soil_Sensor_Init(void) {
#if SIMULATION_MODE
    last_dry_time = OSTime; // Initialize simulation timer
#endif
}

uint8_t Soil_Sensor_Read(void) {
#if SIMULATION_MODE
    if (OSTime > last_dry_time + (10 * OS_TICKS_PER_SEC)) {
        if (sim_moisture > 0) {
            sim_moisture--;
        }
        last_dry_time = OSTime;
    }
    return sim_moisture;
#else
    // Real hardware logic remains the same
    uint16_t adc_val = adc_get_result(3); 
    if (adc_val > 3000) adc_val = 3000;
    if (adc_val < 1000) adc_val = 1000;
    uint8_t moisture_percent = 100 - ((adc_val - 1000) * 100) / (3000 - 1000);
    return moisture_percent;
#endif
}

void Simulate_Watering(void) {
#if SIMULATION_MODE
    sim_moisture = 100;
#endif
}

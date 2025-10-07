/**
 ****************************************************************************************************
 * @file        soil.c
 * @author      Gemini Engineering
 * @brief       Driver for an analog soil moisture sensor.
 * @note        Includes a simulation mode for demonstration without hardware.
 ****************************************************************************************************
 */

#include "soil.h"
#include "./BSP/ADC/adc.h" // Assumes a generic ADC driver exists

// --- SIMULATION MODE ---
// Set to 1 to use simulated data. Set to 0 to use a real hardware sensor on ADC channel 3.
#define SIMULATION_MODE 1

// Simulation variable
static uint8_t sim_moisture = 100;
static uint32_t last_dry_time = 0;

/**
 * @brief Initializes dependencies for the soil sensor.
 */
void Soil_Sensor_Init(void) {
    // The main adc_init() call in main.c handles ADC setup.
    // This function is here for completeness.
#if SIMULATION_MODE
    last_dry_time = 0; // Initialize simulation timer
#endif
}

/**
 * @brief Reads the simulated or real value for the soil moisture sensor.
 * @return Moisture level in percent (0-100%).
 */
uint8_t Soil_Sensor_Read(void) {
#if SIMULATION_MODE
    // In simulation mode, the soil slowly dries out over time.
    // It loses 1% moisture approximately every 10 seconds.
    // This uses the uC/OS-II time tick for timing.
    if (OSTime > last_dry_time + (10 * OS_TICKS_PER_SEC)) {
        if (sim_moisture > 0) {
            sim_moisture--;
        }
        last_dry_time = OSTime;
    }
    return sim_moisture;
#else
    // --- REAL HARDWARE LOGIC ---
    // This assumes the sensor is connected to ADC Channel 3.
    // Lower ADC value means higher moisture (more conductive).
    uint16_t adc_val = adc_get_result(3); 
    
    // Map the ADC range (0-4095) to a percentage (100-0).
    // This mapping needs to be calibrated with a real sensor.
    if (adc_val > 3000) adc_val = 3000; // Clamp max value for dry soil
    if (adc_val < 1000) adc_val = 1000; // Clamp min value for wet soil
    
    uint8_t moisture_percent = 100 - ((adc_val - 1000) * 100) / (3000 - 1000);
    return moisture_percent;
#endif
}

// Global function to be called by the application to simulate watering
void Simulate_Watering(void) {
#if SIMULATION_MODE
    sim_moisture = 100; // Reset moisture to 100%
#endif
}


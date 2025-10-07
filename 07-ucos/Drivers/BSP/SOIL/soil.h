/**
 ****************************************************************************************************
 * @file        soil.h
 * @author      Gemini Engineering
 * @brief       Header file for the Soil Moisture Sensor driver.
 ****************************************************************************************************
 */

#ifndef __SOIL_H
#define __SOIL_H

#include "./SYSTEM/sys/sys.h"

// Public function prototypes
void Soil_Sensor_Init(void);
uint8_t Soil_Sensor_Read(void); // Returns moisture percentage (0-100%)
void Simulate_Watering(void);   // <-- ADDED THIS MISSING PROTOTYPE

#endif

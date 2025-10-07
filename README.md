# 🌿 Greenhouse Monitoring System

**Version:** VFinal-4.1  
**Author:** Engineer Jafar Aliyu   
**Date:** 2025-06-21  
**Platform:** STM32 (RTOS-based)  
**Language:** C  
**Description:**  
This project implements a **real-time embedded greenhouse monitoring and automation system** that measures, displays, and controls key environmental factors such as temperature, humidity, soil moisture, and light intensity. The system uses sensors, actuators, and an LCD interface with real-time feedback and manual control capabilities.

---

## 🧠 Project Overview

The **Greenhouse Monitoring System** uses a microcontroller-based RTOS to maintain optimal growing conditions for plants. It reads sensor data, applies control logic for lighting, irrigation, and ventilation, and provides a user interface for manual control and configuration.

The system architecture is based on **μC/OS-II RTOS**, with tasks running concurrently for sensor updates, logic control, alarm management, user input, and LCD display.

---

## ⚙️ Features

- 🌡️ **Temperature & Humidity Monitoring** – via DHT11 sensor  
- ☀️ **Light Intensity Sensing** – via analog light sensor (LSENS)  
- 💧 **Soil Moisture Detection** – automatic irrigation control  
- 💨 **Fan Activation** – temperature-based ventilation  
- 💡 **Grow Light Control** – automatic light supplementation  
- 🔊 **Alarm System** – audio alert for over-temperature conditions  
- 🧭 **User Interface on LCD** – for live data and control  
- 🧱 **Multi-Mode System:**
  - **Main Menu**
  - **Monitor Mode**
  - **Status Mode**
  - **Settings Mode**
  - **Manual Mode**
- 🕹️ **Button Control:**
  - **WKUP:** Next / Toggle  
  - **KEY0:** Select / Increase  
  - **KEY1:** Back / Decrease  

---

## 🧩 System Architecture

### **Main Functional Tasks**

| Task Name | Priority | Description |
|------------|-----------|--------------|
| `SensorTask` | 4 | Reads all sensors (DHT11, light, soil) and updates data |
| `PlantCareLogicTask` | 3 | Makes control decisions for lights, fan, and water pump |
| `AlarmTask` | 2 | Handles alarm alerts and automatic cooldowns |
| `KeyTask` | 5 | Detects and handles user key inputs |
| `LcdTask` | 6 | Updates the LCD with mode-specific data and UI |

---

## 🧱 Hardware Components

| Component | Function |
|------------|-----------|
| STM32 Microcontroller | System core and RTOS management |
| DHT11 | Temperature and humidity sensor |
| Light Sensor (LSENS) | Measures ambient light |
| Soil Moisture Sensor | Detects soil water content |
| LCD Display (2.4"/2.8" TFT) | System interface and data display |
| Buzzer | Alarm alert |
| LEDs | Indicate grow light and pump activity |
| Keys (WKUP, KEY0, KEY1) | User input buttons |

---

## 🔁 Operation Flow

1. **System Initialization**
   - Initializes peripherals and RTOS kernel.
   - Creates all tasks and synchronization semaphores.

2. **SensorTask**
   - Reads temperature, humidity, light, and soil moisture.
   - Simulates heating if enabled for testing.
   - Signals new data availability via semaphore.

3. **PlantCareLogicTask**
   - Controls devices based on sensor thresholds.
   - Activates grow light, fan, or water pump as needed.
   - Triggers alarms for high temperature.

4. **AlarmTask**
   - Emits a 2-beep pattern on alarm trigger.
   - Automatically stops simulated heating.

5. **KeyTask**
   - Handles menu navigation, manual toggles, and settings adjustment.

6. **LcdTask**
   - Renders the display for all system modes dynamically.

---

## 🧭 System Modes

| Mode | Description |
|------|--------------|
| **Main Menu** | Navigate between system modes |
| **Monitor Mode** | Displays live sensor readings |
| **Status Mode** | Shows system uptime, last watering/alarm events |
| **Settings Mode** | Adjust temperature, light, and moisture thresholds |
| **Manual Mode** | Directly toggle LEDs, buzzer, or return to menu |

---

## 🔐 Control Logic Summary

| Condition | Action |
|------------|--------|
| `Light < Setpoint` | Turn **Grow Light ON** |
| `Temp > Temp_Setpoint` | Turn **Fan ON**, trigger **Alarm** |
| `Moisture < Setpoint` | Run **Water Pump** for 3 seconds |
| **Manual Mode Active** | User controls LEDs and Buzzer manually |

---

## 📡 UART Output Example

```
SensorTask: Temp=26C (Real=26C), Humi=48%, Light=45%, Soil=30%
LogicTask: Grow Light ON (Light=30, Setpoint=40)
LogicTask: Water Pump ON (Moisture=25, Setpoint=30)
AlarmTask: High Temperature Alarm Triggered!
KeyTask: Heat Simulation Toggled: ON
```

---

## 🧰 Development Details

**Framework:** μC/OS-II (RTOS)  
**Compiler:** ARM Keil / STM32CubeIDE  
**Programming Language:** C  
**Clock Configuration:** PLL ×9  
**UART Baudrate:** 115200  

---

## 📁 Project Directory Structure

```
📂 Greenhouse-Monitoring-System
├── SYSTEM/
│   ├── sys/
│   ├── usart/
│   ├── delay/
├── BSP/
│   ├── LED/
│   ├── KEY/
│   ├── LCD/
│   ├── BEEP/
│   ├── DHT11/
│   ├── LSENS/
│   ├── SOIL/
├── os.h, cpu.h
├── main.c
└── README.md
```

---

## 🧪 Simulation Mode

The project includes a **heat simulation mode** for testing:
- Activated in **Monitor Mode** using **WKUP key**
- Artificially increases temperature readings for alarm testing

---

## 🚀 How to Build & Run

1. Open project in **Keil µVision** or **STM32CubeIDE**  
2. Compile all source files (`main.c` and system drivers)  
3. Flash the firmware to the STM32 board  
4. Power up the hardware with all sensors connected  
5. Monitor readings on LCD and via UART console  

---

## 📊 Future Improvements

- Add **data logging** to SD card  
- Include **remote monitoring (IoT)** via Wi-Fi or Bluetooth  
- Implement **PID control** for fan speed and irrigation  
- Add **auto calibration** of sensors  

---

## 👨‍🔧 Author

**Engineer Jafar Aliyu **  
Embedded Systems Developer  
📅 Version: Final Build 4.1 (June 2025)

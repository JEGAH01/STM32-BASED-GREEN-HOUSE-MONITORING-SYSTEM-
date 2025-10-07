/**
 ****************************************************************************************************
 * @file        main.c
 * @author      engineer jasjee
 * @version     VFinal-4.1 - Final Build
 * @date        2025-06-21
 * @brief       Greenhouse monitoring system
 ****************************************************************************************************
 */

// Include system-level headers
#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"
#include "./BSP/LED/led.h"
#include "./BSP/KEY/key.h"
#include "./BSP/LCD/lcd.h"
#include "./BSP/BEEP/beep.h"
#include "./BSP/DHT11/dht11.h"
#include "./BSP/LSENS/lsens.h"
#include "./BSP/SOIL/soil.h"

// RTOS Headers
#include "os.h"
#include "cpu.h"
#include <stdio.h> // Include for printf
#include <string.h>

// Task Priorities
#define ALARM_TASK_PRIO         2 // High priority to handle alarms promptly
#define LOGIC_TASK_PRIO         3 // Main control logic
#define SENSOR_TASK_PRIO        4 // Reads all physical sensors
#define KEY_TASK_PRIO           5 // Handles user button presses
#define LCD_TASK_PRIO           6 // Updates the display

// Task Stack Sizes
#define TASK_STK_SIZE           512

// Task stack declarations
OS_STK AlarmTaskStk[TASK_STK_SIZE],
        PlantCareLogicTaskStk[TASK_STK_SIZE],
        SensorTaskStk[TASK_STK_SIZE],
        KeyTaskStk[TASK_STK_SIZE],
        LcdTaskStk[TASK_STK_SIZE];

// --- System State and UI Definitions ---
typedef enum {
    MODE_MAIN_MENU,
    MODE_MONITOR,   // Formerly MODE_DASHBOARD
    MODE_STATUS,
    MODE_SETTINGS,
    MODE_MANUAL,
    MODE_INVALID
} SystemMode;

typedef enum {
    MAIN_MENU_MONITOR,
    MAIN_MENU_STATUS,
    MAIN_MENU_SETTINGS,
    MAIN_MENU_MANUAL,
    MAIN_MENU_COUNT // Keep this last to count options
} MainMenuSelection;

typedef enum {
    SETTING_TEMP,
    SETTING_LIGHT,
    SETTING_MOISTURE,
    SETTING_EXIT
} SettingSelection;

typedef enum {
    MANUAL_TOGGLE_LED0,
    MANUAL_TOGGLE_LED1,
    MANUAL_TOGGLE_BEEP,
    MANUAL_EXIT,
    MANUAL_COUNT // Keep this last to count options
} ManualSelection;


// --- Global Variables ---
SystemMode g_current_mode = MODE_MAIN_MENU; // Start in main menu
uint8_t g_display_update = 1;

// Sensor data
uint8_t g_temp = 25, g_humi = 50, g_light = 50, g_moisture = 100;
uint8_t g_real_temp = 25; // Store the actual sensor reading

// Plant Care Profile (User-configurable setpoints)
uint8_t g_light_setpoint = 40;
uint8_t g_moisture_setpoint = 30;
uint8_t g_temp_high_setpoint = 30;

// Hardware State & Simulation Flags
uint8_t g_grow_light_on = 0;
uint8_t g_water_pump_on = 0;
uint8_t g_fan_on = 0;
uint8_t g_simulate_heat = 0; // Flag to enable temperature simulation

// UI state variables
MainMenuSelection g_main_menu_selection = MAIN_MENU_MONITOR;
SettingSelection g_setting_selection = SETTING_TEMP;
ManualSelection g_manual_selection = MANUAL_TOGGLE_LED0;

// Manual control state
uint8_t g_led0_state = 1; // 1 for OFF, 0 for ON
uint8_t g_led1_state = 1;
uint8_t g_beep_state = 0; // 0 for OFF, 1 for ON

// System Status variables (placeholders)
uint32_t g_system_uptime_seconds = 0;
uint32_t g_last_watering_time = 0; // In seconds since system start
uint32_t g_last_alarm_time = 0; // In seconds since system start


// --- RTOS Communication Objects ---
OS_EVENT* g_SensorDataSem;
OS_EVENT* g_AlarmSem; // Semaphore to trigger the alarm task

// Function Prototypes
void SensorTask(void *pdata);
void PlantCareLogicTask(void *pdata);
void AlarmTask(void *pdata);
void KeyTask(void* pdata);
void LcdTask(void *pdata);

/*********************************************************************************************************
** TASKS START HERE
*********************************************************************************************************/

/**
 ****************************************************************************************************
 * @brief          Sensor Task
 * @description    Reads sensors and manages temperature simulation.
 ****************************************************************************************************
 */
void SensorTask(void *pdata) {
    pdata = pdata;
    uint32_t last_sim_time = 0;

    while (1) {
        // Always read the real temperature to have a baseline
        dht11_read_data(&g_real_temp, &g_humi);
        g_light = lsens_get_val();
        g_moisture = Soil_Sensor_Read();

        // --- Temperature Simulation Logic ---
        if (g_simulate_heat) {
            // Artificially increase temperature every second
            if (OSTime > last_sim_time + OS_TICKS_PER_SEC) {
                if (g_temp < 50) g_temp++; // Increase temp, max out at 50
                last_sim_time = OSTime;
            }
        } else {
            // If simulation is off, gradually return to the real temperature
            if (g_temp > g_real_temp) {
                if (OSTime > last_sim_time + (OS_TICKS_PER_SEC / 2)) {
                    g_temp--;
                    last_sim_time = OSTime;
                }
            } else {
                g_temp = g_real_temp;
            }
        }

        g_system_uptime_seconds = OSTime / OS_TICKS_PER_SEC; // Update uptime
        OSSemPost(g_SensorDataSem); // Signal that new data is ready
        g_display_update = 1;

        // --- UART Output for Sensor Data ---
        printf("SensorTask: Temp=%dC (Real=%dC), Humi=%d%%, Light=%d%%, Soil=%d%%\r\n",
               g_temp, g_real_temp, g_humi, g_light, g_moisture);

        OSTimeDlyHMSM(0, 0, 0, 500); // Run this task twice per second
    }
}

/**
 ****************************************************************************************************
 * @brief          Plant Care Logic Task
 * @description    Makes decisions about lights, fan, and water pump.
 ****************************************************************************************************
 */
void PlantCareLogicTask(void *pdata) {
    pdata = pdata;
    uint8_t err;

    while (1) {
        OSSemPend(g_SensorDataSem, 0, &err);

        // --- Light Control Logic ---
        uint8_t prev_grow_light_on = g_grow_light_on; // Store previous state for change detection
        g_grow_light_on = (g_light < g_light_setpoint);
        LED0((uint8_t)(g_grow_light_on ? 0 : 1)); // Cast to uint8_t if needed
        if (g_grow_light_on != prev_grow_light_on) {
            printf("LogicTask: Grow Light %s (Light=%d, Setpoint=%d)\r\n",
                   g_grow_light_on ? "ON" : "OFF", g_light, g_light_setpoint);
        }

        // --- Temperature Control Logic ---
        uint8_t prev_fan_on = g_fan_on; // Store previous state
        if (g_temp > g_temp_high_setpoint) {
            if (!g_fan_on) { // Trigger alarm only once when state changes to ON
                OSSemPost(g_AlarmSem);
                g_last_alarm_time = g_system_uptime_seconds; // Record alarm time
            }
            g_fan_on = 1;
        } else {
            g_fan_on = 0;
        }
        if (g_fan_on != prev_fan_on) {
            printf("LogicTask: Fan %s (Temp=%d, Setpoint=%d)\r\n",
                   g_fan_on ? "ON" : "OFF", g_temp, g_temp_high_setpoint);
        }


        // --- Moisture Control Logic ---
        uint8_t prev_water_pump_on = g_water_pump_on; // Store previous state
        if (g_moisture < g_moisture_setpoint && !g_water_pump_on) {
            g_water_pump_on = 1;
            LED1(0); // Pump ON
            printf("LogicTask: Water Pump ON (Moisture=%d, Setpoint=%d)\r\n", g_moisture, g_moisture_setpoint);
            OSTimeDlyHMSM(0, 0, 3, 0); // Simulate watering for 3 seconds
            g_water_pump_on = 0;
            LED1(1); // Pump OFF
            printf("LogicTask: Water Pump OFF\r\n");
            g_last_watering_time = g_system_uptime_seconds; // Record watering time
        }
        // Add a check for water pump state change for prev_water_pump_on warning
        if (g_water_pump_on != prev_water_pump_on) {
            // This printf will only trigger if the state actually changed,
            // but the previous one already handles the ON/OFF messages.
            // This is just to use the variable and clear the warning.
            // In a real scenario, you might want to log if it *stays* on/off for too long, etc.
             printf("LogicTask: Water pump state changed to %s\r\n", g_water_pump_on ? "ON" : "OFF");
        }
    }
}

/**
 ****************************************************************************************************
 * @brief          Alarm Task
 * @description    Handles the 2-beep alarm and automatic cooldown.
 ****************************************************************************************************
 */
void AlarmTask(void *pdata) {
    pdata = pdata;
    uint8_t err;

    while (1) {
        OSSemPend(g_AlarmSem, 0, &err); // Wait for a signal from the logic task

        printf("AlarmTask: High Temperature Alarm Triggered!\r\n");

        // Two-beep alarm pattern
        BEEP(1);
        OSTimeDlyHMSM(0, 0, 0, 150);
        BEEP(0);
        OSTimeDlyHMSM(0, 0, 0, 100);
        BEEP(1);
        OSTimeDlyHMSM(0, 0, 0, 150);
        BEEP(0);

        // Automatically turn off heat simulation after alarm
        g_simulate_heat = 0;
        printf("AlarmTask: Heat simulation turned OFF automatically.\r\n");
    }
}

/**
 ****************************************************************************************************
 * @brief          Key Input Task
 * @description    Handles user input for all modes and settings.
 ****************************************************************************************************
 */
void KeyTask(void* pdata) {
    pdata = pdata;
    uint8_t key_val;
    SystemMode prev_mode = MODE_INVALID; // To detect mode changes

    while (1) {
        key_val = key_scan(0);
        if (key_val) {
            g_display_update = 1;

            if (g_current_mode != prev_mode) {
                printf("KeyTask: Mode changed from %d to %d\r\n", prev_mode, g_current_mode);
                prev_mode = g_current_mode;
            }

            printf("KeyTask: Key pressed: %d (Current Mode: %d)\r\n", key_val, g_current_mode);


            switch (g_current_mode) {
                case MODE_MAIN_MENU:
                    if (key_val == WKUP_PRES) { // Cycle through options
                        g_main_menu_selection = (MainMenuSelection)((g_main_menu_selection + 1) % MAIN_MENU_COUNT);
                        printf("KeyTask: Main Menu Selection: %d\r\n", g_main_menu_selection);
                    } else if (key_val == KEY0_PRES) { // Select option
                        if (g_main_menu_selection == MAIN_MENU_MONITOR) g_current_mode = MODE_MONITOR;
                        else if (g_main_menu_selection == MAIN_MENU_STATUS) g_current_mode = MODE_STATUS;
                        else if (g_main_menu_selection == MAIN_MENU_SETTINGS) g_current_mode = MODE_SETTINGS;
                        else if (g_main_menu_selection == MAIN_MENU_MANUAL) g_current_mode = MODE_MANUAL;
                        printf("KeyTask: Entering Mode: %d\r\n", g_current_mode);
                    }
                    break;

                case MODE_MONITOR: // Formerly Dashboard
                    if (key_val == WKUP_PRES) {
                        g_simulate_heat = !g_simulate_heat;
                        printf("KeyTask: Heat Simulation Toggled: %s\r\n", g_simulate_heat ? "ON" : "OFF");
                    }
                    else if (key_val == KEY1_PRES) {
                        g_current_mode = MODE_MAIN_MENU; // Go back to main menu
                        printf("KeyTask: Exiting Monitor Mode to Main Menu\r\n");
                    }
                    break;

                case MODE_STATUS:
                    if (key_val == KEY1_PRES) {
                        g_current_mode = MODE_MAIN_MENU; // Go back to main menu
                        printf("KeyTask: Exiting Status Mode to Main Menu\r\n");
                    }
                    break;

                case MODE_SETTINGS:
                    // WKUP cycles through settings and exits at the end
                    if (key_val == WKUP_PRES) {
                        g_setting_selection = (SettingSelection)((g_setting_selection + 1) % 4); // 4 items now
                        printf("KeyTask: Setting Selection: %d\r\n", g_setting_selection);
                    }
                    // KEY0 increases value, or exits if "Exit" is selected
                    else if (key_val == KEY0_PRES) {
                        if (g_setting_selection == SETTING_TEMP) g_temp_high_setpoint++;
                        else if (g_setting_selection == SETTING_LIGHT) g_light_setpoint++;
                        else if (g_setting_selection == SETTING_MOISTURE) g_moisture_setpoint++;
                        else if (g_setting_selection == SETTING_EXIT) g_current_mode = MODE_MAIN_MENU; // Exit to main menu
                        printf("KeyTask: Setting %d value changed. Temp=%d, Light=%d, Moisture=%d\r\n",
                               g_setting_selection, g_temp_high_setpoint, g_light_setpoint, g_moisture_setpoint);
                        if (g_setting_selection == SETTING_EXIT) printf("KeyTask: Exiting Settings Mode to Main Menu\r\n");
                    }
                    // KEY1 decreases value
                    else if (key_val == KEY1_PRES) {
                        if (g_setting_selection == SETTING_TEMP && g_temp_high_setpoint > 0) g_temp_high_setpoint--;
                        else if (g_setting_selection == SETTING_LIGHT && g_light_setpoint > 0) g_light_setpoint--;
                        else if (g_setting_selection == SETTING_MOISTURE && g_moisture_setpoint > 0) g_moisture_setpoint--;
                        else if (g_setting_selection == SETTING_EXIT) g_current_mode = MODE_MAIN_MENU; // Also exit to main menu
                        printf("KeyTask: Setting %d value changed. Temp=%d, Light=%d, Moisture=%d\r\n",
                               g_setting_selection, g_temp_high_setpoint, g_light_setpoint, g_moisture_setpoint);
                        if (g_setting_selection == SETTING_EXIT) printf("KeyTask: Exiting Settings Mode to Main Menu\r\n");
                    }
                    break;

                case MODE_MANUAL:
                    if (key_val == WKUP_PRES) { // Cycle through manual options
                        g_manual_selection = (ManualSelection)((g_manual_selection + 1) % MANUAL_COUNT);
                        printf("KeyTask: Manual Selection: %d\r\n", g_manual_selection);
                    } else if (key_val == KEY0_PRES) { // Perform action or exit
                        if (g_manual_selection == MANUAL_TOGGLE_LED0) {
                            g_led0_state = !g_led0_state;
                            LED0(g_led0_state);
                            printf("KeyTask: LED0 Toggled: %s\r\n", g_led0_state ? "OFF" : "ON");
                        } else if (g_manual_selection == MANUAL_TOGGLE_LED1) {
                            g_led1_state = !g_led1_state;
                            LED1(g_led1_state);
                            printf("KeyTask: LED1 Toggled: %s\r\n", g_led1_state ? "OFF" : "ON");
                        } else if (g_manual_selection == MANUAL_TOGGLE_BEEP) {
                            g_beep_state = !g_beep_state;
                            BEEP(g_beep_state);
                            printf("KeyTask: BEEP Toggled: %s\r\n", g_beep_state ? "ON" : "OFF");
                        } else if (g_manual_selection == MANUAL_EXIT) {
                            g_current_mode = MODE_MAIN_MENU; // Exit to main menu
                            // Ensure all manual outputs are off when exiting
                            LED0(1); // Turn off LED0
                            LED1(1); // Turn off LED1
                            BEEP(0); // Turn off BEEP
                            g_led0_state = 1;
                            g_led1_state = 1;
                            g_beep_state = 0;
                            printf("KeyTask: Exiting Manual Mode to Main Menu. All manual outputs OFF.\r\n");
                        }
                    } else if (key_val == KEY1_PRES) { // Go back to main menu
                        g_current_mode = MODE_MAIN_MENU;
                        // Ensure all manual outputs are off when exiting
                        LED0(1); // Turn off LED0
                        LED1(1); // Turn off LED1
                        BEEP(0); // Turn off BEEP
                        g_led0_state = 1;
                        g_led1_state = 1;
                        g_beep_state = 0;
                        printf("KeyTask: Exiting Manual Mode to Main Menu (KEY1). All manual outputs OFF.\r\n");
                    }
                    break;

                default:
                    printf("KeyTask: Unknown Mode (%d) with Key %d\r\n", g_current_mode, key_val);
                    break;
            }
        }
        OSTimeDlyHMSM(0, 0, 0, 100);
    }
}

/**
 ****************************************************************************************************
 * @brief          LCD Display Task
 * @description    Renders the UI for all system modes, including borders.
 ****************************************************************************************************
 */
void LcdTask(void *pdata) {
    pdata = pdata;
    char buf[40];
    SystemMode last_mode = MODE_INVALID;

    while (1) {
        if (g_display_update || g_current_mode != last_mode) {
            if (g_current_mode != last_mode) lcd_clear(WHITE);
            last_mode = g_current_mode;

            // Draw border for the entire screen
            lcd_draw_rectangle(0, 0, 239, 319, BLACK); // Border around the screen

            lcd_show_string(10, 10, 230, 24, 24, "GREEN HOUSE MONITORING SYSTEM ", BLACK);

            switch (g_current_mode) {
                case MODE_MAIN_MENU:
                    lcd_draw_rectangle(5, 40, 234, 290, BLUE); // Menu border
                    lcd_show_string(10, 220, 230, 12, 12, "WKUP:Next | K0:Select", BLUE);

                    lcd_show_string(20, 70, 210, 16, 16, "1. MONITOR", (g_main_menu_selection == MAIN_MENU_MONITOR) ? RED : BLACK);
                    lcd_show_string(20, 100, 210, 16, 16, "2. STATUS", (g_main_menu_selection == MAIN_MENU_STATUS) ? RED : BLACK);
                    lcd_show_string(20, 130, 210, 16, 16, "3. SETTINGS", (g_main_menu_selection == MAIN_MENU_SETTINGS) ? RED : BLACK);
                    lcd_show_string(20, 160, 210, 16, 16, "4. MANUAL MODE", (g_main_menu_selection == MAIN_MENU_MANUAL) ? RED : BLACK);
                    break;

                case MODE_MONITOR: // Formerly Dashboard
                    // Draw border for dashboard section
                    lcd_draw_rectangle(5, 40, 234, 290, BLUE); // Dashboard border
                    lcd_show_string(10, 220, 230, 12, 12, "WKUP:Sim Heat | K1:Back", BLUE);

                    sprintf(buf, "Temp: %d C %s", g_temp, g_simulate_heat ? "(Sim)" : "");
                    lcd_show_string(20, 50, 210, 16, 16, buf, g_fan_on ? RED : BLACK);
                    sprintf(buf, "Humidity   : %d %%", g_humi);
                    lcd_show_string(20, 75, 210, 16, 16, buf, BLACK);
                    sprintf(buf, "Light Level: %d %%", g_light);
                    lcd_show_string(20, 100, 210, 16, 16, buf, BLACK);
                    sprintf(buf, "Soil       : %d %%", g_moisture);
                    lcd_show_string(20, 125, 210, 16, 16, buf, BLACK);
                    lcd_draw_line(10, 155, 230, 155, GRAY);
                    sprintf(buf, "ROOM LIGHT: %s", g_grow_light_on ? "ON" : "OFF");
                    lcd_show_string(20, 165, 210, 16, 16, buf, g_grow_light_on ? GREEN : BLACK);
                    sprintf(buf, "Fan       : %s", g_fan_on ? "ON" : "OFF");
                    lcd_show_string(20, 185, 210, 16, 16, buf, g_fan_on ? GREEN : BLACK);
                    sprintf(buf, "Water Pump: %s", g_water_pump_on ? "ON" : "OFF");
                    lcd_show_string(20, 205, 210, 16, 16, buf, g_water_pump_on ? BLUE : BLACK);
                    break;

                case MODE_STATUS:
                    lcd_draw_rectangle(5, 40, 234, 290, BLUE); // Status border
                    lcd_show_string(10, 220, 230, 12, 12, "K1:Back", BLUE);

                    lcd_show_string(20, 50, 210, 16, 16, "SYSTEM STATUS", BLACK);
                    lcd_draw_line(10, 70, 230, 70, GRAY);

                    sprintf(buf, "Uptime: %lu s", g_system_uptime_seconds);
                    lcd_show_string(20, 80, 210, 16, 16, buf, BLACK);

                    sprintf(buf, "Last Water: %lu s ago", g_system_uptime_seconds - g_last_watering_time);
                    lcd_show_string(20, 105, 210, 16, 16, buf, BLACK);

                    sprintf(buf, "Last Alarm: %lu s ago", g_system_uptime_seconds - g_last_alarm_time);
                    lcd_show_string(20, 130, 210, 16, 16, buf, BLACK);

                    // Add more status info as needed
                    lcd_show_string(20, 155, 210, 16, 16, "System: OK", BLACK);
                    break;

                case MODE_SETTINGS:
                    // Draw border for settings section
                    lcd_draw_rectangle(5, 40, 234, 290, BLUE); // Settings border
                    lcd_show_string(10, 220, 230, 12, 12, "K0:Up/Select | K1:Down | WKUP:Next", BLUE);

                    sprintf(buf, "SET TEMP   : %d C", g_temp_high_setpoint);
                    lcd_show_string(20, 70, 210, 16, 16, buf, (g_setting_selection == SETTING_TEMP) ? RED : BLACK);

                    sprintf(buf, "SET LIGHT   : %d %%", g_light_setpoint);
                    lcd_show_string(20, 100, 210, 16, 16, buf, (g_setting_selection == SETTING_LIGHT) ? RED : BLACK);

                    sprintf(buf, "SET SOIL MOISTURE: %d %%", g_moisture_setpoint);
                    lcd_show_string(20, 130, 210, 16, 16, buf, (g_setting_selection == SETTING_MOISTURE) ? RED : BLACK);

                    lcd_show_string(20, 160, 210, 16, 16, "Exit Settings", (g_setting_selection == SETTING_EXIT) ? RED : BLACK);
                    break;

                case MODE_MANUAL:
                    lcd_draw_rectangle(5, 40, 234, 290, BLUE); // Manual mode border
                    lcd_show_string(10, 220, 230, 12, 12, "WKUP:Next | K0:Action | K1:Back", BLUE);

                    sprintf(buf, "TOGGLE LED0: %s", g_led0_state ? "OFF" : "ON");
                    lcd_show_string(20, 70, 210, 16, 16, buf, (g_manual_selection == MANUAL_TOGGLE_LED0) ? RED : BLACK);

                    sprintf(buf, "TOGGLE LED1: %s", g_led1_state ? "OFF" : "ON");
                    lcd_show_string(20, 100, 210, 16, 16, buf, (g_manual_selection == MANUAL_TOGGLE_LED1) ? RED : BLACK);

                    sprintf(buf, "TOGGLE BEEP: %s", g_beep_state ? "ON" : "OFF");
                    lcd_show_string(20, 130, 210, 16, 16, buf, (g_manual_selection == MANUAL_TOGGLE_BEEP) ? RED : BLACK);

                    lcd_show_string(20, 160, 210, 16, 16, "Exit Manual Mode", (g_manual_selection == MANUAL_EXIT) ? RED : BLACK);
                    break; // THIS WAS THE MISSING BREAK!

                default:
                    // Should not happen, but clear screen if in invalid state
                    lcd_clear(WHITE);
                    lcd_show_string(10, 10, 230, 24, 24, "ERROR: INVALID MODE", RED);
                    printf("LcdTask: Entered INVALID MODE!\r\n"); // Add UART output for error
                    break;
            }
            g_display_update = 0;
        }
        OSTimeDlyHMSM(0, 0, 0, 200);
    }
}

/*********************************************************************************************************
** MAIN FUNCTION
*********************************************************************************************************/
int main(void) {
    HAL_Init();
    sys_stm32_clock_init(RCC_PLL_MUL9);
    delay_init(72);
    usart_init(115200);
    led_init();
    key_init();
    lcd_init();
    dht11_init();
    beep_init();
    lsens_init();
    Soil_Sensor_Init();

    printf("Main: System Initialized. Starting OS...\r\n"); // Initial message

    OSInit();
    g_SensorDataSem = OSSemCreate(0);
    g_AlarmSem = OSSemCreate(0);

    OSTaskCreateExt(AlarmTask,          NULL, &AlarmTaskStk[TASK_STK_SIZE-1],          ALARM_TASK_PRIO,        ALARM_TASK_PRIO,        AlarmTaskStk,          TASK_STK_SIZE, NULL, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
    OSTaskCreateExt(PlantCareLogicTask, NULL, &PlantCareLogicTaskStk[TASK_STK_SIZE-1], LOGIC_TASK_PRIO,        LOGIC_TASK_PRIO,        PlantCareLogicTaskStk, TASK_STK_SIZE, NULL, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
    OSTaskCreateExt(SensorTask,         NULL, &SensorTaskStk[TASK_STK_SIZE-1],         SENSOR_TASK_PRIO,       SENSOR_TASK_PRIO,       SensorTaskStk,         TASK_STK_SIZE, NULL, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
    OSTaskCreateExt(KeyTask,            NULL, &KeyTaskStk[TASK_STK_SIZE-1],            KEY_TASK_PRIO,          KEY_TASK_PRIO,          KeyTaskStk,            TASK_STK_SIZE, NULL, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);
    OSTaskCreateExt(LcdTask,            NULL, &LcdTaskStk[TASK_STK_SIZE-1],            LCD_TASK_PRIO,          LCD_TASK_PRIO,          LcdTaskStk,            TASK_STK_SIZE, NULL, OS_TASK_OPT_STK_CHK | OS_TASK_OPT_STK_CLR);

    printf("Main: All tasks created. Starting scheduler...\r\n"); // Message before starting scheduler
    OSStart();
    return 0;
}

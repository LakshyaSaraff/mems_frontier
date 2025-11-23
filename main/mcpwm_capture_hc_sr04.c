/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"

const static char *TAG = "MEMS_PM_Sensor";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//////////////////// MEMS Frontier PM Sensor Configuration /////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#define PM_SENSOR_PWM_GPIO  4  // GPIO 4 for PWM input from MEMS Frontier sensor

// Structure to hold PWM measurement data
typedef struct {
    int64_t rising_edge_time;
    int64_t falling_edge_time;
    int64_t next_rising_edge_time;
    uint32_t high_time_us;
    uint32_t low_time_us;
    bool data_ready;
} pwm_data_t;

static volatile pwm_data_t pwm_data = {0};
static TaskHandle_t main_task_handle = NULL;

/**
 * @brief GPIO interrupt handler for PWM signal
 */
static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    BaseType_t high_task_wakeup = pdFALSE;
    int64_t current_time = esp_timer_get_time(); // Get time in microseconds
    int gpio_level = gpio_get_level(PM_SENSOR_PWM_GPIO);
    
    if (gpio_level == 1) {
        // Rising edge
        if (pwm_data.rising_edge_time == 0) {
            // First rising edge
            pwm_data.rising_edge_time = current_time;
        } else {
            // Second rising edge - complete cycle
            pwm_data.next_rising_edge_time = current_time;
            
            // Calculate times in microseconds
            pwm_data.high_time_us = (uint32_t)(pwm_data.falling_edge_time - pwm_data.rising_edge_time);
            pwm_data.low_time_us = (uint32_t)(pwm_data.next_rising_edge_time - pwm_data.falling_edge_time);
            pwm_data.data_ready = true;
            
            // Notify main task
            if (main_task_handle != NULL) {
                vTaskNotifyGiveFromISR(main_task_handle, &high_task_wakeup);
            }
            
            // Prepare for next cycle
            pwm_data.rising_edge_time = pwm_data.next_rising_edge_time;
        }
    } else {
        // Falling edge
        pwm_data.falling_edge_time = current_time;
    }
    
    if (high_task_wakeup == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

/**
 * @brief Calculate PM concentration from PWM timing
 * MEMS Frontier PM sensor formula: Concentration (μg/m³) = 2000 × (TL) / (TH + TL)
 * Where TL = LOW time, TH = HIGH time
 * PWM cycle = 2000ms, Range: 1-1000 μg/m³
 */
static float calculate_pm_concentration(float low_time_us, float high_time_us)
{
    float total_time = low_time_us + high_time_us;
    if (total_time < 1.0f) {
        return 0.0f; // Avoid division by zero
    }
    // Formula: PM = 2000 × (TL) / (TH + TL)
    return 2000.0f * (low_time_us / total_time);
}

void app_main(void)
{
    ESP_LOGI(TAG, "=== MEMS Frontier PM Sensor Reader ===");
    ESP_LOGI(TAG, "PWM Input GPIO: %d", PM_SENSOR_PWM_GPIO);
    
    // Store main task handle for ISR notifications
    main_task_handle = xTaskGetCurrentTaskHandle();
    
    // Configure GPIO
    ESP_LOGI(TAG, "Configure GPIO for PWM input");
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_ANYEDGE,  // Interrupt on both edges
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << PM_SENSOR_PWM_GPIO),
        .pull_up_en = GPIO_PULLUP_ENABLE,  // Enable pull-up for stability
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    
    // Install GPIO ISR service
    ESP_LOGI(TAG, "Install GPIO ISR service");
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    
    // Hook ISR handler for specific GPIO
    ESP_ERROR_CHECK(gpio_isr_handler_add(PM_SENSOR_PWM_GPIO, gpio_isr_handler, NULL));
    
    ESP_LOGI(TAG, "Starting PWM measurement...");
    ESP_LOGI(TAG, "Sensor specs: 2000ms cycle, Formula: PM = 2000 × (TL)/(TH+TL)");
    ESP_LOGI(TAG, "CSV Header: timestamp_ms,pm_concentration_ug_m3,high_time_ms,low_time_ms,period_ms,duty_cycle_percent");
    
    uint32_t sample_count = 0;
    
    while (1) {
        // Wait for notification from ISR (with timeout)
        // Timeout should be longer than PWM period (2000ms) + some margin
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000)) > 0) {
            // Check if data is ready
            if (pwm_data.data_ready) {
                pwm_data.data_ready = false;
                
                // Get timing data in microseconds (already calculated in ISR)
                float high_time_us = (float)pwm_data.high_time_us;
                float low_time_us = (float)pwm_data.low_time_us;
                float total_period_us = high_time_us + low_time_us;
                
                // Validate the measurement - PWM cycle should be ~2000ms (2,000,000 μs)
                // Accept range: 1.8s to 2.2s to allow for sensor tolerance (±10%)
                if (total_period_us < 1800000.0f || total_period_us > 2200000.0f) {
                    // Invalid period
                    ESP_LOGW(TAG, "Invalid period: %.1f ms (expected ~2000ms)", total_period_us / 1000.0f);
                    continue;
                }
                
                // Minimum low time check: 1ms = 1000μs
                if (low_time_us < 900.0f) {
                    ESP_LOGW(TAG, "Low time too short: %.1f μs (min 1ms)", low_time_us);
                    continue;
                }
                
                // Calculate duty cycle percentage (for reference)
                float duty_cycle_percent = (high_time_us / total_period_us) * 100.0f;
                
                // Calculate PM concentration using correct formula: PM = 2000 × (TL) / (TH + TL)
                float pm_concentration = calculate_pm_concentration(low_time_us, high_time_us);
                
                // Calculate frequency
                float frequency_hz = 1000000.0f / total_period_us;
                
                // Get current timestamp
                uint32_t timestamp_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
                
                sample_count++;
                
                // Convert to milliseconds for display
                float high_time_ms = high_time_us / 1000.0f;
                float low_time_ms = low_time_us / 1000.0f;
                float period_ms = total_period_us / 1000.0f;
                
                // Output human-readable format
                ESP_LOGI(TAG, "Sample #%lu | PM: %.1f μg/m³ | TH: %.1f ms | TL: %.1f ms | Period: %.1f ms | Duty: %.1f%%",
                         sample_count, pm_concentration, high_time_ms, low_time_ms, period_ms, duty_cycle_percent);
                
                // Output CSV format for plotting (prefixed with "CSV:" for easy parsing)
                // Format: timestamp_ms,pm_concentration,high_time_ms,low_time_ms,period_ms,duty_cycle_percent
                printf("CSV:%lu,%.2f,%.2f,%.2f,%.2f,%.2f\n", 
                       timestamp_ms, pm_concentration, high_time_ms, low_time_ms, period_ms, duty_cycle_percent);
                
                // Flush stdout to ensure data is sent immediately
                fflush(stdout);
            }
        } else {
            ESP_LOGW(TAG, "No PWM signal detected in last 3 seconds. Check sensor connection.");
        }
    }
}

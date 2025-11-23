| Supported Targets | ESP32 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-H2 | ESP32-P4 | ESP32-S3 |
| ----------------- | ----- | -------- | -------- | -------- | -------- | -------- | -------- |

# MEMS Frontier AQI PM Sensor Reader

This project reads PWM signals from the MEMS Frontier particulate matter (PM) sensor using GPIO interrupts with microsecond-precision timing and provides real-time visualization of the data.

## Features

- **High-precision PWM capture** using GPIO interrupts and ESP timer (microsecond accuracy)
- **Real-time PM concentration calculation** from duty cycle
- **CSV data output** for easy data logging and analysis
- **Python plotting script** for real-time visualization
- **Configurable GPIO** (currently set to GPIO 4)

## MEMS Frontier PM Sensor

The MEMS Frontier PM sensor outputs a PWM signal where:
- **Duty Cycle** represents PM concentration
- **Formula**: PM concentration (μg/m³) = Duty Cycle (0-1) × 1000
- The signal is continuously output by the sensor

## Hardware Connection

Connect the MEMS Frontier PM sensor to your ESP32:
- **VCC** → 5V (check sensor datasheet for voltage requirements)
- **GND** → GND
- **PWM** → GPIO 4 (configurable in code via `PM_SENSOR_PWM_GPIO`)

## Building and Flashing

### Prerequisites
- ESP-IDF installed and configured
- ESP32 development board

### Build Commands
```bash
# Configure the project (if needed)
idf.py menuconfig

# Build the project
idf.py build

# Flash to ESP32
idf.py -p COMx flash monitor
```
Replace `COMx` with your actual serial port (e.g., COM3 on Windows, /dev/ttyUSB0 on Linux).

## Output Format

The ESP32 outputs two types of data:

1. **Human-readable logs** (via ESP_LOGI):
```
Sample #1 | Duty: 15.30% | PM: 153.00 μg/m³ | Freq: 1000.00 Hz | High: 153.0 μs | Low: 847.0 μs
```

2. **CSV data** (for plotting):
```
CSV:12345,15.300,153.00,153.0,847.0,1000.00
```
Format: `timestamp_ms,duty_cycle_percent,pm_concentration_ug_m3,high_time_us,low_time_us,frequency_hz`

## Real-time Plotting

A Python script is provided to visualize the PWM data in real-time.

### Setup Python Environment
```bash
# Install required packages
pip install -r requirements.txt
```

### Run the Plotter
```bash
# Windows
python plot_pm_data.py COM3

# Linux/Mac
python plot_pm_data.py /dev/ttyUSB0

# Custom baud rate
python plot_pm_data.py COM3 -b 115200
```

The plotter displays three real-time graphs:
1. **Duty Cycle (%)** - PWM duty cycle over time
2. **PM Concentration (μg/m³)** - Calculated particulate matter concentration
3. **PWM Frequency (Hz)** - Signal frequency

## Configuration

Edit `main/mcpwm_capture_hc_sr04.c` to change the GPIO pin:
```c
#define PM_SENSOR_PWM_GPIO  4  // Change to your desired GPIO
```

## Troubleshooting

- **No PWM signal detected**: Check wiring and ensure the sensor has power
- **Erratic readings**: Verify the sensor's VCC voltage requirements
- **COM port not found**: Check device manager (Windows) or `ls /dev/tty*` (Linux/Mac)
```

You can change the GPIO number according to your board, by `HC_SR04_TRIG_GPIO` and `HC_SR04_ECHO_GPIO` in the [source code](main/mcpwm_capture_hc_sr04.c).

### Build and Flash

Run `idf.py -p PORT flash monitor` to build, flash and monitor the project.

(To exit the serial monitor, type ``Ctrl-]``.)

See the [Getting Started Guide](https://docs.espressif.com/projects/esp-idf/en/latest/get-started/index.html) for full steps to configure and use ESP-IDF to build projects.

## Example Output

```text
I (0) cpu_start: Starting scheduler on APP CPU.
I (304) example: Create capture queue
I (304) example: Install capture timer
I (304) example: Install capture channel
I (314) gpio: GPIO[2]| InputEn: 1| OutputEn: 0| OpenDrain: 0| Pullup: 1| Pulldown: 0| Intr:0
I (324) example: Register capture callback
I (324) example: Create a timer to trig HC_SR04 periodically
I (334) example: Configure Trig pin
I (334) gpio: GPIO[0]| InputEn: 0| OutputEn: 1| OpenDrain: 0| Pullup: 0| Pulldown: 0| Intr:0
I (344) example: Enable and start capture timer
I (434) example: Pulse width: 189.02us, Measured distance: 3.26cm
I (534) example: Pulse width: 189.02us, Measured distance: 3.26cm
I (634) example: Pulse width: 189.01us, Measured distance: 3.26cm
I (734) example: Pulse width: 188.98us, Measured distance: 3.26cm
I (834) example: Pulse width: 188.99us, Measured distance: 3.26cm
```

This example runs at 10 Hz sampling rate. Measure data that out of the range is dropped and only valid measurement is printed out.

## Troubleshooting

For any technical queries, please open an [issue] (https://github.com/espressif/esp-idf/issues) on GitHub. We will get back to you soon.

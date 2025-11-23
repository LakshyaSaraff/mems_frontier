#!/usr/bin/env python3
"""
Real-time plotter for MEMS Frontier PM Sensor PWM data
Reads CSV data from ESP32 serial output and plots it in real-time
"""

import serial
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from collections import deque
import sys
import argparse

# Configuration
MAX_POINTS = 500  # Maximum number of points to display
UPDATE_INTERVAL = 100  # Update interval in milliseconds

class PMSensorPlotter:
    def __init__(self, port, baudrate=115200):
        self.port = port
        self.baudrate = baudrate
        self.serial_conn = None
        
        # Data buffers (using deque for efficient append/pop operations)
        self.timestamps = deque(maxlen=MAX_POINTS)
        self.pm_concentrations = deque(maxlen=MAX_POINTS)
        self.high_times = deque(maxlen=MAX_POINTS)
        self.low_times = deque(maxlen=MAX_POINTS)
        self.periods = deque(maxlen=MAX_POINTS)
        
        # Setup plot
        self.fig, self.axes = plt.subplots(3, 1, figsize=(12, 10))
        self.fig.suptitle('MEMS Frontier PM Sensor - Real-time PWM Analysis', fontsize=14, fontweight='bold')
        
        # Subplot 1: PM Concentration
        self.ax1 = self.axes[0]
        self.line1, = self.ax1.plot([], [], 'r-', linewidth=2, label='PM Concentration')
        self.ax1.set_ylabel('PM (μg/m³)', fontsize=11, fontweight='bold')
        self.ax1.set_xlabel('Time (s)', fontsize=10)
        self.ax1.grid(True, alpha=0.3)
        self.ax1.legend(loc='upper right')
        self.ax1.set_ylim(0, 1100)  # Range: 0-1000 μg/m³ + margin
        
        # Subplot 2: PWM Timing (High and Low)
        self.ax2 = self.axes[1]
        self.line2_high, = self.ax2.plot([], [], 'b-', linewidth=2, label='High Time (TH)')
        self.line2_low, = self.ax2.plot([], [], 'g-', linewidth=2, label='Low Time (TL)')
        self.ax2.set_ylabel('Time (ms)', fontsize=11, fontweight='bold')
        self.ax2.set_xlabel('Time (s)', fontsize=10)
        self.ax2.grid(True, alpha=0.3)
        self.ax2.legend(loc='upper right')
        self.ax2.set_ylim(0, 2100)  # 0-2000ms + margin
        
        # Subplot 3: PWM Period
        self.ax3 = self.axes[2]
        self.line3, = self.ax3.plot([], [], 'm-', linewidth=2, label='PWM Period')
        self.ax3.set_ylabel('Period (ms)', fontsize=11, fontweight='bold')
        self.ax3.set_xlabel('Time (s)', fontsize=10)
        self.ax3.grid(True, alpha=0.3)
        self.ax3.legend(loc='upper right')
        self.ax3.axhline(y=2000, color='orange', linestyle='--', linewidth=1, label='Expected (2000ms)')
        self.ax3.set_ylim(1500, 2500)  # Expected ~2000ms
        
        plt.tight_layout()
        
    def connect(self):
        """Connect to serial port"""
        try:
            self.serial_conn = serial.Serial(self.port, self.baudrate, timeout=1)
            print(f"Connected to {self.port} at {self.baudrate} baud")
            return True
        except serial.SerialException as e:
            print(f"Error connecting to {self.port}: {e}")
            return False
    
    def parse_csv_line(self, line):
        """Parse CSV line from ESP32 output"""
        try:
            # Look for lines starting with "CSV:"
            if line.startswith("CSV:"):
                data = line[4:].strip().split(',')
                # Format: timestamp_ms,pm_concentration,high_time_ms,low_time_ms,period_ms,duty_cycle_percent
                if len(data) >= 6:
                    timestamp_ms = float(data[0])
                    pm_concentration = float(data[1])
                    high_time_ms = float(data[2])
                    low_time_ms = float(data[3])
                    period_ms = float(data[4])
                    duty_cycle = float(data[5])
                    
                    return {
                        'timestamp': timestamp_ms / 1000.0,  # Convert to seconds
                        'pm_concentration': pm_concentration,
                        'high_time': high_time_ms,
                        'low_time': low_time_ms,
                        'period': period_ms
                    }
        except (ValueError, IndexError) as e:
            pass  # Skip malformed lines
        return None
    
    def read_serial_data(self):
        """Read and parse data from serial port"""
        if self.serial_conn and self.serial_conn.in_waiting:
            try:
                line = self.serial_conn.readline().decode('utf-8', errors='ignore').strip()
                if line:
                    print(line)  # Echo all lines for debugging
                    data = self.parse_csv_line(line)
                    if data:
                        self.timestamps.append(data['timestamp'])
                        self.pm_concentrations.append(data['pm_concentration'])
                        self.high_times.append(data['high_time'])
                        self.low_times.append(data['low_time'])
                        self.periods.append(data['period'])
            except Exception as e:
                print(f"Error reading serial data: {e}")
    
    def animate(self, frame):
        """Animation function called by matplotlib"""
        self.read_serial_data()
        
        if len(self.timestamps) > 0:
            # Convert to relative time (seconds from start)
            time_data = [t - self.timestamps[0] for t in self.timestamps]
            
            # Update PM concentration plot
            self.line1.set_data(time_data, list(self.pm_concentrations))
            self.ax1.relim()
            self.ax1.autoscale_view(scalex=True, scaley=True)
            
            # Update PWM timing plot (high and low times)
            self.line2_high.set_data(time_data, list(self.high_times))
            self.line2_low.set_data(time_data, list(self.low_times))
            self.ax2.relim()
            self.ax2.autoscale_view(scalex=True, scaley=True)
            
            # Update period plot
            self.line3.set_data(time_data, list(self.periods))
            self.ax3.relim()
            self.ax3.autoscale_view(scalex=True, scaley=True)
            
            # Adjust x-axis limits to show scrolling window
            if len(time_data) > 0:
                # Show last 60 seconds of data (scrolling window)
                max_time = time_data[-1]
                if max_time > 60:
                    for ax in [self.ax1, self.ax2, self.ax3]:
                        ax.set_xlim(max_time - 60, max_time)
        
        return self.line1, self.line2_high, self.line2_low, self.line3
    
    def run(self):
        """Start the real-time plotting"""
        if not self.connect():
            return
        
        # Create animation
        ani = animation.FuncAnimation(
            self.fig, 
            self.animate, 
            interval=UPDATE_INTERVAL,
            blit=True,
            cache_frame_data=False
        )
        
        plt.show()
        
        # Cleanup
        if self.serial_conn:
            self.serial_conn.close()

def main():
    parser = argparse.ArgumentParser(description='Real-time plotter for MEMS Frontier PM Sensor')
    parser.add_argument('port', help='Serial port (e.g., COM3 or /dev/ttyUSB0)')
    parser.add_argument('-b', '--baudrate', type=int, default=115200, help='Baud rate (default: 115200)')
    
    args = parser.parse_args()
    
    plotter = PMSensorPlotter(args.port, args.baudrate)
    try:
        plotter.run()
    except KeyboardInterrupt:
        print("\nStopped by user")
        sys.exit(0)

if __name__ == '__main__':
    main()

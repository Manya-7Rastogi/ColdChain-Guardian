# ColdChain Guardian

An ESP32-based cold-chain temperature monitoring and alert system developed using ESP-IDF and simulated in Wokwi.

## Project Overview

ColdChain Guardian monitors temperature conditions for temperature-sensitive goods. It detects temperatures outside the safe range and activates alerts to indicate potential cold-chain violations.

**Safe temperature range:** 2°C to 8°C

## Hardware Components

- ESP32 DevKit C V4
- DS18B20 temperature sensor
- Green LED
- Red LED
- Buzzer
- 4.7kΩ pull-up resistor

## Pin Connections

| Component    | ESP32 GPIO |
| ------------ | ---------: |
| DS18B20 Data |     GPIO 4 |
| Green LED    |    GPIO 18 |
| Red LED      |    GPIO 19 |
| Buzzer       |    GPIO 21 |

The DS18B20 data line uses a 4.7kΩ pull-up resistor connected to 3.3V.

## Features

- Real-time temperature monitoring.
- Safe temperature range detection.
- High-temperature and low-temperature alarms.
- LED and buzzer-based alerts.
- Temperature history using a rolling buffer.
- Minimum, maximum and average temperature tracking.
- Temperature excursion detection and counting.
- Excursion duration tracking.
- Sensor fault detection and recovery.
- Non-volatile storage of excursion records using ESP-IDF NVS.

## Software and Tools

- ESP32
- ESP-IDF v6.1.1
- C programming language
- Visual Studio Code
- Wokwi Simulator

## Testing

The project was tested in Wokwi under different temperature conditions:

- Safe temperature: 4°C
- High-temperature condition: approximately 12.88°C
- Low-temperature condition: approximately 0.12°C

High- and low-temperature alarms, excursion tracking, sensor recovery and NVS persistence were verified through serial monitor logs.

## Current Status

Core monitoring, alerting, excursion tracking and storage functionality have been implemented and tested in simulation.

## Project Structure

```text
ColdChain_Guardian/
├── main/
│   ├── main.c
│   ├── ds18b20_gpio.c
│   ├── ds18b20_gpio.h
│   ├── alarm.c
│   ├── alarm.h
│   ├── storage.c
│   └── storage.h
├── CMakeLists.txt
├── sdkconfig
└── README.md
```

## Author

Developed as an Embedded Systems project using ESP32 and ESP-IDF.

## Circuit Diagram

The following image shows the Wokwi circuit setup of ColdChain Guardian.

![ColdChain Guardian Circuit](coldchain_circuit.png)

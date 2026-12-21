# RYLR993 LoRa Telemetry

An ESP32-based wireless communication project using RYLR993 LoRa modules, developed and tested as part of the LoopMIT Hyperloop embedded systems work.

## Project Overview

This project explores long-range wireless communication between two ESP32 nodes using RYLR993 LoRa modules.

The system consists of two independent ESP-IDF applications:

- **Transmitter:** Sends data packets through UART to the RYLR993 module.
- **Receiver:** Receives wireless packets through its RYLR993 module and processes the incoming data.

## Hardware Used

- ESP32 Development Boards (2)
- RYLR993 LoRa Modules (2)
- UART communication
- Antennas for LoRa modules

## Software & Technologies

- C Programming
- ESP-IDF
- FreeRTOS
- UART Communication
- LoRa Wireless Communication

## Repository Structure

```text
RYLR993-LoRa-Telemetry/
│
├── transmitter/
│   ├── main/
│   │   ├── main.c
│   │   └── CMakeLists.txt
│   ├── CMakeLists.txt
│   └── sdkconfig
│
├── receiver/
│   ├── main/
│   │   ├── main.c
│   │   └── CMakeLists.txt
│   ├── CMakeLists.txt
│   └── sdkconfig
│
└── README.md
```

## Implemented Features

- UART-based communication between ESP32 and RYLR993.
- Wireless packet transmission and reception.
- Packet sequencing and packet-loss detection.
- Duplicate packet detection.
- RSSI and SNR monitoring.
- Reception statistics and communication testing.

## Experimental Results

A communication range test was conducted over an approximate distance of 300 metres.

| Parameter | Result |
|---|---:|
| Packets transmitted | 100 |
| Packets received | 91 |
| Packets lost | 9 |
| Packet delivery ratio | 91% |
| Packet loss ratio | 9% |

## Configuration

- LoRa module: RYLR993
- Operating frequency: 865 MHz
- UART interface: UART2
- Baud rate: 9600

## Future Improvements

- Improve communication reliability and reduce packet loss.
- Conduct testing over longer distances.
- Evaluate signal quality under different environmental conditions.
- Integrate LoRa communication with the Hyperloop telemetry system.

## Context

Developed as part of embedded systems development and experimentation with the LoopMIT Hyperloop team.

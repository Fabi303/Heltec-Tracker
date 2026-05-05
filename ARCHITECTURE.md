# System Architecture

## Overview

This TTNMapper node is designed as a multi-tasking IoT application running on the ESP32, with dual-core utilization:
- **Core 0**: GPS data acquisition and UART communication
- **Core 1**: LoRaWAN join process and data transmission

## Component Diagram

```
┌─────────────────────────────────────────────────────┐
│           ESP32 (Heltec Wireless Tracker)           │
├─────────────────────────────────────────────────────┤
│                                                     │
│  ┌─────────────────────────────────────────────┐  │
│  │        FreeRTOS Task Scheduler              │  │
│  │                                             │  │
│  │  Core 0: gps_task ──→ GPS Processing       │  │
│  │  Core 1: lorawan_task ──→ LoRaWAN Join     │  │
│  │          & Transmission                    │  │
│  └─────────────────────────────────────────────┘  │
│           ↓                 ↓                       │
│  ┌──────────────┐  ┌──────────────────┐          │
│  │  GPS Module  │  │  LoRa Module     │          │
│  │  (SX1276)    │  │  (SX1276/78)     │          │
│  └──────────────┘  └──────────────────┘          │
│        ↓                   ↓                       │
│    UART2 (GPIO            SPI2                   │
│    34,12)                 (GPIO 5,19,27,18)      │
│                                                   │
└─────────────────────────────────────────────────────┘
         ↓                          ↓
    LoRaWAN Gateway          (TTN Uplinks)
```

## Data Flow

### GPS Acquisition → LoRaWAN Transmission

```
┌──────────────┐
│ GPS Module   │  Sends NMEA sentences every ~1s
│ (UART2)      │  - GPRMC (position, speed, date)
└──────────────┘  - GPGGA (altitude, satellites)
        ↓
┌──────────────────────┐
│ GPS Task (Core 0)    │  Parses NMEA sentences
│ - Read UART buffer   │  Converts to decimal coordinates
│ - Parse NMEA         │  Stores in shared memory
│ - Status LED (1 blink│  
│   on fix)            │
└──────────────────────┘
        ↓ (shared via global: current_gps_data)
┌──────────────────────┐
│ LoRaWAN Task (Core 1)│  Every LORA_SEND_INTERVAL seconds:
│ - Check for fix      │  - Encode GPS data (TTNMapper format)
│ - Encode payload     │  - Transmit via LoRa
│ - Transmit via LoRa  │  - Wait for TX done
│ - Status LED (2 blink│
│   on transmit)       │
└──────────────────────┘
        ↓
┌──────────────────────┐
│ LoRa Module (SX1276) │  Transmits on 868 MHz (EU868)
│ - Modulation: LoRa   │  Spreading Factor: 12 (long range)
│ - Frequency: 868 MHz │  Bandwidth: 125 kHz
└──────────────────────┘
        ↓
┌──────────────────────┐
│ TTN Gateway          │  Receives and forwards uplink
│ (nearby LoRaWAN GW)  │  to The Things Network
└──────────────────────┘
        ↓
┌──────────────────────┐
│ TTN Network Server   │  Decodes and processes
│ - Join Accept        │  TTNMapper payload
│ - Uplink Handling    │  Stores position data
└──────────────────────┘
```

## Task Architecture

### GPS Task (Running on Core 0)

```
gps_task()
├── Initialize UART2 for GPS
├── Loop (GPS_UPDATE_INTERVAL = 60s):
│   ├── Wait for UART data
│   ├── Parse NMEA sentences
│   │   ├── $GPRMC: Position, speed, date
│   │   └── $GPGGA: Altitude, satellites, fix quality
│   ├── Update current_gps_data (global)
│   ├── Blink LED (1 blink = GPS fix)
│   └── Sleep until next update
```

### LoRaWAN Task (Running on Core 1)

```
lorawan_task()
├── Initialize SPI2 for LoRa module
├── Initialize LoRa RF (868 MHz, SF12)
├── OTAA Join Sequence:
│   ├── Send Join Request (DevEUI, AppEUI)
│   ├── Wait for Join Accept
│   ├── Extract session keys (NwkSKey, AppSKey)
│   ├── Blink LED 3x (join success) or 5x (error)
│   └── Set joined = true
├── Main Transmission Loop (LORA_SEND_INTERVAL = 120s):
│   ├── Check if joined and GPS has fix
│   ├── Encode position data (TTNMapper format)
│   ├── Add LoRaWAN frame header
│   ├── Encrypt with AppSKey
│   ├── Transmit via LoRa
│   ├── Blink LED (2 blinks = transmission)
│   ├── Process potential downlinks
│   └── Sleep until next transmission
```

## TTNMapper Payload Encoding

```
GPS Data (from current_gps_data)
    ↓
    ├─ Latitude (float, e.g., 52.370216)
    │   ├─ Multiply by 10,000,000
    │   ├─ Convert to 32-bit signed integer
    │   └─ Big-endian format (bytes 0-3)
    │
    ├─ Longitude (float, e.g., 4.895168)
    │   ├─ Multiply by 10,000,000
    │   ├─ Convert to 32-bit signed integer
    │   └─ Big-endian format (bytes 4-7)
    │
    ├─ Altitude (float, e.g., 42.5m)
    │   ├─ Round to integer
    │   ├─ Convert to 16-bit signed integer
    │   └─ Big-endian format (bytes 8-9)
    │
    ├─ Accuracy (0-255 meters)
    │   └─ Single byte format (byte 10)
    │
    └─ Satellites (0-255 count)
        └─ Single byte format (byte 11)

Result: 12-byte binary payload
```

## Pin Mapping (Heltec Wireless Tracker v2.x)

### SPI Interface (LoRa)
```
ESP32       LoRa (SX1276)
GPIO 5      CLK (SCK)
GPIO 19     MOSI (SDI)
GPIO 27     MISO (SDO)
GPIO 18     NSS (CS)
GPIO 14     RST (Reset)
GPIO 26     DIO0 (IRQ)
GPIO 35     DIO1 (IRQ)
GND         GND
3.3V        VCC
```

### UART Interface (GPS)
```
ESP32       GPS Module
GPIO 12     TX
GPIO 34     RX
GND         GND
3.3V        VCC
```

### GPIO (Status)
```
ESP32       LED
GPIO 25     +
GND         -
```

## Power Management

Current implementation uses:
- **Continuous TX**: No sleep modes (always transmitting)
- **Future optimization**: Implement deep sleep between transmissions

## Security Considerations

### Current Implementation (OTAA)
1. Device sends Join Request with DevEUI
2. TTN verifies and sends Join Accept
3. Session keys (NwkSKey, AppSKey) derived on both sides
4. All data frames encrypted with AppSKey
5. Each frame has counter (prevents replay)

### Security Notes
- **AppKey never transmitted** - Shared secret between device and TTN
- **Session Keys derived** - Different for each join
- **Frame Counter** - Prevents replay attacks
- **DevEUI** - Should be globally unique

## Future Enhancements

### Phase 2: Advanced Features
- WiFi time sync (for GPS assistance)
- Dynamic SF adjustment based on link budget
- Battery voltage monitoring
- Low-power sleep modes

### Phase 3: Advanced Integration
- Downlink message handling
- Configuration via TTN downlinks
- On-device data filtering
- Geofencing capabilities

### Phase 4: Infrastructure
- Cloud-based dashboard
- Real-time mapping visualization
- Coverage analysis tools
- User authentication

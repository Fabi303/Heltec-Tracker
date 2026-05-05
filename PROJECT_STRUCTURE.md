# Project Structure

```
heltec-ttnmapper/
├── CMakeLists.txt           # Root CMake configuration
├── README.md                # Main project documentation
├── TTN_SETUP.md             # TTN credentials setup guide
├── ARCHITECTURE.md          # System architecture documentation
│
├── main/                    # Main application component
│   ├── CMakeLists.txt       # Main component build config
│   ├── app_main.c           # Application entry point
│   ├── lorawan.c            # LoRaWAN implementation
│   ├── gps.c                # GPS UART handler
│   ├── ttnmapper.c          # TTNMapper payload encoding
│   │
│   └── include/
│       ├── app_config.h     # Configuration and pin definitions
│       ├── lorawan.h        # LoRaWAN interface
│       ├── gps.h            # GPS interface
│       └── ttnmapper.h      # TTNMapper payload encoder
│
└── components/              # Reusable components (future expansion)
    ├── lora/                # LoRa driver component
    └── gps/                 # GPS driver component
```

## File Descriptions

### Root Files

- **CMakeLists.txt**: ESP-IDF project configuration, sets target to ESP32
- **README.md**: Getting started guide, hardware info, setup instructions
- **TTN_SETUP.md**: Step-by-step guide for TTN credential configuration

### Main Application (`main/`)

#### Source Files (*.c)

- **app_main.c**: 
  - Application entry point
  - Initializes LED, GPIO
  - Creates FreeRTOS tasks for GPS and LoRaWAN
  - Handles task coordination

- **lorawan.c**: 
  - LoRa SPI communication (read/write functions)
  - OTAA (Over-The-Air Activation) join process
  - Position data transmission
  - Frame counter management

- **gps.c**: 
  - UART driver initialization for GPS module
  - NMEA sentence parsing (GPRMC, GPGGA)
  - GPS coordinate extraction
  - Satellite/accuracy tracking

- **ttnmapper.c**: 
  - Binary payload encoding for TTNMapper format
  - Fixed-point coordinate conversion
  - Altitude and accuracy encoding
  - Satellite count transmission

#### Header Files (*.h)

- **app_config.h**: 
  - Pin definitions (LoRa, GPS, LED)
  - TTN credentials (DevEUI, AppEUI, AppKey)
  - LoRa RF parameters (frequency, spreading factor)
  - Timing configuration (update intervals)

- **lorawan.h**: 
  - Function declarations for LoRa operations
  - Data structures for GPS positions
  - Interface for join, transmit, status check

- **gps.h**: 
  - GPS data structure (position, fix status, satellites)
  - Function declarations for GPS initialization and reading
  - NMEA parsing support

- **ttnmapper.h**: 
  - TTNMapper payload format definition
  - Binary payload encoder functions
  - Fixed-point coordinate structures

## Build System

The project uses **ESP-IDF CMake build system**:

1. Root `CMakeLists.txt` - Sets target and includes ESP-IDF project tools
2. `main/CMakeLists.txt` - Defines components to build (source files, dependencies)

## Dependencies

- **freertos**: Real-time operating system
- **esp_timer**: Timer utilities
- **driver**: GPIO, UART, SPI drivers
- **hal**: Hardware abstraction layer
- **lwip**: TCP/IP stack (for future WiFi integration)

## Build Output

After building, output files are in `build/`:
- `build/heltec-ttnmapper.bin` - Binary image for flashing
- `build/heltec-ttnmapper.elf` - ELF file with debug symbols
- Various object files and intermediate build artifacts

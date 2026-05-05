# Heltec Wireless Tracker - TTNMapper Node

A TTNMapper node implementation for the Heltec Wireless Tracker using ESP-IDF, integrating LoRaWAN connectivity with GPS positioning to map The Things Network coverage.

## Features

- **LoRaWAN OTAA Activation** - Over-The-Air Activation for TTN
- **GPS Integration** - Real-time position tracking via NMEA protocol
- **TTNMapper Protocol** - Encodes GPS data in TTNMapper binary format
- **Dual-core Processing** - GPS and LoRa tasks on separate cores
- **Status LED Feedback** - Visual indicators for device status
- **Multi-region Support** - Configured for EU868, easily adaptable for other regions

## Hardware

- **Board**: Heltec Wireless Tracker (based on ESP32 with integrated LoRa module and GPS)
- **LoRa Chip**: SX1276/SX1278 (depending on variant)
- **GPS Module**: Built-in GNSS receiver (supports GPS, GLONASS, BeiDou)
- **Connectivity**: LoRaWAN, WiFi, Bluetooth

### Pin Configuration

| Component | Pin |
|-----------|-----|
| LoRa NSS | GPIO 18 |
| LoRa MOSI | GPIO 19 |
| LoRa MISO | GPIO 27 |
| LoRa CLK | GPIO 5 |
| LoRa RST | GPIO 14 |
| LoRa DIO0 | GPIO 26 |
| LoRa DIO1 | GPIO 35 |
| GPS RX | GPIO 34 |
| GPS TX | GPIO 12 |
| Status LED | GPIO 25 |

## Prerequisites

1. **ESP-IDF** - Download from https://github.com/espressif/esp-idf (v5.0 or later)
2. **Python 3.7+** - Required by ESP-IDF
3. **TTN Account** - Register at https://console.cloud.thethings.network/
4. **Device Registration** - Register your Heltec Tracker in TTN Console

## Setup Instructions

### 1. Install ESP-IDF

```bash
# Clone ESP-IDF repository
git clone -b v5.1 --recursive https://github.com/espressif/esp-idf.git

# Install tools
cd esp-idf
./install.bat  # Windows
# or ./install.sh for Linux/macOS

# Set up environment
export.bat  # Windows
# or source export.sh for Linux/macOS
```

### 2. Configure TTN Credentials

Edit `main/include/app_config.h` with your TTN credentials:

```c
// Device EUI - Get from TTN Console > Devices > General information
#define TTN_DEV_EUI_0  0x70
// ... other bytes

// Application EUI - Get from TTN Console > Applications > General settings
#define TTN_APP_EUI_0  0x00
// ... other bytes

// Application Key - Get from TTN Console > Applications > Keys
#define TTN_APP_KEY_0  0x00
// ... other bytes
```

**How to find your credentials in TTN Console:**
1. Go to https://console.cloud.thethings.network/
2. Select your Application → Devices → Your Device
3. Copy the hex values for:
   - **DevEUI** (Device identifier)
   - **AppEUI** (Application identifier)
   - **AppKey** (Encryption key)

### 3. Build the Project

```bash
# Navigate to project directory
cd c:\Users\Fabi\Documents\git\Heltec-Tracker

# Configure target (already set to esp32)
idf.py set-target esp32

# Build
idf.py build
```

### 4. Flash to Device

```bash
# Identify COM port (Windows Device Manager or:)
# For Windows:
wmic logicaldisk get name  # to find available drives

# Flash (USB-C cable connected)
idf.py -p COM3 flash  # Replace COM3 with your port

# Monitor serial output
idf.py -p COM3 monitor
```

### 5. Verify in TTN Console

1. Go to TTN Console > Applications > Your App > Devices > Your Device
2. Open the **Live data** tab
3. You should see uplink messages from your Tracker in TTNMapper format

## TTNMapper Integration

### TTNMapper Payload Format

The firmware encodes GPS data in the standard TTNMapper binary format:

```
Bytes 0-3:   Latitude (32-bit fixed-point, 1/10000000 degrees)
Bytes 4-7:   Longitude (32-bit fixed-point, 1/10000000 degrees)
Bytes 8-9:   Altitude (16-bit signed, meters)
Byte 10:     Horizontal accuracy (0-255 meters)
Byte 11:     Number of satellites (0-255)
Total:       12 bytes
```

### Decoding at TTN

Create a decoder function in TTN Console:

```javascript
function Decoder(bytes, port) {
  var latitude = ((bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3]) / 10000000;
  var longitude = ((bytes[4] << 24) | (bytes[5] << 16) | (bytes[6] << 8) | bytes[7]) / 10000000;
  var altitude = ((bytes[8] << 8) | bytes[9]);
  if (altitude > 32767) altitude -= 65536;
  var accuracy = bytes[10];
  var satellites = bytes[11];
  
  return {
    latitude: latitude,
    longitude: longitude,
    altitude: altitude,
    accuracy: accuracy,
    satellites: satellites
  };
}
```

## LED Status Indicators

| Pattern | Meaning |
|---------|---------|
| 1 blink | GPS fix acquired |
| 3 blinks | LoRaWAN join successful |
| 5 quick blinks | Error (join failed) |
| 2 blinks | Data transmission in progress |

## Configuration Options

Edit `main/include/app_config.h` to customize:

- `LORA_FREQ` - LoRa frequency (868000000 for EU, 902000000 for US)
- `LORA_SF` - Spreading factor (7-12, higher = longer range, slower speed)
- `GPS_UPDATE_INTERVAL` - GPS read interval in seconds
- `LORA_SEND_INTERVAL` - Transmission interval in seconds

## Troubleshooting

### Device won't connect to TTN

1. Verify credentials are correct in `app_config.h`
2. Check antenna connection
3. Verify frequency matches your region
4. Try moving closer to a gateway

### No GPS fix

1. GPS typically takes 30-60 seconds for first fix
2. Ensure clear line of sight to sky
3. Check GPS RX/TX pins are correct

### Compilation errors

1. Ensure ESP-IDF environment is properly sourced
2. Run `idf.py fullclean` before rebuilding
3. Check that you have the latest ESP-IDF version

## Next Steps

1. **Set up WiFi integration** - Connect to WiFi for syncing GPS time
2. **Add HTTPS endpoints** - Send data to custom server
3. **Implement downlink messages** - Receive commands from TTN
4. **Battery optimization** - Implement sleep modes for longer battery life
5. **Web dashboard** - Create a mapping interface using TTN data

## References

- [TTN Documentation](https://www.thethingsnetwork.org/docs/)
- [Heltec Wireless Tracker](https://heltec.org/project/wireless-tracker/)
- [TTNMapper](https://ttnmapper.org/)
- [ESP-IDF Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/)
- [LoRaWAN Specification](https://lora-alliance.org/)

## License

This project is provided as-is for educational and community purposes.

## Support

For issues or questions:
1. Check the TTN Community Forum
2. Review Heltec's GitHub repositories
3. Consult ESP-IDF documentation

# Quick Start Guide

## 1. Prerequisites
- ✅ ESP-IDF installed and environment sourced
- ✅ USB-C cable to connect Heltec Tracker
- ✅ TTN account with device registered
- ✅ Python 3.7+

## 2. Configure TTN Credentials (5 minutes)

1. Get credentials from TTN Console:
   - Go to https://console.cloud.thethings.network
   - Select your Application → Devices → Your Device
   - Copy **DevEUI**, **AppEUI**, **AppKey**

2. Edit `main/include/app_config.h`:
   ```c
   #define TTN_DEV_EUI_0  0x70  // Your first byte
   #define TTN_DEV_EUI_1  0xB3  // Your second byte
   // ... etc
   ```

   See [TTN_SETUP.md](TTN_SETUP.md) for detailed instructions.

## 3. Build Project

```bash
# Navigate to project
cd c:\Users\Fabi\Documents\git\Heltec-Tracker

# Configure ESP-IDF target
idf.py set-target esp32

# Build firmware
idf.py build
```

**Expected output:**
```
[100%] Built target heltec-ttnmapper
```

## 4. Connect and Flash

1. Plug in Heltec Tracker via USB-C
2. Identify COM port (typically COM3 on Windows)
3. Flash firmware:

```bash
idf.py -p COM3 flash
```

## 5. Monitor Serial Output

```bash
idf.py -p COM3 monitor
```

**Look for:**
```
I (XXX) TTNMAPPER: Attempting LoRaWAN join...
I (XXXX) TTNMAPPER: Successfully joined LoRaWAN network
I (XXXXX) TTNMAPPER: GPS Fix: Lat=52.370216, Lon=4.895168, Alt=12.5, Sats=8
I (XXXXXX) TTNMAPPER: Sending position data
```

**Press Ctrl+]** to exit monitor.

## 6. Verify in TTN Console

1. Go to https://console.cloud.thethings.network
2. Select Application → Devices → Your Device
3. Open **Live data** tab
4. You should see uplink messages with GPS coordinates

## Common Issues

### Build fails with "IDF_PATH not found"
- Ensure ESP-IDF environment is sourced:
  ```bash
  # Windows
  C:\path\to\esp-idf\export.bat
  
  # Linux/macOS
  source /path/to/esp-idf/export.sh
  ```

### Flash fails with "Failed to connect to COM3"
- Device not recognized: Try different USB cable
- Wrong COM port: Check Device Manager
- Driver issue: Install CH340 USB driver

### No TTN uplinks appearing
- Device not joining: Check credentials are correct
- Check antenna connection
- Verify a TTN gateway is nearby: https://www.thethingsnetwork.org/map
- Try moving device to different location

### GPS not getting fix
- Needs 30-60 seconds for cold start
- Move to location with clear sky view
- Ensure GPS antenna is connected (inside the case)

## Next Steps

1. **Monitor coverage**: Visit https://ttnmapper.org to see coverage map
2. **Adjust settings**: Edit timing in `app_config.h`
3. **Add features**: Implement downlink handlers
4. **Optimize power**: Add sleep modes for battery operation

## Full Documentation

- [README.md](README.md) - Complete setup guide
- [ARCHITECTURE.md](ARCHITECTURE.md) - System design and data flow
- [PROJECT_STRUCTURE.md](PROJECT_STRUCTURE.md) - Code organization
- [TTN_SETUP.md](TTN_SETUP.md) - Detailed TTN configuration

## Support Resources

- **TTN Community**: https://www.thethingsnetwork.org/forum/
- **TTN Documentation**: https://www.thethingsnetwork.org/docs/
- **Heltec GitHub**: https://github.com/HelTecAutomation
- **ESP-IDF Docs**: https://docs.espressif.com/projects/esp-idf/
- **TTNMapper**: https://ttnmapper.org/

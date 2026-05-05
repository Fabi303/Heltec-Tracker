# Build Commands

This file documents common build and deployment commands for the Heltec TTNMapper project.

## Build Commands

### Full Clean Build
```bash
idf.py fullclean
idf.py build
```

### Rebuild (faster)
```bash
idf.py build
```

### Build Only (no linking)
```bash
idf.py build app
```

## Flash Commands

### Flash firmware
```bash
# Auto-detect port
idf.py flash

# Specific port
idf.py -p COM3 flash

# With baud rate
idf.py -p COM3 -b 921600 flash
```

### Flash only app partition (after OTA setup)
```bash
idf.py -p COM3 flash app
```

### Erase entire flash
```bash
idf.py -p COM3 erase_flash
```

## Monitor Commands

### Monitor serial output (115200 baud)
```bash
idf.py -p COM3 monitor
```

### Monitor with log filtering
```bash
idf.py -p COM3 monitor --print-filter=I
```

### Monitor with timestamps
```bash
idf.py -p COM3 monitor
# Then press 't' during monitoring to toggle timestamps
```

## Combined Commands

### Clean build and flash
```bash
idf.py fullclean build -p COM3 flash
```

### Build, flash, and monitor
```bash
idf.py build -p COM3 flash monitor
```

### Full cycle
```bash
idf.py fullclean build -p COM3 erase_flash flash monitor
```

## Debug Information

### Size analysis
```bash
idf.py size
```

### Memory analysis
```bash
idf.py size-files
```

### Partition table info
```bash
idf.py partition_table
```

## Configuration

### Interactive menu config
```bash
idf.py menuconfig
```

### Set target
```bash
idf.py set-target esp32
```

### View build settings
```bash
idf.py info
```

## Troubleshooting

### Reset device during flash
```bash
# Hold BOOT button, then press EN, release BOOT
# Then run flash command
```

### Verbose output
```bash
idf.py -v build
idf.py -v flash
```

### Check COM port
```bash
# Windows
wmic logicaldisk get name

# Linux
ls -la /dev/tty*

# macOS
ls -la /dev/cu.*
```

### Serial monitor at different baud rate
```bash
idf.py -p COM3 monitor -b 9600
```

## Batch Scripts (Windows)

### build_and_flash.bat
```batch
@echo off
set PORT=COM3
set BAUD=921600

echo Building...
idf.py build
if errorlevel 1 goto error

echo Flashing...
idf.py -p %PORT% -b %BAUD% flash
if errorlevel 1 goto error

echo Monitoring...
idf.py -p %PORT% monitor

goto end

:error
echo Build or flash failed!
pause
exit /b 1

:end
pause
```

## Pre-flight Checklist

- [ ] TTN credentials configured in `app_config.h`
- [ ] Correct frequency for your region (868 MHz for EU, 902 for US)
- [ ] Antenna connected
- [ ] USB cable connected
- [ ] Correct COM port identified
- [ ] No other software using the COM port
- [ ] Latest ESP-IDF version installed

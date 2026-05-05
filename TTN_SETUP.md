# TTN Credentials Setup Guide

This guide helps you obtain and configure your The Things Network (TTN) credentials.

## Step 1: Create a TTN Account

1. Go to [TTN Console](https://console.cloud.thethings.network/)
2. Click "Sign Up" and create an account
3. Verify your email address

## Step 2: Create an Application

1. In TTN Console, click **Applications** (left sidebar)
2. Click **+ Create application**
3. Fill in:
   - **Application ID**: `ttnmapper-tracker` (or your choice)
   - **Application name**: Something descriptive
   - **Description**: Optional
4. Click **Create application**

## Step 3: Register Your Device

1. Go to your Application > **Devices**
2. Click **+ Register device**
3. Fill in:
   - **Device ID**: `heltec-tracker-01` (or your choice)
   - **DevEUI**: Click the "🎲" icon to auto-generate (or set manually)
   - **AppEUI**: Will be set automatically
   - **AppKey**: Click the "🎲" icon to auto-generate
4. Click **Register device**

## Step 4: Copy Your Credentials

From the **General information** tab, copy these values:

### Device EUI (8 bytes)
- Format: `70 B3 D5 7E D0 05 CF 9E` (example)
- Click on the value to reveal full hex string

### Application EUI (8 bytes)
- Format: `00 00 00 00 00 00 00 00` (typical for new apps)
- From the General information page

### Application Key (16 bytes)
- Format: `00 11 22 33 44 55 66 77 88 99 AA BB CC DD EE FF` (example)
- Keep this SECRET!

## Step 5: Configure Your Device

Edit `main/include/app_config.h`:

```c
// Copy DevEUI hex values (in order, MSB format)
#define TTN_DEV_EUI_0       0x70  // First byte
#define TTN_DEV_EUI_1       0xB3
#define TTN_DEV_EUI_2       0xD5
#define TTN_DEV_EUI_3       0x7E
#define TTN_DEV_EUI_4       0xD0
#define TTN_DEV_EUI_5       0x05
#define TTN_DEV_EUI_6       0xCF
#define TTN_DEV_EUI_7       0x9E  // Last byte

// Copy AppEUI hex values (typically all zeros for new apps)
#define TTN_APP_EUI_0       0x00
#define TTN_APP_EUI_1       0x00
#define TTN_APP_EUI_2       0x00
#define TTN_APP_EUI_3       0x00
#define TTN_APP_EUI_4       0x00
#define TTN_APP_EUI_5       0x00
#define TTN_APP_EUI_6       0x00
#define TTN_APP_EUI_7       0x00

// Copy AppKey hex values (16 bytes)
#define TTN_APP_KEY_0       0x00
#define TTN_APP_KEY_1       0x11
#define TTN_APP_KEY_2       0x22
// ... continue for all 16 bytes
#define TTN_APP_KEY_15      0xFF
```

## Step 6: Verify Communication

1. Flash the firmware to your Heltec Tracker
2. Monitor the serial output: `idf.py -p COM3 monitor`
3. Look for "Successfully joined LoRaWAN network" message
4. In TTN Console > **Devices** > **Your Device** > **Live data** tab
5. You should see uplink messages appearing

## Frequency Plan Configuration

If you're in a different region, update `LORA_FREQ` in `app_config.h`:

| Region | Frequency | Band |
|--------|-----------|------|
| Europe | 868000000 | EU868 |
| North America | 902000000 | US915 |
| Australia | 915000000 | AU915 |
| Asia (most) | 920000000 | AS920 |

## Security Notes

- **AppKey is SECRET**: Never share it publicly or commit to version control
- **Store credentials securely**: Consider using NVS (Non-Volatile Storage) instead of hardcoding
- **OTAA (Over-The-Air Activation)** is more secure than ABP (Activation By Personalization)

## Example TTN Console Display

Your **Device overview** should show:
- **Status**: Connected ✓
- **Last activity**: Recent timestamp
- **Live data**: Incoming messages from your tracker

## Troubleshooting

### Join Request Not Received
- Check antenna connection
- Verify frequency is correct for your region
- Ensure at least one TTN gateway is nearby
- Check gateway is active in TTN Console

### Wrong Credentials
- Double-check hex values are copied exactly
- Ensure MSB (Most Significant Byte) format
- Verify AppKey matches what TTN shows

### No Uplinks After Join
- Check LoRa transmission is working
- Verify payload format is correct
- Check TTN application uplink integrations aren't blocking

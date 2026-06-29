# Dosys ESP32 Hardware

Firmware PlatformIO para el ESP32 fisico de Dosys.

## Arquitectura

`ESP32 -> HiveMQ Cloud MQTT -> Edge Service -> Backend REST API -> PostgreSQL/Supabase`

El ESP32 no llama al Backend REST directamente. Solo publica y recibe por MQTT.

## Hardware

### I2C

- RTC DS3231 SDA -> GPIO21
- RTC DS3231 SCL -> GPIO22
- SHT3X SDA -> GPIO21
- SHT3X SCL -> GPIO22

### LEDs

- LED 1 -> GPIO32
- LED 2 -> GPIO33
- LED 3 -> GPIO25
- LED 4 -> GPIO26
- LED 5 -> GPIO27

### DFPlayer Mini

- DFPlayer TX -> ESP32 GPIO16 RX2
- DFPlayer RX -> ESP32 GPIO17 TX2
- DFPlayer VCC -> 5V
- DFPlayer GND -> GND
- Speaker directo:
  - DFPlayer SPK_1 -> parlante +
  - DFPlayer SPK_2 -> parlante -

No usar PAM8403. No conectar ningun terminal del speaker a GND.

### Switch fisico

- Switch en GPIO15 / P15
- `INPUT_PULLUP`
- Un lado del switch a GPIO15 y el otro lado a GND
- Sin presionar = HIGH
- Presionado = LOW

GPIO15 es pin de arranque/strapping. No debe mantenerse presionado al encender o resetear.

### microSD

- FAT32
- Archivo: `/mp3/0001.mp3`
- Reproduccion: `dfPlayer.playMp3Folder(1)`

## Secrets

1. Copia `src/config/Secrets.example.h` a `src/config/Secrets.h`.
2. Completa SSID, password y credenciales MQTT localmente.
3. No commitees `Secrets.h`.

Nota: el ESP32 classic solo soporta WiFi 2.4 GHz. Preferir `MOR 3.1` con WPA/WPA2. `MOR_5G` puede fallar si es 5 GHz o solo WPA3.

## Build

```powershell
platformio run
platformio run --target upload
platformio device monitor -b 115200
platformio test -e test --without-uploading --without-testing
```

Si tu instalacion usa `pio`:

```powershell
pio run
pio run --target upload
pio device monitor -b 115200
```

## MQTT

Publica:

- `dosys/devices/1/environment`
- `dosys/devices/1/heartbeat`
- `dosys/devices/1/intake`
- `dosys/devices/1/stock`
- `dosys/devices/1/config/request`

Suscribe:

- `dosys/devices/1/config/response`
- `dosys/devices/1/commands`

TLS usa `WiFiClientSecure`. Para prototipo se usa `setInsecure()`. En produccion se debe usar certificado CA.

## Comandos desde Edge

Usa el Edge desplegado:

`https://dosys-edge-149855215912.us-central1.run.app`

### Audio test

```powershell
Invoke-RestMethod -Method Post "https://dosys-edge-149855215912.us-central1.run.app/edge/v1/devices/1/commands/audio-test"
```

### LED test

```powershell
Invoke-RestMethod -Method Post "https://dosys-edge-149855215912.us-central1.run.app/edge/v1/devices/1/commands/led-test"
```

### Status request

```powershell
Invoke-RestMethod -Method Post "https://dosys-edge-149855215912.us-central1.run.app/edge/v1/devices/1/commands/status-request"
```

### Config sync

```powershell
Invoke-RestMethod -Method Post "https://dosys-edge-149855215912.us-central1.run.app/edge/v1/devices/1/commands/config-sync"
```

## Verificacion serial

El monitor serial muestra estado de:

- WiFi
- MQTT
- RTC
- SHT3X
- DFPlayer
- Switch
- Config runtime

# IceTrack Embedded App

Firmware del dispositivo de monitoreo IceTrack para ESP32 DevKit V1, construido sobre el
[Modest IoT Nano Framework](https://github.com/modest-iot/modest-iot-nano-framework). Mide la
temperatura y la humedad del equipo de refrigeración, el nivel de luz (contexto de puerta) y
la presencia; envía una lectura cada 10 s al **IceTrack Edge Service** por la red local y
muestra con el LED RGB y el zumbador el estado que el edge le devuelve.

El mismo código corre en el simulador **Wokwi** y en el **dispositivo físico**; solo cambia
`Provisioning.h`.

## Arquitectura

```
Tarea sampler (framework)                       Tarea de red (framework)
-------------------------                       ------------------------
DhtSensor ─┐                                    EdgeUplink
LightLevelSensor ─┤  IceTrackDevice  ──cola──►    búfer RAM (360 lecturas)
PassiveInfraredSensor ─┤  (Device)  ─cola alta─►  reintentos 1 s…60 s + jitter
MaintenanceButton ─┘      │                       EdgeGatewayClient ── HTTP(S) ──► Edge Service
                          ▼                               │
                    StatusSignaler ◄── enqueueCommand ────┘  (directivas, enlace, botón)
                    StatusStrip + SignalBuzzer
```

- Las lecturas viajan por la cola normal del framework; la pulsación larga, por la cola de
  alta prioridad, y se envía al instante.
- Solo la tarea sampler toca la tira RGB y el zumbador: las directivas del edge vuelven como
  comandos (`DeviceCommands.h`).
- El cuerpo HTTP contiene únicamente los campos del contrato del edge (rechaza campos
  extra) y se autentica con `X-Device-Key`.

| Archivo | Responsabilidad |
| --- | --- |
| `sketch.ino` | Punto de entrada. |
| `AppConfig.h` | Pines, tiempos y rangos físicos. |
| `Provisioning.example.h` | Plantilla de Wi-Fi, URL del edge, identidad y destino (Wokwi o físico). |
| `IceTrackDevice.*` | Mediador `Device`: sensores, armado de lecturas, botón y comandos. |
| `LightLevelSensor.*`, `MaintenanceButton.*` | Sensores propios sobre `Sensor` del framework. |
| `StatusSignaler.*` | Tira RGB y zumbador: normal, excursión, mantenimiento, sin enlace, prueba. |
| `StatusStrip.*`, `SignalBuzzer.*` | Actuadores de la tira WS2812 y del buzzer activo o pasivo. |
| `StatusDisplay.*` | LCD 16x2: lectura (temperatura, humedad, luz) y estado en texto. |
| `EdgeUplink.*` | Búfer en RAM, reintentos con espera creciente y entrega de directivas. |
| `EdgeGatewayClient.*`, `EdgeResponse.h` | Cliente HTTP/HTTPS del edge. |
| `IceTrackTelemetry.h` | Contrato de la lectura y del evento del botón. |
| `diagram.json`, `wokwi.toml`, `libraries.txt` | Proyecto Wokwi. |
| `tools/build.ps1` | Compilación (y carga) con `arduino-cli`. |

## Hardware y cableado

Módulos LAFVIN conectados a los puertos S‑V‑G de la **LAFVIN ESP32 Expansion Board**:

| Módulo | Puerto | Señalización / nota |
| --- | --- | --- |
| DHT11 (Wokwi: DHT22) | IO15 | |
| Sensor de luz | IO34 | Entrada ADC1; sigue leyendo con el Wi-Fi activo. |
| PIR | IO33 | |
| Botón | IO32 | |
| Tira RGB WS2812 | IO26 | Verde normal, rojo intermitente excursión, ámbar sin enlace (y al arrancar hasta la primera lectura aceptada), azul mantenimiento (también sin enlace). |
| Buzzer (activo) | IO25 | El receptor IR pegado al buzzer queda sin conectar. |
| LCD 1602 I2C | Cualquiera de los dos **I2C** (SDA GPIO 21, SCL GPIO 22) | Dirección `0x27` (`LCD_I2C_ADDRESS`); contraste con el potenciómetro trasero. |

Polaridades y tipo de buzzer (en `AppConfig.h`, se ajustan solos según `SIMULATION`):

| Constante | Wokwi | LAFVIN | Cómo comprobarlo |
| --- | --- | --- | --- |
| `BUTTON_ACTIVE_LOW` | `true` | `false` | Una pulsación de 3 s debe dar un solo `[Button] Long press`. |
| `LIGHT_FALLS_WITH_LIGHT` | `true` | `false` | Tapar el sensor debe dar `light` cercano a 0 % en `[Reading]`. |
| `BUZZER_IS_ACTIVE` | `false` | `true` | Con `false` un buzzer activo suena áspero. |

Los puertos de la placa entregan **5 V**. El PIR entrega 3,3 V en su salida, pero el DHT11,
el botón y el sensor de luz pueden llevar hasta 5 V al GPIO a través de su resistencia de
10 kΩ. El kit funciona así, pero queda fuera de la especificación del ESP32. Con 5 V el ADC
del sensor de luz se satura con mucha luz, lo que no afecta a la detección de puerta.
La tira usa un brillo de 40/255 para no forzar el regulador de 5 V.

### Pantalla LCD

```
  5.0C 60% L  4%      temperatura, humedad y nivel de luz ("SENSOR?" si el DHT falla)
NORMAL                NORMAL, EXCURSION, EXCURSION SILENC, MANTENIMIENTO, MANT. SIN ENLACE,
                      SIN ENLACE, CONECTANDO EDGE, PRUEBA SENAL
```

Al arrancar muestra `IceTrack v<versión>` y `Conectando...`, y luego `CONECTANDO EDGE` hasta que el
edge acepta la primera lectura: el dispositivo solo cuenta como conectado mientras sus datos llegan al edge. Solo se escribe por I2C cuando el
texto cambia. Sin LCD, pon `LCD_ENABLED = false` en `AppConfig.h`.

## Requisitos

- `arduino-cli` con el core `esp32:esp32` 3.x.
- El repositorio `modest-iot-nano-framework` en la carpeta hermana
  (`..\modest-iot-nano-framework`). Se compila contra sus fuentes porque la versión 1.3.0
  publicada no lee el DHT22 de Wokwi.
- Las librerías `MQTT` (dependencia del framework) y `Adafruit NeoPixel`:
  `arduino-cli lib install MQTT "Adafruit NeoPixel"`.
- El [IceTrack Edge Service](../../Python/icetrack-edge-service) en ejecución.

## Compilar

```powershell
.\tools\build.ps1                    # crea Provisioning.h la primera vez y compila en build\
.\tools\build.ps1 -Upload -Port COM5 # compila y carga en el ESP32 físico
```

## Simular en Wokwi (VS Code) con el edge publicado por un túnel de Cloudflare

1. Inicia el edge en tu PC:
   ```powershell
   cd C:\Space\Codigos\Python\icetrack-edge-service
   .\.venv\Scripts\python.exe app.py
   ```
2. Publica el edge con un túnel rápido de Cloudflare:
   ```powershell
   cloudflared tunnel --url http://localhost:5000
   ```
   Copia la URL `https://<nombre>.trycloudflare.com` que imprime (cambia en cada ejecución).
3. Edita `Provisioning.h`:
   ```cpp
   constexpr bool SIMULATION = true;
   constexpr const char* WIFI_SSID = "Wokwi-GUEST";
   constexpr const char* WIFI_PASSWORD = "";
   constexpr const char* EDGE_BASE_URL = "https://<nombre>.trycloudflare.com";
   ```
4. Compila con `.\tools\build.ps1`.
5. En VS Code, con la extensión **Wokwi Simulator** y su licencia activada, abre esta
   carpeta y ejecuta **Wokwi: Start Simulator** (`F1`). La extensión carga
   `build\IceTrack.ino.merged.bin` según `wokwi.toml`.

`Wokwi-GUEST` sale a internet, así que el túnel no requiere el gateway privado de Wokwi. La
conexión HTTPS cifra el tráfico pero no fija el certificado; para producción el ESP32 habla
HTTP solo dentro de la LAN del local.

### Simular en wokwi.com sin la librería publicada

El script arma una carpeta plana con el firmware y **solo** los archivos del framework que
este usa (32 de `src/`, seguidos por sus `#include`), tomados del repositorio local:

1. Con el túnel activo, pon su URL en `Provisioning.h` (pasos 1 a 3 de la sección anterior).
2. Ejecuta `.\tools\wokwi-web.ps1`. Crea `wokwi-web\` con los archivos de la app, los del
   framework, `diagram.json` y un `libraries.txt` que solo pide `Adafruit NeoPixel`.
3. En wokwi.com crea un proyecto **ESP32**, borra su `sketch.ino` y `diagram.json` de
   ejemplo y arrastra todos los archivos de `wokwi-web\` al editor.
4. Pulsa **Start**.

Los `#include <Archivo.h>` del framework se reescriben como `#include "Archivo.h"`, así
Wokwi compila las copias locales en vez de buscar la librería. Vuelve a ejecutar el script
cada vez que cambies el firmware, el framework o la URL del túnel.

### Interacción en el simulador

| Acción | Cómo |
| --- | --- |
| Cambiar temperatura / humedad | Clic en el DHT22 y mover los controles. |
| Abrir la puerta | Clic en el sensor de luz y subir la luz a ~1000 lux (cerrada: 10 lux). |
| Presencia | Clic en el PIR → *Simulate motion*. |
| Pulsación larga | Mantener el botón verde 3 s. |

## Dispositivo físico con el edge en tu PC

1. En `.env.development` del edge cambia `HOST=0.0.0.0` y permite el puerto 5000 en el
   firewall de Windows (red privada).
2. Edita `Provisioning.h`:
   ```cpp
   constexpr bool SIMULATION = false;                  // lee el DHT11
   constexpr const char* WIFI_SSID = "<tu red 2,4 GHz>";
   constexpr const char* WIFI_PASSWORD = "<clave>";
   constexpr const char* EDGE_BASE_URL = "http://<IP LAN de tu PC>:5000";
   ```
3. `.\tools\build.ps1 -Upload -Port COMx` y abre el monitor serie a 115200 baudios.

## Cargar con el Arduino IDE

El IDE exige que el `.ino` se llame como su carpeta, y la librería publicada (1.3.0) no sirve
para el DHT22 de Wokwi, así que se usa una carpeta autosuficiente con el firmware y los
archivos del framework que necesita:

1. **Core ESP32:** en *Archivo → Preferencias → URLs adicionales de gestor de tarjetas* agrega
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`; en el *Gestor de
   tarjetas* instala **esp32 de Espressif Systems**, versión **3.x**.
2. **Librería:** en el *Gestor de librerías* instala **Adafruit NeoPixel**. No hace falta
   instalar Modest-IoT-Nano-Framework.
3. **Aprovisionamiento:** edita `Provisioning.h` en esta carpeta (`SIMULATION = false`, Wi-Fi,
   `EDGE_BASE_URL` y la clave `it_dev_...`).
4. **Generar la carpeta:** `.\tools\wokwi-web.ps1 -ArduinoIde` crea `arduino-ide\IceTrack\`.
5. **Abrir:** en el IDE, *Archivo → Abrir* → `arduino-ide\IceTrack\IceTrack.ino`.
6. **Placa y puerto:** *Herramientas → Placa → esp32 → DOIT ESP32 DEVKIT V1* y el puerto COM
   del ESP32 (si no aparece, instala el driver CH340 o CP210x según el chip USB de la placa).
7. **Subir** y abrir el *Monitor serie* a **115200** baudios.

Los cambios se hacen siempre en los archivos de este repositorio, no en `arduino-ide\`: el
script borra y regenera esa carpeta cada vez. Si la carga se queda en `Connecting....`,
mantén pulsado el botón **BOOT** del ESP32 hasta que empiece a escribir.

## Calibrar el umbral de puerta

La puerta se detecta cuando el nivel de luz supera un umbral. Cada sensor de luz responde
distinto, así que el umbral se mide con el dispositivo instalado:

1. En `AppConfig.h` pon `LIGHT_CALIBRATION_MODE = true`, compila y carga el firmware.
2. Abre el monitor serie a 115200 baudios. Cada segundo con cambios aparece
   `[Light] raw=<ADC 0-4095> level=<0-100> %`.
3. Con el dispositivo dentro del equipo y la **puerta cerrada**, anota el `level` más alto que
   veas durante un minuto.
4. Con la **puerta abierta** y la luz habitual del local, anota el `level` más bajo.
5. Elige un umbral entre ambos, más cerca del valor con la puerta cerrada. Por ejemplo, con
   cerrada en 4 % y abierta en 55 %, un umbral de 20 % deja margen para variaciones de luz.
   Si los dos valores quedan muy juntos, revisa `LIGHT_FALLS_WITH_LIGHT` y la orientación del
   sensor hacia el interior del equipo.
6. Aplica el umbral:
   - **Edge sin nube (desarrollo):** `EDGE_SEED_DOOR_LIGHT_THRESHOLD_PERCENT=<umbral>` en el
     `.env.development` del edge y reinicia el servicio.
   - **Con la plataforma:** `door_open_light_threshold_percent` en la política de alertas del
     equipo (`PUT /api/v1/alert-policies`); el edge lo descarga en su siguiente sincronización.
7. Vuelve a poner `LIGHT_CALIBRATION_MODE = false` y carga el firmware de nuevo.

Con los puertos de 5 V de la placa de expansión el ADC llega a 4095 (100 %) con mucha luz; no
afecta a la calibración, porque solo importa separar el interior oscuro de la puerta abierta.

## Escenarios de prueba

El edge sembrado en desarrollo usa el rango 2–8 °C y 2 minutos de excursión sostenida. Los
comandos del técnico usan el grant de desarrollo `local-development-technician-grant`:

```powershell
$h = @{ "X-Edge-Grant" = "local-development-technician-grant" }
$edge = "http://localhost:5000"
```

| Historia | Paso | Resultado esperado |
| --- | --- | --- |
| US-26 esc. 1 | Arrancar con el edge disponible. | `[Uplink] 201 reading #n accepted` cada 10 s; LED verde. |
| US-26 esc. 2 / US-39 esc. 2 | Detener el edge (o el túnel). | Reintentos `retry in 1000…10000 ms`; tras 2 fallos (unos 7 s) LED **ámbar**. Al reanudar el edge se nota en 10 s como máximo, el búfer se vacía en orden y vuelve el verde. A los 30 s el edge avisa `DEVICE_LINK_LOST` a la nube. |
| US-26 esc. 3 / US-51 esc. 1 | Mantener el botón 3 s. | Envío inmediato, `ACTIVATED`, LED **azul**, dos pitidos. |
| US-51 esc. 3 | Mantener el botón 3 s otra vez. | `DEACTIVATED`, un pitido, vuelve el estado real. |
| US-51 esc. 4 | Botón con el edge detenido. | Pitido corto al detectar la pulsación, dos pitidos y LED **azul** (`MANT. SIN ENLACE`): el mantenimiento empieza en el dispositivo y la pulsación se entrega al edge cuando vuelve el enlace. Otra pulsación antes lo cancela. Si el edge la rechaza por el límite diario, tres pitidos cortos. |
| US-51 esc. 6 | Cuarta activación en 24 h. | `REJECTED_DAILY_LIMIT`, tres pitidos cortos. |
| US-39 esc. 1 | DHT22 a 12 °C durante 2 min. | LED **rojo intermitente** y zumbador. |
| US-51 esc. 5 | Con ventana del botón activa, DHT22 a 14 °C. | El edge cancela la ventana y abre la excursión al instante. |
| US-49 esc. 1 | `Invoke-RestMethod -Method Post "$edge/edge/api/v1/buzzer/mute" -Headers $h -ContentType application/json -Body '{"deviceId":"ESP32-ICE-001","commandUid":"m-1","muted":true}'` | En la siguiente lectura el zumbador calla; el LED sigue rojo. |
| US-49 esc. 2 | `... "$edge/edge/api/v1/signal-tests" ... -Body '{"deviceId":"ESP32-ICE-001","commandUid":"t-1"}'` | Secuencia de colores con pitidos y vuelta al estado real. |
| US-39 esc. 3 | `... "$edge/edge/api/v1/maintenance" ... -Body '{"deviceId":"ESP32-ICE-001","commandUid":"a-1","active":true}'` | LED azul, zumbador en silencio. |
| US-52 | Sensor de luz a 1000 lux más de 3 min, luego 10 lux. | El edge registra `DOOR_OPENED`, `DOOR_OPEN_LIMIT_EXCEEDED` y `DOOR_CLOSED` con duración. |
| US-53 | *Simulate motion* con la puerta abierta. | La lectura lleva `presence: true` y el episodio de puerta registra presencia. |
| US-55 | DHT22 a 60 °C (fuera de 0–50 °C). | `valid=0`; tras 3 lecturas el edge abre `SENSOR_FAULT` y no evalúa umbrales; al volver al rango, se resuelve. |
| US-40 | `Invoke-RestMethod "$edge/edge/api/v1/devices/status" -Headers $h` | Última lectura, excursión, pendientes, versión de configuración y mantenimiento. |

## Limitaciones conocidas

- **wokwi.com** usa la librería publicada: hasta que salga una versión posterior a la 1.3.0
  del framework, simula con Wokwi para VS Code.
- `capturedAt` se envía en 0: el edge sella la hora de recepción. El búfer en RAM conserva el
  orden, pero las lecturas reenviadas tras un corte llevan la hora en que llegaron.
- Si el DHT nunca entrega un valor plausible desde el arranque, el dispositivo no envía
  lecturas (el edge exige una temperatura numérica entre 0 y 50 °C).
- El firmware ocupa ~87 % de la partición de aplicación por defecto; si crece, usa un
  esquema de particiones con más espacio para la app.

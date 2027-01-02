# GARDEN.INO
## :house_with_garden: Garden Wifi with Home Assistant and NodeMCU

**Optimized for NodeMCU 1.0 (ESP-12E Module)**

<center>

![logo](https://github.com/fortalbrz/gardenino/blob/main/img/logo_animated.gif?raw=true)

</center>

I made this project to make use of an old 8 channels relay module with a low cost NodeMCU module... :smiley:
The goal is to control the garden watering, some decorative led lights, a couple of light flood, etc
using [Home Assistant](https://home-assistant.io) with *MQTT* protocol (e.g., *mosquitto broker*).

 - **Video**: **[YouTube](https://youtu.be/8qxTY6HyU3Y)** [pt]
 - **Source code**: **https://github.com/fortalbrz/gardenino**

<center>

![figure1](https://github.com/fortalbrz/gardenino/blob/main/img/figure_01.png?raw=true)

![figure2](https://github.com/fortalbrz/gardenino/blob/main/img/figure_02.png?raw=true)

![figure3](https://github.com/fortalbrz/gardenino/blob/main/img/figure_03.png?raw=true)

![figure4](https://github.com/fortalbrz/gardenino/blob/main/img/figure_04.png?raw=true)

</center>

## Contents

- [Features](#features)
- [How it works](#how-it-works)
- [Materials](#materials)
- [Circuit wiring](#circuit-wiring)
- [Configuration](#configuration)
- [Flashing the code](#flashing-the-code)
- [Testing the wiring](#testing-the-wiring)
- [Home Assistant](#home-assistant)
  - [How the entities work](#how-the-entities-work)
  - [mqtt.yaml options](#mqttyaml-options)
  - [Full mqtt.yaml](#full-mqttyaml)
  - [Adding the free relays](#adding-the-free-relays)
- [MQTT reference](#mqtt-reference)
- [Usage examples](#usage-examples)
- [Troubleshooting](#troubleshooting)
- [Upgrading from RC01](#upgrading-from-rc01)
- [Development](#development)

## Features

| feature | what it does | optional? |
|---|---|---|
| **8 relays** | the watering valve plus 7 smart switches (lights, pumps, *etc*), each one controlled by MQTT | wire only the channels you need |
| **[Soil moisture sensor](#soil-moisture-sensor)** | reports the soil moisture and refuses to start watering when the soil is wet | `USE_MOISTURE_SENSOR`, or the `sensor off` command |
| **[Watering watchdog](#watering-watchdog)** :potable_water: | closes the valve after 5 minutes, even if Wi-fi, the broker or Home Assistant are down | `USE_WATERING_WATCHDOG`, or the `watchdog off` command |
| **[Home Assistant](#home-assistant)** | ready to use entities (switches and sensors) | any MQTT client works |
| **[Availability](#availability)** | Home Assistant shows the device as *unavailable* when it is offline | |
| **[Automatic reconnection](#network-outages)** | recovers from Wi-fi and broker outages without a restart | |
| **[Persistent options](#persistent-options)** | `sensor on/off` and `watchdog on/off` survive a power loss | |
| **[Heartbeat LED](#heartbeat-led)** | blinks the NodeMCU led while the firmware is running | `USE_BUILTIN_BLINKING_LED` (replaces relay #8) |
| **[Wiring test](#testing-the-wiring)** | tests relays and sensor from the serial monitor, without network | `WIRING_TEST_MODE` |

Schedules are not part of the firmware: use Home Assistant automations
([examples below](#water-every-morning)).

## How it works

![mqtt diagram](https://github.com/fortalbrz/gardenino/blob/main/img/schema.png?raw=true)

The NodeMCU receives commands on one MQTT topic and publishes its state, as json, on another one.

### Soil moisture sensor

The sensor gives a raw reading that **grows as the soil dries**. It is published as `cond`, and also as a
percentage (`moisture`) and a description (`soil`):

| raw reading (`cond`) | `soil` | `moisture` | can start watering? |
|---|---|---|---|
| 0 to 449 | `wet` | 100% to 56% | no |
| 450 to 750 | `ok` | 56% to 26% | yes |
| 751 to 1023 | `dry` | 26% to 0% | yes |

The soil is checked **when the watering starts**: if it is wet the valve stays closed, and the switch goes back
to *off* in Home Assistant. A watering in progress is not interrupted when the soil gets wet; that is
the job of the watchdog, or of [an automation](#stop-watering-as-soon-as-the-soil-is-wet).

Sensors differ: use the [wiring test](#testing-the-wiring) to see the readings of yours in dry and in wet soil,
then adjust `SOIL_WET` and `SOIL_DRY`.

### Watering watchdog

The valve (relay #1) is closed 5 minutes (`WATERING_WATCHDOG_INTERVAL`) after it was opened.
The limit runs on the NodeMCU, so it does not depend on the network. Some details:

- sending `watering` again while the valve is open does **not** extend the time;
- to water for longer, start again after it closes, or change `WATERING_WATCHDOG_INTERVAL`;
- only relay #1 is limited: the other relays stay on until they are turned off;
- a failed connection attempt can delay the closing by a few seconds.

> :warning: With `watchdog off` nothing but a command closes the valve. The option is saved, so it is still off
> after a power loss.

### Network outages

If Wi-fi or the broker go down, the relays keep their state, the watchdog keeps running and the device tries to
reconnect (broker: every 5 seconds). Once connected it publishes its current state.

Commands sent while the device is offline are **discarded**. This includes commands retained at the broker: they
are cleared on every connection, otherwise an old `relay 1 on` would restart the watering at each reconnection.

After a power loss **all relays start off**.

### Persistent options

The options changed by `sensor on/off` and `watchdog on/off` are saved to the flash memory, which is written only
when a value changes. Both are *on* by default.

### Heartbeat LED

With `USE_BUILTIN_BLINKING_LED true` the blue led of the NodeMCU toggles every second. The led shares the D4 pin
with relay #8, which is then disabled: leave *In 8* disconnected.

## Materials

 - 1 x NodeMCU (ESP 8266-12e) - [[25 BRL](https://produto.mercadolivre.com.br/MLB-1211973212-modulo-wifi-esp8266-nodemcu-esp-12e-_JM)]
 - 1 x relay module 5v 8-ch (optional: less than 8 channels can be used) - [[35 BRL](https://produto.mercadolivre.com.br/MLB-1758954385-modulo-rele-rele-5v-8-canais-para-arduino-pic-raspberry-pi-_JM)]
 - 1 x solenoid valve 3/4" 110 v (normally closed) - [[25 BRL](https://produto.mercadolivre.com.br/MLB-1511610317-valvula-solenoide-simples-entrada-agua-com-suporte-127v-220v-_JM)]
 - 1 x soil moisture sensor (optional: avoids watering when the soil is wet) - [[9 BRL](https://www.a2robotics.com.br/sensor-de-umidade-do-solo-modulo-sonda-higrometro)]
 - 1 x power supply 5vdc (1A) - [[14 BRL](https://produto.mercadolivre.com.br/MLB-3445635491-fonte-alimentaco-5v-1a-bivolt-roteador-wireles-modem-d-link-_JM)]
 - 1 x led and resistor 10k ohms (optional, indicates "power on")
 - 1 x electrolytic capacitor 100 uF (optional)
 - flexible cable (22 awg)

*Others:*
 - 4 LED garden spike light (7w) - [[69 BRL](https://produto.mercadolivre.com.br/MLB-1987365811-kit-4-luminaria-espeto-jardim-lmpada-cob-led-7w-luz-verde-_JM)]
 - led flood light 50w - [[19 BRL](https://produto.mercadolivre.com.br/MLB-1703139744-refletor-holofote-led-50w-branco-frio-bivolt-6000k-_JM)]

## Circuit wiring

> :warning: The relay outputs switch **mains voltage** (110/220 V). Disconnect the power before touching the circuit,
> use a closed box protected from water, and ask an electrician if you are not sure.

![wiring diagram](https://github.com/fortalbrz/gardenino/blob/main/img/wiring_diagram.png?raw=true)

[[wiring diagram](https://www.circuito.io/app?components=513,13322,360216,442979)] (illustrated with a 4 channel module)

**Power**

| from | to |
|---|---|
| NodeMCU (Vin) | power supply 5vdc (positive/Vcc) |
| NodeMCU (GND) | power supply 5vdc (negative/GND) |
| Relay 8 ch (VCC) | power supply 5vdc (positive/Vcc) |
| Relay 8 ch (GND) | power supply 5vdc (negative/GND) |

**Relays** (active LOW)

| relay | NodeMCU pin | used for | remarks |
|---|---|---|---|
| In 1 | D1 | watering solenoid valve | limited by the watchdog and the moisture sensor |
| In 2 | D2 | garden decorative lights | |
| In 3 | D5 | light flood 1 | |
| In 4 | D6 | light flood 2 | |
| In 5 | D7 | free | |
| In 6 | D3 | free | the board does not boot if D3 is held LOW |
| In 7 | D0 | free | |
| In 8 | D4 | free | shared with the built-in led; the board does not boot if D4 is held LOW |

**Soil moisture sensor** (optional)

| from | to |
|---|---|
| VCC | NodeMCU (3.3v) |
| GND | power supply 5vdc (negative/GND) |
| SIG/A0 | NodeMCU (A0) |

**"Power on" led and capacitor** (optional)

| from | to |
|---|---|
| led (positive) | power supply 5vdc (positive/Vcc) |
| led (negative/bevel) | resistor 10k ohms, terminal 1 |
| resistor 10k ohms, terminal 2 | power supply 5vdc (negative/GND) |
| capacitor 100uF (positive) | power supply 5vdc (positive/Vcc) |
| capacitor 100uF (negative/"minus sign") | power supply 5vdc (negative/GND) |

## Configuration

### Credentials

There are no passwords in the code. The Wi-fi and MQTT credentials go in a file named *secrets.h*, which is ignored
by git:

1. in the *gardenino* folder, copy [secrets.example.h](gardenino/secrets.example.h) to *secrets.h*
2. fill in the copy:

```cpp
// gardenino/secrets.h
#define WIFI_SSID "your-wifi-name"
#define WIFI_PASSWORD "your-wifi-password"
#define MQTT_BROKER_ADDRESS "192.168.68.10"
#define MQTT_USERNAME "your-mqtt-user"
#define MQTT_PASSWORD "your-mqtt-password"
```

Without the Wi-fi credentials the build stops with the message *"Wi-fi credentials not found: copy secrets.example.h to
secrets.h"*. Only the [wiring test](#testing-the-wiring) can be built without them.

> :warning: *secrets.h* keeps the passwords out of the repository, but they are still stored in the flashed board, and in
> the compiled *.bin* files: do not share those.

### Options

The options are macros at the top of [gardenino.ino](gardenino/gardenino.ino). Change them there or, better, define them
in *secrets.h*, which takes precedence and is not affected by updates of the code. For example:

```cpp
// gardenino/secrets.h: water for up to 10 minutes
#define WATERING_WATCHDOG_INTERVAL 600000
```

**Network**

| macro | default | description |
|---|---|---|
| `WIFI_SSID` | none (required) | Wi-fi network name (2.4 GHz) |
| `WIFI_PASSWORD` | none (required) | Wi-fi password (`""` for an open network) |
| `MQTT_BROKER_ADDRESS` | `"192.168.68.10"` | MQTT broker address |
| `MQTT_BROKER_PORT` | `1883` | MQTT broker port |
| `MQTT_USERNAME` | `nullptr` | MQTT broker username (`nullptr` for anonymous access) |
| `MQTT_PASSWORD` | `nullptr` | MQTT broker password (`nullptr` for anonymous access) |

**Features**

| macro | default | description |
|---|---|---|
| `USE_WATERING_WATCHDOG` | `true` | enables the watering time limit |
| `USE_MOISTURE_SENSOR` | `true` | set to `false` if there is no moisture sensor (the state then reports `moisture` 0, `cond` 750, `soil` "ok") |
| `USE_BUILTIN_BLINKING_LED` | `false` | blinks the NodeMCU led and disables relay #8 |

The `watchdog` and `sensor` fields of the [state](#state) only follow the MQTT commands: they still say `on` when the
feature is disabled by these macros.

**Fine tuning**

| macro | default | description |
|---|---|---|
| `SOIL_WET` | `450` | raw reading below which the soil is "wet" (0 to 1023) |
| `SOIL_DRY` | `750` | raw reading above which the soil is "dry" (0 to 1023) |
| `WATERING_WATCHDOG_INTERVAL` | `300000` | watering time limit (ms) |
| `MOISTURE_SENSOR_INTERVAL` | `30000` | maximum age of a published moisture reading (ms) |
| `MQTT_STATUS_UPDATE_TIME` | `120000` | time between periodic state updates (ms) |
| `MQTT_AVAILABILITY_TIME` | `60000` | time between "online" messages (ms) |
| `MQTT_RECONNECT_INTERVAL` | `5000` | time between attempts to reach the broker (ms) |
| `WIFI_RECONNECT_INTERVAL` | `60000` | time without Wi-fi before restarting the connection (ms) |

**MQTT identity** (see [more than one gardenino](#more-than-one-gardenino))

| macro | default | description |
|---|---|---|
| `MQTT_DEVICE_ID` | `"gardenino_12fmo43iowerwe2"` | MQTT client identifier |
| `MQTT_COMMAND_TOPIC` | `"gardenino/cmd"` | commands topic |
| `MQTT_STATUS_TOPIC` | `"gardenino/state"` | state topic |
| `MQTT_AVAILABILITY_TOPIC` | `"gardenino/available"` | availability topic |

**Debug**

| macro | default | description |
|---|---|---|
| `DEBUG_MODE` | `false` | prints debug messages on the serial monitor |
| `WIRING_TEST_MODE` | `false` | runs the [wiring test](#testing-the-wiring) instead of the normal operation |
| `SERIAL_BAUDRATE` | `115200` | serial monitor baud rate |

### More than one gardenino

Each device on the same broker needs its own identifier **and** its own topics:

```cpp
// add to the gardenino/secrets.h of the backyard device
#define MQTT_DEVICE_ID "gardenino_backyard"
#define MQTT_COMMAND_TOPIC "gardenino/backyard/cmd"
#define MQTT_STATUS_TOPIC "gardenino/backyard/state"
#define MQTT_AVAILABILITY_TOPIC "gardenino/backyard/available"
```

In Home Assistant, duplicate the entities of [mqtt.yaml](mqtt.yaml) with these topics, and with a different
`name` and `unique_id` for each one.

## Flashing the code

**Drivers (CH340g)** for NodeMCU:
  - [CH340g USB/Serial driver](https://bit.ly/44WdzVF) (windows 11 compatible driver)
  - driver install instructions ([pt](https://bit.ly/3ZqIqc0))

### Arduino IDE

The NodeMCU module should be programmed with the [Arduino IDE](https://www.arduino.cc/en/software):
  - go to File > Preferences
  - on "Additional boards manager", set the value "https://arduino.esp8266.com/stable/package_esp8266com_index.json"
  - go to Tools > Board > Board Manager
  - search for "**ESP8266**" and install the ESP8266 Community package ("**esp8266**" by *ESP8266 Community*)
  - go to Tools > Manage Libraries, search for "**PubSubClient**" and install the library by *Nick O'Leary*
  - select board "**NodeMCU 1.0 (ESP-12E Module)**" and the connected COM port (check it at Windows "device manager")
  - create *gardenino/secrets.h* with your [credentials](#credentials)
  - open *gardenino/gardenino.ino* and review the [options](#options)
  - select Sketch > Upload

### Command line

Using [arduino-cli](https://arduino.github.io/arduino-cli/) (replace `COM3` with your port), after creating
*gardenino/secrets.h* with your [credentials](#credentials):

```sh
arduino-cli config init
arduino-cli config add board_manager.additional_urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core update-index
arduino-cli core install esp8266:esp8266
arduino-cli lib install PubSubClient

arduino-cli compile -b esp8266:esp8266:nodemcuv2 gardenino
arduino-cli upload -b esp8266:esp8266:nodemcuv2 -p COM3 gardenino
```

The code was checked with the esp8266 package 3.1.2 and PubSubClient 2.8.

## Testing the wiring

Set `WIRING_TEST_MODE` to `true`, flash the board and open the serial monitor at 115200 baud. Wi-fi and MQTT are not used:

```
WIRING TEST MODE
1) Soil moisture sensor
2) Relays
Select one option [1-2]:
```

- **1** prints the sensor reading every second, until you send any character. Example: `Soil moisture: 91% [84]`
- **2** turns each relay on and off twice, from #1 to #8, ignoring the soil moisture

> :warning: The relay test also opens the watering valve, for two pulses of 1.5 seconds.

Set the flag back to `false` and flash again to use the device.

## Home Assistant

1. Set up an MQTT broker and the [MQTT integration](https://www.home-assistant.io/integrations/mqtt/)
   (e.g. with the *Mosquitto broker* add-on)
2. Copy [mqtt.yaml](mqtt.yaml) to the same folder of *configuration.yaml*
3. Add this line to *configuration.yaml*:

   ```yaml
   mqtt: !include mqtt.yaml
   ```

4. Check the configuration and restart Home Assistant

The file creates 2 sensors and 6 switches. The ids are the ones Home Assistant generates from the names on a new
installation:

| entity | id | state field | commands sent | description |
|---|---|---|---|---|
| Garden Soil moisture | `sensor.garden_soil_moisture` | `moisture` | | soil moisture (%) |
| Garden Soil Condition | `sensor.garden_soil_condition` | `soil` | | "dry", "ok" or "wet" |
| Garden Watering | `switch.garden_watering` | `relay_1` | `relay 1 on` / `relay 1 off` | watering valve |
| Garden Decorative Lights | `switch.garden_decorative_lights` | `relay_2` | `relay 2 on` / `relay 2 off` | decorative lights |
| Garden Light Flood 1 | `switch.garden_light_flood_1` | `relay_3` | `relay 3 on` / `relay 3 off` | light flood (garden) |
| Garden Light Flood 2 | `switch.garden_light_flood_2` | `relay_4` | `relay 4 on` / `relay 4 off` | light flood (neighbor) |
| Enables moisture Sensor to Lock Watering | `switch.enables_moisture_sensor_to_lock_watering` | `sensor` | `sensor on` / `sensor off` | [blocks watering](#soil-moisture-sensor) when the soil is wet |
| Enables Watering Watchdog | `switch.enables_watering_watchdog` | `watchdog` | `watchdog on` / `watchdog off` | [watering time limit](#watering-watchdog) |

> :warning: Keep `retain: false` on the switches. A retained command stays at the broker and is sent again to the
> device, as if it were new.

### How the entities work

All the entities read the same json message from `gardenino/state`, and each one picks its own field with a
`value_template`. The switches also send text commands to `gardenino/cmd`:

1. you turn on *Garden Watering*, and Home Assistant sends `relay 1 on`
2. the device opens the valve, unless the soil is wet, and publishes its state
3. the switch shows the value of `relay_1` in that state

The switch therefore shows what the device **really did**: if the watering was blocked, it goes back to *off*, and it
also turns off when the watchdog closes the valve.

### mqtt.yaml options

**All entities**

| option | value | description |
|---|---|---|
| `name` | | name shown in Home Assistant; can be changed |
| `unique_id` | | internal identifier: must be unique, and should not be changed (Home Assistant would create a new entity) |
| `state_topic` | `gardenino/state` | topic with the device state; must match `MQTT_STATUS_TOPIC` |
| `value_template` | `{{ value_json.<field> }}` | extracts one field of the [state](#state) |
| `availability` | `gardenino/available` | the entity is available after `online` and *unavailable* after `offline`; must match `MQTT_AVAILABILITY_TOPIC` |
| `availability_mode` | `latest` | the last availability message received is the one that counts |
| `qos` | `0` | messages are sent once, without confirmation |
| `icon` | `mdi:...` | any icon of [Material Design Icons](https://pictogrammers.com/library/mdi/) |
| `device_class` | `moisture`, `enum` or `outlet` | type of the entity, used to choose how it is shown |

**Sensors only**

| option | value | description |
|---|---|---|
| `unit_of_measurement` | `%` | unit of the soil moisture |
| `suggested_display_precision` | `0` | shows the soil moisture without decimals |
| `options` | `["dry", "ok", "wet"]` | all the possible values of the soil condition |
| `expire_after` | `0` | the value never expires: a device failure is detected by `availability` |
| `json_attributes_topic`, `json_attributes_template` | `gardenino/state` | add the whole device state to the attributes of *Garden Soil moisture* |

The attributes give access to the fields without an entity of their own. For example, this template returns the raw
sensor reading:

```yaml
"{{ state_attr('sensor.garden_soil_moisture', 'cond') }}"
```

**Switches only**

| option | value | description |
|---|---|---|
| `command_topic` | `gardenino/cmd` | topic that receives the commands; must match `MQTT_COMMAND_TOPIC` |
| `payload_on`, `payload_off` | e.g. `relay 1 on` | [commands](#commands) sent when the switch is turned on and off |
| `state_on`, `state_off` | `on`, `off` | values of the state field that mean on and off |
| `optimistic` | `false` | waits for the device to confirm, instead of assuming that the command worked |
| `retain` | `false` | the broker does not keep the commands (see the warning above) |
| `enabled_by_default` | `true` | the entity is ready to use as soon as it is created |

### Full mqtt.yaml

This is the content of [mqtt.yaml](mqtt.yaml):

```yaml
#
# Home Assistant entities for gardenino: add "mqtt: !include mqtt.yaml" to configuration.yaml
#
# Keep "retain: false" on the switches: a retained command is executed again whenever the device
# reconnects to the broker, which could restart the watering.
#
- sensor:
    #
    # Soil moisture (front garden)
    #
    name: "Garden Soil moisture"
    unique_id: front_garden_soil_moisture
    device_class: "moisture"
    unit_of_measurement: "%"
    suggested_display_precision: 0
    state_topic: "gardenino/state"
    value_template: "{{ value_json.moisture }}"
    json_attributes_topic: "gardenino/state"
    json_attributes_template: "{{ value_json | tojson }}"
    icon: mdi:water
    availability_mode: latest
    expire_after: 0
    qos: 0
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"

- sensor:
    #
    # Soil condition (front garden)
    #
    name: "Garden Soil Condition"
    unique_id: front_garden_soil_condition
    device_class: "enum"
    options: ["dry", "ok", "wet"]
    state_topic: "gardenino/state"
    value_template: "{{ value_json.soil }}"
    icon: mdi:water
    availability_mode: latest
    expire_after: 0
    qos: 0
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"

- switch:
    #
    # Front garden watering: on/off
    #
    name: "Garden Watering"
    unique_id: front_garden_watering
    state_topic: "gardenino/state"
    value_template: "{{ value_json.relay_1 }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "relay 1 on"
    payload_off: "relay 1 off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:sprinkler
    device_class: "outlet"

- switch:
    #
    # Front garden lights: on/off
    #
    name: "Garden Decorative Lights"
    unique_id: front_garden_small_lights
    state_topic: "gardenino/state"
    value_template: "{{ value_json.relay_2 }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "relay 2 on"
    payload_off: "relay 2 off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:post-lamp
    device_class: "outlet"

- switch:
    #
    # Front garden light flood: on/off
    #
    name: "Garden Light Flood 1"
    unique_id: front_garden_light_flood
    state_topic: "gardenino/state"
    value_template: "{{ value_json.relay_3 }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "relay 3 on"
    payload_off: "relay 3 off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:light-flood-down
    device_class: "outlet"

- switch:
    #
    # Front garden light flood (neighbor): on/off
    #
    name: "Garden Light Flood 2"
    unique_id: front_garden_light_flood_neighbor
    state_topic: "gardenino/state"
    value_template: "{{ value_json.relay_4 }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "relay 4 on"
    payload_off: "relay 4 off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:light-flood-down
    device_class: "outlet"

- switch:
    #
    # Enables the moisture sensor to lock watering on front garden (wet soil)
    #
    name: "Enables moisture Sensor to Lock Watering"
    unique_id: front_garden_enables_moisture_sensor
    state_topic: "gardenino/state"
    value_template: "{{ value_json.sensor }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "sensor on"
    payload_off: "sensor off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:sprinkler
    device_class: "outlet"

- switch:
    #
    # Enables watering watchdog on front garden (5 min)
    #
    name: "Enables Watering Watchdog"
    unique_id: front_garden_enables_watering_watchdog
    state_topic: "gardenino/state"
    value_template: "{{ value_json.watchdog }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "watchdog on"
    payload_off: "watchdog off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    availability_mode: latest
    enabled_by_default: true
    optimistic: false
    qos: 0
    retain: false
    icon: mdi:sprinkler
    device_class: "outlet"
```

### Adding the free relays

Relays 5 to 8 are not in the file. To use them, add a switch and replace the relay number (here, 5):

```yaml
- switch:
    name: "Garden Fountain"
    unique_id: front_garden_fountain
    state_topic: "gardenino/state"
    value_template: "{{ value_json.relay_5 }}"
    state_on: "on"
    state_off: "off"
    command_topic: "gardenino/cmd"
    payload_on: "relay 5 on"
    payload_off: "relay 5 off"
    availability:
      - topic: "gardenino/available"
        payload_available: "online"
        payload_not_available: "offline"
    retain: false
    icon: mdi:fountain
```

## MQTT reference

| topic | direction | retained | content |
|---|---|---|---|
| `gardenino/cmd` | to the device | no | [commands](#commands) |
| `gardenino/state` | from the device | no | [state](#state), as json |
| `gardenino/available` | from the device | yes | [`online` or `offline`](#availability) |

If your broker has access rules (ACL), the device must be allowed to read **and write** `gardenino/cmd`: it writes to
clear retained commands.

### Commands

Commands are plain text, in lower case. Unknown commands are ignored.

| command | alias | description |
|---|---|---|
| `relay 1 on` | `watering` | opens the watering valve, unless the soil is wet; the watchdog closes it after 5 minutes |
| `relay 1 off` | | closes the watering valve |
| `relay 2 on` / `relay 2 off` | `light on` / `light off` | garden decorative lights |
| `relay 3 on` / `relay 3 off` | `light flood 1 on` / `light flood 1 off` | 1st light flood |
| `relay 4 on` / `relay 4 off` | `light flood 2 on` / `light flood 2 off` | 2nd light flood |
| `relay 5 on` / `relay 5 off` | | free |
| `relay 6 on` / `relay 6 off` | | free |
| `relay 7 on` / `relay 7 off` | | free |
| `relay 8 on` / `relay 8 off` | | free (ignored if the [heartbeat LED](#heartbeat-led) is enabled) |
| `relays on` / `relays off` | | all relays, **including the watering valve** |
| `sensor on` / `sensor off` | | enables/disables blocking the watering when the soil is wet (saved) |
| `watchdog on` / `watchdog off` | | enables/disables the watering time limit (saved) |
| `refresh` | | reads the moisture sensor and publishes the state |

### State

Published after each command, when the watchdog closes the valve, when the device connects, and every 2 minutes:

```json
{
  "relay_1": "off",
  "relay_2": "on",
  "relay_3": "off",
  "relay_4": "off",
  "relay_5": "off",
  "relay_6": "off",
  "relay_7": "off",
  "relay_8": "off",
  "sensor": "off",
  "watchdog": "on",
  "moisture": 91,
  "cond": 84,
  "soil": "wet"
}
```

| field | values | description |
|---|---|---|
| `relay_1` to `relay_8` | `on` / `off` | relay state |
| `sensor` | `on` / `off` | is watering blocked when the soil is wet? |
| `watchdog` | `on` / `off` | is the watering time limited? |
| `moisture` | 0 to 100 | soil moisture (%) |
| `cond` | 0 to 1024 | raw sensor reading (lower is wetter) |
| `soil` | `dry` / `ok` / `wet` | soil state |

### Availability

The device publishes `online` when it connects and every minute. If it vanishes (power or Wi-fi loss), the broker
publishes `offline` on its behalf, after the MQTT keep alive expires (about 20 seconds).

## Usage examples

### Command line

With the [mosquitto clients](https://mosquitto.org/download/):

```sh
# broker address and credentials, used by all the examples
MQTT="-h 192.168.68.10 -u your-mqtt-user -P your-mqtt-password"

# follow everything the device publishes and receives
mosquitto_sub $MQTT -v -t "gardenino/#"

# water the garden (stops by itself after 5 minutes) and stop earlier
mosquitto_pub $MQTT -t gardenino/cmd -m "watering"
mosquitto_pub $MQTT -t gardenino/cmd -m "relay 1 off"

# decorative lights and light floods
mosquitto_pub $MQTT -t gardenino/cmd -m "light on"
mosquitto_pub $MQTT -t gardenino/cmd -m "light flood 1 on"
mosquitto_pub $MQTT -t gardenino/cmd -m "light flood 2 off"

# any other relay
mosquitto_pub $MQTT -t gardenino/cmd -m "relay 5 on"

# turn everything off
mosquitto_pub $MQTT -t gardenino/cmd -m "relays off"

# water even if the soil is wet, then restore the protection
mosquitto_pub $MQTT -t gardenino/cmd -m "sensor off"
mosquitto_pub $MQTT -t gardenino/cmd -m "watering"
mosquitto_pub $MQTT -t gardenino/cmd -m "sensor on"

# read the soil moisture now
mosquitto_pub $MQTT -t gardenino/cmd -m "refresh"
```

### Water every morning

Home Assistant automation: waters at 6:00, only if the soil is dry.

```yaml
automation:
  - alias: "Water the garden every morning"
    triggers:
      - trigger: time
        at: "06:00:00"
    conditions:
      - condition: state
        entity_id: sensor.garden_soil_condition
        state: "dry"
    actions:
      - action: switch.turn_on
        target:
          entity_id: switch.garden_watering
```

There is no need to turn it off: the watchdog closes the valve after 5 minutes. For a shorter watering, add to the
`actions`:

```yaml
      - delay: "00:02:00"
      - action: switch.turn_off
        target:
          entity_id: switch.garden_watering
```

### Stop watering as soon as the soil is wet

While watering, asks for a new reading every 30 seconds and closes the valve when the soil is wet:

```yaml
automation:
  - alias: "Read the soil moisture while watering"
    triggers:
      - trigger: time_pattern
        seconds: "/30"
    conditions:
      - condition: state
        entity_id: switch.garden_watering
        state: "on"
    actions:
      - action: mqtt.publish
        data:
          topic: "gardenino/cmd"
          payload: "refresh"

  - alias: "Stop watering when the soil is wet"
    triggers:
      - trigger: state
        entity_id: sensor.garden_soil_condition
        to: "wet"
    actions:
      - action: switch.turn_off
        target:
          entity_id: switch.garden_watering
```

### Lights from sunset to 23:00

```yaml
automation:
  - alias: "Garden lights on at sunset"
    triggers:
      - trigger: sun
        event: sunset
    actions:
      - action: switch.turn_on
        target:
          entity_id: switch.garden_decorative_lights

  - alias: "Garden lights off at night"
    triggers:
      - trigger: time
        at: "23:00:00"
    actions:
      - action: switch.turn_off
        target:
          entity_id: switch.garden_decorative_lights
```

### Dashboard card

```yaml
type: entities
title: Garden
entities:
  - switch.garden_watering
  - switch.garden_decorative_lights
  - switch.garden_light_flood_1
  - switch.garden_light_flood_2
  - sensor.garden_soil_moisture
  - sensor.garden_soil_condition
```

## Troubleshooting

Set `DEBUG_MODE` to `true` and open the serial monitor at 115200 baud to follow the connections, the commands
received and the states published.

| symptom | what to check |
|---|---|
| the build stops with *"Wi-fi credentials not found"* | create *secrets.h* with your [credentials](#credentials) |
| never connects to the Wi-fi | name and password; the ESP8266 only supports 2.4 GHz networks |
| `MQTT connection failed (state 5)` or `(state 4)` | broker username and password |
| `MQTT connection failed (state -2)` | broker address and port; firewall |
| connects and disconnects all the time | another device is using the same `MQTT_DEVICE_ID` |
| the watering switch goes back to *off* | the soil is "wet": check `cond` and `SOIL_WET`, or send `sensor off` |
| the watering stops too early | it is the watchdog: change `WATERING_WATCHDOG_INTERVAL` |
| always "wet" without a sensor | set `USE_MOISTURE_SENSOR` to `false` |
| the board does not boot with the relays connected | D3 or D4 (*In 6* and *In 8*) are being held LOW: disconnect them to confirm |

## Upgrading from RC01

- **Move your credentials to *secrets.h***: the sketch no longer has a place for them. See [credentials](#credentials).
- **Check the relay module power**: previous versions of this document had VCC and GND swapped in the written
  instructions (the diagram was right).
- **Replace *mqtt.yaml***: the switches now use `retain: false` and the indentation was fixed. The `unique_id` values
  are the same, so the entities keep their history and settings. The switch "Enables moisuture Sensor to Lock Watering"
  had its name corrected to "moisture"; its entity id does not change on existing installations.
- **Retained commands are discarded**: after a restart all relays are off until a new command. If your broker has access
  rules, the device now needs to write to `gardenino/cmd`.
- **`watchdog off` and `sensor off` are now really saved**: before, they were lost on every restart.

Topics, commands and the state format did not change.

## Development

The sketch runs on a single thread: `loop()` and the MQTT callback never run at the same time, so there is no shared
state to lock. What must be avoided is **blocking `loop()`**, because the watering watchdog runs there: retry later
instead of waiting.

The [tests](test) compile the real sketch for the PC, against a simulated board, Wi-fi and broker with a virtual clock.
They need CMake, Ninja and GCC or Clang (GoogleTest is downloaded if it is not installed), and ignore your *secrets.h*:

```sh
cmake -S test -B build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build build
ctest --test-dir build --output-on-failure
```

Use `ctest` instead of running the executables: it starts each test on a freshly "powered" board.

<hr>

## Author

- **[Jorge Albuquerque](mailto:quantamentalguy@gmail.com)**, Ph.D. [[LinkedIn](https://www.linkedin.com/in/jorgealbuquerque)] [[X](https://x.com/quantamentalguy)]
- GitHub: [fortalbrz/apexmusicmachine](https://github.com/fortalbrz/apexmusicmachine)

## LICENSE

This repository is licensed by type of file:

- **Source code** (including scripts, tests, build, CI and configuration files, and the code snippets in the documentation):
  [Apache License 2.0](LICENSE-APACHE).
- **Everything else** (documentation, texts, diagrams and images):
  [Creative Commons Attribution 4.0 International (CC BY 4.0)](LICENSE-CC-BY).

When you reuse or redistribute this project, keep the copyright notices, the [NOTICE](NOTICE) file and the attribution
to the author with a link to this repository. [REUSE.toml](REUSE.toml) maps every file to its license.

*[Jorge Albuquerque](https://linkedin.com/in/jorgealbuquerque) (2024)*

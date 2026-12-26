// Credentials template: copy this file to "secrets.h", in this same folder, and fill in the copy.
//
// "secrets.h" is ignored by git. Do not write real credentials in this file: it is published with the code.

// Wi-fi (2.4 GHz)
#define WIFI_SSID "your-wifi-name"
#define WIFI_PASSWORD "your-wifi-password"

// MQTT broker (remove the username and the password if it accepts anonymous clients)
#define MQTT_BROKER_ADDRESS "192.168.68.10"
#define MQTT_USERNAME "your-mqtt-user"
#define MQTT_PASSWORD "your-mqtt-password"

// Any other option of the sketch can be defined here too, for example:
// #define WATERING_WATCHDOG_INTERVAL 600000    // water for up to 10 minutes

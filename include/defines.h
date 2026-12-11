/*
 *
 * @file defines.h
 * 
 */

/*
 *  © 2026 Ross Scanlon
 *
 *  This is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2.1 of the License, or
 *  (at your option) any later version.
 *
 *  It is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this code.  If not, see <https://www.gnu.org/licenses/>.
*/



#ifndef DEFINES_H
#define DEFINES_H

#if __has_include("config.h")
  #include "config.h"
#endif

#ifndef USB_SERIAL
#define USB_SERIAL Serial
#endif

// nvs defines

#define NVS_NAMESPACE "rt_servo"
#define NVS_SERVO1_CLOSED_ANGLE "servo1_closed"
#define NVS_SERVO1_THROWN_ANGLE "servo1_thrown"
#define NVS_SERVO1_TRAVEL_TIME_MS "servo1_travel_ms"
#define NVS_SERVO2_CLOSED_ANGLE "servo2_closed"
#define NVS_SERVO2_THROWN_ANGLE "servo2_thrown"
#define NVS_SERVO2_TRAVEL_TIME_MS "servo2_travel_ms"
#define NVS_WIFI_SSID "wifi_ssid"
#define NVS_WIFI_PASSWORD "wifi_password"




#define SERVO_1_PIN 10
#define SERVO_2_PIN 0
#define SERVO_CLOSED_ANGLE 0
#define SERVO_THROWN_ANGLE 90
#define SERVO_1_TRAVEL_TIME_MS 1000
#define SERVO_2_TRAVEL_TIME_MS 1000
#define TURNOUT_LED_1_PIN 1
#define TURNOUT_LED_2_PIN 3



#ifndef WIFI_SSID
#define WIFI_SSID "YOUR-WIFI-SSID-HERE"
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "YOUR-WIFI-PASSWORD-HERE"
#endif

#ifndef WIFI_AP_SSID
#define WIFI_AP_SSID "RT-ESP32C3-Servo"
#endif

#ifndef WIFI_AP_PASSWORD
#define WIFI_AP_PASSWORD "resort1234"
#endif



#endif

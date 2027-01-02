#pragma once

#include <stdint.h>


#define BMI_MOSI 3
#define BMI_MISO 5
#define BMI_SCLK 4
#define BMI1_CS  7
#define BMI2_CS  8
#define BMI3_CS  9

#define BUTTON_GPIO 10 //Change as  required
#define OTA_SSID "BeatController-OTA"
#define OTA_PASSWORD "12345678"

#define ESPNOW_WIFI_CHANNEL 1

#define HSCD_ADDR        0x0C
#define HSCD_ID          0x49
#define HSCD_WHO_AM_I    0x0F
#define HSCD_X_LSB       0x10





#define QMC_ADDR         0x2C
#define QMC_CHIP_ID      0x00
#define QMC_WHO_AM_I     0x80
#define QMC_X_LSB        0x01





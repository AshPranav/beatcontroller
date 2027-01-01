#pragma once

#include <stdbool.h>
#include "esp_err.h"


typedef struct{
    float ax, ay, az;
    float gx, gy, gz;
    float mx, my, mz;
} imu_sample_t;

esp_err_t imu_init(void);

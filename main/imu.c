#include "imu.h"

#include <string.h>

#include "config.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"

static spi_device_handle_t bmi[3];

static esp_err_t bmi_read(int i, uint8_t reg, uint8_t *out, size_t n) {
  uint8_t tx[16] = {0};
  uint8_t rx[16] = {0};

  if (i < 0 || i > 2 || out == NULL) {
    return ESP_ERR_INVALID_ARG;
  }

  if (n + 1 > sizeof(tx)) {
    return ESP_ERR_INVALID_SIZE;
  }

  tx[0] = reg | 0x80;
  spi_transaction_t t = {
      .length = (n + 1) * 8,
      .tx_buffer = tx,
      .rx_buffer = rx,
  };

  esp_err_t e = spi_device_transmit(bmi[i], &t);
  if (e == ESP_OK) {
    memcpy(out, rx + 1, n);
  }
  return e;
}

static esp_err_t bmi_write(int i, uint8_t reg, uint8_t val)

{
  if (i < 0 || i > 2) {
    return ESP_ERR_INVALID_ARG;
  }

  uint8_t tx[2] = {reg & 0x7f, val};
  spi_transaction_t t = {
      .length = 16,
      .tx_buffer = tx,
  };
  return spi_device_transmit(bmi[i], &t);
}

static esp_err_t bmi_wait_mag_op(int i) {
  uint8_t status = 0;

  for (int elapsed = 0; elapsed < 20; elapsed++) {
    ESP_RETURN_ON_ERROR(bmi_read(i, 0x1B, &status, 1), "IMU",
                        "Read magnetometer status");

    if ((status & (1 << 2)) == 0) {
      return ESP_OK;
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  return ESP_ERR_TIMEOUT;
}

static esp_err_t bmi_mag_write(int i, uint8_t reg, uint8_t val) {
  ESP_RETURN_ON_ERROR(bmi_write(i, 0x4F, val), "IMU",
                      "Failed to write mag data");
  // Writing address triggers the write
  ESP_RETURN_ON_ERROR(bmi_write(i, 0x4E, reg), "IMU",
                      "Failed to trigger mag write");

  ESP_RETURN_ON_ERROR(bmi_wait_mag_op(i), "IMU", "Mag write timeout");

  return ESP_OK;
}

static esp_err_t mag_config(int i, bool is_htsd) {
  if (is_htsd) {
    // HSCDTD008A Active, 100Hz, Normal
    ESP_RETURN_ON_ERROR(bmi_mag_write(i, 0x1B, 0x98), "IMU",
                        "HSCD configuration failed");

  } else {
    // QMC5883P 100Hz, Normal mode
    ESP_RETURN_ON_ERROR(bmi_mag_write(i, 0x0A, 0x19), "IMU",
                        "QMC ODR configuration failed");

    // ±8G, Set/Reset enabled
    ESP_RETURN_ON_ERROR(bmi_mag_write(i, 0x0B, 0x08), "IMU",
                        "QMC range configuration failed");
  }

  return ESP_OK;
}

esp_err_t imu_init(void) {
  spi_bus_config_t bus = {
      .mosi_io_num = BMI_MOSI,
      .miso_io_num = BMI_MISO,
      .sclk_io_num = BMI_SCLK,
      .quadwp_io_num = -1,
      .quadhd_io_num = -1,
      .max_transfer_sz = 32,
  };

  ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED),
                      "IMU", "SPI bus");

  int cs[3] = {BMI1_CS, BMI2_CS, BMI3_CS};
  const uint8_t mag_addr[3] = {HSCD_ADDR, QMC_ADDR, QMC_ADDR};

  for (int i = 0; i < 3; i++) {
    spi_device_interface_config_t dev = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = cs[i],
        .queue_size = 1,
    };
    ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &dev, &bmi[i]), "IMU",
                        "SPI device");

    uint8_t id = 0;
    (void)bmi_read(i, 0x00, &id, 1);  // Switch BMI160 into SPI modea
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(bmi_read(i, 0x00, &id, 1), "IMU", "BMI ID read");
    printf("BMI160 %d CHIP_ID=0x%02X\n", i + 1, id);
    if (id != 0xD1) {
      return ESP_ERR_NOT_FOUND;
    }

    ESP_RETURN_ON_ERROR(bmi_write(i, 0x7E, 0x11), "IMU", "BMI accel normal");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x7E, 0x15), "IMU", "BMI gyro normal");
    vTaskDelay(pdMS_TO_TICKS(85));

    ESP_RETURN_ON_ERROR(bmi_write(i, 0x41, 0x03), "IMU", "BMI accel 2g");
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x43, 0x04), "IMU", "BMI gyro 125dps");
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x40, 0x29), "IMU", "BMI accel ODR 200Hz");
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x42, 0x29), "IMU", "BMI gyro ODR 200Hz");

    // Configure the BMI160's auxillary interface for the magnetometer
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x6B, 0x20), "IMU", "BMI aux normal");

    // Enable auxillary interface (PMU - Normal mode)
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x7E, 0x19), "IMU", "BMI aux normal");
    vTaskDelay(pdMS_TO_TICKS(10));

    // Set the the I2C address of the external magnetometer
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x4B, mag_addr[i] << 1), "IMU",
                        "Set i2c addr of mag");

    // Enable manual mode
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x4C, 0x80), "IMU", "BMI aux manual");

    // WHOAMI test for magnetometer
    uint8_t chip_id = 0;
    uint8_t reg_start = 0;

    if (i == 0) {
      // HSCDTD008A
      ESP_RETURN_ON_ERROR(bmi_write(i, 0x4D, HSCD_ID), "IMU",
                          "Trigger Chip ID read");

      // Fixed Polling
      // vTaskDelay(pdMS_TO_TICKS(10));

      ESP_RETURN_ON_ERROR(bmi_wait_mag_op(i), "IMU",
                          "Wait for magnetometer operation");
      ESP_RETURN_ON_ERROR(bmi_read(i, 0x04, &chip_id, 1), "IMU",
                          "Read buffered ID");
      reg_start = HSCD_X_LSB;
      if (chip_id != HSCD_WHO_AM_I) {
        return ESP_ERR_NOT_FOUND;
      }

      // Configuring the magnetometers
      //  ±2.4 mT (Fixed)
      ESP_RETURN_ON_ERROR(mag_config(i, true), "IMU",
                          " magnetometer configuration failed");

    } else {
      // QMC5883P

      ESP_RETURN_ON_ERROR(bmi_write(i, 0x4D, QMC_CHIP_ID), "IMU",
                          "Trigger Chip ID read");

      // Fixed Polling
      // vTaskDelay(pdMS_TO_TICKS(10));
      ESP_RETURN_ON_ERROR(bmi_wait_mag_op(i), "IMU",
                          "Wait for magnetometer operation");
      ESP_RETURN_ON_ERROR(bmi_read(i, 0x04, &chip_id, 1), "IMU",
                          "Read buffered ID");
      reg_start = QMC_X_LSB;
      if (chip_id != QMC_WHO_AM_I) {
        return ESP_ERR_NOT_FOUND;
      }

      // Configuring the magnetometers
      //  ±1.2 mT (Set) among (0.2 | 0.8 | 1.2 | 3.0)
      ESP_RETURN_ON_ERROR(mag_config(i, false), "IMU",
                          " magnetometer configuration failed");
    }

    // Low address to read from in auto mode.
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x4D, reg_start), "IMU",
                        "Trigger Chip ID read");

    // MAG_CONF: 100 Hz magnetometer polling rate
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x44, 0x08), "IMU",
                        "Failed to configure magnetometer ODR");

    // rd burst length fix (Retain manual mode and 6 burst)
    // ESP_RETURN_ON_ERROR(bmi_write(i, 0x4C, 0x82), "IMU", "BMI 6 Byte rd
    // burst");

    // Enable 6 burst + auto mode
    ESP_RETURN_ON_ERROR(bmi_write(i, 0x4C, 0x02), "IMU", "BMI aux auto");
  }

  return ESP_OK;
}

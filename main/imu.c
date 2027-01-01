#include "imu.h"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include <string.h>
#include "esp_check.h"
#include "driver/spi_master.h"

static spi_device_handle_t bmi[3];


static esp_err_t bmi_read(int i, uint8_t reg, uint8_t *out, size_t n)
{
    uint8_t tx[16] = {0};
    uint8_t rx[16] = {0};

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
    uint8_t tx[2] = {reg & 0x7f, val};
    spi_transaction_t t = {
        .length = 16,
        .tx_buffer = tx,
    };
    return spi_device_transmit(bmi[i], &t);
}


esp_err_t imu_init(void){

    
    spi_bus_config_t bus = {
        .mosi_io_num = BMI_MOSI,
        .miso_io_num = BMI_MISO,
        .sclk_io_num = BMI_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 32,
    };

    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED), "IMU", "SPI bus");
    
    int cs[3] = {BMI1_CS, BMI2_CS, BMI3_CS};
    int8_t mag_addr[3] = {0x0C, 0x2C, 0x2C};


    for (int i=0; i < 3; i++){
        spi_device_interface_config_t dev = {
            .clock_speed_hz = 1000000,
            .mode = 0,
            .spics_io_num = cs[i],
            .queue_size = 1,
        };
        ESP_RETURN_ON_ERROR(spi_bus_add_device(SPI2_HOST, &dev, &bmi[i]), "IMU", "SPI device");


        uint8_t id = 0;
        (void)bmi_read(i, 0x00, &id, 1); // Switch BMI160 into SPI modea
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

        
        


        
    }
    






    return ESP_OK;


}
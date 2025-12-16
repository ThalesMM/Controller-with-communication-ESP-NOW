idf_component_register(SRCS "mpuTask.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_driver_i2c freertos espressif__mpu6050 esp_timer)
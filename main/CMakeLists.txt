idf_component_register(
    SRCS
        "main.c"
        "drivers/i2c_driver.c"
        "drivers/mpu6050_driver.c"
        "drivers/gpio_driver.c"
        "services/motion_detector.c"
        "services/led_indicator.c"
        "services/power_manager.c"
        "services/debug_service.c"
        "managers/state_machine.c"
        "managers/ble_manager.c"
        "managers/config_manager.c"
    INCLUDE_DIRS "include"
    REQUIRES nvs_flash driver esp_timer esp_hw_support spi_flash esp_wifi bt
)

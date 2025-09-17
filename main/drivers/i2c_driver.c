#include "drivers/i2c_driver.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "I2C_DRIVER";

// I2C超时时间（毫秒）
#define I2C_TIMEOUT_MS 1000
#define I2C_MAX_RETRIES 3

/**
 * @brief 配置I2C接口
 */
static int configure_i2c(struct i2c_driver *driver)
{
    if (!driver) {
        ESP_LOGE(TAG, "驱动指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ_HZ,
    };

    esp_err_t ret = i2c_param_config(driver->i2c_port, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C参数配置失败: %s", esp_err_to_name(ret));
        return -ERROR_I2C_INIT_FAILED;
    }

    ret = i2c_driver_install(driver->i2c_port, conf.mode, 0, 0, 0);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C驱动安装失败: %s", esp_err_to_name(ret));
        return -ERROR_I2C_INIT_FAILED;
    }

    ESP_LOGI(TAG, "I2C配置成功 - SDA: GPIO%d, SCL: GPIO%d, 频率: %dHz", 
             I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ_HZ);
    
    return 0;
}

int i2c_driver_init(struct i2c_driver *driver)
{
    if (!driver) {
        ESP_LOGE(TAG, "驱动指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    if (driver->is_initialized) {
        ESP_LOGW(TAG, "I2C驱动已初始化");
        return 0;
    }

    driver->i2c_port = I2C_PORT_NUM;
    
    int ret = configure_i2c(driver);
    if (ret != 0) {
        ESP_LOGE(TAG, "I2C配置失败");
        return ret;
    }

    driver->is_initialized = true;
    ESP_LOGI(TAG, "I2C驱动初始化成功");
    
    return 0;
}

int i2c_driver_write_register(struct i2c_driver *driver, uint8_t device_addr, 
                              uint8_t reg_addr, uint8_t data)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "I2C驱动未初始化");
        return -ERROR_I2C_INIT_FAILED;
    }

    int retry_count = 0;
    esp_err_t ret;

    do {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        if (!cmd) {
            ESP_LOGE(TAG, "创建I2C命令链接失败");
            return -ERROR_MEMORY_ALLOCATION_FAILED;
        }

        // 开始传输
        i2c_master_start(cmd);
        
        // 发送设备地址 + 写位
        i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
        
        // 发送寄存器地址
        i2c_master_write_byte(cmd, reg_addr, true);
        
        // 发送数据
        i2c_master_write_byte(cmd, data, true);
        
        // 停止传输
        i2c_master_stop(cmd);

        // 执行传输
        ret = i2c_master_cmd_begin(driver->i2c_port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
        
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK) {
            ESP_LOGD(TAG, "写入寄存器成功 - 设备:0x%02X, 寄存器:0x%02X, 数据:0x%02X", 
                     device_addr, reg_addr, data);
            return 0;
        }

        retry_count++;
        ESP_LOGW(TAG, "写入寄存器失败，重试 %d/%d - 错误: %s", 
                 retry_count, I2C_MAX_RETRIES, esp_err_to_name(ret));
        
        if (retry_count < I2C_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(10)); // 延时10ms后重试
        }
        
    } while (retry_count < I2C_MAX_RETRIES);

    ESP_LOGE(TAG, "写入寄存器最终失败 - 设备:0x%02X, 寄存器:0x%02X", device_addr, reg_addr);
    return -ERROR_I2C_INIT_FAILED;
}

int i2c_driver_read_register(struct i2c_driver *driver, uint8_t device_addr, 
                             uint8_t reg_addr, uint8_t *data)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "I2C驱动未初始化");
        return -ERROR_I2C_INIT_FAILED;
    }

    if (!data) {
        ESP_LOGE(TAG, "数据指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    int retry_count = 0;
    esp_err_t ret;

    do {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        if (!cmd) {
            ESP_LOGE(TAG, "创建I2C命令链接失败");
            return -ERROR_MEMORY_ALLOCATION_FAILED;
        }

        // 第一阶段：写入寄存器地址
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_write_byte(cmd, reg_addr, true);
        
        // 第二阶段：读取数据
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);
        i2c_master_read_byte(cmd, data, I2C_MASTER_NACK);
        i2c_master_stop(cmd);

        // 执行传输
        ret = i2c_master_cmd_begin(driver->i2c_port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
        
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK) {
            ESP_LOGD(TAG, "读取寄存器成功 - 设备:0x%02X, 寄存器:0x%02X, 数据:0x%02X", 
                     device_addr, reg_addr, *data);
            return 0;
        }

        retry_count++;
        ESP_LOGW(TAG, "读取寄存器失败，重试 %d/%d - 错误: %s", 
                 retry_count, I2C_MAX_RETRIES, esp_err_to_name(ret));
        
        if (retry_count < I2C_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(10)); // 延时10ms后重试
        }
        
    } while (retry_count < I2C_MAX_RETRIES);

    ESP_LOGE(TAG, "读取寄存器最终失败 - 设备:0x%02X, 寄存器:0x%02X", device_addr, reg_addr);
    return -ERROR_I2C_INIT_FAILED;
}

int i2c_driver_read_multiple_registers(struct i2c_driver *driver, uint8_t device_addr, 
                                       uint8_t reg_addr, uint8_t *data, size_t length)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "I2C驱动未初始化");
        return -ERROR_I2C_INIT_FAILED;
    }

    if (!data || length == 0) {
        ESP_LOGE(TAG, "数据指针为空或长度为0");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    int retry_count = 0;
    esp_err_t ret;

    do {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        if (!cmd) {
            ESP_LOGE(TAG, "创建I2C命令链接失败");
            return -ERROR_MEMORY_ALLOCATION_FAILED;
        }

        // 第一阶段：写入寄存器地址
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_write_byte(cmd, reg_addr, true);
        
        // 第二阶段：读取多个字节
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (device_addr << 1) | I2C_MASTER_READ, true);
        
        if (length > 1) {
            i2c_master_read(cmd, data, length - 1, I2C_MASTER_ACK);
        }
        i2c_master_read_byte(cmd, data + length - 1, I2C_MASTER_NACK);
        i2c_master_stop(cmd);

        // 执行传输
        ret = i2c_master_cmd_begin(driver->i2c_port, cmd, pdMS_TO_TICKS(I2C_TIMEOUT_MS));
        
        i2c_cmd_link_delete(cmd);

        if (ret == ESP_OK) {
            ESP_LOGD(TAG, "读取多个寄存器成功 - 设备:0x%02X, 起始寄存器:0x%02X, 长度:%d", 
                     device_addr, reg_addr, length);
            return 0;
        }

        retry_count++;
        ESP_LOGW(TAG, "读取多个寄存器失败，重试 %d/%d - 错误: %s", 
                 retry_count, I2C_MAX_RETRIES, esp_err_to_name(ret));
        
        if (retry_count < I2C_MAX_RETRIES) {
            vTaskDelay(pdMS_TO_TICKS(10)); // 延时10ms后重试
        }
        
    } while (retry_count < I2C_MAX_RETRIES);

    ESP_LOGE(TAG, "读取多个寄存器最终失败 - 设备:0x%02X, 起始寄存器:0x%02X", device_addr, reg_addr);
    return -ERROR_I2C_INIT_FAILED;
}

int i2c_driver_deinit(struct i2c_driver *driver)
{
    if (!driver) {
        ESP_LOGE(TAG, "驱动指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    if (!driver->is_initialized) {
        ESP_LOGW(TAG, "I2C驱动未初始化");
        return 0;
    }

    esp_err_t ret = i2c_driver_delete(driver->i2c_port);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C驱动删除失败: %s", esp_err_to_name(ret));
        return -ERROR_I2C_INIT_FAILED;
    }

    driver->is_initialized = false;
    ESP_LOGI(TAG, "I2C驱动反初始化成功");
    
    return 0;
}
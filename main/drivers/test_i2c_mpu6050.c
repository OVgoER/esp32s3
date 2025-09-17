#include "drivers/i2c_driver.h"
#include "drivers/mpu6050_driver.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "I2C_MPU6050_TEST";

/**
 * @brief 测试I2C和MPU6050驱动功能
 * @return 0成功，负数为错误代码
 */
int test_i2c_mpu6050_drivers(void)
{
    ESP_LOGI(TAG, "开始I2C和MPU6050驱动测试");
    
    // 初始化I2C驱动
    struct i2c_driver i2c_drv = {0};
    int ret = i2c_driver_init(&i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "I2C驱动初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C驱动初始化成功");

    // 初始化MPU6050驱动
    struct mpu6050_driver mpu_drv = {0};
    ret = mpu6050_driver_init(&mpu_drv, &i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "MPU6050驱动初始化失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ MPU6050驱动初始化成功");

    // 验证设备连接
    if (!mpu6050_driver_verify_device(&mpu_drv)) {
        ESP_LOGE(TAG, "MPU6050设备验证失败");
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_MPU6050_NOT_FOUND;
    }
    ESP_LOGI(TAG, "✓ MPU6050设备验证成功");

    // 配置运动检测
    ret = mpu6050_driver_configure_motion_detection(&mpu_drv, DEEP_SLEEP_THRESHOLD, MOTION_DURATION_MS);
    if (ret != 0) {
        ESP_LOGE(TAG, "运动检测配置失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动检测配置成功");

    // 启用运动中断
    ret = mpu6050_driver_enable_motion_interrupt(&mpu_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "启用运动中断失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动中断启用成功");

    // 测试加速度数据读取
    int16_t accel_data[3];
    ret = mpu6050_driver_read_acceleration(&mpu_drv, accel_data);
    if (ret != 0) {
        ESP_LOGE(TAG, "读取加速度数据失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 加速度数据读取成功 - X:%d, Y:%d, Z:%d", 
             accel_data[0], accel_data[1], accel_data[2]);

    // 测试阈值切换
    ret = mpu6050_driver_set_threshold_for_state(&mpu_drv, STATE_ACTIVE);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置ACTIVE状态阈值失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ ACTIVE状态阈值设置成功");

    ret = mpu6050_driver_set_threshold_for_state(&mpu_drv, STATE_DEEP_SLEEP);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置DEEP_SLEEP状态阈值失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ DEEP_SLEEP状态阈值设置成功");

    // 测试中断状态检查和清除
    bool motion_detected = mpu6050_driver_is_motion_detected(&mpu_drv);
    ESP_LOGI(TAG, "✓ 运动检测状态: %s", motion_detected ? "检测到运动" : "无运动");

    ret = mpu6050_driver_clear_interrupt_flag(&mpu_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "清除中断标志失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 中断标志清除成功");

    // 清理资源
    ret = i2c_driver_deinit(&i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "I2C驱动反初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ I2C驱动反初始化成功");

    ESP_LOGI(TAG, "🎉 所有I2C和MPU6050驱动测试通过！");
    return 0;
}
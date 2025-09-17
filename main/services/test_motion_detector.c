#include "services/motion_detector.h"
#include "drivers/i2c_driver.h"
#include "drivers/mpu6050_driver.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "MOTION_DETECTOR_TEST";

/**
 * @brief 测试运动检测服务功能
 * @return 0成功，负数为错误代码
 */
int test_motion_detector_service(void)
{
    ESP_LOGI(TAG, "开始运动检测服务测试");
    
    // 初始化I2C驱动
    struct i2c_driver i2c_drv = {0};
    int ret = i2c_driver_init(&i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "I2C驱动初始化失败: %d", ret);
        return ret;
    }

    // 初始化MPU6050驱动
    struct mpu6050_driver mpu_drv = {0};
    ret = mpu6050_driver_init(&mpu_drv, &i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "MPU6050驱动初始化失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }

    // 初始化运动检测器
    struct motion_detector detector = {0};
    ret = motion_detector_init(&detector, &mpu_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "运动检测器初始化失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动检测器初始化成功");

    // 测试Deep-sleep状态阈值设置
    ret = motion_detector_set_threshold(&detector, STATE_DEEP_SLEEP);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置Deep-sleep阈值失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ Deep-sleep阈值设置成功 (高灵敏度: %d LSB)", DEEP_SLEEP_THRESHOLD);

    // 验证阈值是否正确设置
    if (detector.current_config.motion_threshold != DEEP_SLEEP_THRESHOLD) {
        ESP_LOGE(TAG, "Deep-sleep阈值验证失败 - 期望:%d, 实际:%d", 
                 DEEP_SLEEP_THRESHOLD, detector.current_config.motion_threshold);
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }

    // 测试Active状态阈值设置
    ret = motion_detector_set_threshold(&detector, STATE_ACTIVE);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置Active阈值失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ Active阈值设置成功 (低灵敏度: %d LSB)", ACTIVE_THRESHOLD);

    // 验证阈值是否正确设置
    if (detector.current_config.motion_threshold != ACTIVE_THRESHOLD) {
        ESP_LOGE(TAG, "Active阈值验证失败 - 期望:%d, 实际:%d", 
                 ACTIVE_THRESHOLD, detector.current_config.motion_threshold);
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }

    // 测试Connected状态阈值设置（应该与Active相同）
    ret = motion_detector_set_threshold(&detector, STATE_CONNECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置Connected阈值失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ Connected阈值设置成功");

    // 测试无效状态处理
    ret = motion_detector_set_threshold(&detector, STATE_ERROR);
    if (ret == 0) {
        ESP_LOGE(TAG, "无效状态应该返回错误");
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效状态错误处理正确");

    // 测试运动中断启用
    ret = motion_detector_enable_interrupt(&detector);
    if (ret != 0) {
        ESP_LOGE(TAG, "启用运动中断失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动中断启用成功");

    // 测试运动检测状态读取
    bool motion_detected = motion_detector_is_motion_detected(&detector);
    ESP_LOGI(TAG, "✓ 运动检测状态读取成功: %s", motion_detected ? "检测到运动" : "无运动");

    // 测试中断标志清除
    ret = motion_detector_clear_interrupt_flag(&detector);
    if (ret != 0) {
        ESP_LOGE(TAG, "清除中断标志失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 中断标志清除成功");

    // 测试运动数据读取
    int16_t accel_data[3];
    ret = motion_detector_get_motion_data(&detector, accel_data);
    if (ret != 0) {
        ESP_LOGE(TAG, "读取运动数据失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动数据读取成功 - X:%d, Y:%d, Z:%d", 
             accel_data[0], accel_data[1], accel_data[2]);

    // 测试自定义参数配置
    uint8_t custom_threshold = 50;
    uint8_t custom_duration = 20;
    ret = motion_detector_configure_parameters(&detector, custom_threshold, custom_duration);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置自定义参数失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 自定义参数配置成功 - 阈值:%d, 持续时间:%dms", 
             custom_threshold, custom_duration);

    // 验证自定义参数是否正确设置
    if (detector.current_config.motion_threshold != custom_threshold ||
        detector.current_config.motion_duration != custom_duration) {
        ESP_LOGE(TAG, "自定义参数验证失败");
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }

    // 测试无效参数处理
    ret = motion_detector_configure_parameters(&detector, 0, 10); // 无效阈值
    if (ret == 0) {
        ESP_LOGE(TAG, "无效阈值应该返回错误");
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }

    ret = motion_detector_configure_parameters(&detector, 10, 0); // 无效持续时间
    if (ret == 0) {
        ESP_LOGE(TAG, "无效持续时间应该返回错误");
        i2c_driver_deinit(&i2c_drv);
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效参数错误处理正确");

    // 测试运动中断禁用
    ret = motion_detector_disable_interrupt(&detector);
    if (ret != 0) {
        ESP_LOGE(TAG, "禁用运动中断失败: %d", ret);
        i2c_driver_deinit(&i2c_drv);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 运动中断禁用成功");

    // 测试阈值动态切换性能
    ESP_LOGI(TAG, "开始阈值动态切换性能测试...");
    uint32_t start_time = xTaskGetTickCount();
    
    for (int i = 0; i < 10; i++) {
        ret = motion_detector_set_threshold(&detector, STATE_DEEP_SLEEP);
        if (ret != 0) {
            ESP_LOGE(TAG, "阈值切换失败: %d", ret);
            i2c_driver_deinit(&i2c_drv);
            return ret;
        }
        
        ret = motion_detector_set_threshold(&detector, STATE_ACTIVE);
        if (ret != 0) {
            ESP_LOGE(TAG, "阈值切换失败: %d", ret);
            i2c_driver_deinit(&i2c_drv);
            return ret;
        }
    }
    
    uint32_t end_time = xTaskGetTickCount();
    uint32_t duration_ms = (end_time - start_time) * portTICK_PERIOD_MS;
    ESP_LOGI(TAG, "✓ 阈值动态切换性能测试完成 - 20次切换耗时:%lums (平均%.1fms/次)", 
             duration_ms, (float)duration_ms / 20.0f);

    // 清理资源
    ret = i2c_driver_deinit(&i2c_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "I2C驱动反初始化失败: %d", ret);
        return ret;
    }

    ESP_LOGI(TAG, "🎉 所有运动检测服务测试通过！");
    return 0;
}
#include "drivers/gpio_driver.h"
#include "services/led_indicator.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "GPIO_LED_TEST";

/**
 * @brief 测试GPIO和LED功能
 * @return 0成功，负数为错误代码
 */
int test_gpio_led_drivers(void)
{
    ESP_LOGI(TAG, "开始GPIO和LED驱动测试");
    
    // 初始化GPIO驱动
    struct gpio_driver gpio_drv = {0};
    int ret = gpio_driver_init(&gpio_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "GPIO驱动初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ GPIO驱动初始化成功");

    // 测试LED控制功能
    ESP_LOGI(TAG, "测试基础LED控制...");
    
    // 测试绿色LED
    ret = gpio_driver_control_led(&gpio_drv, LED_STATUS_PIN, true);
    if (ret != 0) {
        ESP_LOGE(TAG, "点亮绿色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 绿色LED点亮");
    vTaskDelay(pdMS_TO_TICKS(500));
    
    ret = gpio_driver_control_led(&gpio_drv, LED_STATUS_PIN, false);
    if (ret != 0) {
        ESP_LOGE(TAG, "熄灭绿色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 绿色LED熄灭");

    // 测试黄色LED
    ret = gpio_driver_control_led(&gpio_drv, LED_BLE_PIN, true);
    if (ret != 0) {
        ESP_LOGE(TAG, "点亮黄色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 黄色LED点亮");
    vTaskDelay(pdMS_TO_TICKS(500));
    
    ret = gpio_driver_control_led(&gpio_drv, LED_BLE_PIN, false);
    if (ret != 0) {
        ESP_LOGE(TAG, "熄灭黄色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 黄色LED熄灭");

    // 测试红色LED
    ret = gpio_driver_control_led(&gpio_drv, LED_ERROR_PIN, true);
    if (ret != 0) {
        ESP_LOGE(TAG, "点亮红色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 红色LED点亮");
    vTaskDelay(pdMS_TO_TICKS(500));
    
    ret = gpio_driver_control_led(&gpio_drv, LED_ERROR_PIN, false);
    if (ret != 0) {
        ESP_LOGE(TAG, "熄灭红色LED失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 红色LED熄灭");

    // 测试LED闪烁功能
    ESP_LOGI(TAG, "测试LED闪烁功能...");
    ret = gpio_driver_blink_led(&gpio_drv, LED_STATUS_PIN, 200);
    if (ret != 0) {
        ESP_LOGE(TAG, "LED闪烁测试失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ LED闪烁功能正常");

    // 测试无效LED引脚处理
    ret = gpio_driver_control_led(&gpio_drv, GPIO_NUM_MAX, true);
    if (ret == 0) {
        ESP_LOGE(TAG, "无效LED引脚应该返回错误");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效LED引脚错误处理正确");

    // 测试中断引脚状态读取
    uint32_t int_level = gpio_driver_get_level(&gpio_drv, MPU6050_INT_PIN);
    ESP_LOGI(TAG, "✓ 中断引脚GPIO%d电平: %lu", MPU6050_INT_PIN, int_level);

    // 初始化LED指示器
    struct led_indicator indicator = {0};
    ret = led_indicator_init(&indicator, &gpio_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "LED指示器初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ LED指示器初始化成功");

    // 测试初始化成功指示
    ESP_LOGI(TAG, "测试初始化成功指示...");
    ret = led_indicator_show_init_success(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示初始化成功指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2500)); // 等待指示完成
    ESP_LOGI(TAG, "✓ 初始化成功指示测试完成");

    // 测试运动检测指示
    ESP_LOGI(TAG, "测试运动检测指示...");
    ret = led_indicator_show_motion_detected(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示运动检测指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1500)); // 等待指示完成
    ESP_LOGI(TAG, "✓ 运动检测指示测试完成");

    // 测试活跃状态指示
    ESP_LOGI(TAG, "测试活跃状态指示...");
    ret = led_indicator_show_active_state(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示活跃状态指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2000)); // 观察闪烁
    ESP_LOGI(TAG, "✓ 活跃状态指示测试完成");

    // 停止活跃状态指示
    ret = led_indicator_stop_all(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "停止LED指示失败: %d", ret);
        return ret;
    }

    // 测试连接状态指示
    ESP_LOGI(TAG, "测试连接状态指示...");
    ret = led_indicator_show_connected_state(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示连接状态指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(3000)); // 观察同步闪烁
    ESP_LOGI(TAG, "✓ 连接状态指示测试完成");

    // 停止连接状态指示
    ret = led_indicator_stop_all(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "停止LED指示失败: %d", ret);
        return ret;
    }

    // 测试错误指示
    ESP_LOGI(TAG, "测试错误指示...");
    ret = led_indicator_show_error(&indicator, ERROR_I2C_INIT_FAILED);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示I2C错误指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(3500)); // 等待三次闪烁完成
    ESP_LOGI(TAG, "✓ I2C错误指示测试完成");

    ret = led_indicator_show_error(&indicator, ERROR_BLE_INIT_FAILED);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示BLE错误指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(3500)); // 等待三次闪烁完成
    ESP_LOGI(TAG, "✓ BLE错误指示测试完成");

    ret = led_indicator_show_error(&indicator, ERROR_CONFIG_INVALID);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示配置错误指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(3500)); // 等待三次闪烁完成
    ESP_LOGI(TAG, "✓ 配置错误指示测试完成");

    // 测试通用错误指示
    ret = led_indicator_show_error(&indicator, ERROR_MEMORY_ALLOCATION_FAILED);
    if (ret != 0) {
        ESP_LOGE(TAG, "显示通用错误指示失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2000)); // 观察常亮
    ESP_LOGI(TAG, "✓ 通用错误指示测试完成");

    // 最终清理
    ret = led_indicator_stop_all(&indicator);
    if (ret != 0) {
        ESP_LOGE(TAG, "最终清理失败: %d", ret);
        return ret;
    }

    // 测试LED模式设置
    ESP_LOGI(TAG, "测试LED模式设置...");
    
    // 测试慢闪烁
    ret = led_indicator_set_pattern(&indicator, LED_STATUS_PIN, LED_PATTERN_BLINK_SLOW, 2000);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置慢闪烁模式失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2500));
    ESP_LOGI(TAG, "✓ 慢闪烁模式测试完成");

    // 测试快闪烁
    ret = led_indicator_set_pattern(&indicator, LED_BLE_PIN, LED_PATTERN_BLINK_FAST, 1500);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置快闪烁模式失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "✓ 快闪烁模式测试完成");

    // 测试脉冲模式
    ret = led_indicator_set_pattern(&indicator, LED_ERROR_PIN, LED_PATTERN_PULSE, 0);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置脉冲模式失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGI(TAG, "✓ 脉冲模式测试完成");

    // 测试三次闪烁模式
    ret = led_indicator_set_pattern(&indicator, LED_STATUS_PIN, LED_PATTERN_TRIPLE_BLINK, 0);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置三次闪烁模式失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "✓ 三次闪烁模式测试完成");

    // 测试无效模式处理
    ret = led_indicator_set_pattern(&indicator, LED_STATUS_PIN, (enum led_pattern)99, 1000);
    if (ret == 0) {
        ESP_LOGE(TAG, "无效LED模式应该返回错误");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效LED模式错误处理正确");

    // 最终清理
    led_indicator_stop_all(&indicator);

    ESP_LOGI(TAG, "🎉 所有GPIO和LED驱动测试通过！");
    return 0;
}
#include "services/power_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_sleep.h"

static const char *TAG = "POWER_MANAGER_TEST";

/**
 * @brief 测试电源管理服务功能
 * @return 0成功，负数为错误代码
 */
int test_power_manager_service(void)
{
    ESP_LOGI(TAG, "开始电源管理服务测试");
    
    // 初始化电源管理器
    struct power_manager pm = {0};
    int ret = power_manager_init(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "电源管理器初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 电源管理器初始化成功");

    // 测试唤醒原因检测
    esp_sleep_wakeup_cause_t wakeup_cause = power_manager_get_wakeup_cause();
    ESP_LOGI(TAG, "✓ 唤醒原因检测成功: %d", wakeup_cause);

    // 验证唤醒原因的合理性
    if (wakeup_cause < ESP_SLEEP_WAKEUP_UNDEFINED || wakeup_cause > ESP_SLEEP_WAKEUP_ALL) {
        ESP_LOGE(TAG, "无效的唤醒原因: %d", wakeup_cause);
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    // 测试电源域优化配置
    ret = power_manager_optimize_power_domains(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "电源域优化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 电源域优化配置成功");

    // 测试超低功耗模式配置
    ret = power_manager_configure_ultra_low_power(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "超低功耗模式配置失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 超低功耗模式配置成功");

    // 测试唤醒源配置
    ret = power_manager_configure_wakeup_source(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "唤醒源配置失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 唤醒源配置成功");

    // 测试GPIO隔离功能
    ret = power_manager_isolate_unused_gpios();
    if (ret != 0) {
        ESP_LOGE(TAG, "GPIO隔离失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 未使用GPIO隔离成功");

    // 测试外设禁用功能
    ret = power_manager_disable_unused_peripherals();
    if (ret != 0) {
        ESP_LOGE(TAG, "外设禁用失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 未使用外设禁用成功");

    // 测试电源域配置验证
    ESP_LOGI(TAG, "验证电源域配置...");
    
    // 验证深度睡眠配置
    if (pm.deep_sleep_config.rtc_periph != ESP_PD_OPTION_ON) {
        ESP_LOGE(TAG, "RTC外设电源域配置错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    
    if (pm.deep_sleep_config.rtc_slow_mem != ESP_PD_OPTION_ON) {
        ESP_LOGE(TAG, "RTC慢速内存电源域配置错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    
    if (pm.deep_sleep_config.rtc_fast_mem != ESP_PD_OPTION_OFF) {
        ESP_LOGE(TAG, "RTC快速内存电源域配置错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    
    if (pm.deep_sleep_config.xtal != ESP_PD_OPTION_OFF) {
        ESP_LOGE(TAG, "晶振电源域配置错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    
    ESP_LOGI(TAG, "✓ 电源域配置验证通过");

    // 测试重复初始化处理
    ret = power_manager_init(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复初始化处理失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复初始化处理正确");

    // 测试空指针处理
    ret = power_manager_init(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 空指针错误处理正确");

    ret = power_manager_configure_wakeup_source(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 唤醒源配置空指针处理正确");

    ret = power_manager_enter_deep_sleep(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 深度睡眠空指针处理正确");

    // 测试未初始化状态处理
    struct power_manager uninit_pm = {0};
    ret = power_manager_configure_wakeup_source(&uninit_pm);
    if (ret == 0) {
        ESP_LOGE(TAG, "未初始化状态应该返回错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    ESP_LOGI(TAG, "✓ 未初始化状态错误处理正确");

    ret = power_manager_enter_deep_sleep(&uninit_pm);
    if (ret == 0) {
        ESP_LOGE(TAG, "未初始化状态应该返回错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    ESP_LOGI(TAG, "✓ 深度睡眠未初始化处理正确");

    // 测试多次唤醒原因检测
    ESP_LOGI(TAG, "测试多次唤醒原因检测...");
    for (int i = 0; i < 5; i++) {
        esp_sleep_wakeup_cause_t cause = power_manager_get_wakeup_cause();
        if (cause != wakeup_cause) {
            ESP_LOGE(TAG, "唤醒原因不一致: 期望%d, 实际%d", wakeup_cause, cause);
            return -ERROR_POWER_MANAGEMENT_FAILED;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    ESP_LOGI(TAG, "✓ 多次唤醒原因检测一致");

    // 测试电源管理器状态验证
    if (!pm.is_initialized) {
        ESP_LOGE(TAG, "电源管理器初始化状态错误");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    ESP_LOGI(TAG, "✓ 电源管理器状态验证通过");

    // 注意：实际的深度睡眠测试会导致系统重启，所以在单元测试中不执行
    ESP_LOGI(TAG, "⚠️  深度睡眠功能测试跳过（会导致系统重启）");
    ESP_LOGI(TAG, "    实际使用时调用 power_manager_enter_deep_sleep() 会进入深度睡眠");

    // 测试功能完整性检查
    ESP_LOGI(TAG, "执行功能完整性检查...");
    
    // 检查所有必要的配置是否已完成
    bool config_complete = true;
    
    if (pm.deep_sleep_config.rtc_periph == 0 && 
        pm.deep_sleep_config.rtc_slow_mem == 0 && 
        pm.deep_sleep_config.rtc_fast_mem == 0 && 
        pm.deep_sleep_config.xtal == 0) {
        ESP_LOGE(TAG, "电源域配置未完成");
        config_complete = false;
    }
    
    if (!pm.is_initialized) {
        ESP_LOGE(TAG, "初始化状态错误");
        config_complete = false;
    }
    
    if (!config_complete) {
        ESP_LOGE(TAG, "功能完整性检查失败");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }
    
    ESP_LOGI(TAG, "✓ 功能完整性检查通过");

    ESP_LOGI(TAG, "🎉 所有电源管理服务测试通过！");
    ESP_LOGI(TAG, "电源管理器已准备好用于实际的深度睡眠操作");
    
    return 0;
}
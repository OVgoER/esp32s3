#include <stdio.h>
#include "system_types.h"
#include "managers/ble_manager.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BLE_BROADCAST_TEST";

/**
 * @brief 直接测试BLE广播功能
 * 
 * 这个测试跳过状态机，直接测试BLE管理器的广播功能
 */
int run_direct_ble_broadcast_test(void)
{
    ESP_LOGI(TAG, "🔍 开始直接BLE广播测试");
    ESP_LOGI(TAG, "目标: 验证BLE管理器能否独立启动广播");
    ESP_LOGI(TAG, "========================================");
    
    int test_failures = 0;
    
    // 1. 初始化NVS（BLE需要）
    ESP_LOGI(TAG, "步骤1: 初始化NVS");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ NVS初始化失败: %s", esp_err_to_name(ret));
        test_failures++;
        return test_failures;
    }
    ESP_LOGI(TAG, "✅ NVS初始化成功");
    
    // 2. 创建BLE管理器实例
    ESP_LOGI(TAG, "步骤2: 创建BLE管理器实例");
    static struct ble_manager ble_mgr = {0};
    
    // 3. 初始化BLE管理器
    ESP_LOGI(TAG, "步骤3: 初始化BLE管理器");
    int ble_ret = ble_manager_init(&ble_mgr);
    if (ble_ret != 0) {
        ESP_LOGE(TAG, "❌ BLE管理器初始化失败: %d", ble_ret);
        test_failures++;
        return test_failures;
    }
    ESP_LOGI(TAG, "✅ BLE管理器初始化成功");
    
    // 4. 等待BLE初始化完成
    ESP_LOGI(TAG, "步骤4: 等待BLE初始化完成");
    vTaskDelay(pdMS_TO_TICKS(2000));  // 等待2秒
    ESP_LOGI(TAG, "✅ BLE初始化等待完成");
    
    // 5. 启动BLE广播
    ESP_LOGI(TAG, "步骤5: 启动BLE广播");
    ble_ret = ble_manager_start_advertising(&ble_mgr);
    if (ble_ret != 0) {
        ESP_LOGE(TAG, "❌ BLE广播启动失败: %d", ble_ret);
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ BLE广播启动请求成功");
    }
    
    // 6. 等待广播启动并运行
    ESP_LOGI(TAG, "步骤6: 等待广播启动并运行 (15秒)");
    ESP_LOGI(TAG, "在这15秒内，请使用PC端工具扫描设备:");
    ESP_LOGI(TAG, "  python contrib/PC/BLE_Connection_Diagnosis.py");
    ESP_LOGI(TAG, "或者使用手机蓝牙扫描功能查找 'ESP32S3_IMU_SENSOR'");
    
    for (int i = 15; i > 0; i--) {
        ESP_LOGI(TAG, "⏰ 广播测试倒计时: %d秒", i);
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        // 每5秒检查一次广播状态
        if (i % 5 == 0) {
            ESP_LOGI(TAG, "📊 当前广播状态: %s", 
                     ble_mgr.is_advertising ? "正在广播" : "未在广播");
            ESP_LOGI(TAG, "📊 当前连接状态: %s", 
                     ble_mgr.is_connected ? "已连接" : "未连接");
            ESP_LOGI(TAG, "📊 当前广播阶段: %lu", ble_mgr.current_advertising_phase);
        }
    }
    
    // 7. 检查广播状态
    ESP_LOGI(TAG, "步骤7: 检查最终广播状态");
    if (!ble_mgr.is_advertising) {
        ESP_LOGW(TAG, "⚠️  广播可能已超时停止（这是正常的12秒超时机制）");
    } else {
        ESP_LOGI(TAG, "✅ 广播仍在运行");
    }
    
    // 8. 停止广播
    ESP_LOGI(TAG, "步骤8: 停止BLE广播");
    ble_ret = ble_manager_stop_advertising(&ble_mgr);
    if (ble_ret != 0) {
        ESP_LOGE(TAG, "❌ BLE广播停止失败: %d", ble_ret);
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ BLE广播停止成功");
    }
    
    // 9. 测试结果汇总
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🏁 直接BLE广播测试完成");
    ESP_LOGI(TAG, "测试失败数: %d", test_failures);
    
    if (test_failures == 0) {
        ESP_LOGI(TAG, "🎉 所有测试通过！");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "✅ BLE管理器功能正常");
        ESP_LOGI(TAG, "✅ 设备名称: %s", BLE_DEVICE_NAME);
        ESP_LOGI(TAG, "✅ 广播启动和停止功能正常");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "如果PC端仍无法找到设备，可能的原因:");
        ESP_LOGI(TAG, "1. 广播超时（12秒后自动停止）");
        ESP_LOGI(TAG, "2. PC端蓝牙适配器问题");
        ESP_LOGI(TAG, "3. 距离或信号干扰问题");
        ESP_LOGI(TAG, "4. 设备名称或UUID不匹配");
    } else {
        ESP_LOGE(TAG, "❌ 测试失败，BLE功能存在问题");
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "可能的问题:");
        ESP_LOGE(TAG, "1. ESP32S3蓝牙硬件问题");
        ESP_LOGE(TAG, "2. ESP-IDF配置问题");
        ESP_LOGE(TAG, "3. BLE协议栈初始化失败");
        ESP_LOGE(TAG, "4. 内存不足或资源冲突");
    }
    
    return test_failures;
}

/**
 * @brief 测试主函数
 */
void app_main(void)
{
    ESP_LOGI(TAG, "🚀 ESP32S3 直接BLE广播测试");
    ESP_LOGI(TAG, "版本: 1.0");
    ESP_LOGI(TAG, "目标: 跳过状态机，直接测试BLE广播功能");
    ESP_LOGI(TAG, "");
    
    // 运行测试
    int result = run_direct_ble_broadcast_test();
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🏁 测试完成，结果: %s", 
             (result == 0) ? "成功" : "失败");
    ESP_LOGI(TAG, "失败数: %d", result);
    
    // 测试完成后进入无限循环
    ESP_LOGI(TAG, "测试完成，系统将保持运行状态");
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "系统运行中...");
    }
}
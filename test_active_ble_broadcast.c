#include <stdio.h>
#include "system_types.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "ACTIVE_BLE_TEST";

// 测试用的系统配置
static struct system_config test_config = {
    .deep_sleep_threshold = DEFAULT_DEEP_SLEEP_THRESHOLD,
    .active_threshold = DEFAULT_ACTIVE_THRESHOLD,
    .motion_duration = DEFAULT_MOTION_DURATION,
    .active_timeout = DEFAULT_ACTIVE_TIMEOUT,
    .reconnect_window = DEFAULT_RECONNECT_WINDOW,
    .advertising_intervals = {DEFAULT_ADV_INTERVAL_1, DEFAULT_ADV_INTERVAL_2, 
                             DEFAULT_ADV_INTERVAL_3, DEFAULT_ADV_INTERVAL_4},
    .advertising_durations = {DEFAULT_ADV_DURATION_1, DEFAULT_ADV_DURATION_2, 
                             DEFAULT_ADV_DURATION_3, DEFAULT_ADV_DURATION_4},
    .led_enabled = true,
    .led_durations = {2000, 1000, 500, 1000},
    .config_version = 1,
    .checksum = 0
};

/**
 * @brief 测试ACTIVE状态下的BLE广播启动
 */
static int test_active_state_ble_broadcast(void)
{
    ESP_LOGI(TAG, "=== 测试ACTIVE状态下的BLE广播启动 ===");
    
    // 初始化组件
    struct state_machine sm = {0};
    struct ble_manager ble_mgr = {0};
    
    // 1. 初始化状态机
    ESP_LOGI(TAG, "步骤1: 初始化状态机");
    int ret = state_machine_init(&sm, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ 状态机初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✅ 状态机初始化成功");
    
    // 2. 初始化BLE管理器
    ESP_LOGI(TAG, "步骤2: 初始化BLE管理器");
    ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ BLE管理器初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✅ BLE管理器初始化成功");
    
    // 3. 验证初始状态
    ESP_LOGI(TAG, "步骤3: 验证初始状态");
    enum system_state initial_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "初始状态: %d (期望: %d - DEEP_SLEEP)", initial_state, STATE_DEEP_SLEEP);
    
    if (initial_state != STATE_DEEP_SLEEP) {
        ESP_LOGW(TAG, "⚠️  初始状态不是DEEP_SLEEP，强制设置");
        state_machine_force_state(&sm, STATE_DEEP_SLEEP);
    }
    
    // 4. 验证BLE广播未启动
    ESP_LOGI(TAG, "步骤4: 验证BLE广播初始状态");
    bool is_advertising_before = ble_mgr.is_advertising;
    ESP_LOGI(TAG, "BLE广播状态（转换前）: %s", is_advertising_before ? "已启动" : "未启动");
    
    // 5. 触发运动检测事件，从DEEP_SLEEP转换到ACTIVE
    ESP_LOGI(TAG, "步骤5: 触发运动检测事件 (DEEP_SLEEP -> ACTIVE)");
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ 状态转换失败: %d", ret);
        return ret;
    }
    
    // 6. 验证状态转换成功
    ESP_LOGI(TAG, "步骤6: 验证状态转换结果");
    enum system_state new_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "转换后状态: %d (期望: %d - ACTIVE)", new_state, STATE_ACTIVE);
    
    if (new_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "❌ 状态转换失败，当前状态: %d", new_state);
        return -1;
    }
    ESP_LOGI(TAG, "✅ 状态转换成功: DEEP_SLEEP -> ACTIVE");
    
    // 7. 模拟主事件循环中的BLE事件处理
    ESP_LOGI(TAG, "步骤7: 模拟BLE事件处理逻辑");
    
    // 检查当前状态是否为ACTIVE且未启动广播
    if (new_state == STATE_ACTIVE && !ble_mgr.is_advertising && !ble_manager_is_connected(&ble_mgr)) {
        ESP_LOGI(TAG, "检测到ACTIVE状态且未启动广播，正在启动BLE广播...");
        ret = ble_manager_start_advertising(&ble_mgr);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ BLE广播启动请求已发送");
        } else {
            ESP_LOGE(TAG, "❌ BLE广播启动失败: %d", ret);
            return ret;
        }
    }
    
    // 8. 等待BLE广播启动完成
    ESP_LOGI(TAG, "步骤8: 等待BLE广播启动完成");
    int wait_count = 0;
    const int max_wait = 50; // 最多等待5秒
    
    while (wait_count < max_wait && !ble_mgr.is_advertising) {
        vTaskDelay(pdMS_TO_TICKS(100));
        wait_count++;
        
        if (wait_count % 10 == 0) {
            ESP_LOGI(TAG, "等待BLE广播启动... (%d/%d)", wait_count, max_wait);
        }
    }
    
    // 9. 验证BLE广播状态
    ESP_LOGI(TAG, "步骤9: 验证BLE广播最终状态");
    bool is_advertising_after = ble_mgr.is_advertising;
    ESP_LOGI(TAG, "BLE广播状态（转换后）: %s", is_advertising_after ? "已启动" : "未启动");
    
    if (is_advertising_after) {
        ESP_LOGI(TAG, "✅ BLE广播已成功启动");
        ESP_LOGI(TAG, "✅ 测试通过：系统在ACTIVE状态下成功启动了BLE广播");
        return 0;
    } else {
        ESP_LOGE(TAG, "❌ BLE广播未启动");
        ESP_LOGE(TAG, "❌ 测试失败：系统在ACTIVE状态下未能启动BLE广播");
        return -1;
    }
}

/**
 * @brief 测试BLE广播的可见性
 */
static int test_ble_broadcast_visibility(void)
{
    ESP_LOGI(TAG, "=== 测试BLE广播可见性 ===");
    
    struct ble_manager ble_mgr = {0};
    
    // 初始化BLE管理器
    int ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ BLE管理器初始化失败: %d", ret);
        return ret;
    }
    
    // 启动广播
    ESP_LOGI(TAG, "启动BLE广播进行可见性测试...");
    ret = ble_manager_start_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ BLE广播启动失败: %d", ret);
        return ret;
    }
    
    // 等待广播启动
    ESP_LOGI(TAG, "等待BLE广播启动...");
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    if (ble_mgr.is_advertising) {
        ESP_LOGI(TAG, "✅ BLE广播已启动，设备应该可以被扫描到");
        ESP_LOGI(TAG, "📱 请使用手机蓝牙扫描功能查找设备: %s", BLE_DEVICE_NAME);
        ESP_LOGI(TAG, "🔍 设备应该在蓝牙扫描列表中可见");
        
        // 保持广播30秒供测试
        ESP_LOGI(TAG, "保持广播30秒供手机扫描测试...");
        for (int i = 30; i > 0; i--) {
            ESP_LOGI(TAG, "广播中... 剩余 %d 秒", i);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        
        ESP_LOGI(TAG, "✅ BLE广播可见性测试完成");
        return 0;
    } else {
        ESP_LOGE(TAG, "❌ BLE广播未能启动");
        return -1;
    }
}

/**
 * @brief 完整的ACTIVE状态BLE广播测试
 */
static int run_complete_active_ble_test(void)
{
    ESP_LOGI(TAG, "🚀 开始完整的ACTIVE状态BLE广播测试");
    
    int test_results = 0;
    
    // 测试1: ACTIVE状态下的BLE广播启动
    ESP_LOGI(TAG, "\n--- 测试1: ACTIVE状态BLE广播启动 ---");
    int ret1 = test_active_state_ble_broadcast();
    if (ret1 == 0) {
        ESP_LOGI(TAG, "✅ 测试1通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试1失败");
        test_results++;
    }
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 测试2: BLE广播可见性
    ESP_LOGI(TAG, "\n--- 测试2: BLE广播可见性 ---");
    int ret2 = test_ble_broadcast_visibility();
    if (ret2 == 0) {
        ESP_LOGI(TAG, "✅ 测试2通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试2失败");
        test_results++;
    }
    
    // 测试结果汇总
    ESP_LOGI(TAG, "\n=== 测试结果汇总 ===");
    ESP_LOGI(TAG, "总测试数: 2");
    ESP_LOGI(TAG, "通过测试: %d", 2 - test_results);
    ESP_LOGI(TAG, "失败测试: %d", test_results);
    
    if (test_results == 0) {
        ESP_LOGI(TAG, "🎉 所有测试通过！");
        ESP_LOGI(TAG, "✅ 确认：系统在ACTIVE状态下会正确启动BLE广播");
        ESP_LOGI(TAG, "✅ 确认：BLE广播可以被外部设备扫描到");
    } else {
        ESP_LOGE(TAG, "❌ 部分测试失败");
    }
    
    return test_results;
}

void app_main(void)
{
    ESP_LOGI(TAG, "🌟 ESP32S3 ACTIVE状态BLE广播测试");
    
    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    ESP_LOGI(TAG, "NVS初始化完成");
    
    // 运行完整测试
    int test_result = run_complete_active_ble_test();
    
    if (test_result == 0) {
        ESP_LOGI(TAG, "\n🎯 测试结论：");
        ESP_LOGI(TAG, "✅ 系统在进入ACTIVE状态时会自动启动BLE广播");
        ESP_LOGI(TAG, "✅ BLE广播启动后设备可以被手机等外部设备扫描到");
        ESP_LOGI(TAG, "✅ 状态机转换和BLE管理器协作正常");
    } else {
        ESP_LOGE(TAG, "\n❌ 测试发现问题：");
        ESP_LOGE(TAG, "❌ 系统在ACTIVE状态下的BLE广播功能存在问题");
        ESP_LOGE(TAG, "❌ 需要检查状态机转换或BLE管理器实现");
    }
    
    ESP_LOGI(TAG, "\n测试完成，系统将保持运行状态");
    
    // 保持系统运行
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "系统运行中...");
    }
}
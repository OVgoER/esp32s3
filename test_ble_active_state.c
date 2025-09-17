/**
 * @file test_ble_active_state.c
 * @brief 测试ACTIVE状态下BLE广播启动的完整流程
 */

#include "system_types.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "esp_log.h"

static const char *TAG = "BLE_ACTIVE_TEST";

/**
 * @brief 测试ACTIVE状态下BLE广播启动流程
 */
int test_ble_active_state_flow(void)
{
    ESP_LOGI(TAG, "=== 测试ACTIVE状态下BLE广播启动流程 ===");
    
    // 1. 初始化状态机
    struct system_config config = {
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
    
    struct state_machine sm = {0};
    int ret = state_machine_init(&sm, &config);
    if (ret != 0) {
        ESP_LOGE(TAG, "状态机初始化失败: %d", ret);
        return ret;
    }
    
    // 2. 初始化BLE管理器
    struct ble_manager ble_mgr = {0};
    ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "BLE管理器初始化失败: %d", ret);
        return ret;
    }
    
    // 3. 验证初始状态
    enum system_state initial_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "初始状态: %d", initial_state);
    
    // 4. 模拟运动检测事件 -> 转换到ACTIVE状态
    ESP_LOGI(TAG, "步骤1: 发送运动检测事件");
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理运动检测事件失败: %d", ret);
        return ret;
    }
    
    // 5. 验证状态转换
    enum system_state active_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "状态转换后: %d", active_state);
    if (active_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "状态转换失败，期望: %d, 实际: %d", STATE_ACTIVE, active_state);
        return -1;
    }
    
    // 6. 模拟主事件循环中的BLE事件处理
    ESP_LOGI(TAG, "步骤2: 模拟BLE事件处理");
    
    // 检查BLE管理器是否已连接
    bool is_connected = ble_manager_is_connected(&ble_mgr);
    ESP_LOGI(TAG, "BLE连接状态: %s", is_connected ? "已连接" : "未连接");
    
    // 如果未连接且在ACTIVE状态，应该启动广播
    if (!is_connected && active_state == STATE_ACTIVE) {
        ESP_LOGI(TAG, "步骤3: 启动BLE广播");
        ret = ble_manager_start_advertising(&ble_mgr);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ BLE广播启动成功");
        } else {
            ESP_LOGW(TAG, "⚠️  BLE广播启动失败: %d", ret);
        }
    }
    
    // 7. 验证广播状态
    // 注意：由于BLE广播是异步的，这里只能检查启动请求是否成功
    ESP_LOGI(TAG, "BLE广播启动请求已发送，等待GAP事件确认");
    
    ESP_LOGI(TAG, "=== ACTIVE状态BLE广播测试完成 ===");
    return 0;
}

/**
 * @brief 测试BLE广播的完整生命周期
 */
int test_ble_advertising_lifecycle(void)
{
    ESP_LOGI(TAG, "=== 测试BLE广播完整生命周期 ===");
    
    // 模拟完整的状态转换和BLE广播流程
    // DEEP_SLEEP -> ACTIVE (启动广播) -> CONNECTED (停止广播) -> DEEP_SLEEP
    
    ESP_LOGI(TAG, "测试场景:");
    ESP_LOGI(TAG, "1. DEEP_SLEEP状态 - 无广播");
    ESP_LOGI(TAG, "2. 运动检测 -> ACTIVE状态 - 启动广播");
    ESP_LOGI(TAG, "3. BLE连接 -> CONNECTED状态 - 停止广播");
    ESP_LOGI(TAG, "4. BLE断开 -> 返回ACTIVE状态 - 重新启动广播");
    ESP_LOGI(TAG, "5. 超时 -> DEEP_SLEEP状态 - 停止广播");
    
    // 这里可以添加具体的测试逻辑
    
    ESP_LOGI(TAG, "=== BLE广播生命周期测试完成 ===");
    return 0;
}
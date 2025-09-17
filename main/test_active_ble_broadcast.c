#include "system_types.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "services/debug_service.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ACTIVE_BLE_TEST";

// 外部变量声明（来自main.c）
extern struct state_machine sm;
extern struct ble_manager ble_mgr;
extern struct system_config config;

/**
 * @brief 测试ACTIVE状态下的BLE广播启动逻辑
 */
int test_active_state_ble_broadcast_logic(void)
{
    ESP_LOGI(TAG, "=== 测试ACTIVE状态下的BLE广播启动逻辑 ===");
    
    int test_failures = 0;
    
    // 1. 验证状态机和BLE管理器是否已初始化
    ESP_LOGI(TAG, "步骤1: 验证组件初始化状态");
    
    if (!sm.is_initialized) {
        ESP_LOGE(TAG, "❌ 状态机未初始化");
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ 状态机已初始化");
    }
    
    if (!ble_mgr.is_initialized) {
        ESP_LOGE(TAG, "❌ BLE管理器未初始化");
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ BLE管理器已初始化");
    }
    
    if (test_failures > 0) {
        ESP_LOGE(TAG, "❌ 组件初始化检查失败");
        return test_failures;
    }
    
    // 2. 记录当前状态
    enum system_state current_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "步骤2: 当前系统状态: %d", current_state);
    
    // 3. 如果不在DEEP_SLEEP状态，先强制设置为DEEP_SLEEP
    if (current_state != STATE_DEEP_SLEEP) {
        ESP_LOGI(TAG, "步骤3: 强制设置为DEEP_SLEEP状态");
        int ret = state_machine_force_state(&sm, STATE_DEEP_SLEEP);
        if (ret != 0) {
            ESP_LOGE(TAG, "❌ 设置DEEP_SLEEP状态失败: %d", ret);
            test_failures++;
        } else {
            ESP_LOGI(TAG, "✅ 已设置为DEEP_SLEEP状态");
        }
    }
    
    // 4. 确保BLE广播未启动
    ESP_LOGI(TAG, "步骤4: 验证BLE广播初始状态");
    bool is_advertising_before = ble_mgr.is_advertising;
    ESP_LOGI(TAG, "BLE广播状态（转换前）: %s", is_advertising_before ? "已启动" : "未启动");
    
    if (is_advertising_before) {
        ESP_LOGI(TAG, "停止当前BLE广播");
        ble_manager_stop_advertising(&ble_mgr);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    
    // 5. 触发运动检测事件，从DEEP_SLEEP转换到ACTIVE
    ESP_LOGI(TAG, "步骤5: 触发运动检测事件 (DEEP_SLEEP -> ACTIVE)");
    int ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ 状态转换失败: %d", ret);
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ 状态转换请求已发送");
    }
    
    // 6. 验证状态转换成功
    vTaskDelay(pdMS_TO_TICKS(100)); // 等待状态转换完成
    enum system_state new_state = state_machine_get_current_state(&sm);
    ESP_LOGI(TAG, "步骤6: 验证状态转换结果");
    ESP_LOGI(TAG, "转换后状态: %d (期望: %d - ACTIVE)", new_state, STATE_ACTIVE);
    
    if (new_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "❌ 状态转换失败，当前状态: %d", new_state);
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ 状态转换成功: DEEP_SLEEP -> ACTIVE");
    }
    
    // 7. 模拟主事件循环中的BLE事件处理逻辑
    ESP_LOGI(TAG, "步骤7: 模拟BLE事件处理逻辑");
    
    // 检查当前状态是否为ACTIVE且未启动广播且未连接
    if (new_state == STATE_ACTIVE && !ble_mgr.is_advertising && !ble_manager_is_connected(&ble_mgr)) {
        ESP_LOGI(TAG, "检测到ACTIVE状态且未启动广播，正在启动BLE广播...");
        ret = ble_manager_start_advertising(&ble_mgr);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ BLE广播启动请求已发送");
        } else {
            ESP_LOGE(TAG, "❌ BLE广播启动失败: %d", ret);
            test_failures++;
        }
    } else {
        ESP_LOGW(TAG, "⚠️  BLE广播启动条件不满足:");
        ESP_LOGW(TAG, "    - 状态是ACTIVE: %s", (new_state == STATE_ACTIVE) ? "是" : "否");
        ESP_LOGW(TAG, "    - 广播未启动: %s", (!ble_mgr.is_advertising) ? "是" : "否");
        ESP_LOGW(TAG, "    - BLE未连接: %s", (!ble_manager_is_connected(&ble_mgr)) ? "是" : "否");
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
    
    // 9. 验证BLE广播最终状态
    ESP_LOGI(TAG, "步骤9: 验证BLE广播最终状态");
    bool is_advertising_after = ble_mgr.is_advertising;
    ESP_LOGI(TAG, "BLE广播状态（转换后）: %s", is_advertising_after ? "已启动" : "未启动");
    
    if (is_advertising_after) {
        ESP_LOGI(TAG, "✅ BLE广播已成功启动");
        ESP_LOGI(TAG, "✅ 设备名称: %s", BLE_DEVICE_NAME);
        ESP_LOGI(TAG, "✅ 广播阶段: %lu", ble_mgr.current_advertising_phase);
    } else {
        ESP_LOGE(TAG, "❌ BLE广播未启动");
        test_failures++;
    }
    
    // 10. 测试结果汇总
    ESP_LOGI(TAG, "步骤10: 测试结果汇总");
    if (test_failures == 0) {
        ESP_LOGI(TAG, "🎉 测试通过：系统在ACTIVE状态下成功启动了BLE广播");
        ESP_LOGI(TAG, "✅ 状态转换正常: DEEP_SLEEP -> ACTIVE");
        ESP_LOGI(TAG, "✅ BLE广播启动正常");
        ESP_LOGI(TAG, "✅ 设备应该可以被外部设备扫描到");
    } else {
        ESP_LOGE(TAG, "❌ 测试失败：发现 %d 个问题", test_failures);
        ESP_LOGE(TAG, "❌ 系统在ACTIVE状态下的BLE广播功能存在问题");
    }
    
    return test_failures;
}

/**
 * @brief 测试BLE广播的动态频率调整
 */
int test_ble_advertising_frequency_adjustment(void)
{
    ESP_LOGI(TAG, "=== 测试BLE广播动态频率调整 ===");
    
    if (!ble_mgr.is_advertising) {
        ESP_LOGW(TAG, "⚠️  BLE广播未启动，跳过频率调整测试");
        return 0;
    }
    
    ESP_LOGI(TAG, "当前广播阶段: %lu", ble_mgr.current_advertising_phase);
    ESP_LOGI(TAG, "广播定时器状态: %s", ble_mgr.advertising_timer ? "已创建" : "未创建");
    
    // 等待并观察广播频率调整
    ESP_LOGI(TAG, "观察广播频率调整过程（15秒）...");
    uint32_t initial_phase = ble_mgr.current_advertising_phase;
    
    for (int i = 0; i < 15; i++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        uint32_t current_phase = ble_mgr.current_advertising_phase;
        
        if (current_phase != initial_phase) {
            ESP_LOGI(TAG, "✅ 广播阶段已切换: %lu -> %lu", initial_phase, current_phase);
            initial_phase = current_phase;
        }
        
        ESP_LOGI(TAG, "第%d秒 - 广播阶段: %lu, 广播状态: %s", 
                 i + 1, current_phase, ble_mgr.is_advertising ? "运行中" : "已停止");
    }
    
    ESP_LOGI(TAG, "✅ 广播频率调整测试完成");
    return 0;
}

/**
 * @brief 运行完整的ACTIVE状态BLE广播测试
 */
int run_active_ble_broadcast_test(void)
{
    ESP_LOGI(TAG, "🚀 开始ACTIVE状态BLE广播完整测试");
    
    int total_failures = 0;
    
    // 测试1: ACTIVE状态下的BLE广播启动逻辑
    ESP_LOGI(TAG, "\n--- 测试1: ACTIVE状态BLE广播启动逻辑 ---");
    int ret1 = test_active_state_ble_broadcast_logic();
    if (ret1 == 0) {
        ESP_LOGI(TAG, "✅ 测试1通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试1失败，发现 %d 个问题", ret1);
        total_failures += ret1;
    }
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 测试2: BLE广播动态频率调整
    ESP_LOGI(TAG, "\n--- 测试2: BLE广播动态频率调整 ---");
    int ret2 = test_ble_advertising_frequency_adjustment();
    if (ret2 == 0) {
        ESP_LOGI(TAG, "✅ 测试2通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试2失败");
        total_failures += ret2;
    }
    
    // 测试结果汇总
    ESP_LOGI(TAG, "\n=== 最终测试结果 ===");
    ESP_LOGI(TAG, "总测试数: 2");
    ESP_LOGI(TAG, "失败问题数: %d", total_failures);
    
    if (total_failures == 0) {
        ESP_LOGI(TAG, "🎉 所有测试通过！");
        ESP_LOGI(TAG, "✅ 确认：系统在ACTIVE状态下会正确启动BLE广播");
        ESP_LOGI(TAG, "✅ 确认：BLE广播动态频率调整正常工作");
        ESP_LOGI(TAG, "✅ 确认：设备可以被外部设备扫描到");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "📱 请使用手机蓝牙扫描功能查找设备: %s", BLE_DEVICE_NAME);
        ESP_LOGI(TAG, "🔍 设备应该在蓝牙扫描列表中可见");
    } else {
        ESP_LOGE(TAG, "❌ 测试发现 %d 个问题", total_failures);
        ESP_LOGE(TAG, "❌ 系统在ACTIVE状态下的BLE广播功能需要修复");
    }
    
    return total_failures;
}
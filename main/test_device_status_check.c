#include "system_types.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "services/motion_detector.h"
#include "services/led_indicator.h"
#include "services/debug_service.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "DEVICE_STATUS_CHECK";

// 外部变量声明（来自main.c）
extern struct state_machine sm;
extern struct ble_manager ble_mgr;
extern struct motion_detector detector;
extern struct led_indicator indicator;

/**
 * @brief 检查设备当前状态
 */
static void check_device_status(void)
{
    ESP_LOGI(TAG, "=== 设备状态检查 ===");
    
    // 1. 检查状态机状态
    enum system_state current_state = state_machine_get_current_state(&sm);
    const char* state_names[] = {"DEEP_SLEEP", "ACTIVE", "CONNECTED", "ERROR"};
    const char* state_name = (current_state < 4) ? state_names[current_state] : "UNKNOWN";
    
    ESP_LOGI(TAG, "📊 系统状态: %s (%d)", state_name, current_state);
    
    // 2. 检查BLE管理器状态
    ESP_LOGI(TAG, "📡 BLE状态检查:");
    ESP_LOGI(TAG, "   - BLE已初始化: %s", ble_mgr.is_initialized ? "是" : "否");
    ESP_LOGI(TAG, "   - BLE正在广播: %s", ble_mgr.is_advertising ? "是" : "否");
    ESP_LOGI(TAG, "   - BLE已连接: %s", ble_manager_is_connected(&ble_mgr) ? "是" : "否");
    ESP_LOGI(TAG, "   - 广播阶段: %lu", ble_mgr.current_advertising_phase);
    ESP_LOGI(TAG, "   - GATT服务已创建: %s", ble_mgr.gatt_service_created ? "是" : "否");
    
    // 3. 检查运动检测器状态
    ESP_LOGI(TAG, "🏃 运动检测状态:");
    ESP_LOGI(TAG, "   - 运动检测器已初始化: %s", detector.is_initialized ? "是" : "否");
    ESP_LOGI(TAG, "   - 中断已启用: %s", detector.interrupt_enabled ? "是" : "否");
    
    // 4. 检查LED指示器状态
    ESP_LOGI(TAG, "💡 LED指示状态:");
    ESP_LOGI(TAG, "   - LED指示器已初始化: %s", indicator.is_initialized ? "是" : "否");
    
    // 5. 根据状态给出建议
    ESP_LOGI(TAG, "💡 状态分析和建议:");
    
    if (current_state == STATE_DEEP_SLEEP) {
        ESP_LOGW(TAG, "⚠️  设备处于DEEP_SLEEP状态，不会进行BLE广播");
        ESP_LOGI(TAG, "建议: 轻微晃动设备触发运动检测进入ACTIVE状态");
    } else if (current_state == STATE_ACTIVE) {
        if (ble_mgr.is_initialized && ble_mgr.is_advertising) {
            ESP_LOGI(TAG, "✅ 设备状态正常，正在进行BLE广播");
            ESP_LOGI(TAG, "设备名称: %s", BLE_DEVICE_NAME);
            ESP_LOGI(TAG, "PC端应该能够扫描到设备");
        } else if (!ble_mgr.is_initialized) {
            ESP_LOGE(TAG, "❌ BLE管理器未初始化，无法进行广播");
            ESP_LOGI(TAG, "建议: 检查BLE初始化错误日志");
        } else if (!ble_mgr.is_advertising) {
            ESP_LOGW(TAG, "⚠️  BLE已初始化但未广播");
            ESP_LOGI(TAG, "建议: 检查广播启动逻辑或广播是否已超时");
        }
    } else if (current_state == STATE_CONNECTED) {
        ESP_LOGI(TAG, "✅ 设备已连接，BLE广播已停止");
        ESP_LOGI(TAG, "这是正常行为，连接状态下不进行广播");
    } else if (current_state == STATE_ERROR) {
        ESP_LOGE(TAG, "❌ 设备处于错误状态");
        ESP_LOGI(TAG, "建议: 检查系统错误日志并重启设备");
    }
}

/**
 * @brief 强制触发运动检测进入ACTIVE状态
 */
static void force_trigger_motion_detection(void)
{
    ESP_LOGI(TAG, "=== 强制触发运动检测 ===");
    
    enum system_state current_state = state_machine_get_current_state(&sm);
    
    if (current_state == STATE_DEEP_SLEEP) {
        ESP_LOGI(TAG, "当前处于DEEP_SLEEP状态，触发运动检测事件...");
        
        // 触发运动检测事件
        int ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ 运动检测事件触发成功");
            
            // 等待状态转换完成
            vTaskDelay(pdMS_TO_TICKS(500));
            
            enum system_state new_state = state_machine_get_current_state(&sm);
            if (new_state == STATE_ACTIVE) {
                ESP_LOGI(TAG, "✅ 成功进入ACTIVE状态");
                
                // 显示运动检测LED指示
                led_indicator_show_motion_detected(&indicator);
                vTaskDelay(pdMS_TO_TICKS(1000));
                
                // 显示活跃状态LED指示
                led_indicator_show_active_state(&indicator);
                
            } else {
                ESP_LOGE(TAG, "❌ 状态转换失败，当前状态: %d", new_state);
            }
        } else {
            ESP_LOGE(TAG, "❌ 运动检测事件触发失败: %d", ret);
        }
    } else {
        ESP_LOGI(TAG, "当前不在DEEP_SLEEP状态，无需触发运动检测");
    }
}

/**
 * @brief 强制启动BLE广播
 */
static void force_start_ble_advertising(void)
{
    ESP_LOGI(TAG, "=== 强制启动BLE广播 ===");
    
    if (!ble_mgr.is_initialized) {
        ESP_LOGE(TAG, "❌ BLE管理器未初始化，无法启动广播");
        return;
    }
    
    if (ble_mgr.is_advertising) {
        ESP_LOGI(TAG, "BLE广播已在运行");
        return;
    }
    
    ESP_LOGI(TAG, "尝试启动BLE广播...");
    int ret = ble_manager_start_advertising(&ble_mgr);
    if (ret == 0) {
        ESP_LOGI(TAG, "✅ BLE广播启动请求已发送");
        
        // 等待广播启动
        int wait_count = 0;
        while (wait_count < 50 && !ble_mgr.is_advertising) {
            vTaskDelay(pdMS_TO_TICKS(100));
            wait_count++;
        }
        
        if (ble_mgr.is_advertising) {
            ESP_LOGI(TAG, "✅ BLE广播已成功启动");
            ESP_LOGI(TAG, "设备名称: %s", BLE_DEVICE_NAME);
            ESP_LOGI(TAG, "PC端现在应该能够扫描到设备");
        } else {
            ESP_LOGE(TAG, "❌ BLE广播启动超时");
        }
    } else {
        ESP_LOGE(TAG, "❌ BLE广播启动失败: %d", ret);
    }
}

/**
 * @brief 显示设备信息
 */
static void show_device_info(void)
{
    ESP_LOGI(TAG, "=== 设备信息 ===");
    ESP_LOGI(TAG, "设备名称: %s", BLE_DEVICE_NAME);
    ESP_LOGI(TAG, "服务UUID: %s", IMU_SERVICE_UUID);
    ESP_LOGI(TAG, "IMU数据特征UUID: %s", IMU_DATA_CHAR_UUID);
    ESP_LOGI(TAG, "配置特征UUID: %s", CONFIG_CHAR_UUID);
    ESP_LOGI(TAG, "状态特征UUID: %s", STATUS_CHAR_UUID);
    ESP_LOGI(TAG, "控制特征UUID: %s", CONTROL_CHAR_UUID);
    
    ESP_LOGI(TAG, "广播调度:");
    ESP_LOGI(TAG, "  阶段1: 0-3秒, 100ms间隔");
    ESP_LOGI(TAG, "  阶段2: 3-6秒, 200ms间隔");
    ESP_LOGI(TAG, "  阶段3: 6-9秒, 500ms间隔");
    ESP_LOGI(TAG, "  阶段4: 9-12秒, 1000ms间隔");
    ESP_LOGI(TAG, "  12秒后自动停止广播");
}

/**
 * @brief 运行设备状态检查和修复
 */
int run_device_status_check_and_fix(void)
{
    ESP_LOGI(TAG, "🚀 开始设备状态检查和修复");
    
    // 1. 显示设备信息
    show_device_info();
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 2. 检查当前状态
    check_device_status();
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 3. 如果处于DEEP_SLEEP，强制进入ACTIVE状态
    enum system_state current_state = state_machine_get_current_state(&sm);
    if (current_state == STATE_DEEP_SLEEP) {
        force_trigger_motion_detection();
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    
    // 4. 如果BLE未广播，强制启动广播
    if (ble_mgr.is_initialized && !ble_mgr.is_advertising) {
        force_start_ble_advertising();
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    
    // 5. 最终状态检查
    ESP_LOGI(TAG, "=== 最终状态检查 ===");
    check_device_status();
    
    // 6. 给出最终建议
    current_state = state_machine_get_current_state(&sm);
    if (current_state == STATE_ACTIVE && ble_mgr.is_advertising) {
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "🎉 设备状态修复完成！");
        ESP_LOGI(TAG, "✅ 设备处于ACTIVE状态并正在进行BLE广播");
        ESP_LOGI(TAG, "✅ PC端现在应该能够扫描到设备: %s", BLE_DEVICE_NAME);
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "💡 PC端操作建议:");
        ESP_LOGI(TAG, "   1. 运行 python contrib/PC/Quick_BLE_Test.py");
        ESP_LOGI(TAG, "   2. 或运行 python contrib/PC/BLE_Connection_Diagnosis.py");
        ESP_LOGI(TAG, "   3. 确保在12秒内完成连接（广播会自动停止）");
        ESP_LOGI(TAG, "");
        return 0;
    } else {
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "❌ 设备状态修复失败");
        ESP_LOGE(TAG, "当前状态: %d, BLE广播: %s", 
                 current_state, ble_mgr.is_advertising ? "是" : "否");
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "💡 故障排除建议:");
        ESP_LOGE(TAG, "   1. 检查BLE初始化错误日志");
        ESP_LOGE(TAG, "   2. 重启设备");
        ESP_LOGE(TAG, "   3. 检查硬件连接");
        ESP_LOGE(TAG, "");
        return -1;
    }
}
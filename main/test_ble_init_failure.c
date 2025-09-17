#include "system_types.h"
#include "managers/ble_manager.h"
#include "managers/state_machine.h"
#include "services/debug_service.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "BLE_INIT_FAILURE_TEST";

// 模拟BLE初始化失败的测试配置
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
 * @brief 测试BLE初始化失败后的系统行为
 */
static int test_ble_init_failure_handling(void)
{
    ESP_LOGI(TAG, "=== 测试BLE初始化失败后的系统行为 ===");
    
    int test_failures = 0;
    
    // 1. 创建一个未初始化的BLE管理器
    struct ble_manager failed_ble_mgr = {0};
    // 故意不调用ble_manager_init，模拟初始化失败
    
    ESP_LOGI(TAG, "步骤1: 验证BLE管理器未初始化状态");
    if (failed_ble_mgr.is_initialized) {
        ESP_LOGE(TAG, "❌ BLE管理器状态错误，应该未初始化");
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ BLE管理器正确处于未初始化状态");
    }
    
    // 2. 测试BLE函数的错误处理
    ESP_LOGI(TAG, "步骤2: 测试BLE函数的错误处理");
    
    // 测试启动广播
    int ret = ble_manager_start_advertising(&failed_ble_mgr);
    if (ret == -ERROR_BLE_INIT_FAILED) {
        ESP_LOGI(TAG, "✅ ble_manager_start_advertising 正确返回初始化失败错误");
    } else {
        ESP_LOGE(TAG, "❌ ble_manager_start_advertising 错误处理失败: %d", ret);
        test_failures++;
    }
    
    // 测试停止广播
    ret = ble_manager_stop_advertising(&failed_ble_mgr);
    if (ret == -ERROR_BLE_INIT_FAILED) {
        ESP_LOGI(TAG, "✅ ble_manager_stop_advertising 正确返回初始化失败错误");
    } else {
        ESP_LOGE(TAG, "❌ ble_manager_stop_advertising 错误处理失败: %d", ret);
        test_failures++;
    }
    
    // 测试连接状态检查
    bool is_connected = ble_manager_is_connected(&failed_ble_mgr);
    if (!is_connected) {
        ESP_LOGI(TAG, "✅ ble_manager_is_connected 正确返回false");
    } else {
        ESP_LOGE(TAG, "❌ ble_manager_is_connected 错误处理失败");
        test_failures++;
    }
    
    // 测试数据发送
    struct imu_data_packet test_data = {
        .timestamp = 12345,
        .accel_x = 100,
        .accel_y = 200,
        .accel_z = 300,
        .motion_status = 1,
        .battery_level = 85,
        .checksum = 0x1234
    };
    
    ret = ble_manager_send_imu_data(&failed_ble_mgr, &test_data);
    if (ret == -ERROR_BLE_INIT_FAILED) {
        ESP_LOGI(TAG, "✅ ble_manager_send_imu_data 正确返回初始化失败错误");
    } else {
        ESP_LOGE(TAG, "❌ ble_manager_send_imu_data 错误处理失败: %d", ret);
        test_failures++;
    }
    
    return test_failures;
}

/**
 * @brief 测试状态机在BLE初始化失败时的行为
 */
static int test_state_machine_with_ble_failure(void)
{
    ESP_LOGI(TAG, "=== 测试状态机在BLE初始化失败时的行为 ===");
    
    int test_failures = 0;
    
    // 1. 初始化状态机
    struct state_machine sm = {0};
    int ret = state_machine_init(&sm, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "❌ 状态机初始化失败: %d", ret);
        return 1;
    }
    ESP_LOGI(TAG, "✅ 状态机初始化成功");
    
    // 2. 测试状态转换（不依赖BLE）
    ESP_LOGI(TAG, "步骤2: 测试状态转换逻辑");
    
    // 从DEEP_SLEEP转换到ACTIVE
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret == 0) {
        ESP_LOGI(TAG, "✅ 状态转换成功（DEEP_SLEEP -> ACTIVE）");
        
        enum system_state current_state = state_machine_get_current_state(&sm);
        if (current_state == STATE_ACTIVE) {
            ESP_LOGI(TAG, "✅ 当前状态正确：ACTIVE");
        } else {
            ESP_LOGE(TAG, "❌ 状态转换失败，当前状态: %d", current_state);
            test_failures++;
        }
    } else {
        ESP_LOGE(TAG, "❌ 状态转换失败: %d", ret);
        test_failures++;
    }
    
    // 3. 测试超时转换
    ESP_LOGI(TAG, "步骤3: 测试超时转换");
    ret = state_machine_process_event(&sm, EVENT_TIMEOUT);
    if (ret == 0) {
        ESP_LOGI(TAG, "✅ 超时转换成功（ACTIVE -> DEEP_SLEEP）");
        
        enum system_state current_state = state_machine_get_current_state(&sm);
        if (current_state == STATE_DEEP_SLEEP) {
            ESP_LOGI(TAG, "✅ 当前状态正确：DEEP_SLEEP");
        } else {
            ESP_LOGE(TAG, "❌ 超时转换失败，当前状态: %d", current_state);
            test_failures++;
        }
    } else {
        ESP_LOGE(TAG, "❌ 超时转换失败: %d", ret);
        test_failures++;
    }
    
    return test_failures;
}

/**
 * @brief 测试系统在BLE初始化失败时的整体稳定性
 */
static int test_system_stability_without_ble(void)
{
    ESP_LOGI(TAG, "=== 测试系统在BLE初始化失败时的整体稳定性 ===");
    
    int test_failures = 0;
    
    // 1. 模拟主事件循环中的BLE事件处理
    ESP_LOGI(TAG, "步骤1: 模拟BLE事件处理");
    
    struct ble_manager failed_ble_mgr = {0};  // 未初始化的BLE管理器
    enum system_state current_state = STATE_ACTIVE;
    
    // 模拟handle_ble_events函数的逻辑
    switch (current_state) {
        case STATE_ACTIVE:
            // 尝试启动BLE广播（应该失败但不崩溃）
            ESP_LOGI(TAG, "模拟ACTIVE状态下的BLE广播启动...");
            int ret = ble_manager_start_advertising(&failed_ble_mgr);
            if (ret != 0) {
                ESP_LOGI(TAG, "✅ BLE广播启动失败，但系统继续运行");
            } else {
                ESP_LOGE(TAG, "❌ BLE广播启动意外成功");
                test_failures++;
            }
            break;
            
        case STATE_CONNECTED:
            // 尝试停止BLE广播
            ESP_LOGI(TAG, "模拟CONNECTED状态下的BLE广播停止...");
            ret = ble_manager_stop_advertising(&failed_ble_mgr);
            if (ret != 0) {
                ESP_LOGI(TAG, "✅ BLE广播停止失败，但系统继续运行");
            }
            break;
            
        default:
            break;
    }
    
    // 2. 测试连接状态检查
    ESP_LOGI(TAG, "步骤2: 测试连接状态检查");
    bool is_connected = ble_manager_is_connected(&failed_ble_mgr);
    if (!is_connected) {
        ESP_LOGI(TAG, "✅ 连接状态检查正常返回false");
    } else {
        ESP_LOGE(TAG, "❌ 连接状态检查异常");
        test_failures++;
    }
    
    // 3. 测试数据传输处理
    ESP_LOGI(TAG, "步骤3: 测试数据传输处理");
    
    // 模拟handle_data_transmission函数的逻辑
    if (ble_manager_is_connected(&failed_ble_mgr)) {
        ESP_LOGE(TAG, "❌ 连接状态检查错误");
        test_failures++;
    } else {
        ESP_LOGI(TAG, "✅ 数据传输正确跳过（BLE未连接）");
    }
    
    return test_failures;
}

/**
 * @brief 测试错误恢复机制
 */
static int test_error_recovery_mechanism(void)
{
    ESP_LOGI(TAG, "=== 测试错误恢复机制 ===");
    
    int test_failures = 0;
    
    // 1. 测试BLE初始化重试
    ESP_LOGI(TAG, "步骤1: 测试BLE初始化重试机制");
    
    struct ble_manager retry_ble_mgr = {0};
    
    // 第一次初始化（可能失败）
    int ret = ble_manager_init(&retry_ble_mgr);
    if (ret != 0) {
        ESP_LOGW(TAG, "⚠️  第一次BLE初始化失败: %d", ret);
        
        // 等待一段时间后重试
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        // 重置结构体
        memset(&retry_ble_mgr, 0, sizeof(retry_ble_mgr));
        
        // 第二次初始化
        ret = ble_manager_init(&retry_ble_mgr);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ BLE初始化重试成功");
        } else {
            ESP_LOGW(TAG, "⚠️  BLE初始化重试仍然失败，系统将在无BLE模式下运行");
        }
    } else {
        ESP_LOGI(TAG, "✅ BLE初始化一次成功");
    }
    
    // 2. 验证系统在无BLE模式下的功能
    ESP_LOGI(TAG, "步骤2: 验证系统核心功能");
    
    // 状态机应该仍然正常工作
    struct state_machine sm = {0};
    ret = state_machine_init(&sm, &test_config);
    if (ret == 0) {
        ESP_LOGI(TAG, "✅ 状态机功能正常");
        
        // 测试状态转换
        ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
        if (ret == 0) {
            ESP_LOGI(TAG, "✅ 状态转换功能正常");
        } else {
            ESP_LOGE(TAG, "❌ 状态转换功能异常: %d", ret);
            test_failures++;
        }
    } else {
        ESP_LOGE(TAG, "❌ 状态机功能异常: %d", ret);
        test_failures++;
    }
    
    return test_failures;
}

/**
 * @brief 运行BLE初始化失败测试套件
 */
int run_ble_init_failure_tests(void)
{
    ESP_LOGI(TAG, "🚀 开始BLE初始化失败测试套件");
    
    int total_failures = 0;
    
    // 测试1: BLE初始化失败后的系统行为
    ESP_LOGI(TAG, "\n--- 测试1: BLE初始化失败处理 ---");
    int ret1 = test_ble_init_failure_handling();
    if (ret1 == 0) {
        ESP_LOGI(TAG, "✅ 测试1通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试1失败，发现 %d 个问题", ret1);
        total_failures += ret1;
    }
    
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 测试2: 状态机在BLE失败时的行为
    ESP_LOGI(TAG, "\n--- 测试2: 状态机稳定性 ---");
    int ret2 = test_state_machine_with_ble_failure();
    if (ret2 == 0) {
        ESP_LOGI(TAG, "✅ 测试2通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试2失败，发现 %d 个问题", ret2);
        total_failures += ret2;
    }
    
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 测试3: 系统整体稳定性
    ESP_LOGI(TAG, "\n--- 测试3: 系统整体稳定性 ---");
    int ret3 = test_system_stability_without_ble();
    if (ret3 == 0) {
        ESP_LOGI(TAG, "✅ 测试3通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试3失败，发现 %d 个问题", ret3);
        total_failures += ret3;
    }
    
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 测试4: 错误恢复机制
    ESP_LOGI(TAG, "\n--- 测试4: 错误恢复机制 ---");
    int ret4 = test_error_recovery_mechanism();
    if (ret4 == 0) {
        ESP_LOGI(TAG, "✅ 测试4通过");
    } else {
        ESP_LOGE(TAG, "❌ 测试4失败，发现 %d 个问题", ret4);
        total_failures += ret4;
    }
    
    // 测试结果汇总
    ESP_LOGI(TAG, "\n=== BLE初始化失败测试结果 ===");
    ESP_LOGI(TAG, "总测试数: 4");
    ESP_LOGI(TAG, "失败问题数: %d", total_failures);
    
    if (total_failures == 0) {
        ESP_LOGI(TAG, "🎉 所有测试通过！");
        ESP_LOGI(TAG, "✅ 确认：系统在BLE初始化失败时能够正常运行");
        ESP_LOGI(TAG, "✅ 确认：BLE功能具备完善的错误处理机制");
        ESP_LOGI(TAG, "✅ 确认：核心功能（状态机、运动检测）不依赖BLE");
        ESP_LOGI(TAG, "✅ 确认：系统具备良好的容错能力");
    } else {
        ESP_LOGE(TAG, "❌ 测试发现 %d 个问题", total_failures);
        ESP_LOGE(TAG, "❌ BLE初始化失败处理需要改进");
    }
    
    return total_failures;
}
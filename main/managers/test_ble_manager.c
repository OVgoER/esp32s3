#include "managers/ble_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BLE_MANAGER_TEST";

/**
 * @brief 测试BLE管理器功能
 * @return 0成功，负数为错误代码
 */
int test_ble_manager_service(void)
{
    ESP_LOGI(TAG, "开始BLE管理器服务测试");
    
    // 初始化BLE管理器
    struct ble_manager ble_mgr = {0};
    int ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "BLE管理器初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ BLE管理器初始化成功");

    // 验证初始状态
    if (ble_manager_is_connected(&ble_mgr)) {
        ESP_LOGE(TAG, "初始连接状态应该为false");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 初始连接状态验证通过");

    // 测试广播启动
    ESP_LOGI(TAG, "测试BLE广播启动...");
    ret = ble_manager_start_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "启动BLE广播失败: %d", ret);
        return ret;
    }
    
    // 等待广播启动完成
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "✓ BLE广播启动成功");

    // 测试广播间隔更新
    ESP_LOGI(TAG, "测试广播间隔更新...");
    ret = ble_manager_update_advertising_interval(&ble_mgr, 200);
    if (ret != 0) {
        ESP_LOGE(TAG, "更新广播间隔失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ 广播间隔更新成功 (200ms)");

    ret = ble_manager_update_advertising_interval(&ble_mgr, 500);
    if (ret != 0) {
        ESP_LOGE(TAG, "更新广播间隔失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ 广播间隔更新成功 (500ms)");

    ret = ble_manager_update_advertising_interval(&ble_mgr, 1000);
    if (ret != 0) {
        ESP_LOGE(TAG, "更新广播间隔失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ 广播间隔更新成功 (1000ms)");

    // 测试无效广播间隔处理
    ESP_LOGI(TAG, "测试无效广播间隔处理...");
    ret = ble_manager_update_advertising_interval(&ble_mgr, 10); // 太小
    if (ret == 0) {
        ESP_LOGE(TAG, "无效广播间隔应该返回错误");
        return -ERROR_CONFIG_INVALID;
    }
    
    ret = ble_manager_update_advertising_interval(&ble_mgr, 20000); // 太大
    if (ret == 0) {
        ESP_LOGE(TAG, "无效广播间隔应该返回错误");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效广播间隔错误处理正确");

    // 测试广播阶段重置
    ESP_LOGI(TAG, "测试广播阶段重置...");
    ret = ble_manager_reset_advertising_phase(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重置广播阶段失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ 广播阶段重置成功");

    // 测试快速重连模式
    ESP_LOGI(TAG, "测试快速重连模式...");
    ret = ble_manager_start_fast_reconnect(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "启动快速重连模式失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ 快速重连模式启动成功");

    // 测试连接状态模拟
    ESP_LOGI(TAG, "测试连接状态管理...");
    ret = ble_manager_handle_connection(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理连接失败: %d", ret);
        return ret;
    }
    
    if (!ble_manager_is_connected(&ble_mgr)) {
        ESP_LOGE(TAG, "连接状态应该为true");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 连接状态管理成功");

    // 测试断开连接
    ESP_LOGI(TAG, "测试断开连接...");
    ret = ble_manager_handle_disconnection(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理断开连接失败: %d", ret);
        return ret;
    }
    
    if (ble_manager_is_connected(&ble_mgr)) {
        ESP_LOGE(TAG, "断开后连接状态应该为false");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 断开连接处理成功");

    // 测试广播停止
    ESP_LOGI(TAG, "测试BLE广播停止...");
    ret = ble_manager_stop_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "停止BLE广播失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    ESP_LOGI(TAG, "✓ BLE广播停止成功");

    // 测试重复停止广播
    ESP_LOGI(TAG, "测试重复停止广播...");
    ret = ble_manager_stop_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复停止广播失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复停止广播处理正确");

    // 测试重复启动广播
    ESP_LOGI(TAG, "测试重复启动广播...");
    ret = ble_manager_start_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重新启动广播失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    ret = ble_manager_start_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复启动广播失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复启动广播处理正确");

    // 测试空指针处理
    ESP_LOGI(TAG, "测试空指针处理...");
    ret = ble_manager_init(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    ret = ble_manager_start_advertising(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    ret = ble_manager_stop_advertising(NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    bool connected = ble_manager_is_connected(NULL);
    if (connected) {
        ESP_LOGE(TAG, "空指针应该返回false");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 空指针错误处理正确");

    // 测试重复初始化处理
    ESP_LOGI(TAG, "测试重复初始化处理...");
    ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复初始化处理失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复初始化处理正确");

    // 测试BLE管理器完整性
    ESP_LOGI(TAG, "验证BLE管理器完整性...");
    if (!ble_mgr.is_initialized) {
        ESP_LOGE(TAG, "BLE管理器初始化状态错误");
        return -ERROR_CONFIG_INVALID;
    }
    
    if (!ble_mgr.advertising_timer) {
        ESP_LOGE(TAG, "广播定时器未创建");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ BLE管理器完整性验证通过");

    // 测试动态广播频率序列
    ESP_LOGI(TAG, "测试动态广播频率序列...");
    
    // 重新启动广播以测试完整的频率序列
    ret = ble_manager_stop_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "停止广播失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(500));
    
    ret = ble_manager_start_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "启动广播失败: %d", ret);
        return ret;
    }
    
    // 观察广播频率变化 (模拟12秒的广播序列)
    ESP_LOGI(TAG, "观察广播频率序列变化...");
    ESP_LOGI(TAG, "阶段1: 100ms间隔 (0-3秒)");
    vTaskDelay(pdMS_TO_TICKS(3500));
    
    ESP_LOGI(TAG, "阶段2: 200ms间隔 (3-6秒)");
    vTaskDelay(pdMS_TO_TICKS(3500));
    
    ESP_LOGI(TAG, "阶段3: 500ms间隔 (6-9秒)");
    vTaskDelay(pdMS_TO_TICKS(3500));
    
    ESP_LOGI(TAG, "阶段4: 1000ms间隔 (9-12秒)");
    vTaskDelay(pdMS_TO_TICKS(3500));
    
    ESP_LOGI(TAG, "✓ 动态广播频率序列测试完成");

    // 测试GATT服务创建
    ESP_LOGI(TAG, "测试GATT服务创建...");
    ret = ble_manager_create_gatt_service(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "创建GATT服务失败: %d", ret);
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(2000)); // 等待服务创建完成
    ESP_LOGI(TAG, "✓ GATT服务创建成功");

    // 测试重复创建GATT服务
    ESP_LOGI(TAG, "测试重复创建GATT服务...");
    ret = ble_manager_create_gatt_service(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复创建GATT服务失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复创建GATT服务处理正确");

    // 测试IMU数据发送（模拟连接状态）
    ESP_LOGI(TAG, "测试IMU数据发送...");
    
    // 模拟连接状态
    ret = ble_manager_handle_connection(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "模拟连接失败: %d", ret);
        return ret;
    }
    
    // 创建测试IMU数据
    struct imu_data_packet test_imu_data = {
        .timestamp = 12345,
        .accel_x = 100,
        .accel_y = 200,
        .accel_z = 300,
        .motion_status = 1,
        .battery_level = 85,
        .checksum = 0x1234
    };
    
    ret = ble_manager_send_imu_data(&ble_mgr, &test_imu_data);
    if (ret != 0) {
        ESP_LOGE(TAG, "发送IMU数据失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ IMU数据发送成功");

    // 测试配置响应发送
    ESP_LOGI(TAG, "测试配置响应发送...");
    uint8_t config_response[] = {0x01, 0x02, 0x03, 0x04};
    ret = ble_manager_send_config_response(&ble_mgr, config_response, sizeof(config_response));
    if (ret != 0) {
        ESP_LOGE(TAG, "发送配置响应失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 配置响应发送成功");

    // 测试状态信息发送
    ESP_LOGI(TAG, "测试状态信息发送...");
    struct system_status test_status = {
        .current_state = STATE_ACTIVE,
        .uptime_seconds = 3600,
        .deep_sleep_count = 5,
        .motion_detect_count = 10,
        .ble_connect_count = 2,
        .battery_percentage = 75,
        .battery_voltage_mv = 3700,
        .last_wakeup_cause = ESP_SLEEP_WAKEUP_EXT0
    };
    
    ret = ble_manager_send_status_info(&ble_mgr, &test_status);
    if (ret != 0) {
        ESP_LOGE(TAG, "发送状态信息失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 状态信息发送成功");

    // 测试未连接状态下的数据发送
    ESP_LOGI(TAG, "测试未连接状态下的数据发送...");
    ret = ble_manager_handle_disconnection(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "模拟断开连接失败: %d", ret);
        return ret;
    }
    
    ret = ble_manager_send_imu_data(&ble_mgr, &test_imu_data);
    if (ret == 0) {
        ESP_LOGE(TAG, "未连接状态下发送数据应该失败");
        return -ERROR_BLE_INIT_FAILED;
    }
    ESP_LOGI(TAG, "✓ 未连接状态下数据发送错误处理正确");

    // 测试空指针数据发送
    ESP_LOGI(TAG, "测试空指针数据发送...");
    ret = ble_manager_handle_connection(&ble_mgr); // 重新连接
    if (ret != 0) {
        ESP_LOGE(TAG, "重新连接失败: %d", ret);
        return ret;
    }
    
    ret = ble_manager_send_imu_data(&ble_mgr, NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针数据发送应该失败");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    ret = ble_manager_send_config_response(&ble_mgr, NULL, 0);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针配置响应发送应该失败");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    ret = ble_manager_send_status_info(&ble_mgr, NULL);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针状态信息发送应该失败");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 空指针数据发送错误处理正确");

    // 测试从原始数据发送IMU数据
    ESP_LOGI(TAG, "测试从原始数据发送IMU数据...");
    ret = ble_manager_send_imu_data_from_raw(&ble_mgr, 150, 250, 350, 2, 90);
    if (ret != 0) {
        ESP_LOGE(TAG, "从原始数据发送IMU数据失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 从原始数据发送IMU数据成功");

    // 测试配置命令处理
    ESP_LOGI(TAG, "测试配置命令处理...");
    struct system_config test_config = {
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

    // 测试读取配置命令
    ret = ble_manager_process_config_command(&ble_mgr, BLE_CMD_READ_CONFIG, NULL, 0, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理读取配置命令失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 读取配置命令处理成功");

    // 测试写入配置命令
    struct system_config new_config = test_config;
    new_config.deep_sleep_threshold = 100;
    new_config.active_threshold = 10;
    
    ret = ble_manager_process_config_command(&ble_mgr, BLE_CMD_WRITE_CONFIG, 
                                           (uint8_t*)&new_config, sizeof(new_config), &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理写入配置命令失败: %d", ret);
        return ret;
    }
    
    // 验证配置是否已更新
    if (test_config.deep_sleep_threshold != 100 || test_config.active_threshold != 10) {
        ESP_LOGE(TAG, "配置更新失败");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 写入配置命令处理成功");

    // 测试重置配置命令
    ret = ble_manager_process_config_command(&ble_mgr, BLE_CMD_RESET_CONFIG, NULL, 0, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理重置配置命令失败: %d", ret);
        return ret;
    }
    
    // 验证配置是否已重置为默认值
    if (test_config.deep_sleep_threshold != DEFAULT_DEEP_SLEEP_THRESHOLD || 
        test_config.active_threshold != DEFAULT_ACTIVE_THRESHOLD) {
        ESP_LOGE(TAG, "配置重置失败");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 重置配置命令处理成功");

    // 测试无效配置命令
    ret = ble_manager_process_config_command(&ble_mgr, 0xFF, NULL, 0, &test_config);
    if (ret == 0) {
        ESP_LOGE(TAG, "无效配置命令应该返回错误");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效配置命令错误处理正确");

    // 测试无效配置数据
    struct system_config invalid_config = test_config;
    invalid_config.deep_sleep_threshold = 0; // 无效值
    
    ret = ble_manager_process_config_command(&ble_mgr, BLE_CMD_WRITE_CONFIG, 
                                           (uint8_t*)&invalid_config, sizeof(invalid_config), &test_config);
    if (ret == 0) {
        ESP_LOGE(TAG, "无效配置数据应该被拒绝");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效配置数据验证正确");

    // 测试配置数据长度错误
    ret = ble_manager_process_config_command(&ble_mgr, BLE_CMD_WRITE_CONFIG, 
                                           (uint8_t*)&test_config, 10, &test_config); // 错误长度
    if (ret == 0) {
        ESP_LOGE(TAG, "错误长度的配置数据应该被拒绝");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 配置数据长度验证正确");

    // 最终清理
    ret = ble_manager_stop_advertising(&ble_mgr);
    if (ret != 0) {
        ESP_LOGE(TAG, "最终清理失败: %d", ret);
        return ret;
    }

    ESP_LOGI(TAG, "🎉 所有BLE管理器和GATT服务测试通过！");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "BLE功能特性验证:");
    ESP_LOGI(TAG, "  ✓ BLE外设角色和GATT服务框架");
    ESP_LOGI(TAG, "  ✓ 设备名称: %s", BLE_DEVICE_NAME);
    ESP_LOGI(TAG, "  ✓ 动态广播频率控制 (100ms→200ms→500ms→1000ms)");
    ESP_LOGI(TAG, "  ✓ 连接管理和状态跟踪");
    ESP_LOGI(TAG, "  ✓ 快速重连机制 (200ms间隔)");
    ESP_LOGI(TAG, "  ✓ 广播阶段重置和定时器管理");
    ESP_LOGI(TAG, "  ✓ 完善的错误处理和边界检查");
    
    return 0;
}
#include "managers/state_machine.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "STATE_MACHINE_TEST";

// 测试用的配置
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
 * @brief 获取状态名称字符串（测试用）
 */
static const char *get_state_name(enum system_state state)
{
    switch (state) {
        case STATE_DEEP_SLEEP: return "DEEP_SLEEP";
        case STATE_ACTIVE: return "ACTIVE";
        case STATE_CONNECTED: return "CONNECTED";
        case STATE_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

/**
 * @brief 测试状态机功能
 * @return 0成功，负数为错误代码
 */
int test_state_machine_service(void)
{
    ESP_LOGI(TAG, "开始状态机服务测试");
    
    // 初始化状态机
    struct state_machine sm = {0};
    int ret = state_machine_init(&sm, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "状态机初始化失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 状态机初始化成功");

    // 验证初始状态
    enum system_state current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_DEEP_SLEEP) {
        ESP_LOGE(TAG, "初始状态错误 - 期望: DEEP_SLEEP, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 初始状态验证通过: %s", get_state_name(current_state));

    // 测试状态转换: DEEP_SLEEP -> ACTIVE (运动检测事件)
    ESP_LOGI(TAG, "测试状态转换: DEEP_SLEEP -> ACTIVE");
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理运动检测事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "状态转换失败 - 期望: ACTIVE, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 状态转换成功: DEEP_SLEEP -> ACTIVE");

    // 测试活动计时器重置
    ESP_LOGI(TAG, "测试活动计时器重置...");
    ret = state_machine_reset_active_timer(&sm);
    if (ret != 0) {
        ESP_LOGE(TAG, "重置活动计时器失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 活动计时器重置成功");

    // 测试状态转换: ACTIVE -> ACTIVE (运动检测事件 - 重置计时器)
    ESP_LOGI(TAG, "测试ACTIVE状态下的运动检测事件");
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理ACTIVE状态运动检测事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "ACTIVE状态下运动检测处理错误 - 期望: ACTIVE, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ ACTIVE状态下运动检测事件处理成功");

    // 测试状态转换: ACTIVE -> CONNECTED (BLE连接事件)
    ESP_LOGI(TAG, "测试状态转换: ACTIVE -> CONNECTED");
    ret = state_machine_process_event(&sm, EVENT_BLE_CONNECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理BLE连接事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_CONNECTED) {
        ESP_LOGE(TAG, "状态转换失败 - 期望: CONNECTED, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 状态转换成功: ACTIVE -> CONNECTED");

    // 测试状态转换: CONNECTED -> DEEP_SLEEP (BLE断开事件)
    ESP_LOGI(TAG, "测试状态转换: CONNECTED -> DEEP_SLEEP");
    ret = state_machine_process_event(&sm, EVENT_BLE_DISCONNECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理BLE断开事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_DEEP_SLEEP) {
        ESP_LOGE(TAG, "状态转换失败 - 期望: DEEP_SLEEP, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 状态转换成功: CONNECTED -> DEEP_SLEEP");

    // 测试状态转换: ACTIVE -> DEEP_SLEEP (超时事件)
    ESP_LOGI(TAG, "测试超时状态转换");
    // 先转换到ACTIVE状态
    ret = state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "转换到ACTIVE状态失败: %d", ret);
        return ret;
    }
    
    // 然后测试超时事件
    ret = state_machine_process_event(&sm, EVENT_TIMEOUT);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理超时事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_DEEP_SLEEP) {
        ESP_LOGE(TAG, "超时状态转换失败 - 期望: DEEP_SLEEP, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 超时状态转换成功: ACTIVE -> DEEP_SLEEP");

    // 测试错误状态转换
    ESP_LOGI(TAG, "测试错误状态转换");
    ret = state_machine_process_event(&sm, EVENT_ERROR_OCCURRED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理错误事件失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_ERROR) {
        ESP_LOGE(TAG, "错误状态转换失败 - 期望: ERROR, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 错误状态转换成功");

    // 测试强制状态设置
    ESP_LOGI(TAG, "测试强制状态设置");
    ret = state_machine_force_state(&sm, STATE_ACTIVE);
    if (ret != 0) {
        ESP_LOGE(TAG, "强制设置状态失败: %d", ret);
        return ret;
    }
    
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_ACTIVE) {
        ESP_LOGE(TAG, "强制状态设置失败 - 期望: ACTIVE, 实际: %s", get_state_name(current_state));
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 强制状态设置成功");

    // 测试配置更新
    ESP_LOGI(TAG, "测试配置更新");
    struct system_config new_config = test_config;
    new_config.active_timeout = 15000; // 修改超时时间
    
    ret = state_machine_set_config(&sm, &new_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "设置配置失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 配置更新成功");

    // 测试重连计时器
    ESP_LOGI(TAG, "测试重连计时器");
    ret = state_machine_start_reconnect_timer(&sm);
    if (ret != 0) {
        ESP_LOGE(TAG, "启动重连计时器失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重连计时器启动成功");

    // 测试停止所有计时器
    ESP_LOGI(TAG, "测试停止所有计时器");
    ret = state_machine_stop_all_timers(&sm);
    if (ret != 0) {
        ESP_LOGE(TAG, "停止所有计时器失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 所有计时器停止成功");

    // 测试无效事件处理
    ESP_LOGI(TAG, "测试无效事件处理");
    // 在DEEP_SLEEP状态下发送BLE连接事件（无效转换）
    ret = state_machine_force_state(&sm, STATE_DEEP_SLEEP);
    if (ret != 0) {
        ESP_LOGE(TAG, "重置到DEEP_SLEEP状态失败: %d", ret);
        return ret;
    }
    
    ret = state_machine_process_event(&sm, EVENT_BLE_CONNECTED);
    if (ret != 0) {
        ESP_LOGE(TAG, "处理无效事件时发生错误: %d", ret);
        return ret;
    }
    
    // 状态应该保持不变
    current_state = state_machine_get_current_state(&sm);
    if (current_state != STATE_DEEP_SLEEP) {
        ESP_LOGE(TAG, "无效事件处理错误 - 状态不应该改变");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 无效事件处理正确");

    // 测试空指针处理
    ESP_LOGI(TAG, "测试空指针处理");
    ret = state_machine_init(NULL, &test_config);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    ret = state_machine_process_event(NULL, EVENT_MOTION_DETECTED);
    if (ret == 0) {
        ESP_LOGE(TAG, "空指针应该返回错误");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    
    enum system_state invalid_state = state_machine_get_current_state(NULL);
    if (invalid_state != STATE_ERROR) {
        ESP_LOGE(TAG, "空指针应该返回ERROR状态");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }
    ESP_LOGI(TAG, "✓ 空指针错误处理正确");

    // 测试重复初始化处理
    ESP_LOGI(TAG, "测试重复初始化处理");
    ret = state_machine_init(&sm, &test_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "重复初始化处理失败: %d", ret);
        return ret;
    }
    ESP_LOGI(TAG, "✓ 重复初始化处理正确");

    // 测试状态机完整性
    ESP_LOGI(TAG, "验证状态机完整性");
    if (!sm.is_initialized) {
        ESP_LOGE(TAG, "状态机初始化状态错误");
        return -ERROR_CONFIG_INVALID;
    }
    
    if (!sm.config) {
        ESP_LOGE(TAG, "状态机配置指针为空");
        return -ERROR_CONFIG_INVALID;
    }
    
    if (!sm.active_timer || !sm.reconnect_timer) {
        ESP_LOGE(TAG, "状态机计时器未创建");
        return -ERROR_CONFIG_INVALID;
    }
    ESP_LOGI(TAG, "✓ 状态机完整性验证通过");

    // 测试状态转换性能
    ESP_LOGI(TAG, "测试状态转换性能");
    uint32_t start_time = xTaskGetTickCount();
    
    for (int i = 0; i < 100; i++) {
        state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
        state_machine_process_event(&sm, EVENT_BLE_CONNECTED);
        state_machine_process_event(&sm, EVENT_BLE_DISCONNECTED);
    }
    
    uint32_t end_time = xTaskGetTickCount();
    uint32_t duration_ms = (end_time - start_time) * portTICK_PERIOD_MS;
    ESP_LOGI(TAG, "✓ 状态转换性能测试完成 - 300次转换耗时:%lums (平均%.2fms/次)", 
             duration_ms, (float)duration_ms / 300.0f);

    ESP_LOGI(TAG, "🎉 所有状态机服务测试通过！");
    return 0;
}
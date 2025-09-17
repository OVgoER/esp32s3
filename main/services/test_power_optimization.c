#include "services/power_optimization.h"
#include "services/debug_service.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "TEST_POWER_OPTIMIZATION";

/**
 * @brief 测试功耗测试模块初始化
 */
static int test_power_test_init(void)
{
    DEBUG_LOGI(TAG, "测试功耗测试模块初始化...");
    
    int ret = power_test_init();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "功耗测试模块初始化失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "功耗测试模块初始化测试通过");
    return 0;
}

/**
 * @brief 测试当前状态功耗测量
 */
static int test_current_state_measurement(void)
{
    DEBUG_LOGI(TAG, "测试当前状态功耗测量...");
    
    struct power_measurement measurement;
    int ret = power_test_measure_current_state(&measurement);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "当前状态功耗测量失败");
        return -1;
    }
    
    // 验证测量数据
    if (measurement.timestamp_ms == 0) {
        DEBUG_LOGE(TAG, "时间戳无效");
        return -1;
    }
    
    if (measurement.cpu_freq_mhz == 0) {
        DEBUG_LOGE(TAG, "CPU频率无效");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "功耗测量数据:");
    DEBUG_LOGI(TAG, "  时间戳: %lums", measurement.timestamp_ms);
    DEBUG_LOGI(TAG, "  CPU频率: %luMHz", measurement.cpu_freq_mhz);
    DEBUG_LOGI(TAG, "  空闲堆内存: %lu字节", measurement.free_heap_bytes);
    DEBUG_LOGI(TAG, "  运行时间: %lu秒", measurement.uptime_seconds);
    
    DEBUG_LOGI(TAG, "当前状态功耗测量测试通过");
    return 0;
}

/**
 * @brief 测试全状态功耗分析
 */
static int test_all_states_profiling(void)
{
    DEBUG_LOGI(TAG, "测试全状态功耗分析...");
    
    struct power_profile profile;
    int ret = power_test_profile_all_states(&profile);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "全状态功耗分析失败");
        return -1;
    }
    
    // 验证各状态数据
    if (profile.deep_sleep.state != STATE_DEEP_SLEEP) {
        DEBUG_LOGE(TAG, "深度睡眠状态数据错误");
        return -1;
    }
    
    if (profile.active.state != STATE_ACTIVE) {
        DEBUG_LOGE(TAG, "活跃状态数据错误");
        return -1;
    }
    
    if (profile.connected.state != STATE_CONNECTED) {
        DEBUG_LOGE(TAG, "连接状态数据错误");
        return -1;
    }
    
    if (profile.error.state != STATE_ERROR) {
        DEBUG_LOGE(TAG, "错误状态数据错误");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "状态功耗分析结果:");
    DEBUG_LOGI(TAG, "  深度睡眠: CPU=%luMHz, BLE=%s", 
               profile.deep_sleep.cpu_freq_mhz, 
               profile.deep_sleep.ble_active ? "活跃" : "非活跃");
    DEBUG_LOGI(TAG, "  活跃状态: CPU=%luMHz, BLE=%s", 
               profile.active.cpu_freq_mhz, 
               profile.active.ble_active ? "活跃" : "非活跃");
    DEBUG_LOGI(TAG, "  连接状态: CPU=%luMHz, BLE=%s", 
               profile.connected.cpu_freq_mhz, 
               profile.connected.ble_active ? "活跃" : "非活跃");
    
    DEBUG_LOGI(TAG, "全状态功耗分析测试通过");
    return 0;
}

/**
 * @brief 测试功耗优化模块初始化
 */
static int test_power_optimization_init(void)
{
    DEBUG_LOGI(TAG, "测试功耗优化模块初始化...");
    
    int ret = power_optimization_init(&default_power_config);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "功耗优化模块初始化失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "功耗优化模块初始化测试通过");
    return 0;
}

/**
 * @brief 测试状态功耗配置应用
 */
static int test_state_power_configuration(void)
{
    DEBUG_LOGI(TAG, "测试状态功耗配置应用...");
    
    // 测试各状态的功耗配置
    enum system_state states[] = {
        STATE_DEEP_SLEEP,
        STATE_ACTIVE,
        STATE_CONNECTED,
        STATE_ERROR
    };
    
    for (int i = 0; i < sizeof(states)/sizeof(states[0]); i++) {
        int ret = power_optimization_apply_state_config(states[i]);
        if (ret != 0 && states[i] != STATE_ERROR) {  // ERROR状态允许失败
            DEBUG_LOGE(TAG, "状态%d功耗配置应用失败", states[i]);
            return -1;
        }
        
        DEBUG_LOGI(TAG, "状态%d功耗配置应用成功", states[i]);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    DEBUG_LOGI(TAG, "状态功耗配置应用测试通过");
    return 0;
}

/**
 * @brief 测试CPU频率配置
 */
static int test_cpu_frequency_configuration(void)
{
    DEBUG_LOGI(TAG, "测试CPU频率配置...");
    
    // 测试不同的CPU频率设置
    uint32_t test_frequencies[] = {10, 40, 80, 160, 240};
    
    for (int i = 0; i < sizeof(test_frequencies)/sizeof(test_frequencies[0]); i++) {
        int ret = power_optimization_configure_cpu_frequency(test_frequencies[i]);
        if (ret != 0) {
            DEBUG_LOGE(TAG, "CPU频率%luMHz配置失败", test_frequencies[i]);
            return -1;
        }
        
        DEBUG_LOGI(TAG, "CPU频率%luMHz配置成功", test_frequencies[i]);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    DEBUG_LOGI(TAG, "CPU频率配置测试通过");
    return 0;
}

/**
 * @brief 深度睡眠优化
 */
static int test_deep_sleep_optimization(void)
{
    DEBUG_LOGI(TAG, "测试深度睡眠优化...");
    
    int ret = power_optimization_prepare_deep_sleep();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "深度睡眠优化准备失败");
        return -1;
    }
    
    // 测试各个优化步骤
    ret = power_optimization_configure_wakeup_sources();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "唤醒源配置失败");
        return -1;
    }
    
    ret = power_optimization_isolate_unused_gpios();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "GPIO隔离失败");
        return -1;
    }
    
    ret = power_optimization_disable_power_domains();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "电源域配置失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "深度睡眠优化测试通过");
    return 0;
}

/**
 * @brief 测试功耗分析
 */
static int test_power_analysis(void)
{
    DEBUG_LOGI(TAG, "测试功耗分析...");
    
    // 创建测试功耗配置文件
    struct power_profile profile;
    int ret = power_test_profile_all_states(&profile);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "创建功耗配置文件失败");
        return -1;
    }
    
    // 测试平均电流计算
    float average_current;
    ret = power_analysis_calculate_average_current(&profile, &average_current);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "平均电流计算失败");
        return -1;
    }
    
    if (average_current <= 0) {
        DEBUG_LOGE(TAG, "平均电流计算结果无效: %.2f", average_current);
        return -1;
    }
    
    DEBUG_LOGI(TAG, "平均电流: %.2fμA", average_current);
    
    // 测试电池寿命估算
    uint32_t battery_life_days;
    ret = power_analysis_estimate_battery_life(average_current, 2000, &battery_life_days);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "电池寿命估算失败");
        return -1;
    }
    
    if (battery_life_days == 0) {
        DEBUG_LOGE(TAG, "电池寿命估算结果无效: %lu天", battery_life_days);
        return -1;
    }
    
    DEBUG_LOGI(TAG, "电池寿命 (2000mAh): %lu天", battery_life_days);
    
    // 测试功耗报告生成
    char report_buffer[2048];
    int report_length = power_analysis_generate_report(&profile, report_buffer, sizeof(report_buffer));
    if (report_length <= 0) {
        DEBUG_LOGE(TAG, "功耗报告生成失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "功耗报告生成成功，长度: %d字节", report_length);
    DEBUG_LOGI(TAG, "功耗报告内容:\n%s", report_buffer);
    
    DEBUG_LOGI(TAG, "功耗分析测试通过");
    return 0;
}

/**
 * @brief 测试实时功耗监控
 */
static int test_power_monitoring(void)
{
    DEBUG_LOGI(TAG, "测试实时功耗监控...");
    
    // 启动功耗监控
    int ret = power_monitor_start();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "启动功耗监控失败");
        return -1;
    }
    
    // 模拟一些功耗事件
    power_monitor_log_power_event("系统启动", STATE_ACTIVE);
    power_monitor_log_power_event("BLE广播开始", STATE_ACTIVE);
    power_monitor_log_power_event("运动检测", STATE_ACTIVE);
    power_monitor_log_power_event("BLE连接建立", STATE_CONNECTED);
    power_monitor_log_power_event("进入深度睡眠", STATE_DEEP_SLEEP);
    
    // 测试当前功耗读取
    float current_consumption;
    ret = power_monitor_get_current_consumption(&current_consumption);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "读取当前功耗失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "当前功耗: %.2fμA", current_consumption);
    
    // 停止功耗监控
    ret = power_monitor_stop();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "停止功耗监控失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "实时功耗监控测试通过");
    return 0;
}

/**
 * @brief 测试特定场景功耗
 */
static int test_specific_scenario_power(void)
{
    DEBUG_LOGI(TAG, "测试特定场景功耗...");
    
    // 测试深度睡眠功耗
    int ret = power_test_deep_sleep_current(5000);  // 5秒
    if (ret != 0) {
        DEBUG_LOGE(TAG, "深度睡眠功耗测试失败");
        return -1;
    }
    
    // 测试BLE广播功耗
    ret = power_test_ble_advertising_current(3000);  // 3秒
    if (ret != 0) {
        DEBUG_LOGE(TAG, "BLE广播功耗测试失败");
        return -1;
    }
    
    // 测试运动检测功耗
    ret = power_test_motion_detection_current(2000);  // 2秒
    if (ret != 0) {
        DEBUG_LOGE(TAG, "运动检测功耗测试失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "特定场景功耗测试通过");
    return 0;
}

/**
 * @brief 运行功耗优化测试
 */
int run_power_optimization_tests(void)
{
    DEBUG_LOGI(TAG, "=== 开始功耗优化测试 ===");
    
    int failed_tests = 0;
    int total_tests = 0;
    
    // 1. 测试功耗测试模块初始化
    total_tests++;
    if (test_power_test_init() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 功耗测试模块初始化测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 功耗测试模块初始化测试通过");
    }
    
    // 2. 测试当前状态功耗测量
    total_tests++;
    if (test_current_state_measurement() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 当前状态功耗测量测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 当前状态功耗测量测试通过");
    }
    
    // 3. 测试全状态功耗分析
    total_tests++;
    if (test_all_states_profiling() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 全状态功耗分析测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 全状态功耗分析测试通过");
    }
    
    // 4. 测试功耗优化模块初始化
    total_tests++;
    if (test_power_optimization_init() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 功耗优化模块初始化测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 功耗优化模块初始化测试通过");
    }
    
    // 5. 测试状态功耗配置应用
    total_tests++;
    if (test_state_power_configuration() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 状态功耗配置应用测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 状态功耗配置应用测试通过");
    }
    
    // 6. 测试CPU频率配置
    total_tests++;
    if (test_cpu_frequency_configuration() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ CPU频率配置测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ CPU频率配置测试通过");
    }
    
    // 7. 测试深度睡眠优化
    total_tests++;
    if (test_deep_sleep_optimization() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 深度睡眠优化测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 深度睡眠优化测试通过");
    }
    
    // 8. 测试功耗分析
    total_tests++;
    if (test_power_analysis() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 功耗分析测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 功耗分析测试通过");
    }
    
    // 9. 测试实时功耗监控
    total_tests++;
    if (test_power_monitoring() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 实时功耗监控测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 实时功耗监控测试通过");
    }
    
    // 10. 测试特定场景功耗
    total_tests++;
    if (test_specific_scenario_power() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 特定场景功耗测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 特定场景功耗测试通过");
    }
    
    // 测试结果汇总
    DEBUG_LOGI(TAG, "=== 功耗优化测试完成 ===");
    DEBUG_LOGI(TAG, "总测试数: %d", total_tests);
    DEBUG_LOGI(TAG, "通过测试: %d", total_tests - failed_tests);
    DEBUG_LOGI(TAG, "失败测试: %d", failed_tests);
    DEBUG_LOGI(TAG, "通过率: %.1f%%", (float)(total_tests - failed_tests) / total_tests * 100.0f);
    
    if (failed_tests == 0) {
        DEBUG_LOGI(TAG, "🎉 所有功耗优化测试通过！");
    } else {
        DEBUG_LOGE(TAG, "❌ %d个功耗优化测试失败！", failed_tests);
    }
    
    return failed_tests;
}
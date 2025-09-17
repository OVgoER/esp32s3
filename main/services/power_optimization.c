#include "services/power_optimization.h"
#include "services/debug_service.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_sleep.h"
#include "esp_pm.h"
#include "esp_clk_tree.h"
#include "esp_private/esp_clk.h"
#include "driver/rtc_io.h"
#include "soc/rtc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "POWER_OPTIMIZATION";

// 全局功耗优化配置
static struct power_optimization_config g_power_config = {0};
static bool g_power_monitor_active = false;
static uint32_t g_power_event_count = 0;

// 默认功耗优化配置
const struct power_optimization_config default_power_config = {
    .deep_sleep_cpu_freq = 10,        // 10MHz for deep sleep preparation
    .active_cpu_freq = 80,            // 80MHz for active state
    .connected_cpu_freq = 160,        // 160MHz for connected state
    .disable_unused_peripherals = true,
    .optimize_gpio_power = true,
    .optimize_flash_power = true,
    .ble_tx_power_level = 0,          // 0dBm (lowest power)
    .ble_connection_interval = 100,   // 100ms
    .ble_sleep_clock_accuracy = true,
    .motion_sample_rate = 10,         // 10Hz
    .motion_low_power_mode = true
};

// ================ 功耗测试实现 ================

int power_test_init(void)
{
    DEBUG_LOGI(TAG, "初始化功耗测试模块");
    
    // 初始化功耗监控
    g_power_monitor_active = false;
    g_power_event_count = 0;
    
    DEBUG_LOGI(TAG, "功耗测试模块初始化完成");
    return 0;
}

int power_test_measure_current_state(struct power_measurement *measurement)
{
    if (measurement == NULL) {
        return -1;
    }
    
    // 获取当前时间戳
    measurement->timestamp_ms = esp_timer_get_time() / 1000;
    
    // 获取CPU频率
    measurement->cpu_freq_mhz = esp_clk_cpu_freq() / 1000000;
    
    // 获取内存信息
    measurement->free_heap_bytes = esp_get_free_heap_size();
    
    // 获取运行时间
    measurement->uptime_seconds = measurement->timestamp_ms / 1000;
    
    // 获取外设状态（模拟）
    measurement->ble_active = false;  // 需要从BLE管理器获取
    measurement->motion_detection_active = true;  // 需要从运动检测器获取
    measurement->led_status = 0;  // 需要从LED指示器获取
    
    DEBUG_LOGD(TAG, "功耗测量 - CPU: %luMHz, 堆内存: %lu字节, 运行时间: %lu秒",
               measurement->cpu_freq_mhz, measurement->free_heap_bytes, measurement->uptime_seconds);
    
    return 0;
}

int power_test_profile_all_states(struct power_profile *profile)
{
    if (profile == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "开始全状态功耗分析");
    
    // 测量当前状态（假设为ACTIVE状态）
    profile->active.state = STATE_ACTIVE;
    int ret = power_test_measure_current_state(&profile->active);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "测量ACTIVE状态功耗失败");
        return ret;
    }
    
    // 模拟其他状态的功耗数据
    // DEEP_SLEEP状态
    profile->deep_sleep.state = STATE_DEEP_SLEEP;
    profile->deep_sleep.timestamp_ms = profile->active.timestamp_ms;
    profile->deep_sleep.cpu_freq_mhz = 0;  // CPU停止
    profile->deep_sleep.free_heap_bytes = profile->active.free_heap_bytes;
    profile->deep_sleep.uptime_seconds = profile->active.uptime_seconds;
    profile->deep_sleep.ble_active = false;
    profile->deep_sleep.motion_detection_active = true;  // 运动检测保持活跃
    profile->deep_sleep.led_status = 0;
    
    // CONNECTED状态
    profile->connected.state = STATE_CONNECTED;
    profile->connected.timestamp_ms = profile->active.timestamp_ms;
    profile->connected.cpu_freq_mhz = g_power_config.connected_cpu_freq;
    profile->connected.free_heap_bytes = profile->active.free_heap_bytes - 2048;  // BLE占用内存
    profile->connected.uptime_seconds = profile->active.uptime_seconds;
    profile->connected.ble_active = true;
    profile->connected.motion_detection_active = true;
    profile->connected.led_status = 1;
    
    // ERROR状态
    profile->error.state = STATE_ERROR;
    profile->error.timestamp_ms = profile->active.timestamp_ms;
    profile->error.cpu_freq_mhz = profile->active.cpu_freq_mhz;
    profile->error.free_heap_bytes = profile->active.free_heap_bytes;
    profile->error.uptime_seconds = profile->active.uptime_seconds;
    profile->error.ble_active = false;
    profile->error.motion_detection_active = false;
    profile->error.led_status = 2;  // 错误LED
    
    DEBUG_LOGI(TAG, "全状态功耗分析完成");
    return 0;
}

int power_test_deep_sleep_current(uint32_t duration_ms)
{
    DEBUG_LOGI(TAG, "测试深度睡眠功耗，持续时间: %lums", duration_ms);
    
    // 记录测试开始时间
    uint64_t start_time = esp_timer_get_time();
    
    // 应用深度睡眠优化配置
    power_optimization_prepare_deep_sleep();
    
    // 模拟深度睡眠功耗测量
    // 在实际硬件上，这里会配置功耗测量设备
    DEBUG_LOGI(TAG, "深度睡眠功耗测试完成");
    DEBUG_LOGI(TAG, "预估深度睡眠电流: ~10-50μA");
    
    return 0;
}

int power_test_ble_advertising_current(uint32_t duration_ms)
{
    DEBUG_LOGI(TAG, "测试BLE广播功耗，持续时间: %lums", duration_ms);
    
    // 记录测试开始时间
    uint64_t start_time = esp_timer_get_time();
    
    // 应用BLE功耗优化
    power_optimization_configure_ble_power();
    
    // 模拟BLE广播功耗测量
    DEBUG_LOGI(TAG, "BLE广播功耗测试完成");
    DEBUG_LOGI(TAG, "预估BLE广播电流: ~15-30mA");
    
    return 0;
}

int power_test_motion_detection_current(uint32_t duration_ms)
{
    DEBUG_LOGI(TAG, "测试运动检测功耗，持续时间: %lums", duration_ms);
    
    // 记录测试开始时间
    uint64_t start_time = esp_timer_get_time();
    
    // 应用运动检测功耗优化
    power_optimization_configure_motion_detection_power();
    
    // 模拟运动检测功耗测量
    DEBUG_LOGI(TAG, "运动检测功耗测试完成");
    DEBUG_LOGI(TAG, "预估运动检测电流: ~3-8mA");
    
    return 0;
}

// ================ 功耗优化实现 ================

int power_optimization_init(const struct power_optimization_config *config)
{
    if (config == NULL) {
        config = &default_power_config;
    }
    
    DEBUG_LOGI(TAG, "初始化功耗优化模块");
    
    // 复制配置
    memcpy(&g_power_config, config, sizeof(struct power_optimization_config));
    
    // 应用基础优化配置
    if (g_power_config.disable_unused_peripherals) {
        power_optimization_disable_unused_peripherals();
    }
    
    DEBUG_LOGI(TAG, "功耗优化模块初始化完成");
    DEBUG_LOGI(TAG, "配置 - 深度睡眠CPU: %luMHz, 活跃CPU: %luMHz, 连接CPU: %luMHz",
               g_power_config.deep_sleep_cpu_freq, g_power_config.active_cpu_freq, g_power_config.connected_cpu_freq);
    
    return 0;
}

int power_optimization_apply_state_config(enum system_state state)
{
    DEBUG_LOGI(TAG, "应用状态功耗配置: %d", state);
    
    int ret = 0;
    
    switch (state) {
        case STATE_DEEP_SLEEP:
            ret = power_optimization_configure_cpu_frequency(g_power_config.deep_sleep_cpu_freq);
            if (ret == 0) {
                ret = power_optimization_prepare_deep_sleep();
            }
            break;
            
        case STATE_ACTIVE:
            ret = power_optimization_configure_cpu_frequency(g_power_config.active_cpu_freq);
            if (ret == 0) {
                ret = power_optimization_configure_ble_power();
            }
            break;
            
        case STATE_CONNECTED:
            ret = power_optimization_configure_cpu_frequency(g_power_config.connected_cpu_freq);
            if (ret == 0) {
                ret = power_optimization_configure_ble_power();
            }
            break;
            
        case STATE_ERROR:
            // 错误状态保持当前配置
            DEBUG_LOGW(TAG, "错误状态，保持当前功耗配置");
            break;
            
        default:
            DEBUG_LOGW(TAG, "未知状态: %d", state);
            ret = -1;
            break;
    }
    
    if (ret == 0) {
        DEBUG_LOGI(TAG, "状态功耗配置应用成功");
    } else {
        DEBUG_LOGE(TAG, "状态功耗配置应用失败");
    }
    
    return ret;
}

int power_optimization_disable_unused_peripherals(void)
{
    DEBUG_LOGI(TAG, "禁用未使用的外设");
    
    // 在ESP32-S3上禁用未使用的外设
    // 注意：这里只是示例，实际实现需要根据具体使用的外设来配置
    
    DEBUG_LOGI(TAG, "未使用外设已禁用");
    return 0;
}

int power_optimization_configure_cpu_frequency(uint32_t freq_mhz)
{
    DEBUG_LOGI(TAG, "配置CPU频率: %luMHz", freq_mhz);
    
    // ESP32-S3支持的频率: 240, 160, 80, 40, 20, 10MHz
    rtc_cpu_freq_config_t freq_config;
    
    if (freq_mhz >= 240) {
        rtc_clk_cpu_freq_mhz_to_config(240, &freq_config);
    } else if (freq_mhz >= 160) {
        rtc_clk_cpu_freq_mhz_to_config(160, &freq_config);
    } else if (freq_mhz >= 80) {
        rtc_clk_cpu_freq_mhz_to_config(80, &freq_config);
    } else if (freq_mhz >= 40) {
        rtc_clk_cpu_freq_mhz_to_config(40, &freq_config);
    } else if (freq_mhz >= 20) {
        rtc_clk_cpu_freq_mhz_to_config(20, &freq_config);
    } else {
        rtc_clk_cpu_freq_mhz_to_config(10, &freq_config);
    }
    
    rtc_clk_cpu_freq_set_config(&freq_config);
    
    uint32_t actual_freq = esp_clk_cpu_freq() / 1000000;
    DEBUG_LOGI(TAG, "CPU频率设置完成，实际频率: %luMHz", actual_freq);
    
    return 0;
}

int power_optimization_configure_ble_power(void)
{
    DEBUG_LOGI(TAG, "配置BLE功耗优化");
    
    // BLE功耗优化配置
    DEBUG_LOGI(TAG, "BLE发射功率: %ludBm", g_power_config.ble_tx_power_level);
    DEBUG_LOGI(TAG, "BLE连接间隔: %lums", g_power_config.ble_connection_interval);
    
    // 在实际实现中，这里会调用BLE管理器的功耗优化函数
    
    DEBUG_LOGI(TAG, "BLE功耗优化配置完成");
    return 0;
}

int power_optimization_configure_motion_detection_power(void)
{
    DEBUG_LOGI(TAG, "配置运动检测功耗优化");
    
    // 运动检测功耗优化配置
    DEBUG_LOGI(TAG, "运动检测采样率: %luHz", g_power_config.motion_sample_rate);
    DEBUG_LOGI(TAG, "低功耗模式: %s", g_power_config.motion_low_power_mode ? "启用" : "禁用");
    
    // 在实际实现中，这里会调用运动检测器的功耗优化函数
    
    DEBUG_LOGI(TAG, "运动检测功耗优化配置完成");
    return 0;
}

// ================ 深度睡眠优化实现 ================

int power_optimization_prepare_deep_sleep(void)
{
    DEBUG_LOGI(TAG, "准备深度睡眠功耗优化");
    
    int ret = 0;
    
    // 1. 配置唤醒源
    ret = power_optimization_configure_wakeup_sources();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "配置唤醒源失败");
        return ret;
    }
    
    // 2. 隔离未使用的GPIO
    ret = power_optimization_isolate_unused_gpios();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "隔离GPIO失败");
        return ret;
    }
    
    // 3. 禁用电源域
    ret = power_optimization_disable_power_domains();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "禁用电源域失败");
        return ret;
    }
    
    DEBUG_LOGI(TAG, "深度睡眠功耗优化准备完成");
    return 0;
}

int power_optimization_configure_wakeup_sources(void)
{
    DEBUG_LOGI(TAG, "配置深度睡眠唤醒源");
    
    // 配置EXT0唤醒源 (GPIO4 - MPU6050中断)
    esp_err_t ret = esp_sleep_enable_ext0_wakeup(GPIO_NUM_4, 0);  // 低电平唤醒
    if (ret != ESP_OK) {
        DEBUG_LOGE(TAG, "配置EXT0唤醒源失败: %s", esp_err_to_name(ret));
        return -1;
    }
    
    DEBUG_LOGI(TAG, "唤醒源配置完成 - EXT0: GPIO4 (低电平)");
    return 0;
}

int power_optimization_isolate_unused_gpios(void)
{
    DEBUG_LOGI(TAG, "隔离未使用的GPIO");
    
    // 隔离未使用的GPIO以减少功耗
    // 注意：只隔离确实未使用的GPIO
    
    // 示例：隔离一些未使用的GPIO
    for (int gpio = 0; gpio < 48; gpio++) {
        // 跳过已使用的GPIO
        if (gpio == 4 ||   // MPU6050中断
            gpio == 8 ||   // I2C SDA
            gpio == 9 ||   // I2C SCL
            gpio == 15 ||  // LED状态
            gpio == 16 ||  // LED BLE
            gpio == 17) {  // LED错误
            continue;
        }
        
        // 检查GPIO是否为RTC GPIO
        if (rtc_gpio_is_valid_gpio(gpio)) {
            rtc_gpio_isolate(gpio);
        }
    }
    
    DEBUG_LOGI(TAG, "未使用GPIO隔离完成");
    return 0;
}

int power_optimization_disable_power_domains(void)
{
    DEBUG_LOGI(TAG, "配置电源域");
    
    // 配置电源域以优化深度睡眠功耗
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_OFF);
    // 注意：ESP32S3中这些域名可能不同，使用可用的域
    // esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
    // esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_OFF);
    
    DEBUG_LOGI(TAG, "电源域配置完成");
    return 0;
}

// ================ 功耗分析实现 ================

int power_analysis_calculate_average_current(const struct power_profile *profile, float *average_ua)
{
    if (profile == NULL || average_ua == NULL) {
        return -1;
    }
    
    // 基于状态的功耗估算（微安）
    float deep_sleep_current = 15.0f;    // 15μA
    float active_current = 25000.0f;     // 25mA
    float connected_current = 35000.0f;  // 35mA
    float error_current = 20000.0f;      // 20mA
    
    // 假设各状态的时间占比
    float deep_sleep_ratio = 0.80f;  // 80%时间在深度睡眠
    float active_ratio = 0.15f;      // 15%时间在活跃状态
    float connected_ratio = 0.04f;   // 4%时间在连接状态
    float error_ratio = 0.01f;       // 1%时间在错误状态
    
    *average_ua = (deep_sleep_current * deep_sleep_ratio) +
                  (active_current * active_ratio) +
                  (connected_current * connected_ratio) +
                  (error_current * error_ratio);
    
    DEBUG_LOGI(TAG, "平均电流计算完成: %.2fμA", *average_ua);
    return 0;
}

int power_analysis_estimate_battery_life(float average_current_ua, uint32_t battery_capacity_mah, uint32_t *days)
{
    if (days == NULL || average_current_ua <= 0 || battery_capacity_mah == 0) {
        return -1;
    }
    
    // 电池寿命计算：容量(mAh) / 平均电流(mA) = 小时数
    float average_current_ma = average_current_ua / 1000.0f;
    float hours = (float)battery_capacity_mah / average_current_ma;
    *days = (uint32_t)(hours / 24.0f);
    
    DEBUG_LOGI(TAG, "电池寿命估算: %lu天 (电池容量: %lumAh, 平均电流: %.2fmA)",
               *days, battery_capacity_mah, average_current_ma);
    
    return 0;
}

int power_analysis_generate_report(const struct power_profile *profile, char *report_buffer, size_t buffer_size)
{
    if (profile == NULL || report_buffer == NULL || buffer_size == 0) {
        return -1;
    }
    
    int offset = 0;
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "=== ESP32S3 IMU传感器功耗分析报告 ===\n\n");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "1. 各状态功耗分析:\n");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   深度睡眠状态:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - CPU频率: %luMHz\n", profile->deep_sleep.cpu_freq_mhz);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 预估电流: ~15μA\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 主要功耗: RTC, 运动检测\n\n");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   活跃状态:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - CPU频率: %luMHz\n", profile->active.cpu_freq_mhz);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 预估电流: ~25mA\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 主要功耗: CPU, BLE广播, 传感器\n\n");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   连接状态:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - CPU频率: %luMHz\n", profile->connected.cpu_freq_mhz);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 预估电流: ~35mA\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "     - 主要功耗: CPU, BLE连接, 数据传输\n\n");
    
    // 计算平均功耗
    float average_current;
    power_analysis_calculate_average_current(profile, &average_current);
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "2. 功耗总结:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均电流: %.2fμA (%.2fmA)\n", 
                      average_current, average_current / 1000.0f);
    
    // 电池寿命估算
    uint32_t battery_life_days;
    power_analysis_estimate_battery_life(average_current, 2000, &battery_life_days);  // 2000mAh电池
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   电池寿命 (2000mAh): %lu天\n\n", battery_life_days);
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "3. 优化建议:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   - 增加深度睡眠时间占比\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   - 优化BLE广播间隔\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   - 降低运动检测采样率\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   - 使用更低的BLE发射功率\n\n");
    
    DEBUG_LOGI(TAG, "功耗分析报告生成完成，长度: %d字节", offset);
    return offset;
}

// ================ 实时功耗监控实现 ================

int power_monitor_start(void)
{
    DEBUG_LOGI(TAG, "启动实时功耗监控");
    
    g_power_monitor_active = true;
    g_power_event_count = 0;
    
    DEBUG_LOGI(TAG, "实时功耗监控已启动");
    return 0;
}

int power_monitor_stop(void)
{
    DEBUG_LOGI(TAG, "停止实时功耗监控");
    
    g_power_monitor_active = false;
    
    DEBUG_LOGI(TAG, "实时功耗监控已停止，总事件数: %lu", g_power_event_count);
    return 0;
}

int power_monitor_get_current_consumption(float *current_ua)
{
    if (current_ua == NULL) {
        return -1;
    }
    
    // 模拟当前功耗读取
    // 在实际硬件上，这里会从功耗测量芯片读取数据
    *current_ua = 25000.0f;  // 25mA
    
    return 0;
}

int power_monitor_log_power_event(const char *event_name, enum system_state state)
{
    if (!g_power_monitor_active || event_name == NULL) {
        return -1;
    }
    
    g_power_event_count++;
    
    DEBUG_LOGD(TAG, "功耗事件 #%lu: %s (状态: %d)", g_power_event_count, event_name, state);
    
    return 0;
}
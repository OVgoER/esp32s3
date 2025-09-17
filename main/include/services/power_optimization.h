#ifndef POWER_OPTIMIZATION_H
#define POWER_OPTIMIZATION_H

#include <stdint.h>
#include <stdbool.h>
#include "system_types.h"

// ================ 功耗测试结构 ================
struct power_measurement {
    uint32_t timestamp_ms;          // 测量时间戳
    enum system_state state;        // 系统状态
    uint32_t cpu_freq_mhz;         // CPU频率
    uint32_t free_heap_bytes;      // 空闲堆内存
    uint32_t uptime_seconds;       // 运行时间
    bool ble_active;               // BLE是否活跃
    bool motion_detection_active;  // 运动检测是否活跃
    uint8_t led_status;           // LED状态
};

struct power_profile {
    struct power_measurement deep_sleep;    // 深度睡眠状态
    struct power_measurement active;        // 活跃状态
    struct power_measurement connected;     // 连接状态
    struct power_measurement error;         // 错误状态
};

// ================ 功耗优化配置 ================
struct power_optimization_config {
    // CPU频率优化
    uint32_t deep_sleep_cpu_freq;    // 深度睡眠CPU频率 (MHz)
    uint32_t active_cpu_freq;        // 活跃状态CPU频率 (MHz)
    uint32_t connected_cpu_freq;     // 连接状态CPU频率 (MHz)
    
    // 外设优化
    bool disable_unused_peripherals; // 禁用未使用的外设
    bool optimize_gpio_power;        // 优化GPIO功耗
    bool optimize_flash_power;       // 优化Flash功耗
    
    // BLE优化
    uint32_t ble_tx_power_level;     // BLE发射功率级别
    uint32_t ble_connection_interval; // BLE连接间隔
    bool ble_sleep_clock_accuracy;   // BLE睡眠时钟精度优化
    
    // 运动检测优化
    uint32_t motion_sample_rate;     // 运动检测采样率
    bool motion_low_power_mode;      // 运动检测低功耗模式
};

// ================ 函数声明 ================

// 功耗测试
int power_test_init(void);
int power_test_measure_current_state(struct power_measurement *measurement);
int power_test_profile_all_states(struct power_profile *profile);
int power_test_deep_sleep_current(uint32_t duration_ms);
int power_test_ble_advertising_current(uint32_t duration_ms);
int power_test_motion_detection_current(uint32_t duration_ms);

// 功耗优化
int power_optimization_init(const struct power_optimization_config *config);
int power_optimization_apply_state_config(enum system_state state);
int power_optimization_disable_unused_peripherals(void);
int power_optimization_configure_cpu_frequency(uint32_t freq_mhz);
int power_optimization_configure_ble_power(void);
int power_optimization_configure_motion_detection_power(void);

// 深度睡眠优化
int power_optimization_prepare_deep_sleep(void);
int power_optimization_configure_wakeup_sources(void);
int power_optimization_isolate_unused_gpios(void);
int power_optimization_disable_power_domains(void);

// 功耗分析
int power_analysis_calculate_average_current(const struct power_profile *profile, float *average_ua);
int power_analysis_estimate_battery_life(float average_current_ua, uint32_t battery_capacity_mah, uint32_t *days);
int power_analysis_generate_report(const struct power_profile *profile, char *report_buffer, size_t buffer_size);

// 实时功耗监控
int power_monitor_start(void);
int power_monitor_stop(void);
int power_monitor_get_current_consumption(float *current_ua);
int power_monitor_log_power_event(const char *event_name, enum system_state state);

// 默认配置
extern const struct power_optimization_config default_power_config;

#endif // POWER_OPTIMIZATION_H
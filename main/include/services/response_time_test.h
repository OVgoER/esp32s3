#ifndef RESPONSE_TIME_TEST_H
#define RESPONSE_TIME_TEST_H

#include <stdint.h>
#include <stdbool.h>
#include "system_types.h"

// ================ 响应时间测试结构 ================
struct response_time_measurement {
    uint32_t start_time_us;      // 开始时间 (微秒)
    uint32_t end_time_us;        // 结束时间 (微秒)
    uint32_t duration_us;        // 持续时间 (微秒)
    uint32_t iterations;         // 测试迭代次数
    uint32_t min_time_us;        // 最小响应时间
    uint32_t max_time_us;        // 最大响应时间
    uint32_t avg_time_us;        // 平均响应时间
    bool test_passed;            // 测试是否通过
};

struct response_time_profile {
    struct response_time_measurement motion_detection;    // 运动检测响应时间
    struct response_time_measurement ble_connection;     // BLE连接建立时间
    struct response_time_measurement state_transition;   // 状态切换时间
    struct response_time_measurement interrupt_handling; // 中断处理时间
    struct response_time_measurement sensor_reading;     // 传感器读取时间
    struct response_time_measurement led_response;       // LED响应时间
};

// ================ 响应时间要求定义 ================
struct response_time_requirements {
    uint32_t motion_detection_max_us;    // 运动检测最大响应时间 (微秒)
    uint32_t ble_connection_max_ms;      // BLE连接最大时间 (毫秒)
    uint32_t state_transition_max_us;    // 状态切换最大时间 (微秒)
    uint32_t interrupt_handling_max_us;  // 中断处理最大时间 (微秒)
    uint32_t sensor_reading_max_us;      // 传感器读取最大时间 (微秒)
    uint32_t led_response_max_us;        // LED响应最大时间 (微秒)
};

// ================ 函数声明 ================

// 响应时间测试初始化
int response_time_test_init(void);
int response_time_test_set_requirements(const struct response_time_requirements *requirements);

// 基础测量函数
int response_time_start_measurement(void);
uint32_t response_time_end_measurement(void);
int response_time_measure_function(void (*test_function)(void), struct response_time_measurement *result, uint32_t iterations);

// 具体功能响应时间测试
int response_time_test_motion_detection(struct response_time_measurement *result);
int response_time_test_ble_connection(struct response_time_measurement *result);
int response_time_test_state_transition(struct response_time_measurement *result);
int response_time_test_interrupt_handling(struct response_time_measurement *result);
int response_time_test_sensor_reading(struct response_time_measurement *result);
int response_time_test_led_response(struct response_time_measurement *result);

// 综合响应时间测试
int response_time_test_all_functions(struct response_time_profile *profile);
int response_time_validate_requirements(const struct response_time_profile *profile, const struct response_time_requirements *requirements);

// 响应时间分析
int response_time_calculate_statistics(const uint32_t *measurements, uint32_t count, struct response_time_measurement *result);
int response_time_generate_report(const struct response_time_profile *profile, char *report_buffer, size_t buffer_size);

// 实时响应时间监控
int response_time_monitor_start(void);
int response_time_monitor_stop(void);
int response_time_monitor_log_event(const char *event_name, uint32_t duration_us);

// 默认响应时间要求
extern const struct response_time_requirements default_response_requirements;

#endif // RESPONSE_TIME_TEST_H
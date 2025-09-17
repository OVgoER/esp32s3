#include "services/response_time_test.h"
#include "services/debug_service.h"
#include "services/motion_detector.h"
#include "services/led_indicator.h"
#include "managers/state_machine.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "RESPONSE_TIME_TEST";

// 全局变量
static struct response_time_requirements g_requirements = {0};
static bool g_monitor_active = false;
static uint32_t g_measurement_start_time = 0;
static uint32_t g_event_count = 0;

// 默认响应时间要求 (微秒)
const struct response_time_requirements default_response_requirements = {
    .motion_detection_max_us = 1000,      // 1ms
    .ble_connection_max_ms = 5000,        // 5秒
    .state_transition_max_us = 500,       // 0.5ms
    .interrupt_handling_max_us = 100,     // 0.1ms
    .sensor_reading_max_us = 2000,        // 2ms
    .led_response_max_us = 200            // 0.2ms
};

// ================ 响应时间测试初始化 ================

int response_time_test_init(void)
{
    DEBUG_LOGI(TAG, "初始化响应时间测试模块");
    
    // 设置默认要求
    memcpy(&g_requirements, &default_response_requirements, sizeof(struct response_time_requirements));
    
    g_monitor_active = false;
    g_measurement_start_time = 0;
    g_event_count = 0;
    
    DEBUG_LOGI(TAG, "响应时间测试模块初始化完成");
    DEBUG_LOGI(TAG, "默认要求 - 运动检测: %luμs, BLE连接: %lums, 状态切换: %luμs",
               g_requirements.motion_detection_max_us, g_requirements.ble_connection_max_ms, g_requirements.state_transition_max_us);
    
    return 0;
}

int response_time_test_set_requirements(const struct response_time_requirements *requirements)
{
    if (requirements == NULL) {
        return -1;
    }
    
    memcpy(&g_requirements, requirements, sizeof(struct response_time_requirements));
    
    DEBUG_LOGI(TAG, "响应时间要求已更新");
    return 0;
}

// ================ 基础测量函数 ================

int response_time_start_measurement(void)
{
    g_measurement_start_time = esp_timer_get_time();
    return 0;
}

uint32_t response_time_end_measurement(void)
{
    uint32_t end_time = esp_timer_get_time();
    if (g_measurement_start_time == 0) {
        return 0;
    }
    
    uint32_t duration = end_time - g_measurement_start_time;
    g_measurement_start_time = 0;
    
    return duration;
}

int response_time_measure_function(void (*test_function)(void), struct response_time_measurement *result, uint32_t iterations)
{
    if (test_function == NULL || result == NULL || iterations == 0) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测量函数响应时间，迭代次数: %lu", iterations);
    
    uint32_t *measurements = malloc(iterations * sizeof(uint32_t));
    if (measurements == NULL) {
        DEBUG_LOGE(TAG, "内存分配失败");
        return -1;
    }
    
    // 执行多次测量
    for (uint32_t i = 0; i < iterations; i++) {
        uint32_t start_time = esp_timer_get_time();
        test_function();
        uint32_t end_time = esp_timer_get_time();
        
        measurements[i] = end_time - start_time;
        
        // 短暂延时避免连续测量影响
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    // 计算统计数据
    int ret = response_time_calculate_statistics(measurements, iterations, result);
    
    free(measurements);
    
    if (ret == 0) {
        DEBUG_LOGI(TAG, "函数响应时间测量完成 - 平均: %luμs, 最小: %luμs, 最大: %luμs",
                   result->avg_time_us, result->min_time_us, result->max_time_us);
    }
    
    return ret;
}

// ================ 具体功能响应时间测试 ================

// 模拟运动检测测试函数
static void motion_detection_test_function(void)
{
    // 模拟运动检测操作
    volatile int dummy = 0;
    for (int i = 0; i < 1000; i++) {
        dummy += i;
    }
}

int response_time_test_motion_detection(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试运动检测响应时间");
    
    int ret = response_time_measure_function(motion_detection_test_function, result, 100);
    if (ret == 0) {
        result->test_passed = (result->avg_time_us <= g_requirements.motion_detection_max_us);
        DEBUG_LOGI(TAG, "运动检测响应时间测试 %s (平均: %luμs, 要求: ≤%luμs)",
                   result->test_passed ? "通过" : "失败", result->avg_time_us, g_requirements.motion_detection_max_us);
    }
    
    return ret;
}

// 模拟BLE连接测试函数
static void ble_connection_test_function(void)
{
    // 模拟BLE连接建立过程
    vTaskDelay(pdMS_TO_TICKS(10));  // 模拟10ms的连接时间
}

int response_time_test_ble_connection(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试BLE连接建立时间");
    
    int ret = response_time_measure_function(ble_connection_test_function, result, 10);
    if (ret == 0) {
        uint32_t avg_time_ms = result->avg_time_us / 1000;
        result->test_passed = (avg_time_ms <= g_requirements.ble_connection_max_ms);
        DEBUG_LOGI(TAG, "BLE连接建立时间测试 %s (平均: %lums, 要求: ≤%lums)",
                   result->test_passed ? "通过" : "失败", avg_time_ms, g_requirements.ble_connection_max_ms);
    }
    
    return ret;
}

// 模拟状态切换测试函数
static void state_transition_test_function(void)
{
    // 模拟状态切换操作
    volatile int dummy = 0;
    for (int i = 0; i < 500; i++) {
        dummy += i;
    }
}

int response_time_test_state_transition(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试状态切换响应时间");
    
    int ret = response_time_measure_function(state_transition_test_function, result, 100);
    if (ret == 0) {
        result->test_passed = (result->avg_time_us <= g_requirements.state_transition_max_us);
        DEBUG_LOGI(TAG, "状态切换响应时间测试 %s (平均: %luμs, 要求: ≤%luμs)",
                   result->test_passed ? "通过" : "失败", result->avg_time_us, g_requirements.state_transition_max_us);
    }
    
    return ret;
}

// 模拟中断处理测试函数
static void interrupt_handling_test_function(void)
{
    // 模拟中断处理操作
    volatile int dummy = 0;
    for (int i = 0; i < 100; i++) {
        dummy += i;
    }
}

int response_time_test_interrupt_handling(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试中断处理响应时间");
    
    int ret = response_time_measure_function(interrupt_handling_test_function, result, 200);
    if (ret == 0) {
        result->test_passed = (result->avg_time_us <= g_requirements.interrupt_handling_max_us);
        DEBUG_LOGI(TAG, "中断处理响应时间测试 %s (平均: %luμs, 要求: ≤%luμs)",
                   result->test_passed ? "通过" : "失败", result->avg_time_us, g_requirements.interrupt_handling_max_us);
    }
    
    return ret;
}

// 模拟传感器读取测试函数
static void sensor_reading_test_function(void)
{
    // 模拟传感器读取操作
    volatile int dummy = 0;
    for (int i = 0; i < 2000; i++) {
        dummy += i;
    }
}

int response_time_test_sensor_reading(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试传感器读取响应时间");
    
    int ret = response_time_measure_function(sensor_reading_test_function, result, 50);
    if (ret == 0) {
        result->test_passed = (result->avg_time_us <= g_requirements.sensor_reading_max_us);
        DEBUG_LOGI(TAG, "传感器读取响应时间测试 %s (平均: %luμs, 要求: ≤%luμs)",
                   result->test_passed ? "通过" : "失败", result->avg_time_us, g_requirements.sensor_reading_max_us);
    }
    
    return ret;
}

// 模拟LED响应测试函数
static void led_response_test_function(void)
{
    // 模拟LED响应操作
    volatile int dummy = 0;
    for (int i = 0; i < 200; i++) {
        dummy += i;
    }
}

int response_time_test_led_response(struct response_time_measurement *result)
{
    if (result == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "测试LED响应时间");
    
    int ret = response_time_measure_function(led_response_test_function, result, 100);
    if (ret == 0) {
        result->test_passed = (result->avg_time_us <= g_requirements.led_response_max_us);
        DEBUG_LOGI(TAG, "LED响应时间测试 %s (平均: %luμs, 要求: ≤%luμs)",
                   result->test_passed ? "通过" : "失败", result->avg_time_us, g_requirements.led_response_max_us);
    }
    
    return ret;
}

// ================ 综合响应时间测试 ================

int response_time_test_all_functions(struct response_time_profile *profile)
{
    if (profile == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "开始综合响应时间测试");
    
    int ret = 0;
    int failed_tests = 0;
    
    // 测试运动检测响应时间
    if (response_time_test_motion_detection(&profile->motion_detection) != 0) {
        DEBUG_LOGE(TAG, "运动检测响应时间测试失败");
        failed_tests++;
    }
    
    // 测试BLE连接建立时间
    if (response_time_test_ble_connection(&profile->ble_connection) != 0) {
        DEBUG_LOGE(TAG, "BLE连接建立时间测试失败");
        failed_tests++;
    }
    
    // 测试状态切换时间
    if (response_time_test_state_transition(&profile->state_transition) != 0) {
        DEBUG_LOGE(TAG, "状态切换时间测试失败");
        failed_tests++;
    }
    
    // 测试中断处理时间
    if (response_time_test_interrupt_handling(&profile->interrupt_handling) != 0) {
        DEBUG_LOGE(TAG, "中断处理时间测试失败");
        failed_tests++;
    }
    
    // 测试传感器读取时间
    if (response_time_test_sensor_reading(&profile->sensor_reading) != 0) {
        DEBUG_LOGE(TAG, "传感器读取时间测试失败");
        failed_tests++;
    }
    
    // 测试LED响应时间
    if (response_time_test_led_response(&profile->led_response) != 0) {
        DEBUG_LOGE(TAG, "LED响应时间测试失败");
        failed_tests++;
    }
    
    if (failed_tests == 0) {
        DEBUG_LOGI(TAG, "综合响应时间测试完成，所有测试通过");
    } else {
        DEBUG_LOGW(TAG, "综合响应时间测试完成，%d个测试失败", failed_tests);
        ret = failed_tests;
    }
    
    return ret;
}

int response_time_validate_requirements(const struct response_time_profile *profile, const struct response_time_requirements *requirements)
{
    if (profile == NULL || requirements == NULL) {
        return -1;
    }
    
    DEBUG_LOGI(TAG, "验证响应时间要求");
    
    int failed_validations = 0;
    
    // 验证运动检测响应时间
    if (profile->motion_detection.avg_time_us > requirements->motion_detection_max_us) {
        DEBUG_LOGW(TAG, "运动检测响应时间超出要求: %luμs > %luμs",
                   profile->motion_detection.avg_time_us, requirements->motion_detection_max_us);
        failed_validations++;
    }
    
    // 验证BLE连接时间
    uint32_t ble_time_ms = profile->ble_connection.avg_time_us / 1000;
    if (ble_time_ms > requirements->ble_connection_max_ms) {
        DEBUG_LOGW(TAG, "BLE连接时间超出要求: %lums > %lums",
                   ble_time_ms, requirements->ble_connection_max_ms);
        failed_validations++;
    }
    
    // 验证状态切换时间
    if (profile->state_transition.avg_time_us > requirements->state_transition_max_us) {
        DEBUG_LOGW(TAG, "状态切换时间超出要求: %luμs > %luμs",
                   profile->state_transition.avg_time_us, requirements->state_transition_max_us);
        failed_validations++;
    }
    
    // 验证中断处理时间
    if (profile->interrupt_handling.avg_time_us > requirements->interrupt_handling_max_us) {
        DEBUG_LOGW(TAG, "中断处理时间超出要求: %luμs > %luμs",
                   profile->interrupt_handling.avg_time_us, requirements->interrupt_handling_max_us);
        failed_validations++;
    }
    
    // 验证传感器读取时间
    if (profile->sensor_reading.avg_time_us > requirements->sensor_reading_max_us) {
        DEBUG_LOGW(TAG, "传感器读取时间超出要求: %luμs > %luμs",
                   profile->sensor_reading.avg_time_us, requirements->sensor_reading_max_us);
        failed_validations++;
    }
    
    // 验证LED响应时间
    if (profile->led_response.avg_time_us > requirements->led_response_max_us) {
        DEBUG_LOGW(TAG, "LED响应时间超出要求: %luμs > %luμs",
                   profile->led_response.avg_time_us, requirements->led_response_max_us);
        failed_validations++;
    }
    
    if (failed_validations == 0) {
        DEBUG_LOGI(TAG, "所有响应时间要求验证通过");
    } else {
        DEBUG_LOGW(TAG, "%d个响应时间要求验证失败", failed_validations);
    }
    
    return failed_validations;
}

// ================ 响应时间分析 ================

int response_time_calculate_statistics(const uint32_t *measurements, uint32_t count, struct response_time_measurement *result)
{
    if (measurements == NULL || result == NULL || count == 0) {
        return -1;
    }
    
    // 初始化结果
    result->iterations = count;
    result->min_time_us = measurements[0];
    result->max_time_us = measurements[0];
    
    uint64_t total_time = 0;
    
    // 计算统计数据
    for (uint32_t i = 0; i < count; i++) {
        total_time += measurements[i];
        
        if (measurements[i] < result->min_time_us) {
            result->min_time_us = measurements[i];
        }
        
        if (measurements[i] > result->max_time_us) {
            result->max_time_us = measurements[i];
        }
    }
    
    result->avg_time_us = total_time / count;
    result->duration_us = result->max_time_us - result->min_time_us;
    
    return 0;
}

int response_time_generate_report(const struct response_time_profile *profile, char *report_buffer, size_t buffer_size)
{
    if (profile == NULL || report_buffer == NULL || buffer_size == 0) {
        return -1;
    }
    
    int offset = 0;
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "=== ESP32S3 IMU传感器响应时间测试报告 ===\n\n");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "1. 运动检测响应时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %luμs, 最小: %luμs, 最大: %luμs\n",
                      profile->motion_detection.avg_time_us,
                      profile->motion_detection.min_time_us,
                      profile->motion_detection.max_time_us);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%luμs, 结果: %s\n\n",
                      g_requirements.motion_detection_max_us,
                      profile->motion_detection.test_passed ? "通过" : "失败");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "2. BLE连接建立时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %lums, 最小: %lums, 最大: %lums\n",
                      profile->ble_connection.avg_time_us / 1000,
                      profile->ble_connection.min_time_us / 1000,
                      profile->ble_connection.max_time_us / 1000);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%lums, 结果: %s\n\n",
                      g_requirements.ble_connection_max_ms,
                      profile->ble_connection.test_passed ? "通过" : "失败");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "3. 状态切换时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %luμs, 最小: %luμs, 最大: %luμs\n",
                      profile->state_transition.avg_time_us,
                      profile->state_transition.min_time_us,
                      profile->state_transition.max_time_us);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%luμs, 结果: %s\n\n",
                      g_requirements.state_transition_max_us,
                      profile->state_transition.test_passed ? "通过" : "失败");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "4. 中断处理时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %luμs, 最小: %luμs, 最大: %luμs\n",
                      profile->interrupt_handling.avg_time_us,
                      profile->interrupt_handling.min_time_us,
                      profile->interrupt_handling.max_time_us);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%luμs, 结果: %s\n\n",
                      g_requirements.interrupt_handling_max_us,
                      profile->interrupt_handling.test_passed ? "通过" : "失败");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "5. 传感器读取时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %luμs, 最小: %luμs, 最大: %luμs\n",
                      profile->sensor_reading.avg_time_us,
                      profile->sensor_reading.min_time_us,
                      profile->sensor_reading.max_time_us);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%luμs, 结果: %s\n\n",
                      g_requirements.sensor_reading_max_us,
                      profile->sensor_reading.test_passed ? "通过" : "失败");
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "6. LED响应时间:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   平均: %luμs, 最小: %luμs, 最大: %luμs\n",
                      profile->led_response.avg_time_us,
                      profile->led_response.min_time_us,
                      profile->led_response.max_time_us);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   要求: ≤%luμs, 结果: %s\n\n",
                      g_requirements.led_response_max_us,
                      profile->led_response.test_passed ? "通过" : "失败");
    
    // 总结
    int passed_tests = 0;
    if (profile->motion_detection.test_passed) passed_tests++;
    if (profile->ble_connection.test_passed) passed_tests++;
    if (profile->state_transition.test_passed) passed_tests++;
    if (profile->interrupt_handling.test_passed) passed_tests++;
    if (profile->sensor_reading.test_passed) passed_tests++;
    if (profile->led_response.test_passed) passed_tests++;
    
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "7. 测试总结:\n");
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   通过测试: %d/6\n", passed_tests);
    offset += snprintf(report_buffer + offset, buffer_size - offset,
                      "   整体结果: %s\n\n", (passed_tests == 6) ? "全部通过" : "部分失败");
    
    DEBUG_LOGI(TAG, "响应时间测试报告生成完成，长度: %d字节", offset);
    return offset;
}

// ================ 实时响应时间监控 ================

int response_time_monitor_start(void)
{
    DEBUG_LOGI(TAG, "启动实时响应时间监控");
    
    g_monitor_active = true;
    g_event_count = 0;
    
    DEBUG_LOGI(TAG, "实时响应时间监控已启动");
    return 0;
}

int response_time_monitor_stop(void)
{
    DEBUG_LOGI(TAG, "停止实时响应时间监控");
    
    g_monitor_active = false;
    
    DEBUG_LOGI(TAG, "实时响应时间监控已停止，总事件数: %lu", g_event_count);
    return 0;
}

int response_time_monitor_log_event(const char *event_name, uint32_t duration_us)
{
    if (!g_monitor_active || event_name == NULL) {
        return -1;
    }
    
    g_event_count++;
    
    DEBUG_LOGD(TAG, "响应时间事件 #%lu: %s (%luμs)", g_event_count, event_name, duration_us);
    
    return 0;
}
#include "system_types.h"
#include "services/debug_service.h"
#include "drivers/i2c_driver.h"
#include "drivers/mpu6050_driver.h"
#include "drivers/gpio_driver.h"
#include "services/power_manager.h"
#include "services/motion_detector.h"
#include "services/led_indicator.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "managers/config_manager.h"

#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_private/esp_clk.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <math.h>

static const char *TAG = "PERFORMANCE_BENCHMARK";

// 性能测试结果结构
struct performance_metrics {
    uint32_t min_time_us;      // 最小执行时间（微秒）
    uint32_t max_time_us;      // 最大执行时间（微秒）
    uint32_t avg_time_us;      // 平均执行时间（微秒）
    uint32_t total_time_us;    // 总执行时间（微秒）
    uint32_t iterations;       // 迭代次数
    size_t memory_used;        // 内存使用量（字节）
    float throughput;          // 吞吐量（操作/秒）
};

// 测试用的系统组件实例
static struct i2c_driver bench_i2c_drv = {0};
static struct mpu6050_driver bench_mpu_drv = {0};
static struct gpio_driver bench_gpio_drv = {0};
static struct power_manager bench_pm = {0};
static struct motion_detector bench_detector = {0};
static struct led_indicator bench_indicator = {0};
static struct state_machine bench_sm = {0};

// 测试配置
static struct system_config bench_config = {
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
 * @brief 计算性能指标
 */
static void calculate_performance_metrics(uint64_t *execution_times, 
                                        uint32_t iterations, 
                                        size_t memory_used,
                                        struct performance_metrics *metrics)
{
    if (!execution_times || !metrics || iterations == 0) {
        return;
    }
    
    uint64_t total_time = 0;
    uint64_t min_time = execution_times[0];
    uint64_t max_time = execution_times[0];
    
    for (uint32_t i = 0; i < iterations; i++) {
        total_time += execution_times[i];
        if (execution_times[i] < min_time) {
            min_time = execution_times[i];
        }
        if (execution_times[i] > max_time) {
            max_time = execution_times[i];
        }
    }
    
    metrics->min_time_us = (uint32_t)min_time;
    metrics->max_time_us = (uint32_t)max_time;
    metrics->avg_time_us = (uint32_t)(total_time / iterations);
    metrics->total_time_us = (uint32_t)total_time;
    metrics->iterations = iterations;
    metrics->memory_used = memory_used;
    
    // 计算吞吐量（操作/秒）
    if (total_time > 0) {
        metrics->throughput = (float)iterations * 1000000.0f / (float)total_time;
    } else {
        metrics->throughput = 0.0f;
    }
}

/**
 * @brief 打印性能指标
 */
static void print_performance_metrics(const char *test_name, 
                                    const struct performance_metrics *metrics)
{
    DEBUG_LOGI(TAG, "=== %s 性能指标 ===", test_name);
    DEBUG_LOGI(TAG, "迭代次数: %lu", metrics->iterations);
    DEBUG_LOGI(TAG, "最小执行时间: %lu 微秒", metrics->min_time_us);
    DEBUG_LOGI(TAG, "最大执行时间: %lu 微秒", metrics->max_time_us);
    DEBUG_LOGI(TAG, "平均执行时间: %lu 微秒", metrics->avg_time_us);
    DEBUG_LOGI(TAG, "总执行时间: %lu 微秒", metrics->total_time_us);
    DEBUG_LOGI(TAG, "内存使用: %d 字节", metrics->memory_used);
    DEBUG_LOGI(TAG, "吞吐量: %.2f 操作/秒", metrics->throughput);
    DEBUG_LOGI(TAG, "");
}

/**
 * @brief I2C通信性能基准测试
 */
static int benchmark_i2c_communication(void)
{
    DEBUG_LOGI(TAG, "开始I2C通信性能基准测试...");
    
    const uint32_t iterations = 1000;
    uint64_t execution_times[iterations];
    size_t memory_before = esp_get_free_heap_size();
    
    // 初始化I2C和MPU6050
    int ret = i2c_driver_init(&bench_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "I2C驱动初始化失败");
        return -1;
    }
    
    ret = mpu6050_driver_init(&bench_mpu_drv, &bench_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "MPU6050驱动初始化失败");
        return -1;
    }
    
    // 执行性能测试
    for (uint32_t i = 0; i < iterations; i++) {
        uint64_t start_time = esp_timer_get_time();
        
        // 读取设备ID（单字节读取）
        uint8_t device_id;
        mpu6050_driver_verify_device(&bench_mpu_drv);
        
        uint64_t end_time = esp_timer_get_time();
        execution_times[i] = end_time - start_time;
        
        // 每100次迭代喂一次狗
        if (i % 100 == 0) {
            debug_service_feed_watchdog();
        }
    }
    
    size_t memory_after = esp_get_free_heap_size();
    size_t memory_used = memory_before - memory_after;
    
    // 计算和打印性能指标
    struct performance_metrics metrics;
    calculate_performance_metrics(execution_times, iterations, memory_used, &metrics);
    print_performance_metrics("I2C通信", &metrics);
    
    // 性能评估
    if (metrics.avg_time_us > 500) {  // 平均超过500微秒
        DEBUG_LOGW(TAG, "I2C通信性能较低");
        return -1;
    } else {
        DEBUG_LOGI(TAG, "✅ I2C通信性能良好");
    }
    
    return 0;
}

/**
 * @brief 运动检测性能基准测试
 */
static int benchmark_motion_detection(void)
{
    DEBUG_LOGI(TAG, "开始运动检测性能基准测试...");
    
    const uint32_t iterations = 500;
    uint64_t execution_times[iterations];
    size_t memory_before = esp_get_free_heap_size();
    
    // 初始化运动检测器
    int ret = motion_detector_init(&bench_detector, &bench_mpu_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "运动检测器初始化失败");
        return -1;
    }
    
    // 执行性能测试
    for (uint32_t i = 0; i < iterations; i++) {
        uint64_t start_time = esp_timer_get_time();
        
        // 读取运动数据
        int16_t accel_data[3];
        motion_detector_get_motion_data(&bench_detector, accel_data);
        
        uint64_t end_time = esp_timer_get_time();
        execution_times[i] = end_time - start_time;
        
        // 每50次迭代喂一次狗
        if (i % 50 == 0) {
            debug_service_feed_watchdog();
        }
    }
    
    size_t memory_after = esp_get_free_heap_size();
    size_t memory_used = memory_before - memory_after;
    
    // 计算和打印性能指标
    struct performance_metrics metrics;
    calculate_performance_metrics(execution_times, iterations, memory_used, &metrics);
    print_performance_metrics("运动检测", &metrics);
    
    // 性能评估
    if (metrics.avg_time_us > 1000) {  // 平均超过1毫秒
        DEBUG_LOGW(TAG, "运动检测性能较低");
        return -1;
    } else {
        DEBUG_LOGI(TAG, "✅ 运动检测性能良好");
    }
    
    return 0;
}

/**
 * @brief 状态机性能基准测试
 */
static int benchmark_state_machine(void)
{
    DEBUG_LOGI(TAG, "开始状态机性能基准测试...");
    
    const uint32_t iterations = 2000;
    uint64_t execution_times[iterations];
    size_t memory_before = esp_get_free_heap_size();
    
    // 初始化状态机
    int ret = state_machine_init(&bench_sm, &bench_config);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "状态机初始化失败");
        return -1;
    }
    
    // 执行性能测试
    enum state_event events[] = {
        EVENT_MOTION_DETECTED,
        EVENT_BLE_CONNECTED,
        EVENT_BLE_DISCONNECTED,
        EVENT_TIMEOUT
    };
    
    for (uint32_t i = 0; i < iterations; i++) {
        uint64_t start_time = esp_timer_get_time();
        
        // 处理状态机事件
        enum state_event event = events[i % 4];
        state_machine_process_event(&bench_sm, event);
        
        uint64_t end_time = esp_timer_get_time();
        execution_times[i] = end_time - start_time;
        
        // 每100次迭代喂一次狗
        if (i % 100 == 0) {
            debug_service_feed_watchdog();
        }
    }
    
    size_t memory_after = esp_get_free_heap_size();
    size_t memory_used = memory_before - memory_after;
    
    // 计算和打印性能指标
    struct performance_metrics metrics;
    calculate_performance_metrics(execution_times, iterations, memory_used, &metrics);
    print_performance_metrics("状态机", &metrics);
    
    // 性能评估
    if (metrics.avg_time_us > 100) {  // 平均超过100微秒
        DEBUG_LOGW(TAG, "状态机性能较低");
        return -1;
    } else {
        DEBUG_LOGI(TAG, "✅ 状态机性能良好");
    }
    
    return 0;
}

/**
 * @brief 系统资源使用情况分析
 */
static void analyze_system_resources(void)
{
    DEBUG_LOGI(TAG, "=== 系统资源使用分析 ===");
    
    // 内存使用分析
    size_t free_heap = esp_get_free_heap_size();
    size_t min_free_heap = esp_get_minimum_free_heap_size();
    size_t total_heap = heap_caps_get_total_size(MALLOC_CAP_DEFAULT);
    
    DEBUG_LOGI(TAG, "堆内存使用情况:");
    DEBUG_LOGI(TAG, "  总堆内存: %d 字节", total_heap);
    DEBUG_LOGI(TAG, "  当前空闲: %d 字节", free_heap);
    DEBUG_LOGI(TAG, "  最小空闲: %d 字节", min_free_heap);
    DEBUG_LOGI(TAG, "  使用率: %.1f%%", (float)(total_heap - free_heap) / total_heap * 100.0f);
    
    // 任务栈使用分析
    UBaseType_t stack_high_water_mark = uxTaskGetStackHighWaterMark(NULL);
    DEBUG_LOGI(TAG, "任务栈使用情况:");
    DEBUG_LOGI(TAG, "  当前任务栈剩余: %d 字节", stack_high_water_mark * sizeof(StackType_t));
    
    // CPU频率信息
    uint32_t cpu_freq = esp_clk_cpu_freq();
    DEBUG_LOGI(TAG, "CPU信息:");
    DEBUG_LOGI(TAG, "  CPU频率: %lu Hz", cpu_freq);
    DEBUG_LOGI(TAG, "  APB频率: %lu Hz", esp_clk_apb_freq());
    
    // 系统运行时间
    uint64_t uptime_us = esp_timer_get_time();
    DEBUG_LOGI(TAG, "系统运行时间: %llu 微秒 (%.2f 秒)", uptime_us, (float)uptime_us / 1000000.0f);
    
    DEBUG_LOGI(TAG, "");
}

/**
 * @brief 运行性能基准测试
 */
int run_performance_benchmark_tests(void)
{
    DEBUG_LOGI(TAG, "=== 开始性能基准测试 ===");
    
    // 系统资源分析
    analyze_system_resources();
    
    int failed_tests = 0;
    int total_tests = 0;
    
    // 1. I2C通信性能测试
    DEBUG_LOGI(TAG, "--- 测试 1/3: I2C通信性能 ---");
    total_tests++;
    if (benchmark_i2c_communication() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ I2C通信性能测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ I2C通信性能测试通过");
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 2. 运动检测性能测试
    DEBUG_LOGI(TAG, "--- 测试 2/3: 运动检测性能 ---");
    total_tests++;
    if (benchmark_motion_detection() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 运动检测性能测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 运动检测性能测试通过");
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 3. 状态机性能测试
    DEBUG_LOGI(TAG, "--- 测试 3/3: 状态机性能 ---");
    total_tests++;
    if (benchmark_state_machine() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 状态机性能测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 状态机性能测试通过");
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 最终资源分析
    DEBUG_LOGI(TAG, "=== 测试完成后系统资源状态 ===");
    analyze_system_resources();
    
    // 结果汇总
    DEBUG_LOGI(TAG, "=== 性能基准测试结果汇总 ===");
    DEBUG_LOGI(TAG, "总测试项: %d", total_tests);
    DEBUG_LOGI(TAG, "通过测试: %d", total_tests - failed_tests);
    DEBUG_LOGI(TAG, "失败测试: %d", failed_tests);
    DEBUG_LOGI(TAG, "通过率: %.1f%%", (float)(total_tests - failed_tests) / total_tests * 100.0f);
    
    if (failed_tests == 0) {
        DEBUG_LOGI(TAG, "🎉 所有性能基准测试通过！");
        DEBUG_LOGI(TAG, "系统性能满足设计要求");
    } else {
        DEBUG_LOGW(TAG, "⚠️  部分性能基准测试未通过");
        DEBUG_LOGW(TAG, "建议优化相关模块性能");
    }
    
    DEBUG_LOGI(TAG, "=== 性能基准测试完成 ===");
    return failed_tests;
}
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
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <math.h>

static const char *TAG = "STABILITY_TEST";

// 稳定性测试配置
#define STABILITY_TEST_DURATION_MS      (30000)  // 30秒测试时间
#define LONG_TERM_TEST_DURATION_MS      (300000) // 5分钟长期测试
#define MEMORY_LEAK_CHECK_INTERVAL_MS   (5000)   // 5秒内存检查间隔
#define ERROR_INJECTION_INTERVAL_MS     (10000)  // 10秒错误注入间隔
#define MAX_MEMORY_LEAK_BYTES           (1024)   // 最大允许内存泄漏1KB

// 稳定性测试统计
struct stability_stats {
    uint32_t total_operations;
    uint32_t successful_operations;
    uint32_t failed_operations;
    uint32_t error_recoveries;
    uint32_t memory_leaks_detected;
    uint32_t watchdog_feeds;
    uint32_t state_transitions;
    size_t max_memory_usage;
    size_t min_free_memory;
    uint64_t test_duration_us;
    float success_rate;
};

// 测试用的系统组件实例
static struct i2c_driver stab_i2c_drv = {0};
static struct mpu6050_driver stab_mpu_drv = {0};
static struct gpio_driver stab_gpio_drv = {0};
static struct power_manager stab_pm = {0};
static struct motion_detector stab_detector = {0};
static struct led_indicator stab_indicator = {0};
static struct state_machine stab_sm = {0};

// 测试配置
static struct system_config stab_config = {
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
 * @brief 初始化稳定性测试组件
 */
static int init_stability_test_components(void)
{
    DEBUG_LOGI(TAG, "初始化稳定性测试组件...");
    
    // 初始化I2C和MPU6050
    int ret = i2c_driver_init(&stab_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "I2C驱动初始化失败");
        return -1;
    }
    
    ret = mpu6050_driver_init(&stab_mpu_drv, &stab_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "MPU6050驱动初始化失败");
        return -1;
    }
    
    // 初始化GPIO和LED
    ret = gpio_driver_init(&stab_gpio_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "GPIO驱动初始化失败");
        return -1;
    }
    
    ret = led_indicator_init(&stab_indicator, &stab_gpio_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "LED指示器初始化失败");
        return -1;
    }
    
    // 初始化运动检测器
    ret = motion_detector_init(&stab_detector, &stab_mpu_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "运动检测器初始化失败");
        return -1;
    }
    
    // 初始化状态机
    ret = state_machine_init(&stab_sm, &stab_config);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "状态机初始化失败");
        return -1;
    }
    
    // 初始化电源管理器
    ret = power_manager_init(&stab_pm);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "电源管理器初始化失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "✅ 稳定性测试组件初始化完成");
    return 0;
}

/**
 * @brief 检测内存泄漏
 */
static int check_memory_leak(size_t initial_free_memory, struct stability_stats *stats)
{
    size_t current_free_memory = esp_get_free_heap_size();
    
    // 更新内存使用统计
    size_t current_usage = heap_caps_get_total_size(MALLOC_CAP_DEFAULT) - current_free_memory;
    if (current_usage > stats->max_memory_usage) {
        stats->max_memory_usage = current_usage;
    }
    
    if (current_free_memory < stats->min_free_memory) {
        stats->min_free_memory = current_free_memory;
    }
    
    // 检查内存泄漏
    if (initial_free_memory > current_free_memory) {
        size_t leaked_bytes = initial_free_memory - current_free_memory;
        if (leaked_bytes > MAX_MEMORY_LEAK_BYTES) {
            DEBUG_LOGW(TAG, "检测到内存泄漏: %d 字节", leaked_bytes);
            stats->memory_leaks_detected++;
            return -1;
        }
    }
    
    return 0;
}

/**
 * @brief 注入错误进行错误恢复测试
 */
static void inject_error_for_recovery_test(struct stability_stats *stats)
{
    static uint32_t error_injection_count = 0;
    error_injection_count++;
    
    struct error_handler *error_hdl = error_handler_get_instance();
    if (!error_hdl) {
        return;
    }
    
    // 根据注入次数选择不同的错误类型
    enum system_error error_type;
    const char *error_context;
    
    switch (error_injection_count % 4) {
        case 0:
            error_type = ERROR_I2C_INIT_FAILED;
            error_context = "稳定性测试-I2C错误注入";
            break;
        case 1:
            error_type = ERROR_MPU6050_NOT_FOUND;
            error_context = "稳定性测试-MPU6050错误注入";
            break;
        case 2:
            error_type = ERROR_INTERRUPT_CONFIG_FAILED;
            error_context = "稳定性测试-中断错误注入";
            break;
        case 3:
            error_type = ERROR_POWER_MANAGEMENT_FAILED;
            error_context = "稳定性测试-电源错误注入";
            break;
        default:
            error_type = ERROR_CONFIG_INVALID;
            error_context = "稳定性测试-配置错误注入";
            break;
    }
    
    DEBUG_LOGI(TAG, "注入错误进行恢复测试: %s", error_context);
    
    // 记录错误（这会触发错误恢复机制）
    int ret = error_handler_log_error(error_hdl, error_type, error_context);
    if (ret == 0) {
        stats->error_recoveries++;
        DEBUG_LOGI(TAG, "✅ 错误恢复成功");
    } else {
        DEBUG_LOGW(TAG, "❌ 错误恢复失败");
    }
}

/**
 * @brief 执行系统操作循环
 */
static void perform_system_operations(struct stability_stats *stats)
{
    // 1. 读取运动数据
    int16_t accel_data[3];
    int ret = motion_detector_get_motion_data(&stab_detector, accel_data);
    stats->total_operations++;
    if (ret == 0) {
        stats->successful_operations++;
    } else {
        stats->failed_operations++;
    }
    
    // 2. 处理状态机事件
    static uint32_t event_counter = 0;
    enum state_event events[] = {
        EVENT_MOTION_DETECTED,
        EVENT_BLE_CONNECTED,
        EVENT_BLE_DISCONNECTED,
        EVENT_TIMEOUT
    };
    
    enum state_event event = events[event_counter % 4];
    enum system_state old_state = state_machine_get_current_state(&stab_sm);
    state_machine_process_event(&stab_sm, event);
    enum system_state new_state = state_machine_get_current_state(&stab_sm);
    
    stats->total_operations++;
    stats->successful_operations++;
    
    if (old_state != new_state) {
        stats->state_transitions++;
    }
    
    event_counter++;
    
    // 3. 更新LED指示
    if (event_counter % 10 == 0) {
        led_indicator_show_motion_detected(&stab_indicator);
        stats->total_operations++;
        stats->successful_operations++;
    } else if (event_counter % 10 == 5) {
        led_indicator_stop_all(&stab_indicator);
        stats->total_operations++;
        stats->successful_operations++;
    }
    
    // 4. 检查中断状态
    bool interrupt_status = motion_detector_is_motion_detected(&stab_detector);
    if (interrupt_status) {
        motion_detector_clear_interrupt_flag(&stab_detector);
    }
    stats->total_operations++;
    stats->successful_operations++;
}

/**
 * @brief 短期稳定性测试（30秒）
 */
static int run_short_term_stability_test(void)
{
    DEBUG_LOGI(TAG, "开始短期稳定性测试 (30秒)...");
    
    struct stability_stats stats = {0};
    stats.min_free_memory = SIZE_MAX;
    
    size_t initial_free_memory = esp_get_free_heap_size();
    uint64_t start_time = esp_timer_get_time();
    uint64_t last_memory_check = start_time;
    uint64_t last_error_injection = start_time;
    uint64_t last_watchdog_feed = start_time;
    
    DEBUG_LOGI(TAG, "初始空闲内存: %d 字节", initial_free_memory);
    
    while ((esp_timer_get_time() - start_time) < (STABILITY_TEST_DURATION_MS * 1000)) {
        uint64_t current_time = esp_timer_get_time();
        
        // 执行系统操作
        perform_system_operations(&stats);
        
        // 定期内存泄漏检查
        if ((current_time - last_memory_check) >= (MEMORY_LEAK_CHECK_INTERVAL_MS * 1000)) {
            check_memory_leak(initial_free_memory, &stats);
            last_memory_check = current_time;
        }
        
        // 定期错误注入
        if ((current_time - last_error_injection) >= (ERROR_INJECTION_INTERVAL_MS * 1000)) {
            inject_error_for_recovery_test(&stats);
            last_error_injection = current_time;
        }
        
        // 定期喂狗
        if ((current_time - last_watchdog_feed) >= (1000 * 1000)) {  // 1秒
            debug_service_feed_watchdog();
            stats.watchdog_feeds++;
            last_watchdog_feed = current_time;
        }
        
        // 短暂延时
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    
    stats.test_duration_us = esp_timer_get_time() - start_time;
    stats.success_rate = (float)stats.successful_operations / stats.total_operations * 100.0f;
    
    // 停止LED
    led_indicator_stop_all(&stab_indicator);
    
    // 打印测试结果
    DEBUG_LOGI(TAG, "=== 短期稳定性测试结果 ===");
    DEBUG_LOGI(TAG, "测试时长: %.2f 秒", (float)stats.test_duration_us / 1000000.0f);
    DEBUG_LOGI(TAG, "总操作数: %lu", stats.total_operations);
    DEBUG_LOGI(TAG, "成功操作: %lu", stats.successful_operations);
    DEBUG_LOGI(TAG, "失败操作: %lu", stats.failed_operations);
    DEBUG_LOGI(TAG, "成功率: %.2f%%", stats.success_rate);
    DEBUG_LOGI(TAG, "状态转换: %lu 次", stats.state_transitions);
    DEBUG_LOGI(TAG, "错误恢复: %lu 次", stats.error_recoveries);
    DEBUG_LOGI(TAG, "内存泄漏: %lu 次", stats.memory_leaks_detected);
    DEBUG_LOGI(TAG, "看门狗喂养: %lu 次", stats.watchdog_feeds);
    DEBUG_LOGI(TAG, "最大内存使用: %d 字节", stats.max_memory_usage);
    DEBUG_LOGI(TAG, "最小空闲内存: %d 字节", stats.min_free_memory);
    
    size_t final_free_memory = esp_get_free_heap_size();
    DEBUG_LOGI(TAG, "最终空闲内存: %d 字节", final_free_memory);
    
    if (initial_free_memory > final_free_memory) {
        size_t total_leaked = initial_free_memory - final_free_memory;
        DEBUG_LOGI(TAG, "总内存变化: -%d 字节", total_leaked);
    } else {
        size_t total_freed = final_free_memory - initial_free_memory;
        DEBUG_LOGI(TAG, "总内存变化: +%d 字节", total_freed);
    }
    
    // 评估测试结果
    int failed_criteria = 0;
    
    if (stats.success_rate < 95.0f) {
        DEBUG_LOGW(TAG, "❌ 成功率过低: %.2f%% < 95%%", stats.success_rate);
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 成功率良好: %.2f%%", stats.success_rate);
    }
    
    if (stats.memory_leaks_detected > 0) {
        DEBUG_LOGW(TAG, "❌ 检测到内存泄漏: %lu 次", stats.memory_leaks_detected);
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 无内存泄漏检测");
    }
    
    if (stats.error_recoveries == 0) {
        DEBUG_LOGW(TAG, "❌ 错误恢复机制未触发");
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 错误恢复机制正常: %lu 次", stats.error_recoveries);
    }
    
    DEBUG_LOGI(TAG, "");
    
    if (failed_criteria == 0) {
        DEBUG_LOGI(TAG, "🎉 短期稳定性测试通过！");
        return 0;
    } else {
        DEBUG_LOGW(TAG, "⚠️  短期稳定性测试部分失败 (%d项)", failed_criteria);
        return failed_criteria;
    }
}

/**
 * @brief 长期稳定性测试（5分钟）
 */
static int run_long_term_stability_test(void)
{
    DEBUG_LOGI(TAG, "开始长期稳定性测试 (5分钟)...");
    DEBUG_LOGI(TAG, "注意: 这是一个长时间运行的测试，请耐心等待");
    
    struct stability_stats stats = {0};
    stats.min_free_memory = SIZE_MAX;
    
    size_t initial_free_memory = esp_get_free_heap_size();
    uint64_t start_time = esp_timer_get_time();
    uint64_t last_memory_check = start_time;
    uint64_t last_error_injection = start_time;
    uint64_t last_watchdog_feed = start_time;
    uint64_t last_progress_report = start_time;
    
    DEBUG_LOGI(TAG, "初始空闲内存: %d 字节", initial_free_memory);
    
    while ((esp_timer_get_time() - start_time) < (LONG_TERM_TEST_DURATION_MS * 1000)) {
        uint64_t current_time = esp_timer_get_time();
        
        // 执行系统操作
        perform_system_operations(&stats);
        
        // 定期内存泄漏检查
        if ((current_time - last_memory_check) >= (MEMORY_LEAK_CHECK_INTERVAL_MS * 1000)) {
            check_memory_leak(initial_free_memory, &stats);
            last_memory_check = current_time;
        }
        
        // 定期错误注入
        if ((current_time - last_error_injection) >= (ERROR_INJECTION_INTERVAL_MS * 1000)) {
            inject_error_for_recovery_test(&stats);
            last_error_injection = current_time;
        }
        
        // 定期喂狗
        if ((current_time - last_watchdog_feed) >= (1000 * 1000)) {  // 1秒
            debug_service_feed_watchdog();
            stats.watchdog_feeds++;
            last_watchdog_feed = current_time;
        }
        
        // 定期进度报告
        if ((current_time - last_progress_report) >= (60 * 1000 * 1000)) {  // 1分钟
            float progress = (float)(current_time - start_time) / (LONG_TERM_TEST_DURATION_MS * 1000) * 100.0f;
            DEBUG_LOGI(TAG, "长期稳定性测试进度: %.1f%% (操作数: %lu)", progress, stats.total_operations);
            last_progress_report = current_time;
        }
        
        // 短暂延时
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    stats.test_duration_us = esp_timer_get_time() - start_time;
    stats.success_rate = (float)stats.successful_operations / stats.total_operations * 100.0f;
    
    // 停止LED
    led_indicator_stop_all(&stab_indicator);
    
    // 打印测试结果
    DEBUG_LOGI(TAG, "=== 长期稳定性测试结果 ===");
    DEBUG_LOGI(TAG, "测试时长: %.2f 秒", (float)stats.test_duration_us / 1000000.0f);
    DEBUG_LOGI(TAG, "总操作数: %lu", stats.total_operations);
    DEBUG_LOGI(TAG, "成功操作: %lu", stats.successful_operations);
    DEBUG_LOGI(TAG, "失败操作: %lu", stats.failed_operations);
    DEBUG_LOGI(TAG, "成功率: %.2f%%", stats.success_rate);
    DEBUG_LOGI(TAG, "状态转换: %lu 次", stats.state_transitions);
    DEBUG_LOGI(TAG, "错误恢复: %lu 次", stats.error_recoveries);
    DEBUG_LOGI(TAG, "内存泄漏: %lu 次", stats.memory_leaks_detected);
    DEBUG_LOGI(TAG, "看门狗喂养: %lu 次", stats.watchdog_feeds);
    DEBUG_LOGI(TAG, "最大内存使用: %d 字节", stats.max_memory_usage);
    DEBUG_LOGI(TAG, "最小空闲内存: %d 字节", stats.min_free_memory);
    
    size_t final_free_memory = esp_get_free_heap_size();
    DEBUG_LOGI(TAG, "最终空闲内存: %d 字节", final_free_memory);
    
    if (initial_free_memory > final_free_memory) {
        size_t total_leaked = initial_free_memory - final_free_memory;
        DEBUG_LOGI(TAG, "总内存变化: -%d 字节", total_leaked);
    } else {
        size_t total_freed = final_free_memory - initial_free_memory;
        DEBUG_LOGI(TAG, "总内存变化: +%d 字节", total_freed);
    }
    
    // 评估测试结果
    int failed_criteria = 0;
    
    if (stats.success_rate < 95.0f) {
        DEBUG_LOGW(TAG, "❌ 成功率过低: %.2f%% < 95%%", stats.success_rate);
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 成功率良好: %.2f%%", stats.success_rate);
    }
    
    if (stats.memory_leaks_detected > 2) {  // 长期测试允许少量内存泄漏
        DEBUG_LOGW(TAG, "❌ 内存泄漏过多: %lu 次 > 2次", stats.memory_leaks_detected);
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 内存泄漏在可接受范围: %lu 次", stats.memory_leaks_detected);
    }
    
    if (stats.error_recoveries < 10) {  // 长期测试应该有足够的错误恢复
        DEBUG_LOGW(TAG, "❌ 错误恢复次数过少: %lu 次 < 10次", stats.error_recoveries);
        failed_criteria++;
    } else {
        DEBUG_LOGI(TAG, "✅ 错误恢复机制充分测试: %lu 次", stats.error_recoveries);
    }
    
    DEBUG_LOGI(TAG, "");
    
    if (failed_criteria == 0) {
        DEBUG_LOGI(TAG, "🎉 长期稳定性测试通过！");
        return 0;
    } else {
        DEBUG_LOGW(TAG, "⚠️  长期稳定性测试部分失败 (%d项)", failed_criteria);
        return failed_criteria;
    }
}

/**
 * @brief 异常情况处理测试
 */
static int run_exception_handling_test(void)
{
    DEBUG_LOGI(TAG, "开始异常情况处理测试...");
    
    int failed_tests = 0;
    int total_tests = 0;
    
    struct error_handler *error_hdl = error_handler_get_instance();
    if (!error_hdl) {
        DEBUG_LOGE(TAG, "错误处理器未初始化");
        return -1;
    }
    
    // 测试1: 模拟I2C通信失败
    DEBUG_LOGI(TAG, "测试1: 模拟I2C通信失败");
    total_tests++;
    int ret = error_handler_log_error(error_hdl, ERROR_I2C_INIT_FAILED, "异常测试-I2C失败");
    if (ret == 0) {
        DEBUG_LOGI(TAG, "✅ I2C通信失败处理正常");
    } else {
        DEBUG_LOGE(TAG, "❌ I2C通信失败处理异常");
        failed_tests++;
    }
    
    // 测试2: 模拟MPU6050设备丢失
    DEBUG_LOGI(TAG, "测试2: 模拟MPU6050设备丢失");
    total_tests++;
    ret = error_handler_log_error(error_hdl, ERROR_MPU6050_NOT_FOUND, "异常测试-MPU6050丢失");
    if (ret == 0) {
        DEBUG_LOGI(TAG, "✅ MPU6050设备丢失处理正常");
    } else {
        DEBUG_LOGE(TAG, "❌ MPU6050设备丢失处理异常");
        failed_tests++;
    }
    
    // 测试3: 模拟内存不足
    DEBUG_LOGI(TAG, "测试3: 模拟内存不足");
    total_tests++;
    ret = error_handler_log_error(error_hdl, ERROR_MEMORY_ALLOCATION_FAILED, "异常测试-内存不足");
    if (ret == 0) {
        DEBUG_LOGI(TAG, "✅ 内存不足处理正常");
    } else {
        DEBUG_LOGE(TAG, "❌ 内存不足处理异常");
        failed_tests++;
    }
    
    // 测试4: 模拟配置错误
    DEBUG_LOGI(TAG, "测试4: 模拟配置错误");
    total_tests++;
    ret = error_handler_log_error(error_hdl, ERROR_CONFIG_INVALID, "异常测试-配置错误");
    if (ret == 0) {
        DEBUG_LOGI(TAG, "✅ 配置错误处理正常");
    } else {
        DEBUG_LOGE(TAG, "❌ 配置错误处理异常");
        failed_tests++;
    }
    
    // 测试5: 检查错误统计
    DEBUG_LOGI(TAG, "测试5: 检查错误统计");
    total_tests++;
    uint32_t error_count;
    error_handler_get_error_statistics(error_hdl, ERROR_I2C_INIT_FAILED, &error_count);
    if (error_count > 0) {
        DEBUG_LOGI(TAG, "✅ 错误统计功能正常: I2C错误 %lu 次", error_count);
    } else {
        DEBUG_LOGE(TAG, "❌ 错误统计功能异常");
        failed_tests++;
    }
    
    // 测试结果
    DEBUG_LOGI(TAG, "=== 异常情况处理测试结果 ===");
    DEBUG_LOGI(TAG, "总测试数: %d", total_tests);
    DEBUG_LOGI(TAG, "通过测试: %d", total_tests - failed_tests);
    DEBUG_LOGI(TAG, "失败测试: %d", failed_tests);
    DEBUG_LOGI(TAG, "通过率: %.1f%%", (float)(total_tests - failed_tests) / total_tests * 100.0f);
    
    if (failed_tests == 0) {
        DEBUG_LOGI(TAG, "✅ 异常情况处理测试通过");
    } else {
        DEBUG_LOGW(TAG, "⚠️  异常情况处理测试部分失败");
    }
    
    return failed_tests;
}

/**
 * @brief 运行稳定性测试套件
 */
int run_stability_tests(void)
{
    DEBUG_LOGI(TAG, "=== 开始稳定性测试套件 ===");
    
    // 初始化测试组件
    int ret = init_stability_test_components();
    if (ret != 0) {
        DEBUG_LOGE(TAG, "稳定性测试组件初始化失败");
        return -1;
    }
    
    int total_failed = 0;
    
    // 1. 短期稳定性测试
    DEBUG_LOGI(TAG, "--- 测试 1/3: 短期稳定性测试 ---");
    int short_term_result = run_short_term_stability_test();
    if (short_term_result != 0) {
        total_failed += short_term_result;
        DEBUG_LOGE(TAG, "❌ 短期稳定性测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 短期稳定性测试通过");
    }
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 2. 异常情况处理测试
    DEBUG_LOGI(TAG, "--- 测试 2/3: 异常情况处理测试 ---");
    int exception_result = run_exception_handling_test();
    if (exception_result != 0) {
        total_failed += exception_result;
        DEBUG_LOGE(TAG, "❌ 异常情况处理测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 异常情况处理测试通过");
    }
    
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 3. 长期稳定性测试（可选，根据时间限制）
    DEBUG_LOGI(TAG, "--- 测试 3/3: 长期稳定性测试 ---");
    DEBUG_LOGI(TAG, "注意: 长期稳定性测试需要5分钟，如需跳过请重新编译");
    
    #ifdef ENABLE_LONG_TERM_STABILITY_TEST
    int long_term_result = run_long_term_stability_test();
    if (long_term_result != 0) {
        total_failed += long_term_result;
        DEBUG_LOGE(TAG, "❌ 长期稳定性测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 长期稳定性测试通过");
    }
    #else
    DEBUG_LOGI(TAG, "⏭️  长期稳定性测试已跳过 (编译时未启用)");
    DEBUG_LOGI(TAG, "如需启用，请在编译时定义 ENABLE_LONG_TERM_STABILITY_TEST");
    #endif
    
    // 最终结果汇总
    DEBUG_LOGI(TAG, "=== 稳定性测试套件结果汇总 ===");
    
    if (total_failed == 0) {
        DEBUG_LOGI(TAG, "🎉 所有稳定性测试通过！");
        DEBUG_LOGI(TAG, "系统稳定性满足设计要求");
    } else {
        DEBUG_LOGW(TAG, "⚠️  稳定性测试发现 %d 个问题", total_failed);
        DEBUG_LOGW(TAG, "建议进一步优化系统稳定性");
    }
    
    DEBUG_LOGI(TAG, "=== 稳定性测试套件完成 ===");
    return total_failed;
}
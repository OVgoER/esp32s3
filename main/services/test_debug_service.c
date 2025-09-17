#include "services/debug_service.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "TEST_DEBUG";

// 测试调试服务初始化
static int test_debug_service_init(void)
{
    ESP_LOGI(TAG, "Testing debug service initialization...");
    
    struct debug_service debug;
    
    // 测试初始化
    int ret = debug_service_init(&debug);
    if (ret != 0) {
        ESP_LOGE(TAG, "Debug service init failed");
        return -1;
    }
    
    // 验证初始化状态
    if (!debug.is_initialized) {
        ESP_LOGE(TAG, "Debug service not properly initialized");
        return -1;
    }
    
    if (debug.current_level != DEBUG_LEVEL_INFO) {
        ESP_LOGE(TAG, "Default debug level incorrect");
        return -1;
    }
    
    // 测试去初始化
    ret = debug_service_deinit(&debug);
    if (ret != 0) {
        ESP_LOGE(TAG, "Debug service deinit failed");
        return -1;
    }
    
    ESP_LOGI(TAG, "Debug service initialization test PASSED");
    return 0;
}

// 测试调试级别设置
static int test_debug_level_setting(void)
{
    ESP_LOGI(TAG, "Testing debug level setting...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    
    // 测试设置不同级别
    debug_level_t levels[] = {
        DEBUG_LEVEL_ERROR,
        DEBUG_LEVEL_WARN,
        DEBUG_LEVEL_INFO,
        DEBUG_LEVEL_DEBUG,
        DEBUG_LEVEL_VERBOSE
    };
    
    for (int i = 0; i < sizeof(levels)/sizeof(levels[0]); i++) {
        int ret = debug_service_set_level(&debug, levels[i]);
        if (ret != 0) {
            ESP_LOGE(TAG, "Failed to set debug level %d", levels[i]);
            debug_service_deinit(&debug);
            return -1;
        }
        
        debug_level_t current_level = debug_service_get_level(&debug);
        if (current_level != levels[i]) {
            ESP_LOGE(TAG, "Debug level not set correctly. Expected: %d, Got: %d", 
                     levels[i], current_level);
            debug_service_deinit(&debug);
            return -1;
        }
    }
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "Debug level setting test PASSED");
    return 0;
}

// 测试带时间戳的日志输出
static int test_timestamped_logging(void)
{
    ESP_LOGI(TAG, "Testing timestamped logging...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    debug_service_set_level(&debug, DEBUG_LEVEL_VERBOSE);
    
    // 测试不同级别的日志输出
    debug_log_with_timestamp(DEBUG_LEVEL_ERROR, "TEST", "This is an ERROR message");
    debug_log_with_timestamp(DEBUG_LEVEL_WARN, "TEST", "This is a WARN message");
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "TEST", "This is an INFO message");
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "TEST", "This is a DEBUG message");
    debug_log_with_timestamp(DEBUG_LEVEL_VERBOSE, "TEST", "This is a VERBOSE message");
    
    // 测试格式化输出
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "TEST", "Formatted message: %d, %s", 42, "test");
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "Timestamped logging test PASSED");
    return 0;
}

// 测试状态变化日志
static int test_state_change_logging(void)
{
    ESP_LOGI(TAG, "Testing state change logging...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    
    // 测试状态变化日志
    debug_log_state_change(STATE_DEEP_SLEEP, STATE_ACTIVE, "motion detected");
    debug_log_state_change(STATE_ACTIVE, STATE_CONNECTED, "BLE connection established");
    debug_log_state_change(STATE_CONNECTED, STATE_DEEP_SLEEP, "connection lost");
    debug_log_state_change(STATE_ACTIVE, STATE_ERROR, "system error");
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "State change logging test PASSED");
    return 0;
}

// 测试错误处理器
static int test_error_handler(void)
{
    ESP_LOGI(TAG, "Testing error handler...");
    
    struct error_handler handler;
    int ret = error_handler_init(&handler);
    if (ret != 0) {
        ESP_LOGE(TAG, "Error handler init failed");
        return -1;
    }
    
    // 测试错误字符串获取
    const char *error_str = error_handler_get_error_string(ERROR_I2C_INIT_FAILED);
    if (strcmp(error_str, "I2C_INIT_FAILED") != 0) {
        ESP_LOGE(TAG, "Error string incorrect. Expected: I2C_INIT_FAILED, Got: %s", error_str);
        return -1;
    }
    
    // 测试可恢复错误检查
    if (!error_handler_is_recoverable_error(ERROR_I2C_INIT_FAILED)) {
        ESP_LOGE(TAG, "I2C init error should be recoverable");
        return -1;
    }
    
    if (error_handler_is_recoverable_error(ERROR_MPU6050_NOT_FOUND)) {
        ESP_LOGE(TAG, "MPU6050 not found error should not be recoverable");
        return -1;
    }
    
    // 测试错误记录
    ret = error_handler_log_error(&handler, ERROR_BLE_INIT_FAILED, "test context");
    if (ret != 0) {
        ESP_LOGE(TAG, "Error logging failed");
        return -1;
    }
    
    if (handler.last_error != ERROR_BLE_INIT_FAILED) {
        ESP_LOGE(TAG, "Last error not recorded correctly");
        return -1;
    }
    
    if (handler.error_count != 1) {
        ESP_LOGE(TAG, "Error count not incremented correctly");
        return -1;
    }
    
    ESP_LOGI(TAG, "Error handler test PASSED");
    return 0;
}

// 测试系统状态日志
static int test_system_status_logging(void)
{
    ESP_LOGI(TAG, "Testing system status logging...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    
    // 创建测试系统状态
    struct system_status status = {
        .current_state = STATE_ACTIVE,
        .uptime_seconds = 3600,
        .deep_sleep_count = 10,
        .motion_detect_count = 25,
        .ble_connect_count = 3,
        .battery_percentage = 85,
        .battery_voltage_mv = 3700,
        .last_wakeup_cause = ESP_SLEEP_WAKEUP_EXT0
    };
    
    // 测试系统状态日志
    debug_log_system_status(&status);
    
    // 测试NULL指针处理
    debug_log_system_status(NULL);
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "System status logging test PASSED");
    return 0;
}

// 测试看门狗功能
static int test_watchdog_functionality(void)
{
    ESP_LOGI(TAG, "Testing watchdog functionality...");
    
    // 初始化看门狗（5秒超时）
    int ret = debug_service_init_watchdog(5000);
    if (ret != 0) {
        ESP_LOGE(TAG, "Watchdog initialization failed");
        return -1;
    }
    
    // 测试喂狗
    for (int i = 0; i < 3; i++) {
        ret = debug_service_feed_watchdog();
        if (ret != 0) {
            ESP_LOGE(TAG, "Watchdog feeding failed");
            return -1;
        }
        vTaskDelay(pdMS_TO_TICKS(1000));  // 等待1秒
    }
    
    ESP_LOGI(TAG, "Watchdog functionality test PASSED");
    return 0;
}

// 测试系统健康检查
static int test_system_health_check(void)
{
    ESP_LOGI(TAG, "Testing system health check...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    debug_service_set_level(&debug, DEBUG_LEVEL_DEBUG);
    
    // 执行系统健康检查
    int ret = debug_service_check_system_health();
    ESP_LOGI(TAG, "System health check result: %d", ret);
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "System health check test PASSED");
    return 0;
}

// 测试错误统计功能
static int test_error_statistics(void)
{
    ESP_LOGI(TAG, "Testing error statistics...");
    
    struct error_handler handler;
    error_handler_init(&handler);
    
    // 模拟多个错误
    error_handler_handle_error(&handler, ERROR_I2C_INIT_FAILED);
    error_handler_handle_error(&handler, ERROR_BLE_INIT_FAILED);
    error_handler_handle_error(&handler, ERROR_I2C_INIT_FAILED);
    error_handler_handle_error(&handler, ERROR_CONFIG_INVALID);
    error_handler_handle_error(&handler, ERROR_I2C_INIT_FAILED);
    
    // 测试错误统计
    uint32_t i2c_error_count;
    int ret = error_handler_get_error_statistics(&handler, ERROR_I2C_INIT_FAILED, &i2c_error_count);
    if (ret != 0) {
        ESP_LOGE(TAG, "Failed to get error statistics");
        return -1;
    }
    
    if (i2c_error_count != 3) {
        ESP_LOGE(TAG, "I2C error count incorrect. Expected: 3, Got: %lu", i2c_error_count);
        return -1;
    }
    
    // 测试清除错误历史
    ret = error_handler_clear_error_history(&handler);
    if (ret != 0) {
        ESP_LOGE(TAG, "Failed to clear error history");
        return -1;
    }
    
    if (handler.error_count != 0) {
        ESP_LOGE(TAG, "Error count not cleared");
        return -1;
    }
    
    ESP_LOGI(TAG, "Error statistics test PASSED");
    return 0;
}

// 测试安全模式功能
static int test_safe_mode(void)
{
    ESP_LOGI(TAG, "Testing safe mode functionality...");
    
    struct error_handler handler;
    error_handler_init(&handler);
    
    // 初始状态不应该在安全模式
    if (error_handler_is_in_safe_mode(&handler)) {
        ESP_LOGE(TAG, "Handler should not be in safe mode initially");
        return -1;
    }
    
    // 触发不可恢复错误
    int ret = error_handler_handle_error(&handler, ERROR_MPU6050_NOT_FOUND);
    if (ret == 0) {
        ESP_LOGE(TAG, "Unrecoverable error should return failure");
        return -1;
    }
    
    // 应该进入安全模式
    if (!error_handler_is_in_safe_mode(&handler)) {
        ESP_LOGE(TAG, "Handler should be in safe mode after unrecoverable error");
        return -1;
    }
    
    ESP_LOGI(TAG, "Safe mode test PASSED");
    return 0;
}

// 测试系统监控功能
static int test_system_monitoring(void)
{
    ESP_LOGI(TAG, "Testing system monitoring...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    debug_service_set_level(&debug, DEBUG_LEVEL_DEBUG);
    
    // 测试内存监控
    int memory_status = debug_service_monitor_memory_usage();
    ESP_LOGI(TAG, "Memory monitoring result: %d", memory_status);
    
    // 测试任务监控
    int task_status = debug_service_monitor_task_status();
    ESP_LOGI(TAG, "Task monitoring result: %d", task_status);
    
    // 测试CPU监控
    int cpu_status = debug_service_monitor_cpu_usage();
    ESP_LOGI(TAG, "CPU monitoring result: %d", cpu_status);
    
    // 测试综合健康检查
    int health_score = debug_service_comprehensive_health_check();
    ESP_LOGI(TAG, "Comprehensive health check score: %d", health_score);
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "System monitoring test PASSED");
    return 0;
}

// 测试错误恢复机制
static int test_error_recovery(void)
{
    ESP_LOGI(TAG, "Testing error recovery mechanism...");
    
    struct error_handler handler;
    error_handler_init(&handler);
    
    // 测试可恢复错误
    enum system_error recoverable_errors[] = {
        ERROR_I2C_INIT_FAILED,
        ERROR_BLE_INIT_FAILED,
        ERROR_INTERRUPT_CONFIG_FAILED
    };
    
    for (int i = 0; i < sizeof(recoverable_errors)/sizeof(recoverable_errors[0]); i++) {
        if (!error_handler_is_recoverable_error(recoverable_errors[i])) {
            ESP_LOGE(TAG, "Error %d should be recoverable", recoverable_errors[i]);
            return -1;
        }
        
        int ret = error_handler_attempt_recovery(&handler, recoverable_errors[i]);
        if (ret != 0) {
            ESP_LOGE(TAG, "Recovery attempt failed for error %d", recoverable_errors[i]);
            return -1;
        }
    }
    
    // 测试不可恢复错误
    enum system_error unrecoverable_errors[] = {
        ERROR_MPU6050_NOT_FOUND,
        ERROR_NVS_INIT_FAILED,
        ERROR_CONFIG_INVALID,
        ERROR_MEMORY_ALLOCATION_FAILED,
        ERROR_POWER_MANAGEMENT_FAILED
    };
    
    for (int i = 0; i < sizeof(unrecoverable_errors)/sizeof(unrecoverable_errors[0]); i++) {
        if (error_handler_is_recoverable_error(unrecoverable_errors[i])) {
            ESP_LOGE(TAG, "Error %d should not be recoverable", unrecoverable_errors[i]);
            return -1;
        }
    }
    
    ESP_LOGI(TAG, "Error recovery test PASSED");
    return 0;
}

// 测试调试宏功能
static int test_debug_macros(void)
{
    ESP_LOGI(TAG, "Testing debug macros...");
    
    struct debug_service debug;
    debug_service_init(&debug);
    debug_service_set_level(&debug, DEBUG_LEVEL_VERBOSE);
    
    // 测试不同级别的调试宏
    DEBUG_LOGE("TEST_MACRO", "This is an ERROR message using macro");
    DEBUG_LOGW("TEST_MACRO", "This is a WARN message using macro");
    DEBUG_LOGI("TEST_MACRO", "This is an INFO message using macro");
    DEBUG_LOGD("TEST_MACRO", "This is a DEBUG message using macro");
    DEBUG_LOGV("TEST_MACRO", "This is a VERBOSE message using macro");
    
    // 测试状态变化宏
    LOG_STATE_CHANGE(STATE_DEEP_SLEEP, STATE_ACTIVE, "macro test");
    
    // 测试错误日志宏
    LOG_ERROR(ERROR_I2C_INIT_FAILED, "macro test context");
    
    debug_service_deinit(&debug);
    ESP_LOGI(TAG, "Debug macros test PASSED");
    return 0;
}

// 运行所有测试
int run_debug_service_tests(void)
{
    ESP_LOGI(TAG, "=== Starting Debug Service Tests ===");
    
    int failed_tests = 0;
    int total_tests = 0;
    
    // 基础功能测试
    total_tests++;
    if (test_debug_service_init() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_debug_level_setting() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_timestamped_logging() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_state_change_logging() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_error_handler() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_system_status_logging() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_watchdog_functionality() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_system_health_check() != 0) {
        failed_tests++;
    }
    
    // 扩展功能测试
    total_tests++;
    if (test_error_statistics() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_safe_mode() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_system_monitoring() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_error_recovery() != 0) {
        failed_tests++;
    }
    
    total_tests++;
    if (test_debug_macros() != 0) {
        failed_tests++;
    }
    
    ESP_LOGI(TAG, "=== Debug Service Tests Complete ===");
    ESP_LOGI(TAG, "Total tests: %d, Passed: %d, Failed: %d", 
             total_tests, total_tests - failed_tests, failed_tests);
    
    if (failed_tests == 0) {
        ESP_LOGI(TAG, "All tests PASSED!");
    } else {
        ESP_LOGE(TAG, "%d tests FAILED!", failed_tests);
    }
    
    return failed_tests;
}
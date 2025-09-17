#include "services/debug_service.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "esp_clk_tree.h"
#include "esp_private/esp_clk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static const char *TAG = "DEBUG_SERVICE";

// 全局调试服务实例
static struct debug_service g_debug_service = {0};
static struct error_handler g_error_handler = {0};

// ================ 状态字符串映射 ================
static const char *state_strings[] = {
    "DEEP_SLEEP",
    "ACTIVE", 
    "CONNECTED",
    "ERROR"
};

// ================ 错误字符串映射 ================
static const char *error_strings[] = {
    "NO_ERROR",
    "I2C_INIT_FAILED",
    "MPU6050_NOT_FOUND", 
    "BLE_INIT_FAILED",
    "NVS_INIT_FAILED",
    "CONFIG_INVALID",
    "MEMORY_ALLOCATION_FAILED",
    "INTERRUPT_CONFIG_FAILED",
    "POWER_MANAGEMENT_FAILED"
};

// ================ 调试服务实现 ================

int debug_service_init(struct debug_service *debug)
{
    if (debug == NULL) {
        return -1;
    }

    // 初始化调试服务结构
    debug->is_initialized = false;
    debug->current_level = DEBUG_LEVEL_INFO;
    debug->log_count = 0;
    debug->timestamp_enabled = true;

    // 设置ESP-IDF日志级别
    esp_log_level_set("*", ESP_LOG_INFO);
    
    debug->is_initialized = true;
    
    ESP_LOGI(TAG, "Debug service initialized successfully");
    return 0;
}

int debug_service_deinit(struct debug_service *debug)
{
    if (debug == NULL || !debug->is_initialized) {
        return -1;
    }

    debug->is_initialized = false;
    ESP_LOGI(TAG, "Debug service deinitialized");
    return 0;
}

int debug_service_set_level(struct debug_service *debug, debug_level_t level)
{
    if (debug == NULL || !debug->is_initialized) {
        return -1;
    }

    debug->current_level = level;
    
    // 映射到ESP-IDF日志级别
    esp_log_level_t esp_level;
    switch (level) {
        case DEBUG_LEVEL_ERROR:
            esp_level = ESP_LOG_ERROR;
            break;
        case DEBUG_LEVEL_WARN:
            esp_level = ESP_LOG_WARN;
            break;
        case DEBUG_LEVEL_INFO:
            esp_level = ESP_LOG_INFO;
            break;
        case DEBUG_LEVEL_DEBUG:
            esp_level = ESP_LOG_DEBUG;
            break;
        case DEBUG_LEVEL_VERBOSE:
            esp_level = ESP_LOG_VERBOSE;
            break;
        default:
            esp_level = ESP_LOG_INFO;
            break;
    }
    
    esp_log_level_set("*", esp_level);
    ESP_LOGI(TAG, "Debug level set to %d", level);
    return 0;
}

debug_level_t debug_service_get_level(const struct debug_service *debug)
{
    if (debug == NULL || !debug->is_initialized) {
        return DEBUG_LEVEL_INFO;
    }
    
    return debug->current_level;
}

// ================ 带时间戳的调试输出 ================

void debug_log_with_timestamp(debug_level_t level, const char *tag, const char *format, ...)
{
    if (!g_debug_service.is_initialized) {
        return;
    }

    // 检查日志级别
    if (level > g_debug_service.current_level) {
        return;
    }

    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    // 获取时间戳
    uint64_t timestamp_us = esp_timer_get_time();
    uint32_t timestamp_ms = timestamp_us / 1000;
    uint32_t seconds = timestamp_ms / 1000;
    uint32_t milliseconds = timestamp_ms % 1000;

    // 根据级别选择ESP-IDF日志函数
    if (g_debug_service.timestamp_enabled) {
        switch (level) {
            case DEBUG_LEVEL_ERROR:
                ESP_LOGE(tag, "[%lu.%03lu] %s", seconds, milliseconds, buffer);
                break;
            case DEBUG_LEVEL_WARN:
                ESP_LOGW(tag, "[%lu.%03lu] %s", seconds, milliseconds, buffer);
                break;
            case DEBUG_LEVEL_INFO:
                ESP_LOGI(tag, "[%lu.%03lu] %s", seconds, milliseconds, buffer);
                break;
            case DEBUG_LEVEL_DEBUG:
                ESP_LOGD(tag, "[%lu.%03lu] %s", seconds, milliseconds, buffer);
                break;
            case DEBUG_LEVEL_VERBOSE:
                ESP_LOGV(tag, "[%lu.%03lu] %s", seconds, milliseconds, buffer);
                break;
        }
    } else {
        switch (level) {
            case DEBUG_LEVEL_ERROR:
                ESP_LOGE(tag, "%s", buffer);
                break;
            case DEBUG_LEVEL_WARN:
                ESP_LOGW(tag, "%s", buffer);
                break;
            case DEBUG_LEVEL_INFO:
                ESP_LOGI(tag, "%s", buffer);
                break;
            case DEBUG_LEVEL_DEBUG:
                ESP_LOGD(tag, "%s", buffer);
                break;
            case DEBUG_LEVEL_VERBOSE:
                ESP_LOGV(tag, "%s", buffer);
                break;
        }
    }

    g_debug_service.log_count++;
}

void debug_log_state_change(enum system_state from_state, enum system_state to_state, const char *reason)
{
    const char *from_str = (from_state < sizeof(state_strings)/sizeof(state_strings[0])) ? 
                          state_strings[from_state] : "UNKNOWN";
    const char *to_str = (to_state < sizeof(state_strings)/sizeof(state_strings[0])) ? 
                        state_strings[to_state] : "UNKNOWN";
    
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "STATE_MACHINE", 
                           "State change: %s -> %s (reason: %s)", 
                           from_str, to_str, reason ? reason : "unknown");
}

void debug_log_error_code(enum system_error error, const char *context)
{
    const char *error_str = error_handler_get_error_string(error);
    
    debug_log_with_timestamp(DEBUG_LEVEL_ERROR, "ERROR", 
                           "Error occurred: %s (0x%02X) - Context: %s", 
                           error_str, error, context ? context : "none");
}

void debug_log_system_status(const struct system_status *status)
{
    if (status == NULL) {
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "SYSTEM", "System status is NULL");
        return;
    }

    const char *state_str = (status->current_state < sizeof(state_strings)/sizeof(state_strings[0])) ? 
                           state_strings[status->current_state] : "UNKNOWN";

    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "SYSTEM", 
                           "Status - State: %s, Uptime: %lus, Sleep count: %lu, Motion count: %lu, BLE count: %lu, Battery: %d%% (%dmV)", 
                           state_str, status->uptime_seconds, status->deep_sleep_count, 
                           status->motion_detect_count, status->ble_connect_count,
                           status->battery_percentage, status->battery_voltage_mv);
}

// ================ 错误处理器实现 ================

int error_handler_init(struct error_handler *handler)
{
    if (handler == NULL) {
        return -1;
    }

    handler->last_error = ERROR_NO_ERROR;
    handler->error_count = 0;
    handler->error_history_index = 0;
    handler->is_in_safe_mode = false;
    
    // 清空错误历史
    memset(handler->error_history, 0, sizeof(handler->error_history));

    ESP_LOGI(TAG, "Error handler initialized");
    return 0;
}

int error_handler_handle_error(struct error_handler *handler, enum system_error error)
{
    if (handler == NULL) {
        return -1;
    }

    // 记录错误
    handler->last_error = error;
    handler->error_count++;
    
    // 添加到错误历史
    handler->error_history[handler->error_history_index] = error;
    handler->error_history_index = (handler->error_history_index + 1) % 10;

    // 记录错误日志
    debug_log_error_code(error, "Error handler processing");

    // 尝试错误恢复
    if (error_handler_is_recoverable_error(error)) {
        return error_handler_attempt_recovery(handler, error);
    } else {
        // 不可恢复错误，进入安全模式
        handler->is_in_safe_mode = true;
        debug_log_with_timestamp(DEBUG_LEVEL_ERROR, "ERROR_HANDLER", 
                               "Unrecoverable error, entering safe mode");
        return -1;
    }
}

int error_handler_log_error(struct error_handler *handler, enum system_error error, const char *context)
{
    if (handler == NULL) {
        return -1;
    }

    debug_log_error_code(error, context);
    return error_handler_handle_error(handler, error);
}

bool error_handler_is_recoverable_error(enum system_error error)
{
    switch (error) {
        case ERROR_NO_ERROR:
            return true;
        case ERROR_I2C_INIT_FAILED:
        case ERROR_BLE_INIT_FAILED:
        case ERROR_INTERRUPT_CONFIG_FAILED:
            return true;  // 可以重试初始化
        case ERROR_MPU6050_NOT_FOUND:
        case ERROR_NVS_INIT_FAILED:
        case ERROR_CONFIG_INVALID:
        case ERROR_MEMORY_ALLOCATION_FAILED:
        case ERROR_POWER_MANAGEMENT_FAILED:
            return false; // 硬件或系统级错误，不可恢复
        default:
            return false;
    }
}

int error_handler_attempt_recovery(struct error_handler *handler, enum system_error error)
{
    if (handler == NULL) {
        return -1;
    }

    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_HANDLER", 
                           "Attempting recovery for error: %s", 
                           error_handler_get_error_string(error));

    switch (error) {
        case ERROR_I2C_INIT_FAILED:
            // 重试I2C初始化
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_HANDLER", "Retrying I2C initialization");
            // 这里应该调用I2C重新初始化函数
            break;
            
        case ERROR_BLE_INIT_FAILED:
            // 重试BLE初始化
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_HANDLER", "Retrying BLE initialization");
            // 这里应该调用BLE重新初始化函数
            break;
            
        case ERROR_INTERRUPT_CONFIG_FAILED:
            // 重试中断配置
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_HANDLER", "Retrying interrupt configuration");
            // 这里应该调用中断重新配置函数
            break;
            
        default:
            debug_log_with_timestamp(DEBUG_LEVEL_WARN, "ERROR_HANDLER", 
                                   "No recovery strategy for error: %s", 
                                   error_handler_get_error_string(error));
            return -1;
    }

    return 0;
}

const char *error_handler_get_error_string(enum system_error error)
{
    if (error < sizeof(error_strings)/sizeof(error_strings[0])) {
        return error_strings[error];
    }
    return "UNKNOWN_ERROR";
}

// ================ 系统监控和看门狗 ================

int debug_service_init_watchdog(uint32_t timeout_ms)
{
    esp_err_t ret;
    
    // 检查看门狗是否已经初始化
    ret = esp_task_wdt_status(NULL);
    if (ret == ESP_OK) {
        // 看门狗已经初始化且当前任务已添加
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                               "Watchdog already initialized and task added");
        return 0;
    } else if (ret == ESP_ERR_NOT_FOUND) {
        // 看门狗已初始化但当前任务未添加，尝试添加
        ret = esp_task_wdt_add(NULL);
        if (ret == ESP_OK) {
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                                   "Task added to existing watchdog");
            return 0;
        } else if (ret == ESP_ERR_INVALID_ARG) {
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                                   "Task already in watchdog");
            return 0;
        } else {
            debug_log_with_timestamp(DEBUG_LEVEL_WARN, "WATCHDOG", 
                                   "Failed to add task to watchdog: %s", esp_err_to_name(ret));
            // 不返回错误，继续运行
            return 0;
        }
    }
    
    // 如果看门狗未初始化，尝试初始化
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = timeout_ms,
        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,  // 监控所有核心
        .trigger_panic = true
    };
    
    ret = esp_task_wdt_init(&wdt_config);
    if (ret == ESP_ERR_INVALID_STATE) {
        // 看门狗已经初始化，这是正常情况
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                               "Watchdog already initialized by system, adding task");
        
        // 尝试添加当前任务
        ret = esp_task_wdt_add(NULL);
        if (ret == ESP_OK) {
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                                   "Task successfully added to existing watchdog");
        } else if (ret == ESP_ERR_INVALID_ARG) {
            debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                                   "Task already in watchdog");
        } else {
            debug_log_with_timestamp(DEBUG_LEVEL_WARN, "WATCHDOG", 
                                   "Failed to add task to watchdog: %s", esp_err_to_name(ret));
        }
        return 0;  // 不返回错误，继续运行
    } else if (ret != ESP_OK) {
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "WATCHDOG", 
                               "Failed to initialize watchdog: %s", esp_err_to_name(ret));
        return 0;  // 不返回错误，继续运行
    } else {
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                               "Watchdog initialized with timeout: %lums", timeout_ms);
        
        // 添加当前任务到看门狗
        ret = esp_task_wdt_add(NULL);
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_ARG) {
            debug_log_with_timestamp(DEBUG_LEVEL_WARN, "WATCHDOG", 
                                   "Failed to add task to watchdog: %s", esp_err_to_name(ret));
        }
    }

    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "WATCHDOG", 
                           "Watchdog setup completed");
    return 0;
}

int debug_service_feed_watchdog(void)
{
    esp_err_t ret = esp_task_wdt_reset();
    if (ret != ESP_OK) {
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "WATCHDOG", 
                               "Failed to feed watchdog: %s", esp_err_to_name(ret));
        return -1;
    }
    return 0;
}

int debug_service_check_system_health(void)
{
    // 检查系统健康状态
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "HEALTH_CHECK", "Performing system health check");

    // 检查堆内存
    size_t free_heap = esp_get_free_heap_size();
    size_t min_free_heap = esp_get_minimum_free_heap_size();
    
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "HEALTH_CHECK", 
                           "Heap - Free: %d bytes, Min free: %d bytes", 
                           free_heap, min_free_heap);

    // 检查任务栈
    UBaseType_t stack_high_water_mark = uxTaskGetStackHighWaterMark(NULL);
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "HEALTH_CHECK", 
                           "Stack high water mark: %d bytes", stack_high_water_mark * sizeof(StackType_t));

    // 检查是否有足够的内存
    if (free_heap < 1024) {  // 少于1KB空闲内存
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "Low memory warning: %d bytes free", free_heap);
        return -1;
    }

    // 检查栈是否足够
    if (stack_high_water_mark < 128) {  // 少于128字节栈空间
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "Low stack warning: %d bytes remaining", 
                               stack_high_water_mark * sizeof(StackType_t));
        return -1;
    }

    return 0;
}

void debug_service_handle_watchdog_timeout(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_ERROR, "WATCHDOG", 
                           "Watchdog timeout detected! System will restart.");
    
    // 记录系统状态
    debug_service_check_system_health();
    
    // 记录重启原因到RTC内存
    // 这里应该将重启原因写入RTC_DATA_ATTR变量
    
    // 强制重启
    esp_restart();
}

// ================ 系统监控扩展功能 ================

int debug_service_monitor_task_status(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "TASK_MONITOR", "Checking task status");
    
    // 获取任务列表
    UBaseType_t task_count = uxTaskGetNumberOfTasks();
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "TASK_MONITOR", 
                           "Total tasks: %d", task_count);
    
    // 检查当前任务的栈使用情况
    UBaseType_t stack_high_water_mark = uxTaskGetStackHighWaterMark(NULL);
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "TASK_MONITOR", 
                           "Current task stack remaining: %d bytes", 
                           stack_high_water_mark * sizeof(StackType_t));
    
    // 如果栈空间不足，发出警告
    if (stack_high_water_mark < 128) {
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "TASK_MONITOR", 
                               "Low stack space warning!");
        return -1;
    }
    
    return 0;
}

int debug_service_monitor_memory_usage(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "MEMORY_MONITOR", "Checking memory usage");
    
    // 检查堆内存
    size_t free_heap = esp_get_free_heap_size();
    size_t min_free_heap = esp_get_minimum_free_heap_size();
    size_t largest_free_block = heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT);
    
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "MEMORY_MONITOR", 
                           "Heap - Free: %d bytes, Min free: %d bytes, Largest block: %d bytes", 
                           free_heap, min_free_heap, largest_free_block);
    
    // 检查内存碎片化程度
    float fragmentation = 1.0f - ((float)largest_free_block / (float)free_heap);
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "MEMORY_MONITOR", 
                           "Memory fragmentation: %.2f%%", fragmentation * 100.0f);
    
    // 内存不足警告
    if (free_heap < 2048) {  // 少于2KB空闲内存
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "MEMORY_MONITOR", 
                               "Critical memory warning: %d bytes free", free_heap);
        return -1;
    } else if (free_heap < 4096) {  // 少于4KB空闲内存
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "MEMORY_MONITOR", 
                               "Low memory warning: %d bytes free", free_heap);
        return 1;
    }
    
    return 0;
}

int debug_service_monitor_cpu_usage(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "CPU_MONITOR", "Checking CPU usage");
    
    // 获取CPU频率 (ESP32-S3使用不同的API)
    uint32_t cpu_freq_mhz = esp_clk_cpu_freq() / 1000000;
    
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "CPU_MONITOR", 
                           "CPU frequency: %lu MHz", cpu_freq_mhz);
    
    // 检查系统运行时间
    uint64_t uptime_us = esp_timer_get_time();
    uint32_t uptime_seconds = uptime_us / 1000000;
    
    debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, "CPU_MONITOR", 
                           "System uptime: %lu seconds", uptime_seconds);
    
    return 0;
}

int debug_service_comprehensive_health_check(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                           "Starting comprehensive system health check");
    
    int health_score = 0;
    int issues = 0;
    
    // 检查内存状态
    int memory_status = debug_service_monitor_memory_usage();
    if (memory_status < 0) {
        issues++;
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "Memory status: CRITICAL");
    } else if (memory_status > 0) {
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "Memory status: WARNING");
    } else {
        health_score += 25;
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                               "Memory status: OK");
    }
    
    // 检查任务状态
    int task_status = debug_service_monitor_task_status();
    if (task_status < 0) {
        issues++;
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "Task status: WARNING");
    } else {
        health_score += 25;
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                               "Task status: OK");
    }
    
    // 检查CPU状态
    int cpu_status = debug_service_monitor_cpu_usage();
    if (cpu_status < 0) {
        issues++;
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "CPU status: WARNING");
    } else {
        health_score += 25;
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                               "CPU status: OK");
    }
    
    // 检查错误处理器状态
    struct error_handler *handler = error_handler_get_instance();
    if (handler && handler->is_in_safe_mode) {
        issues++;
        debug_log_with_timestamp(DEBUG_LEVEL_WARN, "HEALTH_CHECK", 
                               "System in safe mode");
    } else {
        health_score += 25;
        debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                               "Error handler status: OK");
    }
    
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "HEALTH_CHECK", 
                           "Health check complete - Score: %d/100, Issues: %d", 
                           health_score, issues);
    
    return (issues > 0) ? -issues : health_score;
}

// ================ 错误恢复策略实现 ================

static int recover_i2c_error(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_RECOVERY", "Attempting I2C recovery");
    // 这里应该调用I2C重新初始化函数
    // 例如: return i2c_driver_reinit();
    return 0;  // 暂时返回成功
}

static int recover_ble_error(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_RECOVERY", "Attempting BLE recovery");
    // 这里应该调用BLE重新初始化函数
    // 例如: return ble_manager_reinit();
    return 0;  // 暂时返回成功
}

static int recover_interrupt_error(void)
{
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_RECOVERY", "Attempting interrupt recovery");
    // 这里应该调用中断重新配置函数
    // 例如: return gpio_driver_reinit_interrupts();
    return 0;  // 暂时返回成功
}

// ================ 系统安全模式 ================

static int enter_safe_mode(struct error_handler *handler)
{
    if (handler == NULL) {
        return -1;
    }

    handler->is_in_safe_mode = true;
    
    debug_log_with_timestamp(DEBUG_LEVEL_ERROR, "SAFE_MODE", 
                           "Entering safe mode due to unrecoverable error");
    
    // 在安全模式下，只保持基本功能
    // 1. 停止所有非关键服务
    // 2. 保持串口调试输出
    // 3. 保持LED错误指示
    // 4. 定期检查系统状态
    
    return 0;
}

static int exit_safe_mode(struct error_handler *handler)
{
    if (handler == NULL) {
        return -1;
    }

    handler->is_in_safe_mode = false;
    
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "SAFE_MODE", 
                           "Exiting safe mode, resuming normal operation");
    
    return 0;
}

// ================ 错误统计和分析 ================

int error_handler_get_error_statistics(struct error_handler *handler, 
                                      enum system_error error, 
                                      uint32_t *count)
{
    if (handler == NULL || count == NULL) {
        return -1;
    }

    *count = 0;
    
    // 统计错误历史中特定错误的出现次数
    for (int i = 0; i < 10; i++) {
        if (handler->error_history[i] == error) {
            (*count)++;
        }
    }
    
    return 0;
}

int error_handler_clear_error_history(struct error_handler *handler)
{
    if (handler == NULL) {
        return -1;
    }

    memset(handler->error_history, 0, sizeof(handler->error_history));
    handler->error_history_index = 0;
    handler->error_count = 0;
    
    debug_log_with_timestamp(DEBUG_LEVEL_INFO, "ERROR_HANDLER", 
                           "Error history cleared");
    
    return 0;
}

bool error_handler_is_in_safe_mode(const struct error_handler *handler)
{
    if (handler == NULL) {
        return false;
    }
    
    return handler->is_in_safe_mode;
}

// ================ 全局访问函数 ================

struct debug_service *debug_service_get_instance(void)
{
    return &g_debug_service;
}

struct error_handler *error_handler_get_instance(void)
{
    return &g_error_handler;
}
#ifndef DEBUG_SERVICE_H
#define DEBUG_SERVICE_H

#include <stdint.h>
#include <stdbool.h>
#include "system_types.h"
#include "esp_log.h"

// ================ 调试级别定义 ================
typedef enum {
    DEBUG_LEVEL_ERROR = 0,
    DEBUG_LEVEL_WARN = 1,
    DEBUG_LEVEL_INFO = 2,
    DEBUG_LEVEL_DEBUG = 3,
    DEBUG_LEVEL_VERBOSE = 4
} debug_level_t;

// ================ 调试服务结构 ================
struct debug_service {
    bool is_initialized;
    debug_level_t current_level;
    uint32_t log_count;
    bool timestamp_enabled;
};

// ================ 错误处理结构 ================
struct error_handler {
    enum system_error last_error;
    uint32_t error_count;
    uint32_t error_history[10];  // 保存最近10个错误
    uint8_t error_history_index;
    bool is_in_safe_mode;
};

// ================ 函数声明 ================

// 调试服务初始化和管理
int debug_service_init(struct debug_service *debug);
int debug_service_deinit(struct debug_service *debug);
int debug_service_set_level(struct debug_service *debug, debug_level_t level);
debug_level_t debug_service_get_level(const struct debug_service *debug);

// 带时间戳的调试输出
void debug_log_with_timestamp(debug_level_t level, const char *tag, const char *format, ...);
void debug_log_state_change(enum system_state from_state, enum system_state to_state, const char *reason);
void debug_log_error_code(enum system_error error, const char *context);
void debug_log_system_status(const struct system_status *status);

// 错误处理器初始化和管理
int error_handler_init(struct error_handler *handler);
int error_handler_handle_error(struct error_handler *handler, enum system_error error);
int error_handler_log_error(struct error_handler *handler, enum system_error error, const char *context);
bool error_handler_is_recoverable_error(enum system_error error);
int error_handler_attempt_recovery(struct error_handler *handler, enum system_error error);
const char *error_handler_get_error_string(enum system_error error);

// 错误统计和分析
int error_handler_get_error_statistics(struct error_handler *handler, enum system_error error, uint32_t *count);
int error_handler_clear_error_history(struct error_handler *handler);
bool error_handler_is_in_safe_mode(const struct error_handler *handler);

// 全局访问函数
struct debug_service *debug_service_get_instance(void);
struct error_handler *error_handler_get_instance(void);

// 系统监控和看门狗
int debug_service_init_watchdog(uint32_t timeout_ms);
int debug_service_feed_watchdog(void);
int debug_service_check_system_health(void);
void debug_service_handle_watchdog_timeout(void);

// 系统监控扩展功能
int debug_service_monitor_task_status(void);
int debug_service_monitor_memory_usage(void);
int debug_service_monitor_cpu_usage(void);
int debug_service_comprehensive_health_check(void);

// 便利宏定义
#define DEBUG_LOGE(tag, format, ...) debug_log_with_timestamp(DEBUG_LEVEL_ERROR, tag, format, ##__VA_ARGS__)
#define DEBUG_LOGW(tag, format, ...) debug_log_with_timestamp(DEBUG_LEVEL_WARN, tag, format, ##__VA_ARGS__)
#define DEBUG_LOGI(tag, format, ...) debug_log_with_timestamp(DEBUG_LEVEL_INFO, tag, format, ##__VA_ARGS__)
#define DEBUG_LOGD(tag, format, ...) debug_log_with_timestamp(DEBUG_LEVEL_DEBUG, tag, format, ##__VA_ARGS__)
#define DEBUG_LOGV(tag, format, ...) debug_log_with_timestamp(DEBUG_LEVEL_VERBOSE, tag, format, ##__VA_ARGS__)

// 状态变化日志宏
#define LOG_STATE_CHANGE(from, to, reason) debug_log_state_change(from, to, reason)

// 错误日志宏
#define LOG_ERROR(error, context) debug_log_error_code(error, context)

#endif // DEBUG_SERVICE_H
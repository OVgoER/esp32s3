#ifndef POWER_MANAGER_H
#define POWER_MANAGER_H

#include "system_types.h"
#include "esp_sleep.h"
#include "esp_pm.h"

// ================ 睡眠配置结构 ================
struct sleep_config {
    esp_sleep_pd_option_t rtc_periph;     // RTC外设电源域
    esp_sleep_pd_option_t rtc_slow_mem;   // RTC慢速内存
    esp_sleep_pd_option_t rtc_fast_mem;   // RTC快速内存
    esp_sleep_pd_option_t xtal;           // 晶振电源域
};

struct power_manager {
    struct sleep_config deep_sleep_config;
    bool is_initialized;
};

// ================ 电源管理函数声明 ================
/**
 * @brief 初始化电源管理器
 * @param pm 电源管理器结构指针
 * @return 0成功，负数为错误代码
 */
int power_manager_init(struct power_manager *pm);

/**
 * @brief 进入深度睡眠
 * @param pm 电源管理器结构指针
 * @return 0成功，负数为错误代码
 */
int power_manager_enter_deep_sleep(struct power_manager *pm);

/**
 * @brief 配置唤醒源
 * @param pm 电源管理器结构指针
 * @return 0成功，负数为错误代码
 */
int power_manager_configure_wakeup_source(struct power_manager *pm);

/**
 * @brief 优化电源域配置
 * @param pm 电源管理器结构指针
 * @return 0成功，负数为错误代码
 */
int power_manager_optimize_power_domains(struct power_manager *pm);

/**
 * @brief 获取唤醒原因
 * @return 唤醒原因
 */
esp_sleep_wakeup_cause_t power_manager_get_wakeup_cause(void);

/**
 * @brief 配置超低功耗模式
 * @param pm 电源管理器结构指针
 * @return 0成功，负数为错误代码
 */
int power_manager_configure_ultra_low_power(struct power_manager *pm);

/**
 * @brief 隔离未使用的GPIO
 * @return 0成功，负数为错误代码
 */
int power_manager_isolate_unused_gpios(void);

/**
 * @brief 禁用未使用的外设
 * @return 0成功，负数为错误代码
 */
int power_manager_disable_unused_peripherals(void);

#endif // POWER_MANAGER_H
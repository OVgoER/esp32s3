#ifndef LED_INDICATOR_H
#define LED_INDICATOR_H

#include "system_types.h"
#include "drivers/gpio_driver.h"
#include "esp_timer.h"

// ================ LED指示模式定义 ================
enum led_pattern {
    LED_PATTERN_OFF,              // 关闭
    LED_PATTERN_ON,               // 常亮
    LED_PATTERN_BLINK_SLOW,       // 慢闪烁 (1秒周期)
    LED_PATTERN_BLINK_FAST,       // 快闪烁 (0.5秒周期)
    LED_PATTERN_PULSE,            // 脉冲 (单次闪烁)
    LED_PATTERN_TRIPLE_BLINK      // 三次闪烁
};

// ================ LED指示器结构 ================
struct led_indicator {
    struct gpio_driver *gpio_drv;
    esp_timer_handle_t blink_timer;
    gpio_num_t current_led;
    enum led_pattern current_pattern;
    uint32_t blink_count;
    uint32_t max_blinks;
    bool is_initialized;
};

// ================ LED指示器函数声明 ================
/**
 * @brief 初始化LED指示器
 * @param indicator LED指示器结构指针
 * @param gpio_drv GPIO驱动结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_init(struct led_indicator *indicator, struct gpio_driver *gpio_drv);

/**
 * @brief 显示初始化成功指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_init_success(struct led_indicator *indicator);

/**
 * @brief 显示运动检测指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_motion_detected(struct led_indicator *indicator);

/**
 * @brief 显示活跃状态指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_active_state(struct led_indicator *indicator);

/**
 * @brief 显示连接状态指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_connected_state(struct led_indicator *indicator);

/**
 * @brief 显示错误状态指示
 * @param indicator LED指示器结构指针
 * @param error_code 错误代码
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_error(struct led_indicator *indicator, enum system_error error_code);

/**
 * @brief 显示深度睡眠状态指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_show_deep_sleep_state(struct led_indicator *indicator);

/**
 * @brief 停止所有LED指示
 * @param indicator LED指示器结构指针
 * @return 0成功，负数为错误代码
 */
int led_indicator_stop_all(struct led_indicator *indicator);

/**
 * @brief 设置LED模式
 * @param indicator LED指示器结构指针
 * @param led_pin LED引脚
 * @param pattern LED模式
 * @param duration_ms 持续时间（毫秒），0表示持续
 * @return 0成功，负数为错误代码
 */
int led_indicator_set_pattern(struct led_indicator *indicator, gpio_num_t led_pin, 
                              enum led_pattern pattern, uint32_t duration_ms);

/**
 * @brief 同步闪烁所有LED
 * @param indicator LED指示器结构指针
 * @param duration_ms 持续时间（毫秒）
 * @return 0成功，负数为错误代码
 */
int led_indicator_sync_blink_all(struct led_indicator *indicator, uint32_t duration_ms);

#endif // LED_INDICATOR_H
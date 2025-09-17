#ifndef GPIO_DRIVER_H
#define GPIO_DRIVER_H

#include "system_types.h"
#include "driver/gpio.h"

// ================ GPIO配置结构 ================
struct gpio_config_custom {
    gpio_num_t pin;
    gpio_mode_t mode;
    gpio_pullup_t pullup;
    gpio_pulldown_t pulldown;
    gpio_int_type_t interrupt_type;
};

struct gpio_driver {
    bool is_initialized;
};

// ================ GPIO驱动函数声明 ================
/**
 * @brief 初始化GPIO驱动
 * @param driver GPIO驱动结构指针
 * @return 0成功，负数为错误代码
 */
int gpio_driver_init(struct gpio_driver *driver);

/**
 * @brief 配置GPIO引脚
 * @param driver GPIO驱动结构指针
 * @param config GPIO配置结构指针
 * @return 0成功，负数为错误代码
 */
int gpio_driver_configure_pin(struct gpio_driver *driver, const struct gpio_config_custom *config);

/**
 * @brief 设置GPIO电平
 * @param driver GPIO驱动结构指针
 * @param pin GPIO引脚号
 * @param level 电平值（0或1）
 * @return 0成功，负数为错误代码
 */
int gpio_driver_set_level(struct gpio_driver *driver, gpio_num_t pin, uint32_t level);

/**
 * @brief 获取GPIO电平
 * @param driver GPIO驱动结构指针
 * @param pin GPIO引脚号
 * @return GPIO电平值
 */
uint32_t gpio_driver_get_level(struct gpio_driver *driver, gpio_num_t pin);

/**
 * @brief 启用GPIO中断
 * @param driver GPIO驱动结构指针
 * @param pin GPIO引脚号
 * @param isr_handler 中断处理函数
 * @return 0成功，负数为错误代码
 */
int gpio_driver_enable_interrupt(struct gpio_driver *driver, gpio_num_t pin, gpio_isr_t isr_handler);

/**
 * @brief 禁用GPIO中断
 * @param driver GPIO驱动结构指针
 * @param pin GPIO引脚号
 * @return 0成功，负数为错误代码
 */
int gpio_driver_disable_interrupt(struct gpio_driver *driver, gpio_num_t pin);

/**
 * @brief 控制LED状态
 * @param driver GPIO驱动结构指针
 * @param led_pin LED引脚号
 * @param on LED开关状态
 * @return 0成功，负数为错误代码
 */
int gpio_driver_control_led(struct gpio_driver *driver, gpio_num_t led_pin, bool on);

/**
 * @brief LED闪烁控制
 * @param driver GPIO驱动结构指针
 * @param led_pin LED引脚号
 * @param duration_ms 闪烁持续时间（毫秒）
 * @return 0成功，负数为错误代码
 */
int gpio_driver_blink_led(struct gpio_driver *driver, gpio_num_t led_pin, uint32_t duration_ms);

#endif // GPIO_DRIVER_H
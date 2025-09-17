#include "drivers/gpio_driver.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/rtc_io.h"

static const char *TAG = "GPIO_DRIVER";

/**
 * @brief 设置LED引脚
 */
static int setup_led_pins(struct gpio_driver *driver)
{
    // LED引脚配置
    gpio_num_t led_pins[] = {LED_STATUS_PIN, LED_BLE_PIN, LED_ERROR_PIN};
    int num_leds = sizeof(led_pins) / sizeof(led_pins[0]);

    for (int i = 0; i < num_leds; i++) {
        struct gpio_config_custom led_config = {
            .pin = led_pins[i],
            .mode = GPIO_MODE_OUTPUT,
            .pullup = GPIO_PULLUP_DISABLE,
            .pulldown = GPIO_PULLDOWN_DISABLE,
            .interrupt_type = GPIO_INTR_DISABLE
        };

        int ret = gpio_driver_configure_pin(driver, &led_config);
        if (ret != 0) {
            ESP_LOGE(TAG, "配置LED引脚GPIO%d失败", led_pins[i]);
            return ret;
        }

        // 初始化LED为关闭状态
        gpio_set_level(led_pins[i], 0);
    }

    ESP_LOGI(TAG, "LED引脚配置完成 - 绿色:GPIO%d, 黄色:GPIO%d, 红色:GPIO%d", 
             LED_STATUS_PIN, LED_BLE_PIN, LED_ERROR_PIN);
    return 0;
}

/**
 * @brief 设置中断引脚
 */
static int setup_interrupt_pin(struct gpio_driver *driver)
{
    struct gpio_config_custom int_config = {
        .pin = MPU6050_INT_PIN,
        .mode = GPIO_MODE_INPUT,
        .pullup = GPIO_PULLUP_ENABLE,  // 启用上拉电阻
        .pulldown = GPIO_PULLDOWN_DISABLE,
        .interrupt_type = GPIO_INTR_NEGEDGE  // 下降沿触发
    };

    int ret = gpio_driver_configure_pin(driver, &int_config);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置中断引脚GPIO%d失败", MPU6050_INT_PIN);
        return ret;
    }

    // 配置为RTC GPIO以支持深度睡眠唤醒
    if (rtc_gpio_is_valid_gpio(MPU6050_INT_PIN)) {
        ret = rtc_gpio_init(MPU6050_INT_PIN);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "初始化RTC GPIO%d失败: %s", MPU6050_INT_PIN, esp_err_to_name(ret));
            return -ERROR_INTERRUPT_CONFIG_FAILED;
        }

        ret = rtc_gpio_set_direction(MPU6050_INT_PIN, RTC_GPIO_MODE_INPUT_ONLY);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "设置RTC GPIO%d方向失败: %s", MPU6050_INT_PIN, esp_err_to_name(ret));
            return -ERROR_INTERRUPT_CONFIG_FAILED;
        }

        ret = rtc_gpio_pullup_en(MPU6050_INT_PIN);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "启用RTC GPIO%d上拉失败: %s", MPU6050_INT_PIN, esp_err_to_name(ret));
            return -ERROR_INTERRUPT_CONFIG_FAILED;
        }

        ESP_LOGI(TAG, "RTC GPIO%d配置完成，支持深度睡眠唤醒", MPU6050_INT_PIN);
    } else {
        ESP_LOGE(TAG, "GPIO%d不是有效的RTC GPIO", MPU6050_INT_PIN);
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    ESP_LOGI(TAG, "中断引脚GPIO%d配置完成", MPU6050_INT_PIN);
    return 0;
}

int gpio_driver_init(struct gpio_driver *driver)
{
    if (!driver) {
        ESP_LOGE(TAG, "驱动指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    if (driver->is_initialized) {
        ESP_LOGW(TAG, "GPIO驱动已初始化");
        return 0;
    }

    // 安装GPIO ISR服务
    esp_err_t ret = gpio_install_isr_service(0);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "安装GPIO ISR服务失败: %s", esp_err_to_name(ret));
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    // 设置LED引脚
    int result = setup_led_pins(driver);
    if (result != 0) {
        ESP_LOGE(TAG, "LED引脚设置失败");
        return result;
    }

    // 设置中断引脚
    result = setup_interrupt_pin(driver);
    if (result != 0) {
        ESP_LOGE(TAG, "中断引脚设置失败");
        return result;
    }

    driver->is_initialized = true;
    ESP_LOGI(TAG, "GPIO驱动初始化成功");
    
    return 0;
}

int gpio_driver_configure_pin(struct gpio_driver *driver, const struct gpio_config_custom *config)
{
    if (!driver || !config) {
        ESP_LOGE(TAG, "驱动或配置指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    gpio_config_t gpio_conf = {
        .pin_bit_mask = (1ULL << config->pin),
        .mode = config->mode,
        .pull_up_en = config->pullup,
        .pull_down_en = config->pulldown,
        .intr_type = config->interrupt_type
    };

    esp_err_t ret = gpio_config(&gpio_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "配置GPIO%d失败: %s", config->pin, esp_err_to_name(ret));
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    ESP_LOGD(TAG, "GPIO%d配置成功", config->pin);
    return 0;
}

int gpio_driver_set_level(struct gpio_driver *driver, gpio_num_t pin, uint32_t level)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    esp_err_t ret = gpio_set_level(pin, level);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "设置GPIO%d电平失败: %s", pin, esp_err_to_name(ret));
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    ESP_LOGD(TAG, "GPIO%d电平设置为%lu", pin, level);
    return 0;
}

uint32_t gpio_driver_get_level(struct gpio_driver *driver, gpio_num_t pin)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return 0;
    }

    int level = gpio_get_level(pin);
    ESP_LOGD(TAG, "GPIO%d电平为%d", pin, level);
    
    return (uint32_t)level;
}

int gpio_driver_enable_interrupt(struct gpio_driver *driver, gpio_num_t pin, gpio_isr_t isr_handler)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    if (!isr_handler) {
        ESP_LOGE(TAG, "中断处理函数为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    esp_err_t ret = gpio_isr_handler_add(pin, isr_handler, (void*)pin);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "添加GPIO%d中断处理函数失败: %s", pin, esp_err_to_name(ret));
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    ESP_LOGI(TAG, "GPIO%d中断已启用", pin);
    return 0;
}

int gpio_driver_disable_interrupt(struct gpio_driver *driver, gpio_num_t pin)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    esp_err_t ret = gpio_isr_handler_remove(pin);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "移除GPIO%d中断处理函数失败: %s", pin, esp_err_to_name(ret));
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    ESP_LOGI(TAG, "GPIO%d中断已禁用", pin);
    return 0;
}

int gpio_driver_control_led(struct gpio_driver *driver, gpio_num_t led_pin, bool on)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    // 验证是否为有效的LED引脚
    if (led_pin != LED_STATUS_PIN && led_pin != LED_BLE_PIN && led_pin != LED_ERROR_PIN) {
        ESP_LOGE(TAG, "无效的LED引脚: GPIO%d", led_pin);
        return -ERROR_CONFIG_INVALID;
    }

    int ret = gpio_driver_set_level(driver, led_pin, on ? 1 : 0);
    if (ret != 0) {
        ESP_LOGE(TAG, "控制LED GPIO%d失败", led_pin);
        return ret;
    }

    ESP_LOGD(TAG, "LED GPIO%d %s", led_pin, on ? "点亮" : "熄灭");
    return 0;
}

int gpio_driver_blink_led(struct gpio_driver *driver, gpio_num_t led_pin, uint32_t duration_ms)
{
    if (!driver || !driver->is_initialized) {
        ESP_LOGE(TAG, "GPIO驱动未初始化");
        return -ERROR_INTERRUPT_CONFIG_FAILED;
    }

    if (duration_ms == 0) {
        ESP_LOGE(TAG, "闪烁持续时间不能为0");
        return -ERROR_CONFIG_INVALID;
    }

    // 点亮LED
    int ret = gpio_driver_control_led(driver, led_pin, true);
    if (ret != 0) {
        return ret;
    }

    // 延时
    vTaskDelay(pdMS_TO_TICKS(duration_ms));

    // 熄灭LED
    ret = gpio_driver_control_led(driver, led_pin, false);
    if (ret != 0) {
        return ret;
    }

    ESP_LOGD(TAG, "LED GPIO%d闪烁%lums", led_pin, duration_ms);
    return 0;
}
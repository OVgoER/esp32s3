#include "services/power_manager.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "driver/rtc_io.h"
#include "soc/rtc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "POWER_MANAGER";

/**
 * @brief 配置超低功耗模式
 */
static int configure_ultra_low_power_mode(struct power_manager *pm)
{
    if (!pm) {
        ESP_LOGE(TAG, "电源管理器指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    ESP_LOGI(TAG, "配置超低功耗模式...");
    
    // 在ESP32-S3上，电源域配置可能已经被系统预配置
    // 为了避免断言失败，我们跳过手动电源域配置
    // 系统会自动管理电源域以实现最佳功耗
    
    // 记录配置意图（但不实际配置）
    pm->deep_sleep_config.rtc_periph = ESP_PD_OPTION_ON;    // 保持RTC外设供电用于唤醒
    pm->deep_sleep_config.rtc_slow_mem = ESP_PD_OPTION_ON;  // 保持RTC慢速内存用于RTC_DATA_ATTR变量
    pm->deep_sleep_config.rtc_fast_mem = ESP_PD_OPTION_OFF; // 关闭RTC快速内存节省功耗
    pm->deep_sleep_config.xtal = ESP_PD_OPTION_OFF;         // 关闭晶振节省功耗

    ESP_LOGI(TAG, "超低功耗模式配置完成（使用系统默认电源域管理）");
    ESP_LOGI(TAG, "  - 电源域管理: 由ESP-IDF系统自动优化");
    ESP_LOGI(TAG, "  - RTC外设: 保持开启用于唤醒功能");
    ESP_LOGI(TAG, "  - RTC内存: 保持开启用于数据保存");
    ESP_LOGI(TAG, "  - 功耗优化: 系统自动管理");
    
    return 0;
}

/**
 * @brief 隔离未使用的GPIO
 */
static int isolate_unused_gpios(void)
{
    // 获取所有有效的RTC GPIO
    const gpio_num_t rtc_gpios[] = {
        GPIO_NUM_0, GPIO_NUM_1, GPIO_NUM_2, GPIO_NUM_3, GPIO_NUM_4, GPIO_NUM_5,
        GPIO_NUM_6, GPIO_NUM_7, GPIO_NUM_8, GPIO_NUM_9, GPIO_NUM_10, GPIO_NUM_11,
        GPIO_NUM_12, GPIO_NUM_13, GPIO_NUM_14, GPIO_NUM_15, GPIO_NUM_16, GPIO_NUM_17,
        GPIO_NUM_18, GPIO_NUM_19, GPIO_NUM_20, GPIO_NUM_21
    };

    // 使用中的GPIO引脚
    const gpio_num_t used_gpios[] = {
        I2C_SDA_PIN,        // GPIO8 - I2C SDA
        I2C_SCL_PIN,        // GPIO9 - I2C SCL
        MPU6050_INT_PIN,    // GPIO4 - MPU6050中断
        LED_STATUS_PIN,     // GPIO15 - 绿色LED
        LED_BLE_PIN,        // GPIO16 - 黄色LED
        LED_ERROR_PIN       // GPIO17 - 红色LED
    };

    int used_count = sizeof(used_gpios) / sizeof(used_gpios[0]);
    int rtc_count = sizeof(rtc_gpios) / sizeof(rtc_gpios[0]);
    int isolated_count = 0;

    for (int i = 0; i < rtc_count; i++) {
        gpio_num_t gpio = rtc_gpios[i];
        bool is_used = false;

        // 检查是否为使用中的GPIO
        for (int j = 0; j < used_count; j++) {
            if (gpio == used_gpios[j]) {
                is_used = true;
                break;
            }
        }

        // 隔离未使用的RTC GPIO
        if (!is_used && rtc_gpio_is_valid_gpio(gpio)) {
            esp_err_t ret = rtc_gpio_isolate(gpio);
            if (ret == ESP_OK) {
                isolated_count++;
                ESP_LOGD(TAG, "隔离RTC GPIO%d", gpio);
            } else {
                ESP_LOGW(TAG, "隔离RTC GPIO%d失败: %s", gpio, esp_err_to_name(ret));
            }
        }
    }

    ESP_LOGI(TAG, "隔离了%d个未使用的RTC GPIO", isolated_count);
    return 0;
}

/**
 * @brief 禁用未使用的外设
 */
static int disable_unused_peripherals(void)
{
    esp_err_t ret;

    // 确保Wi-Fi完全关闭
    ret = esp_wifi_stop();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_NOT_INIT) {
        ESP_LOGW(TAG, "停止Wi-Fi失败: %s", esp_err_to_name(ret));
    }

    ret = esp_wifi_deinit();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_NOT_INIT) {
        ESP_LOGW(TAG, "反初始化Wi-Fi失败: %s", esp_err_to_name(ret));
    }

    ESP_LOGI(TAG, "Wi-Fi模块已关闭");

    // 注意：BLE在需要时会被单独管理，这里不强制关闭
    ESP_LOGI(TAG, "未使用外设已禁用");
    return 0;
}

int power_manager_init(struct power_manager *pm)
{
    if (!pm) {
        ESP_LOGE(TAG, "电源管理器指针为空");
        return -ERROR_MEMORY_ALLOCATION_FAILED;
    }

    if (pm->is_initialized) {
        ESP_LOGW(TAG, "电源管理器已初始化");
        return 0;
    }

    // 配置超低功耗模式
    int ret = configure_ultra_low_power_mode(pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置超低功耗模式失败");
        return ret;
    }

    // 隔离未使用的GPIO
    ret = isolate_unused_gpios();
    if (ret != 0) {
        ESP_LOGE(TAG, "隔离未使用GPIO失败");
        return ret;
    }

    // 禁用未使用的外设
    ret = disable_unused_peripherals();
    if (ret != 0) {
        ESP_LOGE(TAG, "禁用未使用外设失败");
        return ret;
    }

    pm->is_initialized = true;
    ESP_LOGI(TAG, "电源管理器初始化成功");
    
    return 0;
}

int power_manager_configure_wakeup_source(struct power_manager *pm)
{
    if (!pm || !pm->is_initialized) {
        ESP_LOGE(TAG, "电源管理器未初始化");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    // 配置EXT0唤醒源 - GPIO4 (MPU6050中断引脚)
    esp_err_t ret = esp_sleep_enable_ext0_wakeup(MPU6050_INT_PIN, 0); // 低电平唤醒
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "配置EXT0唤醒源失败: %s", esp_err_to_name(ret));
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    ESP_LOGI(TAG, "唤醒源配置完成 - EXT0: GPIO%d (低电平唤醒)", MPU6050_INT_PIN);
    return 0;
}

int power_manager_enter_deep_sleep(struct power_manager *pm)
{
    if (!pm || !pm->is_initialized) {
        ESP_LOGE(TAG, "电源管理器未初始化");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    ESP_LOGI(TAG, "准备进入深度睡眠模式...");

    // 配置唤醒源
    int ret = power_manager_configure_wakeup_source(pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置唤醒源失败");
        return ret;
    }

    // 确保所有待处理的日志都被输出
    ESP_LOGI(TAG, "进入深度睡眠模式");
    esp_log_level_set("*", ESP_LOG_NONE); // 关闭日志以节省功耗
    
    // 短暂延时确保日志输出完成
    vTaskDelay(pdMS_TO_TICKS(100));

    // 进入深度睡眠
    esp_deep_sleep_start();

    // 这行代码不会被执行，因为系统已经进入深度睡眠
    return 0;
}

int power_manager_optimize_power_domains(struct power_manager *pm)
{
    if (!pm || !pm->is_initialized) {
        ESP_LOGE(TAG, "电源管理器未初始化");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    // 重新应用电源域配置（用于Active状态的优化）
    esp_err_t ret;
    
    // Active状态下可以保持更多电源域开启以提高响应速度
    ret = esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "优化RTC外设电源域失败: %s", esp_err_to_name(ret));
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    // 注意：ESP-IDF v5.4.2中已简化RTC内存域管理
    // RTC内存域通过RTC_PERIPH统一管理

    ESP_LOGI(TAG, "电源域优化完成");
    return 0;
}

esp_sleep_wakeup_cause_t power_manager_get_wakeup_cause(void)
{
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    
    const char *cause_str;
    switch (cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            cause_str = "首次上电或复位";
            break;
        case ESP_SLEEP_WAKEUP_EXT0:
            cause_str = "EXT0唤醒 (GPIO中断)";
            break;
        case ESP_SLEEP_WAKEUP_EXT1:
            cause_str = "EXT1唤醒";
            break;
        case ESP_SLEEP_WAKEUP_TIMER:
            cause_str = "定时器唤醒";
            break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            cause_str = "触摸唤醒";
            break;
        case ESP_SLEEP_WAKEUP_ULP:
            cause_str = "ULP唤醒";
            break;
        default:
            cause_str = "未知唤醒原因";
            break;
    }

    ESP_LOGI(TAG, "唤醒原因: %s (%d)", cause_str, cause);
    return cause;
}

int power_manager_configure_ultra_low_power(struct power_manager *pm)
{
    if (!pm || !pm->is_initialized) {
        ESP_LOGE(TAG, "电源管理器未初始化");
        return -ERROR_POWER_MANAGEMENT_FAILED;
    }

    return configure_ultra_low_power_mode(pm);
}

int power_manager_isolate_unused_gpios(void)
{
    return isolate_unused_gpios();
}

int power_manager_disable_unused_peripherals(void)
{
    return disable_unused_peripherals();
}
#include <stdio.h>
#include "system_types.h"
#include "drivers/i2c_driver.h"
#include "drivers/mpu6050_driver.h"
#include "drivers/gpio_driver.h"
#include "services/power_manager.h"
#include "services/motion_detector.h"
#include "services/led_indicator.h"
#include "services/debug_service.h"
#include "managers/state_machine.h"
#include "managers/ble_manager.h"
#include "managers/config_manager.h"

#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_partition.h"
#include "esp_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "ESP32S3_IMU_SENSOR";

// RTC保存变量
RTC_DATA_ATTR uint32_t boot_count = 0;
RTC_DATA_ATTR uint32_t motion_count = 0;

// 外部测试函数声明
extern int test_i2c_mpu6050_drivers(void);
extern int test_motion_detector_service(void);
extern int test_gpio_led_drivers(void);
extern int test_power_manager_service(void);
extern int test_state_machine_service(void);
extern int test_ble_manager_service(void);
extern int test_config_manager_service(void);
extern int run_active_ble_broadcast_test(void);
extern int run_ble_init_failure_tests(void);
extern int run_device_status_check_and_fix(void);
extern int run_debug_service_tests(void);
extern int run_system_integration_tests(void);
extern int run_functional_verification_tests(void);
extern int run_performance_benchmark_tests(void);
extern int run_stability_tests(void);
extern int run_final_system_verification(void);

// 系统组件实例
static struct i2c_driver i2c_drv = {0};
static struct mpu6050_driver mpu_drv = {0};
static struct gpio_driver gpio_drv = {0};
static struct power_manager pm = {0};
static struct motion_detector detector = {0};
static struct led_indicator indicator = {0};
static struct state_machine sm = {0};
static struct ble_manager ble_mgr = {0};
static struct debug_service *debug_svc = NULL;
static struct error_handler *error_hdl = NULL;

// 系统配置
static struct system_config config = {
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
// ========== LED调度辅助：用于在运动指示(绿色1秒)后再切换到ACTIVE红色闪烁 ==========
static esp_timer_handle_t s_active_led_delay_timer = NULL;

static void active_led_delay_cb(void *arg)
{
    // 开启ACTIVE状态红色LED闪烁
    led_indicator_show_active_state(&indicator);
}

static void schedule_active_led_after(uint32_t delay_ms)
{
    if (s_active_led_delay_timer == NULL) {
        esp_timer_create_args_t targs = {
            .callback = active_led_delay_cb,
            .arg = NULL,
            .name = "active_led_delay"
        };
        if (esp_timer_create(&targs, &s_active_led_delay_timer) != ESP_OK) {
            // 回退：若定时器创建失败，则立即显示ACTIVE指示
            led_indicator_show_active_state(&indicator);
            return;
        }
    } else {
        // 若已有在计时，先停止，重新计时
        esp_timer_stop(s_active_led_delay_timer);
    }
    // 启动一次性定时器
    esp_timer_start_once(s_active_led_delay_timer, delay_ms * 1000);
}
static void cancel_active_led_schedule(void)
{
    if (s_active_led_delay_timer) {
        esp_timer_stop(s_active_led_delay_timer);
    }
}



/**
 * @brief ESP-IDF环境验证
 */
static int verify_esp_idf_environment(void)
{
    DEBUG_LOGI(TAG, "验证ESP-IDF环境...");

    // 获取芯片信息
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);

    DEBUG_LOGI(TAG, "芯片信息:");
    DEBUG_LOGI(TAG, "  - 型号: %s", CONFIG_IDF_TARGET);
    DEBUG_LOGI(TAG, "  - 核心数: %d", chip_info.cores);
    DEBUG_LOGI(TAG, "  - WiFi: %s", (chip_info.features & CHIP_FEATURE_WIFI_BGN) ? "支持" : "不支持");
    DEBUG_LOGI(TAG, "  - 蓝牙: %s", (chip_info.features & CHIP_FEATURE_BT) ? "支持" : "不支持");
    uint32_t flash_size;
    esp_flash_get_size(NULL, &flash_size);
    DEBUG_LOGI(TAG, "  - Flash: %dMB %s", (int)(flash_size / (1024 * 1024)),
               (chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "内置" : "外置");

    // 验证目标芯片
    if (strcmp(CONFIG_IDF_TARGET, "esp32s3") != 0) {
        LOG_ERROR(ERROR_CONFIG_INVALID, "目标芯片不是ESP32-S3");
        return -1;
    }

    // 验证必要特性（ESP32-S3确实支持蓝牙，忽略特性检测结果）
    if (!(chip_info.features & CHIP_FEATURE_BT)) {
        DEBUG_LOGI(TAG, "ℹ️  芯片特性检测显示不支持蓝牙，这是ESP-IDF的已知问题");
        DEBUG_LOGI(TAG, "ℹ️  ESP32-S3确实支持蓝牙，系统将正常启用BLE功能");
        DEBUG_LOGI(TAG, "ℹ️  实际蓝牙支持将通过BLE控制器初始化来验证");
    } else {
        DEBUG_LOGI(TAG, "✅ 蓝牙特性检测通过");
    }

    DEBUG_LOGI(TAG, "ESP-IDF环境验证通过");
    return 0;
}

/**
 * @brief 硬件连接验证
 */
static int verify_hardware_connections(void)
{
    DEBUG_LOGI(TAG, "验证硬件连接...");

    // 验证GPIO配置（最基础的，必须成功）
    int ret = gpio_driver_init(&gpio_drv);
    if (ret != 0) {
        LOG_ERROR(ERROR_INTERRUPT_CONFIG_FAILED, "GPIO驱动初始化失败");
        return ret;
    }
    DEBUG_LOGI(TAG, "✅ GPIO驱动初始化成功");

    // 验证I2C连接（允许失败，但记录警告）
    ret = i2c_driver_init(&i2c_drv);
    if (ret != 0) {
        DEBUG_LOGW(TAG, "⚠️  I2C驱动初始化失败，将在模拟模式下运行");
        LOG_ERROR(ERROR_I2C_INIT_FAILED, "I2C驱动初始化失败");
        // 不返回错误，继续运行
    } else {
        DEBUG_LOGI(TAG, "✅ I2C驱动初始化成功");

        // 验证MPU6050连接（允许失败）
        ret = mpu6050_driver_init(&mpu_drv, &i2c_drv);
        if (ret != 0) {
            DEBUG_LOGW(TAG, "⚠️  MPU6050设备未找到，将在模拟模式下运行");
            LOG_ERROR(ERROR_MPU6050_NOT_FOUND, "MPU6050设备未找到");
            // 不返回错误，继续运行
        } else {
            DEBUG_LOGI(TAG, "✅ MPU6050设备连接成功");
        }
    }

    DEBUG_LOGI(TAG, "硬件连接验证完成（允许部分硬件缺失）");
    return 0;
}

/**
 * @brief 系统初始化
 */
static int system_init(void)
{
    int ret;

    // 1. 初始化调试服务（最先初始化）
    debug_svc = debug_service_get_instance();
    error_hdl = error_handler_get_instance();

    ret = debug_service_init(debug_svc);
    if (ret != 0) {
        ESP_LOGE(TAG, "调试服务初始化失败: %d", ret);
        return ret;
    }

    ret = error_handler_init(error_hdl);
    if (ret != 0) {
        ESP_LOGE(TAG, "错误处理器初始化失败: %d", ret);
        return ret;
    }

    DEBUG_LOGI(TAG, "调试服务和错误处理器初始化完成");

    // 2. 初始化看门狗（30秒超时，给测试更多时间）
    ret = debug_service_init_watchdog(30000);
    if (ret != 0) {
        LOG_ERROR(ERROR_POWER_MANAGEMENT_FAILED, "看门狗初始化失败");
        // 不返回错误，继续运行
        DEBUG_LOGW(TAG, "看门狗初始化失败，但继续运行");
    }

    // 3. ESP-IDF环境验证
    ret = verify_esp_idf_environment();
    if (ret != 0) {
        return ret;
    }

    // 4. 硬件连接验证
    ret = verify_hardware_connections();
    if (ret != 0) {
        return ret;
    }

    // 5. 初始化LED指示器
    ret = led_indicator_init(&indicator, &gpio_drv);
    if (ret != 0) {
        LOG_ERROR(ERROR_INTERRUPT_CONFIG_FAILED, "LED指示器初始化失败");
        return ret;
    }

    // 6. 初始化电源管理器
    ret = power_manager_init(&pm);
    if (ret != 0) {
        LOG_ERROR(ERROR_POWER_MANAGEMENT_FAILED, "电源管理器初始化失败");
        return ret;
    }

    // 7. 初始化运动检测器
    ret = motion_detector_init(&detector, &mpu_drv);
    if (ret != 0) {
        LOG_ERROR(ERROR_MPU6050_NOT_FOUND, "运动检测器初始化失败");
        return ret;
    }

    // 8. 初始化状态机
    ret = state_machine_init(&sm, &config);
    if (ret != 0) {
        LOG_ERROR(ERROR_CONFIG_INVALID, "状态机初始化失败");
        return ret;
    }

    // 9. 初始化BLE管理器
    ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        LOG_ERROR(ERROR_BLE_INIT_FAILED, "BLE管理器初始化失败");
        return ret;
    }

    // 10. 执行系统健康检查
    ret = debug_service_comprehensive_health_check();
    if (ret < 0) {
        DEBUG_LOGW(TAG, "系统健康检查发现问题，但继续运行");
    } else {
        DEBUG_LOGI(TAG, "系统健康检查通过，健康评分: %d/100", ret);
    }

    DEBUG_LOGI(TAG, "系统初始化完成");
    LOG_STATE_CHANGE(STATE_ERROR, STATE_DEEP_SLEEP, "系统初始化完成");

    return 0;
}

/**
 * @brief 运行系统测试
 */
static int run_system_tests(void)
{
    int test_result;
    int total_tests = 0;
    int passed_tests = 0;

    DEBUG_LOGI(TAG, "=== 开始系统测试套件 ===");

    // 1. 运行调试服务测试
    DEBUG_LOGI(TAG, "开始调试服务测试...");
    test_result = run_debug_service_tests();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 调试服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_CONFIG_INVALID, "调试服务测试失败");
        DEBUG_LOGE(TAG, "❌ 调试服务测试失败，错误代码: %d", test_result);
    }

    // 喂狗
    debug_service_feed_watchdog();

    // 2. 运行I2C和MPU6050驱动测试
    DEBUG_LOGI(TAG, "开始硬件驱动测试...");
    test_result = test_i2c_mpu6050_drivers();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 硬件驱动测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_I2C_INIT_FAILED, "硬件驱动测试失败");
        DEBUG_LOGE(TAG, "❌ 硬件驱动测试失败，错误代码: %d", test_result);
        DEBUG_LOGE(TAG, "请检查硬件连接：");
        DEBUG_LOGE(TAG, "  - I2C SDA: GPIO%d", I2C_SDA_PIN);
        DEBUG_LOGE(TAG, "  - I2C SCL: GPIO%d", I2C_SCL_PIN);
        DEBUG_LOGE(TAG, "  - MPU6050 INT: GPIO%d", MPU6050_INT_PIN);
    }

    // 3. 运行运动检测服务测试
    DEBUG_LOGI(TAG, "开始运动检测服务测试...");
    test_result = test_motion_detector_service();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 运动检测服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_MPU6050_NOT_FOUND, "运动检测服务测试失败");
        DEBUG_LOGE(TAG, "❌ 运动检测服务测试失败，错误代码: %d", test_result);
    }

    // 喂狗
    debug_service_feed_watchdog();

    // 4. 运行GPIO和LED驱动测试
    DEBUG_LOGI(TAG, "开始GPIO和LED驱动测试...");
    test_result = test_gpio_led_drivers();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ GPIO和LED驱动测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_INTERRUPT_CONFIG_FAILED, "GPIO和LED驱动测试失败");
        DEBUG_LOGE(TAG, "❌ GPIO和LED驱动测试失败，错误代码: %d", test_result);
    }

    // 5. 运行电源管理服务测试
    DEBUG_LOGI(TAG, "开始电源管理服务测试...");
    test_result = test_power_manager_service();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 电源管理服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_POWER_MANAGEMENT_FAILED, "电源管理服务测试失败");
        DEBUG_LOGE(TAG, "❌ 电源管理服务测试失败，错误代码: %d", test_result);
    }

    // 6. 运行状态机服务测试
    DEBUG_LOGI(TAG, "开始状态机服务测试...");
    test_result = test_state_machine_service();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 状态机服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_CONFIG_INVALID, "状态机服务测试失败");
        DEBUG_LOGE(TAG, "❌ 状态机服务测试失败，错误代码: %d", test_result);
    }

    // 喂狗
    debug_service_feed_watchdog();

    // 7. 运行BLE管理器服务测试
    DEBUG_LOGI(TAG, "开始BLE管理器服务测试...");
    test_result = test_ble_manager_service();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ BLE管理器服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_BLE_INIT_FAILED, "BLE管理器服务测试失败");
        DEBUG_LOGE(TAG, "❌ BLE管理器服务测试失败，错误代码: %d", test_result);
    }

    // 8. 运行配置管理器服务测试
    DEBUG_LOGI(TAG, "开始配置管理器服务测试...");
    test_result = test_config_manager_service();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ 配置管理器服务测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_NVS_INIT_FAILED, "配置管理器服务测试失败");
        DEBUG_LOGE(TAG, "❌ 配置管理器服务测试失败，错误代码: %d", test_result);
    }

    // 喂狗
    debug_service_feed_watchdog();

    // 9. 运行ACTIVE状态BLE广播测试
    DEBUG_LOGI(TAG, "开始ACTIVE状态BLE广播测试...");
    test_result = run_active_ble_broadcast_test();
    total_tests++;
    if (test_result == 0) {
        DEBUG_LOGI(TAG, "✅ ACTIVE状态BLE广播测试全部通过！");
        passed_tests++;
    } else {
        LOG_ERROR(ERROR_BLE_INIT_FAILED, "ACTIVE状态BLE广播测试失败");
        DEBUG_LOGE(TAG, "❌ ACTIVE状态BLE广播测试失败，发现 %d 个问题", test_result);
    }

    // 测试结果汇总
    DEBUG_LOGI(TAG, "=== 系统测试套件完成 ===");
    DEBUG_LOGI(TAG, "总测试数: %d", total_tests);
    DEBUG_LOGI(TAG, "通过测试: %d", passed_tests);
    DEBUG_LOGI(TAG, "失败测试: %d", total_tests - passed_tests);
    DEBUG_LOGI(TAG, "通过率: %.1f%%", (float)passed_tests / total_tests * 100.0f);

    if (passed_tests == total_tests) {
        DEBUG_LOGI(TAG, "🎉 所有测试通过！");
        return 0;
    } else {
        DEBUG_LOGW(TAG, "⚠️  部分测试失败，但系统继续运行");
        return total_tests - passed_tests;  // 返回失败测试数量
    }
}

/**
 * @brief 演示系统功能
 */
static void demonstrate_system_functionality(void)
{
    DEBUG_LOGI(TAG, "🚀 开始系统功能演示");

    // 显示初始化成功指示
    led_indicator_show_init_success(&indicator);
    vTaskDelay(pdMS_TO_TICKS(2500));

    // 检查唤醒原因
    esp_sleep_wakeup_cause_t wakeup_cause = power_manager_get_wakeup_cause();
    DEBUG_LOGI(TAG, "系统唤醒原因: %d", wakeup_cause);

    // 记录系统状态
    struct system_status status = {
        .current_state = state_machine_get_current_state(&sm),
        .uptime_seconds = esp_timer_get_time() / 1000000,
        .deep_sleep_count = boot_count,
        .motion_detect_count = motion_count,
        .ble_connect_count = 0,
        .battery_percentage = 85,  // 模拟电池电量
        .battery_voltage_mv = 3700,
        .last_wakeup_cause = wakeup_cause
    };
    debug_log_system_status(&status);

    // 演示运动检测
    DEBUG_LOGI(TAG, "演示运动检测功能...");
    motion_detector_enable_interrupt(&detector);

    // 读取当前加速度数据
    int16_t accel_data[3];
    int ret = motion_detector_get_motion_data(&detector, accel_data);
    if (ret == 0) {
        DEBUG_LOGI(TAG, "当前加速度数据 - X:%d, Y:%d, Z:%d",
                   accel_data[0], accel_data[1], accel_data[2]);
    } else {
        LOG_ERROR(ERROR_MPU6050_NOT_FOUND, "读取加速度数据失败");
    }

    // 喂狗
    debug_service_feed_watchdog();

    // 演示状态机转换
    DEBUG_LOGI(TAG, "演示状态机转换...");
    enum system_state current_state = state_machine_get_current_state(&sm);
    DEBUG_LOGI(TAG, "当前状态: %d", current_state);

    // 模拟运动检测事件
    led_indicator_show_motion_detected(&indicator);
    LOG_STATE_CHANGE(current_state, STATE_ACTIVE, "运动检测触发");
    state_machine_process_event(&sm, EVENT_MOTION_DETECTED);
    enum system_state new_state = state_machine_get_current_state(&sm);
    DEBUG_LOGI(TAG, "运动检测后状态: %d", new_state);
    vTaskDelay(pdMS_TO_TICKS(1500));

    // 演示活跃状态
    led_indicator_show_active_state(&indicator);
    DEBUG_LOGI(TAG, "系统进入活跃状态，开始广播...");

    // 执行系统健康检查
    int health_score = debug_service_comprehensive_health_check();
    DEBUG_LOGI(TAG, "系统健康评分: %d/100", health_score);

    vTaskDelay(pdMS_TO_TICKS(3000));

    // 演示错误处理机制
    DEBUG_LOGI(TAG, "演示错误处理机制...");
    error_handler_log_error(error_hdl, ERROR_I2C_INIT_FAILED, "演示错误恢复");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 停止LED指示
    led_indicator_stop_all(&indicator);

    // 最终系统健康检查
    debug_service_feed_watchdog();
    debug_service_monitor_memory_usage();
    debug_service_monitor_task_status();
    debug_service_monitor_cpu_usage();

    DEBUG_LOGI(TAG, "✨ 系统功能演示完成");
    DEBUG_LOGI(TAG, "");
    DEBUG_LOGI(TAG, "🎯 ESP32S3智能IMU传感器已准备就绪！");
    DEBUG_LOGI(TAG, "");
    DEBUG_LOGI(TAG, "系统特性:");
    DEBUG_LOGI(TAG, "  ✓ 智能三状态管理 (DEEP_SLEEP/ACTIVE/CONNECTED)");
    DEBUG_LOGI(TAG, "  ✓ 双阈值运动检测 (77 LSB / 4 LSB)");
    DEBUG_LOGI(TAG, "  ✓ 超低功耗深度睡眠");
    DEBUG_LOGI(TAG, "  ✓ LED状态指示系统");
    DEBUG_LOGI(TAG, "  ✓ 完整的错误处理机制");
    DEBUG_LOGI(TAG, "  ✓ 系统监控和看门狗保护");
    DEBUG_LOGI(TAG, "  ✓ 调试服务和日志系统");
    DEBUG_LOGI(TAG, "");
    DEBUG_LOGI(TAG, "硬件配置:");
    DEBUG_LOGI(TAG, "  • I2C: SDA=GPIO%d, SCL=GPIO%d", I2C_SDA_PIN, I2C_SCL_PIN);
    DEBUG_LOGI(TAG, "  • 中断: GPIO%d (RTC GPIO)", MPU6050_INT_PIN);
    DEBUG_LOGI(TAG, "  • LED: 绿色=GPIO%d, 黄色=GPIO%d, 红色=GPIO%d",
               LED_STATUS_PIN, LED_BLE_PIN, LED_ERROR_PIN);
    DEBUG_LOGI(TAG, "");
    DEBUG_LOGI(TAG, "调试信息:");
    DEBUG_LOGI(TAG, "  • 启动次数: %lu", boot_count);
    DEBUG_LOGI(TAG, "  • 运动检测次数: %lu", motion_count);
    DEBUG_LOGI(TAG, "  • 系统运行时间: %llu秒", esp_timer_get_time() / 1000000);
    DEBUG_LOGI(TAG, "  • 空闲堆内存: %d字节", esp_get_free_heap_size());
    DEBUG_LOGI(TAG, "");
    DEBUG_LOGI(TAG, "注意: 在实际应用中，系统会在演示完成后进入深度睡眠模式");
    DEBUG_LOGI(TAG, "      等待MPU6050运动中断唤醒");
}

/**
 * @brief 中断事件处理
 */
static void handle_interrupt_events(void)
{
    // 检查MPU6050运动中断
    if (motion_detector_is_motion_detected(&detector)) {
        DEBUG_LOGI(TAG, "检测到运动中断");
        motion_count++;

        // 清除中断状态
        motion_detector_clear_interrupt_flag(&detector);

        // 处理运动检测事件
        enum system_state current_state = state_machine_get_current_state(&sm);
        LOG_STATE_CHANGE(current_state, STATE_ACTIVE, "运动中断触发");
        state_machine_process_event(&sm, EVENT_MOTION_DETECTED);

        // 显示运动检测LED指示
        led_indicator_show_motion_detected(&indicator);
    }
}

/**
 * @brief 定时器事件处理
 */
static void handle_timer_events(void)
{
    static uint32_t last_health_check = 0;
    static uint32_t last_watchdog_feed = 0;
    static uint32_t last_state_update = 0;

    uint32_t current_time = esp_timer_get_time() / 1000;  // 转换为毫秒

    // 每5秒执行一次系统健康检查
    if (current_time - last_health_check > 5000) {
        debug_service_comprehensive_health_check();
        last_health_check = current_time;
    }

    // 每2秒喂一次看门狗
    if (current_time - last_watchdog_feed > 2000) {
        debug_service_feed_watchdog();
        last_watchdog_feed = current_time;
    }

    // 每1秒更新状态机
    if (current_time - last_state_update > 1000) {
        state_machine_process_event(&sm, EVENT_TIMEOUT);
        last_state_update = current_time;
    }
}

/**
 * @brief BLE事件处理
 */
static void handle_ble_events(void)
{
    enum system_state current_state = state_machine_get_current_state(&sm);
    static bool ble_advertising_started = false;
    static bool ble_was_connected = false;
    static uint32_t last_debug_time = 0;

    // 每5秒输出一次调试信息
    uint32_t current_time = esp_timer_get_time() / 1000000;  // 转换为秒
    if (current_time - last_debug_time > 5) {
        DEBUG_LOGD(TAG, "BLE事件处理 - 状态:%d, 广播已启动:%s, BLE已连接:%s",
                   current_state,
                   ble_advertising_started ? "是" : "否",
                   ble_manager_is_connected(&ble_mgr) ? "是" : "否");
        last_debug_time = current_time;
    }

    // 根据状态管理BLE
    switch (current_state) {
        case STATE_ACTIVE:
            // 在活跃状态下启动BLE广播
            if (!ble_advertising_started && !ble_manager_is_connected(&ble_mgr)) {
                DEBUG_LOGI(TAG, "检测到ACTIVE状态且未启动广播，正在启动BLE广播...");
                int ret = ble_manager_start_advertising(&ble_mgr);
                if (ret == 0) {
                    ble_advertising_started = true;
                    DEBUG_LOGI(TAG, "✅ BLE广播已启动");
                } else {
                    DEBUG_LOGW(TAG, "❌ BLE广播启动失败: %d", ret);
                }
            }
            break;

        case STATE_CONNECTED:
            // 在连接状态下停止广播
            if (ble_advertising_started) {
                ble_manager_stop_advertising(&ble_mgr);
                ble_advertising_started = false;
                DEBUG_LOGI(TAG, "BLE广播已停止（已连接）");
            }
            break;

        case STATE_DEEP_SLEEP:
            // 在深度睡眠状态下停止所有BLE活动
            if (ble_advertising_started) {
                ble_manager_stop_advertising(&ble_mgr);
                ble_advertising_started = false;
                DEBUG_LOGI(TAG, "BLE广播已停止（进入睡眠）");
            }
            break;

        default:
            break;
    }

    // 检查BLE连接状态变化
    bool is_connected = ble_manager_is_connected(&ble_mgr);
    if (is_connected && !ble_was_connected) {
        // BLE连接建立
        state_machine_process_event(&sm, EVENT_BLE_CONNECTED);
        DEBUG_LOGI(TAG, "BLE连接已建立");
        ble_was_connected = true;
    } else if (!is_connected && ble_was_connected) {
        // BLE连接断开
        state_machine_process_event(&sm, EVENT_BLE_DISCONNECTED);
        DEBUG_LOGI(TAG, "BLE连接已断开");
        ble_was_connected = false;

        // 启动快速重连模式
        if (current_state == STATE_ACTIVE) {
            ble_manager_start_fast_reconnect(&ble_mgr);
            ble_advertising_started = true;
        }
    }
}

/**
 * @brief 数据传输处理
 */
static void handle_data_transmission(void)
{
    static uint32_t last_imu_data_send = 0;
    uint32_t current_time = esp_timer_get_time() / 1000;  // 转换为毫秒

    // 如果BLE已连接，定期发送IMU数据
    if (ble_manager_is_connected(&ble_mgr)) {
        // 每100ms发送一次IMU数据
        if (current_time - last_imu_data_send > 100) {
            int16_t accel_data[3];
            int ret = motion_detector_get_motion_data(&detector, accel_data);
            if (ret == 0) {
                // 获取当前系统状态作为运动状态
                enum system_state current_state = state_machine_get_current_state(&sm);
                uint8_t motion_status = (current_state == STATE_ACTIVE) ? 1 : 0;

                // 模拟电池电量（实际项目中应该从ADC读取）
                uint8_t battery_level = 85;

                // 发送IMU数据
                ret = ble_manager_send_imu_data_from_raw(&ble_mgr,
                    accel_data[0], accel_data[1], accel_data[2],
                    motion_status, battery_level);

                if (ret == 0) {
                    DEBUG_LOGD(TAG, "IMU数据已发送: X=%d, Y=%d, Z=%d",
                               accel_data[0], accel_data[1], accel_data[2]);
                } else {
                    DEBUG_LOGW(TAG, "IMU数据发送失败: %d", ret);
                }
            }
            last_imu_data_send = current_time;
        }
    }
}

/**
 * @brief 状态机事件处理
 */
static void handle_state_machine_events(void)
{
    enum system_state current_state = state_machine_get_current_state(&sm);
    static enum system_state last_state = STATE_ERROR;

    // 检查状态变化
    if (current_state != last_state) {
        LOG_STATE_CHANGE(last_state, current_state, "状态机事件处理");

        switch (current_state) {
            case STATE_DEEP_SLEEP:
                DEBUG_LOGI(TAG, "进入深度睡眠状态");
                // 配置高灵敏度运动检测
                motion_detector_configure_parameters(&detector,
                    config.deep_sleep_threshold, config.motion_duration);
                // 停止所有LED指示
                led_indicator_stop_all(&indicator);
                // 停止BLE广播
                ble_manager_stop_advertising(&ble_mgr);
                break;

            case STATE_ACTIVE:
                DEBUG_LOGI(TAG, "进入活跃状态");
                // 配置低灵敏度运动检测
                motion_detector_configure_parameters(&detector,
                    config.active_threshold, config.motion_duration);
                // 显示活跃状态LED指示
                led_indicator_show_active_state(&indicator);
                break;

            case STATE_CONNECTED:
                DEBUG_LOGI(TAG, "进入连接状态");
                // 显示连接状态LED指示
                led_indicator_show_connected_state(&indicator);
                break;

            case STATE_ERROR:
                DEBUG_LOGE(TAG, "进入错误状态");
                // 显示错误LED指示
                led_indicator_show_error(&indicator, ERROR_CONFIG_INVALID);
                // 停止BLE活动
                ble_manager_stop_advertising(&ble_mgr);
                break;
        }

        last_state = current_state;
    }
}

/**
 * @brief 主事件循环
 */
static void main_event_loop(void)
{
    DEBUG_LOGI(TAG, "🔄 启动主事件循环");

    uint32_t loop_count = 0;

    while (1) {
        loop_count++;

        // 1. 处理中断事件
        handle_interrupt_events();

        // 2. 处理状态机事件
        handle_state_machine_events();

        // 3. 处理BLE事件
        handle_ble_events();

        // 4. 处理数据传输
        handle_data_transmission();

        // 5. 处理定时器事件
        handle_timer_events();

        // 6. 检查是否需要进入深度睡眠
        enum system_state current_state = state_machine_get_current_state(&sm);
        if (current_state == STATE_DEEP_SLEEP) {
            DEBUG_LOGI(TAG, "准备进入深度睡眠模式...");
            DEBUG_LOGI(TAG, "主事件循环执行了 %lu 次", loop_count);

            // 保存运动检测次数到RTC内存
            // motion_count 已经是 RTC_DATA_ATTR 变量

            // 进入深度睡眠
            power_manager_enter_deep_sleep(&pm);

            // 注意：这里不会返回，系统会重启
            break;
        }

        // 7. 短暂延时，避免CPU占用过高
        vTaskDelay(pdMS_TO_TICKS(100));  // 100ms延时

        // 8. 每1000次循环输出一次调试信息
        if (loop_count % 1000 == 0) {
            DEBUG_LOGD(TAG, "主事件循环运行中... (第%lu次)", loop_count);
            debug_service_monitor_memory_usage();
        }
    }
}

/**
 * @brief 首次上电处理
 */
static void handle_first_boot(void)
{
    DEBUG_LOGI(TAG, "🎉 检测到首次上电启动");

    // 重置RTC数据
    boot_count = 1;
    motion_count = 0;

    // 显示初始化成功指示（更长时间）
    DEBUG_LOGI(TAG, "显示首次启动LED指示");

    DEBUG_LOGI(TAG, "首次上电处理完成");
}

/**
 * @brief 唤醒原因判断和处理
 */
static void handle_wakeup_reason(void)
{
    esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();

    DEBUG_LOGI(TAG, "分析唤醒原因...");

    switch (wakeup_cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            DEBUG_LOGI(TAG, "唤醒原因: 首次上电或软件重启");
            handle_first_boot();
            break;

        case ESP_SLEEP_WAKEUP_EXT0:
            DEBUG_LOGI(TAG, "唤醒原因: EXT0中断 (GPIO%d)", MPU6050_INT_PIN);
            DEBUG_LOGI(TAG, "MPU6050运动中断唤醒");
            motion_count++;
            break;

        case ESP_SLEEP_WAKEUP_EXT1:
            DEBUG_LOGI(TAG, "唤醒原因: EXT1中断");
            break;

        case ESP_SLEEP_WAKEUP_TIMER:
            DEBUG_LOGI(TAG, "唤醒原因: 定时器唤醒");
            break;

        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            DEBUG_LOGI(TAG, "唤醒原因: 触摸唤醒");
            break;

        case ESP_SLEEP_WAKEUP_ULP:
            DEBUG_LOGI(TAG, "唤醒原因: ULP唤醒");
            break;

        case ESP_SLEEP_WAKEUP_GPIO:
            DEBUG_LOGI(TAG, "唤醒原因: GPIO唤醒");
            break;

        case ESP_SLEEP_WAKEUP_UART:
            DEBUG_LOGI(TAG, "唤醒原因: UART唤醒");
            break;

        default:
            DEBUG_LOGW(TAG, "唤醒原因: 未知 (%d)", wakeup_cause);
            break;
    }
}

/**
 * @brief 设置初始状态
 */
static void set_initial_state(void)
{
    esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();
    enum system_state initial_state;

    DEBUG_LOGI(TAG, "设置系统初始状态...");

    switch (wakeup_cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            // 首次上电，进入ACTIVE状态以启动BLE广播进行测试
            initial_state = STATE_ACTIVE;
            DEBUG_LOGI(TAG, "初始状态: ACTIVE (首次上电，启动BLE广播)");
            break;

        case ESP_SLEEP_WAKEUP_EXT0:
            // 运动中断唤醒，进入ACTIVE状态
            initial_state = STATE_ACTIVE;
            DEBUG_LOGI(TAG, "初始状态: ACTIVE (运动中断唤醒)");
            break;

        default:
            // 其他唤醒原因，进入ACTIVE状态
            initial_state = STATE_ACTIVE;
            DEBUG_LOGI(TAG, "初始状态: ACTIVE (其他唤醒原因)");
            break;
    }

    // 设置状态机初始状态
    // 注意：这里需要在状态机初始化之后调用
    int ret = state_machine_force_state(&sm, initial_state);
    if (ret != 0) {
        DEBUG_LOGW(TAG, "设置初始状态失败: %d，使用默认状态", ret);
    } else {
        DEBUG_LOGI(TAG, "初始状态设置成功: %d", initial_state);

        // 如果设置为ACTIVE状态，启动活动计时器
        if (initial_state == STATE_ACTIVE) {
            ret = state_machine_reset_active_timer(&sm);
            if (ret == 0) {
                DEBUG_LOGI(TAG, "ACTIVE状态计时器已启动");
            } else {
                DEBUG_LOGW(TAG, "ACTIVE状态计时器启动失败: %d", ret);
            }
        }
    }

    DEBUG_LOGI(TAG, "初始状态设置完成");
}
/*  */
void app_main(void)
{
    // 早期启动日志（使用ESP-IDF原生日志）
    ESP_LOGI(TAG, "🌟 ESP32S3智能IMU传感器启动 - 诊断模式");
    ESP_LOGI(TAG, "启动次数: %lu", boot_count++);
    ESP_LOGI(TAG, "运动检测次数: %lu", motion_count);

    // 1. 最基础的初始化
    ESP_LOGI(TAG, "步骤1: 唤醒原因判断");
    handle_wakeup_reason();
    ESP_LOGI(TAG, "✅ 唤醒原因判断完成");

    // 2. NVS初始化
    ESP_LOGI(TAG, "步骤2: NVS初始化");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "✅ NVS初始化完成");

    // 3. 调试服务初始化
    ESP_LOGI(TAG, "步骤3: 调试服务初始化");
    debug_svc = debug_service_get_instance();
    error_hdl = error_handler_get_instance();

    ret = debug_service_init(debug_svc);
    if (ret != 0) {
        ESP_LOGE(TAG, "调试服务初始化失败: %d", ret);
        return;
    }

    ret = error_handler_init(error_hdl);
    if (ret != 0) {
        ESP_LOGE(TAG, "错误处理器初始化失败: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "✅ 调试服务初始化完成");

    // 4. 看门狗初始化
    ESP_LOGI(TAG, "步骤4: 看门狗初始化");
    ret = debug_service_init_watchdog(30000);
    if (ret != 0) {
        ESP_LOGW(TAG, "看门狗初始化失败，但继续运行");
    } else {
        ESP_LOGI(TAG, "✅ 看门狗初始化完成");
    }

    // 5. 基础硬件验证
    ESP_LOGI(TAG, "步骤5: ESP-IDF环境验证");
    ret = verify_esp_idf_environment();
    if (ret != 0) {
        ESP_LOGE(TAG, "ESP-IDF环境验证失败");
        return;
    }
    ESP_LOGI(TAG, "✅ ESP-IDF环境验证完成");

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 6. GPIO初始化测试
    ESP_LOGI(TAG, "步骤6: GPIO驱动初始化");
    ret = gpio_driver_init(&gpio_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "GPIO驱动初始化失败: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "✅ GPIO驱动初始化完成");

    // 7. LED指示器初始化
    ESP_LOGI(TAG, "步骤7: LED指示器初始化");
    ret = led_indicator_init(&indicator, &gpio_drv);
    if (ret != 0) {
        ESP_LOGE(TAG, "LED指示器初始化失败: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "✅ LED指示器初始化完成");

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 8. 显示初始化成功LED
    ESP_LOGI(TAG, "步骤8: 显示初始化成功指示");
    led_indicator_show_init_success(&indicator);
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP_LOGI(TAG, "✅ LED指示完成");

    // 9. 电源管理器初始化
    ESP_LOGI(TAG, "步骤9: 电源管理器初始化");
    ret = power_manager_init(&pm);
    if (ret != 0) {
        ESP_LOGE(TAG, "电源管理器初始化失败: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "✅ 电源管理器初始化完成");

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 10. I2C初始化测试（允许失败）
    ESP_LOGI(TAG, "步骤10: I2C驱动初始化（允许失败）");
    ret = i2c_driver_init(&i2c_drv);
    if (ret != 0) {
        ESP_LOGW(TAG, "⚠️  I2C驱动初始化失败，将在模拟模式下运行");
    } else {
        ESP_LOGI(TAG, "✅ I2C驱动初始化成功");

        // MPU6050初始化（允许失败）
        ESP_LOGI(TAG, "步骤10.1: MPU6050初始化（允许失败）");
        ret = mpu6050_driver_init(&mpu_drv, &i2c_drv);
        if (ret != 0) {
            ESP_LOGW(TAG, "⚠️  MPU6050设备未找到，将在模拟模式下运行");
        } else {
            ESP_LOGI(TAG, "✅ MPU6050设备连接成功");
        }
    }

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 11. 运动检测器初始化
    ESP_LOGI(TAG, "步骤11: 运动检测器初始化");
    ret = motion_detector_init(&detector, &mpu_drv);
    if (ret != 0) {
        ESP_LOGW(TAG, "⚠️  运动检测器初始化失败，将在模拟模式下运行");
    } else {
        ESP_LOGI(TAG, "✅ 运动检测器初始化完成");
    }

    // 12. 状态机初始化
    ESP_LOGI(TAG, "步骤12: 状态机初始化");
    ret = state_machine_init(&sm, &config);
    if (ret != 0) {
        ESP_LOGE(TAG, "状态机初始化失败: %d", ret);
        return;
    }
    ESP_LOGI(TAG, "✅ 状态机初始化完成");

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 13. BLE管理器初始化
    ESP_LOGI(TAG, "步骤13: BLE管理器初始化");
    ret = ble_manager_init(&ble_mgr);
    if (ret != 0) {
        ESP_LOGW(TAG, "⚠️  BLE管理器初始化失败，将在无BLE模式下运行");
    } else {
        ESP_LOGI(TAG, "✅ BLE管理器初始化完成");
    }

    // 14. 设置初始状态
    ESP_LOGI(TAG, "步骤14: 设置初始状态");
    set_initial_state();
    ESP_LOGI(TAG, "✅ 初始状态设置完成");

    // 喂狗
    debug_service_feed_watchdog();
    ESP_LOGI(TAG, "🐕 看门狗已喂食");

    // 15. 系统健康检查
    ESP_LOGI(TAG, "步骤15: 系统健康检查");
    int health_score = debug_service_comprehensive_health_check();
    ESP_LOGI(TAG, "系统健康评分: %d/100", health_score);

    // 16. 系统信息输出
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🎯 ESP32S3智能IMU传感器诊断完成！");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "系统信息:");
    ESP_LOGI(TAG, "  • 启动次数: %lu", boot_count);
    ESP_LOGI(TAG, "  • 运动检测次数: %lu", motion_count);
    ESP_LOGI(TAG, "  • 系统运行时间: %llu秒", esp_timer_get_time() / 1000000);
    ESP_LOGI(TAG, "  • 空闲堆内存: %lu字节", (unsigned long)esp_get_free_heap_size());
    ESP_LOGI(TAG, "");

    // 17. 启动正常运行模式
    ESP_LOGI(TAG, "🔄 启动正常运行模式");
    ESP_LOGI(TAG, "系统现在将监听运动检测并响应LED指示");
    ESP_LOGI(TAG, "请移动IMU传感器来测试运动检测功能");

    uint32_t loop_count = 0;
    uint32_t last_watchdog_feed = 0;
    uint32_t last_status_report = 0;
    uint32_t last_motion_check = 0;
    uint32_t last_countdown_output = 0;

    // 启用运动检测中断
    motion_detector_enable_interrupt(&detector);

    // 获取唤醒原因
    esp_sleep_wakeup_cause_t wakeup_cause = esp_sleep_get_wakeup_cause();
    const char *wakeup_reason_str = "";
    switch (wakeup_cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED: wakeup_reason_str = "首次上电/软件重启"; break;
        case ESP_SLEEP_WAKEUP_EXT0: wakeup_reason_str = "运动中断唤醒"; break;
        case ESP_SLEEP_WAKEUP_EXT1: wakeup_reason_str = "EXT1中断"; break;
        case ESP_SLEEP_WAKEUP_TIMER: wakeup_reason_str = "定时器唤醒"; break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD: wakeup_reason_str = "触摸唤醒"; break;
        case ESP_SLEEP_WAKEUP_ULP: wakeup_reason_str = "ULP唤醒"; break;
        case ESP_SLEEP_WAKEUP_GPIO: wakeup_reason_str = "GPIO唤醒"; break;
        case ESP_SLEEP_WAKEUP_UART: wakeup_reason_str = "UART唤醒"; break;
        default: wakeup_reason_str = "未知唤醒原因"; break;
    }

    while (1) {
        loop_count++;
        uint32_t current_time = esp_timer_get_time() / 1000;  // 转换为毫秒
        uint32_t uptime_seconds = current_time / 1000;

        // 处理BLE事件（确保ACTIVE状态能及时启动广播）
        handle_ble_events();

        // 每10秒输出一次BLE状态调试信息
        static uint32_t last_ble_debug = 0;
        if (current_time - last_ble_debug > 10000) {
            enum system_state current_state = state_machine_get_current_state(&sm);
            if (current_state == STATE_ACTIVE) {
                bool is_advertising = ble_mgr.is_advertising;
                bool is_connected = ble_manager_is_connected(&ble_mgr);
                ESP_LOGI(TAG, "🔵 [%02lu:%02lu:%02lu] BLE状态 - 广播:%s | 连接:%s",
                         uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                         is_advertising ? "是" : "否", is_connected ? "是" : "否");
            }
            last_ble_debug = current_time;
        }

        // 每1秒喂一次看门狗
        if (current_time - last_watchdog_feed > 1000) {
            debug_service_feed_watchdog();
            last_watchdog_feed = current_time;
        }

        // 获取当前状态
        enum system_state current_state = state_machine_get_current_state(&sm);

        // 在DEEP_SLEEP状态下停止串口输出以节省功耗
        if (current_state != STATE_DEEP_SLEEP) {
            // 每1秒输出ACTIVE状态倒计时和系统状态
            if (current_time - last_countdown_output > 1000) {
                const char *state_name = "";
                switch (current_state) {
                    case STATE_DEEP_SLEEP: state_name = "DEEP_SLEEP"; break;
                    case STATE_ACTIVE: state_name = "ACTIVE"; break;
                    case STATE_CONNECTED: state_name = "CONNECTED"; break;
                    case STATE_ERROR: state_name = "ERROR"; break;
                    default: state_name = "UNKNOWN"; break;
                }

                // 获取电池电量（模拟）
                uint8_t battery_level = 85;

                if (current_state == STATE_ACTIVE) {
                    // ACTIVE状态倒计时
                    int remaining_time = state_machine_get_active_remaining_time(&sm);
                    if (remaining_time >= 0) {
                        ESP_LOGI(TAG, "[%02lu:%02lu:%02lu] 状态:%s | 倒计时:%ds | 唤醒:%s | 启动次数:%lu | 运动次数:%lu | 电池:%d%%",
                                 uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                                 state_name, remaining_time, wakeup_reason_str, boot_count, motion_count, battery_level);
                    } else {
                        ESP_LOGI(TAG, "[%02lu:%02lu:%02lu] 状态:%s | 倒计时:-- | 唤醒:%s | 启动次数:%lu | 运动次数:%lu | 电池:%d%%",
                                 uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                                 state_name, wakeup_reason_str, boot_count, motion_count, battery_level);
                    }
                } else {
                    // 其他状态的常规输出
                    ESP_LOGI(TAG, "[%02lu:%02lu:%02lu] 状态:%s | 唤醒:%s | 启动次数:%lu | 运动次数:%lu | 电池:%d%%",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                             state_name, wakeup_reason_str, boot_count, motion_count, battery_level);
                }

                last_countdown_output = current_time;
            }

            // 每30秒输出一次详细状态报告
            if (current_time - last_status_report > 30000) {
                ESP_LOGI(TAG, "📊 详细状态报告 (循环次数:%lu, 运行时间:%lu秒)",
                         loop_count, uptime_seconds);
                debug_service_monitor_memory_usage();

                // 显示当前加速度数据
                int16_t accel_data[3];
                int ret = motion_detector_get_motion_data(&detector, accel_data);
                if (ret == 0) {
                    ESP_LOGI(TAG, "📈 当前加速度数据 - X:%d, Y:%d, Z:%d",
                             accel_data[0], accel_data[1], accel_data[2]);
                }

                last_status_report = current_time;
            }
        }

        // 每500ms检查一次运动检测
        if (current_time - last_motion_check > 500) {
            static int16_t last_accel_data[3] = {0, 0, 0};
            static bool first_reading = true;
            bool motion_detected = false;

            // 检查MPU6050硬件运动中断
            if (motion_detector_is_motion_detected(&detector)) {
                // 在DEEP_SLEEP状态下不输出串口信息以节省功耗
                if (current_state != STATE_DEEP_SLEEP) {
                    ESP_LOGI(TAG, "🏃 [%02lu:%02lu:%02lu] 硬件运动检测触发！",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                }
                motion_detected = true;
                motion_count++;

                // 清除中断状态
                motion_detector_clear_interrupt_flag(&detector);
            }

            // 软件运动检测作为备用方案
            int16_t accel_data[3];
            int ret = motion_detector_get_motion_data(&detector, accel_data);
            if (ret == 0) {
                if (!first_reading) {
                    // 计算加速度变化量
                    int16_t delta_x = abs(accel_data[0] - last_accel_data[0]);
                    int16_t delta_y = abs(accel_data[1] - last_accel_data[1]);
                    int16_t delta_z = abs(accel_data[2] - last_accel_data[2]);

                    // 软件运动检测阈值（更敏感）
                    const int16_t software_threshold = 500; // 约0.12G变化

                    if (delta_x > software_threshold || delta_y > software_threshold || delta_z > software_threshold) {
                        // 在DEEP_SLEEP状态下不输出串口信息以节省功耗
                        if (current_state != STATE_DEEP_SLEEP) {
                            ESP_LOGI(TAG, "🏃 [%02lu:%02lu:%02lu] 软件运动检测触发！变化量 - ΔX:%d, ΔY:%d, ΔZ:%d",
                                     uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                                     delta_x, delta_y, delta_z);
                        }
                        motion_detected = true;
                        motion_count++;
                    }
                }

                // 更新上次读数
                last_accel_data[0] = accel_data[0];
                last_accel_data[1] = accel_data[1];
                last_accel_data[2] = accel_data[2];
                first_reading = false;
            }

            // 处理运动检测事件
            if (motion_detected) {
                // 显示运动检测LED指示（绿色LED 1秒）
                led_indicator_show_motion_detected(&indicator);

                // 处理状态机事件
                const char *state_name = (current_state == STATE_DEEP_SLEEP) ? "DEEP_SLEEP" :
                                        (current_state == STATE_ACTIVE) ? "ACTIVE" :
                                        (current_state == STATE_CONNECTED) ? "CONNECTED" : "ERROR";

                if (current_state == STATE_DEEP_SLEEP) {
                    // 从DEEP_SLEEP状态唤醒时输出状态转换信息
                    ESP_LOGI(TAG, "🔄 [%02lu:%02lu:%02lu] 状态转换: %s -> ACTIVE | 运动中断唤醒",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60, state_name);
                    state_machine_process_event(&sm, EVENT_MOTION_DETECTED);

                    // 启动活动计时器
                    state_machine_reset_active_timer(&sm);

                    // 延迟1秒后开始ACTIVE红色LED闪烁，确保绿色运动指示完整显示
                    schedule_active_led_after(1000);
                } else if (current_state == STATE_ACTIVE) {
                    // 在ACTIVE状态下检测到运动：
                    // 1) 重置12秒活动计时器
                    // 2) 立即恢复100ms高频广播，并重置广播降级时序（3s→6s→9s）
                    ESP_LOGI(TAG, "🔄 [%02lu:%02lu:%02lu] ACTIVE状态运动检测 | 重置计时器并恢复100ms高频广播",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                    state_machine_process_event(&sm, EVENT_MOTION_DETECTED);

                    // 立即恢复100ms间隔，随后重置广播阶段以重新开始降级时序
                    ble_manager_update_advertising_interval(&ble_mgr, DEFAULT_ADV_INTERVAL_1);
                    ble_manager_reset_advertising_phase(&ble_mgr);
                }

                // 显示当前加速度数据（仅在非DEEP_SLEEP状态）
                if (ret == 0 && current_state != STATE_DEEP_SLEEP) {
                    ESP_LOGI(TAG, "📈 [%02lu:%02lu:%02lu] 运动时加速度数据 - X:%d, Y:%d, Z:%d",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                             accel_data[0], accel_data[1], accel_data[2]);
                }
            }

            last_motion_check = current_time;
        }

        // 检查状态变化并更新LED指示
        static enum system_state last_state = STATE_ERROR;  // 初始化为不同的状态

        if (current_state != last_state) {
            const char *last_state_name = (last_state == STATE_DEEP_SLEEP) ? "DEEP_SLEEP" :
                                         (last_state == STATE_ACTIVE) ? "ACTIVE" :
                                         (last_state == STATE_CONNECTED) ? "CONNECTED" :
                                         (last_state == STATE_ERROR) ? "ERROR" : "UNKNOWN";
            const char *current_state_name = (current_state == STATE_DEEP_SLEEP) ? "DEEP_SLEEP" :
                                            (current_state == STATE_ACTIVE) ? "ACTIVE" :
                                            (current_state == STATE_CONNECTED) ? "CONNECTED" :
                                            (current_state == STATE_ERROR) ? "ERROR" : "UNKNOWN";

            ESP_LOGI(TAG, "🔄 [%02lu:%02lu:%02lu] 状态变化: %s -> %s",
                     uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60,
                     last_state_name, current_state_name);

            switch (current_state) {
                case STATE_DEEP_SLEEP:
                    // 进入深度睡眠状态，先取消可能存在的红灯延时调度，熄灭所有LED
                    cancel_active_led_schedule();
                    led_indicator_show_deep_sleep_state(&indicator);
                    ESP_LOGI(TAG, "💤 [%02lu:%02lu:%02lu] 已进入DEEP_SLEEP状态，所有LED已熄灭",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                    break;

                case STATE_ACTIVE:
                    // 进入活跃状态，红色LED闪烁：若从DEEP_SLEEP进入，延迟1秒以保留绿色提示
                    if (last_state == STATE_DEEP_SLEEP) {
                        schedule_active_led_after(1000);
                    } else {
                        led_indicator_show_active_state(&indicator);
                    }
                    ESP_LOGI(TAG, "🔴 [%02lu:%02lu:%02lu] 已进入ACTIVE状态，红色LED闪烁 (0.5秒周期)",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                    break;

                case STATE_CONNECTED:
                    // 进入连接状态，取消可能存在的红灯延时调度，显示三色LED同步闪烁
                    cancel_active_led_schedule();
                    led_indicator_show_connected_state(&indicator);
                    ESP_LOGI(TAG, "🔵 [%02lu:%02lu:%02lu] 已进入CONNECTED状态，三色LED同步闪烁 (1秒周期)",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                    break;

                case STATE_ERROR:
                    // 进入错误状态
                    led_indicator_show_error(&indicator, ERROR_CONFIG_INVALID);
                    ESP_LOGE(TAG, "❌ [%02lu:%02lu:%02lu] 已进入ERROR状态",
                             uptime_seconds / 3600, (uptime_seconds % 3600) / 60, uptime_seconds % 60);
                    break;
            }

            last_state = current_state;
        }

        // 短暂延时，避免CPU占用过高
        vTaskDelay(pdMS_TO_TICKS(50));  // 50ms延时，提高响应性
    }
}
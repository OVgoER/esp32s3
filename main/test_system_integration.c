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
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "SYSTEM_INTEGRATION_TEST";

// 测试用的系统组件实例
static struct i2c_driver test_i2c_drv = {0};
static struct mpu6050_driver test_mpu_drv = {0};
static struct gpio_driver test_gpio_drv = {0};
static struct power_manager test_pm = {0};
static struct motion_detector test_detector = {0};
static struct led_indicator test_indicator = {0};
static struct state_machine test_sm = {0};

// 测试配置
static struct system_config test_config = {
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
 * @brief 测试完整启动流程
 */
static int test_complete_startup_flow(void)
{
    DEBUG_LOGI(TAG, "测试完整启动流程...");
    
    int ret;
    
    // 1. 测试I2C驱动初始化
    ret = i2c_driver_init(&test_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "I2C驱动初始化失败");
        return -1;
    }
    
    // 2. 测试MPU6050驱动初始化
    ret = mpu6050_driver_init(&test_mpu_drv, &test_i2c_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "MPU6050驱动初始化失败");
        return -1;
    }
    
    // 3. 测试GPIO驱动初始化
    ret = gpio_driver_init(&test_gpio_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "GPIO驱动初始化失败");
        return -1;
    }
    
    // 4. 测试LED指示器初始化
    ret = led_indicator_init(&test_indicator, &test_gpio_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "LED指示器初始化失败");
        return -1;
    }
    
    // 5. 测试电源管理器初始化
    ret = power_manager_init(&test_pm);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "电源管理器初始化失败");
        return -1;
    }
    
    // 6. 测试运动检测器初始化
    ret = motion_detector_init(&test_detector, &test_mpu_drv);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "运动检测器初始化失败");
        return -1;
    }
    
    // 7. 测试状态机初始化
    ret = state_machine_init(&test_sm, &test_config);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "状态机初始化失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "完整启动流程测试通过");
    return 0;
}

/**
 * @brief 测试模块间协作
 */
static int test_module_cooperation(void)
{
    DEBUG_LOGI(TAG, "测试模块间协作...");
    
    // 1. 测试运动检测与状态机协作
    DEBUG_LOGI(TAG, "测试运动检测与状态机协作");
    
    // 获取初始状态
    enum system_state initial_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "初始状态: %d", initial_state);
    
    // 模拟运动检测事件
    state_machine_process_event(&test_sm, EVENT_MOTION_DETECTED);
    enum system_state new_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "运动检测后状态: %d", new_state);
    
    // 验证状态转换
    if (initial_state == STATE_DEEP_SLEEP && new_state != STATE_ACTIVE) {
        DEBUG_LOGE(TAG, "状态转换错误：从DEEP_SLEEP应该转换到ACTIVE");
        return -1;
    }
    
    // 2. 测试LED指示与状态机协作
    DEBUG_LOGI(TAG, "测试LED指示与状态机协作");
    
    // 显示不同状态的LED指示
    led_indicator_show_init_success(&test_indicator);
    vTaskDelay(pdMS_TO_TICKS(500));
    
    led_indicator_show_motion_detected(&test_indicator);
    vTaskDelay(pdMS_TO_TICKS(500));
    
    led_indicator_show_active_state(&test_indicator);
    vTaskDelay(pdMS_TO_TICKS(500));
    
    led_indicator_stop_all(&test_indicator);
    
    // 3. 测试运动检测器与MPU6050协作
    DEBUG_LOGI(TAG, "测试运动检测器与MPU6050协作");
    
    // 读取加速度数据
    int16_t accel_data[3];
    int ret = motion_detector_get_motion_data(&test_detector, accel_data);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "读取运动数据失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "加速度数据 - X:%d, Y:%d, Z:%d", 
               accel_data[0], accel_data[1], accel_data[2]);
    
    // 4. 测试配置参数应用
    DEBUG_LOGI(TAG, "测试配置参数应用");
    
    // 配置运动检测参数
    ret = motion_detector_configure_parameters(&test_detector, 
        test_config.deep_sleep_threshold, test_config.motion_duration);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "配置运动检测参数失败");
        return -1;
    }
    
    DEBUG_LOGI(TAG, "模块间协作测试通过");
    return 0;
}

/**
 * @brief 测试端到端功能
 */
static int test_end_to_end_functionality(void)
{
    DEBUG_LOGI(TAG, "测试端到端功能...");
    
    // 1. 模拟完整的运动检测流程
    DEBUG_LOGI(TAG, "模拟完整的运动检测流程");
    
    // 启用运动检测中断
    int ret = motion_detector_enable_interrupt(&test_detector);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "启用运动检测中断失败");
        return -1;
    }
    
    // 配置深度睡眠阈值
    ret = motion_detector_configure_parameters(&test_detector, 
        test_config.deep_sleep_threshold, test_config.motion_duration);
    if (ret != 0) {
        DEBUG_LOGE(TAG, "配置深度睡眠阈值失败");
        return -1;
    }
    
    // 2. 模拟状态机完整流程
    DEBUG_LOGI(TAG, "模拟状态机完整流程");
    
    // 从DEEP_SLEEP开始
    enum system_state current_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "当前状态: %d", current_state);
    
    // 模拟运动检测事件 -> ACTIVE状态
    state_machine_process_event(&test_sm, EVENT_MOTION_DETECTED);
    current_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "运动检测后状态: %d", current_state);
    
    // 显示活跃状态LED
    led_indicator_show_active_state(&test_indicator);
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 模拟BLE连接事件 -> CONNECTED状态
    state_machine_process_event(&test_sm, EVENT_BLE_CONNECTED);
    current_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "BLE连接后状态: %d", current_state);
    
    // 显示连接状态LED
    led_indicator_show_connected_state(&test_indicator);
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // 模拟BLE断开事件 -> ACTIVE状态
    state_machine_process_event(&test_sm, EVENT_BLE_DISCONNECTED);
    current_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "BLE断开后状态: %d", current_state);
    
    // 模拟超时事件 -> DEEP_SLEEP状态
    // 注意：这里需要多次调用超时事件来模拟12秒超时
    for (int i = 0; i < 5; i++) {
        state_machine_process_event(&test_sm, EVENT_TIMEOUT);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    current_state = state_machine_get_current_state(&test_sm);
    DEBUG_LOGI(TAG, "超时后状态: %d", current_state);
    
    // 停止LED指示
    led_indicator_stop_all(&test_indicator);
    
    // 3. 测试错误处理流程
    DEBUG_LOGI(TAG, "测试错误处理流程");
    
    struct error_handler *error_hdl = error_handler_get_instance();
    if (error_hdl) {
        // 模拟可恢复错误
        ret = error_handler_handle_error(error_hdl, ERROR_I2C_INIT_FAILED);
        if (ret != 0) {
            DEBUG_LOGI(TAG, "可恢复错误处理正常");
        }
        
        // 模拟不可恢复错误
        ret = error_handler_handle_error(error_hdl, ERROR_MPU6050_NOT_FOUND);
        if (ret != 0) {
            DEBUG_LOGI(TAG, "不可恢复错误处理正常");
        }
    }
    
    DEBUG_LOGI(TAG, "端到端功能测试通过");
    return 0;
}

/**
 * @brief 测试系统性能
 */
static int test_system_performance(void)
{
    DEBUG_LOGI(TAG, "测试系统性能...");
    
    // 1. 测试内存使用
    size_t free_heap_before = esp_get_free_heap_size();
    DEBUG_LOGI(TAG, "测试前空闲堆内存: %d字节", free_heap_before);
    
    // 执行一些操作
    for (int i = 0; i < 100; i++) {
        int16_t accel_data[3];
        motion_detector_get_motion_data(&test_detector, accel_data);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    
    size_t free_heap_after = esp_get_free_heap_size();
    DEBUG_LOGI(TAG, "测试后空闲堆内存: %d字节", free_heap_after);
    
    // 检查内存泄漏
    if (free_heap_after < free_heap_before - 1024) {  // 允许1KB的差异
        DEBUG_LOGW(TAG, "可能存在内存泄漏: %d字节", 
                   free_heap_before - free_heap_after);
    } else {
        DEBUG_LOGI(TAG, "内存使用正常");
    }
    
    // 2. 测试响应时间
    DEBUG_LOGI(TAG, "测试响应时间");
    
    uint64_t start_time = esp_timer_get_time();
    
    // 测试运动检测响应时间
    for (int i = 0; i < 10; i++) {
        motion_detector_is_motion_detected(&test_detector);
    }
    
    uint64_t end_time = esp_timer_get_time();
    uint32_t response_time = (end_time - start_time) / 10;  // 平均时间
    
    DEBUG_LOGI(TAG, "运动检测平均响应时间: %lu微秒", response_time);
    
    if (response_time > 1000) {  // 超过1毫秒
        DEBUG_LOGW(TAG, "响应时间较长");
    } else {
        DEBUG_LOGI(TAG, "响应时间正常");
    }
    
    // 3. 测试系统健康状态
    struct debug_service *debug_svc = debug_service_get_instance();
    if (debug_svc) {
        int health_score = debug_service_comprehensive_health_check();
        DEBUG_LOGI(TAG, "系统健康评分: %d/100", health_score);
        
        if (health_score < 70) {
            DEBUG_LOGW(TAG, "系统健康状态不佳");
            return -1;
        }
    }
    
    DEBUG_LOGI(TAG, "系统性能测试通过");
    return 0;
}

/**
 * @brief 测试系统稳定性
 */
static int test_system_stability(void)
{
    DEBUG_LOGI(TAG, "测试系统稳定性...");
    
    // 1. 压力测试
    DEBUG_LOGI(TAG, "执行压力测试");
    
    for (int i = 0; i < 1000; i++) {
        // 快速状态切换
        state_machine_process_event(&test_sm, EVENT_MOTION_DETECTED);
        state_machine_process_event(&test_sm, EVENT_TIMEOUT);
        
        // 快速LED切换
        led_indicator_show_motion_detected(&test_indicator);
        led_indicator_stop_all(&test_indicator);
        
        // 读取传感器数据
        int16_t accel_data[3];
        motion_detector_get_motion_data(&test_detector, accel_data);
        
        // 每100次循环检查一次系统状态
        if (i % 100 == 0) {
            DEBUG_LOGD(TAG, "压力测试进度: %d/1000", i);
            
            // 检查内存
            size_t free_heap = esp_get_free_heap_size();
            if (free_heap < 10240) {  // 少于10KB
                DEBUG_LOGE(TAG, "内存不足: %d字节", free_heap);
                return -1;
            }
            
            // 喂狗
            debug_service_feed_watchdog();
        }
        
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    DEBUG_LOGI(TAG, "压力测试完成");
    
    // 2. 异常恢复测试
    DEBUG_LOGI(TAG, "测试异常恢复");
    
    struct error_handler *error_hdl = error_handler_get_instance();
    if (error_hdl) {
        // 清除错误历史
        error_handler_clear_error_history(error_hdl);
        
        // 模拟多个错误
        for (int i = 0; i < 5; i++) {
            error_handler_handle_error(error_hdl, ERROR_I2C_INIT_FAILED);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        
        // 检查错误统计
        uint32_t error_count;
        error_handler_get_error_statistics(error_hdl, ERROR_I2C_INIT_FAILED, &error_count);
        DEBUG_LOGI(TAG, "I2C错误统计: %lu次", error_count);
        
        if (error_count != 5) {
            DEBUG_LOGE(TAG, "错误统计不正确");
            return -1;
        }
    }
    
    DEBUG_LOGI(TAG, "系统稳定性测试通过");
    return 0;
}

/**
 * @brief 运行系统集成测试
 */
int run_system_integration_tests(void)
{
    DEBUG_LOGI(TAG, "=== 开始系统集成测试 ===");
    
    int failed_tests = 0;
    int total_tests = 0;
    
    // 1. 测试完整启动流程
    total_tests++;
    if (test_complete_startup_flow() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 完整启动流程测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 完整启动流程测试通过");
    }
    
    // 2. 测试模块间协作
    total_tests++;
    if (test_module_cooperation() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 模块间协作测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 模块间协作测试通过");
    }
    
    // 3. 测试端到端功能
    total_tests++;
    if (test_end_to_end_functionality() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 端到端功能测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 端到端功能测试通过");
    }
    
    // 4. 测试系统性能
    total_tests++;
    if (test_system_performance() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 系统性能测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 系统性能测试通过");
    }
    
    // 5. 测试系统稳定性
    total_tests++;
    if (test_system_stability() != 0) {
        failed_tests++;
        DEBUG_LOGE(TAG, "❌ 系统稳定性测试失败");
    } else {
        DEBUG_LOGI(TAG, "✅ 系统稳定性测试通过");
    }
    
    // 测试结果汇总
    DEBUG_LOGI(TAG, "=== 系统集成测试完成 ===");
    DEBUG_LOGI(TAG, "总测试数: %d", total_tests);
    DEBUG_LOGI(TAG, "通过测试: %d", total_tests - failed_tests);
    DEBUG_LOGI(TAG, "失败测试: %d", failed_tests);
    DEBUG_LOGI(TAG, "通过率: %.1f%%", (float)(total_tests - failed_tests) / total_tests * 100.0f);
    
    if (failed_tests == 0) {
        DEBUG_LOGI(TAG, "🎉 所有系统集成测试通过！");
    } else {
        DEBUG_LOGE(TAG, "❌ %d个系统集成测试失败！", failed_tests);
    }
    
    return failed_tests;
}
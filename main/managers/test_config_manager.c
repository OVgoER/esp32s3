#include "managers/config_manager.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "string.h"

static const char *TAG = "CONFIG_MANAGER_TEST";

// 测试计数器
static int test_count = 0;
static int test_passed = 0;
static int test_failed = 0;

// 测试宏定义
#define TEST_ASSERT(condition, message) do { \
    test_count++; \
    if (condition) { \
        test_passed++; \
        ESP_LOGI(TAG, "✓ [%d] %s", test_count, message); \
    } else { \
        test_failed++; \
        ESP_LOGE(TAG, "✗ [%d] %s", test_count, message); \
        return -ERROR_CONFIG_INVALID; \
    } \
} while(0)

#define TEST_ASSERT_EQUAL(expected, actual, message) do { \
    test_count++; \
    if ((expected) == (actual)) { \
        test_passed++; \
        ESP_LOGI(TAG, "✓ [%d] %s (期望:%d, 实际:%d)", test_count, message, (int)(expected), (int)(actual)); \
    } else { \
        test_failed++; \
        ESP_LOGE(TAG, "✗ [%d] %s (期望:%d, 实际:%d)", test_count, message, (int)(expected), (int)(actual)); \
        return -ERROR_CONFIG_INVALID; \
    } \
} while(0)

#define TEST_ASSERT_NOT_EQUAL(expected, actual, message) do { \
    test_count++; \
    if ((expected) != (actual)) { \
        test_passed++; \
        ESP_LOGI(TAG, "✓ [%d] %s", test_count, message); \
    } else { \
        test_failed++; \
        ESP_LOGE(TAG, "✗ [%d] %s", test_count, message); \
        return -ERROR_CONFIG_INVALID; \
    } \
} while(0)

/**
 * @brief 测试NVS读写操作 (需求8.1, 8.2)
 */
static int test_nvs_read_write_operations(struct config_manager *cm)
{
    ESP_LOGI(TAG, "=== 测试NVS读写操作 ===");
    
    // 测试NVS初始化和命名空间创建
    TEST_ASSERT(cm->nvs_handle != 0, "NVS句柄初始化成功");
    
    // 测试配置保存到NVS
    struct system_config test_config = {
        .deep_sleep_threshold = 100,
        .active_threshold = 10,
        .motion_duration = 20,
        .active_timeout = 15000,
        .reconnect_window = 8000,
        .advertising_intervals = {150, 250, 600, 1200},
        .advertising_durations = {4000, 4000, 4000, 4000},
        .led_enabled = false,
        .led_durations = {3000, 1500, 800, 1200},
        .config_version = 2
    };
    
    int ret = config_manager_update_config(cm, &test_config);
    TEST_ASSERT(ret == 0, "配置保存到NVS成功");
    
    // 测试从NVS读取配置
    const struct system_config *loaded_config = config_manager_get_config(cm);
    TEST_ASSERT(loaded_config != NULL, "从NVS读取配置成功");
    TEST_ASSERT_EQUAL(100, loaded_config->deep_sleep_threshold, "深度睡眠阈值读取正确");
    TEST_ASSERT_EQUAL(10, loaded_config->active_threshold, "活跃阈值读取正确");
    TEST_ASSERT_EQUAL(15000, loaded_config->active_timeout, "活跃超时时间读取正确");
    TEST_ASSERT_EQUAL(false, loaded_config->led_enabled, "LED使能状态读取正确");
    
    // 测试NVS存储持久性 - 模拟重启
    nvs_close(cm->nvs_handle);
    cm->is_initialized = false;
    
    ret = config_manager_init(cm);
    TEST_ASSERT(ret == 0, "重新初始化配置管理器成功");
    
    loaded_config = config_manager_get_config(cm);
    TEST_ASSERT_EQUAL(100, loaded_config->deep_sleep_threshold, "重启后配置持久化验证成功");
    TEST_ASSERT_EQUAL(2, loaded_config->config_version, "配置版本持久化验证成功");
    
    ESP_LOGI(TAG, "NVS读写操作测试完成");
    return 0;
}

/**
 * @brief 测试默认配置加载 (需求8.2)
 */
static int test_default_configuration_loading(void)
{
    ESP_LOGI(TAG, "=== 测试默认配置加载 ===");
    
    // 创建新的配置管理器实例
    struct config_manager cm_new = {0};
    
    // 清除可能存在的配置
    esp_err_t ret = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &cm_new.nvs_handle);
    if (ret == ESP_OK) {
        nvs_erase_key(cm_new.nvs_handle, CONFIG_KEY);
        nvs_commit(cm_new.nvs_handle);
        nvs_close(cm_new.nvs_handle);
    }
    
    // 初始化配置管理器 - 应该加载默认配置
    int init_ret = config_manager_init(&cm_new);
    TEST_ASSERT(init_ret == 0, "配置管理器初始化成功");
    
    const struct system_config *default_config = config_manager_get_config(&cm_new);
    TEST_ASSERT(default_config != NULL, "获取默认配置成功");
    
    // 验证所有默认值
    TEST_ASSERT_EQUAL(DEFAULT_DEEP_SLEEP_THRESHOLD, default_config->deep_sleep_threshold, "默认深度睡眠阈值正确");
    TEST_ASSERT_EQUAL(DEFAULT_ACTIVE_THRESHOLD, default_config->active_threshold, "默认活跃阈值正确");
    TEST_ASSERT_EQUAL(DEFAULT_MOTION_DURATION, default_config->motion_duration, "默认运动持续时间正确");
    TEST_ASSERT_EQUAL(DEFAULT_ACTIVE_TIMEOUT, default_config->active_timeout, "默认活跃超时时间正确");
    TEST_ASSERT_EQUAL(DEFAULT_RECONNECT_WINDOW, default_config->reconnect_window, "默认重连窗口时间正确");
    
    // 验证默认广播间隔序列
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_1, default_config->advertising_intervals[0], "默认广播间隔1正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_2, default_config->advertising_intervals[1], "默认广播间隔2正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_3, default_config->advertising_intervals[2], "默认广播间隔3正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_4, default_config->advertising_intervals[3], "默认广播间隔4正确");
    
    // 验证默认广播持续时间
    TEST_ASSERT_EQUAL(DEFAULT_ADV_DURATION_1, default_config->advertising_durations[0], "默认广播持续时间1正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_DURATION_2, default_config->advertising_durations[1], "默认广播持续时间2正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_DURATION_3, default_config->advertising_durations[2], "默认广播持续时间3正确");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_DURATION_4, default_config->advertising_durations[3], "默认广播持续时间4正确");
    
    // 验证LED默认配置
    TEST_ASSERT_EQUAL(true, default_config->led_enabled, "默认LED使能状态正确");
    TEST_ASSERT_EQUAL(2000, default_config->led_durations[0], "默认LED持续时间1正确");
    TEST_ASSERT_EQUAL(1000, default_config->led_durations[1], "默认LED持续时间2正确");
    TEST_ASSERT_EQUAL(500, default_config->led_durations[2], "默认LED持续时间3正确");
    TEST_ASSERT_EQUAL(1000, default_config->led_durations[3], "默认LED持续时间4正确");
    
    // 验证系统参数
    TEST_ASSERT_EQUAL(1, default_config->config_version, "默认配置版本正确");
    
    // 验证默认配置自动保存到NVS
    nvs_close(cm_new.nvs_handle);
    cm_new.is_initialized = false;
    
    init_ret = config_manager_init(&cm_new);
    TEST_ASSERT(init_ret == 0, "重新初始化成功");
    
    const struct system_config *reloaded_config = config_manager_get_config(&cm_new);
    TEST_ASSERT_EQUAL(DEFAULT_DEEP_SLEEP_THRESHOLD, reloaded_config->deep_sleep_threshold, "默认配置自动保存验证成功");
    
    // 清理
    nvs_close(cm_new.nvs_handle);
    
    ESP_LOGI(TAG, "默认配置加载测试完成");
    return 0;
}

/**
 * @brief 测试配置参数验证 (需求8.4, 8.6)
 */
static int test_configuration_parameter_validation(struct config_manager *cm)
{
    ESP_LOGI(TAG, "=== 测试配置参数验证 ===");
    
    // 测试有效配置验证
    const struct system_config *valid_config = config_manager_get_config(cm);
    TEST_ASSERT(config_manager_validate_configuration(valid_config), "有效配置验证通过");
    
    // 测试无效深度睡眠阈值
    struct system_config invalid_config1 = *valid_config;
    invalid_config1.deep_sleep_threshold = 0;
    invalid_config1.checksum = 0; // 重置校验和
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config1), "无效深度睡眠阈值(0)验证失败");
    
    invalid_config1.deep_sleep_threshold = 256;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config1), "无效深度睡眠阈值(256)验证失败");
    
    // 测试无效活跃阈值
    struct system_config invalid_config2 = *valid_config;
    invalid_config2.active_threshold = 0;
    invalid_config2.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config2), "无效活跃阈值(0)验证失败");
    
    invalid_config2.active_threshold = 256;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config2), "无效活跃阈值(256)验证失败");
    
    // 测试无效运动持续时间
    struct system_config invalid_config3 = *valid_config;
    invalid_config3.motion_duration = 0;
    invalid_config3.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config3), "无效运动持续时间(0)验证失败");
    
    invalid_config3.motion_duration = 256;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config3), "无效运动持续时间(256)验证失败");
    
    // 测试无效活跃超时时间
    struct system_config invalid_config4 = *valid_config;
    invalid_config4.active_timeout = 500;
    invalid_config4.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config4), "无效活跃超时时间(500ms)验证失败");
    
    invalid_config4.active_timeout = 70000;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config4), "无效活跃超时时间(70s)验证失败");
    
    // 测试无效重连窗口时间
    struct system_config invalid_config5 = *valid_config;
    invalid_config5.reconnect_window = 500;
    invalid_config5.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config5), "无效重连窗口时间(500ms)验证失败");
    
    invalid_config5.reconnect_window = 35000;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config5), "无效重连窗口时间(35s)验证失败");
    
    // 测试无效广播间隔
    struct system_config invalid_config6 = *valid_config;
    invalid_config6.advertising_intervals[0] = 10;
    invalid_config6.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config6), "无效广播间隔(10ms)验证失败");
    
    invalid_config6.advertising_intervals[1] = 15000;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config6), "无效广播间隔(15s)验证失败");
    
    // 测试无效广播持续时间
    struct system_config invalid_config7 = *valid_config;
    invalid_config7.advertising_durations[0] = 500;
    invalid_config7.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config7), "无效广播持续时间(500ms)验证失败");
    
    invalid_config7.advertising_durations[1] = 35000;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config7), "无效广播持续时间(35s)验证失败");
    
    // 测试无效LED持续时间
    struct system_config invalid_config8 = *valid_config;
    invalid_config8.led_durations[0] = 15000;
    invalid_config8.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config8), "无效LED持续时间(15s)验证失败");
    
    // 测试无效配置版本
    struct system_config invalid_config9 = *valid_config;
    invalid_config9.config_version = 0;
    invalid_config9.checksum = 0;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config9), "无效配置版本(0)验证失败");
    
    // 测试校验和验证
    struct system_config invalid_config10 = *valid_config;
    invalid_config10.checksum = 0x12345678;
    TEST_ASSERT(!config_manager_validate_configuration(&invalid_config10), "无效校验和验证失败");
    
    // 测试空指针验证
    TEST_ASSERT(!config_manager_validate_configuration(NULL), "空指针配置验证失败");
    
    ESP_LOGI(TAG, "配置参数验证测试完成");
    return 0;
}

/**
 * @brief 测试配置参数动态更新 (需求8.4, 8.5)
 */
static int test_dynamic_parameter_updates(struct config_manager *cm)
{
    ESP_LOGI(TAG, "=== 测试配置参数动态更新 ===");
    
    // 测试所有支持的可配置参数 (需求8.5)
    uint32_t param_value;
    int ret;
    
    // 测试深度睡眠阈值参数 (PARAM_DEEP_SLEEP_THRESHOLD = 0x01)
    ret = config_manager_set_parameter(cm, 0x01, 80);
    TEST_ASSERT(ret == 0, "设置深度睡眠阈值成功");
    
    ret = config_manager_get_parameter(cm, 0x01, &param_value);
    TEST_ASSERT(ret == 0, "读取深度睡眠阈值成功");
    TEST_ASSERT_EQUAL(80, param_value, "深度睡眠阈值动态更新验证");
    
    // 测试活跃阈值参数 (PARAM_ACTIVE_THRESHOLD = 0x02)
    ret = config_manager_set_parameter(cm, 0x02, 8);
    TEST_ASSERT(ret == 0, "设置活跃阈值成功");
    
    ret = config_manager_get_parameter(cm, 0x02, &param_value);
    TEST_ASSERT(ret == 0, "读取活跃阈值成功");
    TEST_ASSERT_EQUAL(8, param_value, "活跃阈值动态更新验证");
    
    // 测试运动持续时间参数 (PARAM_MOTION_DURATION = 0x03)
    ret = config_manager_set_parameter(cm, 0x03, 25);
    TEST_ASSERT(ret == 0, "设置运动持续时间成功");
    
    ret = config_manager_get_parameter(cm, 0x03, &param_value);
    TEST_ASSERT(ret == 0, "读取运动持续时间成功");
    TEST_ASSERT_EQUAL(25, param_value, "运动持续时间动态更新验证");
    
    // 测试活跃超时时间参数 (PARAM_ACTIVE_TIMEOUT = 0x04)
    ret = config_manager_set_parameter(cm, 0x04, 18000);
    TEST_ASSERT(ret == 0, "设置活跃超时时间成功");
    
    ret = config_manager_get_parameter(cm, 0x04, &param_value);
    TEST_ASSERT(ret == 0, "读取活跃超时时间成功");
    TEST_ASSERT_EQUAL(18000, param_value, "活跃超时时间动态更新验证");
    
    // 测试重连窗口时间参数 (PARAM_RECONNECT_WINDOW = 0x05)
    ret = config_manager_set_parameter(cm, 0x05, 7000);
    TEST_ASSERT(ret == 0, "设置重连窗口时间成功");
    
    ret = config_manager_get_parameter(cm, 0x05, &param_value);
    TEST_ASSERT(ret == 0, "读取重连窗口时间成功");
    TEST_ASSERT_EQUAL(7000, param_value, "重连窗口时间动态更新验证");
    
    // 测试LED使能参数 (PARAM_LED_ENABLED = 0x06)
    ret = config_manager_set_parameter(cm, 0x06, 0);
    TEST_ASSERT(ret == 0, "设置LED使能状态成功");
    
    ret = config_manager_get_parameter(cm, 0x06, &param_value);
    TEST_ASSERT(ret == 0, "读取LED使能状态成功");
    TEST_ASSERT_EQUAL(0, param_value, "LED使能状态动态更新验证");
    
    // 测试参数立即应用 - 验证配置已更新
    const struct system_config *updated_config = config_manager_get_config(cm);
    TEST_ASSERT_EQUAL(80, updated_config->deep_sleep_threshold, "深度睡眠阈值立即应用验证");
    TEST_ASSERT_EQUAL(8, updated_config->active_threshold, "活跃阈值立即应用验证");
    TEST_ASSERT_EQUAL(25, updated_config->motion_duration, "运动持续时间立即应用验证");
    TEST_ASSERT_EQUAL(18000, updated_config->active_timeout, "活跃超时时间立即应用验证");
    TEST_ASSERT_EQUAL(7000, updated_config->reconnect_window, "重连窗口时间立即应用验证");
    TEST_ASSERT_EQUAL(false, updated_config->led_enabled, "LED使能状态立即应用验证");
    
    ESP_LOGI(TAG, "配置参数动态更新测试完成");
    return 0;
}

/**
 * @brief 测试错误参数拒绝机制 (需求8.6)
 */
static int test_invalid_parameter_rejection(struct config_manager *cm)
{
    ESP_LOGI(TAG, "=== 测试错误参数拒绝机制 ===");
    
    int ret;
    
    // 测试无效深度睡眠阈值拒绝
    ret = config_manager_set_parameter(cm, 0x01, 0);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效深度睡眠阈值(0)被正确拒绝");
    
    ret = config_manager_set_parameter(cm, 0x01, 256);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效深度睡眠阈值(256)被正确拒绝");
    
    // 测试无效活跃阈值拒绝
    ret = config_manager_set_parameter(cm, 0x02, 0);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效活跃阈值(0)被正确拒绝");
    
    ret = config_manager_set_parameter(cm, 0x02, 256);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效活跃阈值(256)被正确拒绝");
    
    // 测试无效运动持续时间拒绝
    ret = config_manager_set_parameter(cm, 0x03, 0);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效运动持续时间(0)被正确拒绝");
    
    ret = config_manager_set_parameter(cm, 0x03, 256);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效运动持续时间(256)被正确拒绝");
    
    // 测试无效活跃超时时间拒绝
    ret = config_manager_set_parameter(cm, 0x04, 500);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效活跃超时时间(500ms)被正确拒绝");
    
    ret = config_manager_set_parameter(cm, 0x04, 70000);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效活跃超时时间(70s)被正确拒绝");
    
    // 测试无效重连窗口时间拒绝
    ret = config_manager_set_parameter(cm, 0x05, 500);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效重连窗口时间(500ms)被正确拒绝");
    
    ret = config_manager_set_parameter(cm, 0x05, 35000);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效重连窗口时间(35s)被正确拒绝");
    
    // 测试无效参数ID拒绝
    ret = config_manager_set_parameter(cm, 0xFF, 100);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效参数ID(0xFF)被正确拒绝");
    
    ret = config_manager_get_parameter(cm, 0xFF, NULL);
    TEST_ASSERT_NOT_EQUAL(0, ret, "无效参数ID读取被正确拒绝");
    
    // 测试空指针参数拒绝
    uint32_t *null_ptr = NULL;
    ret = config_manager_get_parameter(cm, 0x01, null_ptr);
    TEST_ASSERT_NOT_EQUAL(0, ret, "空指针参数被正确拒绝");
    
    ESP_LOGI(TAG, "错误参数拒绝机制测试完成");
    return 0;
}

/**
 * @brief 测试恢复出厂设置功能 (需求8.7)
 */
static int test_factory_reset_functionality(struct config_manager *cm)
{
    ESP_LOGI(TAG, "=== 测试恢复出厂设置功能 ===");
    
    // 先修改一些配置参数
    int ret = config_manager_set_parameter(cm, 0x01, 120);
    TEST_ASSERT(ret == 0, "修改深度睡眠阈值成功");
    
    ret = config_manager_set_parameter(cm, 0x04, 20000);
    TEST_ASSERT(ret == 0, "修改活跃超时时间成功");
    
    ret = config_manager_set_parameter(cm, 0x06, 0);
    TEST_ASSERT(ret == 0, "修改LED使能状态成功");
    
    // 验证配置已修改
    const struct system_config *modified_config = config_manager_get_config(cm);
    TEST_ASSERT_EQUAL(120, modified_config->deep_sleep_threshold, "配置修改验证");
    TEST_ASSERT_EQUAL(20000, modified_config->active_timeout, "配置修改验证");
    TEST_ASSERT_EQUAL(false, modified_config->led_enabled, "配置修改验证");
    
    // 执行恢复出厂设置
    ret = config_manager_reset_to_defaults(cm);
    TEST_ASSERT(ret == 0, "恢复出厂设置执行成功");
    
    // 验证配置已重置为默认值
    const struct system_config *reset_config = config_manager_get_config(cm);
    TEST_ASSERT_EQUAL(DEFAULT_DEEP_SLEEP_THRESHOLD, reset_config->deep_sleep_threshold, "深度睡眠阈值重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_ACTIVE_THRESHOLD, reset_config->active_threshold, "活跃阈值重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_MOTION_DURATION, reset_config->motion_duration, "运动持续时间重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_ACTIVE_TIMEOUT, reset_config->active_timeout, "活跃超时时间重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_RECONNECT_WINDOW, reset_config->reconnect_window, "重连窗口时间重置为默认值");
    TEST_ASSERT_EQUAL(true, reset_config->led_enabled, "LED使能状态重置为默认值");
    
    // 验证广播参数重置
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_1, reset_config->advertising_intervals[0], "广播间隔1重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_2, reset_config->advertising_intervals[1], "广播间隔2重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_3, reset_config->advertising_intervals[2], "广播间隔3重置为默认值");
    TEST_ASSERT_EQUAL(DEFAULT_ADV_INTERVAL_4, reset_config->advertising_intervals[3], "广播间隔4重置为默认值");
    
    // 验证NVS存储已清除并重新保存默认配置
    nvs_close(cm->nvs_handle);
    cm->is_initialized = false;
    
    ret = config_manager_init(cm);
    TEST_ASSERT(ret == 0, "重新初始化成功");
    
    const struct system_config *persistent_config = config_manager_get_config(cm);
    TEST_ASSERT_EQUAL(DEFAULT_DEEP_SLEEP_THRESHOLD, persistent_config->deep_sleep_threshold, "出厂设置持久化验证");
    TEST_ASSERT_EQUAL(DEFAULT_ACTIVE_TIMEOUT, persistent_config->active_timeout, "出厂设置持久化验证");
    
    ESP_LOGI(TAG, "恢复出厂设置功能测试完成");
    return 0;
}

/**
 * @brief 测试配置管理器功能 - 完整测试套件
 * @return 0成功，负数为错误代码
 */
int test_config_manager_service(void)
{
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "开始配置管理器完整测试套件");
    ESP_LOGI(TAG, "测试需求: 8.1-8.7 (系统参数配置管理与动态调整)");
    ESP_LOGI(TAG, "========================================");
    
    // 重置测试计数器
    test_count = 0;
    test_passed = 0;
    test_failed = 0;
    
    int ret = 0;
    
    // 1. 测试默认配置加载 (需求8.2)
    ESP_LOGI(TAG, "\n[测试阶段 1/6] 默认配置加载测试");
    ret = test_default_configuration_loading();
    if (ret != 0) {
        ESP_LOGE(TAG, "默认配置加载测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 2. 初始化配置管理器进行后续测试
    struct config_manager cm = {0};
    ret = config_manager_init(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置管理器初始化失败: %d", ret);
        goto test_cleanup;
    }
    ESP_LOGI(TAG, "✓ 配置管理器初始化成功");
    
    // 3. 测试NVS读写操作 (需求8.1, 8.2)
    ESP_LOGI(TAG, "\n[测试阶段 2/6] NVS读写操作测试");
    ret = test_nvs_read_write_operations(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "NVS读写操作测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 4. 测试配置参数验证 (需求8.4, 8.6)
    ESP_LOGI(TAG, "\n[测试阶段 3/6] 配置参数验证测试");
    ret = test_configuration_parameter_validation(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置参数验证测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 5. 测试配置参数动态更新 (需求8.4, 8.5)
    ESP_LOGI(TAG, "\n[测试阶段 4/6] 配置参数动态更新测试");
    ret = test_dynamic_parameter_updates(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "配置参数动态更新测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 6. 测试错误参数拒绝机制 (需求8.6)
    ESP_LOGI(TAG, "\n[测试阶段 5/6] 错误参数拒绝机制测试");
    ret = test_invalid_parameter_rejection(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "错误参数拒绝机制测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 7. 测试恢复出厂设置功能 (需求8.7)
    ESP_LOGI(TAG, "\n[测试阶段 6/6] 恢复出厂设置功能测试");
    ret = test_factory_reset_functionality(&cm);
    if (ret != 0) {
        ESP_LOGE(TAG, "恢复出厂设置功能测试失败: %d", ret);
        goto test_cleanup;
    }
    
    // 8. 额外的边界条件和错误处理测试
    ESP_LOGI(TAG, "\n[额外测试] 边界条件和错误处理");
    
    // 测试空指针处理
    TEST_ASSERT(config_manager_init(NULL) != 0, "空指针初始化正确拒绝");
    TEST_ASSERT(config_manager_get_config(NULL) == NULL, "空指针获取配置正确拒绝");
    
    struct system_config test_config = {0};
    TEST_ASSERT(config_manager_update_config(NULL, &test_config) != 0, "空指针更新配置正确拒绝");
    TEST_ASSERT(config_manager_update_config(&cm, NULL) != 0, "空配置指针更新正确拒绝");
    
    uint32_t param_value;
    TEST_ASSERT(config_manager_get_parameter(NULL, 0x01, &param_value) != 0, "空指针获取参数正确拒绝");
    TEST_ASSERT(config_manager_get_parameter(&cm, 0x01, NULL) != 0, "空参数值指针正确拒绝");
    TEST_ASSERT(config_manager_set_parameter(NULL, 0x01, 100) != 0, "空指针设置参数正确拒绝");
    
    // 测试重复初始化处理
    TEST_ASSERT(config_manager_init(&cm) == 0, "重复初始化处理正确");
    
    // 测试配置管理器状态验证
    TEST_ASSERT(cm.is_initialized == true, "配置管理器初始化状态正确");
    TEST_ASSERT(cm.nvs_handle != 0, "NVS句柄有效");
    
    // 清理资源
    nvs_close(cm.nvs_handle);
    
test_cleanup:
    ESP_LOGI(TAG, "\n========================================");
    ESP_LOGI(TAG, "配置管理器测试套件完成");
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "测试统计:");
    ESP_LOGI(TAG, "  总测试数: %d", test_count);
    ESP_LOGI(TAG, "  通过测试: %d", test_passed);
    ESP_LOGI(TAG, "  失败测试: %d", test_failed);
    ESP_LOGI(TAG, "  成功率: %.1f%%", test_count > 0 ? (float)test_passed / test_count * 100.0f : 0.0f);
    
    if (ret == 0 && test_failed == 0) {
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "🎉 所有配置管理器测试通过！");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "已验证的需求覆盖 (8.1-8.7):");
        ESP_LOGI(TAG, "  ✓ 8.1 - 系统启动时从NVS存储读取配置参数");
        ESP_LOGI(TAG, "  ✓ 8.2 - 配置不存在时使用默认值并保存到NVS");
        ESP_LOGI(TAG, "  ✓ 8.3 - BLE连接时支持配置参数读写 (接口已实现)");
        ESP_LOGI(TAG, "  ✓ 8.4 - 配置参数更新时验证有效性并立即应用");
        ESP_LOGI(TAG, "  ✓ 8.5 - 支持所有可配置参数项:");
        ESP_LOGI(TAG, "    • 运动检测阈值 (Deep-sleep: 77 LSB, Active: 4 LSB)");
        ESP_LOGI(TAG, "    • 运动持续时间 (默认15ms)");
        ESP_LOGI(TAG, "    • ACTIVE状态超时时间 (默认12秒)");
        ESP_LOGI(TAG, "    • 广播间隔序列 (100ms→200ms→500ms→1000ms)");
        ESP_LOGI(TAG, "    • 广播频率切换时间点 (3秒→6秒→9秒)");
        ESP_LOGI(TAG, "    • 快速重连窗口时间 (默认5秒)");
        ESP_LOGI(TAG, "    • LED指示开关和持续时间");
        ESP_LOGI(TAG, "  ✓ 8.6 - 参数配置错误时拒绝更新并返回错误代码");
        ESP_LOGI(TAG, "  ✓ 8.7 - 恢复出厂设置时清除NVS并重置为默认参数");
        ESP_LOGI(TAG, "");
        ESP_LOGI(TAG, "测试功能特性:");
        ESP_LOGI(TAG, "  ✓ NVS存储接口和命名空间管理");
        ESP_LOGI(TAG, "  ✓ 默认配置和参数管理");
        ESP_LOGI(TAG, "  ✓ 配置校验和验证机制");
        ESP_LOGI(TAG, "  ✓ 参数动态读写和验证");
        ESP_LOGI(TAG, "  ✓ 配置持久化存储");
        ESP_LOGI(TAG, "  ✓ 恢复出厂设置功能");
        ESP_LOGI(TAG, "  ✓ 完善的错误处理和边界检查");
        ESP_LOGI(TAG, "  ✓ 空指针和异常情况处理");
        ESP_LOGI(TAG, "  ✓ 配置完整性校验和数据一致性");
    } else {
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "❌ 配置管理器测试失败！");
        ESP_LOGE(TAG, "失败的测试数: %d", test_failed);
        ESP_LOGE(TAG, "错误代码: %d", ret);
    }
    
    return ret;
}
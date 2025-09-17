#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "system_types.h"
#include "nvs_flash.h"
#include "nvs.h"

// ================ NVS配置 ================
#define NVS_NAMESPACE "imu_config"
#define CONFIG_KEY "system_cfg"

// ================ 配置管理器结构 ================
struct config_manager {
    struct system_config current_config;
    nvs_handle_t nvs_handle;
    bool is_initialized;
};

// ================ 配置管理器函数声明 ================
/**
 * @brief 初始化配置管理器
 * @param cm 配置管理器结构指针
 * @return 0成功，负数为错误代码
 */
int config_manager_init(struct config_manager *cm);

/**
 * @brief 加载配置
 * @param cm 配置管理器结构指针
 * @return 0成功，负数为错误代码
 */
int config_manager_load_configuration(struct config_manager *cm);

/**
 * @brief 保存配置
 * @param cm 配置管理器结构指针
 * @return 0成功，负数为错误代码
 */
int config_manager_save_configuration(struct config_manager *cm);

/**
 * @brief 重置为默认配置
 * @param cm 配置管理器结构指针
 * @return 0成功，负数为错误代码
 */
int config_manager_reset_to_defaults(struct config_manager *cm);

/**
 * @brief 验证配置有效性
 * @param config 系统配置指针
 * @return true配置有效，false配置无效
 */
bool config_manager_validate_configuration(const struct system_config *config);

/**
 * @brief 获取当前配置
 * @param cm 配置管理器结构指针
 * @return 系统配置指针
 */
const struct system_config *config_manager_get_config(const struct config_manager *cm);

/**
 * @brief 更新配置
 * @param cm 配置管理器结构指针
 * @param new_config 新配置指针
 * @return 0成功，负数为错误代码
 */
int config_manager_update_config(struct config_manager *cm, const struct system_config *new_config);

/**
 * @brief 获取配置参数
 * @param cm 配置管理器结构指针
 * @param param_id 参数ID
 * @param value 参数值指针
 * @return 0成功，负数为错误代码
 */
int config_manager_get_parameter(const struct config_manager *cm, uint8_t param_id, uint32_t *value);

/**
 * @brief 设置配置参数
 * @param cm 配置管理器结构指针
 * @param param_id 参数ID
 * @param value 参数值
 * @return 0成功，负数为错误代码
 */
int config_manager_set_parameter(struct config_manager *cm, uint8_t param_id, uint32_t value);

#endif // CONFIG_MANAGER_H
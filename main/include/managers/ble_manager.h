#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include "system_types.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_main.h"
#include "esp_timer.h"

// ================ 广播调度结构 ================
struct advertising_schedule {
    uint32_t duration_ms;      // 持续时间
    uint32_t interval_ms;      // 广播间隔
};

// ================ BLE管理器结构 ================
struct ble_manager {
    esp_gatt_if_t gatts_if;
    uint16_t service_handle;
    uint16_t char_handles[4];  // IMU数据、配置、状态、控制特征句柄
    uint16_t conn_id;          // 连接ID
    uint32_t current_advertising_phase;
    esp_timer_handle_t advertising_timer;
    bool is_connected;
    bool is_advertising;
    bool is_initialized;
    bool gatt_service_created;
};

// ================ BLE管理器函数声明 ================
/**
 * @brief 初始化BLE管理器
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_init(struct ble_manager *ble_mgr);

/**
 * @brief 启动BLE广播
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_start_advertising(struct ble_manager *ble_mgr);

/**
 * @brief 停止BLE广播
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_stop_advertising(struct ble_manager *ble_mgr);

/**
 * @brief 更新广播间隔
 * @param ble_mgr BLE管理器结构指针
 * @param interval_ms 广播间隔（毫秒）
 * @return 0成功，负数为错误代码
 */
int ble_manager_update_advertising_interval(struct ble_manager *ble_mgr, uint32_t interval_ms);

/**
 * @brief 处理BLE连接
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_handle_connection(struct ble_manager *ble_mgr);

/**
 * @brief 处理BLE断开连接
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_handle_disconnection(struct ble_manager *ble_mgr);

/**
 * @brief 发送IMU数据
 * @param ble_mgr BLE管理器结构指针
 * @param data IMU数据包指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_send_imu_data(struct ble_manager *ble_mgr, const struct imu_data_packet *data);

/**
 * @brief 从原始数据发送IMU数据
 * @param ble_mgr BLE管理器结构指针
 * @param accel_x X轴加速度
 * @param accel_y Y轴加速度
 * @param accel_z Z轴加速度
 * @param motion_status 运动状态
 * @param battery_level 电池电量
 * @return 0成功，负数为错误代码
 */
int ble_manager_send_imu_data_from_raw(struct ble_manager *ble_mgr, int16_t accel_x, int16_t accel_y, int16_t accel_z, 
                                       uint8_t motion_status, uint8_t battery_level);

/**
 * @brief 检查连接状态
 * @param ble_mgr BLE管理器结构指针
 * @return true已连接，false未连接
 */
bool ble_manager_is_connected(const struct ble_manager *ble_mgr);

/**
 * @brief 创建GATT服务和特征
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_create_gatt_service(struct ble_manager *ble_mgr);

/**
 * @brief 发送配置响应
 * @param ble_mgr BLE管理器结构指针
 * @param response 响应数据
 * @param length 数据长度
 * @return 0成功，负数为错误代码
 */
int ble_manager_send_config_response(struct ble_manager *ble_mgr, const uint8_t *response, uint16_t length);

/**
 * @brief 发送状态信息
 * @param ble_mgr BLE管理器结构指针
 * @param status 状态数据
 * @return 0成功，负数为错误代码
 */
int ble_manager_send_status_info(struct ble_manager *ble_mgr, const struct system_status *status);

/**
 * @brief 重置广播阶段
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_reset_advertising_phase(struct ble_manager *ble_mgr);

/**
 * @brief 启动快速重连模式
 * @param ble_mgr BLE管理器结构指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_start_fast_reconnect(struct ble_manager *ble_mgr);

/**
 * @brief 处理配置命令
 * @param ble_mgr BLE管理器结构指针
 * @param command 命令类型
 * @param data 命令数据
 * @param length 数据长度
 * @param config 系统配置指针
 * @return 0成功，负数为错误代码
 */
int ble_manager_process_config_command(struct ble_manager *ble_mgr, uint8_t command, 
                                      const uint8_t *data, uint16_t length, 
                                      struct system_config *config);

#endif // BLE_MANAGER_H
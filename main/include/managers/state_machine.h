#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include "system_types.h"
#include "esp_timer.h"

// ================ 状态转换函数类型 ================
typedef void (*state_action_func)(void);

// ================ 状态转换表结构 ================
struct state_transition {
    enum system_state from_state;
    enum state_event event;
    enum system_state to_state;
    state_action_func action;
};

// ================ 状态机结构 ================
struct state_machine {
    enum system_state current_state;
    struct system_config *config;
    esp_timer_handle_t active_timer;
    esp_timer_handle_t reconnect_timer;
    uint32_t motion_count;
    // Callback invoked immediately on state entry for hardware reconfiguration (e.g., IMU thresholds)
    void (*on_state_changed)(enum system_state new_state);
    bool is_initialized;
};

// ================ 状态机函数声明 ================
/**
 * @brief 初始化状态机
 * @param sm 状态机结构指针
 * @param config 系统配置指针
 * @return 0成功，负数为错误代码
 */
int state_machine_init(struct state_machine *sm, struct system_config *config);

/**
 * @brief 处理状态机事件
 * @param sm 状态机结构指针
 * @param event 状态事件
 * @return 0成功，负数为错误代码
 */
int state_machine_process_event(struct state_machine *sm, enum state_event event);

/**
 * @brief 获取当前状态
 * @param sm 状态机结构指针
 * @return 当前系统状态
 */
enum system_state state_machine_get_current_state(const struct state_machine *sm);

/**
 * @brief 设置系统配置
 * @param sm 状态机结构指针
 * @param config 新的系统配置
 * @return 0成功，负数为错误代码
 */
int state_machine_set_config(struct state_machine *sm, const struct system_config *config);

/**
 * @brief 设置状态变化回调，在状态进入时立即调用
 * @param sm 状态机结构指针
 * @param cb 回调函数，参数为新状态
 * @return 0成功，负数为错误代码
 */
int state_machine_set_state_change_callback(struct state_machine *sm, void (*cb)(enum system_state new_state));

/**
 * @brief 强制设置状态
 * @param sm 状态机结构指针
 * @param new_state 新状态
 * @return 0成功，负数为错误代码
 */
int state_machine_force_state(struct state_machine *sm, enum system_state new_state);

/**
 * @brief 重置活动计时器
 * @param sm 状态机结构指针
 * @return 0成功，负数为错误代码
 */
int state_machine_reset_active_timer(struct state_machine *sm);

/**
 * @brief 启动重连计时器
 * @param sm 状态机结构指针
 * @return 0成功，负数为错误代码
 */
int state_machine_start_reconnect_timer(struct state_machine *sm);

/**
 * @brief 停止所有计时器
 * @param sm 状态机结构指针
 * @return 0成功，负数为错误代码
 */
int state_machine_stop_all_timers(struct state_machine *sm);

/**
 * @brief 获取ACTIVE状态剩余时间
 * @param sm 状态机结构指针
 * @return 剩余时间（秒），-1表示错误或不在ACTIVE状态
 */
int state_machine_get_active_remaining_time(const struct state_machine *sm);

#endif // STATE_MACHINE_H
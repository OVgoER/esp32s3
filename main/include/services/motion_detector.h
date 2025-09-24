#ifndef MOTION_DETECTOR_H
#define MOTION_DETECTOR_H

#include "system_types.h"
#include "drivers/mpu6050_driver.h"

// ================ 运动检测服务结构 ================
struct motion_detector {
    struct mpu6050_driver *mpu_drv;
    struct mpu6050_config current_config;
    bool is_initialized;
};

// ================ 运动检测服务函数声明 ================
/**
 * @brief 初始化运动检测器
 * @param detector 运动检测器结构指针
 * @param mpu_drv MPU6050驱动结构指针
 * @return 0成功，负数为错误代码
 */
int motion_detector_init(struct motion_detector *detector, struct mpu6050_driver *mpu_drv);

/**
 * @brief 设置运动检测阈值
 * @param detector 运动检测器结构指针
 * @param state 系统状态
 * @return 0成功，负数为错误代码
 */
int motion_detector_set_threshold(struct motion_detector *detector, enum system_state state);

/**
 * @brief 启用运动中断
 * @param detector 运动检测器结构指针
 * @return 0成功，负数为错误代码
 */
int motion_detector_enable_interrupt(struct motion_detector *detector);

/**
 * @brief 禁用运动中断
 * @param detector 运动检测器结构指针
 * @return 0成功，负数为错误代码
 */
int motion_detector_disable_interrupt(struct motion_detector *detector);

/**
 * @brief 检查是否检测到运动
 * @param detector 运动检测器结构指针
 * @return true检测到运动，false未检测到运动
 */
bool motion_detector_is_motion_detected(struct motion_detector *detector);

/**
 * @brief 清除中断标志
 * @param detector 运动检测器结构指针
 * @return 0成功，负数为错误代码
 */
int motion_detector_clear_interrupt_flag(struct motion_detector *detector);

/**
 * @brief 配置运动检测参数
 * @param detector 运动检测器结构指针
 * @param threshold 运动阈值
 * @param duration 运动持续时间
 * @return 0成功，负数为错误代码
 */
int motion_detector_configure_parameters(struct motion_detector *detector,
                                          uint8_t threshold, uint8_t duration);

/**
 * @brief 由加速度模值(LSB)计算归一化运动值
 * @param mag_lsb 加速度模值(LSB)
 * @return 归一化运动值 normalized_motion = mag_lsb / 800
 */
float motion_detector_normalize_magnitude_lsb(float mag_lsb);


/**
 * @brief 获取当前运动数据
 * @param detector 运动检测器结构指针
 * @param accel_data 加速度数据数组[x,y,z]
 * @return 0成功，负数为错误代码
 */
int motion_detector_get_motion_data(struct motion_detector *detector, int16_t accel_data[3]);

#endif // MOTION_DETECTOR_H
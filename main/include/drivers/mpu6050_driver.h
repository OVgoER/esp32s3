#ifndef MPU6050_DRIVER_H
#define MPU6050_DRIVER_H

#include "system_types.h"
#include "i2c_driver.h"

// ================ MPU6050配置结构 ================
struct mpu6050_config {
    uint8_t accel_range;        // 加速度计量程 (±4g)
    uint8_t motion_threshold;   // 运动阈值 (动态调整)
    uint8_t motion_duration;    // 运动持续时间 (15ms)
    bool gyro_enabled;          // 陀螺仪使能状态
    bool temp_enabled;          // 温度传感器使能状态
};

struct mpu6050_driver {
    struct i2c_driver *i2c_drv;
    struct mpu6050_config current_config;
    bool is_initialized;
};

// ================ MPU6050驱动函数声明 ================
/**
 * @brief 初始化MPU6050驱动
 * @param driver MPU6050驱动结构指针
 * @param i2c_drv I2C驱动结构指针
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_init(struct mpu6050_driver *driver, struct i2c_driver *i2c_drv);

/**
 * @brief 验证MPU6050设备连接
 * @param driver MPU6050驱动结构指针
 * @return true设备存在，false设备不存在
 */
bool mpu6050_driver_verify_device(struct mpu6050_driver *driver);

/**
 * @brief 配置MPU6050基础设置
 * @param driver MPU6050驱动结构指针
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_configure_basic(struct mpu6050_driver *driver);

/**
 * @brief 配置运动检测
 * @param driver MPU6050驱动结构指针
 * @param threshold 运动阈值
 * @param duration 运动持续时间
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_configure_motion_detection(struct mpu6050_driver *driver, 
                                               uint8_t threshold, uint8_t duration);

/**
 * @brief 启用运动中断
 * @param driver MPU6050驱动结构指针
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_enable_motion_interrupt(struct mpu6050_driver *driver);

/**
 * @brief 禁用运动中断
 * @param driver MPU6050驱动结构指针
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_disable_motion_interrupt(struct mpu6050_driver *driver);

/**
 * @brief 检查是否检测到运动
 * @param driver MPU6050驱动结构指针
 * @return true检测到运动，false未检测到运动
 */
bool mpu6050_driver_is_motion_detected(struct mpu6050_driver *driver);

/**
 * @brief 清除中断标志
 * @param driver MPU6050驱动结构指针
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_clear_interrupt_flag(struct mpu6050_driver *driver);

/**
 * @brief 读取加速度数据
 * @param driver MPU6050驱动结构指针
 * @param accel_data 加速度数据数组[x,y,z]
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_read_acceleration(struct mpu6050_driver *driver, int16_t accel_data[3]);

/**
 * @brief 设置运动检测阈值
 * @param driver MPU6050驱动结构指针
 * @param state 系统状态（用于选择阈值）
 * @return 0成功，负数为错误代码
 */
int mpu6050_driver_set_threshold_for_state(struct mpu6050_driver *driver, enum system_state state);

#endif // MPU6050_DRIVER_H
#ifndef I2C_DRIVER_H
#define I2C_DRIVER_H

#include "system_types.h"
#include "driver/i2c.h"

// ================ I2C驱动结构 ================
struct i2c_driver {
    i2c_port_t i2c_port;
    bool is_initialized;
};

// ================ I2C驱动函数声明 ================
/**
 * @brief 初始化I2C驱动
 * @param driver I2C驱动结构指针
 * @return 0成功，负数为错误代码
 */
int i2c_driver_init(struct i2c_driver *driver);

/**
 * @brief 写入设备寄存器
 * @param driver I2C驱动结构指针
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 要写入的数据
 * @return 0成功，负数为错误代码
 */
int i2c_driver_write_register(struct i2c_driver *driver, uint8_t device_addr, 
                              uint8_t reg_addr, uint8_t data);

/**
 * @brief 读取设备寄存器
 * @param driver I2C驱动结构指针
 * @param device_addr 设备地址
 * @param reg_addr 寄存器地址
 * @param data 读取数据的缓冲区指针
 * @return 0成功，负数为错误代码
 */
int i2c_driver_read_register(struct i2c_driver *driver, uint8_t device_addr, 
                             uint8_t reg_addr, uint8_t *data);

/**
 * @brief 读取多个连续寄存器
 * @param driver I2C驱动结构指针
 * @param device_addr 设备地址
 * @param reg_addr 起始寄存器地址
 * @param data 读取数据的缓冲区指针
 * @param length 要读取的字节数
 * @return 0成功，负数为错误代码
 */
int i2c_driver_read_multiple_registers(struct i2c_driver *driver, uint8_t device_addr, 
                                       uint8_t reg_addr, uint8_t *data, size_t length);

/**
 * @brief 反初始化I2C驱动
 * @param driver I2C驱动结构指针
 * @return 0成功，负数为错误代码
 */
int i2c_driver_deinit(struct i2c_driver *driver);

#endif // I2C_DRIVER_H
# ESP32S3智能姿态传感器设计文档

## 概述

本设计文档基于需求文档，详细描述ESP32S3智能姿态传感器的系统架构、组件设计、接口定义和实现策略。该传感器采用智能三状态管理、动态BLE广播、参数配置化和基于官方文档的深度能耗优化设计。

## 系统架构

### 整体架构图

```
┌─────────────────────────────────────────────────────────────┐
│                    ESP32S3主控系统                          │
├─────────────────────────────────────────────────────────────┤
│  应用层 (Application Layer)                                │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐           │
│  │ 状态机管理  │ │ BLE通信管理 │ │ 配置管理    │           │
│  └─────────────┘ └─────────────┘ └─────────────┘           │
├─────────────────────────────────────────────────────────────┤
│  服务层 (Service Layer)                                    │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐           │
│  │ 电源管理    │ │ 运动检测    │ │ 调试服务    │           │
│  └─────────────┘ └─────────────┘ └─────────────┘           │
├─────────────────────────────────────────────────────────────┤
│  硬件抽象层 (HAL)                                          │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐           │
│  │ I2C驱动     │ │ GPIO驱动    │ │ NVS存储     │           │
│  └─────────────┘ └─────────────┘ └─────────────┘           │
├─────────────────────────────────────────────────────────────┤
│  硬件层 (Hardware Layer)                                   │
│  ┌─────────────┐ ┌─────────────┐ ┌─────────────┐           │
│  │ MPU6050     │ │ LED指示灯   │ │ 电池管理    │           │
│  │ IMU传感器   │ │ GPIO15/16/17│ │ 电源系统    │           │
│  └─────────────┘ └─────────────┘ └─────────────┘           │
└─────────────────────────────────────────────────────────────┘
```

### 核心组件关系

```mermaid
graph TB
    A[状态机管理器] --> B[电源管理服务]
    A --> C[BLE通信管理器]
    A --> D[运动检测服务]
    
    B --> E[ESP32S3睡眠控制]
    C --> F[BLE广播控制]
    D --> G[MPU6050驱动]
    
    H[配置管理器] --> I[NVS存储]
    H --> A
    H --> C
    H --> D
    
    J[调试服务] --> K[LED控制]
    J --> L[串口输出]
```

## 组件设计

### 1. 状态机管理器 (StateMachine)

#### 1.1 状态定义
```c
enum system_state {
    STATE_DEEP_SLEEP,     // 超低功耗静止状态
    STATE_ACTIVE,         // 活跃广播状态  
    STATE_CONNECTED,      // 蓝牙连接状态
    STATE_ERROR           // 错误状态
};

enum state_event {
    EVENT_MOTION_DETECTED,    // 运动检测事件
    EVENT_BLE_CONNECTED,      // BLE连接事件
    EVENT_BLE_DISCONNECTED,   // BLE断开事件
    EVENT_TIMEOUT,            // 超时事件
    EVENT_ERROR_OCCURRED      // 错误事件
};
```

#### 1.2 状态转换表
```c
typedef void (*state_action_func)(void);

struct state_transition {
    enum system_state from_state;
    enum state_event event;
    enum system_state to_state;
    state_action_func action;
};

const struct state_transition transitions[] = {
    {STATE_DEEP_SLEEP, EVENT_MOTION_DETECTED, STATE_ACTIVE, start_ble_advertising},
    {STATE_ACTIVE, EVENT_BLE_CONNECTED, STATE_CONNECTED, stop_advertising},
    {STATE_ACTIVE, EVENT_TIMEOUT, STATE_DEEP_SLEEP, enter_deep_sleep},
    {STATE_CONNECTED, EVENT_BLE_DISCONNECTED, STATE_DEEP_SLEEP, enter_deep_sleep},
    // ... 更多转换规则
};
```

#### 1.3 核心接口
```c
struct state_machine {
    enum system_state current_state;
    struct system_config config;
};

// 状态机函数声明
int state_machine_init(struct state_machine *sm);
int state_machine_process_event(struct state_machine *sm, enum state_event event);
enum system_state state_machine_get_current_state(const struct state_machine *sm);
int state_machine_set_config(struct state_machine *sm, const struct system_config *config);

// 内部函数
static int execute_transition(struct state_machine *sm, const struct state_transition *transition);
static int update_hardware_configuration(const struct state_machine *sm);
```

### 2. BLE通信管理器 (BLEManager)

#### 2.1 动态广播频率控制
```c
struct advertising_schedule {
    uint32_t duration_ms;      // 持续时间
    uint32_t interval_ms;      // 广播间隔
};

const struct advertising_schedule advertising_schedule[] = {
    {3000, 100},   // 0-3秒: 100ms间隔
    {3000, 200},   // 3-6秒: 200ms间隔  
    {3000, 500},   // 6-9秒: 500ms间隔
    {3000, 1000},  // 9-12秒: 1000ms间隔
};
```

#### 2.2 GATT服务定义
```c
// 主服务UUID
#define IMU_SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"

// 特征UUID定义
#define IMU_DATA_CHAR_UUID    "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // IMU数据
#define CONFIG_CHAR_UUID      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // 配置参数
#define STATUS_CHAR_UUID      "6E400004-B5A3-F393-E0A9-E50E24DCCA9E"  // 状态信息
#define CONTROL_CHAR_UUID     "6E400005-B5A3-F393-E0A9-E50E24DCCA9E"  // 控制命令
```

#### 2.3 核心接口
```c
struct ble_manager {
    esp_ble_gatts_if_t gatts_if;
    uint16_t service_handle;
    uint16_t char_handles[4];  // IMU数据、配置、状态、控制特征句柄
    uint32_t current_advertising_phase;
    esp_timer_handle_t advertising_timer;
    bool is_connected;
};

// BLE管理器函数声明
int ble_manager_init(struct ble_manager *ble_mgr);
int ble_manager_start_advertising(struct ble_manager *ble_mgr);
int ble_manager_stop_advertising(struct ble_manager *ble_mgr);
int ble_manager_update_advertising_interval(struct ble_manager *ble_mgr, uint32_t interval_ms);
int ble_manager_handle_connection(struct ble_manager *ble_mgr);
int ble_manager_handle_disconnection(struct ble_manager *ble_mgr);
int ble_manager_send_imu_data(struct ble_manager *ble_mgr, const struct imu_data_packet *data);

// 内部函数
static int setup_gatt_services(struct ble_manager *ble_mgr);
static void advertising_timer_callback(void *arg);
```

### 3. 运动检测服务 (MotionDetector)

#### 3.1 MPU6050配置管理
```c
struct mpu6050_config {
    uint8_t accel_range;        // 加速度计量程 (±4g)
    uint8_t motion_threshold;   // 运动阈值 (动态调整)
    uint8_t motion_duration;    // 运动持续时间 (15ms)
    bool gyro_enabled;          // 陀螺仪使能状态
    bool temp_enabled;          // 温度传感器使能状态
};
```

#### 3.2 双阈值策略
```c
#define DEEP_SLEEP_THRESHOLD    77  // 0.3G@±4g
#define ACTIVE_THRESHOLD        4   // 0.015G@±4g

struct motion_detector {
    struct mpu6050_config current_config;
    bool is_initialized;
};

// 运动检测器函数声明
int motion_detector_init(struct motion_detector *detector);
int motion_detector_set_threshold(struct motion_detector *detector, enum system_state state);
int motion_detector_enable_interrupt(struct motion_detector *detector);
int motion_detector_disable_interrupt(struct motion_detector *detector);
bool motion_detector_is_motion_detected(struct motion_detector *detector);
int motion_detector_clear_interrupt_flag(struct motion_detector *detector);

// 内部函数
static int write_mpu6050_register(uint8_t reg, uint8_t value);
static int read_mpu6050_register(uint8_t reg, uint8_t *value);
static int configure_mpu6050(struct motion_detector *detector);
```

### 4. 电源管理服务 (PowerManager)

#### 4.1 睡眠模式配置
```c
    struct sleep_config {
    esp_sleep_pd_option_t rtc_periph;     // RTC外设电源域
    esp_sleep_pd_option_t rtc_slow_mem;   // RTC慢速内存
    esp_sleep_pd_option_t rtc_fast_mem;   // RTC快速内存
    esp_sleep_pd_option_t xtal;           // 晶振电源域
};

struct power_manager {
    struct sleep_config deep_sleep_config;
    bool is_initialized;
};

// 电源管理器函数声明
int power_manager_init(struct power_manager *pm);
int power_manager_enter_deep_sleep(struct power_manager *pm);
int power_manager_configure_wakeup_source(struct power_manager *pm);
int power_manager_optimize_power_domains(struct power_manager *pm);
esp_sleep_wakeup_cause_t power_manager_get_wakeup_cause(void);

// 内部函数
static int configure_ultra_low_power_mode(struct power_manager *pm);
static int isolate_unused_gpios(void);
static int disable_unused_peripherals(void);
```

### 5. 配置管理器 (ConfigManager)

#### 5.1 配置参数结构
```c
struct system_config {
    // 运动检测参数
    uint8_t deep_sleep_threshold;    // Deep-sleep阈值 (默认77)
    uint8_t active_threshold;        // Active阈值 (默认4)  
    uint8_t motion_duration;         // 运动持续时间 (默认15ms)
    
    // 时间参数
    uint32_t active_timeout;         // ACTIVE超时时间 (默认12秒)
    uint32_t reconnect_window;       // 快速重连窗口 (默认5秒)
    
    // 广播参数
    uint32_t advertising_intervals[4];  // 广播间隔序列
    uint32_t advertising_durations[4];  // 广播持续时间
    
    // LED参数
    bool led_enabled;                // LED指示使能
    uint32_t led_durations[4];       // LED持续时间
    
    // 系统参数
    uint32_t config_version;         // 配置版本号
    uint32_t checksum;               // 配置校验和
};
```

#### 5.2 NVS存储管理
```c
#define NVS_NAMESPACE "imu_config"
#define CONFIG_KEY "system_cfg"

struct config_manager {
    struct system_config current_config;
    nvs_handle_t nvs_handle;
    bool is_initialized;
};

// 配置管理器函数声明
int config_manager_init(struct config_manager *cm);
int config_manager_load_configuration(struct config_manager *cm);
int config_manager_save_configuration(struct config_manager *cm);
int config_manager_reset_to_defaults(struct config_manager *cm);
bool config_manager_validate_configuration(const struct system_config *config);

// 参数访问接口
const struct system_config *config_manager_get_config(const struct config_manager *cm);
int config_manager_update_config(struct config_manager *cm, const struct system_config *new_config);

// 内部函数
static void set_default_configuration(struct system_config *config);
static uint32_t calculate_checksum(const struct system_config *config);
```

## 接口定义

### 1. I2C通信接口

#### 1.1 MPU6050寄存器映射
```c
// MPU6050关键寄存器定义
#define MPU6050_ADDR           0x68
#define MPU6050_WHO_AM_I       0x75
#define MPU6050_PWR_MGMT_1     0x6B
#define MPU6050_PWR_MGMT_2     0x6C
#define MPU6050_ACCEL_CONFIG   0x1C
#define MPU6050_MOT_THR        0x1F
#define MPU6050_MOT_DUR        0x20
#define MPU6050_INT_PIN_CFG    0x37
#define MPU6050_INT_ENABLE     0x38
#define MPU6050_INT_STATUS     0x3A
#define MPU6050_MOT_DETECT_CTRL 0x69

// I2C配置参数
#define I2C_SDA_PIN            8
#define I2C_SCL_PIN            9
#define I2C_FREQ_HZ            400000
```

#### 1.2 I2C驱动接口
```c
struct i2c_driver {
    i2c_port_t i2c_port;
    bool is_initialized;
};

// I2C驱动函数声明
int i2c_driver_init(struct i2c_driver *driver);
int i2c_driver_write_register(struct i2c_driver *driver, uint8_t device_addr, 
                              uint8_t reg_addr, uint8_t data);
int i2c_driver_read_register(struct i2c_driver *driver, uint8_t device_addr, 
                             uint8_t reg_addr, uint8_t *data);
int i2c_driver_read_multiple_registers(struct i2c_driver *driver, uint8_t device_addr, 
                                       uint8_t reg_addr, uint8_t *data, size_t length);

// 内部函数
static int configure_i2c(struct i2c_driver *driver);
```

### 2. GPIO接口定义

#### 2.1 引脚分配
```c
// GPIO引脚定义 (需求1.3, 1.4)
#define MPU6050_INT_PIN        4    // MPU6050中断引脚 (RTC GPIO)
#define LED_STATUS_PIN         15   // 状态LED (绿色)
#define LED_BLE_PIN            16   // BLE LED (黄色)  
#define LED_ERROR_PIN          17   // 错误LED (红色)

// GPIO配置结构
struct gpio_config_custom {
    gpio_num_t pin;
    gpio_mode_t mode;
    gpio_pullup_t pullup;
    gpio_pulldown_t pulldown;
    gpio_int_type_t interrupt_type;
};
```

#### 2.2 GPIO驱动接口
```c
struct gpio_driver {
    bool is_initialized;
};

// GPIO驱动函数声明
int gpio_driver_init(struct gpio_driver *driver);
int gpio_driver_configure_pin(struct gpio_driver *driver, const struct gpio_config_custom *config);
int gpio_driver_set_level(struct gpio_driver *driver, gpio_num_t pin, uint32_t level);
uint32_t gpio_driver_get_level(struct gpio_driver *driver, gpio_num_t pin);
int gpio_driver_enable_interrupt(struct gpio_driver *driver, gpio_num_t pin, gpio_isr_t isr_handler);
int gpio_driver_disable_interrupt(struct gpio_driver *driver, gpio_num_t pin);

// 内部函数
static int setup_led_pins(struct gpio_driver *driver);
static int setup_interrupt_pin(struct gpio_driver *driver);
```

### 3. BLE通信协议

#### 3.1 数据包格式
```c
// IMU数据包结构
struct imu_data_packet {
    uint32_t timestamp;      // 时间戳
    int16_t accel_x;        // X轴加速度
    int16_t accel_y;        // Y轴加速度  
    int16_t accel_z;        // Z轴加速度
    uint8_t motion_status;   // 运动状态
    uint8_t battery_level;   // 电池电量
    uint16_t checksum;       // 数据校验
} __attribute__((packed));

// 配置数据包结构
struct config_packet {
    uint8_t command;         // 命令类型
    uint8_t parameter_id;    // 参数ID
    uint32_t value;          // 参数值
    uint16_t checksum;       // 校验和
} __attribute__((packed));
```

#### 3.2 命令定义
```c
// BLE命令类型
enum ble_command {
    BLE_CMD_READ_CONFIG = 0x01,      // 读取配置
    BLE_CMD_WRITE_CONFIG = 0x02,     // 写入配置
    BLE_CMD_RESET_CONFIG = 0x03,     // 重置配置
    BLE_CMD_GET_STATUS = 0x04,       // 获取状态
    BLE_CMD_START_STREAM = 0x05,     // 开始数据流
    BLE_CMD_STOP_STREAM = 0x06       // 停止数据流
};

// 参数ID定义
enum parameter_id {
    PARAM_DEEP_SLEEP_THRESHOLD = 0x01,
    PARAM_ACTIVE_THRESHOLD = 0x02,
    PARAM_MOTION_DURATION = 0x03,
    PARAM_ACTIVE_TIMEOUT = 0x04,
    PARAM_ADVERTISING_INTERVALS = 0x05,
    PARAM_LED_ENABLED = 0x06
};
```

## 数据模型

### 1. 系统状态数据
```c
struct system_status {
    enum system_state current_state;    // 当前状态
    uint32_t uptime_seconds;            // 运行时间
    uint32_t deep_sleep_count;          // 深度睡眠次数
    uint32_t motion_detect_count;       // 运动检测次数
    uint32_t ble_connect_count;         // BLE连接次数
    uint8_t battery_percentage;         // 电池电量百分比
    uint16_t battery_voltage_mv;        // 电池电压(mV)
    esp_sleep_wakeup_cause_t last_wakeup_cause;  // 最后唤醒原因
};
```

### 2. 运动检测数据
```c
struct motion_data {
    uint32_t timestamp;             // 时间戳
    int16_t acceleration[3];        // XYZ轴加速度
    uint8_t motion_magnitude;       // 运动幅度
    bool motion_detected;           // 运动检测标志
    uint8_t detection_threshold;    // 当前检测阈值
};
```

### 3. BLE连接数据
```c
struct ble_connection_info {
    bool is_connected;              // 连接状态
    uint8_t connection_id;          // 连接ID
    uint32_t connect_time;          // 连接时间
    uint32_t disconnect_time;       // 断开时间
    uint16_t connection_interval;   // 连接间隔
    uint16_t slave_latency;         // 从设备延迟
    uint16_t supervision_timeout;   // 监督超时
};
```

## 错误处理

### 1. 错误代码定义
```c
enum system_error {
    ERROR_NO_ERROR = 0x00,
    ERROR_I2C_INIT_FAILED = 0x01,
    ERROR_MPU6050_NOT_FOUND = 0x02,
    ERROR_BLE_INIT_FAILED = 0x03,
    ERROR_NVS_INIT_FAILED = 0x04,
    ERROR_CONFIG_INVALID = 0x05,
    ERROR_MEMORY_ALLOCATION_FAILED = 0x06,
    ERROR_INTERRUPT_CONFIG_FAILED = 0x07,
    ERROR_POWER_MANAGEMENT_FAILED = 0x08
};
```

### 2. 错误处理策略
```c
struct error_handler {
    enum system_error last_error;
    uint32_t error_count;
    bool is_in_safe_mode;
};

// 错误处理器函数声明
int error_handler_init(struct error_handler *handler);
int error_handler_handle_error(struct error_handler *handler, enum system_error error);
int error_handler_log_error(struct error_handler *handler, enum system_error error, const char *context);
bool error_handler_is_recoverable_error(enum system_error error);
int error_handler_attempt_recovery(struct error_handler *handler, enum system_error error);

// 内部函数
static int indicate_error(enum system_error error);  // LED错误指示
static int enter_safe_mode(struct error_handler *handler);  // 进入安全模式
static int perform_system_reset(void);  // 执行系统重启
```

## 测试策略

### 1. 单元测试
- MPU6050驱动功能测试
- BLE通信协议测试  
- 配置管理功能测试
- 状态机转换测试

### 2. 集成测试
- 硬件接口集成测试
- 端到端通信测试
- 功耗测试
- 稳定性测试

### 3. 性能测试
- 唤醒响应时间测试
- BLE连接建立时间测试
- 电池续航时间测试
- 内存使用情况测试

这个设计文档提供了完整的系统架构、详细的组件设计、清晰的接口定义和全面的数据模型，为后续的实现阶段提供了坚实的技术基础。
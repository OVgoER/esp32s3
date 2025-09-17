#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>
#include <esp_spiffs.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>

// ================ 硬件配置 ================
#define I2C_SDA_PIN        8
#define I2C_SCL_PIN        9
#define MPU6050_INT_PIN    4      // 必须使用 RTC GPIO
#define WAKE_THRESHOLD     300    // 唤醒阈值 (0.3G)
#define DELAY_THRESHOLD    15     // 延时监测阈值 (0.015G)
#define MOTION_DURATION    15     // 持续时间 (ms)
#define LIGHT_SLEEP_TIME   3000000UL // 浅度睡眠 3 s（µs）

#define MPU6050_ADDR       0x68
#define PWR_MGMT_1         0x6B
#define INT_PIN_CFG        0x37
#define INT_ENABLE         0x38
#define INT_STATUS         0x3A
#define ACCEL_CONFIG       0x1C
#define MOT_THR            0x1F
#define MOT_DUR            0x20
#define MOT_DETECT_CTRL    0x69
#define WHO_AM_I           0x75

// ================ BLE 配置 ================
#define SERVICE_UUID           "5d9f680d-aa9a-43d7-9d88-34049e7663e0"
#define CHAR_UUID_RX_FROM_PC   "b1c2e973-65d0-4349-8dbe-fa4093747d65"
#define CHAR_UUID_TX_TO_PC     "bcf0e6da-9d88-4497-bad3-2fc93acb2f78"
#define DEVICE_NAME            "ESP32S3_BLE"

typedef enum{
  ACTIVE,
  LIGHT_SLEEP,
  DEEP_SLEEP,
}State;

typedef enum{
  MOTION_WAKE,
  MOTION_DELAY,
  CONNECT,
  DISCONTECT,
  NONE,
}Event;

// RTC 保存变量
RTC_DATA_ATTR int bootCount = 0;       // 深度睡眠唤醒计数器
RTC_DATA_ATTR int lightWakeCount = 0;  // 浅睡眠唤醒计数
RTC_DATA_ATTR int timeoutCounter = 0;  // 20秒超时计数器
RTC_DATA_ATTR bool motionDetected = false;
RTC_DATA_ATTR bool isMonitoring = false;

// LED 引脚 (需求1.4) - GPIO15、GPIO16、GPIO17
const int GREEN_LED_PIN  = 15;   // 
const int YELLOW_LED_PIN = 16;   // 
const int RED_LED_PIN    = 17;   // 

// BLE 状态标志
bool bleConnected = false;

void enterDeepSleep();

// ================ BLE 回调 ================
class ServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    bleConnected = true;
    Serial.println("[BLE] 客户端已连接，保持唤醒");
  }
  void onDisconnect(BLEServer* pServer) {
    bleConnected = false;
    Serial.println("[BLE] 客户端断开，准备睡眠");
    timeoutCounter == 10;
    motionDetected = false;
    isMonitoring = false;
    enterDeepSleep();
  }
};


void setupBLE() {
  // 创建一个 BLE 设备
  BLEDevice::init(DEVICE_NAME);

  // 创建一个 BLE 服务
  BLEServer* pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());
  BLEService* pService = pServer->createService(SERVICE_UUID);
  
  BLECharacteristic* pRx = pService->createCharacteristic(CHAR_UUID_RX_FROM_PC, 
                                 BLECharacteristic::PROPERTY_WRITE);
  BLECharacteristic* pTx = pService->createCharacteristic(CHAR_UUID_TX_TO_PC, 
                                 BLECharacteristic::PROPERTY_NOTIFY);
  pTx->addDescriptor(new BLE2902());

  pService->start();
  BLEAdvertising* pAdv = BLEDevice::getAdvertising();
  pAdv->addServiceUUID(SERVICE_UUID);
  pAdv->setScanResponse(false);
  pAdv->start();
  Serial.println("[BLE] 广播已启动");
}

// ================ I2C 通信 ================
void mpuWrite(uint8_t reg, uint8_t data) {
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(reg);
  Wire.write(data);
  Wire.endTransmission();
}
uint8_t mpuRead(uint8_t reg) {
  Wire.beginTransmission(MPU6050_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU6050_ADDR, 1);
  return Wire.read();
}

// ================ MPU 初始化 ================
void initMPU() {
  if (mpuRead(WHO_AM_I) != 0x68) {
    Serial.println("[错误] 未找到 MPU6050！");
    while (1) delay(10);
  }
  mpuWrite(PWR_MGMT_1, 0x80);
  delay(100);
  mpuWrite(PWR_MGMT_1, 0x00);
  delay(10);

  mpuWrite(MOT_THR, isMonitoring ? DELAY_THRESHOLD : WAKE_THRESHOLD);
  mpuWrite(ACCEL_CONFIG, 0x01);      // ±4g
  mpuWrite(MOT_DUR, MOTION_DURATION);
  mpuWrite(INT_PIN_CFG, 0x80);       // 低电平有效
  mpuWrite(INT_ENABLE, 0x40);        // 使能运动中断
  mpuWrite(MOT_DETECT_CTRL, 0x15);   // XYZ 轴检测
  mpuWrite(0x6B, 0x08);              // 关闭温度传感器
  mpuWrite(0x6C, 0x07);              // 关闭陀螺仪
}

// ================ 睡眠管理 ================
void enterDeepSleep() {
  Serial.println("进入深度睡眠");
  delay(50);
  Serial.flush();
  esp_sleep_enable_ext0_wakeup((gpio_num_t)MPU6050_INT_PIN, LOW);
  esp_deep_sleep_start();
}

void enterLightSleep() {
  esp_sleep_enable_timer_wakeup(LIGHT_SLEEP_TIME);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)MPU6050_INT_PIN, LOW);
  esp_light_sleep_start();
}

// ================ 主逻辑 ================
void setup() {
  Serial.begin(115200);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(YELLOW_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(YELLOW_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);

  // 初始化 I2C 和 MPU
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, 400000);
  initMPU();

  // 检查唤醒原因
  esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();

  if (wakeCause == ESP_SLEEP_WAKEUP_UNDEFINED) {
    // 首次上电
    digitalWrite(YELLOW_LED_PIN, HIGH);
    Serial.println("\n系统初始化完成");
    delay(2000);
    digitalWrite(YELLOW_LED_PIN, LOW);
    enterDeepSleep();
  }
  // 运动触发唤醒处理
  if (wakeCause == ESP_SLEEP_WAKEUP_EXT0) {
    motionDetected = true;
    isMonitoring   = true;
    timeoutCounter = 0; // 重置超时计数器
    digitalWrite(GREEN_LED_PIN, HIGH);
    Serial.println("\n运动检测唤醒 进入浅度睡眠循环");
    mpuRead(INT_STATUS); // 清除中断标志
    delay(1000);
    digitalWrite(GREEN_LED_PIN, LOW);
    bootCount++;
    Serial.printf("深度睡眠第%d次唤醒\n", bootCount);
  }

  // 循环进入浅度睡眠，直到检测到运动或 BLE 连接
  setupBLE();

  // 浅度睡眠循环
  while (!bleConnected && motionDetected) {
    enterLightSleep();

    // 获取唤醒原因
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    
    if (cause == ESP_SLEEP_WAKEUP_EXT0) {
      timeoutCounter = 0; // 检测到运动，重置计数器
      mpuRead(INT_STATUS); // 清除中断标志
      Serial.println("检测到新运动，重置20秒计时");
    }
    else if (cause == ESP_SLEEP_WAKEUP_TIMER) {
      timeoutCounter++;
      Serial.printf("[浅睡] 定时唤醒 %d/10\n", timeoutCounter);
    }

    if (timeoutCounter >= 10) {
      Serial.println("30 秒内无活动，返回深度睡眠");
      motionDetected = false;
      isMonitoring = false;
      //break;
    }

    // 状态指示
    lightWakeCount++;
    digitalWrite(RED_LED_PIN, HIGH);
    Serial.printf("浅度睡眠第%d次唤醒\n", lightWakeCount);
    delay(500);
    digitalWrite(RED_LED_PIN, LOW);
  }

  // 如果 BLE 已连接，进入常亮闪烁模式
  if (bleConnected) {
    Serial.println("进入 BLE 连接闪烁模式");
    // 不再睡眠，进入连接保持循环
    while (bleConnected) {
      // 三色灯同步 1 s 周期闪烁
      digitalWrite(GREEN_LED_PIN, HIGH);
      digitalWrite(YELLOW_LED_PIN, HIGH);
      digitalWrite(RED_LED_PIN, HIGH);
      delay(500);
      digitalWrite(GREEN_LED_PIN, LOW);
      digitalWrite(YELLOW_LED_PIN, LOW);
      digitalWrite(RED_LED_PIN, LOW);
      delay(500);
    }
  }
  
  // 断开后重启进入深度睡眠
  enterDeepSleep();
}

void loop() {
  // 所有逻辑均在 setup 中完成
}

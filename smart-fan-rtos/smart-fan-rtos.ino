/*
 * ============================================================
 *              QUẠT THÔNG MINH - SMART FAN (FreeRTOS)
 * ============================================================
 * Mô tả: Điều khiển quạt với chức năng phun sương FM8118
 *        Sử dụng FreeRTOS để quản lý đa tác vụ
 *
 * Flow hoạt động:
 *   1. Cảm biến phát hiện người (PIN_DETECT_PERSON):
 *      - Có người (HIGH) + PIN_SWITCH (LOW): Bật quạt, đọc ADC, xuất PWM
 *      - Có người (HIGH) + PIN_SWITCH (HIGH): Chỉ bật LED_RED, tắt quạt
 *      - Không có người (LOW): Standby, tắt quạt
 *
 *   2. Nút nhấn phun sương (BTN):
 *      - PIN_SWITCH = HIGH: Luôn tắt phun sương
 *      - PIN_SWITCH = LOW: Toggle bật/tắt phun sương
 *
 * Các Task:
 *   - TaskPersonDetect: Phát hiện người + điều khiển quạt + LED trạng thái
 *   - TaskButton      : Xử lý nút nhấn bật/tắt phun sương
 *   - TaskLedMist     : Cập nhật LED chỉ thị phun sương
 * ============================================================
 */

#include <Arduino_FreeRTOS.h>
#include <semphr.h>

// ============================================================
//                      ĐỊNH NGHĨA CHÂN
// ============================================================

// --- Cảm biến & Công tắc ---
#define PIN_DETECT_PERSON  2    // Cảm biến phát hiện người (HIGH = có người)
#define PIN_SWITCH         3    // Công tắc chế độ (LOW = bật quạt, HIGH = standby)
#define BTN                4    // Nút bật/tắt phun sương (LOW = nhấn)

// --- Điều khiển phun sương FM8118 ---
#define EN_PHUN_SUONG1     6    // Enable phun sương 1
#define EN_PHUN_SUONG2     A3   // Enable phun sương 2

// --- Điều khiển quạt ---
#define EN_FAN1            7    // Enable motor quạt 1
#define EN_FAN2            8    // Enable motor quạt 2
#define PWM1               10   // PWM điều tốc quạt 1
#define PWM2               9    // PWM điều tốc quạt 2
#define PIN_POT            A5   // Biến trở điều chỉnh tốc độ

// --- LED chỉ thị ---
#define LED_PHUN_SUONG     12   // LED báo phun sương (Active-Low)
#define LED_RED            A1   // LED đỏ - báo chế độ standby
#define LED_GREEN          A2   // LED xanh - báo quạt đang chạy

// ============================================================
//                      HẰNG SỐ ĐIỀU KHIỂN
// ============================================================

#define LED_ON             LOW      // LED sáng (Active-Low)
#define LED_OFF            HIGH     // LED tắt (Active-Low)
#define FAN_ON             LOW      // Quạt bật (Active-Low)
#define FAN_OFF            HIGH     // Quạt tắt (Active-Low)
#define MIST_ON            LOW      // Phun sương bật (xung LOW)
#define MIST_OFF           HIGH     // Phun sương tắt
#define MIST_PULSE_MS      150      // Thời gian nhấn nút (ms)
#define MIST_DELAY_MS      200      // Thời gian chờ giữa các lần nhấn (ms)

#define BTN_DEBOUNCE_MS    50       // Thời gian chống rung nút (ms)
#define TASK_PERSON_MS     50       // Chu kỳ task phát hiện người
#define TASK_BUTTON_MS     20       // Chu kỳ task nút nhấn
#define TASK_LED_MS        100      // Chu kỳ task LED
#define PERSON_LEAVE_DELAY 2000     // Delay 2 giây trước khi tắt quạt khi người rời đi

// ============================================================
//                      BIẾN CHIA SẺ (Shared Variables)
// ============================================================

volatile bool personDetected = false;   // Có người hay không
volatile bool switchMode     = false;   // Chế độ switch (true = bật quạt khi LOW)
volatile bool mistState      = false;   // Trạng thái phun sương (true = ON)

// Mutex bảo vệ biến chia sẻ
SemaphoreHandle_t xMutex;

// ============================================================
//                      KHAI BÁO TASK
// ============================================================

void TaskPersonDetect(void *pvParameters);
void TaskButton(void *pvParameters);
void TaskLedMist(void *pvParameters);

// ============================================================
//                  HÀM ĐIỀU KHIỂN PHUN SƯƠNG
// ============================================================

/**
 * Gửi 1 xung điều khiển FM8118 (mô phỏng nhấn nút 1 lần)
 * Mỗi xung = 1 toggle trạng thái FM8118
 */
void pressFM8118() {
  digitalWrite(EN_PHUN_SUONG1, MIST_ON);   // Nhấn nút
  digitalWrite(EN_PHUN_SUONG2, MIST_ON);
  vTaskDelay(pdMS_TO_TICKS(MIST_PULSE_MS));

  digitalWrite(EN_PHUN_SUONG1, MIST_OFF);  // Nhả nút
  digitalWrite(EN_PHUN_SUONG2, MIST_OFF);
}

/**
 * Tắt toàn bộ hệ thống quạt
 */
void turnOffFan() {
  digitalWrite(EN_FAN1, FAN_OFF);
  digitalWrite(EN_FAN2, FAN_OFF);
  analogWrite(PWM1, 0);
  analogWrite(PWM2, 0);
}

/**
 * Bật quạt với tốc độ PWM
 */
void turnOnFan(int pwmValue) {
  digitalWrite(EN_FAN1, FAN_ON);
  digitalWrite(EN_FAN2, FAN_ON);
  analogWrite(PWM1, pwmValue);
  analogWrite(PWM2, pwmValue);
}

// ============================================================
//                          SETUP
// ============================================================

void setup() {
  Serial.begin(9600);
  // Bỏ while(!Serial) để không bị block khi không có Serial Monitor

  // --- Cấu hình OUTPUT ---
  pinMode(LED_PHUN_SUONG, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);

  pinMode(EN_PHUN_SUONG1, OUTPUT);
  pinMode(EN_PHUN_SUONG2, OUTPUT);

  pinMode(PWM1, OUTPUT);
  pinMode(PWM2, OUTPUT);
  pinMode(EN_FAN1, OUTPUT);
  pinMode(EN_FAN2, OUTPUT);

  // --- Cấu hình INPUT ---
  pinMode(PIN_DETECT_PERSON, INPUT);
  pinMode(PIN_SWITCH, INPUT_PULLUP);
  pinMode(BTN, INPUT_PULLUP);

  // --- Trạng thái khởi động: TẤT CẢ TẮT ---
  digitalWrite(EN_PHUN_SUONG1, MIST_OFF);
  digitalWrite(EN_PHUN_SUONG2, MIST_OFF);
  digitalWrite(EN_FAN1, FAN_OFF);
  digitalWrite(EN_FAN2, FAN_OFF);
  digitalWrite(LED_PHUN_SUONG, LED_OFF);
  digitalWrite(LED_RED, LED_OFF);
  digitalWrite(LED_GREEN, LED_OFF);

  // --- Nháy LED xanh 2 lần: đánh dấu phiên bản đặc biệt ---
  // Dùng busy-wait thay vì delay() để tránh xung đột với FreeRTOS
  unsigned long t;
  for (int i = 0; i < 2; i++) {
    digitalWrite(LED_GREEN, LED_ON);
    t = millis(); while (millis() - t < 150);
    digitalWrite(LED_GREEN, LED_OFF);
    t = millis(); while (millis() - t < 150);
  }

  // --- Tạo Mutex ---
  xMutex = xSemaphoreCreateMutex();

  // --- Tạo các Task ---
  xTaskCreate(TaskPersonDetect, "Person", 128, NULL, 3, NULL);
  xTaskCreate(TaskButton,       "Button", 128, NULL, 3, NULL);
  xTaskCreate(TaskLedMist,      "Led",    128, NULL, 1, NULL);

  Serial.println(F("Smart Fan - FreeRTOS Started"));
}

// ============================================================
//                          LOOP
// ============================================================

void loop() {
  // FreeRTOS quản lý - không dùng loop
}

// ============================================================
//        TASK 1: PHÁT HIỆN NGƯỜI + ĐIỀU KHIỂN QUẠT
// ============================================================

void TaskPersonDetect(void *pvParameters) {
  (void) pvParameters;

  bool hasPerson;
  bool swMode;
  bool lastPersonState = false;
  bool lastSwitchState = false;
  bool stateChanged;
  bool fanRunning = false;           // Quạt đang chạy hay không
  unsigned long leaveTime = 0;       // Thời điểm người rời đi
  bool waitingToTurnOff = false;     // Đang chờ tắt quạt
  int adcValue, pwmValue;

  // Khởi tạo LED ban đầu: Đỏ sáng, Xanh tắt
  digitalWrite(LED_RED, LED_ON);
  digitalWrite(LED_GREEN, LED_OFF);

  for (;;) {
    // Đọc cảm biến và công tắc
    hasPerson = (digitalRead(PIN_DETECT_PERSON) == HIGH);
    swMode = (digitalRead(PIN_SWITCH) == LOW);  // LOW = bật quạt

    // Kiểm tra có thay đổi trạng thái không
    stateChanged = (hasPerson != lastPersonState) || (swMode != lastSwitchState);

    // Cập nhật biến chia sẻ
    if (xSemaphoreTake(xMutex, portMAX_DELAY) == pdTRUE) {
      personDetected = hasPerson;
      switchMode = swMode;
      xSemaphoreGive(xMutex);
    }

    // --------------------------------------------------------
    //                    CÓ NGƯỜI + SWITCH LOW (bật quạt)
    // --------------------------------------------------------
    if (hasPerson && swMode) {
      // Hủy chờ tắt nếu người quay lại
      waitingToTurnOff = false;

      // Đọc ADC, xuất PWM
      adcValue = analogRead(PIN_POT);
      pwmValue = map(adcValue, 0, 1023, 0, 255);
      turnOnFan(pwmValue);
      fanRunning = true;

      // Chỉ cập nhật LED khi thay đổi trạng thái
      if (stateChanged) {
        digitalWrite(LED_GREEN, LED_ON);
        digitalWrite(LED_RED, LED_OFF);
        Serial.println(F("Fan ON"));
      }

      // Debug PWM liên tục
      Serial.print(F("PWM: "));
      Serial.println(pwmValue);
    }

    // --------------------------------------------------------
    //            CÓ NGƯỜI + SWITCH HIGH (standby)
    // --------------------------------------------------------
    else if (hasPerson && !swMode) {
      // Hủy chờ tắt
      waitingToTurnOff = false;

      turnOffFan();
      fanRunning = false;

      // Ép tắt phun sương nếu đang bật
      if (mistState) {
        pressFM8118();
        mistState = false;
        Serial.println(F("Switch OFF -> FM8118 OFF"));
      }

      // Chỉ cập nhật LED khi thay đổi trạng thái
      if (stateChanged) {
        digitalWrite(LED_RED, LED_ON);
        digitalWrite(LED_GREEN, LED_OFF);
        Serial.println(F("Standby Mode - Fan OFF"));
      }
    }

    // --------------------------------------------------------
    //                  KHÔNG CÓ NGƯỜI
    // --------------------------------------------------------
    else {
      // Nếu quạt đang chạy và vừa mới không có người -> bắt đầu đếm delay
      if (fanRunning && !waitingToTurnOff) {
        waitingToTurnOff = true;
        leaveTime = millis();
        Serial.println(F("Person left - waiting 2s..."));
      }

      // Kiểm tra đã hết thời gian delay chưa
      if (waitingToTurnOff) {
        if (millis() - leaveTime >= PERSON_LEAVE_DELAY) {
          // Hết 2 giây -> tắt quạt
          turnOffFan();
          fanRunning = false;
          waitingToTurnOff = false;

          // Tắt phun sương nếu đang bật
          if (mistState) {
            pressFM8118();
            mistState = false;
            Serial.println(F("No person -> FM8118 OFF"));
          }

          // Cập nhật LED
          digitalWrite(LED_RED, LED_ON);
          digitalWrite(LED_GREEN, LED_OFF);
          Serial.println(F("No person - Fan OFF"));
        }
        // Trong thời gian chờ, quạt vẫn chạy bình thường
        else if (swMode) {
          adcValue = analogRead(PIN_POT);
          pwmValue = map(adcValue, 0, 1023, 0, 255);
          turnOnFan(pwmValue);
        }
      }
      else {
        // Quạt đã tắt rồi, chỉ cập nhật LED nếu cần
        if (stateChanged) {
          digitalWrite(LED_RED, LED_ON);
          digitalWrite(LED_GREEN, LED_OFF);
        }
      }
    }

    lastPersonState = hasPerson;
    lastSwitchState = swMode;

    vTaskDelay(pdMS_TO_TICKS(TASK_PERSON_MS));
  }
}

// ============================================================
//            TASK 2: XỬ LÝ NÚT NHẤN PHUN SƯƠNG
// ============================================================

void TaskButton(void *pvParameters) {
  (void) pvParameters;

  bool lastBtnState = HIGH;
  unsigned long lastBtnTime = 0;

  for (;;) {
    bool btnState = digitalRead(BTN);
    unsigned long now = millis();

    // Chỉ xử lý khi switch ON (có người + quạt chạy)
    if (switchMode) {
      // Phát hiện cạnh xuống + đã hết thời gian khóa
      if (btnState == LOW && lastBtnState == HIGH) {
        if (now - lastBtnTime >= BTN_DEBOUNCE_MS) {

          pressFM8118();                // Gửi 1 xung DUY NHẤT
          mistState = !mistState;       // Đảo trạng thái

          lastBtnTime = now;            // Khóa nút
          Serial.println(mistState ? F("FM8118 ON") : F("FM8118 OFF"));
        }
      }
    }

    lastBtnState = btnState;
    vTaskDelay(pdMS_TO_TICKS(TASK_BUTTON_MS));
  }
}

// ============================================================
//            TASK 3: CẬP NHẬT LED PHUN SƯƠNG
// ============================================================

void TaskLedMist(void *pvParameters) {
  (void) pvParameters;

  bool isMistOn = false;  // Khởi tạo = false để LED tắt ban đầu

  for (;;) {
    // Đọc trạng thái phun sương
    if (xSemaphoreTake(xMutex, portMAX_DELAY) == pdTRUE) {
      isMistOn = mistState;
      xSemaphoreGive(xMutex);
    }

    // LED đồng bộ với trạng thái phun sương
    digitalWrite(LED_PHUN_SUONG, isMistOn ? LED_ON : LED_OFF);

    vTaskDelay(pdMS_TO_TICKS(TASK_LED_MS));
  }
}

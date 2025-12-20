/*
 * ============================================================
 *                    QUẠT THÔNG MINH - SMART FAN
 * ============================================================
 * Mô tả: Điều khiển quạt với chức năng phun sương FM8118
 *
 * Chức năng:
 *   - Bật/tắt quạt qua công tắc chính
 *   - Điều chỉnh tốc độ quạt bằng biến trở
 *   - Bật/tắt phun sương bằng nút nhấn
 *   - LED chỉ thị trạng thái hoạt động
 * ============================================================
 */

// ============================================================
//                      ĐỊNH NGHĨA CHÂN
// ============================================================

// --- Nút nhấn & Công tắc ---
#define BTN         4       // Nút bật/tắt phun sương
#define PIN_SWITCH  3       // Công tắc ON/OFF chính của biến trở

// --- Điều khiển phun sương FM8118 ---
#define EN_PHUN_SUONG1  6   // Enable phun sương 1
#define EN_PHUN_SUONG2  A3  // Enable phun sương 2

// --- Điều khiển quạt ---
#define EN_FAN1     7       // Enable motor quạt 1
#define EN_FAN2     8       // Enable motor quạt 2
#define PWM1        10      // PWM điều tốc quạt 1
#define PWM2        9       // PWM điều tốc quạt 2
#define PIN_POT     A5      // Biến trở điều chỉnh tốc độ

// --- LED chỉ thị ---
#define LED_PHUN_SUONG  12  // LED báo phun sương (Active-Low)
#define LED_RED         A1  // LED đỏ - báo switch OFF
#define LED_GREEN       A2  // LED xanh - báo switch ON

// ============================================================
//                      HẰNG SỐ ĐIỀU KHIỂN
// ============================================================

#define LED_ON      0       // LED sáng (Active-Low)
#define LED_OFF     1       // LED tắt (Active-Low)
#define FAN_ON      0       // Quạt bật (Active-Low)
#define FAN_OFF     1       // Quạt tắt (Active-Low)

const unsigned long BTN_LOCK_TIME = 300;  // Thời gian chống rung nút (ms)

// ============================================================
//                      BIẾN TOÀN CỤC
// ============================================================

bool fm8118State   = false;   // Trạng thái phun sương: true = đang chạy
bool lastBtnState  = HIGH;    // Trạng thái nút lần đọc trước
unsigned long lastBtnTime = 0;// Thời điểm nhấn nút gần nhất

int adcValue = 0;             // Giá trị ADC từ biến trở
int pwmValue = 0;             // Giá trị PWM xuất ra quạt

// ============================================================
//                      HÀM ĐIỀU KHIỂN FM8118
// ============================================================

/**
 * Gửi xung điều khiển tới module FM8118
 * Tạo xung LOW 80ms để toggle trạng thái phun sương
 */
void pressFM8118() {
  digitalWrite(EN_PHUN_SUONG1, LOW);
  digitalWrite(EN_PHUN_SUONG2, LOW);
  delay(80);
  digitalWrite(EN_PHUN_SUONG1, HIGH);
  digitalWrite(EN_PHUN_SUONG2, HIGH);
}

// ============================================================
//                          SETUP
// ============================================================

void setup() {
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
  pinMode(PIN_SWITCH, INPUT_PULLUP);
  pinMode(BTN, INPUT_PULLUP);

  // --- Trạng thái khởi động: TẤT CẢ TẮT ---
  digitalWrite(EN_PHUN_SUONG1, HIGH);   // Phun sương tắt
  digitalWrite(EN_PHUN_SUONG2, HIGH);

  digitalWrite(EN_FAN1, FAN_OFF);       // Quạt tắt
  digitalWrite(EN_FAN2, FAN_OFF);

  digitalWrite(LED_PHUN_SUONG, HIGH);   // LED phun sương tắt
  digitalWrite(LED_RED, LED_ON);        // LED đỏ sáng (switch OFF)
  digitalWrite(LED_GREEN, LED_OFF);     // LED xanh tắt

  Serial.begin(9600);
}

// ============================================================
//                          LOOP
// ============================================================

void loop() {
  // Đọc trạng thái công tắc chính
  bool switchON = (digitalRead(PIN_SWITCH) == LOW);

  // --------------------------------------------------------
  //                    CHẾ ĐỘ: SWITCH OFF
  // --------------------------------------------------------
  if (!switchON) {
    // Tự động tắt phun sương nếu đang bật
    if (fm8118State) {
      pressFM8118();
      fm8118State = false;
      Serial.println("Switch OFF -> FM8118 OFF");
    }

    // Tắt quạt
    digitalWrite(EN_FAN1, FAN_OFF);
    digitalWrite(EN_FAN2, FAN_OFF);
    analogWrite(PWM1, 0);
    analogWrite(PWM2, 0);

    // LED: Đỏ sáng, Xanh tắt
    digitalWrite(LED_RED, LED_ON);
    digitalWrite(LED_GREEN, LED_OFF);
  }

  // --------------------------------------------------------
  //                    CHẾ ĐỘ: SWITCH ON
  // --------------------------------------------------------
  else {
    // LED: Đỏ tắt, Xanh sáng
    digitalWrite(LED_RED, LED_OFF);
    digitalWrite(LED_GREEN, LED_ON);

    // Bật quạt
    digitalWrite(EN_FAN1, FAN_ON);
    digitalWrite(EN_FAN2, FAN_ON);

    // Điều chỉnh tốc độ quạt theo biến trở
    adcValue = analogRead(PIN_POT);
    pwmValue = map(adcValue, 0, 1023, 0, 255);
    analogWrite(PWM1, pwmValue);
    analogWrite(PWM2, pwmValue);

    // ---- Xử lý nút nhấn phun sương (có chống rung) ----
    bool btnState = digitalRead(BTN);
    unsigned long now = millis();

    // Phát hiện cạnh xuống (nhấn nút) + đã hết thời gian khóa
    if (btnState == LOW && lastBtnState == HIGH) {
      if (now - lastBtnTime >= BTN_LOCK_TIME) {
        pressFM8118();                // Gửi xung toggle
        fm8118State = !fm8118State;   // Đảo trạng thái
        lastBtnTime = now;            // Cập nhật thời gian khóa

        Serial.println(fm8118State ? "FM8118 ON" : "FM8118 OFF");
      }
    }
    lastBtnState = btnState;
  }

  // --------------------------------------------------------
  //              CẬP NHẬT LED PHUN SƯƠNG
  // --------------------------------------------------------
  // LED sáng khi: Switch ON VÀ phun sương đang chạy
  digitalWrite(LED_PHUN_SUONG, (switchON && fm8118State) ? LOW : HIGH);
}

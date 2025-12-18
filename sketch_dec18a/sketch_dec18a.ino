// ===== Khai báo chân =====
#define BTN   4
#define UEN1  6
#define UEN2  A3
#define ledu  12

const int led1       = A1;
const int led2       = A2;
const int pinBienTro = A5;
const int pinPWM2    = 9;
const int pinPWM     = 10;
const int pinSwitch  = 3;
const int pinEN1     = 7;
const int pinEN2     = 8;

// ===== Biến =====
int giaTriADC = 0;
int giaTriPWM = 0;

bool lastButtonState = HIGH;
bool lastSwitchState = HIGH;

// true = FM8118 ON | false = FM8118 OFF
bool fm8118State = false;

// ===== Hàm nhấn KEY FM8118 =====
void pressFM8118() {
  digitalWrite(UEN1, LOW);
  digitalWrite(UEN2, LOW);
  delay(80);
  digitalWrite(UEN1, HIGH);
  digitalWrite(UEN2, HIGH);
}

void setup() {
  pinMode(led1, OUTPUT);
  pinMode(led2, OUTPUT);
  pinMode(ledu, OUTPUT);
  pinMode(UEN1, OUTPUT);
  pinMode(UEN2, OUTPUT);
  pinMode(pinPWM, OUTPUT);
  pinMode(pinPWM2, OUTPUT);
  pinMode(pinEN1, OUTPUT);
  pinMode(pinEN2, OUTPUT);

  pinMode(pinSwitch, INPUT_PULLUP);
  pinMode(BTN, INPUT_PULLUP);

  // ===== Mặc định: FM8118 OFF =====
  digitalWrite(UEN1, HIGH);
  digitalWrite(UEN2, HIGH);
  digitalWrite(ledu, LOW);

  digitalWrite(pinEN1, HIGH);
  digitalWrite(pinEN2, HIGH);

  Serial.begin(9600);
}

void loop() {
  bool switchON = (digitalRead(pinSwitch) == LOW);

  // ===== PHÁT HIỆN pinSwitch: ON → OFF =====
  if (lastSwitchState == true && switchON == false) {

    // nếu FM8118 đang ON → gửi xung TẮT
    if (fm8118State) {
      pressFM8118();
      fm8118State = false;
      Serial.println("pinSwitch OFF -> press KEY to turn FM8118 OFF");
    }
  }
  lastSwitchState = switchON;

  // ===== pinSwitch OFF =====
  if (!switchON) {
    // EN + PWM OFF
    digitalWrite(pinEN1, HIGH);
    digitalWrite(pinEN2, HIGH);
    analogWrite(pinPWM, 0);
    analogWrite(pinPWM2, 0);

    digitalWrite(led1, LOW);
    digitalWrite(led2, HIGH);
    digitalWrite(ledu, LOW);

    lastButtonState = HIGH;
    return;
  }

  // ===== pinSwitch ON =====
  digitalWrite(led1, HIGH);
  digitalWrite(led2, LOW);

  digitalWrite(pinEN1, LOW);
  digitalWrite(pinEN2, LOW);

  giaTriADC = analogRead(pinBienTro);
  giaTriPWM = map(giaTriADC, 0, 1023, 0, 255);
  analogWrite(pinPWM, giaTriPWM);
  analogWrite(pinPWM2, giaTriPWM);

  // ===== BTN TOGGLE FM8118 =====
  bool buttonState = digitalRead(BTN);
  if (lastButtonState == HIGH && buttonState == LOW) {
    delay(20);
    if (digitalRead(BTN) == LOW) {

      pressFM8118();
      fm8118State = !fm8118State;

      Serial.println(fm8118State ?
        "BTN -> FM8118 ON" :
        "BTN -> FM8118 OFF");
    }
  }
  lastButtonState = buttonState;

  // ===== LED PHẢN ÁNH ĐÚNG TRẠNG THÁI IC =====
  digitalWrite(ledu, fm8118State ? 0 : 1);
}
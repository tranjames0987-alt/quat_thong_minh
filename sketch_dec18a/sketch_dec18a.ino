// ===== Khai báo chân =====
#define BTN   4    // PD4
#define UEN1  6    // PD6
#define UEN2  A3   // PC3
#define ledu  12

const int led1 = A1;
const int led2 = A2;
const int pinBienTro = A5;
const int pinPWM2    = 9;
const int pinPWM     = 10;
const int pinSwitch  = 3;
const int pinEN1     = 7;
const int pinEN2     = 8;

// ===== Biến =====
int giaTriADC = 0;
int giaTriPWM = 0;

bool lastButtonState  = HIGH;
bool currentState     = HIGH;   
bool lastSwitchState  = HIGH;

void setup() {
  pinMode(led1, OUTPUT);
  digitalWrite(led1, HIGH);

  pinMode(led2, OUTPUT);
  digitalWrite(led2, LOW);

  pinMode(ledu, OUTPUT);
  digitalWrite(ledu, HIGH);   

  pinMode(pinPWM, OUTPUT);
  digitalWrite(pinPWM, LOW);
  pinMode(pinPWM2, OUTPUT);
  digitalWrite(pinPWM2, LOW);

  pinMode(pinEN1, OUTPUT);
  digitalWrite(pinEN1, HIGH);

  pinMode(pinEN2, OUTPUT);
  digitalWrite(pinEN2, HIGH);

  pinMode(UEN1, OUTPUT);
  digitalWrite(UEN1, HIGH);   

  pinMode(UEN2, OUTPUT);
  digitalWrite(UEN2, HIGH);     

  pinMode(pinSwitch, INPUT_PULLUP);
  pinMode(BTN, INPUT_PULLUP);

  Serial.begin(9600);
}

void loop() {
  // ===== Đọc trạng thái pinSwitch =====
  bool switchON = (digitalRead(pinSwitch) == LOW);

  // ===== pinSwitch ON → OFF: RESET về mặc định HIGH =====
  if (lastSwitchState == LOW && switchON == false) {
    currentState = HIGH;

    digitalWrite(UEN1, HIGH);
    digitalWrite(UEN2, HIGH);
    digitalWrite(ledu, HIGH);

    Serial.println("pinSwitch OFF -> Reset UEN & ledu = HIGH");
  }

  lastSwitchState = switchON;

  // ===== XỬ LÝ ENABLE =====
  if (switchON) {
    digitalWrite(led1, HIGH);
    digitalWrite(led2, LOW);

    digitalWrite(pinEN1, LOW);
    digitalWrite(pinEN2, LOW);

    giaTriADC = analogRead(pinBienTro);
    giaTriPWM = map(giaTriADC, 0, 1023, 0, 255);
    analogWrite(pinPWM, giaTriPWM);
    analogWrite(pinPWM2, giaTriPWM);
  } else {
    digitalWrite(led1, LOW);
    digitalWrite(led2, HIGH);

    digitalWrite(pinEN1, HIGH);
    digitalWrite(pinEN2, HIGH);

    analogWrite(pinPWM, 0);
  }

  // ===== BTN CHỈ HOẠT ĐỘNG KHI pinSwitch = ON =====
  bool buttonState = digitalRead(BTN);

  if (switchON) {
    if (lastButtonState == HIGH && buttonState == LOW) {
      delay(20);
      if (digitalRead(BTN) == LOW) {
        currentState = !currentState;

        digitalWrite(UEN1, currentState);
        digitalWrite(UEN2, currentState);
        digitalWrite(ledu, currentState);

        Serial.print("BTN pressed -> UEN = ");
        Serial.println(currentState ? "HIGH" : "LOW");
      }
    }
  }

  lastButtonState = buttonState;
}
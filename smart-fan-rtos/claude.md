# Quạt Thông Minh - Tài Liệu Kỹ Thuật

## Tổng Quan

Hệ thống quạt thông minh sử dụng Arduino với FreeRTOS, tích hợp:
- Cảm biến phát hiện người
- Điều chỉnh tốc độ bằng biến trở
- Phun sương FM8118
- LED chỉ thị trạng thái

---

## Sơ Đồ Chân

### Input
| Chân | Tên | Chức năng | Mức tích cực |
|------|-----|-----------|--------------|
| D2 | PIN_DETECT_PERSON | Cảm biến người | HIGH = có người |
| D3 | PIN_SWITCH | Công tắc chế độ | LOW = bật quạt |
| D4 | BTN | Nút phun sương | LOW = nhấn |
| A5 | PIN_POT | Biến trở tốc độ | 0-1023 ADC |

### Output
| Chân | Tên | Chức năng | Mức tích cực |
|------|-----|-----------|--------------|
| D6 | EN_PHUN_SUONG1 | Điều khiển FM8118 #1 | LOW = kích |
| A3 | EN_PHUN_SUONG2 | Điều khiển FM8118 #2 | LOW = kích |
| D7 | EN_FAN1 | Enable quạt 1 | LOW = bật |
| D8 | EN_FAN2 | Enable quạt 2 | LOW = bật |
| D9 | PWM2 | Tốc độ quạt 2 | 0-255 |
| D10 | PWM1 | Tốc độ quạt 1 | 0-255 |
| D12 | LED_PHUN_SUONG | LED báo phun sương | LOW = sáng |
| A1 | LED_RED | LED standby | LOW = sáng |
| A2 | LED_GREEN | LED quạt chạy | LOW = sáng |

---

## Flow Hoạt Động

### 1. Phát Hiện Người + Điều Khiển Quạt

```
PIN_DETECT_PERSON
       │
       ▼
   ┌───────┐
   │Có người│ ────► HIGH
   └───┬───┘
       │
       ▼
   PIN_SWITCH?
       │
   ┌───┴───┐
   │       │
  LOW     HIGH
   │       │
   ▼       ▼
 BẬT     STANDBY
 QUẠT    (tắt quạt)
   │       │
   ├─ Đọc ADC      ├─ LED_RED sáng
   ├─ Xuất PWM     ├─ Tắt phun sương
   └─ LED_GREEN    └─ (nếu đang bật)
      sáng
```

```
PIN_DETECT_PERSON = LOW (Không có người)
       │
       ▼
   Chờ 2 giây
       │
       ▼
   ┌─────────┐
   │ Tắt quạt │
   │ Tắt mist │
   │ LED_RED  │
   └─────────┘
```

### 2. Nút Phun Sương (BTN)

Chỉ hoạt động khi `switchMode = true` (PIN_SWITCH = LOW, quạt đang chạy).

```
BTN nhấn (LOW)
     │
     ▼
switchMode?
     │
   ┌─┴─┐
  true false
   │     │
   ▼     ▼
Toggle  Bỏ qua
 mist
```

---

## IC FM8118 - Điều Khiển Phun Sương

### Chu kỳ 3 trạng thái

```
      1 xung        1 xung        1 xung
OFF ─────────► LEVEL1 ─────────► LEVEL2 ─────────► OFF
 ▲                                                  │
 └──────────────────────────────────────────────────┘
```

### Cách điều khiển

FM8118 được điều khiển bằng cách **mô phỏng nhấn nút**:
- Kéo chân EN_PHUN_SUONG xuống LOW trong 150ms
- Nhả ra (HIGH)
- Mỗi xung = chuyển sang trạng thái tiếp theo

```cpp
void pressFM8118() {
  digitalWrite(EN_PHUN_SUONG1, LOW);   // Nhấn
  digitalWrite(EN_PHUN_SUONG2, LOW);
  vTaskDelay(pdMS_TO_TICKS(150));      // Giữ 150ms

  digitalWrite(EN_PHUN_SUONG1, HIGH);  // Nhả
  digitalWrite(EN_PHUN_SUONG2, HIGH);
}
```

### Lưu ý quan trọng

Code hiện tại sử dụng `mistState` (boolean) để theo dõi ON/OFF, nhưng FM8118 có 3 trạng thái. Điều này có thể gây ra **mất đồng bộ**:

| Lần nhấn | FM8118 thực tế | mistState | Khớp? |
|----------|----------------|-----------|-------|
| 1 | OFF → LEVEL1 | true | ✓ |
| 2 | LEVEL1 → LEVEL2 | false | ✗ FM8118 vẫn ON |
| 3 | LEVEL2 → OFF | true | ✗ FM8118 đã OFF |

**Giải pháp khả thi:**
- Chỉ cho phép dùng LEVEL1 (1 xung bật, 2 xung tắt)
- Hoặc theo dõi `mistLevel` (0, 1, 2) thay vì boolean

---

## Kiến Trúc FreeRTOS

### Các Task

| Task | Priority | Chu kỳ | Chức năng |
|------|----------|--------|-----------|
| TaskPersonDetect | 3 | 50ms | Phát hiện người, điều khiển quạt, LED |
| TaskButton | 3 | 20ms | Xử lý nút nhấn phun sương |
| TaskLedMist | 1 | 100ms | Đồng bộ LED với trạng thái mist |

### Biến chia sẻ (protected by Mutex)

```cpp
volatile bool personDetected;  // Có người hay không
volatile bool switchMode;      // Chế độ switch
volatile bool mistState;       // Trạng thái phun sương
```

### Luồng dữ liệu

```
TaskPersonDetect ──────► personDetected ◄────── (đọc cảm biến)
        │                 switchMode
        │                     │
        ▼                     ▼
TaskButton ◄──────────── switchMode (kiểm tra trước khi toggle)
        │
        ▼
    mistState ──────────► TaskLedMist ──────► LED_PHUN_SUONG
```

---

## Hằng Số Quan Trọng

```cpp
#define MIST_PULSE_MS      150   // Thời gian xung FM8118 (ms)
#define BTN_DEBOUNCE_MS    50    // Chống rung nút (ms)
#define PERSON_LEAVE_DELAY 2000  // Delay trước khi tắt quạt (ms)
#define TASK_PERSON_MS     50    // Chu kỳ task phát hiện người
#define TASK_BUTTON_MS     20    // Chu kỳ task nút nhấn
#define TASK_LED_MS        100   // Chu kỳ task LED
```

---

## Bảng Trạng Thái LED

| Điều kiện | LED_RED | LED_GREEN | LED_PHUN_SUONG |
|-----------|---------|-----------|----------------|
| Không có người | Sáng | Tắt | Tắt |
| Có người + Switch HIGH (standby) | Sáng | Tắt | Tắt |
| Có người + Switch LOW (quạt chạy) | Tắt | Sáng | Theo mistState |

---

## Tự Động Tắt Phun Sương

Phun sương sẽ tự động tắt khi:
1. **Switch chuyển sang HIGH** (standby mode)
2. **Không có người** (sau 2 giây delay)

```cpp
if (mistState) {
  pressFM8118();      // Gửi 1 xung
  mistState = false;
}
```

---

## Files

| File | Mô tả |
|------|-------|
| `smart-fan-rtos.ino` | Code chính |
| `help.md` | Hướng dẫn sử dụng |
| `claude.md` | Tài liệu kỹ thuật (file này) |

# Quạt Thông Minh - Mô Tả Hoạt Động (FreeRTOS)

## Tổng Quan

Thiết bị là một quạt thông minh tích hợp:
- Cảm biến phát hiện người
- Điều chỉnh tốc độ quạt bằng biến trở
- Chức năng phun sương FM8118
- LED chỉ thị trạng thái

**Sử dụng FreeRTOS** để quản lý đa tác vụ trên Arduino Nano.

## Flow Hoạt Động

### 1. Cảm Biến Phát Hiện Người (PIN_DETECT_PERSON)

```
PIN_DETECT_PERSON = HIGH (Có người)
│
├─► PIN_SWITCH = HIGH
│   ├─► Đọc ADC từ biến trở
│   ├─► Tính toán giá trị PWM
│   ├─► Bật quạt EN_FAN1, EN_FAN2
│   ├─► Xuất PWM ra PWM1, PWM2
│   └─► LED_GREEN sáng
│
└─► PIN_SWITCH = LOW
    ├─► Tắt quạt hoàn toàn
    ├─► Tắt phun sương (nếu đang bật)
    └─► LED_RED sáng

PIN_DETECT_PERSON = LOW (Không có người)
├─► Tắt quạt hoàn toàn
├─► Tắt phun sương (nếu đang bật)
└─► Tắt cả 2 LED
```

### 2. Nút Nhấn Phun Sương (BTN)

```
BTN được nhấn (LOW)
│
├─► PIN_SWITCH = LOW
│   └─► Luôn tắt phun sương
│
└─► PIN_SWITCH = HIGH
    └─► Toggle (bật/tắt) phun sương
        └─► LED_PHUN_SUONG đồng bộ trạng thái
```

## Kiến Trúc FreeRTOS

### Các Task

| Task | Độ Ưu Tiên | Chu Kỳ | Chức Năng |
|------|------------|--------|-----------|
| TaskPersonDetect | 3 (cao) | 50ms | Phát hiện người + điều khiển quạt + LED trạng thái |
| TaskButton | 3 (cao) | 20ms | Xử lý nút nhấn bật/tắt phun sương (có debounce) |
| TaskLedMist | 1 (thấp) | 100ms | Cập nhật LED chỉ thị phun sương |

### Đồng Bộ Hóa

- Sử dụng **Mutex** để bảo vệ các biến chia sẻ:
  - `personDetected`: Trạng thái có người
  - `switchMode`: Trạng thái công tắc
  - `mistState`: Trạng thái phun sương

## Sơ Đồ Chân

| Chân | Chức Năng | Mức Tích Cực |
|------|-----------|--------------|
| D2   | Cảm biến phát hiện người | HIGH = có người |
| D3   | Công tắc chế độ | HIGH = bật quạt |
| D4   | Nút nhấn phun sương | LOW = nhấn |
| D6   | EN_PHUN_SUONG1 | Xung LOW 80ms |
| A3   | EN_PHUN_SUONG2 | Xung LOW 80ms |
| D7   | Enable motor quạt 1 | LOW = bật |
| D8   | Enable motor quạt 2 | LOW = bật |
| D9   | PWM điều khiển quạt 2 | 0-255 |
| D10  | PWM điều khiển quạt 1 | 0-255 |
| D12  | LED phun sương | LOW = sáng |
| A1   | LED_RED - standby | LOW = sáng |
| A2   | LED_GREEN - quạt chạy | LOW = sáng |
| A5   | Biến trở tốc độ | 0-1023 ADC |

## Bảng Trạng Thái LED

| Điều Kiện | LED_RED | LED_GREEN | LED_PHUN_SUONG |
|-----------|---------|-----------|----------------|
| Không có người | Tắt | Tắt | Tắt |
| Có người + Switch LOW | Sáng | Tắt | Tắt |
| Có người + Switch HIGH | Tắt | Sáng | Theo trạng thái mist |

## Yêu Cầu Thư Viện

Cài đặt qua Arduino Library Manager:
- **Arduino_FreeRTOS** by Richard Barry

## Lưu Ý Kỹ Thuật

- LED và quạt hoạt động theo logic **Active-Low**
- Nút nhấn sử dụng **INPUT_PULLUP** (nhấn = LOW)
- Cảm biến người sử dụng **INPUT** (có người = HIGH)
- FM8118 toggle bằng xung LOW 80ms
- Tự động tắt phun sương khi:
  - Không có người
  - Chuyển switch sang LOW
- Debug qua Serial 9600 baud

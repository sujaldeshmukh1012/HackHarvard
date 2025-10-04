Here’s the **pinout mapping** for the code I just gave (ESP32 + NEO-6M + SSD1306 OLED + LEDs + buzzer + button):

---

### **ESP32 Pin Connections**

| Component               | ESP32 Pin    | Direction | Function                                                           |
| ----------------------- | ------------ | --------- | ------------------------------------------------------------------ |
| **OLED (SSD1306 I²C)**  | GPIO21 (SDA) | Output    | I²C Data line                                                      |
|                         | GPIO22 (SCL) | Output    | I²C Clock line                                                     |
| **GPS (NEO-6M, UART1)** | GPIO16 (RX)  | Input     | Receives data from GPS TX                                          |
|                         | GPIO17 (TX)  | Output    | Sends data to GPS RX (optional, only if you need to configure GPS) |
| **Buzzer**              | GPIO25       | Output    | Active HIGH buzzer                                                 |
| **LED1**                | GPIO26       | Output    | Blinking indicator                                                 |
| **LED2**                | GPIO27       | Output    | Blinking indicator                                                 |
| **Button**              | GPIO14       | Input     | Pushbutton with internal pull-up (pressed = LOW)                   |

---

### **GPS Module Side (NEO-6M typical pins)**

| GPS Pin | Connects To                               | Notes                                       |
| ------- | ----------------------------------------- | ------------------------------------------- |
| VCC     | 3.3V (or 5V if your module has regulator) | Power supply                                |
| GND     | ESP32 GND                                 | Common ground                               |
| TX      | ESP32 GPIO16                              | GPS → ESP32 (main data line)                |
| RX      | ESP32 GPIO17                              | ESP32 → GPS (optional for sending commands) |
| PPS     | (Not used)                                | 1 Hz pulse output                           |

---

### **OLED (SSD1306 I²C module)**

| OLED Pin | Connects To |
| -------- | ----------- |
| VCC      | 3.3V        |
| GND      | ESP32 GND   |
| SDA      | GPIO21      |
| SCL      | GPIO22      |

---

Do you want me to also **draw an ASCII wiring diagram** showing how everything connects (ESP32 in the middle, modules around)?

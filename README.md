# STM32 Edge Gimbal Controller

![STM32](https://img.shields.io/badge/STM32-F103-blue.svg)
![C](https://img.shields.io/badge/Language-C-00599C.svg)
![License](https://img.shields.io/badge/License-MIT-green.svg)

A professional, high-performance gimbal controller built on the **STM32F103** microcontroller. This project utilizes an analog joystick to dynamically control two servo motors (Pan and Tilt) using hardware PWM, featuring auto-calibration on startup and persistent state storage in the microcontroller's Flash memory.

---

## 🚀 Features

- **Proportional Dual-Axis Control:** Smooth and responsive control of pan and tilt axes using DMA-assisted dual-channel ADC readings from an analog joystick.
- **Hardware PWM:** Precise servo positioning utilizing STM32 hardware timers (`TIM2`).
- **Auto-Calibration:** On boot, the system samples the joystick's resting position to establish a deadband-free, calibrated center.
- **Flash Memory Persistence:** 
  - **Short Press:** Saves the current Pan/Tilt position as the new "Zero" reference into the MCU's Flash memory.
  - **Long Press (>2s):** Instantly returns the gimbal to the hardware home position.
- **Debounced Inputs:** Robust button handling with state machines to prevent false triggers.

---

## 🛠️ Hardware Requirements

| Component | Description |
| :--- | :--- |
| **Microcontroller** | STM32F103 series (e.g., Blue Pill) |
| **Servos** | 2x Standard PWM Servos (e.g., MG996R, SG90) |
| **Input** | 1x Analog Dual-Axis Joystick with Push Button |
| **Power Supply** | Dedicated 5V supply for servos (Do NOT power servos directly from the STM32 3.3V/5V pins) |

---

## ⚡ Pin Mapping & Wiring

| Interface | Pin | Peripheral | Description |
| :--- | :--- | :--- | :--- |
| **Pan Servo (PWM)** | `PA0` | `TIM2_CH1` | Controls horizontal rotation. |
| **Tilt Servo (PWM)** | `PA1` | `TIM2_CH2` | Controls vertical rotation. |
| **Joystick X-Axis** | `PA2` | `ADC1_IN2` | Analog input for Left/Right. |
| **Joystick Y-Axis** | `PA3` | `ADC1_IN3` | Analog input for Up/Down. |
| **Joystick Button** | `PB0` | `GPIO Input`| Digital input (Active LOW with pull-up). |
| **UART TX (Debug)** | `PA9` | `USART1_TX` | Debug output logs (115200 baud). |
| **UART RX (Debug)** | `PA10`| `USART1_RX` | - |

---

## ⚙️ Software Architecture

The project is built using the **STM32 HAL (Hardware Abstraction Layer)** and generated via **STM32CubeMX**.

- **`main.c`**: Contains the core application logic, state loops (`process_axes`), and Flash R/W operations.
- **Peripherals Utilized:**
  - `ADC1` with `DMA` for non-blocking joystick reads.
  - `TIM2` configured for 50Hz (20ms) PWM generation for servo control.
  - `Flash Memory` (Page 63) for storing calibration offsets.
  - `USART1` for optional serial debugging.

---

## 📖 Usage & Setup

### Requirements
- **STM32CubeIDE** or **VS Code with STM32 Extension / Cortex-Debug**.
- **ARM GCC Toolchain** (if building via the provided `Makefile`).
- **ST-Link v2** for flashing the code.

### Build & Flash
1. Clone the repository:
   ```bash
   git clone https://github.com/your-username/stm32-gimbal-controller.git
   cd stm32-gimbal-controller/GIMBAL_backup\ -\ Copy
   ```
2. Open the project in STM32CubeIDE or compile using Make:
   ```bash
   make -j4
   ```
3. Flash the `.elf` or `.bin` to the microcontroller using your preferred tool (e.g., OpenOCD, STM32CubeProgrammer).

### Operation
1. Power on the system. Keep the joystick centered during the first few seconds to allow auto-calibration.
2. Move the joystick to control the servos.
3. Once you reach a desired "center" angle, press the joystick button briefly to save this as the new Zero.
4. Press and hold the joystick button for > 2 seconds to snap back to the absolute hardware Zero.

---

## 📄 Documentation History
Additional resources, diagrams, and project reports can be found in the root directory (e.g., `Documentatie proiect p2.pdf`, photos, and video demonstrations).

---

## 📜 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

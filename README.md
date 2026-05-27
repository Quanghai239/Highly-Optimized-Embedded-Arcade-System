# ALB Platform: Highly Optimized Embedded Arcade System 🚀

![STM32](https://img.shields.io/badge/MCU-STM32L151-blue.svg)
![FreeRTOS](https://img.shields.io/badge/OS-FreeRTOS-orange.svg)
![BareMetal](https://img.shields.io/badge/Optimization-Bare--Metal-red.svg)
![C89](https://img.shields.io/badge/Standard-Strict%20C89-brightgreen.svg)

## 📖 Overview
**ALB Platform** is a real-time, event-driven embedded arcade system developed on the **STM32L151** microcontroller using **FreeRTOS**. It features a fully playable physics-based archery game, an EEPROM-backed leaderboard, and a real-time digital clock with backup domain retention. 

Beyond just application logic, this project demonstrates deep **System-Level Optimization**, bypassing heavy HAL libraries to achieve a 60 FPS zero-latency gaming experience on a resource-constrained Cortex-M3 MCU without an FPU.

## ✨ Key Features
* **Archery Game (2 Modes):** *Fixed 100 Points* and *Endless Mode* featuring a custom 2D bounding-box collision engine and progressive difficulty.
* **Non-volatile Leaderboard:** Top 3 high scores for each game mode are securely stored in the internal EEPROM.
* **Digital Clock & Backup Domain:** Real-time clock utilizing a 32.768kHz LSE crystal and VBAT backup pin, keeping time and configurations intact even during total power loss.
* **Turbo Mode Input:** Non-blocking button driver with auto-repeat (Turbo) capabilities for smooth, analog-like control.
* **Asynchronous Audio:** Hardware PWM-based buzzer state machine playing complex melodies (Super Mario, Merry Christmas) without blocking the CPU.

## 🛠️ Hardware Architecture
* **MCU:** STM32L151C8Tx (ARM Cortex-M3 @ 32MHz)
* **Display:** 0.96" OLED (SSD1306/SH1106) via Software I2C
* **Clock Source:** 32.768 kHz LSE Crystal (for RTC) + 32 MHz HSI (for System)
* **Peripherals:** Hardware Timers (PWM Buzzer), GPIOs (Buttons), EEPROM, Backup Registers.

## 🧠 Core Optimizations (The Secret Sauce)

This project tackles classical embedded bottlenecks through advanced bare-metal techniques:

### 1. I2C Bit-Banging & RTOS Yielding (Display Overclocking)
The standard `HAL_GPIO_WritePin()` was too slow to push 1024 bytes per frame, causing massive input lag (50ms render time). 
* **Solution:** Bypassed HAL entirely. Utilized atomic operations via the **`BSRR` (Bit Set/Reset)** register for 1-cycle SCL/SDA toggling, and the **`MODER`** register for instantaneous Half-Duplex direction switching.
* **RTOS Integration:** Injected `taskYIELD()` after rendering every 128-byte page, forcing the Display Task to yield context to the Input Task, achieving absolute zero-latency button response. Render time was reduced to ~3ms.

### 2. Fixed-Point Physics Engine (No FPU)
The Cortex-M3 lacks a Hardware Floating-Point Unit (FPU). Using standard `float` variables for object movement and collision caused severe CPU cycle waste.
* **Solution:** Implemented **Fixed-Point Math**. All coordinates and velocities were scaled by 10x and converted to `int16_t`. Calculations are now executed in a single clock cycle, boosting the physics engine's speed exponentially.

### 3. Cortex-M Pipeline Flush (Solving Interrupt Starvation)
Rapid global interrupt toggling (`__disable_irq()` / `__enable_irq()`) during I2C transmission caused FreeRTOS to miss `SysTick` interrupts, leading to time drift and slowed gameplay.
* **Solution:** Applied an **Instruction Synchronization Barrier (`__ISB()`)** coupled with `__NOP()` padding right after enabling interrupts. This flushes the ARM instruction pipeline, forcing the CPU to immediately service pending `SysTick` interrupts, guaranteeing a rock-solid 60 FPS (16ms) RTOS tick rate.

### 4. RTC Shadow Register Bypass (Fixing UI Freeze)
Switching from the 60-FPS game back to the Clock UI caused the system to freeze because the CPU was constantly waiting for the `RSF` (Register Synchronization Flag) from the slow 32kHz RTC shadow registers.
* **Solution:** Accessed the RTC control register directly at the bare-metal level (`hrtc.Instance->CR |= (1U << 5)`) to enable `BYPSHAD` (Bypass Shadow Registers). This allows instantaneous, zero-wait-state time reading directly from the RTC core.

## 🏗️ Software Architecture
The software is heavily decoupled using an **Event-Driven Architecture**:
* **Event Producers:** Input tasks poll hardware buttons and push tokenized bit-flags (`EVT_BIT_UP`, `EVT_BIT_SHOOT`).
* **Event Channels:** Utilizes FreeRTOS `xTaskNotify()` for blazing-fast, RAM-efficient direct-to-task communication (bypassing heavy Queues).
* **Event Consumers:** A robust Function-Pointer State Machine dynamically routes events to the active Application (Game, Clock, or Menu).
* **Strict C89 Standard:** Entire codebase refactored to Strict C89 (variables declared at the top of blocks) to prevent Eclipse-based AST parser freezing in STM32CubeIDE.

## 🚀 How to Build & Run
1. Clone this repository.
2. Open the project folder using **STM32CubeIDE**.
3. Ensure your board is connected via ST-Link.
4. Build the project (`Ctrl + B`). It will compile with **0 Errors, 0 Warnings**.
5. Click **Debug/Run** to flash the firmware onto the STM32L151.

## 👤 Author
**Doan Quang Hai** * Embedded Software Engineer
* Contact: quanghaialb@gmail.com
* LinkedIn: [Quang Hai Doan](https://www.linkedin.com/in/quanghaidoan/)

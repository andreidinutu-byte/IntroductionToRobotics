# IntroductionToRobotics
Github Repo for Robotics class at Uni.
Introduction to Robotics and Embedded Systems laboratory homeworks, 
taken in the 2nd year at the Faculty of Mathematics and Computer Science, University of Bucharest. 
Each homework includes requirements, implementation details, code and image files.


# Homework 2 - Basic Electrical Circuits

## 1. Series Circuit ($5\text{ V}$ DC)

It was quite simple; I had to learn how to use Falstad in order to draw the circuit, but it was quite easy. In the picture below you can see the drawing on my notebook, together with the calculations, and also in the Falstad `.txt` file.

<img width="2048" height="1427" alt="image" src="https://github.com/user-attachments/assets/51979317-47b6-4b77-8ceb-013aa67d535c" />

**Simulation File:** [circuitex1.txt](https://github.com/user-attachments/files/33785904/circuitex1.txt)

## 2. Parallel Circuit ($9\text{ V}$ DC)

Also in the same picture above, I drew the circuit, made sure the LEDs have different currents, and calculated all that was required.

**Simulation File:** [cerinta2.txt](https://github.com/user-attachments/files/33786111/cerinta2.txt)

### Bonus Implementation

I removed one of the three resistors and checked what differences it made to the flow of current throughout the circuit, avoiding a short. KCL and KVL checked out perfectly, as expected.

It's all in the following picture:

<img width="2048" height="1445" alt="WhatsApp Image 2026-10-21 at 22 25 29" src="https://github.com/user-attachments/assets/c5ac274f-ecbf-42bf-8eaa-b8ae86cd9589" />

## 3. RC Circuit ($12\text{ V}$ DC)

### Series Configuration

As can be seen in the Falstad file, I made the circuit with 2 series connected capacitors, which means they last half as much as they would if they were connected in parallel. I also calculated equivalent capacitance and the $RC$ time constant for it.

**Simulation File:** [rccircuitS.txt](https://github.com/user-attachments/files/33786314/rccircuitS.txt)

### Parallel Configuration

All the same goes for this one, just that it takes four times as much to deplete the capacitors, and the LED fades out 4 times as slow.

**Simulation File:** [rccircuitP.txt](https://github.com/user-attachments/files/33786325/rccircuitP.txt)


# Homework 3 - Fan Control and Status Panel

## Project Description
This project works by mocking a real Fan Control system from, let's say, a factory. It has a potentiometer which controls the speed of the fan, a red LED that acts as the fan itself (its brightness is affected by the position of the pot), and an RGB LED that shows how fast the fan is going. There is also an alarm that goes off when the fan reaches risky speeds. The internal LED is flickering to show that the system is on.

**Demonstration Video:**

https://github.com/user-attachments/assets/1fd6eeab-5c9c-48c0-bdf9-070d7b43833e

## Hardware Setup
The hardware is quite simple, as we use the ESP32 to connect the components:
*   **Potentiometer (Speed Control):** GPIO34
*   **Red LED (Fan Output):** GPIO18
*   **RGB LED (Status):** GPIO25, GPIO26, GPIO27
*   **Speaker/Buzzer:** GPIO23
*   **Built-in LED (System Heartbeat):** GPIO2

The ESP32 reads the output of the pot to adjust the brightness of the red LED and sets off the speaker when it reaches "critical" levels. The RGB LED had to be connected with 3 resistors, as it is basically made of 3 internal LEDs, each needing a current-limiting resistor. *(Note: The schematic gets this one wrong, as it wrongfully says 26, 27, and 28).*

### Schematics & Setup
![Schematic 1](https://github.com/user-attachments/assets/d45d545e-be40-4aeb-a937-c887fa7f2d38)
![Schematic 2](https://github.com/user-attachments/assets/03635814-7309-4963-86e0-1bc8107cc062)
![Schematic 3](https://github.com/user-attachments/assets/2d7ea6c4-218f-452a-a810-84b1d0b468d7)

## Code & Implementation
The code uses `millis()` to get a non-blocking execution, having multiple processes running at the same time. We have the "system heartbeat" blink function and the control of the "fan speed" through the pot, which is constantly being read and output to the Serial Monitor.

Based on the pot's readings, the range is split into three categories: Green, Yellow, and Red. When the program reads that it is in the third category, it sets an `isAlertActive` flag to turn on the alarm, which consists of multiple notes set up to mimic the *Super Mario Theme*. 

`millis()` is also used to play the song, as it counts how long the current note should hold on for, stops it, and starts the next one without blocking the rest of the loop.

## Notes & Acknowledgements
*   **Hardware Fix:** The homework asks for a blue light to show up when it's in the first state, but mine showed green. I found the reason for this: my G and B pins were inverted. I have changed this accordingly on the hardware, as can be seen in the video.
*   **External Assistance:** I have used AI for the implementation of the Super Mario Song logic. I also received help from a classmate in order to construct the code.


# Homework 4 - Smart Lamp Controller

## Project Description

This project implements a Smart Lamp Controller using an ESP32. The lamp features 4 primary operating modes (theoretically 5):
* **OFF Position**
* **DIM Light Mode**
* **FULL Brightness Mode**
* **BLINKING (Flickering) Mode**
* **SOS Signal Mode** (Bonus)

The internal built-in LED keeps blinking on its own (system heartbeat), independent of the main LED's operations. The system also supports advanced button controls: a **long press** turns the lamp OFF from any state, and a **double press** turns it ON to maximum brightness ("full throttle").

**Demonstration Video:**
https://github.com/user-attachments/assets/6c0b3ada-3ec2-4f79-9a0c-9e9664bfe22e

## Hardware Setup

The circuit is quite simple and utilizes the following connections:
* **Main LED (Lamp output):** GPIO18 (with an appropriate current-limiting resistor)
* **Push Button:** GPIO21
* **Built-in LED (Heartbeat):** GPIO2 (Internal)

### Circuit Schematic
<img width="1600" height="1201" alt="WhatsApp Image 2026-10-31 at 23 54 04" src="https://github.com/user-attachments/assets/f7d64510-1ccc-432f-b591-9dbee724ef58" />

## Implementation & Design Decisions

The homework was completed by fulfilling all 4 successive checkpoints from the laboratory, focusing on independent operations and hardware interrupts to avoid polling and save CPU resources.

### Key Design Decisions:
1. **Debouncing:** Implemented software debouncing to make the system wait a little after the initial button press is detected. This allows the signal to stabilize and prevents the lamp from quickly flickering on and off due to mechanical noise.
2. **Hardware Interrupts:** An interrupt is attached directly to the button's GPIO pin, configured to trigger on the `FALLING` edge. The Interrupt Service Routine (ISR) is kept as short as possible—it simply sets a flag (boolean variable) so the CPU doesn't waste resources checking the pin constantly.
3. **Non-blocking Timing:** There is absolutely no use of the `delay()` function. This was achieved through extensive use of the `millis()` function. At the beginning of the `loop()`, a variable (e.g., `now`) stores the current time, which is then used to trigger any action, including debounce validation, blinking intervals, and checking for double clicks or long presses.

## Bonus Features

I also completed two optional bonus tasks:
* **Double Click:** Implemented a double-click detection mechanism using `millis()`. The system tracks the time between successive clicks and checks the duration of the clicks to ensure they don't fall into the "long press" category.
* **SOS Signal Mode:** For this harder task, I set up an array (vector) containing the specific timings for an SOS signal (dots and dashes), counted in milliseconds. The program iterates over this array continuously, using a state variable that always resets to the initial state to repeat the pattern flawlessly without blocking the main loop.


# Homework 5 - "Stop the Counter!" Reaction Game

## Project Description

This project is a reaction game built with an ESP32, where the player must stop a countdown as close as possible to a randomly generated target time. The game uses a 74HC595 shift register to control a 4-digit 7-segment display, a joystick for interaction, a passive buzzer for audio feedback, and an LED to indicate the selected difficulty level.

## Controls (Joystick)

* **UP**: Starts the countdown.
* **DOWN**: Resets the game and generates a new target.
* **LEFT / RIGHT** *(in the start menu)*: Sets the difficulty level (Easy, Normal, Hard) with visual feedback on the LED.
* **Button Press** *(during the game)*: Stops the countdown.
* **Button Long Press** *(in the start menu or at the end of a round)*: Displays the *High Score* (the smallest error recorded in the current session).

## Implementation Logic

* **State Machine**: The game is managed by a 3-state logic architecture (`STATE_TARGET`, `STATE_COUNTDOWN`, `STATE_STOPPED`).
* **Non-Blocking Design**: All code, including display multiplexing, joystick reading, sounds, and final animations, runs independently using `millis()`, without utilizing `delay()`.
* **Bitwise Operations**: All segment drawings and decimal point manipulation are done using bitmasking directly on a `uint8_t` data type.
* **Debouncing & Edge Detection**: Stopping the game uses falling edge detection to ensure an instant reaction and avoid unwanted multiple triggers.
* **Leading Zeros Suppression**: Left-side zeros are dynamically hidden, except for cases necessary to maintain the decimal format (e.g., `0.42`) and the absolute value `0.00`.

## Bonus Features Implemented

1. **Time-Based Display**: The countdown is displayed as seconds and hundredths (e.g., `99.99`), using bitmasking to turn on the Decimal Point (DP) on the second digit from the left, independent of the rest of the number.
2. **Random Targets**: The target is randomly generated every round (between 0 and 7000) using an analog "seed" (noise from a free pin) to ensure an unpredictable gameplay time between 3 and 10 seconds.
3. **Difficulty Levels**: The countdown speed can be adjusted with the joystick's X-axis. The chosen difficulty is indicated by the intensity of a dedicated LED using a PWM signal.
4. **High Scores**: The game saves the session's best score (smallest error) in RAM, which can be accessed via a long press.
5. **Display Effects**: At the end of the round, the screen blinks intermittently, in a completely non-blocking manner, to signal the end of the game.
6. **Sound Effects**: Non-blocking audio implementation using the `tone()` function on a passive buzzer (different frequencies for start, victory/good score, failure, and time expired).

## Hardware Setup & Connections

| Component | Signal | ESP32 GPIO | 
| ----- | ----- | ----- | 
| **74HC595** | Data (DS) | GPIO 23 | 
| **74HC595** | Shift Clock (SHCP) | GPIO 18 | 
| **74HC595** | Latch (STCP) | GPIO 22 | 
| **Display 4-Digit** | Digit 1 - 4 (D1-D4) | GPIO 25, 26, 27, 33 | 
| **Joystick** | X Axis (VRx) | GPIO 34 | 
| **Joystick** | Y Axis (VRy) | GPIO 35 | 
| **Joystick** | Button (SW) | GPIO 32 | 
| **Passive Buzzer** | Audio Signal | GPIO 19 | 
| **LED** | PWM Signal (Difficulty) | GPIO 5 | 

### Photos
<img width="1600" height="1211" alt="poza circuit 1 tema 5 " src="https://github.com/user-attachments/assets/754fee32-96ae-4464-902b-f2e89fc2e5d9" />
<img width="1600" height="1046" alt="poza circuit 2 tema 5" src="https://github.com/user-attachments/assets/b6f036e7-6319-468e-a242-418c0a6ecb78" />
<img width="1600" height="1238" alt="poza circuit 3 tema 5" src="https://github.com/user-attachments/assets/ae492ba1-db23-4c36-8b31-6fac8e65849d" />





## Video Demonstration



https://github.com/user-attachments/assets/ec697c36-9e63-4a00-91dc-07758cc6e08f



**The video showcases the following functionalities:**

* Displaying the target time at startup and after reset.
* Selecting the difficulty level using the joystick (left/right) and the proportional lighting of the LED.
* The running countdown and the accompanying sound effects.
* Stopping the countdown using the joystick button.
* Printing the results (target, stopped value, absolute error) in the Serial Monitor.
* Correct suppression of leading zeros while preserving the decimal format.
* The blinking animation at the end of the round and viewing the *High Score* (long press).

---

# Homework 6 - Three-Floor Elevator Controller

## Project Description

This project implements a fully functional, event-driven Three-Floor Elevator Control System using an ESP32. Instead of the Arduino framework, this project was built entirely using **native ESP-IDF** and **FreeRTOS**. 

The system simulates an elevator's real-world behavior: it takes floor requests via push buttons, remembers pending requests in a queue while moving, and provides synchronized visual and audible feedback. A 7-segment display indicates the current floor, while an RGB LED and a passive buzzer signal the elevator's state (Doors Open, Closing, Moving, Arriving). 

## Implementation & Design Decisions

- **Native ESP-IDF Framework:** The project relies strictly on ESP-IDF libraries (`driver/gpio.h`, `driver/ledc.h`, `freertos/FreeRTOS.h`) rather than Arduino wrappers. Hardware configuration is done manually via `gpio_config_t` and `ledc_channel_config_t` structures.
- **State Machine Architecture:** The main elevator logic is governed by a 4-state machine: `DOORS_OPEN`, `DOORS_CLOSING`, `MOVING`, and `ARRIVING`.
- **Request Queue (FIFO):** If a floor request is made while the elevator is busy, it is stored in a circular buffer (Queue). The system ensures no accepted request is lost and prevents duplicate stops.
- **Event-Driven & Non-Blocking:** `vTaskDelay` and FreeRTOS tick counts (`xTaskGetTickCount`) are used to ensure the system never freezes. Buttons are continuously debounced and read without interrupting the simulated movement or sound generation.

## Bonus Features Implemented

1. **Multicore Execution (Core 0 & Core 1):** The project distributes the workload across the ESP32's two physical CPU cores using `xTaskCreatePinnedToCore()`. The `inputTask` (button reading) runs exclusively on **Core 0**, while the `elevatorTask` (hardware logic and state machine) runs on **Core 1**. 
2. **Thread Safety with Semaphore Mutex:** Because the system utilizes true multicore execution, a FreeRTOS **Mutex** (`queueMutex`) acts as a digital lock to protect the shared Request Queue. This prevents memory corruption (Race Conditions) if Core 0 tries to add a request at the exact same microsecond Core 1 tries to read one.
3. **Multiple FreeRTOS Tasks:** The architecture is split into distinct, decoupled tasks communicating safely, completely eliminating the need for a traditional `loop()`.
4. **74HC595 Shift Register Integration:** To save ESP32 GPIO pins, the 7-segment display is driven via a shift register. The bitwise manipulation and latch/clock signals were manually written in ESP-IDF C++.
5. **Custom Sound Effects (LEDC):** Using the ESP32's LEDC hardware PWM peripheral, I implemented complex sound effects resembling a real elevator: a warning sequence for closing doors, a mechanical ticking while moving, a classic "Ding-Dong" upon arrival, and a trill when doors open.
6. **Additional Visual Feedback (RGB LED):** An RGB LED provides global status monitoring: **Green** (Doors Open / Idle), **Red** (Doors Closing / Moving), and **Blue** (Arriving).

## Hardware Setup & Connections

| Component | Signal | ESP32 GPIO | 
| ----- | ----- | ----- | 
| **Buttons** | Floor 1, 2, 3 | GPIO 13, 14, 32 | 
| **LEDs (Requests)** | Floor 1, 2, 3 | GPIO 16, 17, 5 | 
| **LED (Movement)** | Blinking Yellow | GPIO 15 | 
| **RGB LED** | R, G, B | GPIO 4, 2, 21 | 
| **74HC595 Shift Reg.**| Data, Clock, Latch | GPIO 23, 18, 22 | 
| **7-Segment Display** | Digit 1 Selection | GPIO 25 | 
| **Passive Buzzer** | Audio PWM Signal | GPIO 19 | 

### Photos
<img width="1600" height="1202" alt="poza circuit 1 tema 6" src="https://github.com/user-attachments/assets/7d0ec2b0-f335-4781-bdef-e6e9d9dde34d" />
<img width="1600" height="1270" alt="poza circuit 2 tema 6" src="https://github.com/user-attachments/assets/313846bc-8707-407d-82b9-5e91389d3a6a" />
<img width="1600" height="1093" alt="poza circuit 3 tema 6" src="https://github.com/user-attachments/assets/d392e587-f871-4059-8836-0b56eff69201" />




##Schematic
```mermaid
graph LR
    subgraph ESP32
        GND[GND]
        VCC[3.3V]
        G13[GPIO 13]
        G14[GPIO 14]
        G32[GPIO 32]
        G16[GPIO 16]
        G17[GPIO 17]
        G5[GPIO 5]
        G15[GPIO 15]
        G4[GPIO 4]
        G2[GPIO 2]
        G21[GPIO 21]
        G19[GPIO 19]
        G23[GPIO 23]
        G18[GPIO 18]
        G22[GPIO 22]
        G25[GPIO 25]
    end

    subgraph Butoane_Intrare
        G13 ---|Fir| B1((Buton Etaj 2)) ---|Fir| GND
        G14 ---|Fir| B2((Buton Etaj 3)) ---|Fir| GND
        G32 ---|Fir| B3((Buton Etaj 1)) ---|Fir| GND
    end

    subgraph LED_uri_Etaje_si_Miscare
        G16 ---|Res 220| L1((LED 1)) ---|Fir| GND
        G17 ---|Res 220| L2((LED 2)) ---|Fir| GND
        G5  ---|Res 220| L3((LED 3)) ---|Fir| GND
        G15 ---|Res 220| LM((LED Moving)) ---|Fir| GND
    end

    subgraph Status_RGB
        G4  ---|Res 220| RGB_R((RGB Rosu))
        G2  ---|Res 220| RGB_G((RGB Verde))
        G21 ---|Res 220| RGB_B((RGB Albastru))
        RGB_R & RGB_G & RGB_B ---|Catod Comun| GND
    end

    subgraph Buzzer
        G19 ---|Pol +| BZ((Buzzer)) ---|Pol -| GND
    end

    subgraph Display_7_Segmente
        G23 -->|DS / Pin 14| SR[74HC595 Shift Register]
        G18 -->|SHCP / Pin 11| SR
        G22 -->|STCP / Pin 12| SR
        VCC -->|VCC, MR| SR
        GND -->|GND, OE| SR
        
        SR -->|Q0-Q7| RES[8 x Res 220] -->|A-G, DP| SEG[Display 7-Segmente]
        G25 -->|Digit 1 EN| SEG_COM[Catod Comun Display]
    end
```
## Video Demonstration



https://github.com/user-attachments/assets/b75610a7-2dec-4985-a706-47f2de4827b6



**The video showcases the following functionalities:**
- Startup initialization at Floor 1 with the RGB LED showing Green.
- Requesting a different floor: the RGB turns Red, doors closing sounds play, and the movement LED blinks alongside a ticking sound.
- 7-Segment display updating the current floor dynamically during transit.
- Arrival sequence: the RGB turns Blue, a "Ding-Dong" sound plays, and the request LED turns off.
- **Queue functionality:** Pressing a button while the elevator is already moving, showing how it remembers the request and serves it subsequently.
- Serial Monitor output proving the Multicore Execution (`[Core 0]` vs `[Core 1]` logs).

---
*Disclaimer: This file was made with help from AI, and AI was used to explain core concepts of ESP-IDF, FreeRTOS, and Multicore Mutex implementation.

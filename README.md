# IntroductionToRobotics
Github Repo for Robotics class at Uni.
Introduction to Robotics and Embedded Systems laboratory homeworks, 
taken in the 2nd year at the Faculty of Mathematics and Computer Science, University of Bucharest. 
Each homework includes requirements, implementation details, code and image files.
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

### Circuit Diagram and Photos

> **ADD YOUR CIRCUIT PHOTO HERE** 
> *(Replace the placeholders below with your own images. A clear photo of the assembled circuit is mandatory, and a schematic is recommended.)*

![Assembled Circuit Photo](path/to/your_photo.jpg)
![Circuit Schematic](path/to/your_schematic.jpg)

## Video Demonstration

🎥 [**Click here for the video demonstration of the project**](LINK_TO_YOUTUBE_VIDEO)

**The video showcases the following functionalities:**

* Displaying the target time at startup and after reset.
* Selecting the difficulty level using the joystick (left/right) and the proportional lighting of the LED.
* The running countdown and the accompanying sound effects.
* Stopping the countdown using the joystick button.
* Printing the results (target, stopped value, absolute error) in the Serial Monitor.
* Correct suppression of leading zeros while preserving the decimal format.
* The blinking animation at the end of the round and viewing the *High Score* (long press).

---
*Disclaimer: This file was made with help from AI, and AI was used to explain core concepts of Arduino coding for this homework.*

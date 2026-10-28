Homework 3-Fan Control and Status Panel
This project works by mocking a real Fan Control system from let's say a factory. It has a pot which controls the fan of the speed
, it has a red LED that is the fan itself (it's affected by the operation of the pot), then an RGB LED that shows how fast the fan is going
and there's also an alarm that goes off when the fan reaches risky speeds.
The internal led is flickering to show that the system is on.


https://github.com/user-attachments/assets/7404e9b0-ff14-43eb-bd04-fa090a6332d1



The hardware is quite simple, as we use the esp32 to connect the pot (through GPIO34) to the red led (through GPIO18), as it reads the output of the pot to adjust the brightness of the led and set off the speaker (GPIO 23) when it reaches "critical" levels.
The RGB LED (GPIO25, GPIO26, GPIO27, the schematic gets this one wrong, as it wrongfully says 26,27 and 28) had to be connected with 3 resistors, as it is basically made of 3 internal LED's, each with the need of a resistor.
The Built-in LED is also used, internally through the ESP itself (GPIO02)

<img width="1600" height="953" alt="WhatsApp Image 2026-10-29 at 00 19 56" src="https://github.com/user-attachments/assets/d45d545e-be40-4aeb-a937-c887fa7f2d38" />
<img width="1600" height="581" alt="WhatsApp Image 2026-10-29 at 00 21 57" src="https://github.com/user-attachments/assets/03635814-7309-4963-86e0-1bc8107cc062" />
<img width="1600" height="732" alt="WhatsApp Image dsfsdfs10-29 at 00 21 57" src="https://github.com/user-attachments/assets/2d7ea6c4-218f-452a-a810-84b1d0b468d7" />

As for the code, it uses millis to get a non blocking execution, having multiple processes running at the same time. We have the click function, the control of the "fan speed" through the pot which is constantly being read through serial monitor.
Based on the pot's readings, the resistance is split in three categories, as Green, Yellow and Red. When the program reads that it is in the third category, it sets isAlertActive to turn on the song which consists of multiple notes all set up as a song to mimic the Super Mario Theme
Millis is also used to play the song, as it counts  how much should the next note hold on for, and stop it and also start the next one.


PS: The homework asks for a blue light to show up when  it's in the first state, but mine shows green :(
I have found the reason for this, as my G and B pins were inversed, and have changed this accordingly on the hardware, even though the video still shows the old version.
I have used AI for the implementation of the Super Mario Song. Also have recieved help from a classmate in order to construct the code.









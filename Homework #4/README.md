My 4th homework - A Smart Lamp Controller

It has 4 positions (theoretically 5), an OFF position, a Dim light mode, a full brightness mode, a flickering mode, and also an SOS signal mode.
The internal LED keeps flickering on its own, unrelated to the main LED.
You can long press to turn it off, and double press to turn it on to full throttle.
The circuit is quite simple, just an LED with a resistor connected to GPIO pin 18, and a button also connected to GPIO 21.
<img width="1600" height="1201" alt="WhatsApp Image 2026-10-31 at 23 54 04" src="https://github.com/user-attachments/assets/f7d64510-1ccc-432f-b591-9dbee724ef58" />

The homework was done in 4 successive checkpoints and 2 bonus requests.

The first four were the Smart Lamp itself, having all the modes, with independent operations and hardware interruptions, made specifically to avoid polling and save on resources.
Design decisions: 1.) The debouncing, that makes the system wait a little after feeling the button get pressed initially, so that it stabilises and doesn't quickly flicker on and off.
2.) Interrupts, which is set directly on the GPIO pin, set on "FALLING", with Interrupt service routine set short, setting off a flag so the CPU doesn't work for no reason.
3.) Non-blocking timing, which means no use of delay, has been possible due to millis, which was set to a variable called "now" from the beggining of the loop, which was used to set off any action (including the debounce and the check for a double click or a long press)

I also completed two bonus tasks, the first one being a simple double click, which was mostly possible due to extensive use of the millis function and tracking the time between clicks (and also the length of the clicks, so it wouldn't fall in the long press category).
B task was a little harder, as I had to set up a vector with the timings for an SOS signal, also counted in milliseconds, which gets looped over and over again with a set variable that always resets to the initial state.



https://github.com/user-attachments/assets/6c0b3ada-3ec2-4f79-9a0c-9e9664bfe22e


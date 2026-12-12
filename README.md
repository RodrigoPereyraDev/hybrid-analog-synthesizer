# Hybrid Audio Synthesizer (70s-Inspired)

Academic electronic design project that recreates the classic architecture of 1970s analog synthesizers: **digital tone generation** on a microcontroller, followed by **analog waveform shaping, envelope generation and amplification**.

![Finished synthesizer](docs/images/final-result.jpg)

▶️ [Audio test video](docs/media/audio-testing.mp4)

## System Architecture

![Block diagram](docs/images/block-diagram.png)

| Block | Implementation |
|---|---|
| **Keyboard interface** | 12 note buttons (C–B, salvaged from a commercial keyboard) plus 2 octave buttons (up / down). |
| **MCU** | Arduino Nano. Debounces the inputs, outputs a square wave at the pressed note's frequency (monophonic, first key has priority, 3 octave levels: x1, x2, x4) and a **gate** signal (5 V while a key is held). |
| **Generator** | Analog stage that turns the MCU square wave into **square, triangle and sine** waveforms, which are summed into a single signal. Simulated and built with LT1057 op-amps. |
| **ADSR generator** | Analog envelope generator based on a NE555 and the controlled charging/discharging of a capacitor, adapted from the design in [[2]](#references). *Attack, Decay, Sustain* and *Release* are set with potentiometers (time constants τ = RC). Triggered by the gate signal. |
| **VCA** | Two-quadrant analog multiplier built with a differential amplifier, based on the circuit in [[1]](#references). Multiplies the mixed audio by the ADSR envelope. |
| **Output / enclosure** | Line-level mono output on a TS jack. Enclosure modeled in Fusion 360 and fabricated in MDF. |

## Repository Structure

```
├── docs/
│   ├── images/              Block diagram, photos, scope capture, schematic screenshot
│   └── media/               Audio test video
├── firmware/
│   └── monophonic_keyboard/ Arduino sketch (open the .ino in the Arduino IDE)
├── hardware/
│   ├── mechanical/          Fusion 360 enclosure (synth-chassis.f3d)
│   └── pcb/
│       ├── adsr/            EasyEDA PCB project for the ADSR board
│       └── generator/       EasyEDA PCB project for the waveform generator board
└── simulation/
    ├── adsr/                LTspice ADSR envelope generator
    ├── generator/           LTspice square → sine/triangle generator and mixer
    └── vca/                 LTspice VCA
```

## Firmware

Sketch: [`firmware/monophonic_keyboard/monophonic_keyboard.ino`](firmware/monophonic_keyboard/monophonic_keyboard.ino) (Arduino UNO / Nano, no external libraries).

| Function | Pin |
|---|---|
| Notes C, C#, D, D#, E, F, F#, G, G#, A, A#, B | D2 – D13 |
| Octave up (x2) / down (/2) | A0 / A1 |
| Square wave output | A2 |
| Gate output (to the ADSR) | A3 |

Buttons connect between the pin and GND and use the internal pull-ups (`INPUT_PULLUP`). Debouncing is non-blocking (`millis()`, 20 ms). The square wave is produced with `tone()`, which uses Timer2 and disables PWM on pins 3 and 11.

## Simulation

Open the `.asc` files in [LTspice](https://www.analog.com/en/resources/design-tools-and-calculators/ltspice-simulator.html) and run the simulation. Result files (`.raw`, `.log`) are not tracked because they are regenerated on every run. The simulations use a ±15 V supply.

![ADSR schematic in LTspice](docs/images/adsr-schematic.png)

## Results

Measured ADSR envelope on the oscilloscope (yellow: envelope, blue: gate; 2 V/div, 250 ms/div):

![ADSR measured on the oscilloscope](docs/images/adsr-scope.jpg)

Breadboard testing of the analog stages:

![Breadboard testing](docs/images/breadboard-testing.jpg)

## My Role in the Project

- Circuit design and simulation of the analog stages (ADSR and VCA) in **LTspice**.
- Breadboard assembly, debugging and experimental validation.
- Assisted in designing test PCBs in **EasyEDA** and in-house fabrication via CNC milling.

## Tools Used

- **Simulation & PCB:** LTspice, EasyEDA
- **Microcontroller:** Arduino Nano (C/C++)
- **Mechanical design:** Autodesk Fusion 360
- **Fabrication:** CNC milling, MDF cutting

## Challenges and Lessons Learned

During final integration, a salvaged power supply suffered a catastrophic failure before final assembly. This incident, along with breadboard testing, provided key takeaways in:

- Power stage protection and pre-validation before connecting sensitive loads.
- Managing line-level voltage signals in audio circuits.
- Electromagnetic interference (EMI) mitigation on breadboards and analog PCB routing.

## Next Steps

Apply what was learned (audio architecture, ADSR, VCA, and noise mitigation) to a commercial-grade digital/DSP synthesizer, reusing the already validated keyboard action mechanism.

## References

The VCA and ADSR circuits are based on the following public sources and were adapted, simulated and built for this project:

1. VCA design: [YouTube video](https://www.youtube.com/watch?v=A3Ix850C6TY).
2. ADSR envelope generator: D. Martinez, *Analog Modular Synthesizer*, MIT 6.101 Final Project Report, May 2017. [PDF](https://web.mit.edu/6.101/www/s2017/projects/dominikm_Project_Final_Report.pdf).

Credit for the original circuit designs belongs to their authors; the MIT license below applies only to the original work in this repository (firmware, adaptations, enclosure, PCB layouts and documentation).

## License

Released under the [MIT License](LICENSE).

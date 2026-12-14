# Arduino Closed-Loop Buck Converter

A closed-loop DC–DC buck converter controlled by an Arduino UNO. It takes a 11–24 V input and holds a steady, knob-adjustable output (2–12 V, nominally 5 V) when the input voltage or the load changes. The project covers the whole design flow: hand calculations, Proteus simulation, control firmware, a single-sided KiCad PCB, fabrication and bench testing.

> EE-313 Power Electronics, Complex Engineering Problem. NED University of Engineering & Technology, Karachi.

<p align="center">
  <img src="docs/images/hardware_11V_input.jpg" width="48%" alt="Board running from an 11.1 V input, OLED showing 5.02 V">
  <img src="docs/images/hardware_20V_input.jpg" width="48%" alt="Board running from a 20.1 V input, OLED showing 5.07 V">
</p>

## Highlights

- **High-side switching:** IRF740 N-channel MOSFET, driven by an IR2112 gate driver with a bootstrap supply.
- **Digital PI control:** runs on the Arduino every 5 ms, with PWM at 31.37 kHz.
- **Protection:** soft start, a 90 % duty limit, and input under-voltage and output over-voltage shutdown.
- **Live readout:** an OLED shows the input voltage, output voltage, setpoint and duty cycle.
- **PCB:** a single-sided board that carries the Arduino UNO, with ground routed as tracks and no jumper wires.

## Results

| Test | Input | Output | Notes |
|---|---|---|---|
| Proteus simulation | 30 V | 5.07 V | Duty 19 %, 25 Ω load |
| Hardware | 11.1 V, 0.232 A | 5.02 V | OLED reading |
| Hardware | 20.1 V, 0.15 A | 5.07 V | OLED reading |

The output stays at 5.0–5.1 VDC whether the input is 11 V, 20 V or 30 V, which is the line regulation the closed loop is designed to give.

## How it works

<p align="center"><img src="docs/images/block.png" width="80%" alt="System block diagram"></p>

1. **Switch on:** the MOSFET connects the input to the LC filter and the inductor current rises.
2. **Switch off:** the freewheel diode carries the inductor current while it falls.
3. **Filtering:** the LC filter averages the chopped voltage into a smooth DC output, Vout ≈ D × Vin.
4. **Measuring:** the Arduino reads Vout and Vin through resistor dividers, and the target voltage from a potentiometer.
5. **Correcting:** the PI controller compares Vout with the target and adjusts the PWM duty cycle. If Vout is low, the duty cycle goes up; if it is high, the duty cycle comes down.

<p align="center"><img src="docs/images/power_stage.png" width="80%" alt="Power stage schematic"></p>

## Design summary

The design point is Vout = 5 V into a 10 Ω load (Io = 0.5 A), with fs = 31.37 kHz.

| Quantity | Formula | Value |
|---|---|---|
| Duty cycle | D = (Vo + VF) / (Vin + VF) | 37.5 % at 15 V, 24.0 % at 24 V |
| Critical inductance | Lcrit = (1 − D) R / (2 fs) | 126 µH at 24 V |
| Chosen inductor | L ≈ 3.5 × Lcrit | **470 µH** (CCM up to R = 35 Ω) |
| Inductor ripple current | ΔIL = (Vo + VF)(1 − D) / (L fs) | 0.27 A |
| Output capacitor | 100 µF | ripple ≈ 40–50 mV (< 1 %) |
| LC resonance | f0 = 1 / (2π√(LC)) | 734 Hz |
| Bootstrap capacitor | Cboot ≥ 0.115 µF | **1 µF** |
| Losses at 5 V / 0.5 A | MOSFET + diode + passives | ≈ 0.78 W, η ≈ 76 % (estimated) |
| PI gains | Kp = 4, Ki = 150, Ts = 5 ms | settles in ≈ 0.4 s |

## Simulation (Proteus)

<p align="center">
  <img src="simulation/proteus_schematic.png" width="70%" alt="Proteus schematic">
</p>
<p align="center">
  <img src="simulation/proteus_waveforms.png" width="70%" alt="Proteus oscilloscope: PWM and gate drive">
</p>

## PCB (KiCad)

<p align="center">
  <img src="docs/images/pcb_layout.png" width="48%" alt="Routed PCB layout">
  <img src="docs/images/pcb_3d.png" width="48%" alt="PCB 3D view">
</p>

- **Board:** single-sided (bottom copper). The Arduino UNO, OLED module and power stage all sit on one board.
- **Switching loop:** the high-current loop (MOSFET → diode → inductor → capacitor) is kept short and wide.
- **Ground:** routed as tracks, with no copper fill and no jumpers.

## Bill of materials

| Ref | Part | Purpose |
|---|---|---|
| Q1 | IRF740 N-MOSFET | High-side switch |
| U3 | IR2112 | High-/low-side gate driver (bootstrap) |
| D2 | UF4007 ultrafast diode | Freewheel diode |
| D3 | UF4007 ultrafast diode | Bootstrap diode (12 V → VB) |
| D1 | 1N5819 Schottky | Fast gate turn-off (across R1) |
| L1 | 470 µH, ≥ 1.5 A toroid | Output filter inductor |
| C2 | 100 µF, 35 V | Output filter capacitor |
| C3 | 1 µF, 50 V | Bootstrap capacitor |
| C1 | 100 µF, 25 V | 12 V gate-supply decoupling (VCC of IR2112) |
| R4 / R3 | 10 kΩ / 2 kΩ | Vin divider (÷6) to A0 |
| R6 / R5 | 10 kΩ / 2.61 kΩ (1 %) | Vout divider (÷4.83) to A1 |
| R1, R2 | 10 Ω, 10 kΩ | Gate resistor, gate pull-down |
| RV1 | 10 kΩ potentiometer | Output setpoint, to A2 |
| A1 | Arduino UNO R3 | Controller |
| J3 | 0.96" SSD1306 OLED (I²C) | Display |
| — | 10 Ω, 10 W resistor | Load |
| — | 1 A slow-blow fuse | Input protection |

## Arduino pin map

| Pin | Function |
|---|---|
| D9 (OC1A) | PWM to IR2112 HIN |
| A0 | Vin sense (÷6) |
| A1 | Vout sense (÷4.83) |
| A2 | Setpoint potentiometer (2–12 V) |
| A4 / A5 | OLED SDA / SCL |

## Getting started

### Firmware
1. Install the Arduino IDE.
2. Install these libraries from the Library Manager: **PID** (Brett Beauregard), **Adafruit SSD1306** and **Adafruit GFX**.
3. Open [`firmware/buck_converter/buck_converter.ino`](firmware/buck_converter/buck_converter.ino) and upload it to the Arduino UNO.
4. Measure the UNO's 5 V rail and put the measured value in `VREF` for accurate readings.

### Hardware
1. Open [`hardware/kicad/PE__CEP.kicad_pro`](hardware/kicad/PE__CEP.kicad_pro) in KiCad 8 or later.
2. Print the 1:1 bottom copper PDF, then etch and drill the board.
3. Power up in this order:
   - Connect the 12 V gate supply first.
   - Then connect the main input (11–24 V) through the fuse.
   - Keep a load connected whenever the converter is running.

> ⚠️ **Safety:** the inductor, MOSFET and load resistor get hot. Do not exceed 10 W in the load resistor, which means about 10 V on a 10 Ω load. For continuous running, keep the output at 7 V or below.

## Repository structure

```
├── firmware/buck_converter/   Arduino sketch
├── hardware/kicad/            KiCad project (schematic + PCB)
├── hardware/pdf/              Schematic, 1:1 copper print, assembly drawing
├── simulation/                Proteus schematic and waveforms
└── docs/
    ├── images/                Photos, renders and diagrams
    └── reports/               Final design report
```

## Team

- **Abdullah Khan** (EE-24336): project lead, covering design, simulation, firmware and PCB.
- Ubaid Shahid (EE-24335)
- Abdullah Rehman (EE-24334)
- Hunain Zahid (EE-24306)

Course instructor: Dr. Javed

## License

Released under the [MIT License](LICENSE).

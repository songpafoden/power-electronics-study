# 🔼 Boost and buck-boost control

After the [buck converter](01-buck-control.md), I moved the same inductor, switch and diode around to get two more converters, and reused the same two-loop controller in PSIM.

<img src="images/converter-gain.svg" width="100%" alt="Output voltage against duty: buck rises in a straight line, boost starts at 100 V and rises, buck-boost starts at 0 V and passes 100 V at duty 0.5">

| | Ideal output | What it can do |
|---|---|---|
| Buck | `D · Vin` | Only lower the voltage |
| Boost | `Vin / (1 − D)` | Only raise it |
| Buck-boost | `−D · Vin / (1 − D)` | Lower or raise it, with the sign flipped |

Buck-boost voltages below are magnitudes. Both circuits use 100 V in, 1 mH, 10 µF, a 40 Ω load and 50 kHz switching.

<img src="images/circuit-boost.svg" width="100%" alt="Boost converter circuit: 100 V source, 1 mH inductor, MOSFET to ground, diode, 10 uF capacitor and 40 ohm load">

<img src="images/circuit-buck-boost.svg" width="100%" alt="Buck-boost converter circuit: 100 V source, MOSFET, 1 mH inductor to ground, reversed diode, 10 uF capacitor and 40 ohm load">

The purple labels are the pins used in the [code](code/converter_control.c). The buck-boost output is negative, so its voltage sensor (`in[3]`) is connected the other way round.

## Controlling current does not fix the voltage

With only the current loop, the output lands wherever the load puts it. Power balance predicts that voltage well:

| Converter | Current target | *Calculated* output | PSIM output |
|---|---|---|---|
| Boost | 3 / 5 / 7 A | 110 / 141 / 167 V | ≈ 110 / 142 / 168 V |
| Buck-boost | 6 / 10 / 15 A | 113 / 156 / 200 V | ≈ 113 / 156 / 200 V |

To hold a chosen voltage, the voltage loop has to set the current target.

## The output first moves the wrong way

When I asked the boost converter for more current, its output **dipped from about 142 V to 133 V** before rising to 168 V. The buck-boost did the same.

To build up current, the switch stays on longer. While it is on, the inductor is disconnected from the output, so the capacitor feeds the load alone.

A fast voltage loop would react to that dip in the wrong direction. That is a good reason to keep it slow:

| Loop | Design target | kp | ki |
|---|---|---|---|
| Current | 3 kHz | 26.7 | 355,000 |
| Voltage | 300 Hz | 0.0267 | 35.5 |

## Fixed duty or voltage control?

| Last step | Fixed duty | Voltage control |
|---|---|---|
| Boost | 143 → 167 V, peak ≈ 181 V | 140 → 160 V, no visible overshoot |
| Buck-boost | 100 → 150 V, peak ≈ 170 V | 100 → 120 V, no visible overshoot |

The steps are not the same size, so this shows the behaviour, not a fair race. Voltage control was calmer but took roughly 10 ms to settle.

## The code

[`converter_control.c`](code/converter_control.c) runs all three converters in three modes: fixed duty, current control and voltage control. Only the capacitor value, the voltage-loop speed and the targets change.

I rewrote it for this repository and checked all nine cases against a small switching model:

| Check | PSIM | Rewritten code |
|---|---|---|
| Boost, lowest dip | ≈ 133 V | 133.4 V |
| Boost, fixed-duty peak | ≈ 181 V | 180.7 V |
| Buck-boost, 15 A target | ≈ 200 V | 200.2 V |

## What I would improve

I kept the buck formula `duty = v_ref / v_in`. In these two circuits the output voltage also acts on the inductor, so the integral term has to make up the difference. Including the output voltage in the duty formula is the next thing to try.

**Next:** [From diode bridge to Vienna →](02-rectifier-roadmap.md)

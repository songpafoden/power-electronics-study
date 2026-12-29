# 🎛️ Vienna rectifier control

**Goal:** hold the output at 700 V while drawing a sine-wave current in step with the grid voltage.

<img src="images/control-chain.svg" width="100%" alt="Eight control steps from phase voltages to PWM">

## The circuit

<img src="images/circuit-vienna.svg" width="100%" alt="Vienna rectifier circuit: three 5 mH inductors, six diodes, three bidirectional switches, two 2 mF capacitors and a 245 ohm load">

The purple labels are the pins used in [`vienna_rectifier.c`](code/vienna_rectifier.c).

## 1. One phase, three voltages

Turning the switch on connects the phase to 0 V. Turning it off lets a diode conduct, and the **direction of the current** decides which one.

<img src="images/vienna-states.svg" width="100%" alt="Switch on gives 0 V; switch off gives plus or minus 350 V depending on current direction">

## 2. Make the sine waves stand still

A PI controller follows a constant target well, but lags behind a moving one. So the control first changes its point of view:

- **Clarke:** the three phases always add up to zero, so two numbers are enough.
- **Park:** rotate the axes together with the grid voltage, and the sine waves become constants.

<img src="images/transforms.svg" width="100%" alt="Three phase waves become two waves after Clarke and two constants after Park">

```c
v_alpha = v_a;
v_beta  = (v_b - v_c) / sqrt(3.0);

v_d =  cos(theta) * v_alpha + sin(theta) * v_beta;
v_q = -sin(theta) * v_alpha + cos(theta) * v_beta;
```

## 3. Find the grid angle (PLL)

Park needs the grid angle `theta`. If the angle is right, `v_q` is zero. The PLL speeds up or slows down until that happens, like matching speed with the car beside you.

In PSIM it started 90° off and locked in about **41 ms**. Control starts at 50 ms, after the lock.

## 4. Two loops again

| Loop | Job | Speed |
|---|---|---|
| Voltage PI | Decides how much current is needed | 10.6 Hz |
| Current PI | Makes that current flow | 955 Hz |

The current loop is about 90 times faster. It also adds the voltages it already knows, so the PI only fixes what is left:

```c
vc_d = v_d - u_d + omega * L * i_q;
vc_q = v_q - u_q - omega * L * i_d;
```

*Calculated:* without this help the current overshoots to 12.9 A when only 4.3 A is wanted.

## 5. Get more headroom

At start-up each phase needs a 312 V peak, but one capacitor offers only 315 V. Adding the **same** voltage to all three phases lowers the peak to 270 V. The difference between phases does not change, so the current does not change either.

<img src="images/zero-sequence.svg" width="100%" alt="Zero-sequence voltage lowers the phase peak from 312 V to 270 V">

## 6. Keep both capacitors equal

The total can read a perfect 700 V while the two halves drift apart. With an extra 1 kΩ load on the upper capacitor and no balancing, they settled at **331 V and 369 V**. One small term fixes this:

```c
v_zero = -0.5 * (v_max + v_min) - k_np * (v_up - v_low);
```

*Calculated:* with `k_np = 5`, the 37 V gap falls to 2.6 V.

## 7. Turn a voltage into switch timing

A switch can only be on or off, so the average over one 50 µs period does the work.

<img src="images/pwm.svg" width="100%" alt="An OFF ratio of 0.837 on a 316.6 V capacitor gives 264.9 V on average">

**Next:** [Software protection →](04-protection.md)

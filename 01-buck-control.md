# 🔋 Buck converter control

A buck converter lowers a DC voltage. I built it in three steps in PSIM with a C controller: fixed duty, current control, then voltage control.

<img src="images/buck-loops.svg" width="100%" alt="Voltage PI, current PI, duty limit and PWM switch in series">

## Why two loops?

- The **voltage loop** decides how much current is needed.
- The **current loop** makes that current flow.
- The inner loop must be much faster, so the outer loop can treat its order as already done.

## Choosing the current gains

The output voltage changes slowly, so for the fast current loop I look only at the inductor: `L · di/dt = u`. With a PI controller, the loop behaves like a standard second-order system:

```
s² + (kp/L)·s + ki/L = 0      compare with      s² + 2ζω·s + ω² = 0

kp = 2ζωL        ki = ω²L
```

| Setting | Value |
|---|---|
| Inductor L | 1 mH |
| Target speed ω | 2π × 3000 rad/s |
| Damping ζ | 0.707 |
| **kp** | **≈ 26.7** |
| **ki** | **≈ 355,000** |
| Control period | 20 µs |

## The controller

```c
err       = i_ref - i_L;
integral += err * T_samp;
v_ref     = kp * err + ki * integral;

duty = v_ref / v_in;
if (duty < 0.0) duty = 0.0;
if (duty > 1.0) duty = 1.0;
```

The full version is in [`converter_control.c`](code/converter_control.c). The control runs every 20 µs, but the comparison with the triangle wave runs at every simulation step. Otherwise the switching edges would land at the wrong time.

**Next:** [Boost and buck-boost control →](05-boost-and-buck-boost.md)

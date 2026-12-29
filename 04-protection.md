# 🛡️ Software protection

I added six fault checks to the Vienna controller without changing the [power circuit](03-vienna-control.md#the-circuit). The [controller in this repository](code/vienna_rectifier.c) does not include these checks.

<img src="images/protection.svg" width="100%" alt="Measure, compare, latch the fault code and turn all switches off">

## The six checks

| Code | Fault | Stops when | Wait |
|---|---|---|---|
| 1 | Over-current | phase current > 15 A | none |
| 2 | Over-voltage | output > 780 V | none |
| 3 | Capacitor over-voltage | one capacitor > 420 V | none |
| 4 | Capacitor imbalance | difference > 40 V | 1 ms |
| 5 | Sensor fault | current misses its target by > 2 A | 3 ms |
| 6 | Grid fault | grid outside 80–115 % | 3 ms |

The waiting time keeps a short spike from stopping the converter. These limits fit my simulated circuit; real parts need their own.

## Why one check is not enough

- An output over-voltage can happen while the current stays below its limit.
- A capacitor can be overloaded while the total output still looks normal.
- A broken current sensor makes the controller push *more* current, because it sees none.

## PSIM test

| Injected fault | Expected code | Result |
|---|---|---|
| None | 0 | ✅ 0 |
| Over-current | 1 | ✅ 1 |
| Over-voltage | 2 | ✅ 2 |
| Balancing sign reversed | 4 | ✅ 4 |
| Current sensor failure | 5 | ✅ 5 |
| Voltage sensor failure | 5 | ✅ 5 |

In the over-current test, the recorded peak was **14.84 A**. *Calculated* without protection: 33 A.

Codes 3 and 6 were not triggered by these tests, so they still need their own.

## What code cannot stop

Software can only turn off the switches. Current can still flow through the **diodes**:

- **148 A** at start-up, while the capacitors charge
- **167 A** if the load is shorted (*calculated*)

That needs hardware: a pre-charge resistor, an input relay and fuses. Pre-charge is my next step.

[← Back to the overview](README.md)

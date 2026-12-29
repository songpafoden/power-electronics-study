# 🪜 From diode bridge to Vienna

A rectifier turns AC into DC. A good one also draws a clean sine-wave current from the grid. I simulated six circuits and added one idea at a time.

<img src="images/roadmap.svg" width="100%" alt="Six rectifier steps from a diode bridge to a three-phase Vienna rectifier">

## Results

| | Single-phase full-bridge | Single-phase 3-level | Three-phase 2-level | **Vienna** |
|---|---|---|---|---|
| Input | 220 Vrms | 220 Vrms | 380 Vrms line | 380 Vrms line |
| Output | 400 V | 800 V | 700 V | 700 V |
| Power factor | 0.986 | 0.995 | 0.998 | **0.9997** |
| Current THD | ≈ 17 % | ≈ 10 % | 6.6 % | **2.3 %** |
| Voltage across a switch | 400 V | 400 V | 700 V | **350 V** |
| Active switches | 4 | 1 bidirectional | 6 | 3 bidirectional |

## What I learned

**Three phases smooth the output.** Single-phase power pulses at 120 Hz. In a balanced three-phase system the pulses add up to a constant, so the output ripple almost disappears.

**Smaller voltage steps mean smoother current.** The Vienna rectifier switches in 350 V steps instead of 700 V. Less voltage lands on the inductor, so the current ripple shrinks.

**The inductor is a trade-off.** In the Vienna circuit:

| Inductor | Current THD | Start-up current |
|---|---|---|
| 2.5 mH | 4.9 % | 229 A |
| **5 mH** | **2.3 %** | **148 A** |
| 10 mH | 1.7 % | 92 A |

A bigger inductor is cleaner, but also larger and heavier. The 5 mH row is from PSIM; the other two are *calculated*.

**There is a price.** The Vienna rectifier sends power only from grid to load, and its two output capacitors must be kept in balance.

**Code:** [full-bridge](code/single_phase_full_bridge.c) · [boost PFC](code/single_phase_boost_pfc.c) · [single-phase 3-level](code/single_phase_3level.c) · [three-phase 2-level](code/three_phase_2level.c) · [Vienna](code/vienna_rectifier.c)

**Next:** [Vienna rectifier control →](03-vienna-control.md)

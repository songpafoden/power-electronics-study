<img src="images/banner.svg" width="100%" alt="Power electronics study: buck to Vienna rectifier">

I work at KETI and keep studying power electronics along the way. These are my notes, rewritten from scratch with new drawings.

## ⚡ The short version

With the same 5 mH inductor and 2 kW load, moving from a 2-level rectifier to a **Vienna rectifier** cut input current distortion from **6.6 % to 2.3 %** in PSIM.

<img src="images/thd.svg" width="100%" alt="Current THD: single-phase full-bridge about 17 %, single-phase 3-level about 10 %, three-phase 2-level 6.6 %, Vienna 2.3 %">

## 📚 Notes

| | Topic | You will find |
|---|---|---|
| 🔋 | [Buck converter control](01-buck-control.md) | Why two loops, and how I chose the current gains |
| 🔼 | [Boost and buck-boost control](05-boost-and-buck-boost.md) | Why the output first moves the wrong way |
| 🪜 | [From diode bridge to Vienna](02-rectifier-roadmap.md) | Six steps, one new idea each |
| 🎛️ | [Vienna rectifier control](03-vienna-control.md) | Clarke, Park, PLL, PI, balancing and PWM |
| 🛡️ | [Software protection](04-protection.md) | Six fault checks and what code cannot stop |
| 🔌 | [First signals from a real DSP](06-dsp-gpio-toggle.md) | Timer interrupt on a TI F28377S, checked on an oscilloscope |

**Code:** [one controller for buck, boost and buck-boost](code/converter_control.c), written in C for PSIM.

## 🔍 About the numbers

The converter results are **simulation or hand calculation**, not hardware measurement. Only the DSP note was measured on a real chip. Values marked *calculated* did not come from PSIM.

These notes contain no company code, circuits, documents or test data.

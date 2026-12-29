# 🔌 First signals from a real DSP

The other notes are simulations. Here I ran code on a TI **TMS320F28377S** and checked it with an oscilloscope: two output pins that swap between high and low every second.

<img src="images/gpio-toggle.svg" width="100%" alt="Two square waves between about 0 and 3.3 V, always opposite, changing every second">

| | Expected | Read from the screen |
|---|---|---|
| Low / high level | 0 / 3.3 V | ≈ 0 / 3.3 V |
| Time between changes | 1 s | ≈ 1 s |
| The two outputs | always opposite | always opposite |

## The wiring

<img src="images/circuit-dsp-gpio.svg" width="100%" alt="GPIO89 and GPIO90 go through header J1 pins 17 and 18 to two oscilloscope probes; both ground clips go to board ground">

The probes only measure voltage, so no extra parts are needed. I did not record which probe was on which channel.

## Let the timer wait, not the CPU

A delay loop would keep the CPU busy doing nothing. A hardware timer counts instead, and the main loop stays free.

<img src="images/timer-chain.svg" width="100%" alt="Timer 0, interrupt gates, interrupt routine, acknowledge">

```c
__interrupt void timer0_isr(void)
{
    GpioDataRegs.GPCTOGGLE.all = PIN_A | PIN_B;   // flip both outputs
    PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;       // allow the next interrupt
}
```

This is a shortened version of the routine I ran, which flipped the pins one after the other.

## Three details that matter

- **Set the level before the direction.** Otherwise the pin can briefly output the wrong level when it becomes an output.
- **Start the pins opposite.** Toggling only flips the current state, so equal pins would stay equal.
- **Open every gate.** The interrupt must be enabled in the PIE, in the CPU and globally. Miss one and nothing happens.

## Which register should change a pin?

| Register | Writing 1 | Good for |
|---|---|---|
| `DATA` | Sets that bit high; zeros go low | Writing a whole port at once |
| `SET` / `CLEAR` | Drives only that pin high / low | Changing one pin safely |
| `TOGGLE` | Flips only that pin | Blinking and test signals |

## Reading code before running it

While studying setup code for the older F2833x family, I found a copy-paste slip: the block for GPIO10 ended by setting the direction of **GPIO6**. So this block never makes GPIO10 an output.

[← Back to the overview](README.md)

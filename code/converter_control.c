/*
 * One controller for three DC-DC converters, written for a PSIM DLL block.
 *
 * Pick a CONVERTER and a MODE below, then build it as a 64-bit DLL.
 *
 * Inputs : 0 triangle wave (0 to 1)   1 input voltage
 *          2 inductor current         3 output voltage (magnitude)
 * Outputs: 0 switch   1 output voltage   2 voltage target   3 inductor current
 *          4 current target   5 current-loop output [V]   6 duty
 */

#define BUCK        0
#define BOOST       1
#define BUCK_BOOST  2

#define FIXED_DUTY  0
#define CURRENT     1
#define VOLTAGE     2

#define CONVERTER   BOOST
#define MODE        VOLTAGE

/* Three targets each: before 0.3 s, before 0.5 s, and after. */
#if CONVERTER == BUCK
#define C_OUT          100e-6
#define F_VOLTAGE      100.0
#define DUTY_STEPS     0.2, 0.4, 0.6
#define CURRENT_STEPS  2.0, 4.0, 6.0
#define VOLTAGE_STEPS  20.0, 40.0, 60.0
#elif CONVERTER == BOOST
#define C_OUT          10e-6
#define F_VOLTAGE      300.0
#define DUTY_STEPS     0.2, 0.3, 0.4
#define CURRENT_STEPS  3.0, 5.0, 7.0
#define VOLTAGE_STEPS  120.0, 140.0, 160.0
#else
#define C_OUT          10e-6
#define F_VOLTAGE      300.0
#define DUTY_STEPS     0.4, 0.5, 0.6
#define CURRENT_STEPS  6.0, 10.0, 15.0
#define VOLTAGE_STEPS  80.0, 100.0, 120.0
#endif

#define L_IND      1e-3     /* inductor [H] */
#define F_CURRENT  3000.0   /* current loop design target [Hz] */
#define I_LIMIT    10.0     /* limit of the current target [A] */
#define T_CONTROL  20e-6    /* control period [s] */
#define ZETA       0.707
#define TWO_PI     6.283185307

static double timer = 0.0;
static double v_ref = 0.0;
static double i_ref = 0.0;
static double v_sum = 0.0;  /* integral of the voltage error */
static double i_sum = 0.0;  /* integral of the current error */
static double u = 0.0;
static double duty = 0.0;

static double step_target(double t, double a, double b, double c)
{
    if (t < 0.3) return a;
    if (t < 0.5) return b;
    return c;
}

static double limit(double x, double low, double high)
{
    if (x < low) return low;
    if (x > high) return high;
    return x;
}

/* Outer loop: how much current does the output need? */
static double voltage_loop(double v_out)
{
    double w = TWO_PI * F_VOLTAGE;
    double error = v_ref - v_out;

    v_sum += error * T_CONTROL;
    return limit(2.0 * ZETA * w * C_OUT * error + w * w * C_OUT * v_sum,
                 -I_LIMIT, I_LIMIT);
}

/* Inner loop: which voltage makes that current flow? */
static double current_loop(double i_l)
{
    double w = TWO_PI * F_CURRENT;
    double error = i_ref - i_l;

    i_sum += error * T_CONTROL;
    return 2.0 * ZETA * w * L_IND * error + w * w * L_IND * i_sum;
}

/*
 * The integrals keep growing while a limit is active. That is fine for these
 * small steps, but large steps or real hardware need anti-windup.
 */
static void control(double t, double v_in, double i_l, double v_out)
{
    if (MODE == FIXED_DUTY) {
        duty = step_target(t, DUTY_STEPS);
        return;
    }
    if (MODE == VOLTAGE) {
        v_ref = step_target(t, VOLTAGE_STEPS);
        i_ref = voltage_loop(v_out);
    } else {
        i_ref = step_target(t, CURRENT_STEPS);
    }
    u = current_loop(i_l);
    duty = v_in > 1e-6 ? limit(u / v_in, 0.0, 1.0) : 0.0;
}

__declspec(dllexport) void simuser(double t, double dt, double *in, double *out)
{
    timer += dt;
    if (timer >= T_CONTROL) {
        control(t, in[1], in[2], in[3]);
        timer -= T_CONTROL;
    }

    /* Compared at every simulation step, so the edges land at the right time. */
    out[0] = duty > in[0] ? 1.0 : 0.0;
    out[1] = in[3];
    out[2] = v_ref;
    out[3] = in[2];
    out[4] = i_ref;
    out[5] = u;
    out[6] = duty;
}

/* Single-phase full-bridge PWM rectifier, PSIM C block (3 inputs, 5 outputs)
   220 Vrms / 60 Hz in, 400 V DC out, L = 20 mH, C = 560 uF, R = 800 ohm
   Inputs : 0 grid voltage   1 grid current   2 DC output voltage
   Outputs: 0 left upper   1 right upper   2 left lower   3 right lower   4 voltage target */
#include <Stdlib.h>
#include <String.h>
#include <math.h>
#include <Psim.h>

void SimulationStep(
        double t, double delt, double *in, double *out,
         int *pnError, char * szErrorMsg,
         void ** reserved_UserData, int reserved_ThreadIndex, void * reserved_AppPtr)
{

const double grid_peak = 311.13;
const double pwm_freq = 20000.0;
const double dead_time = 1e-6;
const double start_delay = 0.10;
const double ramp_time = 0.30;       /* Was 0.10 */
const double kp_v = 0.04;
const double ki_v = 1.0;
const double kp_i = 40.0;
const double i_peak_max = 3.0;
const double v_filter_tau = 0.005;   /* Was 0.03 */
const double L_filter = 0.02;        /* Input inductor 20 mH */
const double R_load = 800.0;         /* Used only for the starting value of the integral */
const double power_gain = 155.6;     /* Input power / i_peak = 220 V x 0.707 */

static double voltage_integral = 0.0;
static double filtered_vdc = 0.0;
static double ramp_start_voltage = 0.0;
static double ramp_start_time = 0.0;
static double switch_on_time = 0.0;
static double prev_i_ref = 0.0;
static int enabled = 0;
static int previous_pair = 0;

const double v_target = 400.0;
double v_grid = in[0];
double i_grid = in[1];
double v_dc   = in[2];

double ramp, v_ref, error_v, i_peak, i_ref, di_ref;
double v_bridge, modulation, cycles, phase, carrier;
int requested_pair;
int just_enabled = 0;

/* All four switches stay off unless the code below turns a pair on */
out[0] = 0.0;
out[1] = 0.0;
out[2] = 0.0;
out[3] = 0.0;
out[4]= v_target;

if (t < start_delay || v_dc < 280.0 || v_target <= 0.0) {
    enabled = 0;
    previous_pair = 0;
    voltage_integral = 0.0;
    prev_i_ref = 0.0;
} else {
    if (!enabled) {
        enabled = 1;
        just_enabled = 1;
        filtered_vdc = v_dc;
        ramp_start_voltage = v_dc;
        ramp_start_time = t;
        /* Load current from the power balance, so the integral starts close to its final value */
        voltage_integral = (v_dc * v_dc / R_load) / power_gain;
    }

    /* Raise the voltage target slowly from the present voltage to the final one */
    ramp = (t - ramp_start_time) / ramp_time;
    if (ramp > 1.0) ramp = 1.0;
    v_ref = ramp_start_voltage + ramp * (v_target - ramp_start_voltage);

    /* Filter the 120 Hz ripple out of the measured output voltage */
    filtered_vdc += delt / (v_filter_tau + delt)
                    * (v_dc - filtered_vdc);
    error_v = v_ref - filtered_vdc;

    /* Voltage PI with anti-windup */
    i_peak = kp_v * error_v + voltage_integral;
    if ((i_peak < i_peak_max && error_v > 0.0) ||
        (i_peak > 0.0 && error_v < 0.0)) {
        voltage_integral += ki_v * error_v * delt;
    }
    i_peak = kp_v * error_v + voltage_integral;
    if (i_peak < 0.0) i_peak = 0.0;
    if (i_peak > i_peak_max) i_peak = i_peak_max;

    /* Current target with the same shape as the grid voltage */
    i_ref = i_peak * v_grid / grid_peak;

    /* Slope of the current target, used to cancel the inductor voltage in advance */
    di_ref = just_enabled ? 0.0 : (i_ref - prev_i_ref) / delt;
    prev_i_ref = i_ref;

    /* Bridge voltage = left leg - right leg.
       v_grid and L*di_ref/dt are feedforward, the kp_i term corrects the current error */
    v_bridge = v_grid - L_filter * di_ref - kp_i * (i_ref - i_grid);
    modulation = v_bridge / v_dc;
    if (modulation > 0.95) modulation = 0.95;
    if (modulation < -0.95) modulation = -0.95;

    /* Triangle carrier: -1 -> +1 -> -1, period 50 us */
    cycles = t * pwm_freq;
    phase = cycles - (int)cycles;
    if (phase < 0.5)
        carrier = 4.0 * phase - 1.0;
    else
        carrier = 3.0 - 4.0 * phase;

    requested_pair = (modulation >= carrier) ? 1 : -1;

    /* When the diagonal pair changes, keep both off for 1 us, then turn on the new pair */
    if (requested_pair != previous_pair) {
        previous_pair = requested_pair;
        switch_on_time = t + dead_time;
    }

    if (t >= switch_on_time) {
        if (requested_pair == 1) {
            out[0] = 1.0;  /* left upper */
            out[3] = 1.0;  /* right lower */
        } else {
            out[1] = 1.0;  /* right upper */
            out[2] = 1.0;  /* left lower */
        }
    }
}

}

void SimulationBegin(
        const char *szId, int nInputCount, int nOutputCount,
         int nParameterCount, const char ** pszParameters,
         int *pnError, char * szErrorMsg,
         void ** reserved_UserData, int reserved_ThreadIndex, void * reserved_AppPtr)
{

}

void SimulationEnd(const char *szId, void ** reserved_UserData, int reserved_ThreadIndex, void * reserved_AppPtr)
{

}

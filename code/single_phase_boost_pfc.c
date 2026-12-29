/* Single-phase boost PFC (diode bridge + one switch), PSIM C block (3 inputs, 1 output)
   220 Vrms / 60 Hz in, 400 V out, 800 ohm load (about 200 W)
   Inputs : 0 AC input voltage (the code uses its absolute value)   1 inductor current   2 output voltage
   Output : 0 MOSFET gate (1 = ON) */
#include <Stdlib.h>
#include <String.h>
#include <math.h>
#include <Psim.h>

void SimulationStep(
        double t, double delt, double *in, double *out,
         int *pnError, char * szErrorMsg,
         void ** reserved_UserData, int reserved_ThreadIndex, void * reserved_AppPtr)
{

const double v_peak = 311.13;
const double pwm_freq = 20000.0;
const double start_delay = 0.10;
const double ramp_time = 0.30;
const double kp_v = 0.04;
const double ki_v = 1.0;
const double kp_i = 20.0;
const double i_peak_max = 3.0;
const double v_filter_tau = 0.005;
const double L_boost = 0.01;         /* Inductor 10 mH */
const double R_load = 800.0;         /* Used only for the starting value of the integral */
const double power_gain = 155.6;     /* Input power / i_peak = 220 V x 0.707 */
const double duty_max = 0.95;

static double voltage_integral = 0.0;
static double filtered_vout = 0.0;
static double ramp_start_voltage = 0.0;
static double ramp_start_time = 0.0;
static double prev_i_ref = 0.0;
static int enabled = 0;

const double v_target = 400.0;
double v_rect = fabs(in[0]);
double i_L    = in[1];
double v_out  = in[2];

double ramp, v_ref, error_v, i_peak, i_ref, di_ref;
double v_boost, duty, cycles, phase;
int just_enabled = 0;

/* Switch off by default (the diodes still charge the capacitor) */
out[0] = 0.0;

if (t < start_delay || v_out < 280.0) {
    enabled = 0;
    voltage_integral = 0.0;
    prev_i_ref = 0.0;
} else {
    if (!enabled) {
        enabled = 1;
        just_enabled = 1;
        filtered_vout = v_out;
        ramp_start_voltage = v_out;
        ramp_start_time = t;
        /* Load current from the power balance, so the integral starts close to its final value */
        voltage_integral = (v_out * v_out / R_load) / power_gain;
    }

    /* Raise the voltage target slowly from the present voltage to the final one */
    ramp = (t - ramp_start_time) / ramp_time;
    if (ramp > 1.0) ramp = 1.0;
    v_ref = ramp_start_voltage + ramp * (v_target - ramp_start_voltage);

    /* Filter the 120 Hz ripple out of the measured output voltage */
    filtered_vout += delt / (v_filter_tau + delt)
                     * (v_out - filtered_vout);
    error_v = v_ref - filtered_vout;

    /* Voltage PI with anti-windup */
    i_peak = kp_v * error_v + voltage_integral;
    if ((i_peak < i_peak_max && error_v > 0.0) ||
        (i_peak > 0.0 && error_v < 0.0)) {
        voltage_integral += ki_v * error_v * delt;
    }
    i_peak = kp_v * error_v + voltage_integral;
    if (i_peak < 0.0) i_peak = 0.0;
    if (i_peak > i_peak_max) i_peak = i_peak_max;

    /* Current target with the same shape as the rectified input voltage (never below 0) */
    i_ref = i_peak * v_rect / v_peak;

    /* Slope of the current target, used to cancel the inductor voltage in advance */
    di_ref = just_enabled ? 0.0 : (i_ref - prev_i_ref) / delt;
    prev_i_ref = i_ref;

    /* Inductor: L di/dt = v_rect - (1 - duty) * v_out
       v_boost is the wanted value of (1 - duty) * v_out.
       v_rect and L*di_ref/dt are feedforward, the kp_i term corrects the current error */
    v_boost = v_rect - L_boost * di_ref - kp_i * (i_ref - i_L);
    duty = 1.0 - v_boost / v_out;
    if (duty < 0.0) duty = 0.0;
    if (duty > duty_max) duty = duty_max;

    /* Sawtooth PWM: ON during the first part of each period */
    cycles = t * pwm_freq;
    phase = cycles - (int)cycles;
    out[0] = (phase < duty) ? 1.0 : 0.0;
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

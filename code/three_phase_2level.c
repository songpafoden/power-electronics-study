/* Three-phase 2-level PWM rectifier, PSIM C block (5 inputs, 16 outputs)
   380 Vrms (line) / 60 Hz in, 700 V DC out, L = 5 mH per phase, C = 1 mF, R = 245 ohm (about 2 kW)
   Inputs : 0 v_ab   1 v_bc   2 i_a   3 i_b (+ from the grid into the rectifier)   4 v_dc
   Outputs: 0 A upper   1 A lower   2 B upper   3 B lower   4 C upper   5 C lower
            6 PLL angle theta (rad)   7 i_d (A)   8 i_q (A)   9 to 15 signals to watch */
#include <Stdlib.h>
#include <String.h>
#include <math.h>
#include <Psim.h>

void SimulationStep(
        double t, double delt, double *in, double *out,
         int *pnError, char * szErrorMsg,
         void ** reserved_UserData, int reserved_ThreadIndex, void * reserved_AppPtr)
{

const double PI2 = 6.283185307;
const double SQ3 = 1.732050808;
const double f_grid = 60.0;
const double pwm_freq = 20000.0;
const double dead_time = 1e-6;
const double start_delay = 0.05;
const double v_dc_min = 450.0;     /* Above this the diodes have charged the DC link (about 537 V) */
const double v_target = 700.0;
const double ramp_time = 0.20;
const double kp_pll = 266.0;       /* PLL bandwidth about 30 Hz */
const double ki_pll = 35500.0;
const double kp_v = 0.1;           /* Voltage loop about 10 Hz */
const double ki_v = 2.0;
const double id_max = 10.0;        /* Limit of the d-axis current (A, peak) */
const double kp_i = 30.0;          /* Current loop about 1 kHz */
const double ki_i = 20000.0;
const double L_filter = 0.005;     /* Input inductor 5 mH */
const double R_load = 245.0;       /* Used only for the starting value of the integral */
const double v_peak = 311.13;      /* Phase voltage peak = 380 x 1.414 / 1.732 */

static double theta = 0.0;
static double pll_integral = 376.99;   /* 2 pi x 60 */
static double voltage_integral = 0.0;
static double id_integral = 0.0;
static double iq_integral = 0.0;
static double ramp_start_voltage = 0.0;
static double ramp_start_time = 0.0;
static double switch_on_time[3] = {0.0, 0.0, 0.0};
static int previous_leg[3] = {-1, -1, -1};
static int enabled = 0;

double v_ab = in[0];
double v_bc = in[1];
double i_a  = in[2];
double i_b  = in[3];
double v_dc = in[4];

double v_a, v_b, v_c, v_alpha, v_beta, i_alpha, i_beta;
double c, s, v_d, v_q, v_mag, omega, i_d, i_q;
double ramp, v_ref, error_v, id_ref, iq_ref, err_d, err_q;
double u_d, u_q, vc_d, vc_q, vc_alpha, vc_beta, v_ref_abc[3], duty;
double cycles, phase, carrier;
int k, leg;

for (k = 0; k < 6; k++) out[k] = 0.0;

/* 1) Line voltages -> phase voltages (balanced: v_a + v_b + v_c = 0) */
v_a = (2.0 * v_ab + v_bc) / 3.0;
v_b = (v_bc - v_ab) / 3.0;
v_c = -v_a - v_b;

/* 2) Clarke: 3 phases -> 2 axes (alpha, beta) */
v_alpha = v_a;
v_beta  = (v_b - v_c) / SQ3;
i_alpha = i_a;
i_beta  = (i_a + 2.0 * i_b) / SQ3;     /* i_c = -i_a - i_b */

/* 3) PLL: turn theta until v_q is 0, then v_d is the phase voltage peak */
c = cos(theta);
s = sin(theta);
v_d =  c * v_alpha + s * v_beta;
v_q = -s * v_alpha + c * v_beta;
v_mag = sqrt(v_alpha * v_alpha + v_beta * v_beta) + 1.0;
pll_integral += ki_pll * (v_q / v_mag) * delt;
omega = pll_integral + kp_pll * (v_q / v_mag);
theta += omega * delt;
if (theta > PI2) theta -= PI2;
if (theta < 0.0) theta += PI2;

/* 4) Park: split the current into d (active) and q (reactive) */
i_d =  c * i_alpha + s * i_beta;
i_q = -s * i_alpha + c * i_beta;

if (t < start_delay || v_dc < v_dc_min) {
    enabled = 0;
    voltage_integral = 0.0;
    id_integral = 0.0;
    iq_integral = 0.0;
    for (k = 0; k < 3; k++) previous_leg[k] = -1;
    return;                               /* Gates off, the diodes rectify */
}

if (!enabled) {
    enabled = 1;
    ramp_start_voltage = v_dc;
    ramp_start_time = t;
    /* Load current from the power balance, so the integral starts close to its final value */
    voltage_integral = (v_dc * v_dc / R_load) / (1.5 * v_peak);
}

/* 5) Voltage PI: ramp the target and find the i_d that is needed */
ramp = (t - ramp_start_time) / ramp_time;
if (ramp > 1.0) ramp = 1.0;
v_ref = ramp_start_voltage + ramp * (v_target - ramp_start_voltage);
error_v = v_ref - v_dc;

id_ref = kp_v * error_v + voltage_integral;
if ((id_ref < id_max && error_v > 0.0) || (id_ref > -id_max && error_v < 0.0)) {
    voltage_integral += ki_v * error_v * delt;
}
id_ref = kp_v * error_v + voltage_integral;
if (id_ref >  id_max) id_ref =  id_max;
if (id_ref < -id_max) id_ref = -id_max;
iq_ref = 0.0;                             /* No reactive current -> power factor 1 */

/* 6) d and q current PI + cross-coupling terms (omega L) + grid voltage feedforward */
err_d = id_ref - i_d;
err_q = iq_ref - i_q;
id_integral += ki_i * err_d * delt;
iq_integral += ki_i * err_q * delt;
u_d = kp_i * err_d + id_integral;
u_q = kp_i * err_q + iq_integral;
vc_d = v_d - u_d + omega * L_filter * i_q;
vc_q = v_q - u_q - omega * L_filter * i_d;

/* 7) Inverse Park, inverse Clarke: the three phase voltages the rectifier must make */
vc_alpha = c * vc_d - s * vc_q;
vc_beta  = s * vc_d + c * vc_q;
v_ref_abc[0] = vc_alpha;
v_ref_abc[1] = -0.5 * vc_alpha + 0.5 * SQ3 * vc_beta;
v_ref_abc[2] = -0.5 * vc_alpha - 0.5 * SQ3 * vc_beta;

/* 8) Sine PWM: duty of the upper switch = 0.5 + v_ref / v_dc, compared with a triangle (0 -> 1 -> 0, 50 us) */
cycles = t * pwm_freq;
phase = cycles - (int)cycles;
carrier = (phase < 0.5) ? 2.0 * phase : 2.0 - 2.0 * phase;

for (k = 0; k < 3; k++) {
    duty = 0.5 + v_ref_abc[k] / v_dc;
    if (duty > 1.0) duty = 1.0;           /* Overmodulation: clamp */
    if (duty < 0.0) duty = 0.0;
    leg = (duty >= carrier) ? 1 : 0;

    /* When a leg changes state, keep both switches off for 1 us, then turn on the new one */
    if (leg != previous_leg[k]) {
        previous_leg[k] = leg;
        switch_on_time[k] = t + dead_time;
    }
    if (t >= switch_on_time[k]) {
        if (leg == 1) out[2 * k] = 1.0;       /* upper switch */
        else          out[2 * k + 1] = 1.0;   /* lower switch */
    }
}

out[6] = theta;
out[7] = i_d;
out[8] = i_q;

out[9] = v_a;
out[10] = v_b;
out[11] = v_c;
out[12] = v_alpha;
out[13] = v_beta;
out[14] = v_d;
out[15] = v_q;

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

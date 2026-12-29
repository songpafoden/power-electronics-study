/* Three-phase 3-level Vienna rectifier, PSIM C block (6 inputs, 40 outputs)
   380 Vrms (line) / 60 Hz in, 700 V DC out (upper C 350 V + lower C 350 V)
   L = 5 mH per phase, C = 2 mF each, R = 245 ohm (P to N, about 2 kW)

   Each phase: grid -> L -> node x -> upper diode (x->P), lower diode (N->x), bidirectional switch (x<->M)
     switch ON  : x = M (0 V)
     switch OFF : current + gives x = P (+350 V), current - gives x = N (-350 V)

   Inputs : 0 v_ab   1 v_bc   2 i_a   3 i_b (+ from the grid into the rectifier)
            4 v_dc (P to N)   5 v_up (P to M, upper capacitor)
   Outputs: 0 A switch   1 B switch   2 C switch   3 PLL angle theta (rad)
            4 i_d (A)   5 i_q (A)   6 v_up - v_low (V)   7 to 39 signals to watch

   The fault checks described in 04-protection.md are not part of this version. */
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
const double pwm_freq = 20000.0;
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
const double k_np = 5.0;           /* Neutral-point balancing gain (V / V), 0 turns it off */

static double theta = 0.0;
static double pll_integral = 376.99;   /* 2 pi x 60 */
static double voltage_integral = 0.0;
static double id_integral = 0.0;
static double iq_integral = 0.0;
static double ramp_start_voltage = 0.0;
static double ramp_start_time = 0.0;
static int enabled = 0;

double v_ab = in[0];
double v_bc = in[1];
double i_a  = in[2];
double i_b  = in[3];
double v_dc = in[4];
double v_up = in[5];
double v_low = v_dc - v_up;

double v_a, v_b, v_c, v_alpha, v_beta, i_alpha, i_beta;
double c, s, v_d, v_q, v_mag, omega, i_d, i_q;
double ramp, v_ref, error_v, id_ref, iq_ref, err_d, err_q;
double u_d, u_q, vc_d, vc_q, vc_alpha, vc_beta;
double v_ref_abc[3], i_abc[3], v_max, v_min, v_zero, m, level;
double cycles, phase, carrier;
int k, off;

for (k = 0; k < 40; k++) out[k] = 0.0;    /* The C block needs all 40 outputs */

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
out[3] = theta;
out[4] = i_d;
out[5] = i_q;
out[6] = v_up - v_low;

/* Signals to watch (1): set before the return below, so they also work from 0 to 0.05 s */
out[7]  = v_a;                  /* Phase voltages (V) */
out[8]  = v_b;
out[9]  = v_c;
out[10] = v_alpha;              /* Voltage after Clarke (V) */
out[11] = v_beta;
out[12] = i_alpha;              /* Current after Clarke (A) */
out[13] = i_beta;
out[14] = v_d;                  /* Voltage after Park (V) */
out[15] = v_q;
out[16] = omega / PI2;          /* PLL frequency (Hz) */

if (t < start_delay || v_dc < v_dc_min) {
    enabled = 0;
    voltage_integral = 0.0;
    id_integral = 0.0;
    iq_integral = 0.0;
    return;                               /* Switches off, the six diodes rectify */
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
if (id_ref < 0.0) id_ref = 0.0;           /* A Vienna rectifier cannot send power back to the grid */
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
i_abc[0] = i_a;
i_abc[1] = i_b;
i_abc[2] = -i_a - i_b;

/* 8) Add the same voltage to all three phases. The line voltages, and so the currents, do not change.
      (a) minus half of (max + min) keeps the references inside +-v_dc/2
      (b) if the upper capacitor is higher, shift the references down to balance the midpoint (M) */
v_max = v_ref_abc[0];
v_min = v_ref_abc[0];
for (k = 1; k < 3; k++) {
    if (v_ref_abc[k] > v_max) v_max = v_ref_abc[k];
    if (v_ref_abc[k] < v_min) v_min = v_ref_abc[k];
}
v_zero = -0.5 * (v_max + v_min) - k_np * (v_up - v_low);

/* 9) PWM: OFF ratio = |reference| / (voltage of the capacitor in use)
      Triangle 0 -> 1 -> 0, 50 us. The negative half compares with the flipped triangle. */
cycles = t * pwm_freq;
phase = cycles - (int)cycles;
carrier = (phase < 0.5) ? 2.0 * phase : 2.0 - 2.0 * phase;

for (k = 0; k < 3; k++) {
    m = v_ref_abc[k] + v_zero;            /* Reference voltage measured from M */
    if (m * i_abc[k] < 0.0) {
        out[k] = 1.0;                     /* Current and reference have opposite signs, so P or N cannot be reached -> hold 0 V */
        continue;
    }
    level = (m > 0.0) ? m / v_up : -m / v_low;
    if (level > 1.0) level = 1.0;         /* Overmodulation: clamp */
    if (m > 0.0) off = (level >= carrier);          /* OFF gives x = P (+350 V) */
    else         off = (level >= 1.0 - carrier);    /* OFF gives x = N (-350 V) */
    out[k] = off ? 0.0 : 1.0;             /* ON gives x = M (0 V) */
}
/* One switch per phase cannot short the DC link, so no dead time is needed */

/* Signals to watch (2): 0 until the control starts */
out[17] = v_ref;                /* Voltage target (V) */
out[18] = error_v;              /* Voltage error (V) */
out[19] = voltage_integral;     /* Voltage PI integral (A) */
out[20] = id_ref;               /* Active current target (A) */
out[21] = err_d;                /* Current error (A) */
out[22] = err_q;
out[23] = u_d;                  /* Current PI output = voltage across the inductor (V) */
out[24] = u_q;
out[25] = vc_d;                 /* Rectifier voltage, dq (V) */
out[26] = vc_q;
out[27] = vc_alpha;             /* After inverse Park (V) */
out[28] = vc_beta;
out[29] = v_ref_abc[0];         /* After inverse Clarke, 3 phases (V) */
out[30] = v_ref_abc[1];
out[31] = v_ref_abc[2];
out[32] = v_zero;               /* Voltage added to all three phases (V) */
for (k = 0; k < 3; k++) {
    m = v_ref_abc[k] + v_zero;
    out[33 + k] = m;                                  /* 33, 34, 35: final reference A, B, C (V) */
    out[37 + k] = (m > 0.0) ? m / v_up : -m / v_low;  /* 37, 38, 39: OFF ratio A, B, C (0 to 1) */
}
out[36] = carrier;              /* Triangle carrier (0 to 1) */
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

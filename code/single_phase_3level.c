/* Single-phase 3-level PFC, PSIM C block (3 inputs, 1 output)
   220 Vrms / 60 Hz in, 800 V out
   Inputs : 0 grid voltage (signed)   1 inductor current (+ from the grid into the converter)
            2 output voltage (C1 + C2)
   Output : 0 gate of the bidirectional switch (both devices share it) */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <Psim.h>

static double v_filt = 0.0;
static double integ = 0.0;
static double i_ref_prev = 0.0;
static double v_start = 0.0;
static double t_start_ctrl = 0.0;
static int init_done = 0;
static int started = 0;

static const double VPK = 311.0;
static const double V_TARGET = 800.0;
static const double R_LOAD = 2450.0;
static const double L_AC = 0.01;
static const double FSW = 20000.0;
static const double KP_V = 0.04;
static const double KI_V = 1.0;
static const double KP_I = 20.0;
static const double TAU_V = 0.005;
static const double T_RAMP = 0.3;
static const double T_START = 0.05;
static const double V_START_MIN = 560.0;
static const double I_PEAK_MAX = 3.0;
static const double D_MAX = 0.95;

void SimulationBegin(
    const char *szId, int nInputCount, int nOutputCount,
    int nParameterCount, const char **pszParameters,
    int *pnError, char *szErrorMsg,
    void **reserved_UserData, int reserved_ThreadIndex, void *reserved_AppPtr)
{
    v_filt = 0.0;
    integ = 0.0;
    i_ref_prev = 0.0;
    v_start = 0.0;
    t_start_ctrl = 0.0;
    init_done = 0;
    started = 0;

    if (nInputCount < 3 || nOutputCount < 1) {
        *pnError = 1;
        strcpy(szErrorMsg, "C block requires 3 inputs and 1 output.");
    }
}

void SimulationStep(
    double t, double delt, double *in, double *out,
    int *pnError, char *szErrorMsg,
    void **reserved_UserData, int reserved_ThreadIndex, void *reserved_AppPtr)
{
    double v_in, i_L, v_out, gate;
    double ramp, v_ref, err;
    double i_peak_unsat, i_peak;
    int sat_hi, sat_lo;
    double i_ref, di_ref, v_A, v_half, duty, carrier;

    v_in = in[0];
    i_L = in[1];
    v_out = in[2];
    gate = 0.0;

    if (!init_done) {
        v_filt = v_out;
        init_done = 1;
    }
    v_filt += (v_out - v_filt) * delt / TAU_V;

    if (!started && t >= T_START && v_out >= V_START_MIN) {
        started = 1;
        v_start = v_filt;
        t_start_ctrl = t;
        integ = (v_filt * v_filt / R_LOAD) / (VPK / 2.0);
        i_ref_prev = integ * v_in / VPK;
    }

    if (started) {
        ramp = (t - t_start_ctrl) / T_RAMP;
        if (ramp > 1.0) ramp = 1.0;
        v_ref = v_start + (V_TARGET - v_start) * ramp;
        err = v_ref - v_filt;

        i_peak_unsat = KP_V * err + integ;
        i_peak = i_peak_unsat;
        sat_hi = 0;
        sat_lo = 0;
        if (i_peak > I_PEAK_MAX) { i_peak = I_PEAK_MAX; sat_hi = 1; }
        if (i_peak < 0.0) { i_peak = 0.0; sat_lo = 1; }
        if ((!sat_hi && !sat_lo) || (sat_hi && err < 0.0) || (sat_lo && err > 0.0)) {
            integ += KI_V * err * delt;
        }

        i_ref = i_peak * v_in / VPK;
        di_ref = (i_ref - i_ref_prev) / delt;
        i_ref_prev = i_ref;

        v_A = v_in - L_AC * di_ref - KP_I * (i_ref - i_L);

        v_half = 0.5 * v_out;
        if (v_half < 1.0) v_half = 1.0;
        duty = 1.0 - fabs(v_A) / v_half;
        if (duty < 0.0) duty = 0.0;
        if (duty > D_MAX) duty = D_MAX;

        carrier = fmod(t * FSW, 1.0);
        gate = (carrier < duty) ? 1.0 : 0.0;
    }

    out[0] = gate;
}

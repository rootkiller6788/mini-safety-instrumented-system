/*
 * iec61511_voting.h ? Voting Architecture Analysis for SIS
 * Reference: IEC 61511-1:2016 Clause 11.4; IEC 61508-2:2010 Clause 7.4.4
 *
 * Voting architectures (MooN = M-out-of-N) define how many channels
 * must agree to take safety action. This determines:
 *   - Hardware Fault Tolerance (HFT = N - M)
 *   - Spurious Trip Rate (STR)
 *   - Safety Availability
 *   - Safety Integrity
 *
 * Common architectures in process industry:
 *   1oo1: Single channel, no fault tolerance, lowest cost
 *   1oo2: Dual channel, high safety, moderate spurious trips
 *   2oo2: Dual channel, high availability, lower safety
 *   2oo3: Triple channel, balanced safety & availability
 *   2oo4D: Quad channel, highest safety & availability, complex & expensive
 *
 * Key relationships:
 *   HFT = N - M
 *   SFF = (?_S + ?_DD) / (?_S + ?_DD + ?_DU)
 *   STR ? (M * ?_S) depends on voting and architecture
 */

#ifndef IEC61511_VOTING_H
#define IEC61511_VOTING_H

#include <stdint.h>
#include "iec61511_sil.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ?? Voting Architecture ???????????????????????????????????????????????????? */
typedef struct {
    int     m;              /* Channels required to trip (M) */
    int     n;              /* Total channels (N) */
    int     hft;            /* Hardware Fault Tolerance = N - M */
    /* Failure rates per channel */
    double  lambda_du;      /* Dangerous undetected [h??] */
    double  lambda_dd;      /* Dangerous detected [h??] */
    double  lambda_s;       /* Safe [h??] */
    /* Architectural parameters */
    double  beta;           /* CCF beta factor [0, 1] */
    double  beta_d;         /* Diagnostic CCF beta factor [0, 1] */
    int     ti;             /* Proof test interval [h] */
    double  mttr;           /* Mean time to repair [h] */
    int     has_diagnostics;/* 1 = automatic diagnostics present */
} iec61511_voting_arch_t;

/* ?? Voting Analysis Results ???????????????????????????????????????????????? */
typedef struct {
    double  sff;            /* Safe Failure Fraction [0, 1] */
    double  pfd_avg;        /* Average PFD */
    double  str_per_year;   /* Spurious Trip Rate [per year] */
    double  mttfs;          /* Mean Time To Fail Spurious [years] */
    double  mttfd;          /* Mean Time To Fail Dangerous [years] */
    double  rrf;            /* Risk Reduction Factor */
    int     arch_constraint_ok; /* Architectural constraints satisfied */
    int     hft_required;   /* Minimum required HFT per IEC 61508-2 */
    int     hft_achieved;   /* Achieved HFT */
    iec61511_sil_level_t max_sil_sff; /* Max SIL based on SFF + HFT */
} iec61511_voting_result_t;

/* ?? Voting Architecture Functions ?????????????????????????????????????????? */

/**
 * iec61511_voting_parse ? Parse "XooY" voting string into M, N.
 *   e.g., "1oo1" ? m=1,n=1; "2oo3" ? m=2,n=3; "1oo2d" ? m=1,n=2,diag=1
 * Complexity: O(1).
 * @param str    Input string (null-terminated)
 * @param arch   Output architecture (M, N, HFT set)
 * @return       1 on successful parse, 0 on invalid format
 */
int iec61511_voting_parse(const char *str, iec61511_voting_arch_t *arch);

/**
 * iec61511_voting_validate ? Validate that M, N form a valid voting
 * architecture (1 ? M ? N).
 * Complexity: O(1).
 * @param arch   Architecture to validate
 * @return       1 if valid, 0 otherwise
 */
int iec61511_voting_validate(const iec61511_voting_arch_t *arch);

/**
 * iec61511_voting_analyze ? Full voting architecture analysis:
 * compute SFF, PFD_avg, STR, check architectural constraints.
 * Complexity: O(1).
 * @param arch    Input architecture with failure rates
 * @param result  Output analysis results
 */
void iec61511_voting_analyze(const iec61511_voting_arch_t *arch,
                              iec61511_voting_result_t *result);

/**
 * iec61511_voting_compare ? Compare two architectures for a given SIL target.
 * Returns which architecture is recommended based on:
 *   1. Safety integrity (meets SIL)
 *   2. Spurious trip rate (lower is better)
 *   3. Cost/complexity (lower N is better)
 * Complexity: O(1).
 * @param arch_a   First architecture
 * @param arch_b   Second architecture
 * @param target   Target SIL
 * @return        -1 if arch_a preferred, 1 if arch_b preferred, 0 if equivalent
 */
int iec61511_voting_compare(const iec61511_voting_arch_t *arch_a,
                            const iec61511_voting_arch_t *arch_b,
                            iec61511_sil_level_t target);

/**
 * iec61511_voting_sff ? Calculate Safe Failure Fraction.
 *   SFF = (?_S + ?_DD) / (?_S + ?_DD + ?_DU)
 * Complexity: O(1).
 * @param lambda_s   Safe failure rate
 * @param lambda_dd  Dangerous detected failure rate
 * @param lambda_du  Dangerous undetected failure rate
 * @return           SFF [0, 1], or 1.0 if total rate is zero
 */
double iec61511_voting_sff(double lambda_s, double lambda_dd,
                           double lambda_du);

/**
 * iec61511_voting_diagnostic_coverage ? Calculate Diagnostic Coverage (DC).
 *   DC = ?_DD / (?_DD + ?_DU)
 * Complexity: O(1).
 * @param lambda_dd  Dangerous detected failure rate
 * @param lambda_du  Dangerous undetected failure rate
 * @return           DC [0, 1]
 */
double iec61511_voting_diagnostic_coverage(double lambda_dd,
                                           double lambda_du);

#ifdef __cplusplus
}
#endif

#endif /* IEC61511_VOTING_H */

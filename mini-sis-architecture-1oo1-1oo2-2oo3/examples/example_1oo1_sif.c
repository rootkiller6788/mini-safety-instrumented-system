#include <stdio.h>
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"

int main(void) {
    printf("=== Example: 1oo1 SIF PFDavg Calculation ===\n\n");
    double lambda_du = 5.0e-7;
    double t1_hours = 8760.0;
    printf("Input: lambda_DU = %.1e /hour\n", lambda_du);
    printf("       T1 (proof test interval) = %.0f hours (1 year)\n\n", t1_hours);
    double pfdavg = pfd_1oo1(lambda_du, t1_hours);
    double rrf = 1.0 / pfdavg;
    printf("PFDavg = %.3e\n", pfdavg);
    printf("RRF = %.0f\n", rrf);
    SIL_Level sil;
    if (pfdavg < 1e-5) sil = SIL_4;
    else if (pfdavg < 1e-4) sil = SIL_4;
    else if (pfdavg < 1e-3) sil = SIL_3;
    else if (pfdavg < 1e-2) sil = SIL_2;
    else if (pfdavg < 1e-1) sil = SIL_1;
    else sil = SIL_0;
    printf("Achieved SIL: %d\n", (int)sil);
    printf("\nConclusion: A 1oo1 architecture with lambda_DU=5e-7\n");
    printf("and annual proof testing achieves SIL 2.\n");
    return 0;
}

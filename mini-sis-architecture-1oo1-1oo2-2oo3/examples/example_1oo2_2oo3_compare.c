#include <stdio.h>
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"
#include "sis_arch_spurious_trip.h"

int main(void) {
    printf("=== Example: 1oo2 vs 2oo3 Architecture Comparison ===\n\n");
    double lambda_du = 1.0e-6;
    double lambda_s = 5.0e-6;
    double t1 = 8760.0;
    double beta = 0.05;
    double mttr = 8.0;
    printf("Parameters:\n");
    printf("  lambda_DU = %.1e /hour\n", lambda_du);
    printf("  lambda_S  = %.1e /hour\n", lambda_s);
    printf("  T1 = %.0f hours\n", t1);
    printf("  beta = %.2f\n", beta);
    printf("  MTTR = %.0f hours\n\n", mttr);
    printf("%-10s %-15s %-15s %-15s\n", "Arch", "PFDavg", "STR(/hr)", "Safety+Avail");
    printf("--------------------------------------------------------------\n");
    double pfd_1oo2 = pfd_1oo2(lambda_du, t1, beta);
    double str_1oo2 = str_1oo2(lambda_s, beta);
    printf("%-10s %-15.3e %-15.3e %-15.3e\n", "1oo2", pfd_1oo2, str_1oo2, pfd_1oo2+str_1oo2);
    double pfd_2oo3 = pfd_2oo3(lambda_du, t1, beta);
    double str_2oo3 = str_2oo3(lambda_s, beta, mttr);
    printf("%-10s %-15.3e %-15.3e %-15.3e\n", "2oo3", pfd_2oo3, str_2oo3, pfd_2oo3+str_2oo3);
    printf("\nAnalysis:\n");
    printf("  1oo2 has lower PFDavg (safer) but higher spurious trip rate.\n");
    printf("  2oo3 has slightly higher PFDavg but much lower STR.\n");
    printf("  Choose 1oo2 for safety-critical, 2oo3 for availability-critical.\n");
    return 0;
}

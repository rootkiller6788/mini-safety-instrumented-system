#include <stdio.h>
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"
#include "sis_arch_topology.h"

int main(void) {
    printf("=== Example: Complete SIF Topology Design ===\n\n");
    SISTopology topo;
    memset(&topo, 0, sizeof(topo));
    topo.sensor_voting = &VOTING_2oo3;
    topo.logic_voting = &VOTING_1oo2;
    topo.actuator_voting = &VOTING_1oo2;
    topo.sensor_lambda_du = 5.0e-7;
    topo.logic_lambda_du = 1.0e-7;
    topo.actuator_lambda_du = 1.0e-6;
    topo.sensor_beta = 0.05;
    topo.logic_beta = 0.02;
    topo.actuator_beta = 0.05;
    topo.proof_test_interval = 8760.0;
    printf("SIF Design:\n");
    printf("  Sensor:  2oo3 (lambda_DU=%.1e, beta=%.2f)\n", topo.sensor_lambda_du, topo.sensor_beta);
    printf("  Logic:   1oo2 (lambda_DU=%.1e, beta=%.2f)\n", topo.logic_lambda_du, topo.logic_beta);
    printf("  Actuator: 1oo2 (lambda_DU=%.1e, beta=%.2f)\n\n", topo.actuator_lambda_du, topo.actuator_beta);
    TopologyPFD result = topology_compute_pfd(&topo);
    printf("PFD Breakdown:\n");
    printf("  Sensor:   %.3e (%.1f%%)\n", result.pfd_sensor, result.pfd_sensor_pct);
    printf("  Logic:    %.3e (%.1f%%)\n", result.pfd_logic, result.pfd_logic_pct);
    printf("  Actuator: %.3e (%.1f%%)\n", result.pfd_actuator, result.pfd_actuator_pct);
    printf("  TOTAL:    %.3e\n\n", result.pfd_total);
    if (result.pfd_total < 1e-4) {
        printf("Result: Achieves SIL 3!\n");
    } else if (result.pfd_total < 1e-3) {
        printf("Result: Achieves SIL 2\n");
    } else {
        printf("Result: Only achieves SIL 1\n");
    }
    return 0;
}

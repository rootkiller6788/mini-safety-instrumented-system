#ifndef SIS_ARCH_TOPOLOGY_H
#define SIS_ARCH_TOPOLOGY_H
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"
typedef enum { TOPOLOGY_PURE_PARALLEL=0,TOPOLOGY_HYBRID=1,TOPOLOGY_DISTRIBUTED=2,TOPOLOGY_NESTED=3 } TopologyStructureType;
typedef struct { TopologyStructureType type; const VotingTopology *sensor_voting;
    const VotingTopology *logic_voting; const VotingTopology *actuator_voting;
    double sensor_lambda_du; double logic_lambda_du; double actuator_lambda_du;
    double sensor_beta; double logic_beta; double actuator_beta;
    double proof_test_interval; } SISTopology;
typedef struct { double pfd_sensor; double pfd_logic; double pfd_actuator;
    double pfd_total; double pfh_total; SIL_Level achieved_sil;
    bool meets_sil_target; double pfd_sensor_pct; double pfd_logic_pct;
    double pfd_actuator_pct; double weakest_link_pct; } TopologyPFD;
typedef struct { double pfd_sensors; double pfd_logics; double pfd_actuators;
    double pfd_common_sensors; double pfd_common_logics; double pfd_common_actuators;
    double pfd_total; } TopologyPFDDetailed;
typedef struct { const SISTopology *topology; double pfd_total;
    double cost_total; double availability; bool sil_met; } TopologyCandidate;
TopologyPFD topology_compute_pfd(const SISTopology *t);
TopologyPFDDetailed topology_compute_pfd_detailed(const SISTopology *t);
void topology_optimize_for_sil(SIL_Level target, double lds, double ldl, double lda,
    double beta, double t1, TopologyCandidate *r, int max_r, int *n_r);
double topology_pfd_sensor_subgroup(const SISTopology *t);
double topology_pfd_logic_subgroup(const SISTopology *t);
double topology_pfd_actuator_subgroup(const SISTopology *t);
double topology_total_pfd_from_subgroups(double ps, double pl, double pa);
int topology_count_variants(const VotingTopology **so, int ns, const VotingTopology **lo, int nl, const VotingTopology **ao, int na);
void topology_generate_all(const VotingTopology **so, int ns, const VotingTopology **lo, int nl, const VotingTopology **ao, int na, double lds, double ldl, double lda, double beta, double t1, SIL_Level target, TopologyCandidate *out, int max_out, int *n_out);
void topology_sort_candidates(TopologyCandidate *c, int n, int by_pfd, int by_cost);
void topology_pareto_frontier(TopologyCandidate *c, int n, TopologyCandidate *pareto, int max_p, int *n_p);
SIL_Level topology_best_achievable_sil(double ps, double pl, double pa);
const char *topology_structure_name(TopologyStructureType t);
#endif

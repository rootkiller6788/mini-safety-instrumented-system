#ifndef SIS_ARCH_RELIABILITY_H
#define SIS_ARCH_RELIABILITY_H
#include "sis_arch_voting.h"

typedef enum { RBD_SERIES = 0, RBD_PARALLEL = 1, RBD_K_OF_N = 2 } RBDBlockType;

typedef struct RBDNode {
    RBDBlockType type; char name[64]; double failure_rate; double repair_rate;
    int k; int n; struct RBDNode *children[8]; int num_children; bool is_leaf;
} RBDNode;

typedef struct { RBDNode *root; int total_nodes; int total_leaf_nodes; } ReliabilityBlockDiagram;

typedef struct {
    double failure_rate_system; double repair_rate_system;
    double mttf_system; double mttr_system;
    double availability_steady_state; double unavailability_steady_state;
    double reliability_at_time; double mttf_spurious; double str_spurious;
} ReliabilityResult;

typedef struct {
    double component_failure_rates[32]; double component_repair_rates[32];
    int n_components; int k_required; double mission_time;
} KofNParams;

RBDNode *rbd_create_leaf(const char *name, double fr, double rr);
RBDNode *rbd_create_series(const char *name);
RBDNode *rbd_create_parallel(const char *name);
RBDNode *rbd_create_kofn(const char *name, int k, int n);
void rbd_add_child(RBDNode *parent, RBDNode *child);
void rbd_free(RBDNode *node);
double rbd_compute_failure_rate(const RBDNode *node);
double rbd_compute_availability(const RBDNode *node, double mission_time);
ReliabilityResult rbd_analyze(const RBDNode *node, double mission_time);
double reliability_series(double *failure_rates, int n, double t);
double reliability_parallel(double *failure_rates, int n, double t);
double reliability_kofn(const KofNParams *params);
double availability_series(double *availabilities, int n);
double availability_parallel(double *availabilities, int n);
double availability_kofn(double *availabilities, int n, int k);
double mttf_series(const double *failure_rates, int n);
double mttf_parallel_identical(double failure_rate, int n);
double unavailability_asymptotic_1oo2(double lambda, double mttr);
double unavailability_asymptotic_2oo3(double lambda, double mttr);
double compute_mttf_system(const RBDNode *node);
double compute_str_system(const RBDNode *node);
ReliabilityBlockDiagram *rbd_for_1oo1(double ldu, double rr);
ReliabilityBlockDiagram *rbd_for_1oo2(double ldu, double rr);
ReliabilityBlockDiagram *rbd_for_2oo3(double ldu, double rr);
void rbd_diagram_free(ReliabilityBlockDiagram *diagram);
#endif

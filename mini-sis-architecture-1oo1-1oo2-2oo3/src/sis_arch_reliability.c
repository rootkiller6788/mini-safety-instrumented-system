/*
 * sis_arch_reliability.c -- Reliability Block Diagram (RBD) Analysis
 * Reference: Rausand & Hoyland (2004) System Reliability Theory
 * Knowledge: L1-L5 Series/parallel/K-of-N reliability and availability
 */
#include "sis_arch_reliability.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

RBDNode *rbd_create_leaf(const char *name, double failure_rate, double repair_rate)
{
    RBDNode *node = (RBDNode *)calloc(1, sizeof(RBDNode));
    if (node == NULL) return NULL;
    node->type = RBD_SERIES;
    node->is_leaf = true;
    node->failure_rate = failure_rate;
    node->repair_rate = repair_rate;
    node->num_children = 0;
    if (name) strncpy(node->name, name, sizeof(node->name) - 1);
    else strncpy(node->name, "unnamed", sizeof(node->name) - 1);
    return node;
}

RBDNode *rbd_create_series(const char *name)
{
    RBDNode *node = (RBDNode *)calloc(1, sizeof(RBDNode));
    if (node == NULL) return NULL;
    node->type = RBD_SERIES;
    node->is_leaf = false;
    node->num_children = 0;
    if (name) strncpy(node->name, name, sizeof(node->name) - 1);
    else strncpy(node->name, "series", sizeof(node->name) - 1);
    return node;
}

RBDNode *rbd_create_parallel(const char *name)
{
    RBDNode *node = (RBDNode *)calloc(1, sizeof(RBDNode));
    if (node == NULL) return NULL;
    node->type = RBD_PARALLEL;
    node->is_leaf = false;
    node->num_children = 0;
    if (name) strncpy(node->name, name, sizeof(node->name) - 1);
    else strncpy(node->name, "parallel", sizeof(node->name) - 1);
    return node;
}

RBDNode *rbd_create_kofn(const char *name, int k, int n)
{
    RBDNode *node = (RBDNode *)calloc(1, sizeof(RBDNode));
    if (node == NULL) return NULL;
    node->type = RBD_K_OF_N;
    node->is_leaf = false;
    node->k = k;
    node->n = n;
    node->num_children = 0;
    if (name) strncpy(node->name, name, sizeof(node->name) - 1);
    else strncpy(node->name, "kofn", sizeof(node->name) - 1);
    return node;
}

void rbd_add_child(RBDNode *parent, RBDNode *child)
{
    if (parent == NULL || child == NULL) return;
    if (parent->num_children >= 8) return;
    parent->children[parent->num_children++] = child;
}

void rbd_free(RBDNode *node)
{
    if (node == NULL) return;
    for (int i = 0; i < node->num_children; i++)
        rbd_free(node->children[i]);
    free(node);
}

double reliability_series(double *rates, int n, double t)
{
    if (!rates || n <= 0 || t < 0.0) return -1.0;
    double total = 0.0;
    for (int i = 0; i < n; i++) {
        if (rates[i] < 0.0) return -1.0;
        total += rates[i];
    }
    return exp(-total * t);
}

double reliability_parallel(double *rates, int n, double t)
{
    if (!rates || n <= 0 || t < 0.0) return -1.0;
    double up = 1.0;
    for (int i = 0; i < n; i++) {
        if (rates[i] < 0.0) return -1.0;
        up *= (1.0 - exp(-rates[i] * t));
    }
    return 1.0 - up;
}

double reliability_kofn(const KofNParams *p)
{
    if (!p || p->n_components <= 0 || p->k_required <= 0 ||
        p->k_required > p->n_components || p->mission_time < 0.0) return -1.0;
    int n = p->n_components, k = p->k_required;
    double lam = p->component_failure_rates[0], t = p->mission_time;
    if (lam < 0.0) return -1.0;
    double R = exp(-lam * t), result = 0.0;
    for (int i = k; i <= n; i++) {
        double binom = 1.0;
        for (int j = 1; j <= i; j++)
            binom = binom * (n - i + j) / (double)j;
        result += binom * pow(R, i) * pow(1.0 - R, n - i);
    }
    return result;
}

double availability_series(double *a, int n)
{
    if (!a || n <= 0) return -1.0;
    double prod = 1.0;
    for (int i = 0; i < n; i++) {
        if (a[i] < 0.0 || a[i] > 1.0) return -1.0;
        prod *= a[i];
    }
    return prod;
}

double availability_parallel(double *a, int n)
{
    if (!a || n <= 0) return -1.0;
    double up = 1.0;
    for (int i = 0; i < n; i++) {
        if (a[i] < 0.0 || a[i] > 1.0) return -1.0;
        up *= (1.0 - a[i]);
    }
    return 1.0 - up;
}

double availability_kofn(double *a, int n, int k)
{
    if (!a || n <= 0 || k <= 0 || k > n) return -1.0;
    double R = a[0];
    if (R < 0.0 || R > 1.0) return -1.0;
    double result = 0.0;
    for (int i = k; i <= n; i++) {
        double binom = 1.0;
        for (int j = 1; j <= i; j++)
            binom = binom * (n - i + j) / (double)j;
        result += binom * pow(R, i) * pow(1.0 - R, n - i);
    }
    return result;
}

double mttf_series(const double *rates, int n)
{
    if (!rates || n <= 0) return -1.0;
    double total = 0.0;
    for (int i = 0; i < n; i++) {
        if (rates[i] < 0.0) return -1.0;
        total += rates[i];
    }
    if (total <= 0.0) return INFINITY;
    return 1.0 / total;
}

double mttf_parallel_identical(double fr, int n)
{
    if (fr <= 0.0 || n <= 0) return -1.0;
    double H = 0.0;
    for (int k = 1; k <= n; k++) H += 1.0 / (double)k;
    return H / fr;
}

double unavailability_asymptotic_1oo2(double lam, double mttr)
{
    if (lam < 0.0 || mttr < 0.0) return -1.0;
    double us = lam * mttr;
    return us * us;
}

double unavailability_asymptotic_2oo3(double lam, double mttr)
{
    if (lam < 0.0 || mttr < 0.0) return -1.0;
    double us = lam * mttr;
    return 3.0 * us * us;
}

double rbd_compute_failure_rate(const RBDNode *n)
{
    if (!n) return -1.0;
    if (n->is_leaf) return n->failure_rate;
    switch (n->type) {
        case RBD_SERIES: {
            double t = 0.0;
            for (int i = 0; i < n->num_children; i++) {
                double cr = rbd_compute_failure_rate(n->children[i]);
                if (cr < 0.0) return -1.0; t += cr;
            }
            return t;
        }
        case RBD_PARALLEL: {
            if (n->num_children == 0) return 0.0;
            double mx = 0.0;
            for (int i = 0; i < n->num_children; i++) {
                double cr = rbd_compute_failure_rate(n->children[i]);
                if (cr < 0.0) return -1.0; if (cr > mx) mx = cr;
            }
            return mx * 0.5;
        }
        case RBD_K_OF_N: {
            if (n->num_children == 0) return 0.0;
            double cr = rbd_compute_failure_rate(n->children[0]);
            if (cr < 0.0) return -1.0;
            int r = n->n - n->k + 1;
            return pow(cr, r) * pow(8760.0, r - 1);
        }
        default: return -1.0;
    }
}

double rbd_compute_availability(const RBDNode *n, double mt)
{
    if (!n || mt < 0.0) return -1.0;
    if (n->is_leaf) {
        double lam = n->failure_rate, mu = n->repair_rate;
        if (mu <= 0.0) return exp(-lam * mt);
        return mu / (lam + mu);
    }
    double *ca = (double *)malloc(n->num_children * sizeof(double));
    if (!ca) return -1.0;
    for (int i = 0; i < n->num_children; i++)
        ca[i] = rbd_compute_availability(n->children[i], mt);
    double result;
    switch (n->type) {
        case RBD_SERIES: result = availability_series(ca, n->num_children); break;
        case RBD_PARALLEL: result = availability_parallel(ca, n->num_children); break;
        case RBD_K_OF_N: result = availability_kofn(ca, n->num_children, n->k); break;
        default: result = -1.0;
    }
    free(ca);
    return result;
}

ReliabilityResult rbd_analyze(const RBDNode *n, double mt)
{
    ReliabilityResult r; memset(&r, 0, sizeof(r));
    if (!n || mt < 0.0) return r;
    r.failure_rate_system = rbd_compute_failure_rate(n);
    r.reliability_at_time = rbd_compute_availability(n, mt);
    if (r.failure_rate_system > 0.0) r.mttf_system = 1.0 / r.failure_rate_system;
    else r.mttf_system = INFINITY;
    r.availability_steady_state = rbd_compute_availability(n, INFINITY);
    r.unavailability_steady_state = 1.0 - r.availability_steady_state;
    return r;
}

ReliabilityBlockDiagram *rbd_for_1oo1(double lam, double rr)
{
    ReliabilityBlockDiagram *d = (ReliabilityBlockDiagram *)calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->root = rbd_create_leaf("1oo1_Channel", lam, rr);
    d->total_nodes = 1; d->total_leaf_nodes = 1;
    return d;
}

ReliabilityBlockDiagram *rbd_for_1oo2(double lam, double rr)
{
    ReliabilityBlockDiagram *d = (ReliabilityBlockDiagram *)calloc(1, sizeof(*d));
    if (!d) return NULL;
    RBDNode *par = rbd_create_parallel("1oo2_Parallel");
    rbd_add_child(par, rbd_create_leaf("Channel_A", lam, rr));
    rbd_add_child(par, rbd_create_leaf("Channel_B", lam, rr));
    d->root = par; d->total_nodes = 3; d->total_leaf_nodes = 2;
    return d;
}

ReliabilityBlockDiagram *rbd_for_2oo3(double lam, double rr)
{
    ReliabilityBlockDiagram *d = (ReliabilityBlockDiagram *)calloc(1, sizeof(*d));
    if (!d) return NULL;
    RBDNode *kofn = rbd_create_kofn("2oo3_Voting", 2, 3);
    rbd_add_child(kofn, rbd_create_leaf("Channel_A", lam, rr));
    rbd_add_child(kofn, rbd_create_leaf("Channel_B", lam, rr));
    rbd_add_child(kofn, rbd_create_leaf("Channel_C", lam, rr));
    d->root = kofn; d->total_nodes = 4; d->total_leaf_nodes = 3;
    return d;
}

void rbd_diagram_free(ReliabilityBlockDiagram *d)
{
    if (!d) return; rbd_free(d->root); free(d);
}

double compute_mttf_system(const RBDNode *n)
{
    ReliabilityResult r = rbd_analyze(n, 8760.0);
    return r.mttf_system;
}

double compute_str_system(const RBDNode *n)
{
    if (!n) return -1.0;
    return rbd_compute_failure_rate(n);
}

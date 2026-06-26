#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <string.h>
#include "sis_arch_voting.h"
#include "sis_arch_pfd.h"
#include "sis_arch_common_cause.h"
#include "sis_arch_reliability.h"
#include "sis_arch_spurious_trip.h"
#include "sis_arch_comparison.h"
#include "sis_arch_topology.h"
#include "sis_arch_markov.h"

#define EPS 1e-9
static int passed = 0, failed = 0;
#define T(n,c) do{ if(c){passed++;}else{printf("FAIL: %s\n",n);failed++;} }while(0)
#define TN(n,v,e,t) do{ if(fabs((v)-(e))<=(t)){passed++;}else{printf("FAIL: %s (got %e, exp %e)\n",n,v,e);failed++;} }while(0)

int main(void) {
    printf("=== mini-sis-architecture Test Suite ===\n\n");

    /* L1: Voting */
    T("1oo1 ok", VOTING_1oo1.M==1&&VOTING_1oo1.N==1&&VOTING_1oo1.HFT==0);
    T("1oo2 HFT", VOTING_1oo2.HFT==1);
    T("2oo3 HFT", VOTING_2oo3.HFT==1);
    T("2oo4 HFT", VOTING_2oo4.HFT==2);

    /* L2: Voting Logic */
    bool d1[]={true,false,false};
    T("2oo3 no trip", voting_execute(d1,3,2)==VOTE_NO_TRIP);
    bool d2[]={true,true,false};
    T("2oo3 trip", voting_execute(d2,3,2)==VOTE_TRIP);
    T("null fault", voting_execute(NULL,3,2)==VOTE_FAULT);

    /* L1: HFT/SFF */
    T("HFT compute", voting_compute_hft(2,1)==1);
    TN("SFF", voting_compute_sff(5e-6,3e-6,2e-6), 0.8, EPS);

    /* L4: PFDavg */
    double ldu=1e-6, t1=8760.0;
    TN("1oo1 PFD", pfd_1oo1(ldu,t1), 4.38e-3, 1e-5);
    T("1oo2<1oo1", pfd_1oo2(ldu,t1,0.05) < pfd_1oo1(ldu,t1));
    T("2oo3>1oo2", pfd_2oo3(ldu,t1,0.05) > pfd_1oo2(ldu,t1,0.05));

    /* L5: MooN general */
    PFDParams p={ldu,0,0,0.05,t1,8,0,3,2};
    PFDResult r=pfd_calculate_full(&p,SIL_2,DEMAND_MODE_LOW);
    T("gen PFD>0", r.pfdavg>0.0);

    /* L5: Time PFD */
    TN("PFD(0)", pfd_1oo1_time_varying(ldu,0.0), 0.0, EPS);
    double probs[3]; pfd_1oo2_markov_probs(ldu,t1,probs);
    T("Markov sum", fabs(probs[0]+probs[1]+probs[2]-1.0)<EPS);

    /* L5: Opt T1 */
    T("T1opt>0", pfd_optimal_proof_test_interval(ldu,1000.0,1e6)>0.0);

    /* L4: CCF */
    int sc=iec61508_checklist_score(2,3,4,2,3,4,5,6);
    T("beta valid", beta_from_checklist(sc)>=0.005);

    /* RBD */
    ReliabilityBlockDiagram *rb1=rbd_for_1oo1(1e-6,1.0/8.0);
    T("RBD ok", rb1!=NULL);
    rbd_diagram_free(rb1);

    /* STR */
    T("STR 1oo2>1oo1", str_1oo2(5e-6,0.05)>str_1oo1(5e-6));

    /* Cost */
    LifecycleCostParams lcp; memset(&lcp,0,sizeof(lcp));
    lcp.costs[COST_HARDWARE]=10000.0; lcp.lifecycle_years=15.0;
    T("cost>0", lifecycle_cost_compute(&lcp)>0.0);

    /* Topology */
    SISTopology topo; memset(&topo,0,sizeof(topo));
    topo.sensor_voting=&VOTING_1oo2; topo.logic_voting=&VOTING_1oo1;
    topo.actuator_voting=&VOTING_1oo2;
    topo.sensor_lambda_du=1e-6; topo.logic_lambda_du=1e-7;
    topo.actuator_lambda_du=2e-6; topo.proof_test_interval=8760.0;
    TopologyPFD tp=topology_compute_pfd(&topo);
    T("topo PFD>0", tp.pfd_total>0.0);

    /* Markov */
    MarkovModel *mm=markov_create(3);
    T("Markov ok", mm!=NULL);
    markov_set_rate(mm,0,1,1e-6); markov_build_generator(mm);
    T("Markov verify", markov_verify_model(mm,1e-10)==1);
    markov_free(mm);

    /* Architecture compare */
    PFDParams archs[3]; memset(archs,0,sizeof(archs));
    archs[0]=(PFDParams){ldu,0,0,0.05,t1,8,0,1,1};
    archs[1]=(PFDParams){ldu,0,0,0.05,t1,8,0,2,1};
    T("opt found", architecture_select_optimal(archs,3,SIL_2,500.0)>=0);

    printf("\n=== %d passed, %d failed ===\n", passed, failed);
    return failed>0?1:0;
}

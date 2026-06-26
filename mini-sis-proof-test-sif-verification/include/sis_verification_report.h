/*
 * sis_verification_report.h ? SIF Verification Reporting
 * Reference: IEC 61511-1:2016 Clause 11.9.4, IEC 61508-1:2010 Clause 7.18
 *
 * The verification report provides documented evidence that each SIF
 * meets its Safety Requirements Specification. It is a mandatory
 * deliverable in the safety lifecycle and must be retained for the
 * lifetime of the SIS.
 *
 * Report sections per IEC 61511:
 *   1. SIF identification and functional description
 *   2. Target SIL and safety requirements
 *   3. Hardware architecture and voting scheme
 *   4. Failure rate data and sources
 *   5. PFD_avg / PFH calculation results
 *   6. Architectural constraints verification
 *   7. Systematic capability assessment
 *   8. Proof test specification
 *   9. Sensitivity and uncertainty analysis
 *  10. Spurious trip rate assessment
 *  11. Conclusions and recommendations
 */
#ifndef SIS_VERIFICATION_REPORT_H
#define SIS_VERIFICATION_REPORT_H

#include "sis_sif_verify.h"
#include "sis_prooftest_core.h"
#include "sis_prooftest_coverage.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Failure rate data source types */
typedef enum {
    DATA_SOURCE_FMEDA       = 0,  /* Failure Modes Effects Diagnostic Analysis */
    DATA_SOURCE_FIELD       = 1,  /* Field return data from end users */
    DATA_SOURCE_EXIDA       = 2,  /* exida certification database */
    DATA_SOURCE_OREDA       = 3,  /* Offshore Reliability Data */
    DATA_SOURCE_PDS         = 4,  /* PDS data handbook (SINTEF) */
    DATA_SOURCE_MANUFACTURER = 5, /* Manufacturer's data sheet */
    DATA_SOURCE_EXPERT       = 6  /* Expert judgement */
} sis_data_source_t;

/* Verification report section */
typedef struct {
    char    section_title[128];
    char    section_content[4096];
    int     section_number;
    int     verified;
    char    verifier_name[64];
    double  verification_date_h;
} sis_report_section_t;

/* Full SIF verification report */
#define VERIF_REPORT_MAX_SECTIONS 20
typedef struct {
    char                    report_id[32];
    char                    sif_tag[64];
    char                    project_name[128];
    char                    prepared_by[64];
    char                    reviewed_by[64];
    char                    approved_by[64];
    double                  report_date_h;
    double                  revision_number;
    sis_verify_config_t     config;
    sis_verify_subsystem_t  sensor;
    sis_verify_subsystem_t  logic_solver;
    sis_verify_subsystem_t  final_element;
    sis_verify_result_t     result;
    sis_ptc_verification_t  coverage_verification;
    sis_data_source_t       data_source_sensor;
    sis_data_source_t       data_source_logic;
    sis_data_source_t       data_source_final;
    int                     n_sections;
    sis_report_section_t    sections[VERIF_REPORT_MAX_SECTIONS];
    char                    conclusions[1024];
    char                    recommendations[1024];
    int                     report_complete;
    int                     report_approved;
} sis_verification_report_t;

/* API */
void   verif_report_init(sis_verification_report_t *report,
                          const char *sif_tag, const char *project);
int    verif_report_add_section(sis_verification_report_t *report,
                                  int section_num, const char *title,
                                  const char *content);
void   verif_report_set_result(sis_verification_report_t *report,
                                const sis_verify_result_t *result);
void   verif_report_set_config(sis_verification_report_t *report,
                                const sis_verify_config_t *config);
void   verif_report_set_subsystems(sis_verification_report_t *report,
                                    const sis_verify_subsystem_t *sensor,
                                    const sis_verify_subsystem_t *logic,
                                    const sis_verify_subsystem_t *final_elem);
void   verif_report_set_coverage(sis_verification_report_t *report,
                                  const sis_ptc_verification_t *ptc);
void   verif_report_approve(sis_verification_report_t *report,
                              const char *approver);
int    verif_report_is_complete(const sis_verification_report_t *report);
void   verif_report_generate_automatic(sis_verification_report_t *report);
const char* verif_report_summary_json(const sis_verification_report_t *report);
int    verif_report_validate(const sis_verification_report_t *report);
double verif_report_sil_compliance_index(const sis_verification_report_t *report);
void   verif_report_sensitivity_summary(
           const sis_verification_report_t *report,
           sis_ptc_sensitivity_t *sensitivity_out);
int    verif_report_export_section(const sis_verification_report_t *report,
                                    int section_num,
                                    char *buffer, int buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* SIS_VERIFICATION_REPORT_H */

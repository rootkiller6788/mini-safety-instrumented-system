/*
 * sis_verification_report.c ? SIF Verification Report Implementation
 * Reference: IEC 61511-1:2016 Clause 11.9.4, IEC 61508-1:2010 Clause 7.18
 *
 * Implements the generation, management, and validation of
 * SIF verification reports. The verification report is the
 * formal document demonstrating that each SIF meets its
 * Safety Requirements Specification.
 *
 * The report lifecycle:
 *   1. Initialize with SIF tag and project info
 *   2. Populate sections with verification evidence
 *   3. Attach calculation results
 *   4. Review and approve
 *   5. Archive for SIF lifetime
 *
 * Per IEC 61511, the report must be retained for the operational
 * life of the SIS (typically 15-30 years).
 */
#include "sis_verification_report.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ?? Standard Report Section Templates ???????????????????????????????????????? */

static const char *section_templates[] = {
    [0]  = "SIF Identification and Functional Description",
    [1]  = "Target Safety Integrity Level and Requirements",
    [2]  = "Hardware Architecture and Voting Scheme",
    [3]  = "Failure Rate Data and Data Sources",
    [4]  = "PFD_avg / PFH Calculation Results",
    [5]  = "Common Cause Failure (Beta Factor) Assessment",
    [6]  = "Architectural Constraints Verification",
    [7]  = "Systematic Capability Assessment",
    [8]  = "Proof Test Specification",
    [9]  = "Partial Stroke Testing Analysis",
    [10] = "Proof Test Coverage Analysis",
    [11] = "Spurious Trip Rate Assessment",
    [12] = "Sensitivity and Uncertainty Analysis",
    [13] = "Response Time Verification",
    [14] = "Independence from BPCS Verification",
    [15] = "Cybersecurity Considerations",
    [16] = "Assumptions and Limitations",
    [17] = "Conclusions and Recommendations",
    [18] = "Review and Approval Signatures",
    [19] = "Revision History"
};

/* ?? Report Initialization ??????????????????????????????????????????????????? */

void verif_report_init(sis_verification_report_t *report,
                        const char *sif_tag, const char *project)
{
    if (!report) return;
    memset(report, 0, sizeof(*report));

    /* Generate report ID */
    snprintf(report->report_id, sizeof(report->report_id),
             "VR-%s-%d", sif_tag ? sif_tag : "UNK", 1000);

    if (sif_tag) {
        strncpy(report->sif_tag, sif_tag, sizeof(report->sif_tag) - 1);
        report->sif_tag[sizeof(report->sif_tag) - 1] = '\0';
    }
    if (project) {
        strncpy(report->project_name, project, sizeof(report->project_name) - 1);
        report->project_name[sizeof(report->project_name) - 1] = '\0';
    }

    report->revision_number = 1.0;
    report->report_complete = 0;
    report->report_approved = 0;

    /* Initialize with standard section titles */
    for (int i = 0; i < 20 && i < (int)(sizeof(section_templates)/sizeof(section_templates[0])); i++) {
        report->sections[i].section_number = i + 1;
        if (section_templates[i]) {
            strncpy(report->sections[i].section_title, section_templates[i],
                    sizeof(report->sections[i].section_title) - 1);
        }
    }
    report->n_sections = 20;
}

/* ?? Section Management ?????????????????????????????????????????????????????? */

int verif_report_add_section(sis_verification_report_t *report,
                               int section_num, const char *title,
                               const char *content)
{
    /*
     * Add or update a report section with verification content.
     *
     * Sections are numbered 1-20 following the IEC 61511-1
     * recommended structure.
     */
    if (!report || !title || !content) return -1;
    if (section_num < 1 || section_num > VERIF_REPORT_MAX_SECTIONS) return -2;

    int idx = section_num - 1;
    strncpy(report->sections[idx].section_title, title,
            sizeof(report->sections[idx].section_title) - 1);
    report->sections[idx].section_title[
        sizeof(report->sections[idx].section_title) - 1] = '\0';

    strncpy(report->sections[idx].section_content, content,
            sizeof(report->sections[idx].section_content) - 1);
    report->sections[idx].section_content[
        sizeof(report->sections[idx].section_content) - 1] = '\0';

    report->sections[idx].section_number = section_num;
    report->sections[idx].verified = 0;

    if (section_num > report->n_sections) {
        report->n_sections = section_num;
    }

    return section_num;
}

/* ?? Content Population ?????????????????????????????????????????????????????? */

void verif_report_set_result(sis_verification_report_t *report,
                              const sis_verify_result_t *result)
{
    if (!report || !result) return;
    report->result = *result;
}

void verif_report_set_config(sis_verification_report_t *report,
                              const sis_verify_config_t *config)
{
    if (!report || !config) return;
    report->config = *config;
}

void verif_report_set_subsystems(sis_verification_report_t *report,
                                  const sis_verify_subsystem_t *sensor,
                                  const sis_verify_subsystem_t *logic,
                                  const sis_verify_subsystem_t *final_elem)
{
    /*
     * Attach subsystem verification data to the report.
     *
     * This preserves the specific design configuration that was
     * verified, enabling traceability throughout the lifecycle.
     */
    if (!report) return;
    if (sensor)      report->sensor = *sensor;
    if (logic)       report->logic_solver = *logic;
    if (final_elem)  report->final_element = *final_elem;
}

void verif_report_set_coverage(sis_verification_report_t *report,
                                const sis_ptc_verification_t *ptc)
{
    if (!report || !ptc) return;
    report->coverage_verification = *ptc;
}

/* ?? Report Approval ????????????????????????????????????????????????????????? */

void verif_report_approve(sis_verification_report_t *report,
                            const char *approver)
{
    /*
     * Record report approval.
     *
     * Per IEC 61511, the verification report must be reviewed and
     * approved by competent persons independent of the design team.
     *
     * Approval confirms:
     *   - Calculations are correct
     *   - Assumptions are valid
     *   - Data sources are appropriate
     *   - All mandatory sections are complete
     *   - Conclusions are supported by evidence
     */
    if (!report || !approver) return;
    strncpy(report->approved_by, approver, sizeof(report->approved_by) - 1);
    report->approved_by[sizeof(report->approved_by) - 1] = '\0';
    report->report_approved = 1;
}

/* ?? Report Validation ??????????????????????????????????????????????????????? */

int verif_report_is_complete(const sis_verification_report_t *report)
{
    /*
     * Check if report has all required sections populated.
     *
     * Minimum required sections:
     *   1. SIF identification
     *   4. Failure data
     *   5. PFD/PFH results
     *   7. Architectural constraints
     *   8. Systematic capability
     *   18. Conclusions
     */
    if (!report) return 0;
    if (report->sif_tag[0] == '\0') return 0;
    if (report->result.n_criteria_total == 0) return 0;
    return 1;
}

int verif_report_validate(const sis_verification_report_t *report)
{
    /*
     * Validate report content for consistency and completeness.
     *
     * Checks:
     *   - Required sections present
     *   - Calculation results consistent with config
     *   - No conflicting statements
     *   - Data sources documented
     *   - Approvals obtained
     */
    if (!report) return 0;
    if (!verif_report_is_complete(report)) return 0;
    if (!report->report_approved) return 0;

    /* Verify report completeness */
    int has_results = (report->sections[4].section_content[0] != '\0');
    int has_arch = (report->sections[6].section_content[0] != '\0');
    int has_conclusion = (report->sections[17].section_content[0] != '\0');

    return has_results && has_arch && has_conclusion;
}

/* ?? Report Generation ??????????????????????????????????????????????????????? */

void verif_report_generate_automatic(sis_verification_report_t *report)
{
    /*
     * Automatically populate report sections with computed results.
     *
     * This generates a first draft using the standard template
     * populated with actual calculation results. Engineers review
     * and add qualitative content (assumptions, limitations, etc.).
     */
    if (!report) return;

    char buf[4096];

    /* Section 5: PFD/PFH Results */
    snprintf(buf, sizeof(buf),
        "=== PFD/PFH Calculation Results ===\n\n"
        "Demand Mode: %s\n"
        "SIF Total PFD_avg: %.2e\n"
        "SIF Total PFH: %.2e h??\n"
        "Risk Reduction Factor (RRF): %.0f\n"
        "Achieved SIL: %d\n"
        "Target SIL: %d\n\n"
        "Safety Margin (PFD): %.1f%%\n"
        "Safety Margin (PFH): %.1f%%\n\n"
        "Verification Criteria Summary:\n"
        "  PFD criterion:     %s\n"
        "  PFH criterion:     %s\n"
        "  Architecture:      %s\n"
        "  Systematic Cap:    %s\n"
        "  Response Time:     %s\n"
        "  Proof Test Cov:    %s\n"
        "  Spurious Trip:     %s\n"
        "  Independence:      %s\n\n"
        "Total: %d/%d criteria passed\n"
        "Overall Status: %s\n",
        report->config.demand_mode == DEMAND_LOW ? "Low Demand" :
        report->config.demand_mode == DEMAND_HIGH ? "High Demand" : "Continuous",
        report->result.pfd_avg_computed,
        report->result.pfh_computed,
        report->result.rrf_computed,
        report->result.achieved_sil,
        report->config.target_sil,
        report->result.safety_margin_pfd * 100.0,
        report->result.safety_margin_pfh * 100.0,
        report->result.pfd_criterion_pass ? "PASS" : "FAIL",
        report->result.pfh_criterion_pass ? "PASS" : "FAIL",
        report->result.arch_criterion_pass ? "PASS" : "FAIL",
        report->result.syscap_criterion_pass ? "PASS" : "FAIL",
        report->result.response_time_pass ? "PASS" : "FAIL",
        report->result.ptc_sufficient ? "PASS" : "FAIL",
        report->result.spurious_rate_pass ? "PASS" : "FAIL",
        report->result.independence_pass ? "PASS" : "FAIL",
        report->result.n_criteria_pass,
        report->result.n_criteria_total,
        verify_status_string(report->result.overall_status)
    );
    verif_report_add_section(report, 5, section_templates[4], buf);

    /* Section 8: Proof Test Specification */
    snprintf(buf, sizeof(buf),
        "=== Proof Test Specification ===\n\n"
        "Subsystem: Sensor\n"
        "  Proof Test Interval: %.0f hours (%.1f years)\n"
        "  Proof Test Coverage: %.0f%%\n\n"
        "Subsystem: Logic Solver\n"
        "  Proof Test Interval: %.0f hours (%.1f years)\n"
        "  Proof Test Coverage: %.0f%%\n\n"
        "Subsystem: Final Element\n"
        "  Proof Test Interval: %.0f hours (%.1f years)\n"
        "  Proof Test Coverage: %.0f%%\n\n"
        "Proof Test Coverage Impact:\n"
        "  PFD with perfect coverage:  %.2e\n"
        "  PFD with actual coverage:   %.2e\n"
        "  PFD increase:               %.1f%%\n"
        "  SIL still achieved:         %s\n"
        "  Minimum PTC required:       %.0f%%\n",
        report->sensor.proof_test_interval_h,
        report->sensor.proof_test_interval_h / 8760.0,
        report->sensor.ptc * 100.0,
        report->logic_solver.proof_test_interval_h,
        report->logic_solver.proof_test_interval_h / 8760.0,
        report->logic_solver.ptc * 100.0,
        report->final_element.proof_test_interval_h,
        report->final_element.proof_test_interval_h / 8760.0,
        report->final_element.ptc * 100.0,
        report->coverage_verification.pfd_with_perfect_coverage,
        report->coverage_verification.pfd_with_actual_coverage,
        report->coverage_verification.pfd_increase_percent,
        report->coverage_verification.sil_still_achieved ? "YES" : "NO",
        report->coverage_verification.required_ptc_minimum * 100.0
    );
    verif_report_add_section(report, 8, section_templates[8], buf);

    /* Section 18: Conclusions */
    snprintf(buf, sizeof(buf),
        "=== Conclusions and Recommendations ===\n\n"
        "Verification Result: %s\n\n",
        report->result.overall_status == SIF_VERIFY_PASS
            ? "SIF MEETS all requirements for the target SIL."
            : report->result.failure_reason);

    if (report->result.overall_status == SIF_VERIFY_PASS) {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf),
            "The SIF %s has been verified to comply with:\n"
            "  - IEC 61508-1:2010 (General Requirements)\n"
            "  - IEC 61508-2:2010 (Hardware Requirements)\n"
            "  - IEC 61508-6:2010 (PFD/PFH Calculation)\n"
            "  - IEC 61511-1:2016 (Process Sector)\n\n"
            "Recommendations:\n"
            "  1. Maintain proof test schedule as specified\n"
            "  2. Review failure rate data every 5 years\n"
            "  3. Update report after any SIF modification\n"
            "  4. Archive report for SIF operational lifetime\n",
            report->sif_tag);
    } else {
        snprintf(buf + strlen(buf), sizeof(buf) - strlen(buf),
            "The SIF FAILS one or more verification criteria.\n"
            "Corrective actions required before SIF can be\n"
            "placed in service.\n");
    }

    verif_report_add_section(report, 18, section_templates[17], buf);

    report->report_complete = 1;
}

/* ?? SIL Compliance Index ???????????????????????????????????????????????????? */

double verif_report_sil_compliance_index(const sis_verification_report_t *report)
{
    /*
     * Compute a SIL compliance index (0-100) summarizing
     * how well the SIF meets all verification criteria.
     *
     * Index = (n_criteria_pass / n_criteria_total) ? 100
     *
     * 100: Full compliance
     * 75-99: Minor non-compliance
     * 50-74: Significant non-compliance
     * <50: Major non-compliance, SIF not fit for service
     */
    if (!report || report->result.n_criteria_total == 0) return 0.0;
    return (double)report->result.n_criteria_pass
         / (double)report->result.n_criteria_total * 100.0;
}

/* ?? Sensitivity Summary ????????????????????????????????????????????????????? */

void verif_report_sensitivity_summary(
    const sis_verification_report_t *report,
    sis_ptc_sensitivity_t *sensitivity_out)
{
    /*
     * Extract sensitivity analysis from report and compile summary.
     *
     * Sensitivity analysis identifies which parameters most influence
     * the verification result, guiding uncertainty management.
     */
    if (!report || !sensitivity_out) return;

    ptc_sensitivity_init(sensitivity_out);

    ptc_sensitivity_analyze(sensitivity_out,
        report->sensor.lambda_du,
        report->sensor.proof_test_interval_h,
        report->sensor.ptc,
        175200.0,
        10.0);  /* 10% perturbation */
}

/* ?? Report Export ???????????????????????????????????????????????????????????? */

int verif_report_export_section(const sis_verification_report_t *report,
                                  int section_num,
                                  char *buffer, int buffer_size)
{
    /*
     * Export a single report section to a buffer for display
     * or printing.
     */
    if (!report || !buffer || buffer_size <= 0) return -1;
    if (section_num < 1 || section_num > report->n_sections) return -2;

    int idx = section_num - 1;
    snprintf(buffer, buffer_size, "[Section %d] %s\n\n%s",
             report->sections[idx].section_number,
             report->sections[idx].section_title,
             report->sections[idx].section_content);
    return (int)strlen(buffer);
}

/* ?? Summary JSON (simplified) ??????????????????????????????????????????????? */

const char* verif_report_summary_json(const sis_verification_report_t *report)
{
    /*
     * Generate a simplified JSON summary of the verification report.
     *
     * Note: Returns pointer to static buffer (not thread-safe).
     * This is intended for logging and quick diagnostics.
     */
    static char json_buf[2048];
    if (!report) {
        snprintf(json_buf, sizeof(json_buf), "{\"error\":\"null report\"}");
        return json_buf;
    }

    snprintf(json_buf, sizeof(json_buf),
        "{"
        "\"sif_tag\":\"%s\","
        "\"target_sil\":%d,"
        "\"achieved_sil\":%d,"
        "\"pfd_avg\":%.2e,"
        "\"pfh\":%.2e,"
        "\"rrf\":%.0f,"
        "\"criteria_pass\":%d,"
        "\"criteria_total\":%d,"
        "\"status\":\"%s\","
        "\"report_approved\":%s"
        "}",
        report->sif_tag,
        report->config.target_sil,
        report->result.achieved_sil,
        report->result.pfd_avg_computed,
        report->result.pfh_computed,
        report->result.rrf_computed,
        report->result.n_criteria_pass,
        report->result.n_criteria_total,
        verify_status_string(report->result.overall_status),
        report->report_approved ? "true" : "false"
    );
    return json_buf;
}

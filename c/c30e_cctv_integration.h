#ifndef C30E_CCTV_INTEGRATION_H
#define C30E_CCTV_INTEGRATION_H

/*
 * C30e E2 — CCTV Integration Points for qwen36.c
 *
 * Macro-based instrumentation for camera placement locations defined in
 * C30E_PREINSTALLATION_OBSERVER_CONTRACT.md.
 *
 * All instrumentation is guarded by c30e_cctv_active() at compile time (via
 * C30E_CCTV_ENABLED) and runtime. When disabled, arguments are NOT evaluated.
 * When enabled but tier check fails, only the atomic tier load executes.
 */

#include "c30e_cctv_observer.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Internal: tier check with short-circuit ----
 *
 * These macros expand to a single atomic load when C30E_CCTV_ENABLED=1.
 * When C30E_CCTV_ENABLED=0, they expand to 0 with zero argument evaluation.
 */

#ifdef C30E_CCTV_ENABLED

#define C30E_CCTV_TIER_CHECK_BASELINE() \
    (c30e_cctv_active(C30E_CCTV_TIER_BASELINE))

#define C30E_CCTV_TIER_CHECK_DETAILED() \
    (c30e_cctv_active(C30E_CCTV_TIER_DETAILED))

#else

#define C30E_CCTV_TIER_CHECK_BASELINE() 0
#define C30E_CCTV_TIER_CHECK_DETAILED() 0

#endif

/* ---- Request/Forward Lifecycle (Observer Contract Rows 1, 2) ---- */

/* Request entry: q36_serve_start() → serve_one_turn() */
#define c30e_cctv_request_enter(forward_id, prefill_tokens, decode_tokens, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_BASELINE()) { \
            c30e_cctv_emit_request(1, (prefill_tokens) + (decode_tokens), \
                                   (prefill_tokens), (decode_tokens), (request_id)); \
        } \
    } while (0)

/* Request reuse: q36_prefill_active() allowlisted timings */
#define c30e_cctv_request_reuse(forward_id, reuse_class, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_BASELINE()) { \
            c30e_cctv_emit_request(2 + (reuse_class), 0, 0, 0, (request_id)); \
        } \
    } while (0)

/* Request terminal: q36_exec_emit() at normal terminal */
#define c30e_cctv_request_terminal(forward_id, terminal_class, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_BASELINE()) { \
            c30e_cctv_emit_request((terminal_class), 0, 0, 0, (request_id)); \
        } \
    } while (0)

/* Forward/phase/row range: step_ex_control() entry/exit/abort */
#define c30e_cctv_forward_begin(forward_id, layer, phase, S, row_start, row_end, \
                                predecessor_state_task_id, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_phase((phase), 1, (forward_id), (row_start), (request_id)); \
            c30e_cctv_emit_task((forward_id), (predecessor_state_task_id), \
                                C30E_TASK_CREATED, (phase), (layer), (forward_id), \
                                (request_id), 0, (row_end) - (row_start) + 1, 0, 0, \
                                0, -1, 0, C30E_GRADE_DIRECT, "step_ex_control"); \
        } \
    } while (0)

#define c30e_cctv_forward_end(forward_id, layer, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_phase((phase), 2, (forward_id), 0, (request_id)); \
        } \
    } while (0)

#define c30e_cctv_forward_abort(forward_id, layer, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_phase((phase), 2, (forward_id), 0, (request_id)); \
            c30e_cctv_emit_task((forward_id), 0, C30E_TASK_CANCELLED, (phase), \
                                (layer), (forward_id), (request_id), 0, 0, 0, 0, \
                                0, -1, 0, C30E_GRADE_DIRECT, "step_ex_control:abort"); \
        } \
    } while (0)

/* Layer/task envelopes: layers_forward_control() boundaries */
#define c30e_cctv_layer_task_begin(task_id, parent_task_id, layer, forward_id, \
                                   phase, task_name, work_rows, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), (parent_task_id), C30E_TASK_CREATED, \
                                (phase), (layer), (forward_id), (request_id), \
                                0, (work_rows), 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, (task_name)); \
        } \
    } while (0)

#define c30e_cctv_layer_task_ready(task_id, predecessor_id, layer, forward_id, \
                                   phase, request_id, observed) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_READY, (phase), (layer), \
                                (forward_id), (request_id), 0, 0, 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, "layers_forward_control"); \
            if ((predecessor_id)) { \
                c30e_cctv_emit_edge((predecessor_id), (task_id), C30E_EDGE_STATE, \
                                    (observed), (phase), (forward_id), (request_id), \
                                    "layers_forward_control:state_gen", C30E_GRADE_DIRECT); \
            } \
        } \
    } while (0)

#define c30e_cctv_layer_task_assigned(task_id, omp_worker_id, os_tid, \
                                      layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_ASSIGNED, (phase), (layer), \
                                (forward_id), (request_id), 0, 0, 0, 0, 0, \
                                (omp_worker_id), (os_tid), C30E_GRADE_DIRECT, \
                                "layers_forward_control:assign"); \
        } \
    } while (0)

#define c30e_cctv_layer_task_body(task_id, elapsed_ns, scheduled_cpu_ns, \
                                  block_reason, layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_END, (phase), (layer), \
                                (forward_id), (request_id), 0, 0, \
                                (elapsed_ns), (scheduled_cpu_ns), (block_reason), \
                                -1, 0, C30E_GRADE_DIRECT, "layers_forward_control:body"); \
        } \
    } while (0)

#define c30e_cctv_layer_task_completed(task_id, layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_COMPLETED, (phase), (layer), \
                                (forward_id), (request_id), 0, 0, 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, "layers_forward_control:done"); \
        } \
    } while (0)

/* ---- Ready/Eligible/Assigned (Observer Contract Row 4) ---- */

#define c30e_cctv_producer_publication(producer_task_id, work_rows, source_symbol, \
                                       layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((producer_task_id), 0, C30E_TASK_READY, (phase), (layer), \
                                (forward_id), (request_id), (work_rows), (work_rows), \
                                0, 0, 0, -1, 0, C30E_GRADE_DIRECT, (source_symbol)); \
        } \
    } while (0)

#define c30e_cctv_eligibility_decision(task_id, eligible, refusal_reason, \
                                       decision_source, layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, (eligible) ? C30E_TASK_ASSIGNED : C30E_TASK_CPU_DIRECT, \
                                (phase), (layer), (forward_id), (request_id), \
                                0, 0, 0, 0, (eligible) ? 0 : (refusal_reason), -1, 0, \
                                C30E_GRADE_DIRECT, (decision_source)); \
            c30e_cctv_emit_edge((task_id), (task_id), C30E_EDGE_POLICY, 1, \
                                (phase), (forward_id), (request_id), \
                                (decision_source), C30E_GRADE_DIRECT); \
        } \
    } while (0)

/* ---- CPU Worker/Task Execution (Observer Contract Row 5) ---- */

#define c30e_cctv_omp_region_begin(region_id, team_size, worker_id, os_tid, \
                                   work_rows, region_name, layer, forward_id, \
                                   phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_cpu((region_id), (team_size), (worker_id), (os_tid), \
                               0, 0, 0, (region_name), (layer), (forward_id), (phase), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_omp_region_end(region_id, elapsed_ns, barrier_wait_ns, \
                                 team_size, worker_id, os_tid, region_name, \
                                 layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_sync((region_id), 1, 2, (barrier_wait_ns), 0, \
                                (region_name), (layer), (forward_id), (phase), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_omp_barrier_wait(region_id, wait_ns, team_size, region_name, \
                                   layer, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_sync((region_id), 1, 1, (wait_ns), 0, \
                                (region_name), (layer), (forward_id), (phase), (request_id)); \
        } \
    } while (0)

/* ---- Expert Routing/Cache (Observer Contract Row 6) ---- */

#define c30e_cctv_moe_router_selection(layer, selected_experts, num_selected, weights, \
                                       forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            for (int c30e_i = 0; c30e_i < (num_selected); c30e_i++) { \
                char c30e_task_name[64]; \
                snprintf(c30e_task_name, sizeof(c30e_task_name), "moe_router/expert:%d", \
                         (selected_experts)[c30e_i]); \
                uint64_t c30e_task_id = ((uint64_t)(layer) << 32) | (uint32_t)(selected_experts)[c30e_i]; \
                c30e_cctv_emit_task(c30e_task_id, 0, C30E_TASK_CREATED, (phase), (layer), \
                                    (forward_id), (request_id), 0, 1, 0, 0, 0, -1, 0, \
                                    C30E_GRADE_DIRECT, c30e_task_name); \
            } \
        } \
    } while (0)

#define c30e_cctv_expert_cache_hit(layer, expert_id, slot_generation, bytes, \
                                   forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_resource("expert_cache_hit", (bytes), "bytes", "expert_store", \
                                    1, 0, (phase), (forward_id), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_expert_cache_miss(layer, expert_id, pilot_queued, \
                                    forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_resource("expert_cache_miss", (pilot_queued) ? 1 : 0, "bool", \
                                    "expert_store", 1, 0, (phase), (forward_id), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_expert_load(layer, expert_id, bytes_loaded, load_time_ns, \
                              forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_resource("expert_load_bytes", (bytes_loaded), "bytes", \
                                    "expert_store", 1, 0, (phase), (forward_id), (request_id)); \
            c30e_cctv_emit_resource("expert_load_time", (load_time_ns), "ns", \
                                    "expert_store", 1, 0, (phase), (forward_id), (request_id)); \
        } \
    } while (0)

/* ---- Gate/Up/Down Computation (Observer Contract Row 7) ---- */

#define c30e_cctv_gate_up_begin(task_id, parent_task_id, layer, expert_id, \
                                S, I, O, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            char c30e_task_name[64]; \
            snprintf(c30e_task_name, sizeof(c30e_task_name), "moe.gu/layer:%d/expert:%d", \
                     (layer), (expert_id)); \
            c30e_cctv_emit_task((task_id), (parent_task_id), C30E_TASK_CREATED, \
                                (phase), (layer), (forward_id), (request_id), \
                                (uint64_t)(S) * (O), (uint64_t)(S), 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, c30e_task_name); \
        } \
    } while (0)

#define c30e_cctv_gate_up_eligibility(layer, expert_id, metal_eligible, refusal, \
                                      forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            uint64_t c30e_task_id = ((uint64_t)(layer) << 32) | (uint32_t)(expert_id); \
            c30e_cctv_emit_task(c30e_task_id, 0, \
                                (metal_eligible) ? C30E_TASK_ASSIGNED : C30E_TASK_CPU_DIRECT, \
                                (phase), (layer), (forward_id), (request_id), \
                                0, 0, 0, 0, (metal_eligible) ? 0 : (refusal), -1, 0, \
                                C30E_GRADE_DIRECT, "moe_gq_decode:eligibility"); \
        } \
    } while (0)

#define c30e_cctv_gate_up_gpu_submit(command_id, encoder_id, dispatch_id, \
                                     layer, expert_id, S, I, O, pipeline_label, \
                                     grid_x, grid_y, grid_z, tg_x, tg_y, tg_z, \
                                     host_encode_ns, host_commit_ns, \
                                     forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            uint64_t c30e_task_id = ((uint64_t)(layer) << 32) | (uint32_t)(expert_id); \
            c30e_cctv_emit_gpu(C30E_GPU_COMMIT, (command_id), (encoder_id), (dispatch_id), \
                               0, 0, (pipeline_label), 0, \
                               (grid_x), (grid_y), (grid_z), (tg_x), (tg_y), (tg_z), \
                               (host_encode_ns), (host_commit_ns), 0, \
                               0, 0, 0, 0, (uint64_t)(S) * (O), C30E_GPU_REFUSAL_NONE, \
                               (phase), (forward_id), (request_id), C30E_GRADE_DIRECT); \
        } \
    } while (0)

#define c30e_cctv_gate_up_gpu_completed(command_id, gpu_start_mach_sec, gpu_end_mach_sec, \
                                        host_completed_ns, covered_units, \
                                        layer, expert_id, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            uint64_t c30e_task_id = ((uint64_t)(layer) << 32) | (uint32_t)(expert_id); \
            c30e_cctv_emit_gpu(C30E_GPU_COMPLETED, (command_id), 0, 0, 0, 0, "", 0, \
                               0, 0, 0, 0, 0, 0, 0, 0, 0, \
                               (gpu_start_mach_sec), (gpu_end_mach_sec), \
                               (host_completed_ns), 0, (covered_units), \
                               C30E_GPU_REFUSAL_NONE, (phase), (forward_id), (request_id), \
                               C30E_GRADE_DIRECT); \
            c30e_cctv_emit_task(c30e_task_id, 0, C30E_TASK_GPU_COMPLETED, (phase), (layer), \
                                (forward_id), (request_id), (covered_units), 0, 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, "moe_gq_decode:gpu_done"); \
        } \
    } while (0)

#define c30e_cctv_gate_up_cpu_fallback(task_id, layer, expert_id, forward_id, \
                                       phase, request_id, direct_or_recomputed) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, \
                                (direct_or_recomputed) ? C30E_TASK_CPU_DIRECT : C30E_TASK_CPU_RECOMPUTED, \
                                (phase), (layer), (forward_id), (request_id), \
                                0, 0, 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, \
                                (direct_or_recomputed) ? "moe_gq_decode:cpu_direct" : "moe_gq_decode:cpu_recomputed"); \
        } \
    } while (0)

#define c30e_cctv_down_computation(task_id, layer, expert_id, metal_eligible, \
                                   forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, \
                                (metal_eligible) ? C30E_TASK_ASSIGNED : C30E_TASK_CPU_DIRECT, \
                                (phase), (layer), (forward_id), (request_id), \
                                0, 0, 0, 0, \
                                (metal_eligible) ? 0 : C30E_GPU_REFUSAL_UNSUPPORTED, \
                                -1, 0, C30E_GRADE_DIRECT, "moe_gq_decode:down"); \
        } \
    } while (0)

/* ---- Metal IQ2 Dispatch (Observer Contract Row 9) ---- */

#define c30e_cctv_iq2_dispatch_begin(task_id, I, O, S, batch, dispatch_type, \
                                     forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_CREATED, (phase), 0, \
                                (forward_id), (request_id), \
                                (uint64_t)(batch) * (S) * (O), (uint64_t)(batch) * (S), \
                                0, 0, 0, -1, 0, C30E_GRADE_DIRECT, (dispatch_type)); \
        } \
    } while (0)

#define c30e_cctv_iq2_gpu_submit(command_id, encoder_id, dispatch_id, \
                                 I, O, S, batch, pipeline_label, \
                                 grid_x, grid_y, grid_z, tg_x, tg_y, tg_z, \
                                 host_encode_ns, host_commit_ns, \
                                 forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_gpu(C30E_GPU_COMMIT, (command_id), (encoder_id), (dispatch_id), \
                               0, 0, (pipeline_label), 0, \
                               (grid_x), (grid_y), (grid_z), (tg_x), (tg_y), (tg_z), \
                               (host_encode_ns), (host_commit_ns), 0, \
                               0, 0, 0, 0, (uint64_t)(batch) * (S) * (O), \
                               C30E_GPU_REFUSAL_NONE, (phase), (forward_id), (request_id), \
                               C30E_GRADE_DIRECT); \
        } \
    } while (0)

#define c30e_cctv_iq2_gpu_completed(command_id, gpu_start_mach_sec, gpu_end_mach_sec, \
                                    host_completed_ns, covered_units, \
                                    forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_gpu(C30E_GPU_COMPLETED, (command_id), 0, 0, 0, 0, "", 0, \
                               0, 0, 0, 0, 0, 0, 0, 0, 0, \
                               (gpu_start_mach_sec), (gpu_end_mach_sec), \
                               (host_completed_ns), 0, (covered_units), \
                               C30E_GPU_REFUSAL_NONE, (phase), (forward_id), (request_id), \
                               C30E_GRADE_DIRECT); \
        } \
    } while (0)

#define c30e_cctv_iq2_first_consumer(task_id, covered_units, host_consumed_ns, \
                                     forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_COMPLETED, (phase), 0, \
                                (forward_id), (request_id), (covered_units), 0, \
                                0, 0, 0, -1, 0, C30E_GRADE_DIRECT, "iq2_first_consumer"); \
        } \
    } while (0)

#define c30e_cctv_iq2_refusal(refusal, I, O, S, refusal_site, \
                              forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_gpu(C30E_GPU_REFUSED, 0, 0, 0, 0, 0, (refusal_site), 0, \
                               0, 0, 0, 0, 0, 0, \
                               0, 0, 0, \
                               0, 0, \
                               0, (refusal), (phase), (forward_id), (request_id), \
                               C30E_GRADE_DIRECT); \
        } \
    } while (0)

#define c30e_cctv_iq2_discarded_gpu_work(task_id, gpu_completed_units, cpu_recomputed_units, \
                                         forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task((task_id), 0, C30E_TASK_GPU_DISCARDED, (phase), 0, \
                                (forward_id), (request_id), (cpu_recomputed_units), 0, \
                                0, 0, 0, -1, 0, C30E_GRADE_DIRECT, \
                                "iq2_gpu_discarded_cpu_recomputed"); \
            c30e_cctv_emit_resource("iq2_discarded_gpu_units", (gpu_completed_units), \
                                    "output_row_dot_products", "iq2_dispatch", 1, 0, \
                                    (phase), (forward_id), (request_id)); \
        } \
    } while (0)

/* ---- Attention/KV/DeltaNet (Observer Contract Rows 9, 10) ---- */

#define c30e_cctv_attention_kv_put(layer, kv_head, position, rows, gpu_path, \
                                   forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task(((uint64_t)(layer) << 32) | (kv_head), 0, \
                                (gpu_path) ? C30E_TASK_ASSIGNED : C30E_TASK_CPU_DIRECT, \
                                (phase), (layer), (forward_id), (request_id), \
                                (rows), (rows), 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, \
                                (gpu_path) ? "attention:kv_put_gpu" : "attention:kv_put_cpu"); \
        } \
    } while (0)

#define c30e_cctv_attention_ring_guard(layer, position, window, holds, \
                                       forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_resource("attention_ring_holds", (holds) ? 1 : 0, "bool", \
                                    "attention_ring", 1, 0, (phase), (forward_id), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_deltanet_recurrence(layer, row, carried_state_rows, \
                                      forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task(((uint64_t)(layer) << 32) | (row), 0, \
                                C30E_TASK_ASSIGNED, (phase), (layer), (forward_id), (request_id), \
                                (carried_state_rows), (carried_state_rows), 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, "deltanet:recurrence"); \
        } \
    } while (0)

#define c30e_cctv_deltanet_snapshot(layer, row, forward_id, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_DETAILED()) { \
            c30e_cctv_emit_task(((uint64_t)(layer) << 32) | (row), 0, \
                                C30E_TASK_COMPLETED, (phase), (layer), (forward_id), (request_id), \
                                0, 0, 0, 0, 0, -1, 0, \
                                C30E_GRADE_DIRECT, "deltanet:snapshot"); \
        } \
    } while (0)

/* ---- Logits/Sampling/Emission (Observer Contract Row 11) ---- */

#define c30e_cctv_logits_ready(forward_id, layer, phase, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_BASELINE()) { \
            c30e_cctv_emit_phase((phase), 2, (forward_id), (layer), (request_id)); \
        } \
    } while (0)

#define c30e_cctv_sample_emission(forward_id, token_id, latency_ns, request_id) \
    do { \
        if (C30E_CCTV_TIER_CHECK_BASELINE()) { \
            c30e_cctv_emit_resource("sample_emission_latency", (latency_ns), "ns", \
                                    "serve_one_turn", 1, 0, \
                                    C30E_PHASE_DECODE, (forward_id), (request_id)); \
        } \
    } while (0)

/* ---- Sync/CPU/Resource helpers (implemented in c30e_cctv_observer.c) ---- */
void c30e_cctv_emit_cpu(int region_id, int team_size, int worker_id, int64_t os_tid,
                        uint64_t scheduled_in_ns, uint64_t scheduled_out_ns,
                        uint8_t block_reason, const char *source_symbol,
                        uint32_t layer, uint32_t forward_id, c30e_phase phase,
                        const uint8_t *request_id);

void c30e_cctv_emit_sync(int sync_id, uint8_t sync_type, uint8_t transition,
                         uint64_t wait_ns, uint64_t owner_task_id,
                         const char *source_symbol,
                         uint32_t layer, uint32_t forward_id, c30e_phase phase,
                         const uint8_t *request_id);

void c30e_cctv_emit_resource(const char *counter_name, uint64_t value,
                             const char *unit, const char *source,
                             uint8_t validity, uint64_t sample_gap_ns,
                             c30e_phase phase, uint32_t forward_id,
                             const uint8_t *request_id);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_INTEGRATION_H */
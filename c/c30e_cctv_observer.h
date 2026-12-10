#ifndef C30E_CCTV_OBSERVER_H
#define C30E_CCTV_OBSERVER_H

/*
 * C30e E2 — Unified Execution Observer (CCTV)
 *
 * Disabled-by-default build and runtime gates.
 * Single versioned event schema across three dimensions:
 *   1. Logical work: request/forward/layer/task, row/slice identity,
 *      predecessor publication, task readiness, dispatch eligibility,
 *      parent/state owner; static catalogue edges labelled inferred.
 *   2. Actual execution: assigned OMP worker/OS thread, work shape and
 *      elapsed body; explicit waits; Metal resolve/encode/commit/terminal/
 *      output publication/first consumer/discarded work; CPU-direct vs
 *      successful CPU recomputation.
 *   3. Resource conditions: slot/mapped-range lifetimes, registration/
 *      allocator charge, sampled process/host memory, page activity,
 *      pressure, contention, supported thermal/power readings.
 *
 * Every event carries: schema_version, run_id, request_id (random per run,
 * not prompt/session derived), forward_id, layer, phase, task_id,
 * parent_task_id, dependency_ids, source_symbol, clock_domain, timestamp_ns,
 * validity_flags, observation_grade, producer_sequence, drop_epoch.
 *
 * Edge types: data, state, barrier, resource, policy; observed or inferred.
 * GPU events additionally carry: device, queue, command, encoder, dispatch
 * IDs, pipeline label/hash, geometry, never raw input.
 *
 * The observer must not change scheduling or semantics:
 * - No new synchronization solely for observation
 * - No additional GPU waits
 * - No changes to arithmetic or inference scheduling
 * - No observer state mutation when disabled
 * - No unbounded buffering
 * - No blocking producer solely because observer buffer is full
 * - No prompt, token, credential or private payload leakage
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Schema version and build identity ---- */
#define C30E_CCTV_SCHEMA_VERSION 1
#define C30E_CCTV_SCHEMA_STRING "c30e-cctv/v1"

/* ---- Observer tiers (opt-in, disabled by default) ---- */
typedef enum {
    C30E_CCTV_TIER_OFF = 0,                 /* Observer completely disabled */
    C30E_CCTV_TIER_BASELINE = 1,            /* Passive baseline: run identity + availability */
    C30E_CCTV_TIER_DETAILED = 2,            /* Scoped detailed CPU+Metal: thread-local rings */
    C30E_CCTV_TIER_HARDWARE = 3             /* Hardware diagnostic: counters, signposts, Instruments */
} c30e_cctv_tier;

/* ---- Clock domains ---- */
typedef enum {
    C30E_CLOCK_HOST_MONOTONIC = 1,          /* CLOCK_MONOTONIC ns */
    C30E_CLOCK_HOST_MACH_ABSOLUTE = 2,      /* mach_absolute_time() ticks */
    C30E_CLOCK_METAL_COMMAND_BUFFER = 3,    /* MTLCommandBuffer GPUStartTime/GPUEndTime (Mach-relative host seconds) */
    C30E_CLOCK_METAL_DEVICE_COUNTER = 4,    /* MTLDevice raw GPU timestamp counter */
    C30E_CLOCK_UNAVAILABLE = 255
} c30e_clock_domain;

/* ---- Observation grades ---- */
typedef enum {
    C30E_GRADE_DIRECT = 1,                  /* Directly observed at instrumented boundary */
    C30E_GRADE_INFERRED = 2,                /* Inferred from static source rule (record rule) */
    C30E_GRADE_UNAVAILABLE = 3              /* Unavailable with reason */
} c30e_observation_grade;

/* ---- Event families ---- */
typedef enum {
    C30E_EV_TASK = 1,       /* Task lifecycle: created, ready, assigned, begin, end, completed, cancelled */
    C30E_EV_EDGE = 2,       /* Dependency edge: predecessor/successor, type, observed/inferred */
    C30E_EV_CPU = 3,        /* CPU worker: OMP team/worker, OS tid, scheduled_in/out, block reason */
    C30E_EV_SYNC = 4,       /* Synchronization: barrier/lock/resource, blocked/unblock, owner */
    C30E_EV_GPU = 5,        /* GPU command lifecycle: encode/commit/scheduled/completed/consume */
    C30E_EV_RESOURCE = 6,   /* Resource: VM/pressure/page/thermal/counter */
    C30E_EV_OBSERVER = 7,   /* Observer self-report: tier, buffer writes/drops, clock calibration */
    C30E_EV_PHASE = 8,      /* Phase boundary: prefill/decode/verify/maintenance */
    C30E_EV_REQUEST = 9     /* Request lifecycle: enter/reuse/abort/deliver */
} c30e_event_family;

/* ---- Task states ---- */
typedef enum {
    C30E_TASK_CREATED = 1,
    C30E_TASK_READY = 2,
    C30E_TASK_ASSIGNED = 3,
    C30E_TASK_BEGIN = 4,
    C30E_TASK_END = 5,
    C30E_TASK_COMPLETED = 6,
    C30E_TASK_CANCELLED = 7,
    C30E_TASK_CPU_DIRECT = 8,          /* CPU path taken directly (no GPU attempt) */
    C30E_TASK_CPU_RECOMPUTED = 9,      /* GPU attempted, then CPU recomputed entire operation */
    C30E_TASK_GPU_COMPLETED = 10,      /* GPU completed successfully */
    C30E_TASK_GPU_DISCARDED = 11       /* GPU completed but result discarded (fallback/recompute) */
} c30e_task_state;

/* ---- Edge types ---- */
typedef enum {
    C30E_EDGE_DATA = 1,        /* Data dependency (producer publishes, consumer reads) */
    C30E_EDGE_STATE = 2,       /* State ownership/generation (e.g., KV cache, DeltaNet state) */
    C30E_EDGE_BARRIER = 3,     /* Explicit barrier/lock synchronization */
    C30E_EDGE_RESOURCE = 4,    /* Resource constraint (slot, registration, memory pressure) */
    C30E_EDGE_POLICY = 5       /* Policy decision (eligibility, refusal, priority) */
} c30e_edge_type;

/* ---- GPU command states ---- */
typedef enum {
    C30E_GPU_ENCODE = 1,
    C30E_GPU_COMMIT = 2,
    C30E_GPU_SCHEDULED = 3,
    C30E_GPU_DEVICE_START = 4,
    C30E_GPU_DEVICE_END = 5,
    C30E_GPU_COMPLETED = 6,
    C30E_GPU_PUBLISHED = 7,
    C30E_GPU_CONSUMED = 8,
    C30E_GPU_DISCARDED = 9,
    C30E_GPU_ERROR = 10,
    C30E_GPU_REFUSED = 11
} c30e_gpu_state;

/* ---- GPU refusal reasons ---- */
typedef enum {
    C30E_GPU_REFUSAL_NONE = 0,
    C30E_GPU_REFUSAL_ADMISSION = 1,
    C30E_GPU_REFUSAL_ARGUMENT = 2,
    C30E_GPU_REFUSAL_RESOLVE = 3,
    C30E_GPU_REFUSAL_RESOURCE = 4,
    C30E_GPU_REFUSAL_ENCODE = 5,
    C30E_GPU_REFUSAL_UNSUPPORTED = 6,
    C30E_GPU_REFUSAL_TEST_INJECTED = 7
} c30e_gpu_refusal;

/* ---- Phase identifiers ---- */
typedef enum {
    C30E_PHASE_PREFILL = 1,
    C30E_PHASE_DECODE = 2,
    C30E_PHASE_VERIFY = 3,
    C30E_PHASE_MAINTENANCE = 4
} c30e_phase;

/* ---- Maximum bounds for bounded buffers ---- */
#define C30E_CCTV_MAX_EVENT_SIZE 512
#define C30E_CCTV_RING_CAPACITY 4096          /* Per-thread ring buffer slots (default) */
#define C30E_CCTV_COMPLETION_QUEUE_CAPACITY 1024
#define C30E_CCTV_MAX_PRODUCERS 64            /* Max concurrent producer threads (default) */
#define C30E_CCTV_MAX_PRODUCERS_HARD 256      /* Hard ceiling for producer identities */
#define C30E_CCTV_RING_MIN_CAPACITY 256       /* Minimum ring capacity (power of 2) */
#define C30E_CCTV_RING_MAX_CAPACITY 65536     /* Maximum ring capacity (power of 2) */
#define C30E_CCTV_RUN_ID_BYTES 16
#define C30E_CCTV_REQUEST_ID_BYTES 16
#define C30E_CCTV_SOURCE_SYMBOL_MAX 64
#define C30E_CCTV_PIPELINE_LABEL_MAX 64

/* ---- Per-event header (fixed layout for ring buffer) ---- */
typedef struct {
    uint32_t schema_version;                  /* C30E_CCTV_SCHEMA_VERSION */
    uint32_t event_family;                    /* c30e_event_family */
    uint32_t event_size;                      /* Total size including variable payload */
    uint64_t timestamp_ns;                    /* Host monotonic ns at emission */
    uint8_t clock_domain;                     /* c30e_clock_domain */
    uint8_t observation_grade;                /* c30e_observation_grade */
    uint8_t validity_flags;                   /* Bitmask: 1=timestamp_valid, 2=clock_mapping_valid, 4=sequence_valid */
    uint8_t drop_epoch;                       /* Incremented on ring overflow */
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];   /* Random per run */
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES]; /* Random per request */
    uint32_t forward_id;                      /* Forward/turn within request */
    uint32_t layer;                           /* Layer index (0-39, UINT32_MAX if N/A) */
    uint8_t phase;                            /* c30e_phase */
    uint64_t task_id;                         /* Stable task identity within trace */
    uint64_t parent_task_id;                  /* Parent task (0 if none) */
    uint32_t producer_id;                     /* Producer thread index */
    uint32_t producer_sequence;               /* Per-producer monotonically increasing */
} c30e_cctv_event_header;

/* ---- Task event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t task_state;                       /* c30e_task_state */
    uint64_t work_units;                      /* Output-row dot products, bytes, etc. */
    uint64_t work_rows;                       /* Row count */
    uint64_t elapsed_ns;                      /* Elapsed body interval (end - begin) */
    uint64_t scheduled_cpu_ns;                /* Scheduled CPU time when available */
    uint8_t block_reason;                     /* 0=none, 1=dependency, 2=barrier, 3=resource, 4=external_pool, 5=unknown */
    int32_t omp_worker_id;                    /* Logical OMP worker (-1 if N/A) */
    int64_t os_tid;                           /* OS thread ID */
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_task_event;

/* ---- Edge event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint64_t predecessor_task_id;
    uint64_t successor_task_id;
    uint8_t edge_type;                        /* c30e_edge_type */
    uint8_t observed;                         /* 1=directly observed, 0=inferred from static source */
    char source_rule[C30E_CCTV_SOURCE_SYMBOL_MAX]; /* Static source rule if inferred */
} c30e_cctv_edge_event;

/* ---- CPU event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    int32_t omp_team_size;
    int32_t omp_worker_id;
    int64_t os_tid;
    uint64_t scheduled_in_ns;                 /* When thread became scheduled (if available) */
    uint64_t scheduled_out_ns;                /* When thread descheduled (if available) */
    uint8_t block_reason;                     /* 0=none, 1=dependency_wait, 2=barrier_wait, 3=resource_wait, 4=external_pool, 5=unknown */
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_cpu_event;

/* ---- Sync event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t sync_type;                        /* 1=barrier, 2=lock, 3=resource */
    uint8_t transition;                       /* 1=blocked, 2=unblocked */
    uint64_t owner_task_id;                   /* Task holding the resource/lock */
    uint64_t wait_ns;                         /* Wait duration if unblocking */
} c30e_cctv_sync_event;

/* ---- GPU event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t gpu_state;                        /* c30e_gpu_state */
    uint64_t device_id;                       /* MTLDevice identifier */
    uint64_t queue_id;                        /* MTLCommandQueue identifier */
    uint64_t command_id;                      /* MTLCommandBuffer identifier */
    uint64_t encoder_id;                      /* MTLRender/ComputeCommandEncoder identifier */
    uint64_t dispatch_id;                     /* Dispatch index within command */
    char pipeline_label[C30E_CCTV_PIPELINE_LABEL_MAX]; /* e.g., "iq2_xxs_gemv", "moe_block" */
    uint64_t pipeline_hash;                   /* Stable hash of pipeline/shader */
    uint32_t grid_x, grid_y, grid_z;          /* Dispatch grid dimensions */
    uint32_t threadgroup_x, threadgroup_y, threadgroup_z;
    uint64_t host_encode_ns;                  /* Host monotonic ns at encode */
    uint64_t host_commit_ns;                  /* Host monotonic ns at commit */
    uint64_t host_scheduled_ns;               /* Host monotonic ns at scheduled callback */
    uint64_t gpu_start_ns;                    /* GPUStartTime converted to host ns (if valid) */
    uint64_t gpu_end_ns;                      /* GPUEndTime converted to host ns (if valid) */
    uint64_t host_completed_ns;               /* Host monotonic ns at completion handler */
    uint64_t host_consumed_ns;                /* Host monotonic ns at first consumer read */
    uint8_t gpu_time_valid;                   /* 1 if gpu_start/end_ns are valid and converted */
    uint64_t clock_error_ns;                  /* Clock conversion error bound */
    uint8_t refusal_reason;                   /* c30e_gpu_refusal if gpu_state == REFUSED */
    uint64_t covered_units;                   /* Output-row dot products covered by this command */
} c30e_cctv_gpu_event;

/* ---- Resource event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    char counter_name[C30E_CCTV_SOURCE_SYMBOL_MAX];
    uint64_t value;
    char unit[32];
    char source[32];                          /* e.g., "sysctl", "MTLDevice", "proc" */
    uint8_t validity;                         /* 1=valid, 0=invalid/unavailable */
    uint64_t sample_gap_ns;                   /* Time since last sample for this counter */
} c30e_cctv_resource_event;

/* ---- Observer self-report event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t tier;                             /* c30e_cctv_tier */
    uint64_t ring_writes;
    uint64_t ring_drops;
    uint64_t ring_capacity;
    uint64_t completion_queue_writes;
    uint64_t completion_queue_drops;
    uint64_t bytes_emitted;
    uint64_t duration_ns;
    uint64_t clock_calibration_error_ns;
    uint64_t overhead_sample_ns;
} c30e_cctv_observer_event;

/* ---- Phase event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t phase;                            /* c30e_phase */
    uint8_t transition;                       /* 1=enter, 2=exit */
    uint64_t forward_id;
    uint64_t position_or_row;
} c30e_cctv_phase_event;

/* ---- Request event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t request_class;                    /* 1=fresh, 2=reuse-cold, 3=reuse-warm, 4=cancelled, 5=refused */
    uint64_t token_count;
    uint64_t prefill_tokens;
    uint64_t decode_tokens;
} c30e_cctv_request_event;

/* ---- Union of all event types for ring buffer storage ---- */
typedef union {
    c30e_cctv_event_header hdr;
    c30e_cctv_task_event task;
    c30e_cctv_edge_event edge;
    c30e_cctv_cpu_event cpu;
    c30e_cctv_sync_event sync;
    c30e_cctv_gpu_event gpu;
    c30e_cctv_resource_event resource;
    c30e_cctv_observer_event observer;
    c30e_cctv_phase_event phase;
    c30e_cctv_request_event request;
    uint8_t raw[C30E_CCTV_MAX_EVENT_SIZE];
} c30e_cctv_event;

/* ---- Run manifest (emitted at trace start) ---- */
typedef struct {
    uint32_t schema_version;
    char schema_string[64];
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint64_t host_clock_origin;               /* 1=CLOCK_MONOTONIC, 2=Mach absolute */
    uint64_t mach_timebase_num;
    uint64_t mach_timebase_den;
    uint64_t timestamp_resolution_ns;
    uint8_t active_tier;                      /* c30e_cctv_tier */
    uint32_t omp_configured_threads;
    uint32_t omp_actual_team;
    uint64_t buffer_capacity_events;
    uint64_t buffer_capacity_bytes;
    uint64_t event_budget;
    uint64_t byte_budget;
    char metal_device_name[128];
    char os_version[64];
    char build_id[64];
    /* Privacy allowlist: only these fields may appear in exported traces */
    const char **privacy_allowlist;
    size_t privacy_allowlist_count;
} c30e_cctv_run_manifest;

/* ---- Observer configuration ---- */
typedef struct {
    c30e_cctv_tier tier;
    uint64_t event_budget;                    /* Max events per request */
    uint64_t byte_budget;                     /* Max bytes per request */
    uint32_t ring_capacity;                   /* Per-thread ring slots (power of 2) */
    uint32_t completion_queue_capacity;
    bool enable_privacy_filter;               /* Reject events failing allowlist */
    bool enable_clock_calibration;            /* Attempt Mach/host clock correlation */
    bool drop_on_full;                        /* Drop new events vs block (never block in hot path) */
    uint32_t resource_sample_interval_ns;     /* Resource sampling period */
    const char **filter_request_ids;          /* Optional request ID allowlist */
    size_t filter_request_count;
    const char **filter_task_symbols;         /* Optional task symbol allowlist */
    size_t filter_task_count;
} c30e_cctv_config;

/* ---- Observer control API ---- */

/* Initialize observer with configuration. Returns 0 on success, -1 on failure.
 * Must be called before any observation. Thread-safe. */
int c30e_cctv_init(const c30e_cctv_config *config);

/* Shutdown observer. Flushes buffers, emits final observer events.
 * Returns 0 on success. Thread-safe. */
int c30e_cctv_shutdown(void);

/* Check if observer is active at given tier or higher. Fast path for hot code. */
static inline bool c30e_cctv_active(c30e_cctv_tier min_tier) {
    /* Implemented in .c with atomic load of global tier */
    return false; /* Placeholder - actual implementation uses atomic global */
}

/* Get current observer tier. */
c30e_cctv_tier c30e_cctv_get_tier(void);

/* Generate new run ID (random, not prompt-derived). */
void c30e_cctv_new_run_id(uint8_t *out_run_id);

/* Generate new request ID (random, not prompt/session-derived). */
void c30e_cctv_new_request_id(uint8_t *out_request_id);

/* Get current host monotonic timestamp in ns. */
uint64_t c30e_cctv_now_ns(void);

/* Get current host monotonic timestamp and clock domain. */
void c30e_cctv_now_ns_with_domain(uint64_t *out_ns, c30e_clock_domain *out_domain);

/* Convert Mach-relative seconds (MTLCommandBuffer GPUStartTime/GPUEndTime)
 * to host monotonic ns using recorded calibration. Returns 0 on success. */
int c30e_cctv_mach_seconds_to_host_ns(double mach_seconds, uint64_t *out_host_ns, uint64_t *out_error_ns);

/* ---- Producer API (thread-local, lock-free in hot path) ---- */

/* Reserve space in thread-local ring buffer. Returns pointer to event slot
 * or NULL if ring is full (event is dropped, drop_epoch incremented).
 * The caller must fill the event and call c30e_cctv_commit_event(). */
c30e_cctv_event *c30e_cctv_reserve_event(c30e_event_family family);

/* Commit a reserved event to the ring buffer. Increments producer sequence. */
void c30e_cctv_commit_event(c30e_cctv_event *event);

/* Emit a task lifecycle event. Convenience wrapper. */
void c30e_cctv_emit_task(uint64_t task_id, uint64_t parent_task_id,
                         c30e_task_state state, c30e_phase phase,
                         uint32_t layer, uint32_t forward_id,
                         const uint8_t *request_id,
                         uint64_t work_units, uint64_t work_rows,
                         uint64_t elapsed_ns, uint64_t scheduled_cpu_ns,
                         uint8_t block_reason, int32_t omp_worker_id,
                         int64_t os_tid, c30e_observation_grade grade,
                         const char *source_symbol);

/* Emit a dependency edge. */
void c30e_cctv_emit_edge(uint64_t predecessor_id, uint64_t successor_id,
                         c30e_edge_type type, bool observed,
                         c30e_phase phase, uint32_t forward_id,
                         const uint8_t *request_id,
                         const char *source_rule, c30e_observation_grade grade);

/* Emit a GPU command lifecycle event. */
void c30e_cctv_emit_gpu(c30e_gpu_state state, uint64_t command_id,
                        uint64_t encoder_id, uint64_t dispatch_id,
                        uint64_t device_id, uint64_t queue_id,
                        const char *pipeline_label, uint64_t pipeline_hash,
                        uint32_t grid_x, uint32_t grid_y, uint32_t grid_z,
                        uint32_t tg_x, uint32_t tg_y, uint32_t tg_z,
                        uint64_t host_encode_ns, uint64_t host_commit_ns,
                        uint64_t host_scheduled_ns,
                        double gpu_start_mach_sec, double gpu_end_mach_sec,
                        uint64_t host_completed_ns, uint64_t host_consumed_ns,
                        uint64_t covered_units, c30e_gpu_refusal refusal,
                        c30e_phase phase, uint32_t forward_id,
                        const uint8_t *request_id,
                        c30e_observation_grade grade);

/* Emit a CPU worker event. */
void c30e_cctv_emit_cpu(int region_id, int team_size, int worker_id, int64_t os_tid,
                        uint64_t scheduled_in_ns, uint64_t scheduled_out_ns,
                        uint8_t block_reason, const char *source_symbol,
                        uint32_t layer, uint32_t forward_id, c30e_phase phase,
                        const uint8_t *request_id);

/* Emit a synchronization event. */
void c30e_cctv_emit_sync(int sync_id, uint8_t sync_type, uint8_t transition,
                         uint64_t wait_ns, uint64_t owner_task_id,
                         const char *source_symbol,
                         uint32_t layer, uint32_t forward_id, c30e_phase phase,
                         const uint8_t *request_id);

/* Emit a resource sample. */
void c30e_cctv_emit_resource(const char *counter_name, uint64_t value,
                             const char *unit, const char *source,
                             uint8_t validity, uint64_t sample_gap_ns,
                             c30e_phase phase, uint32_t forward_id,
                             const uint8_t *request_id);

/* Emit a phase boundary event. */
void c30e_cctv_emit_phase(c30e_phase phase, uint8_t transition,
                          uint32_t forward_id, uint64_t position_or_row,
                          const uint8_t *request_id);

/* Emit a request lifecycle event. */
void c30e_cctv_emit_request(uint8_t request_class, uint64_t token_count,
                            uint64_t prefill_tokens, uint64_t decode_tokens,
                            const uint8_t *request_id);

/* Emit observer self-report. */
void c30e_cctv_emit_observer_report(void);

/* ---- Collector/Export API ---- */

/* Drain all thread-local rings into the central completion queue.
 * Called periodically or at request boundaries. Returns events drained. */
size_t c30e_cctv_drain_rings(void);

/* Export collected events to JSONL (Perfetto/Chrome-compatible).
 * Caller provides output callback. Returns 0 on success. */
typedef int (*c30e_cctv_write_fn)(const void *data, size_t len, void *ctx);
int c30e_cctv_export_jsonl(c30e_cctv_write_fn write_fn, void *ctx);

/* Export human-readable worker/task ledger. */
int c30e_cctv_export_ledger(c30e_cctv_write_fn write_fn, void *ctx);

/* Validate collected trace for critical-path completeness.
 * Sets complete_for_critical_path in manifest. Returns 0 if valid,
 * -1 if mandatory edges/events missing. */
int c30e_cctv_validate_trace(void);

/* Get current run manifest. */
const c30e_cctv_run_manifest *c30e_cctv_get_manifest(void);

/* ---- Privacy validation ---- */

/* Check if a field name is in the privacy allowlist.
 * Returns 1 if allowed, 0 if rejected. */
int c30e_cctv_privacy_check(const char *field_name);

/* Validate an event against privacy schema before export.
 * Returns 0 if clean, -1 if privacy violation. */
int c30e_cctv_validate_privacy(const c30e_cctv_event *event);

/* ---- Clock calibration ---- */

/* Perform host/GPU clock calibration using paired samples.
 * Must be called outside hot loops. Returns 0 on success. */
int c30e_cctv_calibrate_clocks(void);

/* Get current clock calibration parameters. */
void c30e_cctv_get_calibration(uint64_t *offset_ns, uint64_t *error_ns,
                               uint64_t *bracket_width_ns,
                               double *drift_ppm);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_OBSERVER_H */
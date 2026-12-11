#ifndef C30E_CCTV_OBSERVER_H
#define C30E_CCTV_OBSERVER_H

/*
 * C30e E2.1a — Standalone Recorder Foundation
 *
 * Small, bounded recorder with:
 * - Actual runtime activation gate
 * - OFF initialization with no resource allocation
 * - Enforced producer admission
 * - Stable, non-reused producer identities
 * - Correct ring publication and consumption
 * - Exactly-once event transfer
 * - Explicit capacity-exhaustion and overflow accounting
 * - Safe producer retirement
 * - Bounded memory
 * - Safe shutdown and explicit quiescence requirements
 *
 * No producer may block because a buffer is full.
 * No speculative camera placements, clock calibration, Perfetto conversion, or advanced analysis.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Schema version ---- */
#define C30E_CCTV_SCHEMA_VERSION 1
#define C30E_CCTV_SCHEMA_STRING "c30e-cctv/v1"

/* ---- Observer tiers (opt-in, disabled by default) ---- */
typedef enum {
    C30E_CCTV_TIER_OFF = 0,                 /* Observer completely disabled */
    C30E_CCTV_TIER_BASELINE = 1,            /* Passive baseline: run identity + availability */
    C30E_CCTV_TIER_DETAILED = 2             /* Scoped detailed: thread-local rings */
} c30e_cctv_tier;

/* ---- Clock domains ---- */
typedef enum {
    C30E_CLOCK_HOST_MONOTONIC = 1,          /* CLOCK_MONOTONIC ns */
    C30E_CLOCK_UNAVAILABLE = 255
} c30e_clock_domain;

/* ---- Observation grades ---- */
typedef enum {
    C30E_GRADE_DIRECT = 1,                  /* Directly observed at instrumented boundary */
    C30E_GRADE_INFERRED = 2,                /* Inferred from static source rule */
    C30E_GRADE_UNAVAILABLE = 3              /* Unavailable with reason */
} c30e_observation_grade;

/* ---- Event families ---- */
typedef enum {
    C30E_EV_TASK = 1,       /* Task lifecycle */
    C30E_EV_EDGE = 2,       /* Dependency edge */
    C30E_EV_CPU = 3,        /* CPU worker */
    C30E_EV_SYNC = 4,       /* Synchronization */
    C30E_EV_GPU = 5,        /* GPU command lifecycle */
    C30E_EV_RESOURCE = 6,   /* Resource sample */
    C30E_EV_OBSERVER = 7,   /* Observer self-report */
    C30E_EV_PHASE = 8,      /* Phase boundary */
    C30E_EV_REQUEST = 9     /* Request lifecycle */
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
    C30E_TASK_CPU_DIRECT = 8,
    C30E_TASK_CPU_RECOMPUTED = 9,
    C30E_TASK_GPU_COMPLETED = 10,
    C30E_TASK_GPU_DISCARDED = 11
} c30e_task_state;

/* ---- Edge types ---- */
typedef enum {
    C30E_EDGE_DATA = 1,
    C30E_EDGE_STATE = 2,
    C30E_EDGE_BARRIER = 3,
    C30E_EDGE_RESOURCE = 4,
    C30E_EDGE_POLICY = 5
} c30e_edge_type;

/* ---- GPU command states ---- */
typedef enum {
    C30E_GPU_ENCODE = 1,
    C30E_GPU_COMMIT = 2,
    C30E_GPU_SCHEDULED = 3,
    C30E_GPU_COMPLETED = 4,
    C30E_GPU_PUBLISHED = 5,
    C30E_GPU_CONSUMED = 6,
    C30E_GPU_DISCARDED = 7,
    C30E_GPU_ERROR = 8,
    C30E_GPU_REFUSED = 9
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
    uint32_t schema_version;
    uint32_t event_family;
    uint32_t event_size;
    uint64_t timestamp_ns;
    uint8_t clock_domain;
    uint8_t observation_grade;
    uint8_t validity_flags;
    uint8_t drop_epoch;
    uint8_t run_id[C30E_CCTV_RUN_ID_BYTES];
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    uint32_t layer;
    uint8_t phase;
    uint64_t task_id;
    uint64_t parent_task_id;
    uint32_t producer_id;
    uint32_t producer_sequence;
} c30e_cctv_event_header;

/* ---- Task event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t task_state;
    uint64_t work_units;
    uint64_t work_rows;
    uint64_t elapsed_ns;
    uint64_t scheduled_cpu_ns;
    uint8_t block_reason;
    int32_t omp_worker_id;
    int64_t os_tid;
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_task_event;

/* ---- Edge event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint64_t predecessor_task_id;
    uint64_t successor_task_id;
    uint8_t edge_type;
    uint8_t observed;
    char source_rule[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_edge_event;

/* ---- CPU event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    int32_t omp_team_size;
    int32_t omp_worker_id;
    int64_t os_tid;
    uint64_t scheduled_in_ns;
    uint64_t scheduled_out_ns;
    uint8_t block_reason;
    char source_symbol[C30E_CCTV_SOURCE_SYMBOL_MAX];
} c30e_cctv_cpu_event;

/* ---- Sync event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t sync_type;
    uint8_t transition;
    uint64_t owner_task_id;
    uint64_t wait_ns;
} c30e_cctv_sync_event;

/* ---- GPU event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t gpu_state;
    uint64_t device_id;
    uint64_t queue_id;
    uint64_t command_id;
    uint64_t encoder_id;
    uint64_t dispatch_id;
    char pipeline_label[C30E_CCTV_PIPELINE_LABEL_MAX];
    uint64_t pipeline_hash;
    uint32_t grid_x, grid_y, grid_z;
    uint32_t threadgroup_x, threadgroup_y, threadgroup_z;
    uint64_t host_encode_ns;
    uint64_t host_commit_ns;
    uint64_t host_scheduled_ns;
    uint64_t gpu_start_ns;
    uint64_t gpu_end_ns;
    uint64_t host_completed_ns;
    uint64_t host_consumed_ns;
    uint8_t gpu_time_valid;
    uint64_t clock_error_ns;
    uint8_t refusal_reason;
    uint64_t covered_units;
} c30e_cctv_gpu_event;

/* ---- Resource event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    char counter_name[C30E_CCTV_SOURCE_SYMBOL_MAX];
    uint64_t value;
    char unit[32];
    char source[32];
    uint8_t validity;
    uint64_t sample_gap_ns;
} c30e_cctv_resource_event;

/* ---- Observer self-report event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t tier;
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
    uint8_t phase;
    uint8_t transition;
    uint64_t forward_id;
    uint64_t position_or_row;
} c30e_cctv_phase_event;

/* ---- Request event payload ---- */
typedef struct {
    c30e_cctv_event_header hdr;
    uint8_t request_class;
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
    uint64_t host_clock_origin;
    uint64_t mach_timebase_num;
    uint64_t mach_timebase_den;
    uint64_t timestamp_resolution_ns;
    uint8_t active_tier;
    uint32_t omp_configured_threads;
    uint32_t omp_actual_team;
    uint64_t buffer_capacity_events;
    uint64_t buffer_capacity_bytes;
    uint64_t event_budget;
    uint64_t byte_budget;
    char metal_device_name[128];
    char os_version[64];
    char build_id[64];
    const char **privacy_allowlist;
    size_t privacy_allowlist_count;
} c30e_cctv_run_manifest;

/* ---- Observer configuration ---- */
typedef struct {
    c30e_cctv_tier tier;
    uint64_t event_budget;
    uint64_t byte_budget;
    uint32_t ring_capacity;
    uint32_t completion_queue_capacity;
    bool enable_privacy_filter;
    bool enable_clock_calibration;
    bool drop_on_full;
    uint32_t resource_sample_interval_ns;
    const char **filter_request_ids;
    size_t filter_request_count;
    const char **filter_task_symbols;
    size_t filter_task_count;
} c30e_cctv_config;

/* ---- Observer control API ---- */

/* Initialize observer with configuration. Returns 0 on success, -1 on failure.
 * When tier is C30E_CCTV_TIER_OFF, no resources are allocated. */
int c30e_cctv_init(const c30e_cctv_config *config);

/* Shutdown observer. Returns 0 on success. Blocks until all producers
 * have retired and completion queue is drained. */
int c30e_cctv_shutdown(void);

/* Check if observer is active at given tier or higher.
 * This is the runtime activation gate. */
bool c30e_cctv_active(c30e_cctv_tier min_tier);

/* Get current observer tier. */
c30e_cctv_tier c30e_cctv_get_tier(void);

/* Generate new run ID (random, not prompt-derived). */
void c30e_cctv_new_run_id(uint8_t *out_run_id);

/* Generate new request ID (random, not prompt/session-derived). */
void c30e_cctv_new_request_id(uint8_t *out_request_id);

/* Get current host monotonic timestamp in ns. */
uint64_t c30e_cctv_now_ns(void);

/* ---- Producer API (thread-local, lock-free in hot path) ---- */

/* Reserve space in thread-local ring buffer. Returns pointer to event slot
 * or NULL if ring is full (event is dropped, drop_epoch incremented).
 * The caller must fill the event and call c30e_cctv_commit_event(). */
c30e_cctv_event *c30e_cctv_reserve_event(c30e_event_family family);

/* Commit a reserved event to the ring buffer. Increments producer sequence. */
void c30e_cctv_commit_event(c30e_cctv_event *event);

/* ---- Collector/Export API ---- */

/* Drain calling thread's ring into the central completion queue.
 * Returns events drained. */
size_t c30e_cctv_drain_rings(void);

/* Export collected events to JSONL. Caller provides output callback.
 * Returns 0 on success, -1 on failure. */
typedef int (*c30e_cctv_write_fn)(const void *data, size_t len, void *ctx);
int c30e_cctv_export_jsonl(c30e_cctv_write_fn write_fn, void *ctx);

/* Export human-readable worker/task ledger. */
int c30e_cctv_export_ledger(c30e_cctv_write_fn write_fn, void *ctx);

/* Validate collected trace for critical-path completeness.
 * Returns -1 if any events were dropped (incomplete trace).
 * NOTE: Unimplemented validator returns -1 (fail closed). */
int c30e_cctv_validate_trace(void);

/* Get current run manifest. */
const c30e_cctv_run_manifest *c30e_cctv_get_manifest(void);

/* ---- Privacy validation ---- */

int c30e_cctv_privacy_check(const char *field_name);
int c30e_cctv_validate_privacy(const c30e_cctv_event *event);

/* ---- Clock calibration (stubbed - unimplemented) ---- */

int c30e_cctv_calibrate_clocks(void);
void c30e_cctv_get_calibration(uint64_t *offset_ns, uint64_t *error_ns,
                               uint64_t *bracket_width_ns, double *drift_ppm);

#ifdef __cplusplus
}
#endif

#endif /* C30E_CCTV_OBSERVER_H */
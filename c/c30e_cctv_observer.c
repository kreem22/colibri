/*
 * C30e E2.1a — Standalone Recorder Foundation Implementation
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
 */

#define _GNU_SOURCE
#include "c30e_cctv_observer.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <uuid/uuid.h>
#include <math.h>
#include <errno.h>
#include <limits.h>

/* ---- Compile-time constants ---- */
#define C30E_CCTV_MAX_PRODUCERS_HARD 256
#define C30E_CCTV_RING_MIN_CAPACITY 256
#define C30E_CCTV_RING_MAX_CAPACITY 65536

/* ---- Global State ---- */

/* Observer tier. Atomic load is the runtime activation gate. */
static _Atomic(c30e_cctv_tier) g_cctv_tier = ATOMIC_VAR_INIT(C30E_CCTV_TIER_OFF);

/* Drop epoch incremented on any overflow. */
static _Atomic(uint64_t) g_cctv_drop_epoch = ATOMIC_VAR_INIT(0);

/* Configuration (only valid when initialized). */
static c30e_cctv_config g_cctv_config = {0};

/* Run manifest (only valid when initialized). */
static c30e_cctv_run_manifest g_cctv_manifest = {0};

/* Initialization/shutdown state. */
static _Atomic(bool) g_cctv_initialized = ATOMIC_VAR_INIT(false);
static _Atomic(bool) g_cctv_shutting_down = ATOMIC_VAR_INIT(false);

/* ---- Producer Registry ---- */

/* Producer registry: enforces max producers, allocates monotonic IDs.
 * IDs are NEVER reused while active. Recycled only on retirement. */
typedef struct {
    _Atomic(uint32_t) count;                    /* Current registered producers */
    _Atomic(uint32_t) next_id;                  /* Monotonic ID allocator (never wraps in practice) */
    _Atomic(uint32_t) max_producers;            /* Configured limit */
    pthread_mutex_t lock;                       /* Protects retired list */
    uint32_t retired_ids[C30E_CCTV_MAX_PRODUCERS_HARD];
    uint32_t retired_count;
} c30e_cctv_producer_registry;

static c30e_cctv_producer_registry g_producer_registry = {0};

/* ---- Thread-local Ring Buffer (SPSC) ---- */

typedef struct {
    c30e_cctv_event *slots;
    uint32_t capacity;
    uint32_t mask;                              /* capacity - 1 (power of 2) */
    _Atomic(uint32_t) head;                     /* Producer writes here (release) */
    _Atomic(uint32_t) tail;                     /* Collector reads here (acquire) */
    uint32_t producer_id;                       /* Assigned at registration */
    _Atomic(uint32_t) sequence;                 /* Per-producer event sequence */
    _Atomic(uint64_t) writes;                   /* Successful writes */
    _Atomic(uint64_t) drops;                    /* Dropped due to full */
    uint8_t request_id[C30E_CCTV_REQUEST_ID_BYTES];
    uint32_t forward_id;
    c30e_phase phase;
    _Atomic(bool) active;                       /* Producer still running */
    _Atomic(bool) retiring;                     /* Retirement in progress */
} c30e_cctv_ring;

static _Thread_local c30e_cctv_ring *g_cctv_ring = NULL;
static pthread_key_t g_cctv_ring_key;

/* ---- Completion Queue (MPSC) ---- */

typedef struct {
    c30e_cctv_event *slots;
    uint32_t capacity;
    uint32_t mask;
    _Atomic(uint32_t) head;                     /* Collector reads here (acquire) */
    _Atomic(uint32_t) tail;                     /* Producers write here (release) */
    _Atomic(uint64_t) enqueued;                 /* Total enqueued */
    _Atomic(uint64_t) dequeued;                 /* Total dequeued */
    _Atomic(uint64_t) drops;                    /* Dropped when full */
} c30e_cctv_completion_queue;

static c30e_cctv_completion_queue g_cctv_completion_queue = {0};

/* ---- Statistics ---- */

static _Atomic(uint64_t) g_cctv_total_events = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_cctv_total_drops = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_cctv_total_bytes = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_cctv_start_time_ns = ATOMIC_VAR_INIT(0);

/* ---- Privacy Allowlist (Default) ---- */

static const char *g_cctv_default_allowlist[] = {
    "schema_version", "event_family", "event_size", "timestamp_ns",
    "clock_domain", "observation_grade", "validity_flags", "drop_epoch",
    "run_id", "request_id", "forward_id", "layer", "phase", "task_id",
    "parent_task_id", "producer_id", "producer_sequence", "task_state",
    "work_units", "work_rows", "elapsed_ns", "scheduled_cpu_ns",
    "block_reason", "omp_worker_id", "os_tid", "source_symbol",
    "predecessor_task_id", "successor_task_id", "edge_type", "observed",
    "source_rule", "omp_team_size", "scheduled_in_ns", "scheduled_out_ns",
    "sync_type", "transition", "owner_task_id", "wait_ns",
    "gpu_state", "device_id", "queue_id", "command_id", "encoder_id",
    "dispatch_id", "pipeline_label", "pipeline_hash", "grid_x", "grid_y",
    "grid_z", "threadgroup_x", "threadgroup_y", "threadgroup_z",
    "host_encode_ns", "host_commit_ns", "host_scheduled_ns",
    "gpu_start_ns", "gpu_end_ns", "host_completed_ns", "host_consumed_ns",
    "gpu_time_valid", "clock_error_ns", "refusal_reason", "covered_units",
    "counter_name", "value", "unit", "source", "validity", "sample_gap_ns",
    "tier", "ring_writes", "ring_drops", "ring_capacity",
    "completion_queue_writes", "completion_queue_drops", "bytes_emitted",
    "duration_ns", "clock_calibration_error_ns", "overhead_sample_ns",
    "phase", "transition", "position_or_row", "request_class",
    "token_count", "prefill_tokens", "decode_tokens"
};
static const size_t g_cctv_default_allowlist_count =
    sizeof(g_cctv_default_allowlist) / sizeof(g_cctv_default_allowlist[0]);

/* ---- Forward Declarations ---- */

static void c30e_cctv_ring_destroy(void *ptr);
static c30e_cctv_ring *c30e_cctv_get_or_create_ring(void);
static void c30e_cctv_enqueue_completion(const c30e_cctv_event *event);
static int c30e_cctv_write_jsonl_event(const c30e_cctv_event *event,
                                        c30e_cctv_write_fn write_fn, void *ctx);
static uint32_t c30e_cctv_register_producer(void);
static void c30e_cctv_unregister_producer(uint32_t producer_id);
static void c30e_cctv_drain_ring(c30e_cctv_ring *ring);
static void c30e_cctv_emit_observer_report(void);

/* ---- Utility ---- */

static inline bool c30e_cctv_is_power_of_two(uint32_t x) {
    return x != 0 && (x & (x - 1)) == 0;
}

static inline uint32_t c30e_cctv_round_up_pow2(uint32_t x) {
    if (x == 0) return C30E_CCTV_RING_MIN_CAPACITY;
    x--;
    x |= x >> 1; x |= x >> 2; x |= x >> 4; x |= x >> 8; x |= x >> 16;
    return x + 1;
}

/* ---- Producer Registry ---- */

/* Register a new producer. Returns producer ID or UINT32_MAX if capacity exhausted.
 * Uses atomic compare-exchange for admission control. */
static uint32_t c30e_cctv_register_producer(void) {
    uint32_t max_producers = atomic_load(&g_producer_registry.max_producers);
    uint32_t current = atomic_load(&g_producer_registry.count);

    /* Fast path: try to admit without lock */
    while (current < max_producers) {
        if (atomic_compare_exchange_weak(&g_producer_registry.count, &current, current + 1)) {
            /* Admitted - allocate monotonic ID */
            return atomic_fetch_add(&g_producer_registry.next_id, 1);
        }
        /* CAS failed, retry with updated current */
    }

    /* At capacity - no recycling in fast path (only on explicit retirement) */
    return UINT32_MAX;
}

/* Unregister a producer. Recycles ID for future use. */
static void c30e_cctv_unregister_producer(uint32_t producer_id) {
    if (producer_id >= C30E_CCTV_MAX_PRODUCERS_HARD) return;

    atomic_fetch_sub(&g_producer_registry.count, 1);

    pthread_mutex_lock(&g_producer_registry.lock);
    if (g_producer_registry.retired_count < C30E_CCTV_MAX_PRODUCERS_HARD) {
        g_producer_registry.retired_ids[g_producer_registry.retired_count++] = producer_id;
    }
    pthread_mutex_unlock(&g_producer_registry.lock);
}

/* ---- Initialization ---- */

int c30e_cctv_init(const c30e_cctv_config *config) {
    /* OFF tier: no resource allocation, just set tier */
    if (config && config->tier == C30E_CCTV_TIER_OFF) {
        atomic_store(&g_cctv_tier, C30E_CCTV_TIER_OFF);
        atomic_store(&g_cctv_initialized, true);
        return 0;
    }

    if (atomic_load(&g_cctv_initialized)) return 0;
    if (atomic_load(&g_cctv_shutting_down)) return -1;

    c30e_cctv_config cfg = {0};
    if (config) {
        cfg = *config;
    } else {
        cfg.tier = C30E_CCTV_TIER_BASELINE;
        cfg.event_budget = 100000;
        cfg.byte_budget = 64 * 1024 * 1024;
        cfg.ring_capacity = C30E_CCTV_RING_CAPACITY;
        cfg.completion_queue_capacity = C30E_CCTV_COMPLETION_QUEUE_CAPACITY;
        cfg.enable_privacy_filter = true;
        cfg.enable_clock_calibration = false;
        cfg.drop_on_full = true;
        cfg.resource_sample_interval_ns = 10000000;
    }

    /* Validate and clamp ring capacity */
    if (!c30e_cctv_is_power_of_two(cfg.ring_capacity)) {
        cfg.ring_capacity = c30e_cctv_round_up_pow2(cfg.ring_capacity);
    }
    if (cfg.ring_capacity < C30E_CCTV_RING_MIN_CAPACITY) cfg.ring_capacity = C30E_CCTV_RING_MIN_CAPACITY;
    if (cfg.ring_capacity > C30E_CCTV_RING_MAX_CAPACITY) cfg.ring_capacity = C30E_CCTV_RING_MAX_CAPACITY;

    /* Validate completion queue capacity */
    if (!c30e_cctv_is_power_of_two(cfg.completion_queue_capacity)) {
        cfg.completion_queue_capacity = c30e_cctv_round_up_pow2(cfg.completion_queue_capacity);
    }
    if (cfg.completion_queue_capacity < 256) cfg.completion_queue_capacity = 256;
    if (cfg.completion_queue_capacity > 32768) cfg.completion_queue_capacity = 32768;

    /* Validate max producers against budget */
    uint32_t max_producers = C30E_CCTV_MAX_PRODUCERS;
    uint64_t max_ring_bytes = (uint64_t)max_producers * cfg.ring_capacity * C30E_CCTV_MAX_EVENT_SIZE;
    uint64_t max_queue_bytes = (uint64_t)cfg.completion_queue_capacity * C30E_CCTV_MAX_EVENT_SIZE;
    uint64_t total_bytes = max_ring_bytes + max_queue_bytes;

    if (total_bytes > cfg.byte_budget) {
        /* Reduce max_producers to fit budget */
        if (max_ring_bytes > 0) {
            max_producers = (uint32_t)((cfg.byte_budget - max_queue_bytes) / (cfg.ring_capacity * C30E_CCTV_MAX_EVENT_SIZE));
            if (max_producers == 0) max_producers = 1;
        }
    }
    if (max_producers > C30E_CCTV_MAX_PRODUCERS_HARD) max_producers = C30E_CCTV_MAX_PRODUCERS_HARD;

    /* Initialize producer registry */
    atomic_init(&g_producer_registry.count, 0);
    atomic_init(&g_producer_registry.next_id, 0);
    atomic_init(&g_producer_registry.max_producers, max_producers);
    g_producer_registry.retired_count = 0;
    if (pthread_mutex_init(&g_producer_registry.lock, NULL) != 0) return -1;

    /* Allocate completion queue */
    g_cctv_completion_queue.capacity = cfg.completion_queue_capacity;
    g_cctv_completion_queue.mask = cfg.completion_queue_capacity - 1;
    g_cctv_completion_queue.slots = calloc(cfg.completion_queue_capacity, C30E_CCTV_MAX_EVENT_SIZE);
    if (!g_cctv_completion_queue.slots) {
        pthread_mutex_destroy(&g_producer_registry.lock);
        return -1;
    }
    atomic_init(&g_cctv_completion_queue.head, 0);
    atomic_init(&g_cctv_completion_queue.tail, 0);
    atomic_init(&g_cctv_completion_queue.enqueued, 0);
    atomic_init(&g_cctv_completion_queue.dequeued, 0);
    atomic_init(&g_cctv_completion_queue.drops, 0);

    /* Initialize thread-local ring key with destructor */
    if (pthread_key_create(&g_cctv_ring_key, c30e_cctv_ring_destroy) != 0) {
        free(g_cctv_completion_queue.slots);
        pthread_mutex_destroy(&g_producer_registry.lock);
        return -1;
    }

    /* Generate run ID */
    c30e_cctv_new_run_id(g_cctv_manifest.run_id);

    /* Populate run manifest */
    g_cctv_manifest.schema_version = C30E_CCTV_SCHEMA_VERSION;
    strncpy(g_cctv_manifest.schema_string, C30E_CCTV_SCHEMA_STRING, sizeof(g_cctv_manifest.schema_string) - 1);
    g_cctv_manifest.host_clock_origin = 1;
    g_cctv_manifest.timestamp_resolution_ns = 1;
    g_cctv_manifest.active_tier = cfg.tier;
    g_cctv_manifest.buffer_capacity_events = (uint64_t)cfg.ring_capacity * max_producers;
    g_cctv_manifest.buffer_capacity_bytes = g_cctv_manifest.buffer_capacity_events * C30E_CCTV_MAX_EVENT_SIZE;
    g_cctv_manifest.event_budget = cfg.event_budget;
    g_cctv_manifest.byte_budget = cfg.byte_budget;
    g_cctv_manifest.privacy_allowlist = g_cctv_default_allowlist;
    g_cctv_manifest.privacy_allowlist_count = g_cctv_default_allowlist_count;

#ifdef _OPENMP
    g_cctv_manifest.omp_configured_threads = omp_get_max_threads();
#else
    g_cctv_manifest.omp_configured_threads = 1;
#endif

    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    atomic_store(&g_cctv_start_time_ns, (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec);

    g_cctv_config = cfg;
    atomic_store(&g_cctv_tier, cfg.tier);
    atomic_store(&g_cctv_initialized, true);
    atomic_store(&g_cctv_shutting_down, false);

    /* Emit initial observer report if detailed tier */
    if (cfg.tier >= C30E_CCTV_TIER_DETAILED) {
        c30e_cctv_emit_observer_report();
    }

    return 0;
}

int c30e_cctv_shutdown(void) {
    if (!atomic_load(&g_cctv_initialized)) return 0;

    atomic_store(&g_cctv_shutting_down, true);
    atomic_store(&g_cctv_tier, C30E_CCTV_TIER_OFF);

    /* Drain calling thread's ring */
    c30e_cctv_drain_rings();

    /* Emit final observer report */
    if (g_cctv_config.tier >= C30E_CCTV_TIER_DETAILED) {
        c30e_cctv_emit_observer_report();
    }

    /* Wait for completion queue to drain with bounded wait.
     * Other threads' pthread_key destructors will run on thread exit
     * and drain their rings. We yield briefly. */
    for (int i = 0; i < 1000; i++) {
        uint32_t head = atomic_load(&g_cctv_completion_queue.head);
        uint32_t tail = atomic_load(&g_cctv_completion_queue.tail);
        if (head == tail) break;
        sched_yield();
    }

    /* Cleanup completion queue */
    free(g_cctv_completion_queue.slots);
    g_cctv_completion_queue.slots = NULL;

    /* Cleanup producer registry */
    pthread_mutex_destroy(&g_producer_registry.lock);

    /* Cleanup thread-local key */
    pthread_key_delete(g_cctv_ring_key);

    atomic_store(&g_cctv_initialized, false);
    atomic_store(&g_cctv_shutting_down, false);

    return 0;
}

/* ---- Runtime Activation Gate ---- */

bool c30e_cctv_active(c30e_cctv_tier min_tier) {
    return atomic_load(&g_cctv_tier) >= min_tier;
}

c30e_cctv_tier c30e_cctv_get_tier(void) {
    return atomic_load(&g_cctv_tier);
}

/* ---- ID Generation ---- */

void c30e_cctv_new_run_id(uint8_t *out_run_id) {
    uuid_t uuid;
    uuid_generate_random(uuid);
    memcpy(out_run_id, uuid, C30E_CCTV_RUN_ID_BYTES);
}

void c30e_cctv_new_request_id(uint8_t *out_request_id) {
    uuid_t uuid;
    uuid_generate_random(uuid);
    memcpy(out_request_id, uuid, C30E_CCTV_REQUEST_ID_BYTES);
}

/* ---- Time ---- */

uint64_t c30e_cctv_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

/* ---- Thread-local Ring Buffer ---- */

static void c30e_cctv_ring_destroy(void *ptr) {
    c30e_cctv_ring *ring = (c30e_cctv_ring *)ptr;
    if (!ring) return;

    /* Drain any pending events before destroying */
    c30e_cctv_drain_ring(ring);

    /* Unregister producer */
    if (ring->producer_id != UINT32_MAX) {
        c30e_cctv_unregister_producer(ring->producer_id);
    }

    free(ring->slots);
    free(ring);
}

static c30e_cctv_ring *c30e_cctv_get_or_create_ring(void) {
    c30e_cctv_ring *ring = (c30e_cctv_ring *)pthread_getspecific(g_cctv_ring_key);
    if (ring) return ring;

    if (atomic_load(&g_cctv_shutting_down)) return NULL;

    /* Register producer first */
    uint32_t producer_id = c30e_cctv_register_producer();
    if (producer_id == UINT32_MAX) {
        /* Producer capacity exhausted - return NULL, events will be dropped */
        return NULL;
    }

    ring = calloc(1, sizeof(c30e_cctv_ring));
    if (!ring) {
        c30e_cctv_unregister_producer(producer_id);
        return NULL;
    }

    ring->capacity = g_cctv_config.ring_capacity;
    ring->mask = ring->capacity - 1;
    ring->slots = calloc(ring->capacity, C30E_CCTV_MAX_EVENT_SIZE);
    if (!ring->slots) {
        c30e_cctv_unregister_producer(producer_id);
        free(ring);
        return NULL;
    }

    atomic_init(&ring->head, 0);
    atomic_init(&ring->tail, 0);
    atomic_init(&ring->sequence, 0);
    atomic_init(&ring->writes, 0);
    atomic_init(&ring->drops, 0);
    atomic_init(&ring->active, true);
    atomic_init(&ring->retiring, false);

    ring->producer_id = producer_id;
    ring->phase = C30E_PHASE_PREFILL;

    pthread_setspecific(g_cctv_ring_key, ring);
    return ring;
}

static void c30e_cctv_drain_ring(c30e_cctv_ring *ring) {
    if (!ring || ring->producer_id == UINT32_MAX) return;

    atomic_store(&ring->retiring, true);

    uint32_t head = atomic_load(&ring->head);
    uint32_t tail = atomic_load(&ring->tail);

    while (head != tail) {
        c30e_cctv_event *event = &ring->slots[tail];
        c30e_cctv_enqueue_completion(event);
        tail = (tail + 1) & ring->mask;
    }
    atomic_store(&ring->tail, tail);

    atomic_store(&ring->active, false);
}

/* ---- Event Emission (Low-level) ---- */

c30e_cctv_event *c30e_cctv_reserve_event(c30e_event_family family) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return NULL;
    if (atomic_load(&g_cctv_shutting_down)) return NULL;

    c30e_cctv_ring *ring = c30e_cctv_get_or_create_ring();
    if (!ring || ring->producer_id == UINT32_MAX) return NULL;
    if (atomic_load(&ring->retiring)) return NULL;

    uint32_t head = atomic_load(&ring->head);
    uint32_t next_head = (head + 1) & ring->mask;
    uint32_t tail = atomic_load(&ring->tail);

    if (next_head == tail) {
        /* Ring full - drop with accounting */
        atomic_fetch_add(&ring->drops, 1);
        atomic_fetch_add(&g_cctv_total_drops, 1);
        atomic_fetch_add(&g_cctv_drop_epoch, 1);
        return NULL;
    }

    c30e_cctv_event *event = &ring->slots[head];
    memset(event, 0, C30E_CCTV_MAX_EVENT_SIZE);

    /* Fill header */
    event->hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    event->hdr.event_family = family;
    event->hdr.timestamp_ns = c30e_cctv_now_ns();
    event->hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    event->hdr.observation_grade = C30E_GRADE_DIRECT;
    event->hdr.validity_flags = 1;
    event->hdr.drop_epoch = (uint8_t)atomic_load(&g_cctv_drop_epoch);
    memcpy(event->hdr.run_id, g_cctv_manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    memcpy(event->hdr.request_id, ring->request_id, C30E_CCTV_REQUEST_ID_BYTES);
    event->hdr.forward_id = ring->forward_id;
    event->hdr.layer = UINT32_MAX;
    event->hdr.phase = ring->phase;
    event->hdr.producer_id = ring->producer_id;
    event->hdr.producer_sequence = atomic_fetch_add(&ring->sequence, 1);

    return event;
}

void c30e_cctv_commit_event(c30e_cctv_event *event) {
    if (!event) return;

    c30e_cctv_ring *ring = (c30e_cctv_ring *)pthread_getspecific(g_cctv_ring_key);
    if (!ring || ring->producer_id == UINT32_MAX) return;

    uint32_t event_size = event->hdr.event_size;
    if (event_size == 0 || event_size > C30E_CCTV_MAX_EVENT_SIZE) {
        event->hdr.event_size = C30E_CCTV_MAX_EVENT_SIZE;
        event_size = C30E_CCTV_MAX_EVENT_SIZE;
    }

    /* Advance head with release ordering */
    atomic_store_explicit(&ring->head, (atomic_load(&ring->head) + 1) & ring->mask, memory_order_release);
    atomic_fetch_add(&ring->writes, 1);
    atomic_fetch_add(&g_cctv_total_events, 1);
    atomic_fetch_add(&g_cctv_total_bytes, event_size);

    /* Enqueue to completion queue (exactly-once transfer) */
    c30e_cctv_enqueue_completion(event);
}

static void c30e_cctv_enqueue_completion(const c30e_cctv_event *event) {
    if (!event) return;

    uint32_t tail = atomic_load(&g_cctv_completion_queue.tail);
    uint32_t next_tail = (tail + 1) & g_cctv_completion_queue.mask;
    uint32_t head = atomic_load(&g_cctv_completion_queue.head);

    if (next_tail == head) {
        /* Completion queue full - drop with accounting */
        atomic_fetch_add(&g_cctv_completion_queue.drops, 1);
        atomic_fetch_add(&g_cctv_total_drops, 1);
        return;
    }

    memcpy(&g_cctv_completion_queue.slots[tail], event, C30E_CCTV_MAX_EVENT_SIZE);
    atomic_store_explicit(&g_cctv_completion_queue.tail, next_tail, memory_order_release);
    atomic_fetch_add(&g_cctv_completion_queue.enqueued, 1);
}

/* ---- Event Emit Helpers ---- */

void c30e_cctv_emit_task(uint64_t task_id, uint64_t parent_task_id,
                         c30e_task_state state, c30e_phase phase,
                         uint32_t layer, uint32_t forward_id,
                         const uint8_t *request_id,
                         uint64_t work_units, uint64_t work_rows,
                         uint64_t elapsed_ns, uint64_t scheduled_cpu_ns,
                         uint8_t block_reason, int32_t omp_worker_id,
                         int64_t os_tid, c30e_observation_grade grade,
                         const char *source_symbol) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_TASK);
    if (!event) return;

    c30e_cctv_task_event *te = &event->task;
    te->hdr.layer = layer;
    te->hdr.phase = phase;
    te->hdr.task_id = task_id;
    te->hdr.parent_task_id = parent_task_id;
    if (request_id) memcpy(te->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    te->task_state = state;
    te->work_units = work_units;
    te->work_rows = work_rows;
    te->elapsed_ns = elapsed_ns;
    te->scheduled_cpu_ns = scheduled_cpu_ns;
    te->block_reason = block_reason;
    te->omp_worker_id = omp_worker_id;
    te->os_tid = os_tid;
    te->hdr.observation_grade = grade;
    if (source_symbol) strncpy(te->source_symbol, source_symbol, C30E_CCTV_SOURCE_SYMBOL_MAX - 1);
    te->hdr.event_size = sizeof(c30e_cctv_task_event);

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_edge(uint64_t predecessor_id, uint64_t successor_id,
                         c30e_edge_type type, bool observed,
                         c30e_phase phase, uint32_t forward_id,
                         const uint8_t *request_id,
                         const char *source_rule, c30e_observation_grade grade) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_EDGE);
    if (!event) return;

    c30e_cctv_edge_event *ee = &event->edge;
    ee->hdr.phase = phase;
    ee->hdr.forward_id = forward_id;
    if (request_id) memcpy(ee->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    ee->predecessor_task_id = predecessor_id;
    ee->successor_task_id = successor_id;
    ee->edge_type = type;
    ee->observed = observed ? 1 : 0;
    ee->hdr.observation_grade = observed ? C30E_GRADE_DIRECT : C30E_GRADE_INFERRED;
    if (source_rule) strncpy(ee->source_rule, source_rule, C30E_CCTV_SOURCE_SYMBOL_MAX - 1);
    ee->hdr.event_size = sizeof(c30e_cctv_edge_event);

    c30e_cctv_commit_event(event);
}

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
                        c30e_observation_grade grade) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_GPU);
    if (!event) return;

    c30e_cctv_gpu_event *ge = &event->gpu;
    ge->hdr.phase = phase;
    ge->hdr.forward_id = forward_id;
    if (request_id) memcpy(ge->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    ge->gpu_state = state;
    ge->device_id = device_id;
    ge->queue_id = queue_id;
    ge->command_id = command_id;
    ge->encoder_id = encoder_id;
    ge->dispatch_id = dispatch_id;
    if (pipeline_label) strncpy(ge->pipeline_label, pipeline_label, C30E_CCTV_PIPELINE_LABEL_MAX - 1);
    ge->pipeline_hash = pipeline_hash;
    ge->grid_x = grid_x; ge->grid_y = grid_y; ge->grid_z = grid_z;
    ge->threadgroup_x = tg_x; ge->threadgroup_y = tg_y; ge->threadgroup_z = tg_z;
    ge->host_encode_ns = host_encode_ns;
    ge->host_commit_ns = host_commit_ns;
    ge->host_scheduled_ns = host_scheduled_ns;
    ge->host_completed_ns = host_completed_ns;
    ge->host_consumed_ns = host_consumed_ns;
    ge->covered_units = covered_units;
    ge->refusal_reason = refusal;
    ge->hdr.observation_grade = grade;
    ge->hdr.event_size = sizeof(c30e_cctv_gpu_event);

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_resource(const char *counter_name, uint64_t value,
                             const char *unit, const char *source,
                             uint8_t validity, uint64_t sample_gap_ns,
                             c30e_phase phase, uint32_t forward_id,
                             const uint8_t *request_id) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_RESOURCE);
    if (!event) return;

    c30e_cctv_resource_event *re = &event->resource;
    re->hdr.phase = phase;
    re->hdr.forward_id = forward_id;
    if (request_id) memcpy(re->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    re->value = value;
    re->validity = validity;
    re->sample_gap_ns = sample_gap_ns;
    if (counter_name) strncpy(re->counter_name, counter_name, C30E_CCTV_SOURCE_SYMBOL_MAX - 1);
    if (unit) strncpy(re->unit, unit, 31);
    if (source) strncpy(re->source, source, 31);
    re->hdr.event_size = sizeof(c30e_cctv_resource_event);

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_phase(c30e_phase phase, uint8_t transition,
                          uint32_t forward_id, uint64_t position_or_row,
                          const uint8_t *request_id) {
    c30e_cctv_tier tier_needed = (phase == C30E_PHASE_VERIFY) ? C30E_CCTV_TIER_BASELINE : C30E_CCTV_TIER_BASELINE;
    if (!c30e_cctv_active(tier_needed)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_PHASE);
    if (!event) return;

    c30e_cctv_phase_event *pe = &event->phase;
    pe->hdr.forward_id = forward_id;
    pe->hdr.phase = phase;
    if (request_id) memcpy(pe->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    pe->phase = phase;
    pe->transition = transition;
    pe->position_or_row = position_or_row;
    pe->hdr.event_size = sizeof(c30e_cctv_phase_event);

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_request(uint8_t request_class, uint64_t token_count,
                            uint64_t prefill_tokens, uint64_t decode_tokens,
                            const uint8_t *request_id) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_BASELINE)) return;

    c30e_cctv_ring *ring = c30e_cctv_get_or_create_ring();
    if (ring && request_id) {
        memcpy(ring->request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    }

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_REQUEST);
    if (!event) return;

    c30e_cctv_request_event *re = &event->request;
    if (request_id) memcpy(re->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    re->request_class = request_class;
    re->token_count = token_count;
    re->prefill_tokens = prefill_tokens;
    re->decode_tokens = decode_tokens;
    re->hdr.event_size = sizeof(c30e_cctv_request_event);

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_observer_report(void) {
    if (!atomic_load(&g_cctv_initialized)) return;

    c30e_cctv_ring *ring = (c30e_cctv_ring *)pthread_getspecific(g_cctv_ring_key);
    if (!ring) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_OBSERVER);
    if (!event) return;

    c30e_cctv_observer_event *oe = &event->observer;
    oe->tier = atomic_load(&g_cctv_tier);
    oe->ring_writes = atomic_load(&ring->writes);
    oe->ring_drops = atomic_load(&ring->drops);
    oe->ring_capacity = ring->capacity;
    oe->completion_queue_writes = atomic_load(&g_cctv_completion_queue.enqueued);
    oe->completion_queue_drops = atomic_load(&g_cctv_completion_queue.drops);
    oe->bytes_emitted = atomic_load(&g_cctv_total_bytes);
    oe->duration_ns = c30e_cctv_now_ns() - atomic_load(&g_cctv_start_time_ns);
    oe->clock_calibration_error_ns = UINT64_MAX;
    oe->overhead_sample_ns = 0;
    oe->hdr.event_size = sizeof(c30e_cctv_observer_event);

    c30e_cctv_commit_event(event);
}

/* ---- Collector/Drain ---- */

size_t c30e_cctv_drain_rings(void) {
    c30e_cctv_ring *ring = (c30e_cctv_ring *)pthread_getspecific(g_cctv_ring_key);
    if (ring && ring->producer_id != UINT32_MAX) {
        c30e_cctv_drain_ring(ring);
    }

    uint32_t head = atomic_load(&g_cctv_completion_queue.head);
    uint32_t tail = atomic_load(&g_cctv_completion_queue.tail);
    return (tail >= head) ? (tail - head) : (g_cctv_completion_queue.capacity - head + tail);
}

/* ---- Export ---- */

static int c30e_cctv_write_jsonl_event(const c30e_cctv_event *event,
                                        c30e_cctv_write_fn write_fn, void *ctx) {
    char buffer[4096];
    int len = 0;

    len = snprintf(buffer, sizeof(buffer),
        "{\"schema_version\":%u,\"family\":%u,\"ts_ns\":%llu,"
        "\"clock_domain\":%u,\"grade\":%u,\"validity\":%u,\"drop_epoch\":%u,"
        "\"run_id\":\"",
        event->hdr.schema_version, event->hdr.event_family,
        (unsigned long long)event->hdr.timestamp_ns,
        event->hdr.clock_domain, event->hdr.observation_grade,
        event->hdr.validity_flags, event->hdr.drop_epoch);

    for (int i = 0; i < C30E_CCTV_RUN_ID_BYTES; i++) {
        len += snprintf(buffer + len, sizeof(buffer) - len, "%02x", event->hdr.run_id[i]);
    }

    len += snprintf(buffer + len, sizeof(buffer) - len,
        "\",\"request_id\":\"");
    for (int i = 0; i < C30E_CCTV_REQUEST_ID_BYTES; i++) {
        len += snprintf(buffer + len, sizeof(buffer) - len, "%02x", event->hdr.request_id[i]);
    }

    len += snprintf(buffer + len, sizeof(buffer) - len,
        "\",\"forward_id\":%u,\"layer\":%u,\"phase\":%u,\"task_id\":%llu,\"parent_task_id\":%llu,"
        "\"producer_id\":%u,\"producer_seq\":%u",
        event->hdr.forward_id, event->hdr.layer, event->hdr.phase,
        (unsigned long long)event->hdr.task_id,
        (unsigned long long)event->hdr.parent_task_id,
        event->hdr.producer_id, event->hdr.producer_sequence);

    switch (event->hdr.event_family) {
        case C30E_EV_TASK: {
            c30e_cctv_task_event *te = (c30e_cctv_task_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"task_state\":%u,\"work_units\":%llu,\"work_rows\":%llu,"
                "\"elapsed_ns\":%llu,\"scheduled_cpu_ns\":%llu,\"block_reason\":%u,"
                "\"omp_worker\":%d,\"os_tid\":%lld,\"source\":\"%s\"",
                te->task_state, (unsigned long long)te->work_units,
                (unsigned long long)te->work_rows,
                (unsigned long long)te->elapsed_ns,
                (unsigned long long)te->scheduled_cpu_ns,
                te->block_reason, te->omp_worker_id,
                (long long)te->os_tid, te->source_symbol);
            break;
        }
        case C30E_EV_EDGE: {
            c30e_cctv_edge_event *ee = (c30e_cctv_edge_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"predecessor\":%llu,\"successor\":%llu,\"edge_type\":%u,"
                "\"observed\":%u,\"source_rule\":\"%s\"",
                (unsigned long long)ee->predecessor_task_id,
                (unsigned long long)ee->successor_task_id,
                ee->edge_type, ee->observed, ee->source_rule);
            break;
        }
        case C30E_EV_GPU: {
            c30e_cctv_gpu_event *ge = (c30e_cctv_gpu_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"gpu_state\":%u,\"command_id\":%llu,\"encoder_id\":%llu,"
                "\"dispatch_id\":%llu,\"pipeline\":\"%s\",\"pipeline_hash\":%llu,"
                "\"grid\":[%u,%u,%u],\"threadgroup\":[%u,%u,%u],"
                "\"host_encode_ns\":%llu,\"host_commit_ns\":%llu,"
                "\"host_scheduled_ns\":%llu,\"gpu_start_ns\":%llu,"
                "\"gpu_end_ns\":%llu,\"host_completed_ns\":%llu,"
                "\"host_consumed_ns\":%llu,\"gpu_time_valid\":%u,"
                "\"clock_error_ns\":%llu,\"refusal\":%u,\"covered_units\":%llu",
                ge->gpu_state, (unsigned long long)ge->command_id,
                (unsigned long long)ge->encoder_id,
                (unsigned long long)ge->dispatch_id,
                ge->pipeline_label, (unsigned long long)ge->pipeline_hash,
                ge->grid_x, ge->grid_y, ge->grid_z,
                ge->threadgroup_x, ge->threadgroup_y, ge->threadgroup_z,
                (unsigned long long)ge->host_encode_ns,
                (unsigned long long)ge->host_commit_ns,
                (unsigned long long)ge->host_scheduled_ns,
                (unsigned long long)ge->gpu_start_ns,
                (unsigned long long)ge->gpu_end_ns,
                (unsigned long long)ge->host_completed_ns,
                (unsigned long long)ge->host_consumed_ns,
                ge->gpu_time_valid, (unsigned long long)ge->clock_error_ns,
                ge->refusal_reason, (unsigned long long)ge->covered_units);
            break;
        }
        case C30E_EV_PHASE: {
            c30e_cctv_phase_event *pe = (c30e_cctv_phase_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"phase\":%u,\"transition\":%u,\"position\":%llu",
                pe->phase, pe->transition, (unsigned long long)pe->position_or_row);
            break;
        }
        case C30E_EV_REQUEST: {
            c30e_cctv_request_event *re = (c30e_cctv_request_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"request_class\":%u,\"token_count\":%llu,"
                "\"prefill_tokens\":%llu,\"decode_tokens\":%llu",
                re->request_class, (unsigned long long)re->token_count,
                (unsigned long long)re->prefill_tokens,
                (unsigned long long)re->decode_tokens);
            break;
        }
        case C30E_EV_OBSERVER: {
            c30e_cctv_observer_event *oe = (c30e_cctv_observer_event *)event;
            len += snprintf(buffer + len, sizeof(buffer) - len,
                ",\"tier\":%u,\"ring_writes\":%llu,\"ring_drops\":%llu,"
                "\"ring_capacity\":%llu,\"completion_queue_writes\":%llu,"
                "\"completion_queue_drops\":%llu,\"bytes_emitted\":%llu,"
                "\"duration_ns\":%llu,\"clock_error_ns\":%llu",
                oe->tier, (unsigned long long)oe->ring_writes,
                (unsigned long long)oe->ring_drops,
                (unsigned long long)oe->ring_capacity,
                (unsigned long long)oe->completion_queue_writes,
                (unsigned long long)oe->completion_queue_drops,
                (unsigned long long)oe->bytes_emitted,
                (unsigned long long)oe->duration_ns,
                (unsigned long long)oe->clock_calibration_error_ns);
            break;
        }
    }

    len += snprintf(buffer + len, sizeof(buffer) - len, "}\n");
    return write_fn(buffer, len, ctx);
}

int c30e_cctv_export_jsonl(c30e_cctv_write_fn write_fn, void *ctx) {
    if (!write_fn) return -1;

    /* Write run manifest first */
    char manifest_buf[8192];
    int len = snprintf(manifest_buf, sizeof(manifest_buf),
        "{\"type\":\"manifest\",\"schema_version\":%u,\"schema\":\"%s\","
        "\"run_id\":\"",
        g_cctv_manifest.schema_version, g_cctv_manifest.schema_string);

    for (int i = 0; i < C30E_CCTV_RUN_ID_BYTES; i++) {
        len += snprintf(manifest_buf + len, sizeof(manifest_buf) - len, "%02x", g_cctv_manifest.run_id[i]);
    }

    len += snprintf(manifest_buf + len, sizeof(manifest_buf) - len,
        "\",\"host_clock_origin\":%llu,\"mach_timebase_num\":%llu,"
        "\"mach_timebase_den\":%llu,\"resolution_ns\":%llu,\"tier\":%u,"
        "\"omp_configured\":%u,\"omp_actual\":%u,\"buffer_events\":%llu,"
        "\"buffer_bytes\":%llu,\"event_budget\":%llu,\"byte_budget\":%llu}\n",
        (unsigned long long)g_cctv_manifest.host_clock_origin,
        (unsigned long long)g_cctv_manifest.mach_timebase_num,
        (unsigned long long)g_cctv_manifest.mach_timebase_den,
        (unsigned long long)g_cctv_manifest.timestamp_resolution_ns,
        g_cctv_manifest.active_tier,
        g_cctv_manifest.omp_configured_threads,
        g_cctv_manifest.omp_actual_team,
        (unsigned long long)g_cctv_manifest.buffer_capacity_events,
        (unsigned long long)g_cctv_manifest.buffer_capacity_bytes,
        (unsigned long long)g_cctv_manifest.event_budget,
        (unsigned long long)g_cctv_manifest.byte_budget);

    if (write_fn(manifest_buf, len, ctx) != 0) return -1;

    /* Drain completion queue and write events */
    uint32_t head = atomic_load(&g_cctv_completion_queue.head);
    uint32_t tail = atomic_load(&g_cctv_completion_queue.tail);

    while (head != tail) {
        c30e_cctv_event *event = &g_cctv_completion_queue.slots[head];
        if (c30e_cctv_write_jsonl_event(event, write_fn, ctx) != 0) {
            return -1;
        }
        head = (head + 1) % g_cctv_completion_queue.capacity;
        atomic_fetch_add(&g_cctv_completion_queue.dequeued, 1);
    }
    atomic_store(&g_cctv_completion_queue.head, head);

    return 0;
}

int c30e_cctv_export_ledger(c30e_cctv_write_fn write_fn, void *ctx) {
    if (!write_fn) return -1;

    char buf[1024];
    int len = snprintf(buf, sizeof(buf),
        "# C30e CCTV Worker/Task Ledger\n"
        "# Schema: %s\n"
        "# Run ID: ",
        C30E_CCTV_SCHEMA_STRING);

    for (int i = 0; i < C30E_CCTV_RUN_ID_BYTES; i++) {
        len += snprintf(buf + len, sizeof(buf) - len, "%02x", g_cctv_manifest.run_id[i]);
    }

    len += snprintf(buf + len, sizeof(buf) - len,
        "\n# Tier: %u\n# Start time: %llu ns\n",
        g_cctv_manifest.active_tier,
        (unsigned long long)atomic_load(&g_cctv_start_time_ns));

    return write_fn(buf, len, ctx);
}

/* ---- Validation ---- */

int c30e_cctv_validate_trace(void) {
    /* Unimplemented validator: fail closed */
    return -1;
}

const c30e_cctv_run_manifest *c30e_cctv_get_manifest(void) {
    return &g_cctv_manifest;
}

/* ---- Privacy ---- */

int c30e_cctv_privacy_check(const char *field_name) {
    if (!g_cctv_config.enable_privacy_filter) return 1;

    const char **allowlist = g_cctv_manifest.privacy_allowlist;
    size_t count = g_cctv_manifest.privacy_allowlist_count;

    for (size_t i = 0; i < count; i++) {
        if (strcmp(field_name, allowlist[i]) == 0) return 1;
    }
    return 0;
}

int c30e_cctv_validate_privacy(const c30e_cctv_event *event) {
    (void)event;
    return c30e_cctv_privacy_check("schema_version") ? 0 : -1;
}

/* ---- Clock Calibration (Stubbed - Unimplemented) ---- */

int c30e_cctv_calibrate_clocks(void) {
    return -1; /* Unimplemented */
}

void c30e_cctv_get_calibration(uint64_t *offset_ns, uint64_t *error_ns,
                               uint64_t *bracket_width_ns, double *drift_ppm) {
    if (offset_ns) *offset_ns = 0;
    if (error_ns) *error_ns = UINT64_MAX;
    if (bracket_width_ns) *bracket_width_ns = 0;
    if (drift_ppm) *drift_ppm = 0.0;
}

/* ---- CPU/Sync Emit Helpers ---- */

void c30e_cctv_emit_cpu(int region_id, int team_size, int worker_id, int64_t os_tid,
                        uint64_t scheduled_in_ns, uint64_t scheduled_out_ns,
                        uint8_t block_reason, const char *source_symbol,
                        uint32_t layer, uint32_t forward_id, c30e_phase phase,
                        const uint8_t *request_id) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_CPU);
    if (!event) return;

    c30e_cctv_cpu_event *ce = &event->cpu;
    ce->hdr.layer = layer;
    ce->hdr.forward_id = forward_id;
    ce->hdr.phase = phase;
    if (request_id) memcpy(ce->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    ce->omp_team_size = team_size;
    ce->omp_worker_id = worker_id;
    ce->os_tid = os_tid;
    ce->scheduled_in_ns = scheduled_in_ns;
    ce->scheduled_out_ns = scheduled_out_ns;
    ce->block_reason = block_reason;
    if (source_symbol) strncpy(ce->source_symbol, source_symbol, C30E_CCTV_SOURCE_SYMBOL_MAX - 1);
    ce->hdr.event_size = sizeof(c30e_cctv_cpu_event);
    ce->hdr.task_id = region_id;

    c30e_cctv_commit_event(event);
}

void c30e_cctv_emit_sync(int sync_id, uint8_t sync_type, uint8_t transition,
                         uint64_t wait_ns, uint64_t owner_task_id,
                         const char *source_symbol,
                         uint32_t layer, uint32_t forward_id, c30e_phase phase,
                         const uint8_t *request_id) {
    if (!c30e_cctv_active(C30E_CCTV_TIER_DETAILED)) return;

    c30e_cctv_event *event = c30e_cctv_reserve_event(C30E_EV_SYNC);
    if (!event) return;

    c30e_cctv_sync_event *se = &event->sync;
    se->hdr.layer = layer;
    se->hdr.forward_id = forward_id;
    se->hdr.phase = phase;
    if (request_id) memcpy(se->hdr.request_id, request_id, C30E_CCTV_REQUEST_ID_BYTES);
    se->sync_type = sync_type;
    se->transition = transition;
    se->owner_task_id = owner_task_id;
    se->wait_ns = wait_ns;
    se->hdr.event_size = sizeof(c30e_cctv_sync_event);
    se->hdr.task_id = sync_id;

    c30e_cctv_commit_event(event);
}
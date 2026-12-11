/*
 * C30e E2.1e — Minimal Standalone Event Recorder (fixture synchronization closure)
 *
 * Preserved architecture: fixed preallocated ring registry, one producer per
 * ring, one designated collector, exactly one ring->sink transfer path.
 *
 * Lifecycle: init/shutdown/register/retire/transfer/bind/unbind are serialized
 * by g_life_lock. Hot-path operations (reserve/commit/collect/discard) use a
 * non-blocking atomic in-flight gate; no mutex is taken in event publication.
 * Shutdown switches to SHUTTING_DOWN, waits for in-flight operations to leave,
 * then verifies outstanding==0, all rings retired, no pending events and no
 * bound collector before freeing. On any failed precondition it restores
 * ACTIVE and returns BUSY/INCOMPLETE without destroying resources.
 *
 * Admission memory ordering (see docs/.../C30E_E2_1D_SOURCE_CLOSURE.md):
 * ops_enter/ops_leave and shutdown's life store / inflight load are all
 * seq_cst, giving one total order over the admission protocol. This is what
 * makes "admitted before shutdown" and "shutdown observed zero in flight"
 * mutually exclusive; acquire/release on two different atomics would not.
 *
 * emit_tag interleaving: if a shutdown transition is observed between a
 * successful reserve and its commit, commit returns BUSY and emit_tag abandons
 * that reservation (cursor rollback + outstanding decrement) so no reservation
 * is stranded and later publication remains possible. The ownership and
 * accounting invariants are unchanged; the hot path takes no mutex.
 */

#define _GNU_SOURCE
#include "c30e_cctv_observer.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <uuid/uuid.h>
#include <limits.h>

/* Compile-time assertion: the union must match the fixed event-size assumption. */
_Static_assert(sizeof(c30e_cctv_event) == C30E_CCTV_MAX_EVENT_SIZE,
               "c30e_cctv_event size must equal C30E_CCTV_MAX_EVENT_SIZE (512)");

typedef enum { LIFE_OFF = 0, LIFE_ACTIVE = 1, LIFE_SHUTTING_DOWN = 2 } c30e_lifecycle;

/* ---- Globals ---- */
static _Atomic(c30e_lifecycle) g_life = ATOMIC_VAR_INIT(LIFE_OFF);
static _Atomic(c30e_cctv_tier) g_tier = ATOMIC_VAR_INIT(C30E_CCTV_TIER_OFF);
static _Atomic(unsigned) g_ops_inflight = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_outstanding = ATOMIC_VAR_INIT(0);
static _Atomic(bool) g_initialized = ATOMIC_VAR_INIT(false);
static _Atomic(bool) g_collector_bound = ATOMIC_VAR_INIT(false);
static _Atomic(uint64_t) g_collector_token = ATOMIC_VAR_INIT(0);   /* 0 = unbound */
static _Atomic(uint64_t) g_drop_epoch = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_next_id = ATOMIC_VAR_INIT(0);
#ifdef C30E_CCTV_TEST_HOOKS
static _Atomic(unsigned) g_inject_alloc_index = ATOMIC_VAR_INIT(0);
static _Atomic(bool) g_force_shutdown_at_commit = ATOMIC_VAR_INIT(false);
static _Atomic(unsigned) g_test_pause_armed = ATOMIC_VAR_INIT(0);
static _Atomic(unsigned) g_test_pause_reached_mask = ATOMIC_VAR_INIT(0);
static _Atomic(unsigned) g_test_pause_released_mask = ATOMIC_VAR_INIT(0);
static _Atomic(bool) g_test_shutdown_entered = ATOMIC_VAR_INIT(false);
static _Atomic(bool) g_test_refused_inflight = ATOMIC_VAR_INIT(false);
#endif

static pthread_mutex_t g_life_lock = PTHREAD_MUTEX_INITIALIZER;
static c30e_cctv_config g_config = {0};
static c30e_cctv_run_manifest g_manifest = {0};

static c30e_cctv_stats g_final_stats = {0};
static bool g_final_valid = false;

static _Atomic(uint64_t) g_registrations = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_registrations_attempted = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_admission = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_allocation = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_shutdown = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_invalid = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_attempted_external = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_owner_violations = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_shutdown_refusals = ATOMIC_VAR_INIT(0);

/* ---- Ring ---- */
typedef struct {
    c30e_cctv_event *slots;
    uint32_t capacity;
    uint32_t mask;
    _Atomic(uint32_t) head;                  /* producer release, collector acquire */
    _Atomic(uint32_t) tail;                  /* collector release, producer acquire */
    uint32_t reserve_next;                   /* producer-owned */
    _Atomic(c30e_cctv_event *) open_reservation;
    _Atomic(bool) producer_busy;             /* reserve..commit gate, no mutex */
    uint32_t producer_id;
    pthread_t owner;                         /* guarded by g_life_lock only */
    _Atomic(uint64_t) owner_token;           /* lock-free hot-path ownership check */
    _Atomic(bool) occupied;
    _Atomic(bool) retired;
    /* All counters are atomic: producer/collector own them exclusively on the
     * write side, but diagnostics may read them concurrently. */
    _Atomic(uint64_t) attempted, accepted, committed, abandoned;
    _Atomic(uint64_t) dropped_capacity, dropped_retired, dropped_conflict;
    _Atomic(uint64_t) collected, lost;
} c30e_cctv_ring;

static c30e_cctv_ring *g_rings = NULL;
static c30e_cctv_event *g_events = NULL;
static uint32_t g_registry_slots = 0;

/* ---- Helpers ---- */
static inline bool is_pow2(uint32_t x) { return x != 0 && (x & (x - 1)) == 0; }
static inline uint32_t round_up_pow2(uint32_t x) {
    if (x == 0) return C30E_CCTV_RING_MIN_CAPACITY;
    x--; x |= x >> 1; x |= x >> 2; x |= x >> 4; x |= x >> 8; x |= x >> 16;
    return x + 1;
}
static uint64_t now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}
static uint64_t token_of(pthread_t t) {
    uint64_t v = 0;
    memcpy(&v, &t, sizeof(t) < sizeof(v) ? sizeof(t) : sizeof(v));
    return v ? v : 1;
}
static uint64_t thread_token(void) { return token_of(pthread_self()); }
/* allocation_index is compile-gated out of non-test builds. */
static void *cctv_calloc(size_t n, size_t sz, unsigned allocation_index) {
#ifdef C30E_CCTV_TEST_HOOKS
    if (atomic_load(&g_inject_alloc_index) == allocation_index) return NULL;
#else
    (void)allocation_index;
#endif
    return calloc(n, sz);
}

/*
 * Non-blocking hot-path admission gate.
 *
 * All four operations below (this increment, this life load, shutdown's life
 * store and shutdown's inflight load) are seq_cst. They therefore participate
 * in a single total order S. Consequences used in the proof:
 *   - If ops_enter observes ACTIVE, its increment precedes shutdown's
 *     SHUTTING_DOWN store in S, hence precedes shutdown's inflight load; the
 *     load cannot miss this operation, so destruction cannot start.
 *   - If shutdown stores SHUTTING_DOWN first, a later ops_enter observes it
 *     (or the subsequent OFF) and refuses without touching recorder storage.
 *   - ops_leave is a seq_cst release, so a shutdown load that reads zero
 *     synchronizes with the last in-flight leave; prior ring accesses happen
 *     before the subsequent free.
 * No mutex is taken on the publication path; shutdown remains bounded.
 */
static bool ops_enter(void) {
    atomic_fetch_add_explicit(&g_ops_inflight, 1, memory_order_seq_cst);
    if (atomic_load_explicit(&g_life, memory_order_seq_cst) == LIFE_ACTIVE) return true;
    atomic_fetch_sub_explicit(&g_ops_inflight, 1, memory_order_seq_cst);
    return false;
}
static void ops_leave(void) {
    atomic_fetch_sub_explicit(&g_ops_inflight, 1, memory_order_seq_cst);
}

#ifdef C30E_CCTV_TEST_HOOKS
/* Compile-gated deterministic interleaving points. A pause is reached only
 * after the real admission/lifecycle operation at that point has completed;
 * it never fabricates a lifecycle state. All hook state is atomic. */
static void test_pause_at(unsigned bit) {
    if ((atomic_load_explicit(&g_test_pause_armed, memory_order_seq_cst) & bit) == 0)
        return;
    atomic_fetch_or_explicit(&g_test_pause_reached_mask, bit, memory_order_seq_cst);
    while ((atomic_load_explicit(&g_test_pause_released_mask,
                                  memory_order_seq_cst) & bit) == 0)
        sched_yield();
}
#endif

/* Forward declaration: shutdown snapshots accounting before freeing rings. */
static void collect_stats(c30e_cctv_stats *out);

static c30e_cctv_ring *ring_for(uint32_t producer_id) {
    if (!g_rings) return NULL;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        if (atomic_load(&r->occupied) && r->producer_id == producer_id) return r;
    }
    return NULL;
}

/* ---- Lifecycle ---- */

int c30e_cctv_init(const c30e_cctv_config *config) {
    if (config && config->tier == C30E_CCTV_TIER_OFF) return C30E_CCTV_OK;
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) != LIFE_OFF || atomic_load(&g_initialized)) {
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_OK;
    }

    c30e_cctv_config cfg = {0};
    if (config) cfg = *config;
    else {
        cfg.tier = C30E_CCTV_TIER_DETAILED;
        cfg.byte_budget = C30E_CCTV_DEFAULT_BYTE_BUDGET;
        cfg.ring_capacity = C30E_CCTV_RING_CAPACITY;
        cfg.max_producers = C30E_CCTV_MAX_PRODUCERS;
    }
    if (!is_pow2(cfg.ring_capacity)) cfg.ring_capacity = round_up_pow2(cfg.ring_capacity);
    if (cfg.ring_capacity < C30E_CCTV_RING_MIN_CAPACITY) cfg.ring_capacity = C30E_CCTV_RING_MIN_CAPACITY;
    if (cfg.ring_capacity > C30E_CCTV_RING_MAX_CAPACITY) cfg.ring_capacity = C30E_CCTV_RING_MAX_CAPACITY;

    uint32_t wanted = cfg.max_producers ? cfg.max_producers : C30E_CCTV_MAX_PRODUCERS;
    if (wanted > C30E_CCTV_MAX_PRODUCERS_HARD) wanted = C30E_CCTV_MAX_PRODUCERS_HARD;

    /* Corrected two-allocation budget: per-slot cost includes ring metadata and
     * the event window; integer division cannot underflow. */
    uint64_t per_slot = (uint64_t)sizeof(c30e_cctv_ring) +
                        (uint64_t)cfg.ring_capacity * (uint64_t)C30E_CCTV_MAX_EVENT_SIZE;
    uint64_t affordable = cfg.byte_budget / per_slot;
    if (affordable > C30E_CCTV_MAX_PRODUCERS_HARD) affordable = C30E_CCTV_MAX_PRODUCERS_HARD;
    uint32_t slots = (wanted < affordable) ? wanted : (uint32_t)affordable;
    if (slots == 0) {
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        memset(&g_final_stats, 0, sizeof(g_final_stats));
        g_final_valid = false;
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_NOMEM;
    }

    c30e_cctv_ring *rings = cctv_calloc(slots, sizeof(*rings), 1);
    if (!rings) {
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_NOMEM;
    }
    c30e_cctv_event *events = cctv_calloc((size_t)slots * cfg.ring_capacity, sizeof(*events), 2);
    if (!events) {
        free(rings);
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_NOMEM;
    }

    g_rings = rings; g_events = events; g_registry_slots = slots;
    for (uint32_t i = 0; i < slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        r->slots = events + (size_t)i * cfg.ring_capacity;
        r->capacity = cfg.ring_capacity;
        r->mask = cfg.ring_capacity - 1;
        atomic_init(&r->head, 0); atomic_init(&r->tail, 0);
        r->reserve_next = 0;
        atomic_init(&r->open_reservation, NULL);
        atomic_init(&r->producer_busy, false);
        r->producer_id = UINT32_MAX;
        memset(&r->owner, 0, sizeof(r->owner));
        atomic_init(&r->owner_token, 0);
        atomic_init(&r->occupied, false);
        atomic_init(&r->retired, false);
        atomic_init(&r->attempted, 0);   atomic_init(&r->accepted, 0);
        atomic_init(&r->committed, 0);   atomic_init(&r->abandoned, 0);
        atomic_init(&r->dropped_capacity, 0); atomic_init(&r->dropped_retired, 0);
        atomic_init(&r->dropped_conflict, 0);
        atomic_init(&r->collected, 0);   atomic_init(&r->lost, 0);
    }

    atomic_store(&g_next_id, 0);
    atomic_store(&g_drop_epoch, 0);
    atomic_store(&g_outstanding, 0);
    atomic_store(&g_registrations, 0);
    atomic_store(&g_registrations_attempted, 0);
    atomic_store(&g_dropped_admission, 0);
    atomic_store(&g_dropped_allocation, 0);
    atomic_store(&g_dropped_shutdown, 0);
    atomic_store(&g_dropped_invalid, 0);
    atomic_store(&g_attempted_external, 0);
    atomic_store(&g_owner_violations, 0);
    atomic_store(&g_shutdown_refusals, 0);
    atomic_store(&g_collector_bound, false);
    atomic_store(&g_collector_token, 0);
    g_final_valid = false;

    memset(&g_manifest, 0, sizeof(g_manifest));
    g_manifest.schema_version = C30E_CCTV_SCHEMA_VERSION;
    strncpy(g_manifest.schema_string, C30E_CCTV_SCHEMA_STRING, sizeof(g_manifest.schema_string) - 1);
    uuid_t u; uuid_generate_random(u);
    memcpy(g_manifest.run_id, u, C30E_CCTV_RUN_ID_BYTES);
    g_manifest.active_tier = (uint8_t)cfg.tier;
    g_manifest.ring_capacity = cfg.ring_capacity;
    g_manifest.registry_slots = slots;
    g_manifest.buffer_capacity_events = (uint64_t)slots * cfg.ring_capacity;
    g_manifest.buffer_capacity_bytes = (uint64_t)slots * per_slot;
    g_manifest.byte_budget = cfg.byte_budget;

    g_config = cfg;
    atomic_store(&g_tier, cfg.tier);
    atomic_store(&g_initialized, true);
    atomic_store(&g_life, LIFE_ACTIVE);
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

int c30e_cctv_shutdown(void) {
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) == LIFE_OFF || !atomic_load(&g_initialized)) {
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_OK;               /* OFF / never-initialized safe no-op */
    }
    if (atomic_load(&g_life) == LIFE_SHUTTING_DOWN) {
        atomic_fetch_add(&g_shutdown_refusals, 1);
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_BUSY;
    }
    atomic_store(&g_life, LIFE_SHUTTING_DOWN);
#ifdef C30E_CCTV_TEST_HOOKS
    atomic_store_explicit(&g_test_shutdown_entered, true, memory_order_seq_cst);
#endif
    pthread_mutex_unlock(&g_life_lock);
#ifdef C30E_CCTV_TEST_HOOKS
    test_pause_at(C30E_CCTV_TEST_PAUSE_SHUTDOWN);
#endif

    /* No new hot-path operation can enter now. Wait for in-flight operations
     * to leave (bounded so a stuck producer cannot hang shutdown). */
    for (unsigned spin = 0; atomic_load(&g_ops_inflight) != 0 && spin < 1000000u; spin++) {
#ifdef C30E_CCTV_TEST_HOOKS
        /* Reached only after the actual loop condition observed nonzero. */
        test_pause_at(C30E_CCTV_TEST_PAUSE_INFLIGHT_DRAIN);
#endif
        sched_yield();
    }

    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_ops_inflight) != 0 ||
        atomic_load(&g_outstanding) != 0 ||
        atomic_load(&g_collector_bound)) {
#ifdef C30E_CCTV_TEST_HOOKS
        atomic_store(&g_test_refused_inflight, atomic_load(&g_ops_inflight) != 0);
#endif
        atomic_fetch_add(&g_shutdown_refusals, 1);
        atomic_store(&g_life, LIFE_ACTIVE);
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_BUSY;
    }
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        if (atomic_load(&r->occupied) && atomic_load(&r->retired) == false) {
            atomic_fetch_add(&g_shutdown_refusals, 1);
            atomic_store(&g_life, LIFE_ACTIVE);
            pthread_mutex_unlock(&g_life_lock);
            return C30E_CCTV_BUSY;
        }
    }
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        if (atomic_load(&r->head) != atomic_load(&r->tail)) {
            atomic_fetch_add(&g_shutdown_refusals, 1);
            atomic_store(&g_life, LIFE_ACTIVE);
            pthread_mutex_unlock(&g_life_lock);
            return C30E_CCTV_INCOMPLETE;
        }
    }

    /* Preserve final accounting before destroying the storage it describes.
     * g_life_lock is held and zero hot-path operations are in flight, so the
     * ring view is stable without re-entering the admission gate. */
    collect_stats(&g_final_stats);
    g_final_valid = true;

    free(g_events); free(g_rings);
    g_events = NULL; g_rings = NULL; g_registry_slots = 0;
    atomic_store(&g_initialized, false);
    atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
    atomic_store(&g_life, LIFE_OFF);
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

bool c30e_cctv_active(c30e_cctv_tier min_tier) {
    return atomic_load(&g_life) == LIFE_ACTIVE && atomic_load(&g_tier) >= min_tier;
}

c30e_cctv_tier c30e_cctv_get_tier(void) {
    return atomic_load(&g_life) == LIFE_ACTIVE ? atomic_load(&g_tier) : C30E_CCTV_TIER_OFF;
}
uint64_t c30e_cctv_now_ns(void) { return now_ns(); }
void c30e_cctv_new_run_id(uint8_t *out) { uuid_t u; uuid_generate_random(u); memcpy(out, u, C30E_CCTV_RUN_ID_BYTES); }
void c30e_cctv_new_request_id(uint8_t *out) { uuid_t u; uuid_generate_random(u); memcpy(out, u, C30E_CCTV_REQUEST_ID_BYTES); }
int c30e_cctv_get_manifest(c30e_cctv_run_manifest *out) {
    if (!out) return C30E_CCTV_INVALID;
    pthread_mutex_lock(&g_life_lock);
    *out = g_manifest;
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

#ifdef C30E_CCTV_TEST_HOOKS
void c30e_cctv_test_inject_alloc_failure(unsigned allocation_index) {
    atomic_store(&g_inject_alloc_index, allocation_index);
}
void c30e_cctv_test_force_shutdown_at_commit(bool enable) {
    atomic_store(&g_force_shutdown_at_commit, enable);
}
void c30e_cctv_test_reset_hooks(void) {
    atomic_store_explicit(&g_test_pause_armed, 0, memory_order_seq_cst);
    atomic_store_explicit(&g_test_pause_reached_mask, 0, memory_order_seq_cst);
    atomic_store_explicit(&g_test_pause_released_mask, 0, memory_order_seq_cst);
    atomic_store_explicit(&g_test_shutdown_entered, false, memory_order_seq_cst);
    atomic_store_explicit(&g_test_refused_inflight, false, memory_order_seq_cst);
}
void c30e_cctv_test_arm_pause(unsigned mask) {
    atomic_fetch_or_explicit(&g_test_pause_armed, mask, memory_order_seq_cst);
}
bool c30e_cctv_test_pause_reached(unsigned bit) {
    return (atomic_load_explicit(&g_test_pause_reached_mask,
                                  memory_order_seq_cst) & bit) != 0;
}
void c30e_cctv_test_release_pause(unsigned bit) {
    atomic_fetch_or_explicit(&g_test_pause_released_mask, bit, memory_order_seq_cst);
}
bool c30e_cctv_test_shutdown_entered(void) {
    return atomic_load_explicit(&g_test_shutdown_entered, memory_order_seq_cst);
}
bool c30e_cctv_test_refused_inflight(void) {
    return atomic_load_explicit(&g_test_refused_inflight, memory_order_seq_cst);
}
#endif

/* ---- Accounting ---- */

/* Global counters are safe to read in every lifecycle state. */
static void collect_globals(c30e_cctv_stats *out) {
    memset(out, 0, sizeof(*out));
    out->attempted = atomic_load(&g_attempted_external);
    out->dropped_shutdown = atomic_load(&g_dropped_shutdown);
    out->dropped_invalid = atomic_load(&g_dropped_invalid);
    out->dropped_admission = atomic_load(&g_dropped_admission);
    out->dropped_allocation = atomic_load(&g_dropped_allocation);
    out->registrations = atomic_load(&g_registrations);
    out->registrations_attempted = atomic_load(&g_registrations_attempted);
    out->drop_epoch = atomic_load(&g_drop_epoch);
    out->owner_violations = atomic_load(&g_owner_violations);
    out->shutdown_refusals = atomic_load(&g_shutdown_refusals);
}

/* Caller must hold a valid ring view: either admitted via ops_enter(), or
 * g_life_lock with shutdown having verified zero in-flight operations. */
static void collect_stats(c30e_cctv_stats *out) {
    collect_globals(out);
    if (!g_rings) return;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        const c30e_cctv_ring *r = &g_rings[i];
        out->attempted += atomic_load(&r->attempted);
        out->accepted += atomic_load(&r->accepted);
        out->committed += atomic_load(&r->committed);
        out->abandoned += atomic_load(&r->abandoned);
        out->dropped_capacity += atomic_load(&r->dropped_capacity);
        out->dropped_retired += atomic_load(&r->dropped_retired);
        out->dropped_conflict += atomic_load(&r->dropped_conflict);
        out->collected += atomic_load(&r->collected);
        out->lost += atomic_load(&r->lost);
        if (atomic_load(&r->open_reservation) != NULL) out->outstanding++;
        /* Pending derived from ACTUAL ring occupancy, not from counters. */
        uint32_t h = atomic_load(&r->head), t = atomic_load(&r->tail);
        out->pending += (h >= t) ? (uint64_t)(h - t) : (uint64_t)(r->capacity - t + h);
    }
}

void c30e_cctv_get_stats(c30e_cctv_stats *out) {
    if (!out) return;
    if (!ops_enter()) {
        /* Not admitting: ring storage may be torn down concurrently. */
        collect_globals(out);
        return;
    }
    collect_stats(out);
    ops_leave();
}

void c30e_cctv_get_final_stats(c30e_cctv_stats *out) {
    if (!out) return;
    pthread_mutex_lock(&g_life_lock);
    if (g_final_valid) *out = g_final_stats;
    else memset(out, 0, sizeof(*out));
    pthread_mutex_unlock(&g_life_lock);
}

/* ---- Producer ownership ---- */

int c30e_cctv_producer_register(uint32_t *out_id) {
    if (out_id) *out_id = UINT32_MAX;
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) != LIFE_ACTIVE) { pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_BUSY; }
    atomic_fetch_add(&g_registrations_attempted, 1);
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        if (!atomic_load(&g_rings[i].occupied)) {
            c30e_cctv_ring *r = &g_rings[i];
            uint32_t id = atomic_fetch_add(&g_next_id, 1);
            atomic_store(&r->retired, false);
            r->producer_id = id;
            r->owner = pthread_self();
            atomic_store(&r->owner_token, thread_token());
            r->reserve_next = 0;
            atomic_store(&r->open_reservation, NULL);
            atomic_store(&r->producer_busy, false);
            atomic_store(&r->head, 0); atomic_store(&r->tail, 0);
            atomic_store(&r->attempted, 0);   atomic_store(&r->accepted, 0);
            atomic_store(&r->committed, 0);   atomic_store(&r->abandoned, 0);
            atomic_store(&r->dropped_capacity, 0); atomic_store(&r->dropped_retired, 0);
            atomic_store(&r->dropped_conflict, 0);
            atomic_store(&r->collected, 0);   atomic_store(&r->lost, 0);
            atomic_store(&r->occupied, true);
            atomic_fetch_add(&g_registrations, 1);
            pthread_mutex_unlock(&g_life_lock);
            if (out_id) *out_id = id;
            return C30E_CCTV_OK;
        }
    }
    atomic_fetch_add(&g_dropped_admission, 1);
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_EXHAUSTED;
}

int c30e_cctv_producer_transfer(uint32_t producer_id, pthread_t new_owner) {
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) != LIFE_ACTIVE) { pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_BUSY; }
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || !pthread_equal(r->owner, pthread_self()) || atomic_load(&r->retired) ||
        atomic_load(&r->producer_busy) || atomic_load(&r->open_reservation) != NULL) {
        pthread_mutex_unlock(&g_life_lock);
        return C30E_CCTV_INVALID;
    }
    r->owner = new_owner;
    atomic_store(&r->owner_token, token_of(new_owner));
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

int c30e_cctv_producer_retire(uint32_t producer_id) {
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) != LIFE_ACTIVE && atomic_load(&g_life) != LIFE_SHUTTING_DOWN) {
        pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_BUSY;
    }
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || !pthread_equal(r->owner, pthread_self())) { pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_INVALID; }
    if (atomic_load(&r->retired) == false) {
        if (atomic_load(&r->open_reservation) != NULL) {
            /* Supported abandonment path: roll the reservation cursor back so
             * the abandoned slot is never republished as a live event. */
            r->reserve_next = (r->reserve_next - 1) & r->mask;
            atomic_fetch_add(&r->abandoned, 1);
            atomic_store(&r->open_reservation, NULL);
            atomic_store(&r->producer_busy, false);
            atomic_fetch_sub(&g_outstanding, 1);
        }
        atomic_store(&r->retired, true);   /* ring stays readable; no free here */
    }
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

/* ---- Hot path: reserve / commit (no mutex) ---- */

c30e_cctv_event *c30e_cctv_reserve_event(uint32_t producer_id, c30e_event_family family) {
    if (!ops_enter()) {
        /* Explicit OFF/shutdown semantics: the attempt is counted, but no
         * recorder-owned ring is touched because destruction may be underway. */
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_shutdown, 1);
        atomic_fetch_add(&g_drop_epoch, 1);
        return NULL;
    }
#ifdef C30E_CCTV_TEST_HOOKS
    test_pause_at(C30E_CCTV_TEST_PAUSE_RESERVE);
#endif
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r) {
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_invalid, 1);
        ops_leave();
        return NULL;
    }
    /* Ownership is validated BEFORE any producer-owned counter or cursor is
     * touched. An unauthorized caller cannot mutate a legitimate producer's
     * ring state, even atomically. */
    if (atomic_load(&r->owner_token) != thread_token()) {
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave();
        return NULL;
    }
    atomic_fetch_add(&r->attempted, 1);
    if (atomic_load(&r->retired)) {
        atomic_fetch_add(&r->dropped_retired, 1);
        atomic_fetch_add(&g_drop_epoch, 1);
        ops_leave();
        return NULL;
    }
    bool expected = false;
    if (!atomic_compare_exchange_strong(&r->producer_busy, &expected, true)) {
        atomic_fetch_add(&r->dropped_conflict, 1);
        atomic_fetch_add(&g_drop_epoch, 1);
        ops_leave();
        return NULL;
    }
    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_acquire);
    uint32_t next = (r->reserve_next + 1) & r->mask;
    if (next == tail) {
        atomic_store(&r->producer_busy, false);
        atomic_fetch_add(&r->dropped_capacity, 1);
        atomic_fetch_add(&g_drop_epoch, 1);
        ops_leave();
        return NULL;
    }
    c30e_cctv_event *e = &r->slots[r->reserve_next];
    memset(e, 0, sizeof(*e));
    e->hdr.schema_version = C30E_CCTV_SCHEMA_VERSION;
    e->hdr.event_family = family;
    e->hdr.timestamp_ns = now_ns();
    e->hdr.clock_domain = C30E_CLOCK_HOST_MONOTONIC;
    e->hdr.observation_grade = C30E_GRADE_DIRECT;
    e->hdr.validity_flags = 1;
    uint64_t epoch = atomic_load(&g_drop_epoch);
    e->hdr.drop_epoch = (epoch >= UINT8_MAX) ? UINT8_MAX : (uint8_t)epoch;  /* saturating */
    memcpy(e->hdr.run_id, g_manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    e->hdr.producer_id = producer_id;
    e->hdr.producer_sequence = (uint32_t)atomic_load(&r->accepted);
    r->reserve_next = next;
    atomic_store(&r->open_reservation, e);
    atomic_fetch_add(&r->accepted, 1);
    atomic_fetch_add(&g_outstanding, 1);
    ops_leave();
    return e;
}

int c30e_cctv_commit_event(uint32_t producer_id, c30e_cctv_event *event) {
    if (!ops_enter()) return C30E_CCTV_BUSY;
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r) {
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave();
        return C30E_CCTV_INVALID;
    }
    /* Validate ownership and reservation identity BEFORE dereferencing the
     * caller-supplied event. No rejected path below may clear another
     * producer's busy gate, abandon its reservation, decrement outstanding,
     * or otherwise mutate its ring. */
    if (atomic_load(&r->owner_token) != thread_token()) {
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave();
        return C30E_CCTV_INVALID;
    }
    if (!event || atomic_load(&r->open_reservation) != event) {
        /* NULL commit or a pointer that is not this ring's open reservation.
         * The legitimate reservation (if any) is left untouched, so there is
         * no underflow and the real owner can still commit it. */
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave();
        return C30E_CCTV_INVALID;
    }
    if (event->hdr.producer_id != producer_id || !atomic_load(&r->producer_busy)) {
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave();
        return C30E_CCTV_INVALID;
    }
    if (atomic_load(&r->retired)) {
        /* Defensive only: retirement already abandoned the reservation above,
         * so this is normally unreachable. If reached, abandon ONLY our own
         * reservation and restore the cursor invariant. */
        r->reserve_next = (r->reserve_next - 1) & r->mask;
        atomic_fetch_add(&r->abandoned, 1);
        atomic_store(&r->open_reservation, NULL);
        atomic_store(&r->producer_busy, false);
        atomic_fetch_sub(&g_outstanding, 1);
        ops_leave();
        return C30E_CCTV_BUSY;
    }
    if (event->hdr.event_size == 0 || event->hdr.event_size > C30E_CCTV_MAX_EVENT_SIZE)
        event->hdr.event_size = C30E_CCTV_MAX_EVENT_SIZE;
    uint32_t head = atomic_load_explicit(&r->head, memory_order_relaxed);
    atomic_store_explicit(&r->head, (head + 1) & r->mask, memory_order_release);
    atomic_store(&r->open_reservation, NULL);
    atomic_store(&r->producer_busy, false);
    atomic_fetch_add(&r->committed, 1);
    atomic_fetch_sub(&g_outstanding, 1);
    ops_leave();
    return C30E_CCTV_OK;
}

/* Abandon only the caller's own still-open reservation. No admission gate is
 * used: the ring cannot be freed while outstanding != 0 (shutdown refuses on a
 * nonzero outstanding count), so the view is stable even during a temporary
 * SHUTTING_DOWN transition. Ownership and pointer identity are revalidated. */
static void abandon_own_reservation(uint32_t producer_id, c30e_cctv_event *event) {
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || atomic_load(&r->owner_token) != thread_token() ||
        atomic_load(&r->open_reservation) != event) return;
    r->reserve_next = (r->reserve_next - 1) & r->mask;
    atomic_fetch_add(&r->abandoned, 1);
    atomic_store(&r->open_reservation, NULL);
    atomic_store(&r->producer_busy, false);
    atomic_fetch_sub(&g_outstanding, 1);
}

int c30e_cctv_emit_tag(uint32_t producer_id, uint64_t tag) {
    c30e_cctv_event *e = c30e_cctv_reserve_event(producer_id, C30E_EV_TASK);
    if (!e) return C30E_CCTV_EXHAUSTED;
    e->task.hdr.task_id = tag;
    e->task.task_state = C30E_TASK_COMPLETED;
    e->task.hdr.event_size = sizeof(c30e_cctv_task_event);

#ifdef C30E_CCTV_TEST_HOOKS
    test_pause_at(C30E_CCTV_TEST_PAUSE_EMIT_BEFORE_COMMIT);
#endif
#ifdef C30E_CCTV_TEST_HOOKS
    /* Fixture-only: present SHUTTING_DOWN exactly at the commit admission so
     * the reserve/commit interleaving is deterministic. The lifecycle is
     * restored immediately after commit returns. */
    bool forced = atomic_exchange(&g_force_shutdown_at_commit, false);
    if (forced) atomic_store_explicit(&g_life, LIFE_SHUTTING_DOWN, memory_order_seq_cst);
#endif
    int rc = c30e_cctv_commit_event(producer_id, e);
#ifdef C30E_CCTV_TEST_HOOKS
    if (forced) atomic_store_explicit(&g_life, LIFE_ACTIVE, memory_order_seq_cst);
#endif
    if (rc != C30E_CCTV_OK) {
        /* A temporary shutdown refusal must not strand the reservation: roll
         * back the cursor and accounting so later publication still works. */
        abandon_own_reservation(producer_id, e);
    }
    return rc;
}

/* ---- Collector ownership ---- */

int c30e_cctv_collector_bind(void) {
    pthread_mutex_lock(&g_life_lock);
    if (atomic_load(&g_life) != LIFE_ACTIVE || atomic_load(&g_collector_bound)) {
        pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_BUSY;
    }
    atomic_store(&g_collector_token, thread_token());
    atomic_store(&g_collector_bound, true);
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

int c30e_cctv_collector_unbind(void) {
    pthread_mutex_lock(&g_life_lock);
    if (!atomic_load(&g_collector_bound) || atomic_load(&g_collector_token) != thread_token()) {
        atomic_fetch_add(&g_owner_violations, 1);
        pthread_mutex_unlock(&g_life_lock); return C30E_CCTV_INVALID;
    }
    atomic_store(&g_collector_token, 0);
    atomic_store(&g_collector_bound, false);
    pthread_mutex_unlock(&g_life_lock);
    return C30E_CCTV_OK;
}

bool c30e_cctv_collector_is_owner(void) {
    return atomic_load(&g_collector_bound) && atomic_load(&g_collector_token) == thread_token();
}

uint32_t c30e_cctv_collect(c30e_cctv_sink *sink) {
    if (!sink) return 0;
    if (!ops_enter()) return 0;
    if (!c30e_cctv_collector_is_owner()) {
        atomic_fetch_add(&g_owner_violations, 1);  /* out-of-band API misuse */
        ops_leave();
        return 0;
    }
#ifdef C30E_CCTV_TEST_HOOKS
    test_pause_at(C30E_CCTV_TEST_PAUSE_COLLECT);
#endif
    uint32_t total = 0;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        uint32_t head = atomic_load_explicit(&r->head, memory_order_acquire);
        uint32_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
        while (tail != head) {
            if (c30e_cctv_sink_offer(sink, &r->slots[tail]) != C30E_CCTV_OK) {
                atomic_store_explicit(&r->tail, tail, memory_order_release);
                ops_leave();
                return total;              /* retry after caller makes room */
            }
            tail = (tail + 1) & r->mask;
            atomic_fetch_add(&r->collected, 1);
            total++;
        }
        atomic_store_explicit(&r->tail, tail, memory_order_release);
    }
    ops_leave();
    return total;
}

int c30e_cctv_ring_discard_pending(uint32_t producer_id) {
    if (!ops_enter()) return C30E_CCTV_BUSY;
    if (!c30e_cctv_collector_is_owner()) {
        atomic_fetch_add(&g_owner_violations, 1);
        ops_leave(); return C30E_CCTV_INVALID;
    }
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || atomic_load(&r->retired) == false) { ops_leave(); return C30E_CCTV_INVALID; }
    uint32_t head = atomic_load_explicit(&r->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
    while (tail != head) {
        atomic_fetch_add(&r->lost, 1);
        atomic_fetch_add(&g_drop_epoch, 1);  /* explicit loss advances the epoch */
        tail = (tail + 1) & r->mask;
    }
    atomic_store_explicit(&r->tail, tail, memory_order_release);
    ops_leave();
    return C30E_CCTV_OK;
}

/* ---- Independent event sink (caller-owned) ---- */

int c30e_cctv_sink_init(c30e_cctv_sink *sink, uint32_t capacity) {
    if (!sink || capacity == 0) return C30E_CCTV_INVALID;
    sink->events = calloc(capacity, sizeof(*sink->events));   /* caller-owned */
    if (!sink->events) return C30E_CCTV_NOMEM;
    sink->capacity = capacity;
    sink->count = 0; sink->duplicates = 0; sink->unexpected = 0; sink->missing = 0;
    return C30E_CCTV_OK;
}
int c30e_cctv_sink_offer(c30e_cctv_sink *sink, const c30e_cctv_event *event) {
    if (!sink || !event || !sink->events) return C30E_CCTV_INVALID;
    for (uint32_t i = 0; i < sink->count; i++) {
        if (sink->events[i].hdr.producer_id == event->hdr.producer_id &&
            sink->events[i].hdr.producer_sequence == event->hdr.producer_sequence) {
            sink->duplicates++;
            return C30E_CCTV_DUPLICATE;
        }
    }
    if (sink->count >= sink->capacity) return C30E_CCTV_SINK_FULL;
    memcpy(&sink->events[sink->count], event, sizeof(*event));
    sink->count++;
    return C30E_CCTV_OK;
}
static int expected_match(const c30e_cctv_event *e, const c30e_cctv_expected_event *x) {
    return e->hdr.producer_id == x->producer_id &&
           e->hdr.producer_sequence == x->producer_sequence &&
           e->hdr.task_id == x->payload_tag;
}
int c30e_cctv_sink_verify(const c30e_cctv_sink *sink,
                          const c30e_cctv_expected_event *expected, uint32_t count) {
    if (!sink || (!expected && count != 0)) return C30E_CCTV_INVALID;
    uint64_t missing = 0, unexpected = 0;
    for (uint32_t i = 0; i < sink->count; i++) {
        int found = 0;
        for (uint32_t j = 0; j < count; j++)
            if (expected_match(&sink->events[i], &expected[j])) { found = 1; break; }
        if (!found) unexpected++;
    }
    for (uint32_t j = 0; j < count; j++) {
        int found = 0;
        for (uint32_t i = 0; i < sink->count; i++)
            if (expected_match(&sink->events[i], &expected[j])) { found = 1; break; }
        if (!found) missing++;
    }
    ((c30e_cctv_sink *)sink)->missing = missing;
    ((c30e_cctv_sink *)sink)->unexpected = unexpected;
    if (missing || unexpected || sink->duplicates) return C30E_CCTV_INVALID;
    return C30E_CCTV_OK;
}
void c30e_cctv_sink_free(c30e_cctv_sink *sink) {
    if (!sink) return;
    free(sink->events);
    sink->events = NULL; sink->capacity = 0; sink->count = 0;
}

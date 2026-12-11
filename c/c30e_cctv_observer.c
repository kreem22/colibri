/*
 * C30e E2.1b — Minimal Standalone Event Recorder Implementation
 *
 * Ownership model:
 *   - A fixed, preallocated registry of ring slots. A registration consumes
 *     one slot permanently for the run (identities are never reused).
 *   - One producer owns one ring: only that producer id may reserve/commit.
 *   - One designated collector owns the read side of every ring.
 *   - Exactly one transfer path: collector copies ring slots into an
 *     independently owned sink. No completion queue, no second enqueue.
 *   - Retirement stops writes but keeps the ring readable until the collector
 *     consumes pending events or they are explicitly discarded.
 *   - Resources are destroyed only in shutdown, and only after every ring is
 *     retired, pending is zero, and the collector is unbound.
 *
 * Deferred (incomplete): completion queue, clock calibration, Perfetto,
 * privacy filtering, trace validation, production instrumentation.
 */

#define _GNU_SOURCE
#include "c30e_cctv_observer.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
#include <pthread.h>
#include <time.h>
#include <uuid/uuid.h>
#include <limits.h>

/* ---- Ring (SPSC: one producer, one collector) ---- */
typedef struct {
    c30e_cctv_event *slots;             /* window into the preallocated event array */
    uint32_t capacity;
    uint32_t mask;
    _Atomic(uint32_t) head;             /* publish head: producer release, collector acquire */
    _Atomic(uint32_t) tail;             /* collector release, producer acquire */
    uint32_t reserve_next;              /* producer-owned next slot */
    c30e_cctv_event *open_reservation;  /* producer-owned outstanding slot (max one) */
    uint32_t producer_id;               /* stable, never reused */
    _Atomic(bool) occupied;
    bool retired;
    uint64_t attempted, accepted, committed, abandoned;
    uint64_t dropped_capacity, dropped_retired, dropped_shutdown;
    uint64_t collected, lost;
} c30e_cctv_ring;

/* ---- Global state ---- */
static _Atomic(c30e_cctv_tier) g_tier = ATOMIC_VAR_INIT(C30E_CCTV_TIER_OFF);
static _Atomic(bool) g_initialized = ATOMIC_VAR_INIT(false);
static _Atomic(bool) g_shutting_down = ATOMIC_VAR_INIT(false);
static _Atomic(bool) g_collector_bound = ATOMIC_VAR_INIT(false);
static _Atomic(uint64_t) g_drop_epoch = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_next_id = ATOMIC_VAR_INIT(0);

static c30e_cctv_config g_config = {0};
static c30e_cctv_run_manifest g_manifest = {0};

static c30e_cctv_ring *g_rings = NULL;       /* preallocated registry */
static c30e_cctv_event *g_events = NULL;     /* preallocated event store */
static uint32_t g_registry_slots = 0;
static pthread_mutex_t g_reg_lock = PTHREAD_MUTEX_INITIALIZER;  /* admission only */

/* Attempts and drops that occur before a ring exists (admission, allocation,
 * shutdown refusal) are accounted globally so the conservation equation still
 * holds: attempted = accepted + every drop class. */
static _Atomic(uint64_t) g_attempted_external = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_admission = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_allocation = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_dropped_shutdown = ATOMIC_VAR_INIT(0);
static _Atomic(uint64_t) g_registrations = ATOMIC_VAR_INIT(0);

/* ---- Helpers ---- */
static inline bool is_pow2(uint32_t x) { return x != 0 && (x & (x - 1)) == 0; }

static inline uint32_t round_up_pow2(uint32_t x) {
    if (x == 0) return C30E_CCTV_RING_MIN_CAPACITY;
    x--;
    x |= x >> 1; x |= x >> 2; x |= x >> 4; x |= x >> 8; x |= x >> 16;
    return x + 1;
}

static c30e_cctv_ring *ring_for(uint32_t producer_id) {
    /* Identities are monotonic and never reused, but a slot is claimed under
     * a registration lock, so id != slot index in general. Resolve by id. */
    if (!g_rings) return NULL;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        if (atomic_load(&r->occupied) && r->producer_id == producer_id) return r;
    }
    return NULL;
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* ---- Lifecycle ---- */

int c30e_cctv_init(const c30e_cctv_config *config) {
    /* OFF is a safe no-op: no state is constructed, nothing is read that
     * shutdown could later touch. */
    if (config && config->tier == C30E_CCTV_TIER_OFF) return C30E_CCTV_OK;
    if (atomic_load(&g_initialized)) return C30E_CCTV_OK;
    if (atomic_load(&g_shutting_down)) return C30E_CCTV_BUSY;

    c30e_cctv_config cfg = {0};
    if (config) {
        cfg = *config;
    } else {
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

    /* Underflow-free bound: derive the affordable slot count by division,
     * never by subtracting a larger allocation from the budget. The per-slot
     * cost includes both the event window and the ring registry metadata, so
     * the two callocs together stay within byte_budget. */
    uint64_t per_slot = (uint64_t)sizeof(c30e_cctv_ring) +
                        (uint64_t)cfg.ring_capacity * (uint64_t)C30E_CCTV_MAX_EVENT_SIZE;
    uint64_t affordable = cfg.byte_budget / per_slot;
    if (affordable > C30E_CCTV_MAX_PRODUCERS_HARD) affordable = C30E_CCTV_MAX_PRODUCERS_HARD;
    uint32_t slots = (wanted < affordable) ? wanted : (uint32_t)affordable;
    if (slots == 0) {
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        return C30E_CCTV_NOMEM;
    }

    c30e_cctv_ring *rings = calloc(slots, sizeof(*rings));
    if (!rings) {
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        return C30E_CCTV_NOMEM;
    }
    c30e_cctv_event *events = calloc((size_t)slots * cfg.ring_capacity, sizeof(*events));
    if (!events) {
        free(rings);
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_allocation, 1);
        atomic_store(&g_tier, C30E_CCTV_TIER_OFF);
        return C30E_CCTV_NOMEM;
    }

    g_rings = rings;
    g_events = events;
    g_registry_slots = slots;
    for (uint32_t i = 0; i < slots; i++) {
        g_rings[i].slots = events + (size_t)i * cfg.ring_capacity;
        g_rings[i].capacity = cfg.ring_capacity;
        g_rings[i].mask = cfg.ring_capacity - 1;
        atomic_init(&g_rings[i].head, 0);
        atomic_init(&g_rings[i].tail, 0);
        g_rings[i].reserve_next = 0;
        g_rings[i].open_reservation = NULL;
        g_rings[i].producer_id = UINT32_MAX;
        atomic_init(&g_rings[i].occupied, false);
        g_rings[i].retired = false;
    }

    atomic_store(&g_next_id, 0);
    atomic_store(&g_drop_epoch, 0);
    atomic_store(&g_attempted_external, 0);
    atomic_store(&g_dropped_admission, 0);
    atomic_store(&g_dropped_allocation, 0);
    atomic_store(&g_dropped_shutdown, 0);
    atomic_store(&g_registrations, 0);
    atomic_store(&g_collector_bound, false);
    atomic_store(&g_shutting_down, false);

    memset(&g_manifest, 0, sizeof(g_manifest));
    g_manifest.schema_version = C30E_CCTV_SCHEMA_VERSION;
    strncpy(g_manifest.schema_string, C30E_CCTV_SCHEMA_STRING, sizeof(g_manifest.schema_string) - 1);
    c30e_cctv_new_run_id(g_manifest.run_id);
    g_manifest.active_tier = (uint8_t)cfg.tier;
    g_manifest.ring_capacity = cfg.ring_capacity;
    g_manifest.registry_slots = slots;
    g_manifest.buffer_capacity_events = (uint64_t)slots * cfg.ring_capacity;
    g_manifest.buffer_capacity_bytes = (uint64_t)slots * per_slot;
    g_manifest.byte_budget = cfg.byte_budget;

    g_config = cfg;
    atomic_store(&g_tier, cfg.tier);
    atomic_store(&g_initialized, true);
    return C30E_CCTV_OK;
}

int c30e_cctv_shutdown(void) {
    /* OFF / never-initialized is a safe no-op. */
    if (atomic_load(&g_tier) == C30E_CCTV_TIER_OFF || !atomic_load(&g_initialized)) {
        return C30E_CCTV_OK;
    }
    if (atomic_load(&g_shutting_down)) return C30E_CCTV_BUSY;

    /* Establish quiescence BEFORE destroying anything. */
    if (atomic_load(&g_collector_bound)) return C30E_CCTV_BUSY;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        if (atomic_load(&r->occupied) && !r->retired) return C30E_CCTV_BUSY;
    }
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        /* head != tail means events are still owned by the ring. */
        if (atomic_load(&r->head) != atomic_load(&r->tail)) return C30E_CCTV_INCOMPLETE;
    }

    atomic_store(&g_shutting_down, true);
    atomic_store(&g_tier, C30E_CCTV_TIER_OFF);

    /* Only now is no producer or collector still using the memory. */
    free(g_events);
    free(g_rings);
    g_events = NULL;
    g_rings = NULL;
    g_registry_slots = 0;

    atomic_store(&g_initialized, false);
    atomic_store(&g_shutting_down, false);
    return C30E_CCTV_OK;
}

bool c30e_cctv_active(c30e_cctv_tier min_tier) {
    return atomic_load(&g_tier) >= min_tier;
}

c30e_cctv_tier c30e_cctv_get_tier(void) {
    return atomic_load(&g_tier);
}

uint64_t c30e_cctv_now_ns(void) { return now_ns(); }

void c30e_cctv_new_run_id(uint8_t *out) {
    uuid_t u; uuid_generate_random(u);
    memcpy(out, u, C30E_CCTV_RUN_ID_BYTES);
}
void c30e_cctv_new_request_id(uint8_t *out) {
    uuid_t u; uuid_generate_random(u);
    memcpy(out, u, C30E_CCTV_REQUEST_ID_BYTES);
}
const c30e_cctv_run_manifest *c30e_cctv_get_manifest(void) { return &g_manifest; }

void c30e_cctv_get_stats(c30e_cctv_stats *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->attempted = atomic_load(&g_attempted_external);
    out->dropped_admission = atomic_load(&g_dropped_admission);
    out->dropped_allocation = atomic_load(&g_dropped_allocation);
    out->dropped_shutdown = atomic_load(&g_dropped_shutdown);
    out->registrations = atomic_load(&g_registrations);
    if (!g_rings) return;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        const c30e_cctv_ring *r = &g_rings[i];
        out->attempted += r->attempted;
        out->accepted += r->accepted;
        out->committed += r->committed;
        out->abandoned += r->abandoned;
        out->dropped_capacity += r->dropped_capacity;
        out->dropped_retired += r->dropped_retired;
        out->dropped_shutdown += r->dropped_shutdown;
        out->collected += r->collected;
        out->lost += r->lost;
    }
    uint64_t accounted = out->collected + out->lost;
    out->pending = (out->committed >= accounted) ? (out->committed - accounted) : 0;
}

/* ---- Producer admission / retirement ---- */

int c30e_cctv_producer_register(uint32_t *out_id) {
    if (!atomic_load(&g_initialized) || atomic_load(&g_shutting_down)) {
        if (out_id) *out_id = UINT32_MAX;
        return C30E_CCTV_BUSY;
    }
    pthread_mutex_lock(&g_reg_lock);
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        if (!atomic_load(&g_rings[i].occupied)) {
            uint32_t id = atomic_fetch_add(&g_next_id, 1);
            /* Initialize everything before publishing occupancy so a
             * concurrent collector never observes a half-built ring. */
            g_rings[i].retired = false;
            g_rings[i].producer_id = id;
            g_rings[i].reserve_next = 0;
            g_rings[i].open_reservation = NULL;
            atomic_store(&g_rings[i].head, 0);
            atomic_store(&g_rings[i].tail, 0);
            g_rings[i].attempted = g_rings[i].accepted = g_rings[i].committed = 0;
            g_rings[i].abandoned = g_rings[i].dropped_capacity = 0;
            g_rings[i].dropped_retired = g_rings[i].dropped_shutdown = 0;
            g_rings[i].collected = g_rings[i].lost = 0;
            atomic_store_explicit(&g_rings[i].occupied, true, memory_order_release);
            atomic_fetch_add(&g_registrations, 1);
            pthread_mutex_unlock(&g_reg_lock);
            if (out_id) *out_id = id;
            return C30E_CCTV_OK;
        }
    }
    pthread_mutex_unlock(&g_reg_lock);
    atomic_fetch_add(&g_attempted_external, 1);
    atomic_fetch_add(&g_dropped_admission, 1);
    if (out_id) *out_id = UINT32_MAX;
    return C30E_CCTV_EXHAUSTED;
}

int c30e_cctv_producer_retire(uint32_t producer_id) {
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r) return C30E_CCTV_INVALID;
    if (r->retired) return C30E_CCTV_OK;
    if (r->open_reservation) {
        /* reserved but never committed: account as abandoned, not published */
        r->abandoned++;
        r->open_reservation = NULL;
    }
    /* Retirement does NOT free the ring. Admission slot stays consumed so the
     * identity is never reused and the collector retains read access. */
    r->retired = true;
    return C30E_CCTV_OK;
}

/* ---- Reserve / commit (explicit ownership) ---- */

c30e_cctv_event *c30e_cctv_reserve_event(uint32_t producer_id, c30e_event_family family) {
    if (!atomic_load(&g_initialized)) return NULL;
    if (atomic_load(&g_shutting_down)) {
        atomic_fetch_add(&g_attempted_external, 1);
        atomic_fetch_add(&g_dropped_shutdown, 1);
        return NULL;
    }
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r) return NULL;
    r->attempted++;
    if (r->retired) { r->dropped_retired++; atomic_fetch_add(&g_drop_epoch, 1); return NULL; }
    if (r->open_reservation) { r->dropped_capacity++; atomic_fetch_add(&g_drop_epoch, 1); return NULL; }

    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_acquire);
    uint32_t next = (r->reserve_next + 1) & r->mask;
    if (next == tail) {
        r->dropped_capacity++;
        atomic_fetch_add(&g_drop_epoch, 1);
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
    e->hdr.drop_epoch = (uint8_t)atomic_load(&g_drop_epoch);
    memcpy(e->hdr.run_id, g_manifest.run_id, C30E_CCTV_RUN_ID_BYTES);
    e->hdr.producer_id = producer_id;
    e->hdr.producer_sequence = (uint32_t)r->accepted;

    r->reserve_next = next;
    r->open_reservation = e;
    r->accepted++;
    return e;
}

int c30e_cctv_commit_event(uint32_t producer_id, c30e_cctv_event *event) {
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || !event) return C30E_CCTV_INVALID;
    if (event->hdr.producer_id != producer_id) return C30E_CCTV_INVALID;
    if (r->open_reservation != event) return C30E_CCTV_INVALID;
    if (r->retired || atomic_load(&g_shutting_down)) {
        /* Already counted as accepted at reserve; account as abandoned here.
         * Do NOT also count as a drop or the conservation equation breaks. */
        r->open_reservation = NULL;
        r->abandoned++;
        return C30E_CCTV_BUSY;
    }
    if (event->hdr.event_size == 0 || event->hdr.event_size > C30E_CCTV_MAX_EVENT_SIZE)
        event->hdr.event_size = C30E_CCTV_MAX_EVENT_SIZE;

    uint32_t head = atomic_load_explicit(&r->head, memory_order_relaxed);
    atomic_store_explicit(&r->head, (head + 1) & r->mask, memory_order_release);
    r->open_reservation = NULL;
    r->committed++;
    return C30E_CCTV_OK;
}

int c30e_cctv_emit_tag(uint32_t producer_id, uint64_t tag) {
    c30e_cctv_event *e = c30e_cctv_reserve_event(producer_id, C30E_EV_TASK);
    if (!e) return C30E_CCTV_EXHAUSTED;
    e->task.hdr.task_id = tag;
    e->task.task_state = C30E_TASK_COMPLETED;
    e->task.hdr.event_size = sizeof(c30e_cctv_task_event);
    return c30e_cctv_commit_event(producer_id, e);
}

/* ---- Collector ---- */

int c30e_cctv_collector_bind(void) {
    if (!atomic_load(&g_initialized) || atomic_load(&g_shutting_down)) return C30E_CCTV_BUSY;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&g_collector_bound, &expected, true)) return C30E_CCTV_BUSY;
    return C30E_CCTV_OK;
}

int c30e_cctv_collector_unbind(void) {
    atomic_store(&g_collector_bound, false);
    return C30E_CCTV_OK;
}

uint32_t c30e_cctv_collect(c30e_cctv_sink *sink) {
    if (!sink || !atomic_load(&g_collector_bound) || !g_rings) return 0;
    uint32_t total = 0;
    for (uint32_t i = 0; i < g_registry_slots; i++) {
        c30e_cctv_ring *r = &g_rings[i];
        uint32_t head = atomic_load_explicit(&r->head, memory_order_acquire);
        uint32_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
        while (tail != head) {
            if (c30e_cctv_sink_offer(sink, &r->slots[tail]) != C30E_CCTV_OK) {
                atomic_store_explicit(&r->tail, tail, memory_order_release);
                return total;
            }
            tail = (tail + 1) & r->mask;
            r->collected++;
            total++;
        }
        atomic_store_explicit(&r->tail, tail, memory_order_release);
    }
    return total;
}

int c30e_cctv_ring_discard_pending(uint32_t producer_id) {
    c30e_cctv_ring *r = ring_for(producer_id);
    if (!r || !r->retired) return C30E_CCTV_INVALID;
    uint32_t head = atomic_load_explicit(&r->head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&r->tail, memory_order_relaxed);
    while (tail != head) {
        r->lost++;
        tail = (tail + 1) & r->mask;
    }
    atomic_store_explicit(&r->tail, tail, memory_order_release);
    return C30E_CCTV_OK;
}

/* ---- Independent event sink ---- */

int c30e_cctv_sink_init(c30e_cctv_sink *sink, uint32_t capacity) {
    if (!sink || capacity == 0) return C30E_CCTV_INVALID;
    sink->events = calloc(capacity, sizeof(*sink->events));
    if (!sink->events) return C30E_CCTV_NOMEM;
    sink->capacity = capacity;
    sink->count = 0;
    sink->duplicates = 0;
    sink->unexpected = 0;
    sink->missing = 0;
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
        for (uint32_t j = 0; j < count; j++) {
            if (expected_match(&sink->events[i], &expected[j])) { found = 1; break; }
        }
        if (!found) unexpected++;
    }
    for (uint32_t j = 0; j < count; j++) {
        int found = 0;
        for (uint32_t i = 0; i < sink->count; i++) {
            if (expected_match(&sink->events[i], &expected[j])) { found = 1; break; }
        }
        if (!found) missing++;
    }
    /* Cast away const only to record the computed diagnostic counters. */
    ((c30e_cctv_sink *)sink)->missing = missing;
    ((c30e_cctv_sink *)sink)->unexpected = unexpected;
    if (missing || unexpected || sink->duplicates) return C30E_CCTV_INVALID;
    return C30E_CCTV_OK;
}

void c30e_cctv_sink_free(c30e_cctv_sink *sink) {
    if (!sink) return;
    free(sink->events);
    sink->events = NULL;
    sink->capacity = 0;
    sink->count = 0;
}

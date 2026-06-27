/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_CAPSCHED_H
#define _LINUX_CAPSCHED_H

#include <linux/kconfig.h>
#include <linux/types.h>

/*
 * Early CapSched-Linux scaffolding.
 *
 * CONFIG_CAPSCHED does not currently enforce scheduler capabilities, isolate
 * domains, or provide a security boundary. Runtime authority objects and
 * scheduler hooks must be added in later, separately reviewed patches.
 *
 * The names below are deliberately type-only scaffolding. They document
 * authority boundaries that must remain separate; they do not define object
 * layouts, lifetime rules, validation, revocation, monitor state, or ABI.
 */

typedef u64 capsched_domain_id_t;
typedef u64 capsched_epoch_t;
typedef u64 capsched_generation_t;
typedef u32 capsched_endpoint_op_t;
typedef u64 capsched_budget_amount_t;
typedef u64 capsched_queue_tag_t;

/*
 * Domain identity and local Linux shadows.
 *
 * A capsched_domain is not by itself proof that a task may execute. A
 * production DomainTag or MemoryView must be monitor-backed in later work.
 */
struct capsched_domain;

/*
 * Runnable authority.
 *
 * RunCap, SchedContext, and FrozenRunUse are separate by design. RunCap is not
 * endpoint, spawn, thread-control, budget-minting, or monitor authority.
 */
struct capsched_run_cap;
struct capsched_sched_ctx;
struct capsched_frozen_run_use;

/*
 * Endpoint authority.
 *
 * Endpoint authority is resource-specific and must not be hidden inside the
 * scheduler. Frozen endpoint use is per operation or per request.
 */
struct capsched_endpoint_cap;
struct capsched_frozen_endpoint_use;

/*
 * Async and broker authority.
 *
 * Service authority alone must not execute caller work. Caller provenance and
 * donated budget remain separate concepts.
 */
struct capsched_work_ctx;
struct capsched_budget_ticket;
struct capsched_frozen_broker_use;

/*
 * Control authorities kept distinct from RunCap.
 */
struct capsched_spawn_cap;
struct capsched_thread_control_cap;
struct capsched_sched_control_cap;

/*
 * Monitor, memory, cluster, and device placeholders.
 *
 * These names are not Linux-only security claims. They are opaque placeholders
 * for later monitor-backed roots and typed endpoint work.
 */
struct capsched_run_token;
struct capsched_memory_view;
struct capsched_page_owner;
struct capsched_cluster_lease;
struct capsched_local_lease_ctx;
struct capsched_queue_lease;

static inline bool capsched_enabled(void)
{
	return IS_ENABLED(CONFIG_CAPSCHED);
}

#endif /* _LINUX_CAPSCHED_H */

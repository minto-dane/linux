/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_SCHED_EXEC_LEASE_H
#define _LINUX_SCHED_EXEC_LEASE_H

#include <linux/kconfig.h>
#include <linux/types.h>

/*
 * Early DomainLease-Linux scheduler execution lease scaffolding.
 *
 * CONFIG_SCHED_EXEC_LEASE does not currently enforce execution leases,
 * isolate domains, or provide a security boundary. Runtime authority objects
 * and scheduler hooks must be added in later, separately reviewed patches.
 *
 * The names below are deliberately type-only scaffolding. They document
 * authority boundaries that must remain separate; they do not define object
 * layouts, lifetime rules, validation, revocation, monitor state, or ABI.
 */

typedef u64 sched_exec_domain_id_t;
typedef u64 sched_exec_epoch_t;
typedef u64 sched_exec_generation_t;
typedef u64 sched_exec_budget_amount_t;

/*
 * Domain identity and local Linux shadows.
 *
 * A sched_exec_domain is not by itself proof that a task may execute. A
 * production domain activation or memory view must be monitor-backed in later
 * work.
 */
struct sched_exec_domain;

/*
 * Runnable authority.
 *
 * ExecutionGrant, CPU Budget Context, and ExecutionLease are separate by
 * design. ExecutionGrant is not endpoint, spawn, thread-control,
 * budget-minting, or monitor authority.
 */
struct sched_exec_grant;
struct sched_budget_ctx;
struct sched_exec_lease;

/*
 * Control authorities kept distinct from ExecutionGrant.
 */
struct sched_spawn_grant;
struct sched_thread_control_grant;
struct sched_control_grant;

/*
 * Monitor placeholders.
 *
 * These names are not Linux-only security claims. They are opaque placeholders
 * for later monitor-backed roots.
 */
struct sched_sealed_exec_token;
struct sched_exec_memory_view;

static inline bool sched_exec_lease_enabled(void)
{
	return IS_ENABLED(CONFIG_SCHED_EXEC_LEASE);
}

#endif /* _LINUX_SCHED_EXEC_LEASE_H */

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
 *
 * P5A0.P1 is only a source-contract step. Future non-ALLOW statuses, denied
 * receipts, status plumbing, test hooks, or monitor roots must not become
 * reachable behavior through this header without a later patch that proves
 * caller settlement, retry/ineligibility safety, object lifetime, and claim
 * scope.
 */

typedef u64 sched_exec_domain_id_t;
typedef u64 sched_exec_epoch_t;
typedef u64 sched_exec_generation_t;
typedef u64 sched_exec_budget_amount_t;

struct task_struct;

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
 * Linux-local task identity shadow.
 *
 * This value is not authority. It gives later execution-lease validation a
 * task-local identity anchor without granting runnable, budget, spawn,
 * endpoint, memory, device, or monitor rights.
 */
struct sched_exec_task {
	sched_exec_domain_id_t		domain_id;
	sched_exec_epoch_t		domain_epoch;
	sched_exec_generation_t		task_generation;
	sched_exec_generation_t		exec_generation;
	unsigned long			flags;
};

/*
 * Monitor placeholders.
 *
 * These names are not Linux-only security claims. They are opaque placeholders
 * for later monitor-backed roots.
 */
struct sched_sealed_exec_token;
struct sched_exec_memory_view;

/*
 * P4 validation vocabulary.
 *
 * P4 exposes the result type to scheduler call sites so future patches can
 * replace allow-only helpers with real validation. In P4 itself every
 * production helper must return ALLOW and scheduler code must not branch on the
 * result.
 *
 * The non-ALLOW values are vocabulary only until a later behavior-changing gate
 * proves that the selected task or moved task can be rejected without losing
 * wakeups, corrupting placement, bypassing class/core/proxy settlement, or
 * publishing a false protection claim.
 */
enum sched_exec_validation_result {
	SCHED_EXEC_VALIDATION_ALLOW,
	SCHED_EXEC_VALIDATION_RETRY,
	SCHED_EXEC_VALIDATION_INELIGIBLE,
	SCHED_EXEC_VALIDATION_QUARANTINE,
};

static inline bool sched_exec_lease_enabled(void)
{
	return IS_ENABLED(CONFIG_SCHED_EXEC_LEASE);
}

/*
 * P3 scheduler touch-point markers.
 *
 * These helpers deliberately do not validate, deny, retry, charge budget, or
 * call a monitor. They only mark source locations that later reviewed patches
 * may use as execution-lease edges.
 */
static inline void sched_exec_lease_prepare_wake(struct task_struct *p)
{
	(void)p;
}

static inline void sched_exec_lease_prepare_new_task(struct task_struct *p)
{
	(void)p;
}

static inline void sched_exec_lease_note_queued_move(struct task_struct *p,
						     int dest_cpu)
{
	(void)p;
	(void)dest_cpu;
}

static inline void sched_exec_lease_observe_tick(struct task_struct *donor)
{
	(void)donor;
}

static inline void sched_exec_lease_note_switch(struct task_struct *prev,
						struct task_struct *next)
{
	(void)prev;
	(void)next;
}

/*
 * P4 allow-only validation helpers.
 *
 * These helpers are deliberately side-effect free and allow-only. They do not
 * deny, retry, mark ineligible, charge budget, allocate, sleep, call policy, or
 * enter a monitor. The returned value is consumed only by future patches after
 * separate validation.
 */
static inline enum sched_exec_validation_result
sched_exec_lease_validate_run_edge(struct task_struct *prev,
				   struct task_struct *next)
{
	(void)prev;
	(void)next;

	return SCHED_EXEC_VALIDATION_ALLOW;
}

static inline enum sched_exec_validation_result
sched_exec_lease_validate_move_edge(struct task_struct *p, int dest_cpu)
{
	(void)p;
	(void)dest_cpu;

	return SCHED_EXEC_VALIDATION_ALLOW;
}

static inline enum sched_exec_validation_result
sched_exec_lease_validate_move_edge_locked(struct task_struct *p, int dest_cpu)
{
	(void)p;
	(void)dest_cpu;

	return SCHED_EXEC_VALIDATION_ALLOW;
}

#ifdef CONFIG_SCHED_EXEC_LEASE
void sched_exec_task_reset(struct task_struct *p);
void sched_exec_task_prepare_fork(struct task_struct *p);
void sched_exec_task_commit_exec(struct task_struct *p);
void sched_exec_task_exit(struct task_struct *p);
#else
static inline void sched_exec_task_reset(struct task_struct *p) {}
static inline void sched_exec_task_prepare_fork(struct task_struct *p) {}
static inline void sched_exec_task_commit_exec(struct task_struct *p) {}
static inline void sched_exec_task_exit(struct task_struct *p) {}
#endif

#endif /* _LINUX_SCHED_EXEC_LEASE_H */

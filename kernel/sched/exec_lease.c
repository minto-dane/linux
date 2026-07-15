// SPDX-License-Identifier: GPL-2.0
/*
 * DomainLease-Linux scheduler execution lease scaffolding.
 *
 * This translation unit is intentionally inert. It gives
 * CONFIG_SCHED_EXEC_LEASE a build-visible kernel namespace without changing
 * scheduler behavior.
 *
 * The scaffold keeps all execution-lease objects opaque. No scheduler hook,
 * endpoint hook, monitor activation, or user ABI lives here. The task-local
 * identity shadow added by P2 is Linux-local state only and does not grant or
 * enforce authority.
 *
 * P5A0.P1 is a source-contract boundary only. It must not add runtime status
 * publication, denied receipts, monitor transitions, allocation, locking,
 * refcount transfer, public ABI, or behavior-visible lifecycle changes.
 */

#include <linux/sched.h>
#include <linux/sched_exec_lease.h>

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE
#include <linux/cpumask.h>
#include <linux/refcount.h>
#include <linux/stddef.h>
#include <linux/workqueue.h>
#include <linux/xarray.h>

#include "sched.h"
#endif

/*
 * P1 object vocabulary.
 *
 * These layouts are private to this translation unit. Other scheduler code can
 * name the opaque types through sched_exec_lease.h, but cannot inspect or mint
 * authority by layout. Later patches may add reviewed constructors and hook
 * call sites; this file intentionally exposes none.
 */

/*
 * Linux-local domain shadow. This is only a label holder for future prototype
 * integration. It is not a monitor-backed DomainTag and is not proof that a
 * task may execute.
 */
struct sched_exec_domain {
	sched_exec_domain_id_t		id;
	sched_exec_epoch_t		epoch;
	sched_exec_generation_t		generation;
};

/*
 * Runnable authority placeholder. This must not absorb spawn, thread-control,
 * endpoint, memory, device, or budget-minting authority.
 */
struct sched_exec_grant {
	sched_exec_domain_id_t		owner;
	sched_exec_epoch_t		epoch;
	sched_exec_generation_t		generation;
};

/*
 * CPU-time accounting placeholder. Budget ownership stays separate from the
 * runnable grant so future code can validate "may run" and "may spend this CPU
 * budget" independently.
 */
struct sched_budget_ctx {
	sched_exec_domain_id_t		owner;
	sched_exec_epoch_t		epoch;
	sched_exec_budget_amount_t	period_ns;
	sched_exec_budget_amount_t	budget_ns;
	sched_exec_budget_amount_t	remaining_ns;
};

/*
 * Frozen-use placeholder. A future enqueue path may produce an immutable lease
 * from a grant and a budget context. P1 never creates one at runtime.
 */
struct sched_exec_lease {
	sched_exec_domain_id_t		domain;
	sched_exec_epoch_t		domain_epoch;
	sched_exec_generation_t		task_generation;
	sched_exec_generation_t		grant_generation;
};

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE
/*
 * P5A-R3 E2 private layout candidate.
 *
 * This block is build-only measurement material. Nothing constructs these
 * objects or makes them reachable from the scheduler. In particular, the
 * bucket key is a Linux-local projection label and is not authority.
 */
#define SCHED_EXEC_BUCKET_B_MAX	64

enum sched_exec_bucket_state {
	SCHED_EXEC_BUCKET_FRESH,
	SCHED_EXEC_BUCKET_STALE,
	SCHED_EXEC_BUCKET_BLOCKED,
	SCHED_EXEC_BUCKET_RETIRING,
};

struct sched_exec_bucket_key {
	sched_exec_domain_id_t		domain_id;
	sched_exec_epoch_t		domain_epoch;
	u64				sched_context_id;
	u64				budget_root_id;
	sched_exec_generation_t		grant_generation_class;
	sched_exec_generation_t		memory_view_generation;
	u64				placement_class;
	u64				selector_generation;
};

struct sched_exec_bucket {
	struct sched_exec_bucket_key	key;
	raw_spinlock_t			membership_lock;
	refcount_t			refs;
	u32				state;
	u32				flags;
	u64				generation;
	cpumask_var_t			active_rqs;
	struct xarray			projections;
	struct rcu_head			rcu;
};

struct sched_exec_bucket_rq_projection {
	struct cfs_rq			inner_cfs_rq;
	struct sched_entity		outer_entity;
	struct work_struct		work;
	struct sched_exec_bucket	*bucket;
	u64				observed_generation;
	u64				desired_generation;
	refcount_t			refs;
	u32				contributions;
	u32				cpu;
	u8				state;
	u8				work_owned;
	u16				reserved;
};

struct sched_exec_bucket_rq_state {
	struct cfs_rq			outer_cfs_rq;
	u64				selector_generation;
	u32				active_projections;
	u8				initialized;
	u8				accepting;
	u16				reserved;
};

/*
 * The arrays encode values in ELF symbol sizes for validation. They are not
 * exported and have no runtime readers or relocations.
 */
#define SCHED_EXEC_BUCKET_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_BUCKET_SIZE_PROBE(name, expr) \
	char name##_size[sizeof(expr)]

#define SCHED_EXEC_BUCKET_VALUE_PROBE(name, value) \
	char name##_value[(value)]

#define SCHED_EXEC_BUCKET_PROJECTION_ALIGNMENT \
	__alignof__(struct sched_exec_bucket_rq_projection)

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_key,
			     struct sched_exec_bucket_key);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_domain_id,
			       struct sched_exec_bucket_key, domain_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_domain_epoch,
			       struct sched_exec_bucket_key, domain_epoch);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_sched_context_id,
			       struct sched_exec_bucket_key, sched_context_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_budget_root_id,
			       struct sched_exec_bucket_key, budget_root_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_grant_generation_class,
			       struct sched_exec_bucket_key,
			       grant_generation_class);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_memory_view_generation,
			       struct sched_exec_bucket_key,
			       memory_view_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_placement_class,
			       struct sched_exec_bucket_key, placement_class);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_selector_generation,
			       struct sched_exec_bucket_key,
			       selector_generation);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_bucket,
			     struct sched_exec_bucket);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_key,
			       struct sched_exec_bucket, key);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_membership_lock,
			       struct sched_exec_bucket, membership_lock);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_refs,
			       struct sched_exec_bucket, refs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_state,
			       struct sched_exec_bucket, state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_flags,
			       struct sched_exec_bucket, flags);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_generation,
			       struct sched_exec_bucket, generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_active_rqs,
			       struct sched_exec_bucket, active_rqs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_projections,
			       struct sched_exec_bucket, projections);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_rcu,
			       struct sched_exec_bucket, rcu);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_projection,
			     struct sched_exec_bucket_rq_projection);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_inner_cfs_rq,
			       struct sched_exec_bucket_rq_projection,
			       inner_cfs_rq);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_outer_entity,
			       struct sched_exec_bucket_rq_projection,
			       outer_entity);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_work,
			       struct sched_exec_bucket_rq_projection, work);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_bucket,
			       struct sched_exec_bucket_rq_projection, bucket);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_observed_generation,
			       struct sched_exec_bucket_rq_projection,
			       observed_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_desired_generation,
			       struct sched_exec_bucket_rq_projection,
			       desired_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_refs,
			       struct sched_exec_bucket_rq_projection, refs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_contributions,
			       struct sched_exec_bucket_rq_projection,
			       contributions);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_cpu,
			       struct sched_exec_bucket_rq_projection, cpu);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_state,
			       struct sched_exec_bucket_rq_projection, state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_work_owned,
			       struct sched_exec_bucket_rq_projection,
			       work_owned);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_rq_state,
			     struct sched_exec_bucket_rq_state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_outer_cfs_rq,
			       struct sched_exec_bucket_rq_state,
			       outer_cfs_rq);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_selector_generation,
			       struct sched_exec_bucket_rq_state,
			       selector_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_active_projections,
			       struct sched_exec_bucket_rq_state,
			       active_projections);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_initialized,
			       struct sched_exec_bucket_rq_state, initialized);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_accepting,
			       struct sched_exec_bucket_rq_state, accepting);

SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_b_max,
			      SCHED_EXEC_BUCKET_B_MAX);
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_key_alignment,
			      __alignof__(struct sched_exec_bucket_key));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_bucket_alignment,
			      __alignof__(struct sched_exec_bucket));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_projection_alignment,
			      SCHED_EXEC_BUCKET_PROJECTION_ALIGNMENT);
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_rq_state_alignment,
			      __alignof__(struct sched_exec_bucket_rq_state));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_worst_private_bytes_per_rq,
			      SCHED_EXEC_BUCKET_B_MAX *
			      sizeof(struct sched_exec_bucket_rq_projection) +
			      sizeof(struct sched_exec_bucket_rq_state));
#endif /* CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE */

static inline enum sched_exec_validation_result
sched_exec_allow_all_validation(void)
{
	return SCHED_EXEC_VALIDATION_ALLOW;
}

#define SCHED_EXEC_DEFAULT_DOMAIN_ID		0
#define SCHED_EXEC_DEFAULT_DOMAIN_EPOCH		0
#define SCHED_EXEC_TASK_F_EXITING		(1UL << 0)
#define SCHED_EXEC_GENERATION_MAX		(~(sched_exec_generation_t)0)

static sched_exec_generation_t
sched_exec_generation_next(sched_exec_generation_t generation)
{
	if (generation == SCHED_EXEC_GENERATION_MAX)
		return generation;

	return generation + 1;
}

/*
 * These lifecycle helpers are already called from fork, exec, and exit paths.
 * Later no-behavior patches may document their contract, but must not change
 * their statements, call graph, locking, refcount behavior, or externally
 * visible task identity effects without reopening the lifecycle gate.
 */
void sched_exec_task_reset(struct task_struct *p)
{
	p->sched_exec = (struct sched_exec_task) {
		.domain_id = SCHED_EXEC_DEFAULT_DOMAIN_ID,
		.domain_epoch = SCHED_EXEC_DEFAULT_DOMAIN_EPOCH,
	};
}

void sched_exec_task_prepare_fork(struct task_struct *p)
{
	p->sched_exec = (struct sched_exec_task) {
		.domain_id = SCHED_EXEC_DEFAULT_DOMAIN_ID,
		.domain_epoch = SCHED_EXEC_DEFAULT_DOMAIN_EPOCH,
		.task_generation = sched_exec_generation_next(0),
	};
}

void sched_exec_task_commit_exec(struct task_struct *p)
{
	p->sched_exec.exec_generation =
		sched_exec_generation_next(p->sched_exec.exec_generation);
}

void sched_exec_task_exit(struct task_struct *p)
{
	p->sched_exec.flags |= SCHED_EXEC_TASK_F_EXITING;
}

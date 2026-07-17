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

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE
#include <linux/cpumask.h>
#include <linux/irq_work.h>
#include <linux/list.h>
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

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE
/*
 * P5A-R4 E2 private layout candidate.
 *
 * These objects and probes are build-only measurement material. No object is
 * constructed, initialized, queued, published, or attached to a scheduler
 * structure. The key is a Linux-local projection label, not authority.
 */
#define SCHED_EXEC_R4_B_MAX	64
#define SCHED_EXEC_R4_PRIVATE_RQ_LIMIT	65536

enum sched_exec_r4_bucket_state {
	SCHED_EXEC_R4_BUCKET_FRESH,
	SCHED_EXEC_R4_BUCKET_STALE,
	SCHED_EXEC_R4_BUCKET_BLOCKED,
	SCHED_EXEC_R4_BUCKET_RETIRING,
};

struct sched_exec_r4_bucket_key {
	sched_exec_domain_id_t		domain_id;
	sched_exec_epoch_t		domain_epoch;
	u64				sched_context_id;
	u64				budget_root_id;
	sched_exec_generation_t		grant_generation_class;
	sched_exec_generation_t		memory_view_generation;
	u64				placement_class;
	u64				selector_generation;
};

struct sched_exec_r4_bucket {
	struct sched_exec_r4_bucket_key	key;
	raw_spinlock_t			membership_lock;
	refcount_t			refs;
	u32				state;
	u32				flags;
	u64				generation;
	u64				membership_sequence;
	cpumask_var_t			active_rqs;
	struct xarray			projections;
	struct work_struct		notifier_work;
	u64				target_generation;
	u64				pass_generation;
	u64				pass_membership_sequence;
	int				next_cpu_cursor;
	u8				restart_required;
	u8				notifier_owned;
	u16				reserved;
	struct rcu_head			rcu;
};

struct sched_exec_r4_projection {
	struct cfs_rq			inner_cfs_rq;
	struct sched_entity		outer_entity;
	struct list_head			dirty_node;
	struct sched_exec_r4_bucket	*bucket;
	struct rq			*rq;
	u64				observed_generation;
	u64				desired_generation;
	refcount_t			refs;
	u32				contributions;
	u32				cpu;
	u8				state;
	u8				dirty_owned;
	u16				reserved;
};

struct sched_exec_r4_rq_state {
	struct cfs_rq			outer_cfs_rq;
	struct irq_work			dispatch_irq_work;
	struct work_struct		recovery_work;
	struct list_head			dirty_head;
	u64				latest_generation;
	u32				dirty_depth;
	u32				cpu;
	u8				initialized;
	u8				accepting;
	u8				recovery_owned;
	u8				reserved;
};

/*
 * Array sizes encode layout values in the ELF symbol table. They have no
 * readers or relocations and disappear completely when the option is off.
 */
#define SCHED_EXEC_R4_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_R4_SIZE_PROBE(name, type) \
	char name##_size[sizeof(type)]

#define SCHED_EXEC_R4_VALUE_PROBE(name, value) \
	char name##_value[(value)]

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_key,
			 struct sched_exec_r4_bucket_key);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_domain_id,
			   struct sched_exec_r4_bucket_key, domain_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_domain_epoch,
			   struct sched_exec_r4_bucket_key, domain_epoch);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_sched_context_id,
			   struct sched_exec_r4_bucket_key, sched_context_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_budget_root_id,
			   struct sched_exec_r4_bucket_key, budget_root_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_grant_generation_class,
			   struct sched_exec_r4_bucket_key,
			   grant_generation_class);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_memory_view_generation,
			   struct sched_exec_r4_bucket_key,
			   memory_view_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_placement_class,
			   struct sched_exec_r4_bucket_key, placement_class);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_selector_generation,
			   struct sched_exec_r4_bucket_key,
			   selector_generation);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_bucket,
			 struct sched_exec_r4_bucket);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_key,
			   struct sched_exec_r4_bucket, key);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_membership_lock,
			   struct sched_exec_r4_bucket, membership_lock);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_refs,
			   struct sched_exec_r4_bucket, refs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_state,
			   struct sched_exec_r4_bucket, state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_flags,
			   struct sched_exec_r4_bucket, flags);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_generation,
			   struct sched_exec_r4_bucket, generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_membership_sequence,
			   struct sched_exec_r4_bucket,
			   membership_sequence);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_active_rqs,
			   struct sched_exec_r4_bucket, active_rqs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_projections,
			   struct sched_exec_r4_bucket, projections);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_notifier_work,
			   struct sched_exec_r4_bucket, notifier_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_target_generation,
			   struct sched_exec_r4_bucket,
			   target_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_pass_generation,
			   struct sched_exec_r4_bucket, pass_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_pass_membership_sequence,
			   struct sched_exec_r4_bucket,
			   pass_membership_sequence);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_next_cpu_cursor,
			   struct sched_exec_r4_bucket, next_cpu_cursor);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_restart_required,
			   struct sched_exec_r4_bucket, restart_required);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_notifier_owned,
			   struct sched_exec_r4_bucket, notifier_owned);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_rcu,
			   struct sched_exec_r4_bucket, rcu);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_projection,
			 struct sched_exec_r4_projection);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_inner_cfs_rq,
			   struct sched_exec_r4_projection,
			   inner_cfs_rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_outer_entity,
			   struct sched_exec_r4_projection,
			   outer_entity);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_dirty_node,
			   struct sched_exec_r4_projection, dirty_node);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_bucket,
			   struct sched_exec_r4_projection, bucket);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_rq,
			   struct sched_exec_r4_projection, rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_observed_generation,
			   struct sched_exec_r4_projection,
			   observed_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_desired_generation,
			   struct sched_exec_r4_projection,
			   desired_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_refs,
			   struct sched_exec_r4_projection, refs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_contributions,
			   struct sched_exec_r4_projection,
			   contributions);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_cpu,
			   struct sched_exec_r4_projection, cpu);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_state,
			   struct sched_exec_r4_projection, state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_dirty_owned,
			   struct sched_exec_r4_projection, dirty_owned);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_rq_state,
			 struct sched_exec_r4_rq_state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_outer_cfs_rq,
			   struct sched_exec_r4_rq_state, outer_cfs_rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dispatch_irq_work,
			   struct sched_exec_r4_rq_state,
			   dispatch_irq_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_recovery_work,
			   struct sched_exec_r4_rq_state, recovery_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dirty_head,
			   struct sched_exec_r4_rq_state, dirty_head);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_latest_generation,
			   struct sched_exec_r4_rq_state,
			   latest_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dirty_depth,
			   struct sched_exec_r4_rq_state, dirty_depth);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_cpu,
			   struct sched_exec_r4_rq_state, cpu);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_initialized,
			   struct sched_exec_r4_rq_state, initialized);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_accepting,
			   struct sched_exec_r4_rq_state, accepting);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_recovery_owned,
			   struct sched_exec_r4_rq_state, recovery_owned);

SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_b_max,
			  SCHED_EXEC_R4_B_MAX);
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_key_alignment,
			  __alignof__(struct sched_exec_r4_bucket_key));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_bucket_alignment,
			  __alignof__(struct sched_exec_r4_bucket));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_projection_alignment,
			  __alignof__(struct sched_exec_r4_projection));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_rq_state_alignment,
			  __alignof__(struct sched_exec_r4_rq_state));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_worst_private_bytes_per_rq,
			  SCHED_EXEC_R4_B_MAX *
			  sizeof(struct sched_exec_r4_projection) +
			  sizeof(struct sched_exec_r4_rq_state));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_private_rq_limit,
			  SCHED_EXEC_R4_PRIVATE_RQ_LIMIT);
#endif /* CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE */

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

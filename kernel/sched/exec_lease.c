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

#ifdef CONFIG_SCHED_EXEC_LEASE_R6_LAYOUT_PROBE
#include <linux/stddef.h>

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

#ifdef CONFIG_SCHED_EXEC_LEASE_R6_LAYOUT_PROBE
/*
 * P5A-R6 E2 private layout candidate.
 *
 * These types and symbols are build-only measurement material. Nothing here
 * is constructed, initialized, allocated, published, attached, called, or
 * used as execution authority. In particular, the cfs_rq and sched_entity
 * members do not make task-group or cgroup state authoritative.
 */
#define SCHED_EXEC_R6_B_MAX			64
#define SCHED_EXEC_R6_TOP_NODE_COUNT		127
#define SCHED_EXEC_R6_SLOT_STATE_MAX		1024
#define SCHED_EXEC_R6_TOP_NODE_MAX		64
#define SCHED_EXEC_R6_RQ_CONTROL_MAX		1024
#define SCHED_EXEC_R6_PRIVATE_RQ_LIMIT		98304

struct sched_exec_r6_slot_state {
	struct cfs_rq			inner_cfs_rq;
	struct sched_entity		top_entity;
	struct sched_statistics		top_stats;
	u64				domain_id;
	u64				domain_epoch;
	u64				slot_generation;
	u64				domain_root_digest;
	u64				allowed_vruntime;
	u64				service_vruntime;
	u32				contributors;
	u16				slot_id;
	u8				runnable;
	u8				state;
};

struct sched_exec_r6_top_node {
	u64				subtree_mask;
	u64				runnable_mask;
	u64				eligible_mask;
	u64				total_weight;
	s64				weighted_vruntime;
	u64				min_vruntime;
	u64				min_deadline;
	u32				leaf_version;
	u32				summary_version;
};

struct sched_exec_r6_rq_control {
	u64				observed_generation;
	u64				observed_allowed_mask;
	u64				descriptor_digest;
	u64				slot_map_digest;
	u64				domain_root_digest;
	u32				cpu;
	u16				current_slot;
	u8				initialized;
	u8				accepting;
};

struct sched_exec_r6_rq_state {
	struct sched_exec_r6_slot_state	slots[SCHED_EXEC_R6_B_MAX];
	struct sched_exec_r6_top_node	top[SCHED_EXEC_R6_TOP_NODE_COUNT];
	struct sched_exec_r6_rq_control	control;
};

/*
 * Array sizes encode layout values in the ELF symbol table. They have no
 * readers or relocations and disappear completely when the option is off.
 */
#define SCHED_EXEC_R6_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_R6_SIZE_PROBE(name, type) \
	char name##_size[sizeof(type)]

#define SCHED_EXEC_R6_VALUE_PROBE(name, value) \
	char name##_value[(value)]

SCHED_EXEC_R6_SIZE_PROBE(sched_exec_r6l_slot,
			 struct sched_exec_r6_slot_state);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_inner_cfs_rq,
			   struct sched_exec_r6_slot_state, inner_cfs_rq);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_top_entity,
			   struct sched_exec_r6_slot_state, top_entity);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_top_stats,
			   struct sched_exec_r6_slot_state, top_stats);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_domain_id,
			   struct sched_exec_r6_slot_state, domain_id);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_domain_epoch,
			   struct sched_exec_r6_slot_state, domain_epoch);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_generation,
			   struct sched_exec_r6_slot_state, slot_generation);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_domain_root_digest,
			   struct sched_exec_r6_slot_state,
			   domain_root_digest);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_allowed_vruntime,
			   struct sched_exec_r6_slot_state, allowed_vruntime);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_service_vruntime,
			   struct sched_exec_r6_slot_state, service_vruntime);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_contributors,
			   struct sched_exec_r6_slot_state, contributors);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_slot_id,
			   struct sched_exec_r6_slot_state, slot_id);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_runnable,
			   struct sched_exec_r6_slot_state, runnable);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_slot_state,
			   struct sched_exec_r6_slot_state, state);

SCHED_EXEC_R6_SIZE_PROBE(sched_exec_r6l_top,
			 struct sched_exec_r6_top_node);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_subtree_mask,
			   struct sched_exec_r6_top_node, subtree_mask);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_runnable_mask,
			   struct sched_exec_r6_top_node, runnable_mask);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_eligible_mask,
			   struct sched_exec_r6_top_node, eligible_mask);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_total_weight,
			   struct sched_exec_r6_top_node, total_weight);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_weighted_vruntime,
			   struct sched_exec_r6_top_node, weighted_vruntime);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_min_vruntime,
			   struct sched_exec_r6_top_node, min_vruntime);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_min_deadline,
			   struct sched_exec_r6_top_node, min_deadline);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_leaf_version,
			   struct sched_exec_r6_top_node, leaf_version);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_top_summary_version,
			   struct sched_exec_r6_top_node, summary_version);

SCHED_EXEC_R6_SIZE_PROBE(sched_exec_r6l_control,
			 struct sched_exec_r6_rq_control);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_observed_generation,
			   struct sched_exec_r6_rq_control,
			   observed_generation);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_observed_allowed_mask,
			   struct sched_exec_r6_rq_control,
			   observed_allowed_mask);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_descriptor_digest,
			   struct sched_exec_r6_rq_control,
			   descriptor_digest);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_slot_map_digest,
			   struct sched_exec_r6_rq_control, slot_map_digest);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_domain_root_digest,
			   struct sched_exec_r6_rq_control,
			   domain_root_digest);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_cpu,
			   struct sched_exec_r6_rq_control, cpu);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_current_slot,
			   struct sched_exec_r6_rq_control, current_slot);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_initialized,
			   struct sched_exec_r6_rq_control, initialized);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_control_accepting,
			   struct sched_exec_r6_rq_control, accepting);

SCHED_EXEC_R6_SIZE_PROBE(sched_exec_r6l_rq_state,
			 struct sched_exec_r6_rq_state);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_rq_state_slots,
			   struct sched_exec_r6_rq_state, slots);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_rq_state_top,
			   struct sched_exec_r6_rq_state, top);
SCHED_EXEC_R6_OFFSET_PROBE(sched_exec_r6l_rq_state_control,
			   struct sched_exec_r6_rq_state, control);

SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_b_max,
			  SCHED_EXEC_R6_B_MAX);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_top_node_count,
			  SCHED_EXEC_R6_TOP_NODE_COUNT);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_slot_state_max,
			  SCHED_EXEC_R6_SLOT_STATE_MAX);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_top_node_max,
			  SCHED_EXEC_R6_TOP_NODE_MAX);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_rq_control_max,
			  SCHED_EXEC_R6_RQ_CONTROL_MAX);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_slot_alignment,
			  __alignof__(struct sched_exec_r6_slot_state));
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_top_alignment,
			  __alignof__(struct sched_exec_r6_top_node));
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_control_alignment,
			  __alignof__(struct sched_exec_r6_rq_control));
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_rq_state_alignment,
			  __alignof__(struct sched_exec_r6_rq_state));
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_worst_private_bytes_per_rq,
			  SCHED_EXEC_R6_B_MAX *
			  SCHED_EXEC_R6_SLOT_STATE_MAX +
			  SCHED_EXEC_R6_TOP_NODE_COUNT *
			  SCHED_EXEC_R6_TOP_NODE_MAX +
			  SCHED_EXEC_R6_RQ_CONTROL_MAX);
SCHED_EXEC_R6_VALUE_PROBE(sched_exec_r6l_private_rq_limit,
			  SCHED_EXEC_R6_PRIVATE_RQ_LIMIT);
#endif /* CONFIG_SCHED_EXEC_LEASE_R6_LAYOUT_PROBE */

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

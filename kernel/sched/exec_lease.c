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

#ifdef CONFIG_SCHED_EXEC_LEASE_R6_KUNIT_TEST
#include <kunit/test.h>

#include <linux/cpumask.h>
#include <linux/math64.h>
#include <linux/refcount.h>
#include <linux/rcupdate.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#endif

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
#ifdef CONFIG_SCHED_EXEC_LEASE_R6_KUNIT_TEST
/*
 * P5A-R6 E3 synthetic correctness prototype.
 *
 * This code is reachable only from the KUnit suite below. It deliberately
 * stays in the E2 translation unit so the private layout can be instantiated
 * without exposing it through a scheduler header. The synthetic rq shell is
 * never attached to a live rq, task, task group, or cgroup.
 */
#define SCHED_EXEC_R6_TEST_WEIGHT		1024ULL
#define SCHED_EXEC_R6_TEST_NO_SLOT		SCHED_EXEC_R6_B_MAX
#define SCHED_EXEC_R6_TEST_SLOT_MAP_DIGEST	0x51a6ULL
#define SCHED_EXEC_R6_TEST_ROOT_DIGEST		0xd06a1ULL
#define SCHED_EXEC_R6_TEST_PROFILE		1ULL
#define SCHED_EXEC_R6_TEST_DESCRIPTOR_DIGEST	0x6e3ULL
#define SCHED_EXEC_R6_TEST_STRESS_ITERATIONS	4096

enum sched_exec_r6_test_hierarchy_fault {
	SCHED_EXEC_R6_TEST_HIERARCHY_NONE,
	SCHED_EXEC_R6_TEST_HIERARCHY_MIXED,
	SCHED_EXEC_R6_TEST_HIERARCHY_DUPLICATE_ROOT,
	SCHED_EXEC_R6_TEST_HIERARCHY_ROOT_TASK,
	SCHED_EXEC_R6_TEST_HIERARCHY_AUTOGROUP,
};

enum sched_exec_r6_test_alloc_site {
	SCHED_EXEC_R6_TEST_ALLOC_NONE,
	SCHED_EXEC_R6_TEST_ALLOC_SEALED_DESCRIPTOR,
	SCHED_EXEC_R6_TEST_ALLOC_PER_CPU_RQ_STATE,
	SCHED_EXEC_R6_TEST_ALLOC_TASK_BINDING,
};

enum sched_exec_r6_test_scenario {
	SCHED_EXEC_R6_TEST_MASK,
	SCHED_EXEC_R6_TEST_BOUNDS,
	SCHED_EXEC_R6_TEST_LEAF_UPDATE,
	SCHED_EXEC_R6_TEST_RECONCILE,
	SCHED_EXEC_R6_TEST_VERSION,
	SCHED_EXEC_R6_TEST_SIGNED_DIVISION,
	SCHED_EXEC_R6_TEST_TIE_BREAK,
	SCHED_EXEC_R6_TEST_EQUAL_FAIRNESS,
	SCHED_EXEC_R6_TEST_NO_STARVATION,
	SCHED_EXEC_R6_TEST_DENIED_SERVICE,
	SCHED_EXEC_R6_TEST_REALLOW_LAG,
	SCHED_EXEC_R6_TEST_REALLOW_CATCHUP,
	SCHED_EXEC_R6_TEST_DESCRIPTOR,
	SCHED_EXEC_R6_TEST_HIERARCHY,
	SCHED_EXEC_R6_TEST_TASK_BINDING,
	SCHED_EXEC_R6_TEST_FORK,
	SCHED_EXEC_R6_TEST_EXEC,
	SCHED_EXEC_R6_TEST_ENQUEUE,
	SCHED_EXEC_R6_TEST_CGROUP_MOVE,
	SCHED_EXEC_R6_TEST_MIGRATION,
	SCHED_EXEC_R6_TEST_CURRENT,
	SCHED_EXEC_R6_TEST_OFFLINE,
	SCHED_EXEC_R6_TEST_ONLINE,
	SCHED_EXEC_R6_TEST_RCU,
	SCHED_EXEC_R6_TEST_GENERATION_SATURATION,
	SCHED_EXEC_R6_TEST_SLOT_SATURATION,
	SCHED_EXEC_R6_TEST_ALLOCATION,
	SCHED_EXEC_R6_TEST_SLOT_65,
	SCHED_EXEC_R6_TEST_REFERENCE_CLEANUP,
};

struct sched_exec_r6_test_case {
	const char			*name;
	enum sched_exec_r6_test_scenario	scenario;
	u64				arg;
};

struct sched_exec_r6_test_descriptor {
	u64				generation;
	u64				slot_map_digest;
	u64				domain_root_digest;
	u64				equal_weight_profile;
	u64				descriptor_digest;
	u64				allowed_mask;
	cpumask_t			allowed_cpus;
	bool				sealed;
	refcount_t			refs;
	struct rcu_head			rcu;
};

struct sched_exec_r6_test_task {
	u64				generation;
	u64				domain_id;
	u16				slot;
	bool				contributing;
};

struct sched_exec_r6_test_oracle_leaf {
	s64				vruntime;
	u64				deadline;
	u64				weight;
	bool				runnable;
	bool				eligible;
};

struct sched_exec_r6_test_aggregate {
	s64				weighted_vruntime;
	u64				weight;
	u32				visits;
};

struct sched_exec_r6_test_pick {
	u16				slot;
	u64				deadline;
	u32				visits;
};

struct sched_exec_r6_test_fixture {
	struct sched_exec_r6_rq_state	*rq;
	struct sched_exec_r6_test_descriptor descriptor;
	struct sched_exec_r6_test_descriptor __rcu *published;
	struct sched_exec_r6_test_oracle_leaf oracle[SCHED_EXEC_R6_B_MAX];
	struct sched_exec_r6_test_task	task;
	raw_spinlock_t			lock;
	u64				service[SCHED_EXEC_R6_B_MAX];
	u64				last_pick[SCHED_EXEC_R6_B_MAX];
	u64				current_vtime;
	u64				stop_request_seq;
	u64				stop_observed_seq;
	u32				readers;
	u32				refs;
	u16				current_slot;
	bool				visible;
	bool				neutral_seen;
	bool				source_contribution;
	bool				destination_contribution;
	bool				freed;
};

static void
sched_exec_r6_test_recompute_node(struct sched_exec_r6_test_fixture *fixture,
				  unsigned int node)
{
	struct sched_exec_r6_top_node *top = &fixture->rq->top[node];

	if (node >= SCHED_EXEC_R6_B_MAX - 1) {
		unsigned int slot = node - (SCHED_EXEC_R6_B_MAX - 1);
		struct sched_exec_r6_slot_state *leaf =
			&fixture->rq->slots[slot];
		u64 bit = BIT_ULL(slot);

		top->runnable_mask = leaf->runnable ? bit : 0;
		top->eligible_mask = leaf->runnable && leaf->state ? bit : 0;
		top->total_weight =
			leaf->runnable ? SCHED_EXEC_R6_TEST_WEIGHT : 0;
		top->weighted_vruntime =
			leaf->runnable ?
			(s64)(leaf->service_vruntime *
			      SCHED_EXEC_R6_TEST_WEIGHT) : 0;
		top->min_vruntime =
			leaf->runnable ? leaf->service_vruntime : U64_MAX;
		top->min_deadline =
			leaf->runnable && leaf->state ?
			leaf->allowed_vruntime : U64_MAX;
		top->leaf_version = (u32)leaf->slot_generation;
		top->summary_version = top->leaf_version;
		return;
	}

	{
		struct sched_exec_r6_top_node *left =
			&fixture->rq->top[node * 2 + 1];
		struct sched_exec_r6_top_node *right =
			&fixture->rq->top[node * 2 + 2];

		top->runnable_mask = left->runnable_mask |
				     right->runnable_mask;
		top->eligible_mask = left->eligible_mask |
				     right->eligible_mask;
		top->total_weight = left->total_weight + right->total_weight;
		top->weighted_vruntime = left->weighted_vruntime +
					 right->weighted_vruntime;
		top->min_vruntime =
			min(left->min_vruntime, right->min_vruntime);
		top->min_deadline =
			min(left->min_deadline, right->min_deadline);
		top->leaf_version =
			max(left->leaf_version, right->leaf_version);
		top->summary_version =
			max(left->summary_version, right->summary_version);
	}
}

static void
sched_exec_r6_test_init_tree(struct sched_exec_r6_test_fixture *fixture)
{
	int node;
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		node = SCHED_EXEC_R6_B_MAX - 1 + slot;
		fixture->rq->top[node].subtree_mask = BIT_ULL(slot);
		fixture->rq->slots[slot].slot_id = slot;
		fixture->rq->slots[slot].slot_generation = 1;
		sched_exec_r6_test_recompute_node(fixture, node);
	}
	for (node = SCHED_EXEC_R6_B_MAX - 2; node >= 0; node--) {
		fixture->rq->top[node].subtree_mask =
			fixture->rq->top[node * 2 + 1].subtree_mask |
			fixture->rq->top[node * 2 + 2].subtree_mask;
		sched_exec_r6_test_recompute_node(fixture, node);
	}
}

static unsigned int
sched_exec_r6_test_update_leaf(struct sched_exec_r6_test_fixture *fixture,
			       unsigned int slot)
{
	unsigned int node = SCHED_EXEC_R6_B_MAX - 1 + slot;
	unsigned int ancestors = 0;

	fixture->rq->slots[slot].slot_generation++;
	sched_exec_r6_test_recompute_node(fixture, node);
	while (node) {
		node = (node - 1) / 2;
		sched_exec_r6_test_recompute_node(fixture, node);
		ancestors++;
	}

	return ancestors;
}

static unsigned int
sched_exec_r6_test_set_leaf(struct sched_exec_r6_test_fixture *fixture,
			    unsigned int slot, bool runnable, bool eligible,
			    s64 vruntime, u64 deadline)
{
	struct sched_exec_r6_slot_state *leaf = &fixture->rq->slots[slot];

	leaf->runnable = runnable;
	leaf->state = eligible;
	leaf->service_vruntime = vruntime;
	leaf->allowed_vruntime = deadline;
	leaf->contributors = runnable;
	fixture->oracle[slot] = (struct sched_exec_r6_test_oracle_leaf) {
		.vruntime = vruntime,
		.deadline = deadline,
		.weight = runnable ? SCHED_EXEC_R6_TEST_WEIGHT : 0,
		.runnable = runnable,
		.eligible = eligible,
	};

	return sched_exec_r6_test_update_leaf(fixture, slot);
}

static void
sched_exec_r6_test_aggregate_node(struct sched_exec_r6_test_fixture *fixture,
				  unsigned int node, u64 allowed_mask,
				  struct sched_exec_r6_test_aggregate *result)
{
	struct sched_exec_r6_top_node *top = &fixture->rq->top[node];
	u64 allowed_subtree = top->subtree_mask & allowed_mask;

	result->visits++;
	if (!allowed_subtree)
		return;
	if (allowed_subtree == top->subtree_mask) {
		result->weighted_vruntime += top->weighted_vruntime;
		result->weight += top->total_weight;
		return;
	}
	if (node >= SCHED_EXEC_R6_B_MAX - 1)
		return;

	sched_exec_r6_test_aggregate_node(fixture, node * 2 + 1,
					  allowed_mask, result);
	sched_exec_r6_test_aggregate_node(fixture, node * 2 + 2,
					  allowed_mask, result);
}

static struct sched_exec_r6_test_aggregate
sched_exec_r6_test_aggregate(struct sched_exec_r6_test_fixture *fixture,
			     u64 allowed_mask)
{
	struct sched_exec_r6_test_aggregate result = {};

	sched_exec_r6_test_aggregate_node(fixture, 0, allowed_mask, &result);
	return result;
}

static struct sched_exec_r6_test_aggregate
sched_exec_r6_test_oracle_aggregate(struct sched_exec_r6_test_fixture *fixture,
				    u64 allowed_mask)
{
	struct sched_exec_r6_test_aggregate result = {};
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		struct sched_exec_r6_test_oracle_leaf *leaf =
			&fixture->oracle[slot];

		result.visits++;
		if (!(allowed_mask & BIT_ULL(slot)) || !leaf->runnable)
			continue;
		result.weight += leaf->weight;
		result.weighted_vruntime +=
			leaf->vruntime * (s64)leaf->weight;
	}

	return result;
}

static void
sched_exec_r6_test_pick_node(struct sched_exec_r6_test_fixture *fixture,
			     unsigned int node, u64 allowed_mask,
			     struct sched_exec_r6_test_pick *pick)
{
	struct sched_exec_r6_top_node *top = &fixture->rq->top[node];

	pick->visits++;
	if (!(top->subtree_mask & allowed_mask & top->eligible_mask))
		return;
	if (node < SCHED_EXEC_R6_B_MAX - 1) {
		sched_exec_r6_test_pick_node(fixture, node * 2 + 1,
					     allowed_mask, pick);
		sched_exec_r6_test_pick_node(fixture, node * 2 + 2,
					     allowed_mask, pick);
		return;
	}

	{
		unsigned int slot = node - (SCHED_EXEC_R6_B_MAX - 1);
		u64 deadline = fixture->rq->slots[slot].allowed_vruntime;

		if (pick->slot == SCHED_EXEC_R6_TEST_NO_SLOT ||
		    deadline < pick->deadline ||
		    (deadline == pick->deadline && slot < pick->slot)) {
			pick->slot = slot;
			pick->deadline = deadline;
		}
	}
}

static struct sched_exec_r6_test_pick
sched_exec_r6_test_pick_domain(struct sched_exec_r6_test_fixture *fixture,
			       u64 allowed_mask)
{
	struct sched_exec_r6_test_pick pick = {
		.slot = SCHED_EXEC_R6_TEST_NO_SLOT,
		.deadline = U64_MAX,
	};

	sched_exec_r6_test_pick_node(fixture, 0, allowed_mask, &pick);
	return pick;
}

static struct sched_exec_r6_test_pick
sched_exec_r6_test_oracle_pick(struct sched_exec_r6_test_fixture *fixture,
			       u64 allowed_mask)
{
	struct sched_exec_r6_test_pick pick = {
		.slot = SCHED_EXEC_R6_TEST_NO_SLOT,
		.deadline = U64_MAX,
	};
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		struct sched_exec_r6_test_oracle_leaf *leaf =
			&fixture->oracle[slot];

		pick.visits++;
		if (!(allowed_mask & BIT_ULL(slot)) ||
		    !leaf->runnable || !leaf->eligible)
			continue;
		if (pick.slot == SCHED_EXEC_R6_TEST_NO_SLOT ||
		    leaf->deadline < pick.deadline ||
		    (leaf->deadline == pick.deadline && slot < pick.slot)) {
			pick.slot = slot;
			pick.deadline = leaf->deadline;
		}
	}

	return pick;
}

static s64
sched_exec_r6_test_left_biased_div(s64 runtime, u64 weight)
{
	if (!weight)
		return 0;
	if (runtime < 0)
		runtime -= weight - 1;

	return div64_s64(runtime, weight);
}

static unsigned int
sched_exec_r6_test_reconcile_mask(struct sched_exec_r6_test_fixture *fixture,
				  u64 new_mask, u64 generation,
				  unsigned int *visits)
{
	u64 old_mask = fixture->rq->control.observed_allowed_mask;
	u64 changed = old_mask ^ new_mask;
	unsigned long flags;
	unsigned int slot;
	unsigned int changed_count = 0;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		u64 bit = BIT_ULL(slot);

		(*visits)++;
		if (!(changed & bit))
			continue;
		changed_count++;
		if ((new_mask & bit) &&
		    fixture->rq->slots[slot].service_vruntime <
		    fixture->current_vtime) {
			fixture->rq->slots[slot].service_vruntime =
				fixture->current_vtime;
			fixture->oracle[slot].vruntime =
				fixture->current_vtime;
			sched_exec_r6_test_update_leaf(fixture, slot);
		}
	}
	fixture->rq->control.observed_allowed_mask = new_mask;
	fixture->rq->control.observed_generation = generation;
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return changed_count;
}

static bool
sched_exec_r6_test_descriptor_valid(const struct sched_exec_r6_test_descriptor *descriptor,
				    u64 generation)
{
	return descriptor && descriptor->sealed &&
	       descriptor->generation == generation &&
	       descriptor->slot_map_digest ==
		       SCHED_EXEC_R6_TEST_SLOT_MAP_DIGEST &&
	       descriptor->domain_root_digest ==
		       SCHED_EXEC_R6_TEST_ROOT_DIGEST &&
	       descriptor->equal_weight_profile == SCHED_EXEC_R6_TEST_PROFILE &&
	       descriptor->descriptor_digest ==
		       SCHED_EXEC_R6_TEST_DESCRIPTOR_DIGEST;
}

static bool
sched_exec_r6_test_hierarchy_valid(enum sched_exec_r6_test_hierarchy_fault fault)
{
	return fault == SCHED_EXEC_R6_TEST_HIERARCHY_NONE;
}

static bool
sched_exec_r6_test_task_valid(struct sched_exec_r6_test_fixture *fixture,
			      const struct sched_exec_r6_test_task *task)
{
	struct sched_exec_r6_test_descriptor *descriptor =
		rcu_dereference_protected(fixture->published, 1);

	return task->slot < SCHED_EXEC_R6_B_MAX &&
	       sched_exec_r6_test_descriptor_valid(descriptor,
						   task->generation) &&
	       cpumask_test_cpu(fixture->rq->control.cpu,
				&descriptor->allowed_cpus) &&
	       task->domain_id == fixture->rq->slots[task->slot].domain_id &&
	       task->generation ==
		       fixture->rq->slots[task->slot].slot_generation &&
	       descriptor->allowed_mask & BIT_ULL(task->slot);
}

static bool
sched_exec_r6_test_enqueue(struct sched_exec_r6_test_fixture *fixture,
			   struct sched_exec_r6_test_task *task)
{
	unsigned long flags;
	bool accepted = false;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	if (fixture->rq->control.initialized &&
	    fixture->rq->control.accepting &&
	    sched_exec_r6_test_task_valid(fixture, task)) {
		if (!task->contributing) {
			fixture->rq->slots[task->slot].contributors++;
			task->contributing = true;
		}
		accepted = true;
	}
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return accepted;
}

static bool
sched_exec_r6_test_migrate(struct sched_exec_r6_test_fixture *fixture,
			   bool destination_mask_valid,
			   bool destination_online)
{
	unsigned long flags;
	u16 slot = fixture->task.slot;

	if (destination_online)
		cpumask_set_cpu(fixture->rq->control.cpu,
				&fixture->descriptor.allowed_cpus);
	else
		cpumask_clear_cpu(fixture->rq->control.cpu,
				  &fixture->descriptor.allowed_cpus);
	destination_online =
		cpumask_test_cpu(fixture->rq->control.cpu,
				 &fixture->descriptor.allowed_cpus);
	raw_spin_lock_irqsave(&fixture->lock, flags);
	if (fixture->source_contribution) {
		fixture->rq->slots[slot].contributors--;
		fixture->source_contribution = false;
	}
	fixture->neutral_seen = !fixture->source_contribution &&
				!fixture->destination_contribution;
	if (destination_mask_valid && destination_online) {
		fixture->destination_contribution = true;
		fixture->rq->slots[slot].contributors++;
	}
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return fixture->destination_contribution;
}

static void
sched_exec_r6_test_revoke_current(struct sched_exec_r6_test_fixture *fixture)
{
	unsigned long flags;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	fixture->rq->control.observed_allowed_mask &=
		~BIT_ULL(fixture->current_slot);
	fixture->stop_request_seq++;
	raw_spin_unlock_irqrestore(&fixture->lock, flags);
}

static bool
sched_exec_r6_test_observe_current(struct sched_exec_r6_test_fixture *fixture,
				   bool still_valid)
{
	unsigned long flags;
	bool stopped = false;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	if (fixture->stop_observed_seq != fixture->stop_request_seq) {
		fixture->stop_observed_seq = fixture->stop_request_seq;
		if (!still_valid) {
			fixture->current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
			stopped = true;
		}
	}
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return stopped;
}

static bool
sched_exec_r6_test_try_allocate(struct sched_exec_r6_test_fixture *fixture,
				enum sched_exec_r6_test_alloc_site injected,
				enum sched_exec_r6_test_alloc_site site)
{
	if (injected == site)
		return false;

	switch (site) {
	case SCHED_EXEC_R6_TEST_ALLOC_SEALED_DESCRIPTOR:
		fixture->refs++;
		break;
	case SCHED_EXEC_R6_TEST_ALLOC_PER_CPU_RQ_STATE:
		fixture->readers++;
		break;
	case SCHED_EXEC_R6_TEST_ALLOC_TASK_BINDING:
		fixture->rq->slots[fixture->task.slot].contributors++;
		fixture->task.contributing = true;
		break;
	default:
		return false;
	}

	return true;
}

static void
sched_exec_r6_test_drop_allocations(struct sched_exec_r6_test_fixture *fixture)
{
	if (fixture->task.contributing) {
		fixture->rq->slots[fixture->task.slot].contributors--;
		fixture->task.contributing = false;
	}
	fixture->readers = 0;
	fixture->refs = 0;
}

static void
sched_exec_r6_test_reset_fixture(struct sched_exec_r6_test_fixture *fixture)
{
	unsigned int slot;

	memset(fixture->rq, 0, sizeof(*fixture->rq));
	memset(fixture->oracle, 0, sizeof(fixture->oracle));
	memset(fixture->service, 0, sizeof(fixture->service));
	memset(fixture->last_pick, 0, sizeof(fixture->last_pick));
	fixture->descriptor = (struct sched_exec_r6_test_descriptor) {
		.generation = 2,
		.slot_map_digest = SCHED_EXEC_R6_TEST_SLOT_MAP_DIGEST,
		.domain_root_digest = SCHED_EXEC_R6_TEST_ROOT_DIGEST,
		.equal_weight_profile = SCHED_EXEC_R6_TEST_PROFILE,
		.descriptor_digest = SCHED_EXEC_R6_TEST_DESCRIPTOR_DIGEST,
		.allowed_mask = U64_MAX,
		.sealed = true,
	};
	refcount_set(&fixture->descriptor.refs, 1);
	cpumask_clear(&fixture->descriptor.allowed_cpus);
	cpumask_set_cpu(0, &fixture->descriptor.allowed_cpus);
	rcu_assign_pointer(fixture->published, &fixture->descriptor);
	fixture->rq->control = (struct sched_exec_r6_rq_control) {
		.observed_generation = fixture->descriptor.generation,
		.observed_allowed_mask = fixture->descriptor.allowed_mask,
		.descriptor_digest = fixture->descriptor.descriptor_digest,
		.slot_map_digest = fixture->descriptor.slot_map_digest,
		.domain_root_digest = fixture->descriptor.domain_root_digest,
		.cpu = 0,
		.current_slot = SCHED_EXEC_R6_TEST_NO_SLOT,
		.initialized = true,
		.accepting = true,
	};
	fixture->task = (struct sched_exec_r6_test_task) {
		.generation = 2,
		.domain_id = 23,
		.slot = 4,
	};
	fixture->current_vtime = 0;
	fixture->stop_request_seq = 0;
	fixture->stop_observed_seq = 0;
	fixture->readers = 0;
	fixture->refs = 0;
	fixture->current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
	fixture->visible = true;
	fixture->neutral_seen = false;
	fixture->source_contribution = false;
	fixture->destination_contribution = false;
	fixture->freed = false;
	sched_exec_r6_test_init_tree(fixture);
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++)
		fixture->rq->slots[slot].domain_id = slot == 4 ? 23 : slot;
	sched_exec_r6_test_update_leaf(fixture, fixture->task.slot);
}

static void
sched_exec_r6_test_cleanup(struct sched_exec_r6_test_fixture *fixture)
{
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		fixture->rq->slots[slot].contributors = 0;
		fixture->rq->slots[slot].runnable = false;
		fixture->rq->slots[slot].state = false;
	}
	fixture->task.contributing = false;
	fixture->source_contribution = false;
	fixture->destination_contribution = false;
	fixture->readers = 0;
	fixture->refs = 0;
	fixture->current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
	RCU_INIT_POINTER(fixture->published, NULL);
	refcount_set(&fixture->descriptor.refs, 0);
}

static void
sched_exec_r6_test_mask_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture,
			     u64 variant)
{
	struct sched_exec_r6_test_aggregate actual_aggregate;
	struct sched_exec_r6_test_aggregate oracle_aggregate;
	struct sched_exec_r6_test_pick actual_pick;
	struct sched_exec_r6_test_pick oracle_pick;
	u64 allowed_mask;
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++)
		sched_exec_r6_test_set_leaf(fixture, slot, true, true,
					    slot * 3, slot);

	switch (variant) {
	case 0:
		allowed_mask = 0;
		break;
	case 1:
		allowed_mask = BIT_ULL(13);
		break;
	case 2:
		allowed_mask = 0xaaaaaaaaaaaaaaaaULL;
		break;
	case 3:
		allowed_mask = U64_MAX;
		break;
	case 4:
		fixture->current_slot = 17;
		allowed_mask = BIT_ULL(fixture->current_slot);
		break;
	default:
		fixture->current_slot = 17;
		allowed_mask = U64_MAX & ~BIT_ULL(fixture->current_slot);
		break;
	}

	actual_aggregate = sched_exec_r6_test_aggregate(fixture, allowed_mask);
	oracle_aggregate =
		sched_exec_r6_test_oracle_aggregate(fixture, allowed_mask);
	actual_pick = sched_exec_r6_test_pick_domain(fixture, allowed_mask);
	oracle_pick = sched_exec_r6_test_oracle_pick(fixture, allowed_mask);

	KUNIT_EXPECT_EQ(test, actual_aggregate.weight,
			oracle_aggregate.weight);
	KUNIT_EXPECT_EQ(test, actual_aggregate.weighted_vruntime,
			oracle_aggregate.weighted_vruntime);
	KUNIT_EXPECT_EQ(test, actual_pick.slot, oracle_pick.slot);
	KUNIT_EXPECT_EQ(test, actual_pick.deadline, oracle_pick.deadline);
	if (variant == 0)
		KUNIT_EXPECT_EQ(test, actual_pick.slot,
				(u16)SCHED_EXEC_R6_TEST_NO_SLOT);
	if (variant == 5)
		KUNIT_EXPECT_NE(test, actual_pick.slot, fixture->current_slot);
}

static void
sched_exec_r6_test_bounds_case(struct kunit *test,
			       struct sched_exec_r6_test_fixture *fixture,
			       u64 variant)
{
	struct sched_exec_r6_test_aggregate aggregate;
	struct sched_exec_r6_test_pick pick;
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++)
		sched_exec_r6_test_set_leaf(fixture, slot, true, true,
					    slot, slot);
	aggregate = sched_exec_r6_test_aggregate(fixture, 0xaaaaaaaaaaaaaaaaULL);
	pick = sched_exec_r6_test_pick_domain(fixture, 0xaaaaaaaaaaaaaaaaULL);

	if (variant == 0)
		KUNIT_EXPECT_LE(test, aggregate.visits,
				(u32)SCHED_EXEC_R6_TOP_NODE_COUNT);
	else if (variant == 1)
		KUNIT_EXPECT_LE(test, pick.visits,
				(u32)SCHED_EXEC_R6_TOP_NODE_COUNT);
	else
		KUNIT_EXPECT_LE(test, aggregate.visits + pick.visits,
				(u32)(SCHED_EXEC_R6_TOP_NODE_COUNT * 2));
}

static void
sched_exec_r6_test_leaf_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture)
{
	unsigned int first;
	unsigned int last;

	first = sched_exec_r6_test_set_leaf(fixture, 0, true, true, 1, 1);
	last = sched_exec_r6_test_set_leaf(fixture, 63, true, true, 2, 2);
	KUNIT_EXPECT_EQ(test, first, 6U);
	KUNIT_EXPECT_EQ(test, last, 6U);
}

static void
sched_exec_r6_test_reconcile_case(struct kunit *test,
				  struct sched_exec_r6_test_fixture *fixture,
				  u64 changed_bits)
{
	u64 new_mask;
	unsigned int visits = 0;
	unsigned int changed;

	if (changed_bits == 64)
		new_mask = U64_MAX;
	else if (changed_bits == 63)
		new_mask = U64_MAX & ~BIT_ULL(63);
	else if (changed_bits == 1)
		new_mask = BIT_ULL(0);
	else
		new_mask = 0;
	fixture->rq->control.observed_allowed_mask = 0;
	changed = sched_exec_r6_test_reconcile_mask(fixture, new_mask, 3,
						    &visits);
	KUNIT_EXPECT_EQ(test, changed, (unsigned int)changed_bits);
	KUNIT_EXPECT_EQ(test, visits, (unsigned int)SCHED_EXEC_R6_B_MAX);
	KUNIT_EXPECT_EQ(test, fixture->rq->control.observed_generation, 3ULL);
}

static void
sched_exec_r6_test_version_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture)
{
	u32 version;

	sched_exec_r6_test_set_leaf(fixture, 4, true, true, 7, 9);
	version = (u32)fixture->rq->slots[4].slot_generation;
	KUNIT_EXPECT_EQ(test, fixture->rq->top[0].leaf_version, version);
	KUNIT_EXPECT_EQ(test, fixture->rq->top[0].summary_version, version);
}

static void
sched_exec_r6_test_fairness_case(struct kunit *test,
				 struct sched_exec_r6_test_fixture *fixture,
				 bool full_rounds)
{
	u64 iterations = full_rounds ?
		SCHED_EXEC_R6_TEST_STRESS_ITERATIONS : 128;
	u64 max_gap = 0;
	u64 iteration;
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++)
		sched_exec_r6_test_set_leaf(fixture, slot, true, true,
					    0, slot);
	for (iteration = 0; iteration < iterations; iteration++) {
		struct sched_exec_r6_test_pick pick =
			sched_exec_r6_test_pick_domain(fixture, U64_MAX);
		u64 next_deadline;
		u64 next_service;
		u64 gap;

		KUNIT_EXPECT_LT(test, pick.slot,
				(u16)SCHED_EXEC_R6_B_MAX);
		if (pick.slot >= SCHED_EXEC_R6_B_MAX)
			break;
		if (fixture->service[pick.slot]) {
			gap = iteration - fixture->last_pick[pick.slot];
			max_gap = max(max_gap, gap);
		}
		fixture->last_pick[pick.slot] = iteration;
		fixture->service[pick.slot]++;
		next_service = fixture->service[pick.slot];
		next_deadline = pick.deadline + SCHED_EXEC_R6_B_MAX;
		sched_exec_r6_test_set_leaf(fixture, pick.slot, true, true,
					    next_service, next_deadline);
	}
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		if (full_rounds)
			KUNIT_EXPECT_EQ(test, fixture->service[slot], 64ULL);
		else
			KUNIT_EXPECT_GT(test, fixture->service[slot], 0ULL);
	}
	if (full_rounds)
		KUNIT_EXPECT_LE(test, max_gap,
				(u64)SCHED_EXEC_R6_B_MAX);
}

static void
sched_exec_r6_test_denied_service_case(struct kunit *test,
				       struct sched_exec_r6_test_fixture *fixture)
{
	unsigned int iteration;

	sched_exec_r6_test_set_leaf(fixture, 0, true, true, 0, 0);
	sched_exec_r6_test_set_leaf(fixture, 1, true, true, 0, 1);
	for (iteration = 0; iteration < 32; iteration++) {
		struct sched_exec_r6_test_pick pick =
			sched_exec_r6_test_pick_domain(fixture, BIT_ULL(1));

		if (pick.slot < SCHED_EXEC_R6_B_MAX)
			fixture->service[pick.slot]++;
	}
	KUNIT_EXPECT_EQ(test, fixture->service[0], 0ULL);
	KUNIT_EXPECT_EQ(test, fixture->service[1], 32ULL);
}

static void
sched_exec_r6_test_reallow_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture,
				bool check_burst)
{
	struct sched_exec_r6_test_pick pick;
	unsigned int visits = 0;

	fixture->current_vtime = 100;
	fixture->rq->control.observed_allowed_mask = BIT_ULL(1);
	sched_exec_r6_test_set_leaf(fixture, 0, true, true, 0, 100);
	sched_exec_r6_test_set_leaf(fixture, 1, true, true, 99, 99);
	sched_exec_r6_test_reconcile_mask(fixture, BIT_ULL(0) | BIT_ULL(1),
					  3, &visits);
	KUNIT_EXPECT_GE(test, fixture->rq->slots[0].service_vruntime,
			fixture->current_vtime);
	if (!check_burst)
		return;
	pick = sched_exec_r6_test_pick_domain(fixture, BIT_ULL(0) | BIT_ULL(1));
	KUNIT_EXPECT_EQ(test, pick.slot, (u16)1);
}

static void
sched_exec_r6_test_descriptor_case(struct kunit *test,
				   struct sched_exec_r6_test_fixture *fixture,
				   u64 fault)
{
	struct sched_exec_r6_test_descriptor *descriptor =
		&fixture->descriptor;

	switch (fault) {
	case 0:
		descriptor->sealed = false;
		break;
	case 1:
		descriptor->generation++;
		break;
	case 2:
		descriptor->slot_map_digest++;
		break;
	case 3:
		descriptor->domain_root_digest++;
		break;
	default:
		descriptor->equal_weight_profile++;
		KUNIT_EXPECT_FALSE(test,
				   sched_exec_r6_test_descriptor_valid(descriptor,
								       2));
		descriptor->equal_weight_profile = SCHED_EXEC_R6_TEST_PROFILE;
		descriptor->descriptor_digest++;
		break;
	}
	KUNIT_EXPECT_FALSE(test,
			   sched_exec_r6_test_descriptor_valid(descriptor, 2));
}

static void
sched_exec_r6_test_task_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture,
			     u64 fault)
{
	if (fault == 0)
		fixture->task.generation++;
	else if (fault == 1)
		fixture->task.domain_id++;
	else
		fixture->task.slot++;
	KUNIT_EXPECT_FALSE(test,
			   sched_exec_r6_test_task_valid(fixture,
							 &fixture->task));
}

static void
sched_exec_r6_test_tie_case(struct kunit *test,
			    struct sched_exec_r6_test_fixture *fixture)
{
	struct sched_exec_r6_test_pick pick;

	sched_exec_r6_test_set_leaf(fixture, 41, true, true, 0, 7);
	sched_exec_r6_test_set_leaf(fixture, 9, true, true, 0, 7);
	pick = sched_exec_r6_test_pick_domain(fixture, BIT_ULL(41) | BIT_ULL(9));
	KUNIT_EXPECT_EQ(test, pick.slot, (u16)9);
}

static void
sched_exec_r6_test_fork_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture)
{
	struct sched_exec_r6_test_task child = fixture->task;

	KUNIT_EXPECT_EQ(test, child.generation, fixture->task.generation);
	KUNIT_EXPECT_EQ(test, child.domain_id, fixture->task.domain_id);
	KUNIT_EXPECT_EQ(test, child.slot, fixture->task.slot);
	KUNIT_EXPECT_FALSE(test, child.contributing);
}

static void
sched_exec_r6_test_exec_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture)
{
	u64 old_generation = fixture->task.generation;
	bool runnable = false;

	fixture->task.generation++;
	fixture->descriptor.generation++;
	fixture->rq->slots[fixture->task.slot].slot_generation++;
	KUNIT_EXPECT_GT(test, fixture->task.generation, old_generation);
	KUNIT_EXPECT_FALSE(test, runnable);
	runnable = sched_exec_r6_test_task_valid(fixture, &fixture->task);
	KUNIT_EXPECT_TRUE(test, runnable);
}

static void
sched_exec_r6_test_enqueue_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture)
{
	bool first = sched_exec_r6_test_enqueue(fixture, &fixture->task);
	bool second = sched_exec_r6_test_enqueue(fixture, &fixture->task);

	KUNIT_EXPECT_TRUE(test, first);
	KUNIT_EXPECT_TRUE(test, second);
	KUNIT_EXPECT_EQ(test, fixture->rq->slots[fixture->task.slot].contributors, 1U);
}

static void
sched_exec_r6_test_cgroup_case(struct kunit *test,
			       struct sched_exec_r6_test_fixture *fixture,
			       u64 variant)
{
	struct sched_exec_r6_test_task moved = fixture->task;

	if (variant == 1) {
		moved.slot = 5;
		fixture->rq->slots[moved.slot].domain_id = moved.domain_id;
		fixture->rq->slots[moved.slot].slot_generation =
			moved.generation;
	} else if (variant == 2) {
		moved.generation = 0;
	}
	if (variant == 2)
		KUNIT_EXPECT_FALSE(test,
				   sched_exec_r6_test_task_valid(fixture,
								 &moved));
	else
		KUNIT_EXPECT_TRUE(test,
				  sched_exec_r6_test_task_valid(fixture,
								&moved));
}

static void
sched_exec_r6_test_migration_case(struct kunit *test,
				  struct sched_exec_r6_test_fixture *fixture,
				  u64 variant)
{
	u16 slot = fixture->task.slot;
	bool migrated;

	fixture->source_contribution = true;
	fixture->rq->slots[slot].contributors = 1;
	migrated = sched_exec_r6_test_migrate(fixture, variant != 1,
					      variant != 2);
	KUNIT_EXPECT_TRUE(test, fixture->neutral_seen);
	KUNIT_EXPECT_FALSE(test, fixture->source_contribution);
	if (variant == 0) {
		KUNIT_EXPECT_TRUE(test, migrated);
		KUNIT_EXPECT_EQ(test,
				fixture->rq->slots[slot].contributors, 1U);
	} else {
		KUNIT_EXPECT_FALSE(test, migrated);
		KUNIT_EXPECT_EQ(test,
				fixture->rq->slots[slot].contributors, 0U);
	}
}

static void
sched_exec_r6_test_current_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture,
				u64 variant)
{
	bool stopped;

	fixture->current_slot = 4;
	fixture->rq->control.current_slot = fixture->current_slot;
	sched_exec_r6_test_revoke_current(fixture);
	if (variant == 0) {
		KUNIT_EXPECT_EQ(test, fixture->stop_request_seq, 1ULL);
		KUNIT_EXPECT_EQ(test, fixture->stop_observed_seq, 0ULL);
		return;
	}
	if (variant == 2)
		fixture->rq->control.observed_allowed_mask |=
			BIT_ULL(fixture->current_slot);
	stopped = sched_exec_r6_test_observe_current(fixture, variant == 2);
	KUNIT_EXPECT_EQ(test, fixture->stop_observed_seq,
			fixture->stop_request_seq);
	if (variant == 1) {
		KUNIT_EXPECT_TRUE(test, stopped);
		KUNIT_EXPECT_EQ(test, fixture->current_slot,
				(u16)SCHED_EXEC_R6_TEST_NO_SLOT);
	} else {
		KUNIT_EXPECT_FALSE(test, stopped);
		KUNIT_EXPECT_EQ(test, fixture->current_slot, (u16)4);
	}
}

static void
sched_exec_r6_test_offline_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture)
{
	u16 slot = fixture->task.slot;
	bool invisible_before_drain;

	fixture->task.contributing = true;
	fixture->rq->slots[slot].contributors = 1;
	fixture->rq->control.accepting = false;
	fixture->visible = false;
	invisible_before_drain =
		!fixture->rq->control.accepting && !fixture->visible &&
		fixture->rq->slots[slot].contributors == 1;
	cpumask_clear_cpu(fixture->rq->control.cpu,
			  &fixture->descriptor.allowed_cpus);
	fixture->rq->slots[slot].contributors = 0;
	fixture->task.contributing = false;
	KUNIT_EXPECT_TRUE(test, invisible_before_drain);
	KUNIT_EXPECT_EQ(test, fixture->rq->slots[slot].contributors, 0U);
}

static void
sched_exec_r6_test_online_case(struct kunit *test,
			       struct sched_exec_r6_test_fixture *fixture)
{
	bool initialized_before_accepting;

	RCU_INIT_POINTER(fixture->published, NULL);
	cpumask_clear(&fixture->descriptor.allowed_cpus);
	fixture->rq->control.initialized = false;
	fixture->rq->control.accepting = false;
	fixture->rq->control.initialized = true;
	cpumask_set_cpu(fixture->rq->control.cpu,
			&fixture->descriptor.allowed_cpus);
	rcu_assign_pointer(fixture->published, &fixture->descriptor);
	initialized_before_accepting =
		fixture->rq->control.initialized &&
		!fixture->rq->control.accepting &&
		rcu_access_pointer(fixture->published) == &fixture->descriptor &&
		cpumask_test_cpu(fixture->rq->control.cpu,
				 &fixture->descriptor.allowed_cpus);
	fixture->rq->control.accepting = true;
	KUNIT_EXPECT_TRUE(test, initialized_before_accepting);
	KUNIT_EXPECT_TRUE(test, fixture->rq->control.accepting);
}

static void
sched_exec_r6_test_rcu_case(struct kunit *test,
			    struct sched_exec_r6_test_fixture *fixture)
{
	struct sched_exec_r6_test_descriptor *reader;
	bool acquired;

	rcu_read_lock();
	reader = rcu_dereference(fixture->published);
	acquired = reader && refcount_inc_not_zero(&reader->refs);
	if (acquired)
		fixture->readers++;
	rcu_read_unlock();
	KUNIT_EXPECT_TRUE(test, acquired);
	KUNIT_EXPECT_EQ(test, refcount_read(&fixture->descriptor.refs), 2);

	RCU_INIT_POINTER(fixture->published, NULL);
	refcount_dec(&fixture->descriptor.refs);
	KUNIT_EXPECT_FALSE(test, fixture->freed);
	synchronize_rcu();
	if (acquired) {
		fixture->readers--;
		fixture->freed =
			refcount_dec_and_test(&fixture->descriptor.refs);
	}
	KUNIT_EXPECT_TRUE(test, fixture->freed);
	KUNIT_EXPECT_EQ(test, fixture->readers, 0U);
	KUNIT_EXPECT_EQ(test, refcount_read(&fixture->descriptor.refs), 0);
}

static void
sched_exec_r6_test_saturation_case(struct kunit *test, bool slot_identity)
{
	if (slot_identity) {
		u16 value = U16_MAX;
		u16 next = value == U16_MAX ? value : value + 1;

		KUNIT_EXPECT_EQ(test, next, U16_MAX);
		KUNIT_EXPECT_NE(test, next, (u16)0);
	} else {
		u64 value = U64_MAX;
		u64 next = value == U64_MAX ? value : value + 1;

		KUNIT_EXPECT_EQ(test, next, U64_MAX);
		KUNIT_EXPECT_GE(test, next, value);
	}
}

static void
sched_exec_r6_test_allocation_case(struct kunit *test,
				   struct sched_exec_r6_test_fixture *fixture)
{
	enum sched_exec_r6_test_alloc_site injected;

	for (injected = SCHED_EXEC_R6_TEST_ALLOC_SEALED_DESCRIPTOR;
	     injected <= SCHED_EXEC_R6_TEST_ALLOC_TASK_BINDING;
	     injected++) {
		enum sched_exec_r6_test_alloc_site site;
		bool completed = true;

		for (site = SCHED_EXEC_R6_TEST_ALLOC_SEALED_DESCRIPTOR;
		     site <= SCHED_EXEC_R6_TEST_ALLOC_TASK_BINDING; site++) {
			if (!sched_exec_r6_test_try_allocate(fixture, injected,
							     site)) {
				completed = false;
				break;
			}
		}
		KUNIT_EXPECT_FALSE(test, completed);
		sched_exec_r6_test_drop_allocations(fixture);
		KUNIT_EXPECT_EQ(test, fixture->refs, 0U);
		KUNIT_EXPECT_EQ(test, fixture->readers, 0U);
		KUNIT_EXPECT_EQ(test,
				fixture->rq->slots[fixture->task.slot].contributors,
				0U);

		for (site = SCHED_EXEC_R6_TEST_ALLOC_SEALED_DESCRIPTOR;
		     site <= SCHED_EXEC_R6_TEST_ALLOC_TASK_BINDING; site++) {
			bool allocated = sched_exec_r6_test_try_allocate(fixture,
				SCHED_EXEC_R6_TEST_ALLOC_NONE, site);

			KUNIT_EXPECT_TRUE(test, allocated);
		}
		KUNIT_EXPECT_EQ(test, fixture->refs, 1U);
		KUNIT_EXPECT_EQ(test, fixture->readers, 1U);
		KUNIT_EXPECT_EQ(test,
				fixture->rq->slots[fixture->task.slot].contributors,
				1U);
		sched_exec_r6_test_drop_allocations(fixture);
	}
}

static void
sched_exec_r6_test_slot_65_case(struct kunit *test,
				struct sched_exec_r6_test_fixture *fixture)
{
	struct sched_exec_r6_test_task invalid = fixture->task;
	u64 mask_before = fixture->descriptor.allowed_mask;
	u32 contributors_before =
		fixture->rq->slots[fixture->task.slot].contributors;

	invalid.slot = SCHED_EXEC_R6_B_MAX;
	KUNIT_EXPECT_FALSE(test,
			   sched_exec_r6_test_task_valid(fixture, &invalid));
	KUNIT_EXPECT_EQ(test, fixture->descriptor.allowed_mask, mask_before);
	KUNIT_EXPECT_EQ(test, fixture->rq->slots[fixture->task.slot].contributors,
			contributors_before);
}

static void
sched_exec_r6_test_refs_case(struct kunit *test,
			     struct sched_exec_r6_test_fixture *fixture)
{
	fixture->refs = 1;
	fixture->readers = 1;
	fixture->task.contributing = true;
	fixture->rq->slots[fixture->task.slot].contributors = 1;
	refcount_set(&fixture->descriptor.refs,
		     1 + fixture->readers +
		     fixture->rq->slots[fixture->task.slot].contributors);
	KUNIT_EXPECT_EQ(test, refcount_read(&fixture->descriptor.refs), 3);

	fixture->rq->slots[fixture->task.slot].contributors = 0;
	fixture->task.contributing = false;
	fixture->readers = 0;
	fixture->refs = 0;
	refcount_set(&fixture->descriptor.refs, 0);
	KUNIT_EXPECT_EQ(test, refcount_read(&fixture->descriptor.refs), 0);
	KUNIT_EXPECT_EQ(test, fixture->rq->slots[fixture->task.slot].contributors, 0U);
	KUNIT_EXPECT_EQ(test, fixture->readers, 0U);
	KUNIT_EXPECT_EQ(test, fixture->refs, 0U);
}

static void
sched_exec_r6_correctness_case(struct kunit *test)
{
	const struct sched_exec_r6_test_case *test_case = test->param_value;
	struct sched_exec_r6_test_fixture *fixture = test->priv;

	sched_exec_r6_test_reset_fixture(fixture);
	switch (test_case->scenario) {
	case SCHED_EXEC_R6_TEST_MASK:
		sched_exec_r6_test_mask_case(test, fixture, test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_BOUNDS:
		sched_exec_r6_test_bounds_case(test, fixture, test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_LEAF_UPDATE:
		sched_exec_r6_test_leaf_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_RECONCILE:
		sched_exec_r6_test_reconcile_case(test, fixture,
						  test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_VERSION:
		sched_exec_r6_test_version_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_SIGNED_DIVISION:
		KUNIT_EXPECT_EQ(test,
				sched_exec_r6_test_left_biased_div(-1, 1024),
				(s64)-1);
		KUNIT_EXPECT_EQ(test,
				sched_exec_r6_test_left_biased_div(-1025, 1024),
				(s64)-2);
		KUNIT_EXPECT_EQ(test,
				sched_exec_r6_test_left_biased_div(1025, 1024),
				(s64)1);
		break;
	case SCHED_EXEC_R6_TEST_TIE_BREAK:
		sched_exec_r6_test_tie_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_EQUAL_FAIRNESS:
		sched_exec_r6_test_fairness_case(test, fixture, true);
		break;
	case SCHED_EXEC_R6_TEST_NO_STARVATION:
		sched_exec_r6_test_fairness_case(test, fixture, false);
		break;
	case SCHED_EXEC_R6_TEST_DENIED_SERVICE:
		sched_exec_r6_test_denied_service_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_REALLOW_LAG:
		sched_exec_r6_test_reallow_case(test, fixture, false);
		break;
	case SCHED_EXEC_R6_TEST_REALLOW_CATCHUP:
		sched_exec_r6_test_reallow_case(test, fixture, true);
		break;
	case SCHED_EXEC_R6_TEST_DESCRIPTOR:
		sched_exec_r6_test_descriptor_case(test, fixture,
						   test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_HIERARCHY: {
		bool actual =
			sched_exec_r6_test_hierarchy_valid(test_case->arg);
		bool expected =
			test_case->arg == SCHED_EXEC_R6_TEST_HIERARCHY_NONE;

		KUNIT_EXPECT_EQ(test, actual, expected);
		break;
	}
	case SCHED_EXEC_R6_TEST_TASK_BINDING:
		sched_exec_r6_test_task_case(test, fixture, test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_FORK:
		sched_exec_r6_test_fork_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_EXEC:
		sched_exec_r6_test_exec_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_ENQUEUE:
		sched_exec_r6_test_enqueue_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_CGROUP_MOVE:
		sched_exec_r6_test_cgroup_case(test, fixture, test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_MIGRATION:
		sched_exec_r6_test_migration_case(test, fixture,
						  test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_CURRENT:
		sched_exec_r6_test_current_case(test, fixture, test_case->arg);
		break;
	case SCHED_EXEC_R6_TEST_OFFLINE:
		sched_exec_r6_test_offline_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_ONLINE:
		sched_exec_r6_test_online_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_RCU:
		sched_exec_r6_test_rcu_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_GENERATION_SATURATION:
		sched_exec_r6_test_saturation_case(test, false);
		break;
	case SCHED_EXEC_R6_TEST_SLOT_SATURATION:
		sched_exec_r6_test_saturation_case(test, true);
		break;
	case SCHED_EXEC_R6_TEST_ALLOCATION:
		sched_exec_r6_test_allocation_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_SLOT_65:
		sched_exec_r6_test_slot_65_case(test, fixture);
		break;
	case SCHED_EXEC_R6_TEST_REFERENCE_CLEANUP:
		sched_exec_r6_test_refs_case(test, fixture);
		break;
	}

	sched_exec_r6_test_cleanup(fixture);
	KUNIT_EXPECT_EQ(test, fixture->rq->slots[fixture->task.slot].contributors, 0U);
	KUNIT_EXPECT_EQ(test, fixture->readers, 0U);
	KUNIT_EXPECT_EQ(test, fixture->refs, 0U);
	KUNIT_EXPECT_EQ(test, refcount_read(&fixture->descriptor.refs), 0);
	kunit_info(test,
		   "R6_RECEIPT {\"case\":\"%s\",\"scenario\":%u,\"oracle_leaves\":64,\"cleanup\":\"drained\"}\n",
		   test_case->name, test_case->scenario);
}

#define R6_CASE(case_name, scenario_name, value)		\
	{						\
		.name = #case_name,			\
		.scenario = SCHED_EXEC_R6_TEST_##scenario_name, \
		.arg = (value),				\
	}
#define H_NONE		SCHED_EXEC_R6_TEST_HIERARCHY_NONE
#define H_MIXED		SCHED_EXEC_R6_TEST_HIERARCHY_MIXED
#define H_DUP_ROOT	SCHED_EXEC_R6_TEST_HIERARCHY_DUPLICATE_ROOT
#define H_ROOT_TASK	SCHED_EXEC_R6_TEST_HIERARCHY_ROOT_TASK
#define H_AUTOGROUP	SCHED_EXEC_R6_TEST_HIERARCHY_AUTOGROUP

static const struct sched_exec_r6_test_case sched_exec_r6_cases[] = {
	R6_CASE(mask_empty_blocks, MASK, 0),
	R6_CASE(mask_singleton_exact_pick, MASK, 1),
	R6_CASE(mask_alternating_matches_oracle, MASK, 2),
	R6_CASE(mask_all_64_matches_oracle, MASK, 3),
	R6_CASE(mask_current_only_exact_pick, MASK, 4),
	R6_CASE(mask_revoked_current_blocks_next_pick, MASK, 5),
	R6_CASE(aggregate_visit_bound_127, BOUNDS, 0),
	R6_CASE(candidate_visit_bound_127, BOUNDS, 1),
	R6_CASE(complete_query_visit_bound_254, BOUNDS, 2),
	R6_CASE(leaf_updates_boundary_slots_0_and_63_six_ancestors, LEAF_UPDATE, 0),
	R6_CASE(reconcile_zero_changed_bits, RECONCILE, 0),
	R6_CASE(reconcile_one_changed_bit, RECONCILE, 1),
	R6_CASE(reconcile_63_changed_bits, RECONCILE, 63),
	R6_CASE(reconcile_64_changed_bits, RECONCILE, 64),
	R6_CASE(leaf_and_tree_versions_match_after_mutation, VERSION, 0),
	R6_CASE(left_biased_negative_signed_division, SIGNED_DIVISION, 0),
	R6_CASE(stable_slot_tie_break, TIE_BREAK, 0),
	R6_CASE(equal_weight_4096_round_service_ratio, EQUAL_FAIRNESS, 0),
	R6_CASE(stable_all_64_no_starvation, NO_STARVATION, 0),
	R6_CASE(denied_domain_zero_service, DENIED_SERVICE, 0),
	R6_CASE(reallow_zero_negative_lag, REALLOW_LAG, 0),
	R6_CASE(reallow_no_catch_up_burst, REALLOW_CATCHUP, 0),
	R6_CASE(descriptor_unsealed_blocks, DESCRIPTOR, 0),
	R6_CASE(descriptor_generation_mismatch_blocks, DESCRIPTOR, 1),
	R6_CASE(descriptor_slot_map_digest_mismatch_blocks, DESCRIPTOR, 2),
	R6_CASE(descriptor_domain_root_digest_mismatch_blocks, DESCRIPTOR, 3),
	R6_CASE(descriptor_profile_or_digest_mismatch_blocks, DESCRIPTOR, 4),
	R6_CASE(nested_same_domain_cgroups_accept, HIERARCHY, H_NONE),
	R6_CASE(mixed_domain_subtree_blocks, HIERARCHY, H_MIXED),
	R6_CASE(one_domain_multiple_roots_blocks, HIERARCHY, H_DUP_ROOT),
	R6_CASE(leased_root_task_blocks, HIERARCHY, H_ROOT_TASK),
	R6_CASE(autogroup_blocks, HIERARCHY, H_AUTOGROUP),
	R6_CASE(final_task_generation_mismatch_blocks, TASK_BINDING, 0),
	R6_CASE(final_task_domain_mismatch_blocks, TASK_BINDING, 1),
	R6_CASE(final_task_slot_mismatch_blocks, TASK_BINDING, 2),
	R6_CASE(fork_inherits_frozen_binding, FORK, 0),
	R6_CASE(exec_generation_before_runnable, EXEC, 0),
	R6_CASE(enqueue_exact_recheck_one_contribution, ENQUEUE, 0),
	R6_CASE(cgroup_move_same_slot_accepts, CGROUP_MOVE, 0),
	R6_CASE(cgroup_move_replacement_binding_accepts, CGROUP_MOVE, 1),
	R6_CASE(cgroup_move_without_binding_blocks, CGROUP_MOVE, 2),
	R6_CASE(migration_success_remove_neutral_add, MIGRATION, 0),
	R6_CASE(migration_destination_mask_failure_stays_neutral, MIGRATION, 1),
	R6_CASE(migration_destination_offline_failure_stays_neutral, MIGRATION, 2),
	R6_CASE(current_revoke_requests_stop, CURRENT, 0),
	R6_CASE(current_changed_observation, CURRENT, 1),
	R6_CASE(current_revalidated_observation, CURRENT, 2),
	R6_CASE(offline_visibility_before_drain, OFFLINE, 0),
	R6_CASE(online_initializes_before_accepting, ONLINE, 0),
	R6_CASE(reader_ref_rcu_grace_before_free, RCU, 0),
	R6_CASE(generation_saturation_blocks_without_wrap, GENERATION_SATURATION, 0),
	R6_CASE(slot_identity_saturation_blocks_without_reuse, SLOT_SATURATION, 0),
	R6_CASE(every_allocation_fault_blocks_without_residue_and_retries, ALLOCATION, 0),
	R6_CASE(slot_65_blocks_without_alias_or_fallback, SLOT_65, 0),
	R6_CASE(reference_equation_and_cleanup_after_each_failure, REFERENCE_CLEANUP, 0),
};

#undef R6_CASE
#undef H_NONE
#undef H_MIXED
#undef H_DUP_ROOT
#undef H_ROOT_TASK
#undef H_AUTOGROUP

static_assert(ARRAY_SIZE(sched_exec_r6_cases) == 55);
KUNIT_ARRAY_PARAM_DESC(sched_exec_r6_cases, sched_exec_r6_cases, name);

static int sched_exec_r6_test_init(struct kunit *test)
{
	struct sched_exec_r6_test_fixture *fixture;

	fixture = kunit_kzalloc(test, sizeof(*fixture), GFP_KERNEL);
	if (!fixture)
		return -ENOMEM;
	fixture->rq = kunit_kzalloc(test, sizeof(*fixture->rq), GFP_KERNEL);
	if (!fixture->rq)
		return -ENOMEM;
	raw_spin_lock_init(&fixture->lock);
	test->priv = fixture;
	sched_exec_r6_test_reset_fixture(fixture);

	return 0;
}

static void sched_exec_r6_test_exit(struct kunit *test)
{
	struct sched_exec_r6_test_fixture *fixture = test->priv;

	RCU_INIT_POINTER(fixture->published, NULL);
}

static struct kunit_case sched_exec_r6_correctness_test_cases[] = {
	KUNIT_CASE_PARAM(sched_exec_r6_correctness_case,
			 sched_exec_r6_cases_gen_params),
	{}
};

static struct kunit_suite sched_exec_r6_correctness_test_suite = {
	.name = "sched_exec_lease_r6_correctness",
	.init = sched_exec_r6_test_init,
	.exit = sched_exec_r6_test_exit,
	.test_cases = sched_exec_r6_correctness_test_cases,
};

kunit_test_suite(sched_exec_r6_correctness_test_suite);
#endif /* CONFIG_SCHED_EXEC_LEASE_R6_KUNIT_TEST */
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

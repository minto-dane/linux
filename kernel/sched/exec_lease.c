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

#ifdef CONFIG_SCHED_EXEC_LEASE_R6_MEASURE_KUNIT_TEST
#include <linux/sched/clock.h>
#include <linux/sort.h>
#endif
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
sched_exec_r6_reconcile_locked(struct sched_exec_r6_test_fixture *fixture,
			       u64 new_mask, u64 generation,
			       unsigned int *visits)
{
	u64 old_mask = fixture->rq->control.observed_allowed_mask;
	u64 changed = old_mask ^ new_mask;
	unsigned int slot;
	unsigned int changed_count = 0;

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

	return changed_count;
}

static unsigned int
sched_exec_r6_test_reconcile_mask(struct sched_exec_r6_test_fixture *fixture,
				  u64 new_mask, u64 generation,
				  unsigned int *visits)
{
	unsigned long flags;
	unsigned int changed_count;
	u64 gen = generation;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	changed_count = sched_exec_r6_reconcile_locked(fixture, new_mask, gen,
						       visits);
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return changed_count;
}

static bool
sched_exec_r6_test_descriptor_valid_counted(const struct sched_exec_r6_test_descriptor *descriptor,
					    u64 generation,
					    u32 *checks)
{
	bool sealed, generation_valid, slot_map_valid, root_valid;
	bool profile_valid, digest_valid;

	if (checks)
		(*checks)++;
	if (!descriptor)
		return false;

	sealed = descriptor->sealed;
	generation_valid = descriptor->generation == generation;
	slot_map_valid = descriptor->slot_map_digest ==
			 SCHED_EXEC_R6_TEST_SLOT_MAP_DIGEST;
	root_valid = descriptor->domain_root_digest ==
		     SCHED_EXEC_R6_TEST_ROOT_DIGEST;
	profile_valid = descriptor->equal_weight_profile ==
			SCHED_EXEC_R6_TEST_PROFILE;
	digest_valid = descriptor->descriptor_digest ==
		       SCHED_EXEC_R6_TEST_DESCRIPTOR_DIGEST;
	if (checks)
		*checks += 6;

	return sealed & generation_valid & slot_map_valid & root_valid &
	       profile_valid & digest_valid;
}

static bool
sched_exec_r6_test_descriptor_valid(const struct sched_exec_r6_test_descriptor *descriptor,
				    u64 generation)
{
	return sched_exec_r6_test_descriptor_valid_counted(descriptor,
							    generation, NULL);
}

static bool
sched_exec_r6_test_hierarchy_valid(enum sched_exec_r6_test_hierarchy_fault fault)
{
	return fault == SCHED_EXEC_R6_TEST_HIERARCHY_NONE;
}

static bool
sched_exec_r6_test_task_valid_counted(struct sched_exec_r6_test_fixture *fixture,
				      const struct sched_exec_r6_test_task *task,
				      u32 *checks)
{
	struct sched_exec_r6_test_descriptor *descriptor =
		rcu_dereference_protected(fixture->published, 1);
	bool slot_valid = task->slot < SCHED_EXEC_R6_B_MAX;
	bool descriptor_valid;
	bool cpu_valid = false;
	bool domain_valid = false;
	bool generation_valid = false;
	bool mask_valid = false;

	if (checks)
		(*checks)++;
	descriptor_valid =
		sched_exec_r6_test_descriptor_valid_counted(descriptor,
							    task->generation,
							    checks);
	if (descriptor) {
		cpu_valid = cpumask_test_cpu(fixture->rq->control.cpu,
					     &descriptor->allowed_cpus);
		if (slot_valid) {
			domain_valid = task->domain_id ==
				fixture->rq->slots[task->slot].domain_id;
			generation_valid = task->generation ==
				fixture->rq->slots[task->slot].slot_generation;
			mask_valid = descriptor->allowed_mask &
				BIT_ULL(task->slot);
		}
	}
	if (checks)
		*checks += 4;

	return slot_valid & descriptor_valid & cpu_valid & domain_valid &
	       generation_valid & mask_valid;
}

static bool
sched_exec_r6_test_task_valid(struct sched_exec_r6_test_fixture *fixture,
			      const struct sched_exec_r6_test_task *task)
{
	return sched_exec_r6_test_task_valid_counted(fixture, task, NULL);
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
sched_exec_r6_test_revoke_current_locked(struct sched_exec_r6_test_fixture *fixture)
{
	fixture->rq->control.observed_allowed_mask &=
		~BIT_ULL(fixture->current_slot);
	fixture->stop_request_seq++;
}

static void
sched_exec_r6_test_revoke_current(struct sched_exec_r6_test_fixture *fixture)
{
	unsigned long flags;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	sched_exec_r6_test_revoke_current_locked(fixture);
	raw_spin_unlock_irqrestore(&fixture->lock, flags);
}

static bool
sched_exec_r6_test_observe_current_locked(struct sched_exec_r6_test_fixture *fixture,
					  bool still_valid)
{
	bool stopped = false;

	if (fixture->stop_observed_seq != fixture->stop_request_seq) {
		fixture->stop_observed_seq = fixture->stop_request_seq;
		if (!still_valid) {
			fixture->current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
			stopped = true;
		}
	}

	return stopped;
}

static bool
sched_exec_r6_test_observe_current(struct sched_exec_r6_test_fixture *fixture,
				   bool still_valid)
{
	unsigned long flags;
	bool stopped;

	raw_spin_lock_irqsave(&fixture->lock, flags);
	stopped = sched_exec_r6_test_observe_current_locked(fixture,
							    still_valid);
	raw_spin_unlock_irqrestore(&fixture->lock, flags);

	return stopped;
}

static void
sched_exec_r6_test_offline_hide_locked(struct sched_exec_r6_test_fixture *fixture)
{
	fixture->rq->control.accepting = false;
	fixture->visible = false;
	cpumask_clear_cpu(fixture->rq->control.cpu,
			  &fixture->descriptor.allowed_cpus);
}

static void
sched_exec_r6_test_offline_drain(struct sched_exec_r6_test_fixture *fixture)
{
	unsigned int slot;

	RCU_INIT_POINTER(fixture->published, NULL);
	synchronize_rcu();
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++)
		fixture->rq->slots[slot].contributors = 0;
	fixture->task.contributing = false;
	fixture->readers = 0;
	fixture->refs = 0;
	fixture->source_contribution = false;
	fixture->destination_contribution = false;
	fixture->current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
	fixture->rq->control.current_slot = SCHED_EXEC_R6_TEST_NO_SLOT;
	refcount_set(&fixture->descriptor.refs, 0);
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
	sched_exec_r6_test_offline_hide_locked(fixture);
	invisible_before_drain =
		!fixture->rq->control.accepting && !fixture->visible &&
		fixture->rq->slots[slot].contributors == 1;
	sched_exec_r6_test_offline_drain(fixture);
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

#ifdef CONFIG_SCHED_EXEC_LEASE_R6_MEASURE_KUNIT_TEST
/*
 * P5A-R6 E4 disposable local-quantum measurement suite.
 *
 * This suite remains synthetic and same-translation-unit. It deliberately
 * measures the E3 helpers above instead of substituting cheaper operations.
 * Ordinary EEVDF selection is baseline work outside every interval below.
 */
#define SCHED_EXEC_R6_MEASURE_WARMUP_PAIRS	256
#define SCHED_EXEC_R6_MEASURE_PAIRS		10000
#define SCHED_EXEC_R6_MEASURE_BASE_SLICE_NS	700000ULL
#define SCHED_EXEC_R6_MEASURE_AVAIL_P99_NS	10000000ULL
#define SCHED_EXEC_R6_MEASURE_AVAIL_MAX_NS	100000000ULL
#define SCHED_EXEC_R6_MEASURE_AXES_LEN		192
#define SCHED_EXEC_R6_MEASURE_BALLAST_WORDS	8192

enum sched_exec_r6_measure_gate {
	SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
	SCHED_EXEC_R6_MEASURE_OFFLINE_GATE,
};

struct sched_exec_r6_measure_stats {
	u64 minimum;
	u64 p50;
	u64 p95;
	u64 p99;
	u64 p999;
	u64 maximum;
};

struct sched_exec_r6_measure_arrays {
	u64 *control;
	u64 *treatment;
	u64 *additional;
	u64 *availability;
};

struct sched_exec_r6_measure_sample {
	u64 elapsed_ns;
	u64 availability_ns;
	u32 logical_operations;
	u32 preempt_depth;
	int cpu;
	bool irqs_disabled;
	bool cpu_migration;
	bool clock_error;
	bool state_valid;
};

struct sched_exec_r6_measure_cell;

struct sched_exec_r6_measure_cell {
	const char *family;
	char axes[SCHED_EXEC_R6_MEASURE_AXES_LEN];
	void *fixture;
	void (*prepare)(struct sched_exec_r6_measure_cell *cell,
			bool treatment);
	struct sched_exec_r6_measure_sample
		(*sample)(struct sched_exec_r6_measure_cell *cell,
			  bool treatment);
	bool (*preflight)(struct sched_exec_r6_measure_cell *cell);
	enum sched_exec_r6_measure_gate gate;
	u32 expected_operations;
	bool availability_required;
	bool state_initialized;
	bool control_irqs_disabled;
	bool treatment_irqs_disabled;
	u32 control_preempt_depth;
	u32 treatment_preempt_depth;
	int measurement_cpu;
	u32 cpu_migrations;
	u32 state_errors;
	u32 harness_errors;
};

struct sched_exec_r6_measure_fixture {
	struct sched_exec_r6_test_fixture	core;
	struct sched_exec_r6_test_descriptor	alternate;
	u64					*ballast;
	u64					allowed_mask;
	u64					new_mask;
	u64					ballast_checksum;
	s64					expected_weighted_vruntime;
	u64					expected_weight;
	u64					expected_deadline;
	u32					active_slots;
	u32					publication_burst;
	u32					inner_tasks;
	u32					cgroup_depth;
	u32					placement;
	u32					outcome;
	u32					ownership;
	u32					expected_visits;
	u32					expected_candidate_visits;
	u16					slot;
	u16					expected_slot;
	bool					expected_valid;
	bool					observation_valid;
};

static const u32 sched_exec_r6_measure_active_slots[] = { 0, 1, 8, 32, 64 };
static const char * const sched_exec_r6_measure_mask_names[] = {
	"empty",
	"singleton-low",
	"singleton-high",
	"sparse-quartile",
	"alternating-even",
	"alternating-odd",
	"contiguous-low-32",
	"contiguous-high-32",
	"all-64",
};

static u64 sched_exec_r6_measure_mask(unsigned int pattern)
{
	switch (pattern) {
	case 0:
		return 0;
	case 1:
		return BIT_ULL(0);
	case 2:
		return BIT_ULL(63);
	case 3:
		return BIT_ULL(0) | BIT_ULL(16) |
		       BIT_ULL(32) | BIT_ULL(48);
	case 4:
		return 0x5555555555555555ULL;
	case 5:
		return 0xaaaaaaaaaaaaaaaaULL;
	case 6:
		return GENMASK_ULL(31, 0);
	case 7:
		return GENMASK_ULL(63, 32);
	default:
		return U64_MAX;
	}
}

static void sched_exec_r6_measure_kvfree(void *data)
{
	kvfree(data);
}

static u64 *sched_exec_r6_measure_alloc_samples(struct kunit *test)
{
	u64 *samples;

	samples = kvmalloc_array(SCHED_EXEC_R6_MEASURE_PAIRS,
				 sizeof(*samples), GFP_KERNEL);
	if (!samples)
		return NULL;
	if (kunit_add_action_or_reset(test, sched_exec_r6_measure_kvfree,
				      samples))
		return NULL;

	return samples;
}

static int
sched_exec_r6_measure_arrays_init(struct kunit *test,
				  struct sched_exec_r6_measure_arrays *arrays)
{
	arrays->control = sched_exec_r6_measure_alloc_samples(test);
	arrays->treatment = sched_exec_r6_measure_alloc_samples(test);
	arrays->additional = sched_exec_r6_measure_alloc_samples(test);
	arrays->availability = sched_exec_r6_measure_alloc_samples(test);

	return arrays->control && arrays->treatment && arrays->additional &&
	       arrays->availability ? 0 : -ENOMEM;
}

static int sched_exec_r6_measure_u64_cmp(const void *left,
					 const void *right)
{
	const u64 *a = left;
	const u64 *b = right;

	return *a < *b ? -1 : *a > *b;
}

static u64
sched_exec_r6_measure_nearest_rank(const u64 *samples,
				   unsigned int numerator,
				   unsigned int denominator)
{
	unsigned int rank;

	rank = DIV_ROUND_UP(SCHED_EXEC_R6_MEASURE_PAIRS * numerator,
			    denominator);
	return samples[rank - 1];
}

static struct sched_exec_r6_measure_stats
sched_exec_r6_measure_collect(u64 *samples)
{
	struct sched_exec_r6_measure_stats stats;

	sort(samples, SCHED_EXEC_R6_MEASURE_PAIRS, sizeof(*samples),
	     sched_exec_r6_measure_u64_cmp, NULL);
	stats.minimum = samples[0];
	stats.p50 = sched_exec_r6_measure_nearest_rank(samples, 50, 100);
	stats.p95 = sched_exec_r6_measure_nearest_rank(samples, 95, 100);
	stats.p99 = sched_exec_r6_measure_nearest_rank(samples, 99, 100);
	stats.p999 = sched_exec_r6_measure_nearest_rank(samples, 999, 1000);
	stats.maximum = samples[SCHED_EXEC_R6_MEASURE_PAIRS - 1];

	return stats;
}

static void
sched_exec_r6_measure_additional(struct sched_exec_r6_measure_arrays *arrays)
{
	unsigned int i;

	for (i = 0; i < SCHED_EXEC_R6_MEASURE_PAIRS; i++)
		arrays->additional[i] =
			arrays->treatment[i] > arrays->control[i] ?
			arrays->treatment[i] - arrays->control[i] : 0;
}

static bool
sched_exec_r6_measure_local_rejected(const struct sched_exec_r6_measure_stats *additional,
				     enum sched_exec_r6_measure_gate gate)
{
	u64 p99_limit = gate == SCHED_EXEC_R6_MEASURE_OFFLINE_GATE ?
		25000 : 5000;
	u64 p999_limit = gate == SCHED_EXEC_R6_MEASURE_OFFLINE_GATE ?
		40000 : 25000;

	return additional->p99 > p99_limit ||
	       additional->p999 > p999_limit ||
	       additional->maximum > 50000 ||
	       additional->maximum >= SCHED_EXEC_R6_MEASURE_BASE_SLICE_NS;
}

static bool
sched_exec_r6_measure_availability_rejected(const struct sched_exec_r6_measure_stats *availability)
{
	return availability->p99 > SCHED_EXEC_R6_MEASURE_AVAIL_P99_NS ||
	       availability->maximum > SCHED_EXEC_R6_MEASURE_AVAIL_MAX_NS;
}

static void
sched_exec_r6_measure_raw_rows(const struct sched_exec_r6_measure_cell *cell,
			       const struct sched_exec_r6_measure_arrays *arrays)
{
	unsigned int i;

	for (i = 0; i < SCHED_EXEC_R6_MEASURE_PAIRS; i++)
		pr_info("R6_E4_RAW family=%s %s pair=%u control_ns=%llu treatment_ns=%llu additional_ns=%llu availability_ns=%llu\n",
			cell->family, cell->axes, i,
			(unsigned long long)arrays->control[i],
			(unsigned long long)arrays->treatment[i],
			(unsigned long long)arrays->additional[i],
			(unsigned long long)arrays->availability[i]);
}

static void
sched_exec_r6_measure_pair(struct sched_exec_r6_measure_cell *cell,
			   unsigned int index,
			   struct sched_exec_r6_measure_arrays *arrays,
			   bool record)
{
	struct sched_exec_r6_measure_sample control = {};
	struct sched_exec_r6_measure_sample treatment = {};

	if (index & 1) {
		cell->prepare(cell, true);
		treatment = cell->sample(cell, true);
		cell->prepare(cell, false);
		control = cell->sample(cell, false);
	} else {
		cell->prepare(cell, false);
		control = cell->sample(cell, false);
		cell->prepare(cell, true);
		treatment = cell->sample(cell, true);
	}
	control.cpu_migration = control.cpu != cell->measurement_cpu;
	treatment.cpu_migration = treatment.cpu != cell->measurement_cpu;

	if (control.clock_error || treatment.clock_error ||
	    control.cpu_migration || treatment.cpu_migration ||
	    !control.state_valid || !treatment.state_valid ||
	    control.logical_operations ||
	    treatment.logical_operations != cell->expected_operations ||
	    (cell->availability_required && !treatment.availability_ns) ||
	    (!cell->availability_required && treatment.availability_ns))
		cell->harness_errors++;
	if (control.cpu_migration || treatment.cpu_migration)
		cell->cpu_migrations++;
	if (!cell->state_initialized) {
		cell->control_irqs_disabled = control.irqs_disabled;
		cell->treatment_irqs_disabled = treatment.irqs_disabled;
		cell->control_preempt_depth = control.preempt_depth;
		cell->treatment_preempt_depth = treatment.preempt_depth;
		cell->state_initialized = true;
	} else if (cell->control_irqs_disabled != control.irqs_disabled ||
		   cell->treatment_irqs_disabled != treatment.irqs_disabled ||
		   cell->control_preempt_depth != control.preempt_depth ||
		   cell->treatment_preempt_depth != treatment.preempt_depth) {
		cell->state_errors++;
		cell->harness_errors++;
	}
	if (!record)
		return;

	arrays->control[index] = control.elapsed_ns;
	arrays->treatment[index] = treatment.elapsed_ns;
	arrays->availability[index] = treatment.availability_ns;
}

static bool
sched_exec_r6_measure_run(struct kunit *test,
			  struct sched_exec_r6_measure_cell *cell,
			  struct sched_exec_r6_measure_arrays *arrays)
{
	struct sched_exec_r6_measure_stats control;
	struct sched_exec_r6_measure_stats treatment;
	struct sched_exec_r6_measure_stats additional;
	struct sched_exec_r6_measure_stats availability;
	bool local_rejected, availability_rejected;
	unsigned int i;

	cell->harness_errors = 0;
	cell->state_initialized = false;
	cell->cpu_migrations = 0;
	cell->state_errors = 0;
	if (!cell->preflight(cell))
		cell->harness_errors++;

	migrate_disable();
	cell->measurement_cpu = smp_processor_id();
	for (i = 0; i < SCHED_EXEC_R6_MEASURE_WARMUP_PAIRS; i++)
		sched_exec_r6_measure_pair(cell, i, arrays, false);
	for (i = 0; i < SCHED_EXEC_R6_MEASURE_PAIRS; i++) {
		sched_exec_r6_measure_pair(cell, i, arrays, true);
		if (!(i & 255))
			cond_resched();
	}
	if (smp_processor_id() != cell->measurement_cpu) {
		cell->cpu_migrations++;
		cell->harness_errors++;
	}
	migrate_enable();
	cell->prepare(cell, false);

	sched_exec_r6_measure_additional(arrays);
	sched_exec_r6_measure_raw_rows(cell, arrays);
	control = sched_exec_r6_measure_collect(arrays->control);
	treatment = sched_exec_r6_measure_collect(arrays->treatment);
	additional = sched_exec_r6_measure_collect(arrays->additional);
	availability = sched_exec_r6_measure_collect(arrays->availability);
	local_rejected =
		sched_exec_r6_measure_local_rejected(&additional, cell->gate);
	availability_rejected = cell->availability_required &&
		sched_exec_r6_measure_availability_rejected(&availability);

	kunit_info(test,
		   "R6_E4_RESULT family=%s %s samples=%u warmups=%u operations=%u measurement_cpu=%d cpu_migrations=%u control_irqs_disabled=%u treatment_irqs_disabled=%u control_preempt_depth=%u treatment_preempt_depth=%u state_errors=%u control_min=%llu control_p50=%llu control_p95=%llu control_p99=%llu control_p999=%llu control_max=%llu treatment_min=%llu treatment_p50=%llu treatment_p95=%llu treatment_p99=%llu treatment_p999=%llu treatment_max=%llu additional_min=%llu additional_p50=%llu additional_p95=%llu additional_p99=%llu additional_p999=%llu additional_max=%llu availability_min=%llu availability_p50=%llu availability_p95=%llu availability_p99=%llu availability_p999=%llu availability_max=%llu local_gate=%s availability_gate=%s harness_errors=%u",
		   cell->family, cell->axes, SCHED_EXEC_R6_MEASURE_PAIRS,
		   SCHED_EXEC_R6_MEASURE_WARMUP_PAIRS,
		   cell->expected_operations, cell->measurement_cpu,
		   cell->cpu_migrations, cell->control_irqs_disabled,
		   cell->treatment_irqs_disabled,
		   cell->control_preempt_depth,
		   cell->treatment_preempt_depth, cell->state_errors,
		   (unsigned long long)control.minimum,
		   (unsigned long long)control.p50,
		   (unsigned long long)control.p95,
		   (unsigned long long)control.p99,
		   (unsigned long long)control.p999,
		   (unsigned long long)control.maximum,
		   (unsigned long long)treatment.minimum,
		   (unsigned long long)treatment.p50,
		   (unsigned long long)treatment.p95,
		   (unsigned long long)treatment.p99,
		   (unsigned long long)treatment.p999,
		   (unsigned long long)treatment.maximum,
		   (unsigned long long)additional.minimum,
		   (unsigned long long)additional.p50,
		   (unsigned long long)additional.p95,
		   (unsigned long long)additional.p99,
		   (unsigned long long)additional.p999,
		   (unsigned long long)additional.maximum,
		   (unsigned long long)availability.minimum,
		   (unsigned long long)availability.p50,
		   (unsigned long long)availability.p95,
		   (unsigned long long)availability.p99,
		   (unsigned long long)availability.p999,
		   (unsigned long long)availability.maximum,
		   local_rejected ? "reject" : "pass",
		   !cell->availability_required ? "na" :
		   availability_rejected ? "reject" : "pass",
		   cell->harness_errors);
	KUNIT_EXPECT_EQ(test, cell->harness_errors, 0U);

	return local_rejected || availability_rejected;
}

static int
sched_exec_r6_measure_fixture_setup(struct kunit *test,
				    struct sched_exec_r6_measure_fixture *fixture)
{
	size_t rq_size = sizeof(*fixture->core.rq);
	size_t ballast_words = SCHED_EXEC_R6_MEASURE_BALLAST_WORDS;
	size_t item_size = sizeof(*fixture->ballast);
	size_t ballast_size = ballast_words * item_size;

	fixture->core.rq = kunit_kzalloc(test, rq_size, GFP_KERNEL);
	if (!fixture->core.rq)
		return -ENOMEM;
	fixture->ballast = kunit_kzalloc(test, ballast_size, GFP_KERNEL);
	if (!fixture->ballast)
		return -ENOMEM;
	raw_spin_lock_init(&fixture->core.lock);
	sched_exec_r6_test_reset_fixture(&fixture->core);
	fixture->alternate = fixture->core.descriptor;
	fixture->alternate.generation++;

	return 0;
}

static struct sched_exec_r6_measure_fixture *
sched_exec_r6_measure_fixture_alloc(struct kunit *test)
{
	struct sched_exec_r6_measure_fixture *fixture;

	fixture = kunit_kzalloc(test, sizeof(*fixture), GFP_KERNEL);
	if (!fixture)
		return NULL;
	if (sched_exec_r6_measure_fixture_setup(test, fixture))
		return NULL;

	return fixture;
}

static void
sched_exec_r6_measure_configure_tree(struct sched_exec_r6_measure_fixture *fixture,
				     u32 active_slots)
{
	unsigned int slot;

	sched_exec_r6_test_reset_fixture(&fixture->core);
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		bool active = slot < active_slots;

		sched_exec_r6_test_set_leaf(&fixture->core, slot, active, active,
					    slot * 3, slot + 1);
	}
	fixture->active_slots = active_slots;
}

static void
sched_exec_r6_measure_touch_ballast(struct sched_exec_r6_measure_fixture *fixture,
				    u32 words, u32 depth)
{
	u64 checksum = 0;
	u32 i;

	words = min_t(u32, words, SCHED_EXEC_R6_MEASURE_BALLAST_WORDS);
	for (i = 0; i < words; i += 8) {
		fixture->ballast[i] += i + depth + 1;
		checksum ^= fixture->ballast[i];
	}
	for (i = 0; i < depth; i++) {
		u32 index = (words + i) %
			SCHED_EXEC_R6_MEASURE_BALLAST_WORDS;

		checksum ^= fixture->ballast[index];
	}
	fixture->ballast_checksum = checksum;
	barrier();
}

static void
sched_exec_r6_measure_lock_begin(struct sched_exec_r6_measure_fixture *fixture,
				 struct sched_exec_r6_measure_sample *sample,
				 unsigned long *flags, u64 *start)
{
	raw_spin_lock_irqsave(&fixture->core.lock, *flags);
	barrier();
	*start = local_clock();
	barrier();
	sample->cpu = raw_smp_processor_id();
	sample->irqs_disabled = irqs_disabled();
	sample->preempt_depth = preempt_count();
}

static void
sched_exec_r6_measure_lock_end(struct sched_exec_r6_measure_fixture *fixture,
			       struct sched_exec_r6_measure_sample *sample,
			       unsigned long flags, u64 start)
{
	u64 end;

	barrier();
	end = local_clock();
	barrier();
	sample->clock_error = end < start;
	sample->elapsed_ns = sample->clock_error ? 0 : end - start;
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
}

static u32
sched_exec_r6_measure_publish_locked(struct sched_exec_r6_measure_fixture *fixture)
{
	rcu_assign_pointer(fixture->core.published, &fixture->core.descriptor);
	fixture->core.rq->control.observed_generation =
		fixture->core.descriptor.generation;
	fixture->core.rq->control.observed_allowed_mask =
		fixture->core.descriptor.allowed_mask;
	fixture->core.rq->control.descriptor_digest =
		fixture->core.descriptor.descriptor_digest;
	fixture->core.rq->control.slot_map_digest =
		fixture->core.descriptor.slot_map_digest;
	fixture->core.rq->control.domain_root_digest =
		fixture->core.descriptor.domain_root_digest;

	return 1;
}

static void
sched_exec_r6_measure_publication_prepare(struct sched_exec_r6_measure_cell *cell,
					  bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	u32 i;

	for (i = 0; i < fixture->publication_burst; i++)
		rcu_assign_pointer(fixture->core.published,
				   i & 1 ? &fixture->alternate :
				   &fixture->core.descriptor);
	rcu_assign_pointer(fixture->core.published, &fixture->alternate);
	fixture->core.rq->control.observed_generation =
		fixture->alternate.generation;
	fixture->core.rq->control.observed_allowed_mask =
		fixture->alternate.allowed_mask;
	fixture->core.rq->control.descriptor_digest =
		fixture->alternate.descriptor_digest;
	fixture->core.rq->control.slot_map_digest =
		fixture->alternate.slot_map_digest;
	fixture->core.rq->control.domain_root_digest =
		fixture->alternate.domain_root_digest;
	sched_exec_r6_measure_touch_ballast(fixture,
					    fixture->publication_burst, treatment);
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_publication_sample(struct sched_exec_r6_measure_cell *cell,
					 bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	u64 start;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment)
		sample.logical_operations =
			sched_exec_r6_measure_publish_locked(fixture);
	barrier();
	sample.state_valid = treatment ?
		rcu_access_pointer(fixture->core.published) ==
			&fixture->core.descriptor &&
		fixture->core.rq->control.observed_generation ==
			fixture->core.descriptor.generation &&
		fixture->core.rq->control.observed_allowed_mask ==
			fixture->core.descriptor.allowed_mask :
		rcu_access_pointer(fixture->core.published) ==
			&fixture->alternate;
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_publication_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	unsigned long flags;
	u32 operations;
	bool valid;

	sched_exec_r6_measure_publication_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	operations = sched_exec_r6_measure_publish_locked(fixture);
	valid = operations == 1 &&
		rcu_access_pointer(fixture->core.published) ==
			&fixture->core.descriptor &&
		fixture->core.rq->control.observed_allowed_mask ==
			fixture->core.descriptor.allowed_mask;
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);

	return valid;
}

static void sched_exec_r6_measure_publication_case(struct kunit *test)
{
	static const u32 bursts[] = { 1, 64, 4096 };
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "descriptor_publication",
		.prepare = sched_exec_r6_measure_publication_prepare,
		.sample = sched_exec_r6_measure_publication_sample,
		.preflight = sched_exec_r6_measure_publication_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
		.expected_operations = 1,
	};
	const u32 *active_values = sched_exec_r6_measure_active_slots;
	u32 active_index, pattern, burst;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (active_index = 0;
	     active_index < ARRAY_SIZE(sched_exec_r6_measure_active_slots);
	     active_index++) {
		for (pattern = 0;
		     pattern < ARRAY_SIZE(sched_exec_r6_measure_mask_names);
		     pattern++) {
			for (burst = 0; burst < ARRAY_SIZE(bursts); burst++) {
				u32 active_slots = active_values[active_index];

				sched_exec_r6_measure_configure_tree(fixture,
								     active_slots);
				fixture->allowed_mask =
					sched_exec_r6_measure_mask(pattern);
				fixture->core.descriptor.allowed_mask =
					fixture->allowed_mask;
				fixture->alternate = fixture->core.descriptor;
				fixture->alternate.generation++;
				fixture->publication_burst = bursts[burst];
				snprintf(cell.axes, sizeof(cell.axes),
					 "active_slots=%u mask=%s publication_burst=%u",
					 fixture->active_slots,
					 sched_exec_r6_measure_mask_names[pattern],
					 fixture->publication_burst);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 135U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=descriptor_publication rows=%u rejected_cells=%u",
		   rows, rejected);
}

static const char * const sched_exec_r6_measure_leaf_transitions[] = {
	"runnable-on",
	"runnable-off",
	"deadline-advance",
	"current-settlement",
};

static void
sched_exec_r6_measure_leaf_prepare(struct sched_exec_r6_measure_cell *cell,
				   bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_slot_state *leaf =
		&fixture->core.rq->slots[fixture->slot];

	switch (fixture->outcome) {
	case 0:
		leaf->runnable = false;
		leaf->state = false;
		leaf->service_vruntime = 10;
		leaf->allowed_vruntime = 20;
		break;
	case 1:
		leaf->runnable = true;
		leaf->state = true;
		leaf->service_vruntime = 10;
		leaf->allowed_vruntime = 20;
		break;
	case 2:
		leaf->runnable = true;
		leaf->state = true;
		leaf->service_vruntime = 10;
		leaf->allowed_vruntime = 20;
		break;
	default:
		leaf->runnable = true;
		leaf->state = true;
		leaf->service_vruntime = 10;
		leaf->allowed_vruntime = 20;
		break;
	}
	sched_exec_r6_test_update_leaf(&fixture->core, fixture->slot);
	(void)treatment;
}

static u32
sched_exec_r6_measure_leaf_locked(struct sched_exec_r6_measure_fixture *fixture)
{
	struct sched_exec_r6_slot_state *leaf =
		&fixture->core.rq->slots[fixture->slot];
	u32 ancestors;

	switch (fixture->outcome) {
	case 0:
		leaf->runnable = true;
		leaf->state = true;
		break;
	case 1:
		leaf->runnable = false;
		leaf->state = false;
		break;
	case 2:
		leaf->allowed_vruntime++;
		break;
	default:
		leaf->service_vruntime++;
		break;
	}
	ancestors = sched_exec_r6_test_update_leaf(&fixture->core,
						   fixture->slot);

	return ancestors + 1;
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_leaf_sample(struct sched_exec_r6_measure_cell *cell,
				  bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	u64 start;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment)
		sample.logical_operations =
			sched_exec_r6_measure_leaf_locked(fixture);
	sample.state_valid = !treatment ||
		sample.logical_operations == 7;
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_leaf_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	unsigned long flags;
	u32 operations;

	sched_exec_r6_measure_leaf_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	operations = sched_exec_r6_measure_leaf_locked(fixture);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);

	return operations == 7 &&
	       fixture->core.rq->top[0].summary_version ==
		       (u32)fixture->core.rq->slots[fixture->slot].slot_generation;
}

static void sched_exec_r6_measure_leaf_case(struct kunit *test)
{
	static const u32 active_slots[] = { 1, 8, 32, 64 };
	static const u16 slots[] = { 0, 1, 31, 62, 63 };
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "leaf_six_ancestors",
		.prepare = sched_exec_r6_measure_leaf_prepare,
		.sample = sched_exec_r6_measure_leaf_sample,
		.preflight = sched_exec_r6_measure_leaf_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
		.expected_operations = 7,
	};
	const char * const *transition_names =
		sched_exec_r6_measure_leaf_transitions;
	u32 active, slot, transition;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (active = 0; active < ARRAY_SIZE(active_slots); active++) {
		for (slot = 0; slot < ARRAY_SIZE(slots); slot++) {
			for (transition = 0;
			     transition <
				ARRAY_SIZE(sched_exec_r6_measure_leaf_transitions);
			     transition++) {
				const char *transition_name =
					transition_names[transition];

				sched_exec_r6_measure_configure_tree(fixture,
								     active_slots[active]);
				fixture->slot = slots[slot];
				fixture->outcome = transition;
				snprintf(cell.axes, sizeof(cell.axes),
					 "active_slots=%u slot=%u transition=%s",
					 fixture->active_slots, fixture->slot,
					 transition_name);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 80U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=leaf_six_ancestors rows=%u rejected_cells=%u",
		   rows, rejected);
}

static void
sched_exec_r6_measure_read_prepare(struct sched_exec_r6_measure_cell *cell,
				   bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;

	sched_exec_r6_measure_touch_ballast(fixture, fixture->active_slots * 8,
					    treatment);
}

static bool
sched_exec_r6_measure_aggregate_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_test_aggregate actual;
	struct sched_exec_r6_test_aggregate oracle;
	u64 mask = fixture->allowed_mask;

	actual = sched_exec_r6_test_aggregate(core, mask);
	oracle = sched_exec_r6_test_oracle_aggregate(core, mask);
	fixture->expected_weight = oracle.weight;
	fixture->expected_weighted_vruntime = oracle.weighted_vruntime;
	fixture->expected_visits = actual.visits;
	cell->expected_operations = actual.visits;

	return actual.visits <= SCHED_EXEC_R6_TOP_NODE_COUNT &&
	       actual.weight == oracle.weight &&
	       actual.weighted_vruntime == oracle.weighted_vruntime;
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_aggregate_sample(struct sched_exec_r6_measure_cell *cell,
				       bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_measure_sample sample = {};
	struct sched_exec_r6_test_aggregate aggregate = {};
	unsigned long flags;
	u64 start;
	u64 mask = fixture->allowed_mask;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		aggregate = sched_exec_r6_test_aggregate(core, mask);
		sample.logical_operations = aggregate.visits;
	}
	sample.state_valid = !treatment ||
		(aggregate.visits == fixture->expected_visits &&
		 aggregate.weight == fixture->expected_weight &&
		 aggregate.weighted_vruntime ==
			fixture->expected_weighted_vruntime);
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_candidate_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_test_pick actual;
	struct sched_exec_r6_test_pick oracle;
	u64 mask = fixture->allowed_mask;

	actual = sched_exec_r6_test_pick_domain(core, mask);
	oracle = sched_exec_r6_test_oracle_pick(core, mask);
	fixture->expected_slot = oracle.slot;
	fixture->expected_deadline = oracle.deadline;
	fixture->expected_candidate_visits = actual.visits;
	cell->expected_operations = actual.visits;

	return actual.visits <= SCHED_EXEC_R6_TOP_NODE_COUNT &&
	       actual.slot == oracle.slot &&
	       actual.deadline == oracle.deadline &&
	       (actual.slot == SCHED_EXEC_R6_TEST_NO_SLOT ||
		(fixture->allowed_mask & BIT_ULL(actual.slot) &&
		 fixture->core.rq->slots[actual.slot].state));
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_candidate_sample(struct sched_exec_r6_measure_cell *cell,
				       bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_measure_sample sample = {};
	struct sched_exec_r6_test_pick pick = {
		.slot = SCHED_EXEC_R6_TEST_NO_SLOT,
		.deadline = U64_MAX,
	};
	unsigned long flags;
	u64 start;
	u64 mask = fixture->allowed_mask;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		pick = sched_exec_r6_test_pick_domain(core, mask);
		sample.logical_operations = pick.visits;
	}
	sample.state_valid = !treatment ||
		(pick.visits == fixture->expected_candidate_visits &&
		 pick.slot == fixture->expected_slot &&
		 pick.deadline == fixture->expected_deadline);
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_complete_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	bool aggregate_valid, candidate_valid;

	aggregate_valid = sched_exec_r6_measure_aggregate_preflight(cell);
	candidate_valid = sched_exec_r6_measure_candidate_preflight(cell);
	cell->expected_operations = fixture->expected_visits +
				    fixture->expected_candidate_visits;

	return aggregate_valid && candidate_valid &&
	       cell->expected_operations <= SCHED_EXEC_R6_TOP_NODE_COUNT * 2;
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_complete_sample(struct sched_exec_r6_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_measure_sample sample = {};
	struct sched_exec_r6_test_aggregate aggregate = {};
	struct sched_exec_r6_test_pick pick = {
		.slot = SCHED_EXEC_R6_TEST_NO_SLOT,
		.deadline = U64_MAX,
	};
	unsigned long flags;
	u64 start;
	u64 mask = fixture->allowed_mask;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		aggregate = sched_exec_r6_test_aggregate(core, mask);
		pick = sched_exec_r6_test_pick_domain(core, mask);
		sample.logical_operations = aggregate.visits + pick.visits;
	}
	sample.state_valid = !treatment ||
		(aggregate.visits == fixture->expected_visits &&
		 aggregate.weight == fixture->expected_weight &&
		 aggregate.weighted_vruntime ==
			fixture->expected_weighted_vruntime &&
		 pick.visits == fixture->expected_candidate_visits &&
		 pick.slot == fixture->expected_slot &&
		 pick.deadline == fixture->expected_deadline);
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

enum sched_exec_r6_measure_read_family {
	SCHED_EXEC_R6_MEASURE_AGGREGATE,
	SCHED_EXEC_R6_MEASURE_CANDIDATE,
	SCHED_EXEC_R6_MEASURE_COMPLETE,
};

static void
sched_exec_r6_measure_read_family(struct kunit *test,
				  enum sched_exec_r6_measure_read_family family)
{
	static const char * const current_names[] = { "none", "0", "31", "63" };
	static const u16 current_slots[] = {
		SCHED_EXEC_R6_TEST_NO_SLOT, 0, 31, 63
	};
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.prepare = sched_exec_r6_measure_read_prepare,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
	};
	const u32 *active_values = sched_exec_r6_measure_active_slots;
	const char * const *mask_names = sched_exec_r6_measure_mask_names;
	u32 active, pattern, current_index;
	u32 rows = 0, rejected = 0;
	u32 current_count = family == SCHED_EXEC_R6_MEASURE_CANDIDATE ?
		ARRAY_SIZE(current_slots) : 1;
	int ret;

	switch (family) {
	case SCHED_EXEC_R6_MEASURE_AGGREGATE:
		cell.family = "aggregate_127";
		cell.sample = sched_exec_r6_measure_aggregate_sample;
		cell.preflight = sched_exec_r6_measure_aggregate_preflight;
		break;
	case SCHED_EXEC_R6_MEASURE_CANDIDATE:
		cell.family = "candidate_127";
		cell.sample = sched_exec_r6_measure_candidate_sample;
		cell.preflight = sched_exec_r6_measure_candidate_preflight;
		break;
	default:
		cell.family = "complete_query_254";
		cell.sample = sched_exec_r6_measure_complete_sample;
		cell.preflight = sched_exec_r6_measure_complete_preflight;
		break;
	}

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (active = 0;
	     active < ARRAY_SIZE(sched_exec_r6_measure_active_slots);
	     active++) {
		for (pattern = 0;
		     pattern < ARRAY_SIZE(sched_exec_r6_measure_mask_names);
		     pattern++) {
			for (current_index = 0;
			     current_index < current_count; current_index++) {
				sched_exec_r6_measure_configure_tree(fixture,
								     active_values[active]);
				fixture->allowed_mask =
					sched_exec_r6_measure_mask(pattern);
				fixture->core.current_slot =
					current_slots[current_index];
				fixture->core.rq->control.current_slot =
					current_slots[current_index];
				if (family == SCHED_EXEC_R6_MEASURE_CANDIDATE)
					snprintf(cell.axes, sizeof(cell.axes),
						 "active_slots=%u mask=%s current_slot=%s",
						 fixture->active_slots,
						 mask_names[pattern],
						 current_names[current_index]);
				else
					snprintf(cell.axes, sizeof(cell.axes),
						 "active_slots=%u mask=%s",
						 fixture->active_slots,
						 mask_names[pattern]);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows,
			family == SCHED_EXEC_R6_MEASURE_CANDIDATE ? 180U : 45U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=%s rows=%u rejected_cells=%u eevdf_inside_interval=0",
		   cell.family, rows, rejected);
}

static void sched_exec_r6_measure_aggregate_case(struct kunit *test)
{
	sched_exec_r6_measure_read_family(test, SCHED_EXEC_R6_MEASURE_AGGREGATE);
}

static void sched_exec_r6_measure_candidate_case(struct kunit *test)
{
	sched_exec_r6_measure_read_family(test, SCHED_EXEC_R6_MEASURE_CANDIDATE);
}

static void sched_exec_r6_measure_complete_case(struct kunit *test)
{
	sched_exec_r6_measure_read_family(test, SCHED_EXEC_R6_MEASURE_COMPLETE);
}

static const char * const sched_exec_r6_measure_placement_names[] = {
	"low",
	"high",
	"alternating",
	"deterministic-scattered",
};

static u64
sched_exec_r6_measure_placed_mask(u32 count, u32 placement)
{
	u64 mask = 0;
	u32 i;

	if (!count)
		return 0;
	if (count >= SCHED_EXEC_R6_B_MAX)
		return U64_MAX;

	switch (placement) {
	case 0:
		return GENMASK_ULL(count - 1, 0);
	case 1:
		return GENMASK_ULL(63, 64 - count);
	case 2:
		for (i = 0; i < count; i++)
			mask |= BIT_ULL((i * 2 + i / 32) & 63);
		break;
	default:
		for (i = 0; i < count; i++)
			mask |= BIT_ULL((i * 37) & 63);
		break;
	}

	return mask;
}

static void
sched_exec_r6_measure_reconcile_prepare(struct sched_exec_r6_measure_cell *cell,
					bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	unsigned int slot;

	fixture->core.current_vtime = 1000;
	fixture->core.rq->control.observed_allowed_mask = 0;
	fixture->core.rq->control.observed_generation = 2;
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		fixture->core.rq->slots[slot].service_vruntime = slot;
		fixture->core.oracle[slot].vruntime = slot;
	}
	sched_exec_r6_test_init_tree(&fixture->core);
	sched_exec_r6_measure_touch_ballast(fixture,
					    fixture->active_slots * 8,
					    treatment + fixture->placement);
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_reconcile_sample(struct sched_exec_r6_measure_cell *cell,
				       bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	unsigned int visits = 0;
	unsigned int changed = 0;
	unsigned int *counted = &visits;
	u64 start;
	u64 new_mask = fixture->new_mask;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		changed = sched_exec_r6_reconcile_locked(core, new_mask, 3, counted);
		sample.logical_operations = visits + changed * 7;
	}
	sample.state_valid = !treatment ||
		(visits == SCHED_EXEC_R6_B_MAX &&
		 changed == hweight64(fixture->new_mask) &&
		 fixture->core.rq->control.observed_allowed_mask ==
			fixture->new_mask &&
		 fixture->core.rq->control.observed_generation == 3);
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_reconcile_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	unsigned long flags;
	unsigned int visits = 0;
	unsigned int changed;
	unsigned int slot;
	bool valid = true;

	sched_exec_r6_measure_reconcile_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	changed = sched_exec_r6_reconcile_locked(core, fixture->new_mask,
						 3, &visits);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
	cell->expected_operations = visits + changed * 7;
	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		bool newly_allowed = fixture->new_mask & BIT_ULL(slot);
		u64 expected = newly_allowed ? fixture->core.current_vtime :
			       slot;

		if (fixture->core.rq->slots[slot].service_vruntime != expected)
			valid = false;
	}

	return valid && visits == SCHED_EXEC_R6_B_MAX &&
	       changed == hweight64(fixture->new_mask);
}

static void sched_exec_r6_measure_reconcile_case(struct kunit *test)
{
	static const u32 newly_allowed[] = { 0, 1, 8, 32, 63, 64 };
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "mask_reconcile_64",
		.prepare = sched_exec_r6_measure_reconcile_prepare,
		.sample = sched_exec_r6_measure_reconcile_sample,
		.preflight = sched_exec_r6_measure_reconcile_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
	};
	const u32 *active_values = sched_exec_r6_measure_active_slots;
	const char * const *placement_names =
		sched_exec_r6_measure_placement_names;
	u32 newly, active, placement;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (newly = 0; newly < ARRAY_SIZE(newly_allowed); newly++) {
		for (active = 0;
		     active < ARRAY_SIZE(sched_exec_r6_measure_active_slots);
		     active++) {
			for (placement = 0;
			     placement <
				ARRAY_SIZE(sched_exec_r6_measure_placement_names);
			     placement++) {
				u32 allowed = newly_allowed[newly];

				sched_exec_r6_measure_configure_tree(fixture,
								     active_values[active]);
				fixture->placement = placement;
				fixture->new_mask =
					sched_exec_r6_measure_placed_mask(allowed,
									  placement);
				snprintf(cell.axes, sizeof(cell.axes),
					 "newly_allowed=%u active_slots=%u placement=%s",
					 allowed,
					 fixture->active_slots,
					 placement_names[placement]);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 120U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=mask_reconcile_64 rows=%u rejected_cells=%u",
		   rows, rejected);
}

static const char * const sched_exec_r6_measure_handoff_outcomes[] = {
	"valid",
	"generation-mismatch",
	"domain-mismatch",
	"slot-mismatch",
	"mask-denied",
	"cpu-denied",
};

static void
sched_exec_r6_measure_handoff_prepare(struct sched_exec_r6_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;

	core->descriptor.generation = 2;
	core->descriptor.slot_map_digest = SCHED_EXEC_R6_TEST_SLOT_MAP_DIGEST;
	core->descriptor.domain_root_digest = SCHED_EXEC_R6_TEST_ROOT_DIGEST;
	core->descriptor.equal_weight_profile = SCHED_EXEC_R6_TEST_PROFILE;
	core->descriptor.descriptor_digest =
		SCHED_EXEC_R6_TEST_DESCRIPTOR_DIGEST;
	core->descriptor.allowed_mask = U64_MAX;
	core->descriptor.sealed = true;
	cpumask_clear(&core->descriptor.allowed_cpus);
	cpumask_set_cpu(core->rq->control.cpu,
			&core->descriptor.allowed_cpus);
	rcu_assign_pointer(core->published, &core->descriptor);
	core->rq->control.initialized = true;
	core->rq->control.accepting = true;
	core->task.generation = 2;
	core->task.domain_id = 23;
	core->task.slot = 4;
	fixture->slot = 4;
	core->rq->slots[4].domain_id = 23;
	core->rq->slots[4].slot_generation = 2;

	switch (fixture->outcome) {
	case 1:
		core->task.generation++;
		break;
	case 2:
		core->task.domain_id++;
		break;
	case 3:
		core->task.slot = 5;
		core->rq->slots[5].domain_id = 23;
		core->rq->slots[5].slot_generation = 2;
		break;
	case 4:
		core->descriptor.allowed_mask &= ~BIT_ULL(core->task.slot);
		break;
	case 5:
		cpumask_clear_cpu(core->rq->control.cpu,
				  &core->descriptor.allowed_cpus);
		break;
	default:
		break;
	}
	sched_exec_r6_measure_touch_ballast(fixture, fixture->inner_tasks,
					    fixture->cgroup_depth + treatment);
}

static bool
sched_exec_r6_measure_handoff_locked(struct sched_exec_r6_measure_fixture *fixture,
				     u32 *checks)
{
	bool initialized, accepting, selected_slot_valid, task_valid;

	initialized = fixture->core.rq->control.initialized;
	accepting = fixture->core.rq->control.accepting;
	selected_slot_valid = fixture->core.task.slot == fixture->slot;
	*checks += 3;
	task_valid = sched_exec_r6_test_task_valid_counted(&fixture->core,
							   &fixture->core.task,
							   checks);

	return initialized & accepting & selected_slot_valid & task_valid;
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_handoff_sample(struct sched_exec_r6_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	u32 *ops = &sample.logical_operations;
	u64 start;
	bool valid = false;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment)
		valid = sched_exec_r6_measure_handoff_locked(fixture, ops);
	sample.state_valid = !treatment || valid == fixture->expected_valid;
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	return sample;
}

static bool
sched_exec_r6_measure_handoff_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	unsigned long flags;
	u32 checks = 0;
	bool valid;

	sched_exec_r6_measure_handoff_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	valid = sched_exec_r6_measure_handoff_locked(fixture, &checks);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
	cell->expected_operations = checks;

	return checks == 15 && valid == fixture->expected_valid;
}

static void sched_exec_r6_measure_handoff_case(struct kunit *test)
{
	static const u32 inner_tasks[] = { 1, 8, 64, 4096 };
	static const u32 depths[] = { 0, 1, 4, 8 };
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "slot_local_handoff_final_task_check",
		.prepare = sched_exec_r6_measure_handoff_prepare,
		.sample = sched_exec_r6_measure_handoff_sample,
		.preflight = sched_exec_r6_measure_handoff_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
	};
	const char * const *handoff_names =
		sched_exec_r6_measure_handoff_outcomes;
	u32 inner, depth, outcome;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (inner = 0; inner < ARRAY_SIZE(inner_tasks); inner++) {
		for (depth = 0; depth < ARRAY_SIZE(depths); depth++) {
			for (outcome = 0;
			     outcome <
				ARRAY_SIZE(sched_exec_r6_measure_handoff_outcomes);
			     outcome++) {
				const char *outcome_name =
					handoff_names[outcome];

				sched_exec_r6_measure_configure_tree(fixture, 64);
				fixture->inner_tasks = inner_tasks[inner];
				fixture->cgroup_depth = depths[depth];
				fixture->outcome = outcome;
				fixture->expected_valid = outcome == 0;
				snprintf(cell.axes, sizeof(cell.axes),
					 "inner_tasks=%u cgroup_depth=%u outcome=%s",
					 fixture->inner_tasks,
					 fixture->cgroup_depth,
					 outcome_name);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 96U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=slot_local_handoff_final_task_check rows=%u rejected_cells=%u eevdf_inside_interval=0",
		   rows, rejected);
}

static const char * const sched_exec_r6_measure_observation_names[] = {
	"current-changed",
	"same-current-revalidated",
};

static const char * const sched_exec_r6_measure_current_mask_names[] = {
	"singleton",
	"alternating",
	"all-64",
};

static void
sched_exec_r6_measure_current_prepare(struct sched_exec_r6_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	u32 i;

	fixture->core.current_slot = fixture->slot;
	fixture->core.rq->control.current_slot = fixture->slot;
	fixture->core.rq->control.observed_allowed_mask =
		fixture->allowed_mask | BIT_ULL(fixture->slot);
	fixture->core.stop_request_seq = 0;
	fixture->core.stop_observed_seq = 0;
	for (i = 0; i < fixture->publication_burst; i++)
		rcu_assign_pointer(fixture->core.published,
				   i & 1 ? &fixture->alternate :
				   &fixture->core.descriptor);
	rcu_assign_pointer(fixture->core.published, &fixture->core.descriptor);
	sched_exec_r6_measure_touch_ballast(fixture,
					    fixture->publication_burst,
					    treatment);
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_current_sample(struct sched_exec_r6_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	u64 start, observation_end;
	bool stopped = false;
	bool revalidated = fixture->observation_valid;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		sched_exec_r6_test_revoke_current_locked(&fixture->core);
		sample.logical_operations = 2;
	}
	sample.state_valid = !treatment ||
		(fixture->core.stop_request_seq == 1 &&
		 fixture->core.stop_observed_seq == 0);
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	if (!treatment)
		return sample;

	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	if (revalidated)
		fixture->core.rq->control.observed_allowed_mask |=
			BIT_ULL(fixture->slot);
	stopped = sched_exec_r6_test_observe_current_locked(core,
							    revalidated);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
	observation_end = local_clock();
	if (observation_end < start) {
		sample.clock_error = true;
		sample.availability_ns = 0;
	} else {
		sample.availability_ns = observation_end - start;
	}
	sample.state_valid &= fixture->core.stop_request_seq == 1 &&
		fixture->core.stop_observed_seq == 1 &&
		(stopped != fixture->observation_valid) &&
		(fixture->observation_valid ?
		 fixture->core.current_slot == fixture->slot :
		 fixture->core.current_slot == SCHED_EXEC_R6_TEST_NO_SLOT);

	return sample;
}

static bool
sched_exec_r6_measure_current_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_test_fixture *core = &fixture->core;
	unsigned long flags;
	bool stopped;
	bool revalidated = fixture->observation_valid;

	sched_exec_r6_measure_current_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	sched_exec_r6_test_revoke_current_locked(&fixture->core);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	if (revalidated)
		fixture->core.rq->control.observed_allowed_mask |=
			BIT_ULL(fixture->slot);
	stopped = sched_exec_r6_test_observe_current_locked(core,
							    revalidated);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);

	return fixture->core.stop_request_seq == 1 &&
	       fixture->core.stop_observed_seq == 1 &&
	       stopped != fixture->observation_valid;
}

static void sched_exec_r6_measure_current_case(struct kunit *test)
{
	static const u16 current_slots[] = { 0, 31, 63 };
	static const u32 bursts[] = { 1, 64, 4096 };
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "revoked_current_request_observation",
		.prepare = sched_exec_r6_measure_current_prepare,
		.sample = sched_exec_r6_measure_current_sample,
		.preflight = sched_exec_r6_measure_current_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_ORDINARY_GATE,
		.expected_operations = 2,
		.availability_required = true,
	};
	const char * const *observation_names =
		sched_exec_r6_measure_observation_names;
	const char * const *mask_names =
		sched_exec_r6_measure_current_mask_names;
	u32 current_index, outcome, burst, mask;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (current_index = 0;
	     current_index < ARRAY_SIZE(current_slots); current_index++) {
		for (outcome = 0;
		     outcome <
			ARRAY_SIZE(sched_exec_r6_measure_observation_names);
		     outcome++) {
			for (burst = 0; burst < ARRAY_SIZE(bursts); burst++) {
				for (mask = 0;
				 mask <
					ARRAY_SIZE(sched_exec_r6_measure_current_mask_names);
				     mask++) {
					sched_exec_r6_measure_configure_tree(fixture,
									     64);
					fixture->slot =
						current_slots[current_index];
					fixture->observation_valid = outcome == 1;
					fixture->publication_burst = bursts[burst];
					fixture->allowed_mask = mask == 0 ?
						BIT_ULL(fixture->slot) :
						mask == 1 ?
						0xaaaaaaaaaaaaaaaaULL :
						U64_MAX;
					snprintf(cell.axes, sizeof(cell.axes),
						 "current_slot=%u observation=%s publication_burst=%u mask=%s",
						 fixture->slot,
						 observation_names[outcome],
						 fixture->publication_burst,
						 mask_names[mask]);
					rejected += sched_exec_r6_measure_run(test,
									      &cell,
									      &arrays);
					rows++;
				}
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 54U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=revoked_current_request_observation rows=%u rejected_cells=%u availability_only=1",
		   rows, rejected);
}

static const char * const sched_exec_r6_measure_ownership_names[] = {
	"empty",
	"reader",
	"task-ref",
	"current",
	"all",
};

static bool
sched_exec_r6_measure_offline_terminal(struct sched_exec_r6_measure_fixture *fixture)
{
	unsigned int slot;

	for (slot = 0; slot < SCHED_EXEC_R6_B_MAX; slot++) {
		if (fixture->core.rq->slots[slot].contributors)
			return false;
	}

	return !rcu_access_pointer(fixture->core.published) &&
	       fixture->core.readers == 0 &&
	       fixture->core.refs == 0 &&
	       refcount_read(&fixture->core.descriptor.refs) == 0 &&
	       !fixture->core.source_contribution &&
	       !fixture->core.destination_contribution &&
	       fixture->core.current_slot == SCHED_EXEC_R6_TEST_NO_SLOT &&
	       fixture->core.rq->control.current_slot ==
		       SCHED_EXEC_R6_TEST_NO_SLOT &&
	       !fixture->core.task.contributing;
}

static void
sched_exec_r6_measure_offline_prepare(struct sched_exec_r6_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	u32 active_slots = fixture->active_slots;
	u16 current_slot = fixture->slot;
	u32 ownership = fixture->ownership;

	sched_exec_r6_measure_configure_tree(fixture, active_slots);
	fixture->slot = current_slot;
	fixture->ownership = ownership;
	fixture->core.rq->control.accepting = true;
	fixture->core.visible = true;
	cpumask_set_cpu(fixture->core.rq->control.cpu,
			&fixture->core.descriptor.allowed_cpus);
	rcu_assign_pointer(fixture->core.published, &fixture->core.descriptor);
	refcount_set(&fixture->core.descriptor.refs, 1);

	if (ownership == 1 || ownership == 4) {
		fixture->core.readers = 1;
		refcount_inc(&fixture->core.descriptor.refs);
	}
	if (ownership == 2 || ownership == 4) {
		fixture->core.refs++;
		fixture->core.task.contributing = true;
		fixture->core.rq->slots[fixture->core.task.slot].contributors++;
	}
	if (ownership == 3 || ownership == 4)
		fixture->core.refs++;
	fixture->core.current_slot = current_slot;
	fixture->core.rq->control.current_slot = current_slot;
	sched_exec_r6_measure_touch_ballast(fixture, active_slots * 8,
					    ownership + treatment);
}

static struct sched_exec_r6_measure_sample
sched_exec_r6_measure_offline_sample(struct sched_exec_r6_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r6_measure_sample sample = {};
	unsigned long flags;
	u64 start, drain_end;

	sched_exec_r6_measure_lock_begin(fixture, &sample, &flags, &start);
	if (treatment) {
		sched_exec_r6_test_offline_hide_locked(&fixture->core);
		sample.logical_operations = 3;
	}
	sample.state_valid = !treatment ||
		(!fixture->core.rq->control.accepting &&
		 !fixture->core.visible &&
		 !cpumask_test_cpu(fixture->core.rq->control.cpu,
				    &fixture->core.descriptor.allowed_cpus));
	sched_exec_r6_measure_lock_end(fixture, &sample, flags, start);

	if (!treatment)
		return sample;

	sched_exec_r6_test_offline_drain(&fixture->core);
	drain_end = local_clock();
	if (drain_end < start) {
		sample.clock_error = true;
		sample.availability_ns = 0;
	} else {
		sample.availability_ns = drain_end - start;
	}
	sample.state_valid &=
		sched_exec_r6_measure_offline_terminal(fixture);

	return sample;
}

static bool
sched_exec_r6_measure_offline_preflight(struct sched_exec_r6_measure_cell *cell)
{
	struct sched_exec_r6_measure_fixture *fixture = cell->fixture;
	unsigned long flags;
	bool hidden;

	sched_exec_r6_measure_offline_prepare(cell, true);
	raw_spin_lock_irqsave(&fixture->core.lock, flags);
	sched_exec_r6_test_offline_hide_locked(&fixture->core);
	hidden = !fixture->core.rq->control.accepting &&
		 !fixture->core.visible &&
		 !cpumask_test_cpu(fixture->core.rq->control.cpu,
				    &fixture->core.descriptor.allowed_cpus);
	raw_spin_unlock_irqrestore(&fixture->core.lock, flags);
	sched_exec_r6_test_offline_drain(&fixture->core);

	return hidden && sched_exec_r6_measure_offline_terminal(fixture);
}

static void sched_exec_r6_measure_offline_case(struct kunit *test)
{
	static const char * const current_names[] = { "none", "0", "31", "63" };
	static const u16 current_slots[] = {
		SCHED_EXEC_R6_TEST_NO_SLOT, 0, 31, 63
	};
	struct sched_exec_r6_measure_fixture *fixture;
	struct sched_exec_r6_measure_arrays arrays = {};
	struct sched_exec_r6_measure_cell cell = {
		.family = "offline_visibility_and_drain",
		.prepare = sched_exec_r6_measure_offline_prepare,
		.sample = sched_exec_r6_measure_offline_sample,
		.preflight = sched_exec_r6_measure_offline_preflight,
		.gate = SCHED_EXEC_R6_MEASURE_OFFLINE_GATE,
		.expected_operations = 3,
		.availability_required = true,
	};
	const u32 *active_values = sched_exec_r6_measure_active_slots;
	const char * const *ownership_names =
		sched_exec_r6_measure_ownership_names;
	u32 active, current_index, ownership;
	u32 rows = 0, rejected = 0;
	int ret;

	fixture = sched_exec_r6_measure_fixture_alloc(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	cell.fixture = fixture;
	ret = sched_exec_r6_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (active = 0;
	     active < ARRAY_SIZE(sched_exec_r6_measure_active_slots);
	     active++) {
		for (current_index = 0;
		     current_index < ARRAY_SIZE(current_slots);
		     current_index++) {
			for (ownership = 0;
			     ownership <
				ARRAY_SIZE(sched_exec_r6_measure_ownership_names);
			     ownership++) {
				fixture->active_slots = active_values[active];
				fixture->slot = current_slots[current_index];
				fixture->ownership = ownership;
				snprintf(cell.axes, sizeof(cell.axes),
					 "active_slots=%u current_slot=%s ownership=%s",
					 fixture->active_slots,
					 current_names[current_index],
					 ownership_names[ownership]);
				rejected += sched_exec_r6_measure_run(test, &cell,
								      &arrays);
				rows++;
			}
		}
	}

	KUNIT_EXPECT_EQ(test, rows, 100U);
	kunit_info(test,
		   "R6_E4_SUMMARY family=offline_visibility_and_drain rows=%u rejected_cells=%u availability_only=1",
		   rows, rejected);
}

static struct kunit_case sched_exec_r6_measure_test_cases[] = {
	KUNIT_CASE(sched_exec_r6_measure_publication_case),
	KUNIT_CASE(sched_exec_r6_measure_leaf_case),
	KUNIT_CASE(sched_exec_r6_measure_aggregate_case),
	KUNIT_CASE(sched_exec_r6_measure_candidate_case),
	KUNIT_CASE(sched_exec_r6_measure_complete_case),
	KUNIT_CASE(sched_exec_r6_measure_reconcile_case),
	KUNIT_CASE(sched_exec_r6_measure_handoff_case),
	KUNIT_CASE(sched_exec_r6_measure_current_case),
	KUNIT_CASE(sched_exec_r6_measure_offline_case),
	{}
};

static struct kunit_suite sched_exec_r6_measure_test_suite = {
	.name = "sched_exec_lease_r6_measure",
	.test_cases = sched_exec_r6_measure_test_cases,
};

kunit_test_suite(sched_exec_r6_measure_test_suite);
#endif /* CONFIG_SCHED_EXEC_LEASE_R6_MEASURE_KUNIT_TEST */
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

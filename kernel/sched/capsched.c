// SPDX-License-Identifier: GPL-2.0
/*
 * CapSched-Linux scheduler capability scaffolding.
 *
 * This translation unit is intentionally inert. It gives CONFIG_CAPSCHED a
 * build-visible kernel namespace without changing scheduler behavior.
 *
 * Slice 0B keeps all CapSched authority objects opaque. No scheduler hook,
 * endpoint hook, monitor activation, task layout change, or user ABI lives
 * here.
 */

#include <linux/capsched.h>

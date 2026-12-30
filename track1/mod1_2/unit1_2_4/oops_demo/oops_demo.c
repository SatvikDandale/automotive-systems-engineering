// SPDX-License-Identifier: MIT
/* Mode 1 (Guided Hand-Type): Deliberate Kernel NULL-Pointer Oops Demo (Unit 1.2.4)
 * Usage inside QEMU:
 *   insmod oops_demo.ko            -> loads safely (no crash)
 *   insmod oops_demo.ko trigger=1  -> triggers EL1 NULL deref Oops for post-mortem decode
 */

#include <linux/init.h>
#include <linux/module.h>

static bool trigger;
module_param(trigger, bool, 0444);
MODULE_PARM_DESC(trigger, "Set to 1 to trigger a deliberate NULL pointer oops");

/* noinline ensures trigger_null_deref appears cleanly as its own frame in the Oops PC */
static noinline void trigger_null_deref(void)
{
	volatile int *bad_ptr = NULL;

	pr_alert("oops_demo: about to dereference NULL pointer in EL1...\n");
	*bad_ptr = 0xDEADBEEF; /* <-- gdb-multiarch / addr2line should point RIGHT HERE! */
}

static int __init oops_demo_init(void)
{
	pr_info("oops_demo: loaded (trigger=%d)\n", trigger);
	if (trigger)
		trigger_null_deref();
	return 0;
}

static void __exit oops_demo_exit(void)
{
	pr_info("oops_demo: unloaded cleanly\n");
}

module_init(oops_demo_init);
module_exit(oops_demo_exit);

MODULE_LICENSE("Dual MIT/GPL");
MODULE_AUTHOR("Automotive Systems Lab");
MODULE_DESCRIPTION("Unit 1.2.4 Deliberate Oops Forensics Demo");

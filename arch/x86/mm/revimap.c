// SPDX-License-Identifier: GPL-2.0
#include <linux/mm.h>
#include <linux/compat.h>
#include <linux/mman.h>
#include <linux/sched.h>
#include <asm/revimap.h>
#include <asm/msr.h>

/* Native page-table observers see an absent entry for the custom radix.
 * Mutating paths must use the resident backend, never allocate through this. */
pgd_t revimap_unwalkable_pgd;

void *revimap_perf_alloc(struct mm_struct *mm)
{
	return revimap_resident_alloc(mm);
}

void revimap_perf_free(struct mm_struct *mm)
{
	revimap_resident_free(mm->perf_root);
	mm->perf_root = NULL;
}

void revimap_load_perf_root(void *root)
{
	struct revimap_resident *s = root;
	wrmsrl(MSR_REVIMAP_PERF_ROOT, s ? s->root : 0);
	wrmsrl(MSR_REVIMAP_CONFIG, s ? s->mm->revimap_flags : REVIMAP_DEFAULT_FLAGS);
}

unsigned long revimap_auto_classify_mmap(struct file *file, unsigned long len,
		unsigned long prot, unsigned long flags)
{
	if (in_compat_syscall() || (current->mm && (current->mm->def_flags & VM_LOCKED)) || file || (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE | MAP_STACK | MAP_GROWSDOWN | MAP_32BIT |
		MAP_SHARED | MAP_LOCKED | MAP_HUGETLB | MAP_PERFORMANCE | MAP_SECURITY)) ||
	    (current->mm && current->mm->revimap_policy == REVIMAP_POLICY_LEGACY))
		return 0;
	/* Only mappings whose entire VMA is representable by 64 KiB leaves. */
	if (len && !(len & REVIMAP_PERF_OFFSET_MASK))
		return MAP_PERFORMANCE;
	return 0;
}

/* Validate all affected Performance VMAs before any VMA mutation. */
int revimap_check_partial(struct mm_struct *mm, unsigned long start,
		unsigned long end)
{
	struct vm_area_struct *vma;
	for (vma = find_vma(mm, start); vma && vma->vm_start < end; vma = vma->vm_next)
		if (revimap_is_performance(vma->vm_start) &&
		    ((max(start, vma->vm_start) | min(end, vma->vm_end)) & REVIMAP_PERF_OFFSET_MASK))
			return -EINVAL;
	return 0;
}

/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_X86_REVIMAP_H
#define _ASM_X86_REVIMAP_H

#include <linux/types.h>
#include <linux/mm_types.h>
#include <asm/pgtable_types.h>

#include <asm/revimap_radix64k.h>
/* Canonical 48-bit Legacy, canonical 55-bit Performance, full-width Security. */
enum revimap_segment { SEG_LEGACY, SEG_PERFORMANCE, SEG_SECURITY };

/* Segment enable flags for mm_struct.revimap_flags */
#define REVIMAP_SEG_LEGACY_EN		(1U << 0)
#define REVIMAP_SEG_PERFORMANCE_EN	(1U << 1)
#define REVIMAP_SEG_SECURITY_EN		(1U << 2)

/* Default: Legacy always enabled, Performance and Security opt-in */
#define REVIMAP_DEFAULT_FLAGS	(REVIMAP_SEG_LEGACY_EN)

/* Per-process allocation policy constants */
#define REVIMAP_POLICY_DEFAULT	0  /* Eligible private anonymous mappings → Perf */
#define REVIMAP_POLICY_ALLPERF	1  /* Eligible private anonymous mappings → Performance */
#define REVIMAP_POLICY_LEGACY	2  /* Disable auto-routing, everything Legacy */

#define REVIMAP_PERF_VA_START REVIMAP_PERF_LOW_START
#define REVIMAP_PERF_VA_END REVIMAP_PERF_LOW_END
#define REVIMAP_SEC_VA_START REVIMAP_SECURITY_START
#define REVIMAP_SEC_VA_END REVIMAP_SECURITY_END

static __always_inline enum revimap_segment revimap_classify_va(unsigned long va)
{
	return revimap_segment64k(va);
}

static __always_inline bool revimap_is_legacy(unsigned long va)
{
	return revimap_classify_va(va) == SEG_LEGACY;
}

static __always_inline bool revimap_is_performance(unsigned long va)
{
	return revimap_classify_va(va) == SEG_PERFORMANCE;
}

static __always_inline bool revimap_is_security(unsigned long va)
{
	return revimap_classify_va(va) == SEG_SECURITY;
}

/* MSR numbers for segment control registers */
#define MSR_REVIMAP_PERF_ROOT	0x00004200
#define MSR_REVIMAP_CONFIG	0x00004201

#ifdef CONFIG_X86_64_REVIMAP

struct mm_struct;
struct file;
struct vm_area_struct;
struct ECPT_desc;
typedef struct ECPT_desc ECPT_desc_t;

/* Core REVIMAP functions (implemented in arch/x86/mm/revimap.c) */
int revimap_check_partial(struct mm_struct *mm, unsigned long start, unsigned long end);
void *revimap_perf_alloc(struct mm_struct *mm);
void revimap_perf_free(struct mm_struct *mm);
void revimap_load_perf_root(void *perf_root);

/* Security segment (ECPT) functions (implemented in arch/x86/mm/ECPT.c) */
ECPT_desc_t *ecpt_desc_alloc(struct mm_struct *mm);
void ecpt_desc_free(struct mm_struct *mm);
void ecpt_load_user_ways(ECPT_desc_t *ecpt);

/* OS allocation policy auto-classification */
unsigned long revimap_auto_classify_mmap(struct file *file, unsigned long len,
					 unsigned long prot, unsigned long flags);

/* Private resident backend; not an FPT descriptor or a native huge PMD. */
struct revimap_resident {
	struct mm_struct *mm;
	unsigned long long root;
};
struct revimap_resident *revimap_resident_alloc(struct mm_struct *mm);
void revimap_resident_free(struct revimap_resident *state);
vm_fault_t revimap_resident_fault(struct revimap_resident *state,
		struct vm_area_struct *vma, unsigned long address, unsigned int flags);
/* Caller holds mmap write lock(s), and brackets mutations with MMU notifiers.
 * Fork destination must be a fresh unpublished mm. Failed forks must destroy it.
 */
int revimap_resident_fork(struct revimap_resident *dst,
		struct revimap_resident *src, struct vm_area_struct *vma);
int revimap_resident_unmap(struct revimap_resident *state,
		unsigned long start, unsigned long end);
int revimap_resident_protect(struct revimap_resident *state,
		unsigned long start, unsigned long end, pgprot_t prot);
/* Security uses resident 4 KiB backing and the original EMT ECPT implementation. */
vm_fault_t revimap_security_fault(struct vm_area_struct *vma,
		unsigned long address, unsigned int flags);
int revimap_security_fork(struct vm_area_struct *dst, struct vm_area_struct *src);
void revimap_security_change(struct mm_struct *mm, unsigned long start,
		unsigned long end, bool unmap, pgprot_t prot);

#endif /* CONFIG_X86_64_REVIMAP */

#endif /* _ASM_X86_REVIMAP_H */

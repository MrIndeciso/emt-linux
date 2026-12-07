/* SPDX-License-Identifier: GPL-2.0 */
#ifndef REVIMAP_RADIX64K_H
#define REVIMAP_RADIX64K_H
/* SPDX-License-Identifier: GPL-2.0 */
#ifndef REVIMAP_GEOMETRY_H
#define REVIMAP_GEOMETRY_H

/* REVIMAP 64 KiB Performance contract. No native x86 huge-PMD assumptions. */
#define REVIMAP_PERF_SHIFT 16
#define REVIMAP_PERF_INDEX_BITS 13
#define REVIMAP_PERF_LEVELS 3
#define REVIMAP_PERF_ENTRIES 8192U
#define REVIMAP_PERF_BYTES 65536ULL
#define REVIMAP_PERF_OFFSET_MASK (REVIMAP_PERF_BYTES - 1)
#define REVIMAP_PERF_PHYS_MASK 0x000fffffffff0000ULL
#define REVIMAP_PERF_LOW_START 0x0000800000000000ULL
#define REVIMAP_PERF_LOW_END 0x003fffffffffffffULL
#define REVIMAP_SECURITY_START 0x0040000000000000ULL
#define REVIMAP_SECURITY_END 0xffbfffffffffffffULL
#define REVIMAP_PERF_HIGH_START 0xffc0000000000000ULL
#define REVIMAP_PERF_HIGH_END 0xffff7fffffffffffULL
#define REVIMAP_KERNEL_START 0xffff800000000000ULL

static inline int revimap_canonical(unsigned long long va, unsigned int bits)
{
	unsigned long long high = va >> (bits - 1);
	return high == 0 || high == (~0ULL >> (bits - 1));
}

/* Wire-independent IDs: Legacy=0, Performance=1, Security=2. */
static inline unsigned int revimap_segment64k(unsigned long long va)
{
	return revimap_canonical(va, 48) ? 0 :
	       revimap_canonical(va, 55) ? 1 : 2;
}

static inline unsigned int revimap_perf_index(unsigned long long va,
					     unsigned int level)
{
	return (va >> (42 - 13 * level)) & (REVIMAP_PERF_ENTRIES - 1);
}

/* A range must be nonempty, wholly userspace, and stay in one segment. */
static inline int revimap_user_range64k(unsigned long long va,
				       unsigned long long size)
{
	unsigned long long end;
	if (!size || va >= REVIMAP_KERNEL_START ||
	    size > REVIMAP_KERNEL_START - va)
		return 0;
	end = va + size - 1;
	/* Equal endpoint IDs alone would allow crossing intervening segments. */
	if (va <= 0x00007fffffffffffULL)
		return end <= 0x00007fffffffffffULL;
	if (va <= REVIMAP_PERF_LOW_END)
		return end <= REVIMAP_PERF_LOW_END;
	if (va <= REVIMAP_SECURITY_END)
		return end <= REVIMAP_SECURITY_END;
	return end <= REVIMAP_PERF_HIGH_END;
}
#endif


/*
 * Caller holds its mm table lock. Allocation callbacks must not sleep under
 * that lock: prepare candidate blocks first, then publish/revalidate.
 * All nodes are zeroed, aligned 64 KiB blocks. PA zero is reserved as failure.
 * This layer never changes leaf permissions or releases mapped data.
 */
struct revimap_radix64k_ops {
	void *context;
	unsigned long long (*alloc)(void *context);
	void (*release)(void *context, unsigned long long pa);
	unsigned long long *(*table)(void *context, unsigned long long pa);
};

#define REVIMAP_RADIX64K_PRESENT 1ULL
#define REVIMAP_RADIX64K_TABLE_FLAGS 7ULL

static inline int revimap_radix64k_valid_pa(unsigned long long pa)
{
	return pa && !(pa & ~REVIMAP_PERF_PHYS_MASK);
}

/* Returns zero on a malformed root/table, missing path, or allocation failure.
 * Newly allocated nodes are rolled back on failure; existing nodes survive.
 */
static inline unsigned long long *
revimap_radix64k_leaf(struct revimap_radix64k_ops *ops,
		     unsigned long long root, unsigned long long va, int create,
		     unsigned long long reads[REVIMAP_PERF_LEVELS])
{
	unsigned long long *table, *entry, *published[2];
	unsigned long long blocks[2], pa = root;
	unsigned int level, count = 0;
	if (!revimap_radix64k_valid_pa(root) || revimap_segment64k(va) != 1)
		return 0;
	for (level = 0; level < REVIMAP_PERF_LEVELS; level++) {
		table = ops->table(ops->context, pa);
		if (!table)
			goto rollback;
		entry = table + revimap_perf_index(va, level);
		if (reads)
			reads[level] = pa + 8 * revimap_perf_index(va, level);
		if (level == REVIMAP_PERF_LEVELS - 1)
			return entry;
		if (!*entry && create) {
			pa = ops->alloc(ops->context);
			if (!revimap_radix64k_valid_pa(pa)) {
				if (pa)
					ops->release(ops->context, pa);
				goto rollback;
			}
			published[count] = entry;
			blocks[count++] = pa;
			*entry = pa | REVIMAP_RADIX64K_TABLE_FLAGS;
		}
		/* No large leaves, software tags, or misaligned next-level PAs. */
		if (!(*entry & REVIMAP_RADIX64K_PRESENT) ||
		    (*entry & ~(REVIMAP_PERF_PHYS_MASK | 0x800000000000003fULL)))
			goto rollback;
		pa = *entry & REVIMAP_PERF_PHYS_MASK;
		if (!revimap_radix64k_valid_pa(pa))
			goto rollback;
	}
rollback:
	while (count) {
		--count;
		*published[count] = 0;
		ops->release(ops->context, blocks[count]);
	}
	return 0;
}
#endif

/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _ASM_X86_REVIMAP_PGTABLE_H
#define _ASM_X86_REVIMAP_PGTABLE_H
#ifdef CONFIG_X86_64_REVIMAP
#include <asm/revimap.h>
extern pgd_t revimap_unwalkable_pgd;
/* Performance mutations are dispatched before any native page-table walk. */
static inline pgd_t *pgd_offset_map_with_mm(struct mm_struct *mm,
		 unsigned long addr)
{
	if (revimap_is_legacy(addr))
		return pgd_offset(mm, addr);
	if (revimap_is_security(addr))
		return pgd_offset_ecpt(mm, addr);
	return &revimap_unwalkable_pgd;
}
static inline p4d_t *p4d_offset_map_with_mm(struct mm_struct *mm,
		pgd_t *pgd, unsigned long addr)
{
	if (revimap_is_legacy(addr))
		return p4d_offset(pgd, addr);
	if (revimap_is_security(addr))
		return p4d_offset_ecpt(mm, addr);
	return NULL;
}
static inline pud_t *pud_offset_map_with_mm(struct mm_struct *mm,
		p4d_t *p4d, unsigned long addr)
{
	if (revimap_is_legacy(addr))
		return pud_offset(p4d, addr);
	if (revimap_is_security(addr))
		return pud_offset_ecpt(mm, addr);
	return NULL;
}
static inline pmd_t *pmd_offset_map_with_mm(struct mm_struct *mm,
		pud_t *pud, unsigned long addr)
{
	if (revimap_is_legacy(addr))
		return pmd_offset(pud, addr);
	if (revimap_is_security(addr))
		return pmd_offset_ecpt(mm, addr);
	return NULL;
}
static inline pte_t *pte_offset_map_with_mm(struct mm_struct *mm,
		pmd_t *pmd, unsigned long addr)
{
	if (revimap_is_legacy(addr))
		return pte_offset_kernel(pmd, addr);
	if (revimap_is_security(addr))
		return pte_offset_ecpt(mm, addr);
	return NULL;
}
#endif
#endif

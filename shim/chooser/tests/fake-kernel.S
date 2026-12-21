/*
 * A stand-in for the stock Android kernel, for qemu-chain-test.sh: an arm64 Image (Linux's header) that says on QEMU's
 * PL011 how it was entered, and powers the machine off. One line:
 *
 *   STOCK-KERNEL EL<n> mmu=<0|1> fdt=<ok|bad> regs=<ok|bad>
 *
 * fdt: x0 points at a device tree's magic; regs: x1-x3 are zero (Linux's arm64 boot protocol).
 */
	.text
	.globl	_start
_start:
	b	go
	.long	0
	.quad	0                       /* text_offset */
	.quad	_end - _start           /* image_size */
	.quad	0xa                     /* little endian, 4 KB pages, anywhere in RAM */
	.quad	0, 0, 0
	.ascii	"ARM\x64"
	.long	0
go:
	mov	x20, x0
	orr	x21, x1, x2
	orr	x21, x21, x3
	mov	x19, #0x09000000        /* QEMU virt's PL011 */
	adr	x0, banner
	bl	puts
	mrs	x22, CurrentEL
	lsr	x22, x22, #2
	add	w0, w22, #'0'
	strb	w0, [x19]
	adr	x0, s_mmu
	bl	puts
	cmp	x22, #2
	b.ne	1f
	mrs	x1, sctlr_el2
	b	2f
1:	mrs	x1, sctlr_el1
2:	and	w0, w1, #1
	add	w0, w0, #'0'
	strb	w0, [x19]
	adr	x0, s_fdt
	bl	puts
	ldr	w1, [x20]
	movz	w2, #0xedfe, lsl #16    /* 0xd00dfeed, big endian, as a little-endian load reads it */
	movk	w2, #0x0dd0
	cmp	w1, w2
	bl	okbad
	adr	x0, s_regs
	bl	puts
	cmp	x21, #0
	bl	okbad
	mov	w0, #'\n'
	strb	w0, [x19]
	movz	w0, #0x8400, lsl #16    /* PSCI SYSTEM_OFF: by SMC from EL2, by HVC from EL1, as QEMU answers them */
	movk	w0, #0x0008
	cmp	x22, #2
	b.ne	3f
	smc	#0
3:	hvc	#0
4:	wfe
	b	4b

okbad:
	adr	x0, s_ok
	adr	x1, s_bad
	csel	x0, x0, x1, eq
puts:
	ldrb	w1, [x0], #1
	cbz	w1, 5f
	strb	w1, [x19]
	b	puts
5:	ret

banner:	.asciz	"STOCK-KERNEL EL"
s_mmu:	.asciz	" mmu="
s_fdt:	.asciz	" fdt="
s_regs:	.asciz	" regs="
s_ok:	.asciz	"ok"
s_bad:	.asciz	"bad"
	.balign	4096
_end:

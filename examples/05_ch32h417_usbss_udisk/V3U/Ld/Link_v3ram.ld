/* Pure-RAM link map for the CH32H417 V3F (hart0) USBSS HOST demo.
 *
 * The RVSWIO debug path can drive hart0 reliably but flash reads on the target
 * come back as stale abstract-data0 leftovers, so the whole image (vectors,
 * code, data, bss, stack) is placed in the 96K block at 0x20100000 and the
 * debugger downloads it there.  Every LMA is identical to its VMA, which turns
 * the startup copy loops into harmless self-copies.
 *
 *   0x20100000 .. 0x20117FFF  RAM   image + heap + 2K stack
 *   0x20118000 .. 0x20119FFF  SSMAIL USBSS HOST mailbox (fixed address)
 */
ENTRY( _start )

__stack_size = 2048;

PROVIDE( _stack_size = __stack_size );

MEMORY
{
	RAM    (xrw) : ORIGIN = 0x20100000, LENGTH = 0x18000
	SSMAIL (xrw) : ORIGIN = 0x20118000, LENGTH = 8K
}

SECTIONS
{
	.init :
	{
		_sinit = .;
		. = ALIGN(4);
		KEEP(*(SORT_NONE(.init)))
		. = ALIGN(4);
		_einit = .;
	} >RAM AT>RAM

	.loadcodelalign :
	{
		. = ALIGN(4);
		PROVIDE( _loadcode_lma = . );
	} >RAM AT>RAM

	.loadcode :
	{
		PROVIDE( _loadcode_vma_start = . );
		*(.load);
		. = ALIGN(4);
		PROVIDE( _loadcode_vma_end = . );
	} >RAM AT>RAM

	.highcodelalign :
	{
		. = ALIGN(0x400);
		PROVIDE( _highcode_lma = . );
	} >RAM AT>RAM

	.highcode :
	{
		PROVIDE( _highcode_vma_start = . );
		*(.vector);
		KEEP(*(SORT_NONE(.vector_handler)))
		*(.text)
		*(.text.*)
		*(.rodata)
		*(.rodata*)
		*(.sdata2.*)
		*(.glue_7)
		*(.glue_7t)
		*(.gnu.linkonce.t.*)
		. = ALIGN(4);
		PROVIDE( _highcode_vma_end = . );
	} >RAM AT>RAM

	.text :
	{
		. = ALIGN(4);
		KEEP(*(SORT_NONE(.handle_reset)))
		. = ALIGN(4);
	} >RAM AT>RAM

	.highcodelalign1 :
	{
		. = ALIGN(4);
		PROVIDE( _highcode_lma1 = . );
	} >RAM AT>RAM

	.fini :
	{
		PROVIDE( _highcode_vma_start1 = . );
		KEEP(*(SORT_NONE(.fini)))
		. = ALIGN(4);
	} >RAM AT>RAM

	PROVIDE( _etext = . );

	.preinit_array  :
	{
		PROVIDE_HIDDEN (__preinit_array_start = .);
		KEEP (*(.preinit_array))
		PROVIDE_HIDDEN (__preinit_array_end = .);
	} >RAM AT>RAM

	.init_array     :
	{
		PROVIDE_HIDDEN (__init_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
		KEEP (*(.init_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .ctors))
		PROVIDE_HIDDEN (__init_array_end = .);
	} >RAM AT>RAM

	.fini_array     :
	{
		PROVIDE_HIDDEN (__fini_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
		KEEP (*(.fini_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .dtors))
		PROVIDE_HIDDEN (__fini_array_end = .);
	} >RAM AT>RAM

	.ctors          :
	{
		KEEP (*crtbegin.o(.ctors))
		KEEP (*crtbegin?.o(.ctors))
		KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .ctors))
		KEEP (*(SORT(.ctors.*)))
		KEEP (*(.ctors))
	} >RAM AT>RAM

	.dtors          :
	{
		KEEP (*crtbegin.o(.dtors))
		KEEP (*crtbegin?.o(.dtors))
		KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .dtors))
		KEEP (*(SORT(.dtors.*)))
		KEEP (*(.dtors))
		. = ALIGN(4);
		PROVIDE( _highcode_vma_end1 = . );
	} >RAM AT>RAM

	.dalign :
	{
		. = ALIGN(4);
		PROVIDE( _data_vma = . );
	} >RAM AT>RAM

	.dlalign :
	{
		PROVIDE( _data_lma = . );
	} >RAM AT>RAM

	.data :
	{
		*(.gnu.linkonce.r.*)
		*(.data .data.*)
		*(.gnu.linkonce.d.*)
		. = ALIGN(8);
		PROVIDE( __global_pointer$ = . + 0x800 );
		*(.sdata .sdata.*)
		*(.sdata2.*)
		*(.gnu.linkonce.s.*)
		. = ALIGN(8);
		*(.srodata.cst16)
		*(.srodata.cst8)
		*(.srodata.cst4)
		*(.srodata.cst2)
		*(.srodata .srodata.*)
		. = ALIGN(4);
		PROVIDE( _edata = .);
	} >RAM AT>RAM

	.bss :
	{
		. = ALIGN(4);
		PROVIDE( _sbss = . );
		*(.sbss*)
		*(.gnu.linkonce.sb.*)
		*(.bss*)
		*(.gnu.linkonce.b.*)
		*(COMMON*)
		. = ALIGN(4);
		PROVIDE( _ebss = . );
	} >RAM AT>RAM

	PROVIDE( _end = _ebss );
	PROVIDE( end = . );

	.stack ORIGIN(RAM) + LENGTH(RAM) - __stack_size :
	{
		PROVIDE( _heap_end = . );
		. = ALIGN(4);
		PROVIDE( _susrstack = . );
		. = . + __stack_size;
		PROVIDE( _eusrstack = . );
	} >RAM
}
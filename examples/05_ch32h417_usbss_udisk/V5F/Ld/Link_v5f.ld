ENTRY( _start )

__stack_size = 2048;
PROVIDE( _stack_size = __stack_size );

MEMORY
{
    /* DTCM SRAM at 0x200E0000: SymbIO ring buffer */
    AXISRAM (xrw)  : ORIGIN = 0x200E0000, LENGTH = 8K
    /* DTCM SRAM at 0x200DC000: USBSS HOST (调试器可达; 0x200E2000 属 V5F DTCM, V5F 复位时调试器不可达) 观测邮箱 (SWD 直读, NOLOAD) */
    SSMAIL  (xrw)  : ORIGIN = 0x200DC000, LENGTH = 8K
    /* FLASH zero-wait, loaded into RAM_CODE */
    FLASH (rx)     : ORIGIN = 0x00000000, LENGTH = 128K
    /* ITCM RAM 128KB: running code */
    RAM_CODE (xrw) : ORIGIN = 0x200A0000, LENGTH = 128K
    /* DTCM RAM: .data .bss stack (up to 0x200E0000) */
    RAM (xrw)      : ORIGIN = (0x200C0000+512+256), LENGTH = (0x200DC000-(0x200C0000+512+256))
    RAM_LOAD (xrw) : ORIGIN = (0x200C0000+512),     LENGTH = 256
    /* AHB SRAM */
    RAM_SRAM_DATA (xrw) : ORIGIN = 0x20100000, LENGTH = 128K
}

SECTIONS
{
    /* ---- SymbIO ring buffer at fixed AXI SRAM 0x20000000 ---- */
    .symbio_ring (NOLOAD) :
    {
        . = ALIGN(4);
        KEEP(*(.symbio_ring))
        . = ALIGN(4);
    } > AXISRAM

    /* ---- USBSS HOST 观测邮箱: 固定 0x200E2000, 供 PC 侧经 SWD 直接读内存 ---- */
    .ssmailbox (NOLOAD) :
    {
        . = ALIGN(4);
        KEEP(*(.ssmailbox))
        . = ALIGN(4);
    } > SSMAIL

    .init :
    {
        _sinit = .;
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.init)))
        . = ALIGN(4);
        _einit = .;
    } >FLASH AT>FLASH

    .loadcodelalign :
    {
        . = ALIGN(4);
        PROVIDE(_loadcode_lma = .);
    } >FLASH AT>FLASH

    .loadcode :
    {
        . = ALIGN(4);
        PROVIDE(_loadcode_vma_start = .);
        *(.load);
        . = ALIGN(4);
        PROVIDE(_loadcode_vma_end = .);
    }>RAM_LOAD AT>FLASH

    .highcodelalign :
    {
        . = ALIGN(4);
        PROVIDE(_highcode_lma = .);
    } >FLASH AT>FLASH

    .highcode :
    {
        . = ALIGN(4);
        PROVIDE(_highcode_vma_start = .);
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
        PROVIDE(_highcode_vma_end = .);
    } >RAM_CODE AT>FLASH

    .text :
    {
        . = ALIGN(4);
        KEEP(*(SORT_NONE(.handle_reset)))
        . = ALIGN(4);
    } >FLASH AT>FLASH

    .highcodelalign1 :
    {
        . = ALIGN(4);
        PROVIDE(_highcode_lma1 = .);
    } >FLASH AT>FLASH

    .fini :
    {
        . = ALIGN(4);
        PROVIDE(_highcode_vma_start1 = .);
        KEEP(*(SORT_NONE(.fini)))
        . = ALIGN(4);
    } >RAM_CODE AT>FLASH

    PROVIDE( _etext = . );
    PROVIDE( _eitcm = . );

    .preinit_array :
    {
        PROVIDE_HIDDEN (__preinit_array_start = .);
        KEEP (*(.preinit_array))
        PROVIDE_HIDDEN (__preinit_array_end = .);
    } >RAM_CODE AT>FLASH

    .init_array :
    {
        PROVIDE_HIDDEN (__init_array_start = .);
        KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
        KEEP (*(.init_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .ctors))
        PROVIDE_HIDDEN (__init_array_end = .);
    } >RAM_CODE AT>FLASH

    .fini_array :
    {
        PROVIDE_HIDDEN (__fini_array_start = .);
        KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
        KEEP (*(.fini_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .dtors))
        PROVIDE_HIDDEN (__fini_array_end = .);
    } >RAM_CODE AT>FLASH

    .ctors :
    {
        KEEP (*crtbegin.o(.ctors))
        KEEP (*crtbegin?.o(.ctors))
        KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .ctors))
        KEEP (*(SORT(.ctors.*)))
        KEEP (*(.ctors))
    } >RAM_CODE AT>FLASH

    .dtors :
    {
        KEEP (*crtbegin.o(.dtors))
        KEEP (*crtbegin?.o(.dtors))
        KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .dtors))
        KEEP (*(SORT(.dtors.*)))
        KEEP (*(.dtors))
        . = ALIGN(4);
        PROVIDE(_highcode_vma_end1 = .);
    } >RAM_CODE AT>FLASH

    .dalign :
    {
        . = ALIGN(4);
        PROVIDE(_data_vma = .);
    } >RAM AT>FLASH

    .dlalign :
    {
        . = ALIGN(4);
        PROVIDE(_data_lma = .);
    } >FLASH AT>FLASH

    .data :
    {
        . = ALIGN(4);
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
    } >RAM AT>FLASH

    .bss :
    {
        . = ALIGN(4);
        PROVIDE( _sbss = .);
        *(.sbss*)
        *(.gnu.linkonce.sb.*)
        *(.bss*)
        *(.gnu.linkonce.b.*)
        *(COMMON*)
        *(.sram_eth_desc)
        *(.sram_eth_buf)
        *(.sram_eth)
        *(.sram_eth*)
        . = ALIGN(4);
        PROVIDE( _ebss = .);
    } >RAM AT>FLASH

    PROVIDE( _end = _ebss);
    PROVIDE( end = . );


    .stack ORIGIN(RAM) + LENGTH(RAM) - __stack_size :
    {
        PROVIDE( _heap_end = . );
        . = ALIGN(4);
        PROVIDE(_susrstack = . );
        . = . + __stack_size;
        PROVIDE( _eusrstack = .);
    } >RAM
}

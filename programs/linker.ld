ENTRY(_start)

MEMORY
{
    ROM (rx)  : ORIGIN = 0x00000000, LENGTH = 128K
    RAM (rwx) : ORIGIN = 0x08000000, LENGTH = 64M
}

SECTIONS
{
    .text :
    {
        . = ALIGN(4);

        *(.text.startup)
        *(.text*)
        *(.text.*)

    } > ROM

    .rodata :
    {
        . = ALIGN(4);

        *(.rodata*)
        *(.srodata*)

    } > ROM

    .data :
    {
        . = ALIGN(4);

        _data_start = .;

        *(.data*)
        *(.sdata*)

        . = ALIGN(4);

        _data_end = .;

    } > RAM AT > ROM

    _data_lma = LOADADDR(.data);

    PROVIDE(__global_pointer$ = _data_start + 0x800);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);

        _bss_start = .;

        *(.bss*)
        *(.sbss*)
        *(COMMON)

        . = ALIGN(4);

        _bss_end = .;

    } > RAM

    /* Heap starts after statically allocated memory. */

    _heap_start = ALIGN(_bss_end, 16);
    _end = _heap_start;

    /* Stack starts at the end of physical RAM. */

    _stack_top = ORIGIN(RAM) + LENGTH(RAM);

    /* Reserve 64 KiB for stack growth. */

    _stack_size = 64K;
    _stack_bottom = _stack_top - _stack_size;

    /* Heap must not enter the stack region. */

    _heap_limit = _stack_bottom;

    PROVIDE(
        __rom_image_end =
        LOADADDR(.data) + SIZEOF(.data)
    );

    ASSERT(
        __rom_image_end <= ORIGIN(ROM) + LENGTH(ROM),
        "ROM overflow: image exceeds 128K"
    )

    ASSERT(
        _heap_start <= _heap_limit,
        "RAM overflow: insufficient heap and stack space"
    )
}
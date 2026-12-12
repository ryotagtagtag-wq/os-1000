ENTRY(_start)

SECTIONS {
    . = 0x80240000;
    __user_base = .;

    .text.start : {
        KEEP(*(.text.start))
    }
    .text : {
        *(.text .text.*);
    }

    .rodata : ALIGN(4) {
        *(.rodata .rodata.*);
    }

    .data : ALIGN(4) {
        *(.data .data.*);
    }

    .bss : ALIGN(4) {
        *(.bss .bss.*);
    }
}

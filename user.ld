ENTRY(start)

SECTIONS {
    . = 0x1000000;
    __user_base = .;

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
